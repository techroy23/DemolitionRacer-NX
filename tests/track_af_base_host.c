/* Qualification only: reuse probe shaders/context, never linked to the game. */
#include <EGL/egl.h>
#include <GLES3/gl31.h>
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "anisotropic_filter_probe_shaders.h"

static GLuint program(const char *text) {
    GLuint shader=glCreateShader(GL_COMPUTE_SHADER),p=glCreateProgram();
    glShaderSource(shader,1,&text,NULL);glCompileShader(shader);
    GLint ok=0;glGetShaderiv(shader,GL_COMPILE_STATUS,&ok);
    if(!ok){char log[1024];glGetShaderInfoLog(shader,sizeof log,NULL,log);fprintf(stderr,"shader: %s\n",log);exit(1);}
    glAttachShader(p,shader);glLinkProgram(p);glGetProgramiv(p,GL_LINK_STATUS,&ok);
    if(!ok){char log[1024];glGetProgramInfoLog(p,sizeof log,NULL,log);fprintf(stderr,"link: %s\n",log);exit(1);}
    glDeleteShader(shader);return p;
}
static const char center_shader[]=
"#version 310 es\nprecision highp float;precision highp int;\n"
"layout(local_size_x=8,local_size_y=8) in;layout(binding=0) uniform highp sampler2D image;\n"
"layout(std430,binding=1) writeonly buffer Output {uint pixels[];};\n"
"void main(){uvec2 p=gl_GlobalInvocationID.xy;vec2 uv=(vec2(p)+vec2(-17.0,271.0)+0.5)/256.0;\n"
"pixels[p.y*256u+p.x]=packUnorm4x8(textureGrad(image,uv,vec2(0),vec2(0)));}\n";

#ifdef TRACK_AF_INTEGRATION
#include "track_af_integration_cases.h"
#endif
int main(int argc,char **argv) {
    assert(argc==3);
    const EGLAttrib attributes[]={0x3203,strtol(argv[1],NULL,0),EGL_NONE};
    EGLDisplay display=eglGetPlatformDisplay(0x3202,EGL_DEFAULT_DISPLAY,attributes);
    if(display==EGL_NO_DISPLAY || !eglInitialize(display,NULL,NULL)){printf("unsupported EGL backend\n");return 2;}
    assert(eglBindAPI(EGL_OPENGL_ES_API));
    const EGLint config_attributes[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_ES3_BIT,
        EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_DEPTH_SIZE,0,EGL_STENCIL_SIZE,0,
        EGL_SAMPLE_BUFFERS,0,EGL_NONE};
    EGLConfig config;EGLint count=0;
    assert(eglChooseConfig(display,config_attributes,&config,1,&count) && count);
    const EGLint context_attributes[]={EGL_CONTEXT_MAJOR_VERSION,3,EGL_CONTEXT_MINOR_VERSION,1,EGL_NONE};
    const EGLint surface_attributes[]={EGL_WIDTH,16,EGL_HEIGHT,16,EGL_NONE};
    EGLContext context=eglCreateContext(display,config,EGL_NO_CONTEXT,context_attributes);
    if(context==EGL_NO_CONTEXT){printf("unsupported GLES 3.1 context egl=0x%x\n",eglGetError());eglTerminate(display);return 2;}
    EGLSurface surface=eglCreatePbufferSurface(display,config,surface_attributes);
    assert(surface!=EGL_NO_SURFACE && eglMakeCurrent(display,surface,surface,context));
    fprintf(stderr,"GL=%s\nrenderer=%s\n",glGetString(GL_VERSION),glGetString(GL_RENDERER));
    GLint n=0;glGetIntegerv(GL_NUM_EXTENSIONS,&n);int advertised=0;
    for(GLint i=0;i<n;++i)if(!strcmp((const char*)glGetStringi(GL_EXTENSIONS,(GLuint)i),"GL_EXT_texture_filter_anisotropic"))advertised=1;
    if(!advertised){printf("unsupported anisotropy extension\n");return 2;}
    GLfloat maximum=1;glGetFloatv(0x84ff,&maximum);
    float requested=strtof(argv[2],NULL),effective=fminf(requested,maximum);
    uint16_t *source=calloc(1024u*512u,2);uint32_t *zeros=calloc(65536u,4);assert(source && zeros);
    /* Same oblique 4bpp image and CLUT as the successful mip-backed probe. */
    for(unsigned y=0;y<256;++y)for(unsigned x=0;x<256;++x){
        unsigned index=((x/4u)&1u)?2u:1u;if((y/32u)&1u)index+=2u;
        source[y*1024u+x/4u]|=(uint16_t)(index<<((x&3u)*4u));
    }
    source[256u*1024u+1]=0x001f;source[256u*1024u+2]=0x7c00;
    source[256u*1024u+3]=0x03e0;source[256u*1024u+4]=0x7fff;
    GLuint buffers[2],texture,samplers[3];glGenBuffers(2,buffers);glGenTextures(1,&texture);glGenSamplers(3,samplers);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER,buffers[0]);glBufferData(GL_SHADER_STORAGE_BUFFER,1048576,source,GL_STATIC_DRAW);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER,0,buffers[0]);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER,buffers[1]);glBufferData(GL_SHADER_STORAGE_BUFFER,262144,zeros,GL_DYNAMIC_READ);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER,1,buffers[1]);
    glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,texture);
    glTexStorage2D(GL_TEXTURE_2D,1,GL_RGBA8,256,256);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_BASE_LEVEL,0);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAX_LEVEL,0);
    GLint base=-1,max=-1,levels=-1;glGetTexParameteriv(GL_TEXTURE_2D,GL_TEXTURE_BASE_LEVEL,&base);
    glGetTexParameteriv(GL_TEXTURE_2D,GL_TEXTURE_MAX_LEVEL,&max);glGetTexParameteriv(GL_TEXTURE_2D,GL_TEXTURE_IMMUTABLE_LEVELS,&levels);
    for(unsigned i=0;i<3;++i){
        glSamplerParameteri(samplers[i],GL_TEXTURE_MIN_FILTER,i?GL_LINEAR:GL_NEAREST);
        glSamplerParameteri(samplers[i],GL_TEXTURE_MAG_FILTER,i?GL_LINEAR:GL_NEAREST);
        glSamplerParameteri(samplers[i],GL_TEXTURE_WRAP_S,GL_REPEAT);glSamplerParameteri(samplers[i],GL_TEXTURE_WRAP_T,GL_REPEAT);
        glSamplerParameterf(samplers[i],0x84fe,i==2?effective:1.0f);
    }
    GLfloat applied=0;glGetSamplerParameterfv(samplers[2],0x84fe,&applied);
    GLuint decode=program(anisotropic_probe_decode_shader),sample=program(anisotropic_probe_sample_shader),centers=program(center_shader);
    glUseProgram(decode);glBindImageTexture(0,texture,0,GL_FALSE,0,GL_WRITE_ONLY,GL_RGBA8);glDispatchCompute(32,32,1);
    glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT|GL_SHADER_STORAGE_BARRIER_BIT|GL_TEXTURE_FETCH_BARRIER_BIT);
    glUseProgram(sample);glUniform1i(glGetUniformLocation(sample,"equalDepth"),0);glUniform1i(glGetUniformLocation(sample,"diagonal"),0);
    for(unsigned panel=0;panel<3;++panel){glBindSampler(0,samplers[panel]);glUniform1i(glGetUniformLocation(sample,"panel"),(GLint)panel);glDispatchCompute(16,8,1);}
    glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);glBindBuffer(GL_COPY_READ_BUFFER,buffers[1]);
    const uint32_t *pixels=glMapBufferRange(GL_COPY_READ_BUFFER,0,3*8192*4,GL_MAP_READ_BIT);assert(pixels);
    unsigned differences=0,nearest_differences=0;
    for(unsigned i=0;i<8192;++i){differences+=pixels[8192+i]!=pixels[16384+i];nearest_differences+=pixels[i]!=pixels[8192+i];}
    assert(glUnmapBuffer(GL_COPY_READ_BUFFER));
    glUseProgram(centers);glBindSampler(0,samplers[0]);glDispatchCompute(32,32,1);glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
    pixels=glMapBufferRange(GL_COPY_READ_BUFFER,0,262144,GL_MAP_READ_BIT);assert(pixels);
    unsigned mismatches=0;
    for(unsigned y=0;y<256;++y)for(unsigned x=0;x<256;++x){
        unsigned u=(x+256-17)&255u,v=(y+271)&255u;
        unsigned index=(source[v*1024+u/4]>>((u&3u)*4u))&15u,color=source[256*1024+index];
        uint32_t expected=0xff000000u;
        for(unsigned c=0;c<3;++c)expected|=(((color>>(c*5))&31u)*255u+15u)/31u<<(c*8);
        mismatches+=pixels[y*256+x]!=expected;
    }
    assert(glUnmapBuffer(GL_COPY_READ_BUFFER));glBindBuffer(GL_COPY_READ_BUFFER,buffers[0]);
    const void *canonical=glMapBufferRange(GL_COPY_READ_BUFFER,0,1048576,GL_MAP_READ_BIT);assert(canonical);
    int exact=!memcmp(canonical,source,1048576);assert(glUnmapBuffer(GL_COPY_READ_BUFFER));assert(glGetError()==GL_NO_ERROR);
    printf("{\"maximum\":%g,\"requested\":%g,\"applied\":%g,\"base_level\":%d,\"max_level\":%d,\"allocated_levels\":%d,"
           "\"af1_vs_request_differences\":%u,\"nearest_vs_af1_differences\":%u,\"comparison_pixels\":8192,"
           "\"center_mismatches\":%u,\"canonical_exact\":%s,\"mip_dispatches\":0}\n",
           maximum,requested,applied,base,max,levels,differences,nearest_differences,mismatches,exact?"true":"false");
#ifdef TRACK_AF_INTEGRATION
    track_af_integration_cases(source);
#endif
    glDeleteProgram(decode);glDeleteProgram(sample);glDeleteProgram(centers);glDeleteSamplers(3,samplers);
    glDeleteTextures(1,&texture);glDeleteBuffers(2,buffers);free(source);free(zeros);
    assert(eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT));
    assert(eglDestroyContext(display,context));assert(eglDestroySurface(display,surface));assert(eglTerminate(display));return 0;
}
