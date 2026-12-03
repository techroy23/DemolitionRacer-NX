"""Focused synthetic section tests; private section bytes never become fixtures."""
import importlib.util
from pathlib import Path
import struct
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
TOOL = ROOT / 'tools/inspect_track_section.py'
WORK = ROOT / '_build/evidence/track-af-integration/section'


def section():
    data = bytearray(820)
    struct.pack_into('<I', data, 0, 1)
    struct.pack_into('<I', data, 724, 728)
    struct.pack_into('<II', data, 728 + 44, 52, 76)
    group = 728 + 76
    struct.pack_into('<HBB', data, group, 1, 0, 1)
    # Extend only synthetic storage; three independent indexed vertex slots.
    data.extend(bytes(32))
    struct.pack_into('<HHHHHH', data, group + 4, 0x101, 64, 0x202, 0x80, 0x303, 0x0100)
    data[group + 4 + 12] = 2
    return bytes(data)


class SectionTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        WORK.mkdir(parents=True, exist_ok=True)
        cls.temp = tempfile.TemporaryDirectory(dir=WORK)

    @classmethod
    def tearDownClass(cls):
        cls.temp.cleanup()

    def setUp(self):
        self.assertTrue(TOOL.is_file(), 'bounded CIR1 section reader not implemented')
        spec = importlib.util.spec_from_file_location('section_reader', TOOL)
        assert spec is not None and spec.loader is not None
        self.m = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(self.m)

    def test_rnc_header_checks_method_size_extent_and_packed_crc(self):
        crc = self.m.crc16(b'\x1eA\0')
        good = b'RNC\2' + struct.pack('>IIHHBB', 1, 3, self.m.crc16(b'A'), crc, 0, 1) + b'\x1eA\0'
        self.assertEqual(self.m.rnc_header(good)['unpacked_size'], 1)
        for bad in (good[:17], good[:-1], b'RNC\1' + good[4:], good[:-1] + b'\1',
                    good[:4] + struct.pack('>I', 1048577) + good[8:]):
            with self.subTest(size=len(bad)), self.assertRaises(ValueError):
                self.m.rnc_header(bad)
        self.assertEqual(self.m.crc16(b'123456789'), 0xbb3d)

    def test_existing_project_decoder_positive_and_invalid_backreference(self):
        helper = self.m.build_decoder(Path(self.temp.name))
        payload = b'\x1eA\0'
        good = b'RNC\2' + struct.pack('>IIHHBB', 1, len(payload), self.m.crc16(b'A'),
                                             self.m.crc16(payload), 0, 1) + payload
        self.assertEqual(self.m.decode_rnc(good, helper), b'A')
        # Header-valid but no output may be referenced yet; worker must decline.
        payload = b'\xff\xff\xff\xff\xff'
        bad = b'RNC\2' + struct.pack('>IIHHBB', 1, len(payload), 0,
                                            self.m.crc16(payload), 0, 1) + payload
        with self.assertRaises(ValueError):
            self.m.decode_rnc(bad, helper)

    def test_relative_object_face_fields_match_independent_region(self):
        faces = self.m.section_faces(section(), 0)
        self.assertEqual(len(faces), 1)
        self.assertEqual((faces[0]['tpage'], faces[0]['clut']), (0x80, 64))
        self.assertEqual(faces[0]['object_offset'], 728)
        self.assertEqual(faces[0]['kind'], 0)
        rows = [{'record_index': 7, 'hazards': [], 'texture_source_key': 0x80, 'clut': 64,
                 'uv_origin': [0, 0], 'dimensions': [8, 8]}]
        self.assertEqual(self.m.candidate(faces[0], rows), 7)
        self.assertFalse(self.m.addressing_proved(faces[0], rows))

    def test_material_evidence_separates_source_match_from_owned_rectangle(self):
        face = {'tpage': 0x80, 'clut': 64, '_uv': [(1, 1), (20, 20)]}
        rows = [{'record_index': 7, 'hazards': [], 'texture_source_key': 0x80, 'clut': 64,
                 'uv_origin': [0, 0], 'dimensions': [8, 8]}]
        result = self.m.material_evidence(face, rows)
        self.assertEqual(result['same_source_clut_record_indices'], [7])
        self.assertIsNone(result['unique_containing_record_index'])
        self.assertFalse(result['logical_image_ownership_proved'])
        face['tpage'] = 0x81
        self.assertEqual(self.m.material_evidence(face, rows)['same_source_clut_record_indices'], [])

    def test_object_directory_and_vertex_offsets_fail_closed(self):
        for at, value in ((0, 1000), (724, 724), (728 + 44, 10000), (728 + 48, 10000)):
            blob = bytearray(section())
            struct.pack_into('<I', blob, at, value)
            with self.subTest(at=at), self.assertRaises(ValueError):
                self.m.section_faces(bytes(blob), 0)
        with self.assertRaises(ValueError):
            self.m.section_faces(section()[:-30], 0)

    def test_face_vertex_reference_and_group_extent_fail_closed(self):
        for at, value in ((728 + 76 + 4 + 10, 255), (728 + 76, 255), (728 + 76 + 2, 4)):
            blob = bytearray(section())
            blob[at] = value
            with self.subTest(at=at), self.assertRaises(ValueError):
                self.m.section_faces(bytes(blob), 0)

    def test_opacity_checks_nominal_region_only_and_unknown_storage_declines(self):
        row = {'tpage': 0x100, 'clut': 0, 'uv_origin': [0, 0], 'dimensions': [2, 1]}
        vram = bytearray(1048576)
        known = bytearray(524288)
        struct.pack_into('<HH', vram, 0, 1, 0x8001)
        known[:2] = b'\1\1'
        result = self.m.nominal_opacity(row, vram, known)
        self.assertEqual(result['stp_texels'], 1)
        self.assertEqual(result['transparent_texels'], 0)
        self.assertFalse(result['expanded_af_footprint_proved'])
        known[1] = 0
        self.assertEqual(self.m.nominal_opacity(row, vram, known)['unknown_texels'], 1)


if __name__ == '__main__':
    unittest.main()
