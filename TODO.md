# Switch graphics and performance backlog

Status after the default-on `v0.2.5` rebuild. Checked items are shipped or verified within the scope stated; they do not imply full hardware coverage. Eligible solo races now use GPU rasterization and presentation-only perspective correction automatically. Preserve stock gameplay, timing, game-visible VRAM, and geometry settings. Keep `DATA/` and saves untouched and isolate future experiments in local test builds.

## Completed release baseline

- [x] **Default solo GPU rendering:** Ordered tiled rasterization is enabled automatically for eligible solo races, with no marker files. Unsupported modes and recoverable failures retain the stock path. Extended car LOD and track distance still exclude this path.
- [x] **Perspective correction:** Eligible track triangles, quads, near subdivision leaves, and unsplit near parents use matched projection depths. The owner reported the close-up building skew gone in the OLED test build; exact default-on release hardware coverage remains open.
- [x] **Correctness gates:** Host tests cover ordering, texture behavior, scanout, exact game-visible readbacks, and stock VRAM handoff. Both ANGLE backends passed the relevant fixtures; these are not Switch runtime tests.
- [x] **v0.2.5 publication:** Rebuilt with the game icon and launcher metadata, updated documentation, and verified the public release asset against the local NRO. Retail data is not included.
- [x] **Local restore point:** Empty main checkpoint `0dc2018` preserves the default-on release source tree. This checkpoint is local, not pushed.
- [x] **Build cleanup:** Removed stale test NROs; retained the current release, active SD-ready package, and v0.2.4 rollback. Private evidence was preserved outside the repository.

## Next priorities

1. **Verify the exact default-on NRO on OLED:** Launch without either legacy marker, then check several solo circuits, near scenery, crowded starts, collisions, pause, race finish, restart, saves, and return to menus. Confirm GPU ownership and any fallback from the dated log.
2. [x] **Lifecycle transitions under GPU ownership:** The owner reports completing HOME/return, sleep/wake, dock/undock, and repeated transition testing in races and menus on the current build.
3. **Measure hitches before optimizing:** Separate startup shader/ownership cost, CPU scene work, dispatch and readback cost, presentation waits, and audio overruns. Record tail frame times as well as averages; preserve the original race update cadence. Do not attribute slowdowns to collisions or GPU saturation without evidence.
4. **Keep the GPU path reliable:** Expand regression coverage for race transitions, unsupported commands, texture feedback, and failure/handoff boundaries before broadening renderer eligibility.
5. **Evaluate optional image improvements separately:** True geometry MSAA, actual race-texture anisotropy, bounded tessellation, and a sharp independently rendered FPS overlay. None is established as an integrated release feature by the perspective fix.

## Code navigation and tooling

- [x] **Ix trial:** Mapped the clean main checkout and used symbol context, callers, impact, and source queries without changing tracked code.
- [ ] **Ix coverage:** Determine how to index or otherwise account for C `.inc` implementation files and generated code. The renderer integration include was absent from the graph, and a scope query resolved to a declaration. Treat graph impact ratings as incomplete until these gaps are checked.

## Resume and dock transitions

- [x] **HOME/sleep:** The owner confirmed the combined active-clock build recovered. The subsequent OLED hot-dock test kept GLES active, rebuilt at 1080p, and returned to about 60 submissions/sec.
- [x] **Current-build lifecycle testing:** The owner confirmed completing HOME/return, sleep/wake, dock/undock, and repeated transition testing under GPU ownership.
- [ ] **Lifecycle diagnostics and applet fallback:** Measure transition hitches and audio overruns separately; applet fallback remains unverified. See [earlier release evidence](PLAN.MD#v024-release-evidence).
- [ ] **Next graphics work:** Evaluate automatic software scaling across up to three cores separately. The standalone OLED graphics probe confirmed 16× anisotropy and exact 2×/4× MSAA; neither is integrated into the race renderer. Tessellation remains a prototype, not a release setting.

## Graphics

- [x] **Near-track perspective correction:** On by default in the [eligible solo GPU path](switch/graphics.md#solo-race-renderer). The owner confirmed the close-up skew was gone in the opt-in OLED test build.
- [ ] **Solo GPU renderer coverage:** Compare the exact release NRO against stock on more circuits and cameras. Check dock transitions and HOME/sleep separately and measure pacing and audio overruns. Do not infer visible coverage from metadata or submission counts.
- [x] **Car LOD:** Shipped opt-in `CAR_LOD: EXTENDED`. The original near model and its effects stay visible slightly farther out. The docked OLED test logged both near and far draws.
- [ ] **Car LOD comparison:** Compare `STOCK` and `EXTENDED` with `NEAREST` and stock track distance. Check near-model effects, crowded grids, collisions, and frame time.
- [x] **Track draw distance:** Shipped opt-in `TRACK_DISTANCE: EXTENDED`, limited to already-loaded track scenery. The docked OLED test logged nonzero extra geometry.
- [ ] **Track distance coverage:** Check long straights, lap wraparound, and more circuits. Compare section-cache stats and frame times against `STOCK`. Extending section streaming itself remains future work.
- [x] **Smoothing:** Shipped optimized race-only bilinear filtering with horizontal sample and blended-row reuse on the software path. `NEAREST` remains the default.
- [ ] **Anisotropic texture filtering:** Prototype opt-in `ANISOTROPIC_FILTER: OFF|x2|x4|x8|x16` in `settings.yaml`, defaulting to `OFF`. Evaluate filtering actual race textures during rasterization, not the finished 2D frame. Check renderer support and cost, fall back to stock when unsupported, and report the effective level. Compare road texture clarity at shallow angles and frame pacing in handheld and docked modes. Leave movies, menus, loading art, and HUD unchanged.

## Docked x4 and loading

- [x] **True docked x4:** Shipped GPU scaling from the source-sized image to a centered 1280×960 viewport on a 1920×1080 output. The docked OLED playtest averaged 59.7 race submissions/sec with no failed submissions and exited cleanly. The CPU fallback remains available.
- [x] **RAM preload:** Shipped bounded raw-file caching during the launcher splash and original race loading screen, with independent stream cursors and SD fallback. The docked test cached all three opening STRs and 13 selected race files; race setup opened 10 files from RAM.
- [x] **Return-to-menu loading:** Shipped the original loading disc with a three-turn hold. The docked run completed all 192 target fields.
- [ ] **Isolate preload gains on hardware:** Compare GPU x4 with and without preloading, keeping track, cars, and settings fixed. The combined test reached `INTRO.STR` exhaustion in about 55.1 s but still logged a roughly 166 ms gap around race start. Docked x3 remains a reference (59.7 race submissions/sec, 55.1 s intro, 3.27 s return-to-menu hold). The GPU x4 return-to-menu hold took about 4.46 s in the tested run.
- [x] **Handheld multi-race smoke test:** The Nov 21 run used the pre-release test NRO reporting `0.2.2`. It completed four consecutive races across four tracks at 59.6 display submissions/sec overall, with zero failed submissions. The extended track pass drew extra geometry on all four tracks, race preloading cached 13/13 files each time, and the run saved, completed the 192-field return-to-menu hold, and exited cleanly.
- [ ] **Finish hardware coverage:** Smoke-test the exact default-on `v0.2.5` NRO in handheld and docked modes, explicitly verify intro skip, and test applet memory/display fallback. Older multi-race tests do not establish coverage of the new renderer. Keep the diagnostics for output dimensions, backend, cache bytes and hits, and loading timings.

## Parallel work

- [x] **OLED core diagnostics:** The full-memory run logged the available core mask and successful worker creation. Applet-mode verification remains open above.
- [x] **Persistent display worker:** Shipped opt-in `DISPLAY_WORKER` for software bilinear scaling. It splits output rows and finishes before the main thread presents, without adding a queued frame. Docked GPU scaling does not use it.
- [ ] **Isolate the software worker's benefit:** Compare the same optimized bilinear scaler with the worker off and on, using the same track and settings on the software path. Check output equality, average and tail blit time, worker waits, submission gaps, race iterations, audio overruns, and clean exit. Use about 60 submissions/sec and 30 race iterations/sec as the reference. Profile other candidates before threading them; keep physics, AI, SPU/CD callbacks, and the software rasterizer on the main thread.

## Logging settings

- [x] **Disable logging:** The app reads `LOG: false` before opening any session log. Saves and the FPS overlay remain independent.
- [x] **Cumulative log levels:** Added `FATAL`, `WARN`, and `TRACE` while keeping `ERROR`, `INFO`, and `DEBUG` compatible. Host tests check every level and threshold.
- [ ] **Logger hardware check:** Verify `LOG: false` creates no new file on the Switch. Use a short `TRACE` run for bug reproduction and compare with `DEBUG` if timing matters.

API references: [libnx threads](https://switchbrew.github.io/libnx/thread_8h.html) and [Switchbrew kernel services](https://switchbrew.org/wiki/SVC). See [PLAN.MD](PLAN.MD) for fidelity and hardware checks.
