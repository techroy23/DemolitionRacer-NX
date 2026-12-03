"""Inspect exactly one CIR1 RNC2 section; emit numeric provenance, never assets."""
import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import inspect_track_texture_metadata as meta

ROOT = Path(__file__).resolve().parents[1]
OUTPUT_ROOT = ROOT / '_build/evidence/track-af-integration/section'
COMPILER = Path('C:/msys64/ucrt64/bin/gcc.exe')
MAX_DECODED = 1048576


def crc16(data):
    crc = 0
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = (crc >> 1) ^ (0xa001 if crc & 1 else 0)
    return crc


def rnc_header(blob):
    if len(blob) < 19 or blob[:4] != b'RNC\2':
        raise ValueError('expected bounded RNC method 2 header')
    unpacked, packed, unpacked_crc, packed_crc, leeway, blocks = struct.unpack_from('>IIHHBB', blob, 4)
    if not 0 < unpacked <= MAX_DECODED or not 0 < packed <= MAX_DECODED or 18 + packed > len(blob):
        raise ValueError('RNC extent/size bound')
    if crc16(blob[18:18 + packed]) != packed_crc:
        raise ValueError('RNC packed CRC mismatch')
    return {'unpacked_size': unpacked, 'packed_size': packed, 'unpacked_crc': unpacked_crc,
            'packed_crc': packed_crc, 'leeway': leeway, 'blocks': blocks}


def build_decoder(directory):
    """Reuse project decoder verbatim in control flow; instrument byte accesses.

    A separate worker gets private input on stdin and returns it only via a pipe.
    Generated C contains source code only. Every input/output/backreference access
    is bounded, operations are capped, and the parent also enforces a timeout.
    """
    executable = directory / 'rnc-section-decoder.exe'
    if executable.exists():
        return executable
    source_path = ROOT / 'src/draft_agent3.c'
    source = source_path.read_text(encoding='utf-8')
    start = source.index('void sub_8004395C(const uint8 *source, uint8 *destination)')
    end = source.index('\n}\n', start) + 2
    original = source[start:end]
    body = original.replace('            match_cursor = &destination[-v32 - 1];',
                            '            if ((uint32)v32 + 1u > (uint32)(destination - out_start)) exit(5);\n'
                            '            match_cursor = &destination[-v32 - 1];')
    if body == original:
        raise ValueError('project decoder backreference guard anchor changed')
    body = re.sub(r'\bsource\[(\d+)\]', r'IN(source + \1)', body)
    body = re.sub(r'\binput_cursor\[(\d+)\]', r'IN(input_cursor + \1)', body)
    body = body.replace('*input_cursor++', 'IN(input_cursor++)').replace('*input_cursor', 'IN(input_cursor)')
    body = re.sub(r'\bdestination\[(\d+)\]', r'OUT(destination + \1)', body)
    body = body.replace('*destination++', 'OUT(destination++)').replace('*destination =', 'OUT(destination) =')
    body = re.sub(r'\bmatch_cursor\[(\d+)\]', r'READ_OUT(match_cursor + \1)', body)
    body = body.replace('*match_cursor', 'READ_OUT(match_cursor)')
    # Replacement must not alter the pointer declarations.
    body = body.replace('const uint8 IN(input_cursor);', 'const uint8 *input_cursor;')
    body = body.replace('uint8 READ_OUT(match_cursor);', 'uint8 *match_cursor;')
    body = body[:-1] + '    if (destination != out_end) exit(6);\n}'
    prelude = r'''
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <io.h>
#include <fcntl.h>
typedef uint8_t uint8; typedef uint16_t uint16; typedef int16_t sint16; typedef uint32_t uint32;
static uint32 state32; static uint16 state16;
#define D32(a) state32
#define D16(a) state16
static void *psx_addr(uint32 a, uint32 n) { (void)a; (void)n; return &state32; }
static const uint8 *in_start,*in_end; static uint8 *out_start,*out_end; static uint64_t operations;
static uint8 input_checked(const uint8 *p) {
    if (++operations > 33554432 || p < in_start || p >= in_end) exit(3); return *p;
}
static uint8 *output_checked(uint8 *p) {
    if (++operations > 33554432 || p < out_start || p >= out_end) exit(4); return p;
}
#define IN(p) input_checked(p)
#define OUT(p) (*output_checked(p))
#define READ_OUT(p) (*output_checked(p))
'''
    main = r'''
int main(void) {
    _setmode(_fileno(stdin),_O_BINARY); _setmode(_fileno(stdout),_O_BINARY);
    uint8 *input=malloc(1048595); if(!input)return 10;
    size_t n=fread(input,1,1048595,stdin);
    if(n<19 || n>1048594 || input[0]!='R' || input[1]!='N' || input[2]!='C' || input[3]!=2)return 11;
    uint32 count=(uint32)input[4]<<24|(uint32)input[5]<<16|(uint32)input[6]<<8|input[7];
    if(!count || count>1048576)return 12;
    out_start=calloc(count,1); if(!out_start)return 13; out_end=out_start+count;
    in_start=input; in_end=input+n;
    sub_8004395C(input,out_start);
    if(fwrite(out_start,1,count,stdout)!=count)return 14;
    free(out_start);free(input);return 0;
}
'''
    generated = directory / 'rnc-section-decoder.c'
    generated.write_text(prelude + body + main, encoding='utf-8')
    command = [str(COMPILER), '-std=c11', '-O2', '-fwrapv', str(generated), '-o', str(executable)]
    environment = os.environ.copy()
    environment['PATH'] = str(COMPILER.parent) + os.pathsep + environment['PATH']
    result = subprocess.run(command, env=environment, capture_output=True, text=True, timeout=30)
    (directory / 'decoder-build.json').write_text(json.dumps({
        'command': command, 'returncode': result.returncode, 'diagnostics': result.stdout + result.stderr,
        'project_source_sha256': meta.file_hash(source_path),
        'decoder_function_sha256': hashlib.sha256(original.encode()).hexdigest()}, indent=2), encoding='utf-8')
    if result.returncode:
        raise ValueError('project decoder host helper compile failed: ' + result.stderr[:1600])
    return executable


def decode_rnc(blob, helper):
    header = rnc_header(blob)
    try:
        result = subprocess.run([str(helper)], input=blob[:18 + header['packed_size']],
                                capture_output=True, timeout=5)
    except subprocess.TimeoutExpired as error:
        raise ValueError('RNC bounded worker timeout') from error
    if result.returncode or len(result.stdout) != header['unpacked_size']:
        raise ValueError('bounded project RNC decoder declined: ' + str(result.returncode))
    if crc16(result.stdout) != header['unpacked_crc']:
        raise ValueError('RNC decoded CRC mismatch')
    return result.stdout


def section_faces(decoded, object_index):
    """Relative section object directory, then relative per-object stream/vertices."""
    if len(decoded) < 728 or len(decoded) > MAX_DECODED:
        raise ValueError('decoded section size bound')
    count = struct.unpack_from('<I', decoded)[0]
    if not 0 < count <= 64 or 724 + count * 4 > len(decoded) or not 0 <= object_index < count:
        raise ValueError('object directory bound')
    offsets = struct.unpack_from('<' + 'I' * count, decoded, 724)
    if len(set(offsets)) != count or any(o < 724 + count * 4 or o + 52 > len(decoded) for o in offsets):
        raise ValueError('object alias/header overlap/outside')
    start = offsets[object_index]
    end = min((o for o in offsets if o > start), default=len(decoded))
    vertices, stream = struct.unpack_from('<II', decoded, start + 44)
    if vertices < 52 or stream < 52 or start + vertices >= end or start + stream >= end:
        raise ValueError('relative object offsets outside object')
    vertices += start
    cursor = start + stream
    if vertices == cursor:
        raise ValueError('vertex/face storage aliases')
    vertex_end = cursor if vertices < cursor else end
    stream_end = vertices if cursor < vertices else end
    faces = []
    for group in range(128):
        if cursor + 4 > stream_end:
            raise ValueError('truncated group header/terminator')
        count, kind, active = struct.unpack_from('<HBB', decoded, cursor)
        if not active:
            return faces
        if not 0 < count < 32768 or kind > 3 or len(faces) + count > 4096:
            raise ValueError('invalid/excessive face group')
        cursor += 4
        stride = (20, 24, 24, 28)[kind]
        if cursor + stride * count > stream_end:
            raise ValueError('truncated face group')
        for index in range(count):
            face = cursor + index * stride
            arity = 4 if kind & 1 else 3
            refs = decoded[face + (12 if arity == 4 else 10):face + (12 if arity == 4 else 10) + arity]
            if any(vertices + ref * 8 + 6 > vertex_end for ref in refs):
                raise ValueError('vertex reference outside object')
            uv = [struct.unpack_from('<H', decoded, face + (i * 4 if i < 2 else 8 + (i - 2) * 2))[0]
                  for i in range(arity)]
            faces.append({'object_index': object_index, 'object_offset': start, 'group': group,
                          'face_index': len(faces), 'face_offset': face, 'kind': kind,
                          'clut': struct.unpack_from('<H', decoded, face + 2)[0],
                          'tpage': struct.unpack_from('<H', decoded, face + 6)[0],
                          '_uv': [(w & 255, w >> 8) for w in uv]})
        cursor += stride * count
    raise ValueError('face group budget exceeded')


def candidate(face, rows):
    return meta.unique_region(rows, face['tpage'], face['clut'], face['_uv'])


def material_evidence(face, rows):
    return {'texture_source_key': face['tpage'] & 0x19f,
            'same_source_clut_record_indices': [r['record_index'] for r in rows
                if r['texture_source_key'] == face['tpage'] & 0x19f and r['clut'] == face['clut']],
            'unique_containing_record_index': candidate(face, rows),
            'logical_image_ownership_proved': False}


def addressing_proved(face, rows):
    # Neither producer UV endpoints nor a named rectangle encodes clamp/gutters.
    return False


def nominal_opacity(row, vram, known):
    page, clut = row['tpage'], row['clut']
    mode = page >> 7 & 3
    if mode == 3:
        raise ValueError('reserved texture depth')
    u0, v0 = row['uv_origin']
    width, height = row['dimensions']
    if not 0 < width <= 256 or not 0 < height <= 256 or u0 + width > 256 or v0 + height > 256:
        raise ValueError('unsafe nominal rectangle')
    result = Counter()
    def word(x, y):
        if not 0 <= x < 1024 or not 0 <= y < 512:
            return None
        at = y * 1024 + x
        return struct.unpack_from('<H', vram, at * 2)[0] if known[at] else None
    packing = (4, 2, 1)[mode]
    for v in range(v0, v0 + height):
        for u in range(u0, u0 + width):
            texel = word((page & 15) * 64 + u // packing, (page & 16) * 16 + v)
            if texel is not None and mode < 2:
                index = texel >> ((u % packing) * (4 if mode == 0 else 8)) & (15 if mode == 0 else 255)
                texel = word(((clut & 63) * 16 + index) & 1023, clut >> 6 & 511)
            if texel is None:
                result['unknown_texels'] += 1
            elif texel == 0:
                result['transparent_texels'] += 1
            elif texel & 0x8000:
                result['stp_texels'] += 1
            else:
                result['opaque_texels'] += 1
    return {**{key: result[key] for key in ('unknown_texels', 'transparent_texels', 'stp_texels', 'opaque_texels')},
            'texels': width * height, 'snapshot': 'two-VRM-loads-only-not-live-race',
            'expanded_af_footprint_proved': False}


def run(args):
    output = args.output.resolve()
    if not output.is_relative_to(OUTPUT_ROOT.resolve()) or output == OUTPUT_ROOT.resolve() or output.exists():
        raise ValueError('choose exclusive new section evidence child directory')
    if not 0 < args.archive.stat().st_size <= meta.MAX_ARCHIVE:
        raise ValueError('archive size bound')
    before = meta.file_hash(args.archive)
    selected, members = {}, []
    wanted = ['LEVEL1/CIR1.DAT', 'STATIC/STATIC.DAT', 'LEVEL1/STREAM.VRM', 'STATIC/STATIC.VRM']
    with args.archive.open('rb') as archive:
        catalog = meta.parse_catalog(archive.read(20480), args.archive.stat().st_size)
        for name in wanted:
            entry = next((e for e in catalog if e[0] == name), None)
            if entry is None or entry[2] > meta.MAX_MEMBER:
                raise ValueError('missing/oversized selected member')
            _, offset, size = entry
            archive.seek(offset)
            selected[name] = archive.read(size)
            members.append({'member': name, 'offset': offset, 'size': size,
                            'sha256': hashlib.sha256(selected[name]).hexdigest()})
    cir = selected[wanted[0]]
    spans = meta.parse_directory(cir)
    if not 0 <= args.section < len(spans):
        raise ValueError('section index outside directory')
    begin, end = spans[args.section]
    encoded = cir[begin:end]
    header = rnc_header(encoded)
    output.mkdir(parents=True, exist_ok=False)
    helper = build_decoder(output)
    decoded = decode_rnc(encoded, helper)
    static = selected[wanted[1]]
    a, b = meta.parse_directory(static)[0]
    rows = meta.parse_named_records(static[a:b])
    vram, known = bytearray(1048576), bytearray(524288)
    for name in wanted[2:]:
        blob = selected[name]
        for upload in meta.parse_vrm(blob):
            x, y, w, h = upload['rectangle_words']
            at = upload['payload_offset']
            for row in range(h):
                dest = (y + row) * 1024 + x
                vram[dest * 2:(dest + w) * 2] = blob[at:at + w * 2]
                known[dest:dest + w] = b'\1' * w
                at += w * 2
    object_count = struct.unpack_from('<I', decoded)[0]
    inspected, matches, materials, chosen, first = [], Counter(), Counter(), None, None
    # At most eight objects in this ONE decoded section; stop on first unique join.
    for object_index in range(min(object_count, 8)):
        faces = section_faces(decoded, object_index)
        inspected.append({'object_index': object_index, 'faces': len(faces)})
        for face in faces:
            if first is None:
                first = face
            materials[(face['tpage'] & 0x19f, face['clut'])] += 1
            identity = candidate(face, rows)
            if identity is not None:
                matches[identity] += 1
                if chosen is None:
                    chosen = (face, rows[identity])
        if chosen is not None:
            break
    report = {'archive': str(args.archive.resolve()), 'archive_sha256_before': before,
              'archive_sha256_after': meta.file_hash(args.archive), 'members': members,
              'section_index': args.section, 'section_span': [begin, end], 'section_count': len(spans),
              'rnc': header, 'decoded_sha256': hashlib.sha256(decoded).hexdigest(),
              'object_count': object_count, 'objects_inspected': inspected,
              'numeric_region_face_counts': dict(sorted(matches.items())),
              'source_material_counts': [{'texture_source_key': p, 'clut': c, 'faces': n,
                  'same_source_clut_record_indices': material_evidence({'tpage': p, 'clut': c, '_uv': []}, rows)
                      ['same_source_clut_record_indices']} for (p, c), n in sorted(materials.items())],
              'addressing_gutters_proved': False, 'live_packet_depth_provenance_proved': False,
              'road_wall_semantic_classification_proved': False,
              'cache_simulation': 'blocked-unproved-addressing-and-live-packet-provenance'}
    if first is not None:
        report['first_producer_face'] = {k: v for k, v in first.items() if not k.startswith('_')}
        report['first_face_region_evidence'] = material_evidence(first, rows)
        domain = {'tpage': first['tpage'], 'clut': first['clut'],
                  'uv_origin': [0, 0], 'dimensions': [256, 256]}
        report['first_source_page_domain_opacity'] = {
            **nominal_opacity(domain, vram, known),
            'scope': '8-bit-address-domain-NOT-logical-image-NOT-mip-ownership'}
    if chosen:
        face, region = chosen
        report['selected_face'] = {k: v for k, v in face.items() if not k.startswith('_')}
        report['named_region'] = region
        report['nominal_opacity'] = nominal_opacity(region, vram, known)
    report['inputs_unchanged'] = report['archive_sha256_before'] == report['archive_sha256_after']
    if not report['inputs_unchanged']:
        raise ValueError('archive changed; refusing metadata report')
    (output / 'section-metadata.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--archive', required=True, type=Path)
    parser.add_argument('--section', type=int, default=0)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    try:
        report = run(args)
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        parser.exit(1, str(error) + '\n')
    print(json.dumps({key: report[key] for key in ('section_index', 'rnc', 'objects_inspected',
                                                 'numeric_region_face_counts', 'inputs_unchanged')}))


if __name__ == '__main__':
    main()
