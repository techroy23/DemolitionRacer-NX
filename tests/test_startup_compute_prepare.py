"""Execute the production splash tail with fake time, no guest/audio runtime."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest
ROOT=Path(__file__).resolve().parents[1]
class SplashPreparationTest(unittest.TestCase):
    def test_deadline_precedes_link_and_quit_is_outside_link(self):
        source=(ROOT/'src/platform/switch/platform.c').read_text()
        tail=source.split('splash_submitted:',1)[1].split('\nint main(void)',1)[0]
        code=r'''
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdarg.h>
#include <setjmp.h>
typedef uint64_t uint64;
#define DIAGNOSTICS_INFO 1
#define DIAGNOSTICS_DEBUG 2
static uint64 clock_us, cost, generation=9;
static bool gpu_active, headless, linking, quit;
static unsigned prepares,pumps;
static jmp_buf stop;
static void switch_log(int level,const char *s,...) {(void)level;(void)s;}
static uint64 xport_timer_get(void) {return clock_us;}
static int xport_is_headless(void) {return headless;}
static uint64 docked_presenter_context_generation(void) {return generation;}
static bool race_gpu_mesa_prepare(bool perspective,uint64 g) {
 assert(perspective && g==generation && pumps); linking=true;
 ++prepares; clock_us+=cost; linking=false; return true;
}
static void pump_applet(void) {assert(!linking); ++pumps; if(quit && prepares) longjmp(stop,1);}
static void svcSleepThread(uint64 ns) {clock_us+=ns/1000;}
static void splash(void) {
'''+tail+r'''
int main(void) {
 gpu_active=true; cost=2000000; splash();
 assert(prepares==1 && clock_us==5000000);
 prepares=pumps=0; clock_us=0; cost=7000000; splash();
 assert(prepares==1 && clock_us==7000000 && pumps==2);
 for(unsigned mode=0;mode<3;++mode) {
  prepares=pumps=0; clock_us=0; gpu_active=mode!=0; headless=mode==1; generation=mode==2?0:9;
  splash(); assert(!prepares && clock_us==5000000);
 }
 gpu_active=true; headless=false; generation=9; prepares=pumps=0; clock_us=0; cost=7000000; quit=true;
 if(!setjmp(stop)) {splash(); assert(0);}
 assert(prepares==1 && !linking && clock_us==7000000);
 return 0;
}
'''
        with tempfile.TemporaryDirectory() as tmp:
            src=Path(tmp)/'splash.c'; exe=Path(tmp)/'splash.exe'; src.write_text(code)
            subprocess.run([os.environ.get('CC','gcc'),'-std=c11',str(src),'-o',str(exe)],check=True)
            subprocess.run([str(exe)],check=True)
if __name__=='__main__': unittest.main()
