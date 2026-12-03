# Track Anisotropic Filtering Integration Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking. One specialist, no children or new worktree.

**Goal:** Enable genuine hardware AF only for proved opaque track images, keeping canonical gameplay rendering unchanged.

**Architecture:** Retain ordered compute, original triangles and the presentation-only color override. CPU validates packet/material identity and conservatively invalidates one decoded-image cache; GPU decodes current indexed colors, validates opacity, builds complete mips and samples continuous projective UV with textureGrad. **Real-game logical boundaries/addressing are not yet proved: Task 1 blocks Tasks 2–4; all-fallback is not feature completion.**

**Tech Stack:** C, GLSL ES 3.10, current EGL/GLES Mesa backend, existing ANGLE/native-OT fixtures and devkitA64/libnx.

**Spec:** `docs/superpowers/specs/anisotropic-filtering-probe.md` (stage 2); approved probe plan `docs/superpowers/plans/anisotropic-filtering-probe.md`. Source/line evidence and open questions: `_build/evidence/track-af-integration/PLAN-EVIDENCE.md` at `cd7a47d`.

## Global Constraints

- Sole checkout `C:/Users/An2Kin/Desktop/DRACER`; local explicit-path commits only. No push/tag/release. This delivery is documentation only; **approval required before production code or a new NRO**, then the required empty checkpoint before code.
- Preserve DATA, DISC, SAVE, pack, dist, original_build, existing outputs/logs, TODO and the user's settings/defaults. Isolate future test/build outputs or restore generic outputs byte-exactly. Update root `subplan.md` per meaningful step.
- Switch AF16 capability gate is DONE: reuse `dist/anisotropic-filter-probe-reviewed/AFProbe_2026-12-02_19-39-58_00.log`. Do not repeat the probe or the unrelated 43-test suite.
- Canonical affine packed VRAM, fresh full 512-byte guest STORE, feedback, handoff/failure latch, original OT ordering/diagonals, mask/STP/alpha semantics remain unchanged. Never feed enhanced colors back.
- No cars/HUD AF, MSAA, tessellation, API rewrite, stock CPU raster duplication, per-packet readback or GPU drains. Preserve perspective defaults, 30 updates/60 submissions, timing/gameplay, scanout cache and diagnostics/export fixes.

## Review Focus

- Atlas ambiguity/wrap/window: image ownership and addressing must be proved, never inferred from packet UV extrema (Task 1).
- Same-valued source/CLUT writers: stale mips cannot survive any dependency write (Task 2).
- Shared upload/tile buffers and borrowed GL state: decode cannot clobber queued jobs or caller bindings (Task 2).
- Equal-depth tags, transparent/STP, masks and later feedback: fallback preserves existing presentation and canonical order (Task 3).
- Exhaustion/context loss/settings: truthful effective coverage, bounded work and safe teardown, not silent AF16 with zero application (Task 4).

---

### Task 1: Prove one real track image before selecting a useful cache

**Files:** Create `tools/inspect_track_texture_metadata.py`, `tests/test_track_texture_metadata.py`; read `src/game_race_start.c:278-326`, `src/draft_agent1.c:43-57,248-291`, `src/draft_agent2.c:165-190,313-315`, `src/game_race_scene_packets.c:60-212`. Output only beneath `_build/evidence/track-af-integration/metadata/`.

**Interfaces:** Proposed extractor CLI: `python3 tools/inspect_track_texture_metadata.py --level PATH --static PATH --stream-vrm PATH --static-vrm PATH --output NEW_DIRECTORY`. Owner: this task. Read loader directory offsets and 26-byte named records (+8 page, +10 CLUT, +22/+23 dimensions, +24/+25 origin); do not assume the static sprite table describes road images. Report identities/counts, source rectangles, addressing evidence and reject reasons; never export asset pixels.

- [x] Write/run RED parser tests (`python3 -m unittest discover -s tests -p test_track_texture_metadata.py`) for truncated/overlapping directories, missing-name sentinel, zero dimensions, aliases and UV-envelope-as-boundary rejection. **Executed: 17 focused tests PASS after RED; extractor supports read-only archive members as well as loose inputs.**
- [ ] Implement read-only extraction and run GREEN; inspect one local track, joining actual stream material page/CLUT/UV with **independent** logical-image metadata and an existing tagged OT fixture/capture. Establish gutter or addressing behavior, opaque contents and nonzero validated road/wall consumers. If no trusted association, identify the smallest track-specific LEVEL.DAT material table to decode next and STOP; no renderer or settings activation.
- [ ] Record real image sizes, eligible job count, source/CLUT writer frequency and reuse. Simulate one-entry/one-rebuild-per-OT cache in packet order. Require nonzero eligible hits under the caps below; otherwise bring the measured counterexample back for design approval, not a blanket disabled implementation.
- [x] Commit extractor/tests/evidence summary and subplan explicitly. Review this metadata result before Task 2.

**Task 1 executed / partial:** `_build/evidence/track-af-integration/metadata/METADATA-REPORT.md` records the actual LEVEL1 run, member/input hashes and source guide. 100 named records (two unsafe duplicate lookup identities); 2,448 capture packets numerically fit 19 independent named rectangles, but none is certified as a road/wall producer with safe addressing/opaque mip footprint. Cache simulation is blocked, not passed. Source tracing identifies the next discriminating table as **one LEVEL1/CIR1.DAT RNC section → decoded +724 object offset table → object +48 face stream**, not an invented LEVEL.DAT texture-bound table. First inspect one such face's page/CLUT against independent records. Tasks 2–4 remain blocked/unapproved. Source/test commit `c6777dc`; required empty checkpoint `d60177a`.

**Approved one-section follow-up executed:** `_build/evidence/track-af-integration/section/SECTION-REPORT.md`. Required checkpoint `d37e0a8`; reader/tests `2e71023`. Project RNC2 decoder CRC-verified section 0 only (6,822 packed →16,492 decoded bytes). Bounded objects 0–7 yielded 133 original-producer faces /12 page-CLUT signatures; none matches the known independent named table even by source key/CLUT. First face: object 0, tpage 29 /CLUT 350. Its address-domain snapshot is partly unknown, not proof of a logical opaque image. Seven new focused tests and the final 17 existing metadata-parser regressions pass; input archive hash unchanged. Missing gate is now **independent track atlas image/island ownership plus authored addressing/gutters for page 29 /CLUT 350**; no descriptor location is proved. More section decoding or UV-envelope inference cannot supply that proof. Task 1 stays partial; no live cache simulation or Task 2 authorization.

### Task 2: Bounded decoded-color cache at ordered submission boundaries

**Files:** Create `src/platform/switch/race_track_af.h`, `src/platform/switch/race_track_af.inc`, `src/platform/switch/race_track_af_shaders.h`, `tests/test_track_af_integration.py`, `tests/track_af_integration_host.c`; modify `src/platform/switch/race_gpu_mesa.c`, `replay/raster.comp`; reuse `tests/anisotropic_filter_probe.c` writer/mip witnesses and `tests/anisotropic_filter_probe_host.c` EGL recipe, not their whole suite.

**Interfaces:** New internal files are owned/included by `race_gpu_mesa.c`, not a separate VRAM owner. `race_track_af.h` defines proposed `RaceTrackTextureRegion { uint32_t identity; uint16_t tpage, clut, u, v, width, height; }` with image ownership/addressing proved by Task 1. Keep existing `race_gpu_mesa_submit(...)`, `race_gpu_mesa_submit_ot(Gpu *,const ReplayNativeOt *)`, `destination_words(const Job *)` and `texture_reads_intersect(...)` contracts.

- [ ] Add/run RED targeted integration tests (`python3 -m unittest discover -s tests -p test_track_af_integration.py`) with fresh output directory and existing ANGLE toolchain. Assert AF OFF equals preserved baseline canonical **and perspective scanout** bytes. Add source/palette, same-valued primitive/fill/upload/copy, mip-only suppression and shared-input-buffer mutation assertions; require all mip stages to refresh, not only base decode.
- [ ] Implement **one image <=256x256, <=9 levels, <=349,524 RGBA8 payload bytes +16 validity bytes**, at most **one rebuild/accepted OT**, <=87,381 decoded+mip destination texels/OT; CPU traverses <=4,096 existing jobs. These are eight-bit source-domain/MAX_JOBS safety caps, not throughput promises; Task 1 must demonstrate usefulness under them. No eviction/rebuild loop after budget is spent: dirty/mismatched image uses stable fallback; unchanged entry may be reused. Driver allocation is additional and must be reported separately.
- [ ] In `emit_native_ot(Gpu *,const ReplayNativeOt *)`, split at selected image/rebuild boundaries without reordering jobs; keep original 32-job RAW/WAR splits. Direct `race_gpu_mesa_submit` writers also invalidate. Conservatively dirty on **potential** page/CLUT destination overlap before later sampling (safe superset of committed writes, including same values); invalidate on seed, scope/race, handoff and context changes. No transfer observer: it disqualifies live ownership. Full-page/CLUT hazard bounds cover each proved crop; unsafe wrap/window/feedback declines.
- [ ] GPU decode reads authoritative SSBO colors, not indices; atomically mark any decoded zero/STP unsafe in its own validity storage. Invalid entries cannot be sampled. Keep decode metadata separate from JOB/INPUT (INPUT alternates uploads and tiles). Bind/rebind raster inputs after decode; order SSBO→decode, image/mip writes→texture fetch with the appropriate barriers. One texture unit, one sampler, one image unit, one extra SSBO binding; query capacity and save/restore every touched binding, active unit and image access/format. No CPU validity readback, no glFinish. CPU bound invalidation avoids an otherwise unnecessary GPU page-epoch/atomic/readback protocol.
- [ ] Run targeted GREEN on both existing ANGLE backends; commit explicit paths plus subplan. Recoverable pre-submit AF resource failure leaves stable raster usable; ambiguous canonical GL failure retains existing fatal/handoff policy.

### Task 3: Attach verified material identity and sample only presentation color

**Files:** Modify `src/platform/switch/live_native_race_gpu.inc`, `src/platform/switch/race_perspective.h`, `src/game_race_scene_packets.c`, `replay/replay.h`, `replay/replay.c`, `replay/raster.comp`, `tests/live_native_race_sidecar.inc`, `tests/test_live_native_race_gpu_hooks.c`, and Task 2 integration fixture. Only extend near-leaf producers if their material provenance is proved; otherwise they remain existing perspective-only.

**Interfaces:** Preserve existing `ReplayPacketDepths` and `replay_prepare_native_ot_with_depths(...)`. Task-owned proposed addition: `typedef const RaceTrackTextureRegion *(*ReplayPacketTrackTexture)(uint32_t address,const uint32_t *packet,size_t body_words);` plus `replay_prepare_native_ot_with_track_af(...)` with the same existing `_with_depths` parameters followed by this callback. Define a bounded per-job material sidecar in `ReplayNativeOt`; copy metadata during preflight, never borrow guest memory. `race_track_af.h` is GL-free and included by replay consumers. Existing callers stay unchanged.

- [ ] Add/run RED hook cases: actual producer with matched material gets nonzero AF; car/unscoped/changed packet, wrong OT root/arena generation, unproved material and capacity exhaustion do not. Bind material identity at producer time with existing full packet words/depth generation; consumer validates both. Preserve original job slots/diagonal and callback behavior. Equal-depth tags remain valid geometry but initially use stable fallback (current projective fields are absent); do not invent missing depths or alter default perspective output.
- [ ] Implement continuous rational UV/quotient-rule gradients **before** current rounding, normalized to proved image dimensions. Use decoded normalized color+mips and `textureGrad` only in eligible opaque presentation branch after canonical discard/mask acceptance. Preserve modulation/dither/RGB555 display encoding, canonical STP/masks and existing perspective fallback; reject any unsafe footprint rather than inventing clamp/periodic atlas semantics. No full-page mips unless metadata proves it is one logical image.
- [ ] Run GREEN: nonzero real-material AF-vs-AF1 pixel difference at 1:1 nearest output (separate nearest baseline), both original diagonals; ordered later stock writes, zero/STP, mask misses and canonical texture feedback remain exact/fallback-safe. Reuse hook fixture for full VRAM, fresh STORE and handoff. Commit explicit paths plus subplan.

### Task 4: Truthful runtime key, lifecycle and one final candidate gate

**Files:** Modify `src/platform/switch/diagnostics.h`, `diagnostics.c`, `platform.c`, `race_gpu_mesa.h`, `race_gpu_mesa.c`, `live_native_race_gpu.inc` (all under `src/platform/switch/`), `tests/test_diagnostics.c`, Task 2 integration fixture, `switch/graphics.md` and subplan. Leave all settings YAML untouched.

**Interfaces:** Task-owned proposed `bool race_gpu_mesa_prepare_track_af(uint64_t generation)` prepares an AF variant under the existing startup cache/latch; `void race_gpu_mesa_configure_track_af(Gpu *,unsigned requested)` selects/clamps or disables it before seed. Requested 0 means OFF. Keep `race_gpu_mesa_prepare(bool,uint64_t)`, open/close/release-generation contracts and stored-generation teardown. Include AF shader source/variant in cache identity; fresh race resources are never reused as program cache.

- [ ] Add/run RED/GREEN tests for absent/OFF/malformed/duplicate/request-clamp values, no extension/no allocation, budget exhaustion, repeated race/exit/reseed/context loss/foreign-context teardown/outstanding borrow, and logging OFF. Wire only ANISOTROPIC_FILTER; preserve MSAA/TESSELLATION ignored. Log bounded requested/clamped-supported ratio **separately** from actual applied jobs/pixels, rebuilds/hits and fallback reasons; never report effective x16 for an all-fallback race. ON includes mip/trilinear filtering; OFF remains stable nearest/perspective path with no AF resources/work.
- [ ] Run only changed-path tests after microcommits. At the final gate, run one needed preserved-baseline canonical/scanout differential covering ordered writers, feedback, full STORE and handoff, plus the focused integration/hook/settings/cache-lifecycle fixtures. Record real commands and outputs; no unrelated broad-suite repetition. Inspect output destinations first.
- [ ] After approval and metadata/host gates, build one clean isolated Switch candidate; verify architecture, unresolved symbols, shader/source identity and clean artifact provenance without replacing stable outputs. No NRO is built by this planning task.
- [ ] One matched baseline/candidate hardware session (same settings/route/clocks/output mode): prove nonzero track AF, bounded cache/fallback, visual acceptability, race→exit→results/re-entry, HOME/sleep and dock/context transitions; retain audio and 30/60 pacing. Report measured cost/tails, not an FPS gain. Unsupported/lifecycle/quality findings remain blockers. Commit tested source/docs with explicit staging and inspect cached diff; no release.

## Completion / approval boundary

Task 1 metadata reader/tests, actual LEVEL1 inspection and approved one-section provenance follow-up executed; eligibility/cache-usefulness gates remain partial/blocked. Tasks 2–4 are unexecuted and unapproved. Capability is established, but real-track logical image ownership/addressing, useful budget coverage, visual quality, game performance and lifecycle are not. The next decision is the specific asset-layout evidence gap in SECTION-REPORT.md, not more section decoding or UV-envelope inference. No new capability probe, NRO or settings change is authorized by this document.
