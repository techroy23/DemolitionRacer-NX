# Standalone anisotropic-filter probe — current subplan

Scope: one focused correction pass for accepted review findings I1/I2. Sole main
checkout; no game/production changes, dependencies, push or release. Hardware
support and integration remain unverified. Checkpoint: `3ac79d7`.

- [x] Read complete independent review and actual mutation evidence.
- [x] Preserve new baseline: 7,174 files / 6,040,580,072 bytes; original package,
  review evidence and generic outputs protected. Authorized ledger update has a
  separate before-copy in review-fixes; original report stays unchanged.
- [x] I1 RED: each writer filtered panel versus fresh post-write decode oracle;
  independently suppress second mip generation on both ANGLE drivers.
- [x] I1 GREEN: actual per-level GPU mip-work witnesses and panel assertions;
  small tested commits.
- [x] I2 RED/GREEN: standalone-only bounded backend diagnostics into the real
  saved-report path; actual compiler/link/readback failures and truncation tests.
- [x] Clean separate Switch build, reviewed package identity/hash/ELF/RomFS checks.
- [x] Full configured host suite, old/new mutation gates and canonical parity;
  restore/check protection, update report and final artifact instructions.

Latest tested commit: `c8ef8d9` (standalone sink/oracle integration).
Current: clean reviewed NRO packaged; **43 host tests pass, no skips** including
both ANGLE drivers, nine mutations per driver and actual saved diagnostic files.
ELF64/AArch64, zero unresolved symbols/RomFS; source/package bytes match.
NRO: `dist/anisotropic-filter-probe-reviewed/AnisotropicFilterProbe.nro`
SHA256: `2f3b875a55a561aeb838c6a752b5a29a887202e8cfd43a7c135b033195fbcff0`
Size: 5,926,968 bytes. Prior package/review evidence remains unchanged.
Final gates complete: broad stable 34-stream /183,254,160-byte parity, existing
hooks/cache/presenter/native OT/flare regressions, full protected-manifest equality
(7,174 files /6,040,580,072 bytes after exact generic-output restoration).
Correction report: `_build/evidence/anisotropic-filter-probe/REVIEW-FIX-REPORT.md`.
Hardware evidence received: `dist/anisotropic-filter-probe-reviewed/AFProbe_2026-12-02_19-39-58_00.log`.
Verified actual Switch GLES 3.2 / Mesa 20.1.0-rc3 / NV120 advertises and exercises hardware AF16.
11 positive cases PASS; six intentionally unsafe cases decline; seven writer oracles exact.
Both canonical diagonals pass full VRAM/STORE/handoff checks; report truncation/drops are zero.
Next: narrow game integration plan for validated opaque track texture boundaries and cache invalidation.
Game AF remains unimplemented. Visual quality, lifecycle and gameplay performance are not established by this log.
User requests lower token use: reuse existing evidence; run only directly relevant correctness/build gates.
Do not repeat broad suites or launch extra review/persona cycles without a specific risk or changed dependency.
Evidence: `_build/evidence/anisotropic-filter-probe/review-fixes/`.
Deferred M1: host TIME_UTC spans descriptive only, excluded from performance acceptance.

## Track AF integration — planning only (after cd7a47d)

Historical probe/correction entries above are preserved; their earlier unverified
hardware status is superseded by the received Switch AF16 PASS, not by game integration.

- [x] Inspect actual HEAD `cd7a47d`, approved spec/probe plan, audit risks and target log.
- [x] Trace loader metadata, track producer/depth/OT trust, current presentation
  sidecar, all backend writer entry points and shared GL buffer/state hazards.
- [x] Save four-task gated plan: `docs/superpowers/plans/track-anisotropic-filtering-integration.md`.
- [x] Record source-line evidence: `_build/evidence/track-af-integration/PLAN-EVIDENCE.md`.
- [x] Self-review plan against approved stage-2 contract; documentation-only diff
  and explicit staged paths inspected before local commit. No tests/builds/probes rerun.

Current microstep/outcome: documentation ready for design review. Named 26-byte
texture records exist, but their association with real track materials and safe
addressing/gutters is not proved. **Nonzero real-game AF eligibility remains unverified.**
VRM upload rectangles and per-packet UV extrema cannot supply that proof.
Next gate: plan approval, then Task 1's bounded read-only one-track metadata
extraction and validated packet join. Stop if no trusted image mapping/nonzero
coverage under the proposed one-entry/one-rebuild-per-OT budget; do not ship an
all-fallback setting. Tasks 2–4 remain blocked until that evidence passes review.
Capability gate DONE; visual quality/performance/lifecycle still unknown.
Documentation commit: this commit (resolve with `git log -1 -- subplan.md`). Latest
actually tested renderer/probe code remains `c8ef8d9`; planning baseline `cd7a47d`.
No production/settings changes or new NRO; no empty checkpoint needed for docs.
Future production work requires approval plus the required empty checkpoint.
Six pre-existing untracked Switch test-output directories remain untouched.

### Approved Task 1 — metadata extraction

- [x] User approved Task 1 only; verified staged index empty and tracked worktree
  clean, then created required empty checkpoint `d60177a` before code.
- [x] Verified installed Python 3.14.9; no installs, renderer/settings/build changes.
- [x] Located LEVEL1/LEVEL.DAT, STATIC/STATIC.DAT and VRM inputs in DATA/DD.DAT;
  inspect members in memory (do not extract assets). Existing private DRRCAP1
  `evidence/local/DRACER-dist-evidence-2026-11-25/racecap-v1.bin` is readable.
- [x] RED/GREEN bounded parsers; actual one-track run and selected input hashes.
- [x] Report numeric associations/remaining gates; update Task 1 checkboxes and commit.
- [ ] Certify a real track road/wall image, addressing/gutters/opaque footprint and
  validated producer/depth provenance; qualify nonzero bounded-cache hits/rebuilds.
  **Blocked; Task 1 is partial, not complete.**

Ruling: use archive-member input as well as loose-file CLI inputs, because the
local source assets are packed in DD.DAT. Read-only catalog semantics reuse
`tools/prepare_assets.py`; no asset export. Capture can establish packet numeric
candidates but has no producer-depth/material provenance, so must not certify AF.
Current microstep: extractor implemented; focused RED→GREEN now **17 tests PASS**
(exit 0), including malformed/aliased directories, zero/wrapping dimensions,
VRM payload aliases, duplicate lookup names, overlap chains, embedded E2 window
state, bounded capture records and read-only/exclusive-output CLI behavior.
Actual first run (`metadata/level1-task1-01/metadata.json`) succeeds: 100 named
records; input archive/capture SHA256 before/after equal; no certified track AF.
A missing raster-state seed in the synthetic positive fixture was corrected
before GREEN (unknown window correctly declines). Actual STATIC records 27/37
share a lookup name: original strict reader stopped; bounded numeric inventory
now marks BOTH unsafe instead of aborting unrelated records. Duplicate and
transitive-overlap regressions were observed RED then GREEN. E2-behind-NOP
regression also failed before the command-span fix.
Source/test microcommit: `c6777dc` (explicit extractor/tests/subplan paths only).
Final actual run `metadata/level1-task1-02/metadata.json`: exit 0, selected input
archive/capture hashes equal before/after, final numeric metadata equals -01.
Findings/source guide: `_build/evidence/track-af-integration/metadata/METADATA-REPORT.md`.
100 named records, 98 structurally unflagged; 24 OTs /25,824 packets; 2,448
numeric matches across 19 named rectangles. **Zero certified track AF consumers**:
legacy packet capture has no material/depth producer identity; no addressing/
gutters or opaque expanded mip footprint proof. Cache simulation deliberately
not run; cannot qualify hit/rebuild coverage for an unproved material.
Next smallest discriminating read is one LEVEL1/CIR1.DAT RNC section, decoded
+724 object-offset table, one object's +48 face stream (+2 CLUT/+6 tpage), not a
fabricated LEVEL.DAT bound table. See report source citations; this is recorded
for the parent's next decision, not executed here. Plan Task 1 remains partial.
Current microstep: focused findings/docs commit (this commit); private generated
JSON/raw assets remain unstaged. No new renderer, YAML, build or hardware probe.
Tasks 2–4 remain unauthorized and blocked.

### Approved single CIR1 section provenance follow-up

- [x] Verified empty staged index/clean tracked tree; required empty checkpoint
  `d37e0a8` before code. Existing six untracked output directories preserved.
- [x] Located CIR1 member and first section (index 0); project RNC2 decoder is
  `src/draft_agent3.c:455-786`. Reuse that algorithm in an isolated bounded host
  helper, not a replacement decompressor or renderer build. Existing GCC found.
- [x] Focused reader tests RED/GREEN; decode only selected section in memory.
- [x] Trace bounded object/face provenance and attempt independent region/opacity;
  explicitly retain unknown addressing/gutter and live depth/OT gates.
- [x] Selected-input hash equality, source guide/report, explicit-path commits.
Current outcome: reader/tests microcommit `2e71023`; seven focused tests PASS;
final existing metadata-parser regression run once: 17 PASS (exit 0).
Actual section 0 decoded using the
existing project RNC2 function with packed+decoded CRC checks (6,822→16,492
bytes). Checked eight objects within this section only: no named rectangle
association. Final numeric output: `section/cir1-section0-02/section-metadata.json`;
archive SHA256 unchanged. First face is object 0 /offset 1124, kind 1,
page 29 /CLUT 350. Same-source/CLUT named-record list is empty, not merely a UV
containment miss. Source page-domain snapshot has 49,408 opaque and 16,128
unknown texels, zero observed transparent/STP; page domain is NOT an image
boundary or a complete opaque AF footprint. Keep this gate unproved.
Scoped compiler child PATH fixed the DLL lookup issue; no installation/system
configuration change. Prior -01 output retained; -02 adds precise numeric
source evidence, never UV/geometry/pixel dumps. Bounded scan count: 133 faces,
12 source page/CLUT signatures; all exact named-source matches absent. Source
face provenance is established, but independent track image ownership is not.
Findings: `_build/evidence/track-af-integration/section/SECTION-REPORT.md`.
Next decision: independent authored logical image/island extent and addressing/
gutter rule for page 29 /CLUT 350; descriptor location is unknown. More section
or UV-envelope scans cannot substitute for this proof. Task 1 stays partial;
live packet/depth, complete opaque footprint and cache-coverage gates unproved.
Current microstep: human report/plan/subplan docs commit (this commit), explicit
paths only; private numeric output and generated helper unstaged. Stop here,
before Task 2; no production/settings/NRO changes.

### Approved page 29 /CLUT 350 layout-policy investigation

- [x] Verified HEAD `eb8df7e`, empty index and no tracked modifications; existing
  six untracked output directories preserved. Documentation-only investigation:
  no helper edits, asset reads, section re-decodes, builds or tests required.
- [x] Trace exact VRM/LEVEL configuration, circuit-loader and face-producer read
  paths; compare canonical window/page/CLUT fetch semantics with the existing
  projective presentation branch.
- [x] Read official EXT anisotropy and ES textureGrad references for the narrow
  non-mip/explicit-gradient question. Complete mips are the selected high-quality
  plan, not a universal prerequisite for all hardware anisotropic filtering.
- [x] Save bounded source guide, distinguish address-field filtering policy from
  artist-intended image ownership, present two concrete design decisions.
- [x] Update plan gate and commit human findings/subplan only; stop before code.
Outcome: no independent packing/gutter/rectangle rule evidenced in this selected
chain; source-defined periodic address field is nevertheless complete. Asset
ownership is required by the current no-atlas-mixing promise, not by all AF APIs.
Report: `_build/evidence/track-af-integration/layout/LAYOUT-REPORT.md`.
Recommended first decision A: opt-in base-only textureGrad address-field policy,
full actual-domain zero/STP-free gate, mandatory nonzero track application and
AF-vs-AF1 effect. Possible zero eligibility/effect must stop honestly. Decision B:
explicit whole-page mip field, with a separate required approval if neighboring
RGB zero/STP categories may mix while canonical coverage/masks stay exact; visual
fringe/atlas risks documented. Either changes the old author-boundary promise;
neither is authorized for implementation here. Retaining old strict contract is
also an explicit choice. No unbounded descriptor-search or repeated decode next.
Current microstep: documentation commit (this commit), explicit three markdown
paths; Task 1 remains partial under unchanged contract, Tasks 2–4 blocked.
No tests needed/run (no parser/code changes); no new DATA/DISC reads, helper,
asset hash measurements, section decodes or hardware probes. Prior evidence/hashes
reused; no production/settings/NRO changes.

### Approved policy A — execute front-loaded qualification

- [x] Actual HEAD `3af34f3`; index empty/tracked tree clean. Required empty code
  checkpoint `a99c894`; six pre-existing untracked outputs preserved.
- [x] Spec/plan amended to approved base-only periodic address-domain policy A;
  artist-boundary gate superseded, whole-current-domain zero/STP gate retained.
- [x] Focused RED/GREEN base-only host effect using existing probe shaders on
  both ANGLE drivers; AF1 control and actual maximum readback (16).
- [x] Full private capture seed inspection: eight of 12 known original section-0
  page/CLUT domains are entirely opaque; four contain STP and must decline.
  No persistent-rejection proof needed: decisive all-reject stop condition is false.
- [x] Implement bounded module/changed-path gates before experimental candidate.
Current outcome: focused test initially RED for missing fixture, now PASS.
OpenGL ANGLE AF1-vs-AF16 differs at 4,461/8,192 pixels; Vulkan at 3,590/8,192.
Both AF1 controls exact; all 65,536 wrapped centers exact, full source SSBO exact,
base/max level 0 and one allocated level, no mip dispatch. Evidence:
`base-policy/base-effect-7j8cdtnj/`. Full-seed page29/CLUT350 is 65,536 opaque,
not the old partial two-VRM snapshot. Other eligible source keys: 13/212,
13/213,28/347,29/348,29/349,30/354,31/474. This is material-domain qualification,
not a claim that private capture contains validated live depth sidecars.
GPU core next unit implemented and tested: one base-only color image, GPU zero/
STP reduction, one rebuild/OT, conservative source+CLUT invalidation on direct and
native writer bounds; queued JOB/INPUT not reused for decode. Separate cached AF
program variant and borrowed-state save/restore (unit/sampler/image/SSBO range).
Memory: 262,144-byte image +544-byte SSBO (4 validity,28 counters,512 per-OT job
witness), justified by MAX_JOBS=4096. No per-packet readback/drain; END counters
only when logging is enabled. Both ANGLE integration fixtures pass canonical
full VRAM +512 STORE +handoff, genuine applied pixels, changed-palette fresh
oracle, same-valued upload/fill/copy rebuilds, zero/STP/window/SEMI/untagged/budget
fallback, x32→x16 clamp, state restoration, missing-extension/allocation failure,
foreign-context refusal, borrow protection and second-race fresh resources.
Direct-write invalidation suppression mutation is killed by the same-value
rebuild assertion. Latest GPU evidence `base-policy/integration-ygsmuy_m/`.
Settings helper RED missing API→GREEN: absent/OFF/invalid/duplicate/malformed,
LOG false and ignored MSAA/TESSELLATION; `base-policy/settings-hh1ii_07/`.
A new test initially queried SAMPLER_BINDING through unsupported indexed get;
fixed the fixture to use the existing probe's active-unit query, not production.
Current outcome: GPU/settings core committed `0385ba3`; runtime wiring now tested
with the actual original producer and native OT hooks. Resume checkpoint
`4730a67` was made with an empty index; the two carried-over runtime edits were
ours and intentionally remained uncommitted (checkpoint did not back them up).
New focused producer test runs AF1/AF16 on both drivers: one original-producer
job /1,756 applied pixels /one rebuild; AF1-vs-AF16 RGBA hashes differ on each.
Canonical feedback/STORE/handoff checks from the existing fixture still pass.
One bounded END summary is emitted when enabled; none when reporting is OFF.
New cache-hit/AF-extra-submit counter assertions observed RED for missing fields
then GREEN; same-value invalidation mutation still killed. OFF no longer calls
AF-specific zero-name deletion functions. Latest evidence:
`base-only/producer-pbpdeqed/`, `base-policy/integration-k11xemtq/`.
The producer fixture uses synthetic texture/geometry through original code;
this is not a claim of measured retail-route AF coverage on Switch.
Ruling: retain prior base-policy evidence, direct new final outputs to base-only
and package only `dist/track-af-base-only-test/` (newest user instruction).
Current outcome: runtime/counter commit `6505221` tested; isolated program-cache
regressions PASS on both drivers with -Wall/-Wextra/-Werror, no generic outputs
changed (`base-only/program-cache-01/`). Original producer AF tests also verify
one bounded END summary enabled, none when disabled, including drained END.
Added explicit `ANISOTROPIC_FILTER: x1` AF1 base-linear control for a future exact
hardware comparison without another NRO build; existing x16 files/defaults are
not edited. Settings assertion observed RED (x1 returned OFF) then GREEN
(`base-only/settings-4xzq46es/`). This is a control, not an AF-effect claim.
Current microstep: small tested AF1 parsing/control commit, then frozen-source
original-shader 34-stream OFF differential and isolated clean Switch build.
Default Python has no Pillow; verified existing native Python 3.14.9 venv imports
PIL.Image and will be used for artwork. No install, user YAML, asset or stable
package changes; no hardware/FPS claim.

### Final local gates and cached-AF reacquisition

- [x] Frozen OFF differential against `3af34f3`: 34 streams /183,254,160 bytes
  exact on both ANGLE backends (`base-only/final-off-parity-01/`).
- [x] First isolated clean Switch build/ELF/package checks passed at `f6fccbf`;
  superseded staging candidate retained until final cache-fix build is verified.
- [x] Added same-valued native primitive/FILL/UPLOAD/COPY writes between two tagged
  triangles: only the first may apply AF; later dirty sampling falls back when
  the one-rebuild budget is spent. Both drivers pass.
- [x] Cached-program poison test observed RED: first serial CLUT upload after
  AF reacquisition was skipped with persisted batch mode. Minimal AF-setup-only
  reset of batch/AF-use uniforms now GREEN on both drivers; same-value mutation
  still killed. Evidence `base-only/integration-nunrqqea/`.
- [x] Numeric-only full-seed qualification persisted at
  `base-only/capture-qualified-01/results.json`: eight/12 opaque domains,
  input capture/section metadata hashes unchanged. No live depth/epoch claim.
Current microstep: commit tested cache fix, then one fresh isolated final build,
package README/report and update plan completion. Prior OFF differential remains
valid: only AF-requested setup changed since it; shared raster/OFF source is
unchanged. No repeat broad suite or standalone probe. Required initial code
checkpoints `a99c894`/`4730a67` remain recorded; no user settings edits.
Next gate: final candidate package checks, then matched hardware AF1/AF16 effect,
nonzero validated live-track coverage, borders, two-race/results and lifecycle.

### Local candidate delivered; hardware acceptance remains open

- [x] Tested cache fix committed `77c17ac`; final clean isolated Switch build
  `base-only/cache-reset-final-02/` exits 0 with no warning:/error: matches.
- [x] ELF64/AArch64, zero undefined symbols and RomFS, exact embedded AF shader,
  required runtime symbols and package/build byte equality verified.
- [x] `dist/track-af-base-only-test/` contains only NRO+README. Final SHA256:
  `183032e11292807d3c6d97d751c5437f1c69c6d333b7c1595be825f5fdff2fd9`.
  Source is `77c17ac`; documentation-only delivery commit does not alter binary.
- [x] Final build selected-file before/after hashes unchanged (DATA, private
  capture, reviewed probe, original switch/build NRO, icon/splash). Previous
  staging candidate backed up; prior evidence/builds and user YAML preserved.
- [x] Spec, integration plan and graphics note distinguish candidate from release.
  Detailed proof/commits/limitations:
  `_build/evidence/track-af-integration/base-only/BASE-ONLY-REPORT.md`.
Current microstep: local qualification/package COMPLETE; no further local test,
probe or metadata cycle needed. Latest tested production commit `77c17ac`.
Next gate: user's matched Switch run with existing x16/settings, actual nonzero
validated applied jobs/pixels, independent AF1-versus-AF16 optical effect, atlas
borders, startup/results/repeat and lifecycle/audio/cost. No target/FPS claim.
No local blocker; AF feature acceptance is PENDING hardware, not all-fallback
success. No push/tag/release/install or stable-NRO/settings replacement.

### Hardware follow-up: first-race black interval (read-only diagnosis)

- [x] Parsed both returned logs fully (18-38-23:5,049 lines; 18-46-52:4,737).
  Four real races prove nonzero AF application: 453,075 jobs /35,359,676 pixels;
  overflow=0, no severity/positive-failure matches, both apps exit 0.
- [x] Major cold interval isolated before seed/dispatch: open+AF configure
  6,009,756 /6,086,841 us on first races versus 58,258 /62,113 us on seconds.
  Base-open trace is only about 57 ms and already a non-AF cache hit. Unpublished
  AF setup/call residual is 5,952,654 /6,030,256 us cold versus 1,953 /3,983 warm.
- [x] Source confirms splash prewarms only non-AF perspective, while configure
  first acquires separate AF raster/decode programs. GPU startup snapshot is
  copied before configure, so AF spans are missing (not recorder drops).
- [x] Loading/preload precedes the block; first submit CPU time is 8–14 ms.
  Cold audio-overruns 360/365 versus warm 4/7 remain a regression signal.
Current microstep: diagnosis COMPLETE, no production edits/build/settings/NRO.
High-confidence cold-AF-setup cause; compile/link versus allocation/use still
needs bounded AF spans. Proposed next narrow unit: requested AF-pair visible
prewarm with existing generation/failure/state rules plus correct trace publish,
compute-count host lifecycle RED gate; cost moves earlier, not disappears.
Hardware optical AF1/AF16, border quality, cost/audio and lifecycle remain open;
nonzero real-route application is now proven, not complete AF acceptance.
Evidence: `_build/evidence/track-af-integration/base-only/FIRST-RACE-REPORT.md`,
`FIRST-RACE-TIMELINE.json`, `FIRST-RACE-ATTEMPTS.md`. Input logs preserved.

### Requested AF startup prewarm fix (approved implementation)

Required empty checkpoint `4391d4c`, index empty, prior six untracked build
folders preserved. Tight lifecycle RED reproduced with real ANGLE: existing
launcher/base prepare followed by first configure compiles the missing AF pair;
`compute_attempts==warmed` fails before the first race. No missing-API fake RED.
Current microstep: implement requested-pair link-only splash prepare, preserve
fallback/OFF/generation latch/GL state, and publish bounded AF startup timings.
Next: narrow cache lifecycle GREEN on both drivers, changed-hook correctness,
one proportional OFF check and isolated clean candidate; no secondary-gap work.
Outcome: GREEN on both ANGLE backends, four targeted tests total (startup/cache,
settings, AF integration and original producer/native hooks). Both races have
zero new compute compilations after requested prewarm; OFF allocates/prepares no
AF pair, disabled new AF timings make zero clock calls, failure cleanup/latch,
generation change, uniform resets and published cold/warm/failure spans pass.
Evidence `startup-prewarm/cache-plm6yymc/`, `integration-k8ihreh7/`,
`producer-cwjq8efh/`, `settings-gob9_qi9/`. Proportional OFF differential versus
`a65dd06`: four full VRAM/sidecar/scanout/STORE/handoff streams /20,718,016 bytes
exact on both drivers (`startup-prewarm/off-parity-02/`). First parity harness
attempt stopped before rendering on LF/CRLF comparison; normalize only line
endings, retained failure, rerun fresh output passed. No shader/raster changes.
Current microstep: commit tested startup/trace unit, then isolated clean Switch
build and new startup-prewarm package. Visible launcher may exceed five seconds;
no hardware black-screen removal, compile-only attribution or FPS claim yet.
Tested startup/trace unit committed `41580c5`; isolated clean Switch build exits
0, no warning:/error: matches, selected-file protection equals before/after.
New candidate `dist/track-af-startup-prewarm-test/` verified ELF64/AArch64,
zero undefined symbols/RomFS, exact unchanged AF shader and package/build bytes.
NRO SHA256 `42857ba45540d6df0330485ce155e11bc03dda3491df83e71057110f4ad230f1`.
Prior AF candidate and both hardware logs hash unchanged; no YAML/data/save edit.
Current microstep: local fixed candidate COMPLETE; final documentation commit.
Next target gate: two races/end app/relaunch/two races; compare visible splash,
first-race black interval, new AF prewarm/setup timings, cache hits, overruns and
applied jobs/pixels. AF1-vs-AF16 optics/quality remain unproved. No hardware
success, total startup gain or FPS claim. Report:
`_build/evidence/track-af-integration/base-only/STARTUP-PREWARM-REPORT.md`.

### Initial v0.2.6 publication (superseded: incorrect internal version)

User explicitly accepted the tested startup-prewarm build and authorized source
push plus GitHub release v0.2.6. No rebuild/version patch: runtime source remains
`41580c5`, exact NRO SHA256
`42857ba45540d6df0330485ce155e11bc03dda3491df83e71057110f4ad230f1`
(10,363,905 bytes); internal application version remains 0.2.5, disclosed publicly.
Accepted hardware log 20-11-04: visible AF warmup 5.732214 s, two open/configure
spans 54.661/57.776 ms, AF setup 1.685/1.552 ms, both cache hits; 226,172 applied
jobs /19,129,181 pixels, overflow/presentation failures=0, five audio-overruns per
race, clean exit. One observed run, not universal lifecycle/optical/FPS proof.
Incoming history was audited from remote base `812eb5c`; no binary/private game
payload or detected credential. Existing tracked _build evidence is four human
Markdown source reports, not generated artifacts. New release helpers/evidence,
logs, binary and authentication remain local/ignored; credentials memory-only.
Preserve unexpected user .gitignore edit uncommitted and the original six build
directories. Only release docs are staged. Authorized publication uses atomic
main+v0.2.6 fast-forward, checked draft/NRO allowlist, public latest/readback and
credential-free download/hash verification. Numeric completion evidence/report:
`_build/evidence/release-v0.2.6/RELEASE-REPORT.md`.

### Corrected stable v0.2.6 release (explicit overwrite authorization)

User rejected the wrong internal 0.2.5 publication and explicitly authorized
real v0.2.6 metadata, clean rebuild and replacement of the existing mutable
release/tag. Required empty checkpoint `0433346`; .gitignore user edit and all
prior packages remain untouched. Found one version origin: switch/Makefile VERSION
feeds both -DDRACER_VERSION (startup log) and nacptool display_version. Metadata
regression observed RED 0.2.5!=0.2.6, then GREEN after that single version bump;
artifact regression requires actual packaged title/author/version/log literal.
Current microstep: commit metadata/test, fresh isolated native build and compare
against accepted ELF text/relocations/shaders/art; no AF/pacing/default changes.
New exact rebuilt binary has no new hardware run; original acceptance remains
scoped to its precursor. Replace only existing v0.2.6 after staged digest/public
verification, preserve all other releases/refs, and record completion under
`_build/evidence/release-v0.2.6-corrected/RELEASE-REPORT.md`.
Metadata/test commit `4b25c0e`; clean isolated build PASS, protected files equal.
Actual artifact tests: NACP Demolition Racer/An2Kin/0.2.6, compiled startup 0.2.6
(and no old startup literal), ELF64/AArch64, undefined=0, RomFS=0, exact package.
Three narrow tests PASS (source version, actual packaged version, startup cache).
Compared accepted precursor: .text 4,914,736 bytes exact; RELR 4,048 bytes exact,
REL/RELA empty; same shaders/icon/splash. .rodata differs one version byte and
NACP differs only at display-version digit. New NRO SHA256
`d636e1c31baa32936b26f63dbad6d60c018161efd330a9c389fd7709f06a97f5`.
Current microstep: corrected stable docs/source commit then expected-ref atomic
main/tag replacement and safe temporary-asset/public-download-verified swap.
