#ifndef SWITCH_DIAGNOSTICS_H
#define SWITCH_DIAGNOSTICS_H

#include "framebuffer_blit.h"

#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>

typedef enum {
    DIAGNOSTICS_INVALID = -1,
    DIAGNOSTICS_OFF = 0,
    DIAGNOSTICS_FATAL,
    DIAGNOSTICS_ERROR,
    DIAGNOSTICS_WARN,
    DIAGNOSTICS_INFO,
    DIAGNOSTICS_DEBUG,
    DIAGNOSTICS_TRACE
} DiagnosticLevel;

typedef struct {
    DiagnosticLevel level;
    bool fps_overlay;
    unsigned upscale;
    FramebufferFilter display_filter;
    bool display_worker, car_lod_extended, track_distance_extended;
    /* Allowlisted request codes only: never retain arbitrary configuration text. */
    unsigned unsupported_requests[3];
} DiagnosticSettings;

bool diagnostics_setting_line(const DiagnosticSettings *configuration, unsigned index,
                              char *line, size_t capacity);

bool diagnostics_parse_settings(FILE *settings, DiagnosticSettings *configuration);
unsigned diagnostics_track_af_request(const DiagnosticSettings *);

#if defined(__GNUC__)
#define DIAGNOSTICS_FORMAT(format_index, first_argument_index) \
    __attribute__((__format__(__printf__, format_index, first_argument_index)))
#else
#define DIAGNOSTICS_FORMAT(format_index, first_argument_index)
#endif

DiagnosticLevel diagnostics_read_settings(FILE *settings);
const char *diagnostics_level_name(DiagnosticLevel level);
bool diagnostics_vwrite(FILE *log, DiagnosticLevel threshold, DiagnosticLevel level,
                        const char *format, va_list arguments) DIAGNOSTICS_FORMAT(4, 0);
bool diagnostics_write(FILE *log, DiagnosticLevel threshold, DiagnosticLevel level,
                       const char *format, ...) DIAGNOSTICS_FORMAT(4, 5);

/* Single-owner, opt-in export scope. Never change FILE buffering after I/O. */
#define DIAGNOSTICS_BATCH_CAPACITY 16384
#include <stdint.h>
typedef struct {
    FILE *log;
    size_t used;
    char bytes[DIAGNOSTICS_BATCH_CAPACITY];
} DiagnosticBatch;
bool diagnostics_batch_begin(DiagnosticBatch *batch, FILE *log);
bool diagnostics_batch_end(DiagnosticBatch *batch);
void diagnostics_batch_cancel(DiagnosticBatch *batch);
bool diagnostics_batch_vwrite(DiagnosticBatch *batch, FILE *log, DiagnosticLevel threshold,
    DiagnosticLevel level, uint64_t timestamp_us, const char *format, va_list arguments) DIAGNOSTICS_FORMAT(6, 0);
bool diagnostics_batch_write(DiagnosticBatch *batch, FILE *log, DiagnosticLevel threshold,
    DiagnosticLevel level, uint64_t timestamp_us, const char *format, ...) DIAGNOSTICS_FORMAT(6, 7);

#endif
