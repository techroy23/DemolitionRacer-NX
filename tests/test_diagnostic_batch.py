"""Run the production bounded stdio batch with deterministic flush accounting."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]

class DiagnosticBatchTest(unittest.TestCase):
    def test_scoped_exact_output_and_flush_reduction(self):
        fixture = r'''
#include <assert.h>
#include <stdint.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "diagnostics.h"
static unsigned flushes;
static bool fail_flush,short_write;
static int counted_flush(FILE *f) { ++flushes; return fail_flush ? EOF : fflush(f); }
static size_t counted_write(const void *p,size_t s,size_t n,FILE *f) {
    return short_write ? fwrite(p,s,n/2,f) : fwrite(p,s,n,f);
}
#define fflush counted_flush
#define fwrite counted_write
#include "diagnostics.c"
#undef fwrite
#undef fflush
static bool line(DiagnosticBatch *b, FILE *f, unsigned i) {
    char text[64]; snprintf(text,sizeof text,"sample-us=%u tail=0",i);
    return diagnostics_batch_write(b,f,DIAGNOSTICS_DEBUG,DIAGNOSTICS_DEBUG,900000,"%s",text);
}
int main(void) {
    DiagnosticBatch batch={0};
    FILE *a=tmpfile(), *b=tmpfile(); assert(a && b);
    for(unsigned i=0;i<2000;++i) assert(line(&batch,a,i));
    unsigned immediate=flushes; flushes=0;
    assert(diagnostics_batch_begin(&batch,b));
    for(unsigned i=0;i<2000;++i) assert(line(&batch,b,i));
    assert(diagnostics_batch_end(&batch));
    unsigned batched=flushes;
    assert(immediate==2000 && batched<20 && batched>0);
    rewind(a); rewind(b); int x,y; do { x=fgetc(a); y=fgetc(b); assert(x==y); } while(x!=EOF);
    fclose(a); fclose(b);
    printf("Exact 2000-line bytes/order/timestamps: immediate flushes=%u batched=%u capacity=%zu\n",immediate,batched,sizeof batch.bytes);
    /* Empty/null/nested scopes and foreign streams cannot discard pending text. */
    assert(!diagnostics_batch_begin(NULL,NULL));
    assert(!diagnostics_batch_begin(&batch,NULL));
    assert(diagnostics_batch_end(&batch));
    a=tmpfile(); b=tmpfile(); assert(a && b);
    assert(diagnostics_batch_begin(&batch,a));
    assert(line(&batch,a,7)); size_t pending=batch.used; assert(pending>0);
    assert(!diagnostics_batch_begin(&batch,b) && batch.used==pending && batch.log==a);
    assert(!line(&batch,b,8) && batch.used==pending);
    assert(diagnostics_batch_write(&batch,a,DIAGNOSTICS_OFF,DIAGNOSTICS_FATAL,0,"hidden"));
    assert(batch.used==pending);
    assert(diagnostics_batch_write(&batch,a,DIAGNOSTICS_DEBUG,DIAGNOSTICS_ERROR,9,"urgent"));
    assert(!batch.used && batch.log==a); /* errors drain before immediate output */
    /* Exact capacity, oversized-line fallback, embedded percent and newline. */
    static char huge[DIAGNOSTICS_BATCH_CAPACITY*2+1]; memset(huge,'x',sizeof huge-1);
    assert(diagnostics_batch_write(&batch,a,DIAGNOSTICS_TRACE,DIAGNOSTICS_TRACE,1234567,"%s%%\nend",huge));
    assert(diagnostics_batch_end(&batch)); assert(!batch.log && !batch.used);
    rewind(a); static char text[DIAGNOSTICS_BATCH_CAPACITY*3];
    size_t n=fread(text,1,sizeof text-1,a); text[n]=0;
    assert(strstr(text,"sample-us=7 tail=0\n[         0 ms] [ERROR] urgent\n[      1234 ms] [TRACE] "));
    assert(strstr(text,huge) && strstr(text,"%\nend\n"));
    fclose(a); fclose(b);
    /* Final-drain write failure clears ownership, permits fresh later scope. */
    a=fopen("readonly","w"); assert(a); fclose(a);
    a=fopen("readonly","r"); assert(a);
    assert(diagnostics_batch_begin(&batch,a)); assert(line(&batch,a,9));
    assert(!diagnostics_batch_end(&batch)); assert(!batch.log && !batch.used);
    fclose(a); remove("readonly");
    a=tmpfile(); assert(a); assert(diagnostics_batch_begin(&batch,a));
    assert(line(&batch,a,10)); assert(diagnostics_batch_end(&batch)); fclose(a);
    /* Inject stdio short writes and flush errors, with no duplicate retry. */
    for(unsigned failure=0;failure<2;++failure) {
        a=tmpfile(); assert(a); assert(diagnostics_batch_begin(&batch,a)); assert(line(&batch,a,11));
        short_write=failure==0; fail_flush=failure==1;
        assert(!diagnostics_batch_end(&batch) && !batch.log && !batch.used);
        short_write=fail_flush=false;
        assert(diagnostics_batch_end(&batch)); fclose(a);
    }
    /* Full buffer plus next line, and one byte either side, preserve every byte. */
    for(int delta=-1;delta<=1;++delta) {
        a=tmpfile(); b=tmpfile(); assert(a && b);
        char prefix[128]; int p=snprintf(prefix,sizeof prefix,"[%10llu ms] [DEBUG] ",0ull);
        size_t length=(size_t)((int)DIAGNOSTICS_BATCH_CAPACITY-p-1+delta);
        memset(huge,'z',length); huge[length]=0;
        DiagnosticBatch immediate_batch={0};
        assert(diagnostics_batch_begin(&batch,a));
        assert(diagnostics_batch_write(&batch,a,DIAGNOSTICS_DEBUG,DIAGNOSTICS_DEBUG,0,"%s",huge));
        assert(line(&batch,a,12)); assert(diagnostics_batch_end(&batch));
        assert(diagnostics_batch_write(&immediate_batch,b,DIAGNOSTICS_DEBUG,DIAGNOSTICS_DEBUG,0,"%s",huge));
        assert(line(&immediate_batch,b,12));
        rewind(a); rewind(b); do { x=fgetc(a); y=fgetc(b); assert(x==y); } while(x!=EOF);
        fclose(a); fclose(b);
    }
    puts("Batch NULL/empty/nesting/refusal/LOGoff/error-drain/oversize/end-failure/reuse/short-write/flush-error/exact-capacity passed");
    return 0;
}
'''
        with tempfile.TemporaryDirectory() as directory:
            path=Path(directory); source=path/'batch.c'; exe=path/'batch.exe'
            source.write_text(fixture)
            include = ROOT/'src/platform/switch'
            subprocess.run([os.environ.get('CC','gcc'),'-std=c11','-Wall','-Wextra','-Werror','-O2','-I'+str(include),str(source),'-o',str(exe)],check=True)
            subprocess.run([str(exe)],cwd=path,check=True)

if __name__ == '__main__':
    unittest.main()
