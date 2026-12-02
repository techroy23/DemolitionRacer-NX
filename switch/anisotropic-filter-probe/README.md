# Standalone hardware anisotropic-filter probe

This is an asset-free diagnostic, **not game anisotropic filtering**. It tests
whether hardware AF invoked by a GLES compute sampler can preserve an independent
unchanged canonical replay. No game assets, settings, data, saves or game NRO are
loaded. No MSAA, tessellation, manual multi-tap fallback, API change or FPS claim.

## Why run it

Nearest, decoded-color mip/trilinear AF1, and requested hardware AF16 are separate
controls. An oblique color texture should differ between the last two; a prettier
mipmapped picture alone is not AF evidence. Both quad diagonals and equal-depth
controls are shown as four rows of **128x64 panels at 1:1**, nearest presentation.
Small panel size is deliberate. The complete per-case log includes actual
GL/GLSL/vendor/renderer, exact EXT advertisement, queried max, requested/effective/
applied ratio, compile/link/exercise stages, mip/AF pixel deltas, GPU decode
execution generations, epochs and bounded CPU submission/completed fixture costs.

PASS requires actual exercised mip and AF-sensitive differences. UNSUPPORTED
means no relevant context/extension or a deliberately unsafe synthetic case;
INEFFECTIVE OR NOT EXERCISED means no verified AF-sensitive output, not hidden
success. FAILURE includes allocation, shader/compiler/link/readback/parity errors.
A compiler failure remains distinct from a missing extension in stage/reason fields.
Do not equate desktop ANGLE or a successful cross-link with Switch support.

Synthetic cases: 1/2 projective diagonals, 3/4 equal-depth diagonals, 5 palette
write, 6 source write, 7 same-valued committed source write; 8 transparent color,
9 STP, 10 discontinuous window, 11 feedback overlap and 12 memory budget decline;
13 source copy, 14 fill, 15 reseed, 16 same-valued palette write and 17 unsafe
footprint decline. Source-copy uses a real disjoint GPU buffer copy. Fill uses a
bounded committed synthetic upload; it is not a new production GPU fill API.
Same-value rebuilding is witnessed in the actual GPU base decode **and each of
the eight generated mip levels**, not merely a CPU invalidation counter. Every
writer's nearest, trilinear and AF panel is compared separately with an independent
fresh post-write GPU decode/mip build; its extra fixture cost is logged. A changed
nearest panel cannot conceal stale filtered output. These are declared periodic
synthetic texture bounds, **not evidence of real game atlas eligibility**.

The parity fixture executes the unchanged real backend and replay shader, with
and without interleaved probe work. Three prefixes per diagonal compare all
1,048,576 VRAM/handoff bytes; each prefix also checks every byte of each 512-byte
STORE. A known 512-byte upload additionally checks publication independently.
The AF input and canonical replay input are deliberately independent: this proves
coexistence/no contamination, not production cache integration or PS1 raster
revalidation. No AF output is used for guest feedback or STORE.

## Install separately and roll back safely

1. Create `sd:/switch/AnisotropicFilterProbe/`.
2. Copy **only this package's `AnisotropicFilterProbe.nro`** into that folder.
   Keep this README for instructions. Do not rename it to `DemolitionRacer.nro`,
   put it in the game folder, or replace any stable package/settings file.
3. Launch in full-memory application/title-override homebrew mode. Album/applet
   mode is declined; this diagnostic does not guess at its Mesa memory budget.
4. Wait for the bounded synthetic fixture to finish and display its results.
   Press **PLUS** to exit. Dock/undock ends this launch instead of creating a
   second window producer. There is no controller shortcut inside the game.

Rollback: exit the diagnostic and remove only its separate homebrew folder if
wanted. The stable game is unchanged. Keep result logs/screenshots elsewhere
before removing the folder. No external data, config or extra dependencies needed.

## Target evidence still required

After independent engineering review, run once handheld and once cold-docked at
stock clocks. Record mode and whether the four rows are visible without blur or
tearing. Use the Switch Capture button (if supported by the homebrew environment)
or photograph the full result screen; no screenshot support is assumed.

Send the new `AFProbe_YYYY-MM-DD_HH-MM-SS_NN.log` from the separate folder plus the
screenshot/photo and mode. Existing logs are not overwritten; up to 100 suffixes
per second are supported. Log output is bounded to 12 KiB. A write failure is
shown on screen; confirm the installation folder exists and is writable.
Unsupported startup uses a console **only after EGL teardown**, never a concurrent
software/EGL producer. A successful swap alone does not prove visible scanout.

Canonical shader/compiler/link, STORE capabilities/read-format and readback GL
errors are now routed by a **standalone-only compile wrapper** into this same
saved log; there is no global stderr redirection or game source change. Preserve
and send a failure log even when no panels appear. The last line always includes
`report-truncated=0|1`, `dropped-records` and `backend-records`; a reserved footer
survives a full report. `report-truncated=1` means later diagnostic text was omitted,
not that the run passed. Individual oversized canonical compiler/link logs also
carry an explicit `canonical-*-log-truncated=1` marker with required/capacity sizes.
The whole file remains at most 12 KiB. If the log cannot be written, confirm that
the separate installation folder exists and is writable, then preserve the
failure screen/photo instead. Do not discard errors or overwrite the old package.

Also exit/relaunch twice, check HOME/resume and normal exit without asking the game
to run. Actual target capability/compiler/filter effect/parity/lifecycle, matched
performance and audio costs are **unverified until target evidence is returned**.
This probe has no gameplay or audio, so it cannot by itself qualify game cadence
or audio continuity. Production integration requires the separate Task 4 decision
and later real-image eligibility/cache/ordering plan.

## Build and reproduce (existing SDK, no installs)

From the repository root in the devkitPro SDK shell:

```sh
make -C switch/anisotropic-filter-probe DEVKITPRO=C:/devkitPro PYTHON=C:/path/to/verified/python.exe
```

Default output is the isolated `_build/evidence/anisotropic-filter-probe/review-fixes/switch-build/`
subtree, with `AnisotropicFilterProbe.elf`, `.nacp` and `.nro`; never the game's
build tree. For a clean verification set `BUILD` to a **new absolute directory**
under that evidence subtree; the Makefile deliberately has no destructive clean
rule. The link contains only this application, shared probe and unchanged
backend/replay/STORE seams plus installed Mesa/libnx. There is no RomFS or icon/game
content. No need to rebuild the game.

Host test: pin a Pillow-verified absolute Python, then set `AF_PROBE_CC` to native
GCC, `AF_PROBE_ANGLE` to exported-core ANGLE DLL directory, `AF_PROBE_INCLUDE` to
EGL/GLES headers, and `AF_PROBE_OUTPUT` to a nonexistent evidence directory. Run
`python tests/test_anisotropic_filter_probe.py`. It compiles and exercises both
ANGLE OpenGL and Vulkan, raw panel assertions, state/lifecycle/negative paths,
nine intentional mutations per backend and the nearest fixture presenter.
`tests/test_anisotropic_filter_probe_switch.py` checks separate source/package and
NRO metadata when `AF_PROBE_SWITCH_BUILD` names the actual cross-build directory.
Inspect the ELF using SDK readelf/nm; these checks are not hardware execution.

Before ordinary fixed-output regression runners, manifest/back up every original
build output (including generic `_build` files) and preserve DATA/DISC/SAVE, whole
pack/dist, all original builds, settings/TODO/dated logs. Redirect fresh outputs
or restore exact original generic bytes afterward. Never include private data,
generated output, evidence or packages in source commits.
