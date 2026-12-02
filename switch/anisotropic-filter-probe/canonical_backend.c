#include <stdio.h>
#include <GLES3/gl31.h>
#include "result_report.h"
static void standalone_shader_log(GLuint shader,GLsizei capacity,GLsizei *length,GLchar *text)
{
    GLint required=0;glGetShaderiv(shader,GL_INFO_LOG_LENGTH,&required);
    glGetShaderInfoLog(shader,capacity,length,text);
    if(required>capacity)anisotropic_probe_record("canonical-shader-log-truncated=1 required=%d capacity=%d\n",required,capacity);
}
static void standalone_program_log(GLuint program,GLsizei capacity,GLsizei *length,GLchar *text)
{
    GLint required=0;glGetProgramiv(program,GL_INFO_LOG_LENGTH,&required);
    glGetProgramInfoLog(program,capacity,length,text);
    if(required>capacity)anisotropic_probe_record("canonical-program-log-truncated=1 required=%d capacity=%d\n",required,capacity);
}
/* Only this standalone translation unit routes backend diagnostics. The real
 * game source/build and process stderr handle are not changed. */
#define fprintf anisotropic_probe_backend_fprintf
#define glGetShaderInfoLog standalone_shader_log
#define glGetProgramInfoLog standalone_program_log
#include "../../src/platform/switch/race_gpu_mesa.c"
#undef fprintf
#undef glGetShaderInfoLog
#undef glGetProgramInfoLog
