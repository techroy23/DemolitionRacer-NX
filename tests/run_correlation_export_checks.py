"""Actual generated GPU + platform exporter + production logger volume contract.
No private payloads required. Outputs must use a fresh explicit directory.
"""
from pathlib import Path
import json,os,re,subprocess,sys,time
ROOT=Path(__file__).resolve().parents[1]
OUT=Path(os.environ['DRACER_EXPORT_OUT']);OUT.mkdir(parents=True,exist_ok=True)
CC=os.environ.get('CC','C:/msys64/ucrt64/bin/gcc.exe')
ANGLE=Path(os.environ['ANGLE'])
def source(name,revision):
    return (ROOT/name).read_text() if revision=='candidate' else subprocess.check_output(['git','show',revision+':'+name],cwd=ROOT).decode()
def function(text,signature):
    start=text.index(signature);opening=text.index('{',start);end=opening+1;depth=1
    while depth:depth+=(text[end]=='{')-(text[end]=='}');end+=1
    return text[start:end]
rows=[]
for name,revision in [('baseline','c249b899'),('known-bad','e125ff7'),('candidate','candidate')]:
    directory=OUT/name;directory.mkdir(exist_ok=True)
    for path in ('src/platform/switch/live_native_race_gpu.inc','tools/instrument_live_native_race_gpu.py'):
        (directory/Path(path).name).write_text(source(path,revision))
    if name!='baseline':
        core=source('src/platform/switch/race_correlation.inc',revision)
        if name=='candidate' and os.environ.get('DRACER_EXPORT_MUTE')=='1':
            core=core.replace('if (!switch_race_correlation_active()) return;','return; /* private publication mutation */',1)
        (directory/'race_correlation.inc').write_text(core)
    subprocess.run([sys.executable,str(directory/'instrument_live_native_race_gpu.py'),str(ROOT/'src/xport/src/psx_gpu.c'),str(directory/'generated_psx_gpu.c')],check=True)
    subprocess.run([sys.executable,str(ROOT/'tools/embed_race_gpu_shaders.py'),str(directory)],check=True)
    platform=source('src/platform/switch/platform.c',revision)
    logger=function(platform,'static void switch_log(DiagnosticLevel level, const char *format, ...)\n')
    profile=platform.split('/* Per-race iteration window; reset on display scope transitions. */',1)[1].split('static void close_diagnostics',1)[0]
    fixture=source('tests/test_live_native_race_gpu_hooks.c','candidate')
    fixture=fixture.replace('#include "diagnostics.c"','')
    original=function(fixture,'void switch_live_race_gpu_debug(')
    fixture=fixture.replace(original,'void switch_live_race_gpu_debug(const char *message) { ++emissions; if (!strncmp(message,"Race correlation ",17)) ++correlation_emissions; switch_log(DIAGNOSTICS_DEBUG,"%s",message); }')
    fixture=fixture.replace('uint64 xport_timer_get(void){return 0;}','uint64 xport_timer_get(void){return export_clock;}')
    fixture=fixture.replace('int main(int argc,char **argv)','int unused_hook_main(int argc,char **argv)')
    # Baseline has no recorder. Existing helper functions remain compiled, unused.
    if name=='baseline':
        fixture=fixture.replace('#include "live_native_race_perf.inc"','#define switch_race_correlation_update(...) ((void)0)\n#include "live_native_race_perf.inc"')
    prefix=r'''
#include <stdio.h>
#include <stdint.h>
#include <stdarg.h>
#include <stdbool.h>
#include <assert.h>
#include <io.h>
#include "diagnostics.h"
static uint64_t export_clock;
static unsigned formats,writes,flushes,emissions,correlation_emissions;
static size_t sink_bytes;
static int measured_snprintf(char *out,size_t size,const char *format,...) {
    ++formats; va_list arguments;va_start(arguments,format);
    int result=vsnprintf(out,size,format,arguments);va_end(arguments);return result;
}
static int measured_vsnprintf(char *out,size_t size,const char *format,va_list arguments) {
    ++formats;return vsnprintf(out,size,format,arguments);
}
static size_t measured_fwrite(const void *data,size_t size,size_t count,FILE *file) {
    ++writes;sink_bytes+=size*count;export_clock+=100+size*count;return fwrite(data,size,count,file);
}
static int measured_fflush(FILE *file) { ++flushes;export_clock+=700;return fflush(file); }
#define snprintf measured_snprintf
#define vsnprintf measured_vsnprintf
#define fwrite measured_fwrite
#define fflush measured_fflush
#include "diagnostics.c"
#define fsync _commit
static DiagnosticLevel diagnostic_threshold=DIAGNOSTICS_DEBUG;
static FILE *diagnostic_log;
static DiagnosticBatch diagnostic_batch;
static char diagnostic_path[160]="export-fixture";
static uint64_t presented_frames,race_id=1;
static unsigned race_level=1,race_circuit=1,collision_response_count;
static uint64_t collision_response_total,collision_response_peak;
static bool race_display_active;
static void switch_log(DiagnosticLevel level,const char *format,...);
'''
    suffix=r'''
static void fill_capture(unsigned requested) {
#ifdef DRACER_RACE_CORRELATION_H
    if(!requested)return;
    switch_race_correlation_update(100,0,3,0,1,1);
    for(unsigned index=1;index<requested && index<8192;++index)
        switch_race_correlation_event(RACE_CORRELATION_STORE,101+index,6000,512,624,0x100010,0,0);
    if(requested>8192) {
        for(unsigned index=0;index<33;++index) switch_race_correlation_update(17000100+index,0,0,0,0,1);
        switch_race_correlation_update(18000100,0,0,0,1,1);
        for(unsigned index=8193;index<requested;++index)
            switch_race_correlation_event(RACE_CORRELATION_POLL,18000101+index,16667,2,3000,800,17,0);
    }
#else
    (void)requested;
#endif
}
int main(int argc,char **argv) {
    unsigned requested=argc>1?(unsigned)strtoul(argv[1],NULL,10):10240;
    diagnostic_log=fopen("export.log","w+b");assert(diagnostic_log);
    begin_race_profile();reset_race_profile();switch_live_race_gpu_scope(true);
    /* Scope-entry ownership marker predates live capture, as in production. */
    assert(!fclose(diagnostic_log));diagnostic_log=fopen("export.log","w+b");assert(diagnostic_log);
    formats=writes=flushes=emissions=correlation_emissions=0;sink_bytes=0;
    fill_capture(requested);
    export_clock=2000100;presented_frames=120;
    switch_record_race_profile(300,400,500);
    switch_race_perf_add(RACE_CPU_TRACK,123);switch_race_perf_report();
    assert(!formats && !writes && !flushes && ftell(diagnostic_log)==0);
    race_display_active=true;export_deferred_race_diagnostics();assert(!formats);
    race_display_active=false;live_race_gpu=(Gpu *)(uintptr_t)1;
    export_deferred_race_diagnostics();assert(!formats);live_race_gpu=NULL;
    export_clock+=30000;presented_frames+=2;
    switch_record_race_profile(100,200,300);
    switch_race_perf_add(RACE_CPU_TRACK,321);
    capture_race_profile(true);capture_race_perf(true);switch_live_race_gpu_scope(false);
    /* Identical initialized original snapshots, API payload, startup and close
     * coverage across all three revisions; no GPU call is fabricated here. */
    perf_samples[0].has_gpu=true;perf_samples[0].gpu.jobs=37;
    perf_samples[0].gpu.dispatches=11;perf_samples[0].read.count=2;perf_samples[0].read.bytes=1024;
    deferred_startup_pending=true;deferred_startup_scope_id=1;deferred_startup_sample_us=150;
    deferred_startup_outcome="numeric-fixture";deferred_startup_marks.seen=1;
    deferred_startup_marks.marks[0]=100000;
    deferred_coverage_pending=true;deferred_coverage_sample_us=2030100;deferred_coverage[0].recorded=7;
    assert(perf_tail && profile_tail);
    export_clock=900000000;
    export_deferred_race_diagnostics();
    unsigned measured_formats=formats,measured_writes=writes,measured_flushes=flushes;
    uint64_t cost=export_clock-900000000;
    assert(!diagnostic_batch.log && !profile_count && !perf_count && !perf_tail);
    fclose(diagnostic_log);
    printf("{\"requested\":%u,\"formats\":%u,\"writes\":%u,\"flushes\":%u,\"emissions\":%u,\"correlation_emissions\":%u,\"sink_bytes\":%zu,\"injected_us_including_marker\":%llu}\n",requested,measured_formats,measured_writes,measured_flushes,emissions,correlation_emissions,sink_bytes,(unsigned long long)cost);
    return 0;
}
'''
    (directory/'export.c').write_text(prefix+fixture+'\n'+logger+'\n'+profile+suffix)
    flags=['-std=gnu11','-fms-extensions','-fwrapv','-O2','-pipe','-flto','-fwhole-program','-fno-builtin-ccos','-fno-builtin-csin','-fno-builtin-catan','-DWND_TITLE="Replay"','-DWND_WIDTH=320','-DWND_HEIGHT=240','-DFIELD_RATE=60','-DAP_X64']
    includes=[directory,ROOT/'tests',ROOT/'tests/presenter_host',ROOT/'src/xport/src',ROOT/'replay',ROOT/'src/platform/switch',Path('C:/devkitPro/portlibs/switch/include')]
    command=[CC,*flags,*['-I'+str(path) for path in includes],str(directory/'export.c'),str(ROOT/'src/platform/switch/race_gpu_mesa.c'),str(ROOT/'src/platform/switch/race_gpu_store.c'),str(ROOT/'replay/replay.c'),str(ANGLE/'libEGL.dll'),str(ANGLE/'libGLESv2.dll'),'-o',str(directory/'export.exe')]
    environment=dict(os.environ,PATH=str(ANGLE)+';C:/msys64/ucrt64/bin;'+os.environ['PATH'])
    with (directory/'compile.txt').open('wb') as log:subprocess.run(command,stdout=log,stderr=subprocess.STDOUT,check=True,env=environment)
    for count in (0,1,113,8192,10240):
        start=time.perf_counter()
        result=subprocess.run([str(directory/'export.exe'),str(count)],cwd=directory,env=environment,capture_output=True,text=True)
        (directory/f'run-{count}.txt').write_text(result.stdout+result.stderr);result.check_returncode()
        row=json.loads(result.stdout);row.update(variant=name,host_elapsed_seconds=time.perf_counter()-start)
        text=(directory/'export.log').read_text();(directory/f'export-{count}.log').write_text(text)
        lines=text.splitlines(keepends=True);correlation=[line for line in lines if 'Race correlation ' in line]
        row.update(total_bytes=len(text.encode()),correlation_lines=len(correlation),correlation_bytes=sum(len(line.encode()) for line in correlation))
        assert row['correlation_emissions']==row['correlation_lines']
        marker=re.search(r'Deferred diagnostic batch export-us=(\d+)',text);assert marker
        row['combined_us_excluding_marker']=int(marker[1])
        assert row['combined_us_excluding_marker']==row['injected_us_including_marker']-700
        # Actual fwrite drains cost 100 us + one us/byte, every fflush 700 us.
        assert row['combined_us_excluding_marker']==row['sink_bytes']+100*row['writes']+700*(row['flushes']-1)
        rows.append(row);print(row,flush=True)
(OUT/'results.json').write_text(json.dumps(rows,indent=2))
for count in (0,1,113,8192,10240):
    texts=[]
    for variant in ('baseline','known-bad','candidate'):
        lines=(OUT/variant/f'export-{count}.log').read_text().splitlines()
        texts.append([re.sub(r'^\[\s*\d+ ms\]', '[<export-time> ms]', re.sub(r'export-us=\d+','export-us=<measured>',line)) for line in lines if 'Race correlation ' not in line])
    assert texts[0]==texts[1]==texts[2],f'Original snapshot/tail lines changed at {count}'
full=next(row for row in rows if row['variant']=='known-bad' and row['requested']==10240)
assert full['correlation_lines']>32 and full['correlation_bytes']>8192
for row in reversed(rows):
    if row['variant']=='candidate':
        assert row['correlation_lines']<=32 and row['correlation_bytes']<=8192,row
        if row['requested']:
            assert f"summarized-records={row['requested']} dropped=0" in (OUT/'candidate'/f"export-{row['requested']}.log").read_text(), 'Full-buffer publication missing from actual exporter'
print('Original ordered snapshots/tails unchanged; candidate correlation volume contract passed')
