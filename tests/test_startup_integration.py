"""Execute the actual startup and timestamped logger with host service stubs."""
import os
from pathlib import Path
import re
import subprocess
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]
class StartupIntegrationTest(unittest.TestCase):
    def test_actual_startup_files_timestamps_defaults_thresholds_and_logoff(self):
        platform=(ROOT/'src/platform/switch/platform.c').read_text()
        logger=platform.split('static void switch_log(DiagnosticLevel level, const char *format, ...)\n',1)[1].split('\n}',1)[0]+'\n}'
        startup='static void start_diagnostics(void)\n'+platform.split('static void start_diagnostics(void)\n',1)[1].split('\nvoid switch_record_collision_response',1)[0]
        fixture=r'''
#include "diagnostics.h"
#include <stdint.h>
#include <errno.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <io.h>
#include <unistd.h>
#define GAME_DIR "."
#define SETTINGS_PATH GAME_DIR "/settings.yaml"
#define DRACER_VERSION "host-test"
#define fsync _commit
#define R_SUCCEEDED(r) ((r)==0)
#define TimeType_Default 0
#define AppletOperationMode_Console 1
typedef uint64_t u64;
typedef struct { unsigned year,month,day,hour,minute,second; } TimeCalendarTime;
typedef int TimeCalendarAdditionalInfo;
static int timeGetCurrentTime(int type,u64 *t) {(void)type;*t=1;return 0;}
static int timeToCalendarTimeWithMyRule(u64 t,TimeCalendarTime *c,TimeCalendarAdditionalInfo *i) {(void)t;*c=(TimeCalendarTime){2026,11,30,22,0,0};*i=0;return 0;}
static u64 armGetSystemTick(void) {return 1;}
static int appletGetAppletType(void) {return 0;}
static int appletGetOperationMode(void) {return 0;}
static u64 xport_timer_get(void) {return 123456;}
static FILE *diagnostic_log;
static DiagnosticBatch diagnostic_batch;
static DiagnosticLevel diagnostic_threshold;
static DiagnosticSettings game_settings;
static char diagnostic_path[160];
static void switch_log(DiagnosticLevel level,const char *format,...)
'''+logger+'\n'+startup+r'''
int main(void) {start_diagnostics();if(diagnostic_log)fclose(diagnostic_log);return 0;}
'''
        with tempfile.TemporaryDirectory() as tmp:
            directory=Path(tmp);source=directory/'startup.c';exe=directory/'startup.exe';source.write_text(fixture)
            subprocess.run([os.environ.get('CC','gcc'),'-std=c11','-Wall','-Wextra','-Werror','-I',str(ROOT/'src/platform/switch'),str(source),str(ROOT/'src/platform/switch/diagnostics.c'),'-o',str(exe)],check=True)
            cases=[('LOG: DEBUG\nFPS_OVERLAY: true\nUPSCALE: x4\nANISOTROPIC_FILTER: x16\nMSAA: x4\nTESSELLATION: x32\nSECRET: never-echo\n','DEBUG',10),('LOG: false\n',None,0),('LOG: false\nUPSCALE: broken\n',None,0),('LOG: false\nLOG: DEBUG\n',None,0),(None,'INFO',7),('LOG: DEBUG\nUPSCALE: broken\n','INFO',7),('LOG: DEBUG\nLOG: INFO\n','INFO',7),('LOG: ERROR\n','ERROR',0)]
            for index,(text,level,line_count) in enumerate(cases):
                with self.subTest(index=index):
                    work=directory/str(index);work.mkdir()
                    if text is not None:(work/'settings.yaml').write_text(text)
                    subprocess.run([str(exe)],cwd=work,check=True)
                    logs=list(work.glob('*.log'))
                    if level is None:self.assertEqual(logs,[]);continue
                    self.assertEqual(len(logs),1)
                    output=logs[0].read_text()
                    self.assertNotIn('never-echo',output)
                    keys=re.findall(r'^\[\s*123 ms\] \[INFO\] (LOG|FPS_OVERLAY|UPSCALE|DISPLAY_FILTER|DISPLAY_WORKER|CAR_LOD|TRACK_DISTANCE|ANISOTROPIC_FILTER|MSAA|TESSELLATION): ',output,re.M)
                    self.assertEqual(len(keys),line_count)
                    self.assertEqual(len(set(keys)),line_count)
                    if line_count:self.assertIn('[INFO] LOG: '+level,output)
                    if text and 'x16' in text:self.assertIn('requested=x16 effective=OFF unsupported; ignored',output)
                    if level=='ERROR':self.assertEqual(output,'')

if __name__=='__main__':unittest.main()
