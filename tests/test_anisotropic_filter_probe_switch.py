"""Separate target artifact and asset-free link acceptance (no hardware claim)."""
import os
from pathlib import Path
import struct
import hashlib
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]

class StandaloneSwitchProbeTest(unittest.TestCase):
    def test_connected_default_window_is_not_a_foreign_producer(self):
        output=Path(tempfile.mkdtemp(prefix='window-contract-',dir=os.environ.get('AF_PROBE_AUXILIARY_OUTPUT',ROOT/'_build/evidence/anisotropic-filter-probe')))
        compiler='C:/msys64/ucrt64/bin/gcc.exe'
        environment=os.environ.copy()
        environment['PATH']=str(Path(compiler).parent)+os.pathsep+environment['PATH']
        for name in ('TEMP','TMP','TMPDIR'):environment[name]=str(output)
        executable=output/'window-contract.exe'
        compiled=subprocess.run([compiler,'-std=c11','-Wall','-Wextra','-Werror','-O2','-pipe',str(ROOT/'tests/test_anisotropic_filter_probe_window.c'),'-o',str(executable)],env=environment,capture_output=True,text=True)
        (output/'compile.txt').write_text(compiled.stdout+compiled.stderr)
        self.assertEqual(compiled.returncode,0,compiled.stdout+compiled.stderr)
        executed=subprocess.run([str(executable)],env=environment,capture_output=True,text=True)
        (output/'run.txt').write_text(executed.stdout+executed.stderr)
        self.assertEqual(executed.returncode,0,executed.stdout+executed.stderr)

    def test_standalone_source_contract(self):
        for name in ('main.c', 'Makefile', 'README.md'):
            self.assertTrue((ROOT/'switch/anisotropic-filter-probe'/name).is_file(), name+' missing')

    def test_built_package(self):
        if not os.environ.get('AF_PROBE_SWITCH_BUILD'):
            self.skipTest('Set AF_PROBE_SWITCH_BUILD after real cross-build')
        build=Path(os.environ['AF_PROBE_SWITCH_BUILD'])
        binary=(build/'AnisotropicFilterProbe.nro').read_bytes()
        elf=(build/'AnisotropicFilterProbe.elf').read_bytes()
        self.assertEqual(elf[:5],b'\x7fELF\x02')
        self.assertEqual(struct.unpack_from('<H',elf,18)[0],183)
        self.assertEqual(binary[16:20],b'NRO0')
        image_size=struct.unpack_from('<I',binary,24)[0]
        self.assertEqual(binary[image_size:image_size+4],b'ASET')
        romfs_offset,romfs_size=struct.unpack_from('<QQ',binary,image_size+40)
        self.assertEqual(romfs_size,0)
        package=Path(os.environ.get('AF_PROBE_PACKAGE',ROOT/'dist/anisotropic-filter-probe'))
        self.assertEqual({p.name for p in package.iterdir()},{'AnisotropicFilterProbe.nro','README.md'})
        self.assertEqual(binary,(package/'AnisotropicFilterProbe.nro').read_bytes())
        self.assertEqual((ROOT/'switch/anisotropic-filter-probe/README.md').read_bytes(),(package/'README.md').read_bytes())
        self.assertIn(b'Anisotropic Filter Probe',(build/'AnisotropicFilterProbe.nacp').read_bytes())
        print('NRO SHA256',hashlib.sha256(binary).hexdigest(),'bytes',len(binary),'RomFS',romfs_offset,romfs_size)

if __name__=='__main__':
    unittest.main()
