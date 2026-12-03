"""Narrow startup cache lifecycle against both real ANGLE backends."""
import json,os,subprocess,sys,tempfile,unittest
from pathlib import Path
from test_track_af_base_policy import ROOT,ANGLE,CC
OUT=ROOT/'_build/evidence/track-af-integration/base-only/startup-prewarm'
class StartupPrewarm(unittest.TestCase):
    def test_requested_pair_warm_before_first_race(self):
        OUT.mkdir(parents=True,exist_ok=True)
        out=Path(tempfile.mkdtemp(prefix='cache-',dir=OUT))
        env=os.environ.copy();env['PATH']=str(ANGLE)+os.pathsep+str(CC.parent)+os.pathsep+env['PATH']
        subprocess.run([sys.executable,str(ROOT/'tools/embed_race_gpu_shaders.py'),str(out)],env=env,check=True,capture_output=True)
        exe=out/'cache.exe'
        cmd=[str(CC),'-std=c11','-O2','-Wall','-Wextra','-Werror','-IC:/devkitPro/portlibs/switch/include',
             '-I'+str(ROOT/'replay'),'-I'+str(ROOT/'src/platform/switch'),'-I'+str(out),
             str(ROOT/'tests/test_race_program_cache.c'),str(ROOT/'src/platform/switch/race_gpu_store.c'),str(ROOT/'replay/replay.c'),
             str(ANGLE/'libEGL.dll'),str(ANGLE/'libGLESv2.dll'),'-lm','-o',str(exe)]
        build=subprocess.run(cmd,env=env,capture_output=True,text=True,timeout=60)
        (out/'compile.json').write_text(json.dumps({'command':cmd,'returncode':build.returncode,'diagnostics':build.stdout+build.stderr},indent=2))
        self.assertEqual(build.returncode,0,build.stderr)
        for backend in ('0x320D','0x3450'):
            env['DRACER_ANGLE_BACKEND']=backend
            run=subprocess.run([str(exe)],env=env,capture_output=True,text=True,timeout=60)
            (out/(backend+'.log')).write_text(run.stdout+run.stderr)
            self.assertEqual(run.returncode,0,run.stdout+run.stderr)
            self.assertIn('AF startup: requested pair warm before both races',run.stdout)
        platform=(ROOT/'src/platform/switch/platform.c').read_text()
        self.assertIn('const unsigned af_requested=switch_live_track_af_request();',platform)
        self.assertIn('prepared && race_gpu_mesa_prepare_track_af(generation,af_requested,af_debug)',platform)
        print('Startup cache evidence:',out)
if __name__=='__main__':unittest.main()
