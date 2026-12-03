"""Stable version must agree in build definition, log literal and NACP."""
import os,re,struct,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
EXPECTED='0.2.6'
class ReleaseVersion(unittest.TestCase):
    def test_source_version_feeds_runtime_and_nacp(self):
        make=(ROOT/'switch/Makefile').read_text()
        version=re.search(r'^VERSION\s*:=\s*(\S+)\s*$',make,re.M)
        assert version is not None
        self.assertEqual(version.group(1),EXPECTED,'stable release VERSION must be bumped before publication')
        self.assertIn('-DDRACER_VERSION=\'"$(VERSION)"\'',make)
        self.assertIn('--create "Demolition Racer" "An2Kin" "$(VERSION)"',make)
        platform=(ROOT/'src/platform/switch/platform.c').read_text()
        self.assertIn('"Demolition Racer Switch " DRACER_VERSION " starting;',platform)
    def test_packaged_version_and_runtime_literal(self):
        path=Path(os.environ.get('DRACER_RELEASE_NRO',str(ROOT/'dist/release-v0.2.6/DemolitionRacer.nro')))
        data=path.read_bytes();self.assertEqual(data[0x10:0x14],b'NRO0')
        image=struct.unpack_from('<I',data,0x18)[0];self.assertEqual(data[image:image+4],b'ASET')
        io,ins,no,ns,ro,rs=struct.unpack_from('<6Q',data,image+8)
        self.assertEqual(rs,0);self.assertEqual(ns,0x4000)
        self.assertLessEqual(image+no+ns,len(data));self.assertLessEqual(image+io+ins,len(data))
        nacp=data[image+no:image+no+ns]
        string=lambda offset,length:nacp[offset:offset+length].split(b'\0',1)[0].decode()
        self.assertEqual(string(0,0x200),'Demolition Racer')
        self.assertEqual(string(0x200,0x100),'An2Kin')
        self.assertEqual(string(0x3060,0x10),EXPECTED)
        self.assertIn(b'Demolition Racer Switch 0.2.6 starting;',data[:image])
        self.assertNotIn(b'Demolition Racer Switch 0.2.5 starting;',data[:image])
if __name__=='__main__':unittest.main()
