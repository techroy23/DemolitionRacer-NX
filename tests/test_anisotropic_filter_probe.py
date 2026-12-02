"""Native EGL capability, compute AF and canonical isolation; no Switch claim.

Set AF_PROBE_OUTPUT to a NEW output directory, AF_PROBE_ANGLE to DLL directory,
AF_PROBE_CC to native GCC and AF_PROBE_INCLUDE to EGL/GLES headers.
"""
import os
from pathlib import Path
import subprocess
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]


class AnisotropicFilterProbeTest(unittest.TestCase):
    def test_real_context_capability_contract(self):
        source = ROOT / 'tests/anisotropic_filter_probe.c'
        self.assertTrue(source.is_file(), 'shared capability runner is not implemented')
        required_environment = ('AF_PROBE_OUTPUT', 'AF_PROBE_ANGLE', 'AF_PROBE_CC', 'AF_PROBE_INCLUDE')
        missing_environment = [name for name in required_environment if not os.environ.get(name)]
        if missing_environment:
            self.skipTest('Native EGL fixture requires: ' + ', '.join(missing_environment))
        output = Path(os.environ['AF_PROBE_OUTPUT'])
        output.mkdir(parents=True, exist_ok=False)
        angle = Path(os.environ['AF_PROBE_ANGLE'])
        executable = output / 'anisotropic_filter_probe_host.exe'
        command = [os.environ['AF_PROBE_CC'], '-std=c11', '-Wall', '-Wextra',
                   '-Werror', '-O2', '-pipe', '-I' + os.environ['AF_PROBE_INCLUDE'],
                   str(ROOT / 'tests/anisotropic_filter_probe_host.c'),
                   str(angle / 'libEGL.dll'), str(angle / 'libGLESv2.dll'),
                   '-lm', '-o', str(executable)]

        environment = os.environ.copy()
        environment['PATH'] = str(Path(os.environ['AF_PROBE_CC']).parent) + os.pathsep + environment['PATH']
        standalone_command = command[:command.index(str(ROOT / 'tests/anisotropic_filter_probe_host.c'))] + [
            '-c', str(source), '-o', str(output / 'anisotropic_filter_probe.o')]
        standalone = subprocess.run(standalone_command, env=environment,
                                    capture_output=True, text=True, timeout=120)
        (output / 'standalone-compile.txt').write_text(standalone.stdout + standalone.stderr)
        (output / 'standalone-command.txt').write_text(subprocess.list2cmdline(standalone_command))
        self.assertEqual(standalone.returncode, 0, standalone.stdout + standalone.stderr)
        embedded = subprocess.run([sys.executable,str(ROOT/'tools/embed_race_gpu_shaders.py'),str(output)],
                                  env=environment,capture_output=True,text=True,timeout=120)
        self.assertEqual(embedded.returncode,0,embedded.stdout+embedded.stderr)
        command[command.index(str(ROOT / 'tests/anisotropic_filter_probe_host.c')):command.index(str(ROOT / 'tests/anisotropic_filter_probe_host.c'))] = [
            '-I'+str(ROOT/'replay'),'-I'+str(ROOT/'src/platform/switch'),'-I'+str(output),
            str(ROOT/'src/platform/switch/race_gpu_mesa.c'),str(ROOT/'src/platform/switch/race_gpu_store.c'),str(ROOT/'replay/replay.c')]
        (output / 'compile-command.txt').write_text(subprocess.list2cmdline(command))
        compiled = subprocess.run(command, env=environment, capture_output=True, text=True, timeout=120)
        (output / 'compile.txt').write_text(compiled.stdout + compiled.stderr)
        self.assertEqual(compiled.returncode, 0, compiled.stdout + compiled.stderr)
        environment = os.environ.copy()
        environment['PATH'] = str(angle) + os.pathsep + str(Path(os.environ['AF_PROBE_CC']).parent) + os.pathsep + environment['PATH']
        for backend in ('0x320D', '0x3450'):
            with self.subTest(backend=backend):
                environment['AF_PROBE_PANEL_PREFIX']=str(output/backend)
                executed = subprocess.run([str(executable), backend], env=environment,
                                          capture_output=True, text=True, timeout=180)
                (output / ('backend-' + backend + '.txt')).write_text(executed.stdout + executed.stderr)
                self.assertEqual(executed.returncode, 0, executed.stdout + executed.stderr)
                self.assertIn('visual-af=not-exercised', executed.stdout)
                self.assertIn('compile-stage=0 link-stage=0 exercise-stage=0 comparisons=0 differences=0', executed.stdout)
                self.assertIn('full-vram-checkpoints=3', executed.stdout)
                self.assertLess(len((executed.stdout+executed.stderr).encode()), 8192)
                from PIL import Image
                for synthetic_case in (*range(1,8), *range(13,17)):
                    raw=output/(backend+'-case-'+str(synthetic_case)+'.rgba')
                    if not raw.exists():
                        self.assertIn('compute-context=unsupported',executed.stdout)
                        continue
                    self.assertEqual(raw.stat().st_size,3*128*64*4)
                    panels=raw.read_bytes()
                    comparison=Image.new('RGBA',(384,64))
                    for panel in range(3):
                        image=Image.frombytes('RGBA',(128,64),panels[panel*32768:(panel+1)*32768])
                        comparison.paste(image,(panel*128,0))
                    comparison.save(raw.with_suffix('.png'))
                environment.pop('AF_PROBE_PANEL_PREFIX',None)
                if 'compute-context=unsupported' in executed.stdout:
                    continue  # Explicitly no compute/AF proof; no positive mutations to exercise.
                failures={'no-anisotropy':'compute_status == ANISOTROPIC_FILTER_PROBE_PASS',
                          'canonical-pixel':'canonical-byte-mismatch',
                          'store-byte':'reference_store[checkpoint],returned_store',
                          'handoff-byte':'reference[prefix],handoff',
                          'replay-pixel':'reference[prefix],handoff',
                          'same-value-stale':'run_anisotropic_filter_probe(&request,&result)==ANISOTROPIC_FILTER_PROBE_PASS',
                          'second-mips-only':'run_anisotropic_filter_probe(&request,&result)==ANISOTROPIC_FILTER_PROBE_PASS',
                          'same-value-mips-only':'run_anisotropic_filter_probe(&request,&result)==ANISOTROPIC_FILTER_PROBE_PASS',
                          'stale-cache':'run_anisotropic_filter_probe(&request,&result)==ANISOTROPIC_FILTER_PROBE_PASS'}
                for mutation,expected_failure in failures.items():
                    environment['AF_PROBE_MUTATION']=mutation
                    mutated=subprocess.run([str(executable),backend],env=environment,capture_output=True,text=True,timeout=180)
                    (output/(backend+'-mutation-'+mutation+'.txt')).write_text(mutated.stdout+mutated.stderr)
                    self.assertNotEqual(mutated.returncode,0,'mutation survived: '+mutation)
                    self.assertIn('Assertion failed:',mutated.stderr+mutated.stdout)
                    self.assertIn(expected_failure,mutated.stderr+mutated.stdout)
                environment.pop('AF_PROBE_MUTATION',None)


if __name__ == '__main__':
    unittest.main()
