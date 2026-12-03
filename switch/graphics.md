# Switch video output

## Default path (v0.2.6)

The port prefers EGL/GLES for presentation outside applet mode. It uploads finished CPU frames or presents a GPU texture from the solo race renderer, preserving the centered 4:3 race viewport. At `x4`, handheld uses 1280×720 output with a 960×720 game viewport; docked uses 1920×1080 output with a 1280×960 game viewport. On an operation-mode change, it closes the old EGL producer before trying to rebuild for the new output. Applet mode and recoverable presentation failures can use the libnx framebuffer.

## Solo race renderer

GPU rasterization with perspective correction is automatic in eligible solo races. No settings changes or marker files are required, and any old `.enable` files are ignored. The path requires an active GLES presenter. All four `STOCK`/`EXTENDED` combinations of `CAR_LOD` and `TRACK_DISTANCE` are compatible; `NEAREST`/`BILINEAR`, picture size and display worker do not disable it. Menus, movies, loading screens, split-screen, demos, replay mode, and unsupported render states use stock rasterization. There is no new renderer switch.

Recoverable failures keep or restore the stock path. If the renderer cannot guarantee correct VRAM contents, it stops rather than retrying a possibly partial GPU draw on the CPU.

Perspective correction uses projection depth for eligible textured track triangles and quads, including near subdivision leaves, unsplit near parents and the bounded extended-distance pass. Invalid, saturated, untagged or capacity-limited projections remain affine. Car models retain their original affine mapping; extended car detail does not disable track correction. This is not an all-polygons guarantee. Corrected texels affect only the displayed image: texture feedback, game-visible VRAM reads, and handoff to the stock renderer retain stock affine values. This does not change physics, the camera, or draw distance.

Use `LOG: INFO` or `DEBUG` and check the dated log for race eligibility, platform readiness/reason, effective geometry/filter/worker/scale settings, actual GPU ownership, any stock handoff, and `borrowed-texture` counts. Submissions do not measure scanout or corrected pixels. For a stock comparison with the same route, camera, and settings, use v0.2.4. See the [OLED evidence](../PLAN.MD#v025-release-evidence) for historical tests. The extended-combination compatibility change has host ANGLE OpenGL/Vulkan fixture evidence, not a new Switch hardware run. In released v0.2.5, `ANISOTROPIC_FILTER`, `MSAA` and `TESSELLATION` are not supported settings; unknown keys are ignored, not enabled features.

### Track anisotropic filtering (v0.2.6)

The release honors the existing `ANISOTROPIC_FILTER` key on validated opaque
track/depth packets. OFF/absent preserves the current path; `x1` is a separate
base-linear comparison control. No YAML/default changes. It uses one GPU-decoded
periodic page/CLUT color field, `textureGrad`, LINEAR base-only sampling and strict
whole-domain zero/STP rejection; atlas-border mixing remains a visual risk.
MSAA/TESSELLATION stay ignored and cars/HUD unchanged. Canonical affine VRAM,
guest STORE and feedback remain separate from presentation colors.

Requested AF programs now prepare during the visible launcher splash, which can
last longer than five seconds. An accepted Switch OLED run recorded both races'
AF cache hits, 54.661/57.776 ms opening and 1.685/1.552 ms AF setup; real applied
track coverage was nonzero. This is not a universal performance/audio/lifecycle
or AF16-versus-AF1 optical guarantee. Bounded END diagnostics distinguish support
from applied coverage; zero coverage is all-fallback, not effective AF16.

The stable release is clean-built with application/log and NACP version 0.2.6.
Its executable text, packed relocation payloads, shaders and artwork match the
accepted precursor; the exact rebuilt NRO has not had a separate hardware run.
See [v0.2.6 notes and SHA-256](../docs/releases/v0.2.6.md)
and the [integration plan](../docs/superpowers/plans/track-anisotropic-filtering-integration.md).

## Original framebuffer path

Version 0.1.2 introduced libnx's linear framebuffer. Both STR movies and game rendering send CPU-generated pixels through `xport_present`. The software path copies those pixels to BGRA8888 with opaque alpha. See the [libnx framebuffer API](https://switchbrew.github.io/libnx/framebuffer_8h.html) and [simplegfx example](https://github.com/switchbrew/switch-examples/tree/master/graphics/simplegfx).

On hardware, 0.1.1 played audio and read menu assets but remained black. The old success log was not proof of a buffer swap: `vid_blit` returned success even when the calculated output rectangle was empty. The exact device-side failure is still unknown. The 0.1.2 build bypassed EGL and logged source dimensions, sampled colors, and submission counts. A submission is not confirmation that the display showed the frame.

## Historical EGL/GLES prototype (not built)

`vid_ogl.patch` targets xport `5b304d489388d9e3ef2fb6e899f682920103d10b`.
Apply it to a fresh build copy of `src/vid_ogl.c`, not to the dependency
checkout. From the project root in Git Bash:

```sh
root=$(pwd -W)
mkdir -p build/switch-vid/src
cp src/xport/src/vid_ogl.c build/switch-vid/src/
git apply --ignore-space-change --directory=build/switch-vid switch/vid_ogl.patch
```

`--ignore-space-change` allows the LF patch to match the pinned CRLF source.
Compile the generated `build/switch-vid/src/vid_ogl.c` **instead of** the original
and add `-I"$root/src/xport/src"` for its xport headers. Use the normal
libnx Switch flags (including `-D__SWITCH__`), libnx and Switch portlibs include
paths, and `-DAP_SWITCH -DGAPI_OGL -DXPORT_NATIVE -DFIELD_RATE=60` plus the
project's `WND_TITLE`, `WND_WIDTH`, and `WND_HEIGHT` definitions. Do not define
`AP_WEB`.

With `aarch64-none-elf-gcc` and libnx `switch.specs`, link the following after
the objects, using the Switch portlibs and libnx library paths:

```text
-lEGL -lGLESv2 -lglapi -ldrm_nouveau -lstdc++ -lnx -lm
```

Mesa exports GLES 3 entry points from `libGLESv2`; no GL loader is needed.
`vid_init(NULL)` acquires libnx's default `NWindow` and makes the EGL context
current. A non-NULL window must be an `NWindow *` that outlives the renderer.
Initialize, render, and call `vid_free()` on the same thread. Do not run the
libnx console or a separate framebuffer renderer on that window concurrently.
`vid_blit()` and presenting `vid_end()` calls swap internally; offscreen passes
do not swap. The platform should not issue an additional swap.
