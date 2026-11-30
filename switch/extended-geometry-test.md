# Extended geometry / perspective compatibility test

This local v0.2.5 test is not a release or a claim of new hardware validation.

## Fix and producer audit

- `platform.c` formerly rejected GPU and perspective whenever either car LOD or track distance was extended. The supplied solo-race log had `scope=eligible`, `platform=not-ready`, both geometry settings extended and `borrowed-texture=0`.
- Car LOD only changes the squared near-model threshold (1.21 = 10% radius). Both selected original models pass through `sub_800416E0`; no new polygon format or rendering order is introduced. Cars remain affine. The real model-dispatch fixture exercises far/near FT4 and GT4 packet production, exact scanout, STORE, feedback and full VRAM handoff; this does not simulate a complete damaged car or crowded race.
- `game_800B9374` previously sealed track depth collection **before** `track_draw_far`. That pass uses a separate bounded 4096-byte packet allocation. Merely lifting the settings gate would leave its packets untagged. The pass now attaches that nonoverlapping allocation to the same generation, then the combined OT is sealed after both producers finish. Original geometry, clipping, OT links, packet bytes, cursor restoration and GTE save/restore remain unchanged.
- The main arena resets the sidecar each frame. Both ranges share the same exact OT root and one-shot consumption. Each finished packet is bound to its complete words (including link) and projection FIFO depths. Reuse, altered packets, unsupported projections and exhausted hash probes cannot invent depths. Invalid extra-range registration or duplicate producer addresses invalidate that generation. Capacity exhaustion leaves affected packets affine and increments `probe_full`.
- Extension generation remains limited to a forward resident section, supported object dispatch, validated input and OT bounds, a 4096-byte packet budget, an extra speculative face charge, at most 96 objects and no subdivision in the extra far pass. No additional streaming/spawning was added. Nearby track quads/leaves retain their existing snapshot-before-FIFO-change correction.
- Demos, replays, split-screen, headless, unavailable GLES, unsupported rendering/observer state and exact affine VRAM handoff retain their safeguards. Unrecoverable ownership errors still stop rather than retry a partial draw on CPU.

No external graphics or SDK API changed. xport remains pinned at `5b304d489388d9e3ef2fb6e899f682920103d10b`; instrumentation is applied only to generated build copies.

## Reproducible host checks

Use a native GCC on PATH, an explicit Python with working Pillow, and native `DEVKITPRO=C:/devkitPro` for host scripts on Windows. Run from the repository root:

```sh
CC=C:/msys64/ucrt64/bin/gcc.exe "$PYTHON" -m unittest discover -s tests -p 'test_*.py' -v
bash run_native_ot_checks.sh
bash run_presenter_checks.sh "$ANGLE_DIR"
bash run_live_native_race_gpu_hooks.sh "$ANGLE_DIR"
```

The entry fixture compiles actual permission and controller code: four car/track combinations × NEAREST/BILINEAR × worker off/on × FIT/x2/x3/x4, plus mode/presenter exclusions. It also checks effective setting/reason diagnostics. The geometry fixture uses actual game GTE, packet producers and generated DrawOTag hooks, not invented packet-depth mocks for its near/far producer oracles.

TDD evidence: the new permission matrix failed at `switch_live_race_gpu_permitted()` with the old gate. The new real extended-pass FT4 fixture (`DRACER_QUAD_FIXTURE=40`) emitted geometry but failed its enhanced-job assertion before the arena/seal fix; it then passed an independent projective pixel oracle. The diagnostic test failed on missing `reason=ready` before logging was extended.

Verified locally: 21 Python tests; native OT run and AArch64 test compilation; presenter checks; ANGLE OpenGL and Vulkan full generated-hook/producer matrices. Across the two backends: 100 quad/model-dispatch runs (including 12 extended-distance and 8 untagged car-dispatch runs), 60 near subdivision cases, 14 wall cases, four diagonal cases, two sidecar lifetime/capacity cases, four textured-page parity cases, plus hazards/default ownership and fallback. STORE, texture feedback and full affine VRAM handoff were checked by the fixtures. Private disc data/captures were not used or bundled.

Build: clean native Switch SDK cross-build, followed by rebuild of the final diagnostics. ELF64 AArch64 and no unresolved symbols. Version remains 0.2.5. Package verification checks NRO0/ASET layout, NACP version, exact tracked-icon-derived JPEG, zero RomFS and byte-identical staging. Logs reside in `_build/evidence/` (local, not tracked).

## Switch acceptance matrix (not yet run)

Use the separately staged `extended-geometry-perspective-test/DemolitionRacer.nro`; do not overwrite the active released build. Use your existing legally prepared DATA and SAVE, without copying them into a public test package. Keep a backup of settings; restart after every edit. Set `LOG: DEBUG` and remove unsupported experimental keys (`ANISOTROPIC_FILTER`, `MSAA`, `TESSELLATION` are ignored, not released features).

Run the same solo circuit, camera and route for each row, first NEAREST and then BILINEAR:

| CAR_LOD | TRACK_DISTANCE | Check |
|---|---|---|
| STOCK | STOCK | Baseline near walls and corners |
| EXTENDED | STOCK | Detailed cars farther away; track correction stays active |
| STOCK | EXTENDED | Resident forward scenery emits; no missing/corrupt polygons |
| EXTENDED | EXTENDED | Both effects together; no renderer disable |

For each row check an initial grid, nearby oblique walls/quads, forward scenery, crowded cars/collisions, pause/resume and clean race exit. Keep upscale/worker constant for comparisons, then spot-check FIT/x2/x3/x4 and worker false/true. Repeat docked and handheld; separately check hot dock/undock and HOME/sleep. Compare demos/replay/split-screen for unchanged stock fallback. Applet or failed GLES must not be mistaken for a settings gate.

Expected solo log: `scope=eligible ... platform=ready reason=ready`, correct `car-lod`/`track-distance`, ownership-active line, nonzero `borrowed-texture` after exit, and nonzero matched/enhanced jobs where eligible track geometry was visible. Extended track must show emitted geometry on a supported circuit; zero extension bytes alone does not mean GPU failed. Inspect `bounds`, `probe_full`, `duplicate`, any stock handoff and the exact per-launch log. Report visual faults and cadence separately. Borrowed counts do not prove visible correction or stable FPS.

Unresolved: no execution of this exact NRO on Switch, no complete real-race capture replay for the new combinations, and no hardware cadence, crowded-car, every-circuit, docking or suspend acceptance. Historical OLED evidence does not transfer to this artifact as a new hardware run.
