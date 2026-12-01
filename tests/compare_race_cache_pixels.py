"""Offline full-byte differential gate; NEVER linked into the shipped NRO.
Compare 9315836's backend with the working backend on real generated hooks.
Usage: verified-Hermes-python tests/compare_race_cache_pixels.py
Private capture is optional positional argument; it is read-only, never embedded.
"""
from pathlib import Path
import hashlib
import json
import os
import subprocess
import sys
ROOT=Path(__file__).resolve().parents[1]
OUT=Path(os.environ.get('DRACER_PARITY_OUT', str(ROOT/'_build/evidence/sequential-fps-investigation/pixel-parity')))
BASELINE=os.environ.get('DRACER_PARITY_BASELINE','9315836')
ANGLE=Path('C:/Users/An2Kin/AppData/Local/hermes/tools/chromium-1208/chrome-win64')
CC='C:/msys64/ucrt64/bin/gcc.exe'
OUT.mkdir(parents=True,exist_ok=True)
env=dict(os.environ,PATH=str(ANGLE)+';C:/msys64/ucrt64/bin;'+os.environ['PATH'])
for key in ('TEMP','TMP','TMPDIR'): env[key]=str(OUT)
helper=r'''
/* Private offline probe: forces completion to compare every byte. */
static void parity_bytes(unsigned kind,unsigned w,unsigned h,const void *p,size_t n) {
 const char *path=getenv("DRACER_PARITY_BYTES"); if(!path) return;
 FILE *f=fopen(path,"ab"); if(!f) abort(); const uint32_t header[]={kind,w,h,(uint32_t)n};
 if(fwrite(header,1,sizeof header,f)!=sizeof header || fwrite(p,1,n,f)!=n || fclose(f)) abort();
}
static void parity_scan(Gpu *gpu,int w,int h) {
 if(!getenv("DRACER_PARITY_BYTES")) return;
 SavedGraphicsState s; if(!capture_graphics_state(&s,gpu->perspective)) abort();
 glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
 for(unsigned i=0;i<(gpu->perspective?2u:1u);++i) {
  size_t n=i?VRAM_BYTES*2u:VRAM_BYTES;
  glBindBuffer(GL_COPY_READ_BUFFER,gpu->buffers[i?DISPLAY_OVERRIDE_BUFFER:VRAM_BUFFER]);
  const void *p=glMapBufferRange(GL_COPY_READ_BUFFER,0,n,GL_MAP_READ_BIT); if(!p) abort();
  parity_bytes(i?2:1,1024,512,p,n); if(!glUnmapBuffer(GL_COPY_READ_BUFFER)) abort();
 }
 glBindFramebuffer(GL_READ_FRAMEBUFFER,gpu->scan_fbo); glBindBuffer(GL_PIXEL_PACK_BUFFER,0);
 for(unsigned i=0;i<COUNT(pack_fields);++i) glPixelStorei(pack_fields[i],i?0:1);
 void *pixels=malloc((size_t)w*h*4u); if(!pixels) abort();
 glReadPixels(0,0,w,h,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
 parity_bytes(3,w,h,pixels,(size_t)w*h*4u); free(pixels);
 if(!check_gl("offline parity") || !restore_graphics_state(&s)) abort();
}
'''
shim=r'''
/* Baseline API adaptation only: preserve original uncached per-race open. */
Gpu *race_gpu_mesa_open_generation(bool p,uint64_t g) {(void)g;return race_gpu_mesa_open_current_with_perspective(p);}
bool race_gpu_mesa_prepare(bool p,uint64_t g) {(void)p;(void)g;return true;}
bool race_gpu_mesa_release_generation(uint64_t g) {(void)g;return true;}
void race_gpu_mesa_diagnostics(Gpu *g,bool enabled) {(void)g;(void)enabled;}
void race_gpu_mesa_report_diagnostics(Gpu *g,void (*emit)(const char *)) {(void)g;(void)emit;}
void race_gpu_mesa_take_diagnostics(Gpu *g,RaceApiTrace *out) {(void)g;memset(out,0,sizeof *out);}
void race_gpu_mesa_format_diagnostics(const RaceApiTrace *t,void (*emit)(const char *)) {(void)t;(void)emit;}
'''
def run(args,log,extra=None):
    e=dict(env);e.update(extra or {})
    with log.open('wb') as f: p=subprocess.run([str(a) for a in args],cwd=ROOT,env=e,stdout=f,stderr=subprocess.STDOUT)
    if p.returncode: raise RuntimeError(f'{log}: exit {p.returncode}')
for variant in ('baseline','candidate'):
    d=OUT/variant;d.mkdir(exist_ok=True)
    run([sys.executable,ROOT/'tools/embed_race_gpu_shaders.py',d],d/'embed.log')
    run([sys.executable,ROOT/'tools/instrument_live_native_race_gpu.py',ROOT/'src/xport/src/psx_gpu.c',d/'generated_psx_gpu.c'],d/'generate.log')
    if variant=='baseline':
        source=subprocess.check_output(['git','show',BASELINE+':src/platform/switch/race_gpu_mesa.c'],cwd=ROOT).decode()
        if BASELINE!='9315836':
            (d/'live_native_race_gpu.inc').write_bytes(subprocess.check_output(['git','show',BASELINE+':src/platform/switch/live_native_race_gpu.inc'],cwd=ROOT))
            (d/'baseline_adapter.h').write_text('''#include <stdint.h>
/* Only the new test entry calls this no-op on an old diagnostic baseline. */
static inline void switch_race_correlation_update(uint64_t a,uint32_t b,uint32_t c,uint32_t d,uint32_t e,uint32_t f) {(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;}
''')
    else: source=(ROOT/'src/platform/switch/race_gpu_mesa.c').read_text()
    source=source.replace('void race_gpu_mesa_close(Gpu *gpu) {',helper+'\nvoid race_gpu_mesa_close(Gpu *gpu) {')
    source=source.replace('    return gpu->scan_texture;','    parity_scan(gpu,cw,ch);\n    return gpu->scan_texture;')
    source=source.replace('    ++gpu->counts.store_reads;','    parity_bytes(4,w,h,padded,(size_t)pairs*h*4u);\n    ++gpu->counts.store_reads;')
    source=source.replace('    gpu->counts.boundary_bytes=VRAM_BYTES;','    gpu->counts.boundary_bytes=VRAM_BYTES;\n    parity_bytes(5,1024,512,gpu->boundary,VRAM_BYTES);')
    if variant=='baseline' and BASELINE=='9315836': source+=shim
    (d/'backend.c').write_text(source)
    flags=['-std=gnu11','-fms-extensions','-fwrapv','-DTEST_REAL_SCENE_PRODUCER','-DAP_SWITCH','-DXPORT_NATIVE','-O2','-pipe','-flto','-fwhole-program','-fno-builtin-ccos','-fno-builtin-csin','-fno-builtin-catan','-DWND_TITLE="Replay"','-DWND_WIDTH=320','-DWND_HEIGHT=240','-DFIELD_RATE=60','-DAP_X64']
    if variant=='baseline' and BASELINE!='9315836': flags += ['-include',str(d/'baseline_adapter.h')]
    includes=[d,ROOT/'tests/presenter_host',ROOT/'src/xport/src',ROOT/'replay',ROOT/'src/platform/switch',Path('C:/devkitPro/portlibs/switch/include')]
    files=[ROOT/'tests/test_live_native_race_gpu_hooks.c',d/'backend.c',ROOT/'src/platform/switch/race_gpu_store.c',ROOT/'replay/replay.c']
    files += [ROOT/('src/'+p+'.c') for p in ('game_race_scene_packets','game_race_scene_subdivide_ft','game_race_scene_subdivide_gt','game_race_scene_clip_ft','game_race_scene_clip_gt','game_race_scene','game_race_controls','draft_agent2','draft_agent3')]
    files += [ROOT/'src/xport/src/psx.c',ANGLE/'libEGL.dll',ANGLE/'libGLESv2.dll']
    run([CC,*flags,*['-I'+str(i) for i in includes],*files,'-o',d/'fixture.exe'],d/'compile.log')
cases=[['--hazards'],['--sidecar'],['--texture-parity','raw'],['--texture-parity','modulated']]
cases += [['--perspective',str(i)] for i in range(7)]
cases += [['--diagonal',str(i)] for i in range(2)]
cases += [['--quad','0'],['--car','0'],['--near','0']]
if len(sys.argv)>1: cases += [[str(Path(sys.argv[1]).resolve())]]
results=[]
for backend in ('0x320D','0x3450'):
    for index,case in enumerate(cases):
        paths=[]
        for variant in ('baseline','candidate'):
            d=OUT/variant;dump=d/f'{backend}-{index}.bin';dump.unlink(missing_ok=True)
            run([d/'fixture.exe',*case],d/f'{backend}-{index}.log',{'DRACER_ANGLE_BACKEND':backend,'DRACER_PARITY_BYTES':str(dump)})
            paths.append(dump)
        assert paths[0].exists()==paths[1].exists(), 'Only one backend emitted pixels'
        a,b=[p.read_bytes() if p.exists() else b'' for p in paths]
        assert a==b, f'FULL BYTE MISMATCH {backend} {case}'
        results.append({'backend':backend,'case':case,'bytes':len(a),'sha256':hashlib.sha256(a).hexdigest()})
        print('Exact',backend,case,len(a),flush=True)
(OUT/'results.json').write_text(json.dumps(results,indent=2))
print('All full VRAM/sidecar/scanout/STORE/handoff differential streams matched:',len(results))
