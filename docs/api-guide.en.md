<!--
    xuper3d
    docs/api-guide.en.md    2026-12-31

     ______     __  __     ______     ______     __     __
    /\  ___\   /\ \_\ \   /\  ___\   /\___  \   /\ \  _ \ \
    \ \___  \  \ \  __ \  \ \  __\   \/_/  /__  \ \ \/ ".\ \
     \/\_____\  \ \_\ \_\  \ \_____\   /\_____\  \ \__/".~\_\
      \/_____/   \/_/\/_/   \/_____/   \/_____/   \/_/   \/_/.com

    @link    : https://github.com/shezw/xuper3d
    @author  : shezw
    @email   : hello@shezw.com
-->

# xuper3d C11 API & Embedding Guide

[简体中文](api-guide.md) | **English**

This guide provides practical C11 integration patterns for embedding `xuper3d` into native C/C++ applications, game runtimes, and browser engines—covering host memory budget accounting, standalone shader compilation, explicit `x3d_rhi` render/compute pipelines, zero-copy external surface sharing, and stateful `x3d_gles` (GLES 2.0/3.0 & WebGL 1.0/2.0) contexts.

---

## 1. Status Codes & Host Memory Budgeting (`x3d_common.h`)

### 1.1 Status Codes (`X3dStatus`)

Fallible compiler, RHI, and context lifecycle calls return `X3dStatus` (`X3D_OK == 0` on success) and map to human-readable labels via `x3d_status_str(st)`:

| Enum | Value | Meaning |
|---|---|---|
| `X3D_OK` | `0` | Success |
| `X3D_ERR_INVALID_ARG` | `1` | Null pointer, out-of-range offset, invalid dimensions, or illegal enum value |
| `X3D_ERR_NOMEM` | `2` | `X3dAllocator` returned `NULL` (host budget exhausted) or GPU allocation failed |
| `X3D_ERR_UNSUPPORTED` | `3` | Backend not compiled, hardware driver unavailable, or unsupported format/feature |
| `X3D_ERR_COMPILE` | `4` | Shader syntax/semantic error, static OOB index, or recursion detected |
| `X3D_ERR_LINK` | `5` | Vertex/fragment interface mismatch or program link failure |
| `X3D_ERR_VALIDATION` | `6` | Illegal command encoding sequence or `x3d_spirv_verify` structural failure |
| `X3D_ERR_LIMIT` | `7` | Hardware or static engine binding limit exceeded |
| `X3D_ERR_DEVICE_LOST` | `8` | GPU device lost or `X3dGlContext` is in the `context_lost` state |
| `X3D_ERR_BACKEND` | `9` | Native driver API call (Metal / Vulkan / EGL / GL) failed |

### 1.2 Budget-Enforcing `X3dAllocator` Pattern

Because `X3dAllocator` passes exact existing byte counts to both `realloc_fn` and `free_fn`, host applications can enforce hard byte caps and audit post-teardown leaks in O(1) without prepending metadata headers to every block:

```c
#include "xuper3d/x3d_common.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    size_t budget_bytes;
    size_t live_bytes;
    size_t peak_bytes;
    size_t live_blocks;
} HostMemBudget;

static void *budget_alloc(void *ud, size_t bytes) {
    HostMemBudget *b = (HostMemBudget *)ud;
    size_t req = bytes ? bytes : 1u;
    if (b->live_bytes + req > b->budget_bytes) return NULL;
    void *p = malloc(req);
    if (!p) return NULL;
    b->live_bytes += req;
    b->live_blocks++;
    if (b->live_bytes > b->peak_bytes) b->peak_bytes = b->live_bytes;
    return p;
}

static void *budget_realloc(void *ud, void *ptr, size_t old_bytes, size_t new_bytes) {
    HostMemBudget *b = (HostMemBudget *)ud;
    if (!ptr) return budget_alloc(ud, new_bytes);
    size_t req = new_bytes ? new_bytes : 1u;
    if (req > old_bytes && (b->live_bytes + (req - old_bytes) > b->budget_bytes)) {
        return NULL;
    }
    void *np = realloc(ptr, req);
    if (!np) return NULL;
    b->live_bytes = b->live_bytes - old_bytes + req;
    if (b->live_bytes > b->peak_bytes) b->peak_bytes = b->live_bytes;
    return np;
}

static void budget_free(void *ud, void *ptr, size_t bytes) {
    if (!ptr) return;
    HostMemBudget *b = (HostMemBudget *)ud;
    size_t rel = bytes ? bytes : 1u;
    b->live_bytes = (b->live_bytes >= rel) ? (b->live_bytes - rel) : 0u;
    if (b->live_blocks > 0u) b->live_blocks--;
    free(ptr);
}

X3dAllocator make_host_allocator(HostMemBudget *state, size_t max_bytes) {
    memset(state, 0, sizeof(*state));
    state->budget_bytes = max_bytes;
    return (X3dAllocator){
        .user_data  = state,
        .alloc      = budget_alloc,
        .realloc_fn = budget_realloc,
        .free_fn    = budget_free
    };
}
```

Pass the returned `X3dAllocator` to `x3d_compile_shader`, `X3dDeviceConfig.allocator`, or `X3dGlConfig.allocator`, and assert `state.live_blocks == 0 && state.live_bytes == 0` after teardown. Leave the struct zeroed (or pass `x3d_default_allocator()`) when default `stdlib` allocation is sufficient.

---

## 2. Standalone Shader Compilation & Reflection (`x3d_compiler.h`)

The shader compiler requires no active GPU device and can run offline in asset pipelines, build tools, or server-side validators.

### 2.1 Compile Options (`X3dCompileOptions`)

Initialize options with `x3d_compile_options_init(&opts, src_lang, stage, target_lang)` first, then customize fields as needed:

| Field | Default from `x3d_compile_options_init` | Description |
|---|---|---|
| `source_lang` | `src` argument | `X3D_SHADER_LANG_GLSL_ES_100`, `GLSL_ES_300`, or `WGSL` |
| `stage` | `stage` argument | `X3D_STAGE_VERTEX`, `FRAGMENT`, or `COMPUTE` |
| `target_lang` | `dst` argument | `X3D_TARGET_MSL`, `SPIRV`, `GLSL_ES3`, or `GLSL_330` |
| `entry_point` | `"main"` | Entry function name in source (e.g. `"vs_main"` or `"cs_main"` for multi-entry WGSL) |
| `clamp_array_indices` | `true` | Injects branchless bounds clamping on dynamic array/vector/matrix indexing |
| `zero_init_locals` | `true` | Zero-initializes uninitialized local and module-private variables |
| `remap_depth_zero_to_one` | `true` for GLSL -> MSL/SPIR-V | Remaps clip-space Z from `[-1, 1]` to `[0, 1]` at the vertex entry epilogue |
| `flip_ndc_y` | `false` | Flips clip-space `pos.y = -pos.y` at the vertex entry epilogue |
| `default_ubo_msl_slot` | `0` | Metal `[[buffer(N)]]` index reserved for the loose default uniform block |
| `vbo_base_msl_slot` | `16` | Base Metal `[[buffer(16 + slot)]]` index for vertex buffers |
| `xfb_buffer_msl_slot` | `28` | Metal `[[buffer(N)]]` index for Transform Feedback output capture |
| `xfb_varying_count` / `xfb_varyings` | `0` / `NULL` | Optional vertex output varying names to capture for Transform Feedback |
| `explicit_attr_count` / `explicit_attrs` | `0` / `NULL` | Optional vertex input location overrides (`glBindAttribLocation`) |

### 2.2 Compiling WGSL to SPIR-V, Inspecting Reflection & Verifying

```c
#include "xuper3d/x3d_compiler.h"
#include <stdio.h>
#include <string.h>

bool compile_and_inspect_wgsl(const X3dAllocator *alloc, const char *wgsl_src) {
    X3dCompileOptions opts;
    x3d_compile_options_init(&opts, X3D_SHADER_LANG_WGSL, X3D_STAGE_COMPUTE, X3D_TARGET_SPIRV);
    opts.entry_point = "cs_main";

    X3dCompileResult res;
    X3dStatus st = x3d_compile_shader(alloc, wgsl_src, strlen(wgsl_src), &opts, &res);
    if (st != X3D_OK) {
        fprintf(stderr, "Compile failed (%s): %s\n",
                x3d_status_str(st), res.info_log ? res.info_log : "");
        x3d_compile_result_free(&res);
        return false;
    }

    /* x3d_compile_shader automatically verifies generated SPIR-V; x3d_spirv_verify is also callable standalone */
    char verr[256] = {0};
    if (x3d_spirv_verify(res.spirv_words, res.spirv_word_count, verr, sizeof(verr)) != X3D_OK) {
        fprintf(stderr, "Invalid SPIR-V: %s\n", verr);
        x3d_compile_result_free(&res);
        return false;
    }

    printf("Entry: %s | SPIR-V words: %zu | Workgroup: (%u, %u, %u)\n",
           res.entry_name, res.spirv_word_count,
           res.reflection.workgroup_size[0],
           res.reflection.workgroup_size[1],
           res.reflection.workgroup_size[2]);

    for (uint32_t i = 0; i < res.reflection.block_count; ++i) {
        const X3dReflBlock *blk = &res.reflection.blocks[i];
        printf("  Block[%u] '%s': group=%u binding=%u size=%uB storage=%d readonly=%d\n",
               i, blk->name, blk->group, blk->binding, blk->byte_size,
               (int)blk->is_storage, (int)blk->read_only);
    }

    x3d_compile_result_free(&res);
    return true;
}
```

> **Note**: Text targets (`MSL`, `GLSL_ES3`, `GLSL_330`) populate `res.text_code` (`res.text_len` bytes), while `X3D_TARGET_SPIRV` populates `res.spirv_words` (`res.spirv_word_count` 32-bit words). Always release results with `x3d_compile_result_free(&res)`.

---

## 3. Explicit Hardware RHI Lifecycle (`x3d_rhi.h`)

### 3.1 Device Creation & Capabilities

```c
X3dDeviceConfig cfg = {
    .preferred_backend = X3D_BACKEND_AUTO, /* Metal -> Vulkan -> GLES -> GL */
    .allocator         = host_alloc,
    .enable_validation = false
};
X3dDevice *dev = NULL;
X3dStatus st = x3d_device_create(&cfg, &dev);
if (st != X3D_OK) { /* Handle missing hardware GPU */ }

X3dDeviceCaps caps;
dev->ops->get_caps(dev, &caps);
/* Inspect caps.supports_compute, supports_msaa_4x, supports_iosurface, supports_dmabuf, etc. */
```

To bind an existing host GPU handle instead of creating a new one:
- **Metal**: Pass `(__bridge void *)mtl_device` in `cfg.native_device`.
- **EGL (Wayland / DRM-GBM / Surfaceless / fbdev)**: Optionally pass `cfg.native_display` (`wl_display *` or `gbm_device *`) and `cfg.native_window`; when left `NULL`, `xuper3d` bootstraps an X11-free hardware context automatically (`surfaceless -> GBM -> EGLDevice -> fbdev`).

### 3.2 Command Encoding Ordering Rules

`X3dDevice` enforces a strict single-stream command encoding lifecycle (out-of-order calls return `X3D_ERR_VALIDATION`):

1. Call `dev->ops->begin_commands(dev)` to start recording a command batch.
2. **Transfer & Mipmap Operations**: `copy_buffer_to_buffer`, `copy_texture_to_texture`, `blit_texture`, and `generate_mipmaps` must execute **outside** any active render or compute pass (they can also be called outside `begin_commands` as synchronous immediate transfers).
3. **Render Pass (`begin_render_pass` .. `end_render_pass`)**:
   - Configure up to 8 MRT color attachments (`X3dColorAttachment` with `load_op`, `store_op`, and optional single-pass 4x MSAA `resolve_target`) plus an optional `X3dDepthStencilAttachment`.
   - Inside the pass, call `set_render_pipeline`, `set_viewport`, `set_scissor`, `set_vertex_buffer`, `set_index_buffer`, `set_render_resources`, and `draw` / `draw_indexed`.
4. **Compute Pass (`begin_compute_pass` .. `end_compute_pass`)**:
   - Inside the pass, call `set_compute_pipeline`, `set_compute_resources`, and `dispatch_workgroups(dev, gx, gy, gz)`.
5. Call `dev->ops->submit_commands(dev, wait_for_completion)`. When submitting asynchronously (`false`), call `dev->ops->wait_idle(dev)` before reading back timestamps or tearing down in-flight resources.

### 3.3 WGSL GPU Compute (`@compute`) End-to-End Example

```c
#include "xuper3d/x3d_rhi.h"
#include <assert.h>
#include <string.h>

static const char *k_saxpy_wgsl =
    "struct Params { alpha: f32, count: u32, pad0: u32, pad1: u32 };\n"
    "struct Data { values: array<f32> };\n"
    "@group(0) @binding(0) var<uniform> u_params: Params;\n"
    "@group(0) @binding(1) var<storage, read_write> b_data: Data;\n"
    "@compute @workgroup_size(64, 1, 1)\n"
    "fn cs_main(@builtin(global_invocation_id) gid: vec3<u32>) {\n"
    "    if (gid.x < u_params.count) {\n"
    "        b_data.values[gid.x] = b_data.values[gid.x] * u_params.alpha + 1.0;\n"
    "    }\n"
    "}\n";

bool run_gpu_compute(X3dDevice *dev, float *inout_vals, uint32_t count, float alpha) {
    X3dDeviceCaps caps;
    dev->ops->get_caps(dev, &caps);
    if (!caps.supports_compute) return false;

    struct { float alpha; uint32_t count, pad0, pad1; } params = { alpha, count, 0, 0 };
    X3dBuffer *ubo = NULL, *ssbo = NULL;
    assert(dev->ops->create_buffer(dev, sizeof(params), X3D_BUF_UNIFORM, &params, &ubo) == X3D_OK);
    assert(dev->ops->create_buffer(dev, (uint64_t)count * sizeof(float),
                                   X3D_BUF_STORAGE | X3D_BUF_COPY_SRC | X3D_BUF_COPY_DST,
                                   inout_vals, &ssbo) == X3D_OK);

    X3dTargetLang tgt = (dev->kind == X3D_BACKEND_METAL)  ? X3D_TARGET_MSL :
                        (dev->kind == X3D_BACKEND_VULKAN) ? X3D_TARGET_SPIRV :
                        (dev->kind == X3D_BACKEND_GLES)   ? X3D_TARGET_GLSL_ES3 : X3D_TARGET_GLSL_330;
    X3dCompileOptions copts;
    x3d_compile_options_init(&copts, X3D_SHADER_LANG_WGSL, X3D_STAGE_COMPUTE, tgt);
    copts.entry_point = "cs_main";

    X3dShader *cs = NULL;
    assert(dev->ops->create_shader_from_source(dev, k_saxpy_wgsl, strlen(k_saxpy_wgsl), &copts, NULL, &cs) == X3D_OK);

    X3dComputePipelineDesc cp_desc = { .compute_shader = cs };
    X3dComputePipeline *cpipe = NULL;
    assert(dev->ops->create_compute_pipeline(dev, &cp_desc, &cpipe) == X3D_OK);

    X3dBufferBinding bufs[2] = {
        { .group = 0, .binding = 0, .buffer = ubo,  .offset = 0, .size = sizeof(params),         .is_storage = false },
        { .group = 0, .binding = 1, .buffer = ssbo, .offset = 0, .size = (uint64_t)count * 4ULL, .is_storage = true, .read_only = false }
    };
    X3dResourceBindings rb = { .buffer_count = 2, .buffers = bufs };

    assert(dev->ops->begin_commands(dev) == X3D_OK);
    assert(dev->ops->begin_compute_pass(dev) == X3D_OK);
    dev->ops->set_compute_pipeline(dev, cpipe);
    dev->ops->set_compute_resources(dev, &rb);
    dev->ops->dispatch_workgroups(dev, (count + 63u) / 64u, 1u, 1u);
    dev->ops->end_compute_pass(dev);
    assert(dev->ops->submit_commands(dev, true) == X3D_OK);

    assert(dev->ops->read_buffer(dev, ssbo, 0, inout_vals, (uint64_t)count * sizeof(float)) == X3D_OK);

    dev->ops->destroy_compute_pipeline(dev, cpipe);
    dev->ops->destroy_shader(dev, cs);
    dev->ops->destroy_buffer(dev, ssbo);
    dev->ops->destroy_buffer(dev, ubo);
    return true;
}
```

---

## 4. Zero-Copy Surface Import & Export (`X3D_TEX_SHAREABLE_SURFACE`)

Use `X3D_TEX_SHAREABLE_SURFACE` to hand rendered GPU textures directly to a host window compositor (`CALayer` / `IOSurface` on macOS, Wayland/DRM `DMA-BUF` on Linux) or share render targets across devices without CPU readback:

```c
/* 1. Allocate a shareable 2D render target on the producer device (BGRA8_UNORM recommended for IOSurface) */
X3dTextureDesc shared_td = {
    .dim                   = X3D_TEX_DIM_RHI_2D,
    .format                = X3D_FMT_BGRA8_UNORM,
    .width                 = 1280,
    .height                = 720,
    .depth_or_array_layers = 1,
    .mip_level_count       = 1,
    .sample_count          = 1,
    .usage                 = X3D_TEX_RENDER_ATTACHMENT | X3D_TEX_SAMPLED |
                             X3D_TEX_COPY_SRC | X3D_TEX_SHAREABLE_SURFACE
};
X3dTexture *producer_tex = NULL;
assert(producer_dev->ops->create_texture(producer_dev, &shared_td, &producer_tex) == X3D_OK);

/* ... Encode render pass into producer_tex and call submit_commands(producer_dev, true) ... */

/* 2. Export the underlying OS GPU surface descriptor */
X3dExternalSurfaceDesc ext;
assert(producer_dev->ops->export_surface(producer_dev, producer_tex, &ext) == X3D_OK);

/* 3. Import into a consumer device (or pass ext.handle directly to CALayer / Wayland / DRM) */
X3dTexture *consumer_tex = NULL;
assert(consumer_dev->ops->import_surface(consumer_dev, &ext, &consumer_tex) == X3D_OK);

/* On Linux Vulkan, export_surface returns a new fd owned by the caller; import_surface dup()s it internally */
#if defined(__linux__)
if (ext.kind == X3D_EXT_SURFACE_DMABUF_FD && (int)(intptr_t)ext.handle >= 0) {
    close((int)(intptr_t)ext.handle);
}
#endif
```

### Surface Handle Ownership Reference

| `ext.kind` | `ext.handle` Type | `export_surface` Ownership | `import_surface` Ownership |
|---|---|---|---|
| `X3D_EXT_SURFACE_IOSURFACE` | `IOSurfaceRef` | Borrowed from source `X3dTexture` (`CFRetain` if held past texture lifetime) | Internally `CFRetain`s on import and `CFRelease`s on `destroy_texture` |
| `X3D_EXT_SURFACE_DMABUF_FD` | `(void *)(intptr_t)fd` | Newly exported fd owned by caller; caller must `close(fd)` | Internally `dup(fd)`s before `vkAllocateMemory`; caller still owns original `fd` |
| `X3D_EXT_SURFACE_MTL_TEXTURE` | `(__bridge void *)id<MTLTexture>` | — | Retained by ARC while `X3dTexture` is alive |
| `X3D_EXT_SURFACE_VK_IMAGE` | `(void *)(uintptr_t)VkImage` | — | Non-owning wrapper (`owns_image = false`); creates/destroys its own `VkImageView` |
| `X3D_EXT_SURFACE_GL_TEXTURE` | `(void *)(uintptr_t)GLuint` | Borrowed `GLuint` name | Non-owning wrapper around external `GLuint` texture |

---

## 5. Stateful GLES 2.0/3.0 & WebGL 1.0/2.0 Embedding (`x3d_gles.h`)

### 5.1 Context Configuration (`X3dGlConfig`) & Multi-Canvas Device Sharing

```c
/* Create a single hardware X3dDevice shared across multiple WebGL canvases */
X3dDeviceConfig dcfg = { .preferred_backend = X3D_BACKEND_AUTO, .allocator = host_alloc };
X3dDevice *shared_dev = NULL;
assert(x3d_device_create(&dcfg, &shared_dev) == X3D_OK);

X3dGlConfig gl_cfg;
x3d_gl_config_init(&gl_cfg, true, 800, 600); /* true = WebGL 2.0 / GLES 3.0 */
gl_cfg.alpha                   = true;
gl_cfg.depth                   = true;
gl_cfg.stencil                 = true;
gl_cfg.antialias               = true;   /* Automatically allocates 4x MSAA + resolve on FBO 0 */
gl_cfg.premultiplied_alpha     = true;   /* Controls premultiplication during presentation */
gl_cfg.preserve_drawing_buffer = false;  /* false = clears drawing buffer after compositing */
gl_cfg.allocator               = host_alloc;
gl_cfg.shared_device           = shared_dev; /* Borrowed; x3d_gl_context_destroy leaves shared_dev alive */

X3dGlContext *ctx = NULL;
assert(x3d_gl_context_create(&gl_cfg, &ctx) == X3D_OK);
```

### 5.2 Bounds-Checked Pixel Transfer ABI & WebGL Security Enforcement

Unlike raw C OpenGL bindings that accept unbounded `void *` client pointers, `x3d_gles.h` takes **explicit byte capacity arguments** on client pixel transfers to prevent host buffer overreads/overwrites at the ABI boundary:

- `x3d_gl_tex_image_2d(..., const void *pixels, size_t pixels_byte_len)`
- `x3d_gl_tex_sub_image_2d(..., const void *pixels, size_t pixels_byte_len)`
- `x3d_gl_tex_image_3d(..., const void *pixels, size_t pixels_byte_len)`
- `x3d_gl_tex_sub_image_3d(..., const void *pixels, size_t pixels_byte_len)`
- `x3d_gl_read_pixels(..., void *pixels, size_t pixels_byte_cap)`

(When `GL_PIXEL_UNPACK_BUFFER` or `GL_PIXEL_PACK_BUFFER` is bound in WebGL 2.0 mode, `pixels` is treated as a byte offset into the bound PBO and checked against the PBO's allocated byte size.)

Every `X3dGlContext` enforces WebGL 1.0 / 2.0 security guarantees automatically:
- **Buffer Target Exclusivity**: A buffer bound to `GL_ELEMENT_ARRAY_BUFFER` is locked to `X3D_BUF_ROLE_ELEMENT` and cannot be rebound to non-element targets (`GL_ARRAY_BUFFER`, `GL_UNIFORM_BUFFER`, etc.), and vice versa.
- **O(1) Element Index OOB Guard**: `x3d_gl_draw_elements*` verifies via the cached index range table that the maximum referenced vertex fits within every enabled attribute VBO, raising `GL_INVALID_OPERATION` on out-of-bounds draws.
- **Shader Sandboxing**: User GLSL shaders always compile with `clamp_array_indices = true` and `zero_init_locals = true`.
- **Incomplete Texture Black Fallback**: Incomplete mip chains, WebGL 1 NPOT wrap violations, or unfilterable float textures automatically bind a `1x1` opaque black `(0, 0, 0, 1)` dummy texture instead of leaking uninitialized VRAM.

### 5.3 Resize, Context Loss/Restore & Compositor Presentation

- **Canvas Resize**: `x3d_gl_resize(ctx, new_w, new_h)` flushes pending work and reallocates the default color, MSAA, and depth/stencil attachments (per the WebGL spec, the GL viewport state does not auto-mutate on resize; call `x3d_gl_viewport` as appropriate).
- **Context Loss & Recovery (`WEBGL_lose_context`)**:
  - `x3d_gl_lose_context(ctx)` drops GPU resources and transitions into the lost state; the first `x3d_gl_get_error(ctx)` call returns `GL_CONTEXT_LOST_WEBGL` (`0x9242`), and subsequent calls return `GL_NO_ERROR`.
  - `x3d_gl_restore_context(ctx)` rebuilds the default framebuffer and resets the GL state machine.
- **Presentation**:
  - **Zero-Copy Compositing**: `x3d_gl_present_export_surface(ctx, &surf, true)` resolves MSAA, flushes GPU commands, and exports the underlying `IOSurface` or `DMA-BUF`.
  - **Raster Readback Compositing**: `x3d_gl_present_readback_argb(ctx, dst_argb, dst_stride_px, true)` outputs top-left premultiplied `0xAARRGGBB` pixels ready for 2D software/hybrid page compositors.
  - Passing `mark_composited = true` when `cfg.preserve_drawing_buffer == false` schedules an automatic clear of `FBO 0` prior to the next frame's first draw or read, matching HTML5 `<canvas>` compositing semantics.
