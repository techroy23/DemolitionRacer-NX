"""Execute production profile capture/export and logger failure paths on host."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class DeferredRaceDiagnosticsTest(unittest.TestCase):
    def test_actual_logger_two_races_capacity_tail_timestamps_and_write_failure(self):
        platform = (ROOT / 'src/platform/switch/platform.c').read_text()
        logger = 'static void switch_log(DiagnosticLevel level, const char *format, ...)\n' + platform.split('static void switch_log(DiagnosticLevel level, const char *format, ...)\n', 1)[1].split('\n}', 1)[0] + '\n}'
        profile = platform.split('/* Per-race iteration window; reset on display scope transitions. */', 1)[1].split('static void close_diagnostics', 1)[0]
        profile += '\nstatic void close_diagnostics(void)\n' + platform.split('static void close_diagnostics(void)\n',1)[1].split('\n}',1)[0] + '\n}\n'
        fixture = r'''
#include <assert.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <io.h>
#include "diagnostics.h"
#include "race_perf.h"
#define fsync _commit
typedef uint64_t uint64;
static DiagnosticLevel diagnostic_threshold=DIAGNOSTICS_DEBUG;
static FILE *diagnostic_log;
static DiagnosticBatch diagnostic_batch;
static char diagnostic_path[160]="host-profile";
static uint64 fake_time,presented_frames,race_id=1;
static unsigned race_level=1,race_circuit=1,collision_response_count;
static uint64 collision_response_total,collision_response_peak;
static unsigned perf_resets,perf_reports,perf_begins,perf_exports;
static bool race_display_active,export_ready=true;
bool switch_race_perf_export_ready(void) { return export_ready; }
static void switch_log(DiagnosticLevel level,const char *format,...);
void switch_race_perf_export(void) { ++perf_exports; switch_log(DIAGNOSTICS_DEBUG,"backend fixture"); }
static uint64 xport_timer_get(void) { return fake_time; }
void switch_race_perf_reset(void) { ++perf_resets; }
void switch_race_perf_report(void) { ++perf_reports; }
void switch_race_perf_begin(void) { ++perf_begins; }
''' + logger + '\n' + profile + r'''
static void window(void) {
    fake_time+=2000000; presented_frames+=120;
    collision_response_count=7; collision_response_total=99; collision_response_peak=21;
    switch_record_race_profile(1000000,500000,500000);
}
static void read_output(char *text,size_t size) {
    rewind(diagnostic_log); size_t n=fread(text,1,size-1,diagnostic_log); text[n]=0;
}
int main(void) {
    static char text[262144];
    diagnostic_log=tmpfile(); assert(diagnostic_log);
    begin_race_profile(); reset_race_profile();
    fake_time=10000000;
    for(unsigned i=0;i<RACE_PROFILE_CAPACITY+4;++i) window();
    assert(ftell(diagnostic_log)==0); /* actual fprintf/vfprintf/flush never reached */
    assert(profile_count==RACE_PROFILE_CAPACITY && profile_dropped==4);
    assert(profile_samples[0].sample_us==12000000 && profile_samples[0].contacts==7);
    assert(profile_samples[0].collision_total==99 && profile_samples[0].collision_peak==21);
    assert(!frames && !collision_response_count && !update_total);
    fake_time+=30000; presented_frames+=2;
    switch_record_race_profile(10000,10000,10000);
    capture_race_profile(true);
    assert(profile_tail && profile_samples[RACE_PROFILE_CAPACITY].frames==1);
    assert(profile_samples[RACE_PROFILE_CAPACITY].submitted==2);
    assert(profile_count==RACE_PROFILE_CAPACITY && profile_dropped==4);
    uint64 tail_time=fake_time;
    fake_time=900000000; /* export clock is not the original sample time */
    export_race_profile();
    read_output(text,sizeof text);
    assert(strstr(text,"[    900000 ms]"));
    assert(strstr(text,"records=256 tail=1 dropped=4"));
    assert(strstr(text,"sample-us=12000000 tail=0"));
    char expected[96]; snprintf(expected,sizeof expected,"sample-us=%llu tail=1 iterations=1 submitted=2",(unsigned long long)tail_time);
    assert(strstr(text,expected));
    assert(!profile_count && !profile_tail);
    fclose(diagnostic_log);
    /* Separate race and menu gap cannot inherit samples, drops, or totals. */
    diagnostic_log=tmpfile(); assert(diagnostic_log);
    race_id=2; race_level=3; race_circuit=2;
    begin_race_profile(); reset_race_profile();
    fake_time+=90000000; window();
    assert(profile_count==1 && !profile_dropped && !profile_tail);
    assert(profile_samples[0].frames==1 && profile_samples[0].submitted==120);
    capture_race_profile(true); fake_time+=10000000;
    assert(diagnostics_batch_begin(&diagnostic_batch,diagnostic_log));
    export_race_profile();
    assert(diagnostic_batch.used>0 && ftell(diagnostic_log)==0);
    assert(diagnostics_batch_end(&diagnostic_batch));
    read_output(text,sizeof text);
    assert(strstr(text,"race-id=2 level=3 circuit=2"));
    assert(!strstr(text,"race-id=1"));
    assert(strstr(text,"records=1 tail=1 dropped=0"));
    fclose(diagnostic_log);
    /* LOG false: no file creation and no captures/API reporting. */
    diagnostic_log=NULL; diagnostic_threshold=DIAGNOSTICS_OFF;
    begin_race_profile(); reset_race_profile();
    unsigned reports=perf_reports;
    window(); assert(!diagnostic_log && !profile_count && !profile_tail && perf_reports==reports);
    /* Production logger handles an export write error without stale FILE reuse. */
    diagnostic_threshold=DIAGNOSTICS_DEBUG;
    FILE *seed=fopen("read-only-fixture","w"); assert(seed); fclose(seed);
    diagnostic_log=fopen("read-only-fixture","r"); assert(diagnostic_log);
    window(); capture_race_profile(true); export_race_profile();
    assert(!diagnostic_log && !profile_count && !profile_tail);
    remove("read-only-fixture");
    /* Export orchestration refuses active ownership/display and nested scopes. */
    diagnostic_log=tmpfile(); assert(diagnostic_log);
    begin_race_profile(); reset_race_profile(); window(); capture_race_profile(true);
    race_display_active=true; export_deferred_race_diagnostics();
    assert(profile_count==1 && !diagnostic_batch.log && !perf_exports && !ftell(diagnostic_log));
    race_display_active=false; export_ready=false; export_deferred_race_diagnostics();
    assert(profile_count==1 && !diagnostic_batch.log && !perf_exports);
    export_ready=true;
    assert(diagnostics_batch_begin(&diagnostic_batch,diagnostic_log));
    switch_log(DIAGNOSTICS_DEBUG,"outer"); size_t pending=diagnostic_batch.used;
    export_deferred_race_diagnostics();
    assert(profile_count==1 && !perf_exports && diagnostic_batch.used==pending);
    assert(diagnostics_batch_end(&diagnostic_batch));
    export_deferred_race_diagnostics();
    assert(!profile_count && !profile_tail && !diagnostic_batch.log && perf_exports==1);
    read_output(text,sizeof text); assert(strstr(text,"Deferred diagnostic batch export-us="));
    fclose(diagnostic_log);
    /* Shutdown drains before close, including refusal-deferred final export. */
    diagnostic_log=fopen("shutdown-output","w"); assert(diagnostic_log);
    assert(diagnostics_batch_begin(&diagnostic_batch,diagnostic_log));
    switch_log(DIAGNOSTICS_DEBUG,"shutdown pending");
    close_diagnostics(); assert(!diagnostic_log && !diagnostic_batch.log && !diagnostic_batch.used);
    FILE *check=fopen("shutdown-output","r"); assert(check);
    size_t read=fread(text,1,sizeof text-1,check); text[read]=0; fclose(check);
    assert(strstr(text,"shutdown pending")); remove("shutdown-output");
    seed=fopen("final-failure","w"); assert(seed); fclose(seed);
    diagnostic_log=fopen("final-failure","r"); assert(diagnostic_log);
    export_deferred_race_diagnostics(); /* header fits; failure occurs at final drain */
    assert(!diagnostic_log && !diagnostic_batch.log && !diagnostic_batch.used);
    close_diagnostics(); remove("final-failure");
    diagnostic_log=NULL; diagnostic_threshold=DIAGNOSTICS_OFF;
    export_deferred_race_diagnostics(); assert(perf_exports==2 && !diagnostic_batch.log);
    assert(perf_resets==4 && perf_begins==4);
    puts("Deferred production logger: zero gameplay I/O, 2 races/tails, 256+tail bound, explicit drops, stats/reset, original timestamps, LOG false, write failure passed");
    return 0;
}
'''
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory)
            source, exe = path / 'deferred.c', path / 'deferred.exe'
            source.write_text(fixture)
            subprocess.run([os.environ.get('CC', 'gcc'), '-std=c11', '-Wall', '-Wextra', '-Werror', '-O2', '-I' + str(ROOT / 'src/platform/switch'), str(source), str(ROOT / 'src/platform/switch/diagnostics.c'), '-o', str(exe)], check=True)
            subprocess.run([str(exe)], cwd=path, check=True)


if __name__ == '__main__':
    unittest.main()
