# Private race startup trace test

Diagnostic only; not a release or a demonstrated startup/performance fix. No physics,
VSync, audio catch-up, shaders, interpolation, ownership lifetime, STORE semantics,
settings, version or public-release defaults were changed. Affine authoritative
VRAM and presentation-only perspective remain the existing implementation.

## Instrumentation

Fixed storage holds at most 48 backend CPU spans, with an explicit dropped count.
A successful open records 21 spans: five compile calls and five immediate compile
status calls, three link calls and three immediate link status calls, plus
capabilities/allocation, state capture, STORE setup, buffers/uniforms and state
restore. Shader roles distinguish raster compute, scanout vertex/fragment and
STORE vertex/fragment. STORE setup is inclusive of its compile/link spans; these
numbers are nested and must not be added together. Existing GL calls are wrapped,
not duplicated; there are no added GL queries, drains, fences or readbacks.

First-occurrence race marks cover scope, eligible OT, preflight completion, open
begin/end, seed attempt completion, ownership activation, first OT submission,
first scanout begin/end, presenter begin and accepted submission. The existing
final-submit profile callback also marks its first completion. FINAL_BEGIN,
ENV_END and OT_END are reserved enum values, not instrumented producer hooks in
this change; absent marks are omitted rather than fabricated. The acceptance
mark is taken at the actual successful presenter result in platform.c; the live
hook retains an idempotent fallback for the host presenter fixture.

A bounded DEBUG report is emitted once after first accepted presentation, or
once on backend-open/seed failure. It contains scope-relative marks and
backend-relative span starts/durations. These use separate clock origins: the
platform clock subtracts its launch tick, whereas backend timestamps use system
ticks directly. Do not subtract timestamps across those origins. All timings
are CPU elapsed, not GPU busy time or proof of visible pixels. Logging itself
happens after acceptance and can add diagnostic overhead to that transition.

A genuinely new scope resets the report and first marks; repeated scope(true)
does not clear the stock safety latch. Failed open does not claim GPU ownership.
Programs are still destroyed/recompiled per race: no speculative program cache,
parallel compilation, warmup or driver-cache changes are included.

## Verified host/build evidence

Raw evidence: `_build/evidence/stall-investigation/trace/` (local, not committed).

- `baseline-red.txt`: before implementation, the existing native fixture failed
  compilation on missing `live_race_startup_reported`, `RaceStartupTrace`,
  `race_gpu_mesa_startup_trace`, `live_race_startup` and `RACE_START_ACCEPTED`.
- `platform-red.txt`: added accepted-boundary regression failed before the
  platform marker was implemented.
- `host-tests.txt`: 30 Python/native host tests pass, including bounded overflow,
  valid zero timestamps, first-mark preservation and reset.
- `hooks-green.txt`: full `run_live_native_race_gpu_hooks.sh` matrix passes on
  ANGLE OpenGL and Vulkan. Covers exact VRAM/STORE/handoff, both race pages,
  texture hazards, perspective wall/diagonal and actual quad/car/near producers,
  sidecar lifetime and performance windows. Startup assertions require exactly
  five compile/status pairs, three link/status pairs, all five shader roles,
  21 spans with no drops, mark order, repeated-race reset and failed-open recovery.
- `native-ot.txt`, `presenter.txt`: native OT and presenter checks pass.
- `switch-clean.txt`, `switch-build.txt`: isolated clean devkitA64 build in
  `switch/build-race-stall-trace-test`; previous build trees untouched.
- `artifact-verification.json`, `elf-header.txt`, `elf-unresolved.txt`,
  `verify_artifact.py`: AArch64 ELF, zero unresolved symbols, NRO0/ASET,
  byte-identical generated icon/NACP, zero RomFS, diagnostic strings and staged
  NRO equality. 852 pre-existing protected files match their earlier manifest,
  including previous packages, private data, settings, logs and TODO.

Tooling blockers encountered and resolved: host script needs explicit
`DEVKITPRO=C:/devkitPro` for headers. PATH persists across terminal calls;
re-resolving `python` after an earlier GCC PATH change selected UCRT Python without
Pillow. Final Python tests/artwork use the literal verified Hermes venv Python,
not PATH discovery. Initial failed attempts are not counted as passing tests.
Native compiler: `C:/msys64/ucrt64/bin/gcc.exe`. ANGLE:
`C:/Users/An2Kin/AppData/Local/hermes/tools/chromium-1208/chrome-win64`.

## Artifact and remaining hardware gate

`dist/race-stall-trace-test/DemolitionRacer.nro`

SHA-256: `c6ef40cf8de1a971701c2d29394ba3e3d994fc34385ca5d312f6f262cc163770`

Use this NRO only in the private existing SD layout; replace only the NRO for a
run and retain DATA, SAVE and settings. Use existing LOG DEBUG settings to obtain
the new report; this task does not edit settings. In one launch, cold-start the
same eligible solo race, exit normally, then enter it again with identical
settings. Send the dated log with the two `Race startup scope-id=` report sets,
and visible-black/countdown/audio timing observations. No Switch hardware run,
60-display stability claim, shader-bottleneck measurement or stall fix is claimed
by host tests or cross-linking. If post-open residual remains large, elapsed-field
and audio catch-up attribution is still a separate, unimplemented measurement.
