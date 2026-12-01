# Race startup cache test (local, not a release)

## Scope

Retain only the raster compute program in two fixed affine/perspective slots,
keyed by presenter generation, EGL display/context and immutable generated source
identity. Prepare the shipped perspective variant after splash submission and
**after its original deadline is established**. No race ownership, seed, buffers,
dispatch, guest polling or audio starts during preparation. Compilation remains
blocking; this is not asynchronous loading or a responsiveness guarantee.

Acquire only after the existing complete eligible-OT preflight. Each race retains
fresh buffers, seed, zero overrides, counters and scheduler; reset persisted
`batchConfiguration` under saved state. Preparation failure latches per key;
new generations can recover. Presenter close releases using stored generation
before unbinding, including readiness-loss/failure paths. Foreign-current cleanup
forgets names without deleting them; outstanding borrows reject destruction.

DEBUG enables fixed-ID CPU API count/sum/max statistics and at most 32 slow events
per reporting window (1 ms threshold, overflow counted). Scanout sequence,
generation, dimensions, resize flag and STORE delta accompany slow events.
STORE capture/prepare/draw/read/error/restore scopes are separate; STORE events
identify the last scanout sequence and completed reads since it, with their own
rectangle dimensions. Reporting uses
existing profile/exit boundaries. No new GL query, fence, readback, forced wait,
texture rotation or pacing change. The existing exceptional handoff is unchanged.

## Verification

Evidence: `_build/evidence/sequential-fps-investigation/persona4-*`.
Executable RED failures covered repeated-race raster relink, missing teardown
hook, absent splash preparation, absent API reporting and leaked capability error;
GREEN follows each. Additional real-driver spies cover uniform/variant reset,
compile/link/location/seed failures, bounded retry, borrow guard, foreign contexts,
recycled generations, full seed/STORE/handoff and zero fresh overrides. Fake-clock
splash tests cover short/long preparation, software/headless, generation zero and
quit outside link. Disabled diagnostics take no per-API clocks.

Both ANGLE OpenGL and Vulkan: full generated native-hook producer/near-plane,
page-origin, STORE, sidecar, hazard, handoff and private capture/prefix matrices;
presenter and cache fixtures; native OT host execution/AArch64 compilation.
31 Python host tests pass. Offline differential probes compare every authoritative
VRAM, full override buffer, scanout, STORE and handoff byte against `9315836`:
34 paired cases pass (32 emit pixel streams; two are CPU-only sidecar tests).
Those extra probe readbacks exist only in generated offline test copies.
A clean distinct Switch build passes; artifact structure, metadata, empty RomFS,
no unresolved symbols and packaged-byte equality are checked separately.

## One hardware test

Use `dist/race-startup-cache-test/DemolitionRacer.nro`. Copy **only the NRO** to the
existing SD game folder; preserve DATA, SAVE and personal settings. The adjacent
sample uses DEBUG, original requested graphics settings and overlay off; use it
only after backing up personal settings. Unsupported settings remain ignored,
not newly implemented.

Cold boot with video from splash through first playable race; complete the same
solo race twice without exiting. Send the new dated DEBUG log and note visible
blackout/countdown, sound, and first/second race differences. Expect splash prepare
and `compute-cache hit` at both race acquisitions, without raster relinks.
Then verify HOME/sleep/exit around splash and hot dock/undock. Context rebuilds may
still cold-link at eligible acquisition. Required fresh flare STORE is unchanged.

No hardware run occurred here. Visible transition improvement, catch-up/audio,
HOME/sleep/docking safety and steady cadence remain hardware gates. This targets
startup; scanout timing is diagnostic, **not a stable-60 or runtime-stall fix**.
