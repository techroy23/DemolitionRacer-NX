#ifndef ANISOTROPIC_FILTER_PROBE_H
#define ANISOTROPIC_FILTER_PROBE_H

#include <stdint.h>
/* PASS requires exercised normalized compute sampling with a real AF delta. */
typedef enum AnisotropicFilterProbeStatus {
    ANISOTROPIC_FILTER_PROBE_FAILURE = -1,
    ANISOTROPIC_FILTER_PROBE_UNSUPPORTED = 0,
    ANISOTROPIC_FILTER_PROBE_PASS = 1,
    ANISOTROPIC_FILTER_PROBE_NOT_EXERCISED = 2
} AnisotropicFilterProbeStatus;

typedef enum AnisotropicFilterProbeCase {
    ANISOTROPIC_FILTER_PROBE_CAPABILITY = 0,
    ANISOTROPIC_FILTER_PROBE_OBLIQUE_DIAGONAL_0 = 1,
    ANISOTROPIC_FILTER_PROBE_OBLIQUE_DIAGONAL_1 = 2,
    ANISOTROPIC_FILTER_PROBE_EQUAL_DEPTH_DIAGONAL_0 = 3,
    ANISOTROPIC_FILTER_PROBE_EQUAL_DEPTH_DIAGONAL_1 = 4,
    ANISOTROPIC_FILTER_PROBE_PALETTE_WRITE = 5,
    ANISOTROPIC_FILTER_PROBE_SOURCE_WRITE = 6,
    ANISOTROPIC_FILTER_PROBE_SAME_VALUE_WRITE = 7,
    ANISOTROPIC_FILTER_PROBE_TRANSPARENT = 8,
    ANISOTROPIC_FILTER_PROBE_STP = 9,
    ANISOTROPIC_FILTER_PROBE_WINDOW = 10,
    ANISOTROPIC_FILTER_PROBE_FEEDBACK = 11,
    ANISOTROPIC_FILTER_PROBE_BUDGET = 12,
    ANISOTROPIC_FILTER_PROBE_SOURCE_COPY = 13,
    ANISOTROPIC_FILTER_PROBE_SOURCE_FILL = 14,
    ANISOTROPIC_FILTER_PROBE_RESEED = 15,
    ANISOTROPIC_FILTER_PROBE_PALETTE_SAME_VALUE_WRITE = 16,
    ANISOTROPIC_FILTER_PROBE_UNSAFE_FOOTPRINT = 17,
    /* Fresh post-write seeds: palette, source, same-value source, copy, fill,
     * reseed and same-value palette. One full independent decode/mip build. */
    ANISOTROPIC_FILTER_PROBE_FRESH_PALETTE = 18,
    ANISOTROPIC_FILTER_PROBE_FRESH_SOURCE = 19,
    ANISOTROPIC_FILTER_PROBE_FRESH_SAME_SOURCE = 20,
    ANISOTROPIC_FILTER_PROBE_FRESH_COPY = 21,
    ANISOTROPIC_FILTER_PROBE_FRESH_FILL = 22,
    ANISOTROPIC_FILTER_PROBE_FRESH_RESEED = 23,
    ANISOTROPIC_FILTER_PROBE_FRESH_SAME_PALETTE = 24
} AnisotropicFilterProbeCase;

typedef enum AnisotropicFilterProbeStage {
    ANISOTROPIC_FILTER_PROBE_STAGE_NOT_EXERCISED = 0,
    ANISOTROPIC_FILTER_PROBE_STAGE_FAILED = 1,
    ANISOTROPIC_FILTER_PROBE_STAGE_PASSED = 2
} AnisotropicFilterProbeStage;

typedef struct AnisotropicFilterProbeConfiguration {
    float requested_ratio;
    AnisotropicFilterProbeCase synthetic_case;
} AnisotropicFilterProbeConfiguration;

typedef struct AnisotropicFilterProbeResults {
    AnisotropicFilterProbeStatus status;
    float requested_ratio, effective_ratio, maximum_ratio;
    int extension_advertised;
    int major_version, minor_version;
    AnisotropicFilterProbeStage compile_outcome, link_outcome, exercise_outcome;
    unsigned comparison_count, difference_count;
    unsigned mip_difference_count, gpu_decode_generations;
    unsigned gpu_mip_generations[8]; /* Read from each actual mip shader level. */
    unsigned cache_rebuilds, cache_hits, source_write_epoch, palette_write_epoch;
    unsigned canonical_comparison_bytes, decoded_texture_bytes;
    float applied_ratio;
    uint64_t submission_nanoseconds, completed_nanoseconds, fixture_nanoseconds;
    /* Three 128x64 RGBA8 panels: nearest, trilinear AF1, trilinear requested AF.
     * Raw 1:1 pixels; no presenter scaling or post-filtering. */
    uint32_t panels[3*128*64];
    unsigned resources_created, resources_deleted;
    char version[128], shading_language_version[128], renderer[192];
    char resource_failure_reason[96];
    char shader_diagnostic[512];
} AnisotropicFilterProbeResults;

/* Caller owns the current EGL context/display/surfaces and must keep them current
 * throughout this synchronous call. Enter with a clean GL error state. No EGL
 * ownership transfer, swap, persistent names, logging or guest data access.
 * NULL results returns FAILURE. Every other call initializes the entire result.
 * Capability success returns NOT_EXERCISED, never visual AF PASS.
 */
int run_anisotropic_filter_probe(const AnisotropicFilterProbeConfiguration *configuration,
                                 AnisotropicFilterProbeResults *results);
#endif
