<!--
    xuper3d
    README.en.md    2026-12-31

     ______     __  __     ______     ______     __     __
    /\  ___\   /\ \_\ \   /\  ___\   /\___  \   /\ \  _ \ \
    \ \___  \  \ \  __ \  \ \  __\   \/_/  /__  \ \ \/ ".\ \
     \/\_____\  \ \_\ \_\  \ \_____\   /\_____\  \ \__/".~\_\
      \/_____/   \/_/\/_/   \/_____/   \/_____/   \/_/   \/_/.com

    @link    : https://github.com/shezw/xuper3d
    @author  : shezw
    @email   : hello@shezw.com
-->

# xuper3d

[简体中文](README.md) | **English**

`xuper3d` is a pure-C11 (`-std=c11`), zero-external-dependency native 3D hardware rendering interface (RHI), multi-language shader compiler, and stateful OpenGL ES 2.0/3.0 (WebGL 1.0/2.0) execution engine.

`xuper3d` compiles into a single static library (`libxuper3d_core.a`) that binds directly to each platform's native GPU driver API (Apple Metal, Vulkan 1.1+, EGL/GLES 3.0+, Desktop OpenGL Core) without heavyweight C++/Rust translation stacks such as ANGLE, Dawn/Tint, glslang, or SPIRV-Cross. Window management, input loops, asset decoding, and scene graphs remain with the host application (a reference pure-C11 cross-platform windowing and headless harness is included in [examples/platform.h](examples/platform.h)).

## Design Goals & Technical Boundaries

- **Pure C11 & Zero External Build Dependencies**: The compiler, RHI dispatcher, and GLES engine are written in strict ISO C11 (with a single Objective-C ARC translation unit `x3d_metal.m` for Apple Metal). The Vulkan, EGL/GLES, and Desktop GL backends resolve driver entry points at runtime via `dlopen`, requiring zero Vulkan SDK or GLES headers at build time.
- **Direct Native GPU Execution, Zero Silent Software Fallback**: Binds directly to hardware GPU drivers and refuses silent fallback to software rasterizers (`llvmpipe`, `softpipe`, `lavapipe`, `swrast`, `SwiftShader`, `Apple Software Renderer`) unless explicitly permitted by a headless CI harness via `--allow-software`.
- **Host Memory Budget Accounting & Zero Steady-State Allocation**: 100% of heap allocations route through a caller-supplied `X3dAllocator` where both `realloc_fn` and `free_fn` receive exact byte sizes for O(1) budget accounting and leak auditing. Shader compilation runs inside a bump-pointer `X3dArena` in `< 1 ms`; steady-state rendering uses sub-allocated ring buffers and a 64-bit FNV-1a PSO cache for `0` heap allocations per steady frame.
- **Zero-Copy External Surface Interop**: Supports `X3D_TEX_SHAREABLE_SURFACE` textures backed by `IOSurfaceRef` on macOS and `DMA-BUF` file descriptors on Linux for zero-copy import/export with browser compositors and host windowing systems.

## Architecture

```mermaid
flowchart TD
    subgraph Frontends["Shader Frontends (Pure C11)"]
        GLSL100["GLSL ES 1.00 (WebGL 1.0)"]
        GLSL300["GLSL ES 3.00 (WebGL 2.0)"]
        WGSL["WGSL 1.0 (Render + Compute)"]
    end

    IR["Structured Typed IR (X3dIrModule)\nPreprocessor + Constant Folding + Recursion & CFG Validation\nOOB Index Clamping + Local Zero-Init + std140/std430 Reflection"]

    subgraph Targets["Target Code Generators"]
        MSL["MSL 2.1+"]
        SPIRV["Binary SPIR-V 1.3 + x3d_spirv_verify"]
        GLES3Out["GLSL ES 3.00+"]
        GLCoreOut["GLSL 3.30 / 4.10 Core"]
    end

    subgraph Runtime["Execution Layers"]
        GLESEngine["x3d_gles: GLES 2.0/3.0 & WebGL 1/2 State Machine\n64-bit FNV-1a PSO Cache + Dynamic Ring Buffers + Index OOB Guard"]
        RHI["x3d_rhi: Explicit Low-Overhead Hardware RHI (X3dDevice / X3dDeviceOps)"]
    end

    subgraph Backends["Native GPU Backends"]
        Metal["Apple Metal\nMetal.framework + IOSurface"]
        Vulkan["Vulkan 1.1+\nDynamic dlopen Loader + DMA-BUF"]
        GLES["OpenGL ES 3.0+ / EGL\nSurfaceless / DRM-GBM / Wayland / fbdev + DMA-BUF"]
        GLCore["Desktop OpenGL 3.3/4.1 Core\nCGL + IOSurface / EGL Surfaceless & GBM"]
    end

    GLSL100 --> IR
    GLSL300 --> IR
    WGSL --> IR
    IR --> MSL
    IR --> SPIRV
    IR --> GLES3Out
    IR --> GLCoreOut
    GLESEngine --> RHI
    MSL --> Metal
    SPIRV --> Vulkan
    GLES3Out --> GLES
    GLCoreOut --> GLCore
    RHI --> Metal
    RHI --> Vulkan
    RHI --> GLES
    RHI --> GLCore
```

## Modules & Public Headers

Attach `xuper3d` to any CMake target via `xuper3d_attach(<target>)` in [Xuper3D.cmake](Xuper3D.cmake) and include only the headers your layer requires:

| Public Header | Primary Types / Entry Points | Responsibility |
|---|---|---|
| [include/xuper3d/xuper3d.h](include/xuper3d/xuper3d.h) | Umbrella header | Includes `x3d_common.h`, `x3d_compiler.h`, `x3d_rhi.h`, and `x3d_gles.h` |
| [include/xuper3d/x3d_common.h](include/xuper3d/x3d_common.h) | `X3dStatus`, `X3dAllocator`, `X3dArena`, `X3dStrBuf`, `X3dU32Buf` | Status codes, size-tracked host allocator callbacks, bump-pointer arena, growable buffers, and IEEE-754 `float16` helpers |
| [include/xuper3d/x3d_compiler.h](include/xuper3d/x3d_compiler.h) | `x3d_compile_shader`, `x3d_spirv_verify`, `X3dShaderReflection` | Standalone multi-frontend shader compiler, layout/binding reflection, and binary SPIR-V 1.0–1.6 structural/SSA validator |
| [include/xuper3d/x3d_ir.h](include/xuper3d/x3d_ir.h) | `X3dIrModule`, `X3dIrType`, `X3dIrFunc` | Shared typed structured intermediate representation bridging frontends, safety lowering, and emitters |
| [include/xuper3d/x3d_rhi.h](include/xuper3d/x3d_rhi.h) | `X3dDevice`, `X3dDeviceOps`, `X3dRenderPipeline`, `X3dComputePipeline` | Explicit render/compute pipelines, buffer/texture/sampler/query lifecycle, command encoding, and zero-copy external surfaces |
| [include/xuper3d/x3d_gles.h](include/xuper3d/x3d_gles.h) | `X3dGlContext`, `X3dGlConfig`, `x3d_gl_*` | Complete stateful OpenGL ES 2.0/3.0 and WebGL 1.0/2.0 engine built directly on `X3dDevice` |

## Native RHI Backends

`X3D_BACKEND_AUTO` probes compiled hardware backends in `Metal -> Vulkan -> GLES -> GL` priority order:

| Backend Enum | CMake Option | Platforms | Build / Runtime Binding | Shader Target | Compute | Zero-Copy Surface Interop |
|---|---|---|---|---|---|---|
| `X3D_BACKEND_METAL` | `X3D_ENABLE_METAL` | macOS (Apple Silicon & Intel) | Links system `Metal`, `QuartzCore`, and `IOSurface` frameworks | `X3D_TARGET_MSL` (MSL 2.1+) | Native `MTLComputeCommandEncoder` | `X3D_EXT_SURFACE_IOSURFACE` / `MTL_TEXTURE` |
| `X3D_BACKEND_VULKAN` | `X3D_ENABLE_VULKAN` | Linux / Windows / macOS (MoltenVK) | Zero SDK headers; runtime `dlopen` of `libvulkan` / `vulkan-1.dll` | `X3D_TARGET_SPIRV` (SPIR-V 1.3) | Native `VkPipeline` (Compute) | `X3D_EXT_SURFACE_DMABUF_FD` / `VK_IMAGE` |
| `X3D_BACKEND_GLES` | `X3D_ENABLE_GLES` | Embedded & Desktop Linux / Android | Zero SDK headers; runtime `dlopen` of `libEGL.so.1` (`surfaceless` / `GBM` / `Wayland` / `fbdev`) + `libGLESv2.so.2` | `X3D_TARGET_GLSL_ES3` | GLES 3.1+ `glDispatchCompute` | `X3D_EXT_SURFACE_DMABUF_FD` (`EGLImage`) / `GL_TEXTURE` |
| `X3D_BACKEND_GL` | `X3D_ENABLE_GL` | macOS / Linux / Windows | Runtime `dlopen` of macOS `CGL` or Linux pure `EGL` (`surfaceless` / `GBM` / `Wayland`, zero X11/GLX) + `libOpenGL.so.0` | `X3D_TARGET_GLSL_330` | GL 4.3+ / `ARB_compute_shader` | macOS `IOSurface` / `X3D_EXT_SURFACE_GL_TEXTURE` |

## Shader Compiler Matrix

| Dimension | Supported Capabilities |
|---|---|
| Source Languages (`X3dShaderLang`) | `X3D_SHADER_LANG_GLSL_ES_100` (WebGL 1.0 / GLSL ES 1.00), `X3D_SHADER_LANG_GLSL_ES_300` (WebGL 2.0 / GLSL ES 3.00), `X3D_SHADER_LANG_WGSL` (WebGPU WGSL 1.0) |
| Stages (`X3dShaderStage`) | `X3D_STAGE_VERTEX`, `X3D_STAGE_FRAGMENT`, `X3D_STAGE_COMPUTE` (WGSL `@compute @workgroup_size(x, y, z)`, `var<workgroup>`, atomics, and execution/memory barriers) |
| Target Languages (`X3dTargetLang`) | `X3D_TARGET_MSL` (exact `std140`/`std430` `packed_float3` and stride wrapper generation), `X3D_TARGET_SPIRV` (direct binary SPIR-V 1.3 emitter + automatic `x3d_spirv_verify` SSA dominance validation), `X3D_TARGET_GLSL_ES3`, `X3D_TARGET_GLSL_330` |
| Safety & Lowering (`X3dCompileOptions`) | Compile-time constant OOB rejection, dynamic array/vector/matrix index clamping (`clamp_array_indices`), local variable zero-initialization (`zero_init_locals`), call-graph recursion rejection, clip-space Z `[-1, 1] -> [0, 1]` remapping (`remap_depth_zero_to_one`), and NDC Y-flip (`flip_ndc_y`) |
| Reflection (`X3dShaderReflection`) | Stage input/output locations, 16B-aligned default uniform block size and member byte offsets, `std140` UBO / `std430` SSBO block sizes and bindings, texture/sampler slots, Transform Feedback capture varyings, and `discard` / `gl_FragDepth` / derivative flags |

## Repository Layout

```text
.
├── include/xuper3d/    # Public C11 headers (xuper3d.h / x3d_common.h / x3d_compiler.h / x3d_ir.h / x3d_rhi.h / x3d_gles.h)
├── src/
│   ├── common/         # Allocator, bump arena, dynamic buffers, FNV-1a hash, FP16, and backend dispatcher
│   ├── compiler/       # GLSL preprocessor, GLSL ES 1/3 & WGSL frontends, IR validation, reflection, MSL/SPIR-V/GLSL emitters
│   ├── backend/        # Metal (x3d_metal.m), Vulkan (x3d_vulkan.c), EGL/GLES3 (x3d_gles_rhi.c), GL Core (x3d_gl_core.c)
│   └── gles/           # GLES 2.0/3.0 & WebGL 1.0/2.0 state machine, pixel pack/unpack, PSO cache, and ring-buffered draws
├── examples/           # Pure-C11 cross-platform window/headless harness (platform.c) and 5 native demo binaries
├── tests/              # Compiler, cross-backend RHI PSNR parity, and GLES3 engine conformance suites
├── bench/              # Steady-state zero-allocation, PSO cache hit rate, and CPU/GPU frame throughput benchmark (x3d_bench.c)
├── docs/               # Bilingual architecture deep dive, C11 API embedding guide, and examples manual
├── Xuper3D.cmake       # Embeddable xuper3d_attach() CMake integration module
├── CMakeLists.txt      # Standalone build and CTest entry point
└── verify.sh           # End-to-end Release + ASan/UBSan test and benchmark verification gate
```

## Quick Start

### 1. Explicit Hardware RHI (`x3d_rhi` + WGSL)

```c
#include "xuper3d/xuper3d.h"
#include <assert.h>
#include <string.h>

static const char *k_wgsl =
    "@vertex fn vs_main(@builtin(vertex_index) vid: u32) -> @builtin(position) vec4<f32> {\n"
    "    var p = array<vec2<f32>, 3>(vec2<f32>(0.0, 0.6), vec2<f32>(-0.6, -0.6), vec2<f32>(0.6, -0.6));\n"
    "    return vec4<f32>(p[vid], 0.0, 1.0);\n"
    "}\n"
    "@fragment fn fs_main() -> @location(0) vec4<f32> {\n"
    "    return vec4<f32>(0.15, 0.65, 0.95, 1.0);\n"
    "}\n";

void render_offscreen_rhi(uint8_t out_rgba[256 * 256 * 4]) {
    X3dDeviceConfig cfg = { .preferred_backend = X3D_BACKEND_AUTO };
    X3dDevice *dev = NULL;
    assert(x3d_device_create(&cfg, &dev) == X3D_OK);

    X3dTextureDesc rt_desc = {
        .dim = X3D_TEX_DIM_RHI_2D, .format = X3D_FMT_RGBA8_UNORM,
        .width = 256, .height = 256, .depth_or_array_layers = 1,
        .mip_level_count = 1, .sample_count = 1,
        .usage = X3D_TEX_RENDER_ATTACHMENT | X3D_TEX_COPY_SRC
    };
    X3dTexture *rt = NULL;
    assert(dev->ops->create_texture(dev, &rt_desc, &rt) == X3D_OK);

    X3dTargetLang tgt = (dev->kind == X3D_BACKEND_METAL)  ? X3D_TARGET_MSL :
                        (dev->kind == X3D_BACKEND_VULKAN) ? X3D_TARGET_SPIRV :
                        (dev->kind == X3D_BACKEND_GLES)   ? X3D_TARGET_GLSL_ES3 : X3D_TARGET_GLSL_330;
    X3dCompileOptions vs_opts, fs_opts;
    x3d_compile_options_init(&vs_opts, X3D_SHADER_LANG_WGSL, X3D_STAGE_VERTEX, tgt);
    x3d_compile_options_init(&fs_opts, X3D_SHADER_LANG_WGSL, X3D_STAGE_FRAGMENT, tgt);
    vs_opts.entry_point = "vs_main";
    fs_opts.entry_point = "fs_main";

    X3dShader *vs = NULL, *fs = NULL;
    assert(dev->ops->create_shader_from_source(dev, k_wgsl, strlen(k_wgsl), &vs_opts, NULL, &vs) == X3D_OK);
    assert(dev->ops->create_shader_from_source(dev, k_wgsl, strlen(k_wgsl), &fs_opts, NULL, &fs) == X3D_OK);

    X3dColorTargetState ct = { .format = X3D_FMT_RGBA8_UNORM, .write_mask = 0xF };
    X3dRenderPipelineDesc pdesc = {
        .vertex_shader = vs, .fragment_shader = fs,
        .topology = X3D_TOPO_TRIANGLE_LIST, .sample_count = 1,
        .color_target_count = 1, .color_targets = &ct
    };
    X3dRenderPipeline *pipe = NULL;
    assert(dev->ops->create_render_pipeline(dev, &pdesc, &pipe) == X3D_OK);

    X3dColorAttachment ca = {
        .texture = rt, .load_op = X3D_LOAD_CLEAR, .store_op = X3D_STORE_STORE,
        .clear_color = { 0.05f, 0.07f, 0.10f, 1.0f }
    };
    X3dRenderPassDesc pass = { .color_attachment_count = 1, .color_attachments = &ca };

    assert(dev->ops->begin_commands(dev) == X3D_OK);
    assert(dev->ops->begin_render_pass(dev, &pass) == X3D_OK);
    dev->ops->set_render_pipeline(dev, pipe);
    dev->ops->set_viewport(dev, 0.0f, 0.0f, 256.0f, 256.0f, 0.0f, 1.0f);
    dev->ops->set_scissor(dev, 0, 0, 256, 256);
    dev->ops->draw(dev, 3, 1, 0, 0);
    dev->ops->end_render_pass(dev);
    assert(dev->ops->submit_commands(dev, true) == X3D_OK);

    assert(dev->ops->read_texture(dev, rt, 0, 0, 0, 0, 256, 256, out_rgba, 256 * 4) == X3D_OK);

    dev->ops->destroy_render_pipeline(dev, pipe);
    dev->ops->destroy_shader(dev, fs);
    dev->ops->destroy_shader(dev, vs);
    dev->ops->destroy_texture(dev, rt);
    x3d_device_destroy(dev);
}
```

### 2. Stateful GLES 3.0 / WebGL 2.0 Engine (`x3d_gles`)

```c
#include "xuper3d/xuper3d.h"
#include <assert.h>

#define GL_COLOR_BUFFER_BIT 0x00004000u
#define GL_DEPTH_BUFFER_BIT 0x00000100u

void render_webgl2_canvas(uint32_t *dst_argb, uint32_t w, uint32_t h) {
    X3dGlConfig cfg;
    x3d_gl_config_init(&cfg, true, w, h); /* true = GLES 3.0 / WebGL 2.0, 4x MSAA enabled by default */

    X3dGlContext *gl = NULL;
    assert(x3d_gl_context_create(&cfg, &gl) == X3D_OK);

    x3d_gl_viewport(gl, 0, 0, (X3dGLsizei)w, (X3dGLsizei)h);
    x3d_gl_clear_color(gl, 0.08f, 0.12f, 0.18f, 1.0f);
    x3d_gl_clear(gl, GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    /* Prefer zero-copy GPU surface export (macOS IOSurface / Linux DMA-BUF); fall back to premultiplied ARGB8888 readback */
    X3dExternalSurfaceDesc surf;
    if (x3d_gl_present_export_surface(gl, &surf, true) != X3D_OK) {
        assert(x3d_gl_present_readback_argb(gl, dst_argb, w, true) == X3D_OK);
    }

    x3d_gl_context_destroy(gl);
}
```

## Build & CMake Integration

Requires a C11 compiler and CMake 3.20+.

### CMake Options

| CMake Option | Default | Description |
|---|---|---|
| `X3D_ENABLE_METAL` | `ON` on Apple, `OFF` elsewhere | Build native Apple Metal + `IOSurface` backend |
| `X3D_ENABLE_VULKAN` | `ON` on Desktop/Mobile, `OFF` on ESP | Build zero-SDK dynamic `dlopen` Vulkan 1.1+ backend |
| `X3D_ENABLE_GLES` | `ON` on Linux/Android, `OFF` elsewhere | Build zero-SDK dynamic `libEGL` + `libGLESv2` backend |
| `X3D_ENABLE_GL` | `ON` on macOS/Desktop Linux/Win32 | Build Desktop OpenGL 3.2/3.3/4.1 Core backend |
| `X3D_BUILD_TESTS` | `ON` (standalone) | Build `x3d_compiler_test`, `x3d_rhi_backend_test`, `x3d_gles_engine_test`, and `x3d_bench` |
| `X3D_BUILD_EXAMPLES` | `ON` (standalone) | Build all 5 runnable cross-platform native examples under `examples/` |

### Standalone Build & Embedding

```sh
# Standalone Release build (tests, benchmark, and all 5 native examples)
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DX3D_BUILD_TESTS=ON -DX3D_BUILD_EXAMPLES=ON
cmake --build build -j
ctest --test-dir build --output-on-failure
```

To embed `xuper3d` into an existing CMake project:

```cmake
include(/path/to/xuper3d/Xuper3D.cmake)
xuper3d_attach(your_target)
```

## Runnable Examples (`examples/`)

All examples share the pure-C11 cross-platform windowing and headless harness ([examples/platform.h](examples/platform.h) + [examples/platform.c](examples/platform.c)): Cocoa `NSWindow` + zero-copy `IOSurface` / `CGImage` on macOS, X11-free Linux backends spanning **Wayland** (`xdg-shell` + double-buffered `wl_shm`), **DRM/KMS** (double-buffered dumb scanout + page flip), and **fbdev** (`/dev/fb0` 16/24/32-bpp + `FBIOPAN_DISPLAY`) paired with `evdev` mouse/keyboard/touchscreen input, and Win32 DIB blitting on Windows, with uniform CLI flags `--headless`, `--frames <N>`, `--width <W>`, `--height <H>`, `--backend <auto|metal|vulkan|gles|gl>`, `--display <auto|wayland|drm|fbdev>`, `--drm-device <path>`, `--fb-device <path>`, `--allow-software`, and `--dump <out.bmp|out.ppm>`.

| Binary Target | Source File | Layer | Showcase |
|---|---|---|---|
| `x3d_ex_hello_cube` | [examples/01_hello_rhi_cube.c](examples/01_hello_rhi_cube.c) | `x3d_rhi` + WGSL | Explicit RHI pipeline, procedural textured/lit 3D cube, 4x MSAA resolve, and mouse orbit camera |
| `x3d_ex_pbr_shadows` | [examples/02_pbr_shadow_gallery.c](examples/02_pbr_shadow_gallery.c) | `x3d_gles` (GLES 3.0) | Cook-Torrance GGX metallic/roughness PBR sphere gallery with 1024x1024 PCF shadow mapping |
| `x3d_ex_instanced_city` | [examples/03_instanced_city.c](examples/03_instanced_city.c) | `x3d_rhi` | Single-call hardware instancing of 4,096 animated procedural city towers |
| `x3d_ex_gpgpu_particles` | [examples/04_wgsl_gpgpu_particles.c](examples/04_wgsl_gpgpu_particles.c) | `x3d_rhi` + WGSL `@compute` | 16,384-particle GPU compute simulation paired with additive-blended billboard rendering |
| `x3d_ex_mrt_bloom` | [examples/05_mrt_hdr_bloom.c](examples/05_mrt_hdr_bloom.c) | `x3d_gles` (GLES 3.0) | `RGBA16F` Multiple Render Targets (MRT) HDR pass, separable Gaussian bloom, and ACES tone mapping |

```sh
# Run interactively in a native window
./build/x3d_ex_pbr_shadows

# Render 60 frames headlessly in CI and dump a frame capture
./build/x3d_ex_gpgpu_particles --headless --frames 60 --width 1280 --height 720 --dump particles.bmp
```

See [docs/examples.en.md](docs/examples.en.md) for interactive controls and custom host window integration.

## Verification & Benchmark Gates

Running [verify.sh](verify.sh) builds and executes the full test and benchmark suite under both `Release` and `ASan + UBSan` (`-Wall -Wextra -Werror`).

`x3d_bench` renders 60 warmup + 200 measured frames at 512x512 across both direct `x3d_rhi` and stateful `x3d_gles` (WebGL 2.0), submitting **1,000 indexed draw calls** and **108,000 3D triangles per frame** (with depth testing, 4 meshes, 4 textures, 2 material programs, per-frame `std140` UBO updates, and per-draw default uniform updates), asserting the following hard gates:

| Gate Metric | Enforced Threshold | Details |
|---|---|---|
| Steady-State CPU Submit Latency | `< 2.0 ms / frame` (`> 500 FPS`) | Native hardware GPU Release gate (`< 8.0 ms / frame` under ASan+UBSan instrumentation) |
| Steady-State PSO Cache Hit Rate | `> 99.0%` (`100.00%` steady-state) | `0` pipeline state cache misses across 200,000 measured draw calls |
| Steady-State Heap Allocations | `0` (`mallocs_in_steady_frames == 0`) | Uniforms, constant vertex attributes, and topology conversions sub-allocate from ring buffers |
| Post-Teardown Memory Leaks | `live_blocks == 0 && live_bytes == 0` | Custom `X3dAllocator` with 32B magic guard headers asserts zero leaks and zero heap corruption |
| Cross-Backend Pixel Parity | `PSNR >= 38.0 dB` | `x3d_rhi_backend_test` compares rendered pixels across native backends (e.g. Metal vs OpenGL Core) |

```sh
bash ./verify.sh
```

## Documentation

- **Architecture Deep Dive**: [docs/architecture.en.md](docs/architecture.en.md) ([简体中文](docs/architecture.md)) — Shader compiler IR & code generators, RHI backends & zero-copy surface interop, and GLES state machine internals.
- **C11 API & Embedding Guide**: [docs/api-guide.en.md](docs/api-guide.en.md) ([简体中文](docs/api-guide.md)) — `X3dAllocator` memory budgeting, standalone shader compilation, explicit RHI render/compute lifecycle, `IOSurface`/`DMA-BUF` sharing, and WebGL 1/2 context integration.
- **Examples & Windowing Guide**: [docs/examples.en.md](docs/examples.en.md) ([简体中文](docs/examples.md)) — Cross-platform `examples/platform.c` harness, detailed walkthrough of all 5 native examples, headless CI frame capture, and custom host window integration.
