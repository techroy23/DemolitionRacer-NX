# Page 29 / CLUT 350 — layout evidence and filtering-policy decision

**Top answer:** No independent packing/gutter rule or logical rectangle was
found in the inspected loader → circuit-object → face → native-raster chain.
However, that chain **does define the complete PS1 address field**. Requiring
artist-authored image boundaries is necessary for the current *no atlas mixing*
promise, not a universal prerequisite for hardware AF. Stop this search unit:
choose an explicit presentation policy, or keep the stricter feature gated.
Do not repeat section decoding to manufacture missing authoring metadata.

**Recommendation:** Prefer option A below as a conservative, measurable policy
revision; require nonzero real-track application. If its opacity gate declines
all packets, the next decision is explicit option-B visual-risk approval, not
more arbitrary metadata searches. Neither option is implemented or approved by
this investigation; the original stage-2 contract remains in force until review.

## Scope / preservation

Baseline `eb8df7e`, sole `C:/Users/An2Kin/Desktop/DRACER` main checkout. Index was
empty and tracked files clean; six pre-existing untracked test-output directories
remain untouched. Source/doc reads and official reference retrieval only: no
helper/code edits, asset reads, section decode, tests, build, install, renderer,
settings, NRO, push or release. No code checkpoint required for these docs.

Reuse numeric evidence/hashes from `section/SECTION-REPORT.md` and private
`section/cir1-section0-02/section-metadata.json`: first producer face is object 0,
section-relative object offset 1124 /face offset 1468, kind 1, tpage 29 /CLUT 350.
Prior whole-archive before/after SHA256 is
`28c89db86b3f1186e59bddecef1d6ed1276c91df58e665dad3b15907e3382afc`.
This unit did not reopen DATA/DISC or claim a new asset hash measurement.

## Exact reader trace: what is and is not encoded

| Source evidence | Proven interpretation / limit |
|---|---|
| `src/game_race_start.c:279-311` → `src/draft_agent1.c:43-57` | Loads LEVEL1/STREAM.VRM then STATIC/STATIC.VRM; each VRM has two upload descriptors. No logical-image partition is read there. LEVEL/STATIC directory relocation changes pointers, not UVs/page/CLUT or texture-window state. Only STATIC's first section is installed as the named table. |
| `src/game_race_start.c:305-311,221-223,917-920` → `src/game_bootstrap.c:491-510` | LEVEL second-section configuration supplies race mode, far/color inputs used to generate RGB depth-cue table 0x800835D4, and track/lateral starting values. The followed consumers are not texture extent, atlas relocation or wrapping descriptors. No arbitrary LEVEL block was decoded to guess a texture table. |
| `src/game_race_start.c:1406-1417` → `src/game_race_scene.c:148-180` | CIR member → relative section pointer → RNC decode → decoded +724 object directory. Post-load loop patches object course/position fields (+6, +16/+20/+24), not per-face UV/page/CLUT. Spawn handling at +4 is separate from the followed track face stream. |
| `src/game_race_scene.c:197-241,311-318` → `src/draft_agent3.c:256-260` → `src/game_missing.c:541-561` | Loaded section objects feed the original visible-object dispatcher (selector at object +10, dispatch table 0x8005CD78). Track scope/OT/depth tagging is a producer trust boundary, not an asset-size declaration or proof that a particular face is artist-classified road rather than wall/scenery. |
| `src/game_race_scene_packets.c:60-86,164-174,191-212` | Selected textured producer reads relative +44 vertices /+48 face stream, group kind/count/stride, face +2 CLUT /+6 tpage and UVs, then copies them into the original packets. No named-image lookup, authored extent, padding, periodic-image flag or per-material window patch in this path. |
| `src/xport/src/psx_gpu.c:3260-3275,2078`; `src/platform/switch/live_native_race_gpu.inc:540-553,610-613` | Texture window comes from DRAWENV/GP0 E2 state, not a new face rectangle. Draw offsets are screen/raster offsets, not texture-island offsets. OT preflight carries actual initial/final page/window state in order. Source face alone does not prove a live window is OFF. |
| `src/xport/src/psx_gpu.c:1731-1752`; `replay/raster.comp:23-35` | Exact sampling order: integer UV → window bit replacement → eight-bit wrap → page/depth unpack → current CLUT → 16-bit color. No artist-intent partition is consulted. Zero color means transparent; STP remains categorical. |

Negative finding is limited to this selected read chain and the previously
inspected independent STATIC table. It is not a claim that no other authoring
file or tool ever contained image ownership. No source pointer in this chain
justified decoding another purported descriptor.

## Address correctness versus artist intent

For a fixed `(page, CLUT, window, committed-write epoch)`, define
`D[i,j] = current canonical decoded color at PS1 UV (i,j)`, for integer
`0 <= i,j < 256`. This is an actual **address domain**, not an inferred asset.
For page 29: 4bpp words start `(832,256)`; CLUT 350 starts `(480,5)` with 16
entries. Changing CLUT changes D even when packed source bytes do not change.

- A decoded normalized-color 256x256 texture can represent every lattice value
  exactly enough for the existing RGB555 conversion. At texel centers
  `(UV + 0.5)/256`, nearest sampling can match the canonical point-address oracle.
  REPEAT represents the field's eight-bit periodicity; it does **not** prove the
  artist authored one seamless periodic image. A real asset may occupy only part
  of that address domain or share it with unrelated content.
- For nonzero windows, bake the canonical bit-replacement mapping into D before
  filtering, or conservatively decline. Transforming one coordinate through the
  discontinuous bitmask and pretending unchanged smooth gradients is not an
  equivalent neighborhood definition. First increment should decline windows.
- `textureGrad` using continuous projective UV and quotient-rule gradients before
  rounding/wrap is a meaningful directional footprint. It defines filtered
  presentation color over D; it does not recreate an original PS1 filtering mode.
  Canonical affine VRAM/STORE, masks, feedback and original triangulation stay
  separate and unchanged. Existing nearest perspective OFF path must stay exact.
- Mipping D is mathematically a reduction of that address field (with an explicit
  edge/reduction policy), but can blend unrelated atlas content. Cross-edge taps
  are address-defined, not guaranteed artist-appropriate. Even base-level AF can
  cross an atlas boundary; removing mips reduces one mixing mechanism, not all.

The earlier 49,408 opaque /16,128 unknown address-domain texels are from **only
two offline VRM uploads**, not the full live seeded VRAM. They prove neither that
this live page is wholly opaque nor that it cannot ever qualify. Runtime source
VRAM is defined; its current decoded opacity needs its own bounded GPU check.

## What the official sampling references actually permit

1. [EXT_texture_filter_anisotropic, Overview / Issues](https://registry.khronos.org/OpenGL/extensions/EXT/EXT_texture_filter_anisotropic.txt)
   makes anisotropy independent of minification/magnification filters; even a
   NEAREST two-tap scheme is an example. LINEAR_MIPMAP_LINEAR +LINEAR is a
   **highest-quality recommendation**, not a universal mip-chain requirement.
   The scheme is implementation-dependent; the AF maximum is not a specified
   tap count, support radius or portable exact kernel.
2. [ES textureGrad](https://registry.khronos.org/OpenGL-Refpages/es3.0/html/textureGrad.xhtml)
   supplies explicit coordinate gradients. A complete single-base-level texture
   with a non-mip min filter can therefore be a candidate for hardware AF. The
   Switch probe established the **mip-backed** route; it did not establish the
   effect, quality or cost of every base-only sampler configuration.
3. [ES textureLod](https://registry.khronos.org/OpenGL-Refpages/es3.0/html/textureLod.xhtml)
   supplies explicit LOD instead of the directional gradient arguments. Calling
   `textureLod(...,0)` is not evidence that the driver performs the desired
   directional anisotropic integration. Use textureGrad for a base-only candidate
   and prove AF1-versus-AF-request pixels differ; do not label ordinary bilinear
   sampling or manual multi-taps as exercised hardware AF.

A proposed primitive-gradient/interior gate cannot turn a UV envelope into asset
ownership. Without a documented driver kernel bound, an assumed x16 sample radius
also cannot certify that no hardware tap touches another image or a categorical
texel. A full-domain opacity gate avoids that *category* proof problem without
claiming to solve artist-intent bleeding. Do not add per-packet CPU readback to
work around it.

## Two concrete paths for design review

### A — conservative eligibility, base-level address-field policy (preferred first)

Approve a narrow replacement for the **artist-boundary gate**, not for canonical
correctness: AF operates on the explicitly periodic PS1 color field D. Use
textureGrad, BASE_LEVEL=MAX_LEVEL=0, LINEAR non-mip min/mag and truthful runtime
clamping; keep a separate AF1 control. Do not crop/pad/clamp to a guessed logical image.

Eligible only for existing fully validated opaque track producer/depth packets,
zero window, no self/ordered-feedback hazard, and an actual-current decoded
**entire address domain free of zero/STP**. GPU reduction supplies this categorical
validity flag; no CPU drain/readback. Same-valued source/CLUT writers and seed/
scope/context changes dirty it. One 256x256 RGBA8 base is 262,144 payload bytes;
one entry/one rebuild per accepted OT remains the proposed hard work cap.

**Tradeoff:** preserves the strict opaque-footprint contract, but artist-border
mixing is now an acknowledged presentation risk. The driver may provide little
base-only AF benefit; this material may fail whole-domain opacity. Neither is a
reason to report effective x16 with zero application. Require a **nonzero real
track** candidate and real AF-vs-AF1 effect before calling it an implemented
feature. If the gate rejects everything or the effect is absent, stop this route;
do not launch another authoring-metadata search or silently switch algorithms.

### B — explicit page-field mip policy, with a separate categorical decision

If the user accepts atlas mixing, use D with complete normalized-color mips and
textureGrad: one chain <=349,524 payload bytes, existing one-entry/rebuild cap.
This reuses the exercised mip-backed sampler route, not final-screen filtering.
Mips and taps follow the declared whole address field, **not authored image IDs**.

There are two honest category outcomes: (i) keep A's full-domain zero/STP gate,
which may still provide zero eligibility; or (ii) obtain **additional explicit
approval** to filter neighboring RGB regardless of zero/STP category while
canonical center coverage, transparency, STP/mask bits and guest outputs remain
exact. Under (ii), a zero neighbor contributes black RGB and STP neighbors
contribute their RGB only; no filtered alpha/STP determines coverage or masks.
That relaxes the current strict opaque-footprint contract and can create dark
fringes/color contamination. It is not merely a technical fix or already-approved
behavior. Without that approval, unsafe domains decline; do not hide the gate.

**Tradeoff:** likely stronger minification improvement than base-only but larger
atlas contamination/blur risk. A defined enhancement policy can be accepted
visually without proving artist intent; it cannot be advertised as intent-faithful.

### Minimal acceptance for either chosen path (future, not run here)

- Existing AF OFF baseline: bit-exact canonical and current perspective scanout;
  full fresh STORE/handoff and ordered feedback remain exact.
- Actual validated track packets apply nonzero; nearest/AF1/requested-AF panels
  at 1:1 show a genuine directional effect. For A, exercise that exact base-only
  configuration inside the existing integration fixture; no repeated capability
  NRO/probe cycle. No gain claim from the prior mip-backed probe.
- Targeted source/CLUT/same-valued write freshness, wrap-edge and cross-atlas
  pattern cases, category-gate rejection; if B(ii) chosen, explicit fringe/STP
  visual cases and canonical category invariance.
- Fixed cache/rebuild caps, no borrowed-buffer clobber or new readback/drains,
  context/race lifecycle, truthful requested/clamped/applied/fallback counts;
  one final needed differential and matched game hardware quality/cost review.

**Hard next decision:** approve A's explicit base-only address-field/artist-risk
policy, or choose B and specify its category rule, or retain the original strict
logical-image contract and keep AF unimplemented. Do not implement any of these
from this report alone. No additional descriptor search is justified in this
bounded unit; Task 1 remains partial under the unchanged original contract.
