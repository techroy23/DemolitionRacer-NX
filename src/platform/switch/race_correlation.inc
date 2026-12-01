/* Single game-thread owner; included by the generated native GPU hook only. */
#include "race_correlation.h"
enum { RACE_CORRELATION_INITIAL_CAPACITY = 8192, RACE_CORRELATION_RECURRING_CAPACITY = 2048,
    RACE_CORRELATION_CAPACITY = RACE_CORRELATION_INITIAL_CAPACITY+RACE_CORRELATION_RECURRING_CAPACITY };
typedef struct {
    uint64_t application_us;
    uint32_t update, kind, values[6];
} RaceCorrelationEvent;
static struct {
    RaceCorrelationEvent events[RACE_CORRELATION_CAPACITY];
    uint64_t scope_id, origin_us, recurring_origin_us;
    uint64_t dropped, capture_us, capture_peak_us, inactive_updates;
    uint32_t count, update, burst, quiet_updates;
    uint32_t burst_counts[2], ordering_table_sequence;
    uint64_t zero_poll_start_us, zero_poll_elapsed_us;
    uint32_t zero_polls;
    bool enabled, active, started, recurring_finished;
} correlation;
static void race_correlation_begin(uint64_t scope_id) {
    /* Do not clear the large array: only initialized slots are exported. */
    correlation.scope_id=scope_id;
    correlation.origin_us=correlation.recurring_origin_us=0;
    correlation.dropped=correlation.capture_us=correlation.capture_peak_us=0;
    correlation.inactive_updates=0;
    correlation.count=correlation.update=correlation.burst=correlation.quiet_updates=0;
    correlation.burst_counts[0]=correlation.burst_counts[1]=correlation.ordering_table_sequence=0;
    correlation.zero_polls=0;
    correlation.zero_poll_start_us=correlation.zero_poll_elapsed_us=0;
    correlation.enabled=switch_live_race_gpu_diagnostics();
    correlation.active=correlation.started=correlation.recurring_finished=false;
}
bool switch_race_correlation_active(void) { return correlation.enabled && correlation.active; }
void switch_race_correlation_event(RaceCorrelationKind kind,uint64_t application_us,
    uint32_t first,uint32_t second,uint32_t third,uint32_t fourth,uint32_t fifth,uint32_t sixth) {
    if (!switch_race_correlation_active()) return;
    const uint64_t begin=xport_timer_get();
    const unsigned burst_index=correlation.burst==2?1u:0u;
    const unsigned capacity=burst_index?RACE_CORRELATION_RECURRING_CAPACITY:RACE_CORRELATION_INITIAL_CAPACITY;
    if (correlation.burst_counts[burst_index]<capacity) {
        ++correlation.burst_counts[burst_index];
        RaceCorrelationEvent *event=&correlation.events[correlation.count++];
        *event=(RaceCorrelationEvent){application_us,correlation.update,(uint32_t)kind,
            {first,second,third,fourth,fifth,sixth}};
    } else ++correlation.dropped;
    const uint64_t elapsed=xport_timer_get()-begin;
    correlation.capture_us+=elapsed;
    if (elapsed>correlation.capture_peak_us) correlation.capture_peak_us=elapsed;
}
static void race_correlation_flush_zero_polls(void) {
    if (!correlation.zero_polls) return;
    switch_race_correlation_event(RACE_CORRELATION_ZERO_POLLS,correlation.zero_poll_start_us,
        correlation.zero_polls,(uint32_t)correlation.zero_poll_elapsed_us,0,0,0,0);
    correlation.zero_polls=0; correlation.zero_poll_elapsed_us=0;
}
void switch_race_correlation_poll(uint64_t application_us,uint64_t elapsed_us,
    uint32_t serviced,uint32_t service_us,uint32_t present_us,uint32_t field_count) {
    if (!switch_race_correlation_active()) return;
    if (!serviced) {
        if (!correlation.zero_polls) correlation.zero_poll_start_us=application_us;
        ++correlation.zero_polls; correlation.zero_poll_elapsed_us+=elapsed_us;
        return;
    }
    race_correlation_flush_zero_polls();
    switch_race_correlation_event(RACE_CORRELATION_POLL,application_us,
        (uint32_t)elapsed_us,serviced,service_us,present_us,field_count,0);
}
void switch_race_correlation_update(uint64_t application_us,uint32_t bank,
    uint32_t field_base,uint32_t first_flag,uint32_t second_flag,uint32_t track) {
    if (!correlation.enabled) return;
    race_correlation_flush_zero_polls();
    ++correlation.update;
    if (!correlation.started) {
        correlation.started=true; correlation.origin_us=application_us;
    }
    const bool store_expected=(bank & 1u)?first_flag!=0:second_flag!=0;
    if (application_us-correlation.origin_us<UINT64_C(16000000)) {
        correlation.active=true; correlation.burst=1;
    } else if (!correlation.recurring_finished) {
        if (correlation.burst==2) {
            correlation.active=application_us-correlation.recurring_origin_us<UINT64_C(4000000);
            if (!correlation.active) correlation.recurring_finished=true;
        } else {
            correlation.active=false;
            if (store_expected && correlation.quiet_updates>=32) {
                correlation.recurring_origin_us=application_us;
                correlation.active=true; correlation.burst=2;
            }
            if (store_expected) correlation.quiet_updates=0;
            else if (correlation.quiet_updates<32) ++correlation.quiet_updates;
        }
    } else correlation.active=false;
    if (!correlation.active) ++correlation.inactive_updates;
    switch_race_correlation_event(RACE_CORRELATION_UPDATE,application_us,
        bank,field_base,first_flag,second_flag,track,correlation.burst);
}
static void race_correlation_close(void) {
    race_correlation_flush_zero_polls();
    correlation.active=false; correlation.enabled=false;
}
static void race_correlation_export(void) {
    if (!correlation.count) return;
    char line[320];
    snprintf(line,sizeof line,"Race correlation scope-id=%llu records=%u dropped=%llu storage-bytes=%zu record-capture-us=%llu record-capture-max-us=%llu inactive-updates=%llu (CPU elapsed; excludes caller clocks/hash and export; no GPU timing)",
        (unsigned long long)correlation.scope_id,correlation.count,
        (unsigned long long)correlation.dropped,sizeof correlation,
        (unsigned long long)correlation.capture_us,(unsigned long long)correlation.capture_peak_us,
        (unsigned long long)correlation.inactive_updates);
    switch_live_race_gpu_debug(line);
    for (unsigned index=0;index<correlation.count;++index) {
        const RaceCorrelationEvent *event=&correlation.events[index];
        snprintf(line,sizeof line,"Race correlation scope-id=%llu index=%u application-us=%llu update=%u kind=%u values=%u,%u,%u,%u,%u,%u",
            (unsigned long long)correlation.scope_id,index,(unsigned long long)event->application_us,
            event->update,event->kind,event->values[0],event->values[1],event->values[2],
            event->values[3],event->values[4],event->values[5]);
        switch_live_race_gpu_debug(line);
    }
    correlation.count=0;
}
