"""Actual original producer + live native OT hooks; no new NRO/probe suite."""
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import unittest
from test_track_af_base_policy import ROOT, ANGLE, CC


class RealProducerAf(unittest.TestCase):
    def test_actual_producer_af1_control_and_native_feedback(self):
        root=ROOT/'_build/evidence/track-af-integration/base-only';root.mkdir(parents=True,exist_ok=True)
        out=Path(tempfile.mkdtemp(prefix='producer-',dir=root))
        env=os.environ.copy();env['PATH']=str(ANGLE)+os.pathsep+str(CC.parent)+os.pathsep+env['PATH']
        for key in ('TMP','TEMP','TMPDIR'):env[key]=str(out)
        for command in ([sys.executable,str(ROOT/'tools/embed_race_gpu_shaders.py'),str(out)],
                        [sys.executable,str(ROOT/'tools/instrument_live_native_race_gpu.py'),
                         str(ROOT/'src/xport/src/psx_gpu.c'),str(out/'generated_psx_gpu.c')]):
            made=subprocess.run(command,env=env,capture_output=True,text=True,timeout=30)
            self.assertEqual(made.returncode,0,made.stderr)
        source=(ROOT/'tests/test_live_native_race_gpu_hooks.c').read_text()
        needle='assert(glGetError()==GL_NO_ERROR && spot[0]==0 && spot[1]==0 && spot[2]==255);'
        self.assertEqual(source.count(needle),1)
        report='''assert(glGetError()==GL_NO_ERROR); (void)spot;
        RaceTrackAfReport af={0};assert(race_gpu_mesa_track_af_report(live_race_gpu,&af));
        assert(af.applied_jobs && af.applied_pixels && af.rebuilds==1);
        uint64_t h=UINT64_C(14695981039346656037);
        for(size_t i=0;i<sizeof colors;++i)h=(h^colors[i])*UINT64_C(1099511628211);
        printf("REAL-PRODUCER-AF jobs=%u pixels=%u rebuilds=%u rgba=%016llx\\n",
               af.applied_jobs,af.applied_pixels,af.rebuilds,(unsigned long long)h);'''
        source=source.replace(needle,report)
        prefix='''#include <stdbool.h>
#include <stdlib.h>
unsigned switch_live_track_af_request(void){const char *s=getenv("AF_REAL_REQUEST");return s?(unsigned)strtoul(s,NULL,10):0;}
bool switch_live_track_af_reporting(void){const char *s=getenv("AF_REAL_REPORT");return s && *s=='1';}
'''
        fixture=out/'producer.c';fixture.write_text(prefix+source)
        flags=['-std=gnu11','-fms-extensions','-fwrapv','-DTEST_REAL_SCENE_PRODUCER','-DAP_SWITCH',
               '-DXPORT_NATIVE','-O2','-pipe','-flto','-fwhole-program','-fno-builtin-ccos',
               '-fno-builtin-csin','-fno-builtin-catan','-DWND_TITLE="Replay"','-DWND_WIDTH=320',
               '-DWND_HEIGHT=240','-DFIELD_RATE=60','-DAP_X64']
        includes=[out,ROOT/'tests',ROOT/'tests/presenter_host',ROOT/'src/xport/src',ROOT/'replay',
                  ROOT/'src/platform/switch',Path('C:/devkitPro/portlibs/switch/include')]
        files=[fixture,ROOT/'src/platform/switch/race_gpu_mesa.c',ROOT/'src/platform/switch/race_gpu_store.c',ROOT/'replay/replay.c']
        files += [ROOT/('src/'+name+'.c') for name in ('game_race_scene_packets','game_race_scene_subdivide_ft',
            'game_race_scene_subdivide_gt','game_race_scene_clip_ft','game_race_scene_clip_gt','game_race_scene',
            'game_race_controls','draft_agent2','draft_agent3')]
        files += [ROOT/'src/xport/src/psx.c',ANGLE/'libEGL.dll',ANGLE/'libGLESv2.dll']
        exe=out/'producer.exe';command=[str(CC),*flags,*['-I'+str(i) for i in includes],*[str(p) for p in files],'-o',str(exe)]
        built=subprocess.run(command,env=env,capture_output=True,text=True,timeout=90)
        (out/'compile.json').write_text(json.dumps({'command':command,'returncode':built.returncode,'diagnostics':built.stdout+built.stderr},indent=2))
        self.assertEqual(built.returncode,0,built.stderr[:4000])
        results=[]
        for backend in ('0x320D','0x3450'):
            hashes=[]
            for ratio in ('1','16'):
                e={**env,'DRACER_ANGLE_BACKEND':backend,'AF_REAL_REQUEST':ratio,'AF_REAL_REPORT':'1' if ratio=='1' else '0'}
                run=subprocess.run([str(exe),'--perspective','0'],env=e,capture_output=True,text=True,timeout=60)
                (out/(backend+'-af'+ratio+'.txt')).write_text(run.stdout+run.stderr)
                self.assertEqual(run.returncode,0,run.stdout+run.stderr)
                lines=[line for line in (run.stdout+run.stderr).splitlines() if line.startswith('Track AF base-only:')]
                self.assertEqual(len(lines),1 if ratio=='1' else 0)
                if lines:
                    self.assertLess(len(lines[0]),512)
                    self.assertIn('status=applied',lines[0]);self.assertIn('cache-hits-submitted=',lines[0])
                    self.assertIn('af-extra-submits=',lines[0])
                match=re.search(r'REAL-PRODUCER-AF jobs=(\d+) pixels=(\d+) rebuilds=(\d+) rgba=([0-9a-f]+)',run.stdout)
                self.assertIsNotNone(match,run.stdout)
                assert match is not None
                jobs,pixels,rebuilds,digest=match.groups();hashes.append(digest)
                results.append({'backend':backend,'request':int(ratio),'jobs':int(jobs),'pixels':int(pixels),
                                'rebuilds':int(rebuilds),'rgba_fnv64':digest})
            self.assertNotEqual(hashes[0],hashes[1],'STOP: actual producer base-only AF has no visible effect')
        (out/'results.json').write_text(json.dumps(results,indent=2))
        print('real producer evidence:',out)


if __name__=='__main__':unittest.main()
