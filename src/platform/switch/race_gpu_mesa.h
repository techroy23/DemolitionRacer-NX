#ifndef DRACER_RACE_GPU_MESA_H
#define DRACER_RACE_GPU_MESA_H
#include "replay.h"
#include "race_track_af.h"
#include "race_gpu_store.h"
#include "race_api_trace.h"
#include "race_startup_trace.h"
/* NULL selects the last open attempt, including a failed attempt. */
const RaceStartupTrace *race_gpu_mesa_startup_trace(const Gpu *);

/* Candidate backend. Caller owns EGL and must close before destroying its
 * current context generation. Calls use the same context and draw thread. */
typedef struct {
    uint64_t seed_bytes, jobs, dispatches, dispatch_submit_ns;
    uint64_t tile_dispatches, serial_dispatches, tile_workgroups, hazard_splits, capacity_splits;
    unsigned peak_batch_jobs, peak_tiles;
    uint64_t store_reads, store_bytes, store_submit_ns, store_wait_ns, store_restore_ns;
    uint64_t scanouts, scanout_submit_ns, boundary_bytes;
    uint64_t capture_ns, restore_ns, schedule_ns, upload_ns, compute_ns;
} RaceGpuMesaCounters;
Gpu *race_gpu_mesa_open_current(void);
Gpu *race_gpu_mesa_open_current_with_perspective(bool perspective);
/* Generation zero retains uncached ownership for non-presenter callers. */
Gpu *race_gpu_mesa_open_generation(bool perspective, uint64_t generation);
bool race_gpu_mesa_prepare(bool perspective, uint64_t generation);
/* Requested-pair link only after fallback prepare; no live allocation/ownership.
 * OFF is a no-op. diagnostics controls only bounded AF CPU timing. */
bool race_gpu_mesa_prepare_track_af(uint64_t generation,unsigned requested,bool diagnostics);
/* Before seed; failure retains stable rendering. No settings I/O. */
bool race_gpu_mesa_configure_track_af(Gpu *, unsigned requested);
/* Exceptional END-only counters; caller skips when logging is OFF. */
bool race_gpu_mesa_track_af_report(Gpu *, RaceTrackAfReport *);
/* Called before EGL unbind/destruction even when presenter readiness is lost.
 * Returns false for an outstanding race borrow; caller must not destroy EGL. */
bool race_gpu_mesa_release_generation(uint64_t generation);
void race_gpu_mesa_diagnostics(Gpu *, bool enabled);
void race_gpu_mesa_report_diagnostics(Gpu *, void (*emit)(const char *));
/* Pure CPU snapshot/reset and deferred formatter; neither issues GL calls. */
void race_gpu_mesa_take_diagnostics(Gpu *, RaceApiTrace *);
void race_gpu_mesa_format_diagnostics(const RaceApiTrace *, void (*emit)(const char *));
bool race_gpu_mesa_seed(Gpu *, const void *bytes);
bool race_gpu_mesa_submit(Gpu *, const Job *, unsigned, const uint32_t *, size_t, const TileSchedule *);
/* Submit one successfully preflighted native OT. Nothing remains queued across calls. */
bool race_gpu_mesa_submit_ot(Gpu *, const ReplayNativeOt *);
bool race_gpu_mesa_gather(void *, unsigned x, unsigned y, unsigned w, unsigned h, uint8_t *padded);
unsigned race_gpu_mesa_scanout(Gpu *, int x, int y, int w, int h, int crop_x, int crop_y,
                               int crop_w, int crop_h, int display_dx, int display_dy);
/* Exceptional, once per seed: returns private staging, never publishes VRAM.
 * Backend is drained and cannot accept further operations after this call. */
const uint32_t *race_gpu_mesa_stage_boundary(Gpu *);
RaceGpuMesaCounters race_gpu_mesa_counters(const Gpu *);
void race_gpu_mesa_close(Gpu *);
#endif
