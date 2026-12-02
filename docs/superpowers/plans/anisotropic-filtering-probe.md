# Anisotropic Filtering Probe Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Produce a separate asset-free Switch probe that establishes whether real hardware anisotropic sampling from compute is suitable for the approved presentation-only AF design.

**Architecture:** Keep the stable game renderer unchanged. Share a small synthetic probe implementation between a desktop EGL harness and a standalone Switch application using the game's context recipe. Decode synthetic indexed texture colors on the GPU, build mip levels and sample them with explicit projective gradients into an independent presentation target. Run the unchanged canonical replay alongside the experiment as an exactness oracle.

**Tech Stack:** C, GLSL ES 3.10, EGL/GLES, devkitA64/libnx, existing desktop ANGLE drivers and Python test tooling.

**Spec:** [approved durable design](../specs/anisotropic-filtering-probe.md), copied verbatim from `_build/evidence/gpu-enhancement-audit/AF-DESIGN.md` after user approval. Its historical pending-approval status line is preserved; execution is approved. Official sources and inspected code boundaries remain in `_build/evidence/gpu-enhancement-audit/AUDIT.md`.

## Global Constraints

- Work only in `C:/Users/An2Kin/Desktop/DRACER`, one specialist at a time.
- Before implementation, create the requested empty checkpoint; commit tested source/tests/docs locally with explicit staged paths. No push, tag or release.
- Do not modify the stable game NRO, active shaders, settings, physics, AI, audio, timing, authoritative VRAM, STORE or ownership policy.
- Fully preserve DATA, DISC, SAVE, pack, dist, existing build outputs, dated logs, TODO and settings. Redirect test outputs to fresh paths or back up/restore affected original outputs byte-for-byte.
- No game assets, new dependencies or unbounded logging. Use full descriptive names.
- MSAA and tessellation are outside scope. Host shader success does not establish Switch support.
- Production integration is gated on actual target probe evidence and a subsequent cache/eligibility integration plan. Do not invent atlas boundaries.

## Review Focus

- Missing AF extension or unsupported compute shader: report unsupported, never silently label ordinary filtering as AF.
- Transparent/STP or unsafe addressed footprint: decline enhancement rather than blend categorical PS1 state.
- Palette/source writes, including same-valued writes: derived resources must rebuild or fall back before sampling.
- Resource failure, repeated opening and teardown: release only owned current-context resources, no dangling borrows.
- Attractive screenshots with wrong canonical output: full VRAM, STORE and handoff comparisons must fail on mutation.

---

## File Structure

All new probe paths are proposed isolated files; reuse existing declarations rather than duplicating the game renderer.

- Create `tests/anisotropic_filter_probe.h`: shared probe configuration/results contract.
- Create `tests/anisotropic_filter_probe.c`: synthetic GPU decode/mips, capability checks, image and parity assertions.
- Create `tests/anisotropic_filter_probe_shaders.h`: isolated decode and presentation shader sources.
- Create `tests/anisotropic_filter_probe_host.c`: desktop EGL entry point.
- Create `tests/test_anisotropic_filter_probe.py`: host compilation/execution and mutation gates.
- Create `switch/anisotropic-filter-probe/main.c` and `Makefile`: standalone libnx application and separate build target.
- Create `switch/anisotropic-filter-probe/README.md`: purpose, build/install instructions, pass/fail interpretation and target test steps.
- Read unchanged `replay/raster.comp`, `replay/replay.c`, `src/platform/switch/race_gpu_mesa.c`, `src/platform/switch/docked_presenter.c` and existing native replay/scanout fixtures for reuse.
- Write generated captures, measurements and provenance only to a new isolated `_build/evidence/anisotropic-filter-probe/` subtree. Package the standalone NRO separately from DemolitionRacer.nro.

### Task 1: Capability contract and lifecycle harness

**Interfaces:** `int run_anisotropic_filter_probe(const AnisotropicFilterProbeConfiguration *configuration, AnisotropicFilterProbeResults *results);` runs in a caller-owned current EGL context and returns an explicit pass, unsupported or failure result. Configuration selects requested ratio and synthetic case. Results retain requested/effective/max ratio, compile/link outcomes, comparison counts and resource failure reason. Define these structures in the shared header before consumers.

- [ ] Establish a complete protection manifest and empty checkpoint. Resolve the verified Python interpreter before changing compiler PATH.
- [ ] Recheck official EXT anisotropy and GLSL ES textureGrad documentation, and the current game's EGL context/resource ownership recipe.
- [ ] Write failing tests for absent-extension handling, clamping to advertised maximum, allocation failure cleanup and repeated run/close behavior. Use test capability injection only in host negative-path tests; never substitute it for live target queries.
- [ ] Run tests and preserve actual RED output.
- [ ] Implement relevant extension/version/max queries and context-owned resources. Log advertised, compiled and exercised states distinctly. Cap output to one bounded result block per synthetic case.
- [ ] Run GREEN tests on both ANGLE backends; commit only this task's source/tests/docs.

### Task 2: Genuine compute AF and compatibility discriminator

**Interfaces:** Task 1's runner executes fixed synthetic cases and fills results. Add no game-facing API or settings behavior.

- [ ] Write failing pixel tests for an oblique opaque 4-bit CLUT texture with deliberate minification, both original quad diagonals and equal-depth cases. Compare nearest baseline, mip/trilinear anisotropy-1 control and requested AF separately so mipmapping cannot impersonate anisotropy.
- [ ] Add exact full-buffer canonical VRAM, all 512 STORE bytes and handoff assertions using the unchanged replay. Mutation of one canonical pixel or returned byte must fail.
- [ ] Add palette mutation, source mutation, same-valued committed write and canonical feedback tests. Add transparent/STP, discontinuous texture-window and out-of-budget rejection tests. Explicitly synthetic image bounds make no claim about real-game atlas eligibility.
- [ ] Preserve RED output, then implement GPU color decode and complete mip levels, legal texture/image barriers, normalized sampling and analytical projective textureGrad footprints. Use a bounded synthetic cache with explicit write epochs and truthful fallback. Keep canonical sampling unchanged.
- [ ] Render comparison panels at 1:1 nearest output. Require canonical parity, safe invalidation and a genuine AF-sensitive pixel difference where advertised hardware actually supplies it. Treat lack of expected effect as a probe finding, not permission to fabricate output.
- [ ] Exercise both ANGLE backends and mutation tests. Measure total decode/mip/sample CPU submission and completed-work fixture cost separately; completion controls are host-probe-only, never game hot-path changes. Commit tested files.

### Task 3: Standalone Switch build and handoff

**Interfaces:** Standalone main creates the game's documented GLES context recipe, invokes the shared runner, displays comparison panels and saves bounded actual results. It must not launch the game or load its assets.

- [ ] Add the separate libnx entry point/build target, explicit error paths and deterministic cleanup. Keep single native-window producer ownership.
- [ ] Build a clean ELF/NRO in a fresh isolated directory. Inspect AArch64 architecture, unresolved symbols, asset/RomFS contents and source/package byte identity.
- [ ] Run applicable host regressions without changing shared original build outputs; verify the protection manifest and restore any backed-up generic outputs.
- [ ] Document installation into a separate homebrew folder, never overwrite `DemolitionRacer.nro`. Supply bounded result-log and screenshot instructions. No target-run claim until actual hardware output is returned.
- [ ] Commit explicit source/tests/README paths, inspect staged names, and leave generated artifacts untracked. Report local commit IDs, exact test commands/results, NRO SHA-256, protected-file verification and unresolved target gates.

### Task 4: Integration gate, not automatic implementation

- [ ] Read back actual Switch GL/GLSL/AF capability and compute compile/render outcomes, oblique visual differences and parity results.
- [ ] If viable, produce the next focused integration plan for verified opaque-track texture boundaries, bounded GPU cache and ordered VRAM/CLUT invalidation, GL-state lifecycle, setting requested/effective logging and matched hardware performance tests.
- [ ] If unsupported, ineffective or too costly, report that evidence and propose a narrower alternative. Do not silently implement manual filtering or change graphics APIs.

## Completion Meaning

Tasks 1–3 yield a working separately packaged probe backed by host execution and a real cross-build, not working game AF. Task 4 requires the user's hardware output. Production AF remains unimplemented until the real texture-eligibility/cache and target gates pass.

## Self-review

Scope covers the approved first delivery stage, with later integration explicitly gated rather than guessed. All five review conditions have task-owned tests. Interfaces are shared through one header. Existing settings and stable renderer remain unchanged. One sequential implementer and a later independent reviewer retain the established execution method.
