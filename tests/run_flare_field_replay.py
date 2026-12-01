"""Isolated synthetic flare discriminator; never part of the Switch build.
Usage: verified-python tests/run_flare_field_replay.py
Native GCC and the project's exported ANGLE bundle are required.
"""
from pathlib import Path
import json
import hashlib
import os
import re
import subprocess
import sys
ROOT=Path(__file__).resolve().parents[1]
OUT=Path(os.environ.get('DRACER_FLARE_OUT',str(ROOT/'_build/evidence/sequential-fps-investigation/persona10-flare')))
ANGLE=Path(os.environ.get('ANGLE','C:/Users/An2Kin/AppData/Local/hermes/tools/chromium-1208/chrome-win64'))
CC=os.environ.get('CC','C:/msys64/ucrt64/bin/gcc.exe')
OUT.mkdir(parents=True,exist_ok=True)
environment=dict(os.environ,PATH=str(ANGLE)+';C:/msys64/ucrt64/bin;'+os.environ['PATH'])
for key in ('TEMP','TMP','TMPDIR'): environment[key]=str(OUT)
def run(arguments,log,extra=None):
    env=dict(environment);env.update(extra or {})
    with log.open('wb') as output:
        result=subprocess.run([str(value) for value in arguments],cwd=ROOT,env=env,stdout=output,stderr=subprocess.STDOUT)
    if result.returncode: raise RuntimeError(f'{log}: exit {result.returncode}')
    return log.read_text(errors='replace')
def function(source,signature):
    start=source.index(signature);opening=source.index('{',start);depth=1;end=opening+1
    while depth:
        depth+=(source[end]=='{')-(source[end]=='}');end+=1
    return source[start:end]
build=OUT/'candidate';build.mkdir(exist_ok=True)
run([sys.executable,ROOT/'tools/embed_race_gpu_shaders.py',build],build/'embed.log')
run([sys.executable,ROOT/'tools/instrument_live_native_race_gpu.py',ROOT/'src/xport/src/psx_gpu.c',build/'generated_psx_gpu.c'],build/'generate.log')
consumer=(ROOT/'src/game_race_frame_render.c').read_text()
baseline_consumer=subprocess.check_output(['git','show','c249b899bcda93bd78f60e4f15e851134950ea69:src/game_race_frame_render.c'],cwd=ROOT).decode()
producer=(ROOT/'src/game_race_flare.c').read_text()
extracted='#define R32(a) (*(uint32 *)psx_addr((a),4u))\n#define R16(a) (*(uint16 *)psx_addr((a),2u))\n#define R8(a) (*(uint8 *)psx_addr((a),1u))\n'
extracted+='\n'.join(function(producer,signature) for signature in ('static void flare_link(','static void flare_move('))
extracted+='\n'+function(consumer,'void game_800B3810(')
extracted+='\n'+function(baseline_consumer,'void game_800B3810(').replace('void game_800B3810(','static void baseline_game_800B3810(',1)
extracted+='\n#undef R32\n#undef R16\n#undef R8\n'
(build/'generated_flare_consumer.inc').write_text(extracted)
flags=['-std=gnu11','-fms-extensions','-fwrapv','-DDRACER_FLARE_FIXTURE','-DAP_SWITCH','-DXPORT_NATIVE','-O2','-pipe','-flto','-fwhole-program','-fno-builtin-ccos','-fno-builtin-csin','-fno-builtin-catan','-DWND_TITLE="Replay"','-DWND_WIDTH=320','-DWND_HEIGHT=240','-DFIELD_RATE=60','-DAP_X64']
includes=[build,ROOT/'tests/presenter_host',ROOT/'src/xport/src',ROOT/'replay',ROOT/'src/platform/switch',Path('C:/devkitPro/portlibs/switch/include')]
helper=r'''
/* Offline, non-draining full-byte oracle. Never linked into the NRO. */
bool flare_copy_vram(Gpu *gpu,void *destination) {
    SavedGraphicsState state;
    if(!begin_operation(gpu,&state)) return false;
    glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
    glBindBuffer(GL_COPY_READ_BUFFER,gpu->buffers[VRAM_BUFFER]);
    const void *mapped=glMapBufferRange(GL_COPY_READ_BUFFER,0,VRAM_BYTES,GL_MAP_READ_BIT);
    if(!mapped) return false;
    memcpy(destination,mapped,VRAM_BYTES);
    if(!glUnmapBuffer(GL_COPY_READ_BUFFER)) return false;
    const char *path=getenv("DRACER_FLARE_BYTES");
    if(path) {
        FILE *output=fopen(path,"ab");if(!output) return false;
        if(fwrite(destination,1,VRAM_BYTES,output)!=VRAM_BYTES) return false;
        glBindBuffer(GL_COPY_READ_BUFFER,gpu->buffers[DISPLAY_OVERRIDE_BUFFER]);
        mapped=glMapBufferRange(GL_COPY_READ_BUFFER,0,VRAM_BYTES*2u,GL_MAP_READ_BIT);
        if(!mapped) return false;
        const uint32_t *values=mapped;bool nonzero=false;
        for(unsigned index=0;index<VRAM_BYTES*2u/4u;++index) nonzero|=values[index]!=0;
        if(!nonzero || fwrite(mapped,1,VRAM_BYTES*2u,output)!=VRAM_BYTES*2u) return false;
        if(!glUnmapBuffer(GL_COPY_READ_BUFFER)) return false;
        glBindFramebuffer(GL_READ_FRAMEBUFFER,gpu->scan_fbo);
        glBindBuffer(GL_PIXEL_PACK_BUFFER,0);
        for(unsigned index=0;index<COUNT(pack_fields);++index) glPixelStorei(pack_fields[index],index?0:1);
        uint8_t rgba[320*240*4];
        glReadPixels(0,0,320,240,GL_RGBA,GL_UNSIGNED_BYTE,rgba);
        if(fwrite(rgba,1,sizeof rgba,output)!=sizeof rgba || fclose(output)) return false;
    }
    return end_operation(gpu,&state,true);
}
'''
(build/'backend.c').write_text((ROOT/'src/platform/switch/race_gpu_mesa.c').read_text()+helper)
mutation=os.environ.get('DRACER_FLARE_MUTE_PROBE')=='1'
if not mutation and (build/'live_native_race_gpu.inc').exists():
    raise RuntimeError('Private hook override exists: choose a fresh DRACER_FLARE_OUT, do not reuse mutation evidence')
if mutation:
    # Red-capability check: suppress only RAM record publication in a private
    # generated copy, while retaining actual native OT/STORE/logger execution.
    (build/'live_native_race_gpu.inc').write_text((ROOT/'src/platform/switch/live_native_race_gpu.inc').read_text())
    core=(ROOT/'src/platform/switch/race_correlation.inc').read_text()
    core=core.replace('if (!switch_race_correlation_active()) return;','return; /* isolated test mutation */',1)
    (build/'race_correlation.inc').write_text(core)
files=[ROOT/'tests/test_live_native_race_gpu_hooks.c',build/'backend.c',ROOT/'src/platform/switch/race_gpu_store.c',ROOT/'replay/replay.c',ANGLE/'libEGL.dll',ANGLE/'libGLESv2.dll']
run([CC,*flags,*['-I'+str(path) for path in includes],*files,'-o',build/'fixture.exe'],build/'compile.log')
if mutation:
    run([build/'fixture.exe','--perf-windows'],build/'expected-publication-failure.log',{'DRACER_ANGLE_BACKEND':'0x320D'})
    raise AssertionError('Muted recorder unexpectedly passed actual generated exporter checks')
rows=[]
for backend in ('0x320D','0x3450'):
    floor=run([build/'fixture.exe','--flare',2,1],build/f'{backend}-gather-floor.log',{'DRACER_ANGLE_BACKEND':backend})
    print(floor.strip(),flush=True)
    # Full canonical/512-byte oracles are separate from queue timing.
    byte_paths=[]
    for diagnostic in (0,1):
        dump=build/f'{backend}-parity-{diagnostic}.bin';dump.unlink(missing_ok=True);byte_paths.append(dump)
        text=run([build/'fixture.exe','--flare',0,diagnostic],build/f'{backend}-parity-{diagnostic}.log',{'DRACER_ANGLE_BACKEND':backend,'DRACER_FLARE_PARITY':'1','DRACER_FLARE_BYTES':str(dump)})
        print(text.split('Synthetic exact flare')[-1].strip(),flush=True)
    assert byte_paths[0].read_bytes()==byte_paths[1].read_bytes(), 'Diagnostic changed full VRAM/sidecar/scanout'
    print('Full changing-mask VRAM/nonzero perspective sidecar/scanout bytes matched',backend,byte_paths[0].stat().st_size,hashlib.sha256(byte_paths[0].read_bytes()).hexdigest(),flush=True)
    # All controls warm the same native scanout/STORE before their timer.
    for pair in range(4):
        for control in ((0,1) if pair%2==0 else (1,0)):
            text=run([build/'fixture.exe','--flare',control,1],build/f'{backend}-pair-{pair}-control-{control}.log',{'DRACER_ANGLE_BACKEND':backend})
            match=re.search(r'prefix-completion-us=([\d.]+) consumer-us=([\d.]+) OT-submit-us=([\d.]+) completed-total-us=([\d.]+)',text)
            assert match, text
            row=dict(backend=backend,pair=pair,control=control,**dict(zip(('prefix_completion_us','consumer_us','ot_submit_us','completed_total_us'),map(float,match.groups()))))
            rows.append(row);print(row,flush=True)
(OUT/'results.json').write_text(json.dumps(rows,indent=2))
print('Exact synthetic flare parity and alternating completion controls passed; host CPU times only')
