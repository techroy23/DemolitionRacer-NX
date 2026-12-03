"""Tiny base-only discriminator; no game renderer, mips or private asset export."""
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / '_build/evidence/track-af-integration/base-policy'
ANGLE = Path('C:/Users/An2Kin/AppData/Local/hermes/tools/chromium-1208/chrome-win64')
CC = Path('C:/msys64/ucrt64/bin/gcc.exe')


class BasePolicyTest(unittest.TestCase):
    def test_actual_base_only_effect_and_af1_control(self):
        source = ROOT / 'tests/track_af_base_host.c'
        self.assertTrue(source.exists(), 'base-only qualification fixture is missing')
        OUT.mkdir(parents=True, exist_ok=True)
        directory = Path(tempfile.mkdtemp(prefix='base-effect-', dir=OUT))
        executable = directory / 'base-only.exe'
        env = os.environ.copy()
        env['PATH'] = str(ANGLE) + os.pathsep + str(CC.parent) + os.pathsep + env['PATH']
        command = [str(CC), '-std=c11', '-O2', '-Wall', '-Wextra',
                   '-IC:/devkitPro/portlibs/switch/include', '-I' + str(ROOT / 'tests'),
                   str(source), str(ANGLE / 'libEGL.dll'), str(ANGLE / 'libGLESv2.dll'), '-lm', '-o', str(executable)]
        built = subprocess.run(command, env=env, capture_output=True, text=True, timeout=60)
        (directory / 'compile.json').write_text(json.dumps({'command': command, 'returncode': built.returncode,
                                                          'diagnostics': built.stdout + built.stderr}, indent=2))
        self.assertEqual(built.returncode, 0, built.stderr)
        results = []
        for backend in ('0x320D', '0x3450'):
            for ratio in ('16', '1'):
                run = subprocess.run([str(executable), backend, ratio], env=env,
                                     capture_output=True, text=True, timeout=45)
                (directory / (backend + '-af' + ratio + '.txt')).write_text(run.stdout + run.stderr)
                self.assertIn(run.returncode, (0, 2), run.stdout + run.stderr)
                if run.returncode == 2:
                    results.append({'backend': backend, 'request': ratio, 'unsupported': run.stdout + run.stderr})
                    continue
                result = json.loads(run.stdout)
                self.assertEqual(result['base_level'], 0)
                self.assertEqual(result['max_level'], 0)
                self.assertEqual(result['allocated_levels'], 1)
                self.assertEqual(result['center_mismatches'], 0)
                self.assertTrue(result['canonical_exact'])
                self.assertEqual(result['mip_dispatches'], 0)
                if ratio == '1':
                    self.assertEqual(result['af1_vs_request_differences'], 0)
                results.append({'backend': backend, 'request': ratio, **result})
        (directory / 'results.json').write_text(json.dumps(results, indent=2))
        print('base-only evidence:', directory)
        self.assertTrue(any(r.get('af1_vs_request_differences', 0) > 0 for r in results
                            if r['request'] == '16'), 'STOP: base-only AF has no demonstrated effect on available drivers')


if __name__ == '__main__':
    unittest.main()
