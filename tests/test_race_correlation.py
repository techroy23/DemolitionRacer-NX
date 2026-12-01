"""Execute the production bounded recorder without GPU or filesystem capture."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest
ROOT=Path(__file__).resolve().parents[1]
class RaceCorrelationTest(unittest.TestCase):
    def test_capture_windows_overflow_disabled_and_second_race(self):
        source=r'''
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "race_correlation.h"
static uint64_t clock_us;
static uint64_t xport_timer_get(void) { return clock_us++; }
static bool enabled=true;
static bool switch_live_race_gpu_diagnostics(void) { return enabled; }
static char output[1024];
static void switch_live_race_gpu_debug(const char *line) { snprintf(output,sizeof output,"%s",line); }
#include "race_correlation.inc"
int main(void) {
    race_correlation_begin(7);
    switch_race_correlation_update(100,0,0,0,0,1);
    assert(switch_race_correlation_active());
    switch_race_correlation_event(RACE_CORRELATION_STORE,101,3,512,0,0,0,0);
    assert(correlation.count==2 && correlation.events[0].application_us==100);
    /* Original timestamps are supplied, not rebased onto an export clock. */
    switch_race_correlation_update(16000100,1,3,1,1,1);
    assert(!switch_race_correlation_active());
    for(unsigned i=0;i<32;++i) switch_race_correlation_update(17000000+i,0,0,0,0,1);
    switch_race_correlation_update(18000000,1,0,1,0,1);
    assert(switch_race_correlation_active() && correlation.burst==2);
    switch_race_correlation_update(22000000,0,0,0,0,1);
    assert(!switch_race_correlation_active());
    switch_race_correlation_update(23000000,0,0,1,1,1);
    assert(!switch_race_correlation_active());
    race_correlation_begin(8);
    switch_race_correlation_update(1,0,0,0,0,1);
    for(unsigned i=0;i<RACE_CORRELATION_INITIAL_CAPACITY+3;++i)
        switch_race_correlation_event(RACE_CORRELATION_STORE,2,0,512,0,0,0,0);
    assert(correlation.count==RACE_CORRELATION_INITIAL_CAPACITY && correlation.dropped==4);
    for(unsigned i=0;i<33;++i) switch_race_correlation_update(17000000+i,0,0,0,0,1);
    switch_race_correlation_update(18000000,0,0,0,1,1);
    assert(correlation.count==RACE_CORRELATION_INITIAL_CAPACITY+1 && correlation.burst==2);
    switch_race_correlation_poll(18000001,7,0,0,0,0);
    switch_race_correlation_poll(18000002,8,0,0,0,0);
    switch_race_correlation_poll(18000003,16667,1,2,5,9);
    assert(correlation.events[correlation.count-2].kind==RACE_CORRELATION_ZERO_POLLS);
    assert(correlation.events[correlation.count-2].values[0]==2);
    assert(correlation.events[correlation.count-2].values[1]==15);
    race_correlation_close(); assert(!switch_race_correlation_active());
    race_correlation_export(); assert(correlation.count==0);
    enabled=false; race_correlation_begin(9);
    switch_race_correlation_update(1,0,0,0,0,1);
    assert(!switch_race_correlation_active() && !correlation.count);
    enabled=true; race_correlation_begin(10);
    assert(!correlation.count && !correlation.dropped && !correlation.capture_us);
    switch_race_correlation_update(100,1,23,1,0,2);
    assert(correlation.count==1 && correlation.scope_id==10);
    puts("Bounded correlation: original clocks, two windows, overflow, close, disabled and second race passed");
}
'''
        with tempfile.TemporaryDirectory() as directory:
            path=Path(directory); (path/'test.c').write_text(source)
            subprocess.run([os.environ.get('CC','gcc'),'-std=c11','-Wall','-Wextra','-Werror','-O2','-I'+str(ROOT/'src/platform/switch'),str(path/'test.c'),'-o',str(path/'test.exe')],check=True)
            subprocess.run([str(path/'test.exe')],check=True)
    def test_actual_generated_field_poll_preserves_fields_and_present_count(self):
        import importlib.util
        spec=importlib.util.spec_from_file_location('poll_instrument',ROOT/'tools/instrument_resume_psx.py')
        assert spec is not None and spec.loader is not None
        module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
        generated=module.instrument((ROOT/'src/xport/src/psx.c').read_text())
        function='static void psx_native_vblank_poll(void)'+generated.split('static void psx_native_vblank_poll(void)',1)[1].split('\nvoid psx_native_poll_events',1)[0]
        source=r'''
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include "race_correlation.h"
typedef uint64_t uint64;
typedef uint32_t uint32;
#define AP_SWITCH 1
#define FIELD_RATE_NUMERATOR 60
#define FIELD_RATE_DENOMINATOR 1
#define RESUME_BEGIN(name) ((void)0)
#define RESUME_END(a,b,c,d) ((void)0)
static uint64 clock_us,native_vblank_last_us,native_vblank_fraction;
static uint32 native_vblank_polling,vsync_sample,vblank_wait,native_vblank_clock_started,vblank_wait_failed,vblank_count;
static unsigned poll_calls,present_calls,records;
static uint64_t xport_timer_get(void) { return clock_us; }
static void xport_poll(void) { ++poll_calls; }
static void psx_vblank_signal(void) { ++vblank_count;clock_us+=3; }
static void gpu_present(void) { ++present_calls;clock_us+=5; }
bool switch_race_correlation_active(void) { return true; }
void switch_race_correlation_poll(uint64_t start,uint64_t elapsed,uint32_t serviced,uint32_t service,uint32_t present,uint32_t field) {
    if(serviced) { assert(start==33334 && elapsed==33334 && serviced==2 && service==6 && present==5 && field==2); ++records; }
}
''' + function + r'''
int main(void) {
    psx_native_vblank_poll();
    clock_us=33334;psx_native_vblank_poll();
    assert(vblank_count==2 && present_calls==1 && poll_calls==2 && records==1);
    native_vblank_polling=1;psx_native_vblank_poll();assert(poll_calls==2);
}
'''
        with tempfile.TemporaryDirectory() as directory:
            path=Path(directory);(path/'poll.c').write_text(source)
            subprocess.run([os.environ.get('CC','gcc'),'-std=c11','-Wall','-Wextra','-O2','-I'+str(ROOT/'src/platform/switch'),str(path/'poll.c'),'-o',str(path/'poll.exe')],check=True)
            subprocess.run([str(path/'poll.exe')],check=True)
if __name__=='__main__': unittest.main()
