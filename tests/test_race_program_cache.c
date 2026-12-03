/* Real ANGLE driver, backend-local GL spies and injected driver failures. */
#include <EGL/egl.h>
#include <GLES3/gl31.h>
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <windows.h>
static unsigned compute_attempts, buffer_names, stores, dispatches, deletes, clocks;
static BOOL spy_clock(LARGE_INTEGER *tick) {++clocks; return QueryPerformanceCounter(tick);}
#define QueryPerformanceCounter spy_clock
static int fail_mode;
static GLenum injected_error;
static void spy_source(GLuint s,GLsizei n,const GLchar *const *text,const GLint *len) {
    GLint type; glGetShaderiv(s,GL_SHADER_TYPE,&type);
    if(type==GL_COMPUTE_SHADER) {
        ++compute_attempts;
        if(fail_mode==1 || (fail_mode==6 && strstr(text[0],"#define PRESENT_TRACK_AF 1"))) {const char *bad="#version 310 es\ninvalid shader"; glShaderSource(s,1,&bad,NULL); return;}
    }
    glShaderSource(s,n,text,len);
}
static void spy_attach(GLuint p,GLuint s) {
    GLint type; glGetShaderiv(s,GL_SHADER_TYPE,&type);
    if(fail_mode==2 && type==GL_COMPUTE_SHADER) return;
    glAttachShader(p,s);
}
static GLint spy_location(GLuint p,const char *name) {
    if(fail_mode==3 && !strcmp(name,"batchConfiguration")) return -1;
    return glGetUniformLocation(p,name);
}
static void spy_get_integer(GLenum name,GLint *value) {
    if(fail_mode==5 && name==GL_MAX_SHADER_STORAGE_BUFFER_BINDINGS) {
        *value=0; injected_error=GL_INVALID_OPERATION; return;
    }
    glGetIntegerv(name,value);
}
static void spy_buffers(GLsizei n,GLuint *names) {buffer_names+=n; glGenBuffers(n,names);}
static void spy_data(GLenum t,GLsizeiptr n,const void *p,GLenum usage) {
    ++stores;
    if(fail_mode==4 && n==1024*512*2) {injected_error=GL_OUT_OF_MEMORY; return;}
    glBufferData(t,n,p,usage);
}
static GLenum spy_error(void) {if(injected_error) {GLenum e=injected_error;injected_error=0;return e;} return glGetError();}
static void spy_dispatch(GLuint x,GLuint y,GLuint z) {++dispatches;glDispatchCompute(x,y,z);}
static void spy_delete(GLuint p) {++deletes; glDeleteProgram(p);}
#define glGetIntegerv spy_get_integer
#define glShaderSource spy_source
#define glAttachShader spy_attach
#define glGetUniformLocation spy_location
#define glGenBuffers spy_buffers
#define glBufferData spy_data
#define glGetError spy_error
#define glDispatchCompute spy_dispatch
#define glDeleteProgram spy_delete
#include "../src/platform/switch/race_gpu_mesa.c"
#undef glGetIntegerv
#undef glShaderSource
#undef glAttachShader
#undef glGetUniformLocation
#undef glGenBuffers
#undef glBufferData
#undef glGetError
#undef glDispatchCompute
#undef glDeleteProgram
#undef QueryPerformanceCounter
static void state_equal(const SavedGraphicsState *a,const SavedGraphicsState *b) {
    assert(!memcmp(a,b,sizeof *a));
}
static void snapshot(SavedGraphicsState *s) {memset(s,0,sizeof *s); assert(capture_graphics_state(s,true));}
static void fresh_race(bool perspective,uint64_t generation,unsigned pattern) {
    static uint16_t vram[1024*512];
    for(unsigned i=0;i<1024*512;++i) vram[i]=(uint16_t)(i*17u+pattern);
    SavedGraphicsState before,after; snapshot(&before);
    Gpu *g=race_gpu_mesa_open_generation(perspective,generation); assert(g);
    snapshot(&after); state_equal(&before,&after);
    GLint batch=-1; glGetUniformiv(g->program,g->batch_configuration,&batch); assert(batch==0);
    assert(!g->seeded && !g->counts.seed_bytes && !g->counts.jobs && !g->counts.store_reads);
    if(perspective) {
        glBindBuffer(GL_COPY_READ_BUFFER,g->buffers[DISPLAY_OVERRIDE_BUFFER]);
        const uint32_t *p=glMapBufferRange(GL_COPY_READ_BUFFER,0,VRAM_BYTES*2,GL_MAP_READ_BIT); assert(p);
        for(unsigned i=0;i<VRAM_BYTES/2;++i) assert(p[i]==0);
        assert(glUnmapBuffer(GL_COPY_READ_BUFFER));
        glBindBuffer(GL_COPY_READ_BUFFER,before.copy_read);
    }
    assert(race_gpu_mesa_seed(g,vram));
    unsigned clock_start=clocks;
    assert(race_gpu_mesa_scanout(g,0,8,320,240,0,0,16,16,0,0));
    unsigned disabled_clocks=clocks-clock_start;
    assert(!g->api_trace.stats[RACE_API_DRAW][RACE_API_DrawArrays].count);
    race_gpu_mesa_diagnostics(g,true);
    clock_start=clocks;
    assert(race_gpu_mesa_scanout(g,0,264,320,240,0,0,16,16,0,0));
    assert(clocks-clock_start>disabled_clocks);
    assert(g->api_trace.stats[RACE_API_DRAW][RACE_API_DrawArrays].count==1);
    assert(g->api_trace.stats[RACE_API_ALLOCATE][RACE_API_TexImage2D].count==0);
    assert(g->api_trace.sequence==2 && !g->api_trace.resized);
    assert(api_trace==NULL);
    unsigned char padded[512]; assert(race_gpu_mesa_gather(g,624,0,16,16,padded));
    assert(race_gpu_mesa_gather(g,624,0,16,16,padded));
    assert(g->api_trace.store_delta==1); /* completed reads since last scanout */
    for(unsigned y=0;y<16;++y) assert(!memcmp(padded+32*y,vram+1024*y+624,32));
    /* Persist a nondefault uniform deliberately: acquisition must reset it. */
    glUseProgram(g->program); glUniform1i(g->batch_configuration,1); glUseProgram(before.program);
    assert(!race_gpu_mesa_release_generation(generation)); /* borrow guard */
    const uint32_t *boundary=race_gpu_mesa_stage_boundary(g); assert(boundary && !memcmp(boundary,vram,VRAM_BYTES));
    race_gpu_mesa_close(g);
    snapshot(&after); state_equal(&before,&after);
}
static bool startup_requested_prepare(uint64_t generation,unsigned requested,bool trace) {
    /* Mirrors the launcher sequence; the missing requested-pair warmup is the regression. */
    const bool base=race_gpu_mesa_prepare(true,generation);
    const unsigned c=clocks;
    const bool ready=base && race_gpu_mesa_prepare_track_af(generation,requested,trace);
    if(!trace)assert(clocks==c); /* new AF timing disabled, including cold compile */
    return ready;
}
static bool startup_has(const RaceStartupTrace *t,const char *role,const char *phase) {
    for(unsigned i=0;i<t->count;++i)
        if(!strcmp(t->spans[i].role,role) && !strcmp(t->spans[i].phase,phase))return true;
    return false;
}
static void startup_af_lifecycle(void) {
    SavedGraphicsState before,after;snapshot(&before);
    unsigned b=buffer_names,u=stores,q=dispatches;
    assert(startup_requested_prepare(90,16,true));
    snapshot(&after);state_equal(&before,&after);
    assert(buffer_names==b && stores==u && dispatches==q);
    unsigned warmed=compute_attempts;
    for(unsigned race=0;race<2;++race) {
        Gpu *g=race_gpu_mesa_open_generation(true,90);assert(g);
        race_gpu_mesa_diagnostics(g,true);
        assert(race_gpu_mesa_configure_track_af(g,16));
        assert(compute_attempts==warmed); /* first race must be as warm as second */
        const RaceStartupTrace *t=race_gpu_mesa_startup_trace(g);
        assert(startup_has(t,"af-compute-cache","hit"));
        assert(startup_has(t,"track-af","setup-inclusive") && !t->dropped);
        GLint batch=-1,use=-1;glGetUniformiv(g->program,g->batch_configuration,&batch);
        glGetUniformiv(g->program,g->af.use_uniform,&use);assert(!batch && !use);
        assert(!g->seeded && !g->counts.jobs && !g->counts.dispatches);
        glUseProgram(g->program);glUniform1i(g->batch_configuration,1);glUniform1i(g->af.use_uniform,1);
        glUseProgram(before.program);race_gpu_mesa_close(g);
    }
    assert(race_gpu_mesa_release_generation(90));
    unsigned count=compute_attempts;b=buffer_names;u=stores;q=dispatches;
    assert(startup_requested_prepare(91,0,false));
    assert(compute_attempts==count+1 && prepared_programs[2].state==PROGRAM_EMPTY);
    assert(buffer_names==b && stores==u && dispatches==q);
    assert(race_gpu_mesa_release_generation(91));
    /* New generation: base plus two AF computes, no live allocation/dispatch. */
    count=compute_attempts;assert(startup_requested_prepare(92,16,false));
    assert(compute_attempts==count+3 && buffer_names==b && stores==u && dispatches==q);
    Gpu *g=race_gpu_mesa_open_generation(true,92);assert(g);
    unsigned c=clocks;assert(race_gpu_mesa_configure_track_af(g,16));assert(clocks==c);
    race_gpu_mesa_close(g);assert(race_gpu_mesa_release_generation(92));
    /* An AF-only compile failure must latch without poisoning the fallback. */
    fail_mode=6;assert(!startup_requested_prepare(93,16,true));
    assert(prepared_programs[2].state==PROGRAM_FAILED && !prepared_programs[2].program && !prepared_programs[2].af_decode);
    count=compute_attempts;assert(!startup_requested_prepare(93,16,true));assert(compute_attempts==count);
    g=race_gpu_mesa_open_generation(true,93);assert(g);race_gpu_mesa_diagnostics(g,true);
    assert(!race_gpu_mesa_configure_track_af(g,16));
    assert(startup_has(race_gpu_mesa_startup_trace(g),"track-af","setup-failed-inclusive"));
    assert(startup_has(race_gpu_mesa_startup_trace(g),"af-compute-cache","failed"));
    assert(!g->af.active && !g->seeded);race_gpu_mesa_close(g);
    fail_mode=0;assert(race_gpu_mesa_release_generation(93));
    assert(startup_requested_prepare(94,16,true));
    const RaceStartupTrace *t=race_gpu_mesa_startup_trace(NULL);
    assert(startup_has(t,"af-raster-compute","compile") && startup_has(t,"af-decode-compute","link"));
    assert(!t->dropped && race_gpu_mesa_release_generation(94));
    /* Unexpected cold acquisition still publishes both AF compiler roles. */
    assert(race_gpu_mesa_prepare(true,95));g=race_gpu_mesa_open_generation(true,95);assert(g);
    race_gpu_mesa_diagnostics(g,true);assert(race_gpu_mesa_configure_track_af(g,16));
    t=race_gpu_mesa_startup_trace(g);
    assert(startup_has(t,"af-raster-compute","compile") && startup_has(t,"af-decode-compute","link"));
    assert(startup_has(t,"af-compute-cache","miss-inclusive") && startup_has(t,"track-af","setup-inclusive") && !t->dropped);
    race_gpu_mesa_close(g);assert(race_gpu_mesa_release_generation(95));
    puts("AF startup: requested pair warm before both races, OFF isolation, generation/failure latch, trace publish and uniform reset passed");
}
int main(void) {
    RaceApiTrace bounded={.enabled=true,.sequence=99,.generation=7,.store_delta=3,.width=320,.height=240,.resized=true};
    for(unsigned i=0;i<100;++i) race_api_record(&bounded,RACE_API_DRAW,RACE_API_DrawArrays,2000000u+i);
    assert(bounded.slow_count==32 && bounded.overflow==68);
    assert(bounded.stats[RACE_API_DRAW][RACE_API_DrawArrays].count==100);
    assert(bounded.slow[31].sequence==99 && bounded.slow[31].generation==7 && bounded.slow[31].store_delta==3 && bounded.slow[31].resized);
    bounded.enabled=false; race_api_record(&bounded,RACE_API_DRAW,RACE_API_DrawArrays,9000000);
    assert(bounded.overflow==68);
    /* Take/reset/format is CPU-only, including NULL and disabled backend. */
    bounded.enabled=true;
    Gpu dummy={0}; dummy.api_trace=bounded;
    RaceApiTrace taken,again;
    unsigned before_clocks=clocks,before_buffers=buffer_names,before_dispatch=dispatches;
    race_gpu_mesa_take_diagnostics(&dummy,&taken);
    assert(!memcmp(&taken,&bounded,sizeof taken));
    assert(!dummy.api_trace.slow_count && !dummy.api_trace.overflow);
    assert(!dummy.api_trace.stats[RACE_API_DRAW][RACE_API_DrawArrays].count);
    assert(dummy.api_trace.sequence==99 && dummy.api_trace.generation==7 && dummy.api_trace.store_delta==3);
    race_gpu_mesa_take_diagnostics(&dummy,&again);
    assert(again.enabled && !again.slow_count && !again.stats[RACE_API_DRAW][RACE_API_DrawArrays].count);
    race_gpu_mesa_take_diagnostics(NULL,&again); assert(!again.enabled);
    assert(clocks==before_clocks && buffer_names==before_buffers && dispatches==before_dispatch);
    const EGLAttrib attrs[]={0x3203,strtol(getenv("DRACER_ANGLE_BACKEND"),NULL,0),EGL_NONE};
    EGLDisplay d=eglGetPlatformDisplay(0x3202,EGL_DEFAULT_DISPLAY,attrs);
    assert(eglInitialize(d,NULL,NULL) && eglBindAPI(EGL_OPENGL_ES_API));
    const EGLint ca[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_ES3_BIT,EGL_NONE};
    const EGLint ctxa[]={EGL_CONTEXT_MAJOR_VERSION,3,EGL_CONTEXT_MINOR_VERSION,1,EGL_NONE};
    const EGLint sa[]={EGL_WIDTH,16,EGL_HEIGHT,16,EGL_NONE};
    EGLConfig cfg; EGLint n; assert(eglChooseConfig(d,ca,&cfg,1,&n)&&n);
    EGLContext c=eglCreateContext(d,cfg,EGL_NO_CONTEXT,ctxa);
    EGLSurface s=eglCreatePbufferSurface(d,cfg,sa); assert(eglMakeCurrent(d,s,s,c));
    /* Nondefault shared state and indexed SSBO ranges (including binding 3). */
    GLuint shared; glGenBuffers(1,&shared); glBindBuffer(GL_SHADER_STORAGE_BUFFER,shared);
    glBufferData(GL_SHADER_STORAGE_BUFFER,4096,NULL,GL_DYNAMIC_COPY);
    for(unsigned i=0;i<4;++i) glBindBufferRange(GL_SHADER_STORAGE_BUFFER,i,shared,256,512);
    glEnable(GL_SCISSOR_TEST); glEnable(GL_BLEND); glViewport(1,2,9,8); glColorMask(1,0,1,0);
    SavedGraphicsState before,after; snapshot(&before);
    assert(!race_gpu_mesa_prepare(true,0));
    unsigned b=buffer_names,u=stores,q=dispatches;
    assert(race_gpu_mesa_prepare(true,10));
    snapshot(&after); state_equal(&before,&after);
    assert(buffer_names==b && stores==u && dispatches==q && compute_attempts==1);
    fresh_race(true,10,111); fresh_race(true,10,222);
    assert(compute_attempts==1);
    assert(race_gpu_mesa_prepare(false,10)); fresh_race(false,10,333);
    assert(compute_attempts==2 && prepared_programs[0].program!=prepared_programs[1].program);
    unsigned old_deletes=deletes;
    assert(race_gpu_mesa_release_generation(10) && deletes==old_deletes+2);
    assert(race_gpu_mesa_release_generation(10) && deletes==old_deletes+2);
    /* New generation with identical EGL handles is a new cache key. */
    assert(race_gpu_mesa_prepare(true,11) && compute_attempts==3);
    assert(race_gpu_mesa_release_generation(11));
    for(int failure=1;failure<=3;++failure) {
        fail_mode=failure; unsigned attempts=compute_attempts;
        uint64_t generation=20+failure;
        assert(!race_gpu_mesa_prepare(true,generation));
        assert(!race_gpu_mesa_prepare(true,generation));
        assert(!race_gpu_mesa_open_generation(true,generation));
        assert(compute_attempts==attempts+1 && !prepared_programs[1].borrows && !prepared_programs[1].program);
        fail_mode=0; assert(!race_gpu_mesa_prepare(true,generation));
        assert(race_gpu_mesa_release_generation(generation));
        assert(race_gpu_mesa_prepare(true,generation+10));
        assert(race_gpu_mesa_release_generation(generation+10));
        snapshot(&after); state_equal(&before,&after);
    }
    fail_mode=5;
    unsigned before_capability=compute_attempts;
    assert(!race_gpu_mesa_prepare(true,45));
    assert(injected_error==0); /* capability failures cannot poison stock GL */
    assert(!race_gpu_mesa_prepare(true,45) && compute_attempts==before_capability);
    fail_mode=0; assert(race_gpu_mesa_release_generation(45));
    assert(race_gpu_mesa_prepare(true,50));
    Gpu *g=race_gpu_mesa_open_generation(true,50); assert(g);
    static uint16_t zeros[1024*512]; fail_mode=4;
    assert(!race_gpu_mesa_seed(g,zeros)); race_gpu_mesa_close(g); fail_mode=0;
    fresh_race(true,50,444); assert(race_gpu_mesa_release_generation(50));
    /* Release with a foreign current context must forget, never delete names. */
    assert(race_gpu_mesa_prepare(true,60));
    EGLContext other=eglCreateContext(d,cfg,EGL_NO_CONTEXT,ctxa);
    assert(eglMakeCurrent(d,s,s,other)); old_deletes=deletes;
    assert(race_gpu_mesa_release_generation(60) && deletes==old_deletes);
    assert(race_gpu_mesa_prepare(true,61)); assert(race_gpu_mesa_release_generation(61));
    assert(eglMakeCurrent(d,s,s,c)); assert(eglDestroyContext(d,other));
    /* Stale generation forgotten without deletion, even recycled raw handles. */
    assert(race_gpu_mesa_prepare(true,70)); old_deletes=deletes;
    assert(race_gpu_mesa_prepare(true,71) && deletes==old_deletes);
    assert(race_gpu_mesa_release_generation(71));
    startup_af_lifecycle();
    assert(eglMakeCurrent(d,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT));
    assert(!race_gpu_mesa_prepare(true,80));
    assert(eglDestroyContext(d,c)&&eglDestroySurface(d,s)&&eglTerminate(d));
    puts("Cache: compute-only prepare, reuse, fresh full VRAM/STORE/sidecar, variants/uniform reset, state, borrow guard, failures/latch/seed recovery, teardown and recycled generations passed");
    return 0;
}
