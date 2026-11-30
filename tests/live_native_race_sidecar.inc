/* Bounds/lifetime checks use the real sidecar; no game data required. */
static void verify_sidecar_lifetime(void)
{
    const uint32 depths[3]={128,256,512};
    const uint32 words[8]={0x07ffffffu,0x25000000u,32u|(16u<<16),0,
        40u|(72u<<16),0x011a4000u,96u|(24u<<16),0x0040u};
    uint32 *primary=psx_addr(0x1000,32), *extra=psx_addr(0x18000,32);
    memcpy(primary,words,32); memcpy(extra,words,32);
    permitted=perspective_requested=true; switch_live_race_gpu_scope(true);
    switch_race_perspective_begin_arena(0x80001000u,32);
    switch_race_perspective_track_scope(true);
    switch_race_perspective_record_source(0x80001000u,primary,depths,RACE_PERSPECTIVE_DIRECT,false);
    switch_race_perspective_add_arena(0x80018000u,32);
    switch_race_perspective_record_source(0x80018000u,extra,depths,RACE_PERSPECTIVE_DIRECT,false);
    assert(live_race_verified_packet_depths(0x1000,primary,7));
    assert(live_race_verified_packet_depths(0x18000,extra,7));
    assert(!live_race_verified_packet_depths(0x18004,extra,7)); /* Cannot straddle range. */
    extra[0]^=4; /* Even a link-only mutation must reject the depths. */
    assert(!live_race_verified_packet_depths(0x18000,extra,7)); extra[0]^=4;
    switch_race_perspective_seal(0x80002000u);
    switch_race_perspective_add_arena(0x80019000u,32);
    assert(perspective_extra_base==0x18000u); /* Sealed allocation cannot grow. */
    switch_race_perspective_begin_arena(0x80001000u,32);
    assert(!live_race_verified_packet_depths(0x18000,extra,7)); /* Same bytes, new generation. */
    switch_race_perspective_track_scope(true);
    switch_race_perspective_add_arena(0x80001010u,32); /* Overlap invalidates generation. */
    assert(!switch_race_perspective_collecting() && !perspective_arena_end);
    switch_race_perspective_begin_arena(0x80001000u,32);
    switch_race_perspective_track_scope(true);
    switch_race_perspective_add_arena(0x801ffffcu,32); /* DRAM overflow. */
    assert(!perspective_arena_end);
    switch_race_perspective_begin_arena(0x80001000u,32);
    switch_race_perspective_track_scope(true);
    switch_race_perspective_record_source(0x80001000u,primary,depths,RACE_PERSPECTIVE_DIRECT,false);
    switch_race_perspective_record_source(0x80001000u,primary,depths,RACE_PERSPECTIVE_DIRECT,false);
    assert(!perspective_arena_end && perspective_duplicate==1);
    /* Force bounded hash/probe exhaustion. Untagged packets remain affine;
     * an exhausted slot must never borrow another packet's depths. */
    switch_race_perspective_begin_arena(0x80001000u,9000u*32u);
    switch_race_perspective_track_scope(true);
    unsigned tagged=0, fallback=0;
    for(unsigned i=0;i<9000;++i) {
        uint32 address=0x1000u+i*32u, *packet=psx_addr(address,32);
        memcpy(packet,words,32);
        switch_race_perspective_record_source(address,packet,depths,RACE_PERSPECTIVE_DIRECT,false);
        const uint32 *result=live_race_verified_packet_depths(address,packet,7);
        if(result) { assert(!memcmp(result,depths,sizeof depths)); ++tagged; }
        else ++fallback;
    }
    assert(tagged<=PERSPECTIVE_PACKET_CAPACITY && fallback && perspective_capacity==fallback);
    switch_live_race_gpu_scope(false);
    assert(!live_race_verified_packet_depths(0x1000,primary,7));
    puts("Sidecar: two ranges, exact words, generation reset, seal, overlap/overflow, duplicate, bounded capacity, scope exit passed");
}
