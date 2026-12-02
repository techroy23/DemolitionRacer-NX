/* Native negative-path test of the exact standalone backend wrapper and saved
 * result sink. Failures come from real invalid shaders/programs/GL calls. */
#include <EGL/egl.h>
#include <GLES3/gl31.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../switch/anisotropic-filter-probe/result_report.h"
#include "anisotropic_filter_probe.h"
static int failure_mode;
static void failing_source(GLuint shader,GLsizei count,const GLchar *const *sources,const GLint *lengths)
{
    const char *invalid="#version 310 es\ninvalid canonical shader";
    static char long_source[20000];
    if(failure_mode==5){
        size_t used=(size_t)snprintf(long_source,sizeof long_source,"#version 310 es\nprecision highp float;void main(){\n");
        for(unsigned index=0;index<200;++index)used+=(size_t)snprintf(long_source+used,sizeof long_source-used,"unknown%u = missing%u;\n",index,index);
        snprintf(long_source+used,sizeof long_source-used,"}\n");
        const char *source=long_source;glShaderSource(shader,1,&source,NULL);
    }else if(failure_mode==1)glShaderSource(shader,1,&invalid,NULL);
    else glShaderSource(shader,count,sources,lengths);
}
static void failing_attach(GLuint program,GLuint shader)
{
    if(failure_mode!=2)glAttachShader(program,shader);
}
static void failing_read(GLint x,GLint y,GLsizei width,GLsizei height,GLenum format,GLenum type,void *pixels)
{
    glReadPixels(x,y,width,height,failure_mode==3?0xffffffffu:format,type,pixels);
}
static void *failing_map(GLenum target,GLintptr offset,GLsizeiptr length,GLbitfield access)
{
    return glMapBufferRange(target,offset,failure_mode==4?0:length,access);
}
#define glShaderSource failing_source
#define glAttachShader failing_attach
#define glReadPixels failing_read
#define glMapBufferRange failing_map
#include "../switch/anisotropic-filter-probe/canonical_backend.c"
#undef glShaderSource
#undef glAttachShader
#undef glReadPixels
#undef glMapBufferRange
#include "anisotropic_filter_probe_compatibility.h"
static void check_file(const char *directory,int mode,int overflow)
{
    anisotropic_probe_report_reset();failure_mode=mode;
    char reason[256]={0};
    int exact=verify_canonical_compatibility(0,0,reason,sizeof reason);
    assert(exact==(mode==0));
    anisotropic_probe_record("canonical exact=%d reason=%s\n",exact,reason);
    if(overflow){char large[20000];memset(large,'X',sizeof large-1);large[sizeof large-1]=0;
        anisotropic_probe_record("%s",large);anisotropic_probe_record("discarded-tail\n");}
    char path[1024];assert(anisotropic_probe_save_report(directory,path,sizeof path));
    FILE *file=fopen(path,"rb");assert(file);assert(!fseek(file,0,SEEK_END));
    long size=ftell(file);assert(size>0 && size<=(long)ANISOTROPIC_PROBE_REPORT_CAPACITY);
    rewind(file);char contents[ANISOTROPIC_PROBE_REPORT_CAPACITY+1];
    assert(fread(contents,1,(size_t)size,file)==(size_t)size);assert(!fclose(file));contents[size]=0;
    if(mode==1){assert(strstr(contents,"compilation failed:"));assert(strstr(contents,"ERROR:"));}
    if(mode==2){char *detail=strstr(contents,"Race GLES link: ");assert(detail && strlen(detail)>20);}
    if(mode==3)assert(strstr(contents,"STORE read pixels: 0x0502"));
    if(mode==4)assert(strstr(contents,"boundary staging map: 0x050"));
    if(mode==5)assert(strstr(contents,"canonical-shader-log-truncated=1"));
    assert(strstr(contents,overflow?"report-truncated=1":"report-truncated=0"));
    if(overflow)assert(strstr(contents,"dropped-records="));
    assert(glGetError()==GL_NO_ERROR);
    printf("saved=%s mode=%d bytes=%ld truncation=%d\n",path,mode,size,overflow);
}
int main(int argc,char **argv)
{
    assert(argc==4);
    const EGLAttrib attributes[]={0x3203,strtol(argv[1],NULL,0),EGL_NONE};
    EGLDisplay display=eglGetPlatformDisplay(0x3202,EGL_DEFAULT_DISPLAY,attributes);
    assert(display!=EGL_NO_DISPLAY && eglInitialize(display,NULL,NULL));assert(eglBindAPI(EGL_OPENGL_ES_API));
    const EGLint configs[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_ES3_BIT,EGL_NONE};
    EGLConfig config;EGLint count;assert(eglChooseConfig(display,configs,&config,1,&count)&&count);
    const EGLint context_attributes[]={EGL_CONTEXT_MAJOR_VERSION,3,EGL_CONTEXT_MINOR_VERSION,1,EGL_NONE};
    EGLContext context=eglCreateContext(display,config,EGL_NO_CONTEXT,context_attributes);
    const EGLint dimensions[]={EGL_WIDTH,16,EGL_HEIGHT,16,EGL_NONE};
    EGLSurface surface=eglCreatePbufferSurface(display,config,dimensions);
    assert(context!=EGL_NO_CONTEXT && surface!=EGL_NO_SURFACE && eglMakeCurrent(display,surface,surface,context));
    if(!strcmp(argv[3],"overflow"))check_file(argv[2],1,1);
    else {for(int mode=1;mode<=5;++mode)check_file(argv[2],mode,0);check_file(argv[2],0,0);}
    assert(eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT));
    assert(eglDestroySurface(display,surface)&&eglDestroyContext(display,context)&&eglTerminate(display));
    return 0;
}
