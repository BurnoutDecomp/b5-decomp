#!/usr/bin/env python3
"""Compile reconstructed source with the original Xbox 360 SDK, without installing it."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import ctypes
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import tomllib


ROOT = Path(__file__).resolve().parents[1]
DEFAULT_SOURCES = [
    "src/GameShared/GameClasses/Containers/CgsHash.cpp",
    "src/GameShared/GameClasses/Containers/CgsHash12.cpp",
    "src/GameShared/GameClasses/Containers/CgsHash16.cpp",
    "src/GameShared/GameClasses/Core/CgsStringUtils.cpp",
    "src/GameShared/GameClasses/System/Timer/CgsTimeUtils.cpp",
    "src/GameShared/GameClasses/Module/CgsIOBufferStack.cpp",
]
INCLUDES = [
    "src",
    "src/SDKs/EATech",
    "vendor/EABase/include/Common",
    "vendor/EASTL/include",
    "vendor/EAThread/include",
    "vendor/renderware/include",
    "vendor/PPMalloc/include",
    "vendor/coreallocator/include",
    "vendor/dirtysdk/include",
    "vendor/zlib/include",
    "vendor/lua/src",
    "src/GameShared/GameClasses/Development",
]
FLAGS = [
    "/nologo", "/c", "/X", "/O2", "/Oi", "/Ob2", "/GR-", "/GS-",
    # Machine-code listings do not reopen historical filenames from #line.
    "/EHs-c-", "/Gy", "/FAc", "/D_XBOX", "/DD_PLATFORM_X360=1",
    "/DCGS_PLATFORM_X360=1", "/FItypes.hpp",
]
# Extra flags for the libraries ARTIST compiled with their own settings, by source folder
# prefix; they follow FLAGS on the command line (the work server's wine.py reads this table the
# same way, without running this script, and holds it to the same compile-only flags).
#   vendor/dirtysdk/: /GF- (no string pooling). ARTIST's DirtySDK keeps duplicate literals as
#   separate copies, e.g. LobbyRankData loads four distinct "%d" strings, and a function reaches
#   all its literals from one anchor (GameManagerControl 0x82B1F36C..0x82B1F3B8: lis r11,-0x7d08;
#   addi r11,r11,-0x213c; addi r3,r11,-0x7c / -0x28), the layout of an unpooled build. /O2 implies
#   /GF, which gives each literal its own COMDAT and address load instead.
#   src/GameShared/Jobs/PolygonSoupTester/: /Od /Ob0 (no optimisation, no inlining). ARTIST's
#   PolygonSoupTester job (0x829157B8..0x829172DC) is unoptimised code: every parameter is spilled
#   to its home slot and reloaded per statement (LineTestSS 0x829165C0 stores r3..r7 and returns;
#   LoadPrimitive 0x82916AB8 reloads both through the stack), a local is stored and read straight
#   back (PolygonSoupTesterEntry std/ld 0x50(r1) at 0x829157F4), constants are rematerialised per
#   statement (Execute 0x82915944.. `li r11,-1` before each store, `lis r10,1; ori` for each
#   0x19024.. offset), the /4 stays a divdu (0x829157F0; TrafficJobEntry 0x82917308 shifts), and
#   one-line inlines are called, not inlined (GetJobThreadId 0x829158F8 -> ToJobThreadId
#   0x82915920; GetTestNearest 0x82917088 -> its accessor 0x829170E8). The neighbouring job
#   entries (TrafficJobEntry) are optimised and inline the same helpers: the setting is this folder's.
# The /Os entries are the libraries ARTIST compiled for size. Their signature is an integer compare
# into cr0 (`cmplwi r3,0` where /O2 writes `cmplwi cr6,r3,0`): the XDK at /O2 never emits one (none
# in the 9,112 game functions recorded exact), at /Os it does. Each entry names the library's ARTIST
# range and how many of its functions hold such a compare, with the first few sites.
#   src/SDKs/EATech/eajobs/: /Os. The EA job manager, 0x82BC9830..0x82BCC704: 44 of 88 functions,
#   e.g. EntryPoint::SetName 0x82BC9870, Event::Run 0x82BC98BC, JobScheduler::Destroy 0x82BC9B08,
#   ~AutoTryLockEventList 0x82BC9C6C.
#   src/SDKs/EATech/eathread/: /Os. EAThread, 0x82B42328..0x82B445BC: 25 of 61 functions, e.g.
#   DynamicThreadArray::CheckDynamicThreadArray 0x82B42354, GetThreadId 0x82B42580, Mutex::Lock
#   0x82B42824, Semaphore::~Semaphore 0x82B42974.
#   src/SDKs/EATech/include/Common/vp6/: /Os. The On2 VP6 decoder, 0x82B57F28..0x82B60730: 26 of 80
#   functions, e.g. VP6_StartDecoder 0x82B57F88, VP6_DecodeFrameToYUV 0x82B581DC, VP6_StopDecoder
#   0x82B5852C, VP6_AllocateTmpBuffers 0x82B58780. Also /GF- (no string pooling): VP6_StartDecoder
#   addresses its two literals ("VP6 Decode Job", "VP6 Data Transfer Job") from one anchor, `addi r29`
#   0x82B58000 then `addi r4,r29,-0x10` 0x82B58014 (the shape of DECISIONS D3, as for DirtySDK).
#   vendor/PPMalloc/: /Os. PPMalloc's GeneralAllocator, 0x82B4D730..0x82B51924: 19 of 52 functions,
#   e.g. SetNewTopChunk 0x82B4D98C, FreeCore 0x82B4DE3C, MMapAllocInternal 0x82B4DEBC, SetOption
#   0x82B4DFD8.
#   src/vendor/renderware/physics/, vendor/renderware/src/rw/physics/: /Os. RenderWare rwphysics (one
#   library; the tree splits its sources over two folders), 0x82BC0FA8..0x82BC70AC: 8 of 39
#   functions, e.g. Simulation::Anubis_Pipeline 0x82BC11CC, Simulation::ContactBatchBuild 0x82BC14DC,
#   Simulation::AddRigidBody 0x82BC3324, PairSet::ClearAll 0x82BC6DC0 (its large VMX solver builders, e.g.
#   DriveJacobian::Build 0x82BC5590, compare into cr6 at /Os too).
#   src/SDKs/EATech/rwcore/filesys/: /Os. The RenderWare core filesys library (BB_filesys.cpp),
#   0x82BBD3E0..0x82BC0A50: 44 of 82 functions, e.g. DeviceDriver::DeviceDriver 0x82BBD564,
#   Handle::~Handle 0x82BBD6B8, Stream::getfreerequest 0x82BBD730, Stream::queuerequest 0x82BBD7BC.
#   src/SDKs/Realmc/: /Os. Realmc: RealmcIface 0x82B51928..0x82B57CE8, 44 of 123 functions, e.g.
#   SaveCheckParams::SaveCheckParams 0x82B51E98, MemcardInterfaceImpl::Update 0x82B52494; RealmcCore
#   0x82C447C0..0x82C478A4, 14 of 73, e.g. Locale::GetString 0x82C449E4, MessageQueue::Initialize
#   0x82C44C68. Also /GF- (no string pooling): MemcardInterfaceImpl's seven RunAsync bodies each have their own
#   "RealmcCore::Thread" (0x82148544, 0x82148558 .. 0x821485BC), addressed from the unit's kTimeoutNone at 0x8214851C.
#   vendor/dirtysdk/: /Os as well. DirtySDK, 0x82B10050..0x82B42328: 241 of 535 functions, e.g.
#   TelemetryApiAuthent 0x82B10AAC, TelemetryApiPopFront 0x82B1110C, TelemetryApiPushBack 0x82B11460.
#   vendor/lua/: /Od /Oi- (no optimisation, CRT calls instead of intrinsics). ARTIST's Lua 5.1,
#   0x82BE0340..0x82C0745C, is unoptimised: str_len stores L to its home slot and reloads it for each
#   call (0x82BE1FF4, 0x82BE2000, 0x82BE200C), math_sin likewise (0x82BE159C, 0x82BE15A4), and none
#   of its 666 functions holds a cr0 compare; db_debug calls the CRT's strcmp and strlen (0x82BE1168,
#   0x82BE1188).
#   vendor/renderware/src/rw/audio/: /Os. rw::audio::core (its common, plug-in and codec bulk
#   objects), 0x82B64558..0x82BA7DD8: 151 of 510 functions, e.g. Collection::RemoveNode 0x82B64BC8,
#   CpuLoadBalancer::FindLowestPriorityVoice 0x82B67678, Decoder::Decode 0x82B67A70,
#   CpuLoadBalancer::CullVoices 0x82B6E450. Also /GF- (no string pooling): the decoders object keeps its literals inside its own
#   constant block, "PolySynthHistory" 0x8215672C before the window HELPER_decwin 0x82156740, "EaLayer3DecodedFrame" 0x8215703C
#   right behind HELPER_cos4_0 0x82157038 and "MP3HybridHistory" 0x821591A0 behind HELPER_win, and HELPER_CMpegLayer3Base::Stereo
#   reaches HELPER_TAN12 0x82158DE0 as HELPER_cos4_0 + 0x1da8 (0x82B88DBC), a distance that counts the literal between them.
#   src/vendor/renderware/collision/: /Os. RenderWare rwcollision, 0x82BA7F38..0x82BBC118: 31 of 143
#   functions, e.g. BitTable::Initialize 0x82BA7F3C, SphereVolume::Initialize 0x82BA84EC,
#   BoxVolume::Initialize 0x82BAA18C, GPInstanceBatchIntersectNx1 0x82BAAE7C. The three files
#   in gamerange/ host inline functions whose copy ARTIST keeps from a GAME object (the game range, /Ot like the game):
#   KdTreeBBoxQuery::KdTreeBBoxQuery 0x828A9C08 (100 B), ClusteredMesh::GetUnitSize 0x828A9D90 (160 B)
#   and KdTreeLineQuery::KdTreeLineQuery 0x828AEE80 (416 B, called by ComputeLineTestFine 0x828C7D70).
#   They stay /Ot until a game object of this tree constructs the queries (no function of ours builds a
#   KdTreeBBoxQuery, and the XDK inlines the line-query constructor into our shorter
#   ComputeLineTestFine); a later /Ot after /Os is what restores /O2's speed setting.
#   vendor/renderware/src/ (rwcore's common sources and rwcore_alloc.cpp; rw/audio/ and rw/physics/ are
#   listed above): /Os. RenderWare rwcore, 0x82BBC118..0x82BC8FA0: 16 of 80
#   functions, e.g. Formatter::Format 0x82BBC154, RwHash32String 0x82BBC478, Xbox2NativeSystemAllocator::
#   DoFree 0x82BBCB10, Manager::CreateInstance 0x82BBD3A0, GeneralResourceAllocator::DoAllocate
#   0x82BC0CA4, stdc::StringCat 0x82BC7268. IResourceAllocator's Alloc / Free / DoFreeDisposable
#   (0x8266AC50, 0x8266ABD8, 0x82666128, 0x8227D048, 0x826645F8) are class-inline: ARTIST keeps their
#   copies in the game range, so the game objects whose allocators inherit them emit them (at /O2).
#   src/SDKs/Packages/MassiveAd/: /Os. The Massive ad client, 0x82BCC858..0x82BDF050: 188 of 387
#   functions, e.g. CMassiveClientCore::Log 0x82BCC8A0, SuspendAll 0x82BCC91C, ZoneManagerFind
#   0x82BCCB70, ZoneManagerAdd 0x82BCCC08.
#   It is also built without intrinsics (/Oi-): ARTIST CALLS the CRT where /Oi expands it, with
#   36 out-of-line strlen calls (IsInitStructValid 0x82BCCAD4, ZoneManagerFind 0x82BCCB9C, ZoneNameAdd
#   0x82BCCE94), 14 strncpy (SetThirdPartyID 0x82BCF37C), 18 memset (HandleState 0x82BCE5D8) and 26
#   memcpy (SetImpression 0x82BCEBC8, ReadU32 0x82BCF6FC: a 4-byte copy through the CRT), and no
#   inlined strlen loop in the range. Measured on its 36 sources: 175 -> 177 exact, none lost
#   (net lane round 25). Realmc and DirtySDK measure worse with /Oi- and keep their flags.
#   src/SDKs/EATech/include/snd/: /Os. The audio middleware's snd sources (AEMS, mixer, packet player,
#   sample decoders, filters, startup), 0x82B6FE00..0x82B85FE0: 163 of 318 functions, 367 such compares,
#   e.g. SNDAEMSI_updatedestroy 0x82B6FECC, UpdateCallFunction 0x82B700F0, SNDAEMSI_updatemerge 0x82B70790,
#   SNDAEMSI_updatemux 0x82B70C6C, SNDVOICEI_free 0x82B72E9C (the audio MAP puts the SNDAEMSI_* callbacks in
#   rwaudiocore_aems and iSNDrandom / SNDSYS_* in rwaudiocore_9, objects of the same rwaudiocore build as the
#   rw/audio entry above). The compare form follows the field type: SNDAEMSI_updaterangetrig 0x82B70668 tests its
#   latch byte with `cmplwi cr6,r10,0` (no extsb), which this compiler writes for a signed byte (AemsDef::
#   RANGETRIGSTATE::mbLatched is s8) and writes as a cr0 `cmplwi` for an unsigned one.
#   The snd folder is two objects of that build (the audio MAP: rwaudiocore_9 and rwaudiocore_aems), and they pool
#   their string literals differently (DECISIONS D3, as for DirtySDK; ARTIST's audio strings are the evidence):
#   src/SDKs/EATech/include/snd/: /GF- (no string pooling). The SND API object (rwaudiocore_9) keeps each use of a literal
#   as its own copy: MIX_createFxglobals 0x82B7B360 allocates with two "Global FX mems" at 0x8215627C and 0x8215628C, and
#   MIX_create 0x82B85A40 addresses its "Mixer Ping Pong Temp Buf" / "Mixer Output Buffer" / "Mixer Voice State" from one
#   anchor each (`addi r5,r27,-0x30`, `-0x14`), the layout of an unpooled build.
#   src/SDKs/EATech/include/snd/aems/ (the AEMS object, rwaudiocore_aems) takes the folder's /GF- too:
#   AemsStandardSamplePlayerFactory::CreateInstance 0x82B72448 is exact only without pooling. It had /GF for
#   SNDAEMSI_resolvemodulebank 0x82B717C8, whose table is a global now and no longer moves with the flag.
# src/SDKs/EATech/include/EASTL/: /Os, like the other EA package libraries above (eajobs, eathread,
#   PPMalloc, dirtysdk). EASTL's red_black_tree.cpp, 0x82B445E8..0x82B448AC (RBTreeDecrement 0x82B445E8,
#   RBTreeRotateLeft 0x82B44660, RBTreeRotateRight 0x82B446C8, RBTreeInsert 0x82B44730), is ARTIST's
#   size-build form: RBTreeDecrement tests with a cr0 compare (`cmplwi r10,0`, 0x82B44610) and the two
#   rotations share one tail (`b 0x82B446B4` at 0x82B44694), where /O2 duplicates it (124 B against
#   ARTIST's 100 B). With /Os all four compare exact. The folder holds that one source; the tree
#   templates are headers, so no other object moves (sdk lane round 50).
# src/SDKs/Csis/: /Os, like the other EA package libraries above. ARTIST's Csis range
#   0x82B0F150..0x82B10040 is the size-build form: ClassData::SendParameters 0x82B0F160 enters its
#   loop through `b 0x82b0f198` (0x82B0F17C) and tests with `cmplwi r31,0` on cr0 (0x82B0F198), and
#   Function::CallFast 0x82B0FB40 does the same. With /Os, 17 Csis functions compare exact (1,924 B);
#   the folder holds the eight Csis sources only (sdk lane round 52).
# src/SDKs/Packages/Lion/: /DXM_NO_MISALIGNED_VECTOR_ACCESS, the XDK's own switch (xboxmath.h defines
#   XMINLINE as __forceinline under it and as plain __inline otherwise). ARTIST's Lion range
#   0x82908240..0x829157B8 expands the XDK's XMVectorSinCos body (xmvector.inl, coefficient tables
#   0x82000BD0..0x82000C20, constants 0x82000C60) INLINE in cParticleEmitter::ParticleBuild 0x82910118:
#   six `vrfin` range reductions, three per Euler matrix (0x82910568, 0x829106E0, 0x82910800 and the tip
#   matrix's 0x82910AD4, 0x82910BD4, 0x82910C94). A plain `__inline` keeps the XMVectorSinCos call in
#   the XDK compiler (toy compile, scratch msgs/net-r69-toy.py). No contradiction in the range: its
#   134 exported functions and the 11 unexported ones (0x829083D8, 0x82908A50, 0x82909790, 0x8290A118,
#   0x8290CD60, 0x8290DF28, 0x8290EED8, 0x829112F0, 0x82913760, 0x82912BA8, 0x82914A98) hold no `bl`
#   to any XM* / XDK vector-maths function (net round 70 scan, scratch msgs/net-r70-scan.out). The flag
#   is per library, as D10 requires, so members compiled alone and the Lion_Unity.cpp unit agree.
PATH_FLAGS = {
    "vendor/dirtysdk/": ["/GF-", "/Os"],
    "src/GameShared/Jobs/PolygonSoupTester/": ["/Od", "/Ob0"],
    "src/SDKs/EATech/eajobs/": ["/Os"],
    "src/SDKs/EATech/eathread/": ["/Os"],
    "src/SDKs/EATech/include/EASTL/": ["/Os"],
    "src/SDKs/Csis/": ["/Os"],
    "src/SDKs/EATech/include/Common/vp6/": ["/Os", "/GF-"],
    # /GF-: DescribeChunk 0x82B4DCA0 addresses its strings from one anchor (0x8214844C), and the unit holds two separate "" (0x82148407,
    # 0x82148417), which pooled literals would share.
    "vendor/PPMalloc/": ["/Os", "/GF-"],
    "src/vendor/renderware/physics/": ["/Os"],
    "vendor/renderware/src/rw/physics/": ["/Os"],
    # rw::movie's own sources (not the WMV codec beside them): /Os like the other EA package libraries. GetDataBufSizes 0x82BC0F18
    # tests its cases as a compare tree where /O2 writes a jump table.
    "src/SDKs/EATech/rwmovie/videorenderable.cpp": ["/Os"],
    "src/SDKs/EATech/rwmovie/ivideorenderer.cpp": ["/Os"],
    # /GF-: the object keeps its literals in its own .rdata once per use, those of the functions ARTIST's linker dropped
    # included ("%s/%s" three times, "/" twice, ";" twice, 0x82181158..0x821811D8).
    "src/SDKs/EATech/rwcore/filesys/": ["/Os", "/GF-"],
    "src/SDKs/Realmc/": ["/Os", "/GF-"],
    "vendor/lua/": ["/Od", "/Oi-"],
    "vendor/renderware/src/rw/audio/": ["/Os", "/GF-"],
    # /GF-: every rwcollision unit keeps its own copy of the resource lane names ("main memory" .. "disposable uninitialized") inside its
    # constants: 0x821800F8, 0x821801B8, 0x82180260, 0x82180314, ... 0x8218096C (FindFaceEdgePrism 0x82BB83A8 reads across that one).
    # Pooled literals would stand once.
    "src/vendor/renderware/collision/": ["/Os", "/GF-"],
    "src/vendor/renderware/collision/gamerange/": ["/Ot"],
    "vendor/renderware/src/": ["/Os"],
    # ARTIST Formatter::Format loads the comma at 0x82BBC160 and uses +4/+8
    # for the line format and newline at 0x82BBC260 and 0x82BBC418.
    "vendor/renderware/src/rw/core/": ["/GF-"],
    "src/SDKs/Packages/MassiveAd/": ["/Os", "/Oi-"],
    "src/SDKs/Packages/Lion/": ["/DXM_NO_MISALIGNED_VECTOR_ACCESS"],
    # The mixer is built with exception handling: CreateMainMainMap 0x82B45868 and AllocateDMixIOArrays 0x82B49750 keep a
    # frame pointer (addi r31,r1,-0x80 at 0x82B45870, addi r31,r1,-0xd0 at 0x82B49758) and their handler data sits in the
    # two words before each entry.
    "src/SDKs/EATech/include/NFSMix/": ["/EHsc"],
    "src/SDKs/EATech/include/Nicotine/": ["/EHsc"],    # CreateInstance 0x82B44AD0: funclets 0x82B44BE4 / 0x82B44C14
    "src/SDKs/EATech/include/snd/": ["/Os", "/GF-"],
    # Apt (the runtime unity and its members): /GF- (no string pooling). ARTIST's Apt .rdata keeps a literal once per
    # use: "name" at 0x82143490 and 0x821434AC, "message" 0x82143488 / 0x821434A4, "toString" 0x82143498 / 0x82143A80,
    # "addListener" 0x8214330C / 0x82143928, and 87 repeated literals in 0x82142800..0x82145000 (the member names
    # _root, _parent, onRollOut ... each twice); AptDisplayList::instantiateCharacter reaches its two "" at 0x82143A3D
    # and 0x82143A3E from one base (0x82B06434 addi r4,r29,-1). Over the 135 Apt objects (the unity and every standalone
    # member) the entry gains AptError::objectMemberSet 0x82AFB128 (256 B) and
    # AptActionInterpreter::_FunctionAptActionTargetPath 0x82B09050 (356 B) and loses no exact function (sdk round 68).
    # /Os: about 400 Apt functions compare into cr0, as this table's other /Os libraries do, and with it the 161 per-function
    # `#pragma optimize("s")` lines the sources carried leave the same functions exact, so they are gone (2026-12-24: 40 functions
    # become exact in the runtime unity; the 29 that were tuned to /O2 are rewritten).
    "src/SDKs/EATech/Apt/": ["/Os", "/GF-"],
    "src/SDKs/EATech/include/Apt/": ["/Os", "/GF-"],
}


# Folders ARTIST holds as objects of another release of the compiler: source folder prefix -> the version cl reports.
# src/SDKs/Packages/MassiveAd/: cl 14.00.2909 (XDK 2.0.2920). The Rich header of ARTIST's PE counts 38 C++ objects of build 2909
#   among 602 of build 6502, and the folder has 38 sources. With 2909 and the same flags 52 more of its functions are exact
#   (14,040 B) and none leaves; e.g. the loop tests on cr0 (`cmplwi r11,0`) where 6502 writes cr6. In 420 sources of the other
#   libraries 2909 loses 1,059 exact functions and gains two, so no other folder was built with it.
# src/SDKs/EATech/include/NFSMix/ and Nicotine/: cl 14.00.6251 (XDK 2.0.6274; the header counts 22 C++ objects of that build). ARTIST
#   divides by a constant with `mulhw` (GetQ15FromHundredthsdB 0x82B44ED0, GetPitchMultFromCents 0x82B44F30), where 6502 writes
#   `divw` under every switch. With 6251 the first is exact, the second goes from 40 to 95, and none of the 124 exact ones leaves.
# Only the compiler is the other release's. The headers stay the main XDK's: the results are the same with 2920's own, and
# NFSLiveLink.cpp includes rw/math, which needs the newer ones.
PATH_COMPILERS = {
    "src/SDKs/Packages/MassiveAd/": "14.00.2909",
    "src/SDKs/EATech/include/NFSMix/": "14.00.6251",
    "src/SDKs/EATech/include/Nicotine/": "14.00.6251",
}


def compiler_version(sdk):
    """The version the XDK's cl.exe reports, or None."""
    try:
        banner = subprocess.run([str(sdk / "bin/win32/cl.exe")], capture_output=True, text=True, errors="replace",
                                stdin=subprocess.DEVNULL, creationflags=subprocess.CREATE_NO_WINDOW)
    except OSError:
        return None
    found = re.search(r"Version (\S+) for PowerPC", banner.stdout + banner.stderr)
    return found.group(1) if found else None


def find_other_sdk(version):
    """The root of the XDK whose compiler is VERSION: BRN_XDK_<build>, else [x360].xdk_<build> of the nearest
    build.config.toml above the tree. None when this machine has none."""
    build = version.rsplit(".", 1)[1]
    roots = [os.environ.get("BRN_XDK_" + build)]
    for folder in ROOT.parents:
        config = folder / "build.config.toml"
        if config.is_file():
            roots.append(tomllib.loads(config.read_text(encoding="utf-8")).get("x360", {}).get("xdk_" + build))
            break
    for root in roots:
        if root and compiler_version(Path(root)) == version:
            return Path(root).resolve()
    return None


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sdk", type=Path, help="XDK root containing bin/win32/cl.exe; defaults to XEDK")
    selection = parser.add_mutually_exclusive_group()
    selection.add_argument("--source", action="append", help="Repository-relative .cpp/.c path; repeat to compile several")
    selection.add_argument("--all", action="store_true", help="Compile all tracked game and reconstructed middleware sources")
    parser.add_argument("--out", type=Path, default=ROOT / "build/x360/objects")
    parser.add_argument("--compiler-arg", action="append", default=[])
    parser.add_argument("--timeout", type=int, default=60, help="Seconds per translation unit")
    parser.add_argument("--jobs", type=int, default=1, help="Concurrent compiler processes")
    parser.add_argument("--quiet", action="store_true", help="Print progress totals instead of per-file diagnostics")
    args = parser.parse_args()
    if os.name != "nt":
        parser.error("The SDK's Windows compiler must run on Windows")
    if args.timeout <= 0:
        parser.error("--timeout must be positive")
    if args.jobs <= 0:
        parser.error("--jobs must be positive")

    sdk = args.sdk or (Path(os.environ["XEDK"]) if os.environ.get("XEDK") else None)
    if sdk is None:
        parser.error("Pass --sdk or set XEDK to the extracted SDK root")
    sdk = sdk.resolve()
    compiler = sdk / "bin/win32/cl.exe"
    if not compiler.is_file() or not (sdk / "include/xbox/xtl.h").is_file():
        parser.error("SDK must contain bin/win32/cl.exe and include/xbox/xtl.h")

    names = args.source or DEFAULT_SOURCES
    if args.all:
        names = subprocess.check_output(
            ["git", "ls-files", "*.cpp", "*.c"], cwd=ROOT, text=True).splitlines()
        names = [name for name in names if name.startswith(("src/", "vendor/"))
                 and not any(part.lower() == "pc" for part in Path(name).parts)]
        # PS3-named paths can contain ARTIST functions attributed through DecFIGS.
        # Compile them too; filenames alone are not platform evidence.
    sources = []
    for name in dict.fromkeys(names):
        source = (ROOT / name).resolve()
        try:
            relative = source.relative_to(ROOT)
        except ValueError:
            parser.error("Sources must be inside this repository")
        if any(part.lower() == "pc" for part in relative.parts):
            parser.error("PC sources are excluded from this branch")
        if source.suffix.lower() not in (".cpp", ".c") or not source.is_file():
            parser.error("Source does not exist or is not C/C++: " + name)
        sources.append(relative)

    output = (ROOT / args.out).resolve()
    output.mkdir(parents=True, exist_ok=True)
    # Child tools stay unattended; no installation, registry or global env changes.
    ctypes.windll.kernel32.SetErrorMode(0x0001 | 0x0002 | 0x8000)
    env = dict(os.environ)
    env["XEDK"] = str(sdk)
    env["PATH"] = str(sdk / "bin/win32") + os.pathsep + str(Path(os.environ["SystemRoot"]) / "System32")
    env["INCLUDE"] = str(sdk / "include/xbox")
    env["LIB"] = str(sdk / "lib/xbox")
    for name in ("CL", "_CL_", "LINK", "_LINK_"):
        env.pop(name, None)
    includes = [ROOT / name for name in INCLUDES if (ROOT / name).is_dir()]
    tail = ["/I" + str(path) for path in includes + [sdk / "include/xbox"]] + args.compiler_arg
    # {folder prefix: (compiler, environment)} of the folders with a compiler of their own.
    others = {}
    for prefix, version in PATH_COMPILERS.items():
        if not any(source.as_posix().startswith(prefix) for source in sources):
            continue
        root = find_other_sdk(version)
        if root is None:
            print("NOTE: %s was built with cl %s, which this machine lacks (set [x360].xdk_%s in build.config.toml); using %s, so "
                  "some of its functions will not match" % (prefix, version, version.rsplit(".", 1)[1], sdk), file=sys.stderr, flush=True)
            continue
        own = dict(env, PATH=str(root / "bin/win32") + os.pathsep + str(Path(os.environ["SystemRoot"]) / "System32"))
        others[prefix] = (root / "bin/win32/cl.exe", own)
    report = {"stage": "compile-only", "state": "running", "target": "xbox360-ppc-be",
              "sdk": str(sdk), "requested": len(sources), "results": []}
    report_path = output / "compile-results.json"

    def compile_source(source):
        key = source.stem + "-" + hashlib.sha256(source.as_posix().lower().encode()).hexdigest()[:8]
        obj, listing, log = (output / (key + ext) for ext in (".obj", ".asm", ".log"))
        obj.unlink(missing_ok=True)
        listing.unlink(missing_ok=True)
        extra = [flag for prefix, folder_flags in PATH_FLAGS.items()
                 if source.as_posix().startswith(prefix) for flag in folder_flags]
        cl, environment = next((other for prefix, other in others.items() if source.as_posix().startswith(prefix)), (compiler, env))
        command = [str(cl)] + FLAGS + extra + tail + ["/Fo" + str(obj), "/Fa" + str(listing), str(source)]
        try:
            result = subprocess.run(command, cwd=ROOT, env=environment, stdin=subprocess.DEVNULL,
                                    capture_output=True, text=True, errors="replace",
                                    timeout=args.timeout, creationflags=subprocess.CREATE_NO_WINDOW)
            returncode, diagnostics = result.returncode, result.stdout + result.stderr
        except subprocess.TimeoutExpired as error:
            returncode = -1
            diagnostics = "Compiler timed out after %d seconds\n" % args.timeout
            for text in (error.stdout, error.stderr):
                if text:
                    diagnostics += text.decode(errors="replace") if isinstance(text, bytes) else text
        machine = struct.unpack("<H", obj.read_bytes()[:2])[0] if obj.is_file() and obj.stat().st_size >= 2 else None
        passed = returncode == 0 and machine == 0x01F2 and listing.is_file()
        if returncode == 0 and not passed:
            diagnostics += "Expected a PowerPC big-endian COFF object (machine 0x01F2) and assembly listing\n"
        log.write_text(diagnostics, encoding="utf-8")
        return {"source": source.as_posix(), "passed": passed,
                "returncode": returncode, "machine": machine,
                "object": str(obj), "assembly": str(listing), "log": str(log),
                "command": command}, diagnostics

    def save_report():
        report["passed"] = sum(row["passed"] for row in report["results"])
        report["failed"] = len(report["results"]) - report["passed"]
        temporary = report_path.with_suffix(".json.tmp")
        temporary.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
        temporary.replace(report_path)

    save_report()
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        for row, diagnostics in pool.map(compile_source, sources):
            report["results"].append(row)
            if not args.quiet:
                print(("PASS " if row["passed"] else "FAIL ") + row["source"], flush=True)
                if not row["passed"]:
                    print("\n".join(diagnostics.splitlines()[:14]), flush=True)
            if len(report["results"]) % 100 == 0:
                save_report()
                print("%d/%d compiled: %d passed, %d failed" %
                      (len(report["results"]), len(sources), report["passed"], report["failed"]), flush=True)
    report["state"] = "complete"
    save_report()
    print("Native objects: %d passed, %d failed; %s" % (report["passed"], report["failed"], report_path))
    return 0 if report["failed"] == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
