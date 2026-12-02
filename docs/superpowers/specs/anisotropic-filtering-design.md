# Presentation-only hardware anisotropic filtering

Status: proposed design, pending approval. Based on AUDIT.md at stable checkpoint 812eb5c10c328c5590ed0abeeee84f7b55f9a6e3.

## Selected approach
The user selected anisotropic filtering first. Retain ordered compute and use normalized decoded mipmapped color textures sampled with textureGrad. Do not add MSAA, tessellation, replace the graphics API or revive the old CPU shadow renderer.

## Delivery stages
1. Separate synthetic capability and visual probe using the game's GLES context recipe, with no game assets and no replacement of the stable NRO. Verify current-context AF advertisement and limit, actual compute sampler compilation and oblique-texture filtering. Compare original canonical VRAM, STORE and handoff bytes. Desktop results do not establish Switch support.
2. Only after the probe passes target gates, integrate bounded presentation-only AF for validated opaque track texture regions. Establish logical texture boundaries from actual evidence; if safe atlas boundaries cannot be established, retain the stable sampling for those packets. Cars, HUD and unsafe feedback/transparency/texture-window cases remain unchanged.

## Resource and correctness contract
Decode palette indices into colors on GPU before mip generation. Keep categorical transparent/STP behavior outside color filtering. Bound decoded image count, bytes and rebuild work; establish numeric caps from probe measurements before integration. Invalidate dependent texture and CLUT epochs on every committed relevant write, including same-valued writes, uploads, copies, fills, reseeding and context/scope changes. Preserve original OT order and authoritative affine packed VRAM. Enhancement resources never supply guest STORE bytes or texture feedback. Handle barriers, shared GL state restoration and teardown explicitly.

## Settings
Wire the existing ANISOTROPIC_FILTER key only when the actual path is implemented and validated. Clamp to the runtime maximum; log requested/effective ratio and fallback reason. OFF preserves the current sampling. ON also introduces the required decoded-color mip filtering, which must be documented. Preserve the user's settings file and existing defaults unless separately approved. Unsupported or unsafe cases retain stable rendering rather than stale enhancement. MSAA and TESSELLATION remain OFF/ignored.

## Acceptance
Require unchanged full canonical VRAM, fresh full STORE publication and handoff; nonzero genuine oblique-texture AF effect at 1:1 presentation; correct palette/source updates and conservative atlas/window fallback; bounded allocation and diagnostics; logging-off behavior; repeated race, exit, context and ownership lifecycle tests. Test desktop ANGLE independently from actual Switch execution. Compare matched stock-clock hardware performance and audio continuity; do not promise an FPS gain.

## Tracking and preservation
Create an empty checkpoint before code edits. Use one specialist at a time and local explicit-path source/test/docs commits. Fully preserve DATA, DISC, SAVE, pack, dist, existing build outputs, dated logs, TODO and user settings. Isolate runner outputs or restore protected generic outputs byte-for-byte. No push, tag or release without new authorization.
