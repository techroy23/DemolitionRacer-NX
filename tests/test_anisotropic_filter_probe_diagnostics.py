"""Real standalone saved-result diagnostics on both ANGLE drivers."""
import os
from pathlib import Path
import subprocess
import sys
import unittest
ROOT=Path(__file__).resolve().parents[1]
class AnisotropicProbeSavedDiagnosticsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if not os.environ.get('AF_PROBE_DIAGNOSTICS_OUTPUT'):
            raise unittest.SkipTest('Set AF_PROBE_DIAGNOSTICS_OUTPUT for native saved-report tests')
        cls.output=Path(os.environ['AF_PROBE_DIAGNOSTICS_OUTPUT']);cls.output.mkdir(parents=True,exist_ok=False)
        cls.angle=Path(os.environ['AF_PROBE_ANGLE']);compiler=os.environ['AF_PROBE_CC']
        cls.environment=os.environ.copy()
        cls.environment['PATH']=str(cls.angle)+os.pathsep+str(Path(compiler).parent)+os.pathsep+cls.environment['PATH']
        subprocess.run([sys.executable,str(ROOT/'tools/embed_race_gpu_shaders.py'),str(cls.output)],check=True,env=cls.environment)
        cls.executable=cls.output/'saved-report-fixture.exe'
        command=[compiler,'-std=c11','-Wall','-Wextra','-Werror','-O2','-pipe','-I'+os.environ['AF_PROBE_INCLUDE'],'-I'+str(ROOT/'replay'),'-I'+str(ROOT/'src/platform/switch'),'-I'+str(cls.output),str(ROOT/'tests/anisotropic_filter_probe_diagnostics_host.c'),str(ROOT/'tests/anisotropic_filter_probe.c'),str(ROOT/'switch/anisotropic-filter-probe/result_report.c'),str(ROOT/'src/platform/switch/race_gpu_store.c'),str(ROOT/'replay/replay.c'),str(cls.angle/'libEGL.dll'),str(cls.angle/'libGLESv2.dll'),'-lm','-o',str(cls.executable)]
        compiled=subprocess.run(command,env=cls.environment,capture_output=True,text=True,timeout=120)
        (cls.output/'compile-command.txt').write_text(subprocess.list2cmdline(command))
        (cls.output/'compile.txt').write_text(compiled.stdout+compiled.stderr)
        if compiled.returncode:raise AssertionError(compiled.stdout+compiled.stderr)
    def run_mode(self,mode):
        for backend in ('0x320D','0x3450'):
            with self.subTest(backend=backend):
                output=self.output/(backend+'-'+mode);output.mkdir()
                process=subprocess.run([str(self.executable),backend,str(output),mode],env=self.environment,capture_output=True,text=True,timeout=180)
                (output/'process.txt').write_text(process.stdout+process.stderr)
                self.assertEqual(process.returncode,0,process.stdout+process.stderr)
                saved=list(output.glob('AFProbe_*.log'))
                self.assertEqual(len(saved),1 if mode=='overflow' else 5)
                for path in saved:self.assertLessEqual(path.stat().st_size,12288)
    def test_actual_canonical_compile_link_store_and_boundary_failure_reports(self):
        self.run_mode('failures')
    def test_actual_saved_report_has_reserved_honest_truncation_footer(self):
        self.run_mode('overflow')
if __name__=='__main__':unittest.main()
