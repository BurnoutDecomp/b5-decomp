"""Compile, strictly link and statically verify the native Xbox 360 title XEX.

This is the procedure behind the Nov 30 - Dec 1 2026 `build/x360/link-<head>/` folders
(scratch driver `w54-executable/link_current.py` + `artist-resume-1129/select-native.py`
+ `verify_and_place.ps1`), made repeatable from a clean checkout of the `x360` branch.

Steps:
  1. (--compile) compile every native source with tools/build_x360.py, adding
     /showIncludes (needed for step 2) and /DCGS_MATCH_ASSERT_LOCATIONS=1 (the
     byte-match configuration the Dec 1 objects were built with);
  2. select the linked objects: every native source, minus the documented
     SDK/host exclusions (--exclusions, default tools/x360/xex_link_exclusions.json),
     minus every source that another linked source #includes (unity members);
  3. link strictly with the prepared XDK linker (tools/prepare_x360_linker.py),
     /ENTRY:mainCRTStartup, the XDK import libraries below and /XEXCONFIG (the
     raw/unencrypted config plus the local ARTIST title database when available): the linker runs
     imagexex itself and writes native-game.exe (the XEX2 container), .pe, .map, .xdb;
  4. if the link exits 0, run tools/x360/verify_native_title_xex.py on the PE/XEX
     pair and copy the container to default.xex.

Unresolved (LNK2001/LNK2019) and duplicate (LNK2005) symbols are never stubbed:
they are grouped by source folder in diagnostics.json and the script exits 1.

Usage (from anywhere; paths relative to the tree unless absolute):
  python -B tools/x360/build_xex.py --compile --jobs 6
  python -B tools/x360/build_xex.py --objects <out>/objects
Output: <out>/<commit-date>_<head12>/default.xex (plus the PE, map, link inputs and the
verification), and <out>/latest/ refreshed with the newest verified build with title data. The default <out>
is build/x360/xex in the workflow checkout (the folder holding the nearest build.config.toml
above the tree), beside the PC build's build/game/; a tree with no such folder above it uses
its own build/x360/xex.
Options:
  --sdk DIR          extracted XDK root; else BRN_XDK, else [x360].xdk from the nearest
                     build.config.toml above the tree, else XEDK
  --out DIR          output root: objects/ (with --compile), <date>_<head12>/ and latest/
  --objects DIR      folder holding compile-results.json (default <out>/objects)
  --exclusions FILE  JSON {"exclusions": {source: reason}} of sources never linked
  --artist-xex FILE  local unencrypted ARTIST XEX supplying the 45410806 title database.
                     Defaults to BURNOUT_X360_ARTIST.XEX in BRN_X360_ROOT or [inputs].x360_root.
  --xex-config FILE  use a custom /XEXCONFIG instead of automatic title resource packaging
  --linker FILE      startable link.exe (default build/x360/tool-host/link.exe,
                     prepared on demand)
  --allow-dirty      link a tree with tracked changes (the head is then not a pin)
Needs Python 3.11+ and pefile. Never launches the XEX.
"""
import argparse
import collections
import hashlib
import json
import os
import posixpath
import re
import shutil
import subprocess
import sys
import tomllib
import xml.etree.ElementTree as ET
from pathlib import Path

TREE = Path(__file__).resolve().parents[2]
MATCH_FLAG = "/DCGS_MATCH_ASSERT_LOCATIONS=1"
INCLUDE_NOTE = re.compile(r"^Note: including file:\s*(.+?)\s*$", re.M)
LIBRARIES = [
    "d3d9i.lib", "xapilibi.lib", "xboxkrnl.lib", "libcMT.lib", "libcpMT.lib",
    "xnet.lib", "xgraphics.lib", "xbdm.lib", "xonline.lib", "xaudio.lib",
    "xcam.lib", "xmedia.lib", "xffb.lib", "xmp.lib", "xhv.lib",
]
DEFAULT_CONFIG = "tools/x360/archive/artifacts/wave20/r161-execution-id-preflight/execution-id-raw.xml"


def git(*args):
    return subprocess.check_output(["git", "-C", str(TREE), *args], text=True)


def sha(path):
    with Path(path).open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def write_json(path, payload):
    path.write_text(json.dumps(payload, indent=2) + "\n", encoding="utf-8")


def find_sdk(arg):
    if arg:
        return Path(arg).resolve()
    if os.environ.get("BRN_XDK"):
        return Path(os.environ["BRN_XDK"]).resolve()
    for folder in [TREE, *TREE.parents]:
        config = folder / "build.config.toml"
        if config.is_file():
            xdk = tomllib.loads(config.read_text(encoding="utf-8")).get("x360", {}).get("xdk")
            if xdk:
                return Path(xdk).resolve()
    if os.environ.get("XEDK"):
        return Path(os.environ["XEDK"]).resolve()
    raise SystemExit("No XDK: pass --sdk, set BRN_XDK or [x360].xdk in build.config.toml")


def workflow_root():
    """The checkout holding build.config.toml above the tree (the PC build's build/ lives there)."""
    for folder in TREE.parents:
        if (folder / "build.config.toml").is_file():
            return folder
    return None


def find_artist(arg):
    """Prefer an explicit input, then the workflow's configured local game folder."""
    if arg:
        return resolve(arg).resolve(strict=True)
    root = os.environ.get("BRN_X360_ROOT")
    if not root and (workflow := workflow_root()):
        config = tomllib.loads((workflow / "build.config.toml").read_text(encoding="utf-8"))
        if value := config.get("inputs", {}).get("x360_root"):
            root = workflow / value
    if root:
        source = Path(root) / "BURNOUT_X360_ARTIST.XEX"
        if source.is_file():
            return source.resolve()
    return None


def artist_spa(path):
    """Read only the validated, named XDBF resource from a local ARTIST image."""
    from verify_native_title_xex import read_title, title_resource

    raw = path.read_bytes()
    image, headers, _, _ = read_title(raw)
    _, data = title_resource(raw, image, headers)
    return data


def config_with_spa(template, out, data):
    """Add the binary resource through ImageXEX. Leave the historical XML unchanged."""
    spa = out / "45410806.spa"
    spa.write_bytes(data)
    xml = ET.parse(template)
    # XDK 6534.4 accepts the eight ASCII digits without the 0x prefix (IM1045).
    ET.SubElement(xml.getroot(), "section", file=str(spa.resolve()), name="45410806", memory="RO")
    config = out / "title.xml"
    xml.write(config, encoding="utf-8", xml_declaration=True)
    return config, spa


def default_out():
    root = workflow_root()
    return (root or TREE) / "build" / "x360" / "xex"


def native_sources():
    names = git("ls-files", "*.cpp", "*.c").splitlines()
    return sorted(n for n in names if n.startswith(("src/", "vendor/"))
                  and not any(p.lower() == "pc" for p in n.split("/")))


# ARTIST links the game's units first (0x821F0000..0x827E5000), then the shared library's (..0x82908000), then the SDKs. The
# linker keeps command-line order for code and for the start-up table (.CRT$XCU), so the order decides which constants
# are set before others read them: BrnTrafficUnity's slot 0x82CD2400 runs before KF_MPS_TO_MPH's 0x82CD2C3C.
LINK_ORDER = ("src/GameSource/", "src/SharedClasses/", "src/GameShared/")


def link_order(source):
    # The worker jobs come after the shared library in ARTIST (0x82915868..0x82BE0340), the game's own among them. They
    # compile some shared inlines in job form, and the linker keeps the first copy it meets.
    if "/Jobs/" in source:
        return len(LINK_ORDER), source
    group = next((i for i, prefix in enumerate(LINK_ORDER) if source.startswith(prefix)), len(LINK_ORDER))
    return (group if group < len(LINK_ORDER) else group + 1), source


def resolve(path):
    path = Path(path)
    return path if path.is_absolute() else TREE / path


def select(sources, results, exclusions):
    """select-native.py: permanent exclusions plus every source included by a linked one."""
    permanent = set(exclusions) & set(sources)
    folded = {s.casefold(): s for s in sources}
    root = TREE.resolve()
    parents = collections.defaultdict(set)
    for member in sorted(set(sources) - permanent):
        log = Path(results[member]["log"]).read_text(encoding="utf-8", errors="replace")
        for spelling in INCLUDE_NOTE.findall(log):
            path = Path(spelling)
            if not path.is_absolute():
                path = root / path
            try:
                relative = Path(os.path.normpath(path)).relative_to(root).as_posix()
            except ValueError:
                continue
            child = folded.get(posixpath.normpath(relative).casefold())
            if child and child != member:
                parents[child].add(member)
    excluded = permanent | set(parents)
    for child, owners in parents.items():
        if not any(owner not in excluded for owner in owners):
            raise SystemExit(f"{child} is included only by excluded sources {sorted(owners)}")
    return sorted(excluded), {k: sorted(v) for k, v in parents.items()}


def folder_of(source):
    parts = source.split("/")
    return "/".join(parts[:min(4, len(parts) - 1)])


def diagnostics(text, object_source):
    """Group LNK2001/LNK2019 and LNK2005 by the source folder of the object that reports them."""
    by_object = {Path(o).name.casefold(): s for o, s in object_source.items()}
    unresolved, duplicate = collections.defaultdict(set), collections.defaultdict(set)
    for line in text.splitlines():
        match = re.match(r"\s*(\S+?)\s*:\s*error (LNK20(?:01|19|05)): (.*)$", line)
        if not match:
            continue
        origin, code, message = match.groups()
        # LNK2019/2001: unresolved external symbol "<pretty>" (<decorated>) [referenced in ...]
        # LNK2005: "<pretty>" (<decorated>) already defined in <object>
        symbol = re.search(r'"([^"]+)" \((\S+)\)', message)
        symbol = f"{symbol.group(1)} {symbol.group(2)}" if symbol else message
        if code == "LNK2005":
            other = re.search(r"already defined in (\S+)", message)
            if other:
                symbol += "  also in " + by_object.get(other.group(1).casefold(), other.group(1))
        source = by_object.get(origin.casefold(), origin)
        group = duplicate if code == "LNK2005" else unresolved
        group[folder_of(source) if source != origin else origin].add(f"{symbol}  [{source}]")
    return ({k: sorted(v) for k, v in sorted(unresolved.items())},
            {k: sorted(v) for k, v in sorted(duplicate.items())})


def main():
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    cli.add_argument("--sdk")
    cli.add_argument("--out")
    cli.add_argument("--objects")
    cli.add_argument("--compile", action="store_true")
    cli.add_argument("--jobs", type=int, default=4)
    cli.add_argument("--exclusions", default="tools/x360/xex_link_exclusions.json")
    title = cli.add_mutually_exclusive_group()
    title.add_argument("--xex-config")
    title.add_argument("--artist-xex")
    cli.add_argument("--linker", default="build/x360/tool-host/link.exe")
    cli.add_argument("--allow-dirty", action="store_true")
    cli.add_argument("--link-timeout", type=int, default=900)
    args = cli.parse_args()

    sdk = find_sdk(args.sdk)
    source = None if args.xex_config else find_artist(args.artist_xex)
    spa_data = artist_spa(source) if source else None
    if not source and not args.xex_config:
        print("WARNING: No local BURNOUT_X360_ARTIST.XEX. Link-only build without the title database. "
              "Set BRN_X360_ROOT or use --artist-xex for achievement enumeration.", flush=True)
    dirty = bool(git("status", "--porcelain", "--untracked-files=no").strip())
    if dirty and not args.allow_dirty:
        raise SystemExit("Tracked changes in the tree; commit nothing, pass --allow-dirty to link anyway")
    head = git("rev-parse", "HEAD").strip()
    commit_date = git("log", "-1", "--format=%cs", head).strip()
    out_root = resolve(args.out) if args.out else default_out()
    objects = resolve(args.objects) if args.objects else out_root / "objects"
    sources = native_sources()

    if args.compile:
        command = [sys.executable, "-B", str(TREE / "tools/build_x360.py"), "--sdk", str(sdk), "--all",
                   "--jobs", str(args.jobs), "--quiet", "--timeout", "300",
                   "--compiler-arg=/showIncludes", "--compiler-arg=" + MATCH_FLAG, "--out", str(objects)]
        print("Compiling:", subprocess.list2cmdline(command), flush=True)
        subprocess.run(command, cwd=TREE, check=False)
        write_json(objects / "head.json", {"head": head})

    report = json.loads((objects / "compile-results.json").read_bytes())
    results = {row["source"]: row for row in report["results"]}
    stamp = objects / "head.json"
    if stamp.is_file() and json.loads(stamp.read_bytes())["head"] != head:
        raise SystemExit(f"{objects} was compiled at another head; recompile")
    missing = [s for s in sources if s not in results]
    failed = [s for s in sources if s in results and not results[s]["passed"]]
    flagless = [s for s in sources if s in results and
                ("/showIncludes" not in results[s]["command"] or MATCH_FLAG not in results[s]["command"])]
    if missing or flagless:
        raise SystemExit(f"Objects incomplete: {len(missing)} missing, {len(failed)} failed "
                         f"(e.g. {(missing or flagless)[:5]}), {len(flagless)} without /showIncludes or the match flag")

    exclusions = json.loads(resolve(args.exclusions).read_bytes())["exclusions"]
    excluded, unity = select(sources, results, exclusions)
    # A unity member is never linked on its own (select drops it), and the original compiled some only
    # inside their unity: BrnPropDebugComponent.cpp uses BrnPropManager.cpp's internal-linkage floats (DWARF
    # BrnPropManager.cpp:45..49), so its standalone compile fails as the original's would. Such a failure is
    # harmless when a passing, linked source includes the member; every other failure still stops the build.
    linked_owner = {child for child, owners in unity.items()
                    if any(owner not in set(excluded) and results[owner]["passed"] for owner in owners)}
    blocking = [s for s in failed if s not in linked_owner]
    if blocking:
        raise SystemExit(f"Objects incomplete: {len(missing)} missing, {len(blocking)} failed "
                         f"(e.g. {blocking[:5]}), {len(flagless)} without /showIncludes or the match flag")
    if failed:
        print(f"{len(failed)} unity member(s) fail to compile alone and link through their unity: {failed[:5]}",
              flush=True)
    selected = sorted((s for s in sources if s not in set(excluded)), key=link_order)

    linker = resolve(args.linker)
    if not linker.is_file():
        subprocess.run([sys.executable, "-B", str(TREE / "tools/prepare_x360_linker.py"), "--sdk", str(sdk),
                        "--out", str(linker.parent)], cwd=TREE, check=True)
    sdk_lib = sdk / "lib/xbox"
    libraries = [sdk_lib / name for name in LIBRARIES]
    image_tool = sdk / "bin/win32/imagexex.exe"
    config = resolve(args.xex_config or DEFAULT_CONFIG)

    out = out_root / f"{commit_date}_{head[:12]}{'_dirty' if dirty else ''}"
    if out.exists():
        raise SystemExit(f"Output already exists: {out}")
    temp = out / "temp"
    temp.mkdir(parents=True)
    config_inputs = [config]
    if spa_data is not None:
        config, spa = config_with_spa(config, out, spa_data)
        config_inputs.extend([config, spa])
        print(f"Packaging ARTIST title database from {source}: {len(spa_data)} bytes", flush=True)
    rows = [{"source": s, "object": results[s]["object"], "sha256": sha(results[s]["object"])} for s in selected]
    opts = ["/NOLOGO", "/MACHINE:PPCBE", "/SUBSYSTEM:XBOX", "/ENTRY:mainCRTStartup",
            "/INCREMENTAL:NO", "/VERBOSE:LIB", f"/OUT:{out}/native-game.exe",
            f"/PDB:{out}/native-game.pdb", f"/MAP:{out}/native-game.map",
            f"/LIBPATH:{sdk_lib}", f"/XEXCONFIG:{config}"]
    rsp = out / "link.rsp"
    rsp.write_text("\n".join(f'"{item}"' for item in opts + [r["object"] for r in rows] + libraries) + "\n",
                   encoding="utf-8")
    env = os.environ.copy()
    for key in ("LINK", "_LINK_", "CL", "_CL_"):
        env.pop(key, None)
    env.update(TEMP=str(temp), TMP=str(temp), LIB=str(sdk_lib), XEDK=str(sdk),
               PATH=os.pathsep.join([str(linker.parent), str(image_tool.parent), env.get("PATH", "")]))
    command = [str(linker), "@" + str(rsp)]
    write_json(out / "inputs.json", {
        "head": head, "native_entry": "mainCRTStartup", "source_count": len(sources),
        "objects": rows, "excluded": excluded, "unity_members": unity,
        "tool_sha256": {str(p): sha(p) for p in [linker, image_tool, *config_inputs, rsp, *libraries]},
        "command": command,
    })
    print(f"Linking {len(rows)} objects of {len(sources)} sources at {head[:12]} into {out}", flush=True)
    log = out / "link.log"
    with log.open("wb") as stream:
        proc = subprocess.run(command, cwd=out, env=env, stdin=subprocess.DEVNULL, stdout=stream,
                              stderr=subprocess.STDOUT, timeout=args.link_timeout,
                              creationflags=subprocess.CREATE_NO_WINDOW)
    text = log.read_text(errors="replace")
    outputs = {p.name: {"size": p.stat().st_size, "sha256": sha(p)} for p in sorted(out.glob("native-game.*"))}
    counts = collections.Counter(re.findall(r"\b(?:LNK|XEX)[0-9]+\b", text))
    unresolved, duplicate = diagnostics(text, {r["object"]: r["source"] for r in rows})
    write_json(out / "diagnostics.json", {"unresolved": unresolved, "duplicate": duplicate})
    result = {"head": head, "compiled_objects": len(rows), "link_returncode": proc.returncode,
              "diagnostic_counts": dict(counts), "outputs": outputs,
              "unresolved_symbols": sum(map(len, unresolved.values())),
              "duplicate_symbols": sum(map(len, duplicate.values()))}
    write_json(out / "result.json", result)
    print(f"Link exit {proc.returncode}, {dict(counts)}; diagnostics in {out / 'diagnostics.json'}", flush=True)
    if proc.returncode != 0:
        return 1

    container, pe, map_ = out / "native-game.exe", out / "native-game.pe", out / "native-game.map"
    verification = out / "mapped-image-verification.json"
    subprocess.run([sys.executable, "-B", str(TREE / "tools/x360/verify_native_title_xex.py"), "--pe", str(pe),
                    "--map", str(map_), "--xex", str(container), "--output", str(verification),
                    *(["--require-title-resource"] if spa_data is not None else [])], check=True)
    shutil.copyfile(container, out / "default.xex")
    verified = json.loads(verification.read_bytes())
    if verified.get("status") != "pass" or sha(out / "default.xex") != verified["xex_sha256"]:
        raise SystemExit("Verification failed or default.xex hash mismatch")
    if not dirty and verified["title_resource"]:
        # A link-only image must not displace a testable build when the local input is unavailable.
        latest = out_root / "latest"
        latest.mkdir(parents=True, exist_ok=True)
        for name in ("default.xex", "result.json", "mapped-image-verification.json"):
            shutil.copyfile(out / name, latest / name)
        (latest / "BUILD.txt").write_text(
            f"x360 {head}\ncommit date {commit_date}\nbuild folder {out.name}\n"
            f"default.xex sha256 {verified['xex_sha256']}\n"
            f"Title database {verified['title_resource']['sha256']}\n",
            encoding="utf-8")
    print(out / "default.xex")
    return 0


if __name__ == "__main__":
    sys.exit(main())
