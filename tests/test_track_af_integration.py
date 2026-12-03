"""Changed-path AF GPU integration only, isolated shaders/output directories."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from test_track_af_base_policy import ROOT, ANGLE, CC
OUT=ROOT/'_build/evidence/track-af-integration/base-only'


class TrackAfIntegration(unittest.TestCase):
    def test_af_settings(self):
        OUT.mkdir(parents=True, exist_ok=True)
        output=Path(tempfile.mkdtemp(prefix='settings-',dir=OUT));exe=output/'settings.exe'
        env=os.environ.copy();env['PATH']=str(CC.parent)+os.pathsep+env['PATH']
        command=[str(CC),'-std=c11','-O2','-I'+str(ROOT/'src/platform/switch'),
                 str(ROOT/'tests/track_af_settings_host.c'),str(ROOT/'src/platform/switch/diagnostics.c'),'-o',str(exe)]
        build=subprocess.run(command,env=env,capture_output=True,text=True,timeout=30)
        self.assertEqual(build.returncode,0,build.stderr[:2000])
        run=subprocess.run([str(exe),str(output/'fixture.txt')],env=env,capture_output=True,text=True,timeout=30)
        (output/'results.txt').write_text(run.stdout+run.stderr)
        self.assertEqual(run.returncode,0,run.stdout+run.stderr)
        print('AF settings evidence:',output)

    def test_ordered_base_af_and_canonical_isolation(self):
        OUT.mkdir(parents=True, exist_ok=True)
        output = Path(tempfile.mkdtemp(prefix='integration-', dir=OUT))
        env = os.environ.copy()
        env['PATH'] = str(ANGLE) + os.pathsep + str(CC.parent) + os.pathsep + env['PATH']
        embed = subprocess.run([sys.executable, str(ROOT/'tools/embed_race_gpu_shaders.py'), str(output)],
                               env=env, capture_output=True, text=True)
        self.assertEqual(embed.returncode, 0, embed.stderr)
        exe = output/'integration.exe'
        wrapper = output/'backend-wrapper.c'
        prefix = ('#include <EGL/egl.h>\n#include <GLES3/gl31.h>\n#include <string.h>\n'
            'extern int af_test_fail_textures,af_test_hide_extension;\n'
            'static void test_textures(GLsizei n,GLuint *p){if(af_test_fail_textures)memset(p,0,(size_t)n*sizeof *p);else glGenTextures(n,p);}\n'
            'static const GLubyte *test_extensions(GLenum n,GLuint i){return af_test_hide_extension && n==GL_EXTENSIONS?(const GLubyte*)"masked":glGetStringi(n,i);}\n'
            '#define glGenTextures test_textures\n#define glGetStringi test_extensions\n')
        tail = ('\nvoid af_test_poison_cache(void){PreparedProgram *p=&prepared_programs[2];'
                'GLint old;glGetIntegerv(GL_CURRENT_PROGRAM,&old);glUseProgram(p->program);'
                'glUniform1i(p->batch_configuration,1);glUseProgram((GLuint)old);}\n')
        wrapper.write_text(prefix+'#include "'+(ROOT/'src/platform/switch/race_gpu_mesa.c').as_posix()+'"\n'+tail)
        command = [str(CC), '-std=c11', '-O2', '-DTRACK_AF_INTEGRATION',
                   '-IC:/devkitPro/portlibs/switch/include', '-I'+str(ROOT/'tests'),
                   '-I'+str(ROOT/'replay'), '-I'+str(ROOT/'src/platform/switch'), '-I'+str(output),
                   str(ROOT/'tests/track_af_base_host.c'), str(wrapper),
                   str(ROOT/'src/platform/switch/race_gpu_store.c'), str(ROOT/'replay/replay.c'),
                   str(ANGLE/'libEGL.dll'), str(ANGLE/'libGLESv2.dll'), '-lm', '-o', str(exe)]
        built = subprocess.run(command, env=env, capture_output=True, text=True, timeout=60)
        (output/'compile.json').write_text(json.dumps({'command':command,'returncode':built.returncode,
                                                     'diagnostics':built.stdout+built.stderr}, indent=2))
        self.assertEqual(built.returncode, 0, built.stderr[:5000])
        for backend in ('0x320D', '0x3450'):
            run = subprocess.run([str(exe),backend,'16'],env=env,capture_output=True,text=True,timeout=60)
            (output/(backend+'.txt')).write_text(run.stdout+run.stderr)
            self.assertEqual(run.returncode,0,run.stdout+run.stderr)
            self.assertIn('integration-canonical-store-handoff=PASS',run.stdout)
        source = (ROOT/'src/platform/switch/race_gpu_mesa.c').read_text()
        needle = 'track_af_after(gpu,jobs,count);'
        self.assertEqual(source.count(needle),1)
        mutated = output/'mutation-direct-invalidation.c'
        mutated.write_text(prefix+source.replace(needle,'/* mutation: omit direct-write invalidation */')+tail)
        mutant_exe = output/'mutation.exe'
        mutant_command = [str(mutated) if p==str(wrapper) else str(mutant_exe) if p==str(exe) else p for p in command]
        compiled = subprocess.run(mutant_command,env=env,capture_output=True,text=True,timeout=60)
        self.assertEqual(compiled.returncode,0,compiled.stderr[:2000])
        killed = subprocess.run([str(mutant_exe),'0x320D','16'],env=env,capture_output=True,text=True,timeout=60)
        (output/'mutation-direct-invalidation.txt').write_text(killed.stdout+killed.stderr)
        self.assertNotEqual(killed.returncode,0,'same-valued invalidation mutation survived')
        self.assertIn('stats.rebuilds==++expected_rebuilds',killed.stdout+killed.stderr)
        print('integration evidence:',output)


if __name__ == '__main__':
    unittest.main()
