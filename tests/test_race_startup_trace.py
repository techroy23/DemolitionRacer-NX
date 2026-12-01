"""Bounded diagnostic storage: native executable, deterministic timestamps."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest
ROOT = Path(__file__).resolve().parents[1]
class RaceStartupTraceTest(unittest.TestCase):
    def test_platform_marks_the_actual_accepted_submission(self):
        source=(ROOT/'src/platform/switch/platform.c').read_text()
        start=source.index('DockedPresenterResult switch_present_race_texture(')
        body=source[start:source.index('static bool rebuild_gpu_display_for_mode_change',start)]
        self.assertIn('switch_race_startup_mark(RACE_START_ACCEPTED)',body)

    def test_bounded_first_mark_and_new_scope(self):
        code = r'''
#include "race_startup_trace.h"
#include <assert.h>
int main(void) {
 RaceStartupTrace t={0};
 assert(race_startup_mark(&t,3,100));
 assert(!race_startup_mark(&t,3,200));
 assert(t.marks[3]==100);
 assert(race_startup_mark(&t,4,0)); /* zero is a valid timestamp */
 assert(!race_startup_mark(&t,4,5));
 for(unsigned i=0;i<1000;++i) race_startup_span(&t,"compute","compile",10,30);
 assert(t.count==RACE_STARTUP_CAPACITY && t.dropped==1000-RACE_STARTUP_CAPACITY);
 assert(t.spans[0].elapsed_ns==20 && t.spans[0].start_ns==10);
 t=(RaceStartupTrace){0};
 assert(race_startup_mark(&t,3,300));
 assert(t.count==0 && t.marks[3]==300 && t.dropped==0);
 assert(!race_startup_mark(&t,64,0));
 return 0;
}
'''
        with tempfile.TemporaryDirectory() as tmp:
            source=Path(tmp)/'trace.c'; exe=Path(tmp)/'trace.exe'; source.write_text(code)
            subprocess.run([os.environ.get('CC','gcc'),'-Wall','-Wextra','-Werror','-std=c11','-I'+str(ROOT/'src/platform/switch'),str(source),'-o',str(exe)],check=True)
            subprocess.run([str(exe)],check=True)
if __name__=='__main__': unittest.main()
