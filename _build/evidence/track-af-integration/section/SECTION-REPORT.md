# CIR1 section 0 — bounded producer provenance result

**Decision: stop before Task 2.** Original track-stream face provenance is now
established for a specific source face. It does **not** map to an independent
named logical-image rectangle. Safe road/wall image ownership, addressing/gutters,
complete opaque AF footprint and useful live-OT cache coverage remain unproved.

## Execution / scope

- Sole main checkout; empty-index checkpoint `d37e0a8` before code. Reader/tests
  commit `2e71023`. Existing dirty/untracked outputs preserved; no children,
  installs, graphics build, probe, NRO, renderer or settings changes.
- Reader: `tools/inspect_track_section.py`; focused synthetic tests:
  `tests/test_track_section_provenance.py`. Six initial tests observed RED;
  seven now PASS (additional source-vs-logical-region distinction observed RED).
  Final existing metadata-parser regressions ran once: **17 PASS**, exit 0.
- Reused the existing **RNC2 decoder control flow** from
  `src/draft_agent3.c:455-786`, generated only a host wrapper with checked
  input/output accesses, backreference validity, operation cap and timeout.
  No new decompression algorithm. Existing GCC 16.2.0 compiled the helper;
  initially missing compiler DLL lookup was resolved only in child PATH.
- Compiler/build identity is in private `cir1-section0-02/decoder-build.json`:
  project source SHA256 `2302b8da04b785b8862ebbfb09594fc87646fd1c0e5fff32d2085067cec77fb8`;
  decoder function SHA256 `a83f1926278324524e766944a89a20cb3a5eee9be26de4efd3e214cf91261725`.
  Compile exit 0, no diagnostics. Decoded bytes move through private pipes/RAM,
  not asset files. Generated C contains only guarded project source, no assets.
- Fresh final output:
  `_build/evidence/track-af-integration/section/cir1-section0-02/section-metadata.json`.
  Earlier -01 retained; -02 adds source identities/opacity counts. Neither private
  generated JSON, helper executable/source nor game payload is staged.

Commands from `C:/Users/An2Kin/Desktop/DRACER` (verified Python 3.14.9):

```sh
python3 -m unittest discover -s tests -p test_track_section_provenance.py
python3 tools/inspect_track_section.py --archive DATA/DD.DAT --section 0 --output _build/evidence/track-af-integration/section/cir1-section0-02
python3 -m unittest discover -s tests -p test_track_texture_metadata.py
```

## Exact input / section identity

Read-only `DATA/DD.DAT`, 32,325,632 bytes; SHA256 **before = after**:
`28c89db86b3f1186e59bddecef1d6ed1276c91df58e665dad3b15907e3382afc`.
Whole-archive equality covers all selected member bytes; no asset was written.

| Selected member | Archive offset | Bytes | SHA256 |
|---|---:|---:|---|
| LEVEL1/CIR1.DAT | 7,979,008 | 296,968 | `ba5da77944101fa2a805a6f291a2611a64ec415f66b7779f8fc07752dfd3b3f5` |
| STATIC/STATIC.DAT | 27,994,112 | 35,228 | `c99117a71d343ee3fb613ef685b5378f1eee7d6fc5b73d916d16403cddda70f0` |
| LEVEL1/STREAM.VRM | 8,433,664 | 291,496 | `2fa8c647c78fd5e0b846cd0ead2288f71d3db7e0119f8a54e1c1ebf091b6171e` |
| STATIC/STATIC.VRM | 27,777,024 | 216,360 | `fef8311cececceaf25361affbbd7af08f54aa2a475af8942109a507dc1e7e04a` |

CIR1 has 37 directory entries. **Only section 0** `[152,6992)` was decoded:
RNC method 2, packed payload 6,822 bytes, decoded 16,492 bytes; packed CRC16
23,387 and decoded CRC16 43,412 both verified. Decoded SHA256:
`54b55f9921e5226b377b14934572013046e9a7330ec9469157436cc15d97250d`.

## Producer / material findings

- Section object count is **26**. Read offsets from decoded `+724`; each object
  uses its own relative `+44` vertex source and `+48` face stream. Since object 0
  had no independent match, bounded scan continued only through objects **0–7**
  in this same section (hard cap eight; no remaining objects/sections decoded).
  Scanned **133 faces**, with **12** page/CLUT signatures; Python deduped/summed.
- First concrete face: object index **0**, section-relative object offset
  **1124**, group **0**, face **0**, face offset **1468**, kind **1** (quad),
  **tpage 29 / CLUT 350**. This is original stream-producer data, not a captured
  packet guessed to be track because of its opcode. Semantic road-vs-wall class
  is not independently established from these fields.
- Selected material addresses a 4bpp source page at `(832,256)` in halfwords and
  a 16-entry CLUT at `(480,5)`. These are addressing/storage facts, not logical
  image extents. UV corners were consumed privately for numeric joins, never
  exported or converted into asset boundaries.
- **Zero** scanned signatures have even an exact normalized page/CLUT match in
  the 100-entry independent STATIC named table, before UV containment. Hence
  **zero** containing-rectangle matches. This is a missing track-image metadata
  association, not a one-pixel border mismatch. Sources use page keys
  `[13,27,28,29,30,31]`; all 12 named-record lists are empty.

### Opacity evidence is intentionally narrower than AF eligibility

One selected material's 8-bit address-domain snapshot was privately sampled
through its CLUT after exactly the two runtime VRM uploads. Across that **address
domain**, counts are 49,408 known opaque, 16,128 unknown, 0 observed transparent,
0 observed STP (65,536 total). Unknown source rows were never replaced by zero
or assumed opaque. This is **not a logical 256x256 image**, not a full-page
ownership assertion, not a mip construction, and not live-race epoch evidence.
No complete opaque logical/expanded AF footprint is proved by these counts.

## Proven / unproved gates and next decision

**Proven:** bounded CRC-verified decode of the real selected section; actual
relative object/face field provenance; concrete material page/CLUT addresses;
no association to the currently known independent named rectangles; selected
input hash equality. Tests cover header/method/extent/CRC failure, guarded decode
positive and invalid reference, malformed object/vertex/group offsets, numeric
region matching without invented ownership, and partial-opacity storage.

**Unproved:** logical image rectangle for this track material (including any
CLUT-specific image/island ownership); authored edge behavior/gutters and safe
expanded mip/AF footprint; road/wall semantic classification; current race source/
CLUT epochs; actual packet/depth sidecar identity. No eligible-hit/rebuild cache
simulation was run: the old capture cannot supply the missing material/depth
provenance or independent atlas extent. Task 1 stays partial; Task 2 is blocked.

The useful next decision is **asset-layout evidence**, not decoding more sections:
identify an independent track texture rectangle/island descriptor or authored
packing/gutter/addressing rule for **page 29 / CLUT 350**. Existing decoded face
fields carry UVs/page/CLUT but no logical width/height/image handle; the two VRM
headers carry upload rectangles only. No such descriptor's location is currently
proved. Inferring rectangles from connected UVs, palette uniqueness or upload
extent would repeat the rejected assumption. If no independent descriptor/rule
can be evidenced, this material must retain stable sampling; do not ship a
silently ineffective AF setting or claim full-page mips are safe.

## Source citations / bounds

- `src/game_race_start.c:1406-1417`: circuit member load;
  `src/game_race_scene.c:148-177`: section decode and `+724` object table.
- `src/draft_agent2.c:28-51`: RNC signature/decoded size and existing decoder call;
  `src/draft_agent3.c:455-786`: reused RNC2 implementation.
- `src/game_race_scene_packets.c:60-86,164-174,191-212`: relative stream/vertices,
  group kind/count/stride, page/CLUT/UV reads, original packet/depth producer.
  `src/game_race_scene.c:34-64`: existing bounded far-stream interpretation.
- `src/game_race_start.c:278-311`, `src/draft_agent1.c:43-57,248-291`:
  two VRM loads and separate named table; neither supplies track logical bounds.
- `src/platform/switch/live_native_race_gpu.inc:398-415`: live full-packet/depth
  validation remains a distinct gate; source-face identity does not replace it.

Hard bounds: one selected section, <=1 MiB packed/decoded; <=64 object directory
entries, at most eight inspected objects, <=128 groups and <=4,096 faces/object;
source/member/archive caps inherited from the earlier reader. One material
address-domain count <=65,536 texels. Worker <=33,554,432 checked byte operations,
5-second decode timeout, 30-second helper compile timeout. Exclusive new evidence
directory, read-only inputs, no raw UV/geometry/pixel/packet export. No hardware
claim beyond the already completed AF16 capability gate.
