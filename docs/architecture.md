<!--
    xuper3d
    docs/architecture.md    2026-12-31

     ______     __  __     ______     ______     __     __
    /\  ___\   /\ \_\ \   /\  ___\   /\___  \   /\ \  _ \ \
    \ \___  \  \ \  __ \  \ \  __\   \/_/  /__  \ \ \/ ".\ \
     \/\_____\  \ \_\ \_\  \ \_____\   /\_____\  \ \__/".~\_\
      \/_____/   \/_/\/_/   \/_____/   \/_____/   \/_/   \/_/.com

    @link    : https://github.com/shezw/xuper3d
    @author  : shezw
    @email   : hello@shezw.com
-->

# xuper3d 架构深潜

**简体中文** | [English](architecture.en.md)

本文档详细阐述 `xuper3d` 的三层内部架构：多语言着色器编译器（`src/compiler/`）、显式低开销原生硬件 RHI 与零拷贝表面互操作（`src/backend/`），以及构建于 RHI 之上的无稳态堆分配 OpenGL ES 2.0/3.0（WebGL 1.0/2.0）执行引擎（`src/gles/`）。

---

## 0. 基础内存模型与零外部依赖原则 (`src/common/`)

`xuper3d` 在全栈范围内贯彻两项底层约束：

1. **100% 宿主分配器路由 (`X3dAllocator`)**：
   库内禁止直接调用裸 `malloc` / `free`（仅 `x3d_default_allocator()` 作为未传入自定义分配器时的默认回调封装标准库）。`X3dAllocator` 的 `realloc_fn(user_data, ptr, old_bytes, new_bytes)` 与 `free_fn(user_data, ptr, bytes)` 均显式携带原分配字节数，使宿主（如嵌入式浏览器内核或游戏运行时）无需在每个内存块前附加额外元数据头即可实现 O(1) 原子内存配额统计与硬上限拦截。
2. **双速内存生命周期**：
   - **编译期瞬态内存 (`X3dArena`)**：着色器前端词法/语法树与 `X3dIrModule` 中间节点全部在默认 32 KiB 分块的线性递增指针 Arena 中分配，单次着色器编译耗时 `< 1 ms`，编译结束时通过 `x3d_arena_destroy` 一次性归还全部块。
   - **渲染期稳态内存（Ring Buffer + 定长哈希表）**：RHI 后端与 `x3d_gles` 状态机在设备初始化与预热帧完成后，所有每帧高频数据（Uniform、常量顶点属性、非对齐顶点提升、拓扑转换索引、Vulkan 描述符）均从多缓冲环形区线性切分，确保稳态渲染每帧堆分配次数严格为 `0`。

---

## 1. 第一层：多语言着色器编译器 (`src/compiler/`)

`x3d_compile_shader` 将 GLSL ES 1.00、GLSL ES 3.00 与 WGSL 1.0 统一降级到强类型结构化中间表示 `X3dIrModule`（定义于 [include/xuper3d/x3d_ir.h](../include/xuper3d/x3d_ir.h)），在单一 IR 上完成语义校验、WebGL/WebGPU 安全加固与资源布局反射，再生成目标平台原生着色器代码或二进制 SPIR-V 字流。

```mermaid
flowchart LR
    subgraph Input["源语言输入"]
        G1["GLSL ES 1.00"]
        G3["GLSL ES 3.00"]
        W1["WGSL 1.0"]
    end

    PP["glsl_pp.c\n宏展开 / 条件编译 / 递归预算"]
    GF["glsl_frontend.c\n词法 + 语法 + 常量折叠"]
    WF["wgsl_frontend.c\nEntry / Group / Storage / Atomics"]
    IR["X3dIrModule (x3d_ir.c)\n强类型结构化 AST/CFG IR"]
    VAL["x3d_validate.c\n调用图无环校验 + OOB 索引钳制\n局部变量零初始化"]
    REFL["x3d_reflect.c\n槽位分配 + std140/std430 布局计算\nX3dShaderReflection"]

    subgraph Output["目标代码生成"]
        MSL["emit_msl.c\nMSL 2.1+"]
        SPV["emit_spirv.c\n二进制 SPIR-V 1.3"]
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

### 1.1 预处理器与双前端 (`glsl_pp.c`, `glsl_frontend.c`, `wgsl_frontend.c`)

- **GLSL 预处理器 (`glsl_pp.c`)**：完整支持对象宏与函数式宏、`##` 记号拼接、`#if` / `#elif` / `#ifdef` / `#ifndef` / `defined()` 整数常量表达式求值、`#version`、`#extension` 与 `#pragma`，并内置宏展开深度与输出体积上限以抵御恶意着色器炸弹（Billion Laughs）。
- **GLSL ES 1.00 / 3.00 前端 (`glsl_frontend.c`)**：
  - 统一处理 GLSL ES 1.00 的 `attribute` / `varying` / `gl_FragColor` / `gl_FragData[n]` / `texture2D` 与 GLSL ES 3.00 的 `layout(location = N) in/out`、`layout(std140) uniform` 接口块、整数/无符号向量与采样器、`texelFetch` / `textureLod` / `textureGrad` / 阴影比较采样等内建函数。
  - 在前端阶段完成标量、向量构造、Swizzle、数组下标与数学内建函数的编译期常量表达式折叠（Constant Folding），满足 GLSL 数组长度与 `switch-case` 标签求值要求。
- **WGSL 1.0 前端 (`wgsl_frontend.c`)**：
  - 解析 `@vertex`、`@fragment` 与 `@compute @workgroup_size(x, y, z)` 入口函数，支持结构体成员级与参数级 `@builtin(...)` / `@location(N)` / `@interpolate(flat, centroid)` 修饰符。
  - 支持 `@group(G) @binding(B)` 资源声明、`var<uniform>`、`var<storage, read>` / `var<storage, read_write>`（含尾置运行时不定长数组 `array<T>` 与 `arrayLength(&buf.arr)`）、计算着色器共享内存 `var<workgroup>`、指针传递（`ptr<function, T>` / `ptr<workgroup, T>` / `ptr<storage, T>`）、原子操作（`atomicAdd` / `atomicExchange` 等）及执行/内存屏障（`workgroupBarrier()`、`storageBarrier()`）。

### 1.2 结构化强类型 IR (`X3dIrModule`)

不同于将控制流完全拍平为无结构基本块后难以还原高质量 MSL/GLSL 源码的做法，`X3dIrModule` 采用**强类型表 + 结构化控制流语句（CFG AST）+ 规范化内建语义**的设计：

- **类型系统 (`X3dIrType`)**：通过 `X3dTypeId` 唯一标识标量（`void`/`bool`/`i32`/`u32`/`f32`/`f16`）、向量（`2..4` 维）、列主序矩阵（`2x2..4x4` 全部组合）、定长数组、SSBO 运行时数组（`X3D_TYPE_RUNTIME_ARRAY`）、结构体、独立纹理（`X3D_TYPE_TEXTURE`）、独立采样器（`X3D_TYPE_SAMPLER`）、组合采样器（`X3D_TYPE_COMBINED_SAMPLER`）、原子类型与带存储类标签的指针（`X3D_TYPE_PTR`）。
- **存储类 (`X3dStorageClass`)**：严格区分 `FUNCTION`（函数局部）、`PRIVATE`（模块私有全局）、`WORKGROUP`（Compute 共享内存）、`UNIFORM_CONSTANT`（GL 默认散装 Uniform 与纹理/采样器）、`UNIFORM`（UBO）、`STORAGE`（SSBO）、`STAGE_IN` 与 `STAGE_OUT`。
- **控制流与表达式**：保留结构化的 `IF`、`FOR`、`WHILE`、`DO_WHILE`、`SWITCH`、`BREAK`、`CONTINUE`、`DISCARD`、`RETURN`，既能直接一一映射为可读的 MSL / GLSL 代码，又能由 `emit_spirv.c` 直接发射符合 Vulkan 结构化控制流规范的 `OpSelectionMerge` 与 `OpLoopMerge` 基本块图。

### 1.3 安全降级与语义校验 (`x3d_validate.c`)

`x3d_validate_and_lower_ir` 对不可信的 WebGL / WebGPU 着色器执行三项核心安全保证：

1. **静态递归拦截**：构建 `func_count x func_count` 调用邻接矩阵并检测可达环路，编译期拒绝任何直接或间接递归调用。
2. **数组/向量/矩阵越界防护 (`clamp_array_indices`)**：
   - 若下标为编译期常量表达式且越界（`< 0` 或 `>= bound_len`），直接报告 `X3D_ERR_COMPILE` 编译错误（遵循 GLSL ES / WGSL 规范）。
   - 若下标为运行期动态表达式且开启 `opts->clamp_array_indices`（默认 `true`），在 IR 节点上标记 `clamp_len = bound_len`，由各后端代码生成器发射无分支 `clamp(uint(idx), 0u, bound_len - 1u)`，彻底杜绝通过着色器动态下标读取越界 GPU 显存。
3. **局部变量确定性零初始化 (`zero_init_locals`)**：开启 `opts->zero_init_locals`（默认 `true`）时，所有未显式初始化的 `X3D_STORAGE_FUNCTION` 与 `X3D_STORAGE_PRIVATE` 变量自动注入递归零值构造表达式 `x3d_ir_zero_expr`，消除跨驱动未初始化栈/寄存器信息泄露。
4. **单次裁剪空间变换约定**：`X3D_BUILTIN_POSITION` 在 IR 内部保持源语言规范坐标不变，仅在后端入口函数尾声（Epilogue）一次性应用 `opts->flip_ndc_y`（`pos.y = -pos.y`）与 `opts->remap_depth_zero_to_one`（`pos.z = pos.z * 0.5 + pos.w * 0.5`），避免多分支返回时的重复变换。

### 1.4 内存布局与资源反射 (`x3d_reflect.c`)

`x3d_build_reflection` 在代码生成前完成跨 API 统一资源排布并输出 `X3dShaderReflection`：

- **Stage I/O 槽位分配**：优先应用 `opts->explicit_attrs`（对应 `glBindAttribLocation` 预链接绑定）与源码 `layout(location = N)`，再为未显式指定槽位的输入输出自动分配不冲突的连续槽位（矩阵按列占用 `cols` 个槽位，数组按元素展开计算）。
- **散装默认 Uniform 块打包**：将 GLSL 默认全局 Uniform 按 16 字节对齐规则打包进单一虚拟常量缓冲区，计算每个成员的 `byte_offset`、`byte_size`、`array_stride`、`matrix_stride` 及整块 16B 对齐总字节数 `default_uniform_bytes`，使 Metal（`[[buffer(0)]]`）与 Vulkan（默认 UBO Descriptor）无需散装 Uniform API 即可单次提交。
- **精确 `std140` / `std430` 布局计算**：为所有 UBO（`std140`：数组元素与结构体对齐向上取整至 16B，`vec3` 对齐 16B 大小 12B）与 SSBO（`std430`：紧凑标量/向量数组步长，`vec3` 仍保持 16B 对齐）计算精确偏移与总字节大小。

### 1.5 目标代码生成器与内置 SPIR-V 校验器

- **Apple MSL 2.1+ (`emit_msl.c`)**：
  - 自动转义全部 C++/Metal 保留字（如 `metal`、`device`、`thread`、`kernel`、`half`、`sampler`、`main` 等）。
  - **解决 Metal `float3` 16B 大小导致的 `std140`/`std430` 错位难题**：在 Metal 中 `float3` 的 `sizeof` 为 16B（而 GLSL/WGSL 中 `vec3` 大小为 12B，后跟标量 `float` 时偏移应为 12B）。`emit_msl.c` 对 `std140`/`std430` 缓冲区内的结构体自动识别紧凑布局，必要时使用 `packed_float3` / 显式填充字段及 `std140` 16B 步长数组包装结构体，确保 CPU 侧 C 结构体字节流在 Metal、Vulkan 与 OpenGL 上完全一致。
  - **缓冲区槽位分区**：默认 Uniform 块固定在 `[[buffer(0)]]`（`default_ubo_msl_slot`），UBO/SSBO 按绑定号映射至后续槽位，顶点缓冲区从 `[[buffer(16)]]`（`vbo_base_msl_slot`）起始，Transform Feedback 捕获输出缓冲区绑定在 `[[buffer(28)]]`（`xfb_buffer_msl_slot`），互不冲突。
- **二进制 SPIR-V 1.3 + 结构化校验器 (`emit_spirv.c`, `spirv_verify.c`)**：
  - 纯 C11 直接向 `X3dU32Buf` 发射二进制 SPIR-V 1.3 字流（Magic `0x07230203`、`GLSL.std.450` 扩展指令集、逻辑寻址模型），自动处理组合采样器（`OpSampledImage`）与 WGSL 分离纹理/采样器的合成、显式 `Offset` / `ArrayStride` / `MatrixStride` / `ColMajor` / `RowMajor` 装饰符，以及原子与屏障语义。
  - 每次生成完成后，编译器自动在内存字流上运行 `x3d_spirv_verify`：逐条指令校验字长边界、SPIR-V 11 段规范顺序（`Capability -> Extension -> ExtInstImport -> MemoryModel -> EntryPoint -> ExecutionMode -> Debug -> Annotation -> Types/Globals -> Functions`）、ID 类型分类、基本块终止指令（Terminator）、结构化分支/循环合并目标（`OpSelectionMerge` / `OpLoopMerge`）以及跨基本块 **SSA 支配树（Dominance）关系**，确保送入 Vulkan 驱动前零非法字节码。
- **GLSL ES 3.00+ & Desktop GLSL Core (`emit_glsl.c`)**：
  - 输出标准 `#version 300 es`（Compute 自动升级 `#version 310 es`）或 `#version 330 core` / `#version 410 core`（SSBO/Compute 按需声明扩展或 `#version 430 core`），并将 WGSL 分离式纹理+采样器调用自动合成为目标 GLSL 采样表达式。

---

## 2. 第二层：显式低开销硬件 RHI 与零拷贝表面 (`src/backend/`)

`x3d_rhi.h` 通过 `X3dDevice` 与函数表 `X3dDeviceOps` 提供统一的显式命令/管线/资源抽象。

### 2.1 多上下文共享设备与命令所有权自动移交 (`active_cmd_owner`)

在浏览器或复合 UI 宿主中，单个页面往往同时存在多个 WebGL `<canvas>` 上下文或 RHI 渲染器。若每个上下文各自创建独立的 `MTLDevice`/`VkDevice`/GL 上下文，不仅浪费显存，还会阻碍纹理共享。

`X3dDevice` 内置轻量级单线程命令所有权移交协议：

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
    participant Dev as "共享 X3dDevice"

    CtxA->>Dev: "begin_commands() -> active_cmd_owner = CtxA"
    CtxA->>Dev: "begin_render_pass() + draw()"
    Note over CtxA,Dev: "CtxA 保持 Render Pass 开启以合并后续绘制"
    CtxB->>Dev: "x3d_gles_ensure_commands(CtxB) 检测到 active_cmd_owner == CtxA"
    Dev->>CtxA: "flush_cmd_owner(CtxA) -> end_render_pass() + submit_commands(false)"
    CtxB->>Dev: "begin_commands() -> active_cmd_owner = CtxB"
    CtxB->>Dev: "begin_render_pass() + draw()"
```

多个 `X3dGlContext` 可通过 `X3dGlConfig.shared_device = dev` 借用同一个 `X3dDevice`。当前持有者在未遇到 FBO 切换或呈现请求时保持底层 Render Pass 处于打开状态以合并连续 Draw Call；一旦另一上下文准备录制命令，`x3d_gles_ensure_commands` 自动触发前任持有者的 `flush_cmd_owner` 回调，安全闭合其 Render Pass 并提交命令缓冲，无需宿主手工干预切换。

### 2.2 零拷贝跨框架表面互操作 (`IOSurface` / `DMA-BUF`)

当纹理创建时带有 `X3D_TEX_SHAREABLE_SURFACE` 标志（或调用 `import_surface` / `export_surface`）时，各后端直接使用操作系统级共享显存句柄支撑纹理：

| 平台 / 后端 | 外部表面类型 (`X3dExternalSurfaceKind`) | 底层零拷贝机制 | 所有权与同步约定 |
|---|---|---|---|
| macOS (`METAL`) | `X3D_EXT_SURFACE_IOSURFACE` / `X3D_EXT_SURFACE_MTL_TEXTURE` | `IOSurfaceCreate` + `[MTLDevice newTextureWithDescriptor:iosurface:plane:0]` | `import_surface` 内部 `CFRetain(surf)`，销毁纹理时 `CFRelease`；`export_surface` 返回借用的 `IOSurfaceRef`（调用方若跨帧持有需自行 `CFRetain`） |
| macOS (`GL`) | `X3D_EXT_SURFACE_IOSURFACE` / `X3D_EXT_SURFACE_GL_TEXTURE` | 动态加载 `IOSurface.framework` 与 `CGL` Core Profile 互操作 | 与宿主 Cocoa `CALayer` / `CGImage` 或 Metal 设备共享底层页面 |
| Linux (`VULKAN`) | `X3D_EXT_SURFACE_DMABUF_FD` / `X3D_EXT_SURFACE_VK_IMAGE` | `VK_KHR_external_memory_fd` + `VK_EXT_external_memory_dma_buf` (`vkGetMemoryFdKHR` / `VkImportMemoryFdInfoKHR`) | `export_surface` 返回新导出的文件描述符（由接收方负责 `close(fd)`）；`import_surface` 内部先 `dup(fd)` 再交由 `vkAllocateMemory` 接管，不破坏调用方原 `fd` |
| Linux (`GLES`) | `X3D_EXT_SURFACE_DMABUF_FD` / `X3D_EXT_SURFACE_GL_TEXTURE` | `EGL_EXT_image_dma_buf_import` (`eglCreateImageKHR` + `glEGLImageTargetTexture2DOES`)，支持 DRM FourCC（`AR24`/`AB24`/`R8  `/`GR88`） | 直接将外部 `DMA-BUF` 绑定为 GLES `GL_TEXTURE_2D` 采样或渲染附件，零 CPU 拷贝 |

### 2.3 四大原生后端内部实现要点

- **Apple Metal (`src/backend/metal/x3d_metal.m`)**：
  - 维护 3 帧（`X3D_MTL_RING_FRAMES = 3`）每槽默认 4 MiB 的 `MTLResourceStorageModeShared` 环形缓冲（256B 对齐）；<= 4 KiB 的内联 Uniform 优先走 `[enc setVertexBytes:length:atIndex:]` / `setFragmentBytes` 零分配快路径，超长数据自动落入环形缓冲。
  - 双重 128 位哈希缓存：`MTLLibrary` 源码编译缓存与 `MTLRenderPipelineState` / `MTLDepthStencilState` 硬件管线去重缓存。
  - 内置编译好的微型 MSL 缩放/翻转 Blit 管线（支持 1x 双线性/最近邻采样与 `texture2d_ms` 多重采样手动解析），并提供基于 `MTLCounterSampleBuffer` 的阶段边界/绘制边界硬件时间戳查询。
- **Vulkan 1.1+ (`src/backend/vulkan/x3d_vulkan.c`)**：
  - **零 SDK 动态加载**：自带精简 C11 ABI 定义（`x3d_vulkan_defs.h`），运行时 `dlopen("libvulkan.so.1")` / `"libvulkan.1.dylib"` / `"vulkan-1.dll"`，自动适配 `VK_KHR_portability_enumeration` / `VK_KHR_portability_subset`（macOS MoltenVK）并在需要时优雅降级至 Vulkan 1.0 实例。
  - **显存子分配器**：按内存类型维护 8 MiB `VkDeviceMemory` Slab 块（`X3dVkMemBlock` 空闲区间合并链表），消除小 Buffer/Texture 频繁触发 `vkAllocateMemory` 驱动上限的问题；外部导出纹理则自动走独立（Dedicated）分配。
  - **自动子资源图像布局追踪**：每个 `X3dTexture` 按 Mipmap x ArrayLayer 追踪精确 `VkImageLayout`（`<= 16` 个子资源时直接使用结构体内置 `inline_layouts[16]` 零堆分配数组），在 Render Pass、Compute 读写、Transfer 拷贝与 Blit 之间自动插入最小粒度 `VkImageMemoryBarrier`。
- **EGL/GLES 3.0+ (`src/backend/gles/x3d_gles_rhi.c`) 与 Desktop GL Core (`src/backend/gl/x3d_gl_core.c`)**：
  - 共享 `x3d_gl_rhi_common.inc` 核心执行层，无编译期 GL/EGL 头文件依赖。
  - 内置 1 MiB `GL_STREAM_DRAW` 环形 UBO（按驱动 `GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT` 对齐切分）与光栅状态影子寄存器（`sh_depth_test`、`sh_cull_mode`、`sh_blend_enable` 等），仅在状态真正变化时才下发驱动调用。
  - Linux 无显示服务器环境下自动通过 Surfaceless `EGL_NO_SURFACE` 或 `1x1` Pbuffer 创建无头硬件上下文。

---

## 3. 第三层：GLES 2.0/3.0 与 WebGL 1.0/2.0 引擎 (`src/gles/`)

`x3d_gles` 在显式 `x3d_rhi` 之上实现了完整的有状态 OpenGL ES 2.0/3.0 与 WebGL 1.0/2.0 规范（含 VAO、UBO、实例化绘制、MRT 多重渲染目标、3D / 2DArray / 不可变纹理、Sampler 对象、Transform Feedback、遮挡/耗时查询、Sync 栅栏、压缩纹理及 WebGL 像素解包翻转/预乘转换）。

### 3.1 64 位 FNV-1a 管线状态缓存 (`X3dGlesPsoKey`)

传统 OpenGL 允许在每次 `glDraw*` 前任意修改混合因子、深度函数、背面剔除、模板掩码或顶点属性指针，而现代原生 API（Metal / Vulkan）要求提前烘焙不可变的 `X3dRenderPipeline`。

`x3d_gles` 在每次绘制时将当前生效的光栅与顶点布局快照组装为紧凑的 `X3dGlesPsoKey`：
- 顶点与片元着色器编译序列号（`vs_serial`、`fs_serial`）；
- 图元拓扑、剔除模式、正反面绕序、MSAA 采样数、深度偏差（`polygonOffset`）；
- 深度/模板附件格式、深度比较与写掩码、前后双面独立模板操作；
- 所有活动颜色附件（最多 8 路 MRT）的像素格式、混合开关、RGB/Alpha 混合因子与方程、RGBA 写掩码（当 `FBO 0` 且 `cfg.alpha == false` 时自动剥离 Alpha 写掩码并折叠 `DST_ALPHA` 混合因子为常量 `1`）；
- 活动顶点缓冲区步长、实例化步进率（`divisor`）与每个顶点属性的格式及偏移。

引擎对 `X3dGlesPsoKey` 计算 64 位 FNV-1a 哈希（`x3d_hash64`），在 256 槽位 `pso_cache` 中执行 O(1) 查找（满载时按 `last_used` LRU 淘汰并自动等待在途命令完成）；当着色器重新编译或 Program 重新链接时，通过 `x3d_gles_invalidate_pso_for_shader` 精准失效关联条目。实测稳态帧 PSO 缓存命中率达 **100.00%**。

### 3.2 默认帧缓冲与离屏 FBO 的双变体 Y 轴对齐

OpenGL 纹理坐标系以左下角为原点，而 Metal / Vulkan 渲染附件及系统窗口合成表面（`IOSurface` / `DMA-BUF`）以左上角为原点：

- 当渲染到**默认帧缓冲 (`FBO 0`)** 时，使用标准顶点着色器变体 `vs_stage`，使渲染结果在 `default_color_tex` 中天然呈**左上角原点（Top-Left）**存储，从而调用 `x3d_gl_present_export_surface` 交给系统合成器时无需任何整屏翻转 Blit 拷贝即可零拷贝上屏。
- 当渲染到**用户自定义离屏帧缓冲 (`FBO != 0`)** 时，引擎按需惰性编译并缓存开启 `flip_ndc_y = true` 的镜像顶点着色器变体 `vs_stage_yflip`，同时在 `X3dGlesPsoKey` 中自动反转 `front_face`（`CCW <-> CW`）并镜像转换 `viewport` / `scissor` 的 Y 坐标，确保渲染到纹理（Render-to-Texture，如阴影贴图、HDR Bloom 缓冲）后通过 `texture(u_tex, uv)` 采样或 `glReadPixels` 读取时与原生 OpenGL 像素方向 100% 一致。

### 3.3 三路动态环形缓冲（零稳态堆分配）

为彻底消除 GLES 遗留特性在现代 RHI 上的逐帧分配开销，`X3dGlContext` 维护三路自动倍增并按帧复位的 GPU 环形缓冲区：

1. **`const_attrib_ring`**：当顶点着色器声明了某个输入属性但客户端未调用 `glEnableVertexAttribArray` 时，将 `glVertexAttrib4f` / `glVertexAttribI4i` / `glVertexAttribI4ui` 设定的常量泛型属性写入环形缓冲，并以 `array_stride = 0`（或实例化步进）绑定到 RHI 顶点槽位。
2. **`dyn_vbo_ring`**：当客户端绑定的顶点属性存在非 4B 对齐偏移/步长，或使用了现代 RHI 硬件不直接支持的遗留格式（如 `GL_FIXED`、3 分量 `GL_BYTE`/`GL_SHORT` 等）时，在环形缓冲内按当次绘制所需顶点数即时拓宽提升为对齐的 16B 硬件原生格式。
3. **`dyn_ibo_ring`**：Metal 与 Vulkan 核心管线不支持 `GL_LINE_LOOP`、`GL_TRIANGLE_FAN` 图元及 8 位 `GL_UNSIGNED_BYTE` 索引缓冲。`convert_topology_or_indices` 在 `dyn_ibo_ring` 内即时将其展开为 `X3D_TOPO_LINE_LIST` / `X3D_TOPO_TRIANGLE_LIST` 与 `UINT16` / `UINT32` 索引流，全程零堆分配。

### 3.4 WebGL 索引越界安全校验缓存 (`X3dGlesIdxRangeCache`)

WebGL 规范强制要求：若 `glDrawElements` 索引缓冲区内的最大顶点索引超出任意已启用属性 VBO 的可用元素数，必须拒绝绘制并产生 `GL_INVALID_OPERATION`（严禁触发底层 GPU 页错误或跨进程显存越界读取）。若每次 `glDrawElements` 都线性扫描一遍索引缓冲区，CPU 开销将随三角形数量线性恶化。

`X3dGlesBuffer` 为此内置了**两级 O(1) 最大索引缓存**：
- **整块级缓存**：记录 `valid_u8` / `valid_u16` / `valid_u32` 与对应的 `max_u8` / `max_u16` / `max_u32`；当绘制覆盖整个 IBO 时一次扫描终身 O(1) 复用。
- **子区间环形缓存 (`ranges[4]`)**：针对多网格合并在同一个大 IBO 不同 `byte_offset` 子区间的常见引擎模式，缓存最近访问的 `(byte_offset, elem_count, type) -> (max_index, has_non_restart)`（同时正确跳过 WebGL 2.0 `GL_PRIMITIVE_RESTART_FIXED_INDEX` 的 `0xFF` / `0xFFFF` / `0xFFFFFFFF` 重启哨兵值）。
- **精准脏标记失效**：仅当该 Buffer 发生 `glBufferData`、`glBufferSubData`、`glCopyBufferSubData`、Transform Feedback 写入或 PBO 读回更新时，调用 `x3d_gles_buffer_invalidate_index_cache` 清空缓存，实现稳态绘制的 O(1) 越界安全审计。
