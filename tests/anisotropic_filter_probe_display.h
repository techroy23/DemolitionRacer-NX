/* Standalone fixture presenter; caller owns context, framebuffer and all GL state.
 * No production include. CPU bitmap pixels are shown 1:1 with nearest sampling. */
#ifndef ANISOTROPIC_FILTER_PROBE_DISPLAY_H
#define ANISOTROPIC_FILTER_PROBE_DISPLAY_H
#include <GLES3/gl3.h>
#include <stdint.h>
#include <string.h>
typedef struct { GLuint program,texture,vertex_array; } AnisotropicProbeDisplay;
static void close_anisotropic_probe_display(AnisotropicProbeDisplay *display)
{
    if(display->program) glDeleteProgram(display->program);
    if(display->texture) glDeleteTextures(1,&display->texture);
    if(display->vertex_array) glDeleteVertexArrays(1,&display->vertex_array);
    memset(display,0,sizeof *display);
}
static int open_anisotropic_probe_display(AnisotropicProbeDisplay *display)
{
    memset(display,0,sizeof *display);
    const char *sources[]={
        "#version 300 es\nprecision highp float;out vec2 uv;void main(){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);uv=vec2(p.x,1.0-p.y);gl_Position=vec4(p*2.0-1.0,0,1);}",
        "#version 300 es\nprecision highp float;in vec2 uv;uniform sampler2D bitmap;out vec4 color;void main(){color=texture(bitmap,uv);}"};
    GLuint shaders[2]={0};int success=0;
    for(unsigned index=0;index<2;++index){
        shaders[index]=glCreateShader(index?GL_FRAGMENT_SHADER:GL_VERTEX_SHADER);
        if(!shaders[index]) goto cleanup;
        glShaderSource(shaders[index],1,&sources[index],NULL);glCompileShader(shaders[index]);
        GLint compiled=0;glGetShaderiv(shaders[index],GL_COMPILE_STATUS,&compiled);
        if(!compiled) goto cleanup;
    }
    display->program=glCreateProgram();
    if(!display->program) goto cleanup;
    glAttachShader(display->program,shaders[0]);glAttachShader(display->program,shaders[1]);glLinkProgram(display->program);
    GLint linked=0;glGetProgramiv(display->program,GL_LINK_STATUS,&linked);if(!linked) goto cleanup;
    glGenTextures(1,&display->texture);glGenVertexArrays(1,&display->vertex_array);
    if(!display->texture || !display->vertex_array) goto cleanup;
    glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,display->texture);glBindSampler(0,0);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    success=glGetError()==GL_NO_ERROR;
cleanup:
    for(unsigned index=0;index<2;++index) if(shaders[index]) glDeleteShader(shaders[index]);
    if(!success) close_anisotropic_probe_display(display);
    return success;
}
static int draw_anisotropic_probe_display(const AnisotropicProbeDisplay *display,
                                          const uint32_t *pixels,int width,int height)
{
    glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,display->texture);glBindSampler(0,0);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER,0);glPixelStorei(GL_UNPACK_ALIGNMENT,4);
    glPixelStorei(GL_UNPACK_ROW_LENGTH,0);glPixelStorei(GL_UNPACK_SKIP_ROWS,0);glPixelStorei(GL_UNPACK_SKIP_PIXELS,0);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,width,height,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
    glDisable(GL_BLEND);glDisable(GL_DEPTH_TEST);glDisable(GL_SCISSOR_TEST);glDisable(GL_CULL_FACE);
    glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);glViewport(0,0,width,height);
    glUseProgram(display->program);glUniform1i(glGetUniformLocation(display->program,"bitmap"),0);
    glBindVertexArray(display->vertex_array);glDrawArrays(GL_TRIANGLES,0,3);
    return glGetError()==GL_NO_ERROR;
}
#endif
