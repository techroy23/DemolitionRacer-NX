#include <stdio.h>
#include "result_report.h"
/* Only this standalone translation unit routes backend diagnostics. The real
 * game source/build and process stderr handle are not changed. */
#define fprintf anisotropic_probe_backend_fprintf
#include "../../src/platform/switch/race_gpu_mesa.c"
#undef fprintf
