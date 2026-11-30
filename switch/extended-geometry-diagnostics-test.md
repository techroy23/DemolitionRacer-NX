# Extended geometry diagnostic candidate (not a release)

## Outcome and scope

Staged `dist/extended-geometry-diagnostics-test/DemolitionRacer.nro`:

- SHA-256: `613b3cb9dfe94bb6f37d826517f79b1d42a56e239ab8cf38447aa9c32b6e1246`
- 10,302,465 bytes; AArch64; no undefined ELF symbols.
- Approved generated icon matches the embedded JPEG byte-for-byte; NACP is
  Demolition Racer / An2Kin / 0.2.5; no RomFS.
- Package contains only NRO, README and SHA256SUMS; no private game data or saves.
- Exact packaged NRO has **not** run on OLED.

Worked only in the existing `main` checkout at `0dc2018e1ca905bfee51cdb79d59a664d2a1fc54`.
No commit, branch/worktree operation, push, tag or release. Preserved existing
extended geometry, profiling and v2 shader edits. Verified 423 protected file
hashes, including every prior dist file, settings, TODO, root README, existing
launch logs and the unchanged raster/submit shaders. The prior v2 candidate
remains `9e7db0fe56fcfdb1a575c89c7beeebd8837795b562b789d36530b91db00fc1a6`.

## Confirmed second-race lifecycle defect

`DemolitionRacer_2026-11-30_21-44-25.log` loads LEVEL1 then LEVEL3 in one launch.
The first ownership tenure restores VRAM normally at 219375 ms when leaving the
solo race (line 479). Its 9982 scanouts (line 489) equal the final borrowed-texture
count (line 1374). LEVEL3 is eligible/platform-ready at 239510 ms (line 559), but
never reacquires ownership. This is not evidence of the same GPU STORE bottleneck
continuing in the second race: that race runs stock CPU raster.

The actual scope exit calls the handoff, setting `live_race_latched=true`; entry
previously updated only `live_race_armed` and never reset the latch. A regression
through generated DrawOTag/StoreImage/present hooks in the same native process
failed at `live_race_armed && !live_race_latched` on second entry before the fix.
The fix clears the latch only on an explicit false->true race scope transition.
Repeated true within the same race cannot clear a stock/failure latch. Host tests
now exercise second and third reactivation, exact VRAM handoff, and rejection of
mid-race reactivation on both ANGLE backends.

The old first LEVEL3 profile (line 560) also retains 57 prior iterations and a
22,053,049 us window across menus. Iteration totals/time, collision totals, actual
submission baseline and CPU/work/read aggregates now reset at race display
transitions. A real-profile-function host regression inserts a long menu and
checks 67 new iterations, 134 submissions and a 2,010,000 us fresh window.

## Startup settings and diagnostics

`switch/settings.yaml` on disk currently requests DEBUG, FPS overlay true, x4,
BILINEAR, worker true, EXTENDED car LOD and track distance, plus legacy x16 AF,
x4 MSAA and x32 tessellation. The file was read and left byte-identical.

Each supported setting now has a separate existing timestamped INFO log record,
e.g. `LOG: DEBUG` and `FPS_OVERLAY: true`. This is normalized parsed configuration,
not raw YAML/comments. Output/drawable-specific scale caps still belong to the
presenter's existing output/viewport logs. The three known unsupported keys get
separate `requested=... effective=OFF unsupported; ignored` records only when
present. Values are restricted to a fixed vocabulary; arbitrary config values
and unknown keys are never echoed. Malformed/duplicate unsupported requests are
safely labeled rather than enabled. Unsupported experimental features remain off.

Parsing still precedes exclusive log creation. A valid `LOG: false` also remains
no-file if a later supported field is malformed or duplicated. Missing settings
use supported defaults; other malformed/duplicate supported fields retain the
existing invalid-settings/defaults policy. INFO and DEBUG respect lower selected
thresholds. Integration tests execute the actual startup and timestamped logger,
checking files, each line/key, defaults, malformed/duplicate input, thresholds,
and all tested no-file cases.

Roughly two-second DEBUG windows now add:

- Per-solo-scope ID, effective GPU/stock owner, armed/latch state and exact reason.
- All-race ID plus level/circuit from the existing actual preload inputs.
- Actual submitted display frames (including repeats), distinct from iterations.
- GPU lowered triangle/rect/fill/upload/copy job counts, explicitly not stock CPU work.
- GPU STORE count/bytes, physical bounding footprint, slowest synchronous CPU read
  duration and rectangle; wrapped reads conservatively span both horizontal edges.
- Existing nested CPU phase/backend elapsed/wait totals and maxima.

Detailed CPU windows and perspective coverage move from INFO to DEBUG. Ownership
activation, exceptional stock handoff and whole-tenure summaries remain INFO.
No per-packet logging, new GL APIs/timer queries, glFinish/fences/drains, shader
changes or cadence changes were added. These are CPU elapsed/wait measurements,
not GPU execution/busy percentages. Original roughly 30 unique race updates/s
remains the reference; repeated display submissions cannot establish stable 60 Hz.

## Source changes made for this candidate

- `src/platform/switch/diagnostics.{c,h}`: bounded allowlisted request metadata,
  per-setting normalized line formatting, explicit no-file preservation.
- `src/platform/switch/platform.c`: per-setting startup INFO, DEBUG bridge,
  actual preload map IDs, race-profile/reset/submission baseline changes.
- `src/platform/switch/live_native_race_gpu.inc`: rising-edge lifecycle fix,
  ownership/reason windows, bounded read/workload aggregation, DEBUG detail.
- `src/platform/switch/race_perf.h`: exported aggregate reset declaration.
- `tests/test_live_native_race_gpu_hooks.c`, `tests/live_native_race_perf.inc`:
  multi-race latch regression and actual diagnostic-window assertions.
- New `tests/test_startup_settings.py`, `tests/test_startup_integration.py`,
  `tests/test_race_profile_lifecycle.py` and this report.

Other pre-existing dirty files remain the owner's prior work, not new shader or
geometry tuning for this candidate.

## Verification / raw evidence

Evidence directory: `_build/evidence/geometry-diagnostics/`.

- `startup-red.txt`: missing per-setting formatter/startup emission observed red.
- `startup-green.txt`: normalized safe settings and logoff cases pass.
- `lifecycle-red.txt`: real second-entry latch assertion fails before fix.
- `lifecycle-green-matrix.txt`: lifecycle fix passes full earlier matrix.
- `profile-red.txt`, `profile-green.txt`: fresh-window regression red/green.
- `detail-red.txt`: required owner diagnostic absent before instrumentation.
- `detail-green-matrix.txt`: final **190** native hook/actual-producer runs pass
  across Chromium 1208 ANGLE OpenGL and Vulkan; includes multi-race and CPU-window
  assertions. Fixture count verified from all 190 `Host GLES:` records.
- `unittest.txt`: final **28** native-host Python tests pass (prior suite was 24).
- Legacy `test_diagnostics.c` separately compiled with -Wall/-Wextra/-Werror and
  executed successfully; no change to its existing cases.
- `native-ot.txt`: actual whole-OT host test pass and AArch64 test compilation.
- `presenter.txt`: production borrowed-texture presentation on both backends and
  actual race STORE consumer success/failure handling pass. Its deliberately
  injected swap/rejection messages are expected fixture coverage, not failures.
- `switch-clean.txt`, `switch-build.txt`: final isolated clean devkitA64 build,
  no compiler warnings/errors. Existing test/release build trees untouched.
- `elf-verification.txt`, `artifact-verification.json`, `verify_stage.py`:
  AArch64/link/icon/NACP/no-RomFS/package byte equality and 423 protected hashes.
- `protected-before.json`, `preserve.py`: protected package/user-file baseline.

Tooling issues resolved: initial host command selected MSYS Python without Pillow;
final tests/artwork use the explicit verified Hermes Python 3.14.9 environment
with Pillow 13.0.0 (system Python315 also lacks Pillow). Native GCC is
`C:/msys64/ucrt64/bin/gcc.exe`; ANGLE is
`C:/Users/An2Kin/AppData/Local/hermes/tools/chromium-1208/chrome-win64`.
Initial SDK invocation lacked usable DEVKITPRO in make's environment; the final
clean build sets DEVKITPRO=C:/devkitPro and PYTHON explicitly as make arguments.
Initial native-hook include lookup was likewise resolved with native DEVKITPRO.
These blocked attempts are not counted as passing tests.

## Pending OLED gate

In one launch, with LOG DEBUG and existing settings/stock clocks: play LEVEL1,
exit normally to menus, then play LEVEL3; include crowded/clear stretches and
normal race exit. Send the new dated log and visual/slowdown timestamps. Verify
ownership activates in both eligible races, fresh second-race windows, preserved
mid-race safety fallback and unchanged visuals. No promise of stable 60-display
cadence, performance uplift or hardware fidelity is made from host evidence.
