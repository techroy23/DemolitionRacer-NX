/* Included only by the focused AF host fixture; synthetic packet/depth inputs. */
#include "race_gpu_mesa.h"
static uint32_t af_packet[]={0x09ffffff,0x2d808080,320,0x40000000,448,0x000000ff,
                            320|(16u<<16),0x0000ff00,448|(16u<<16),0x0000ffff};
static const uint32_t af_depths[]={512,512,2048,2048};
static const uint32_t *af_test_depths(uint32_t address,const uint32_t *packet,size_t words){
    (void)packet;return address==0x20000 && words==9?af_depths:NULL;
}
static ReplayNativeOt af_ot;
static void af_make_ot(void){
    ReplayOtRange range={0x20000,af_packet,sizeof af_packet/4};
    assert(replay_prepare_native_ot_with_depths(&af_ot,reset_state,&range,1,0x20000,1,NULL,af_test_depths)==REPLAY_OT_OK);
}
static void af_scan(Gpu *gpu,uint8_t *out){
    GLuint texture=race_gpu_mesa_scanout(gpu,320,0,128,16,0,0,128,16,0,0),fbo;
    assert(texture);glGenFramebuffers(1,&fbo);glBindFramebuffer(GL_READ_FRAMEBUFFER,fbo);
    glFramebufferTexture2D(GL_READ_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,texture,0);
    assert(glCheckFramebufferStatus(GL_READ_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE);
    glBindBuffer(GL_PIXEL_PACK_BUFFER,0);glPixelStorei(GL_PACK_ALIGNMENT,1);
    glReadPixels(0,0,128,16,GL_RGBA,GL_UNSIGNED_BYTE,out);assert(glGetError()==GL_NO_ERROR);
    glBindFramebuffer(GL_READ_FRAMEBUFFER,0);glDeleteFramebuffers(1,&fbo);
}
typedef struct {GLint active,texture,storage,sampler,image[6],ssbo;GLint64 offset,size;} AfCallerState;
static AfCallerState af_caller_state(void){
    AfCallerState s;glGetIntegerv(GL_ACTIVE_TEXTURE,&s.active);glGetIntegerv(GL_TEXTURE_BINDING_2D,&s.texture);
    glGetIntegerv(GL_SHADER_STORAGE_BUFFER_BINDING,&s.storage);glGetIntegeri_v(GL_SHADER_STORAGE_BUFFER_BINDING,4,&s.ssbo);
    glGetInteger64i_v(GL_SHADER_STORAGE_BUFFER_START,4,&s.offset);glGetInteger64i_v(GL_SHADER_STORAGE_BUFFER_SIZE,4,&s.size);
    glActiveTexture(GL_TEXTURE0);glGetIntegerv(GL_SAMPLER_BINDING,&s.sampler);glActiveTexture((GLenum)s.active);
    const GLenum fields[]={GL_IMAGE_BINDING_NAME,GL_IMAGE_BINDING_LEVEL,GL_IMAGE_BINDING_LAYERED,
        GL_IMAGE_BINDING_LAYER,GL_IMAGE_BINDING_ACCESS,GL_IMAGE_BINDING_FORMAT};
    for(unsigned i=0;i<6;++i)glGetIntegeri_v(fields[i],0,&s.image[i]);return s;
}
static void af_same_state(const AfCallerState *a){AfCallerState b=af_caller_state();
    assert(a->active==b.active && a->texture==b.texture && a->storage==b.storage && a->sampler==b.sampler && a->ssbo==b.ssbo);
    assert(a->offset==b.offset && a->size==b.size && !memcmp(a->image,b.image,sizeof a->image));}
extern void af_test_poison_cache(void);
int af_test_fail_textures,af_test_hide_extension;
static void af_write(Gpu *gpu,unsigned op,unsigned x,unsigned y,uint16_t value){
    Job j={{0}};j.w[OP]=op;j.w[LX]=j.w[X0]=x;j.w[LY]=j.w[Y0]=y;
    j.w[HX]=x+1;j.w[HY]=y+1;j.w[WIDTH]=1;
    uint32_t word=value;
    if(op==FILL)j.w[COLOR]=value;
    if(op==COPY){j.w[SRC]=x;j.w[COLOR]=y;}
    assert(race_gpu_mesa_submit(gpu,&j,1,op==UPLOAD?&word:NULL,op==UPLOAD?1:0,NULL));
}
static void track_af_integration_cases(const uint16_t *source){
    GLuint caller_textures[2],caller_sampler,caller_buffer;GLint alignment=0;
    glGenTextures(2,caller_textures);glGenSamplers(1,&caller_sampler);glGenBuffers(1,&caller_buffer);
    glActiveTexture(GL_TEXTURE3);glBindTexture(GL_TEXTURE_2D,caller_textures[0]);glTexStorage2D(GL_TEXTURE_2D,2,GL_RGBA8,8,8);
    glBindImageTexture(0,caller_textures[0],1,GL_FALSE,0,GL_READ_ONLY,GL_RGBA8);
    glBindTexture(GL_TEXTURE_2D,caller_textures[1]);glTexStorage2D(GL_TEXTURE_2D,1,GL_RGBA8,4,4);glBindSampler(0,caller_sampler);
    glGetIntegerv(GL_SHADER_STORAGE_BUFFER_OFFSET_ALIGNMENT,&alignment);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER,caller_buffer);glBufferData(GL_SHADER_STORAGE_BUFFER,alignment+512,NULL,GL_DYNAMIC_COPY);
    glBindBufferRange(GL_SHADER_STORAGE_BUFFER,4,caller_buffer,alignment,512);
    AfCallerState caller=af_caller_state();
    af_make_ot();
    Gpu *failure=race_gpu_mesa_open_generation(true,42);assert(failure);
    af_test_hide_extension=1;assert(!race_gpu_mesa_configure_track_af(failure,16));af_test_hide_extension=0;
    assert(race_gpu_mesa_seed(failure,source) && race_gpu_mesa_submit_ot(failure,&af_ot));
    RaceTrackAfReport declined={0};assert(race_gpu_mesa_track_af_report(failure,&declined));
    assert(!declined.clamped && !declined.applied_jobs);race_gpu_mesa_close(failure);
    failure=race_gpu_mesa_open_generation(true,42);assert(failure);
    af_test_fail_textures=1;assert(!race_gpu_mesa_configure_track_af(failure,16));af_test_fail_textures=0;
    assert(glGetError()==GL_NO_ERROR);
    assert(race_gpu_mesa_seed(failure,source) && race_gpu_mesa_submit_ot(failure,&af_ot));race_gpu_mesa_close(failure);
    Gpu *off=race_gpu_mesa_open_current_with_perspective(true);
    Gpu *on=race_gpu_mesa_open_generation(true,42);
    assert(off && on && race_gpu_mesa_configure_track_af(on,32));af_same_state(&caller);
    assert(race_gpu_mesa_seed(off,source) && race_gpu_mesa_seed(on,source));
    assert(race_gpu_mesa_submit_ot(off,&af_ot) && race_gpu_mesa_submit_ot(on,&af_ot));af_same_state(&caller);
    uint8_t baseline[8192],filtered[8192];af_scan(off,baseline);af_scan(on,filtered);
    assert(memcmp(baseline,filtered,sizeof baseline));
    RaceTrackAfReport stats={0};assert(race_gpu_mesa_track_af_report(on,&stats));
    assert(stats.applied_jobs && stats.applied_pixels && stats.rebuilds==1);
    assert(stats.cache_hits==1 && stats.extra_dispatches==3);
    assert(stats.requested==32 && stats.clamped==16 && stats.maximum==16);af_same_state(&caller);
    EGLDisplay saved_display=eglGetCurrentDisplay();EGLContext saved_context=eglGetCurrentContext();
    EGLSurface saved_surface=eglGetCurrentSurface(EGL_DRAW);
    assert(eglMakeCurrent(saved_display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT));
    assert(!race_gpu_mesa_track_af_report(on,&stats) && !race_gpu_mesa_release_generation(42));
    assert(eglMakeCurrent(saved_display,saved_surface,saved_surface,saved_context));
    assert(race_gpu_mesa_track_af_report(on,&stats));
    uint8_t a[512],b[512];assert(race_gpu_mesa_gather(off,320,0,16,16,a));
    assert(race_gpu_mesa_gather(on,320,0,16,16,b));assert(!memcmp(a,b,512));
    unsigned expected_rebuilds=1;
    const unsigned writers[]={UPLOAD,UPLOAD,FILL,COPY};
    for(unsigned i=0;i<4;++i){
        unsigned x=i?0:1,y=i?0:256;uint16_t value=i?source[0]:source[256*1024+1];
        af_write(off,writers[i],x,y,value);af_write(on,writers[i],x,y,value);
        assert(race_gpu_mesa_submit_ot(off,&af_ot) && race_gpu_mesa_submit_ot(on,&af_ot));
        assert(race_gpu_mesa_track_af_report(on,&stats));assert(stats.rebuilds==++expected_rebuilds);
    }
    af_write(off,UPLOAD,1,256,0x03ff);af_write(on,UPLOAD,1,256,0x03ff);
    assert(race_gpu_mesa_submit_ot(off,&af_ot) && race_gpu_mesa_submit_ot(on,&af_ot));
    uint8_t fresh_pixels[8192];af_scan(on,fresh_pixels);assert(memcmp(fresh_pixels,filtered,sizeof filtered));
    uint16_t *changed=malloc(1048576);assert(changed);memcpy(changed,source,1048576);changed[256*1024+1]=0x03ff;
    Gpu *oracle=race_gpu_mesa_open_generation(true,42);assert(oracle && race_gpu_mesa_configure_track_af(oracle,16));
    assert(race_gpu_mesa_seed(oracle,changed) && race_gpu_mesa_submit_ot(oracle,&af_ot));
    uint8_t oracle_pixels[8192];af_scan(oracle,oracle_pixels);assert(!memcmp(oracle_pixels,fresh_pixels,sizeof fresh_pixels));
    race_gpu_mesa_close(oracle);free(changed);
    assert(race_gpu_mesa_track_af_report(on,&stats));assert(stats.rebuilds==++expected_rebuilds);
    uint32_t applied=stats.applied_pixels;
    const uint16_t invalid[]={0,0x801f};
    for(unsigned i=0;i<2;++i){
        af_write(off,UPLOAD,1,256,invalid[i]);af_write(on,UPLOAD,1,256,invalid[i]);
        assert(race_gpu_mesa_submit_ot(off,&af_ot) && race_gpu_mesa_submit_ot(on,&af_ot));
        assert(race_gpu_mesa_track_af_report(on,&stats));assert(stats.applied_pixels==applied);
        assert(stats.category_rejected_pixels && stats.rebuilds==++expected_rebuilds);
    }
    af_write(off,UPLOAD,1,256,source[256*1024+1]);af_write(on,UPLOAD,1,256,source[256*1024+1]);
    af_ot.plan.jobs[1].w[CL]=0x4040;
    assert(race_gpu_mesa_submit_ot(off,&af_ot) && race_gpu_mesa_submit_ot(on,&af_ot));
    assert(race_gpu_mesa_track_af_report(on,&stats));assert(stats.budget_fallback && stats.rebuilds==++expected_rebuilds);
    af_make_ot();
    assert(race_gpu_mesa_submit_ot(off,&af_ot) && race_gpu_mesa_submit_ot(on,&af_ot));
    for(unsigned mode=0;mode<3;++mode){
        af_make_ot();
        for(unsigned i=0;i<af_ot.plan.count;++i){
            if(mode==0)af_ot.plan.jobs[i].w[WIN]=1;
            else if(mode==1)af_ot.plan.jobs[i].w[FLAGS]|=SEMI;
            else af_ot.plan.jobs[i].w[PERSPECTIVE_ARITY]=0;
        }
        assert(race_gpu_mesa_track_af_report(on,&stats));applied=stats.applied_pixels;
        assert(race_gpu_mesa_submit_ot(off,&af_ot) && race_gpu_mesa_submit_ot(on,&af_ot));
        assert(race_gpu_mesa_track_af_report(on,&stats));assert(stats.applied_pixels==applied);
    }
    /* Same-valued native writes between tagged triangles must dirty the cache
     * even though a second rebuild is forbidden in this accepted OT. */
    const unsigned native_writers[]={FILL,COPY,UPLOAD,REPLAY_RECT};
    for(unsigned mode=0;mode<4;++mode){
        af_make_ot();
        af_write(off,UPLOAD,1,256,source[256*1024+1]);af_write(on,UPLOAD,1,256,source[256*1024+1]);
        Job second=af_ot.plan.jobs[1],writer={{0}};
        const bool palette=mode==0 || mode==2;unsigned x=palette?1:0,y=palette?256:0;
        uint16_t value=palette?source[256*1024+1]:source[0];
        writer.w[OP]=native_writers[mode];writer.w[LX]=writer.w[X0]=x;writer.w[LY]=writer.w[Y0]=y;
        writer.w[HX]=x+1;writer.w[HY]=y+1;writer.w[WIDTH]=1;
        if(mode==0)writer.w[COLOR]=value;
        if(mode==1){writer.w[SRC]=x;writer.w[COLOR]=y;}
        if(mode==3)for(unsigned c=0;c<3;++c)writer.w[COLOR]|=((value>>(c*5))&31u)<<(c*8+3);
        af_ot.plan.jobs[1]=writer;af_ot.plan.jobs[2]=second;af_ot.plan.count=3;
        af_ot.words[0]=value;af_ot.word_count=1;
        RaceTrackAfReport before;assert(race_gpu_mesa_track_af_report(on,&before));
        assert(race_gpu_mesa_submit_ot(off,&af_ot) && race_gpu_mesa_submit_ot(on,&af_ot));
        assert(race_gpu_mesa_track_af_report(on,&stats));
        assert(stats.rebuilds==before.rebuilds+1 && stats.applied_jobs==before.applied_jobs+1);
        assert(stats.budget_fallback>before.budget_fallback);
    }
    assert(!race_gpu_mesa_seed(on,source) && !race_gpu_mesa_configure_track_af(on,32));
    const void *canonical=race_gpu_mesa_stage_boundary(off);assert(canonical);
    const void *enhanced=race_gpu_mesa_stage_boundary(on);assert(enhanced);
    assert(!memcmp(canonical,enhanced,1048576));
    assert(!race_gpu_mesa_release_generation(42));
    race_gpu_mesa_close(off);race_gpu_mesa_close(on);
    af_test_poison_cache();
    af_make_ot();Gpu *second=race_gpu_mesa_open_generation(true,42);
    assert(second && race_gpu_mesa_configure_track_af(second,16));
    RaceTrackAfReport second_stats={0};assert(race_gpu_mesa_track_af_report(second,&second_stats));
    assert(!second_stats.applied_jobs && !second_stats.rebuilds);
    assert(race_gpu_mesa_seed(second,source));
    af_write(second,UPLOAD,1,256,0x03ff);
    uint8_t cached_probe[4]={0};assert(race_gpu_mesa_gather(second,1,256,1,1,cached_probe));
    assert((cached_probe[0]|((unsigned)cached_probe[1]<<8))==0x03ff);
    assert(race_gpu_mesa_submit_ot(second,&af_ot));
    assert(race_gpu_mesa_track_af_report(second,&second_stats));
    assert(second_stats.rebuilds==1 && second_stats.applied_jobs==2);af_same_state(&caller);
    assert(!race_gpu_mesa_release_generation(42));race_gpu_mesa_close(second);assert(race_gpu_mesa_release_generation(42));
    glDeleteTextures(2,caller_textures);glDeleteSamplers(1,&caller_sampler);glDeleteBuffers(1,&caller_buffer);
    printf("integration-canonical-store-handoff=PASS applied-jobs=%u applied-pixels=%u rebuilds=%u\n",
           stats.applied_jobs,stats.applied_pixels,stats.rebuilds);
}
