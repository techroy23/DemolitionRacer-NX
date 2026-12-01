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
/* Export-only reduction: no guest reads, GL, allocation or live formatting.
 * At most 23 lines of 319 characters. Even the longest logger timestamp prefix
 * and newline keep the complete correlation payload below 8192 bytes.
 * Counts describe retained records, not events outside either bounded window. */
typedef struct {
    uint64_t total, minimum, maximum;
    uint32_t count;
} RaceCorrelationDistribution;
typedef struct {
    uint64_t first_us, last_us;
    uint32_t first_update, last_update, records, kinds[RACE_CORRELATION_KINDS], unknown;
    RaceCorrelationDistribution store, track, submit, service, present, scanout;
    uint64_t store_bytes, fields, poll_elapsed, zero_polls, zero_elapsed, first_poll_us, last_poll_us;
    uint32_t store_buckets[5], multifield, maximum_fields, field_first, field_last;
    uint32_t disabled, zero_point, depth_reject, positive_depth, flagged, flags_or, flags_and, flag_bits[32];
    uint32_t flare_store, conditional, brightness_min, brightness_max;
    uint64_t brightness_total;
    uint32_t scanout_rejected, scanout_y8, scanout_y264;
    uint32_t last_copy_update, matched_stores, predecessor_unobserved;
    bool has_copy;
} RaceCorrelationSummary;
static void race_correlation_distribution_add(RaceCorrelationDistribution *distribution,uint32_t value) {
    if (!distribution->count || value<distribution->minimum) distribution->minimum=value;
    if (value>distribution->maximum) distribution->maximum=value;
    distribution->total+=value;
    ++distribution->count;
}
static void race_correlation_summarize(RaceCorrelationSummary *summary,const RaceCorrelationEvent *event) {
    const uint32_t *values=event->values;
    if (!summary->records) {
        summary->first_us=summary->last_us=event->application_us;
        summary->first_update=event->update;
    }
    ++summary->records;
    if (event->application_us<summary->first_us) summary->first_us=event->application_us;
    if (event->application_us>summary->last_us) summary->last_us=event->application_us;
    summary->last_update=event->update;
    if (event->kind>=RACE_CORRELATION_KINDS) { ++summary->unknown; return; }
    ++summary->kinds[event->kind];
    switch (event->kind) {
    case RACE_CORRELATION_PROJECTION:
        if (!values[0]) {
            summary->disabled+=values[3]!=0;
            summary->zero_point+=values[4]!=0;
        } else {
            if ((int32_t)values[2]<=0) ++summary->depth_reject;
            else ++summary->positive_depth;
            summary->flagged+=values[3]!=0;
            summary->flags_or|=values[3];
            if (summary->positive_depth+summary->depth_reject==1) summary->flags_and=values[3];
            else summary->flags_and&=values[3];
            for (unsigned bit=0;bit<32;++bit) summary->flag_bits[bit]+=(values[3]>>bit)&1u;
        }
        break;
    case RACE_CORRELATION_COPY_SUBMIT:
        summary->last_copy_update=event->update; summary->has_copy=true;
        break;
    case RACE_CORRELATION_STORE:
        race_correlation_distribution_add(&summary->store,values[0]);
        summary->store_bytes+=values[1];
        ++summary->store_buckets[values[0]<1000?0:values[0]<4000?1:values[0]<8000?2:values[0]<16000?3:4];
        if (summary->has_copy && summary->last_copy_update+1u==event->update) {
            ++summary->matched_stores; summary->has_copy=false;
        } else ++summary->predecessor_unobserved;
        break;
    case RACE_CORRELATION_TRACK: race_correlation_distribution_add(&summary->track,values[0]); break;
    case RACE_CORRELATION_FINAL_SUBMIT: race_correlation_distribution_add(&summary->submit,values[0]); break;
    case RACE_CORRELATION_SCANOUT:
        race_correlation_distribution_add(&summary->scanout,values[0]);
        summary->scanout_rejected+=values[4]!=0;
        summary->scanout_y8+=(values[2]>>16)==8;
        summary->scanout_y264+=(values[2]>>16)==264;
        break;
    case RACE_CORRELATION_POLL:
        summary->poll_elapsed+=values[0]; summary->fields+=values[1];
        summary->multifield+=values[1]>1;
        if (values[1]>summary->maximum_fields) summary->maximum_fields=values[1];
        if (summary->kinds[RACE_CORRELATION_POLL]==1) {
            summary->field_first=values[4]; summary->first_poll_us=event->application_us;
        }
        summary->field_last=values[4]; summary->last_poll_us=event->application_us;
        race_correlation_distribution_add(&summary->service,values[2]);
        race_correlation_distribution_add(&summary->present,values[3]);
        break;
    case RACE_CORRELATION_FLARE_RESULT:
        summary->conditional+=values[2]!=0;
        if (values[3]) {
            if (!summary->flare_store || values[1]<summary->brightness_min) summary->brightness_min=values[1];
            if (values[1]>summary->brightness_max) summary->brightness_max=values[1];
            ++summary->flare_store; summary->brightness_total+=values[1];
        }
        break;
    case RACE_CORRELATION_ZERO_POLLS:
        summary->zero_polls+=values[0]; summary->zero_elapsed+=values[1]; break;
    default: break;
    }
}
static void race_correlation_export(void) {
    if (!correlation.count) return;
    RaceCorrelationSummary summaries[2]={0};
    /* Recorder appends the initial burst followed by the separately reserved
     * recurrence. Slot counts, not timestamps, disambiguate boundary carries. */
    for (unsigned index=0;index<correlation.count;++index)
        race_correlation_summarize(&summaries[index<correlation.burst_counts[0]?0:1],&correlation.events[index]);
    char line[320];
#define CORRELATION_NUMBER(value) ((unsigned long long)(value))
    snprintf(line,sizeof line,"Race correlation version=2 scope-id=%llu summarized-records=%u dropped=%llu storage-bytes=%zu capture-us=%llu capture-max-us=%llu inactive-updates=%llu raw-events=omitted CPU-only caller-cost-excluded",
        CORRELATION_NUMBER(correlation.scope_id),correlation.count,CORRELATION_NUMBER(correlation.dropped),sizeof correlation,
        CORRELATION_NUMBER(correlation.capture_us),CORRELATION_NUMBER(correlation.capture_peak_us),CORRELATION_NUMBER(correlation.inactive_updates));
    switch_live_race_gpu_debug(line);
    for (unsigned window=0;window<2;++window) {
        const RaceCorrelationSummary *summary=&summaries[window];
        /* All lines share a versioned scope/window prefix, without per-event text. */
#define CORRELATION_LINE(format,...) do { \
        snprintf(line,sizeof line,"Race correlation v2 scope-id=%llu window=%u " format, \
            CORRELATION_NUMBER(correlation.scope_id),window+1,__VA_ARGS__); \
        switch_live_race_gpu_debug(line); \
    } while (0)
        CORRELATION_LINE("records=%u origin-us=%llu first-us=%llu last-us=%llu first-update=%u last-update=%u capacity=%u unknown=%u",
            summary->records,CORRELATION_NUMBER(window?correlation.recurring_origin_us:correlation.origin_us),
            CORRELATION_NUMBER(summary->first_us),CORRELATION_NUMBER(summary->last_us),summary->first_update,summary->last_update,
            window?RACE_CORRELATION_RECURRING_CAPACITY:RACE_CORRELATION_INITIAL_CAPACITY,summary->unknown);
        CORRELATION_LINE("kinds-update/projection/copy-packet/copy-submit/store/track/submit/scanout/poll/flare/zero=%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u",
            summary->kinds[0],summary->kinds[1],summary->kinds[2],summary->kinds[3],summary->kinds[4],summary->kinds[5],
            summary->kinds[6],summary->kinds[7],summary->kinds[8],summary->kinds[9],summary->kinds[10]);
        CORRELATION_LINE("store-count=%u bytes=%llu duration-us-sum/min/max=%llu/%llu/%llu",
            summary->store.count,CORRELATION_NUMBER(summary->store_bytes),CORRELATION_NUMBER(summary->store.total),
            CORRELATION_NUMBER(summary->store.minimum),CORRELATION_NUMBER(summary->store.maximum));
        CORRELATION_LINE("store-duration-us-buckets-lt1000/lt4000/lt8000/lt16000/ge16000=%u,%u,%u,%u,%u",
            summary->store_buckets[0],summary->store_buckets[1],summary->store_buckets[2],summary->store_buckets[3],summary->store_buckets[4]);
        CORRELATION_LINE("projection-disabled=%u zero-point=%u depth-reject=%u positive-depth=%u copy-accepted=%u screen-reject=not-inferred flags-nonzero=%u or=%u and=%u",
            summary->disabled,summary->zero_point,summary->depth_reject,summary->positive_depth,summary->kinds[RACE_CORRELATION_COPY_PACKET],
            summary->flagged,summary->flags_or,summary->flags_and);
        size_t used=(size_t)snprintf(line,sizeof line,"Race correlation v2 scope-id=%llu window=%u projection-flag-bit-counts-0..31=",
            CORRELATION_NUMBER(correlation.scope_id),window+1);
        for (unsigned bit=0;bit<32;++bit) {
            int written=snprintf(line+used,sizeof line-used,"%s%u",bit?",":"",summary->flag_bits[bit]);
            if (written<0 || (size_t)written>=sizeof line-used) break;
            used+=(size_t)written;
        }
        switch_live_race_gpu_debug(line);
        CORRELATION_LINE("flare-store-used=%u brightness-sum/min/max=%llu/%u/%u conditional-OT=%u",
            summary->flare_store,CORRELATION_NUMBER(summary->brightness_total),summary->brightness_min,summary->brightness_max,summary->conditional);
        CORRELATION_LINE("polls=%u fields=%llu multi=%u max=%u field-first/last=%u/%u first/last-us=%llu/%llu elapsed-us=%llu zero-polls=%llu zero-elapsed-us=%llu",
            summary->service.count,CORRELATION_NUMBER(summary->fields),summary->multifield,summary->maximum_fields,summary->field_first,summary->field_last,
            CORRELATION_NUMBER(summary->first_poll_us),CORRELATION_NUMBER(summary->last_poll_us),CORRELATION_NUMBER(summary->poll_elapsed),
            CORRELATION_NUMBER(summary->zero_polls),CORRELATION_NUMBER(summary->zero_elapsed));
        CORRELATION_LINE("scanouts=%u rejected=%u y8=%u y264=%u wrapper-us-sum/max=%llu/%llu",
            summary->scanout.count,summary->scanout_rejected,summary->scanout_y8,summary->scanout_y264,
            CORRELATION_NUMBER(summary->scanout.total),CORRELATION_NUMBER(summary->scanout.maximum));
        CORRELATION_LINE("track-us-sum/max=%llu/%llu final-submit-us-sum/max=%llu/%llu service-us-sum/max=%llu/%llu present-us-sum/max=%llu/%llu",
            CORRELATION_NUMBER(summary->track.total),CORRELATION_NUMBER(summary->track.maximum),
            CORRELATION_NUMBER(summary->submit.total),CORRELATION_NUMBER(summary->submit.maximum),
            CORRELATION_NUMBER(summary->service.total),CORRELATION_NUMBER(summary->service.maximum),
            CORRELATION_NUMBER(summary->present.total),CORRELATION_NUMBER(summary->present.maximum));
        CORRELATION_LINE("store-previous-update-copy-observed=%u predecessor-unobserved=%u copy-submits-unmatched=%u boundary-carry=possible not-loss-proof-with-drops-or-window-edges=%u",
            summary->matched_stores,summary->predecessor_unobserved,summary->kinds[RACE_CORRELATION_COPY_SUBMIT]-summary->matched_stores,
            (unsigned)(correlation.dropped!=0 || summary->predecessor_unobserved!=0 || summary->has_copy));
#undef CORRELATION_LINE
    }
#undef CORRELATION_NUMBER
    correlation.count=0;
}
