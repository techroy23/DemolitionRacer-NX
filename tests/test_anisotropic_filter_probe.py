"""Native EGL capability/lifecycle tests; no rendering or Switch claim.

Set AF_PROBE_OUTPUT to a NEW output directory, AF_PROBE_ANGLE to DLL directory,
AF_PROBE_CC to native GCC and AF_PROBE_INCLUDE to EGL/GLES headers.
"""
import os
from pathlib import Path
import subprocess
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
        (output / 'compile-command.txt').write_text(subprocess.list2cmdline(command))
        environment = os.environ.copy()
        environment['PATH'] = str(Path(os.environ['AF_PROBE_CC']).parent) + os.pathsep + environment['PATH']
        standalone_command = command[:command.index(str(ROOT / 'tests/anisotropic_filter_probe_host.c'))] + [
            '-c', str(source), '-o', str(output / 'anisotropic_filter_probe.o')]
        standalone = subprocess.run(standalone_command, env=environment,
                                    capture_output=True, text=True, timeout=120)
        (output / 'standalone-compile.txt').write_text(standalone.stdout + standalone.stderr)
        self.assertEqual(standalone.returncode, 0, standalone.stdout + standalone.stderr)
        compiled = subprocess.run(command, env=environment, capture_output=True, text=True, timeout=120)
        (output / 'compile.txt').write_text(compiled.stdout + compiled.stderr)
        self.assertEqual(compiled.returncode, 0, compiled.stdout + compiled.stderr)
        environment = os.environ.copy()
        environment['PATH'] = str(angle) + os.pathsep + str(Path(os.environ['AF_PROBE_CC']).parent) + os.pathsep + environment['PATH']
        for backend in ('0x320D', '0x3450'):
            with self.subTest(backend=backend):
                executed = subprocess.run([str(executable), backend], env=environment,
                                          capture_output=True, text=True, timeout=180)
                (output / ('backend-' + backend + '.txt')).write_text(executed.stdout + executed.stderr)
                self.assertEqual(executed.returncode, 0, executed.stdout + executed.stderr)
                self.assertIn('visual-af=not-exercised', executed.stdout)
                self.assertIn('compile-stage=0 link-stage=0 exercise-stage=0 comparisons=0 differences=0', executed.stdout)
                self.assertLess(len(executed.stdout.encode()), 2048)


if __name__ == '__main__':
    unittest.main()
