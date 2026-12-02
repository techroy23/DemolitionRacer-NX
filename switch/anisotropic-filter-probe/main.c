/* Asset-free standalone application. Never launches or modifies the game. */
#include <switch.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl31.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "anisotropic_filter_probe.h"
#include "anisotropic_filter_probe_display.h"
#include "anisotropic_filter_probe_compatibility.h"
#include "window_contract.h"
#include "result_report.h"

static uint32_t bitmap[1280*720];
static AnisotropicFilterProbeResults result;
#define record anisotropic_probe_record
/* Compact 5x7 font, columns, uppercase and digits only. UI uses these glyphs;
 * exact mixed-case capability strings are retained in the bounded result log. */
static const unsigned char glyphs[36][5]={
 {126,17,17,17,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},
 {127,73,73,73,65},{127,9,9,9,1},{62,65,73,73,122},{127,8,8,8,127},
 {0,65,127,65,0},{32,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},
 {127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},{127,9,9,9,6},
 {62,65,81,33,94},{127,9,25,41,70},{70,73,73,73,49},{1,1,127,1,1},
 {63,64,64,64,63},{31,32,64,32,31},{63,64,56,64,63},{99,20,8,20,99},
 {7,8,112,8,7},{97,81,73,69,67},
 {62,81,73,69,62},{0,66,127,64,0},{66,97,81,73,70},{33,65,69,75,49},
 {24,20,18,127,16},{39,69,69,69,57},{60,74,73,73,48},{1,113,9,5,3},
 {54,73,73,73,54},{6,73,73,41,30}};
static void text(unsigned x,unsigned y,const char *message)
{
    for(;*message && x+10<1280;message++,x+=12){
        unsigned char character=(unsigned char)*message;
        if(character>='a' && character<='z') character-=32;
        int index=character>='A' && character<='Z' ? character-'A' :
            character>='0' && character<='9' ? character-'0'+26 : -1;
        if(index<0) continue;
        for(unsigned column=0;column<5;++column) for(unsigned row=0;row<7;++row)
            if((glyphs[index][column]>>row)&1u) for(unsigned dy=0;dy<2;++dy) for(unsigned dx=0;dx<2;++dx)
                if(y+row*2+dy<720) bitmap[(y+row*2+dy)*1280+x+column*2+dx]=0xffffffff;
    }
}
static const char *status_name(int status)
{
    switch(status){case -1:return "FAILURE";case 0:return "UNSUPPORTED";case 1:return "PASS";default:return "INEFFECTIVE OR NOT EXERCISED";}
}
static void panels(unsigned row)
{
    unsigned y_origin=282+row*88;
    for(unsigned panel=0;panel<3;++panel) for(unsigned y=0;y<64;++y)
        memcpy(bitmap+(y_origin+y)*1280+24+panel*180,result.panels+panel*8192+y*128,128*4);
}
static int save_report(char *path,size_t capacity)
{
    return anisotropic_probe_save_report("sdmc:/switch/AnisotropicFilterProbe",path,capacity);
}
int main(void)
{
    anisotropic_probe_report_reset();
    padConfigureInput(1,HidNpadStyleSet_NpadStandard);
    PadState pad;padInitializeDefault(&pad);
    EGLDisplay display=EGL_NO_DISPLAY;EGLContext context=EGL_NO_CONTEXT;EGLSurface surface=EGL_NO_SURFACE;
    int initialized=0,current=0,failed=0,canonical_ok=0;
    NWindow *window=nwindowGetDefault();
    unsigned previous_width=window->width,previous_height=window->height;
    int dimensions_changed=0;
    AnisotropicProbeDisplay presenter={0};
    const char *operation="full-memory application mode";
    char log_path[256]={0};
    record("Anisotropic Filter Probe 0.1.0\nplatform=Switch HOS=%u applet-type=%u\n",hosversionGet(),(unsigned)appletGetAppletType());
    if(appletGetAppletType()!=AppletType_Application && appletGetAppletType()!=AppletType_SystemApplication) goto failure;
    operation="exclusive empty native window";
    if(!anisotropic_probe_window_available(window) || eglGetCurrentContext()!=EGL_NO_CONTEXT) goto failure;
    operation="nwindowSetDimensions";
    if(R_FAILED(nwindowSetDimensions(window,1280,720)))goto failure;
    dimensions_changed=1;window->format=UINT32_MAX;window->usage=0;
    operation="eglGetDisplay";display=eglGetDisplay(EGL_DEFAULT_DISPLAY);if(display==EGL_NO_DISPLAY)goto failure;
    operation="eglInitialize";if(!eglInitialize(display,NULL,NULL))goto failure;initialized=1;
    operation="eglBindAPI";if(!eglBindAPI(EGL_OPENGL_ES_API))goto failure;
    const EGLint attributes[]={EGL_SURFACE_TYPE,EGL_WINDOW_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_ES3_BIT_KHR,
        EGL_COLOR_BUFFER_TYPE,EGL_RGB_BUFFER,EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,
        EGL_DEPTH_SIZE,0,EGL_STENCIL_SIZE,0,EGL_SAMPLE_BUFFERS,0,EGL_NONE};
    EGLConfig configuration;EGLint count=0;
    operation="eglChooseConfig";if(!eglChooseConfig(display,attributes,&configuration,1,&count)||count<1)goto failure;
    EGLint color,depth,stencil,samples;
    operation="actual EGL config without samples";
    if(!eglGetConfigAttrib(display,configuration,EGL_BUFFER_SIZE,&color) ||
       !eglGetConfigAttrib(display,configuration,EGL_DEPTH_SIZE,&depth) ||
       !eglGetConfigAttrib(display,configuration,EGL_STENCIL_SIZE,&stencil) ||
       !eglGetConfigAttrib(display,configuration,EGL_SAMPLES,&samples) ||
       color!=32 || depth || stencil || samples)goto failure;
    const EGLint context_attributes[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};
    operation="eglCreateContext ES3 game recipe";context=eglCreateContext(display,configuration,EGL_NO_CONTEXT,context_attributes);if(context==EGL_NO_CONTEXT)goto failure;
    operation="eglCreateWindowSurface";surface=eglCreateWindowSurface(display,configuration,(EGLNativeWindowType)window,NULL);if(surface==EGL_NO_SURFACE)goto failure;
    operation="eglMakeCurrent";if(!eglMakeCurrent(display,surface,surface,context))goto failure;current=1;
    EGLint surface_width=0,surface_height=0;u32 native_width=0,native_height=0;
    operation="drawable dimensions";
    if(!eglQuerySurface(display,surface,EGL_WIDTH,&surface_width) ||
       !eglQuerySurface(display,surface,EGL_HEIGHT,&surface_height) ||
       R_FAILED(nwindowGetDimensions(window,&native_width,&native_height)) ||
       native_width!=1280 || native_height!=720 || !window->slots_configured ||
       (surface_width && surface_width!=1280) || (surface_height && surface_height!=720))goto failure;
    record("EGL color=%d depth=%d stencil=%d samples=%d surface=%dx%d native=%ux%u\n",color,depth,stencil,samples,surface_width,surface_height,native_width,native_height);
    operation="eglSwapInterval";if(!eglSwapInterval(display,1))goto failure;
    const char *vendor=(const char *)glGetString(GL_VENDOR);
    record("GL_VENDOR=%s\n",vendor?vendor:"query-failed");
    AnisotropicFilterProbeConfiguration request={16.0f,ANISOTROPIC_FILTER_PROBE_CAPABILITY};
    run_anisotropic_filter_probe(&request,&result);
    record("GL_VERSION=%s\nGLSL=%s\nGL_RENDERER=%s\nAF_EXT=%d max=%g requested=%g effective=%g\n",
        result.version,result.shading_language_version,result.renderer,result.extension_advertised,result.maximum_ratio,result.requested_ratio,result.effective_ratio);
    for(unsigned pixel=0;pixel<1280*720;++pixel)bitmap[pixel]=0xff181410;
    text(24,20,"ANISOTROPIC FILTER PROBE   SEPARATE ASSET FREE NRO");
    text(24,44,"NEAREST    MIP TRILINEAR AF1    HARDWARE AF   NO GAME INTEGRATION");
    text(24,66,"PLUS EXIT   SCREENSHOT CAPTURE   EXACT CAPABILITIES IN RESULT LOG");
    for(int synthetic_case=1;synthetic_case<=17;++synthetic_case){
        if(!appletMainLoop()){operation="applet exit during fixture";goto failure;}
        request.synthetic_case=(AnisotropicFilterProbeCase)synthetic_case;
        int status=run_anisotropic_filter_probe(&request,&result);
        /* Independent post-write fresh GPU decode oracle, each panel, on the
         * target too. Its extra fixture cost is recorded rather than hidden. */
        const unsigned writers[]={5,6,7,13,14,15,16};
        if(result.comparison_count)for(unsigned index=0;index<7;++index)if((unsigned)synthetic_case==writers[index]){
            static AnisotropicFilterProbeResults fresh;
            AnisotropicFilterProbeConfiguration oracle={request.requested_ratio,(AnisotropicFilterProbeCase)(18+index)};
            int fresh_status=run_anisotropic_filter_probe(&oracle,&fresh);
            int panels_exact=fresh.comparison_count==result.comparison_count;
            for(unsigned panel=0;panel<3;++panel)if(memcmp(result.panels+panel*8192,fresh.panels+panel*8192,8192*4))panels_exact=0;
            record("writer-case=%d fresh-status=%d all-panels-exact=%d fresh-fixture-ns=%llu\n",synthetic_case,fresh_status,panels_exact,(unsigned long long)fresh.fixture_nanoseconds);
            if(fresh_status==ANISOTROPIC_FILTER_PROBE_FAILURE || !panels_exact){
                status=ANISOTROPIC_FILTER_PROBE_FAILURE;
                record("writer-oracle-failure=%s\n",fresh.resource_failure_reason);
            }
        }
        if(status==ANISOTROPIC_FILTER_PROBE_FAILURE)failed=1;
        record("case=%d status=%s stages=%d/%d/%d reason=%s requested=%g effective=%g applied=%g mip-delta=%u af-delta=%u rebuilds=%u gpu-generations=%u epochs=%u/%u resources=%u/%u submit-ns=%llu completed-ns=%llu fixture-ns=%llu\n",
            synthetic_case,status_name(status),result.compile_outcome,result.link_outcome,result.exercise_outcome,result.resource_failure_reason,
            result.requested_ratio,result.effective_ratio,result.applied_ratio,result.mip_difference_count,result.difference_count,result.cache_rebuilds,result.gpu_decode_generations,
            result.source_write_epoch,result.palette_write_epoch,result.resources_created,result.resources_deleted,
            (unsigned long long)result.submission_nanoseconds,(unsigned long long)result.completed_nanoseconds,(unsigned long long)result.fixture_nanoseconds);
        record("case=%d mip-level-generations=%u,%u,%u,%u,%u,%u,%u,%u\n",synthetic_case,
            result.gpu_mip_generations[0],result.gpu_mip_generations[1],result.gpu_mip_generations[2],result.gpu_mip_generations[3],
            result.gpu_mip_generations[4],result.gpu_mip_generations[5],result.gpu_mip_generations[6],result.gpu_mip_generations[7]);
        if(result.shader_diagnostic[0])record("shader=%s\n",result.shader_diagnostic);
        char line[96];snprintf(line,sizeof line,"CASE %d %s MIP %u AF %u",synthetic_case,status_name(status),result.mip_difference_count,result.difference_count);
        text(synthetic_case<=9?24:660,92+((synthetic_case-1)%9)*18,line);
        if(synthetic_case<=4 && result.comparison_count)panels((unsigned)synthetic_case-1);
    }
    if(result.major_version>3 || (result.major_version==3 && result.minor_version>=1)){
        canonical_ok=1;
        for(unsigned diagonal=0;diagonal<2;++diagonal){
            char reason[256]={0};int exact=verify_canonical_compatibility(diagonal,0,reason,sizeof reason);
            record("canonical-diagonal=%u exact=%d full-vram-checkpoints=3 bytes-per-checkpoint=1048576 STORE-comparison-bytes=3072 handoff=1048576 reason=%s\n",diagonal,exact,reason);
            if(!exact){canonical_ok=0;failed=1;}
        }
    }else record("canonical=unsupported-context requires ES3.1 no parity claim\n");
    text(24,642,canonical_ok?"CANONICAL VRAM STORE HANDOFF EXACT":"CANONICAL UNVERIFIED OR FAILED SEE LOG");
    text(24,664,"ROWS 1 2 PROJECTIVE DIAGONALS   ROWS 3 4 EQUAL DEPTH DIAGONALS");
    text(24,686,"PANELS 128 BY 64 AT 1 TO 1   NO FPS OR TARGET INTEGRATION CLAIM");
    record("hardware-integration=not-implemented\n");
    if(!save_report(log_path,sizeof log_path)){text(660,642,"LOG WRITE FAILED CHECK INSTALL FOLDER");failed=1;}
    operation="display shader setup";if(!open_anisotropic_probe_display(&presenter))goto failure;
    const AppletOperationMode initial_mode=appletGetOperationMode();
    while(appletMainLoop()){
        padUpdate(&pad);if(padGetButtonsDown(&pad)&HidNpadButton_Plus)break;
        if(appletGetOperationMode()!=initial_mode)break; /* one producer, no hot-rebuild guess */
        operation="draw or swap";
        if(!draw_anisotropic_probe_display(&presenter,bitmap,1280,720)||!eglSwapBuffers(display,surface))goto failure;
    }
    goto cleanup;
failure:
    failed=1;record("failure-operation=%s EGL-error=0x%x\n",operation,eglGetError());
    save_report(log_path,sizeof log_path);
cleanup:
    if(current){close_anisotropic_probe_display(&presenter);eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);}
    if(surface!=EGL_NO_SURFACE)eglDestroySurface(display,surface);
    if(context!=EGL_NO_CONTEXT)eglDestroyContext(display,context);
    if(initialized)eglTerminate(display);
    if(dimensions_changed && eglGetCurrentContext()==EGL_NO_CONTEXT){nwindowReleaseBuffers(window);window->format=UINT32_MAX;window->usage=0;nwindowSetDimensions(window,previous_width,previous_height);}
    if(failed && eglGetCurrentContext()==EGL_NO_CONTEXT && anisotropic_probe_window_available(window)){
        /* Console is a later producer, only on a verified empty window after
         * teardown; never take over a foreign or incompletely released producer. */
        consoleInit(NULL);printf("AF probe failure or unsupported startup.\n%s\nLog: %s\nPress PLUS to exit.\n",operation,log_path);
        while(appletMainLoop()){padUpdate(&pad);if(padGetButtonsDown(&pad)&HidNpadButton_Plus)break;consoleUpdate(NULL);}consoleExit(NULL);
    }
    return failed?1:0;
}
