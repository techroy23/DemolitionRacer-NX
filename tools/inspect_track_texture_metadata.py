"""Bounded, read-only LEVEL1 texture metadata; never exports pixels or packets.

Inputs may be loose files or selected DD.DAT members. Output is numeric metadata,
not AF certification: UV containment cannot establish track/material provenance,
authored addressing, gutters, opaque mip footprints, or validated depth sidecars.
"""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import re
import struct

ROOT = Path(__file__).resolve().parents[1]
OUTPUT_ROOT = ROOT / '_build/evidence/track-af-integration/metadata'
MAX_MEMBER = 1024 * 1024
MAX_ARCHIVE = 64 * 1024 * 1024
MAX_CAPTURE = 16 * 1024 * 1024
MAX_RECORDS = 262144
MAX_PACKETS = 32768
MAX_REGIONS = 512
CATALOG_SIZE = 20480
MEMBERS = {'level': 'LEVEL1/LEVEL.DAT', 'static': 'STATIC/STATIC.DAT',
           'stream_vrm': 'LEVEL1/STREAM.VRM', 'static_vrm': 'STATIC/STATIC.VRM'}


def bounded_size(blob, maximum=MAX_MEMBER):
    if not blob or len(blob) > maximum:
        raise ValueError('empty or oversized input')


def parse_directory(blob):
    """Original loader count + relative offsets, before guest relocation."""
    bounded_size(blob)
    if len(blob) < 4:
        raise ValueError('truncated directory count')
    count = struct.unpack_from('<I', blob)[0]
    if not 1 <= count <= 256 or 4 + count * 4 > len(blob):
        raise ValueError('truncated or excessive directory')
    offsets = list(struct.unpack_from('<' + 'I' * count, blob, 4))
    if (offsets[0] < 4 + count * 4 or offsets[-1] > len(blob)
            or any(left >= right for left, right in zip(offsets, offsets[1:]))):
        raise ValueError('directory header overlap, alias, reversal or outside offset')
    return list(zip(offsets, offsets[1:] + [len(blob)]))


def intersects(a, b):
    return a[0] < b[0] + b[2] and b[0] < a[0] + a[2] and a[1] < b[1] + b[3] and b[1] < a[1] + a[3]


def parse_named_records(blob):
    """Only the STATIC.DAT first section installed by sub_80039A4C.

    Zero dimensions are unsafe, not silently treated as 256. Name bytes are
    consumed to find duplicate lookup identities, never included in the result.
    """
    bounded_size(blob)
    rows, names = [], {}
    for offset in range(0, len(blob), 26):
        if not blob[offset]:
            break
        if offset + 26 > len(blob) or len(rows) >= MAX_REGIONS:
            raise ValueError('truncated or excessive named texture records')
        name = blob[offset:offset + 8].split(b'\0', 1)[0].upper()
        if not name or any(c < 33 or c > 126 for c in name):
            raise ValueError('invalid named texture identity')
        duplicate = names.get(name)
        names[name] = len(rows)
        page, clut = struct.unpack_from('<HH', blob, offset + 8)
        width, height, u, v = blob[offset + 22:offset + 26]
        mode = (page >> 7) & 3
        hazards = []
        if duplicate is not None:
            hazards.append('duplicate-lookup-name')
            if 'duplicate-lookup-name' not in rows[duplicate]['hazards']:
                rows[duplicate]['hazards'].append('duplicate-lookup-name')
        if not width or not height:
            hazards.append('zero-dimension')
        if u + width > 256 or v + height > 256:
            hazards.append('uv-wrap')
        if mode == 3:
            hazards.append('reserved-depth')
        packing = (4, 2, 1, 1)[mode]
        x, y = (page & 15) * 64 + u // packing, (page & 16) * 16 + v
        words = (u + width + packing - 1) // packing - u // packing
        rectangle = [x, y, words, height]
        if x + words > 1024 or y + height > 512:
            hazards.append('source-wrap')
        rows.append({'record_index': len(rows), 'record_offset': offset,
                     'tpage': page, 'texture_source_key': page & 0x19f, 'clut': clut,
                     'dimensions': [width, height], 'uv_origin': [u, v],
                     'source_rectangle_words': rectangle,
                     'clut_rectangle_words': [(clut & 63) * 16, (clut >> 6) & 511,
                                              16 if mode == 0 else 256 if mode == 1 else 0, 1],
                     'hazards': hazards, 'addressing_proved': False})
    else:
        raise ValueError('named table lacks sentinel')
    for index, row in enumerate(rows):
        if any(h not in ('source-overlap', 'duplicate-lookup-name') for h in row['hazards']):
            continue
        for other in rows[index + 1:]:
            if other['dimensions'][0] and other['dimensions'][1] and intersects(
                    row['source_rectangle_words'], other['source_rectangle_words']):
                if 'source-overlap' not in row['hazards']:
                    row['hazards'].append('source-overlap')
                if 'source-overlap' not in other['hazards']:
                    other['hazards'].append('source-overlap')
    return rows


def unique_region(rows, page, clut, uv):
    """Numeric containment only; never promote this return value to AF eligibility."""
    matches = []
    for row in rows:
        if row['hazards'] or row['texture_source_key'] != page & 0x19f or row['clut'] != clut:
            continue
        u, v = row['uv_origin']
        w, h = row['dimensions']
        if uv and all(u <= x < u + w and v <= y < v + h for x, y in uv):
            matches.append(row['record_index'])
    return matches[0] if len(matches) == 1 else None


def parse_vrm(blob):
    """sub_80015238: two five-u32 descriptors; dimensions are VRAM halfwords."""
    bounded_size(blob)
    if len(blob) < 40:
        raise ValueError('truncated VRM header')
    rows, spans = [], []
    for index in range(2):
        x, y, w, h, offset = struct.unpack_from('<5I', blob, index * 20)
        end = offset + w * h * 2
        if (not w or not h or x + w > 1024 or y + h > 512 or offset < 40
                or offset & 1 or end > len(blob)):
            raise ValueError('zero, wrapping, truncated or invalid VRM descriptor')
        if any(offset < b and a < end for a, b in spans):
            raise ValueError('VRM payload aliases')
        spans.append((offset, end))
        rows.append({'descriptor': index, 'rectangle_words': [x, y, w, h],
                     'payload_offset': offset, 'payload_bytes': w * h * 2,
                     'logical_image_boundary': False})
    return rows


def parse_catalog(blob, archive_size):
    """Same 40-byte catalog/sector origin as prepare_assets.read_archive_catalog.

    Additionally reject overlapping extents; never extract any member to disk.
    """
    if len(blob) != CATALOG_SIZE or not CATALOG_SIZE <= archive_size <= MAX_ARCHIVE:
        raise ValueError('truncated or oversized archive')
    entries, names, spans = [], set(), []
    for raw, size, sector in struct.iter_unpack('<32sII', blob):
        if not raw[0]:
            return entries
        name, terminator, _ = raw.partition(b'\0')
        if not terminator or not re.fullmatch(rb'[A-Za-z0-9_-][A-Za-z0-9_.-]*(?:\\[A-Za-z0-9_-][A-Za-z0-9_.-]*)*', name):
            raise ValueError('invalid archive member name')
        name = name.decode('ascii').replace('\\', '/')
        offset = CATALOG_SIZE + sector * 2048
        end = offset + size
        if name.casefold() in names or end > archive_size or not size:
            raise ValueError('duplicate, empty or outside archive member')
        if any(offset < b and a < end for a, b in spans):
            raise ValueError('overlapping archive members')
        entries.append((name, offset, size))
        names.add(name.casefold())
        spans.append((offset, end))
    raise ValueError('archive catalog lacks sentinel')


def packet_window(words, window):
    """Walk supported GP0 spans, including E2 behind NOP/flush commands.

    Unknown/truncated command families destroy window knowledge, not silently
    preserve a previous OFF value. Never interpret copy coordinates as opcodes.
    """
    cursor = 1
    while cursor < len(words):
        op = words[cursor] >> 24
        if op in (0, 1) or 0xe1 <= op <= 0xe6:
            count = 1
            if op == 0xe2:
                window = words[cursor] & 0xfffff
        elif op == 2:
            count = 3
        elif 0x80 <= op <= 0x9f:
            count = 4
        elif 0x20 <= op <= 0x3f:
            vertices = 4 if op & 8 else 3
            count = 1 + vertices + (vertices if op & 4 else 0) + (vertices - 1 if op & 16 else 0)
        elif 0x60 <= op <= 0x7f:
            count = 2 + bool(op & 4) + (not (op & 24))
        else:
            return None
        if cursor + count > len(words):
            return None
        cursor += count
    return window


def inspect_capture(path, rows):
    """Read record metadata and standalone textured polygon fields; skip pixels.

    No projection/coverage evaluation, decompression, VRAM export or replay.
    Legacy DRRCAP1 has no source material or validated producer depth records.
    """
    size = path.stat().st_size
    if not 24 <= size <= MAX_CAPTURE:
        raise ValueError('capture size bound')
    types, opcodes, materials, candidates = Counter(), Counter(), Counter(), Counter()
    packets = opaque = unique = no_window = ots = current_packets = unknown_window = 0
    window = None
    done = in_ot = False
    with path.open('rb') as stream:
        if stream.read(24) != b'DRRCAP1\0' + struct.pack('<4I', 1, 24, 1024, 512):
            raise ValueError('unsupported capture header')
        while stream.tell() < size:
            header = stream.read(12)
            if len(header) != 12 or done or sum(types.values()) >= MAX_RECORDS:
                raise ValueError('truncated, excessive or post-END capture')
            kind, flag, length = struct.unpack('<3I', header)
            if length > 1048576 or length & 3 or stream.tell() + length > size:
                raise ValueError('truncated or excessive capture record')
            types[kind] += 1
            if kind not in (2, 6, 13, 18, 19, 16):
                stream.seek(length, 1)
                continue
            body = stream.read(length)
            if kind in (2, 13):
                if length not in (44, 52):
                    raise ValueError('invalid raster state record')
                window = struct.unpack_from('<I', body, 8)[0]
            elif kind == 18:
                if in_ot or length != 4:
                    raise ValueError('invalid OT begin')
                in_ot, current_packets = True, 0
                ots += 1
            elif kind == 19:
                if not in_ot or length != 4:
                    raise ValueError('invalid OT end')
                in_ot = False
            elif kind == 16:
                if in_ot:
                    raise ValueError('END within OT')
                done = True
            elif kind == 6:
                if not in_ot or flag or length < 8:
                    raise ValueError('invalid packet record')
                words = struct.unpack('<' + 'I' * (length // 4), body)
                if (words[0] >> 24) + 1 != len(words):
                    raise ValueError('packet/tag length mismatch')
                opcode = words[1] >> 24
                opcodes[opcode] += 1
                packets += 1
                current_packets += 1
                if packets > MAX_PACKETS or current_packets > 4096:
                    raise ValueError('packet budget exceeded')
                window = packet_window(words, window)
                base = opcode & ~1
                expected = {0x24: 8, 0x2c: 10, 0x34: 10, 0x3c: 13}
                if base not in expected or len(words) != expected[base]:
                    continue  # Semi/STP/unknown/multi-command packets cannot qualify.
                opaque += 1
                uv_indices = (3, 6, 9, 12) if opcode & 16 else (3, 5, 7, 9)
                arity = 4 if opcode & 8 else 3
                uv_words = [words[i] for i in uv_indices[:arity]]
                clut, page = uv_words[0] >> 16, uv_words[1] >> 16
                materials[(page & 0x19f, clut)] += 1
                if len(materials) > MAX_REGIONS:
                    raise ValueError('material summary budget exceeded')
                if window is None:
                    unknown_window += 1
                elif window == 0:
                    no_window += 1
                    match = unique_region(rows, page, clut, [(w & 255, w >> 8 & 255) for w in uv_words])
                    if match is not None:
                        unique += 1
                        candidates[match] += 1
    if not done or in_ot:
        raise ValueError('capture lacks complete END')
    return {'record_types': dict(sorted(types.items())), 'packet_opcodes': dict(sorted(opcodes.items())),
            'ordering_tables': ots, 'packet_records': packets, 'opaque_textured_packets': opaque,
            'known_no_window_opaque_packets': no_window, 'unknown_window_opaque_packets': unknown_window,
            'unique_numeric_region_packets': unique,
            'numeric_region_counts': dict(sorted(candidates.items())),
            'material_counts': [{'texture_source_key': p, 'clut': c, 'packets': n}
                                for (p, c), n in sorted(materials.items())],
            'proved_track_af_packets': 0, 'producer_material_depth_provenance': False,
            'cache_simulation': 'blocked-unproved-material-addressing-and-depth-provenance'}


def file_hash(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def inspect_inputs(args):
    output = args.output.resolve()
    if not output.is_relative_to(OUTPUT_ROOT.resolve()) or output == OUTPUT_ROOT.resolve() or output.exists():
        raise ValueError('output must be a NEW child of approved metadata evidence directory')
    paths = [args.archive] if args.archive else [getattr(args, key) for key in MEMBERS]
    if args.capture:
        paths.append(args.capture)
    limits = [MAX_ARCHIVE if args.archive else MAX_MEMBER] * (len(paths) - bool(args.capture))
    if args.capture:
        limits.append(MAX_CAPTURE)
    inputs = []
    for path, limit in zip(paths, limits):
        if not path.is_file() or not 0 < path.stat().st_size <= limit:
            raise ValueError('input size bound or missing input: ' + str(path))
        inputs.append({'path': str(path.resolve()), 'size': path.stat().st_size, 'sha256_before': file_hash(path)})
    selected, members = {}, []
    if args.archive:
        with args.archive.open('rb') as archive:
            catalog = parse_catalog(archive.read(CATALOG_SIZE), args.archive.stat().st_size)
            for key, member in MEMBERS.items():
                entries = [(offset, length) for name, offset, length in catalog if name == member]
                if len(entries) != 1 or entries[0][1] > MAX_MEMBER:
                    raise ValueError('missing or excessive selected archive member: ' + member)
                offset, length = entries[0]
                archive.seek(offset)
                selected[key] = archive.read(length)
                members.append({'member': member, 'offset': offset, 'size': length,
                                'sha256': hashlib.sha256(selected[key]).hexdigest()})
    else:
        selected = {key: getattr(args, key).read_bytes() for key in MEMBERS}
    level_spans = parse_directory(selected['level'])
    static_spans = parse_directory(selected['static'])
    start, end = static_spans[0]
    rows = parse_named_records(selected['static'][start:end])
    report = {'schema': 1, 'inputs': inputs, 'archive_members': members,
              'directories': {'level': level_spans, 'static': static_spans},
              'named_regions': rows,
              'named_region_hazards': dict(Counter(h for row in rows for h in row['hazards'])),
              'uploads': {key: parse_vrm(selected[key]) for key in ('stream_vrm', 'static_vrm')},
              'proved_track_af_packets': 0, 'logical_track_mapping_proved': False,
              'opaque_mip_footprints_proved': False, 'addressing_and_gutters_proved': False}
    if args.capture:
        report['capture'] = inspect_capture(args.capture, rows)
    for item, path in zip(inputs, paths):
        item['sha256_after'] = file_hash(path)
    report['inputs_unchanged'] = all(i['sha256_before'] == i['sha256_after'] for i in inputs)
    if not report['inputs_unchanged']:
        raise ValueError('input changed during inspection; refusing report')
    output.mkdir(parents=True, exist_ok=False)
    with (output / 'metadata.json').open('x', encoding='utf-8', newline='\n') as stream:
        json.dump(report, stream, indent=2)
        stream.write('\n')
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--archive', type=Path, help='read only four LEVEL1/static members in memory')
    for key in MEMBERS:
        parser.add_argument('--' + key.replace('_', '-'), type=Path)
    parser.add_argument('--capture', type=Path, help='optional existing private DRRCAP1; numeric metadata only')
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    loose = [getattr(args, key) for key in MEMBERS]
    if (args.archive and any(loose)) or (not args.archive and not all(loose)):
        parser.error('use --archive OR all four loose-file inputs')
    try:
        report = inspect_inputs(args)
    except (ValueError, OSError) as error:
        parser.exit(1, str(error) + '\n')
    print(json.dumps({'report': str(args.output / 'metadata.json'), 'inputs_unchanged': report['inputs_unchanged'],
                      'named_regions': len(report['named_regions']), 'proved_track_af_packets': 0}))


if __name__ == '__main__':
    main()
