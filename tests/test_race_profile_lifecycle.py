import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]
class RaceProfileLifecycleTest(unittest.TestCase):
    def test_actual_profile_window_discards_menu_time_and_counts_display_separately(self):
        platform=(ROOT/'src/platform/switch/platform.c').read_text()
        self.assertIn('reset_race_profile();',platform.split('void switch_set_race_display_active',1)[1].split('static void start_diagnostics',1)[0])
        code=platform.split('/* Per-race iteration window; reset on display scope transitions. */',1)[1].split('static void close_diagnostics',1)[0].split('/* Always end before close,',1)[0]
        if 'static void export_race_profile(' not in code:
            code += '\nstatic void export_race_profile(void) {}\n'
        fixture=r'''
#include <assert.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "diagnostics.h"
#include "race_perf.h"
typedef uint64_t uint64;
static DiagnosticLevel diagnostic_threshold=DIAGNOSTICS_DEBUG;
static FILE *diagnostic_log;
static unsigned collision_response_count;
static uint64 collision_response_total,collision_response_peak;
static uint64 presented_frames,race_id=1;
static unsigned race_level=1,race_circuit=1;
static uint64 fake_time;
static char output[4096];
static uint64 xport_timer_get(void) { return fake_time; }
static void switch_log(DiagnosticLevel l,const char *fmt,...) {
 (void)l; va_list a;va_start(a,fmt);size_t used=strlen(output);
 vsnprintf(output+used,sizeof output-used,fmt,a);va_end(a);
}
void switch_race_perf_report(void) {}
void switch_race_perf_reset(void) {}
void switch_race_perf_begin(void) {}
'''+code+r'''
int main(void) {
 diagnostic_log=stdout; reset_race_profile(); begin_race_profile();
 fake_time=100000; presented_frames=7;
 switch_record_race_profile(10000,10000,10000); assert(!output[0]);
 reset_race_profile(); /* Actual exit/start reset, then a long menu. */
 race_id=2;race_level=3;race_circuit=2;
 fake_time=23000000;presented_frames=100;reset_race_profile();
 fake_time+=30000;presented_frames+=2;
 switch_record_race_profile(10000,10000,10000);assert(!output[0]);
 for(unsigned i=0;i<66;++i) {fake_time+=30000;presented_frames+=2;switch_record_race_profile(10000,10000,10000);}
 assert(!output[0]); /* Reports are captured, never formatted during play. */
 export_race_profile();
 assert(strstr(output,"race-id=2 level=3 circuit=2"));
 assert(strstr(output,"iterations=67") && strstr(output,"submitted=134") && strstr(output,"window-us=2010000"));
 assert(strstr(output,"wall-start-us=23000000 wall-end-us=25010000")); return 0;
}
'''
        with tempfile.TemporaryDirectory() as tmp:
            p=Path(tmp); src=p/'profile.c';exe=p/'profile.exe';src.write_text(fixture)
            subprocess.run([os.environ.get('CC','gcc'),'-std=c11','-Wall','-Wextra','-Werror','-I',str(ROOT/'src/platform/switch'),str(src),'-o',str(exe)],check=True)
            subprocess.run([str(exe)],check=True)
if __name__=='__main__':unittest.main()
