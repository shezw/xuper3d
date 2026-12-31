<!--
    xuper3d
    README.md    2026-12-31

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

**简体中文** | [English](README.en.md)

`xuper3d` 是一个纯 C11（`-std=c11`）、零外部第三方依赖的原生 3D 硬件渲染抽象层（RHI）、多语言着色器编译器与 OpenGL ES 2.0/3.0（WebGL 1.0/2.0）状态机执行引擎。

`xuper3d` 编译为单一静态库 `libxuper3d_core.a`，直接绑定各平台原生 GPU 驱动接口（Apple Metal、Vulkan 1.1+、EGL/GLES 3.0+、Desktop OpenGL Core），无需引入 ANGLE、Dawn/Tint、glslang 或 SPIRV-Cross 等大型 C++/Rust 转换栈。窗口管理、输入事件循环、资源文件解码与场景图由宿主负责（仓库内提供纯 C11 跨平台窗口与无头测试框架 [examples/platform.h](examples/platform.h) 作为参考）。

## 设计目标与技术边界

- **纯 C11 与零外部构建依赖**：核心编译器、RHI 调度器与 GLES 状态机均为标准 C11（Apple Metal 后端为单个 Objective-C ARC 编译单元 `x3d_metal.m`）。Vulkan、EGL/GLES 与 Desktop GL 后端通过运行时 `dlopen` 动态加载系统驱动符号，构建期无需安装 Vulkan SDK 或 GLES 头文件。
- **直连原生硬件 GPU，拒绝静默软光栅回退**：默认严格运行于硬件 GPU，拒绝静默回退至 `llvmpipe`、`softpipe`、`lavapipe`、`swrast`、`SwiftShader` 等软件光栅化驱动（无头 CI 容器对照测试可通过宿主侧 `--allow-software` 显式放行）。
- **宿主内存预算可控与稳态零分配**：所有堆内存分配 100% 路由至调用方提供的 `X3dAllocator`（`realloc_fn` 与 `free_fn` 均携带精确字节大小，支持 O(1) 实时配额统计与泄漏审计）。着色器编译基于块式 `X3dArena` 在 `< 1 ms` 内完成并一次性释放；渲染稳态帧通过环形缓冲区（Ring Buffer）与 64 位 FNV-1a 管线状态缓存实现每帧 `0` 次堆分配。
- **零拷贝跨进程/跨框架表面互操作**：原生支持 `X3D_TEX_SHAREABLE_SURFACE`，在 macOS 上基于 `IOSurfaceRef`、在 Linux 上基于 `DMA-BUF` 文件描述符直接导入或导出 GPU 纹理，供浏览器合成器或宿主窗口零拷贝上屏。

## 架构总览

```mermaid
flowchart TD
    subgraph Frontends["着色器前端 (纯 C11)"]
        GLSL100["GLSL ES 1.00 (WebGL 1.0)"]
        GLSL300["GLSL ES 3.00 (WebGL 2.0)"]
        WGSL["WGSL 1.0 (Render + Compute)"]
    end

    IR["结构化强类型 IR (X3dIrModule)\n宏预处理器 + 常量折叠 + 递归与控制流校验\n数组越界钳制 + 局部变量零初始化 + std140/std430 反射"]

    subgraph Targets["目标代码生成器"]
        MSL["MSL 2.1+"]
        SPIRV["二进制 SPIR-V 1.3 + x3d_spirv_verify"]
        GLES3Out["GLSL ES 3.00+"]
        GLCoreOut["GLSL 3.30 / 4.10 Core"]
    end

    subgraph Runtime["运行时执行层"]
        GLESEngine["x3d_gles: GLES 2.0/3.0 与 WebGL 1/2 状态机\n64 位 FNV-1a PSO 缓存 + 动态环形缓冲 + 索引越界保护树"]
        RHI["x3d_rhi: 显式低开销硬件 RHI (X3dDevice / X3dDeviceOps)"]
    end

    subgraph Backends["原生 GPU 驱动后端"]
        Metal["Apple Metal\nMetal.framework + IOSurface"]
        Vulkan["Vulkan 1.1+\ndlopen 动态加载 + DMA-BUF"]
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

## 模块与公开头文件

通过 [Xuper3D.cmake](Xuper3D.cmake) 的 `xuper3d_attach(<target>)` 接入宿主工程，按层次暴露纯 C11 ABI：

| 公开头文件 | 核心类型 / 入口 | 职责与适用场景 |
|---|---|---|
| [include/xuper3d/xuper3d.h](include/xuper3d/xuper3d.h) | 全量聚合头 | 一次性引入 `x3d_common.h`、`x3d_compiler.h`、`x3d_rhi.h` 与 `x3d_gles.h` |
| [include/xuper3d/x3d_common.h](include/xuper3d/x3d_common.h) | `X3dStatus`、`X3dAllocator`、`X3dArena`、`X3dStrBuf`、`X3dU32Buf` | 错误码、带字节审计的宿主分配器、快速块式 Arena、流式缓冲与 `float16` 转换 |
| [include/xuper3d/x3d_compiler.h](include/xuper3d/x3d_compiler.h) | `x3d_compile_shader`、`x3d_spirv_verify`、`X3dShaderReflection` | 独立可用的多前端跨平台着色器编译器、资源布局反射与二进制 SPIR-V 1.0–1.6 结构化校验器 |
| [include/xuper3d/x3d_ir.h](include/xuper3d/x3d_ir.h) | `X3dIrModule`、`X3dIrType`、`X3dIrFunc` | 前端、安全降级与目标后端共享的强类型结构化中间表示（IR） |
| [include/xuper3d/x3d_rhi.h](include/xuper3d/x3d_rhi.h) | `X3dDevice`、`X3dDeviceOps`、`X3dRenderPipeline`、`X3dComputePipeline` | 显式渲染/计算管线、缓冲区/纹理/查询集生命周期、命令录制提交与外部零拷贝表面导入导出 |
| [include/xuper3d/x3d_gles.h](include/xuper3d/x3d_gles.h) | `X3dGlContext`、`X3dGlConfig`、`x3d_gl_*` | 构建于 `x3d_rhi` 之上的完整 GLES 2.0/3.0 与 WebGL 1.0/2.0 状态机及合成输出接口 |

## RHI 原生后端矩阵

`X3D_BACKEND_AUTO` 按 `Metal -> Vulkan -> GLES -> GL` 顺序自动探测当前设备最优硬件后端：

| 后端枚举 | CMake 开关 | 目标平台 | 构建/运行期绑定方式 | 着色器目标 | 计算管线 | 零拷贝表面互操作 |
|---|---|---|---|---|---|---|
| `X3D_BACKEND_METAL` | `X3D_ENABLE_METAL` | macOS / Apple Silicon & Intel | 链接系统 `Metal`、`QuartzCore`、`IOSurface` 框架 | `X3D_TARGET_MSL` (MSL 2.1+) | 原生 `MTLComputeCommandEncoder` | `X3D_EXT_SURFACE_IOSURFACE` / `MTL_TEXTURE` |
| `X3D_BACKEND_VULKAN` | `X3D_ENABLE_VULKAN` | Linux / Windows / macOS (MoltenVK) | 零 SDK 头文件，运行时 `dlopen` 加载 `libvulkan` / `vulkan-1.dll` | `X3D_TARGET_SPIRV` (SPIR-V 1.3) | 原生 `VkPipeline` (Compute) | `X3D_EXT_SURFACE_DMABUF_FD` / `VK_IMAGE` |
| `X3D_BACKEND_GLES` | `X3D_ENABLE_GLES` | 嵌入式/桌面 Linux / Android | 零 SDK 头文件，运行时 `dlopen` 加载 `libEGL.so.1`（`surfaceless` / `GBM` / `Wayland` / `fbdev`）+ `libGLESv2.so.2` | `X3D_TARGET_GLSL_ES3` | GLES 3.1+ `glDispatchCompute` | `X3D_EXT_SURFACE_DMABUF_FD` (`EGLImage`) / `GL_TEXTURE` |
| `X3D_BACKEND_GL` | `X3D_ENABLE_GL` | macOS / Linux / Windows | 动态加载 macOS `CGL` 或 Linux 纯 `EGL`（`surfaceless` / `GBM` / `Wayland`，零 X11/GLX）+ `libOpenGL.so.0` | `X3D_TARGET_GLSL_330` | GL 4.3+ / `ARB_compute_shader` | macOS `IOSurface` / `X3D_EXT_SURFACE_GL_TEXTURE` |

## 着色器编译器支持矩阵

| 维度 | 支持范围与技术细节 |
|---|---|
| 输入源语言 (`X3dShaderLang`) | `X3D_SHADER_LANG_GLSL_ES_100`（WebGL 1.0 / GLSL ES 1.00）、`X3D_SHADER_LANG_GLSL_ES_300`（WebGL 2.0 / GLSL ES 3.00）、`X3D_SHADER_LANG_WGSL`（WebGPU WGSL 1.0） |
| 着色器阶段 (`X3dShaderStage`) | `X3D_STAGE_VERTEX`、`X3D_STAGE_FRAGMENT`、`X3D_STAGE_COMPUTE`（WGSL `@compute @workgroup_size(x, y, z)`、共享内存 `var<workgroup>`、原子操作与屏障） |
| 输出目标 (`X3dTargetLang`) | `X3D_TARGET_MSL`（精确处理 `std140`/`std430` `packed_float3` 与步长包装结构体）、`X3D_TARGET_SPIRV`（纯 C11 直出二进制字流并自动执行 `x3d_spirv_verify` SSA 支配性校验）、`X3D_TARGET_GLSL_ES3`、`X3D_TARGET_GLSL_330` |
| 安全加固 (`X3dCompileOptions`) | 静态常量索引越界编译期拦截、动态数组/向量/矩阵索引自动钳制（`clamp_array_indices`）、局部变量零初始化（`zero_init_locals`）、函数调用图环路（递归）检测、裁剪空间深度 `[-1, 1] -> [0, 1]` 映射（`remap_depth_zero_to_one`）与 Y 轴翻转（`flip_ndc_y`） |
| 反射信息 (`X3dShaderReflection`) | Stage 输入/输出槽位、默认 Uniform 块 16B 对齐总大小与成员字节偏移、`std140` UBO / `std430` SSBO 块大小与绑定号、纹理/采样器槽位、Transform Feedback 捕获语义、`discard` / `gl_FragDepth` / 导数使用标记 |

## 仓库结构

```text
.
├── include/xuper3d/    # 公开 C11 头文件 (xuper3d.h / x3d_common.h / x3d_compiler.h / x3d_ir.h / x3d_rhi.h / x3d_gles.h)
├── src/
│   ├── common/         # 分配器、Arena、动态缓冲区、哈希、FP16 与多后端自动探测调度
│   ├── compiler/       # GLSL 预处理器、GLSL ES 1/3 前端、WGSL 前端、IR 校验、反射、MSL/SPIR-V/GLSL 生成器与 SPIR-V 校验器
│   ├── backend/        # Metal (x3d_metal.m)、Vulkan (x3d_vulkan.c)、EGL/GLES3 (x3d_gles_rhi.c)、GL Core (x3d_gl_core.c)
│   └── gles/           # GLES 2.0/3.0 与 WebGL 1.0/2.0 状态机、像素解包/打包、PSO 缓存与环形缓冲批次绘制
├── examples/           # 跨平台纯 C11 窗口/无头运行框架 (platform.c) 与 5 个原生示例程序
├── tests/              # 编译器测试、跨后端 RHI 像素一致性测试与 GLES3 引擎一致性测试
├── bench/              # 稳态零分配、PSO 命中率与 CPU/GPU 帧吞吐基准测试 (x3d_bench.c)
├── docs/               # 中英双语架构深潜、API 接入指南与示例手册
├── Xuper3D.cmake       # 供宿主工程引入的 xuper3d_attach() CMake 模块
├── CMakeLists.txt      # 独立构建与 CTest 测试入口
└── verify.sh           # Release + ASan/UBSan 全量测试与性能门禁脚本
```

## 快速开始

### 1. 显式硬件 RHI (`x3d_rhi` + WGSL)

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

### 2. 状态机引擎 (`x3d_gles` GLES 3.0 / WebGL 2.0)

```c
#include "xuper3d/xuper3d.h"
#include <assert.h>

#define GL_COLOR_BUFFER_BIT 0x00004000u
#define GL_DEPTH_BUFFER_BIT 0x00000100u

void render_webgl2_canvas(uint32_t *dst_argb, uint32_t w, uint32_t h) {
    X3dGlConfig cfg;
    x3d_gl_config_init(&cfg, true, w, h); /* true = GLES 3.0 / WebGL 2.0, 默认开启 4x MSAA */

    X3dGlContext *gl = NULL;
    assert(x3d_gl_context_create(&cfg, &gl) == X3D_OK);

    x3d_gl_viewport(gl, 0, 0, (X3dGLsizei)w, (X3dGLsizei)h);
    x3d_gl_clear_color(gl, 0.08f, 0.12f, 0.18f, 1.0f);
    x3d_gl_clear(gl, GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    /* 优先尝试零拷贝导出 GPU 共享表面 (macOS IOSurface / Linux DMA-BUF)，否则回读预乘 ARGB8888 */
    X3dExternalSurfaceDesc surf;
    if (x3d_gl_present_export_surface(gl, &surf, true) != X3D_OK) {
        assert(x3d_gl_present_readback_argb(gl, dst_argb, w, true) == X3D_OK);
    }

    x3d_gl_context_destroy(gl);
}
```

## 构建与集成

需要 C11 编译器与 CMake 3.20+。

### CMake 选项

| CMake 选项 | 默认值 | 说明 |
|---|---|---|
| `X3D_ENABLE_METAL` | Apple 平台 `ON`，其余 `OFF` | 编译原生 Apple Metal + `IOSurface` 后端 |
| `X3D_ENABLE_VULKAN` | 桌面/移动 `ON`，ESP `OFF` | 编译零 SDK 动态 `dlopen` Vulkan 1.1+ 后端 |
| `X3D_ENABLE_GLES` | Linux/Android `ON`，其余 `OFF` | 编译零 SDK 动态 `libEGL` + `libGLESv2` 后端 |
| `X3D_ENABLE_GL` | macOS/桌面 Linux/Win32 `ON` | 编译 Desktop OpenGL 3.2/3.3/4.1 Core 后端 |
| `X3D_BUILD_TESTS` | 独立构建默认 `ON` | 编译 `x3d_compiler_test`、`x3d_rhi_backend_test`、`x3d_gles_engine_test` 与 `x3d_bench` |
| `X3D_BUILD_EXAMPLES` | 独立构建默认 `ON` | 编译 `examples/` 下的 5 个跨平台原生可执行示例 |

### 独立编译与嵌入宿主工程

```sh
# 独立 Release 构建（含测试、基准与全部 5 个原生示例）
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DX3D_BUILD_TESTS=ON -DX3D_BUILD_EXAMPLES=ON
cmake --build build -j
ctest --test-dir build --output-on-failure
```

在已有 CMake 目标中直接挂载 `xuper3d`：

```cmake
include(/path/to/xuper3d/Xuper3D.cmake)
xuper3d_attach(your_target)
```

## 原生示例程序 (`examples/`)

所有示例均基于纯 C11 跨平台窗口与无头测试框架（[examples/platform.h](examples/platform.h) + [examples/platform.c](examples/platform.c)）：macOS 使用 Cocoa `NSWindow` + `IOSurface` / `CGImage`，Linux 不依赖 X11，原生支持 **Wayland**（`xdg-shell` + 双缓冲 `wl_shm`）、**DRM/KMS**（双缓冲 Dumb Scanout + Page Flip）与 **fbdev**（`/dev/fb0` 16/24/32-bpp + `FBIOPAN_DISPLAY`）并集成 `evdev` 键鼠/触摸屏输入，Windows 使用 Win32 DIB；同时支持统一命令行参数 `--headless`、`--frames <N>`、`--width <W>`、`--height <H>`、`--backend <auto|metal|vulkan|gles|gl>`、`--display <auto|wayland|drm|fbdev>`、`--drm-device <path>`、`--fb-device <path>`、`--allow-software` 与 `--dump <out.bmp|out.ppm>`。

| 可执行目标 | 源文件 | 使用层 | 演示特性 |
|---|---|---|---|
| `x3d_ex_hello_cube` | [examples/01_hello_rhi_cube.c](examples/01_hello_rhi_cube.c) | `x3d_rhi` + WGSL | 显式 RHI 渲染管线、程序化纹理立方体、方向光照明、4x MSAA 解析与鼠标轨道相机 |
| `x3d_ex_pbr_shadows` | [examples/02_pbr_shadow_gallery.c](examples/02_pbr_shadow_gallery.c) | `x3d_gles` (GLES 3.0) | Cook-Torrance GGX 金属度/粗糙度 PBR 材质阵列与 1024x1024 PCF 阴影贴图 |
| `x3d_ex_instanced_city` | [examples/03_instanced_city.c](examples/03_instanced_city.c) | `x3d_rhi` | 单次 `draw_indexed` 硬件实例化绘制 4,096 座动态发光城市建筑 |
| `x3d_ex_gpgpu_particles` | [examples/04_wgsl_gpgpu_particles.c](examples/04_wgsl_gpgpu_particles.c) | `x3d_rhi` + WGSL `@compute` | 16,384 粒子 GPU 计算着色器引力场模拟与加法混合广告牌渲染 |
| `x3d_ex_mrt_bloom` | [examples/05_mrt_hdr_bloom.c](examples/05_mrt_hdr_bloom.c) | `x3d_gles` (GLES 3.0) | `RGBA16F` 多重渲染目标（MRT）HDR 场景渲染、可分离高斯辉光（Bloom）与 ACES 色调映射 |

```sh
# 交互窗口运行
./build/x3d_ex_pbr_shadows

# 无头 CI 模式渲染 60 帧并导出 BMP 帧快照
./build/x3d_ex_gpgpu_particles --headless --frames 60 --width 1280 --height 720 --dump particles.bmp
```

详细交互控制与嵌入说明见 [docs/examples.md](docs/examples.md)。

## 验证与基准性能

运行 [verify.sh](verify.sh) 将依次完成 `Release` 与 `ASan + UBSan`（`-Wall -Wextra -Werror`）双配置构建，执行全部 CTest 套件与 `x3d_bench` 吞吐基准。

`x3d_bench` 在 512x512 离屏目标上对 `x3d_rhi` 与 `x3d_gles`（WebGL 2.0）分别执行 60 帧预热 + 200 帧测量，每帧提交 **1,000 次索引绘制调用**与 **108,000 个 3D 三角形**（含深度测试、4 网格/4 纹理切换、2 套材质着色器、每帧 `std140` UBO 更新与每次绘制独立 Uniform 更新），强制校验以下门禁指标：

| 门禁维度 | 校验条件 | 说明 |
|---|---|---|
| 稳态 CPU 命令提交耗时 | `< 2.0 ms / frame`（`> 500 FPS`） | 原生硬件 GPU Release 门禁（ASan+UBSan 插桩构建门禁为 `< 8.0 ms / frame`） |
| 稳态 PSO 缓存命中率 | `> 99.0%`（稳态实测 `100.00%`） | 预热后连续 200,000 次绘制调用 `0` 次管线缓存未命中 |
| 稳态帧堆内存分配次数 | `0` 次（`mallocs_in_steady_frames == 0`） | Uniform、常量顶点属性与拓扑转换均在预分配环形缓冲区内完成 |
| 销毁后内存泄漏与越界审计 | `live_blocks == 0 && live_bytes == 0` | 自定义 `X3dAllocator` 32B 魔数头尾校验零损坏、零残留块 |
| 跨后端渲染像素一致性 | `PSNR >= 38.0 dB` | `x3d_rhi_backend_test` 逐像素比对不同原生后端（如 Metal 与 OpenGL Core）输出 |

```sh
bash ./verify.sh
```

## 技术文档

- **架构深潜**：[docs/architecture.md](docs/architecture.md)（[English](docs/architecture.en.md)）—— 着色器编译器 IR 与代码生成、RHI 后端与零拷贝表面互操作、GLES 状态机内部机制。
- **API 接入指南**：[docs/api-guide.md](docs/api-guide.md)（[English](docs/api-guide.en.md)）—— `X3dAllocator` 内存配额审计、独立着色器编译、显式 RHI 管线与计算调度、零拷贝 `IOSurface`/`DMA-BUF` 导入导出、WebGL 1/2 状态机嵌入。
- **示例与窗口集成指南**：[docs/examples.md](docs/examples.md)（[English](docs/examples.en.md)）—— 跨平台 `examples/platform.c` 详解、5 个示例操作说明、无头 CI 抓帧与自定义宿主窗口接入模板。
