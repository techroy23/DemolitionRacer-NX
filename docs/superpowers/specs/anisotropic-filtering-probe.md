# Presentation-only hardware anisotropic filtering

Status: stage-2 policy A approved by the user; front-loaded base-only effect and real-material categorical qualification precede renderer integration. Probe capability gate is DONE. Original mip-backed probe evidence is retained.

## Selected approach
The user selected anisotropic filtering first. Retain ordered compute. Stage 1 used decoded mipmapped color textures; approved stage-2 policy A uses the full periodic PS1 256x256 color address domain, textureGrad, BASE_LEVEL=MAX_LEVEL=0 and LINEAR non-mip min/mag, with an AF1 control and runtime-max clamp. No mips, manual taps, final-screen substitute, MSAA, tessellation, API replacement or CPU shadow raster.

## Delivery stages
1. Separate synthetic capability and visual probe using the game's GLES context recipe, with no game assets and no replacement of the stable NRO. Verify current-context AF advertisement and limit, actual compute sampler compilation and oblique-texture filtering. Compare original canonical VRAM, STORE and handoff bytes. Desktop results do not establish Switch support.
2. After the completed target probe, front-load base-only AF-vs-AF1 effect using existing host shaders on both available ANGLE backends, and full-current-domain opacity of known original track material keys in private capture evidence. If every available base-only route has no effect or all known real-material domains reject, STOP with the counterexample: no dead renderer path/NRO, no automatic policy B. Otherwise integrate only fully validated opaque track producer/depth packets, zero window and safe ordered feedback. Artist atlas bleeding is an acknowledged policy risk; neither guessed asset bounds nor tap-radius assumptions are used. Cars/HUD remain unchanged.

## Resource and correctness contract
GPU-decode palette indices through the current CLUT into normalized base colors. Entire current address domain must be zero/STP-free by GPU validity reduction; no CPU readback/drain. One 256x256 RGBA8 image <=262,144 payload bytes plus <=16 validity bytes; one rebuild/accepted OT, no eviction loop, <=65,536 decoded texels. CPU conservatively dirties on all potential source/CLUT write overlap including same-valued primitives/fills/copies/uploads; seed/scope/handoff/context changes reset validity. Preserve original order/triangulation, affine packed VRAM, full fresh STORE and feedback. Enhancement colors never supply guest reads. Save/restore all touched GL bindings, preserve pending JOB/INPUT storage and startup program-cache ownership.

## Settings
Wire the existing ANISOTROPIC_FILTER only when the actual path passes gates. Preserve YAML/defaults/OFF current perspective scanout and all canonical bytes. Log requested/clamped support separately from applied jobs/pixels and bounded fallback counts; no applied x16 claim at zero coverage. ON is base-only decoded-color LINEAR hardware AF, not mip filtering. LOG false produces no file or new dump; MSAA/TESSELLATION stay ignored. If local gates pass, isolate an explicitly experimental clean Switch candidate at dist/track-af-base-test (NRO+README only), with source/package identity and pending hardware effect/coverage/lifecycle documented.

## Acceptance
Require unchanged full canonical VRAM, fresh full STORE publication and handoff; nonzero genuine oblique-texture AF effect at 1:1 presentation; correct palette/source updates and conservative atlas/window fallback; bounded allocation and diagnostics; logging-off behavior; repeated race, exit, context and ownership lifecycle tests. Test desktop ANGLE independently from actual Switch execution. Compare matched stock-clock hardware performance and audio continuity; do not promise an FPS gain.

## Tracking and preservation
Create an empty checkpoint before code edits. Use one specialist at a time and local explicit-path source/test/docs commits. Fully preserve DATA, DISC, SAVE, pack, dist, existing build outputs, dated logs, TODO and user settings. Isolate runner outputs or restore protected generic outputs byte-for-byte. No push, tag or release without new authorization.