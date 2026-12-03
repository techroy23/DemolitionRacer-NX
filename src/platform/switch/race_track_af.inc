/* Backend-owned AF implementation. No canonical storage or settings ownership. */
static bool track_af_eligible(const Job *job) {
    const uint32_t *w=job->w;
    return w[OP]==TRI && (w[FLAGS]&(TEX|SEMI))==TEX && !w[WIN] &&
        ((w[TP]>>7)&3u)!=3u && w[PERSPECTIVE_ARITY] && w[49] && w[52] && w[55] &&
        !texture_reads_intersect(job,destination_words(job));
}
static bool track_af_matches(const RaceTrackAf *af,const Job *job) {
    return af->cached && af->page==(job->w[TP]&0x19fu) && af->clut==job->w[CL];
}
static bool track_af_overlap(const RaceTrackAf *af,const Job *writer) {
    if(!af->cached)return false;
    Job reader={{0}};reader.w[FLAGS]=TEX;reader.w[TP]=af->page;reader.w[CL]=af->clut;
    return texture_reads_intersect(&reader,destination_words(writer))!=0;
}
static bool track_af_configure(Gpu *gpu,unsigned requested) {
    if(!gpu || gpu->seeded || gpu->af.active || !context_current(gpu))return false;
    RaceTrackAf *af=&gpu->af;af->report.requested=requested;af->report.reason=requested?"unsupported":"OFF";
    if(!requested)return true;
    if(!gpu->perspective || !gpu->generation){af->report.reason="requires-perspective-generation";return false;}
    if(!track_af_capabilities())return false;
    glGetFloatv(0x84ff,&af->report.maximum);
    af->report.clamped=(float)requested;
    if(af->report.clamped>af->report.maximum)af->report.clamped=af->report.maximum;
    if(af->report.clamped<1 || !check_gl("AF maximum")){af->report.clamped=0;return false;}
    af->capture=true;
    SavedGraphicsState saved;
    if(!capture_graphics_state_af(&saved,true,true)){af->capture=false;return false;}
    PreparedProgram *p=prepare_program_variant(true,gpu->generation,true);
    bool ok=p!=NULL;
    if(ok){
        glGenTextures(1,&af->image);glGenSamplers(1,&af->sampler);glGenBuffers(1,&af->state_buffer);
        glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,af->image);
        glTexStorage2D(GL_TEXTURE_2D,1,GL_RGBA8,256,256);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_BASE_LEVEL,0);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAX_LEVEL,0);
        glSamplerParameteri(af->sampler,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glSamplerParameteri(af->sampler,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glSamplerParameteri(af->sampler,GL_TEXTURE_WRAP_S,GL_REPEAT);glSamplerParameteri(af->sampler,GL_TEXTURE_WRAP_T,GL_REPEAT);
        glSamplerParameterf(af->sampler,0x84fe,af->report.clamped);
        glGetSamplerParameterfv(af->sampler,0x84fe,&af->report.clamped);
        uint32_t zeros[TRACK_AF_STATE_WORDS]={0};
        glBindBuffer(GL_SHADER_STORAGE_BUFFER,af->state_buffer);
        glBufferData(GL_SHADER_STORAGE_BUFFER,sizeof zeros,zeros,GL_DYNAMIC_COPY);
        af->use_uniform=glGetUniformLocation(p->program,"afUse");
        af->page_uniform=glGetUniformLocation(p->program,"afPage");
        af->clut_uniform=glGetUniformLocation(p->program,"afClut");
        af->job_uniform=glGetUniformLocation(p->program,"afJobBase");
        af->decode_mode=glGetUniformLocation(p->af_decode,"mode");
        af->decode_page=glGetUniformLocation(p->af_decode,"afPage");
        af->decode_clut=glGetUniformLocation(p->af_decode,"afClut");
        /* Cached uniforms outlive race buffers: reacquire in serial/OFF mode. */
        glUseProgram(p->program);
        glUniform1i(p->batch_configuration,0);glUniform1i(af->use_uniform,0);
        ok=af->image && af->sampler && af->state_buffer && af->use_uniform>=0 && af->page_uniform>=0 &&
            af->clut_uniform>=0 && af->job_uniform>=0 && af->decode_mode>=0 && af->decode_page>=0 && af->decode_clut>=0;
    }
    ok=check_gl("AF configure") && ok;
    if(!ok){glDeleteTextures(1,&af->image);glDeleteSamplers(1,&af->sampler);glDeleteBuffers(1,&af->state_buffer);
        af->image=af->sampler=af->state_buffer=0;af->report.clamped=0;af->report.reason="AF-resource-or-shader-failed";}
    bool restored=restore_graphics_state(&saved);
    if(!ok || !restored){af->capture=false;return false;}
    if(gpu->prepared)--gpu->prepared->borrows;
    else if(gpu->program)glDeleteProgram(gpu->program);
    gpu->prepared=p;++p->borrows;gpu->program=p->program;gpu->batch_configuration=p->batch_configuration;
    af->active=true;af->dirty=true;af->report.reason="base-only; coverage-pending";
    return true;
}
bool race_gpu_mesa_configure_track_af(Gpu *gpu,unsigned requested) {
    if(!gpu || !requested)return track_af_configure(gpu,requested);
    const bool previous=startup_recording;startup_recording=gpu->api_trace.enabled;
    uint64_t start=0;
    if(startup_recording){startup_open=gpu->startup;start=now_ns();}
    const bool ok=track_af_configure(gpu,requested);
    if(startup_recording){
        race_startup_span(&startup_open,"track-af",ok?"setup-inclusive":"setup-failed-inclusive",start,now_ns());
        gpu->startup=startup_open; /* Include AF cache/compile/link, not stale base-open copy. */
    }
    startup_recording=previous;
    return ok;
}
static void track_af_mode(Gpu *gpu,int mode) {
    RaceTrackAf *af=&gpu->af;
    glUseProgram(gpu->prepared->af_decode);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER,0,gpu->buffers[VRAM_BUFFER]);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER,4,af->state_buffer);
    glUniform1i(af->decode_mode,mode);
    glBindImageTexture(0,af->image,0,GL_FALSE,0,GL_WRITE_ONLY,GL_RGBA8);
    ++af->report.extra_dispatches;
    glDispatchCompute(mode==1?2:1,1,1);
    glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT|GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);
}
static void track_af_begin_ot(Gpu *gpu) {
    if(!gpu->af.active)return;
    gpu->af.remaining=1;track_af_mode(gpu,1);bind_raster(gpu);
}
static bool track_af_boundary(Gpu *gpu,const Job *job) {
    RaceTrackAf *af=&gpu->af;
    return af->active && (track_af_overlap(af,job) || (af->remaining && track_af_eligible(job) &&
        (af->dirty || !track_af_matches(af,job))));
}
static void track_af_before(Gpu *gpu,const Job *job) {
    RaceTrackAf *af=&gpu->af;if(!af->active)return;
    af->rebuilt_for_batch=false;
    if(track_af_overlap(af,job))af->dirty=true;
    if(af->remaining && track_af_eligible(job) && (af->dirty || !track_af_matches(af,job))){
        glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT|GL_SHADER_STORAGE_BARRIER_BIT|GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);
        track_af_mode(gpu,2);
        glUniform1i(af->decode_mode,0);
        af->page=job->w[TP]&0x19fu;af->clut=job->w[CL];
        glUniform1ui(af->decode_page,af->page);glUniform1ui(af->decode_clut,af->clut);
        ++af->report.extra_dispatches;
        glDispatchCompute(32,32,1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT|GL_SHADER_IMAGE_ACCESS_BARRIER_BIT|GL_TEXTURE_FETCH_BARRIER_BIT);
        af->cached=true;af->dirty=false;af->remaining=0;
        af->rebuilt_for_batch=true;
    }
    bind_raster(gpu);
}
static void track_af_bind_batch(Gpu *gpu,unsigned first,const Job *jobs,unsigned count) {
    RaceTrackAf *af=&gpu->af;if(!af->active)return;
    glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,af->image);glBindSampler(0,af->sampler);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER,4,af->state_buffer);
    glUniform1i(af->use_uniform,af->cached && !af->dirty);
    glUniform1ui(af->page_uniform,af->page);glUniform1ui(af->clut_uniform,af->clut);
    glUniform1ui(af->job_uniform,first);
    for(unsigned i=0;i<count;++i){
        if(!track_af_eligible(jobs+i))++af->report.unsafe_jobs;
        else if(af->dirty || !track_af_matches(af,jobs+i))++af->report.budget_fallback;
        else { ++af->report.submitted_jobs;
            if(i || !af->rebuilt_for_batch)++af->report.cache_hits;
        }
    }
}
static void track_af_after(Gpu *gpu,const Job *jobs,unsigned count) {
    if(!gpu->af.active)return;
    for(unsigned i=0;i<count;++i)if(track_af_overlap(&gpu->af,jobs+i))gpu->af.dirty=true;
}
bool race_gpu_mesa_track_af_report(Gpu *gpu,RaceTrackAfReport *out) {
    if(!gpu || !out)return false;
    *out=gpu->af.report;
    if(!gpu->af.active)return true;
    /* Allowed after boundary drain: counter-only END snapshot, no further raster. */
    if(!context_current(gpu))return false;
    SavedGraphicsState saved;
    if(!capture_graphics_state_af(&saved,gpu->perspective,true))return false;
    glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
    glBindBuffer(GL_COPY_READ_BUFFER,gpu->af.state_buffer);
    const uint32_t *words=glMapBufferRange(GL_COPY_READ_BUFFER,0,32,GL_MAP_READ_BIT);
    bool ok=words!=NULL;
    if(words){out->applied_pixels=words[1];out->applied_jobs=words[2];out->rebuilds=words[3];
        out->category_rejected_pixels=words[4];out->overflow=words[5];ok=glUnmapBuffer(GL_COPY_READ_BUFFER)!=GL_FALSE;}
    return restore_graphics_state(&saved) && ok;
}
