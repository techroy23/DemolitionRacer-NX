/* Native CPU benchmark: actual producers and real sidecar, synthetic geometry.
 * QPC is independent of the fixture's deterministic xport timer. */
#include <windows.h>
static double perf_seconds(void) {
    LARGE_INTEGER tick, frequency;
    QueryPerformanceCounter(&tick); QueryPerformanceFrequency(&frequency);
    return (double)tick.QuadPart/(double)frequency.QuadPart;
}
static void verify_perf_windows(void) {
    uint32 *ot=psx_addr(0x1000,20);
    const uint32 words[]={0x04ffffffu,0xa0000000u,8u<<16,0x10001u,0x1234u};
    memcpy(ot,words,sizeof words);
    gpu_set_display(0,8,320,240);
    permitted=perspective_requested=true; switch_live_race_gpu_scope(true);
    DrawOTag(ot);
    assert(live_race_gpu && race_cpu_profile.calls[RACE_CPU_PREFLIGHT]==1);
    assert(race_cpu_profile.calls[RACE_CPU_OT_SUBMIT]==1);
    switch_race_perf_report();
    assert(race_gpu_previous.jobs==1 && !race_cpu_profile.calls[RACE_CPU_PREFLIGHT]);
    DrawOTag(ot);
    PSX_RECT rect={0,8,16,16};
    assert(StoreImage(&rect,psx_addr(0x800c7488,512))==0);
    assert(gpu_present());
    assert(race_cpu_profile.calls[RACE_CPU_PREFLIGHT]==1);
    assert(race_cpu_profile.calls[RACE_CPU_SCANOUT]==1 && race_cpu_profile.calls[RACE_CPU_PRESENT]==1);
    perf_log[0]=0;
    switch_race_perf_report();
    assert(strstr(perf_log,"scope-id=1 owner=gpu stock-latched=0 reason=none"));
    assert(strstr(perf_log,"upload=1"));
    assert(strstr(perf_log,"reads=1 bytes=512 footprint=0,8..16,24"));
    assert(strstr(perf_log,"cpu-read-max-us="));
    assert(strstr(perf_log,"Race scanout API CPU"));
    assert(race_gpu_previous.jobs==2 && race_gpu_previous.store_reads==1);
    assert(race_gpu_previous.capture_ns && race_gpu_previous.restore_ns && race_gpu_previous.upload_ns && race_gpu_previous.compute_ns);
    switch_live_race_gpu_shutdown();
    assert(!race_gpu_previous.jobs && !race_gpu_previous.store_reads);
    puts("Actual hook CPU/backend windows: capture, upload/dispatch, STORE, scanout, presenter, reset passed");
}
#ifdef TEST_REAL_SCENE_PRODUCER
static void benchmark_gpu_queue(void) {
    memset(DRAM,0,sizeof DRAM);
    static uint16 texels[256*256];
    for(unsigned i=0;i<256*256;++i) texels[i]=(uint16)(0x4000u|(i&31u));
    gpu_set_display(0,8,320,240);
    DRAWENV env={0}; env.clip=(PSX_RECT){0,8,320,240}; env.ofs[1]=8;
    PutDrawEnv(&env);
    for(unsigned y=0;y<256;++y) memcpy(VRAM+(y+256)*1024+640,texels+y*256,512);
    extended_test=car_test=false;
    permitted=perspective_requested=true;
    emit_test_quad(false,false,0); /* Actual producer packet, then synthetic repetition. */
    uint32 packet[10]; memcpy(packet,psx_addr(0x1000,40),40);
    const uint32 depths[4]={128,128,256,256};
    for(unsigned count=32;count<=512;count*=4) for(unsigned read=0;read<2;++read) {
        for(unsigned i=0;i<count;++i) {
            uint32 *p=psx_addr(0x1000+i*40u,40);
            memcpy(p,packet,40); p[0]=0x09000000u|(i+1<count?0x1000u+(i+1u)*40u:REPLAY_OT_END);
        }
        const unsigned rounds=20;
        double start=perf_seconds();
        for(unsigned repeat=0;repeat<rounds;++repeat) {
            switch_race_perspective_begin_arena(0x1000,count*40u);
            switch_race_perspective_track_scope(true);
            for(unsigned i=0;i<count;++i) {
                uint32 a=0x1000u+i*40u;
                switch_race_perspective_record_source(a,psx_addr(a,40),depths,RACE_PERSPECTIVE_DIRECT,false);
            }
            switch_race_perspective_seal(0x1000);
            DrawOTag(psx_addr(0x1000,40));
            assert(race_gpu_mesa_scanout(live_race_gpu,0,8,320,240,0,0,320,240,0,0));
            if(read) {
                PSX_RECT rect={32,24,16,16};
                assert(StoreImage(&rect,psx_addr(0x800c7488,512))==0);
            }
        }
        double us=(perf_seconds()-start)*1e6;
        RaceGpuMesaCounters c=race_gpu_mesa_counters(live_race_gpu);
        printf("CPU synthetic repeated real FT4 queue quads=%u rounds=%u read-each=%u elapsed-us=%.1f jobs=%llu dispatches=%llu schedule-us=%llu upload-us=%llu dispatch-us=%llu store-wait-us=%llu (no completion wait except requested STORE)\n",
            count,rounds,read,us,(unsigned long long)c.jobs,(unsigned long long)c.dispatches,
            (unsigned long long)(c.schedule_ns/1000),(unsigned long long)(c.upload_ns/1000),
            (unsigned long long)(c.compute_ns/1000),(unsigned long long)(c.store_wait_ns/1000));
        /* Outside the timed region: byte-for-byte comparison artifacts for the
         * original and cached shaders, including projective presentation. */
        static uint8 rgba[320*240*4];
        GLuint texture=race_gpu_mesa_scanout(live_race_gpu,0,8,320,240,0,0,320,240,0,0),fbo;
        assert(texture);
        glGenFramebuffers(1,&fbo);glBindFramebuffer(GL_READ_FRAMEBUFFER,fbo);
        glFramebufferTexture2D(GL_READ_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,texture,0);
        assert(glCheckFramebufferStatus(GL_READ_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE);
        glReadPixels(0,0,320,240,GL_RGBA,GL_UNSIGNED_BYTE,rgba);
        assert(glGetError()==GL_NO_ERROR);
        glBindFramebuffer(GL_READ_FRAMEBUFFER,0);glDeleteFramebuffers(1,&fbo);
        const uint32_t *boundary=race_gpu_mesa_stage_boundary(live_race_gpu);
        assert(boundary);
        const char *dump=getenv("DRACER_BENCH_DUMP");
        if(dump) {
            char path[1024];
            snprintf(path,sizeof path,"%s-%u-%u.bin",dump,count,read);
            FILE *out=fopen(path,"wb");assert(out);
            assert(fwrite(boundary,1,VRAM_BYTES,out)==VRAM_BYTES);
            assert(fwrite(rgba,1,sizeof rgba,out)==sizeof rgba);
            assert(!fclose(out));
        }
        switch_live_race_gpu_shutdown();
    }
}
static void benchmark_sidecar(void) {
    static const uint32 depths[3]={128,256,512};
    static const uint32 packet[8]={0x07ffffffu,0x25000000u,32u|(16u<<16),0,
        40u|(72u<<16),0x011a4000u,96u|(24u<<16),0x0040u};
    static ReplayNativeOt ot;
    const ReplayOtRange range={.base=0,.words=(uint32 *)DRAM,.word_count=sizeof(DRAM)/4};
    const ReplayDrawState initial={0,0,320,240,0,0,0,0,0,0};
    permitted=perspective_requested=true; switch_live_race_gpu_scope(true);
    for(unsigned count=32;count<=2048;count*=8) {
        for(unsigned i=0;i<count;++i) {
            uint32 *p=psx_addr(0x1000u+i*32u,32);
            memcpy(p,packet,32); p[0]=0x07000000u|(i+1<count?0x1000u+(i+1u)*32u:REPLAY_OT_END);
        }
        double reset=0,record=0,preflight[2]={0,0};
        const unsigned rounds=500;
        for(unsigned repeat=0;repeat<rounds;++repeat) {
            double start=perf_seconds();
            switch_race_perspective_begin_arena(0x1000u,count*32u);
            reset+=perf_seconds()-start;
            switch_race_perspective_track_scope(true);
            start=perf_seconds();
            for(unsigned i=0;i<count;++i) {
                uint32 a=0x1000u+i*32u;
                switch_race_perspective_record_source(a,psx_addr(a,32),depths,RACE_PERSPECTIVE_DIRECT,false);
            }
            record+=perf_seconds()-start;
            switch_race_perspective_seal(0x1000u);
            for(unsigned tagged=0;tagged<2;++tagged) {
                ReplayOtError error;
                start=perf_seconds();
                assert(replay_prepare_native_ot_with_depths(&ot,initial,&range,1,0x1000u,REPLAY_OT_MAX_TAGS,&error,
                    tagged?live_race_verified_packet_depths:NULL)==REPLAY_OT_OK);
                preflight[tagged]+=perf_seconds()-start;
                assert(ot.plan.count==count);
            }
        }
        printf("CPU synthetic actual sidecar/preflight packets=%u rounds=%u reset-avg-us=%.3f record-avg-us=%.3f affine-preflight-avg-us=%.3f tagged-preflight-avg-us=%.3f\n",
            count,rounds,reset*1e6/rounds,record*1e6/rounds,preflight[0]*1e6/rounds,preflight[1]*1e6/rounds);
    }
}
static void benchmark_producer(void) {
    const unsigned rounds=10000;
    permitted=true;
    switch_live_race_gpu_scope(true);
    for(unsigned kind=0;kind<3;++kind) {
        memset(DRAM,0,sizeof DRAM);
        extended_test=kind==1; car_test=kind==2;
        for(unsigned sidecar=0;sidecar<2;++sidecar) {
            perspective_requested=sidecar!=0;
            double start=perf_seconds();
            for(unsigned i=0;i<rounds;++i) emit_test_quad(false,false,0);
            double us=(perf_seconds()-start)*1000000.0;
            printf("CPU synthetic actual producer kind=%s collection=%u rounds=%u total-us=%.1f avg-us=%.3f recorded=%llu\n",
                kind==0?"track-main":kind==1?"track-extra":"car-dispatch",sidecar,rounds,us,us/rounds,
                (unsigned long long)perspective_coverage[1].recorded);
        }
    }
}
#endif
