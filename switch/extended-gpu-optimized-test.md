# Ordered-tile GPU optimization test (0.2.5, not a release)

This document describes the first shared-command-cache candidate and its historical hardware gate. The subsequent `21-19-06` OLED analysis and distinct v2 display-store candidate are documented in [extended-gpu-optimized-v2-test.md](extended-gpu-optimized-v2-test.md); the original staged binary is retained unchanged.

## Outcome and limitations

The OLED log `DemolitionRacer_2026-11-30_20-47-10.log` rules out car generation or collisions as a sufficient explanation of the slowdown. In the supplied run, exact STORE read waits consumed 34.383 seconds and scanout submission 26.613 seconds over 218.364 seconds. A roughly 26–29 ms STORE wait includes preceding GPU queue work; it does **not** establish that reading the small rectangle itself takes that long, nor measure GPU utilization.

The concrete avoidable work is in `replay/raster.comp`: each ordered tile repeatedly fetches the same 256-byte job through the command SSBO in every lane's two pixels, texture lookup, channel loop, affine interpolants and projective sampling. The optimized shader cooperatively loads **one reusable 64-word command slot**: 32 lanes fetch two contiguous words each. The existing `JOB` accesses then read shared memory in tiled mode. Serial transfer and overlapping-copy commands retain their original SSBO path. Only 256 extra shared bytes are allocated, not an 8 KiB full-batch command cache.

The shader publishes the slot with `memoryBarrierShared` plus `barrier`, and all lanes rendezvous again before overwriting it for the next ordered job. Coverage conditions no longer use lane-divergent `continue` past a barrier. The mask loop and job index remain workgroup-uniform. Affine VRAM, stock coverage, masks, blending, authoritative texture samples, projective math and presentation overrides are unchanged. No STORE is removed, delayed, cached, skipped or made stale. No change to GL API calls, scanout/FBO conversion, geometry/detail, user settings, pacing, clocks, or game simulation is included.

This removes repeated command-buffer loads, **not** the necessary authoritative-plus-enhanced texture sampling. The exact STORE path remains an RGBA8UI 8x16 FBO gather followed by synchronous `glReadPixels(GL_RGBA_INTEGER, GL_UNSIGNED_BYTE)` of the requested rectangle. Scanout still converts current authoritative VRAM plus current projective overrides into the borrowed RGBA8 texture before presentation. No readback/presentation bypass, artificial timing or forced steady-state queue drain was introduced.

## Attempt log

1. **Rejected: exact triangle-support tile masks.** A native packed-span test was written first, failed with bounding-box masks, and passed after exact clipping. Workgroups on the repeated actual-producer fixture fell from 66,560 to 54,400 at 512 quads. However scheduling CPU work grew about fourfold, OpenGL elapsed did not improve consistently and Vulkan regressed. Reverted the production code; test, patch and raw runs remain under `_build/evidence/gpu-optimized/attempt1-*`, `sparse-*` and `tile-*`. During test development, a wrongly indexed midpoint and a two-row bounding-union overapproximation were caught and corrected before the candidate was benchmarked. Neither is in the retained production source.
2. **Retained: reusable shared command slot.** The structural work-budget test failed first because there was no shared slot. It now passes and prevents lane-multiplied SSBO command loads or a full-batch shared allocation from silently returning. This structural test is not a timing test; real generated-hook GPU fixtures establish output correctness. A paired benchmark then compared the original `HEAD` shader and retained shader in otherwise identical native executables, with three alternating-order repetitions per backend. All complete VRAM plus projective-scanout output bytes matched across both variants, both drivers, all sizes/read modes and repetitions.

There were not two unsuccessful retained-fix attempts: the first was rejected; the second has a repeatable OpenGL benefit, but **no demonstrated Vulkan performance benefit**. Do not claim this resolves the OLED stall before hardware measurement.

## Paired host measurements

NVIDIA GeForce GTX 1650, Chromium-1208 ANGLE, native UCRT GCC. Synthetic repetition of the game's actual generated FT4 producer, unequal depths, 20 frames, exact 16x16 STORE every frame. Median of three paired runs; milliseconds are **total for 20 frames**, not target frame time:

| ANGLE backend | quads/frame | original elapsed | optimized elapsed | original STORE-wait sum | optimized STORE-wait sum |
|---|---:|---:|---:|---:|---:|
| OpenGL | 32 | 32.590 | 31.176 | 12.809 | 9.361 |
| OpenGL | 128 | 55.970 | 46.181 | 35.411 | 23.962 |
| OpenGL | 512 | 148.712 | 110.066 | 119.739 | 78.172 |
| Vulkan | 32 | 104.470 | 106.076 | 91.296 | 92.085 |
| Vulkan | 128 | 372.501 | 377.104 | 354.947 | 361.092 |
| Vulkan | 512 | 1431.953 | 1437.812 | 1399.563 | 1409.095 |

OpenGL elapsed improves 4.3%, 17.5%, 26.0%; Vulkan is 1.5%, 1.2%, 0.4% slower in these medians. Host driver differences and shader synchronization matter. Neither backend is the Switch's Mesa/Nouveau implementation. The no-STORE rows only time CPU acceptance and must not be used as GPU-throughput results. Full output dumps and exceptional handoff occur **after** each timed region. Raw timing, counters, renderer identity and exact-output SHA-256 are in `paired-summary.json` and `paired-*` logs.

## Verification / reproduction

- New shared-slot budget regression: RED then GREEN (`cache-red.txt`, `cache-green.txt`).
- 23 Python/native tests pass, including permission combinations, producer instrumentation, diagnostics and asset checks.
- Complete generated native-hook ANGLE OpenGL/Vulkan matrices pass: actual main/extended/car producers, both quad diagonals, near clipping/subdivision, ordered texture hazards, same-valued writes, exact STORE/flare reads, projective pixel oracles, physical pages at rows 8/264, sidecar lifetime/bounds and complete affine VRAM handoff.
- Existing native OT checks and AArch64 compilation pass; production presenter and actual StoreImage consumer checks pass on both drivers.
- Fresh cross-build uses `switch/build/gpu-optimized-test`, devkitA64/libnx, version 0.2.5, tracked icon/splash sources, explicit native Python/Pillow. It does not replace the old diagnostic build, prior comparison NRO, release or packaged Switch data.

Use the environment/commands in `extended-performance-test.md`. Additional paired reproduction from the consolidated repository root:

```sh
python3 _build/evidence/gpu-optimized/paired_benchmark.py
# Fresh isolated target build, in the SDK MSYS shell:
make -C switch BUILD=build/gpu-optimized-test -j4 PYTHON=<verified-native-python>
```

Khronos references consulted before the shader change:
- GLSL ES 3.10 specification, sections 8.14/8.15: dynamically uniform control flow and shared-memory/execution synchronization: https://registry.khronos.org/OpenGL/specs/es/3.1/GLSL_ES_Specification_3.10.pdf
- https://registry.khronos.org/OpenGL-Refpages/es3.1/html/memoryBarrierShared.xhtml
- https://registry.khronos.org/OpenGL-Refpages/es3.1/html/barrier.xhtml (the specification's compute uniform-flow rule is authoritative; the abbreviated reference wording is misleading).
- https://registry.khronos.org/OpenGL-Refpages/es3.1/html/glMemoryBarrier.xhtml
- https://registry.khronos.org/OpenGL-Refpages/es3.1/html/glDispatchCompute.xhtml

## Hardware gate

Test only `dist/extended-geometry-gpu-optimized-test/DemolitionRacer.nro`, retaining the previous comparison and release. Use the same both-EXTENDED, BILINEAR, worker true, x4, DEBUG settings as the diagnostic OLED run, without changing an existing player settings file blindly. No game data or saves are bundled. Repeat the same circuit/camera with crowded and clear intervals, check corrected walls, pause/resume and normal exit, and compare the new per-launch log's exact read-wait/scanout and game-iteration windows. Stock clocks and native pacing remain mandatory. Target performance and target execution of this exact NRO remain unverified.
