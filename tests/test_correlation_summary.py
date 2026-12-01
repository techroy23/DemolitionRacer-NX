"""Summary arithmetic and all retained lengths; actual recorder integration lives
in run_correlation_export_checks.py (this isolates reduction edge cases)."""
from pathlib import Path
import os,subprocess,tempfile,unittest
ROOT=Path(__file__).resolve().parents[1]
class CorrelationSummaryTest(unittest.TestCase):
    def test_statistics_and_every_capacity_with_maximum_numeric_values(self):
        source=r'''
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "race_correlation.h"
static uint64_t xport_timer_get(void) { return 0; }
static bool switch_live_race_gpu_diagnostics(void) { return true; }
static unsigned lines,bytes;
static void switch_live_race_gpu_debug(const char *text) {
    assert(strlen(text)<319); ++lines;bytes+=(unsigned)strlen(text)+33;
}
#include "race_correlation.inc"
static void event(RaceCorrelationSummary *summary,unsigned kind,unsigned update,uint64_t time,
    unsigned a,unsigned b,unsigned c,unsigned d,unsigned e,unsigned f) {
    RaceCorrelationEvent value={time,update,kind,{a,b,c,d,e,f}};
    race_correlation_summarize(summary,&value);
}
int main(void) {
    RaceCorrelationSummary summary={0};
    event(&summary,RACE_CORRELATION_STORE,1,100,999,512,0,0,0,0);
    event(&summary,RACE_CORRELATION_COPY_SUBMIT,1,110,0,0,0,0,0,0);
    event(&summary,RACE_CORRELATION_STORE,2,130,4000,512,0,0,0,0);
    event(&summary,RACE_CORRELATION_STORE,2,125,16000,512,0,0,0,0);
    assert(summary.store.total==20999 && summary.store.minimum==999 && summary.store.maximum==16000);
    assert(summary.store_bytes==1536 && summary.store.count==3);
    assert(summary.store_buckets[0]==1 && summary.store_buckets[2]==1 && summary.store_buckets[4]==1);
    assert(summary.matched_stores==1 && summary.predecessor_unobserved==2);
    event(&summary,RACE_CORRELATION_PROJECTION,2,140,0,0,0,1,1,0);
    event(&summary,RACE_CORRELATION_PROJECTION,2,141,1,0,0xffffffffu,0x80000001u,0,0);
    event(&summary,RACE_CORRELATION_PROJECTION,3,150,1,0,10,1,0,0);
    assert(summary.disabled==1 && summary.zero_point==1 && summary.depth_reject==1 && summary.positive_depth==1);
    assert(summary.flagged==2 && summary.flags_or==0x80000001u && summary.flags_and==1);
    assert(summary.flag_bits[0]==2 && summary.flag_bits[31]==1);
    event(&summary,RACE_CORRELATION_POLL,3,160,100,3,20,30,10,0);
    event(&summary,RACE_CORRELATION_POLL,3,170,200,1,25,35,11,0);
    event(&summary,RACE_CORRELATION_ZERO_POLLS,3,175,19,87,0,0,0,0);
    assert(summary.fields==4 && summary.multifield==1 && summary.maximum_fields==3);
    assert(summary.field_first==10 && summary.field_last==11 && summary.poll_elapsed==300);
    assert(summary.first_poll_us==160 && summary.last_poll_us==170 && summary.zero_polls==19 && summary.zero_elapsed==87);
    assert(summary.service.total==45 && summary.present.total==65);
    event(&summary,RACE_CORRELATION_FLARE_RESULT,3,180,0,256,1,1,0,0);
    event(&summary,RACE_CORRELATION_FLARE_RESULT,4,190,1,0,0,1,0,0);
    assert(summary.flare_store==2 && summary.conditional==1 && summary.brightness_total==256 && summary.brightness_min==0 && summary.brightness_max==256);
    event(&summary,RACE_CORRELATION_SCANOUT,4,200,7,4,264u<<16,0x00f00140,0,0);
    assert(summary.scanout_y264==1 && summary.scanout.total==7 && !summary.scanout_rejected);
    event(&summary,99,5,210,0,0,0,0,0,0); assert(summary.unknown==1);
    /* Every length, initialized maximal values, no silent line truncation.
     * This deliberately bypasses capture only to exhaust the reduction domain. */
    for(unsigned index=0;index<RACE_CORRELATION_CAPACITY;++index) {
        correlation.events[index]=(RaceCorrelationEvent){UINT64_MAX-index,UINT32_MAX-index,index%RACE_CORRELATION_KINDS,
            {UINT32_MAX,UINT32_MAX,UINT32_MAX,UINT32_MAX,UINT32_MAX,UINT32_MAX}};
    }
    correlation.scope_id=correlation.origin_us=correlation.recurring_origin_us=UINT64_MAX;
    correlation.dropped=correlation.capture_us=correlation.capture_peak_us=correlation.inactive_updates=UINT64_MAX;
    unsigned maximum_bytes=0;
    for(unsigned count=0;count<=RACE_CORRELATION_CAPACITY;++count) {
        correlation.count=count;correlation.burst_counts[0]=count<8192?count:8192;
        correlation.burst_counts[1]=count-correlation.burst_counts[0];
        lines=bytes=0;race_correlation_export();
        assert(!correlation.count && lines<=32 && bytes<=8192);
        if(bytes>maximum_bytes)maximum_bytes=bytes;
    }
    for(unsigned kind=0;kind<RACE_CORRELATION_KINDS;++kind) {
        for(unsigned index=0;index<RACE_CORRELATION_CAPACITY;++index) correlation.events[index].kind=kind;
        correlation.count=RACE_CORRELATION_CAPACITY;correlation.burst_counts[0]=8192;correlation.burst_counts[1]=2048;
        lines=bytes=0;race_correlation_export();assert(lines<=32 && bytes<=8192);
        if(bytes>maximum_bytes)maximum_bytes=bytes;
    }
    /* Repeated export is silent; close flushes pending numeric zero polls. */
    lines=0;race_correlation_export();assert(!lines);
    race_correlation_begin(8);switch_race_correlation_update(100,0,0,0,0,1);
    switch_race_correlation_poll(101,5,0,0,0,0);race_correlation_close();
    assert(correlation.count==2 && correlation.events[1].kind==RACE_CORRELATION_ZERO_POLLS);
    race_correlation_export();race_correlation_begin(9);
    assert(!correlation.count && !correlation.dropped && correlation.scope_id==9);
    printf("All 10241 capture lengths: bounded output, no truncated maximal values; numeric statistics/boundary/reset passed; worst conservative bytes=%u\n",maximum_bytes);
}
'''
        with tempfile.TemporaryDirectory() as directory:
            path=Path(directory);(path/'summary.c').write_text(source)
            subprocess.run([os.environ.get('CC','gcc'),'-std=c11','-Wall','-Wextra','-Werror','-O2','-I'+str(ROOT/'src/platform/switch'),str(path/'summary.c'),'-o',str(path/'summary.exe')],check=True)
            subprocess.run([str(path/'summary.exe')],check=True)
if __name__=='__main__':unittest.main()
