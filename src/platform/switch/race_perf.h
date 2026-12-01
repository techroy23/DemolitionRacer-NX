#ifndef DRACER_RACE_PERF_H
#define DRACER_RACE_PERF_H
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
/* CPU elapsed only. Nested phases are explicitly not additive. */
typedef enum {
    RACE_CPU_PHYSICS, RACE_CPU_SCENE_MISC, RACE_CPU_STREAM, RACE_CPU_TRACK,
    RACE_CPU_CARS, RACE_CPU_EFFECTS, RACE_CPU_SCENE_TAIL, RACE_CPU_SIDECAR_CLEAR,
    RACE_CPU_PREFLIGHT, RACE_CPU_OT_SUBMIT, RACE_CPU_SCANOUT, RACE_CPU_PRESENT,
    RACE_CPU_FINAL_SUBMIT, RACE_CPU_PHASES
} RaceCpuPhase;
typedef struct {
    uint64_t us[RACE_CPU_PHASES], calls[RACE_CPU_PHASES], peak_us[RACE_CPU_PHASES];
} RaceCpuProfile;
static inline void race_cpu_profile_add(RaceCpuProfile *p,RaceCpuPhase phase,uint64_t us) {
    p->us[phase]+=us; ++p->calls[phase];
    if(us>p->peak_us[phase]) p->peak_us[phase]=us;
}
static inline RaceCpuProfile race_cpu_profile_take(RaceCpuProfile *p) {
    RaceCpuProfile result=*p;
    memset(p,0,sizeof *p);
    return result;
}
void switch_race_perf_add(RaceCpuPhase phase,uint64_t us);
void switch_race_perf_report(void);
void switch_race_perf_begin(void);
bool switch_race_perf_export_ready(void);
void switch_race_perf_export(void);
void switch_race_perf_reset(void);
#endif
