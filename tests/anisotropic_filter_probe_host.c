/* Injection is confined to this host translation unit, never the shared API. */
#include <EGL/egl.h>
#include <GLES3/gl31.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
static GLenum pending_error;
static int hide_extension, allocation_failure, invalid_maximum, maximum_query_error, zero_buffer_name;
static unsigned maximum_queries;
static int shader_failure,readback_failure,mutation_no_anisotropy,mutation_canonical;
static int link_failure;
static void negative_attach_shader(GLuint program,GLuint shader)
{
    if (!link_failure) glAttachShader(program,shader);
}
static int mutation_stale;
static int mutation_same_value_stale, current_synthetic_case;
static int mutation_second_mips_only;
static int mutation_same_value_mips_only;
static unsigned dispatch_invocations,actual_decode_dispatches;
static void negative_dispatch(GLuint x,GLuint y,GLuint z)
{
    unsigned sequence=dispatch_invocations++;
    if ((mutation_second_mips_only || (mutation_same_value_mips_only && current_synthetic_case==7)) &&
        current_synthetic_case>=5 && current_synthetic_case<18 && sequence>=10 && sequence<18) return;
    if ((mutation_stale || (mutation_same_value_stale && current_synthetic_case==7)) &&
        sequence>=9 && sequence<18 && !(x==16 && y==8)) return;
    if (x==32 && y==32) ++actual_decode_dispatches;
    glDispatchCompute(x,y,z);
}
static void negative_shader_source(GLuint shader,GLsizei count,const GLchar *const *sources,const GLint *lengths)
{
    if (shader_failure) {const char *invalid="#version 310 es\ninvalid shader";glShaderSource(shader,1,&invalid,NULL);}
    else glShaderSource(shader,count,sources,lengths);
}
static void negative_sampler_parameter(GLuint sampler,GLenum name,GLfloat value)
{
    if (mutation_no_anisotropy && name==0x84FE) value=1.0f;
    glSamplerParameterf(sampler,name,value);
}
static void *negative_map_buffer(GLenum target,GLintptr offset,GLsizeiptr length,GLbitfield access)
{
    if (readback_failure) {pending_error=GL_OUT_OF_MEMORY;return NULL;}
    if (mutation_canonical && length==1024*512*2) {const unsigned short corrupt=0;glBufferSubData(target,0,2,&corrupt);}
    return glMapBufferRange(target,offset,length,access);
}
static GLenum failed_string_query;
static const GLubyte *negative_get_string(GLenum name)
{
    if (failed_string_query == name) { pending_error = GL_INVALID_ENUM; return NULL; }
    return glGetString(name);
}
static void negative_get_float(GLenum name, GLfloat *value)
{
    if (name == 0x84FF) {
        ++maximum_queries;
        if (maximum_query_error) { *value = 0.0f; pending_error = GL_INVALID_ENUM; return; }
        if (invalid_maximum) { *value = invalid_maximum == 1 ? NAN : 1.0f; return; }
    }
    glGetFloatv(name, value);
}
static unsigned created_names, deleted_names;
static GLuint last_created_name;
static void negative_generate_buffers(GLsizei count, GLuint *names)
{
    if (zero_buffer_name) { for (GLsizei index = 0; index < count; ++index) names[index] = 0; return; }
    glGenBuffers(count, names);
    for (GLsizei index = 0; index < count; ++index) {
        if (names[index]) { ++created_names; last_created_name = names[index]; }
    }
}
static void negative_buffer_data(GLenum target, GLsizeiptr size, const void *data, GLenum usage)
{
    if (allocation_failure) { pending_error = GL_OUT_OF_MEMORY; return; }
    glBufferData(target, size, data, usage);
}
static GLenum negative_get_error(void)
{
    if (pending_error) { GLenum error = pending_error; pending_error = 0; return error; }
    return glGetError();
}
static void count_delete_buffers(GLsizei count, const GLuint *names)
{
    for (GLsizei index = 0; index < count; ++index) if (names[index]) ++deleted_names;
    glDeleteBuffers(count, names);
}
static const GLubyte *negative_get_string_index(GLenum name, GLuint index)
{
    if (failed_string_query == GL_EXTENSIONS) { pending_error = GL_INVALID_ENUM; return NULL; }
    const GLubyte *value = glGetStringi(name, index);
    if (hide_extension && value && !strcmp((const char *)value, "GL_EXT_texture_filter_anisotropic"))
        return (const GLubyte *)"GL_EXT_texture_filter_anisotropic_suffix";
    return value;
}
#define glGetFloatv negative_get_float
#define glDispatchCompute negative_dispatch
#define glAttachShader negative_attach_shader
#define glShaderSource negative_shader_source
#define glSamplerParameterf negative_sampler_parameter
#define glMapBufferRange negative_map_buffer
#define glGetString negative_get_string
#define glGetStringi negative_get_string_index
#define glGenBuffers negative_generate_buffers
#define glBufferData negative_buffer_data
#define glDeleteBuffers count_delete_buffers
#define glGetError negative_get_error
#include "anisotropic_filter_probe.c"
#undef glGetFloatv
#undef glDispatchCompute
#undef glAttachShader
#undef glShaderSource
#undef glSamplerParameterf
#undef glMapBufferRange
#undef glGetString
#undef glGetStringi
#undef glGenBuffers
#undef glBufferData
#undef glDeleteBuffers
#undef glGetError

static int checked_run(const AnisotropicFilterProbeConfiguration *configuration,
                       AnisotropicFilterProbeResults *results)
{
    EGLDisplay display = eglGetCurrentDisplay();
    EGLContext context = eglGetCurrentContext();
    EGLSurface draw = eglGetCurrentSurface(EGL_DRAW), read = eglGetCurrentSurface(EGL_READ);
    EGLenum api = eglQueryAPI();
    GLint before[10] = {0}, after[10] = {0};
    if (context != EGL_NO_CONTEXT) {
        glGetIntegerv(GL_COPY_WRITE_BUFFER_BINDING, &before[0]);
        glGetIntegerv(GL_CURRENT_PROGRAM, &before[1]);
        glGetIntegerv(GL_ACTIVE_TEXTURE, &before[2]);
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &before[3]);
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &before[4]);
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &before[5]);
        glGetIntegerv(GL_VIEWPORT, &before[6]);
    }
    ProbeComputeState compute_before,compute_after;
    GLint major=0,minor=0;
    if (context!=EGL_NO_CONTEXT) {glGetIntegerv(GL_MAJOR_VERSION,&major);glGetIntegerv(GL_MINOR_VERSION,&minor);}
    int compute_available=major>3 || (major==3 && minor>=1);
    if (compute_available) probe_compute_capture(&compute_before);
    dispatch_invocations=actual_decode_dispatches=0;
    current_synthetic_case=configuration ? (int)configuration->synthetic_case : -1;
    int status = run_anisotropic_filter_probe(configuration, results);
    if(results && results->exercise_outcome==ANISOTROPIC_FILTER_PROBE_STAGE_PASSED)
        for(unsigned level=0;level<8;++level)
            assert(results->gpu_mip_generations[level]==results->cache_rebuilds);
    if (compute_available) {
        probe_compute_capture(&compute_after);
        assert(!memcmp(&compute_before,&compute_after,sizeof compute_before));
    }
    assert(eglGetCurrentDisplay() == display && eglGetCurrentContext() == context);
    assert(eglGetCurrentSurface(EGL_DRAW) == draw && eglGetCurrentSurface(EGL_READ) == read);
    assert(eglQueryAPI() == api);
    if (context != EGL_NO_CONTEXT) {
        glGetIntegerv(GL_COPY_WRITE_BUFFER_BINDING, &after[0]);
        glGetIntegerv(GL_CURRENT_PROGRAM, &after[1]);
        glGetIntegerv(GL_ACTIVE_TEXTURE, &after[2]);
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &after[3]);
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &after[4]);
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &after[5]);
        glGetIntegerv(GL_VIEWPORT, &after[6]);
        assert(!memcmp(before, after, sizeof before));
        assert(glGetError() == GL_NO_ERROR);
    }
    return status;
}
#define run_anisotropic_filter_probe checked_run
#include "anisotropic_filter_probe_compatibility.h"
#include "anisotropic_filter_probe_display.h"
static void verify_nearest_fixture_display(void)
{
    AnisotropicProbeDisplay display;
    assert(open_anisotropic_probe_display(&display));
    uint32_t input[16*16],output[16*16];
    for(unsigned y=0;y<16;++y)for(unsigned x=0;x<16;++x)
        input[y*16+x]=0xff000000u|(x*17u)|((y*17u)<<8)|(((x^y)*17u)<<16);
    glBindFramebuffer(GL_FRAMEBUFFER,0);glBindBuffer(GL_PIXEL_PACK_BUFFER,0);
    glPixelStorei(GL_PACK_ALIGNMENT,4);glPixelStorei(GL_PACK_ROW_LENGTH,0);
    glPixelStorei(GL_PACK_SKIP_PIXELS,0);glPixelStorei(GL_PACK_SKIP_ROWS,0);
    assert(draw_anisotropic_probe_display(&display,input,16,16));
    glReadPixels(0,0,16,16,GL_RGBA,GL_UNSIGNED_BYTE,output);
    for(unsigned y=0;y<16;++y)assert(!memcmp(input+y*16,output+(15-y)*16,16*4));
    assert(glGetError()==GL_NO_ERROR);
    close_anisotropic_probe_display(&display);close_anisotropic_probe_display(&display);
    printf("fixture-display=exact-nearest-1to1 bytes=1024\n");
}

static void retain_panel_result(unsigned synthetic_case,const AnisotropicFilterProbeResults *result)
{
    printf("case=%u status=%d mip-delta=%u af-delta=%u rebuilds=%u hits=%u epochs=%u/%u submit-ns=%llu completed-ns=%llu fixture-ns=%llu resources=%u/%u\n",
           synthetic_case,result->status,result->mip_difference_count,result->difference_count,
           result->cache_rebuilds,result->cache_hits,result->source_write_epoch,result->palette_write_epoch,
           (unsigned long long)result->submission_nanoseconds,(unsigned long long)result->completed_nanoseconds,
           (unsigned long long)result->fixture_nanoseconds,
           result->resources_created,result->resources_deleted);
    printf("case=%u stages=%d/%d/%d requested=%g effective=%g applied=%g source-bytes=%u decoded-bytes=%u gpu-generations=%u\n",
           synthetic_case,result->compile_outcome,result->link_outcome,result->exercise_outcome,
           result->requested_ratio,result->effective_ratio,result->applied_ratio,
           result->canonical_comparison_bytes,result->decoded_texture_bytes,result->gpu_decode_generations);
    const char *prefix=getenv("AF_PROBE_PANEL_PREFIX");
    if (prefix) {
        char path[1024];int length=snprintf(path,sizeof path,"%s-case-%u.rgba",prefix,synthetic_case);
        assert(length>0 && (size_t)length<sizeof path);
        FILE *file=fopen(path,"wbx");assert(file);
        assert(fwrite(result->panels,1,sizeof result->panels,file)==sizeof result->panels);
        assert(fclose(file)==0);
    }
    fflush(stdout);
}

static void verify_writer_filtered_panels(unsigned writer_case,const AnisotropicFilterProbeResults *written)
{
    const unsigned writers[]={5,6,7,13,14,15,16};
    unsigned oracle_case=0;
    for(unsigned index=0;index<7;++index)if(writers[index]==writer_case)oracle_case=18+index;
    assert(oracle_case);
    AnisotropicFilterProbeConfiguration request={32.0f,(AnisotropicFilterProbeCase)oracle_case};
    static AnisotropicFilterProbeResults fresh;
    assert(run_anisotropic_filter_probe(&request,&fresh)==ANISOTROPIC_FILTER_PROBE_PASS);
    for(unsigned panel=0;panel<3;++panel)
        assert(!memcmp(written->panels+panel*8192,fresh.panels+panel*8192,8192*4));
}
int main(int argc, char **argv)
{
    assert(argc == 2);
    const char *mutation=getenv("AF_PROBE_MUTATION");
    mutation_no_anisotropy=mutation && !strcmp(mutation,"no-anisotropy");
    mutation_canonical=mutation && !strcmp(mutation,"canonical-pixel");
    mutation_stale=mutation && !strcmp(mutation,"stale-cache");
    mutation_same_value_stale=mutation && !strcmp(mutation,"same-value-stale");
    mutation_second_mips_only=mutation && !strcmp(mutation,"second-mips-only");
    mutation_same_value_mips_only=mutation && !strcmp(mutation,"same-value-mips-only");
    const EGLAttrib attributes[] = {0x3203, strtol(argv[1], NULL, 0), EGL_NONE};
    EGLDisplay display = eglGetPlatformDisplay(0x3202, EGL_DEFAULT_DISPLAY, attributes);
    assert(display != EGL_NO_DISPLAY && eglInitialize(display, NULL, NULL));
    assert(eglBindAPI(EGL_OPENGL_ES_API));
    const EGLint configuration_attributes[] = {
        EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
        EGL_DEPTH_SIZE, 0, EGL_STENCIL_SIZE, 0, EGL_SAMPLE_BUFFERS, 0, EGL_NONE};
    const EGLint context_attributes[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    const EGLint surface_attributes[] = {EGL_WIDTH, 16, EGL_HEIGHT, 16, EGL_NONE};
    EGLConfig configuration; EGLint count;
    assert(eglChooseConfig(display, configuration_attributes, &configuration, 1, &count) && count);
    EGLContext context = eglCreateContext(display, configuration, EGL_NO_CONTEXT, context_attributes);
    EGLSurface surface = eglCreatePbufferSurface(display, configuration, surface_attributes);
    assert(context != EGL_NO_CONTEXT && surface != EGL_NO_SURFACE);
    assert(eglMakeCurrent(display, surface, surface, context));
    AnisotropicFilterProbeConfiguration request = {16.0f, ANISOTROPIC_FILTER_PROBE_CAPABILITY};
    AnisotropicFilterProbeResults result;
    glBindBuffer(0xFFFFFFFFu, 0); /* A real invalid-enum, not injected. */
    assert(run_anisotropic_filter_probe(&request, &result) == ANISOTROPIC_FILTER_PROBE_FAILURE);
    assert(!strcmp(result.resource_failure_reason, "entry-gl-error"));
    assert(!result.resources_created && glGetError() == GL_NO_ERROR);
    const GLenum query_failures[] = {GL_VERSION, GL_SHADING_LANGUAGE_VERSION, GL_RENDERER, GL_EXTENSIONS};
    for (unsigned index = 0; index < sizeof query_failures / sizeof query_failures[0]; ++index) {
        failed_string_query = query_failures[index];
        assert(run_anisotropic_filter_probe(&request, &result) == ANISOTROPIC_FILTER_PROBE_FAILURE);
        const char *reason=query_failures[index]==GL_VERSION ? "version-query-failed" :
                           query_failures[index]==GL_EXTENSIONS ? "extension-token-query-failed" : "identity-query-failed";
        assert(!strcmp(result.resource_failure_reason,reason));
        assert(!result.resources_created && !pending_error);
    }
    failed_string_query = 0;
    hide_extension = 1;
    assert(run_anisotropic_filter_probe(&request, &result) == ANISOTROPIC_FILTER_PROBE_UNSUPPORTED);
    assert(!result.extension_advertised && !result.comparison_count);
    assert(result.exercise_outcome == ANISOTROPIC_FILTER_PROBE_STAGE_NOT_EXERCISED);
    assert(!maximum_queries && !created_names && !deleted_names);
    hide_extension = 0;
    assert(negative_get_string_index(GL_EXTENSIONS, 0));
    GLint extension_count = 0; int independently_advertised = 0;
    glGetIntegerv(GL_NUM_EXTENSIONS, &extension_count);
    for (GLint index = 0; index < extension_count; ++index)
        if (!strcmp((const char *)glGetStringi(GL_EXTENSIONS, (GLuint)index),
                    "GL_EXT_texture_filter_anisotropic")) independently_advertised = 1;
    GLfloat independently_maximum = 1.0f;
    if (independently_advertised) glGetFloatv(0x84FF, &independently_maximum);
    assert(glGetError() == GL_NO_ERROR);
    request.requested_ratio = independently_maximum * 2.0f;
    int status = run_anisotropic_filter_probe(&request, &result);
    assert(result.extension_advertised == independently_advertised);
    assert(result.requested_ratio == request.requested_ratio);
    assert(result.maximum_ratio == independently_maximum);
    assert(result.effective_ratio == independently_maximum);
    assert(status == (independently_advertised ? ANISOTROPIC_FILTER_PROBE_NOT_EXERCISED : ANISOTROPIC_FILTER_PROBE_UNSUPPORTED));
    assert(!result.compile_outcome && !result.link_outcome && !result.exercise_outcome);
    assert(!result.comparison_count && !result.difference_count);
    if (result.major_version==3 && result.minor_version==0 && independently_advertised) {
        request.synthetic_case=ANISOTROPIC_FILTER_PROBE_OBLIQUE_DIAGONAL_0;
        assert(run_anisotropic_filter_probe(&request,&result)==ANISOTROPIC_FILTER_PROBE_UNSUPPORTED);
        assert(!strcmp(result.resource_failure_reason,"compute-requires-es31"));
        assert(!result.resources_created && !result.compile_outcome && !result.comparison_count);
        request.synthetic_case=ANISOTROPIC_FILTER_PROBE_CAPABILITY;
    }
    if (independently_advertised) {
        GLuint caller_buffer;
        glGenBuffers(1, &caller_buffer); glBindBuffer(GL_COPY_WRITE_BUFFER, caller_buffer);
        glBufferData(GL_COPY_WRITE_BUFFER, 32, NULL, GL_STATIC_DRAW);
        unsigned initial_created = created_names, initial_deleted = deleted_names;
        allocation_failure = 1;
        assert(run_anisotropic_filter_probe(&request, &result) == ANISOTROPIC_FILTER_PROBE_FAILURE);
        assert(!strcmp(result.resource_failure_reason, "lifecycle-buffer-allocation-failed"));
        assert(result.resources_created == 1 && result.resources_deleted == 1);
        assert(created_names == initial_created + 1 && deleted_names == initial_deleted + 1);
        assert(!glIsBuffer(last_created_name));
        GLint binding = 0; glGetIntegerv(GL_COPY_WRITE_BUFFER_BINDING, &binding);
        assert((GLuint)binding == caller_buffer && glIsBuffer(caller_buffer));
        assert(eglGetCurrentDisplay() == display && eglGetCurrentContext() == context);
        assert(eglGetCurrentSurface(EGL_DRAW) == surface && eglGetCurrentSurface(EGL_READ) == surface);
        assert(glGetError() == GL_NO_ERROR);
        allocation_failure = 0;
        for (unsigned iteration = 0; iteration < 16; ++iteration) {
            assert(run_anisotropic_filter_probe(&request, &result) == ANISOTROPIC_FILTER_PROBE_NOT_EXERCISED);
            assert(result.resources_created == 1 && result.resources_deleted == 1);
            assert(!glIsBuffer(last_created_name));
            glGetIntegerv(GL_COPY_WRITE_BUFFER_BINDING, &binding);
            assert((GLuint)binding == caller_buffer);
        }
        for (int invalid = 1; invalid <= 2; ++invalid) {
            invalid_maximum = invalid;
            assert(run_anisotropic_filter_probe(&request, &result) == ANISOTROPIC_FILTER_PROBE_FAILURE);
            assert(!strcmp(result.resource_failure_reason, "invalid-advertised-maximum"));
            assert(!result.resources_created);
        }
        invalid_maximum = 0; maximum_query_error = 1;
        assert(run_anisotropic_filter_probe(&request, &result) == ANISOTROPIC_FILTER_PROBE_FAILURE);
        assert(!strcmp(result.resource_failure_reason, "invalid-advertised-maximum"));
        maximum_query_error = 0; zero_buffer_name = 1;
        assert(run_anisotropic_filter_probe(&request, &result) == ANISOTROPIC_FILTER_PROBE_FAILURE);
        assert(!result.resources_created && !result.resources_deleted);
        zero_buffer_name = 0;
        /* Direct resource close coverage: double close, unbound and foreign EGL
         * contexts must never delete the caller's or a foreign numeric name. */
        AnisotropicFilterProbeResources resources = {display, context, 0};
        glGenBuffers(1, &resources.lifecycle_buffer);
        glBindBuffer(GL_COPY_WRITE_BUFFER, resources.lifecycle_buffer);
        GLuint owned_name = resources.lifecycle_buffer;
        assert(eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT));
        assert(!close_probe_resources(&resources, &result) && resources.lifecycle_buffer == owned_name);
        EGLContext foreign = eglCreateContext(display, configuration, EGL_NO_CONTEXT, context_attributes);
        assert(foreign != EGL_NO_CONTEXT && eglMakeCurrent(display, surface, surface, foreign));
        unsigned deleted_before_foreign_close = deleted_names;
        assert(!close_probe_resources(&resources, &result));
        assert(deleted_names == deleted_before_foreign_close && resources.lifecycle_buffer == owned_name);
        assert(eglMakeCurrent(display, surface, surface, context));
        assert(glIsBuffer(owned_name));
        assert(close_probe_resources(&resources, &result));
        assert(!glIsBuffer(owned_name) && !resources.lifecycle_buffer);
        unsigned deleted_after_close = deleted_names;
        assert(close_probe_resources(&resources, &result) && deleted_names == deleted_after_close);
        assert(eglDestroyContext(display, foreign));
        glBindBuffer(GL_COPY_WRITE_BUFFER, caller_buffer);
        request.requested_ratio = 1.0f;
        assert(run_anisotropic_filter_probe(&request, &result) == ANISOTROPIC_FILTER_PROBE_NOT_EXERCISED);
        assert(result.effective_ratio == 1.0f);
        request.requested_ratio = independently_maximum * 2.0f;
        assert(run_anisotropic_filter_probe(&request, &result) == ANISOTROPIC_FILTER_PROBE_NOT_EXERCISED);
        glBindBuffer(GL_COPY_WRITE_BUFFER, 0); glDeleteBuffers(1, &caller_buffer);
    }
    const float invalid_requests[] = {NAN, INFINITY, -INFINITY, 0.0f, -1.0f, 0.5f};
    for (unsigned index = 0; index < sizeof invalid_requests / sizeof invalid_requests[0]; ++index) {
        request.requested_ratio = invalid_requests[index];
        assert(run_anisotropic_filter_probe(&request, &result) == ANISOTROPIC_FILTER_PROBE_FAILURE);
        assert(!strcmp(result.resource_failure_reason, "invalid-requested-ratio"));
        assert(!result.resources_created);
    }
    request.requested_ratio = independently_maximum * 2.0f;
    request.synthetic_case = (AnisotropicFilterProbeCase)999;
    assert(run_anisotropic_filter_probe(&request, &result) == ANISOTROPIC_FILTER_PROBE_FAILURE);
    assert(!strcmp(result.resource_failure_reason, "case-not-implemented"));
    request.synthetic_case = ANISOTROPIC_FILTER_PROBE_CAPABILITY;
    assert(run_anisotropic_filter_probe(NULL, &result) == ANISOTROPIC_FILTER_PROBE_FAILURE);
    assert(run_anisotropic_filter_probe(&request, NULL) == ANISOTROPIC_FILTER_PROBE_FAILURE);
    assert(run_anisotropic_filter_probe(&request, &result) == status);
    assert(eglGetCurrentDisplay() == display && eglGetCurrentContext() == context);
    assert(eglGetCurrentSurface(EGL_DRAW) == surface && eglGetCurrentSurface(EGL_READ) == surface);
    printf("backend=%s\nGL=%.127s\nGLSL=%.127s\nrenderer=%.191s\n", argv[1], result.version, result.shading_language_version, result.renderer);
    printf("phase=capability status=%d advertised=%d maximum=%g requested=%g effective=%g\n"
           "compile-stage=%d link-stage=%d exercise-stage=%d comparisons=%u differences=%u resources=%u/%u visual-af=not-exercised\n",
           result.status, result.extension_advertised, result.maximum_ratio, result.requested_ratio, result.effective_ratio,
           result.compile_outcome, result.link_outcome, result.exercise_outcome, result.comparison_count,
           result.difference_count, result.resources_created, result.resources_deleted);
    assert(eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT));
    assert(run_anisotropic_filter_probe(&request, &result) == ANISOTROPIC_FILTER_PROBE_FAILURE);
    assert(!strcmp(result.resource_failure_reason, "no-current-context"));
    assert(!result.resources_created && !result.comparison_count);
    const EGLint compute_attributes[] = {EGL_CONTEXT_MAJOR_VERSION, 3, EGL_CONTEXT_MINOR_VERSION, 1, EGL_NONE};
    EGLContext compute_context = eglCreateContext(display, configuration, EGL_NO_CONTEXT, compute_attributes);
    if (compute_context == EGL_NO_CONTEXT) {
        printf("compute-context=unsupported egl-error=0x%x visual-af=not-exercised\n", eglGetError());
    } else {
        assert(eglMakeCurrent(display, surface, surface, compute_context));
        GLuint caller_buffers[3],caller_textures[2],caller_sampler,caller_framebuffers[2],caller_vao;
        glGenBuffers(3,caller_buffers); glGenTextures(2,caller_textures);
        glGenSamplers(1,&caller_sampler); glGenFramebuffers(2,caller_framebuffers); glGenVertexArrays(1,&caller_vao);
        GLint alignment; glGetIntegerv(GL_SHADER_STORAGE_BUFFER_OFFSET_ALIGNMENT,&alignment);
        glBindBuffer(GL_SHADER_STORAGE_BUFFER,caller_buffers[0]);
        glBufferData(GL_SHADER_STORAGE_BUFFER,alignment*2+1024,NULL,GL_DYNAMIC_COPY);
        for (unsigned index=0;index<2;++index) glBindBufferRange(GL_SHADER_STORAGE_BUFFER,index,caller_buffers[0],alignment*(index+1),512);
        glBindBuffer(GL_COPY_READ_BUFFER,caller_buffers[0]);
        glBindBuffer(GL_PIXEL_PACK_BUFFER,caller_buffers[1]); glBufferData(GL_PIXEL_PACK_BUFFER,4096,NULL,GL_DYNAMIC_COPY);
        glBindBuffer(GL_PIXEL_UNPACK_BUFFER,caller_buffers[2]); glBufferData(GL_PIXEL_UNPACK_BUFFER,4096,NULL,GL_DYNAMIC_COPY);
        glPixelStorei(GL_PACK_ALIGNMENT,8);glPixelStorei(GL_UNPACK_ALIGNMENT,8);
        glPixelStorei(GL_PACK_ROW_LENGTH,23);glPixelStorei(GL_UNPACK_ROW_LENGTH,29);
        glPixelStorei(GL_PACK_SKIP_PIXELS,2);glPixelStorei(GL_UNPACK_SKIP_ROWS,3);
        glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,caller_textures[0]);
        glTexStorage2D(GL_TEXTURE_2D,2,GL_RGBA8,8,8);
        glBindImageTexture(0,caller_textures[0],1,GL_FALSE,0,GL_READ_WRITE,GL_RGBA8);
        glBindImageTexture(1,caller_textures[0],0,GL_FALSE,0,GL_READ_ONLY,GL_RGBA8);
        glBindSampler(0,caller_sampler);
        glActiveTexture(GL_TEXTURE3);glBindTexture(GL_TEXTURE_2D,caller_textures[1]);glTexStorage2D(GL_TEXTURE_2D,1,GL_RGBA8,4,4);
        glBindSampler(3,caller_sampler);
        glBindFramebuffer(GL_READ_FRAMEBUFFER,caller_framebuffers[0]);glBindFramebuffer(GL_DRAW_FRAMEBUFFER,caller_framebuffers[1]);
        glBindVertexArray(caller_vao); glViewport(3,4,7,8);
        AnisotropicFilterProbeResults caller_program_result={0};
        GLuint caller_program=probe_compute_program(anisotropic_probe_decode_shader,&caller_program_result);
        assert(caller_program);glUseProgram(caller_program);assert(glGetError()==GL_NO_ERROR);
        request.synthetic_case = (AnisotropicFilterProbeCase)1;
        glBindBuffer(0xFFFFFFFFu,0);
        assert(run_anisotropic_filter_probe(&request,&result)==ANISOTROPIC_FILTER_PROBE_FAILURE);
        assert(!strcmp(result.resource_failure_reason,"entry-gl-error") && !result.resources_created);
        hide_extension=1;
        assert(run_anisotropic_filter_probe(&request,&result)==ANISOTROPIC_FILTER_PROBE_UNSUPPORTED);
        assert(!result.resources_created && !result.compile_outcome);
        hide_extension=0;
        int compute_status = run_anisotropic_filter_probe(&request, &result);
        printf("compute-status=%d reason=%s GL=%s\n", compute_status, result.resource_failure_reason, result.version);
        fflush(stdout);
        assert(compute_status == ANISOTROPIC_FILTER_PROBE_PASS);
        assert(result.compile_outcome == ANISOTROPIC_FILTER_PROBE_STAGE_PASSED);
        assert(result.link_outcome == ANISOTROPIC_FILTER_PROBE_STAGE_PASSED);
        assert(result.exercise_outcome == ANISOTROPIC_FILTER_PROBE_STAGE_PASSED);
        assert(result.comparison_count && result.difference_count);
        assert(result.applied_ratio==result.effective_ratio && result.effective_ratio==independently_maximum);
        assert(result.resources_created == result.resources_deleted);
        retain_panel_result(1,&result);
        AnisotropicFilterProbeResults first_diagonal = result;
        for (int synthetic_case=2; synthetic_case<=4; ++synthetic_case) {
            request.synthetic_case=(AnisotropicFilterProbeCase)synthetic_case;
            assert(run_anisotropic_filter_probe(&request,&result)==ANISOTROPIC_FILTER_PROBE_PASS);
            assert(result.mip_difference_count && result.difference_count);
            assert(result.canonical_comparison_bytes==1024u*512u*2u);
            assert(result.cache_rebuilds==1 && result.cache_hits==2);
            if (synthetic_case>=3) for (unsigned y=0; y<64; ++y) for (unsigned x=0; x<128; ++x) {
                unsigned tx=x*2+1,ty=(y*16+8)&255u;
                unsigned color=((tx/4)&1u) ? 0xffff0000u : 0xff0000ffu;
                if ((ty/32)&1u) color=((tx/4)&1u) ? 0xffffffffu : 0xff00ff00u;
                assert(result.panels[y*128+x]==color);
            }
            if (synthetic_case==2) assert(!memcmp(first_diagonal.panels,result.panels,sizeof result.panels));
            if (synthetic_case==3) first_diagonal=result;
            if (synthetic_case==4) assert(!memcmp(first_diagonal.panels,result.panels,sizeof result.panels));
            retain_panel_result((unsigned)synthetic_case,&result);
        }
        first_diagonal=result;
        /* New writer classes must invalidate an actual GPU decode, not just a
         * CPU counter. Positive fixtures use fixed equal-depth reference. */
        for (int synthetic_case=13; synthetic_case<=16; ++synthetic_case) {
            request.synthetic_case=(AnisotropicFilterProbeCase)synthetic_case;
            assert(run_anisotropic_filter_probe(&request,&result)==ANISOTROPIC_FILTER_PROBE_PASS);
            assert(result.cache_rebuilds==2 && result.cache_hits==1);
            assert(result.gpu_decode_generations==2);
            if (synthetic_case==13 || synthetic_case==14)
                assert(memcmp(first_diagonal.panels,result.panels,sizeof result.panels));
            else assert(!memcmp(first_diagonal.panels,result.panels,sizeof result.panels));
            retain_panel_result((unsigned)synthetic_case,&result);
        }
        request.synthetic_case=(AnisotropicFilterProbeCase)17;
        assert(run_anisotropic_filter_probe(&request,&result)==ANISOTROPIC_FILTER_PROBE_UNSUPPORTED);
        assert(!strcmp(result.resource_failure_reason,"synthetic-unsafe-footprint"));
        for (int synthetic_case=5; synthetic_case<=7; ++synthetic_case) {
            request.synthetic_case=(AnisotropicFilterProbeCase)synthetic_case;
            assert(run_anisotropic_filter_probe(&request,&result)==ANISOTROPIC_FILTER_PROBE_PASS);
            if (synthetic_case==7) assert(!memcmp(first_diagonal.panels,result.panels,sizeof result.panels));
            else assert(memcmp(first_diagonal.panels,result.panels,sizeof result.panels));
            assert(result.cache_rebuilds==2 && result.cache_hits==1);
            assert(actual_decode_dispatches==2);
            assert(result.source_write_epoch== (synthetic_case==5 ? 1u : 2u));
            assert(result.palette_write_epoch== (synthetic_case==5 ? 2u : 1u));
            retain_panel_result((unsigned)synthetic_case,&result);
        }
        for (int synthetic_case=8; synthetic_case<=12; ++synthetic_case) {
            /* Filtered panels must equal a fresh post-write GPU decode, not
             * merely differ somewhere in the three-panel aggregate. */
            if(synthetic_case==8) for(unsigned index=0;index<7;++index){
                const unsigned writers[]={5,6,7,13,14,15,16};
                request.synthetic_case=(AnisotropicFilterProbeCase)writers[index];
                assert(run_anisotropic_filter_probe(&request,&result)==ANISOTROPIC_FILTER_PROBE_PASS);
                verify_writer_filtered_panels(writers[index],&result);
            }
            request.synthetic_case=(AnisotropicFilterProbeCase)synthetic_case;
            assert(run_anisotropic_filter_probe(&request,&result)==ANISOTROPIC_FILTER_PROBE_UNSUPPORTED);
            assert(!result.resources_created && !result.comparison_count && result.resource_failure_reason[0]);
            printf("reject-case=%d status=%d reason=%s\n",synthetic_case,result.status,result.resource_failure_reason);
        }
        request.synthetic_case=ANISOTROPIC_FILTER_PROBE_OBLIQUE_DIAGONAL_0;
        allocation_failure=1;
        assert(run_anisotropic_filter_probe(&request,&result)==ANISOTROPIC_FILTER_PROBE_FAILURE);
        assert(result.resources_created==result.resources_deleted);
        allocation_failure=0;
        shader_failure=1;
        assert(run_anisotropic_filter_probe(&request,&result)==ANISOTROPIC_FILTER_PROBE_FAILURE);
        assert(result.compile_outcome==ANISOTROPIC_FILTER_PROBE_STAGE_FAILED);
        assert(result.resources_created==result.resources_deleted);
        shader_failure=0;link_failure=1;
        assert(run_anisotropic_filter_probe(&request,&result)==ANISOTROPIC_FILTER_PROBE_FAILURE);
        assert(result.compile_outcome==ANISOTROPIC_FILTER_PROBE_STAGE_PASSED);
        assert(result.link_outcome==ANISOTROPIC_FILTER_PROBE_STAGE_FAILED);
        assert(result.resources_created==result.resources_deleted);
        link_failure=0;readback_failure=1;
        assert(run_anisotropic_filter_probe(&request,&result)==ANISOTROPIC_FILTER_PROBE_FAILURE);
        assert(result.resources_created==result.resources_deleted);
        readback_failure=0;
        request.requested_ratio=1.0f;
        assert(run_anisotropic_filter_probe(&request,&result)==ANISOTROPIC_FILTER_PROBE_NOT_EXERCISED);
        assert(!result.difference_count && result.mip_difference_count);
        assert(!memcmp(result.panels+8192,result.panels+2*8192,8192*4));
        request.requested_ratio=32.0f;
        assert(run_anisotropic_filter_probe(&request,&result)==ANISOTROPIC_FILTER_PROBE_PASS);
        GLint preserved;
        glGetIntegerv(GL_PACK_ALIGNMENT,&preserved);assert(preserved==8);
        glGetIntegerv(GL_UNPACK_ALIGNMENT,&preserved);assert(preserved==8);
        glGetIntegerv(GL_PACK_ROW_LENGTH,&preserved);assert(preserved==23);
        glGetIntegerv(GL_UNPACK_ROW_LENGTH,&preserved);assert(preserved==29);
        glGetIntegerv(GL_PACK_SKIP_PIXELS,&preserved);assert(preserved==2);
        glGetIntegerv(GL_UNPACK_SKIP_ROWS,&preserved);assert(preserved==3);
        glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING,&preserved);assert((GLuint)preserved==caller_buffers[1]);
        glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING,&preserved);assert((GLuint)preserved==caller_buffers[2]);
        glGetIntegerv(GL_TEXTURE_BINDING_2D,&preserved);assert((GLuint)preserved==caller_textures[1]);
        glUseProgram(0);glDeleteProgram(caller_program);
        glDeleteBuffers(3,caller_buffers);glDeleteTextures(2,caller_textures);glDeleteSamplers(1,&caller_sampler);
        glDeleteFramebuffers(2,caller_framebuffers);glDeleteVertexArrays(1,&caller_vao);
        unsigned canonical_mutation=mutation && !strcmp(mutation,"replay-pixel") ? 1u :
            mutation && !strcmp(mutation,"store-byte") ? 2u :
            mutation && !strcmp(mutation,"handoff-byte") ? 3u : 0u;
        char canonical_failure[256]={0};
        for (unsigned diagonal=0;diagonal<2;++diagonal) {
            int exact=verify_canonical_compatibility(diagonal,canonical_mutation,canonical_failure,sizeof canonical_failure);
            if (!exact) fprintf(stderr,"canonical-failure=%s\n",canonical_failure);
            assert(exact);
        }
        verify_nearest_fixture_display();
        assert(eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT));
        assert(eglDestroyContext(display, compute_context));
    }
    assert(eglDestroySurface(display, surface)); assert(eglDestroyContext(display, context));
    assert(eglTerminate(display));
    return 0;
}
