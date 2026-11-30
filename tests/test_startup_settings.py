import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]

class StartupSettingsTest(unittest.TestCase):
    def test_normalized_allowlisted_lines_and_logoff(self):
        fixture = r'''
#include "diagnostics.h"
#include <assert.h>
#include <string.h>
static void parse(const char *s, DiagnosticSettings *c, bool valid) {
 FILE *f=tmpfile(); assert(f); fputs(s,f); rewind(f);
 assert(diagnostics_parse_settings(f,c)==valid); fclose(f);
}
int main(void) {
 DiagnosticSettings c; char line[192];
 parse("LOG: DEBUG\nFPS_OVERLAY: true\nUPSCALE: x4\nDISPLAY_FILTER: BILINEAR\nDISPLAY_WORKER: true\nCAR_LOD: EXTENDED\nTRACK_DISTANCE: EXTENDED\nANISOTROPIC_FILTER: x16\nMSAA: x4\nTESSELLATION: x32\nSECRET: do-not-echo\n", &c,true);
 const char *expected[]={"LOG: DEBUG","FPS_OVERLAY: true","UPSCALE: x4","DISPLAY_FILTER: BILINEAR","DISPLAY_WORKER: true","CAR_LOD: EXTENDED","TRACK_DISTANCE: EXTENDED",
 "ANISOTROPIC_FILTER: requested=x16 effective=OFF unsupported; ignored", "MSAA: requested=x4 effective=OFF unsupported; ignored", "TESSELLATION: requested=x32 effective=OFF unsupported; ignored"};
 for(unsigned i=0;i<10;++i) { assert(diagnostics_setting_line(&c,i,line,sizeof line)); assert(!strcmp(line,expected[i])); }
 assert(!diagnostics_setting_line(&c,10,line,sizeof line));
 parse("ANISOTROPIC_FILTER: secret-token\nMSAA: x4\nMSAA: x2\nTESSELLATION bad\n",&c,true);
 const char *safe[]={"ANISOTROPIC_FILTER: requested=unrecognized effective=OFF unsupported; ignored", "MSAA: requested=duplicate effective=OFF unsupported; ignored", "TESSELLATION: requested=malformed effective=OFF unsupported; ignored"};
 for(unsigned i=0;i<3;++i) { assert(diagnostics_setting_line(&c,7+i,line,sizeof line)); assert(!strcmp(line,safe[i])); }
 assert(diagnostics_parse_settings(NULL,&c));
 assert(diagnostics_setting_line(&c,2,line,sizeof line)&&!strcmp(line,"UPSCALE: FIT"));
 assert(!diagnostics_setting_line(&c,7,line,sizeof line));
 parse("LOG: DEBUG\nUPSCALE: x7\n",&c,false); assert(c.level==DIAGNOSTICS_INFO && c.upscale==0);
 parse("LOG: DEBUG\nLOG: INFO\n",&c,false); assert(c.level==DIAGNOSTICS_INFO);
 parse("LOG: false\n",&c,true); assert(c.level==DIAGNOSTICS_OFF);
 parse("LOG: false\nUPSCALE: x7\n",&c,false); assert(c.level==DIAGNOSTICS_OFF);
 parse("LOG: false\nLOG: DEBUG\n",&c,false); assert(c.level==DIAGNOSTICS_OFF);
 FILE *out=tmpfile(); assert(diagnostics_write(out,c.level,DIAGNOSTICS_INFO,"hidden")); assert(ftell(out)==0); fclose(out);
 return 0;
}
'''
        with tempfile.TemporaryDirectory() as temp:
            source=Path(temp)/'startup.c'; exe=Path(temp)/'startup.exe'
            source.write_text(fixture)
            subprocess.run([os.environ.get('CC','gcc'),'-std=c11','-Werror=implicit-function-declaration','-I',str(ROOT/'src/platform/switch'),str(source),str(ROOT/'src/platform/switch/diagnostics.c'),'-o',str(exe)],check=True)
            subprocess.run([str(exe)],check=True)

    def test_real_startup_parses_before_exclusive_log_creation(self):
        source=(ROOT/'src/platform/switch/platform.c').read_text()
        body=source.split('static void start_diagnostics(void)\n{',1)[1].split('void switch_record_collision_response',1)[0]
        self.assertLess(body.index('diagnostics_parse_settings'),body.index('if (diagnostic_threshold == DIAGNOSTICS_OFF)'))
        self.assertLess(body.index('if (diagnostic_threshold == DIAGNOSTICS_OFF)'),body.index('O_CREAT | O_EXCL'))
        self.assertIn('diagnostics_setting_line',body)
        self.assertIn('switch_log(DIAGNOSTICS_INFO, "%s", setting_line)',body)

if __name__=='__main__': unittest.main()
