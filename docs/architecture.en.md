<!--
    xuper3d
    docs/architecture.en.md    2026-12-31

     ______     __  __     ______     ______     __     __
    /\  ___\   /\ \_\ \   /\  ___\   /\___  \   /\ \  _ \ \
    \ \___  \  \ \  __ \  \ \  __\   \/_/  /__  \ \ \/ ".\ \
     \/\_____\  \ \_\ \_\  \ \_____\   /\_____\  \ \__/".~\_\
      \/_____/   \/_/\/_/   \/_____/   \/_____/   \/_/   \/_/.com

    @link    : https://github.com/shezw/xuper3d
    @author  : shezw
    @email   : hello@shezw.com
-->

# xuper3d Architecture Deep Dive

[简体中文](architecture.md) | **English**

This document details the three-layer internal architecture of `xuper3d`: the multi-language shader compiler (`src/compiler/`), the explicit low-overhead native hardware RHI with zero-copy external surface interop (`src/backend/`), and the zero-steady-allocation OpenGL ES 2.0/3.0 (WebGL 1.0/2.0) state machine engine (`src/gles/`).

---

## 0. Foundation & Deterministic Memory Model (`src/common/`)

Two invariants hold across every subsystem in `xuper3d`:

1. **100% Host Allocator Routing (`X3dAllocator`)**:
   Internal subsystems never call raw `malloc` or `free` directly (`x3d_default_allocator()` wraps standard C library calls only when the caller omits a custom allocator). Both `realloc_fn(user_data, ptr, old_bytes, new_bytes)` and `free_fn(user_data, ptr, bytes)` receive the exact byte size of the existing allocation, enabling host runtimes (embedded browser engines, sandboxed WebGL contexts, or game runtimes) to enforce O(1) atomic memory budgets without per-allocation header overhead.
2. **Two-Tier Allocation Lifetimes**:
   - **Transient Compile-Time Arena (`X3dArena`)**: Lexer tokens, AST nodes, and `X3dIrModule` structures allocate linearly from 32 KiB bump-pointer chunks. Shader compilation completes in `< 1 ms` and releases all scratch chunks in one sweep via `x3d_arena_destroy`.
   - **Steady-State Frame Ring Buffers & Fixed-Capacity Caches**: Once pipelines are warmed up, per-draw inline uniforms, disabled generic vertex attributes, promoted legacy vertex formats, converted topologies/indices, and Vulkan descriptor updates sub-allocate linearly from multi-frame ring buffers, guaranteeing `0` heap allocations per steady-state frame.

---

## 1. Layer 1: Multi-Language Shader Compiler (`src/compiler/`)

`x3d_compile_shader` lowers GLSL ES 1.00, GLSL ES 3.00, and WGSL 1.0 into a shared typed structured intermediate representation (`X3dIrModule`, defined in [include/xuper3d/x3d_ir.h](../include/xuper3d/x3d_ir.h)), runs validation, WebGL/WebGPU safety hardening, and layout reflection on that single IR, and emits target-native shading code or validated binary SPIR-V 1.3.

```mermaid
flowchart LR
    subgraph Input["Shader Sources"]
        G1["GLSL ES 1.00"]
        G3["GLSL ES 3.00"]
        W1["WGSL 1.0"]
    end

    PP["glsl_pp.c\nMacro Expansion / #if / Budgets"]
    GF["glsl_frontend.c\nLexer + Parser + Constant Folding"]
    WF["wgsl_frontend.c\nEntry / Group / Storage / Atomics"]
    IR["X3dIrModule (x3d_ir.c)\nTyped Structured AST/CFG IR"]
    VAL["x3d_validate.c\nAcyclic Call Graph + OOB Clamping\nLocal Zero-Init"]
    REFL["x3d_reflect.c\nSlot Binding + std140/std430 Layout\nX3dShaderReflection"]

    subgraph Output["Target Code Generators"]
        MSL["emit_msl.c\nMSL 2.1+"]
        SPV["emit_spirv.c\nBinary SPIR-V 1.3"]
        VER["spirv_verify.c\nx3d_spirv_verify"]
        GLSL["emit_glsl.c\nGLSL ES 3.00+ / GLSL 3.30+ Core"]
    end

    G1 --> PP --> GF --> IR
    G3 --> PP
    W1 --> WF --> IR
    IR --> VAL --> REFL
    REFL --> MSL
    REFL --> SPV --> VER
    REFL --> GLSL
```

### 1.1 Preprocessor & Frontends (`glsl_pp.c`, `glsl_frontend.c`, `wgsl_frontend.c`)

- **GLSL Preprocessor (`glsl_pp.c`)**: Implements object-like and function-like `#define` macros, `##` token pasting, `#if` / `#elif` / `#ifdef` / `#ifndef` / `defined()` constant integer evaluation, `#version`, `#extension`, and `#pragma`, with strict expansion-depth and output-byte caps against exponential macro expansion bombs.
- **GLSL ES 1.00 & 3.00 Frontend (`glsl_frontend.c`)**:
  - Unifies legacy GLSL ES 1.00 constructs (`attribute`, `varying`, `gl_FragColor`, `gl_FragData[n]`, `texture2D` / `textureCube`) and GLSL ES 3.00 constructs (`layout(location = N) in/out`, `layout(std140) uniform` blocks, signed/unsigned integer vectors and samplers, `texelFetch`, `textureLod`, `textureGrad`, shadow comparison sampling, and `in`/`out`/`inout` parameters).
  - Performs compile-time constant expression folding across scalars, vector constructors, swizzles, indexing, and math builtins for array bounds and `switch` case labels.
- **WGSL 1.0 Frontend (`wgsl_frontend.c`)**:
  - Parses `@vertex`, `@fragment`, and `@compute @workgroup_size(x, y, z)` entry points with parameter-level and struct-member `@builtin(...)`, `@location(N)`, and `@interpolate(flat, centroid)` attributes.
  - Supports `@group(G) @binding(B)` resources, `var<uniform>`, `var<storage, read>` / `var<storage, read_write>` (including trailing runtime-sized arrays `array<T>` and `arrayLength(&buf.arr)`), `var<workgroup>` shared memory, explicit pointers (`ptr<function, T>`, `ptr<workgroup, T>`, `ptr<storage, T>`), atomic builtins (`atomicAdd`, `atomicExchange`, etc.), and barriers (`workgroupBarrier()`, `storageBarrier()`).

### 1.2 Shared Typed Structured IR (`X3dIrModule`)

Rather than flattening control flow prematurely into unstructured basic blocks—which degrades readable MSL/GLSL source emission—`X3dIrModule` pairs a deduplicated type table with structured control-flow statements and canonicalized builtin operations:

- **Type Table (`X3dIrType`)**: Uniquely interns scalars (`void`, `bool`, `i32`, `u32`, `f32`, `f16`), vectors (`2..4` components), column-major matrices (`2x2..4x4`), fixed-size arrays, SSBO runtime arrays (`X3D_TYPE_RUNTIME_ARRAY`), structs, separate textures (`X3D_TYPE_TEXTURE`), separate samplers (`X3D_TYPE_SAMPLER`), combined image-samplers (`X3D_TYPE_COMBINED_SAMPLER`), atomics, and storage-qualified pointers (`X3D_TYPE_PTR`).
- **Storage Classes (`X3dStorageClass`)**: Separates `FUNCTION`, `PRIVATE`, `WORKGROUP`, `UNIFORM_CONSTANT` (GL loose default uniforms and samplers/textures), `UNIFORM` (UBOs), `STORAGE` (SSBOs), `STAGE_IN`, and `STAGE_OUT`.
- **Structured Control Flow**: Preserves `IF`, `FOR`, `WHILE`, `DO_WHILE`, `SWITCH`, `BREAK`, `CONTINUE`, `DISCARD`, and `RETURN`, mapping cleanly to high-level MSL/GLSL statements while allowing `emit_spirv.c` to lower directly into Vulkan-compliant structured CFGs with explicit `OpSelectionMerge` and `OpLoopMerge` headers.

### 1.3 Validation & WebGL/WebGPU Safety Lowering (`x3d_validate.c`)

`x3d_validate_and_lower_ir` enforces untrusted-shader safety invariants directly on the IR:

1. **Call-Graph Recursion Rejection**: Builds a `func_count x func_count` call adjacency matrix and rejects any direct or indirect cycle with `X3D_ERR_COMPILE`.
2. **Array, Vector & Matrix Out-of-Bounds Hardening (`clamp_array_indices`)**:
   - Constant indices evaluated at compile time that fall outside `[0, bound_len)` fail compilation immediately (`X3D_ERR_COMPILE`), matching GLSL ES and WGSL specifications.
   - Dynamic runtime indices on fixed-bound arrays, vectors, or matrix columns record `clamp_len = bound_len` when `opts->clamp_array_indices` is enabled (default `true`), causing every emitter to wrap the index in a branchless `clamp(uint(idx), 0u, bound_len - 1u)`.
3. **Deterministic Local Variable Zero-Initialization (`zero_init_locals`)**: Injects type-recursive zero constructors (`x3d_ir_zero_expr`) into all uninitialized `FUNCTION` and `PRIVATE` variables when `opts->zero_init_locals` is enabled (default `true`), preventing cross-context GPU register/stack leakage.
4. **Single-Point Clip-Space Adjustment**: `X3D_BUILTIN_POSITION` remains canonical throughout the IR; each backend emitter applies `opts->flip_ndc_y` (`pos.y = -pos.y`) and `opts->remap_depth_zero_to_one` (`pos.z = pos.z * 0.5 + pos.w * 0.5`) exactly once in the entry epilogue, avoiding double-application across multiple `return` paths.

### 1.4 Layout Computation & Reflection (`x3d_reflect.c`)

`x3d_build_reflection` computes deterministic cross-API layouts and populates `X3dShaderReflection`:

- **Stage I/O Location Assignment**: Honors pre-link `opts->explicit_attrs` (`glBindAttribLocation` overrides) and explicit `layout(location = N)` / `@location(N)` annotations first, then assigns non-overlapping locations to remaining stage variables (accounting for multi-column matrix and array slot spans).
- **Default Uniform Block Packing**: Packs loose GLSL uniforms into a 16-byte-aligned synthetic constant block (`default_uniform_bytes`), recording each uniform's `byte_offset`, `byte_size`, `array_stride`, and `matrix_stride` so Metal (`[[buffer(0)]]`) and Vulkan (default UBO descriptor) update all loose uniforms in a single buffer binding.
- **`std140` & `std430` Block Layout**: Computes exact member offsets, alignments, strides, and padded block sizes for UBOs (`std140` 16B array/struct rounding) and SSBOs (`std430` tight scalar/vector array packing with 16B `vec3` alignment).

### 1.5 Target Code Generators & Built-In SPIR-V Verifier

- **Apple MSL 2.1+ (`emit_msl.c`)**:
  - Sanitizes all Metal/C++ reserved identifiers (`metal`, `device`, `thread`, `kernel`, `half`, `sampler`, `main`, etc.).
  - **Exact `std140`/`std430` `vec3` Packing**: Because Metal's `float3` occupies 16 bytes (`sizeof(float3) == 16`) whereas GLSL/WGSL `vec3` occupies 12 bytes (allowing a trailing `float` at offset 12), `emit_msl.c` emits `packed_float3`, explicit padding fields, and 16B-stride array wrapper structs inside `std140`/`std430` buffers so host C structs remain byte-identical across Metal, Vulkan, and OpenGL.
  - **Deterministic Buffer Slot Partitioning**: Reserves `[[buffer(0)]]` (`default_ubo_msl_slot`) for the default uniform block, maps UBOs/SSBOs to subsequent buffer slots, places vertex buffers starting at `[[buffer(16)]]` (`vbo_base_msl_slot`), and binds Transform Feedback capture output at `[[buffer(28)]]` (`xfb_buffer_msl_slot`).
- **Binary SPIR-V 1.3 & Structural Validator (`emit_spirv.c`, `spirv_verify.c`)**:
  - Emits binary SPIR-V 1.3 words directly into an `X3dU32Buf` (magic `0x07230203`, `GLSL.std.450` extended instructions, logical addressing), synthesizing `OpSampledImage` pairs for WGSL separate textures/samplers and emitting explicit `Offset`, `ArrayStride`, `MatrixStride`, `ColMajor`/`RowMajor`, atomic, and memory-barrier instructions.
  - Every generated module is immediately checked in-memory by `x3d_spirv_verify`, which validates word bounds, strict 11-section SPIR-V ordering (`Capability -> Extension -> ExtInstImport -> MemoryModel -> EntryPoint -> ExecutionMode -> Debug -> Annotation -> Types/Globals -> Functions`), ID classifications, basic-block terminators, structured `OpSelectionMerge`/`OpLoopMerge` targets, and cross-block **SSA dominance** before a single word reaches the Vulkan driver.
- **GLSL ES 3.00+ & Desktop GLSL Core (`emit_glsl.c`)**:
  - Emits clean `#version 300 es` (upgrading to `#version 310 es` for compute/SSBOs) or `#version 330 core` / `#version 410 core` / `#version 430 core`, automatically combining WGSL separate `texture_*` + `sampler` bindings into target GLSL sampler calls.

---

## 2. Layer 2: Explicit Hardware RHI & Zero-Copy Surface Interop (`src/backend/`)

`x3d_rhi.h` exposes an explicit command, pipeline, and resource ABI via `X3dDevice` and its `X3dDeviceOps` vtable.

### 2.1 Multi-Context Shared Device & Command Ownership Handoff (`active_cmd_owner`)

Host applications such as browsers or multi-viewport editors frequently run multiple WebGL contexts or RHI renderers concurrently. Creating separate GPU devices per canvas wastes memory and prevents zero-copy texture sharing.

`X3dDevice` embeds a lightweight command-ownership handoff protocol:

```c
struct X3dDevice {
    uint32_t            abi_version;
    X3dBackendKind      kind;
    X3dAllocator        alloc;
    const X3dDeviceOps *ops;
    void               *impl;
    void               *active_cmd_owner;
    void              (*flush_cmd_owner)(void *owner);
};
```

```mermaid
sequenceDiagram
    participant CtxA as "X3dGlContext A"
    participant CtxB as "X3dGlContext B"
    participant Dev as "Shared X3dDevice"

    CtxA->>Dev: "begin_commands() -> active_cmd_owner = CtxA"
    CtxA->>Dev: "begin_render_pass() + draw()"
    Note over CtxA,Dev: "CtxA keeps its render pass open to batch draws"
    CtxB->>Dev: "x3d_gles_ensure_commands(CtxB) sees active_cmd_owner == CtxA"
    Dev->>CtxA: "flush_cmd_owner(CtxA) -> end_render_pass() + submit_commands(false)"
    CtxB->>Dev: "begin_commands() -> active_cmd_owner = CtxB"
    CtxB->>Dev: "begin_render_pass() + draw()"
```

Multiple `X3dGlContext` instances can share one borrowed `X3dDevice` via `X3dGlConfig.shared_device`. While a context issues back-to-back draw calls to the same framebuffer, it keeps its RHI render pass open to coalesce draws. As soon as another context needs the device, `x3d_gles_ensure_commands` invokes `dev->flush_cmd_owner(dev->active_cmd_owner)`, cleanly closing the previous owner's render pass and submitting its command buffer before starting the new owner's recording.

### 2.2 Zero-Copy External Surface Interop (`IOSurface` / `DMA-BUF`)

Textures created with `X3D_TEX_SHAREABLE_SURFACE` (or imported/exported via `import_surface` / `export_surface`) bind directly to OS-level shared GPU memory primitives:

| Platform / Backend | External Surface Kind (`X3dExternalSurfaceKind`) | Native Zero-Copy Mechanism | Ownership & Lifetime Rules |
|---|---|---|---|
| macOS (`METAL`) | `X3D_EXT_SURFACE_IOSURFACE` / `X3D_EXT_SURFACE_MTL_TEXTURE` | `IOSurfaceCreate` + `[MTLDevice newTextureWithDescriptor:iosurface:plane:0]` | `import_surface` calls `CFRetain(surf)` and releases on `destroy_texture`; `export_surface` returns a borrowed `IOSurfaceRef` (`CFRetain` if held past texture lifetime) |
| macOS (`GL`) | `X3D_EXT_SURFACE_IOSURFACE` / `X3D_EXT_SURFACE_GL_TEXTURE` | Dynamic `IOSurface.framework` + `CGL` Core Profile interop | Shares backing pages directly with Cocoa `CALayer` / `CGImage` or Metal |
| Linux (`VULKAN`) | `X3D_EXT_SURFACE_DMABUF_FD` / `X3D_EXT_SURFACE_VK_IMAGE` | `VK_KHR_external_memory_fd` + `VK_EXT_external_memory_dma_buf` (`vkGetMemoryFdKHR` / `VkImportMemoryFdInfoKHR`) | `export_surface` returns a newly exported fd owned by the caller (`close(fd)` when done); `import_surface` `dup()`s the caller's fd before handing ownership to `vkAllocateMemory` |
| Linux (`GLES`) | `X3D_EXT_SURFACE_DMABUF_FD` / `X3D_EXT_SURFACE_GL_TEXTURE` | `EGL_EXT_image_dma_buf_import` (`eglCreateImageKHR` + `glEGLImageTargetTexture2DOES`) with DRM FourCC (`AR24`/`AB24`/`R8  `/`GR88`) | Binds external `DMA-BUF` directly as a renderable/sampleable `GL_TEXTURE_2D` with zero CPU copies |

### 2.3 Per-Backend Implementation Highlights

- **Apple Metal (`src/backend/metal/x3d_metal.m`)**:
  - 3-frame (`X3D_MTL_RING_FRAMES = 3`) 4 MiB sub-allocated `MTLResourceStorageModeShared` ring buffers (256B aligned); inline uniforms `<= 4 KiB` use `setVertexBytes`/`setFragmentBytes` directly, spilling larger payloads into the frame ring.
  - Dual 128-bit hash caches deduplicating compiled `MTLLibrary` instances and `MTLRenderPipelineState` / `MTLDepthStencilState` objects.
  - Precompiled internal MSL scaled/flipped blit shaders (1x nearest/linear + `texture2d_ms` manual MSAA resolve) and hardware `MTLCounterSampleBuffer` timestamp/occlusion sampling.
- **Vulkan 1.1+ (`src/backend/vulkan/x3d_vulkan.c`)**:
  - **Zero-SDK Dynamic Loader**: Uses self-contained C11 Vulkan ABI definitions (`x3d_vulkan_defs.h`) and runtime `dlopen("libvulkan.so.1")` / `"libvulkan.1.dylib"` / `"vulkan-1.dll"`, negotiating `VK_KHR_portability_enumeration` / `VK_KHR_portability_subset` on MoltenVK and falling back gracefully to Vulkan 1.0 instances when needed.
  - **Slab Memory Suballocator**: Sub-allocates buffers and non-exported images from 8 MiB `VkDeviceMemory` slabs (`X3dVkMemBlock` coalescing free-lists) per memory type, avoiding `maxMemoryAllocationCount` exhaustion while routing exportable DMA-BUF images to dedicated allocations.
  - **Per-Subresource Image Layout Tracking**: Tracks exact `VkImageLayout` per `(mip, layer)` (using a zero-malloc inline `inline_layouts[16]` array for textures with `<= 16` subresources) and emits minimal `VkImageMemoryBarrier` transitions across render, compute, transfer, and blit passes.
- **EGL/GLES 3.0+ (`src/backend/gles/x3d_gles_rhi.c`) & Desktop GL Core (`src/backend/gl/x3d_gl_core.c`)**:
  - Share `x3d_gl_rhi_common.inc` with zero compile-time GL/EGL header dependencies and 100% `dev->alloc` routing.
  - Maintain a 1 MiB `GL_STREAM_DRAW` uniform ring buffer (aligned to `GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT`) and shadow state registers (`sh_depth_test`, `sh_cull_mode`, `sh_blend_enable`, etc.) to suppress redundant driver state calls.
  - Automatically bootstrap headless hardware contexts via surfaceless `EGL_NO_SURFACE` or `1x1` pbuffers on displayless Linux nodes.

---

## 3. Layer 3: Stateful GLES 2.0/3.0 & WebGL 1.0/2.0 Engine (`src/gles/`)

`x3d_gles` implements the full stateful OpenGL ES 2.0/3.0 and WebGL 1.0/2.0 object model on top of `x3d_rhi`—including VAOs, UBOs, instanced draws, MRT (`drawBuffers`), 3D/2DArray/immutable textures, Sampler objects, Transform Feedback, occlusion/timer queries, fence syncs, compressed formats (`BC`/`ETC2`/`ASTC`), and WebGL pixel unpack `UNPACK_FLIP_Y_WEBGL` / `UNPACK_PREMULTIPLY_ALPHA_WEBGL` conversions.

### 3.1 64-Bit FNV-1a Pipeline State Cache (`X3dGlesPsoKey`)

While OpenGL mutates blend factors, depth/stencil state, cull mode, and vertex pointers freely between draw calls, Metal and Vulkan require immutable pipeline state objects (`X3dRenderPipeline`).

At each draw call, `x3d_gles_draw.c` packs active state into a dense `X3dGlesPsoKey`:
- Compiled vertex and fragment stage serials (`vs_serial`, `fs_serial`);
- Primitive topology, cull mode, front-face winding, MSAA sample count, and polygon offset;
- Depth/stencil format, depth test/write/compare, and separate front/back stencil operations;
- Up to 8 MRT color attachment formats, blend enables, RGB/Alpha blend factors and ops, and channel write masks (automatically masking out Alpha writes and folding `DST_ALPHA` factors to `1` when drawing to `FBO 0` with `cfg.alpha == false`);
- Active vertex buffer strides, instancing divisors, and per-attribute formats/offsets.

`x3d_hash64` hashes `X3dGlesPsoKey` into a 256-entry `pso_cache` (`X3D_GLES_PSO_CACHE_CAP`) with LRU eviction on capacity overflow and targeted invalidation (`x3d_gles_invalidate_pso_for_shader`) on shader re-link, achieving a **100.00% steady-state PSO hit rate**.

### 3.2 Dual-Variant Y-Orientation for Default Framebuffer vs Offscreen FBOs

OpenGL defines texture coordinates with a bottom-left origin, whereas Metal/Vulkan render targets and OS compositor surfaces (`IOSurface` / `DMA-BUF`) use a top-left origin:

- **Default Framebuffer (`FBO 0`)**: Uses the primary vertex shader variant (`vs_stage`), rendering directly in **top-left** orientation inside `default_color_tex` so `x3d_gl_present_export_surface` hands the underlying `IOSurface` or `DMA-BUF` straight to the host compositor with zero full-screen flip copies.
- **User Offscreen Framebuffers (`FBO != 0`)**: Lazily compiles and caches a companion vertex shader variant (`vs_stage_yflip`) with `flip_ndc_y = true`, simultaneously inverting `front_face` (`CCW <-> CW`) in `X3dGlesPsoKey` and mirroring `viewport`/`scissor` Y coordinates so offscreen render-to-texture passes (shadow maps, MRT HDR buffers) match native OpenGL texel coordinates in both `texture()` sampling and `glReadPixels`.

### 3.3 Dynamic Ring Buffers for Zero Steady-State Allocations

To bridge legacy GLES conveniences onto explicit RHI pipelines without per-draw heap allocations, `X3dGlContext` sub-allocates from three growable ring buffers reset across command epochs:

1. **`const_attrib_ring`**: Packs disabled generic vertex attributes (`glVertexAttrib4f` / `glVertexAttribI4i` / `glVertexAttribI4ui`) into a ring slot bound with `array_stride = 0`.
2. **`dyn_vbo_ring`**: Promotes unaligned vertex attribute offsets/strides or legacy formats (`GL_FIXED`, 3-component `GL_BYTE`/`GL_SHORT`, etc.) on the fly into 16B-aligned hardware-native vertex streams.
3. **`dyn_ibo_ring`**: Expands `GL_LINE_LOOP`, `GL_TRIANGLE_FAN`, and 8-bit `GL_UNSIGNED_BYTE` element arrays into RHI-native `LINE_LIST` / `TRIANGLE_LIST` topologies with `UINT16` / `UINT32` indices.

### 3.4 CPU Index Range Cache for WebGL Out-of-Bounds Security

WebGL requires rejecting any `glDrawElements` call whose maximum element index exceeds the bounds of any enabled vertex attribute buffer (`GL_INVALID_OPERATION`) rather than allowing out-of-bounds GPU memory reads. Scanning index buffers linearly on every draw call would bottleneck high-draw-count scenes.

Every `X3dGlesBuffer` maintains a CPU shadow copy paired with a **two-level O(1) index range validation cache**:
- **Whole-Buffer Cache**: Stores `valid_u8` / `valid_u16` / `valid_u32` and `max_u8` / `max_u16` / `max_u32` for full-buffer draws.
- **4-Slot Sub-Range Cache (`X3dGlesIdxRangeCache`)**: Caches `(byte_offset, elem_count, type) -> (max_index, has_non_restart)` for multi-mesh packed index buffers while respecting WebGL 2.0 `GL_PRIMITIVE_RESTART_FIXED_INDEX` sentinels (`0xFF`, `0xFFFF`, `0xFFFFFFFF`).
- **Targeted Invalidation**: `x3d_gles_buffer_invalidate_index_cache` clears cached ranges only when buffer contents mutate (`glBufferData`, `glBufferSubData`, `glCopyBufferSubData`, Transform Feedback writes, or PBO readbacks), keeping steady-state WebGL OOB checks O(1).
