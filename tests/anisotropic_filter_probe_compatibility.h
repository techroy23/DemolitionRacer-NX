/* Exact public replay/backend seams; the canonical shader is embedded unchanged
 * by tools/embed_race_gpu_shaders.py. No clone of its raster math. */
#include "../src/platform/switch/race_gpu_mesa.h"
static void verify_canonical_compatibility(unsigned diagonal)
{
    static uint16_t seed[1024*512],reference[1024*512];
    static uint8_t reference_store[3][512];
    for (unsigned index=0;index<1024*512;++index) seed[index]=(uint16_t)(index*17u+31u);
    for (unsigned y=0;y<256;++y) for (unsigned x=0;x<64;++x) seed[y*1024+x]=0x2121;
    seed[256*1024+1]=31;seed[256*1024+2]=31<<10;
    static const uint32_t positions[]={624,752,624|(64u<<16),752|(64u<<16)};
    static const uint32_t coordinates[]={0,255,255u<<8,255u|(255u<<8)};
    static const unsigned corners[2][2][3]={{{0,1,2},{1,3,2}},{{0,1,3},{0,3,2}}};
    uint32_t full_store_upload[132]={0x83ffffff,0xa0000000,624,16u|(16u<<16)};
    for (unsigned word=0;word<128;++word) full_store_upload[4+word]=0x01234567u+word*0x01020304u;
    for (unsigned enhanced=0;enhanced<2;++enhanced) {
        Gpu *canonical=race_gpu_mesa_open_current_with_perspective(true);assert(canonical);
        assert(race_gpu_mesa_seed(canonical,seed));
        for (unsigned checkpoint=0;checkpoint<3;++checkpoint) {
            static Plan plan;ReplayDrawState state={0,0,1024,512,0,0,0,0,0,0};
            if (checkpoint==0) {
                for (unsigned triangle=0;triangle<2;++triangle) {
                    uint32_t packet[8]={0x07ffffff,0x25000000};
                    for (unsigned vertex=0;vertex<3;++vertex) {
                        unsigned corner=corners[diagonal][triangle][vertex];
                        packet[2+vertex*2]=positions[corner];
                        packet[3+vertex*2]=coordinates[corner]|(vertex==0 ? 0x40000000u : 0);
                    }
                    assert(replay_prepare_native_packet(&plan,state,packet,8,NULL));
                    assert(race_gpu_mesa_submit(canonical,plan.jobs,plan.count,packet+1,7,NULL));
                }
            } else if (checkpoint==1) {
                /* Actual CLUT mutation followed by a same-valued committed
                 * upload, not a byte-difference heuristic. */
                uint32_t packet[]={0x04ffffff,0xa0000000,1u|(256u<<16),2u|(1u<<16),0x7fff03e0};
                for (unsigned write=0;write<2;++write) {
                    assert(replay_prepare_native_packet(&plan,state,packet,5,NULL));
                    assert(race_gpu_mesa_submit(canonical,plan.jobs,plan.count,packet+1,4,NULL));
                }
                packet[2]=0;packet[4]=0x12121212;
                assert(replay_prepare_native_packet(&plan,state,packet,5,NULL));
                assert(race_gpu_mesa_submit(canonical,plan.jobs,plan.count,packet+1,4,NULL));
                assert(replay_prepare_native_packet(&plan,state,full_store_upload,132,NULL));
                assert(race_gpu_mesa_submit(canonical,plan.jobs,plan.count,full_store_upload+1,131,NULL));
            } else {
                /* A direct-16bpp canonical texture read of the drawn region.
                 * It must not read a decoded AF comparison panel. */
                const uint32_t packet[]={0x04ffffff,0x65000000,960,0,16u|(16u<<16)};
                state.tp=0x10a;
                assert(replay_prepare_native_packet(&plan,state,packet,5,NULL));
                assert(race_gpu_mesa_submit(canonical,plan.jobs,plan.count,packet+1,4,NULL));
            }
            if (enhanced) {
                AnisotropicFilterProbeConfiguration configuration={32.0f,(AnisotropicFilterProbeCase)(diagonal+1)};
                static AnisotropicFilterProbeResults result;
                assert(run_anisotropic_filter_probe(&configuration,&result)==ANISOTROPIC_FILTER_PROBE_PASS);
            }
            uint8_t returned_store[512];memset(returned_store,0xa5,sizeof returned_store);
            assert(race_gpu_mesa_gather(canonical,624,0,16,16,returned_store));
            const char *mutation=getenv("AF_PROBE_MUTATION");
            if (enhanced && mutation && !strcmp(mutation,"store-byte")) returned_store[511]^=1;
            if (checkpoint) assert(!memcmp(returned_store,full_store_upload+4,512));
            if (!enhanced) memcpy(reference_store[checkpoint],returned_store,sizeof returned_store);
            else assert(!memcmp(reference_store[checkpoint],returned_store,sizeof returned_store));
        }
        const void *handoff=race_gpu_mesa_stage_boundary(canonical);assert(handoff);
        const char *mutation=getenv("AF_PROBE_MUTATION");
        if (enhanced && mutation && !strcmp(mutation,"handoff-byte")) ((uint8_t *)handoff)[1024*512*2-1]^=1;
        if (!enhanced) memcpy(reference,handoff,sizeof reference);
        else assert(!memcmp(reference,handoff,sizeof reference));
        race_gpu_mesa_close(canonical);
    }
    printf("canonical-diagonal=%u full-vram=1048576 store-bytes=1536 handoff=1048576 feedback=exact\n",diagonal);
}
