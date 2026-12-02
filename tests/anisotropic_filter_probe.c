#include "anisotropic_filter_probe.h"
#include <EGL/egl.h>
#include <GLES3/gl31.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static int probe_failure(AnisotropicFilterProbeResults *results, const char *reason)
{
    results->status = ANISOTROPIC_FILTER_PROBE_FAILURE;
    snprintf(results->resource_failure_reason, sizeof results->resource_failure_reason, "%s", reason);
    return results->status;
}

typedef struct AnisotropicFilterProbeResources {
    EGLDisplay owner_display;
    EGLContext owner_context;
    GLuint lifecycle_buffer;
} AnisotropicFilterProbeResources;

/* Idempotent, and never delete numeric names in another context. The caller
 * must restore the owner context before retrying a refused close. */
static int close_probe_resources(AnisotropicFilterProbeResources *resources,
                                 AnisotropicFilterProbeResults *results)
{
    if (!resources->lifecycle_buffer) return 1;
    if (eglGetCurrentDisplay() != resources->owner_display ||
        eglGetCurrentContext() != resources->owner_context) return 0;
    glDeleteBuffers(1, &resources->lifecycle_buffer);
    resources->lifecycle_buffer = 0;
    ++results->resources_deleted;
    return glGetError() == GL_NO_ERROR;
}

static int probe_lifecycle(AnisotropicFilterProbeResults *results)
{
    AnisotropicFilterProbeResources resources = {
        eglGetCurrentDisplay(), eglGetCurrentContext(), 0};
    GLint saved_copy_write_buffer = 0;
    glGetIntegerv(GL_COPY_WRITE_BUFFER_BINDING, &saved_copy_write_buffer);
    if (glGetError() != GL_NO_ERROR) return probe_failure(results, "binding-query-failed");
    glGenBuffers(1, &resources.lifecycle_buffer);
    if (resources.lifecycle_buffer) ++results->resources_created;
    int success = resources.lifecycle_buffer && glGetError() == GL_NO_ERROR;
    if (success) {
        glBindBuffer(GL_COPY_WRITE_BUFFER, resources.lifecycle_buffer);
        glBufferData(GL_COPY_WRITE_BUFFER, 16, NULL, GL_STATIC_DRAW);
        success = glGetError() == GL_NO_ERROR;
    }
    /* Drain one generation error even when the name was zero. */
    if (!success) (void)glGetError();
    int closed = close_probe_resources(&resources, results);
    glBindBuffer(GL_COPY_WRITE_BUFFER, (GLuint)saved_copy_write_buffer);
    int restored = glGetError() == GL_NO_ERROR;
    if (!closed || !restored) return probe_failure(results, "lifecycle-cleanup-failed");
    if (!success) return probe_failure(results, "lifecycle-buffer-allocation-failed");
    return ANISOTROPIC_FILTER_PROBE_NOT_EXERCISED;
}

#include "anisotropic_filter_probe_compute.h"

static int run_anisotropic_filter_probe_internal(const AnisotropicFilterProbeConfiguration *configuration,
                                 AnisotropicFilterProbeResults *results)
{
    if (!results) return ANISOTROPIC_FILTER_PROBE_FAILURE;
    memset(results, 0, sizeof *results);
    results->status = ANISOTROPIC_FILTER_PROBE_FAILURE;
    results->maximum_ratio = results->effective_ratio = 1.0f;
    if (!configuration) return probe_failure(results, "null-configuration");
    results->requested_ratio = configuration->requested_ratio;
    if (!isfinite(configuration->requested_ratio) || configuration->requested_ratio < 1.0f)
        return probe_failure(results, "invalid-requested-ratio");
    if (configuration->synthetic_case < ANISOTROPIC_FILTER_PROBE_CAPABILITY ||
        configuration->synthetic_case > ANISOTROPIC_FILTER_PROBE_FRESH_SAME_PALETTE)
        return probe_failure(results, "case-not-implemented");
    if (eglGetCurrentContext() == EGL_NO_CONTEXT || eglGetCurrentDisplay() == EGL_NO_DISPLAY)
        return probe_failure(results, "no-current-context");
    if (glGetError() != GL_NO_ERROR) return probe_failure(results, "entry-gl-error");
    const GLubyte *version = glGetString(GL_VERSION);
    if (!version) { (void)glGetError(); return probe_failure(results, "version-query-failed"); }
    snprintf(results->version, sizeof results->version, "%s", (const char *)version);
    if (sscanf(results->version, "OpenGL ES %d.%d", &results->major_version, &results->minor_version) != 2 || results->major_version < 3) {
        results->status = ANISOTROPIC_FILTER_PROBE_UNSUPPORTED;
        return results->status;
    }
    const GLubyte *language = glGetString(GL_SHADING_LANGUAGE_VERSION);
    const GLubyte *renderer = glGetString(GL_RENDERER);
    if (!language || !renderer) { (void)glGetError(); return probe_failure(results, "identity-query-failed"); }
    snprintf(results->shading_language_version, sizeof results->shading_language_version, "%s", (const char *)language);
    snprintf(results->renderer, sizeof results->renderer, "%s", (const char *)renderer);
    GLint extension_count = 0;
    glGetIntegerv(GL_NUM_EXTENSIONS, &extension_count);
    if (glGetError() != GL_NO_ERROR || extension_count < 0 || extension_count > 65536)
        return probe_failure(results, "extension-count-query-failed");
    for (GLint index = 0; index < extension_count; ++index) {
        const GLubyte *extension = glGetStringi(GL_EXTENSIONS, (GLuint)index);
        if (!extension) { (void)glGetError(); return probe_failure(results, "extension-token-query-failed"); }
        if (!strcmp((const char *)extension, "GL_EXT_texture_filter_anisotropic"))
            results->extension_advertised = 1;
    }
    if (glGetError() != GL_NO_ERROR) return probe_failure(results, "extension-query-error");
    if (!results->extension_advertised) {
        results->status = ANISOTROPIC_FILTER_PROBE_UNSUPPORTED;
        return results->status;
    }
    GLfloat maximum = 0.0f;
    glGetFloatv(0x84FF /* GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT */, &maximum);
    if (glGetError() != GL_NO_ERROR || !isfinite(maximum) || maximum < 2.0f)
        return probe_failure(results, "invalid-advertised-maximum");
    results->maximum_ratio = maximum;
    results->effective_ratio = fminf(configuration->requested_ratio, maximum);
    if (configuration->synthetic_case != ANISOTROPIC_FILTER_PROBE_CAPABILITY)
        return probe_compute(configuration,results);
    results->status = (AnisotropicFilterProbeStatus)probe_lifecycle(results);
    return results->status;
}

int run_anisotropic_filter_probe(const AnisotropicFilterProbeConfiguration *configuration,
                                 AnisotropicFilterProbeResults *results)
{
    uint64_t start=probe_nanoseconds();
    int status=run_anisotropic_filter_probe_internal(configuration,results);
    if (results) results->fixture_nanoseconds=probe_nanoseconds()-start;
    return status;
}
