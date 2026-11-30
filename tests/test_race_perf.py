"""Run the CPU-window regression with a native compiler, not the cross compiler."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class RacePerfTest(unittest.TestCase):
    def test_window_totals_maxima_and_reset(self):
        cc = os.getenv('CC', 'cc')
        if not shutil.which(cc) and 'CC' not in os.environ:
            self.skipTest('set CC to run native C regression')
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory)
            exe = path / 'race-perf.exe'
            env = dict(os.environ, TMPDIR=path.as_posix(), TMP=path.as_posix(), TEMP=path.as_posix())
            subprocess.run([cc, '-std=c11', '-Wall', '-Wextra', '-Werror', '-O2',
                            '-I' + str(ROOT / 'src/platform/switch'),
                            str(ROOT / 'tests/test_race_perf.c'), '-o', str(exe)], check=True, env=env)
            subprocess.run([str(exe)], check=True)


if __name__ == '__main__':
    unittest.main()
