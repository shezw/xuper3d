<!--
    xuper3d
    docs/api-guide.md    2026-12-31

     ______     __  __     ______     ______     __     __
    /\  ___\   /\ \_\ \   /\  ___\   /\___  \   /\ \  _ \ \
    \ \___  \  \ \  __ \  \ \  __\   \/_/  /__  \ \ \/ ".\ \
     \/\_____\  \ \_\ \_\  \ \_____\   /\_____\  \ \__/".~\_\
      \/_____/   \/_/\/_/   \/_____/   \/_____/   \/_/   \/_/.com

    @link    : https://github.com/shezw/xuper3d
    @author  : shezw
    @email   : hello@shezw.com
-->

# xuper3d C11 API 接入指南

**简体中文** | [English](api-guide.en.md)

本指南面向将 `xuper3d` 嵌入原生 C/C++ 应用程序、游戏运行时或浏览器引擎的开发者，覆盖宿主内存预算审计、独立着色器编译、显式 `x3d_rhi` 渲染与计算管线、零拷贝跨框架表面互操作以及 `x3d_gles`（GLES 2.0/3.0 与 WebGL 1.0/2.0）上下文集成。

---

## 1. 错误处理与宿主内存预算审计 (`x3d_common.h`)

### 1.1 状态码 (`X3dStatus`)

所有可能失败的编译器、RHI 与上下文生命周期 API 均返回 `X3dStatus`（成功为 `X3D_OK == 0`），可通过 `x3d_status_str(st)` 转换为可读字符串：

| 状态枚举 | 值 | 触发场景 |
|---|---|---|
| `X3D_OK` | `0` | 操作成功 |
| `X3D_ERR_INVALID_ARG` | `1` | 空指针、越界偏移、非法纹理尺寸或无效枚举参数 |
| `X3D_ERR_NOMEM` | `2` | `X3dAllocator` 返回 `NULL`（宿主内存配额耗尽）或 GPU 显存不足 |
| `X3D_ERR_UNSUPPORTED` | `3` | 当前平台未编译目标后端、硬件驱动缺失或纹理格式/特性不支持 |
| `X3D_ERR_COMPILE` | `4` | 着色器词法/语法/语义错误、静态索引越界或检测到递归调用 |
| `X3D_ERR_LINK` | `5` | 顶点/片元阶段接口不匹配或链接失败 |
| `X3D_ERR_VALIDATION` | `6` | 命令录制顺序错误（如在 Render Pass 内执行拷贝）或 `x3d_spirv_verify` 校验失败 |
| `X3D_ERR_LIMIT` | `7` | 超出硬件或引擎静态槽位上限 |
| `X3D_ERR_DEVICE_LOST` | `8` | GPU 设备丢失或 `X3dGlContext` 处于 `context_lost` 状态 |
| `X3D_ERR_BACKEND` | `9` | 底层原生驱动 API（Metal / Vulkan / EGL / GL）调用失败 |

### 1.2 带配额上限的 `X3dAllocator` 实现模板

`X3dAllocator` 在 `realloc_fn` 与 `free_fn` 中显式回传旧块字节数，宿主无需额外分配头部即可实现精确到字节的硬上限控制与零泄漏校验：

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

将该 `X3dAllocator` 传入 `x3d_compile_shader`、`X3dDeviceConfig.allocator` 或 `X3dGlConfig.allocator` 后，待对象销毁完毕即可断言 `state.live_blocks == 0 && state.live_bytes == 0`。若无需自定义统计，留零或传入 `x3d_default_allocator()` 即可。

---

## 2. 独立着色器编译器与反射 (`x3d_compiler.h`)

着色器编译器不依赖任何 GPU 设备上下文，可在离线构建工具、资源打包器或服务端独立运行。

### 2.1 编译选项 (`X3dCompileOptions`)

始终先调用 `x3d_compile_options_init(&opts, src_lang, stage, target_lang)` 初始化安全默认值，再按需覆写特定字段：

| 字段 | `x3d_compile_options_init` 默认值 | 作用 |
|---|---|---|
| `source_lang` | 传入的 `X3dShaderLang` | `X3D_SHADER_LANG_GLSL_ES_100` / `GLSL_ES_300` / `WGSL` |
| `stage` | 传入的 `X3dShaderStage` | `X3D_STAGE_VERTEX` / `FRAGMENT` / `COMPUTE` |
| `target_lang` | 传入的 `X3dTargetLang` | `X3D_TARGET_MSL` / `SPIRV` / `GLSL_ES3` / `GLSL_330` |
| `entry_point` | `"main"` | 源着色器入口函数名（WGSL 多入口文件可设为 `"vs_main"` / `"cs_main"` 等） |
| `clamp_array_indices` | `true` | 为动态数组/向量/矩阵下标注入无分支边界钳制 |
| `zero_init_locals` | `true` | 为未初始化的局部/私有变量注入确定性零值 |
| `remap_depth_zero_to_one` | GLSL 转 MSL/SPIR-V 时为 `true` | 在顶点入口末尾将裁剪空间 Z 从 `[-1, 1]` 映射至 `[0, 1]` |
| `flip_ndc_y` | `false` | 在顶点入口末尾执行 `pos.y = -pos.y` |
| `default_ubo_msl_slot` | `0` | MSL 默认 Uniform 块绑定的 `[[buffer(N)]]` 槽位 |
| `vbo_base_msl_slot` | `16` | MSL 顶点属性缓冲起始槽位（槽位 `s` 映射到 `[[buffer(16 + s)]]`） |
| `xfb_buffer_msl_slot` | `28` | MSL Transform Feedback 输出缓冲区槽位 |
| `xfb_varying_count` / `xfb_varyings` | `0` / `NULL` | 顶点阶段需捕获输出的 Transform Feedback 变量名数组 |
| `explicit_attr_count` / `explicit_attrs` | `0` / `NULL` | 显式覆盖顶点输入属性 `location`（用于 `glBindAttribLocation`） |

### 2.2 离线编译、反射读取与 SPIR-V 校验示例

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

    /* x3d_compile_shader 生成 SPIR-V 时内部已校验一次；也可对外部 SPIR-V 字流独立调用校验器 */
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

> **提示**：当目标为文本语言（`MSL` / `GLSL_ES3` / `GLSL_330`）时，源码保存在 `res.text_code`（长度 `res.text_len`）；当目标为 `X3D_TARGET_SPIRV` 时，二进制字流保存在 `res.spirv_words`（字数 `res.spirv_word_count`）。使用完毕必须调用 `x3d_compile_result_free(&res)`。

---

## 3. 显式硬件 RHI 编程模型 (`x3d_rhi.h`)

### 3.1 设备生命周期与能力查询

```c
X3dDeviceConfig cfg = {
    .preferred_backend = X3D_BACKEND_AUTO, /* Metal -> Vulkan -> GLES -> GL */
    .allocator         = host_alloc,
    .enable_validation = false
};
X3dDevice *dev = NULL;
X3dStatus st = x3d_device_create(&cfg, &dev);
if (st != X3D_OK) { /* 处理无可用硬件 GPU */ }

X3dDeviceCaps caps;
dev->ops->get_caps(dev, &caps);
/* 检查 caps.supports_compute / supports_msaa_4x / supports_iosurface / supports_dmabuf 等 */
```

若宿主已有外部原生设备上下文，可通过 `X3dDeviceConfig` 注入：
- **Metal**：将 `(__bridge void *)mtl_device` 赋给 `cfg.native_device`。
- **EGL（Wayland / DRM-GBM / Surfaceless / fbdev）**：可传入宿主 `native_display`（如 `wl_display *` 或 `gbm_device *`）与 `native_window`；留 `NULL` 时自动按 `surfaceless -> GBM -> EGLDevice -> fbdev` 顺序创建零 X11 硬件上下文。

### 3.2 命令录制状态机规则

`X3dDevice` 采用清晰的单层命令编码生命周期，违规顺序将返回 `X3D_ERR_VALIDATION`：

1. 调用 `dev->ops->begin_commands(dev)` 开启当前帧命令录制。
2. **Pass 外传输操作**：`copy_buffer_to_buffer`、`copy_texture_to_texture`、`blit_texture`、`generate_mipmaps` 必须在任何 Render Pass 与 Compute Pass **外部**调用（或在 `begin_commands` 之外作为同步即时命令调用）。
3. **渲染通道 (`begin_render_pass` .. `end_render_pass`)**：
   - 通过 `X3dRenderPassDesc` 指定最多 8 个颜色附件（`X3dColorAttachment`：支持 `load_op`、`store_op` 与 4x MSAA 的 `resolve_target` 单次硬件解析）及可选的深度/模板附件（`X3dDepthStencilAttachment`）。
   - 通道内依次调用 `set_render_pipeline`、`set_viewport`、`set_scissor`、`set_vertex_buffer`、`set_index_buffer`、`set_render_resources` 与 `draw` / `draw_indexed`。
4. **计算通道 (`begin_compute_pass` .. `end_compute_pass`)**：
   - 通道内调用 `set_compute_pipeline`、`set_compute_resources` 与 `dispatch_workgroups(dev, gx, gy, gz)`。
5. 调用 `dev->ops->submit_commands(dev, wait_for_completion)` 提交执行；异步提交（`false`）后如需在销毁资源或 CPU 测量前同步，调用 `dev->ops->wait_idle(dev)`。

### 3.3 WGSL GPU 计算管线 (`@compute`) 完整示例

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
        { .group = 0, .binding = 0, .buffer = ubo,  .offset = 0, .size = sizeof(params),              .is_storage = false },
        { .group = 0, .binding = 1, .buffer = ssbo, .offset = 0, .size = (uint64_t)count * 4ULL,      .is_storage = true, .read_only = false }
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

## 4. 零拷贝共享表面导入与导出 (`X3D_TEX_SHAREABLE_SURFACE`)

当需要将 `xuper3d` 渲染的纹理直接交给宿主窗口合成器（macOS `CALayer` / `IOSurface` 或 Linux Wayland/DRM `DMA-BUF`），或在两个设备上下文之间零拷贝共享渲染目标时，使用 `X3D_TEX_SHAREABLE_SURFACE`：

```c
/* 1. 在生产者设备上创建可共享渲染目标（macOS IOSurface 推荐使用 BGRA8_UNORM） */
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

/* ... 执行渲染并调用 submit_commands(producer_dev, true) 确保 GPU 写入完成 ... */

/* 2. 导出底层操作系统零拷贝句柄 */
X3dExternalSurfaceDesc ext;
assert(producer_dev->ops->export_surface(producer_dev, producer_tex, &ext) == X3D_OK);

/* 3. 导入消费者设备（或直接将 ext.handle 作为 IOSurfaceRef / DMA-BUF fd 交给宿主合成器） */
X3dTexture *consumer_tex = NULL;
assert(consumer_dev->ops->import_surface(consumer_dev, &ext, &consumer_tex) == X3D_OK);

/* Linux Vulkan 导出的 DMA-BUF fd 由调用方拥有；import_surface 内部已 dup()，因此此处需关闭导出的 fd */
#if defined(__linux__)
if (ext.kind == X3D_EXT_SURFACE_DMABUF_FD && (int)(intptr_t)ext.handle >= 0) {
    close((int)(intptr_t)ext.handle);
}
#endif
```

### 句柄生命周期速查表

| `ext.kind` | `ext.handle` 实际类型 | `export_surface` 返回句柄所有权 | `import_surface` 参数所有权 |
|---|---|---|---|
| `X3D_EXT_SURFACE_IOSURFACE` | `IOSurfaceRef` | 借用自源 `X3dTexture`（跨纹理生命周期持有需 `CFRetain`） | 内部自动 `CFRetain`，销毁导入纹理时自动 `CFRelease` |
| `X3D_EXT_SURFACE_DMABUF_FD` | `(void *)(intptr_t)fd` | 调用方拥有新导出的 `fd`，使用完毕须 `close(fd)` | 内部自动 `dup(fd)`，调用方仍负责关闭自己的原始 `fd` |
| `X3D_EXT_SURFACE_MTL_TEXTURE` | `(__bridge void *)id<MTLTexture>` | — | ARC 引用持有该 `MTLTexture` |
| `X3D_EXT_SURFACE_VK_IMAGE` | `(void *)(uintptr_t)VkImage` | — | 非拥有包装（`owns_image = false`），仅自建销毁 `VkImageView` |
| `X3D_EXT_SURFACE_GL_TEXTURE` | `(void *)(uintptr_t)GLuint` | 借用源纹理名 | 非拥有包装外部 `GLuint` 纹理名 |

---

## 5. GLES 2.0/3.0 与 WebGL 1.0/2.0 状态机嵌入 (`x3d_gles.h`)

### 5.1 上下文配置 (`X3dGlConfig`) 与多画布设备共享

```c
/* 创建单个底层硬件设备，供页面内多个 WebGL 画布共享 */
X3dDeviceConfig dcfg = { .preferred_backend = X3D_BACKEND_AUTO, .allocator = host_alloc };
X3dDevice *shared_dev = NULL;
assert(x3d_device_create(&dcfg, &shared_dev) == X3D_OK);

X3dGlConfig gl_cfg;
x3d_gl_config_init(&gl_cfg, true, 800, 600); /* true = WebGL 2.0 / GLES 3.0 */
gl_cfg.alpha                   = true;
gl_cfg.depth                   = true;
gl_cfg.stencil                 = true;
gl_cfg.antialias               = true;   /* 支持时自动为默认帧缓冲启用 4x MSAA + Resolve */
gl_cfg.premultiplied_alpha     = true;   /* 控制呈现输出时是否按预乘 Alpha 处理 */
gl_cfg.preserve_drawing_buffer = false;  /* false = 每次标记合成后下一帧自动清空画布 */
gl_cfg.allocator               = host_alloc;
gl_cfg.shared_device           = shared_dev; /* 借用共享设备，销毁上下文时不会销毁 shared_dev */

X3dGlContext *ctx = NULL;
assert(x3d_gl_context_create(&gl_cfg, &ctx) == X3D_OK);
```

### 5.2 C11 内存安全像素 API 与 WebGL 安全保障

与传统 C OpenGL 裸指针 API 不同，`x3d_gles.h` 对读写客户端内存的像素传输接口增加了**显式字节容量参数**，从 ABI 层面阻止客户端缓冲区溢出：

- `x3d_gl_tex_image_2d(..., const void *pixels, size_t pixels_byte_len)`
- `x3d_gl_tex_sub_image_2d(..., const void *pixels, size_t pixels_byte_len)`
- `x3d_gl_tex_image_3d(..., const void *pixels, size_t pixels_byte_len)`
- `x3d_gl_tex_sub_image_3d(..., const void *pixels, size_t pixels_byte_len)`
- `x3d_gl_read_pixels(..., void *pixels, size_t pixels_byte_cap)`

（当在 WebGL 2.0 模式下绑定了 `GL_PIXEL_UNPACK_BUFFER` 或 `GL_PIXEL_PACK_BUFFER` 时，`pixels` 按规范解释为 PBO 内的字节偏移，引擎自动校验偏移与所需字节长度是否超出该 PBO 的 `glBufferData` 大小。）

同时，`X3dGlContext` 默认强制启用完整 WebGL 1.0 / 2.0 安全规则：
- **Buffer 目标互斥**：一旦某个 Buffer 绑定到 `GL_ELEMENT_ARRAY_BUFFER`，即永久标记为索引角色（`X3D_BUF_ROLE_ELEMENT`），禁止再绑定至 `GL_ARRAY_BUFFER` / `GL_UNIFORM_BUFFER` 等非索引目标（反之亦然），防止绕过 CPU 索引上界缓存。
- **O(1) 顶点索引越界拦截**：`x3d_gl_draw_elements*` 自动校验当前索引区间最大顶点号是否越过任何已启用属性 VBO 容量，越界立即记录 `GL_INVALID_OPERATION` 并中止当次绘制。
- **着色器沙箱化**：内部编译用户 GLSL 时强制开启 `clamp_array_indices = true` 与 `zero_init_locals = true`。
- **不完整纹理静默回退**：对于 Mipmap 链不完整、NPOT 违反 WebGL 1 环绕约束或浮点线性过滤不支持的纹理，自动绑定 `1x1` 不透明纯黑纹理 `(0, 0, 0, 1)`，避免驱动崩溃或读到脏显存。

### 5.3 动态尺寸调整、上下文丢失恢复与页面合成上屏

- **画布缩放**：调用 `x3d_gl_resize(ctx, new_w, new_h)` 将自动提交在途命令并重建默认颜色、4x MSAA 及深度/模板纹理（注意遵循 WebGL 规范：`glViewport` 状态不会自动随 `resize` 修改，需调用方按需更新 `x3d_gl_viewport`）。
- **上下文丢失模拟与恢复（`WEBGL_lose_context`）**：
  - `x3d_gl_lose_context(ctx)` 释放 GPU 资源并进入丢失态，首次 `x3d_gl_get_error(ctx)` 返回 `GL_CONTEXT_LOST_WEBGL`（`0x9242`），后续返回 `GL_NO_ERROR`；
  - `x3d_gl_restore_context(ctx)` 重建默认帧缓冲与初始 GL 状态机。
- **合成输出**：
  - **零拷贝路径**：`x3d_gl_present_export_surface(ctx, &surf, true)` —— 自动完成 MSAA 解析、刷新命令并导出 `IOSurface` / `DMA-BUF`。
  - **光栅内存路径**：`x3d_gl_present_readback_argb(ctx, dst_argb, dst_stride_px, true)` —— 输出左上角原点、预乘透明度的 `0xAARRGGBB` 像素数组（可直接送入 2D 软件/混合光栅合成器）。
  - 当 `mark_composited == true` 且 `cfg.preserve_drawing_buffer == false` 时，引擎自动标记默认帧缓冲在下一帧首次访问前清零，严格符合 HTML5 WebGL `<canvas>` 合成语义。
