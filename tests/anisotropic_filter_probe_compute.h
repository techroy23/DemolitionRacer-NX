/* Included only by the standalone probe, not by the live game. */
#include "anisotropic_filter_probe_shaders.h"
#include <stdint.h>
#include <stdlib.h>
#include <time.h>
#ifdef __SWITCH__
#include <switch.h>
#endif

enum { PROBE_VRAM_BYTES = 1024*512*2, PROBE_PANEL_PIXELS = 128*64,
       PROBE_PANEL_BYTES = PROBE_PANEL_PIXELS*3*4, PROBE_MIP_LEVELS = 9,
       PROBE_MAX_DECODED_IMAGES = 1, PROBE_MAX_REBUILDS = 2,
       PROBE_DECODED_BYTE_CAP = 349524, PROBE_SAMPLE_PIXEL_CAP = 3*128*64 };

typedef struct ProbeComputeState {
    GLint program, active_texture, texture, sampler, storage, copy_read;
    GLint indexed_buffers[2], images[2][6];
    GLint64 offsets[2], sizes[2];
} ProbeComputeState;
static void probe_compute_capture(ProbeComputeState *state)
{
    memset(state, 0, sizeof *state);
    glGetIntegerv(GL_CURRENT_PROGRAM, &state->program);
    glGetIntegerv(GL_ACTIVE_TEXTURE, &state->active_texture);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &state->texture);
    glGetIntegerv(GL_SAMPLER_BINDING, &state->sampler);
    glGetIntegerv(GL_SHADER_STORAGE_BUFFER_BINDING, &state->storage);
    glGetIntegerv(GL_COPY_READ_BUFFER_BINDING, &state->copy_read);
    const GLenum image_names[6] = {GL_IMAGE_BINDING_NAME,GL_IMAGE_BINDING_LEVEL,
        GL_IMAGE_BINDING_LAYERED,GL_IMAGE_BINDING_LAYER,GL_IMAGE_BINDING_ACCESS,GL_IMAGE_BINDING_FORMAT};
    for (unsigned index=0; index<2; ++index) {
        glGetIntegeri_v(GL_SHADER_STORAGE_BUFFER_BINDING,index,&state->indexed_buffers[index]);
        glGetInteger64i_v(GL_SHADER_STORAGE_BUFFER_START,index,&state->offsets[index]);
        glGetInteger64i_v(GL_SHADER_STORAGE_BUFFER_SIZE,index,&state->sizes[index]);
        for (unsigned field=0; field<6; ++field) glGetIntegeri_v(image_names[field],index,&state->images[index][field]);
    }
    glActiveTexture((GLenum)state->active_texture);
}
static void probe_compute_restore(const ProbeComputeState *state)
{
    for (unsigned index=0; index<2; ++index) {
        if (state->indexed_buffers[index] && state->sizes[index])
            glBindBufferRange(GL_SHADER_STORAGE_BUFFER,index,(GLuint)state->indexed_buffers[index],
                              (GLintptr)state->offsets[index],(GLsizeiptr)state->sizes[index]);
        else glBindBufferBase(GL_SHADER_STORAGE_BUFFER,index,(GLuint)state->indexed_buffers[index]);
        const GLint *image=state->images[index];
        glBindImageTexture(index,(GLuint)image[0],image[1],(GLboolean)image[2],image[3],(GLenum)image[4],(GLenum)image[5]);
    }
    glBindBuffer(GL_SHADER_STORAGE_BUFFER,(GLuint)state->storage);
    glBindBuffer(GL_COPY_READ_BUFFER,(GLuint)state->copy_read);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D,(GLuint)state->texture);
    glBindSampler(0,(GLuint)state->sampler);
    glActiveTexture((GLenum)state->active_texture); glUseProgram((GLuint)state->program);
}
static uint64_t probe_nanoseconds(void)
{
#ifdef __SWITCH__
    return armTicksToNs(armGetSystemTick());
#else
    struct timespec value; timespec_get(&value,TIME_UTC);
    return (uint64_t)value.tv_sec*1000000000u+(uint64_t)value.tv_nsec;
#endif
}
static GLuint probe_compute_program(const char *source, AnisotropicFilterProbeResults *results)
{
    GLuint shader=glCreateShader(GL_COMPUTE_SHADER),program=0;
    if (!shader) return 0;
    ++results->resources_created;
    glShaderSource(shader,1,&source,NULL); glCompileShader(shader);
    GLint compiled=0; glGetShaderiv(shader,GL_COMPILE_STATUS,&compiled);
    if (!compiled) {
        results->compile_outcome=ANISOTROPIC_FILTER_PROBE_STAGE_FAILED;
        glGetShaderInfoLog(shader,sizeof results->shader_diagnostic,NULL,results->shader_diagnostic);
        goto cleanup;
    }
    results->compile_outcome=ANISOTROPIC_FILTER_PROBE_STAGE_PASSED;
    program=glCreateProgram();
    if (!program) goto cleanup;
    ++results->resources_created;
    glAttachShader(program,shader); glLinkProgram(program);
    GLint linked=0; glGetProgramiv(program,GL_LINK_STATUS,&linked);
    if (!linked) {
        results->link_outcome=ANISOTROPIC_FILTER_PROBE_STAGE_FAILED;
        glGetProgramInfoLog(program,sizeof results->shader_diagnostic,NULL,results->shader_diagnostic);
        glDeleteProgram(program); ++results->resources_deleted; program=0;
    }
cleanup:
    glDeleteShader(shader); ++results->resources_deleted;
    return program;
}
static void probe_postwrite_seed(uint16_t *source,unsigned writer)
{
    if(writer==ANISOTROPIC_FILTER_PROBE_PALETTE_WRITE) source[256*1024+1]=0x03ff;
    if(writer==ANISOTROPIC_FILTER_PROBE_SOURCE_WRITE)
        for(unsigned y=0;y<256;++y)for(unsigned x=0;x<256;++x){
            unsigned shift=(x&3u)*4u,index=(source[y*1024+x/4]>>shift)&15u;
            unsigned replacement=index==1?2u:index==2?1u:index==3?4u:3u;
            source[y*1024+x/4]=(uint16_t)((source[y*1024+x/4]&~(15u<<shift))|(replacement<<shift));
        }
    if(writer==ANISOTROPIC_FILTER_PROBE_SOURCE_COPY)memcpy(source+32*1024,source,32*1024*2);
    if(writer==ANISOTROPIC_FILTER_PROBE_SOURCE_FILL)
        for(unsigned y=0;y<32;++y)for(unsigned x=0;x<64;++x)source[y*1024+x]=0x1111;
}
static int probe_compute(const AnisotropicFilterProbeConfiguration *configuration,
                         AnisotropicFilterProbeResults *results)
{
    if (results->major_version==3 && results->minor_version<1) {
        results->status=ANISOTROPIC_FILTER_PROBE_UNSUPPORTED;
        snprintf(results->resource_failure_reason,sizeof results->resource_failure_reason,"compute-requires-es31");
        return results->status;
    }

    ProbeComputeState state; probe_compute_capture(&state);
    if (glGetError()!=GL_NO_ERROR) return probe_failure(results,"compute-state-query-failed");
    GLuint programs[3]={0},buffers[2]={0},texture=0,samplers[3]={0};
    uint16_t *source=calloc(1,PROBE_VRAM_BYTES);
    const char *failure="compute-resource-failed";
    int success=0;
    const unsigned writers[]={5,6,7,13,14,15,16};
    const int fresh=configuration->synthetic_case>=ANISOTROPIC_FILTER_PROBE_FRESH_PALETTE;
    const unsigned writer=fresh?writers[configuration->synthetic_case-18]:(unsigned)configuration->synthetic_case;
    if (!source) goto cleanup;
    /* Explicit synthetic logical image: 256x256, repeat in both directions.
     * No assertion about the boundaries of any real-game atlas. */
    for (unsigned y=0; y<256; ++y) for (unsigned x=0; x<256; ++x) {
        unsigned index=((x/4u)&1u) ? 2u : 1u;
        if ((y/32u)&1u) index+=2u;
        source[y*1024+x/4] |= (uint16_t)(index<<((x&3u)*4u));
    }
    source[256*1024+1]=0x001f; source[256*1024+2]=0x7c00;
    source[256*1024+3]=0x03e0; source[256*1024+4]=0x7fff;
    if(fresh)probe_postwrite_seed(source,writer);
    if (configuration->synthetic_case==ANISOTROPIC_FILTER_PROBE_TRANSPARENT) source[256*1024+1]=0;
    if (configuration->synthetic_case==ANISOTROPIC_FILTER_PROBE_STP) source[256*1024+1]|=0x8000;
    const unsigned window=configuration->synthetic_case==ANISOTROPIC_FILTER_PROBE_WINDOW ? 1u : 0u;
    const int source_destination_overlap=configuration->synthetic_case==ANISOTROPIC_FILTER_PROBE_FEEDBACK;
    const unsigned byte_budget=configuration->synthetic_case==ANISOTROPIC_FILTER_PROBE_BUDGET ? PROBE_DECODED_BYTE_CAP-1u : PROBE_DECODED_BYTE_CAP;
    /* Inspect categorical source colors before allocating a normalized cache.
     * This is intentionally conservative for the *declared* synthetic image. */
    const char *rejection=NULL;
    for (unsigned y=0; y<256 && !rejection; ++y) for (unsigned x=0; x<256; ++x) {
        unsigned index=(source[y*1024+x/4]>>((x&3u)*4u))&15u;
        uint16_t color=source[256*1024+index];
        if (!color) {rejection="synthetic-transparent-palette";break;}
        if (color&0x8000) {rejection="synthetic-stp-palette";break;}
    }
    if (window) rejection="synthetic-discontinuous-window";
    if (source_destination_overlap) rejection="synthetic-canonical-feedback";
    if (byte_budget<PROBE_DECODED_BYTE_CAP) rejection="synthetic-cache-budget";
    if (configuration->synthetic_case==ANISOTROPIC_FILTER_PROBE_UNSAFE_FOOTPRINT)
        rejection="synthetic-unsafe-footprint";
    if (rejection) {
        free(source);probe_compute_restore(&state);
        if (glGetError()!=GL_NO_ERROR) return probe_failure(results,"compute-state-restore-failed");
        results->status=ANISOTROPIC_FILTER_PROBE_UNSUPPORTED;
        snprintf(results->resource_failure_reason,sizeof results->resource_failure_reason,"%s",rejection);
        return results->status;
    }
    const char *sources[3]={anisotropic_probe_decode_shader,anisotropic_probe_mip_shader,anisotropic_probe_sample_shader};
    for (unsigned index=0; index<3; ++index) {
        programs[index]=probe_compute_program(sources[index],results);
        if (!programs[index]) { failure="compute-shader-or-link-failed"; goto cleanup; }
    }
    results->compile_outcome=results->link_outcome=ANISOTROPIC_FILTER_PROBE_STAGE_PASSED;
    glGenBuffers(2,buffers); glGenTextures(1,&texture); glGenSamplers(3,samplers);
    for (unsigned index=0; index<2; ++index) if (buffers[index]) ++results->resources_created;
    if (texture) ++results->resources_created;
    for (unsigned index=0; index<3; ++index) if (samplers[index]) ++results->resources_created;
    if (!buffers[0] || !buffers[1] || !texture || !samplers[0] || !samplers[1] || !samplers[2]) goto cleanup;
    glBindBuffer(GL_SHADER_STORAGE_BUFFER,buffers[0]);
    glBufferData(GL_SHADER_STORAGE_BUFFER,PROBE_VRAM_BYTES,source,GL_STATIC_DRAW);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER,0,buffers[0]);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER,buffers[1]);
    glBufferData(GL_SHADER_STORAGE_BUFFER,PROBE_PANEL_BYTES+9*4,NULL,GL_DYNAMIC_READ);
    const uint32_t generation_zero[9]={0};
    glBufferSubData(GL_SHADER_STORAGE_BUFFER,PROBE_PANEL_BYTES,sizeof generation_zero,generation_zero);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER,1,buffers[1]);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D,texture);
    glTexStorage2D(GL_TEXTURE_2D,PROBE_MIP_LEVELS,GL_RGBA8,256,256);
    for (unsigned index=0; index<3; ++index) {
        glSamplerParameteri(samplers[index],GL_TEXTURE_MIN_FILTER,index ? GL_LINEAR_MIPMAP_LINEAR : GL_NEAREST);
        glSamplerParameteri(samplers[index],GL_TEXTURE_MAG_FILTER,index ? GL_LINEAR : GL_NEAREST);
        glSamplerParameteri(samplers[index],GL_TEXTURE_WRAP_S,GL_REPEAT);
        glSamplerParameteri(samplers[index],GL_TEXTURE_WRAP_T,GL_REPEAT);
        glSamplerParameterf(samplers[index],0x84FE,index==2 ? results->effective_ratio : 1.0f);
    }
    glGetSamplerParameterfv(samplers[2],0x84FE,&results->applied_ratio);
    if (glGetError()!=GL_NO_ERROR) goto cleanup;
    uint64_t start=probe_nanoseconds();
    results->exercise_outcome=ANISOTROPIC_FILTER_PROBE_STAGE_FAILED;
    unsigned cached_source_epoch=0,cached_palette_epoch=0;
    results->source_write_epoch=results->palette_write_epoch=1;
    results->decoded_texture_bytes=PROBE_DECODED_BYTE_CAP;
    for (unsigned iteration=0; iteration<3; ++iteration) {
        if (!fresh && iteration==2 && configuration->synthetic_case>=ANISOTROPIC_FILTER_PROBE_PALETTE_WRITE) {
            glBindBuffer(GL_SHADER_STORAGE_BUFFER,buffers[0]);
            if (configuration->synthetic_case==ANISOTROPIC_FILTER_PROBE_PALETTE_WRITE ||
                configuration->synthetic_case==ANISOTROPIC_FILTER_PROBE_PALETTE_SAME_VALUE_WRITE) {
                if (configuration->synthetic_case==ANISOTROPIC_FILTER_PROBE_PALETTE_WRITE)
                    source[256*1024+1]=0x03ff;
                ++results->palette_write_epoch;
                glBufferSubData(GL_SHADER_STORAGE_BUFFER,256*1024*2+2,2,&source[256*1024+1]);
            } else {
                ++results->source_write_epoch; /* A write, not a value-diff test. */
                if (configuration->synthetic_case==ANISOTROPIC_FILTER_PROBE_SOURCE_WRITE)
                    for (unsigned y=0; y<256; ++y) for (unsigned x=0; x<256; ++x) {
                        unsigned shift=(x&3u)*4u;
                        unsigned index=(source[y*1024+x/4]>>shift)&15u;
                        unsigned replacement=index==1 ? 2u : index==2 ? 1u : index==3 ? 4u : 3u;
                        source[y*1024+x/4]=(uint16_t)((source[y*1024+x/4]&~(15u<<shift))|(replacement<<shift));
                    }
                if (configuration->synthetic_case==ANISOTROPIC_FILTER_PROBE_SOURCE_COPY) {
                    memcpy(source+32*1024,source,32*1024*2);
                    glCopyBufferSubData(GL_SHADER_STORAGE_BUFFER,GL_SHADER_STORAGE_BUFFER,
                                        0,32*1024*2,32*1024*2);
                } else {
                    if (configuration->synthetic_case==ANISOTROPIC_FILTER_PROBE_SOURCE_FILL)
                        for (unsigned y=0;y<32;++y) for (unsigned x=0;x<64;++x)
                            source[y*1024+x]=0x1111;
                    if (configuration->synthetic_case==ANISOTROPIC_FILTER_PROBE_RESEED) {
                        ++results->palette_write_epoch;
                        glBufferSubData(GL_SHADER_STORAGE_BUFFER,0,PROBE_VRAM_BYTES,source);
                    } else glBufferSubData(GL_SHADER_STORAGE_BUFFER,0,256*1024*2,source);
                }
            }
        }
        if (cached_source_epoch==results->source_write_epoch && cached_palette_epoch==results->palette_write_epoch) {
            ++results->cache_hits; continue;
        }
        if (results->cache_rebuilds>=PROBE_MAX_REBUILDS) {failure="synthetic-rebuild-budget";goto cleanup;}
        glUseProgram(programs[0]);
        glBindImageTexture(0,texture,0,GL_FALSE,0,GL_WRITE_ONLY,GL_RGBA8);
        glDispatchCompute(32,32,1);
        glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT|GL_SHADER_STORAGE_BARRIER_BIT);
        glUseProgram(programs[1]);
        for (unsigned level=1; level<PROBE_MIP_LEVELS; ++level) {
            unsigned dimension=256u>>level;
            glUniform1ui(glGetUniformLocation(programs[1],"mipLevel"),level);
            glBindImageTexture(0,texture,(GLint)level-1,GL_FALSE,0,GL_READ_ONLY,GL_RGBA8);
            glBindImageTexture(1,texture,(GLint)level,GL_FALSE,0,GL_WRITE_ONLY,GL_RGBA8);
            glDispatchCompute((dimension+7)/8,(dimension+7)/8,1);
            glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT|GL_SHADER_STORAGE_BARRIER_BIT);
        }
        glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT);
        cached_source_epoch=results->source_write_epoch;
        cached_palette_epoch=results->palette_write_epoch;
        ++results->cache_rebuilds;
    }
    glUseProgram(programs[2]);
    glUniform1i(glGetUniformLocation(programs[2],"equalDepth"),configuration->synthetic_case>=3);
    glUniform1i(glGetUniformLocation(programs[2],"diagonal"),(configuration->synthetic_case-1)&1);
    for (unsigned panel=0; panel<3; ++panel) {
        glBindSampler(0,samplers[panel]);
        glUniform1i(glGetUniformLocation(programs[2],"panel"),(GLint)panel);
        glDispatchCompute(16,8,1);
    }
    glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
    results->submission_nanoseconds=probe_nanoseconds()-start;
    glBindBuffer(GL_COPY_READ_BUFFER,buffers[1]);
    const uint32_t *pixels=glMapBufferRange(GL_COPY_READ_BUFFER,0,PROBE_PANEL_BYTES+9*4,GL_MAP_READ_BIT);
    if (!pixels) { failure="compute-readback-failed"; goto cleanup; }
    for (unsigned pixel=0; pixel<PROBE_PANEL_PIXELS; ++pixel) {
        results->mip_difference_count += pixels[pixel]!=pixels[PROBE_PANEL_PIXELS+pixel];
        results->difference_count += pixels[PROBE_PANEL_PIXELS+pixel]!=pixels[2*PROBE_PANEL_PIXELS+pixel];
    }
    memcpy(results->panels,pixels,PROBE_PANEL_BYTES);
    results->gpu_decode_generations=pixels[PROBE_PANEL_BYTES/4];
    memcpy(results->gpu_mip_generations,pixels+PROBE_PANEL_BYTES/4+1,sizeof results->gpu_mip_generations);
    int unmapped=glUnmapBuffer(GL_COPY_READ_BUFFER);
    results->completed_nanoseconds=probe_nanoseconds()-start;
    if (!unmapped || glGetError()!=GL_NO_ERROR) { failure="compute-readback-failed"; goto cleanup; }
    if (results->gpu_decode_generations!=results->cache_rebuilds) {
        failure="gpu-decode-generation-mismatch"; goto cleanup;
    }
    for(unsigned level=0;level<8;++level)if(results->gpu_mip_generations[level]!=results->cache_rebuilds){
        failure="gpu-mip-generation-mismatch";goto cleanup;
    }
    results->comparison_count=PROBE_PANEL_PIXELS;
    glBindBuffer(GL_COPY_READ_BUFFER,buffers[0]);
    const void *canonical=glMapBufferRange(GL_COPY_READ_BUFFER,0,PROBE_VRAM_BYTES,GL_MAP_READ_BIT);
    if (!canonical) {failure="canonical-readback-failed"; goto cleanup;}
    int exact=!memcmp(source,canonical,PROBE_VRAM_BYTES);
    unmapped=glUnmapBuffer(GL_COPY_READ_BUFFER);
    if (!exact || !unmapped || glGetError()!=GL_NO_ERROR) {failure="canonical-byte-mismatch"; goto cleanup;}
    results->canonical_comparison_bytes=PROBE_VRAM_BYTES;
    results->exercise_outcome=ANISOTROPIC_FILTER_PROBE_STAGE_PASSED;
    success=1;
cleanup:
    for (unsigned index=0; index<3; ++index) {
        if (programs[index]) {glDeleteProgram(programs[index]); ++results->resources_deleted;}
        if (samplers[index]) {glDeleteSamplers(1,&samplers[index]); ++results->resources_deleted;}
    }
    for (unsigned index=0; index<2; ++index) if (buffers[index]) {glDeleteBuffers(1,&buffers[index]); ++results->resources_deleted;}
    if (texture) {glDeleteTextures(1,&texture); ++results->resources_deleted;}
    free(source);
    GLenum cleanup_error=glGetError();
    probe_compute_restore(&state);
    if (glGetError()!=GL_NO_ERROR) return probe_failure(results,"compute-state-restore-failed");
    if (!success) return probe_failure(results,failure);
    if (cleanup_error!=GL_NO_ERROR) return probe_failure(results,"compute-cleanup-failed");
    if (!results->difference_count || !results->mip_difference_count || results->effective_ratio<=1.0f) {
        results->status=ANISOTROPIC_FILTER_PROBE_NOT_EXERCISED;
        snprintf(results->resource_failure_reason,sizeof results->resource_failure_reason,"no-af-sensitive-difference");
    } else results->status=ANISOTROPIC_FILTER_PROBE_PASS;
    return results->status;
}
