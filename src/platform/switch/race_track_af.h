#ifndef RACE_TRACK_AF_H
#define RACE_TRACK_AF_H
#include <stdbool.h>
#include <stdint.h>
/* One image, one rebuild/accepted OT; no mips or eviction loop.
 * 4-byte validity + 28-byte counters + MAX_JOBS/8 per-OT applied-job witness. */
#define TRACK_AF_TEXELS 65536u
#define TRACK_AF_IMAGE_BYTES 262144u
#define TRACK_AF_STATE_WORDS (8u+MAX_JOBS/32u)
typedef struct {
    unsigned requested;
    float maximum, clamped;
    uint32_t applied_jobs, applied_pixels, rebuilds, category_rejected_pixels, overflow;
    uint64_t submitted_jobs, budget_fallback, unsafe_jobs;
    uint64_t cache_hits, extra_dispatches;
    const char *reason;
} RaceTrackAfReport;
/* Backend-owned; GL names use the same 32-bit representation on both targets. */
typedef struct {
    uint32_t image, sampler, state_buffer;
    int use_uniform, page_uniform, clut_uniform, job_uniform;
    int decode_mode, decode_page, decode_clut;
    bool capture, active, cached, dirty, rebuilt_for_batch;
    unsigned page, clut, remaining;
    RaceTrackAfReport report;
} RaceTrackAf;
#endif
