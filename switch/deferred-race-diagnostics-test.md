# Deferred race diagnostics — hardware experiment

**Not a stutter fix claim or release.** This diagnostic changes reporting, not the renderer or game cadence.

## Install and compare

- Candidate: `dist/deferred-race-diagnostics-test/DemolitionRacer.nro`.
- SHA-256: `b33b9070a6173ead4df13cc3806260d1472264b630d6accb3a59428b5bcb925f`.
- Source: `acc64b01b0b14764e3e8f9f1ed1d7bf2eefdc429`, following empty checkpoint `aa9a807` and accepted baseline `b9c1290`. Version remains 0.2.5; distinguish builds by checksum.
- Back up the current NRO, then **replace only the NRO** in the existing SD installation. Keep `DATA/`, `DISC/`, `SAVE/`, existing settings and logs. No settings file or retail data is bundled with this test.
- For the discriminating run, retain the previous graphics/audio settings and `LOG: DEBUG`. Do not compare DEBUG against INFO/OFF as the main experiment: those also disable API timing.
- On the same OLED mode/power state, track/car/camera and approximate input route, run two consecutive solo races in one launch, about 2–3 minutes each. Return fully to menus after each race and wait for export before launching the next. The exit/menu pause may be substantial: that is the intentionally relocated logging work. Exit normally and send the new dated `DemolitionRacer_*.log` plus observations about periodic in-race hitches, audio and race starts. Retain the old `09-30-39` log.
- Compare with the previous cache test NRO under the same conditions if practical. Confirm the black-screen improvement remains. Separately test a normal quit/exit chord, pause/resume and dock/undock fallback; do not mix those events into the steady-race comparison.

## What changed

Existing iteration/collision, CPU-phase, GPU workload/STORE/counter deltas and per-API aggregates/first 32 >=1-ms slow events are copied into fixed RAM snapshots. Formatting and per-line log writes/flushes move to **after race display exit and GPU close**. Startup-span and perspective-coverage summaries are also deferred. Per-API clocks, thresholds, counters and resets remain; no new GL calls, waits, resources, queue ordering, guest STORE semantics, VBlank, audio, simulation or perspective changes.

Per race there are 256 ordinary iteration samples plus a reserved iteration-exit tail, and 256 ordinary backend samples plus a reserved GPU-close tail. The display-exit backend sample may contain stock/post-close CPU work separately from the GPU-close tail. Queues reset on actual race entry, not menu time. The principal arrays occupy 24,672 and 3,012,040 bytes respectively on this AArch64 build; small fixed startup/coverage snapshots are additional. No heap allocation or growing text buffer is used for reporting.

Beyond capacity, subsequent ordinary snapshots are dropped and `dropped=` increments; counters still reset at every normal reporting boundary, and reserved tails survive. API slow-event `overflow=` still means later slow events beyond the first 32 in that window; it is separate from dropped windows. Nonzero drop counts mean the exported windows are incomplete and cannot be reconciled as a complete lifetime. Keep the hardware runs short enough to avoid this.

## Read the log correctly

**Outer `[... ms]` timestamps are export time, NOT gameplay event time.** Original `sample-us=` and `wall-start-us=/wall-end-us=` use the application's existing clock (active clock under resume mode). Backend scope IDs and API sequences/generations retain their original meaning. Child API/CPU lines belong to the preceding deferred-window header. API slow events retain their original sequence/metadata and elapsed duration, not a newly invented individual wall timestamp. Startup backend offsets use their separate existing backend epoch.

`window-us` preserves the old sampled denominator. The new continuous wall interval carries the preceding sample endpoint forward, so capture overhead/iteration gaps are not silently omitted; submission/iteration counts remain distinct from visible FPS. Profile and GPU sample endpoints can differ by the bounded CPU capture work between them. GPU-close tails can precede later stock samples in time: use `sample-us`, not textual export order, for joins.

`capture-us/capture-max-us` report CPU snapshot/reset work for each principal queue; they do not measure existing per-API clock overhead, startup/coverage copying, or GPU execution. `export-us` includes preceding export lines, not its own final write. Essential existing error, fallback, ownership-open/close, backend setup and platform lifecycle messages remain immediate; this is not a completely I/O-free game. `LOG: false` still creates no diagnostic file. Hard termination before export loses RAM records; a write failure closes the log and reports to stderr, without retrying I/O during play.

## Verified locally; hardware gates remain

32 host Python tests; full generated-hook OpenGL/Vulkan matrices including 218 launches with the existing private replay; program-cache/API snapshot checks on both drivers; presenter/native-OT checks; 34 full-byte differential cases against baseline 9315836 (VRAM, sidecar, scanout, STORE and handoff) all pass. Clean devkitA64 build, AArch64/no unresolved symbols, package byte parity, metadata/icon and zero RomFS are verified separately. Private replay bytes are not shipped.

Only an actual run of this exact candidate can establish whether periodic logging-associated hitches shrink, whether STORE/draw stalls persist, and whether startup/audio/resume/fallback behavior remains acceptable. It does not establish GPU utilization, a texture-reuse cause, a visible refresh lock, or release readiness.
