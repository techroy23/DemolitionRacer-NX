#include <assert.h>
#include <stdio.h>
#include "race_perf.h"
int main(void) {
    RaceCpuProfile p={0};
    race_cpu_profile_add(&p,RACE_CPU_PHYSICS,11);
    race_cpu_profile_add(&p,RACE_CPU_PHYSICS,7);
    race_cpu_profile_add(&p,RACE_CPU_PREFLIGHT,23);
    RaceCpuProfile first=race_cpu_profile_take(&p);
    assert(first.us[RACE_CPU_PHYSICS]==18 && first.calls[RACE_CPU_PHYSICS]==2);
    assert(first.peak_us[RACE_CPU_PHYSICS]==11);
    assert(first.us[RACE_CPU_PREFLIGHT]==23 && first.calls[RACE_CPU_PREFLIGHT]==1);
    RaceCpuProfile empty=race_cpu_profile_take(&p);
    for(unsigned i=0;i<RACE_CPU_PHASES;++i)
        assert(!empty.us[i] && !empty.calls[i] && !empty.peak_us[i]);
    race_cpu_profile_add(&p,RACE_CPU_PRESENT,50000);
    RaceCpuProfile next=race_cpu_profile_take(&p);
    assert(next.us[RACE_CPU_PRESENT]==50000 && !next.us[RACE_CPU_PHYSICS]);
    puts("Race CPU windows: sums, calls, maxima and independent reset passed");
}
