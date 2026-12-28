"""Verify a native PE against an unencrypted BASIC XEX. Never writes an image."""
import argparse
import hashlib
import json
import re
import struct
from pathlib import Path

import pefile

TITLE_ID = 0x45410806
MAX_IMAGE = 512 * 1024 * 1024
# ARTIST's single XEX_RESOURCE_INFO entry, 0x832C0000..0x8335B351.
# The linked program can move. The title's read-only XDBF must stay byte-exact.
SPA_SIZE = 0x9B352
SPA_SHA256 = '57b6fbdabee350e03a44b5510086f76097f3e80ae6192292f66ec8889bcd73c9'


def sha(data):
    return hashlib.sha256(data).hexdigest()


def require(condition, message):
    if not condition:
        raise ValueError(message)


def u32(data, off):
    require(0 <= off <= len(data) - 4, 'truncated u32')
    return struct.unpack_from('>I', data, off)[0]


def verify_thread_startup(image, base, map_lines, data_sec, text_sec):
    """Resolve CRT symbols from this link and read their order from the mapped XEX."""
    # ARTIST _cinit (0x829346B4) walks __xc_a..__xc_z in ascending order.
    # Slots 0x82CD0014..1C must be ready when 0x82CD2FC4 calls GetThreadId.
    symbols = {
        '__xc_a': '__xc_a',
        '__xc_z': '__xc_z',
        '??__EgThreadHandleTable@?A0x@@YAXXZ': 'gThreadHandleTable',
        '??__EsTLSAlloc@Thread@EA@@YAXXZ': 'sTLSAlloc',
        '??__EnLastProcessor@Thread@EA@@YAXXZ': 'nLastProcessor',
        '??__E?_mUThreadId@BaseResourcePtr@CgsResource@@1PAXA@@YAXXZ': '_mUThreadId',
    }
    addresses = {}
    for line in map_lines:
        fields = line.split()
        if len(fields) < 3 or ':' not in fields[0]:
            continue
        # MSVC puts a translation-unit discriminator in anonymous namespaces.
        symbol = re.sub(r'\?A0x[0-9a-fA-F]+@', '?A0x@', fields[1])
        if symbol in symbols:
            name = symbols[symbol]
            require(name not in addresses, f'duplicate CRT symbol {name}')
            addresses[name] = int(fields[2], 16)
    for name in symbols.values():
        require(name in addresses, f'missing CRT symbol {name}')

    start = addresses.pop('__xc_a') - base
    end = addresses.pop('__xc_z') - base
    require(data_sec and data_sec[1] <= start < end <= data_sec[1] + data_sec[2] - 4
            and start % 4 == end % 4 == 0, 'invalid CRT table bounds')
    require(u32(image, start) == u32(image, end) == 0, 'invalid CRT sentinels')
    table = [u32(image, off) for off in range(start + 4, end, 4)]
    slots = {}
    for name, address in addresses.items():
        require(text_sec[1] <= address - base < text_sec[1] + text_sec[2] and address % 4 == 0,
                f'CRT initializer outside .text: {name}')
        require(table.count(address) == 1, f'expected exactly one CRT registration for {name}')
        slots[name] = table.index(address) + 1
    require([slots['gThreadHandleTable'], slots['sTLSAlloc'], slots['nLastProcessor']] == [1, 2, 3]
            and slots['_mUThreadId'] > 3, f'EAThread CRT order differs from ARTIST: {slots}')
    return slots


def map_functions(map_lines):
    functions = []
    for line in map_lines:
        fields = line.split()
        if len(fields) >= 4 and fields[3] == 'f' and ':' in fields[0]:
            functions.append((fields[1], int(fields[2], 16)))
    return functions


def verify_buffer_read(image, base, functions, text_sec, caller, accessor, count=1):
    """Resolve the actual bl targets. The const and mutable getters demangle to the same name."""
    starts = {a for name, a in functions if name.startswith(caller)}
    targets = {a for name, a in functions if name.startswith(accessor)}
    readers = {a for name, a in functions if name.startswith(accessor + 'QBAPBV')}
    require(len(starts) == len(readers) == 1, f'missing or ambiguous {caller} or const {accessor}')
    start = starts.pop()
    reader = readers.pop()
    limit = base + text_sec[1] + text_sec[2]
    end = min((a for _, a in functions if a > start), default=limit)
    require(base + text_sec[1] <= start < end <= limit, f'invalid {caller} extent')
    calls = []
    for pc in range(start, end, 4):
        instruction = u32(image, pc - base)
        if instruction & 0xFC000003 == 0x48000001:  # bl, signed 26-bit relative displacement
            target = pc + ((instruction & 0x03FFFFFC) ^ 0x02000000) - 0x02000000
            if target in targets:
                calls.append((pc, target))
    actual = ', '.join(f'{pc:#x} -> {target:#x}' for pc, target in calls) or 'no call'
    require(len(calls) == count and all(target == reader for _, target in calls),
            f'{caller} expected {count} const {accessor} calls to {reader:#x}, got {actual}')
    return [{'call': hex(pc), 'reader': hex(target)} for pc, target in calls]


def verify_locked_buffers(image, base, functions, text_sec):
    args = image, base, functions, text_sec
    return {
        # ARTIST 0x823F01AC -> 0x823B9798 (the writer at 0x8231D560 asserts at line 269).
        'game_prepare_resource_read': verify_buffer_read(
            *args, '?GamePrepare@BrnGameModule@BrnGame@@',
            '?GetResourceRequestInterface@OutputBuffer@GameStateModuleIO@BrnGameState@@')[0],
        # ARTIST 0x828C7720 and 0x828C77D8 -> 0x828AF270 for the first and next events.
        'frustum_query_reads': verify_buffer_read(
            *args, '?ProcessFrustumTestJobRequests@SceneManagerModule@CgsSceneManager@@',
            '?GetCoarseQueryQueue@InputBuffer_Query@SceneManagerIO@CgsSceneManager@@', 2),
        # ARTIST 0x828D5F4C -> 0x828B0890 when printing the culler's contact count.
        'contact_count_read': verify_buffer_read(
            *args, '?UpdateContactGeneration@SceneManagerModule@CgsSceneManager@@',
            '?GetContactQueue@OutputBuffer@OverlapCullingIO@CgsSceneManager@@')[0],
    }


def verify_colour_cube(image, base, map_lines, rdata, text):
    """Check the handlers the resource loader will actually dispatch, including folded bodies."""
    symbol = '??_7RwColourCubeResourceType@CgsResource@@6B@'
    tables = []
    for line in map_lines:
        if symbol in line:
            fields = line.split()
            if len(fields) >= 3 and fields[1] == symbol:
                tables.append(int(fields[2], 16))
    require(len(tables) == 1, 'missing or ambiguous colour cube vtable')
    table = tables[0] - base
    require(rdata[1] <= table and table + 0x14 <= rdata[1] + rdata[2] and table % 4 == 0,
            'colour cube vtable outside .rdata')

    # ARTIST 0x820A1460. Slots +0x0C and +0x10 point to 0x8267DF70 and
    # 0x8267DF60, both folded with other resource types. They load m_pixels
    # at +4, subtract/add the base in r4 and store the result back at +4.
    result = {'vtable': hex(tables[0])}
    for name, slot, operation in [('FixDown', 0x0C, 0x7D645850), ('FixUp', 0x10, 0x7D6B2214)]:
        target = u32(image, table + slot)
        off = target - base
        require(text[1] <= off and off + 16 <= text[1] + text[2] and off % 4 == 0,
                f'colour cube {name} outside .text')
        require(struct.unpack_from('>4I', image, off) == (0x81640004, operation, 0x91640004, 0x4E800020),
                f'colour cube {name} at {target:#x} does not relocate the pixel pointer as ARTIST does')
        result[name] = hex(target)
    return result


def export_table(pe, pe_data, xex, sec, base, expected, image, text_sec):
    """The range of the XEX export table, checked against the PE's export directory; None when the PE exports nothing.

    imagexex writes the table (security info +0x160 points to it) into the space the linker reserves in .text (its size, then zeros): an 11-word header, then one
    image offset per ordinal. ARTIST carries one at 0x82C76DFC with 490 ordinals."""
    address, entry = u32(xex, sec + 0x160), pe.OPTIONAL_HEADER.DATA_DIRECTORY[0]
    require(bool(address) == bool(entry.VirtualAddress), 'export table in only one of the PE and the XEX')
    if not address:
        return None
    off = pe.get_offset_from_rva(entry.VirtualAddress)
    first, count = struct.unpack_from('<II', pe_data, off + 16)
    functions = pe.get_offset_from_rva(struct.unpack_from('<I', pe_data, off + 28)[0])
    start, end = address - base, address - base + 44 + 4 * count
    require(count > 0 and text_sec[1] <= start and end <= text_sec[1] + text_sec[2], 'export table outside .text')
    require(struct.unpack_from('<I', expected, start)[0] == end - start and not any(expected[start + 4:end]),
            'export table does not fill the space the linker reserved')
    require(struct.unpack_from('>11I', image, start) ==
            (0x48000000, 0x00485645, 0x48000000, 0, 0, 0, 0, 0, base >> 16, count, first), 'bad export table header')
    require(struct.unpack_from(f'>{count}I', image, start + 44) ==
            struct.unpack_from(f'<{count}I', pe_data, functions), 'exported address mismatch')
    return start, end, count


def read_title(xex):
    """Map the unencrypted BASIC blocks of a local title, including zero-filled gaps."""
    require(xex[:4] == b'XEX2', 'not XEX2')
    image_offset, sec, count = u32(xex, 8), u32(xex, 16), u32(xex, 20)
    require(count <= 1024 and 24 + count * 8 <= sec and sec + 0x184 <= image_offset <= len(xex),
            'invalid XEX header bounds')
    pairs = list(struct.iter_unpack('>II', xex[24:24 + count * 8]))
    headers = dict(pairs)
    require(len(headers) == len(pairs), 'duplicate optional headers')
    require(all(k in headers for k in (0x3ff, 0x10100, 0x10201, 0x103ff, 0x40006)), 'missing required header')
    eid = headers[0x40006]
    require(eid + 24 <= image_offset and u32(xex, eid + 12) == TITLE_ID, 'execution title ID mismatch')
    image_size = u32(xex, sec + 4)
    require(0 < image_size <= MAX_IMAGE and 0 < image_offset <= len(xex), 'invalid XEX image size')
    f = headers[0x3ff]
    format_size = u32(xex, f)
    require(format_size >= 8 and (format_size - 8) % 8 == 0 and f + format_size <= image_offset, 'invalid format info')
    enc, comp = struct.unpack_from('>HH', xex, f + 4)
    require((enc, comp) == (0, 1), 'requires unencrypted BASIC format')
    blocks = list(struct.iter_unpack('>II', xex[f + 8:f + format_size]))
    image = bytearray()
    pos = image_offset
    for data_size, zero_size in blocks:
        require(pos + data_size <= len(xex) and len(image) + data_size + zero_size <= image_size, 'block out of bounds')
        image.extend(xex[pos:pos + data_size])
        image.extend(bytes(zero_size))
        pos += data_size
    require(pos == len(xex), 'unconsumed XEX data')
    reconstructed = len(image)
    image.extend(bytes(image_size - len(image)))
    return image, headers, blocks, reconstructed


def title_resource(xex, image, headers):
    """Validate the title database independently of the PE, using its own XEX directory."""
    require(0x2ff in headers, 'missing ARTIST title database (45410806)')
    table = headers[0x2ff]
    sec = u32(xex, 16)
    count = u32(xex, sec + 0x180)
    require(sec + 0x184 + count * 24 <= table and table + 20 <= u32(xex, 8),
            'invalid resource or page table bounds')
    size, name, va, length = struct.unpack_from('>I8sII', xex, table)
    require(size == 20 and name == f'{TITLE_ID:08X}'.encode('ascii'), 'unexpected XEX resource directory')
    start = va - headers[0x10201]
    require(length == SPA_SIZE and start >= 0 and start % 65536 == 0
            and ((start + length + 65535) & ~65535) == len(image), 'invalid title resource extent')
    end = 0
    for i in range(count):
        desc = u32(xex, sec + 0x184 + i * 24)
        end += (desc >> 4) * 65536
        if end > start:
            require(desc & 15 == 3, 'title database must be read-only')
    require(end == len(image), 'incomplete XEX page coverage')
    data = image[start:start + length]
    require(data[:4] == b'XDBF' and sha(data) == SPA_SHA256, 'unexpected ARTIST title database')
    return start, data


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--pe', type=Path, required=True)
    cli.add_argument('--map', type=Path, required=True)
    cli.add_argument('--xex', type=Path, required=True)
    cli.add_argument('--output', type=Path, required=True)
    cli.add_argument('--require-title-resource', action='store_true')
    args = cli.parse_args()
    require(not args.output.exists(), 'output already exists')
    require(args.output.resolve() not in {p.resolve() for p in (args.pe, args.map, args.xex)}, 'output is input')
    pe_data, map_data, xex = (p.read_bytes() for p in (args.pe, args.map, args.xex))
    pe = pefile.PE(data=pe_data, fast_load=True)
    image, headers, blocks, reconstructed = read_title(xex)
    image_size, sec = len(image), u32(xex, 16)
    base = pe.OPTIONAL_HEADER.ImageBase
    entry = base + pe.OPTIONAL_HEADER.AddressOfEntryPoint
    require(headers[0x10201] == base and headers[0x10100] == entry, 'base/entry mismatch')

    expected = bytearray(image_size)
    program_size = image_size
    resource = None
    if args.require_title_resource or 0x2ff in headers:
        program_size, spa = title_resource(xex, image, headers)
        # ImageXEX strips the linker's trailing PE sections and puts the SPA at
        # the former .edata RVA. Never let the resource displace program bytes.
        require(program_size == pe.OPTIONAL_HEADER.DATA_DIRECTORY[0].VirtualAddress,
                'title resource does not follow the linked program')
        expected[program_size:program_size + len(spa)] = spa
        resource = {'name': f'{TITLE_ID:08X}', 'address': hex(base + program_size),
                    'size': len(spa), 'sha256': sha(spa), 'memory': 'RO'}
    header_size = pe.OPTIONAL_HEADER.SizeOfHeaders
    require(0 < header_size <= min(program_size, len(pe_data)), 'invalid PE headers size')
    expected[:header_size] = pe_data[:header_size]
    occupied = [(0, header_size, 'headers')]
    sections = []
    excluded = []
    for s in pe.sections:
        name = s.Name.rstrip(b'\0').decode('ascii', 'replace')
        va, size = s.VirtualAddress, s.Misc_VirtualSize
        if va >= program_size:
            require(name in ('.edata', '.idata', '.XBLD', '.reloc'), 'unexpected excluded PE section')
            excluded.append(name)
            continue
        require(size <= program_size - va, 'PE section exceeds XEX program')
        require(all(va + size <= a or va >= b for a, b, _ in occupied), 'overlapping PE sections')
        rawsize = min(size, s.SizeOfRawData)
        require(s.PointerToRawData + rawsize <= len(pe_data), 'truncated PE section')
        expected[va:va + rawsize] = pe_data[s.PointerToRawData:s.PointerToRawData + rawsize]
        occupied.append((va, va + size, name))
        sections.append((name, va, size))

    rx = re.compile(r'^\s*([0-9a-fA-F]{4}):([0-9a-fA-F]{8})\s+([0-9a-fA-F]+)H\s+(\S+)\s+(DATA|CODE)\s*$')
    rows = {}
    map_lines = map_data.decode(errors='replace').splitlines()
    for line in map_lines:
        m = rx.match(line)
        if m and m[4] in ('.idata$5', '.xidata'):
            require(m[4] not in rows, 'duplicate map range')
            rows[m[4]] = (int(m[1], 16), int(m[2], 16), int(m[3], 16), m[5])
    require(set(rows) == {'.idata$5', '.xidata'}, 'missing import ranges')
    data_sec, text_sec = (next((s for s in sections if s[0] == name), None) for name in ('.rdata', '.text'))
    require(data_sec is not None and text_sec is not None, 'missing PE rdata/text')
    di, do, dl, dc = rows['.idata$5']
    ti, to, tl, tc = rows['.xidata']
    require(di == 1 and ti == 3 and dc == 'DATA' and tc == 'CODE', 'unexpected map section index')
    require(do + dl <= data_sec[2] and to + tl <= text_sec[2] and dl % 4 == 0 and tl % 16 == 0, 'invalid import ranges')
    ds, ts = data_sec[1] + do, text_sec[1] + to
    require(dl > 0 and tl > 0, 'empty import range')
    mask = bytearray(image_size)
    mask[ds:ds + dl] = b'\1' * dl
    mask[ts:ts + tl] = b'\1' * tl
    exports = export_table(pe, pe_data, xex, sec, base, expected, image, text_sec)
    if exports:
        expected[exports[0]:exports[1]] = image[exports[0]:exports[1]]
    differences = [0, 0, 0]
    for i, (a, b) in enumerate(zip(expected, image)):
        if a != b:
            differences[0 if ds <= i < ds + dl else 1 if ts <= i < ts + tl else 2] += 1
    require(differences[2] == 0, 'mapped bytes differ outside import ranges')
    writable = next((s for s in sections if s[0] == '.data'), None)
    startup = verify_thread_startup(image, base, map_lines, writable, text_sec)
    buffer_reads = verify_locked_buffers(image, base, map_functions(map_lines), text_sec)
    colour_cube = verify_colour_cube(image, base, map_lines, data_sec, text_sec)
    imp = headers[0x103ff]
    import_size, strings_size, libraries = u32(xex, imp), u32(xex, imp + 4), u32(xex, imp + 8)
    require(imp + import_size <= len(xex) and strings_size <= import_size - 12 and libraries > 0, 'bad import metadata')
    for off in range(0, dl, 4):
        old = struct.unpack_from('<I', expected, ds + off)[0]
        new = u32(image, ds + off)
        require((old == new == 0) or
                (old & 0x80000000 and old & 0xffff == new & 0xffff and new >> 16 < libraries),
                'import slot ordinal mismatch')
    for off in range(0, tl, 16):
        old = struct.unpack_from('>IIII', expected, ts + off)
        new = struct.unpack_from('>IIII', image, ts + off)
        require(old[0] >> 16 == 0x3d60 and old[1] >> 16 == 0x816b, 'unexpected original thunk')
        low = struct.unpack('>h', struct.pack('>H', old[1] & 0xffff))[0]
        target = ((old[0] & 0xffff) << 16) + low - base
        require(ds <= target <= ds + dl - 4 and (target - ds) % 4 == 0, 'thunk target outside IAT')
        require(new[0] >> 24 == 1 and new[1] >> 24 == 2 and
                new[0] & 0xffffff == new[1] & 0xffffff == u32(image, target) and
                old[2:] == new[2:], 'import thunk marker mismatch')
    report = {'status': 'pass', 'pe_sha256': sha(pe_data), 'map_sha256': sha(map_data), 'xex_sha256': sha(xex),
              'image_base': hex(base), 'entrypoint': hex(entry), 'title_id': hex(TITLE_ID),
              'image_size': image_size, 'reconstructed_size_before_zero_extension': reconstructed,
              'basic_blocks': [{'data': a, 'zero_fill': b} for a, b in blocks],
              'import_slot_bytes': dl, 'import_thunks_verified': tl // 16, 'import_library_count': libraries,
              'different_bytes': {'.idata$5': differences[0], '.xidata': differences[1], 'outside_import_ranges': differences[2]},
              'exports_verified': exports[2] if exports else 0,
              'thread_startup_slots': startup,
              **buffer_reads,
              'colour_cube': colour_cube,
              'title_resource': resource,
              'sections_outside_image': excluded,
              'scope': 'Static mapped image with validated import metadata; no loader execution'}
    with args.output.open('x', encoding='utf-8') as out:
        json.dump(report, out, indent=2)
        out.write('\n')
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
