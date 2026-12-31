<!--
    xuper3d
    docs/examples.md    2026-12-31

     ______     __  __     ______     ______     __     __
    /\  ___\   /\ \_\ \   /\  ___\   /\___  \   /\ \  _ \ \
    \ \___  \  \ \  __ \  \ \  __\   \/_/  /__  \ \ \/ ".\ \
     \/\_____\  \ \_\ \_\  \ \_____\   /\_____\  \ \__/".~\_\
      \/_____/   \/_/\/_/   \/_____/   \/_____/   \/_/   \/_/.com

    @link    : https://github.com/shezw/xuper3d
    @author  : shezw
    @email   : hello@shezw.com
-->

# xuper3d 原生示例与窗口集成指南

**简体中文** | [English](examples.en.md)

`examples/` 目录包含一个零第三方依赖的纯 C11 跨平台窗口与无头测试运行框架（[examples/platform.h](../examples/platform.h) + [examples/platform.c](../examples/platform.c)），以及 5 个覆盖显式 `x3d_rhi`、WGSL `@compute` 计算着色器与 `x3d_gles`（GLES 3.0 / WebGL 2.0）高级渲染管线的原生可执行程序。

所有示例默认随 `-DX3D_BUILD_EXAMPLES=ON` 构建，既可在 macOS / Linux / Windows 桌面开启交互式原生窗口实时运行，也可在无显示器的 CI 服务器上以 `--headless` 模式离屏渲染并导出 `.bmp` 或 `.ppm` 帧图像。

---

## 1. 示例目标总览

| CMake 目标名 | 源文件 | 调用层与着色语言 | 核心渲染特性 |
|---|---|---|---|
| `x3d_ex_hello_cube` | [examples/01_hello_rhi_cube.c](../examples/01_hello_rhi_cube.c) | `x3d_rhi` + WGSL 1.0 | 显式 RHI 渲染管线、程序化纹理与方向光立方体、4x MSAA 单通道硬件解析（`resolve_target`）、鼠标轨道相机 |
| `x3d_ex_pbr_shadows` | [examples/02_pbr_shadow_gallery.c](../examples/02_pbr_shadow_gallery.c) | `x3d_gles` + GLSL ES 3.00 | Cook-Torrance GGX 金属度/粗糙度 PBR 材质球阵列 + `1024x1024` 离屏深度 FBO 与 `3x3` PCF 软阴影贴图 |
| `x3d_ex_instanced_city` | [examples/03_instanced_city.c](../examples/03_instanced_city.c) | `x3d_rhi` + WGSL / GLSL ES 3.00 | 双顶点流硬件实例化（`step_per_instance = true`），单次 `draw_indexed` 绘制 4,096 座动态发光城市建筑 |
| `x3d_ex_gpgpu_particles` | [examples/04_wgsl_gpgpu_particles.c](../examples/04_wgsl_gpgpu_particles.c) | `x3d_rhi` + WGSL `@compute` | 16,384 粒子 GPU 计算着色器引力场模拟（`X3D_BUF_STORAGE` SSBO）+ 加法混合发光广告牌渲染 |
| `x3d_ex_mrt_bloom` | [examples/05_mrt_hdr_bloom.c](../examples/05_mrt_hdr_bloom.c) | `x3d_gles` + GLSL ES 3.00 | `RGBA16F` 浮点多重渲染目标（MRT `drawBuffers`）、乒乓可分离高斯辉光（Bloom）与 ACES 色调映射 |

---

## 2. 跨平台窗口与无头运行框架 (`examples/platform.c`)

为保持整仓零第三方库依赖（不引入 GLFW、SDL 或 GLUT），`examples/platform.h` 与 `examples/platform.c` 直接使用各操作系统原生 C 接口实现窗口创建、事件轮询、高精度计时、零拷贝上屏与离线图像落盘：

```mermaid
flowchart LR
    App["示例渲染逻辑\n(x3d_rhi 或 x3d_gles)"]

    subgraph Present["platform.c 上屏与落盘路径"]
        ZC["零拷贝 GPU 表面导出\nexport_surface / x3d_gl_present_export_surface"]
        RB["像素回读缓冲\nread_texture / x3d_gl_present_readback_argb"]
        DUMP["无头/末帧快照编码器\n--dump (.bmp / .ppm)"]
    end

    subgraph HostOS["原生宿主平台 (零 GLFW/SDL/X11 依赖)"]
        MAC["macOS Cocoa NSWindow\nCALayer IOSurface 直通 / CGImage"]
        WL["Linux Wayland\ndlopen(libwayland-client) xdg-shell + 双缓冲 wl_shm"]
        DRM["Linux DRM/KMS\ndlopen(libdrm) 双缓冲 Dumb FB + PageFlip + evdev"]
        FB["Linux fbdev (/dev/fb0)\n16/24/32-bpp + FBIOPAN_DISPLAY + evdev"]
        WIN["Windows Win32\nHWND + StretchDIBits 32-bit DIB"]
        HEAD["--headless 纯离屏执行\n无需窗口或显示连接"]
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

### 2.1 各平台窗口后端实现机制

- **macOS (Cocoa + `IOSurface` / `CGImage`)**：
  通过 Objective-C 运行时创建 `NSApplication`、`NSWindow` 与支持 `wantsLayer = YES` 的视图。当底层渲染目标支持 `X3D_EXT_SURFACE_IOSURFACE`（如原生 Metal 后端）时，直接将导出的 `IOSurfaceRef` 绑定至窗口图层实现零拷贝硬件合成；若使用非共享纹理路径，则通过 `CGDataProvider` / `CGImage` 绘制到窗口上下文。
- **Linux（零 X11：Wayland / DRM-KMS / fbdev 三后端自动探测与显式切换）**：
  完全不依赖 X11 / GLX，默认按 `Wayland -> DRM/KMS -> fbdev -> Headless` 顺序自动探测，亦可通过 `--display <auto|wayland|drm|fbdev>` 或环境变量 `X3D_LINUX_DISPLAY` 显式指定：
  - **Wayland**：构建期无需 `libwayland-dev` 或 `wayland-scanner`，运行时 `dlopen("libwayland-client.so.0")` 直接绑定稳定版 `xdg_wm_base`（兼容旧版 `wl_shell` 回退），采用 `memfd_create` 双缓冲 `WL_SHM_FORMAT_XRGB8888` 共享内存提交帧画面，并处理 `wl_seat` 指针拖拽/滚轮缩放与键盘输入；
  - **DRM/KMS**：构建期无需 `libdrm-dev`，运行时 `dlopen("libdrm.so.2")` 自动扫描 `/dev/dri/card0..7`（或 `--drm-device <path>`）已连接的 KMS 显示接口与首选分辨率，创建双缓冲 Dumb Scanout 帧缓冲并执行无撕裂 `drmModePageFlip` 翻页，退出或收到 `SIGINT`/`SIGTERM` 时自动恢复原控制台 CRTC 模式；
  - **fbdev**：纯 Linux 内核 `<linux/fb.h>` `ioctl` + `mmap` 直写 `/dev/fb0`（或 `--fb-device <path>` / `$FRAMEBUFFER`），原生适配 **32-bpp**（`XRGB8888`/任意位域）、**24-bpp**（`RGB888`/`BGR888`）与嵌入式常用的 **16-bpp**（`RGB565`/任意位域），在 `yres_virtual >= 2 * yres` 时自动启用 `FBIOPAN_DISPLAY` 硬件双缓冲翻页，单缓冲面板自动启用无闪烁 Shadow Buffer；
  - **控制台与嵌入式输入**：在 `DRM/KMS` 与 `fbdev` 模式下自动非阻塞轮询 `/dev/input/event*`（`evdev` 鼠标、键盘及带 `EVIOCGABS` 坐标归一化的电容触摸屏拖拽旋转）以及串口/SSH 终端非阻塞按键（`Space` 暂停、`Q`/`Esc`/`Ctrl+C` 安全退出并恢复现场）。
- **Windows (Win32 GDI DIB)**：
  使用标准 `RegisterClassEx` / `CreateWindowEx` 创建原生 `HWND` 窗口，并通过 `StretchDIBits` 将自顶向下（Top-Down）32 位 ARGB 帧缓冲直接传送至窗口客户区。
- **硬件适配器门禁**：
  `platform.c` 在初始化 `X3dDevice` / `X3dGlContext` 后会检查 `X3dDeviceCaps.renderer_name`。若检测到软件光栅化驱动（`llvmpipe`、`softpipe`、`lavapipe`、`swrast`、`SwiftShader`、`Apple Software Renderer`）且未显式传入 `--allow-software`，将立即报错退出，防止基准或演示在不知情下退化为 CPU 软渲染。

### 2.2 统一命令行参数

全部 5 个示例二进制均支持相同的命令行参数：

| 参数 | 默认值 | 说明 |
|---|---|---|
| `--headless` | 关闭（默认打开窗口） | 不创建操作系统窗口，直接在离屏 GPU 上下文中高速渲染指定帧数后退出 |
| `--frames <N>` | 窗口模式不限；无头模式 `1`（或示例默认帧数） | 渲染满 `<N>` 帧后自动正常退出并执行分配器零泄漏校验 |
| `--width <W>` | `960`（或示例默认宽度） | 初始绘图缓冲与窗口客户区像素宽度 |
| `--height <H>` | `540`（或示例默认高度） | 初始绘图缓冲与窗口客户区像素高度 |
| `--backend <name>` | `auto` | 指定 RHI 后端：`auto`、`metal`、`vulkan`、`gles`、`gl` |
| `--display <mode>` | `auto` | Linux 显示输出后端（零 X11）：`auto`、`wayland`、`drm`（或 `kms`）、`fbdev`（或 `fb`） |
| `--drm-device <path>` | 自动扫描 `/dev/dri/card0..7` | 指定 Linux DRM/KMS 设备节点路径（也可设置 `X3D_DRM_DEVICE`） |
| `--fb-device <path>` | `/dev/fb0` | 指定 Linux fbdev 帧缓冲设备路径（也可设置 `X3D_FB_DEVICE` 或 `FRAMEBUFFER`） |
| `--allow-software` | 关闭 | 允许在 `llvmpipe` / `lavapipe` / `SwiftShader` 等软件驱动上运行（供无 GPU CI 容器使用） |
| `--dump <path>` | 无 | 退出前将最后一帧已解析的画面保存为未压缩 24/32 位 `.bmp` 或二进制 P6 `.ppm` 图像 |

### 2.3 交互式键鼠控制（窗口模式）

| 输入操作 | 功能 |
|---|---|
| **鼠标左键按住拖拽** | 围绕场景中心旋转轨道相机方位角（Yaw）与俯仰角（Pitch） |
| **鼠标滚轮 / 右键上下拖拽** | 推拉轨道相机观察距离（Zoom） |
| **`Space`（空格键）** | 暂停 / 恢复场景时间推进与物理/粒子模拟 |
| **`R` 键** | 重置相机视角与模拟初始状态 |
| **`Esc` / `Q` / 关闭窗口** | 退出主循环，销毁全部 GPU 资源并校验内存零泄漏 |

---

## 3. 五大原生示例详解

### 3.1 `x3d_ex_hello_cube`（显式 RHI + WGSL + 4x MSAA）

- **源文件**：[examples/01_hello_rhi_cube.c](../examples/01_hello_rhi_cube.c)
- **技术要点**：
  - 展示从零初始化 `X3dDevice`、查询 `caps.supports_msaa_4x`、编译单份 WGSL 1.0 源码中的 `@vertex` 与 `@fragment` 双入口，到构建 `X3dRenderPipeline` 的最小完整闭环。
  - 生成程序化棋盘/渐变贴图与法线立方体网格，配置 `sample_count = 4` 的多重采样颜色纹理与 `DEPTH24_PLUS` / `DEPTH32_FLOAT` 深度纹理，并通过 `X3dColorAttachment.resolve_target` 在单个 Render Pass 结束时由 GPU 硬件直接解析到 `1x` 输出纹理。

### 3.2 `x3d_ex_pbr_shadows`（GLES 3.0 Cook-Torrance PBR + PCF 阴影）

- **源文件**：[examples/02_pbr_shadow_gallery.c](../examples/02_pbr_shadow_gallery.c)
- **技术要点**：
  - 基于 `x3d_gles`（`is_webgl2 = true`）演示多通道真实感渲染。
  - **第一通道（Shadow Pass）**：绑定挂有 `1024x1024` 深度纹理的离屏 FBO，以光源正交投影矩阵渲染全场景深度，结合 `polygonOffset` 抑制阴影痤疮（Shadow Acne）。
  - **第二通道（PBR Lighting Pass）**：在金属度（Metallic）x 粗糙度（Roughness）参数网格球体与地面上计算 Cook-Torrance 微表面双向反射分布函数（Trowbridge-Reitz GGX 法线分布、Smith-Schlick 几何遮蔽、Fresnel-Schlick 菲涅尔项），并对阴影深度贴图执行 `3x3` PCF 软阴影过滤与色调映射。

### 3.3 `x3d_ex_instanced_city`（4,096 实例单次调用硬件实例化）

- **源文件**：[examples/03_instanced_city.c](../examples/03_instanced_city.c)
- **技术要点**：
  - 演示 `x3d_rhi` 多顶点流输入布局（`X3dVertexBufferLayout`）：槽位 `0`（`step_per_instance = false`）存放基础棱柱建筑网格顶点，槽位 `1`（`step_per_instance = true, instance_step_rate = 1`）存放 `64 x 64 = 4,096` 座建筑各自的世界坐标、高度缩放、相位与霓虹窗户发光色。
  - 每帧仅需 **1 次** `dev->ops->draw_indexed(dev, index_count, 4096, 0, 0, 0)` 调用即可完成整座动态城市的几何提交，稳态帧 CPU 堆内存分配为 `0`。

### 3.4 `x3d_ex_gpgpu_particles`（WGSL `@compute` 16,384 粒子模拟）

- **源文件**：[examples/04_wgsl_gpgpu_particles.c](../examples/04_wgsl_gpgpu_particles.c)
- **技术要点**：
  - 演示显式计算通道（`begin_compute_pass`）与渲染通道（`begin_render_pass`）在同一命令缓冲内的零 CPU 往返协同。
  - 16,384 个粒子的三维位置、速度与生命周期常驻于 `X3D_BUF_STORAGE | X3D_BUF_VERTEX` 显存缓冲区中。每帧先调度 WGSL `@compute @workgroup_size(64, 1, 1)` 内核在 GPU 上并行积分多吸引子引力场与阻尼，随后结束计算通道，在渲染通道中直接读取更新后的粒子缓冲并以加法混合（`SRC_ALPHA` + `ONE`）绘制面向相机的发光粒子广告牌。

### 3.5 `x3d_ex_mrt_bloom`（GLES 3.0 `RGBA16F` MRT HDR + 高斯辉光）

- **源文件**：[examples/05_mrt_hdr_bloom.c](../examples/05_mrt_hdr_bloom.c)
- **技术要点**：
  - 全面检验 `x3d_gles` 的浮点帧缓冲（`GL_RGBA16F`）、多重渲染目标（`x3d_gl_draw_buffers`）与离屏 FBO Y 轴自动对齐机制。
  - **MRT HDR 通道**：单遍同时向 `GL_COLOR_ATTACHMENT0` 输出全动态范围线性辐射度、向 `GL_COLOR_ATTACHMENT1` 提取高亮度自发光区域；
  - **乒乓高斯模糊通道**：在两个半分辨率浮点 FBO 之间交替执行水平与垂直可分离高斯卷积；
  - **ACES 合成通道**：将主 HDR 纹理与多级 Bloom 辉光叠加，经 ACES Filmic 色调映射曲线压缩与 sRGB 伽马校正后输出到默认帧缓冲 `FBO 0`。

---

## 4. 无头 CI 抓帧与跨后端回归命令

在自动化流水线或远程 SSH 终端中，无需启动任何窗口服务器即可运行全部 5 个示例并产出确定性图像文件：

```sh
# 1. 构建全部示例程序
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DX3D_BUILD_EXAMPLES=ON
cmake --build build -j

# 2. 在默认最优原生硬件后端（如 macOS Metal / Linux Vulkan）无头运行并导出帧图像
./build/x3d_ex_hello_cube      --headless --frames 30 --width 800 --height 600 --dump build/01_cube.bmp
./build/x3d_ex_pbr_shadows     --headless --frames 30 --width 960 --height 540 --dump build/02_pbr.bmp
./build/x3d_ex_instanced_city  --headless --frames 30 --width 960 --height 540 --dump build/03_city.bmp
./build/x3d_ex_gpgpu_particles --headless --frames 60 --width 960 --height 540 --dump build/04_particles.bmp
./build/x3d_ex_mrt_bloom       --headless --frames 30 --width 960 --height 540 --dump build/05_bloom.ppm

# 3. 显式切换后端做跨 API 渲染比对（例如在同一台机器上对比 Metal 与 OpenGL Core）
./build/x3d_ex_pbr_shadows --headless --frames 10 --backend metal --dump build/pbr_metal.ppm
./build/x3d_ex_pbr_shadows --headless --frames 10 --backend gl    --dump build/pbr_gl.ppm

# 4. 在无硬件 GPU 的 Linux Docker CI 容器中使用 Mesa 驱动运行
LIBGL_ALWAYS_SOFTWARE=1 EGL_PLATFORM=surfaceless \
  ./build/x3d_ex_mrt_bloom --headless --frames 5 --backend gles --allow-software --dump build/ci_bloom.bmp
```

---

## 5. 将 `xuper3d` 嵌入自定义宿主窗口

`xuper3d` 核心库刻意不耦合具体 GUI 工具包。将 `x3d_rhi` 或 `x3d_gles` 接入自有显示与窗口系统（Cocoa、UIKit、Wayland、DRM/KMS、fbdev、Win32 或自研浏览器合成器）只需在每帧末尾对接以下三种上屏路径之一：

### 路径 A：macOS `NSView` / `CALayer` 零拷贝 `IOSurface` 直通

最适合 macOS 宿主应用与浏览器内核，全程无任何 CPU 像素拷贝：

```objc
/* Objective-C 宿主窗口层：将 xuper3d 导出的 IOSurfaceRef 直接赋给 CALayer */
X3dExternalSurfaceDesc surf;
if (x3d_gl_present_export_surface(gl_ctx, &surf, true) == X3D_OK &&
    surf.kind == X3D_EXT_SURFACE_IOSURFACE) {
    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    ns_view.layer.contents = (__bridge id)(IOSurfaceRef)surf.handle;
    [CATransaction commit];
}
```

（若使用显式 `x3d_rhi`，只需在创建颜色渲染目标 `X3dTextureDesc` 时加上 `X3D_TEX_SHAREABLE_SURFACE` 标志并使用 `X3D_FMT_BGRA8_UNORM`，每帧 `submit_commands(dev, true)` 后调用 `dev->ops->export_surface(dev, color_tex, &surf)` 即可获得同一 `IOSurfaceRef`。）

### 路径 B：Linux Wayland / DRM / EGL `DMA-BUF` 零拷贝合成

在支持 `VK_EXT_external_memory_dma_buf` 或 `EGL_EXT_image_dma_buf_import` 的 Linux GPU 驱动上：

1. 使用 `X3D_TEX_SHAREABLE_SURFACE` 创建渲染纹理（或使用 `X3dGlContext` 默认帧缓冲）；
2. 调用 `export_surface`（或 `x3d_gl_present_export_surface`）获取 `X3D_EXT_SURFACE_DMABUF_FD`；
3. 将 `(int)(intptr_t)surf.handle`（文件描述符）、`surf.width`、`surf.height`、`surf.stride_bytes` 与 `surf.drm_fourcc` 直接提交给 Wayland `zwp_linux_dmabuf_v1_create_params` 或宿主合成器的 `eglCreateImageKHR`，并在传递完成后按约定 `close(fd)`。

### 路径 C：通用跨平台内存帧缓冲传送（Wayland `wl_shm` / DRM Dumb FB / `fbdev` / Win32 DIB / 2D 混合器）

当目标显示层使用共享内存帧缓冲、嵌入式 `fbdev` 或需要将 WebGL 画布与软件 2D 图层（如文字/UI 光栅器）混合时：

```c
/* 分配 width * height 个 uint32_t (左上角原点，预乘 0xAARRGGBB) */
X3dStatus st = x3d_gl_present_readback_argb(gl_ctx, host_argb_pixels, host_stride_px, true);
assert(st == X3D_OK);
/* 直接送入 Wayland wl_shm、DRM Dumb Buffer、/dev/fb0、Win32 StretchDIBits 或宿主 2D 合成器 */
```
