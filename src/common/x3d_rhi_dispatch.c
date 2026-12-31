/* xuper3d | RHI Format Helpers & Multi-Backend Auto-Dispatcher | 2026-12-31
 * @link: https://shezw.com | @author: shezw | @email: hello@shezw.com */
#include "xuper3d/x3d_rhi.h"
#include <string.h>

uint32_t x3d_format_bytes_per_pixel(X3dTextureFormat fmt)
{
    switch (fmt) {
        case X3D_FMT_R8_UNORM:
        case X3D_FMT_R8_SNORM:
        case X3D_FMT_R8_UINT:
        case X3D_FMT_R8_SINT:
        case X3D_FMT_STENCIL8:
            return 1u;
        case X3D_FMT_R16_UINT:
        case X3D_FMT_R16_SINT:
        case X3D_FMT_R16_FLOAT:
        case X3D_FMT_RG8_UNORM:
        case X3D_FMT_RG8_SNORM:
        case X3D_FMT_RG8_UINT:
        case X3D_FMT_RG8_SINT:
        case X3D_FMT_DEPTH16_UNORM:
            return 2u;
        case X3D_FMT_R32_FLOAT:
        case X3D_FMT_R32_UINT:
        case X3D_FMT_R32_SINT:
        case X3D_FMT_RG16_UINT:
        case X3D_FMT_RG16_SINT:
        case X3D_FMT_RG16_FLOAT:
        case X3D_FMT_RGBA8_UNORM:
        case X3D_FMT_RGBA8_UNORM_SRGB:
        case X3D_FMT_RGBA8_SNORM:
        case X3D_FMT_RGBA8_UINT:
        case X3D_FMT_RGBA8_SINT:
        case X3D_FMT_BGRA8_UNORM:
        case X3D_FMT_BGRA8_UNORM_SRGB:
        case X3D_FMT_RGB10A2_UNORM:
        case X3D_FMT_RGB10A2_UINT:
        case X3D_FMT_RG11B10_UFLOAT:
        case X3D_FMT_RGB9E5_UFLOAT:
        case X3D_FMT_DEPTH24_PLUS:
        case X3D_FMT_DEPTH24_PLUS_STENCIL8:
        case X3D_FMT_DEPTH32_FLOAT:
            return 4u;
        case X3D_FMT_RG32_FLOAT:
        case X3D_FMT_RG32_UINT:
        case X3D_FMT_RG32_SINT:
        case X3D_FMT_RGBA16_UINT:
        case X3D_FMT_RGBA16_SINT:
        case X3D_FMT_RGBA16_FLOAT:
        case X3D_FMT_DEPTH32_FLOAT_STENCIL8:
            return 8u;
        case X3D_FMT_RGBA32_FLOAT:
        case X3D_FMT_RGBA32_UINT:
        case X3D_FMT_RGBA32_SINT:
            return 16u;
        default:
            return 0u;
    }
}

bool x3d_format_is_depth_stencil(X3dTextureFormat fmt)
{
    return fmt >= X3D_FMT_DEPTH16_UNORM && fmt <= X3D_FMT_STENCIL8;
}

bool x3d_backend_compiled(X3dBackendKind kind)
{
    switch (kind) {
        case X3D_BACKEND_AUTO:
            return (X3D_ENABLE_METAL || X3D_ENABLE_VULKAN || X3D_ENABLE_GLES || X3D_ENABLE_GL);
        case X3D_BACKEND_METAL:
            return X3D_ENABLE_METAL != 0;
        case X3D_BACKEND_VULKAN:
            return X3D_ENABLE_VULKAN != 0;
        case X3D_BACKEND_GLES:
            return X3D_ENABLE_GLES != 0;
        case X3D_BACKEND_GL:
            return X3D_ENABLE_GL != 0;
    }
    return false;
}

static X3dStatus try_create_kind(X3dBackendKind kind, const X3dDeviceConfig *cfg, X3dDevice **out_dev)
{
    switch (kind) {
        case X3D_BACKEND_METAL:
#if X3D_ENABLE_METAL
            return x3d_metal_device_create(cfg, out_dev);
#else
            return X3D_ERR_UNSUPPORTED;
#endif
        case X3D_BACKEND_VULKAN:
#if X3D_ENABLE_VULKAN
            return x3d_vulkan_device_create(cfg, out_dev);
#else
            return X3D_ERR_UNSUPPORTED;
#endif
        case X3D_BACKEND_GLES:
#if X3D_ENABLE_GLES
            return x3d_gles_device_create(cfg, out_dev);
#else
            return X3D_ERR_UNSUPPORTED;
#endif
        case X3D_BACKEND_GL:
#if X3D_ENABLE_GL
            return x3d_gl_core_device_create(cfg, out_dev);
#else
            return X3D_ERR_UNSUPPORTED;
#endif
        default:
            return X3D_ERR_UNSUPPORTED;
    }
}

X3dStatus x3d_device_create(const X3dDeviceConfig *cfg, X3dDevice **out_dev)
{
    if (!out_dev) return X3D_ERR_INVALID_ARG;
    *out_dev = NULL;

    X3dDeviceConfig local_cfg;
    memset(&local_cfg, 0, sizeof(local_cfg));
    if (cfg) {
        local_cfg = *cfg;
    }
    if (!local_cfg.allocator.alloc) {
        local_cfg.allocator = x3d_default_allocator();
    }

    if (local_cfg.preferred_backend != X3D_BACKEND_AUTO) {
        return try_create_kind(local_cfg.preferred_backend, &local_cfg, out_dev);
    }

    static const X3dBackendKind order[] = {
        X3D_BACKEND_METAL,
        X3D_BACKEND_VULKAN,
        X3D_BACKEND_GLES,
        X3D_BACKEND_GL
    };
    for (size_t i = 0u; i < sizeof(order) / sizeof(order[0]); ++i) {
        if (!x3d_backend_compiled(order[i])) continue;
        X3dStatus st = try_create_kind(order[i], &local_cfg, out_dev);
        if (st == X3D_OK && *out_dev) return X3D_OK;
    }
    return X3D_ERR_UNSUPPORTED;
}

void x3d_device_destroy(X3dDevice *dev)
{
    if (!dev) return;
    if (dev->ops && dev->ops->destroy) {
        dev->ops->destroy(dev);
    }
}
