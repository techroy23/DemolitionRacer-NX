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
    const GLubyte *value = glGetStringi(name, index);
    if (hide_extension && value && !strcmp((const char *)value, "GL_EXT_texture_filter_anisotropic"))
        return (const GLubyte *)"GL_EXT_texture_filter_anisotropic_suffix";
    return value;
}
#define glGetFloatv negative_get_float
#define glGetStringi negative_get_string_index
#define glGenBuffers negative_generate_buffers
#define glBufferData negative_buffer_data
#define glDeleteBuffers count_delete_buffers
#define glGetError negative_get_error
#include "anisotropic_filter_probe.c"
#undef glGetFloatv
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
    int status = run_anisotropic_filter_probe(configuration, results);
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

int main(int argc, char **argv)
{
    assert(argc == 2);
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
    assert(eglDestroySurface(display, surface)); assert(eglDestroyContext(display, context));
    assert(eglTerminate(display));
    return 0;
}
