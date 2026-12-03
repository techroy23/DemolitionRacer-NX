/* Included only in the instrumented Switch copy of pinned psx_gpu.c. */
#include "race_gpu_mesa.h"
#include "race_perspective.h"
#include "race_perf.h"
#include "docked_presenter.h"

extern bool switch_live_race_gpu_permitted(void);
extern bool switch_live_race_perspective_permitted(void);
/* Weak only for existing asset-free host fixtures. Production supplies both. */
extern unsigned switch_live_track_af_request(void) __attribute__((weak));
extern bool switch_live_track_af_reporting(void) __attribute__((weak));
extern void switch_live_race_gpu_log(const char *);
extern void switch_live_race_gpu_debug(const char *);
extern bool switch_live_race_gpu_diagnostics(void);
extern _Noreturn void switch_abort_game(const char *);
extern DockedPresenterResult switch_present_race_texture(const DockedPresenterBorrowedTexture *, int32_t, int32_t, FramebufferSource);
#include "race_correlation.inc"

static Gpu *live_race_gpu;
static uint64_t live_race_generation;
static bool live_race_armed, live_race_latched;
static uint64_t live_race_scope_id;
static RaceStartupTrace live_race_startup;
static bool live_race_startup_reported;
void switch_race_startup_mark(RaceStartupMarker marker) {
    if (live_race_armed && !live_race_startup_reported)
        race_startup_mark(&live_race_startup,(unsigned)marker,xport_timer_get()*UINT64_C(1000));
}
static RaceStartupTrace deferred_startup_marks,deferred_startup_backend;
static const char *deferred_startup_outcome;
static uint64_t deferred_startup_scope_id,deferred_startup_sample_us,deferred_startup_dropped;
static bool deferred_startup_pending;
static void live_race_startup_report(const char *outcome) {
    if(live_race_startup_reported) return;
    live_race_startup_reported=true;
    if(!switch_live_race_gpu_diagnostics()) return;
    if(deferred_startup_pending) ++deferred_startup_dropped;
    deferred_startup_pending=true;
    deferred_startup_marks=live_race_startup;
    deferred_startup_backend=*race_gpu_mesa_startup_trace(live_race_gpu);
    deferred_startup_outcome=outcome;
    deferred_startup_scope_id=live_race_scope_id;
    deferred_startup_sample_us=xport_timer_get();
}
static void export_deferred_startup(void) {
    if(!deferred_startup_pending) return;
    deferred_startup_pending=false;
    const char *outcome=deferred_startup_outcome;
    char line[320];
    snprintf(line,sizeof line,"Deferred startup sample-us=%llu overwritten=%llu (outer timestamps are export time)",
        (unsigned long long)deferred_startup_sample_us,(unsigned long long)deferred_startup_dropped);
    switch_live_race_gpu_debug(line);
    const RaceStartupTrace *init=&deferred_startup_backend;
    snprintf(line,sizeof line,"Race startup scope-id=%llu outcome=%s marks=%llx spans=%u dropped=%u (CPU elapsed us; nested, not GPU execution or visible scanout)",
        (unsigned long long)deferred_startup_scope_id,outcome,(unsigned long long)deferred_startup_marks.seen,init->count,init->dropped);
    switch_live_race_gpu_debug(line);
    static const char *names[RACE_START_MARKS]={"scope","final-begin","env-end","ot-end","final-end","eligible","preflight-end","open-begin","open-end","seed-end","active","submit-end","scan-begin","scan-end","present-begin","accepted"};
    const uint64_t origin=deferred_startup_marks.marks[RACE_START_SCOPE];
    for (unsigned i=0;i<RACE_START_MARKS;++i) if(deferred_startup_marks.seen & (UINT64_C(1)<<i)) {
        snprintf(line,sizeof line,"Race startup scope-id=%llu mark=%s scope-us=%llu",
            (unsigned long long)deferred_startup_scope_id,names[i],(unsigned long long)((deferred_startup_marks.marks[i]-origin)/1000u));
        switch_live_race_gpu_debug(line);
    }
    for (unsigned i=0;i<init->count;++i) {
        const RaceStartupSpan *s=init->spans+i;
        /* Separate epochs: report backend offsets from its first span. */
        snprintf(line,sizeof line,"Race startup scope-id=%llu role=%s phase=%s backend-us=%llu elapsed-us=%llu",
            (unsigned long long)deferred_startup_scope_id,s->role,s->phase,
            (unsigned long long)((s->start_ns-init->spans[0].start_ns)/1000u),(unsigned long long)(s->elapsed_ns/1000u));
        switch_live_race_gpu_debug(line);
    }
}
static const char *live_race_latch_reason="none";
static uint64_t race_job_kinds[7];
typedef struct {
    uint64_t count, bytes, peak_us;
    unsigned x0,y0,x1,y1,peak_x,peak_y,peak_w,peak_h;
} RaceReadWindow;
static RaceReadWindow race_read_window;
static void live_race_count_jobs(const Job *jobs,unsigned count) {
    for (unsigned i=0;i<count;++i) {
        unsigned op=jobs[i].w[OP];
        if (op<7) ++race_job_kinds[op];
    }
}
static ReplayNativeOt live_race_ot;
static uint32_t live_race_upload[MAX_WORDS];
static RaceCpuProfile race_cpu_profile;
static RaceGpuMesaCounters race_gpu_previous;
void switch_race_perf_reset(void) {
    memset(&race_cpu_profile,0,sizeof race_cpu_profile);
    memset(&race_read_window,0,sizeof race_read_window);
    memset(race_job_kinds,0,sizeof race_job_kinds);
}
void switch_race_perf_add(RaceCpuPhase phase,uint64_t us) {
    race_cpu_profile_add(&race_cpu_profile,phase,us);

    if (phase==RACE_CPU_FINAL_SUBMIT) switch_race_startup_mark(RACE_START_FINAL_END);
}
/* Fixed RAM snapshots, never strings or GPU resources. First 256 windows plus
 * one reserved GPU-close tail. Overflow still resets all measurement windows. */
#define DRACER_DEFERRED_RACE_PERF 1
enum { RACE_PERF_CAPACITY = 256 };
typedef struct {
    uint64_t sample_us, scope_id;
    RaceCpuProfile cpu;
    RaceReadWindow read;
    uint64_t jobs[7];
    RaceGpuMesaCounters gpu, previous;
    RaceApiTrace api;
    const char *reason; /* Call sites pass static string literals only. */
    bool has_gpu, latched, armed, tail;
} RacePerfSample;
static RacePerfSample perf_samples[RACE_PERF_CAPACITY+1];
static unsigned perf_count;
static bool perf_tail;
static uint64_t perf_dropped, perf_capture_us, perf_capture_peak;
static void reset_deferred_coverage(void);
static void export_deferred_coverage(void);
void switch_race_perf_begin(void) {
    reset_deferred_coverage();
    deferred_startup_pending=false; deferred_startup_dropped=0;
    perf_count=0; perf_tail=false;
    perf_dropped=perf_capture_us=perf_capture_peak=0;
}
static void capture_race_perf(bool tail) {
    const uint64_t begin=xport_timer_get();
    const RaceCpuProfile cpu=race_cpu_profile_take(&race_cpu_profile);
    RaceGpuMesaCounters c={0};
    RaceApiTrace api;
    race_gpu_mesa_take_diagnostics(live_race_gpu,&api);
    if(live_race_gpu) c=race_gpu_mesa_counters(live_race_gpu);
    if(switch_live_race_gpu_diagnostics()) {
        const unsigned slot=tail?RACE_PERF_CAPACITY:perf_count;
        if(tail && perf_tail) ++perf_dropped;
        if(tail || perf_count<RACE_PERF_CAPACITY) {
            RacePerfSample *p=&perf_samples[slot];
            p->sample_us=begin; p->scope_id=live_race_scope_id;
            p->cpu=cpu; p->read=race_read_window;
            memcpy(p->jobs,race_job_kinds,sizeof p->jobs);
            p->gpu=c; p->previous=race_gpu_previous; p->api=api;
            p->reason=live_race_latch_reason;
            p->has_gpu=live_race_gpu!=NULL; p->latched=live_race_latched;
            p->armed=live_race_armed; p->tail=tail;
            if(tail) perf_tail=true; else ++perf_count;
        } else ++perf_dropped;
    }
    memset(race_job_kinds,0,sizeof race_job_kinds);
    memset(&race_read_window,0,sizeof race_read_window);
    race_gpu_previous=c;
    const uint64_t elapsed=xport_timer_get()-begin;
    perf_capture_us+=elapsed;
    if(elapsed>perf_capture_peak) perf_capture_peak=elapsed;
}
void switch_race_perf_report(void) { capture_race_perf(false); }
static void format_race_perf(const RacePerfSample *sample) {
    static const char *names[RACE_CPU_PHASES]={"physics","scene_misc","stream","track","cars","effects","scene_tail",
        "sidecar_clear","preflight","ot_submit","scanout","present","final_submit"};
    const RaceCpuProfile p=sample->cpu;
    char line[1024];
    snprintf(line,sizeof line,"Deferred GPU window scope-id=%llu sample-us=%llu tail=%u has-gpu=%u (outer timestamps are export time; sample-us is application clock)",
        (unsigned long long)sample->scope_id,(unsigned long long)sample->sample_us,(unsigned)sample->tail,(unsigned)sample->has_gpu);
    switch_live_race_gpu_debug(line);
    snprintf(line,sizeof line,"Race ownership scope-id=%llu owner=%s stock-latched=%u reason=%s armed=%u",
        (unsigned long long)sample->scope_id,sample->has_gpu && !sample->latched?"gpu":"stock",
        (unsigned)sample->latched,sample->reason,(unsigned)sample->armed);
    switch_live_race_gpu_debug(line);
    size_t used=(size_t)snprintf(line,sizeof line,"Race CPU window us/calls/max (nested):");
    for(unsigned i=0;i<RACE_CPU_PHASES && used<sizeof line;++i) {
        int n=snprintf(line+used,sizeof line-used," %s=%llu/%llu/%llu",names[i],
            (unsigned long long)p.us[i],(unsigned long long)p.calls[i],(unsigned long long)p.peak_us[i]);
        if(n<0 || (size_t)n>=sizeof line-used) break;
        used+=(size_t)n;
    }
    switch_live_race_gpu_debug(line);
    snprintf(line,sizeof line,"Race GPU workload: tri=%llu rect=%llu fill=%llu upload=%llu copy=%llu copy-row=%llu (lowered jobs, not packets or stock CPU work)",
        (unsigned long long)sample->jobs[TRI],(unsigned long long)sample->jobs[REPLAY_RECT],
        (unsigned long long)sample->jobs[FILL],(unsigned long long)sample->jobs[UPLOAD],
        (unsigned long long)sample->jobs[COPY],(unsigned long long)sample->jobs[COPY_ROW]);
    switch_live_race_gpu_debug(line);
    snprintf(line,sizeof line,"Race GPU STORE window: reads=%llu bytes=%llu footprint=%u,%u..%u,%u cpu-read-max-us=%llu max-rect=%u,%u/%ux%u (synchronous CPU elapsed; footprint bounding box, not unique pixels)",
        (unsigned long long)sample->read.count,(unsigned long long)sample->read.bytes,
        sample->read.x0,sample->read.y0,sample->read.x1,sample->read.y1,
        (unsigned long long)sample->read.peak_us,sample->read.peak_x,sample->read.peak_y,
        sample->read.peak_w,sample->read.peak_h);
    switch_live_race_gpu_debug(line);
    if(!sample->has_gpu) return;
    RaceGpuMesaCounters c=sample->gpu;
#define PERF_DELTA(field) (unsigned long long)(c.field-sample->previous.field)
#define PERF_US(field) (unsigned long long)((c.field-sample->previous.field)/1000u)
    snprintf(line,sizeof line,"Race GPU CPU window: jobs=%llu dispatches=%llu tiles=%llu serial=%llu capacity=%llu hazard=%llu capture-us=%llu restore-us=%llu schedule-us=%llu upload-us=%llu dispatch-us=%llu submit-us=%llu store-draw-us=%llu store-read-wait-us=%llu store-restore-us=%llu reads=%llu scanout-us=%llu (CPU elapsed, not GPU execution)",
        PERF_DELTA(jobs),PERF_DELTA(dispatches),PERF_DELTA(tile_dispatches),PERF_DELTA(serial_dispatches),
        PERF_DELTA(capacity_splits),PERF_DELTA(hazard_splits),PERF_US(capture_ns),PERF_US(restore_ns),PERF_US(schedule_ns),
        PERF_US(upload_ns),PERF_US(compute_ns),PERF_US(dispatch_submit_ns),PERF_US(store_submit_ns),
        PERF_US(store_wait_ns),PERF_US(store_restore_ns),PERF_DELTA(store_reads),PERF_US(scanout_submit_ns));
#undef PERF_DELTA
#undef PERF_US
    switch_live_race_gpu_debug(line);
    race_gpu_mesa_format_diagnostics(&sample->api,switch_live_race_gpu_debug);
}
bool switch_race_perf_export_ready(void) { return live_race_gpu==NULL; }
void switch_race_perf_export(void) {
    if (!switch_race_perf_export_ready() || (!perf_count && !perf_tail && !deferred_startup_pending && !correlation.count)) return;
    /* Only platform race-exit calls this in production, after handoff/close. */
    const uint64_t begin=xport_timer_get();
    char line[320];
    snprintf(line,sizeof line,"Deferred GPU diagnostics records=%u tail=%u dropped=%llu storage-bytes=%zu capture-us=%llu capture-max-us=%llu",
        perf_count,(unsigned)perf_tail,(unsigned long long)perf_dropped,sizeof perf_samples,
        (unsigned long long)perf_capture_us,(unsigned long long)perf_capture_peak);
    switch_live_race_gpu_debug(line);
    export_deferred_startup();
    for(unsigned i=0;i<perf_count;++i) format_race_perf(&perf_samples[i]);
    if(perf_tail) format_race_perf(&perf_samples[RACE_PERF_CAPACITY]);
    export_deferred_coverage();
    race_correlation_export();
    snprintf(line,sizeof line,"Deferred GPU diagnostics export-us=%llu",(unsigned long long)(xport_timer_get()-begin));
    switch_live_race_gpu_debug(line);
    perf_count=0; perf_tail=false;
}



enum { PERSPECTIVE_PACKET_CAPACITY=8192, PERSPECTIVE_PACKET_PROBES=16 };
typedef struct {
    uint32 address;
    uint32 words[13];
    uint32 depths[4];
    RacePerspectiveSource source;
} RacePerspectivePacket;
static RacePerspectivePacket perspective_packets[PERSPECTIVE_PACKET_CAPACITY];
static uint32 perspective_arena_base, perspective_arena_end, perspective_ot_head;
static uint32 perspective_extra_base, perspective_extra_end;
static bool perspective_track_scope;
typedef struct {
    uint64 recorded, matched, enhanced, equal, missing, changed, format, invalid;
    uint64 producer[RACE_PERSPECTIVE_PRODUCER_REASONS];
} RacePerspectiveCoverage;
static RacePerspectiveCoverage perspective_coverage[2];
/* Producer provenance counts packets (not raster jobs or visible texels). */
typedef struct {
    uint64 recorded, matched, partial, changed, format, invalid;
    uint64 producer[RACE_PERSPECTIVE_PRODUCER_REASONS];
} RacePerspectiveProducerCoverage;
static RacePerspectiveProducerCoverage perspective_producer[RACE_PERSPECTIVE_SOURCES][2];
static uint64 perspective_bounds, perspective_capacity, perspective_duplicate;
static RacePerspectiveCoverage deferred_coverage[2];
static RacePerspectiveProducerCoverage deferred_producer[RACE_PERSPECTIVE_SOURCES][2];
static uint64 deferred_bounds,deferred_capacity,deferred_duplicate,deferred_coverage_dropped,deferred_coverage_sample_us;
static bool deferred_coverage_pending;
static void reset_deferred_coverage(void) { deferred_coverage_pending=false; deferred_coverage_dropped=0; }
static void export_deferred_coverage(void) {
    if(!deferred_coverage_pending) return;
    char header[160];
    snprintf(header,sizeof header,"Deferred perspective sample-us=%llu dropped=%llu (export time outside)",
        (unsigned long long)deferred_coverage_sample_us,(unsigned long long)deferred_coverage_dropped);
    switch_live_race_gpu_debug(header);
    char coverage[512];
    for (unsigned i=0;i<2;++i) {
        const RacePerspectiveCoverage *c=deferred_coverage+i;
        snprintf(coverage,sizeof coverage,"Race perspective arity=%u: recorded=%llu matched=%llu enhanced_jobs=%llu equal_jobs=%llu missing=%llu changed=%llu format=%llu invalid=%llu rtpt=%llu rtps=%llu clip=%llu subdivide=%llu",i+3u,
            (unsigned long long)c->recorded,(unsigned long long)c->matched,(unsigned long long)c->enhanced,
            (unsigned long long)c->equal,(unsigned long long)c->missing,(unsigned long long)c->changed,
            (unsigned long long)c->format,(unsigned long long)c->invalid,
            (unsigned long long)c->producer[RACE_PERSPECTIVE_RTPT],(unsigned long long)c->producer[RACE_PERSPECTIVE_RTPS],
            (unsigned long long)c->producer[RACE_PERSPECTIVE_CLIP],(unsigned long long)c->producer[RACE_PERSPECTIVE_SUBDIVIDE]);
        switch_live_race_gpu_debug(coverage);
    }
    for (unsigned source=RACE_PERSPECTIVE_NEAR_LEAF;source<RACE_PERSPECTIVE_SOURCES;++source)
        for (unsigned i=0;i<2;++i) {
            const RacePerspectiveProducerCoverage *c=&deferred_producer[source][i];
            snprintf(coverage,sizeof coverage,
                "Race perspective %s arity=%u: recorded_packets=%llu matched_packets=%llu partial_packets=%llu changed=%llu format=%llu invalid=%llu rtpt=%llu rtps=%llu clip=%llu near_helper_entries=%llu",
                source==RACE_PERSPECTIVE_NEAR_LEAF?"near-leaf":"near-parent",i+3u,
                (unsigned long long)c->recorded,(unsigned long long)c->matched,(unsigned long long)c->partial,
                (unsigned long long)c->changed,(unsigned long long)c->format,(unsigned long long)c->invalid,
                (unsigned long long)c->producer[RACE_PERSPECTIVE_RTPT],(unsigned long long)c->producer[RACE_PERSPECTIVE_RTPS],
                (unsigned long long)c->producer[RACE_PERSPECTIVE_CLIP],(unsigned long long)c->producer[RACE_PERSPECTIVE_SUBDIVIDE]);
            switch_live_race_gpu_debug(coverage);
        }
    snprintf(coverage,sizeof coverage,"Race perspective sidecar: bounds=%llu probe_full=%llu duplicate=%llu",
        (unsigned long long)deferred_bounds,(unsigned long long)deferred_capacity,(unsigned long long)deferred_duplicate);
    switch_live_race_gpu_debug(coverage);
    deferred_coverage_pending=false;
}


void switch_race_perspective_fallback(unsigned arity, RacePerspectiveSource source, RacePerspectiveFallback reason)
{
    if (perspective_track_scope && (arity==3u || arity==4u) &&
        (unsigned)reason<RACE_PERSPECTIVE_PRODUCER_REASONS && (unsigned)source<RACE_PERSPECTIVE_SOURCES) {
        ++perspective_coverage[arity-3u].producer[reason];
        ++perspective_producer[source][arity-3u].producer[reason];
    }
}

void switch_race_perspective_begin_arena(uint32 guest_base, uint32 size)
{
    perspective_track_scope=false;
    perspective_arena_end=0;
    perspective_extra_base=perspective_extra_end=0;
    perspective_ot_head=REPLAY_OT_END;
    if (!live_race_armed || live_race_latched || !switch_live_race_perspective_permitted()) return;
    const uint64 clear_start=xport_timer_get();
    memset(perspective_packets,0,sizeof perspective_packets);
    switch_race_perf_add(RACE_CPU_SIDECAR_CLEAR,xport_timer_get()-clear_start);
    const uint32 base=guest_base&0x1fffffffu;
    if (base && !(base&3u) && size>=8u && base<sizeof(DRAM) && size<=sizeof(DRAM)-base) {
        perspective_arena_base=base;
        perspective_arena_end=base+size;
    } else ++perspective_bounds;
}

void switch_race_perspective_add_arena(uint32 guest_base, uint32 size)
{
    if (!perspective_track_scope || perspective_ot_head!=REPLAY_OT_END) return;
    const uint32 base=guest_base&0x1fffffffu;
    if (!perspective_extra_end && base && !(base&3u) && size>=8u &&
        base<sizeof(DRAM) && size<=sizeof(DRAM)-base &&
        (base>=perspective_arena_end || base+size<=perspective_arena_base)) {
        perspective_extra_base=base;
        perspective_extra_end=base+size;
    } else {
        /* Reject ambiguous ownership for the whole generation, not just one tag. */
        ++perspective_bounds;
        perspective_arena_end=0;
        perspective_track_scope=false;
    }
}

static uint32 perspective_packet_bytes(uint32 address)
{
    if (!perspective_arena_end) return 0;
    if (address>=perspective_arena_base && address<perspective_arena_end)
        return perspective_arena_end-address;
    if (address>=perspective_extra_base && address<perspective_extra_end)
        return perspective_extra_end-address;
    return 0;
}

void switch_race_perspective_track_scope(bool enabled)
{
    perspective_track_scope=enabled && perspective_arena_end!=0;
}

void switch_race_perspective_seal(uint32 guest_ot_head)
{
    perspective_track_scope=false;
    perspective_ot_head=guest_ot_head&0x1fffffffu;
}

bool switch_race_perspective_collecting(void) { return perspective_track_scope; }

static RacePerspectivePacket *perspective_packet_slot(uint32 address)
{
    const uint32 first=((address>>2u)*2654435761u)>>(32u-13u);
    for (unsigned probe=0;probe<PERSPECTIVE_PACKET_PROBES;++probe) {
        RacePerspectivePacket *entry=perspective_packets+((first+probe)&(PERSPECTIVE_PACKET_CAPACITY-1u));
        if (!entry->address || entry->address==address) return entry;
    }
    return NULL;
}

void switch_race_perspective_record_source(uint32 guest_address, const uint32 *packet,
    const uint32 *depths, RacePerspectiveSource source, bool partial)
{
    if (!perspective_track_scope || (unsigned)source>=RACE_PERSPECTIVE_SOURCES) return;
    const uint32 address=guest_address&0x1fffffffu;
    const uint32 available=perspective_packet_bytes(address);
    if ((address&3u) || available<8u || packet!=(const uint32 *)(DRAM+address)) { ++perspective_bounds; return; }
    const unsigned count=(packet[0]>>24)+1u, opcode=packet[1]>>24;
    const unsigned arity=replay_perspective_arity(opcode,count-1u);
    if (!arity) {
        ++perspective_coverage[(opcode&8u)!=0].format;
        ++perspective_producer[source][(opcode&8u)!=0].format;
        return;
    }
    if (available<count*4u) { ++perspective_bounds; return; }
    RacePerspectiveCoverage *coverage=perspective_coverage+(arity-3u);
    for (unsigned i=0;i<arity;++i)
        if (!depths[i] || depths[i]>=65535u) {
            ++coverage->invalid;
            ++perspective_producer[source][arity-3u].invalid;
            return;
        }
    RacePerspectivePacket *entry=perspective_packet_slot(address);
    if (!entry || entry->address) {
        // A repeated producer address invalidates this arena, even with identical words.
        if (entry) { perspective_track_scope=false; perspective_arena_end=0; ++perspective_duplicate; }
        else ++perspective_capacity;
        return;
    }
    entry->address=address;
    memcpy(entry->words,packet,count*4u);
    memcpy(entry->depths,depths,arity*sizeof *depths);
    entry->source=source;
    ++coverage->recorded;
    ++perspective_producer[source][arity-3u].recorded;
    perspective_producer[source][arity-3u].partial+=partial;
}

static const uint32_t *live_race_verified_packet_depths(uint32_t address,const uint32_t *packet,size_t body_words)
{
    const uint32 available=perspective_packet_bytes(address);
    if (available<8u) return NULL;
    const unsigned arity=replay_perspective_arity(packet[1]>>24,body_words);
    if (!arity) return NULL;
    RacePerspectiveCoverage *coverage=perspective_coverage+(arity-3u);
    const RacePerspectivePacket *entry=perspective_packet_slot(address);
    if (!entry || entry->address!=address) { ++coverage->missing; return NULL; }
    if (available<(body_words+1u)*4u ||
        (entry->words[0]>>24)!=body_words || memcmp(entry->words,packet,(body_words+1u)*4u)) {
        ++coverage->changed;
        ++perspective_producer[entry->source][arity-3u].changed;
        return NULL;
    }
    ++coverage->matched;
    ++perspective_producer[entry->source][arity-3u].matched;
    return entry->depths;
}

static void live_race_require_stock_raster(void)
{
    if (live_race_gpu) switch_abort_game("Stock raster reached while live race GPU owns VRAM");
}

void switch_live_race_gpu_shutdown(void)
{
    perspective_arena_end=0;
    perspective_track_scope=false;
    if (live_race_gpu) {
        if(switch_live_track_af_request && switch_live_track_af_request() &&
           switch_live_track_af_reporting && switch_live_track_af_reporting()) {
            RaceTrackAfReport af={0};char af_line[512];
            if(race_gpu_mesa_track_af_report(live_race_gpu,&af)) {
                snprintf(af_line,sizeof af_line,
                    "Track AF base-only: requested=%u clamped=%.0f maximum=%.0f applied-jobs=%u applied-pixels=%u rebuilds=%u submitted=%llu cache-hits-submitted=%llu af-extra-submits=%llu budget-fallback=%llu unsafe-jobs=%llu category-rejected-pixels=%u overflow=%u status=%s reason=%s",
                    af.requested,(double)af.clamped,(double)af.maximum,af.applied_jobs,af.applied_pixels,af.rebuilds,
                    (unsigned long long)af.submitted_jobs,(unsigned long long)af.cache_hits,
                    (unsigned long long)af.extra_dispatches,(unsigned long long)af.budget_fallback,
                    (unsigned long long)af.unsafe_jobs,af.category_rejected_pixels,af.overflow,
                    af.applied_pixels?"applied":"all-fallback",af.reason?af.reason:"OFF");
            } else snprintf(af_line,sizeof af_line,"Track AF base-only: END counters unavailable; applied coverage UNKNOWN");
            switch_live_race_gpu_log(af_line);
        }
        capture_race_perf(true);
        if (switch_live_race_gpu_diagnostics()) {
            if(deferred_coverage_pending) ++deferred_coverage_dropped;
            deferred_coverage_pending=true;
            deferred_coverage_sample_us=xport_timer_get();
            memcpy(deferred_coverage,perspective_coverage,sizeof deferred_coverage);
            memcpy(deferred_producer,perspective_producer,sizeof deferred_producer);
            deferred_bounds=perspective_bounds; deferred_capacity=perspective_capacity; deferred_duplicate=perspective_duplicate;
        }
        const RaceGpuMesaCounters stats = race_gpu_mesa_counters(live_race_gpu);
        char line[512];
        snprintf(line, sizeof(line), "Live race GPU: seed_bytes=%llu jobs=%llu dispatches=%llu tile_dispatches=%llu serial_dispatches=%llu tile_workgroups=%llu hazard_splits=%llu capacity_splits=%llu peak_batch_jobs=%u peak_tiles=%u submit_us=%llu reads=%llu read_bytes=%llu scanouts=%llu boundary_bytes=%llu",
                (unsigned long long)stats.seed_bytes, (unsigned long long)stats.jobs,
                (unsigned long long)stats.dispatches, (unsigned long long)stats.tile_dispatches,
                (unsigned long long)stats.serial_dispatches, (unsigned long long)stats.tile_workgroups,
                (unsigned long long)stats.hazard_splits, (unsigned long long)stats.capacity_splits,
                stats.peak_batch_jobs, stats.peak_tiles, (unsigned long long)(stats.dispatch_submit_ns / 1000),
                (unsigned long long)stats.store_reads,
                (unsigned long long)stats.store_bytes, (unsigned long long)stats.scanouts,
                (unsigned long long)stats.boundary_bytes);
        switch_live_race_gpu_log(line);
        race_gpu_mesa_close(live_race_gpu);
        live_race_gpu = NULL;
        memset(&race_gpu_previous,0,sizeof race_gpu_previous);
    }
    memset(perspective_coverage,0,sizeof perspective_coverage);
    memset(perspective_producer,0,sizeof perspective_producer);
    perspective_bounds=perspective_capacity=perspective_duplicate=0;
}

static void live_race_handoff(const char *reason)
{
    if (!live_race_gpu) return;
    /* Registers are kept on CPU. Only the exact staged data plane is stale. */
    const uint32_t *stage = race_gpu_mesa_stage_boundary(live_race_gpu);
    if (!stage) switch_abort_game("Live race GPU could not restore authoritative VRAM");
    memcpy(VRAM, stage, sizeof(VRAM));
    gpu_vram_invalidate();
    char handoff_message[160];
    snprintf(handoff_message, sizeof(handoff_message),
             "Live race GPU: restored VRAM before %s; stock latched", reason);
    switch_live_race_gpu_log(handoff_message);
    live_race_latched = true;
    live_race_latch_reason = reason;
    switch_live_race_gpu_shutdown();
}

void switch_live_race_gpu_before_stock_present(void)
{
    live_race_handoff("stock presenter");
}

void switch_live_race_gpu_scope(bool enabled)
{
    if (!enabled) {
        race_correlation_close();
        perspective_arena_end=0;
        perspective_track_scope=false;
        live_race_handoff("leaving single-player race");
    }
    if (enabled && !live_race_armed) {
        /* A new solo scope may rearm. Repeated true inside the same race MUST
         * NOT clear a handoff/failure latch or retry an unsafe GPU state. */
        live_race_latched = false;
        live_race_latch_reason = "none";
        ++live_race_scope_id;
        race_correlation_begin(live_race_scope_id);
        live_race_startup=(RaceStartupTrace){0};
        live_race_startup_reported=false;
        race_startup_mark(&live_race_startup,RACE_START_SCOPE,xport_timer_get()*UINT64_C(1000));
        memset(&race_cpu_profile,0,sizeof race_cpu_profile);
        memset(&race_read_window,0,sizeof race_read_window);
        memset(race_job_kinds,0,sizeof race_job_kinds);
        char line[160];
        snprintf(line,sizeof line,"Race ownership scope-id=%llu owner=stock stock-latched=0 reason=none armed=1 (awaiting eligible OT)",
                 (unsigned long long)live_race_scope_id);
        switch_live_race_gpu_debug(line);
    }
    live_race_armed = enabled;
}

static bool live_race_compatible(void)
{
    return !transfer_observer && !linked_submit && !linked_pause && !linked_trace_operation &&
           !xport_device_trace_enabled() && !render_list_capture && !native_linked_cursor &&
           !native_paused_packet && !gpu_port.count && !gpu_port.transfer && raster_enabled() &&
           !(display_state & 4u) && !(native_scanout.mode & 0x3cu) &&
           display_x == 0 && (display_y == 8 || display_y == 264) &&
           display_width == 320 && display_height == 240 && !raster_surface_x && !raster_surface_y;
}

static void live_race_submit(const Job *jobs, unsigned count, const uint32_t *words, size_t word_count)
{
    if (count && !race_gpu_mesa_submit(live_race_gpu, jobs, count, words, word_count, NULL))
        switch_abort_game("Live race GPU submission failed; no stock retry");
    live_race_count_jobs(jobs,count);
}

static bool live_race_draw_ot(uint32 *ordering_table)
{
    if (!live_race_armed || live_race_latched) return false;
    if (!live_race_compatible()) {
        live_race_handoff("unsupported draw state");
        return false;
    }
    /* Scope the first version to the canonical guest-backed track tables.
       Registered mappings have stock priority, so never silently ignore one. */
    uint32_t head;
    if (!gpu_guest_address(ordering_table, &head) || packet_range_count) {
        live_race_handoff("noncanonical OT backing");
        return false;
    }
    const ReplayDrawState initial = {
        raster_clip_x0, raster_clip_y0, raster_clip_x1, raster_clip_y1,
        raster_offset_x, raster_offset_y, active_tpage, texture_window,
        gpu_port.mask, (active_draw_flags >> 9) & 1u
    };
    const ReplayOtRange range = {.base=0, .words=(const uint32_t *)DRAM, .word_count=sizeof(DRAM)/4};
    if (!live_race_gpu && !switch_live_race_gpu_permitted()) return false;
    ReplayOtError error;
    const bool perspective=switch_live_race_perspective_permitted();
    const bool consumes_perspective_arena=perspective_arena_end && head==perspective_ot_head;
    const uint64 matched_before=perspective_coverage[0].matched+perspective_coverage[1].matched;
    switch_race_startup_mark(RACE_START_ELIGIBLE);
    const uint64 preflight_start=xport_timer_get();
    ReplayOtStatus status = replay_prepare_native_ot_with_depths(&live_race_ot, initial, &range, 1, head,
        REPLAY_OT_MAX_TAGS, &error, perspective && consumes_perspective_arena ? live_race_verified_packet_depths : NULL);
    switch_race_perf_add(RACE_CPU_PREFLIGHT,xport_timer_get()-preflight_start);
    switch_race_startup_mark(RACE_START_PREFLIGHT_END);
    if (consumes_perspective_arena) {
        perspective_arena_end=0;
        perspective_track_scope=false;
    }
    if (status != REPLAY_OT_OK) {
        fprintf(stderr, "Live race GPU: OT preflight rejected (%d) link=%06x word=%zu\n", status, error.link, (size_t)error.word);
        switch_abort_game("Live race GPU rejected whole OT before submission");
    }
    if (!live_race_gpu) {
        live_race_generation = docked_presenter_context_generation();
        if (!live_race_generation) return false;
        switch_race_startup_mark(RACE_START_OPEN_BEGIN);
        live_race_gpu = race_gpu_mesa_open_generation(perspective,live_race_generation);
        race_gpu_mesa_diagnostics(live_race_gpu,switch_live_race_gpu_diagnostics());
        if(live_race_gpu && switch_live_track_af_request) {
            unsigned requested=switch_live_track_af_request();
            if(requested)race_gpu_mesa_configure_track_af(live_race_gpu,requested);
        }
        switch_race_startup_mark(RACE_START_OPEN_END);
        const bool seeded=live_race_gpu && race_gpu_mesa_seed(live_race_gpu, VRAM);
        switch_race_startup_mark(RACE_START_SEED_END);
        if (!seeded) {
            live_race_startup_report("backend-open-or-seed-failed");
            live_race_latched = true;
            live_race_latch_reason = "backend-open-or-seed-failed";
            switch_live_race_gpu_shutdown();
            return false;
        }
        switch_race_startup_mark(RACE_START_ACTIVE);
        switch_live_race_gpu_log(perspective ? "Live race GPU: single-player ownership active (ordered tiles, presentation perspective)" :
                                      "Live race GPU: single-player ownership active (ordered tiles)");
    }
    const uint64 submit_start=xport_timer_get();
    if (!race_gpu_mesa_submit_ot(live_race_gpu, &live_race_ot))
        switch_abort_game("Live race GPU OT submission failed; no stock retry");
    live_race_count_jobs(live_race_ot.plan.jobs,live_race_ot.plan.count);
    ++correlation.ordering_table_sequence;
    switch_race_perf_add(RACE_CPU_OT_SUBMIT,xport_timer_get()-submit_start);
    if (switch_race_correlation_active()) {
        for (unsigned index=0;index<live_race_ot.plan.count;++index) {
            const uint32_t *words=live_race_ot.plan.jobs[index].w;
            if (words[OP]==COPY || words[OP]==COPY_ROW)
                switch_race_correlation_event(RACE_CORRELATION_COPY_SUBMIT,submit_start,
                    head,index,words[SRC],words[COLOR],words[LX]|(words[LY]<<16),words[WIDTH]|((words[HY]-words[LY])<<16));
        }
    }
    switch_race_startup_mark(RACE_START_SUBMIT_END);
    if (perspective && perspective_coverage[0].matched+perspective_coverage[1].matched!=matched_before)
        for (unsigned job=0;job<live_race_ot.plan.count;++job) {
            const uint32 *w=live_race_ot.plan.jobs[job].w;
            if (!w[PERSPECTIVE_ARITY]) continue;
            RacePerspectiveCoverage *c=perspective_coverage+w[PERSPECTIVE_ARITY]-3u;
            if (w[PERSPECTIVE_VERTEX+2]) ++c->enhanced;
            else ++c->equal;
        }
    /* All render state changes are committed on CPU, never by running stock raster.
       E1 flags are distinct from the page modified by polygon tpage writeback. */
    const ReplayDrawState final = live_race_ot.plan.state;
    if (live_race_ot.last_e1) active_draw_flags = (uint16_t)(live_race_ot.last_e1 & 0x600u);
    active_tpage = (uint16_t)final.tp;
    texture_window = final.window;
    gpu_port.mask = final.mask;
    raster_clip_x0 = final.x0; raster_clip_y0 = final.y0;
    raster_clip_x1 = final.x1; raster_clip_y1 = final.y1;
    raster_offset_x = final.dx; raster_offset_y = final.dy;
    return true;
}

static bool live_race_load(const PSX_RECT *rectangle, const uint16_t *source)
{
    if (!live_race_gpu) return false;
    if (!rectangle->w || !rectangle->h) return true;
    const unsigned x = gpu_wrap_x(rectangle->x), y = gpu_wrap_y(rectangle->y);
    const unsigned w = rectangle->w, h = rectangle->h;
    if (w > 1024 - x || h > 512 - y) {
        live_race_handoff("wrapping native upload");
        return false;
    }
    const size_t pixels = (size_t)w * h;
    memcpy(live_race_upload, source, pixels * 2);
    if (pixels & 1) ((uint16_t *)live_race_upload)[pixels] = 0;
    Job job = {{0}};
    job.w[OP] = UPLOAD;
    job.w[LX] = job.w[X0] = x; job.w[LY] = job.w[Y0] = y;
    job.w[HX] = x + w; job.w[HY] = y + h; job.w[WIDTH] = w;
    live_race_submit(&job, 1, live_race_upload, (pixels + 1) / 2);
    return true;
}

static bool live_race_store(const PSX_RECT *rectangle, uint16_t *destination)
{
    if (!live_race_gpu) return false;
    if (!rectangle->w || !rectangle->h) return true;
    /* GPU fast path only for the explicitly bounded 512-byte race mask buffer. */
    if (destination != (uint16_t *)psx_addr(0x800C7488u, 512u)) {
        live_race_handoff("non-race StoreImage consumer");
        return false;
    }
    const uint64_t read_start=xport_timer_get();
    switch (race_gpu_store(race_gpu_mesa_gather, live_race_gpu, rectangle->x, rectangle->y,
                           rectangle->w, rectangle->h, destination, 512u)) {
        case RACE_GPU_COMPLETE: {
            const uint64_t elapsed=xport_timer_get()-read_start;
            const unsigned x=gpu_wrap_x(rectangle->x),y=gpu_wrap_y(rectangle->y);
            const unsigned x1=x+rectangle->w,y1=y+rectangle->h;
            /* A wrapped horizontal read touches both VRAM edges. */
            const unsigned bound_x0=x1>1024u?0u:x,bound_x1=x1>1024u?1024u:x1;
            if (!race_read_window.count) {
                race_read_window.x0=bound_x0;race_read_window.y0=y;
                race_read_window.x1=bound_x1;race_read_window.y1=y1;
            }
            if (bound_x0<race_read_window.x0) race_read_window.x0=bound_x0;
            if (y<race_read_window.y0) race_read_window.y0=y;
            if (bound_x1>race_read_window.x1) race_read_window.x1=bound_x1;
            if (y1>race_read_window.y1) race_read_window.y1=y1;
            if (!race_read_window.count || elapsed>race_read_window.peak_us) {
                race_read_window.peak_us=elapsed;
                race_read_window.peak_x=x;race_read_window.peak_y=y;
                race_read_window.peak_w=rectangle->w;race_read_window.peak_h=rectangle->h;
            }
            ++race_read_window.count;
            race_read_window.bytes+=(uint64_t)rectangle->w*rectangle->h*2u;
            switch_race_correlation_event(RACE_CORRELATION_STORE,read_start,(uint32_t)elapsed,
                rectangle->w*rectangle->h*2u,x|(y<<16),rectangle->w|((uint32_t)rectangle->h<<16),0,0);
            return true;
        }
        case RACE_GPU_REJECTED:
            live_race_handoff("unsupported StoreImage rectangle");
            return false;
        default: switch_abort_game("Live race GPU StoreImage failed before destination inspection");
    }
}

static bool live_race_background(uint32 color)
{
    if (!live_race_gpu) return false;
    int x0 = raster_clip_x0 + raster_surface_x, x1 = raster_clip_x1 + raster_surface_x;
    int y0 = raster_clip_y0 + raster_surface_y, y1 = raster_clip_y1 + raster_surface_y;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > 1024) x1 = 1024;
    if (y1 > 512) y1 = 512;
    if (x0 < x1 && y0 < y1) {
        Job job = {{0}};
        job.w[OP] = REPLAY_RECT; job.w[LX] = x0; job.w[HX] = x1; job.w[LY] = y0; job.w[HY] = y1;
        job.w[COLOR] = ((color >> 16) & 255u) | (color & 0xff00u) | ((color & 255u) << 16);
        job.w[FLAGS] = (gpu_port.mask & 1 ? SET_MASK : 0) | (gpu_port.mask & 2 ? TEST_MASK : 0);
        live_race_submit(&job, 1, NULL, 0);
    }
    return true;
}

static bool live_race_present(void)
{
    if (!live_race_gpu) return false;
    if (!live_race_compatible()) {
        live_race_handoff("unsupported display state");
        return false;
    }
    if (docked_presenter_context_generation() != live_race_generation)
        switch_abort_game("Live race GPU presenter context changed during ownership");
    switch_race_startup_mark(RACE_START_SCAN_BEGIN);
    const uint64 scan_start=xport_timer_get();
    const unsigned name = race_gpu_mesa_scanout(live_race_gpu, display_x, display_y,
                         display_width, display_height, 0, 0, display_width, display_height,
                         display_offset_x, display_offset_y);
    switch_race_perf_add(RACE_CPU_SCANOUT,xport_timer_get()-scan_start);
    switch_race_startup_mark(RACE_START_SCAN_END);
    if (!name) switch_abort_game("Live race GPU scanout failed");
    const DockedPresenterBorrowedTexture texture = {name, live_race_generation, display_width, display_height};
    const FramebufferSource crop = {0, 0, display_width, display_height};
    switch_race_startup_mark(RACE_START_PRESENT_BEGIN);
    const uint64 present_start=xport_timer_get();
    const DockedPresenterResult result = switch_present_race_texture(&texture, display_width, display_height, crop);
    const uint64_t present_end=xport_timer_get();
    switch_race_perf_add(RACE_CPU_PRESENT,present_end-present_start);
    if (switch_race_correlation_active())
        switch_race_correlation_event(RACE_CORRELATION_SCANOUT,scan_start,(uint32_t)(present_start-scan_start),
            (uint32_t)(present_end-present_start),display_x|((uint32_t)display_y<<16),
            display_width|((uint32_t)display_height<<16),(uint32_t)result,correlation.ordering_table_sequence);
    if (result == DOCKED_PRESENTER_SUBMITTED) {
        switch_race_startup_mark(RACE_START_ACCEPTED);
        live_race_startup_report("accepted");
        return true;
    }
    if (result == DOCKED_PRESENTER_MODE_CHANGED) {
        live_race_handoff("presenter mode change");
        return false;
    }
    switch_abort_game("Live race GPU presenter failed; no stock retry");
}
