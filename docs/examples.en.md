<!--
    xuper3d
    docs/examples.en.md    2026-12-31

     ______     __  __     ______     ______     __     __
    /\  ___\   /\ \_\ \   /\  ___\   /\___  \   /\ \  _ \ \
    \ \___  \  \ \  __ \  \ \  __\   \/_/  /__  \ \ \/ ".\ \
     \/\_____\  \ \_\ \_\  \ \_____\   /\_____\  \ \__/".~\_\
      \/_____/   \/_/\/_/   \/_____/   \/_____/   \/_/   \/_/.com

    @link    : https://github.com/shezw/xuper3d
    @author  : shezw
    @email   : hello@shezw.com
-->

# xuper3d Native Examples & Windowing Guide

[简体中文](examples.md) | **English**

The `examples/` directory provides a zero-dependency pure-C11 cross-platform windowing and headless harness ([examples/platform.h](../examples/platform.h) + [examples/platform.c](../examples/platform.c)) together with 5 native executable demos spanning explicit `x3d_rhi` pipelines, WGSL `@compute` GPGPU simulation, and advanced `x3d_gles` (GLES 3.0 / WebGL 2.0) rendering techniques.

All 5 targets build by default when `-DX3D_BUILD_EXAMPLES=ON`. Each binary runs either interactively in a native desktop window (macOS, Linux, Windows) or headlessly (`--headless`) on displayless CI servers with deterministic `.bmp` or `.ppm` frame capture.

---

## 1. Example Targets Overview

| CMake Target | Source File | Layer & Shader Lang | Key GPU Techniques |
|---|---|---|---|
| `x3d_ex_hello_cube` | [examples/01_hello_rhi_cube.c](../examples/01_hello_rhi_cube.c) | `x3d_rhi` + WGSL 1.0 | Explicit RHI pipeline, procedural textured/lit 3D cube, single-pass 4x MSAA hardware resolve (`resolve_target`), mouse orbit camera |
| `x3d_ex_pbr_shadows` | [examples/02_pbr_shadow_gallery.c](../examples/02_pbr_shadow_gallery.c) | `x3d_gles` + GLSL ES 3.00 | Cook-Torrance GGX metallic/roughness PBR sphere gallery + `1024x1024` offscreen depth FBO and `3x3` PCF soft shadow mapping |
| `x3d_ex_instanced_city` | [examples/03_instanced_city.c](../examples/03_instanced_city.c) | `x3d_rhi` + WGSL / GLSL ES 3.00 | Dual-stream hardware instancing (`step_per_instance = true`), drawing 4,096 animated procedural city towers in one `draw_indexed` call |
| `x3d_ex_gpgpu_particles` | [examples/04_wgsl_gpgpu_particles.c](../examples/04_wgsl_gpgpu_particles.c) | `x3d_rhi` + WGSL `@compute` | 16,384-particle GPU compute attractor simulation (`X3D_BUF_STORAGE` SSBO) + additive-blended glowing camera-facing billboards |
| `x3d_ex_mrt_bloom` | [examples/05_mrt_hdr_bloom.c](../examples/05_mrt_hdr_bloom.c) | `x3d_gles` + GLSL ES 3.00 | `RGBA16F` floating-point Multiple Render Targets (MRT `drawBuffers`), ping-pong separable Gaussian bloom, and ACES filmic tone mapping |

---

## 2. Cross-Platform Windowing & Headless Harness (`examples/platform.c`)

To keep the repository free of external third-party dependencies (no GLFW, SDL, or GLUT), `examples/platform.h` and `examples/platform.c` talk directly to native OS windowing APIs while sharing unified CLI parsing, high-resolution frame timing, zero-copy surface presentation, and image capture:

```mermaid
flowchart LR
    App["Example Renderer\n(x3d_rhi or x3d_gles)"]

    subgraph Present["platform.c Presentation & Capture"]
        ZC["Zero-Copy GPU Surface Export\nexport_surface / x3d_gl_present_export_surface"]
        RB["Pixel Readback Buffer\nread_texture / x3d_gl_present_readback_argb"]
        DUMP["Frame Snapshot Encoder\n--dump (.bmp / .ppm)"]
    end

    subgraph HostOS["Native Host Platforms (Zero GLFW/SDL/X11)"]
        MAC["macOS Cocoa NSWindow\nCALayer IOSurface Direct / CGImage"]
        WL["Linux Wayland\ndlopen(libwayland-client) xdg-shell + double-buffered wl_shm"]
        DRM["Linux DRM/KMS\ndlopen(libdrm) double-buffered Dumb FB + PageFlip + evdev"]
        FB["Linux fbdev (/dev/fb0)\n16/24/32-bpp + FBIOPAN_DISPLAY + evdev"]
        WIN["Windows Win32\nHWND + StretchDIBits 32-bit DIB"]
        HEAD["--headless Offscreen Execution\nZero Display Server Required"]
    end

    App --> ZC
    App --> RB
    ZC --> MAC
    RB --> MAC
    RB --> WL
    RB --> DRM
    RB --> FB
    RB --> WIN
    RB --> HEAD
    RB --> DUMP
```

### 2.1 Native Platform Backends

- **macOS (Cocoa `NSWindow` + `IOSurface` / `CGImage`)**:
  Bootstraps `NSApplication`, `NSWindow`, and a layer-backed `NSView` directly via the Objective-C runtime. When the active render target supports `X3D_EXT_SURFACE_IOSURFACE` (such as native Metal), `platform.c` binds the exported `IOSurfaceRef` directly to `CALayer.contents` for zero-copy presentation, falling back seamlessly to `CGImage` blitting for CPU pixel buffers.
- **Linux (Zero X11: Native Wayland, DRM/KMS, and `fbdev` Backends)**:
  Operates completely free of X11 and GLX, auto-probing in `Wayland -> DRM/KMS -> fbdev -> Headless` order by default or explicitly selectable via `--display <auto|wayland|drm|fbdev>` (or `X3D_LINUX_DISPLAY`):
  - **Wayland**: Requires zero `libwayland-dev` headers or `wayland-scanner` at build time; dynamically loads `libwayland-client.so.0` at runtime, binds stable `xdg_wm_base` (with legacy `wl_shell` fallback), presents frames via double-buffered `memfd_create` `WL_SHM_FORMAT_XRGB8888` shared memory pools, and dispatches `wl_seat` pointer orbit/zoom and keyboard events;
  - **DRM/KMS**: Requires zero `libdrm-dev` headers at build time; dynamically loads `libdrm.so.2`, discovers connected KMS connectors and preferred modes across `/dev/dri/card0..7` (or `--drm-device <path>`), presents tear-free double-buffered dumb scanout buffers via `drmModePageFlip`, and cleanly restores the original console CRTC mode on exit or `SIGINT`/`SIGTERM`;
  - **`fbdev`**: Talks directly to `/dev/fb0` (or `--fb-device <path>` / `$FRAMEBUFFER`) via Linux kernel `<linux/fb.h>` `ioctl` + `mmap`, supporting **32-bpp** (`XRGB8888`/arbitrary bitfields), **24-bpp** (`RGB888`/`BGR888`), and embedded **16-bpp** (`RGB565`/arbitrary bitfields) panels with automatic `FBIOPAN_DISPLAY` hardware double-buffer panning (or flicker-free shadow buffering on single-page panels);
  - **Console & Embedded Input**: In `DRM/KMS` and `fbdev` modes, polls `/dev/input/event*` (`evdev` mice, keyboards, and `EVIOCGABS`-normalized capacitive touchscreens for 3D camera orbit) alongside non-blocking SSH/UART terminal keys (`Space` to pause, `Q`/`Esc`/`Ctrl+C` for clean teardown).
- **Windows (Win32 DIB)**:
  Creates a standard `HWND` via `CreateWindowEx` and blits top-down 32-bit ARGB buffers to the client rect via `StretchDIBits`.
- **Hardware-Only Enforcement**:
  After creating the `X3dDevice` / `X3dGlContext`, `platform.c` inspects `X3dDeviceCaps.renderer_name` and aborts if a software rasterizer (`llvmpipe`, `softpipe`, `lavapipe`, `swrast`, `SwiftShader`, `Apple Software Renderer`) is detected unless `--allow-software` was explicitly passed.

### 2.2 Command-Line Flags

Every example binary accepts the same CLI flags:

| Flag | Default | Description |
|---|---|---|
| `--headless` | Disabled (windowed) | Skip OS window creation and render offscreen on the selected GPU backend |
| `--frames <N>` | Unlimited (windowed) / fixed count (headless) | Exit cleanly after rendering `<N>` frames and run post-teardown leak checks |
| `--width <W>` | `960` (or demo default) | Initial drawing buffer and window client width in pixels |
| `--height <H>` | `540` (or demo default) | Initial drawing buffer and window client height in pixels |
| `--backend <name>` | `auto` | Select RHI backend: `auto`, `metal`, `vulkan`, `gles`, or `gl` |
| `--display <mode>` | `auto` | Select Linux display backend (zero X11): `auto`, `wayland`, `drm` (`kms`), or `fbdev` (`fb`) |
| `--drm-device <path>` | Auto-scan `/dev/dri/card0..7` | Override Linux DRM/KMS card path (also reads `X3D_DRM_DEVICE`) |
| `--fb-device <path>` | `/dev/fb0` | Override Linux fbdev device path (also reads `X3D_FB_DEVICE` / `FRAMEBUFFER`) |
| `--allow-software` | Disabled | Permit software GPU drivers (`llvmpipe`, `lavapipe`, `SwiftShader`) for headless CI containers |
| `--dump <path>` | None | Write the final resolved frame to disk as an uncompressed `.bmp` or binary P6 `.ppm` image |

### 2.3 Interactive Controls (Windowed Mode)

| Input | Action |
|---|---|
| **Left Mouse Drag** | Orbit camera yaw and pitch around the target origin |
| **Mouse Wheel / Right Mouse Drag** | Zoom camera distance in and out |
| **`Space`** | Pause / resume animation time and particle simulation |
| **`R`** | Reset camera orbit and simulation state |
| **`Esc` / `Q` / Window Close** | Exit main loop, destroy all GPU objects, and verify zero memory leaks |

---

## 3. Walkthrough of the 5 Native Examples

### 3.1 `x3d_ex_hello_cube` (Explicit RHI + WGSL + 4x MSAA)

- **Source**: [examples/01_hello_rhi_cube.c](../examples/01_hello_rhi_cube.c)
- **Highlights**:
  - Demonstrates the complete explicit `x3d_rhi` lifecycle: probing `caps.supports_msaa_4x`, compiling both `@vertex` and `@fragment` entry points from an embedded WGSL 1.0 module, and building an `X3dRenderPipeline`.
  - Renders a procedurally textured, directionally lit 3D cube into a 4x multisampled color + depth target, resolving directly into a `1x` display texture in a single pass via `X3dColorAttachment.resolve_target`.

### 3.2 `x3d_ex_pbr_shadows` (GLES 3.0 Cook-Torrance PBR + PCF Shadows)

- **Source**: [examples/02_pbr_shadow_gallery.c](../examples/02_pbr_shadow_gallery.c)
- **Highlights**:
  - Built on stateful `x3d_gles` (`is_webgl2 = true`) to exercise multi-pass physically based rendering.
  - **Pass 1 (Shadow Map)**: Renders directional light depth into an offscreen `1024x1024` depth FBO (`GL_DEPTH_COMPONENT24` / `DEPTH32F`) with slope-scaled `polygonOffset` to prevent shadow acne.
  - **Pass 2 (PBR Gallery)**: Evaluates a metallic-roughness sphere grid and ground plane using a Cook-Torrance GGX microfacet BRDF (Trowbridge-Reitz NDF, Smith-Schlick geometry term, Fresnel-Schlick) combined with `3x3` Percentage-Closer Filtering (PCF) soft shadows.

### 3.3 `x3d_ex_instanced_city` (4,096-Tower Hardware Instancing)

- **Source**: [examples/03_instanced_city.c](../examples/03_instanced_city.c)
- **Highlights**:
  - Exercises dual-slot `X3dVertexBufferLayout` hardware instancing on `x3d_rhi`: slot `0` (`step_per_instance = false`) holds per-vertex tower geometry, while slot `1` (`step_per_instance = true, instance_step_rate = 1`) streams per-instance world placement, height scale, animation phase, and procedural emissive window palettes for `64 x 64 = 4,096` towers.
  - Submits the entire animated city in **one** `dev->ops->draw_indexed(dev, index_count, 4096, 0, 0, 0)` call per frame with `0` steady-state heap allocations.

### 3.4 `x3d_ex_gpgpu_particles` (WGSL `@compute` 16,384-Particle Simulation)

- **Source**: [examples/04_wgsl_gpgpu_particles.c](../examples/04_wgsl_gpgpu_particles.c)
- **Highlights**:
  - Combines an explicit compute pass (`begin_compute_pass`) and render pass (`begin_render_pass`) inside a single command submission with zero CPU-GPU round-trips.
  - Stores 16,384 particle positions, velocities, and lifetimes inside a GPU-resident `X3D_BUF_STORAGE` buffer. Each frame dispatches a WGSL `@compute @workgroup_size(64, 1, 1)` kernel to integrate multi-attractor forces and damping on the GPU, then renders 16,384 glowing additive-blended (`X3D_BLEND_SRC_ALPHA` + `X3D_BLEND_ONE`) camera-facing billboards directly from the updated particle state.

### 3.5 `x3d_ex_mrt_bloom` (GLES 3.0 `RGBA16F` MRT HDR + Gaussian Bloom)

- **Source**: [examples/05_mrt_hdr_bloom.c](../examples/05_mrt_hdr_bloom.c)
- **Highlights**:
  - Exercises `x3d_gles` floating-point render targets (`GL_RGBA16F`), Multiple Render Targets (`x3d_gl_draw_buffers`), and automatic offscreen FBO Y-orientation alignment.
  - **MRT HDR Pass**: Simultaneously outputs linear scene radiance to `GL_COLOR_ATTACHMENT0` and thresholded bright-pass emissive highlights to `GL_COLOR_ATTACHMENT1`;
  - **Ping-Pong Gaussian Blur**: Alternates horizontal and vertical separable Gaussian convolution across half-resolution `RGBA16F` FBOs;
  - **ACES Tone-Mapping Pass**: Composites linear HDR color and bloom onto `FBO 0` through an ACES Filmic curve and sRGB gamma encoding.

---

## 4. Headless CI Capture & Cross-Backend Regression Commands

Run all 5 examples on headless servers or CI runners without a Wayland/DRM/fbdev/macOS display and dump deterministic frame captures:

```sh
# 1. Build all examples
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DX3D_BUILD_EXAMPLES=ON
cmake --build build -j

# 2. Capture headless frames on the platform's primary native GPU backend (e.g. Metal / Vulkan)
./build/x3d_ex_hello_cube      --headless --frames 30 --width 800 --height 600 --dump build/01_cube.bmp
./build/x3d_ex_pbr_shadows     --headless --frames 30 --width 960 --height 540 --dump build/02_pbr.bmp
./build/x3d_ex_instanced_city  --headless --frames 30 --width 960 --height 540 --dump build/03_city.bmp
./build/x3d_ex_gpgpu_particles --headless --frames 60 --width 960 --height 540 --dump build/04_particles.bmp
./build/x3d_ex_mrt_bloom       --headless --frames 30 --width 960 --height 540 --dump build/05_bloom.ppm

# 3. Compare two native backends side-by-side on the same host (e.g. Metal vs OpenGL Core)
./build/x3d_ex_pbr_shadows --headless --frames 10 --backend metal --dump build/pbr_metal.ppm
./build/x3d_ex_pbr_shadows --headless --frames 10 --backend gl    --dump build/pbr_gl.ppm

# 4. Run inside a GPU-less Linux Docker CI container with Mesa software drivers explicitly enabled
LIBGL_ALWAYS_SOFTWARE=1 EGL_PLATFORM=surfaceless \
  ./build/x3d_ex_mrt_bloom --headless --frames 5 --backend gles --allow-software --dump build/ci_bloom.bmp
```

---

## 5. Embedding `xuper3d` into a Custom Host Window

Because `xuper3d` stays decoupled from GUI toolkits, integrating `x3d_rhi` or `x3d_gles` into your own host display/windowing layer (Cocoa, UIKit, Wayland, DRM/KMS, fbdev, Win32, or a custom browser compositor) comes down to choosing one of three presentation paths at end-of-frame:

### Path A: macOS `NSView` / `CALayer` Zero-Copy `IOSurface` Presentation

Ideal for macOS apps and browser engines—presents GPU-rendered frames directly to WindowServer with zero CPU pixel copies:

```objc
/* Objective-C host view layer: assign xuper3d's exported IOSurfaceRef directly to CALayer */
X3dExternalSurfaceDesc surf;
if (x3d_gl_present_export_surface(gl_ctx, &surf, true) == X3D_OK &&
    surf.kind == X3D_EXT_SURFACE_IOSURFACE) {
    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    ns_view.layer.contents = (__bridge id)(IOSurfaceRef)surf.handle;
    [CATransaction commit];
}
```

(For explicit `x3d_rhi`, create your `X3D_FMT_BGRA8_UNORM` render target texture with `X3D_TEX_SHAREABLE_SURFACE`, call `submit_commands(dev, true)`, and call `dev->ops->export_surface(dev, color_tex, &surf)` to retrieve the same `IOSurfaceRef`.)

### Path B: Linux Wayland / DRM / EGL Zero-Copy `DMA-BUF` Compositing

On Linux drivers advertising `VK_EXT_external_memory_dma_buf` or `EGL_EXT_image_dma_buf_import`:

1. Allocate your render target with `X3D_TEX_SHAREABLE_SURFACE` (or use `X3dGlContext`'s default framebuffer);
2. Export `X3D_EXT_SURFACE_DMABUF_FD` via `export_surface` or `x3d_gl_present_export_surface`;
3. Pass `(int)(intptr_t)surf.handle` (the DMA-BUF fd), `surf.width`, `surf.height`, `surf.stride_bytes`, and `surf.drm_fourcc` directly to Wayland's `zwp_linux_dmabuf_v1_create_params` or `eglCreateImageKHR`, closing the exported fd once handed off.

### Path C: Portable CPU Framebuffer Blit (Wayland `wl_shm` / DRM Dumb FB / `fbdev` / Win32 DIB / 2D Compositors)

When blitting to a shared-memory surface, embedded `/dev/fb0`, or compositing a WebGL canvas alongside software-rasterized 2D UI/text layers:

```c
/* Fill width * height uint32_t pixels (top-left origin, premultiplied 0xAARRGGBB) */
X3dStatus st = x3d_gl_present_readback_argb(gl_ctx, host_argb_pixels, host_stride_px, true);
assert(st == X3D_OK);
/* Blit host_argb_pixels directly into Wayland wl_shm, DRM dumb FB, /dev/fb0, StretchDIBits, or your 2D compositor */
```
