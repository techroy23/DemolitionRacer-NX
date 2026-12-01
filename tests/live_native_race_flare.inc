/* Synthetic changing masks. Actual flare packet builders/consumer are extracted
 * into the isolated build, and all OTs use the original generated native walker.
 * Completion controls below are NEVER compiled into the Switch application. */
static unsigned flare_store_calls,flare_conditional_calls,flare_sync_calls;
extern bool flare_copy_vram(Gpu *gpu,void *destination);
static sint32 flare_counted_store(PSX_RECT *rectangle,uint32 *destination) {
    ++flare_store_calls; return StoreImage(rectangle,destination);
}
static void flare_counted_ot(uint32 *ordering_table) {
    ++flare_conditional_calls; DrawOTag(ordering_table);
}
static void draft_agent3_missing_8003D9AC(uint32 argument) {
    assert(argument==0); ++flare_sync_calls;
}
#define StoreImage flare_counted_store
#define DrawOTag flare_counted_ot
#include "generated_flare_consumer.inc"
#undef StoreImage
#undef DrawOTag

static void flare_prepare_frame(unsigned frame) {
    const unsigned bank=frame&1u,page=bank?264u:8u;
    *(uint32 *)psx_addr(0x80065128u,4)=bank;
    *(uint32 *)psx_addr(0x800C7688u+bank*4u,4)=1;
    *(PSX_RECT *)psx_addr(0x8008BC48u,8)=(PSX_RECT){624,0,16,16};
    *(uint32 *)psx_addr(0x800C73FCu+bank*8u,4)=0x00ffffffu;
    /* Conditional flare OT is a real visible one-pixel draw, not an empty tag. */
    uint32 *conditional=psx_addr(0x800C73FCu+bank*8u,4);
    *conditional=0x004000u;
    uint32 *small=psx_addr(0x4000u,12);
    small[0]=0x02ffffffu;small[1]=0x680000ffu;small[2]=180u|(100u<<16);
    uint32 *root=psx_addr(0x3000u,20);
    for(unsigned index=0;index<5;++index) root[index]=index?0x3000u+(index-1u)*4u:0x00ffffffu;
    uint32 *marker=psx_addr(0x1000u,16);
    marker[0]=0x03000000u;
    marker[1]=frame&1u?0x6000ff00u:0x60ffffffu;
    marker[2]=32u|(24u<<16);marker[3]=16u|(16u<<16);
    uint32 *overlay=psx_addr(0x1100u,12);
    overlay[0]=0x02000000u;overlay[1]=0x6800ff00u;overlay[2]=200u|(120u<<16);
    flare_link(0x1000u,0x3010u);
    const uint32 triangle[]={0x07000000u,0x25000000u,100u|(16u<<16),0,
        108u|(72u<<16),0x011a4000u,164u|(24u<<16),0x0040u};
    memcpy(psx_addr(0x1300u,sizeof triangle),triangle,sizeof triangle);
    flare_link(0x1300u,0x3010u);
    const PSX_RECT source={32,(sint16)(page+24),16,16};
    flare_move(0x1200u,&source,624u,0);
    flare_link(0x1200u,0x3008u);
    flare_link(0x1100u,0x3008u); /* The later prepend executes before the copy. */
    gpu_set_display(0,page,320,240);
}
static void flare_environment(unsigned frame) {
    const unsigned page=frame&1u?264u:8u;
    DRAWENV environment={0};environment.clip=(PSX_RECT){0,page,320,240};environment.ofs[1]=page;
    PutDrawEnv(&environment);
}
static void flare_initial_pixels(void) {
    memset(DRAM,0,sizeof DRAM);memset(VRAM,0,sizeof VRAM);
    for(unsigned row=256;row<320;++row) for(unsigned column=640;column<704;++column)
        VRAM[row*1024+column]=(uint16)(1u+((column-640u)&31u)+(((row-256u)&31u)<<5));
    /* Mask writes set bit 15, producing exactly 0xffff for white. */
    gpu_port.mask=1;
    memset(psx_addr(0x800C7488u,512),0xa5,512);
}
static void verify_flare_replay(unsigned control,bool diagnostic,bool parity) {
    enum { frames=24 };
    static uint16 expected_store[frames][256];
    static uint32 expected_brightness[frames];
    static uint16 expected_vram[frames][1024*512];
    static unsigned expected_conditional[frames];
    switch_live_race_gpu_scope(false);permitted=false;perspective_requested=false;
    flare_initial_pixels();flare_store_calls=flare_conditional_calls=flare_sync_calls=0;
    for(unsigned frame=0;frame<frames;++frame) {
        flare_environment(frame);flare_prepare_frame(frame);
        baseline_game_800B3810();
        memcpy(expected_store[frame],psx_addr(0x800C7488u,512),512);
        expected_brightness[frame]=*(uint32 *)psx_addr(0x800C7450u,4);
        expected_conditional[frame]=flare_conditional_calls;
        DrawOTag(psx_addr(0x3010u,4));
        memcpy(expected_vram[frame],VRAM,sizeof VRAM);
    }
    assert(flare_store_calls==frames-1 && flare_sync_calls==frames-1);
    assert(expected_brightness[1]==256 && expected_brightness[2]==0);
    const unsigned expected_stores=flare_store_calls;
    flare_initial_pixels();flare_store_calls=flare_conditional_calls=flare_sync_calls=0;
    permitted=true;perspective_requested=true;diagnostics_enabled=diagnostic;
    switch_race_perf_begin();switch_live_race_gpu_scope(true);
    flare_environment(0);
    *(uint32 *)psx_addr(0x5000u,4)=0x00ffffffu;
    DrawOTag(psx_addr(0x5000u,4));
    assert(live_race_gpu && gpu_present() && gpu_present());
    PSX_RECT warm_rectangle={624,0,16,16};
    assert(StoreImage(&warm_rectangle,psx_addr(0x800C7488u,512))==0);
    memset(psx_addr(0x800C7488u,512),0xa5,512);
    glFinish(); /* Isolated cache/driver warmup, outside every timed control. */
    const RaceGpuMesaCounters before=race_gpu_mesa_counters(live_race_gpu);
    double gather_us=0,prefix_completion_us=0,completed_total_us=0,submit_us=0;
    const double completed_start=perf_seconds();
    for(unsigned frame=0;frame<frames;++frame) {
        flare_environment(frame);flare_prepare_frame(frame);
        switch_race_correlation_update(xport_timer_get(),frame&1u,frame*2u,
            *(uint32 *)psx_addr(0x800C7688u,4),*(uint32 *)psx_addr(0x800C768Cu,4),1);

        if(control==1) {
            double start=perf_seconds();glFinish();prefix_completion_us+=(perf_seconds()-start)*1e6;
        }
        double start=perf_seconds();game_800B3810();gather_us+=(perf_seconds()-start)*1e6;
        assert(!memcmp(expected_store[frame],psx_addr(0x800C7488u,512),512));
        assert(expected_brightness[frame]==*(uint32 *)psx_addr(0x800C7450u,4));
        assert(expected_conditional[frame]==flare_conditional_calls);
        const uint32 depths[3]={128,256,512};
        switch_race_perspective_begin_arena(0x1300u,32);
        switch_race_perspective_track_scope(true);
        switch_race_perspective_record_source(0x1300u,psx_addr(0x1300u,32),depths,RACE_PERSPECTIVE_DIRECT,false);
        switch_race_perspective_seal(0x3010u);
        start=perf_seconds();DrawOTag(psx_addr(0x3010u,4));submit_us+=(perf_seconds()-start)*1e6;
        assert(live_race_gpu && live_race_ot.plan.count==4);
        assert(live_race_ot.plan.jobs[0].w[OP]==TRI && live_race_ot.plan.jobs[0].w[PERSPECTIVE_ARITY]==3);
        assert(live_race_ot.plan.jobs[1].w[OP]==REPLAY_RECT);
        assert(live_race_ot.plan.jobs[2].w[OP]==REPLAY_RECT);
        assert(live_race_ot.plan.jobs[3].w[OP]==COPY);
        assert(live_race_ot.plan.jobs[3].w[SRC]==32 && live_race_ot.plan.jobs[3].w[COLOR]==(frame&1u?288u:32u));
        assert(gpu_present() && gpu_present()); /* Repeated borrowed physical page. */
        if(parity) {
            static uint16 actual[1024*512];
            assert(flare_copy_vram(live_race_gpu,actual));
            assert(!memcmp(actual,expected_vram[frame],sizeof VRAM));
        }
    }
    glFinish();completed_total_us=(perf_seconds()-completed_start)*1e6;
    assert(flare_store_calls==expected_stores && flare_sync_calls==expected_stores);
    const RaceGpuMesaCounters counts=race_gpu_mesa_counters(live_race_gpu);
    assert(counts.store_reads-before.store_reads==frames-1 && counts.store_bytes-before.store_bytes==(frames-1)*512u && counts.scanouts-before.scanouts==frames*2);
    switch_live_race_gpu_scope(false);
    assert(!memcmp(VRAM,expected_vram[frames-1],sizeof VRAM));
    printf("Synthetic exact flare control=%u diagnostic=%u frames=%u STORE=%u bytes=%u conditional=%u borrowed=%u prefix-completion-us=%.3f consumer-us=%.3f OT-submit-us=%.3f completed-total-us=%.3f (CPU elapsed; glFinish only in isolated fixture; not target FPS)\n",
        control,(unsigned)diagnostic,frames,flare_store_calls,flare_store_calls*512u,flare_conditional_calls,frames*2,
        prefix_completion_us,gather_us,submit_us,completed_total_us);
    assert(!correlation.dropped);
    printf("Synthetic probe records=%u dropped=%llu record-capture-us=%llu record-capture-max-us=%llu (real host QPC, microsecond quantization; recorder body only)\n",
        correlation.count,(unsigned long long)correlation.dropped,(unsigned long long)correlation.capture_us,
        (unsigned long long)correlation.capture_peak_us);
    diagnostics_enabled=true;
}
static void verify_flare_gather_floor(void) {
    flare_initial_pixels();permitted=true;perspective_requested=true;
    gpu_set_display(0,8,320,240);
    switch_live_race_gpu_scope(true);flare_environment(0);
    *(uint32 *)psx_addr(0x5000u,4)=0x00ffffffu;
    DrawOTag(psx_addr(0x5000u,4));
    PSX_RECT rectangle={624,0,16,16};
    assert(live_race_gpu);
    uint32 *destination=psx_addr(0x800C7488u,512);
    assert(StoreImage(&rectangle,destination)==0);
    glFinish();
    const double start=perf_seconds();
    for(unsigned index=0;index<24;++index) assert(StoreImage(&rectangle,destination)==0);
    glFinish();
    const double elapsed=(perf_seconds()-start)*1e6;
    for(unsigned index=0;index<128;++index) assert(destination[index]==0);
    switch_live_race_gpu_scope(false);
    printf("Synthetic clean gather floor rounds=24 bytes=512 completed-total-us=%.3f (CPU elapsed; seeded idle queue, no scanout; not achievable game FPS)\n",elapsed);
}
