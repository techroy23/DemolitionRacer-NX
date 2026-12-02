# AF capability/lifecycle probe (Task 1 historical contract)

For the Task 2 compute renderer, current expanded contract and reproduction,
see [anisotropic-filter-probe-compute.md](anisotropic-filter-probe-compute.md).
The capability-only behavior below remains valid; Task 2 supplies the separately
gated compute cases. Its full host log bound is now8192 bytes per backend.

The design in `docs/superpowers/specs/anisotropic-filtering-design.md` is the
verbatim approved design supplied by the parent. Its original “pending approval”
line is preserved for fidelity; the user subsequently approved that design and
execution plan (recorded in the parent SDD progress ledger). This document does
not approve production integration.

## Contract for the next task

`tests/anisotropic_filter_probe.h` defines the binding entry point:

```c
int run_anisotropic_filter_probe(
    const AnisotropicFilterProbeConfiguration *configuration,
    AnisotropicFilterProbeResults *results);
```

Configuration selects a finite requested ratio >= 1 and `synthetic_case`.
Only `ANISOTROPIC_FILTER_PROBE_CAPABILITY` exists in Task 1. Unknown cases fail
explicitly rather than pretending to render. Results always retain the request,
current-context EXT advertisement and maximum (queried only when advertised),
clamped effective ratio, GL/GLSL/renderer identity, compile/link/exercise stages,
comparison/difference counts, resource counts and bounded failure reason.
`PASS` is reserved; this phase returns `NOT_EXERCISED`, `UNSUPPORTED` or `FAILURE`.
Compile/link/exercise stages and comparisons remain NOT_EXERCISED/zero. A ratio
is selected, **not installed on a sampler or exercised**. ES3.0 capability queries
are permitted; Task 2 must require ES3.1 for the compute variant separately.

The caller owns the current EGL display, context and read/draw surfaces, must
keep that context current for the synchronous call, and must enter with a clean
GL error state. The runner does not bind/unbind/destroy EGL or swap buffers. It
allocates one 16-byte lifecycle-only buffer, deletes it before returning and
restores `GL_COPY_WRITE_BUFFER_BINDING` on success and allocation failure. No
other GL binding is changed. No persistent names escape. The private close
helper is idempotent; with a live name it refuses deletion in an unbound or
foreign context until the owner is restored. Entry GL errors are consumed and
reported as failure, not recreated. Context loss cannot promise GL state
restoration. There is no public close needed for the synchronous runner.

No logging happens in the shared runner. The host prints one bounded block for
the capability case, not a per-iteration trace; the Python test enforces <2048
stdout bytes per backend. Test-only wrappers can remove capability or inject
invalid limits/allocation errors, but cannot supply positive observed support.
The independent maximum/extension oracle uses the real GL API directly.

## Reproduce without touching generic outputs

Use an **absolute, Pillow-verified project Python before changing PATH**. Reuse
installed native GCC, EGL/GLES headers and ANGLE DLLs exporting core functions.
Do not run fixed-output project shell runners without redirecting their output.
Before any runner, manifest existing DATA/DISC/SAVE, whole pack/dist, all existing
_build and Switch build/package outputs, settings/TODO/dated logs recursively,
including directory inventory. Rehash those exact paths after execution.

From the repository root, set these environment variables to native paths:

- `AF_PROBE_CC`: installed native `gcc.exe`.
- `AF_PROBE_ANGLE`: directory containing exported-core `libEGL.dll`/`libGLESv2.dll`.
- `AF_PROBE_INCLUDE`: installed directory containing `EGL/` and `GLES3/`.
- `AF_PROBE_OUTPUT`: a **nonexistent** child under a fresh evidence subtree.
- `TEMP`, `TMP`, `TMPDIR`: fresh native output directory, not system temp.

Run the verified absolute Python with `tests/test_anisotropic_filter_probe.py`.
The test builds with C11 `-Wall -Wextra -Werror -O2`, then executes ANGLE OpenGL
(`0x320D`) and Vulkan (`0x3450`) independently, retaining compile command/output
and both raw backend blocks. A missing backend fails this test; do not silently
claim both. Tests cover exact extension tokens, independent actual max clamping,
invalid requests/limits/query errors, partial allocation and zero names,
repeated clean runs after failure, double close, foreign/unbound contexts and
caller EGL/buffer ownership. Output directories are never reused.

## Source boundaries and official references

Rechecked before implementation:

- https://registry.khronos.org/OpenGL/extensions/EXT/EXT_texture_filter_anisotropic.txt
  (exact name token, maximum enum, supported maximum >=2, linear/trilinear advice).
- https://registry.khronos.org/OpenGL-Refpages/es3.1/html/textureGrad.xhtml
  (explicit gradients; legality is not compilation or effect evidence).

Current production context recipe was read in
`src/platform/switch/docked_presenter.c:366-423`: caller-owned GLES API, ES3,
RGBA8888, zero depth/stencil/samples, make-current before resource creation.
The host uses a pbuffer instead of a Switch window and does not establish target
proof. AUDIT source boundaries were read at sections 1, 2 official K2/K3 and 3:
canonical packed VRAM/STORE/handoff remain untouched; no filtering indices,
flattened scanout or authoritative storage, and no inferred atlas boundaries.

Task 2 still owns synthetic decode/mips/compute shader, true AF-versus-mip control,
compile/link/effect and full exactness comparisons. Task 3 owns a separate Switch
NRO. Actual target execution, production integration planning, resource caps,
real atlas boundaries and performance/audio acceptance remain future gates.
