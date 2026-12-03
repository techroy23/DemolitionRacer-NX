"""Synthetic metadata only; never run a renderer or export private payloads."""
import importlib.util
import json
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TOOL = ROOT / 'tools/inspect_track_texture_metadata.py'
WORK = ROOT / '_build/evidence/track-af-integration/metadata'


def directory(*parts):
    offset = 4 + 4 * len(parts)
    offsets = []
    for part in parts:
        offsets.append(offset)
        offset += len(part)
    return struct.pack('<I', len(parts)) + struct.pack('<' + 'I' * len(parts), *offsets) + b''.join(parts)


def named(*, name=b'IMAGE', page=0, clut=0, width=8, height=8, u=0, v=0):
    row = bytearray(26)
    row[:8] = name.ljust(8, b'\0')
    struct.pack_into('<HH', row, 8, page, clut)
    row[22:26] = bytes((width, height, u, v))
    return bytes(row)


def vrm():
    return struct.pack('<10I', 0, 0, 2, 2, 40, 8, 0, 2, 2, 48) + b'\0' * 16


def capture(*records):
    return b'DRRCAP1\0' + struct.pack('<4I', 1, 24, 1024, 512) + b''.join(
        struct.pack('<3I', kind, flag, len(body)) + body for kind, flag, body in records)


class TrackMetadataTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        WORK.mkdir(parents=True, exist_ok=True)

    def setUp(self):
        self.assertTrue(TOOL.is_file(), 'bounded read-only metadata extractor is not implemented')
        spec = importlib.util.spec_from_file_location('track_metadata', TOOL)
        assert spec is not None and spec.loader is not None
        self.m = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(self.m)

    def test_directory_has_explicit_spans_and_accepts_final_empty_section(self):
        self.assertEqual(self.m.parse_directory(directory(b'abcd', b'')), [(12, 16), (16, 16)])

    def test_directory_rejects_truncated_header_and_outside_offsets(self):
        for blob in (b'\2\0\0\0', struct.pack('<3I', 2, 12, 100)):
            with self.subTest(blob=blob), self.assertRaises(ValueError):
                self.m.parse_directory(blob)

    def test_directory_rejects_alias_header_overlap_and_reverse_offsets(self):
        for offsets in ((12, 12), (8, 16), (16, 12)):
            with self.subTest(offsets=offsets), self.assertRaises(ValueError):
                self.m.parse_directory(struct.pack('<3I', 2, *offsets) + bytes(8))

    def test_named_records_stop_at_sentinel_without_previous_record_lookup(self):
        rows = self.m.parse_named_records(named() + b'\0')
        self.assertEqual(len(rows), 1)
        self.assertEqual(rows[0]['dimensions'], [8, 8])
        self.assertNotIn('name', rows[0])  # output only numeric identities
        self.assertIsNone(self.m.unique_region(rows, 0, 0, [(90, 90)]))

    def test_named_records_reject_truncation_and_missing_sentinel(self):
        for blob in (named()[:-1], named()):
            with self.subTest(size=len(blob)), self.assertRaises(ValueError):
                self.m.parse_named_records(blob)

    def test_zero_dimension_and_wrap_never_become_logical_extent(self):
        rows = self.m.parse_named_records(named(width=0) + named(name=b'WRAP', u=250) + b'\0')
        self.assertIn('zero-dimension', rows[0]['hazards'])
        self.assertIn('uv-wrap', rows[1]['hazards'])
        self.assertIsNone(self.m.unique_region(rows, 0, 0, [(250, 0)]))

    def test_aliases_are_not_unique_asset_identity(self):
        rows = self.m.parse_named_records(named() + named(name=b'ALIAS') + b'\0')
        self.assertTrue(all('source-overlap' in row['hazards'] for row in rows))
        self.assertIsNone(self.m.unique_region(rows, 0, 0, [(1, 1)]))

    def test_duplicate_lookup_names_are_reported_but_never_candidates(self):
        rows = self.m.parse_named_records(named() + named(u=20) + b'\0')
        self.assertEqual(len(rows), 2)
        self.assertTrue(all('duplicate-lookup-name' in row['hazards'] for row in rows))
        self.assertIsNone(self.m.unique_region(rows, 0, 0, [(21, 1)]))

    def test_overlap_chain_marks_later_alias_even_if_middle_is_already_unsafe(self):
        rows = self.m.parse_named_records(named(width=16) + named(name=b'B', u=8, width=16)
                                         + named(name=b'C', u=20, width=16) + b'\0')
        self.assertTrue(all('source-overlap' in row['hazards'] for row in rows))

    def test_uv_containment_is_numeric_candidate_not_eligibility(self):
        rows = self.m.parse_named_records(named(page=0x80, clut=64) + b'\0')
        self.assertEqual(self.m.unique_region(rows, 0xa0, 64, [(1, 1), (7, 7)]), 0)
        self.assertIsNone(self.m.unique_region(rows, 0x80, 65, [(1, 1)]))
        self.assertIsNone(self.m.unique_region(rows, 0x80, 64, [(8, 7)]))
        self.assertFalse(rows[0]['addressing_proved'])

    def test_vrm_rectangles_are_uploads_not_assets(self):
        rows = self.m.parse_vrm(vrm())
        self.assertEqual(rows[0]['rectangle_words'], [0, 0, 2, 2])
        self.assertEqual(rows[1]['payload_bytes'], 8)
        self.assertFalse(rows[0]['logical_image_boundary'])

    def test_vrm_rejects_truncated_zero_alias_and_outside_rectangles(self):
        variants = [vrm()[:-1]]
        for field, value in ((2, 0), (9, 40), (0, 1023), (4, 36)):
            blob = bytearray(vrm())
            struct.pack_into('<I', blob, field * 4, value)
            variants.append(bytes(blob))
        for blob in variants:
            with self.subTest(blob=blob[:40]), self.assertRaises(ValueError):
                self.m.parse_vrm(blob)

    def test_catalog_rejects_overlapping_members(self):
        def entry(name, size, sector):
            return struct.pack('<32sII', name, size, sector)
        blob = (entry(b'A', 4096, 0) + entry(b'B', 20, 1)).ljust(20480, b'\0')
        with self.assertRaises(ValueError):
            self.m.parse_catalog(blob, 30000)

    def test_capture_counts_material_candidates_without_claiming_track_provenance(self):
        rows = self.m.parse_named_records(named(page=0x80, clut=64) + b'\0')
        packet = struct.pack('<8I', 7 << 24 | 0xffffff, 0x24000000, 0, 64 << 16 | 0x101,
                             0, 0x80 << 16 | 0x202, 0, 0x303)
        with tempfile.TemporaryDirectory(dir=WORK) as temp:
            path = Path(temp) / 'synthetic.bin'
            path.write_bytes(capture((2, 0, bytes(44)), (18, 0, struct.pack('<I', 4)), (6, 0, packet),
                                     (19, 0, struct.pack('<I', 1)), (16, 0, b'')))
            result = self.m.inspect_capture(path, rows)
        self.assertEqual(result['opaque_textured_packets'], 1)
        self.assertEqual(result['unique_numeric_region_packets'], 1)
        self.assertEqual(result['proved_track_af_packets'], 0)
        self.assertEqual(result['cache_simulation'], 'blocked-unproved-material-addressing-and-depth-provenance')

    def test_capture_embedded_window_command_prevents_numeric_match(self):
        rows = self.m.parse_named_records(named(page=0x80, clut=64) + b'\0')
        polygon = struct.pack('<8I', 7 << 24 | 0xffffff, 0x24000000, 0,
                              64 << 16 | 0x101, 0, 0x80 << 16 | 0x202, 0, 0x303)
        state_packet = struct.pack('<3I', 2 << 24, 0, 0xe2000001)
        with tempfile.TemporaryDirectory(dir=WORK) as temp:
            path = Path(temp) / 'synthetic.bin'
            path.write_bytes(capture((2, 0, bytes(44)), (18, 0, struct.pack('<I', 4)),
                                     (6, 0, state_packet), (6, 0, polygon),
                                     (19, 0, struct.pack('<I', 1)), (16, 0, b'')))
            result = self.m.inspect_capture(path, rows)
        self.assertEqual(result['unique_numeric_region_packets'], 0)
        self.assertEqual(result['known_no_window_opaque_packets'], 0)

    def test_capture_rejects_truncation_and_unbounded_record(self):
        for blob in (capture() + b'\0', capture() + struct.pack('<3I', 1, 0, 0x100004)):
            with tempfile.TemporaryDirectory(dir=WORK) as temp:
                path = Path(temp) / 'synthetic.bin'
                path.write_bytes(blob)
                with self.assertRaises(ValueError):
                    self.m.inspect_capture(path, [])

    def test_cli_only_emits_metadata_and_preserves_inputs_and_existing_output(self):
        with tempfile.TemporaryDirectory(dir=WORK) as temp:
            root = Path(temp)
            blobs = {'level': directory(b'abcd'), 'static': directory(named() + b'\0'),
                     'stream-vrm': vrm(), 'static-vrm': vrm()}
            command = [sys.executable, str(TOOL)]
            for key, blob in blobs.items():
                path = root / key
                path.write_bytes(blob)
                command += ['--' + key, str(path)]
            output = root / 'output'
            command += ['--output', str(output)]
            result = subprocess.run(command, capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual([p.name for p in output.iterdir()], ['metadata.json'])
            report = json.loads((output / 'metadata.json').read_text())
            self.assertTrue(report['inputs_unchanged'])
            self.assertTrue(all(item['sha256_before'] == item['sha256_after'] for item in report['inputs']))
            for key, blob in blobs.items():
                self.assertEqual((root / key).read_bytes(), blob)
            self.assertNotEqual(subprocess.run(command, capture_output=True).returncode, 0)


if __name__ == '__main__':
    unittest.main()
