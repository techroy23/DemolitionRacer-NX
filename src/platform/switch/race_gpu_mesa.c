#include "race_gpu_mesa.h"
#include "race_api_trace.h"
#include <EGL/egl.h>
#include <GLES3/gl31.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef __SWITCH__
#include <switch.h>
#else
#include <windows.h>
#endif
#include "live_raster.inc"
#include "live_scanout.inc"
#include "race_track_af_shaders.h"
_Static_assert(MAX_JOBS==4096u,"AF job witness capacity must match shader");

enum { VRAM_BUFFER, JOB_BUFFER, INPUT_BUFFER, STAGING_BUFFER, DISPLAY_OVERRIDE_BUFFER, BUFFER_COUNT };
struct Gpu {
    EGLDisplay display;
    EGLContext context;
    GLuint program, buffers[BUFFER_COUNT];
    struct PreparedProgram *prepared;
    uint64_t generation;
    GLuint store_program, store_framebuffer, store_color, store_vao;
    GLint batch_configuration, store_rectangle, replay_viewport[4];
    GLuint scan_program, scan_fbo, scan_texture;
    GLint display_rect, crop_origin, display_offset;
    int scan_width, scan_height;
    bool seeded, failed, drained, perspective;
    RaceGpuMesaCounters counts;
    RaceStartupTrace startup;
    RaceApiTrace api_trace;
    TileSchedule tiles; /* Reusable, zero-initialized mask scratch; not on the game stack. */
    uint32_t *boundary;
    RaceTrackAf af;
};

#define report(...) fprintf(stderr,__VA_ARGS__)
static bool check_gl(const char *where);
static uint64_t now_ns(void) {
#ifdef __SWITCH__
    return armTicksToNs(armGetSystemTick());
#else
    LARGE_INTEGER frequency,ticks;
    QueryPerformanceFrequency(&frequency); QueryPerformanceCounter(&ticks);
    return (uint64_t)(ticks.QuadPart/frequency.QuadPart)*1000000000u +
        (uint64_t)(ticks.QuadPart%frequency.QuadPart)*1000000000u/frequency.QuadPart;
#endif
}

/* Only active while scanout/STORE execute on the GL-owning thread. Disabled
 * diagnostics take no per-API clocks and add no GL calls. */
static RaceApiTrace *api_trace;
static unsigned api_scope;
static bool api_store;
#define CPU_VOID(name,call) do { \
    uint64_t t_=api_trace?now_ns():0; call; \
    if(api_trace) race_api_record(api_trace,api_scope,RACE_API_##name,now_ns()-t_); \
} while(0)
#define CPU_VALUE(name,call) __extension__ ({ \
    uint64_t t_=api_trace?now_ns():0; __typeof__(call) value_=(call); \
    if(api_trace) { race_api_record(api_trace,api_scope,RACE_API_##name,now_ns()-t_); } value_; \
})
static bool check_gl(const char *where) {
    GLenum e=CPU_VALUE(GetError,glGetError());
    if (e==GL_NO_ERROR) return true;
    report("Race GLES: %s: 0x%04x\n",where,(unsigned)e);
    return false;
}

/* Only the GL-owning thread opens this backend. Wrappers time existing calls,
 * including shared STORE helpers, without inserting any GL operation. */
static RaceStartupTrace startup_open;
static bool startup_recording=true;
static const char *startup_role="store";
static const char *startup_shader_role;
static GLuint startup_create_shader(GLenum stage) {
    startup_shader_role=stage==GL_COMPUTE_SHADER ? startup_role :
        (!strcmp(startup_role,"scanout") ?
            (stage==GL_VERTEX_SHADER ? "scanout-vertex" : "scanout-fragment") :
            (stage==GL_VERTEX_SHADER ? "store-vertex" : "store-fragment"));
    return glCreateShader(stage);
}
static void startup_compile(GLuint shader) {
    uint64_t start=startup_recording?now_ns():0; glCompileShader(shader);
    if(startup_recording)race_startup_span(&startup_open,startup_shader_role,"compile",start,now_ns());
}
static void startup_shader_status(GLuint shader,GLenum name,GLint *value) {
    uint64_t start=startup_recording?now_ns():0; glGetShaderiv(shader,name,value);
    if(startup_recording)race_startup_span(&startup_open,startup_shader_role,"compile-status",start,now_ns());
}
static void startup_link(GLuint program) {
    uint64_t start=startup_recording?now_ns():0; glLinkProgram(program);
    if(startup_recording)race_startup_span(&startup_open,startup_role,"link",start,now_ns());
}
static void startup_program_status(GLuint program,GLenum name,GLint *value) {
    uint64_t start=startup_recording?now_ns():0; glGetProgramiv(program,name,value);
    if(startup_recording)race_startup_span(&startup_open,startup_role,"link-status",start,now_ns());
}
#define glCreateShader startup_create_shader
#define glCompileShader startup_compile
#define glGetShaderiv startup_shader_status
#define glLinkProgram startup_link
#define glGetProgramiv startup_program_status

/* This include provides the same integer FBO and shader as the OLED replay.
 * Its standalone draw/restore function is not used in a borrowed context. */
#define RACE_GPU_SHARED_CONTEXT
#include "store_fbo_readback.inc"
#define RACE_GPU_PHASE_TIMING
#define gpu_replay submit_ordered_replay_jobs
#include "submit_replay_jobs.inc"
#undef gpu_replay

static const GLenum capabilities[]={GL_SCISSOR_TEST,GL_BLEND,GL_DEPTH_TEST,GL_STENCIL_TEST,
    GL_CULL_FACE,GL_DITHER,GL_RASTERIZER_DISCARD,GL_SAMPLE_ALPHA_TO_COVERAGE,
    GL_SAMPLE_COVERAGE,GL_SAMPLE_MASK};
static const GLenum pack_fields[]={GL_PACK_ALIGNMENT,GL_PACK_ROW_LENGTH,GL_PACK_SKIP_PIXELS,GL_PACK_SKIP_ROWS};
#define COUNT(a) (sizeof(a)/sizeof(*(a)))
typedef struct { GLint name; GLint64 offset, size; } StorageBinding;
typedef struct {
    StorageBinding indexed[5];
    unsigned indexed_count;
    GLint storage, program, vao, read_fbo, draw_fbo, renderbuffer, texture, pack, copy_read, copy_write;
    GLint viewport[4], pack_state[COUNT(pack_fields)];
    GLboolean mask[4], enabled[COUNT(capabilities)];
    bool af;
    GLint active_texture, af_texture, af_sampler, af_image[6];
} SavedGraphicsState;

static bool capture_graphics_state_af(SavedGraphicsState *s, bool perspective, bool af) {
    api_scope=api_store?RACE_API_STORE_CAPTURE:RACE_API_CAPTURE;
    if (!check_gl("preexisting context error")) return false;
    GLboolean feedback=0;
    CPU_VOID(GetBooleanv,glGetBooleanv(GL_TRANSFORM_FEEDBACK_ACTIVE,&feedback));
    if(feedback) return false;
    CPU_VOID(GetIntegerv,glGetIntegerv(GL_SHADER_STORAGE_BUFFER_BINDING,&s->storage));
    s->af=af;
    s->indexed_count=af?5u:perspective?4u:3u;
    if(af) {
        glGetIntegerv(GL_ACTIVE_TEXTURE,&s->active_texture);
        glActiveTexture(GL_TEXTURE0);
        glGetIntegerv(GL_TEXTURE_BINDING_2D,&s->af_texture);
        glGetIntegerv(GL_SAMPLER_BINDING,&s->af_sampler);
        const GLenum names[]={GL_IMAGE_BINDING_NAME,GL_IMAGE_BINDING_LEVEL,GL_IMAGE_BINDING_LAYERED,
            GL_IMAGE_BINDING_LAYER,GL_IMAGE_BINDING_ACCESS,GL_IMAGE_BINDING_FORMAT};
        for(unsigned i=0;i<6;++i)glGetIntegeri_v(names[i],0,&s->af_image[i]);
        glActiveTexture((GLenum)s->active_texture);
    }
    for(unsigned i=0;i<s->indexed_count;++i) {
        CPU_VOID(GetIntegeri_v,glGetIntegeri_v(GL_SHADER_STORAGE_BUFFER_BINDING,i,&s->indexed[i].name));
        CPU_VOID(GetInteger64i_v,glGetInteger64i_v(GL_SHADER_STORAGE_BUFFER_START,i,&s->indexed[i].offset));
        CPU_VOID(GetInteger64i_v,glGetInteger64i_v(GL_SHADER_STORAGE_BUFFER_SIZE,i,&s->indexed[i].size));
    }
    CPU_VOID(GetIntegerv,glGetIntegerv(GL_CURRENT_PROGRAM,&s->program));
    CPU_VOID(GetIntegerv,glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&s->vao));
    CPU_VOID(GetIntegerv,glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&s->read_fbo));
    CPU_VOID(GetIntegerv,glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&s->draw_fbo));
    CPU_VOID(GetIntegerv,glGetIntegerv(GL_RENDERBUFFER_BINDING,&s->renderbuffer));
    CPU_VOID(GetIntegerv,glGetIntegerv(GL_TEXTURE_BINDING_2D,&s->texture)); /* never change active unit */
    CPU_VOID(GetIntegerv,glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING,&s->pack));
    CPU_VOID(GetIntegerv,glGetIntegerv(GL_COPY_READ_BUFFER_BINDING,&s->copy_read));
    CPU_VOID(GetIntegerv,glGetIntegerv(GL_COPY_WRITE_BUFFER_BINDING,&s->copy_write));
    CPU_VOID(GetIntegerv,glGetIntegerv(GL_VIEWPORT,s->viewport));
    CPU_VOID(GetBooleanv,glGetBooleanv(GL_COLOR_WRITEMASK,s->mask));
    for(unsigned i=0;i<COUNT(pack_fields);++i) CPU_VOID(GetIntegerv,glGetIntegerv(pack_fields[i],&s->pack_state[i]));
    for(unsigned i=0;i<COUNT(capabilities);++i) s->enabled[i]=CPU_VALUE(IsEnabled,glIsEnabled(capabilities[i]));
    return check_gl("capture context state");
}
/* Preserve the original helper interface used by private OFF parity fixtures. */
static bool capture_graphics_state(SavedGraphicsState *s,bool perspective) {
    return capture_graphics_state_af(s,perspective,false);
}
static bool restore_graphics_state(const SavedGraphicsState *s) {
    if(s->af) {
        glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,(GLuint)s->af_texture);
        glBindSampler(0,(GLuint)s->af_sampler);
        const GLint *i=s->af_image;
        glBindImageTexture(0,(GLuint)i[0],i[1],(GLboolean)i[2],i[3],(GLenum)i[4],(GLenum)i[5]);
        glActiveTexture((GLenum)s->active_texture);
    }
    api_scope=api_store?RACE_API_STORE_RESTORE:RACE_API_RESTORE;
    for(unsigned i=0;i<s->indexed_count;++i) {
        StorageBinding b=s->indexed[i];
        if(b.name && b.size>0) CPU_VOID(BindBufferRange,glBindBufferRange(GL_SHADER_STORAGE_BUFFER,i,b.name,b.offset,b.size));
        else CPU_VOID(BindBufferBase,glBindBufferBase(GL_SHADER_STORAGE_BUFFER,i,b.name));
    }
    CPU_VOID(BindBuffer,glBindBuffer(GL_SHADER_STORAGE_BUFFER,s->storage));
    CPU_VOID(UseProgram,glUseProgram(s->program));
    CPU_VOID(BindVertexArray,glBindVertexArray(s->vao));
    CPU_VOID(BindFramebuffer,glBindFramebuffer(GL_READ_FRAMEBUFFER,s->read_fbo));
    CPU_VOID(BindFramebuffer,glBindFramebuffer(GL_DRAW_FRAMEBUFFER,s->draw_fbo));
    CPU_VOID(BindRenderbuffer,glBindRenderbuffer(GL_RENDERBUFFER,s->renderbuffer));
    CPU_VOID(BindTexture,glBindTexture(GL_TEXTURE_2D,s->texture));
    CPU_VOID(BindBuffer,glBindBuffer(GL_PIXEL_PACK_BUFFER,s->pack));
    CPU_VOID(BindBuffer,glBindBuffer(GL_COPY_READ_BUFFER,s->copy_read));
    CPU_VOID(BindBuffer,glBindBuffer(GL_COPY_WRITE_BUFFER,s->copy_write));
    CPU_VOID(Viewport,glViewport(s->viewport[0],s->viewport[1],s->viewport[2],s->viewport[3]));
    CPU_VOID(ColorMask,glColorMask(s->mask[0],s->mask[1],s->mask[2],s->mask[3]));
    for(unsigned i=0;i<COUNT(pack_fields);++i) CPU_VOID(PixelStorei,glPixelStorei(pack_fields[i],s->pack_state[i]));
    for(unsigned i=0;i<COUNT(capabilities);++i) {
        if(s->enabled[i]) CPU_VOID(Enable,glEnable(capabilities[i])); else CPU_VOID(Disable,glDisable(capabilities[i]));
    }
    return check_gl("restore context state");
}
static void prepare_exact_draw(Gpu *gpu, GLuint framebuffer, int w, int h) {
    api_scope=api_store?RACE_API_STORE_PREPARE:RACE_API_PREPARE;
    for(unsigned i=0;i<COUNT(capabilities);++i) CPU_VOID(Disable,glDisable(capabilities[i]));
    CPU_VOID(ColorMask,glColorMask(1,1,1,1));
    CPU_VOID(BindFramebuffer,glBindFramebuffer(GL_DRAW_FRAMEBUFFER,framebuffer));
    CPU_VOID(Viewport,glViewport(0,0,w,h));
    CPU_VOID(BindVertexArray,glBindVertexArray(gpu->store_vao));
    CPU_VOID(BindBufferBase,glBindBufferBase(GL_SHADER_STORAGE_BUFFER,0,gpu->buffers[VRAM_BUFFER]));
    CPU_VOID(MemoryBarrier,glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT));
}
static bool context_current(const Gpu *gpu) {
    return gpu && eglGetCurrentDisplay()==gpu->display && eglGetCurrentContext()==gpu->context;
}
static bool begin_operation(Gpu *gpu,SavedGraphicsState *s) {
    if (!gpu || gpu->failed || gpu->drained) return false;
    const uint64_t start=now_ns();
    if (context_current(gpu) && (gpu->af.capture?capture_graphics_state_af(s,gpu->perspective,true):
                                 capture_graphics_state(s,gpu->perspective))) {
        gpu->counts.capture_ns+=now_ns()-start;
        return true;
    }
    gpu->failed=true;
    return false;
}
static bool end_operation(Gpu *gpu,const SavedGraphicsState *s,bool ok) {
    const uint64_t restore_start=now_ns();
    bool restored=restore_graphics_state(s);
    gpu->counts.restore_ns+=now_ns()-restore_start;
    if (!ok || !restored) gpu->failed=true;
    return ok && restored;
}
static GLuint link_program(GLenum stage,const char *source,const char *fragment) {
    GLuint first=compile_store_shader(stage,source);
    GLuint second=fragment?compile_store_shader(GL_FRAGMENT_SHADER,fragment):0;
    GLuint program=0;
    if(first && (!fragment || second)) {
        program=glCreateProgram();
        glAttachShader(program,first);
        if(second) glAttachShader(program,second);
        glLinkProgram(program);
        GLint linked=0;
        glGetProgramiv(program,GL_LINK_STATUS,&linked);
        if(!linked) {
            char log[1024]={0}; glGetProgramInfoLog(program,sizeof log,NULL,log);
            report("Race GLES link: %s\n",log); glDeleteProgram(program); program=0;
        }
    }
    if(first) glDeleteShader(first);
    if(second) glDeleteShader(second);
    return program;
}
/* Only immutable generated source strings are keys: pointer identity is exact
 * for this executable; no disk binaries or driver-cache assumptions. */
typedef struct PreparedProgram {
    uint64_t generation;
    EGLDisplay display;
    EGLContext context;
    const char *source;
    GLuint program;
    GLuint af_decode;
    GLint batch_configuration;
    unsigned borrows;
    enum { PROGRAM_EMPTY, PROGRAM_READY, PROGRAM_FAILED } state;
} PreparedProgram;
static PreparedProgram prepared_programs[3];

static bool compute_capabilities(bool perspective) {
    GLint major=0,minor=0,alignment=0,bindings=0,groups=0;
    if (eglGetCurrentContext()==EGL_NO_CONTEXT) return false;
    glGetIntegerv(GL_MAJOR_VERSION,&major); glGetIntegerv(GL_MINOR_VERSION,&minor);
    if (major<3 || (major==3 && minor<1)) return false;
    glGetIntegerv(GL_SHADER_STORAGE_BUFFER_OFFSET_ALIGNMENT,&alignment);
    glGetIntegerv(GL_MAX_SHADER_STORAGE_BUFFER_BINDINGS,&bindings);
    glGetIntegeri_v(GL_MAX_COMPUTE_WORK_GROUP_COUNT,0,&groups);
    const bool clean=check_gl("compute capabilities");
    return alignment>0 && !(sizeof(Job)%(unsigned)alignment) && bindings>=(perspective?4:3) &&
        groups>=(GLint)TILE_COUNT && clean;
}
static bool track_af_capabilities(void) {
    GLint bindings=0,blocks=0,n=0;
    glGetIntegerv(GL_MAX_SHADER_STORAGE_BUFFER_BINDINGS,&bindings);
    glGetIntegerv(GL_MAX_COMPUTE_SHADER_STORAGE_BLOCKS,&blocks);glGetIntegerv(GL_NUM_EXTENSIONS,&n);
    bool advertised=false;
    for(GLint i=0;i<n;++i)if(!strcmp((const char*)glGetStringi(GL_EXTENSIONS,(GLuint)i),"GL_EXT_texture_filter_anisotropic"))advertised=true;
    return advertised && bindings>=5 && blocks>=5 && check_gl("AF setup capabilities");
}
static PreparedProgram *prepare_program_variant(bool perspective,uint64_t generation,bool af) {
    if (!generation || eglGetCurrentContext()==EGL_NO_CONTEXT) return NULL;
    PreparedProgram *p=&prepared_programs[af?2:perspective?1:0];
    const char *source=af?shader_source_perspective_af:perspective?shader_source_perspective:shader_source;
    const EGLContext context=eglGetCurrentContext();
    const EGLDisplay display=eglGetCurrentDisplay();
    if (p->generation!=generation || p->context!=context || p->display!=display || p->source!=source) {
        if (p->borrows) return NULL;
        /* A missed teardown or recycled EGL handle must never delete a foreign
         * GLuint. Normal presenter teardown deletes before its context unbind. */
        *p=(PreparedProgram){.generation=generation,.display=display,.context=context,.source=source};
    }
    const bool cache_miss=p->state==PROGRAM_EMPTY;
    const uint64_t acquire_start=startup_recording?now_ns():0;
    if (p->state==PROGRAM_EMPTY) {
        p->state=PROGRAM_FAILED; /* every failure is bounded to this key */
        if (compute_capabilities(perspective)) {
            startup_role=af?"af-raster-compute":"raster-compute";
            GLuint program=link_program(GL_COMPUTE_SHADER,source,NULL);
            if(af)startup_role="af-decode-compute";
            GLuint decode=af?link_program(GL_COMPUTE_SHADER,track_af_decode_source,NULL):0;
            GLint location=program?glGetUniformLocation(program,"batchConfiguration"):-1;
            bool clean=check_gl("prepare compute program");
            if (program && (!af || decode) && location>=0 && clean) {
                p->program=program; p->af_decode=decode; p->batch_configuration=location; p->state=PROGRAM_READY;
            } else { if(program)glDeleteProgram(program);if(decode)glDeleteProgram(decode); }
        }
    }
    if(startup_recording)race_startup_span(&startup_open,af?"af-compute-cache":"compute-cache",p->state!=PROGRAM_READY?"failed":cache_miss?"miss-inclusive":"hit",acquire_start,now_ns());
    return p->state==PROGRAM_READY?p:NULL;
}
static PreparedProgram *prepare_program(bool perspective,uint64_t generation) {
    return prepare_program_variant(perspective,generation,false);
}
bool race_gpu_mesa_prepare(bool perspective,uint64_t generation) {
    /* Separate warmup trace from race acquisition; no GL state mutation, seed,
     * buffers, dispatch or native owner is created by preparation. */
    startup_open=(RaceStartupTrace){0};
    return prepare_program(perspective,generation)!=NULL;
}
bool race_gpu_mesa_prepare_track_af(uint64_t generation,unsigned requested,bool diagnostics) {
    if(!requested)return true; /* OFF: no clocks, queries, programs or resources. */
    if(!generation || eglGetCurrentContext()==EGL_NO_CONTEXT)return false;
    startup_open=(RaceStartupTrace){0};
    const bool previous=startup_recording;startup_recording=diagnostics;
    const bool ready=track_af_capabilities() && prepare_program_variant(true,generation,true)!=NULL;
    startup_recording=previous;
    return ready;
}
bool race_gpu_mesa_release_generation(uint64_t generation) {
    if (!generation) return true;
    for(unsigned i=0;i<3;++i)
        if (prepared_programs[i].generation==generation && prepared_programs[i].borrows) return false;
    for(unsigned i=0;i<3;++i) {
        PreparedProgram *p=&prepared_programs[i];
        if (p->generation!=generation) continue;
        if (p->program && eglGetCurrentDisplay()==p->display && eglGetCurrentContext()==p->context) {
            glDeleteProgram(p->program);
            if(p->af_decode)glDeleteProgram(p->af_decode);
        }
        *p=(PreparedProgram){0};
    }
    return true;
}
void race_gpu_mesa_close(Gpu *gpu) {
    if (!gpu) return;
    if (context_current(gpu)) {
        if(gpu->af.capture) {
            glDeleteTextures(1,&gpu->af.image);glDeleteSamplers(1,&gpu->af.sampler);
            glDeleteBuffers(1,&gpu->af.state_buffer);
        }
        close_store_fbo(gpu);
        glDeleteFramebuffers(1,&gpu->scan_fbo);
        glDeleteTextures(1,&gpu->scan_texture);
        glDeleteBuffers(BUFFER_COUNT,gpu->buffers);
        if(gpu->scan_program) glDeleteProgram(gpu->scan_program);
        if(gpu->program && !gpu->prepared) glDeleteProgram(gpu->program);
    }
    if(gpu->prepared) --gpu->prepared->borrows;
    free(gpu->boundary);
    free(gpu);
}
Gpu *race_gpu_mesa_open_generation(bool perspective,uint64_t generation) {
    startup_open=(RaceStartupTrace){0};
    uint64_t phase_start=now_ns();
    GLint major=0,minor=0,alignment=0,bindings=0,groups=0;
    if (eglGetCurrentContext()==EGL_NO_CONTEXT) return NULL;
    glGetIntegerv(GL_MAJOR_VERSION,&major); glGetIntegerv(GL_MINOR_VERSION,&minor);
    if (major<3 || (major==3 && minor<1)) return NULL;
    glGetIntegerv(GL_SHADER_STORAGE_BUFFER_OFFSET_ALIGNMENT,&alignment);
    glGetIntegerv(GL_MAX_SHADER_STORAGE_BUFFER_BINDINGS,&bindings);
    glGetIntegeri_v(GL_MAX_COMPUTE_WORK_GROUP_COUNT,0,&groups);
    if (alignment<=0 || sizeof(Job)%(unsigned)alignment || bindings<(perspective?4:3) || groups<(GLint)TILE_COUNT ||
        !check_gl("compute capabilities")) return NULL;
    Gpu *gpu=calloc(1,sizeof(*gpu));
    if(!gpu) return NULL;
    gpu->perspective=perspective;
    gpu->generation=generation;
    gpu->context=eglGetCurrentContext(); gpu->display=eglGetCurrentDisplay();
    race_startup_span(&startup_open,"backend","capabilities-allocation",phase_start,now_ns());
    phase_start=now_ns();
    SavedGraphicsState saved;
    if (!begin_operation(gpu,&saved)) { free(gpu); return NULL; }
    race_startup_span(&startup_open,"backend","state-capture",phase_start,now_ns());
    startup_role="raster-compute";
    if(generation) {
        gpu->prepared=prepare_program(perspective,generation);
        if(gpu->prepared) {
            ++gpu->prepared->borrows;
            gpu->program=gpu->prepared->program;
            gpu->batch_configuration=gpu->prepared->batch_configuration;
        }
    } else {
        gpu->program=link_program(GL_COMPUTE_SHADER,perspective?shader_source_perspective:shader_source,NULL);
        gpu->batch_configuration=gpu->program?glGetUniformLocation(gpu->program,"batchConfiguration"):-1;
    }
    if(gpu->program) { glUseProgram(gpu->program); glUniform1i(gpu->batch_configuration,0); }
    startup_role="scanout";
    gpu->scan_program=link_program(GL_VERTEX_SHADER,store_vertex_source,perspective?scanout_source_perspective:scanout_source);
    startup_role="store";
    phase_start=now_ns();
    bool ok=gpu->program && gpu->scan_program && open_store_fbo(gpu);
    race_startup_span(&startup_open,"backend","store-setup-inclusive",phase_start,now_ns());
    phase_start=now_ns();
    if(ok) {
        glGenBuffers(perspective?BUFFER_COUNT:DISPLAY_OVERRIDE_BUFFER,gpu->buffers);
        if(perspective) {
            void *zeros=calloc(1,VRAM_BYTES*2u);
            if(!zeros) { end_operation(gpu,&saved,false); race_gpu_mesa_close(gpu); return NULL; }
            glBindBuffer(GL_SHADER_STORAGE_BUFFER,gpu->buffers[DISPLAY_OVERRIDE_BUFFER]);
            glBufferData(GL_SHADER_STORAGE_BUFFER,VRAM_BYTES*2u,zeros,GL_DYNAMIC_COPY);
            free(zeros);
        }
        glGenFramebuffers(1,&gpu->scan_fbo);
        glGenTextures(1,&gpu->scan_texture);
        /* Cached uniforms are reset on every acquisition, above. */
        gpu->display_rect=glGetUniformLocation(gpu->scan_program,"displayRect");
        gpu->crop_origin=glGetUniformLocation(gpu->scan_program,"cropOrigin");
        gpu->display_offset=glGetUniformLocation(gpu->scan_program,"displayOffset");
        ok=check_gl("create race resources") && gpu->batch_configuration>=0 && gpu->display_rect>=0 &&
            gpu->crop_origin>=0 && gpu->display_offset>=0;
    }
    race_startup_span(&startup_open,"backend","buffers-uniforms",phase_start,now_ns());
    phase_start=now_ns();
    bool restored=end_operation(gpu,&saved,ok);
    race_startup_span(&startup_open,"backend","state-restore",phase_start,now_ns());
    if(!restored) { race_gpu_mesa_close(gpu); return NULL; }
    gpu->startup=startup_open;
    return gpu;
}
const RaceStartupTrace *race_gpu_mesa_startup_trace(const Gpu *gpu) {
    return gpu ? &gpu->startup : &startup_open;
}
Gpu *race_gpu_mesa_open_current_with_perspective(bool perspective) { return race_gpu_mesa_open_generation(perspective,0); }
Gpu *race_gpu_mesa_open_current(void) { return race_gpu_mesa_open_current_with_perspective(false); }
bool race_gpu_mesa_seed(Gpu *gpu,const void *bytes) {
    SavedGraphicsState saved;
    if(!gpu || !bytes || gpu->seeded || !begin_operation(gpu,&saved)) return false;
    glBindBuffer(GL_SHADER_STORAGE_BUFFER,gpu->buffers[VRAM_BUFFER]);
    glBufferData(GL_SHADER_STORAGE_BUFFER,VRAM_BYTES,bytes,GL_DYNAMIC_COPY);
    if(!end_operation(gpu,&saved,check_gl("VRAM seed"))) return false;
    gpu->seeded=true; gpu->counts.seed_bytes=VRAM_BYTES;
    return true;
}
static void bind_raster(Gpu *gpu) {
    glUseProgram(gpu->program);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER,0,gpu->buffers[VRAM_BUFFER]);
    if(gpu->perspective) glBindBufferBase(GL_SHADER_STORAGE_BUFFER,3,gpu->buffers[DISPLAY_OVERRIDE_BUFFER]);
}
#include "race_track_af.inc"
static bool emit_raster(Gpu *gpu,const Job *jobs,unsigned count,const uint32_t *words,
                        size_t word_count,const TileSchedule *schedule) {
    if(!submit_ordered_replay_jobs(gpu,jobs,count,words,word_count,schedule)) return false;
    gpu->counts.jobs+=count;
    if(schedule) {
        ++gpu->counts.tile_dispatches;
        ++gpu->counts.dispatches;
        gpu->counts.tile_workgroups+=schedule->count;
        if(schedule->count>gpu->counts.peak_tiles) gpu->counts.peak_tiles=schedule->count;
    } else {
        gpu->counts.serial_dispatches+=count;
        gpu->counts.dispatches+=count;
    }
    return true;
}
bool race_gpu_mesa_submit(Gpu *gpu,const Job *jobs,unsigned count,const uint32_t *words,
                         size_t word_count,const TileSchedule *schedule) {
    SavedGraphicsState saved;
    if(!gpu || !gpu->seeded || count>MAX_JOBS || (!jobs && count) || !begin_operation(gpu,&saved)) return false;
    uint64_t start=now_ns();
    bind_raster(gpu);
    if(gpu->af.active)glUniform1i(gpu->af.use_uniform,0);
    bool ok=emit_raster(gpu,jobs,count,words,word_count,schedule);
    track_af_after(gpu,jobs,count);
    if(!end_operation(gpu,&saved,ok)) return false;
    gpu->counts.dispatch_submit_ns+=now_ns()-start;
    return true;
}

static bool is_tiled_raster(const Job *job) {
    return job->w[OP]==TRI || job->w[OP]==REPLAY_RECT;
}

/* Same packed-word schedule as the standalone tiled replay: one workgroup
 * per occupied tile, one owning lane per word, jobs in ascending order. */
static void build_tile_schedule(TileSchedule *schedule,const PackedWordRectangle *bounds,unsigned count) {
    schedule->count=0;
    for(unsigned i=0;i<count;++i) {
        const PackedWordRectangle r=bounds[i];
        for(unsigned ty=r.top/TILE_HEIGHT;ty<=(r.bottom-1)/TILE_HEIGHT;++ty) {
            for(unsigned tx=r.left/TILE_WORD_WIDTH;tx<=(r.right-1)/TILE_WORD_WIDTH;++tx) {
                const unsigned tile=ty*TILE_COLUMNS+tx;
                if(!schedule->masks[tile]) schedule->entries[2u*schedule->count++]=tile;
                schedule->masks[tile]|=UINT32_C(1)<<i;
            }
        }
    }
    for(unsigned i=0;i<schedule->count;++i) {
        const unsigned tile=schedule->entries[2u*i];
        schedule->entries[2u*i+1]=schedule->masks[tile];
        schedule->masks[tile]=0;
    }
}

static bool emit_native_ot(Gpu *gpu,const ReplayNativeOt *ot) {
    const Job *jobs=ot->plan.jobs;
    const unsigned total=ot->plan.count;
    for(unsigned first=0;first<total;) {
        track_af_before(gpu,jobs+first);
        unsigned end=first+1;
        if(!is_tiled_raster(&jobs[first])) {
            /* No transfer enters a tile batch. Keep original upload SRC indices
             * and the original per-dispatch barrier for each overlapping copy row. */
            while(end<total && !is_tiled_raster(&jobs[end])) ++end;
            track_af_bind_batch(gpu,first,jobs+first,end-first);
            if(!emit_raster(gpu,jobs+first,end-first,ot->words,ot->word_count,NULL)) return false;
        } else {
            const uint64_t schedule_start=now_ns();
            PackedWordRectangle bounds[MAX_BATCH_JOBS]={destination_words(&jobs[first])};
            while(end<total && is_tiled_raster(&jobs[end])) {
                if(track_af_boundary(gpu,jobs+end))break;
                const unsigned count=end-first;
                if(count==MAX_BATCH_JOBS) {
                    ++gpu->counts.capacity_splits;
                    break;
                }
                const PackedWordRectangle destination=destination_words(&jobs[end]);
                unsigned i=0;
                /* Test RAW and WAR against every earlier member, not just the last job. */
                for(;i<count;++i) {
                    if(texture_reads_intersect(&jobs[end],bounds[i]) ||
                       texture_reads_intersect(&jobs[first+i],destination)) break;
                }
                if(i!=count) {
                    ++gpu->counts.hazard_splits;
                    break;
                }
                bounds[count]=destination;
                ++end;
            }
            const unsigned count=end-first;
            if(count>gpu->counts.peak_batch_jobs) gpu->counts.peak_batch_jobs=count;
            TileSchedule *schedule=count>1 ? &gpu->tiles : NULL;
            if(schedule) build_tile_schedule(schedule,bounds,count);
            gpu->counts.schedule_ns+=now_ns()-schedule_start;
            track_af_bind_batch(gpu,first,jobs+first,count);
            if(!emit_raster(gpu,jobs+first,count,NULL,0,schedule)) return false;
        }
        track_af_after(gpu,jobs+first,end-first);
        first=end;
    }
    return true;
}

bool race_gpu_mesa_submit_ot(Gpu *gpu,const ReplayNativeOt *ot) {
    if(!gpu || !gpu->seeded || !ot || ot->plan.count>MAX_JOBS || ot->word_count>MAX_WORDS) return false;
    if(!ot->plan.count) return true;
    SavedGraphicsState saved;
    if(!begin_operation(gpu,&saved)) return false;
    uint64_t start=now_ns();
    bind_raster(gpu);
    /* One borrowed-context save/restore per OT. Complete the OT's submissions
     * before returning to native ENV, STORE, scanout, or handoff. */
    track_af_begin_ot(gpu);
    bool ok=emit_native_ot(gpu,ot);
    if(!end_operation(gpu,&saved,ok)) return false;
    gpu->counts.dispatch_submit_ns+=now_ns()-start;
    return true;
}
bool race_gpu_mesa_gather(void *opaque,unsigned x,unsigned y,unsigned w,unsigned h,uint8_t *padded) {
    Gpu *gpu=opaque;
    SavedGraphicsState saved;
    if(!gpu || !gpu->seeded || !padded || x>=1024 || y>=512 || !w || w>16 || !h || h>16 ||
        h>512-y) return false;
    /* STORE events use their own dimensions and completed-read delta; their
     * sequence identifies the last scanout, not a future presentation. */
    gpu->api_trace.generation=gpu->generation;
    gpu->api_trace.width=w; gpu->api_trace.height=h; gpu->api_trace.resized=false;
    gpu->api_trace.store_delta=gpu->counts.store_reads-gpu->api_trace.store_previous;
    api_store=true;
    api_trace=gpu->api_trace.enabled?&gpu->api_trace:NULL;
    if(!begin_operation(gpu,&saved)) {api_trace=NULL;return false;}
    const unsigned pairs=(w+1)/2;
    uint64_t start=now_ns();
    prepare_exact_draw(gpu,gpu->store_framebuffer,pairs,h);
    api_scope=RACE_API_STORE_DRAW;
    CPU_VOID(UseProgram,glUseProgram(gpu->store_program));
    CPU_VOID(Uniform3i,glUniform3i(gpu->store_rectangle,x,y,w));
    CPU_VOID(DrawArrays,glDrawArrays(GL_TRIANGLES,0,3));
    CPU_VOID(BindFramebuffer,glBindFramebuffer(GL_READ_FRAMEBUFFER,gpu->store_framebuffer));
    CPU_VOID(BindBuffer,glBindBuffer(GL_PIXEL_PACK_BUFFER,0));
    for(unsigned i=0;i<COUNT(pack_fields);++i) CPU_VOID(PixelStorei,glPixelStorei(pack_fields[i],i==0?1:0));
    bool ok=check_gl("STORE draw and pack setup");
    uint64_t read_start=now_ns();
    if(ok) {
        api_scope=RACE_API_STORE_READ;
        CPU_VOID(ReadPixels,glReadPixels(0,0,pairs,h,GL_RGBA_INTEGER,GL_UNSIGNED_BYTE,padded));
        api_scope=RACE_API_STORE_ERROR;
        ok=check_gl("STORE read pixels");
    }
    uint64_t restore_start=now_ns();
    bool restored=end_operation(gpu,&saved,ok);
    api_trace=NULL;
    if(!restored) return false;
    ++gpu->counts.store_reads; gpu->counts.store_bytes+=w*h*2u;
    gpu->counts.store_submit_ns+=read_start-start; gpu->counts.store_wait_ns+=restore_start-read_start;
    gpu->counts.store_restore_ns+=now_ns()-restore_start;
    return true;
}
unsigned race_gpu_mesa_scanout(Gpu *gpu,int x,int y,int w,int h,int cx,int cy,int cw,int ch,int dx,int dy) {
    SavedGraphicsState saved;
    if(!gpu || !gpu->seeded || x<0 || x>=1024 || y<0 || y>=512 || w<=0 || w>1024-x || h<=0 || h>512-y ||
        cx<0 || cx>=w || cy<0 || cy>=h || cw<=0 || cw>w-cx || ch<=0 || ch>h-cy ||
        dx < -1024 || dx > 1024 || dy < -512 || dy > 512) return 0;
    RaceApiTrace *trace=&gpu->api_trace;
    ++trace->sequence; trace->generation=gpu->generation;
    trace->width=cw; trace->height=ch;
    trace->resized=gpu->scan_width!=cw || gpu->scan_height!=ch;
    trace->store_delta=gpu->counts.store_reads-trace->store_previous;
    trace->store_previous=gpu->counts.store_reads;
    api_store=false;
    api_trace=trace->enabled?trace:NULL;
    if(!begin_operation(gpu,&saved)) {api_trace=NULL;return 0;}
    uint64_t start=now_ns();
    prepare_exact_draw(gpu,gpu->scan_fbo,cw,ch);
    api_scope=RACE_API_ALLOCATE;
    if(gpu->scan_width!=cw || gpu->scan_height!=ch) {
        /* TexStorage is immutable; replace the allocation via TexImage with no client data.
         * The pack/unpack bindings are independent, and a null pointer is data when unpack is bound. */
        GLint unpack=0; CPU_VOID(GetIntegerv,glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING,&unpack));
        CPU_VOID(BindBuffer,glBindBuffer(GL_PIXEL_UNPACK_BUFFER,0));
        CPU_VOID(BindTexture,glBindTexture(GL_TEXTURE_2D,gpu->scan_texture));
        CPU_VOID(TexImage2D,glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,cw,ch,0,GL_RGBA,GL_UNSIGNED_BYTE,NULL));
        CPU_VOID(BindBuffer,glBindBuffer(GL_PIXEL_UNPACK_BUFFER,unpack));
        CPU_VOID(TexParameteri,glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST));
        CPU_VOID(TexParameteri,glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST));
        CPU_VOID(TexParameteri,glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE));
        CPU_VOID(TexParameteri,glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE));
        CPU_VOID(FramebufferTexture2D,glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,gpu->scan_texture,0));
        gpu->scan_width=cw; gpu->scan_height=ch;
    }
    api_scope=RACE_API_CHECK;
    bool ok=CPU_VALUE(CheckFramebufferStatus,glCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER))==GL_FRAMEBUFFER_COMPLETE;
    if(ok) {
        api_scope=RACE_API_SETUP;
        CPU_VOID(UseProgram,glUseProgram(gpu->scan_program));
        if(gpu->perspective) CPU_VOID(BindBufferBase,glBindBufferBase(GL_SHADER_STORAGE_BUFFER,3,gpu->buffers[DISPLAY_OVERRIDE_BUFFER]));
        CPU_VOID(Uniform4i,glUniform4i(gpu->display_rect,x,y,w,h));
        CPU_VOID(Uniform2i,glUniform2i(gpu->crop_origin,cx,cy));
        CPU_VOID(Uniform2i,glUniform2i(gpu->display_offset,dx,dy));
        api_scope=RACE_API_DRAW;
        CPU_VOID(DrawArrays,glDrawArrays(GL_TRIANGLES,0,3));
    }
    api_scope=RACE_API_CHECK;
    bool clean=check_gl("VRAM scanout");
    bool restored=end_operation(gpu,&saved,ok && clean);
    api_trace=NULL;
    if(!restored) return 0;
    ++gpu->counts.scanouts; gpu->counts.scanout_submit_ns+=now_ns()-start;
    return gpu->scan_texture;
}
const uint32_t *race_gpu_mesa_stage_boundary(Gpu *gpu) {
    SavedGraphicsState saved;
    if(!gpu || !gpu->seeded || !begin_operation(gpu,&saved)) return NULL;
    gpu->drained=true;
    gpu->boundary=malloc(VRAM_BYTES);
    bool ok=false;
    if(gpu->boundary) {
        glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
        glBindBuffer(GL_COPY_READ_BUFFER,gpu->buffers[VRAM_BUFFER]);
        glBindBuffer(GL_COPY_WRITE_BUFFER,gpu->buffers[STAGING_BUFFER]);
        glBufferData(GL_COPY_WRITE_BUFFER,VRAM_BYTES,NULL,GL_STREAM_READ);
        glCopyBufferSubData(GL_COPY_READ_BUFFER,GL_COPY_WRITE_BUFFER,0,0,VRAM_BYTES);
        if(check_gl("boundary staging copy")) {
            glFinish(); /* exceptional handoff only, never scanout */
            const void *mapped=glMapBufferRange(GL_COPY_WRITE_BUFFER,0,VRAM_BYTES,GL_MAP_READ_BIT);
            if(mapped) {
                memcpy(gpu->boundary,mapped,VRAM_BYTES);
                ok=glUnmapBuffer(GL_COPY_WRITE_BUFFER)==GL_TRUE;
            }
            bool clean=check_gl("boundary staging map"); ok=ok && clean;
        }
    }
    if(!end_operation(gpu,&saved,ok)) return NULL;
    gpu->counts.boundary_bytes=VRAM_BYTES;
    return gpu->boundary;
}
void race_gpu_mesa_diagnostics(Gpu *gpu,bool enabled) {
    if(gpu) gpu->api_trace.enabled=enabled;
}
void race_gpu_mesa_take_diagnostics(Gpu *gpu,RaceApiTrace *out) {
    if(!gpu || !gpu->api_trace.enabled) { memset(out,0,sizeof *out); return; }
    RaceApiTrace *t=&gpu->api_trace;
    *out=*t;
    memset(t->stats,0,sizeof t->stats); t->slow_count=0; t->overflow=0;
}
void race_gpu_mesa_report_diagnostics(Gpu *gpu,void (*emit)(const char *)) {
    RaceApiTrace t;
    if(!gpu || !emit || !gpu->api_trace.enabled) return;
    race_gpu_mesa_take_diagnostics(gpu,&t);
    race_gpu_mesa_format_diagnostics(&t,emit);
}
void race_gpu_mesa_format_diagnostics(const RaceApiTrace *t,void (*emit)(const char *)) {
    if(!t->enabled || !emit) return;
#define API_NAME(n) "gl" #n,
    static const char *const names[]={RACE_API_LIST(API_NAME)};
#undef API_NAME
    static const char *const scopes[]={"capture","prepare","allocate","setup","draw","check","restore",
        "store-draw","store-read","store-error","store-capture","store-prepare","store-restore"};
    char line[1024];
    snprintf(line,sizeof line,"Race scanout API CPU: generation=%llu sequence=%llu slow=%u overflow=%llu threshold-us=1000 (CPU elapsed only, not GPU execution; STORE scopes separate)",
        (unsigned long long)t->generation,(unsigned long long)t->sequence,t->slow_count,(unsigned long long)t->overflow);
    emit(line);
    for(unsigned scope=0;scope<RACE_API_SCOPES;++scope) {
        size_t used=0;
        for(unsigned api=0;api<RACE_API_COUNT;++api) {
            RaceApiStat s=t->stats[scope][api];
            if(!s.count) continue;
            if(!used) used=(size_t)snprintf(line,sizeof line,"Race API CPU %s count/sum-us/max-us:",scopes[scope]);
            if(sizeof line-used<130) {emit(line); used=(size_t)snprintf(line,sizeof line,"Race API CPU %s continued:",scopes[scope]);}
            used+=(size_t)snprintf(line+used,sizeof line-used," %s=%llu/%llu/%llu",names[api],
                (unsigned long long)s.count,(unsigned long long)(s.ns/1000),(unsigned long long)(s.max_ns/1000));
        }
        if(used) emit(line);
    }
    for(unsigned i=0;i<t->slow_count;++i) {
        RaceApiSlow e=t->slow[i];
        snprintf(line,sizeof line,"Race API slow CPU: sequence=%llu generation=%llu size=%ux%u resized=%u store-delta=%llu scope=%s api=%s cpu-us=%llu",
            (unsigned long long)e.sequence,(unsigned long long)e.generation,e.width,e.height,(unsigned)e.resized,
            (unsigned long long)e.store_delta,scopes[e.scope],names[e.api],(unsigned long long)(e.ns/1000));
        emit(line);
    }
}
RaceGpuMesaCounters race_gpu_mesa_counters(const Gpu *gpu) { return gpu->counts; }
