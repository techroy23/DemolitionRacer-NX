# Extended geometry performance investigation

Historical diagnostic baseline and environment reference. Statements below that no optimization was yet justified apply to that initial diagnostic stage. Follow-up shared-cache work is in `extended-gpu-optimized-test.md`; the latest OLED analysis and display-store v2 experiment are in `extended-gpu-optimized-v2-test.md`. Each candidate uses a distinct staging directory; none replaces a release.

## Attempt log / evidence

No gameplay or rendering optimization is justified yet. Preserve all prior compatibility changes and the owner's TODO edits. No failed fixes attempted.

Hardware input: `C:/Users/An2Kin/Desktop/DRACER/DemolitionRacer_2026-11-30_20-01-04.log`, both EXTENDED, BILINEAR x4 handheld. Owner reports perspective corrected and crowded-scene slowdown. Prior aggregate counters do not prove GPU occupancy. Scene profile includes physics and scene work through `game_800B3810`, but ends before pacing and before the final `sub_80039A10()` / submission; submitted frames are not simulation iterations. Zero contacts in early slow windows rejects collision response as a sufficient explanation.

Ranked falsifiable hypotheses:
1. Scene CPU work (physics/car generation, track stream/generation) grows with crowded geometry. Prediction: per-window physics/cars/track buckets rise with scene time, without matching submission/read wait growth.
2. Sidecar recording/reset or native OT preflight consumes CPU. Prediction: actual producer benchmark with collection on is materially slower; hardware reset/preflight costs rise in slow windows. Hash occupancy cannot be deduced from totals; bounded zero probe-full is not proof of low cost.
3. GPU queue backpressure during uploads/dispatch or exact STORE readback. Prediction: CPU upload/dispatch or STORE read wait grows with job count while producer time does not. These are CPU elapsed times, not GPU execution time or utilization.
4. Presenter/scanout synchronization or streaming, not contact response. Prediction: presenter/scanout or track stream cost spikes with the slow window. Do not add glFinish or change settings/cadence to diagnose.

The test artifact is diagnostic, not a demonstrated hardware performance fix. Host synthetic fixtures execute actual game producers; they are not captures of the owner's crowded race. Retain exact VRAM, readbacks, packet order, perspective sidecar lifetime, game cadence and graphics settings.

## Results and decision

- No performance fix attempted: neither the old log nor the host fixtures establishes the crowded OLED scene's cause. STORE/queue synchronization is now the leading measurement target, followed by scene/car CPU work, then sidecar/preflight and presenter costs. This is a ranked hypothesis, not confirmed hardware causality.
- Actual producer benchmark: 10,000 main-track, extra-track and car-model dispatches with collection off/on. Main/extra production including per-frame sidecar clear was roughly 8–10 microseconds on this host; cars correctly added no track tags. This deliberately tiny fixture overweights the per-arena clear and is not a crowded-race reproduction.
- Actual sidecar/native-OT benchmark: 500 repetitions at 32/256/2048 synthetic tagged triangles. At 2048 packets the OpenGL run measured 21.265 us clear, 22.739 us record, 244.650 us affine preflight and 331.023 us tagged preflight, averaged per repetition. These x86 measurements do not exclude an ARM cost problem.
- Synthetic repeated **actual-producer FT4** benchmark: 20 frames at 32/128/512 quads, scanout each frame, with/without the normal exact 16x16 STORE. At 512 quads, STORE CPU wait averaged 11.627 ms (ANGLE OpenGL) and 140.532 ms (ANGLE Vulkan). The no-STORE runs only measure asynchronous CPU acceptance, not completed GPU throughput. Repetition creates deliberate overdraw; it is not the owner's scene or target Mesa implementation. This demonstrates why dispatch-submit totals cannot rule out synchronization, not that these are Switch timings.
- The sidecar's full packet copy/memcmp and bounded hash remain unchanged. The dual arenas, packet order, batches/capacity, readback rectangle/cadence, affine authoritative VRAM, projective display sidecar, settings and simulation cadence remain unchanged. No new GL command, fence, glFinish, timer-query extension or external graphics/SDK API was added.

## Diagnostic fields

Two extra aggregate lines appear alongside the existing roughly two-second DEBUG race profile, plus a residual snapshot on GPU shutdown. Each CPU phase is `total-microseconds/calls/max-microseconds`:

- `physics`: existing scene-start calls through `8009564C` (or arena equivalent).
- `scene_misc`: subsequent scene work before track streaming.
- `stream`: original `800B8DB8` stream call; `track`: `800B9374`, including main/extra producers and sidecar recording.
- `cars`: complete `80017C9C` car loop, including both selected model paths. It is nested in `scene_tail` (dispatch slots through `800A9A68`); do not add them together.
- `effects`: `800BC0B4` particle pass and original no-op `800BB558`.
- `sidecar_clear`, `preflight`, `ot_submit`, `scanout`, `present`: CPU elapsed around exact named operations. `present` includes any presenter/swap wait.
- `final_submit`: original `sub_800200E0` / `sub_80039934` / `sub_80039A10` work **after** the old pacing profile. Its sample appears in the next aggregate snapshot (one-iteration boundary offset); it is not included in the old scene average.

`Race GPU CPU window` reports deltas for jobs/dispatches/capacity/hazards, state capture/restore, scheduling, buffer uploads, dispatch/barrier submission, exact STORE draw/read-wait/restore and scanout. These nested CPU durations are not additive and are **not GPU execution times or occupancy**. There is no deliberate queue drain; the original game-required STORE is the sync point being measured. Very short calls may round to zero microseconds. No per-polygon clocks or per-frame log output were added.

## Verification and reproduction

Evidence is local under `_build/evidence/perf-*`. The profiling-window native regression was written first and failed because the instrumentation header was absent, then passed its sums/call counts/maxima/reset checks. All 22 Python tests pass with native GCC; ANGLE OpenGL and Vulkan generated-hook matrices pass, including actual extended producers, projective pixel oracles, exact STORE, texture feedback, sidecar lifetime/bounds/capacity and complete affine VRAM handoff. Existing permission checks cover both car/track settings, filtering, worker and upscale combinations. Native OT checks (plus AArch64 test compilation) and presenter checks pass. Final source cross-build was cleaned and rebuilt using SDK MSYS, native DEVKITPRO and explicit Python/Pillow; proper icon/splash are regenerated from tracked artwork. ELF is AArch64 with no undefined symbols. NRO/ASET/NACP/icon/RomFS and staging verification are separate from hardware acceptance.

Host environment used `C:/msys64/ucrt64/bin/gcc.exe`, Python `C:/Users/An2Kin/AppData/Local/hermes/installs/c6378865d30d00d3/environments/ca0712c3137146b2bd391e45804dff4d/venv/Scripts/python.exe`, ANGLE `C:/Users/An2Kin/AppData/Local/hermes/tools/chromium-1208/chrome-win64`, and `DEVKITPRO=C:/devkitPro`. Set native GCC first on PATH, but pass that explicit Python: UCRT Python lacks Pillow. Chromium-1248's DLL exports did not link; 1208 works on both backends. Initial SDK-shell `python` discovery failed; using the explicit interpreter completed the clean build. The benchmark's initial fixture-state reuse assertion was fixed by resetting synthetic DRAM between fixture kinds, not by altering production code.

```sh
# From the repository root with the above PATH/PYTHON/DEVKITPRO:
DRACER_PRODUCER_BENCH=1 bash run_live_native_race_gpu_hooks.sh "$ANGLE_DIR"
DRACER_ANGLE_BACKEND=0x3450 ./_build/test_perspective_producer.exe --producer-bench
CC=C:/msys64/ucrt64/bin/gcc.exe "$PYTHON" -m unittest discover -s tests -p 'test_*.py' -v
bash run_native_ot_checks.sh
bash run_presenter_checks.sh "$ANGLE_DIR"
bash run_live_native_race_gpu_hooks.sh "$ANGLE_DIR"
```

## OLED retest required

Use only the separately staged `extended-geometry-performance-test/DemolitionRacer.nro`. Keep the previous comparison NRO and active release. The supplied local test settings select both EXTENDED, BILINEAR, worker true, x4 and DEBUG to match the reported case; do not replace an existing player settings file without a backup. Keep legally prepared DATA and SAVE private and external; neither is bundled. This remains version 0.2.5, not a release.

In the same handheld solo circuit/camera, keep the crowded grid/cars visible for at least 20 seconds, then drive clear for at least 20 seconds, and exit normally. Also check corrected oblique walls, pause/resume and clean race exit. Send the **new exact per-launch log** plus the crowded/clear timestamps and any visual changes. The new cost lines should distinguish car/track CPU work from OT preparation, state/upload/dispatch backpressure, STORE read wait and presentation. If read wait dominates, next work must preserve exact readback semantics while tracing the queue; do not remove, postpone or reduce game-visible STORE calls merely to improve a counter. Hardware performance improvement and this exact NRO's hardware execution remain unverified.
