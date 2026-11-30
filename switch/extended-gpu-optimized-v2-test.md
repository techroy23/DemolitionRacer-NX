# Ordered-tile display-store test v2 (0.2.5, not a release)

## OLED evidence and limits

Input: `DemolitionRacer_2026-11-30_21-19-06.log`, compared with `20-47-10`. Effective both EXTENDED, BILINEAR, x4, worker true, handheld; GPU ownership stayed active, sidecar errors stayed zero and race-end handoff/shutdown were normal. The prior shared command cache helped but did not eliminate drops. Recomputed complete GPU-window totals give 16,519,291 us / 1,185 reads = **13.9403 ms/read**, versus 34,383,482 us / 1,375 reads = **25.0062 ms/read** previously. These exact recomputed totals supersede the earlier approximate 13.92 figure; unmatched runs do not establish a causal speedup.

The reproducible analysis is outside tracked outputs: `_build/evidence/gpu-optimized-v2/analyze_oled.py`, `oled-phase-summary.json` and `.txt`. It associates each profile with its phase/GPU window, excludes startup (<10 iterations) and shutdown residual from cadence groups, and separately totals all exact read-wait snapshots. Windows are not frame/scene matched between logs; do not turn these observations into an exact causal speedup.

| New-run group | windows | median iterations/s | jobs/iteration | STORE wait ms/iteration | cars ms/iteration | stream ms/iteration |
|---|---:|---:|---:|---:|---:|---:|
| below 25 iterations/s | 14 | 21.69 | 2131 | 14.79 | 0.875 | 0.029 |
| at least 29 iterations/s | 61 | 30.17 | 1481 | 0 | 0.656 | 0.030 |

At 44,506 ms the worst window has 38 iterations/2.001766 s: track 10.558 ms/iteration, cars 1.011, physics 1.655, preflight 2.143, OT submit 4.560, final submit 7.542. These are **nested**, not an additive frame breakdown. STORE wait is 643,610 us/38 reads = 16.94 ms/read. Fast windows can still have about 2090 jobs/iteration (77,129 ms): job count alone is insufficient. Jobs are lowered raster commands, not asset/poly counts. Streaming and car CPU work do not account for the residual slowdown alone. A required exact read exposes preceding queue work; this is not a measurement of GPU busy percentage or the transfer cost of 512 bytes alone. `final_submit` has the documented one-iteration boundary offset.

## Single optimization attempt

Inspection found that authoritative packed VRAM **already** persists in each lane's register across ordered jobs, with one final packed-word store. Reimplementing that would save nothing. However both display halfwords still performed a global SSBO store for every committed pixel/job, including clears from stock writes.

V2 retains the latest two display values in per-invocation registers and a two-bit dirty mask, then writes each dirty display pixel once at tile completion. It needs no initial display load. Transparent texels, mask rejection and coverage misses do not mark dirty; committed stock writes, including equal-valued writes, do mark dirty and clear an old projective override. Serial paths retain immediate display writes. No larger cache/capacity, CPU tile-mask generation, texture sampling simplification or speculative read caching was added.

Safety argument:

- The existing tile mapping assigns both halves of each authoritative packed word to exactly one invocation. No atomic or separate halfword VRAM writes were introduced.
- Display overrides are write-only throughout raster batches and never used by texture/CLUT sampling or blending. Deferral is only within one dispatch, not across an externally observable endpoint.
- Existing self-feedback rejection and packed-word-rounded RAW/WAR batch splitting remain unchanged, including wrapped texture/CLUT pages and non-neighbor hazards. Authoritative VRAM still supplies feedback.
- Existing `glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT)` follows every tiled dispatch and each serial dispatch. All dirty display stores occur before that dispatch ends. Shared command-slot barriers are unchanged.
- Affine full VRAM, STORE/read timing and rectangle, masks, blend/dither/CLUT, packet order, projective sampling, corrected display, same-value overwrite, geometry/settings, game cadence and clocks remain unchanged. There is no stale/skipped/delayed game-visible read or new queue drain.

Official Khronos references read before editing:
- https://registry.khronos.org/OpenGL-Refpages/es3.1/html/glMemoryBarrier.xhtml
- https://registry.khronos.org/OpenGL-Refpages/es3.1/html/memoryBarrierBuffer.xhtml

## Verification and paired host timing

The display-store work-budget test was written first and failed on the preserved current shared-cache shader, then passed on v2. It is structural, not timing proof. Native actual-producer tests additionally exercise three ordered writes to the even half of a packed word with last-committed/same-value semantics, while a transparent write preserves its odd neighbor's earlier corrected override. The existing mode-0 serial same-value transfer check remains separate. Full affine handoff and feedback still pass.

Paired baseline is **the exact preserved shared-cache shader from this task's start**, not HEAD (HEAD lacks the previous optimization). Three alternating-order pairs per ANGLE backend, 20 frames each, actual generated FT4 producer, unequal depths, scanout each frame, 32/128/512 quads and both original exact-STORE modes. Every complete 1,048,576-byte authoritative VRAM plus 307,200-byte projective scanout dump matches across variants, both backends and repetitions. Output dumps/handoff are outside timing. No-STORE rows measure CPU acceptance only, not completed GPU throughput.

| ANGLE backend | quads/frame | baseline elapsed ms | v2 elapsed ms | baseline STORE-wait ms | v2 STORE-wait ms |
|---|---:|---:|---:|---:|---:|
| OpenGL | 32 | 27.678 | 29.417 | 8.119 | 8.897 |
| OpenGL | 128 | 42.825 | 43.538 | 22.383 | 22.456 |
| OpenGL | 512 | 107.814 | 104.224 | 77.112 | 73.887 |
| Vulkan | 32 | 104.810 | 24.456 | 91.420 | 11.430 |
| Vulkan | 128 | 367.026 | 37.752 | 350.457 | 23.488 |
| Vulkan | 512 | 1411.772 | 121.768 | 1383.865 | 91.113 |

These are totals for 20 synthetic frames on GTX 1650 / Chromium-1208 ANGLE, **not Switch timing or FPS**. OpenGL is 6.3%/1.7% slower at the smaller sizes, with a modest 3.3% stress improvement. Vulkan shows a large, repeatable benefit (76.7–91.4%) consistent with eliminating repeated global display writes; this does not predict the size or even existence of a Mesa/Nouveau hardware gain. No other candidate was layered on top.

24 Python/native tests pass. Full actual generated-hook OpenGL/Vulkan matrices pass, including producers/near clipping/diagonals, packed-halfword RAW/WAR, texture/mask/blend parity, projective oracles, STORE, physical pages 8/264, sidecar lifetime/bounds and full VRAM handoff. Native OT execution plus AArch64 compilation and presenter/actual StoreImage consumer tests pass. An initial matrix compile inherited a wrong SDK include path; explicitly exporting `DEVKITPRO=C:/devkitPro` fixed the environment, without a source workaround. Standard serial-LTO warnings are informational.

Reproduction from this checkout with the exact native Python/ANGLE/GCC environment in `extended-performance-test.md`:

```sh
python _build/evidence/gpu-optimized-v2/analyze_oled.py
python _build/evidence/gpu-optimized-v2/paired_benchmark.py
# SDK MSYS shell, native DEVKITPRO and Python/Pillow explicitly set:
make -C switch BUILD=build/gpu-optimized-v2-test -j4 PYTHON=<verified-native-python>
```

## Artifact and hardware gate

Only `dist/extended-geometry-gpu-optimized-v2-test/DemolitionRacer.nro` is the new candidate. The separate README/checksum identify the exact binary. Version 0.2.5, tracked icon/splash, no RomFS/game data/saves/settings. AArch64 ELF has no undefined symbols. Prior comparisons, benchmarks, release files, user's TODO, settings and xport pin remain untouched. No commit/tag/push/release.

Keep stock clocks/pacing and the identical both-EXTENDED, BILINEAR, worker true, x4, DEBUG configuration. Repeat the same solo circuit/camera with crowded/clear intervals, check corrected walls, pause/resume and normal exit. Return the new per-launch log and timestamped drops. **This exact v2 NRO has not been executed on Switch; target performance and visuals remain pending.** If drops remain, the next targeted evidence is a real crowded-window ordered job/coverage trace (or delayed GPU timer scopes where supported), distinguishing pixel overdraw/read dependencies from car/asset counts; do not weaken reads or guess at larger capacities.
