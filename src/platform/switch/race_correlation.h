#ifndef DRACER_RACE_CORRELATION_H
#define DRACER_RACE_CORRELATION_H
#include <stdbool.h>
#include <stdint.h>
typedef enum {
    RACE_CORRELATION_UPDATE, RACE_CORRELATION_PROJECTION,
    RACE_CORRELATION_COPY_PACKET, RACE_CORRELATION_COPY_SUBMIT,
    RACE_CORRELATION_STORE, RACE_CORRELATION_TRACK,
    RACE_CORRELATION_FINAL_SUBMIT, RACE_CORRELATION_SCANOUT,
    RACE_CORRELATION_POLL, RACE_CORRELATION_FLARE_RESULT, RACE_CORRELATION_ZERO_POLLS,
    RACE_CORRELATION_KINDS
} RaceCorrelationKind;
bool switch_race_correlation_active(void);
void switch_race_correlation_poll(uint64_t application_us,uint64_t elapsed_us,
    uint32_t serviced,uint32_t service_us,uint32_t present_us,uint32_t field_count);
void switch_race_correlation_update(uint64_t application_us, uint32_t bank,
    uint32_t field_base, uint32_t first_flag, uint32_t second_flag, uint32_t track);
/* Numeric RAM only. Start and duration are CPU/application-clock values. */
void switch_race_correlation_event(RaceCorrelationKind kind, uint64_t application_us,
    uint32_t first, uint32_t second, uint32_t third, uint32_t fourth,
    uint32_t fifth, uint32_t sixth);
#endif
