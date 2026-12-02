# Standalone compute anisotropic-filter probe (Task 2)

Asset-free experiment, not production integration. Task 3 owns the separate Switch
application. The approved design is unchanged; desktop ANGLE is not Switch proof.

## Shared contract

`run_anisotropic_filter_probe(configuration, results)` remains the binding entry
point in `tests/anisotropic_filter_probe.h`. Fixed synthetic cases are:

| Case | Behavior |
|---|---|
|0|Capability/lifecycle only; supported ES3.0 remains NOT_EXERCISED; all render stages/counts zero.|
|1/2|Both original triangle diagonals of a synthetic projective quad.|
|3/4|Equal-depth controls of both diagonals; host checks every nearest pixel against an independent CPU color oracle.|
|5/6/7|Palette/source/same-valued committed source writes and dependent mip rebuilds.|
|8/9|Referenced transparent-zero/STP palette color: reject before GL allocation.|
|10/11/12|Declared discontinuous window, canonical feedback overlap, or decoded budget one byte below the mip chain: reject.|

Compute cases require actual ES3.1 and the exact advertised AF extension. Host
preserves the original game-like ES3 capability run, then separately attempts an
explicit major3/minor1 context. Unsupported creation is logged, never AF proof.
Unknown cases and invalid ratios fail. No positive capability, maximum, stage or
pixel is injected. Shader compile/link diagnostics have a512-byte bound.

Three controls are sampled independently: nearest/base AF1; trilinear/mips AF1;
trilinear/mips requested/clamped AF. PASS requires a real delta between the latter
two, not just improvement over nearest. Request1 executes shaders but returns
NOT_EXERCISED with zero AF delta and identical trilinear panels. A missing expected
effect is a finding, not permission to fabricate pixels.

Results include three raw128x64 RGBA8 panels (R in the low byte), requested,
effective, maximum and queried installed sampler ratios; separate mip/AF deltas;
epoch/rebuild/hit counters; source comparison bytes; resource accounting; three
wall-time scopes. Budget about100KB for this expanded result, not the old small
capability-only struct. No GL names escape the synchronous call.

## Actual GPU path and synthetic cache

`anisotropic_filter_probe_shaders.h` holds separate GLSL ES3.10 decode, mip and
sample programs. GPU decode reads packed4-bit indices and RGB555 CLUT colors from
a read-only1MiB synthetic VRAM SSBO, writing normalized RGBA8. Mips average colors,
not categorical indices or STP. Every level256..1 exists. Image barriers separate
decode/mips, and a texture-fetch barrier precedes sampling. Each original triangle
evaluates continuous projective UV and analytical quotient-rule gradients before
`textureGrad`; no fragment derivatives, rounded UV, manual AF taps or output blur.

The declared synthetic logical image is256x256 and periodic in both directions.
These are not inferred game atlas boundaries. Cache lifetime is one call: image,
source buffer, addressing and context are fixed, while source/CLUT epochs vary.
Same-valued writes advance epochs and rebuild all levels. There is no cross-call,
race or context cache. Initial opaque eligibility inspects referenced colors of
the CPU-generated synthetic seed; unsafe window/feedback metadata is explicit.
This is not a live-VRAM GPU eligibility algorithm or proposed production policy.

Numeric application caps per call:

- One decoded image, nine levels,349,524 texture bytes.
- At most two complete rebuilds and three bounded cache lookups.
- Three panels:24,576 sampled pixels,98,304 output SSBO bytes.
- One1,048,576-byte input SSBO and equally sized CPU seed.
- Three linked programs, three samplers, two buffers, one texture; transient
  shaders also count, for12 created/deleted names in a successful run.

Driver-internal compiler/allocation memory is not measured by these application
caps. Mutation fixtures keep all sampled colors opaque. Future production work
must establish real boundaries, all committed writer classes and complete epochs.

## Exact canonical compatibility, without a renderer fork

`anisotropic_filter_probe_compatibility.h` uses existing native-packet,
`race_gpu_mesa_*` and STORE seams. The runner embeds `replay/raster.comp` and
scanout source unchanged with `tools/embed_race_gpu_shaders.py`, linking the
existing backend/replay/STORE sources. It compares canonical-only runs against
identical runs interleaved with AF probes, for both original quad diagonals.

Checks include every final1,048,576 canonical/handoff byte; all512 STORE bytes at
three consumer events; palette/source uploads; same-valued committed upload; and
a direct16bpp texture feedback draw from canonical output. A full16x16 upload
provides a separate known512-byte STORE oracle after the write; read destinations
are prefilled. Shared compute additionally maps and compares every byte of its
own read-only source SSBO against the expected post-write CPU seed.

Canonical fixture input is deliberately separate from the AF probe's private
synthetic input. This proves coexistence/no contamination, not a game-integrated
cache, a new pinned-CPU raster revalidation, or automated eligibility. Task3 can
reuse the fixture and unchanged backend seams; do not clone raster math.

## State, errors and lifecycle

Caller owns EGL display/context/surfaces/API and keeps them current on the same
thread. No swap, unbind, destruction or ownership transfer occurs. Capability
only mutates/restores COPY_WRITE. Compute preserves program, active texture,
unit0 2D texture/sampler, generic SSBO/COPY_READ, indexed SSBO0/1 names/ranges and
all image0/1 name/level/layered/layer/access/format fields. Other units, FBOs, VAO
and pixel-store/PBO state are not touched. Host seeds nondefault state and tests
preservation on success and allocation/compiler/link/readback failures.

Enter with clean GL errors. Real dirty entry is consumed and produces exact
`entry-gl-error`, zero new resources and preserved state/EGL. Recoverable null
version/language/renderer/indexed-extension queries consume their associated GL
error before FAILURE. This is not context-loss recovery. Foreign/unbound,
double-close, zero-name and repeated capability recovery tests remain intact.
Actual HOME/sleep/lost-context/ownership lifecycle is still a target gate.

## Timing is not GPU elapsed or Switch FPS

`submission_nanoseconds`: CPU wall span from first decode through mip/sample
submissions/barriers, before output mapping; includes bounded write/cache work.
`completed_nanoseconds`: same start through real output mapping, comparison, copy
and unmap: completed work plus CPU/readback/driver overhead, not GPU elapsed.
`fixture_nanoseconds`: entire runner, including queries, CPU fixture generation,
eligibility, compile/link, allocations/uploads, full source validation and cleanup.
The portable C11 clock is TIME_UTC, not a monotonic target performance counter.
No disjoint GPU timer, busy-time, FPS gain or audio/cadence result is claimed.
No glFinish or new live-game wait was added; synchronous readback is probe-only.

## Approved execution continuation

The entry checkpoint `1826a81` already contained Task 1/2 implementation commits
`3f24172` and `cc5e2d2`. Their code was preserved and re-executed; this continuation
adds copy/fill/reseed/same-valued palette writes (13..16), unsafe footprint decline
(17), and an actual GPU decode-generation witness. Four additional bytes in the
output SSBO retain this witness: the decode's invocation (0,0) atomically increments
it once per rebuild. Readback must match the expected generation; skipping a
same-valued rebuild now fails even though the resulting colors would be unchanged.
The declared source-copy uses glCopyBufferSubData on disjoint ranges. Fill/reseed
use committed bounded uploads, with full source comparison afterward. No claim
is made about any production write observer or cache integration.

Canonical compatibility now replays each of three prefixes in a fresh real owner,
then uses its legal terminal stage boundary. Every full VRAM/handoff byte is
compared at every checkpoint, not only the final state. Six 512-byte STORE events
per reference/enhanced sequence are compared per diagonal (3,072 comparison bytes).
The fallible shared helper returns the exact failed expression and closes its
owner instead of aborting the target. A new mutation writes a real canonical GPU
pixel through the unchanged upload seam and must fail the full-buffer comparison.
The original private-source, STORE-last-byte and handoff-last-byte mutations remain.

The standalone presenter owns its caller context's state explicitly. Host readback
checks all 1,024 bytes of a 16x16 varied-color bitmap with the expected vertical
orientation, proving nearest 1:1 display rather than filtered compositing. The
Switch clock uses the installed libnx system counter; newlib's declared but
unlinked timespec_get caused the first real target link to fail. Desktop timing
remains C11 TIME_UTC; neither is a GPU elapsed/FPS measurement.

The durable approved specification is now
[anisotropic-filtering-probe.md](superpowers/specs/anisotropic-filtering-probe.md).
For the separate target, installation/rollback and open hardware gates see
[the standalone README](../switch/anisotropic-filter-probe/README.md).

## Reproduction and evidence

Use the absolute Pillow-verified project Python before compiler PATH changes.
Reuse installed GCC, EGL/GLES headers and ANGLE core-export DLLs. Manifest original
DATA/DISC/SAVE, whole pack/dist, entire existing_build and build/package directories,
settings/TODO/logs recursively (including directories) before any runner. Exclude
only fresh task2 evidence; rehash original paths afterward. Never reuse outputs.

Set native paths AF_PROBE_CC, AF_PROBE_ANGLE, AF_PROBE_INCLUDE and a nonexistent
AF_PROBE_OUTPUT, plus native new-evidence TEMP/TMP/TMPDIR. Run the absolute Python
with `tests/test_anisotropic_filter_probe.py`. It independently compiles shared C
and the real host/backend using C11 `-Wall -Wextra -Werror -O2`, records commands
and raw logs, and exercises OpenGL0x320D and Vulkan0x3450. It writes raw panels and
384x64 PNGs assembled1:1 without scaling/filtering. Normal combined logs are bounded
below8192 bytes/backend. Missing environment is a visible skip; configured backend
failures are not skipped.

Five negative mutations must fail at their expected assertions per backend:
force AF1; corrupt one real GPU canonical halfword before mapping; suppress second decode/
mip rebuild; corrupt STORE byte511; corrupt the last handoff byte. These controls
never supply positive support or substitute pixels.

Official references checked before coding:

- https://registry.khronos.org/OpenGL/extensions/EXT/EXT_texture_filter_anisotropic.txt
- https://registry.khronos.org/OpenGL-Refpages/es3.1/html/textureGrad.xhtml
- https://registry.khronos.org/OpenGL-Refpages/es3.1/html/glMemoryBarrier.xhtml

No production shader, settings/defaults, authoritative VRAM/STORE policy, game NRO,
physics/AI/audio/timing or package is changed. Actual target effect/lifecycle,
stock-clock handheld/docked performance/audio, then a separate production cache/
invalidation/eligibility plan, remain mandatory gates.
