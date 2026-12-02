# Track AF integration: source evidence at cd7a47d

Read-only source inspection; no build/test/probe or private asset extraction run.
Six pre-existing untracked switch/build-*-test directories remain untouched.

## Decisive finding

**No nonzero real-game AF eligibility is established yet.** There is useful
logical-image metadata for named textures, but no demonstrated association of
track stream materials to those records, nor verified track addressing/gutters.
This is a metadata gate, not a hardware-capability gate. Do not ship an all-fallback
implementation as working AF.

| Source | Established fact / remaining limit |
|---|---|
| `src/game_race_start.c:278-311` | Loads track STREAM.VRM and STATIC/STATIC.VRM, then relocated LEVEL.DAT and STATIC/STATIC.DAT. Texture lookup table comes from `fixed + 4`, not the track packet UV envelope. |
| `src/draft_agent1.c:43-57` | `sint32 sub_80015238(uint32 image)` uploads exactly two VRM rectangles, each described by five 32-bit fields. Upload rectangles are not logical image boundaries. |
| `src/draft_agent1.c:248-291`; `src/draft_agent2.c:313-315` | `uint32 dr_texture_lookup(const char *name)` walks 26-byte named records from guest 0x800654F4; `void sub_80039A4C(uint32 value)` installs the table. Missing name returns the preceding record: never use this lookup as proof that a candidate exists. |
| `src/game_pres_selection.c:76-82`; `src/game_race_frame_animation.c:21-29` | Record bytes +22/+23 are used as dimensions and +24/+25 as UV origin; +8/+10 are tpage/CLUT. This proves consumer interpretation for those named sprites, NOT track material identity. Zero dimension interpretation and animation/aliasing require explicit validation. |
| `src/game_race_init.c:473-503` | Car records have palette/CLUT and dimension mutations. Named records are not immutable/global image IDs; cars remain excluded. |
| `src/draft_agent2.c:165-190`; `src/game_race_start.c:316-326` | TIM upload knows image/palette dimensions and relocated destination, but the shown track-start TIM loop loads sky, not proof of road texture extents. |
| `src/game_race_scene_packets.c:60-81,143-175,191-212` | Track stream supplies tpage/CLUT and per-face UV, original OT/depth ordering and captured projection depths. It supplies no logical image handle here. Preserve full packet validation and original subdivision. |
| `src/platform/switch/race_perspective.h:5-17`; `live_native_race_gpu.inc:293-415` (same directory) | Track-scoped arena generation, exact root/seal and full packet-word matching are existing trust boundary. `live_race_verified_packet_depths(uint32_t,const uint32_t *,size_t)` returns only depths; AF must add independently verified material identity, not treat any depth tag as an asset bound. |
| `replay/replay.h:6-24,76-89`; `replay/replay.c:23-47,76-107` | Captured main OT has 2,684 jobs; hard maximum 4,096; batches 32. Original quad halves are (0,1,2)/(1,2,3). Equal-depth valid tags retain arity but omit projective fields. Page/CLUT overlap rejects self-feedback and splits ordering hazards. |
| `replay/raster.comp:23-35,50-65,76-135,152-187` | Canonical indexed/window/wrap sampling stays affine. Presentation correction currently rounds rational UV then nearest-samples VRAM; AF needs continuous rational UV and derivatives before rounding. Committed equal-valued writes clear display overrides; discard/mask/coverage misses do not. |
| `src/platform/switch/race_gpu_mesa.c:390-513` | Both direct jobs and native OT submit through backend. CPU already has destination rectangles plus texture/CLUT dependency bounds. A one-entry cache can invalidate conservatively from these bounds without reading GPU pixels or GPU epochs back. RAW/WAR splits and serial transfers remain. |
| `replay/submit_replay_jobs.inc:11-36` | Shared JOB/INPUT buffers are reallocated on submit; INPUT alternates upload data and tile schedules. Decode metadata must have its own storage; never overwrite pending raster inputs or assume bindings survive decode. Existing barrier is SSBO-only. |
| `src/platform/switch/live_native_race_gpu.inc:511,621-639`; `src/xport/src/psx_gpu.c:486-534` | Binding the stock transfer observer disqualifies live GPU ownership. Native uploads already lower to jobs; track invalidation at backend submission, not by adding this observer. |
| `src/platform/switch/race_gpu_mesa.c:118-177,229-351,607-631` | Current state capture covers up to four SSBO bindings and current-unit 2D binding, not sampler/image bindings. Preserve generation cache, borrow safety and full canonical handoff; extend state explicitly for AF. |
| `src/platform/switch/diagnostics.c:27-44,63-93`; `platform.c:317-371` (same directory) | AF key is sanitized diagnostic-only today; absent defaults remain OFF. Settings log currently always reports unsupported. No user's YAML may be rewritten. |

## Reused target evidence (capability gate DONE)

`dist/anisotropic-filter-probe-reviewed/AFProbe_2026-12-02_19-39-58_00.log:4-10,17-49,68-90`:
nouveau NV120, GLES 3.2 Mesa 20.1.0-rc3, GLSL ES 3.20, EXT max/requested/
effective/applied 16; 11 positive passes, six expected unsafe declines; seven
fresh writer oracles and all eight mip generations; both canonical diagonals
exact, full VRAM/STORE/handoff, zero report truncation/drops. Line 88 explicitly
says hardware-integration=not-implemented. No new capability probe needed.

## Smallest missing evidence

Read only one locally available track's LEVEL.DAT, STATIC.DAT and two VRM inputs
through the loader's actual directory/record formats; emit a bounded metadata
report, not assets. Establish track material-to-record identity, dimensions,
packed source/CLUT locations, overlaps, addressing/gutters and opaque texels.
Join with an existing tagged native-OT fixture/capture if it has those materials;
legacy captures without material/depth provenance cannot prove eligibility.
If no association exists, locate the track-specific material table in LEVEL.DAT;
do not substitute the static sprite table or UV extrema. No production AF until
at least one real road/wall material and consuming validated packet are proved.

## Bounded strategy decision

Prefer one decoded image, CPU conservative rectangle invalidation and GPU opacity
validation over a page-epoch SSBO: CPU already sees writer bounds; no readback is
needed. Invalidate on potential intersections (a safe superset of committed
writes), including same-valued operations. GPU page epochs would add atomics,
state and a GPU dirty decision before legal mip generation without eliminating
CPU submission boundaries; do not introduce them in the first increment.

One <=256x256 RGBA8 full chain is <=349,524 payload bytes (nine levels); one
16-byte GPU validity block makes 349,540 bytes, excluding driver allocation.
256 is the shader's eight-bit UV domain, not an inferred image size. One rebuild
per accepted OT caps decode+mip destinations at 87,381 texels; reuse only until
source/CLUT dirty, otherwise fall back for that OT. Metadata examines at most
4,096 jobs, matching existing MAX_JOBS. These are deliberately minimal safety
caps, NOT measured game performance or sufficient coverage. Task 1 must prove
nonzero eligible hits/reuse under these exact caps, record dimensions and writer
frequency, or stop for a revised budget/design review. No guessed unlimited cache.
