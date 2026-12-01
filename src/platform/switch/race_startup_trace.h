#ifndef DRACER_RACE_STARTUP_TRACE_H
#define DRACER_RACE_STARTUP_TRACE_H
#include <stdbool.h>
#include <stdint.h>
/* CPU monotonic elapsed only. Fixed storage, no GL calls or allocation. */
enum { RACE_STARTUP_CAPACITY=48 };
typedef struct {
    const char *role, *phase;
    uint64_t start_ns, elapsed_ns;
} RaceStartupSpan;
typedef struct {
    RaceStartupSpan spans[RACE_STARTUP_CAPACITY];
    unsigned count, dropped;
    uint64_t seen, marks[64];
} RaceStartupTrace;
static inline bool race_startup_mark(RaceStartupTrace *t,unsigned id,uint64_t ns) {
    if(id>=64 || (t->seen & (UINT64_C(1)<<id))) return false;
    t->seen|=UINT64_C(1)<<id; t->marks[id]=ns; return true;
}
static inline void race_startup_span(RaceStartupTrace *t,const char *role,const char *phase,uint64_t start,uint64_t end) {
    if(t->count==RACE_STARTUP_CAPACITY) { ++t->dropped; return; }
    t->spans[t->count++]=(RaceStartupSpan){role,phase,start,end-start};
}
/* FINAL_BEGIN/ENV_END/OT_END are reserved for future producer hooks;
 * unseen marks are never emitted as zero-duration measurements. */
typedef enum {
    RACE_START_SCOPE, RACE_START_FINAL_BEGIN, RACE_START_ENV_END,
    RACE_START_OT_END, RACE_START_FINAL_END, RACE_START_ELIGIBLE,
    RACE_START_PREFLIGHT_END, RACE_START_OPEN_BEGIN, RACE_START_OPEN_END,
    RACE_START_SEED_END, RACE_START_ACTIVE, RACE_START_SUBMIT_END,
    RACE_START_SCAN_BEGIN, RACE_START_SCAN_END, RACE_START_PRESENT_BEGIN,
    RACE_START_ACCEPTED, RACE_START_MARKS
} RaceStartupMarker;
void switch_race_startup_mark(RaceStartupMarker marker);
#endif
