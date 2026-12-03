# LEVEL1 track AF metadata — Task 1 result

**Result: partial / blocked before Task 2.** Read-only extraction works. There
are numeric packet-to-named-rectangle candidates, but **no certified real track
road/wall AF consumer**. Neither safe atlas addressing/gutters nor opaque mip
footprints nor producer/depth provenance is established. A numeric match must
not be relabeled eligibility. No renderer/settings/NRO work was performed.

## Execution and preservation

Sole checkout: `C:/Users/An2Kin/Desktop/DRACER`, main. Empty staged index and
clean tracked worktree verified before required empty checkpoint `d60177a`.
Implementation/test microcommit: `c6777dc`. Six pre-existing untracked Switch
test-output directories were left alone. No dependency installation.

Verified interpreter: `C:/Users/An2Kin/AppData/Local/hermes/tools/python-3.14.9+20261021-win32-x64/python3.exe` (Python 3.14.9).
Commands, from repository root:

```sh
python3 -m unittest discover -s tests -p test_track_texture_metadata.py
python3 tools/inspect_track_texture_metadata.py --archive DATA/DD.DAT --capture evidence/local/DRACER-dist-evidence-2026-11-25/racecap-v1.bin --output _build/evidence/track-af-integration/metadata/level1-task1-02
```

- Parser RED: 14 explicit missing-extractor assertion failures, exit 1.
- GREEN: 17 targeted tests PASS, exit 0. Actual duplicate-name and transitive
  overlap regressions, and E2-behind-NOP regression, were also observed failing
  before fixes. Positive capture fixture needed an explicit zero-window seed;
  the reader correctly refuses to assume an absent state is OFF.
- First actual attempt declined duplicate lookup names; confirmed records 27/37
  share a case-folded name. Revised inventory retains both as **unsafe**, not
  unique lookup identities; no name strings are exported.
- Final actual run: exit 0, `inputs_unchanged=true`. Output is numeric metadata
  only: `level1-task1-02/metadata.json` (private/untracked). Earlier `-01` remains;
  final JSON equals it after the added window-span fix. No asset, seed, palette
  color, geometry, packet dump or mip payload was exported or staged.
- Only focused tests and this metadata reader ran; no shared output runner,
  capability probe, renderer replay, broader suite or Switch build.

## Selected inputs and hashes

The local assets are packed in DD.DAT; four selected members were read in
memory, never extracted. Whole-file SHA256 was measured before and after the
reader, including the existing private capture; both pairs are identical:

| Input (repository-relative) | Bytes | SHA256 before = after |
|---|---:|---|
| `DATA/DD.DAT` | 32,325,632 | `28c89db86b3f1186e59bddecef1d6ed1276c91df58e665dad3b15907e3382afc` |
| `evidence/local/DRACER-dist-evidence-2026-11-25/racecap-v1.bin` | 4,020,508 | `142927d5f709b5da2508518927b65c2c28a7d3d482ca95de502e1dacfdf166f6` |

| DD.DAT member | Archive offset | Bytes | Member SHA256 |
|---|---:|---:|---|
| `LEVEL1/LEVEL.DAT` | 8,278,016 | 48,544 | `6f2fc20c9136140b43620700b0adbd164815138ae6471cf35c7cd93a17a865b1` |
| `STATIC/STATIC.DAT` | 27,994,112 | 35,228 | `c99117a71d343ee3fb613ef685b5378f1eee7d6fc5b73d916d16403cddda70f0` |
| `LEVEL1/STREAM.VRM` | 8,433,664 | 291,496 | `2fa8c647c78fd5e0b846cd0ead2288f71d3db7e0119f8a54e1c1ebf091b6171e` |
| `STATIC/STATIC.VRM` | 27,777,024 | 216,360 | `fef8311cececceaf25361affbbd7af08f54aa2a475af8942109a507dc1e7e04a` |

## Numeric findings and their limits

- LEVEL and STATIC each have **19** explicit directory entries. LEVEL's last
  offset equals EOF (48,544): an empty final section, not a duplicate/alias.
  STATIC first section is `[80,2708)`; **100** named records precede the sentinel
  at file offset 2,680. Two duplicate-lookup records decline; **98** have no
  detected structural/rectangle hazard. That is not 98 safe AF images.
- Stored dimensions include 255, not an invented 256; zero dimensions/wrapping
  rectangles decline. Page/CLUT and origin/dimensions come from independent named
  record fields. No UV extrema are used to construct a logical rectangle.
- VRM descriptor rectangles `(x,y,width,height)` in VRAM **halfwords**:
  STREAM `(704,0,320,449)`, `(320,0,256,8)`; STATIC `(320,46,384,275)`,
  `(320,32,256,10)`. They are uploads/atlas storage, **not image boundaries**.
  The runtime loads these two members; LEVEL1/STATIC.VRM is not substituted.
- Existing DRRCAP1: **24 OTs**, **25,824 packet records**, **22,908 standalone
  textured packets with semi-transparency disabled**, all with known zero texture
  window. These opcode counts do not establish texel opacity/STP absence.
  There are **111** normalized page/CLUT signatures. Numeric normalization removes
  only tpage ABR bits (source key `tpage & 0x19f`), not texture depth/page bits.
- **2,448** packets fit one unambiguous, structurally accepted named rectangle
  by source key, exact CLUT and per-corner UV containment, across **19** record
  indices: 31 (744), 34 (1,188), 35 (12), and 84–99 (504 combined).
  This join does **not** distinguish track from sky, cars or HUD, or prove the
  filtered footprint stays within authored image ownership. No candidates were
  called road/wall images just because their UVs fit.
- **Certified track AF packets: 0 (not established).** Cache hit/rebuild simulation
  is explicitly blocked, not a zero-hit simulation or a proof that AF is useless.
  Writer record counts (24 native uploads, 12 STOREs) are available, but source/
  palette write frequency for an eligible track material cannot yet be assigned.
  The proposed one-entry/one-rebuild-per-OT budget remains unqualified.

## Source guide and smallest next discriminating read

1. `tools/prepare_assets.py:55-74` defines DD.DAT's 40-byte catalog and sector
   origin. `src/game_race_start.c:264-311` relocates LEVEL/STATIC directories and
   installs **STATIC first section** as the named lookup table.
   `src/draft_agent1.c:248-291` walks 26-byte names (first-match behavior; missing
   name returns the previous record). `game_pres_selection.c:76-82` and
   `game_race_frame_animation.c:21-29` use independent dimensions/origin fields.
2. `src/draft_agent1.c:43-57` loads the two VRM descriptors without declaring
   logical subimages. The largest upload extent is not road texture ownership.
3. The missing track provenance is in the **circuit-stream object path**, not
   another guess at LEVEL.DAT sprite bounds: `src/game_race_start.c:1406-1417`
   loads LEVEL1/CIR1.DAT; `game_race_scene.c:148-177` obtains one section pointer,
   RNC-decompresses it, then reads object offsets at **decoded section +724**.
   `src/draft_agent2.c:28-51` specifies RNC header validation/decoded size (+4..7,
   big-endian). CIR1 was catalog-located (296,968 bytes), not decoded in this task.
4. **Next smallest read:** select one CIR1 section directory entry; validate its
   bounded RNC header/extent; decode only that section in memory. Follow one
   object's relative **+48 face-stream** (and +44 vertex source bounds), then
   read group count/kind and one face's **+2 CLUT / +6 tpage / UV fields** using
   `src/game_race_scene_packets.c:60-86,164-174,191-212` and
   `game_race_scene.c:34-64`. Match that producer-owned face to an independent
   named rectangle (not its UV envelope). Export only numeric identity/counts.
   This discriminates whether any current named rectangle belongs to original
   track geometry, instead of relying on capture packet opcode alone.
5. Even a successful CIR join still needs authored gutter/addressing evidence
   and full decoded footprint zero/STP checks before AF eligibility; it supplies
   neither automatically. Original packet/OT/depth validation must also survive:
   `live_native_race_gpu.inc:398-415` verifies full packet words, while the legacy
   capture reader (`tests/live_native_race_gpu_capture.inc:15-78`) has no material
   identity/depth-producer records. No new hardware run is needed for that gap.

## Boundedness / stop gate

Reader bounds: each loose/selected member <=1 MiB; archive <=64 MiB; capture
<=16 MiB, records <=262,144, record payload <=1 MiB, packet records <=32,768 and
<=4,096/OT, region/material summaries <=512, directories <=256 entries. All
inputs open read-only; output must be an exclusive new directory below this
metadata evidence root. Unknown command spans invalidate window knowledge.
Malformed offsets, header overlap, aliases, truncated data and absent sentinels
fail closed; unsafe named rows are retained numerically but excluded from joins.

Task 1 evidence delivery stops here, **partial**: real road/wall material identity,
addressing/gutters, opaque expanded mip footprints, validated producer/depth join,
source/palette dependency frequency and useful bounded-cache coverage remain
unproved. Tasks 2–4 remain blocked and unauthorized. AF16 capability remains DONE.
