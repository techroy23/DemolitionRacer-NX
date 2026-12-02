#ifndef ANISOTROPIC_FILTER_PROBE_H
#define ANISOTROPIC_FILTER_PROBE_H

/* Capability/lifecycle phase only. PASS is reserved for future exercised cases. */
typedef enum AnisotropicFilterProbeStatus {
    ANISOTROPIC_FILTER_PROBE_FAILURE = -1,
    ANISOTROPIC_FILTER_PROBE_UNSUPPORTED = 0,
    ANISOTROPIC_FILTER_PROBE_PASS = 1,
    ANISOTROPIC_FILTER_PROBE_NOT_EXERCISED = 2
} AnisotropicFilterProbeStatus;

typedef enum AnisotropicFilterProbeCase {
    ANISOTROPIC_FILTER_PROBE_CAPABILITY = 0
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
    unsigned resources_created, resources_deleted;
    char version[128], shading_language_version[128], renderer[192];
    char resource_failure_reason[96];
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
