<!--
    xuper3d
    README.md    2026-12-31
     ______     __  __     ______     ______     __     __
    /\  ___\   /\ \_\ \   /\  ___\   /\___  \   /\ \  _ \ \
    \ \___  \  \ \  __ \  \ \  __\   \/_/  /__  \ \ \/ ".\ \
     \/\_____\  \ \_\ \_\  \ \_____\   /\_____\  \ \__/".~\_\
      \/_____/   \/_/\/_/   \/_____/   \/_____/   \/_/   \/_/.com
    @link    : https://shezw.com
    @author  : shezw
    @email   : hello@shezw.com
-->

# xuper3d

`xuper3d` is a pure-C11 (`-std=c11`), zero-external-dependency native 3D hardware RHI, multi-language shader compiler, and OpenGL ES 2.0/3.0 (WebGL 1.0/2.0) execution engine. It replaces heavyweight C++/Rust stacks such as ANGLE and Dawn/Tint with a compact static library (`libxuper3d_core.a`) that binds directly to each device's native GPU API without translation layers or software rasterizer fallbacks.

## Architecture

```mermaid
flowchart TD
    subgraph Frontends["Shader Frontends (Pure C11)"]
        GLSL100["GLSL ES 1.00 (WebGL 1.0)"]
        GLSL300["GLSL ES 3.00 (WebGL 2.0)"]
        WGSL["WGSL 1.0 (WebGPU Render + Compute)"]
    end

    IR["Typed SSA/CFG IR (X3dIrModule)<br/>Preprocessor + Constant Folding + Validation<br/>WebGL/WebGPU OOB Clamping + Local Zero-Init<br/>std140/std430 Layout & Reflection"]

    subgraph Targets["Code Generators"]
        MSL["MSL 2.1+"]
        SPIRV["Binary SPIR-V 1.3 + Verifier"]
        GLES3Out["GLSL ES 3.00+"]
        GLCoreOut["GLSL 3.30 / 4.10 Core"]
    end

    subgraph Runtime["Execution Layers"]
        GLESEngine["x3d_gles: GLES 2.0/3.0 & WebGL 1/2 State Machine<br/>64-bit FNV-1a PSO Cache + Dynamic Ring Buffers"]
        RHI["x3d_rhi: Explicit Low-Overhead Hardware RHI"]
    end

    subgraph Backends["Direct Native GPU Backends (Zero Software Fallback)"]
        Metal["Apple Metal<br/>Metal.framework + IOSurface"]
        Vulkan["Vulkan 1.1+<br/>Dynamic dlopen Loader + DMA-BUF"]
        GLES["OpenGL ES 3.0+ / EGL<br/>libEGL + libGLESv2 + DMA-BUF"]
        GLCore["Desktop OpenGL 3.3/4.1 Core<br/>CGL + IOSurface / GLX / Surfaceless EGL"]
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

## Core Capabilities

### 1. Public C11 Headers (`include/xuper3d/`)

| Header | Responsibility |
| --- | --- |
| `x3d_common.h` | Status codes (`X3dStatus`), deterministic host allocator callbacks (`X3dAllocator`), dynamic arena and string builders. |
| `x3d_compiler.h` | Multi-frontend shader compilation (`x3d_compile_shader`), reflection (`X3dShaderReflection`), and standalone binary SPIR-V 1.0–1.6 structural verification (`x3d_spirv_verify`). |
| `x3d_ir.h` | Internal typed IR (`X3dIrModule`) representation shared across frontends, semantic validation, and target emitters. |
| `x3d_rhi.h` | Explicit command/pipeline/resource RHI (`X3dDevice`, `X3dRenderPipeline`, `X3dComputePipeline`, `X3dCommandBuffer`, `X3dBuffer`, `X3dTexture`, `X3dQuerySet`, `X3dFence`) and zero-copy external surface import/export (`IOSurface` / `DMA-BUF`). |
| `x3d_gles.h` | Complete OpenGL ES 2.0 / 3.0 & WebGL 1.0 / 2.0 state machine (`X3dGlContext`) built directly on `X3dDevice`. |

### 2. Multi-Language Shader Compiler (`src/compiler/`)

- **Frontends**:
  - **GLSL Preprocessor (`glsl_pp.c`)**: `#define`, function-like macros, token pasting, `#if` / `#elif` / `#ifdef`, `#pragma`, `#extension`, `#version`, recursion/expansion budgets.
  - **GLSL ES 1.00 & 3.00 (`glsl_frontend.c`)**: Full lexical, syntactic, and semantic analysis, constant expression folding (scalars, vector constructors, swizzles, indexing, and math builtins), structs, arrays, interface blocks (`std140`), `in`/`out`/`inout` parameters, matrix attributes, and built-in library functions.
  - **WGSL 1.0 (`wgsl_frontend.c`)**: `@vertex`, `@fragment`, and `@compute @workgroup_size(...)` entry points, `@group`/`@binding` resources, `var<uniform>`, `var<storage, read_write>`, `var<workgroup>`, atomics, barriers (`workgroupBarrier`, `storageBarrier`), pointers, and texture/sampler builtins.
- **Safety & Hardening (`x3d_validate.c`)**:
  - Bounds-clamped dynamic array/vector/matrix indexing (`clamp_array_indices`).
  - Automatic zero-initialization of local variables (`zero_init_locals`).
  - Clip-space depth remapping (`[-1, 1]` to `[0, 1]` for Metal/Vulkan) and configurable NDC Y-orientation (`flip_ndc_y`) for offscreen vs default framebuffers.
- **Code Generators**:
  - `emit_msl.c`: Apple Metal Shading Language 2.1+ with exact `std140`/`std430` struct packing (`packed_float3`, array stride wrappers, matrix helpers) and Transform Feedback vertex buffer capture.
  - `emit_spirv.c` + `spirv_verify.c`: Direct binary SPIR-V 1.3 word stream emitter (zero `glslang`/`shaderc` dependency) verified for SSA dominance, structured control-flow merges, and layout decorations.
  - `emit_glsl.c`: Clean GLSL ES 3.00+ and Desktop GLSL 3.30/4.10 Core emission with stage-isolated default uniform blocks.

### 3. Direct Native Hardware RHI (`src/backend/`)

- **Apple Metal (`src/backend/metal/x3d_metal.m`)**: Direct `MTLDevice`, `MTLCommandQueue`, `MTLRenderPipelineState`, `MTLComputePipelineState`, MSAA resolve attachments, hardware occlusion/timestamp counters, and `IOSurfaceRef` zero-copy texture backing.
- **Vulkan 1.1+ (`src/backend/vulkan/x3d_vulkan.c`)**: Runtime `dlopen` loader (`libvulkan.so.1` / `libvulkan.1.dylib`) requiring zero Vulkan SDK headers at build time, descriptor pool management, pipeline barriers, compute dispatch, and `VK_EXT_external_memory_dma_buf` import/export.
- **OpenGL ES 3.0+ / EGL (`src/backend/gl/x3d_gles_egl.c`)**: Direct embedded Linux GPU binding (`libEGL.so.1` + `libGLESv2.so.2`), surfaceless pbuffer/headless context creation, compute shaders (GLES 3.1+), and `EGL_EXT_image_dma_buf_import`.
- **Desktop OpenGL 3.3 / 4.1 Core (`src/backend/gl/x3d_gl_core.c`)**: macOS `CGL` (`CGLTexImageIOSurface2D`) and Linux `GLX` / surfaceless `EGL` Core Profile backend.
- **Strict Hardware Policy**: Software renderers (`llvmpipe`, `softpipe`, `swrast`, ` SwiftShader`, `Apple Software Renderer`) are rejected unless explicitly allowed by test harness configuration (`allow_software_adapter = true` for CI container parity checks).

### 4. GLES 2.0 / 3.0 & WebGL 1.0 / 2.0 Engine (`src/gles/`)

- Complete WebGL 1.0 & 2.0 object model: Buffers (with target exclusivity and indexed `UBO`/`TransformFeedback` bindings), Shaders, Programs, Textures (`2D`, `CubeMap`, `3D`, `2DArray`, immutable `texStorage*`, compressed `BC`/`ETC2`/`ASTC`), Samplers, Renderbuffers (including multisampled), Framebuffers (MRT `drawBuffers`, `blitFramebuffer`, `invalidateFramebuffer`), Vertex Array Objects (including matrix & instanced attributes), Transform Feedback, Queries, and Fence Sync objects.
- **Zero Steady-State Allocation**: 64-bit FNV-1a pipeline state cache (`100%` steady-state PSO hit rate) + sub-allocated uniform/vertex ring buffers (`0` heap allocations per steady frame) + CPU index range tree for WebGL out-of-bounds element security validation.

## Building & Verification

### CMake Options

| Option | Default | Description |
| --- | --- | --- |
| `X3D_ENABLE_METAL` | `ON` (Apple) | Build Apple Metal + `IOSurface` backend |
| `X3D_ENABLE_VULKAN` | `ON` | Build zero-SDK dynamic Vulkan 1.1+ backend |
| `X3D_ENABLE_GLES` | `ON` (Linux/Android) | Build `libEGL` + `libGLESv2` backend |
| `X3D_ENABLE_GL` | `ON` (Desktop) | Build Desktop OpenGL 3.3/4.1 Core backend |
| `X3D_BUILD_TESTS` | `ON` (Standalone) | Build compiler, RHI parity, GLES3 engine CTests, and `x3d_bench` |

### Run Full Verification Gate

```sh
bash ./verify.sh
```

`verify.sh` builds and executes all three test suites (`x3d_compiler_test`, `x3d_rhi_backend_test`, `x3d_gles_engine_test`) plus `x3d_bench` in both `Release` and `ASan + UBSan` configurations, asserting zero memory leaks (`live_blocks == 0 && live_bytes == 0`), `> 38 dB` cross-backend PSNR parity, `> 99%` PSO cache hit rate, and zero steady-frame allocations.
