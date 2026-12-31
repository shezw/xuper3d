/* xuper3d | Desktop OpenGL 3.2/3.3/4.1+ Core Profile Native RHI Backend | 2026-12-31
 * - macOS: dynamic OpenGL.framework CGL 4.1/3.2 Core + dynamic IOSurface shareable textures
 * - Linux/POSIX: dynamic libEGL.so.1 (surfaceless / DRM-GBM / Wayland / EGLDevice) + libOpenGL.so.0 Core (zero X11/GLX)
 * @link: https://shezw.com | @author: shezw | @email: hello@shezw.com */

#include "x3d_gl_rhi_common.inc"

#if defined(__APPLE__)
#include <dlfcn.h>

typedef struct _CGLContextObject     *X3dCGLContextObj;
typedef struct _CGLPixelFormatObject *X3dCGLPixelFormatObj;
typedef int32_t                       X3dCGLError;
typedef uint32_t                      X3dCGLPixelFormatAttribute;

enum {
    X3D_CGL_NO_ERROR                   = 0,
    X3D_CGL_PFA_COLOR_SIZE             = 8u,
    X3D_CGL_PFA_ALPHA_SIZE             = 11u,
    X3D_CGL_PFA_ACCELERATED            = 73u,
    X3D_CGL_PFA_ALLOW_OFFLINE_RENDERER = 96u,
    X3D_CGL_PFA_OPENGL_PROFILE         = 99u,
    X3D_CGL_OGLP_VERSION_3_2_CORE      = 0x3200u,
    X3D_CGL_OGLP_VERSION_GL4_CORE      = 0x4100u,
    X3D_CF_NUMBER_SINT64_TYPE          = 4,
    X3D_IOSURFACE_LOCK_READ_ONLY       = 0x00000001u
};

typedef struct {
    void *gl_lib;
    void *ios_lib;
    void *cf_lib;

    X3dCGLError (*CGLChoosePixelFormat)(const X3dCGLPixelFormatAttribute *, X3dCGLPixelFormatObj *, int32_t *);
    X3dCGLError (*CGLDestroyPixelFormat)(X3dCGLPixelFormatObj);
    X3dCGLError (*CGLCreateContext)(X3dCGLPixelFormatObj, X3dCGLContextObj, X3dCGLContextObj *);
    X3dCGLError (*CGLDestroyContext)(X3dCGLContextObj);
    X3dCGLError (*CGLSetCurrentContext)(X3dCGLContextObj);
    X3dCGLContextObj (*CGLGetCurrentContext)(void);

    void   *(*IOSurfaceCreate)(const void *properties);
    int32_t (*IOSurfaceLock)(void *buffer, uint32_t options, uint32_t *seed);
    int32_t (*IOSurfaceUnlock)(void *buffer, uint32_t options, uint32_t *seed);
    void   *(*IOSurfaceGetBaseAddress)(void *buffer);
    size_t  (*IOSurfaceGetBytesPerRow)(void *buffer);
    size_t  (*IOSurfaceGetWidth)(void *buffer);
    size_t  (*IOSurfaceGetHeight)(void *buffer);
    uint32_t (*IOSurfaceGetPixelFormat)(void *buffer);

    void       *(*CFNumberCreate)(const void *alloc, long theType, const void *valuePtr);
    void       *(*CFDictionaryCreate)(const void *alloc, const void **keys, const void **values,
                                      long numValues, const void *keyCallBacks, const void *valueCallBacks);
    const void *(*CFRetain)(const void *cf);
    void        (*CFRelease)(const void *cf);

    const void *cf_key_cb;
    const void *cf_val_cb;
    const void *k_ios_w;
    const void *k_ios_h;
    const void *k_ios_bpe;
    const void *k_ios_bpr;
    const void *k_ios_asz;
    const void *k_ios_fmt;
    bool        has_iosurface;

    X3dCGLContextObj cgl;
    bool             own_cgl;
} X3dMacGlHost;

static void *x3d_mac_get_proc(void *lctx, const char *name)
{
    X3dMacGlHost *h = (X3dMacGlHost *)lctx;
    return (h && h->gl_lib && name) ? dlsym(h->gl_lib, name) : NULL;
}

static bool x3d_mac_make_current(void *ctx)
{
    X3dMacGlHost *h = (X3dMacGlHost *)ctx;
    if (!h || !h->cgl || !h->CGLSetCurrentContext) return false;
    if (h->CGLGetCurrentContext && h->CGLGetCurrentContext() == h->cgl) return true;
    return h->CGLSetCurrentContext(h->cgl) == X3D_CGL_NO_ERROR;
}

static void x3d_mac_destroy_host(void *ctx, const X3dAllocator *alloc)
{
    X3dMacGlHost *h = (X3dMacGlHost *)ctx;
    if (!h) return;
    if (h->own_cgl && h->cgl) {
        if (h->CGLGetCurrentContext && h->CGLSetCurrentContext && h->CGLGetCurrentContext() == h->cgl) {
            (void)h->CGLSetCurrentContext(NULL);
        }
        if (h->CGLDestroyContext) (void)h->CGLDestroyContext(h->cgl);
    }
    if (h->ios_lib) dlclose(h->ios_lib);
    if (h->cf_lib) dlclose(h->cf_lib);
    if (h->gl_lib) dlclose(h->gl_lib);
    x3d_free(alloc, h, sizeof(X3dMacGlHost));
}

static bool x3d_mac_fmt_fourcc(X3dTextureFormat fmt, uint32_t *out_fourcc)
{
    switch (fmt) {
        case X3D_FMT_BGRA8_UNORM:
        case X3D_FMT_BGRA8_UNORM_SRGB: *out_fourcc = 0x42475241u; return true; /* 'BGRA' */
        case X3D_FMT_RGBA8_UNORM:
        case X3D_FMT_RGBA8_UNORM_SRGB: *out_fourcc = 0x52474241u; return true; /* 'RGBA' */
        case X3D_FMT_R8_UNORM:         *out_fourcc = 0x4C303038u; return true; /* 'L008' */
        case X3D_FMT_RG8_UNORM:        *out_fourcc = 0x32433038u; return true; /* '2C08' */
        case X3D_FMT_RGBA16_FLOAT:     *out_fourcc = 0x52476841u; return true; /* 'RGhA' */
        default: return false;
    }
}

static X3dTextureFormat x3d_mac_fourcc_to_fmt(uint32_t fourcc)
{
    switch (fourcc) {
        case 0x52474241u: return X3D_FMT_RGBA8_UNORM;
        case 0x4C303038u: return X3D_FMT_R8_UNORM;
        case 0x32433038u: return X3D_FMT_RG8_UNORM;
        case 0x52476841u: return X3D_FMT_RGBA16_FLOAT;
        default:          return X3D_FMT_BGRA8_UNORM;
    }
}

static X3dStatus x3d_mac_create_iosurface(void *ctx, uint32_t width, uint32_t height,
                                          X3dTextureFormat fmt, void **out_surf, uint32_t *out_stride)
{
    X3dMacGlHost *h = (X3dMacGlHost *)ctx;
    if (!h || !h->has_iosurface || !out_surf || !out_stride) return X3D_ERR_UNSUPPORTED;
    uint32_t fourcc = 0u;
    if (!x3d_mac_fmt_fourcc(fmt, &fourcc)) return X3D_ERR_UNSUPPORTED;

    uint32_t bpp = x3d_format_bytes_per_pixel(fmt);
    uint32_t stride = ((width * bpp) + 63u) & ~63u;
    int64_t vw = (int64_t)width;
    int64_t vh = (int64_t)height;
    int64_t vbpe = (int64_t)bpp;
    int64_t vbpr = (int64_t)stride;
    int64_t vasz = (int64_t)stride * (int64_t)height;
    int64_t vfmt = (int64_t)fourcc;

    void *nums[6];
    nums[0] = h->CFNumberCreate(NULL, X3D_CF_NUMBER_SINT64_TYPE, &vw);
    nums[1] = h->CFNumberCreate(NULL, X3D_CF_NUMBER_SINT64_TYPE, &vh);
    nums[2] = h->CFNumberCreate(NULL, X3D_CF_NUMBER_SINT64_TYPE, &vbpe);
    nums[3] = h->CFNumberCreate(NULL, X3D_CF_NUMBER_SINT64_TYPE, &vbpr);
    nums[4] = h->CFNumberCreate(NULL, X3D_CF_NUMBER_SINT64_TYPE, &vasz);
    nums[5] = h->CFNumberCreate(NULL, X3D_CF_NUMBER_SINT64_TYPE, &vfmt);

    const void *keys[6] = { h->k_ios_w, h->k_ios_h, h->k_ios_bpe, h->k_ios_bpr, h->k_ios_asz, h->k_ios_fmt };
    const void *vals[6] = { nums[0], nums[1], nums[2], nums[3], nums[4], nums[5] };
    void *dict = h->CFDictionaryCreate(NULL, keys, vals, 6, h->cf_key_cb, h->cf_val_cb);
    for (int i = 0; i < 6; ++i) {
        if (nums[i]) h->CFRelease(nums[i]);
    }
    if (!dict) return X3D_ERR_NOMEM;

    void *surf = h->IOSurfaceCreate(dict);
    h->CFRelease(dict);
    if (!surf) return X3D_ERR_BACKEND;

    *out_surf = surf;
    *out_stride = (uint32_t)h->IOSurfaceGetBytesPerRow(surf);
    return X3D_OK;
}

static void x3d_mac_write_iosurface(void *ctx, void *surface, uint32_t x, uint32_t y,
                                    uint32_t w, uint32_t h_px, uint32_t bpp,
                                    const void *pixels, uint32_t src_bpr)
{
    X3dMacGlHost *h = (X3dMacGlHost *)ctx;
    if (!h || !h->has_iosurface || !surface || !pixels) return;
    if (h->IOSurfaceLock(surface, 0u, NULL) != 0) return;
    uint8_t *base = (uint8_t *)h->IOSurfaceGetBaseAddress(surface);
    size_t dst_bpr = h->IOSurfaceGetBytesPerRow(surface);
    const uint8_t *sp = (const uint8_t *)pixels;
    size_t row_bytes = (size_t)w * bpp;
    if (base) {
        for (uint32_t r = 0u; r < h_px; ++r) {
            memcpy(base + (size_t)(y + r) * dst_bpr + (size_t)x * bpp,
                   sp + (size_t)r * src_bpr, row_bytes);
        }
    }
    (void)h->IOSurfaceUnlock(surface, 0u, NULL);
}

static void x3d_mac_read_iosurface(void *ctx, void *surface, uint32_t x, uint32_t y,
                                   uint32_t w, uint32_t h_px, uint32_t bpp,
                                   void *dst_pixels, uint32_t dst_bpr)
{
    X3dMacGlHost *h = (X3dMacGlHost *)ctx;
    if (!h || !h->has_iosurface || !surface || !dst_pixels) return;
    if (h->IOSurfaceLock(surface, X3D_IOSURFACE_LOCK_READ_ONLY, NULL) != 0) return;
    const uint8_t *base = (const uint8_t *)h->IOSurfaceGetBaseAddress(surface);
    size_t src_bpr = h->IOSurfaceGetBytesPerRow(surface);
    uint8_t *dp = (uint8_t *)dst_pixels;
    size_t row_bytes = (size_t)w * bpp;
    if (base) {
        for (uint32_t r = 0u; r < h_px; ++r) {
            memcpy(dp + (size_t)r * dst_bpr,
                   base + (size_t)(y + r) * src_bpr + (size_t)x * bpp, row_bytes);
        }
    }
    (void)h->IOSurfaceUnlock(surface, X3D_IOSURFACE_LOCK_READ_ONLY, NULL);
}

static X3dStatus x3d_mac_export_surface(void *ctx, X3dTexture *tex, void *surface, uint32_t stride,
                                        X3dExternalSurfaceDesc *out_desc)
{
    X3dMacGlHost *h = (X3dMacGlHost *)ctx;
    if (!h || !tex || !surface || !out_desc) return X3D_ERR_UNSUPPORTED;
    out_desc->kind = X3D_EXT_SURFACE_IOSURFACE;
    out_desc->handle = surface;
    out_desc->width = tex->desc.width;
    out_desc->height = tex->desc.height;
    out_desc->stride_bytes = stride ? stride : (uint32_t)h->IOSurfaceGetBytesPerRow(surface);
    out_desc->drm_fourcc = 0u;
    out_desc->format = tex->desc.format;
    return X3D_OK;
}

static X3dStatus x3d_mac_import_surface(void *ctx, const X3dAllocator *alloc,
                                        const X3dExternalSurfaceDesc *desc,
                                        XglUint *out_gl_tex, bool *out_owned_gl_tex,
                                        void **out_surface, uint32_t *out_stride,
                                        uint8_t **out_initial_pixels, size_t *out_initial_bytes,
                                        uint32_t *out_w, uint32_t *out_h, X3dTextureFormat *out_fmt)
{
    X3dMacGlHost *h = (X3dMacGlHost *)ctx;
    if (!h || !h->has_iosurface || !desc || desc->kind != X3D_EXT_SURFACE_IOSURFACE || !desc->handle) {
        return X3D_ERR_UNSUPPORTED;
    }
    void *surf = desc->handle;
    uint32_t w = desc->width ? desc->width : (uint32_t)h->IOSurfaceGetWidth(surf);
    uint32_t hp = desc->height ? desc->height : (uint32_t)h->IOSurfaceGetHeight(surf);
    X3dTextureFormat fmt = (desc->format != X3D_FMT_UNDEFINED)
                               ? desc->format : x3d_mac_fourcc_to_fmt(h->IOSurfaceGetPixelFormat(surf));
    uint32_t bpp = x3d_format_bytes_per_pixel(fmt);
    if (!w || !hp || !bpp) return X3D_ERR_INVALID_ARG;

    size_t tight_bytes = (size_t)w * (size_t)hp * bpp;
    uint8_t *px = (uint8_t *)x3d_alloc(alloc, tight_bytes);
    if (!px) return X3D_ERR_NOMEM;
    x3d_mac_read_iosurface(h, surf, 0u, 0u, w, hp, bpp, px, w * bpp);

    (void)h->CFRetain(surf);
    *out_gl_tex = 0u;
    *out_owned_gl_tex = true;
    *out_surface = surf;
    *out_stride = desc->stride_bytes ? desc->stride_bytes : (uint32_t)h->IOSurfaceGetBytesPerRow(surf);
    *out_initial_pixels = px;
    *out_initial_bytes = tight_bytes;
    *out_w = w;
    *out_h = hp;
    *out_fmt = fmt;
    return X3D_OK;
}

static void x3d_mac_release_surface(void *ctx, void *surface)
{
    X3dMacGlHost *h = (X3dMacGlHost *)ctx;
    if (h && surface && h->CFRelease) {
        h->CFRelease(surface);
    }
}

static void x3d_mac_probe_iosurface(X3dMacGlHost *h)
{
    h->ios_lib = dlopen("/System/Library/Frameworks/IOSurface.framework/IOSurface", RTLD_LAZY | RTLD_LOCAL);
    h->cf_lib  = dlopen("/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation", RTLD_LAZY | RTLD_LOCAL);
    if (!h->ios_lib || !h->cf_lib) return;

#define XMAC_SYM(lib, fn) do { \
    void *s = dlsym(lib, #fn); \
    if (!s) return; \
    memcpy(&h->fn, &s, sizeof(s)); \
} while (0)
    XMAC_SYM(h->ios_lib, IOSurfaceCreate);
    XMAC_SYM(h->ios_lib, IOSurfaceLock);
    XMAC_SYM(h->ios_lib, IOSurfaceUnlock);
    XMAC_SYM(h->ios_lib, IOSurfaceGetBaseAddress);
    XMAC_SYM(h->ios_lib, IOSurfaceGetBytesPerRow);
    XMAC_SYM(h->ios_lib, IOSurfaceGetWidth);
    XMAC_SYM(h->ios_lib, IOSurfaceGetHeight);
    XMAC_SYM(h->ios_lib, IOSurfaceGetPixelFormat);
    XMAC_SYM(h->cf_lib, CFNumberCreate);
    XMAC_SYM(h->cf_lib, CFDictionaryCreate);
    XMAC_SYM(h->cf_lib, CFRetain);
    XMAC_SYM(h->cf_lib, CFRelease);
#undef XMAC_SYM

    h->cf_key_cb = dlsym(h->cf_lib, "kCFTypeDictionaryKeyCallBacks");
    h->cf_val_cb = dlsym(h->cf_lib, "kCFTypeDictionaryValueCallBacks");
    const void * const *kw   = (const void * const *)dlsym(h->ios_lib, "kIOSurfaceWidth");
    const void * const *kh   = (const void * const *)dlsym(h->ios_lib, "kIOSurfaceHeight");
    const void * const *kbpe = (const void * const *)dlsym(h->ios_lib, "kIOSurfaceBytesPerElement");
    const void * const *kbpr = (const void * const *)dlsym(h->ios_lib, "kIOSurfaceBytesPerRow");
    const void * const *kasz = (const void * const *)dlsym(h->ios_lib, "kIOSurfaceAllocSize");
    const void * const *kfmt = (const void * const *)dlsym(h->ios_lib, "kIOSurfacePixelFormat");
    if (!h->cf_key_cb || !h->cf_val_cb || !kw || !kh || !kbpe || !kbpr || !kasz || !kfmt) return;

    h->k_ios_w   = *kw;
    h->k_ios_h   = *kh;
    h->k_ios_bpe = *kbpe;
    h->k_ios_bpr = *kbpr;
    h->k_ios_asz = *kasz;
    h->k_ios_fmt = *kfmt;
    h->has_iosurface = true;
}

X3dStatus x3d_gl_core_device_create(const X3dDeviceConfig *cfg, X3dDevice **out_dev)
{
    if (!out_dev) return X3D_ERR_INVALID_ARG;
    *out_dev = NULL;

    X3dAllocator alloc = (cfg && cfg->allocator.alloc && cfg->allocator.free_fn)
                             ? cfg->allocator : x3d_default_allocator();
    X3dMacGlHost *h = (X3dMacGlHost *)x3d_calloc(&alloc, 1u, sizeof(X3dMacGlHost));
    if (!h) return X3D_ERR_NOMEM;

    h->gl_lib = dlopen("/System/Library/Frameworks/OpenGL.framework/OpenGL", RTLD_LAZY | RTLD_LOCAL);
    if (!h->gl_lib) {
        x3d_mac_destroy_host(h, &alloc);
        return X3D_ERR_UNSUPPORTED;
    }

#define XCGL_SYM(fn) do { \
    void *s = dlsym(h->gl_lib, #fn); \
    if (!s) { x3d_mac_destroy_host(h, &alloc); return X3D_ERR_UNSUPPORTED; } \
    memcpy(&h->fn, &s, sizeof(s)); \
} while (0)
    XCGL_SYM(CGLChoosePixelFormat);
    XCGL_SYM(CGLDestroyPixelFormat);
    XCGL_SYM(CGLCreateContext);
    XCGL_SYM(CGLDestroyContext);
    XCGL_SYM(CGLSetCurrentContext);
    XCGL_SYM(CGLGetCurrentContext);
#undef XCGL_SYM

    if (cfg && cfg->native_device) {
        h->cgl = (X3dCGLContextObj)cfg->native_device;
        h->own_cgl = false;
    } else {
        static const uint32_t profiles[2] = { X3D_CGL_OGLP_VERSION_GL4_CORE, X3D_CGL_OGLP_VERSION_3_2_CORE };
        X3dCGLPixelFormatObj pf = NULL;
        int32_t npix = 0;

        for (int pass = 0; pass < 2 && !pf; ++pass) {
            for (int pi = 0; pi < 2 && !pf; ++pi) {
                X3dCGLPixelFormatAttribute attrs[10];
                int k = 0;
                attrs[k++] = X3D_CGL_PFA_OPENGL_PROFILE;
                attrs[k++] = profiles[pi];
                attrs[k++] = X3D_CGL_PFA_COLOR_SIZE;
                attrs[k++] = 24u;
                attrs[k++] = X3D_CGL_PFA_ALPHA_SIZE;
                attrs[k++] = 8u;
                if (pass == 0) {
                    attrs[k++] = X3D_CGL_PFA_ACCELERATED;
                    attrs[k++] = X3D_CGL_PFA_ALLOW_OFFLINE_RENDERER;
                }
                attrs[k++] = 0u;
                if (h->CGLChoosePixelFormat(attrs, &pf, &npix) != X3D_CGL_NO_ERROR) {
                    pf = NULL;
                }
            }
        }
        if (!pf) {
            x3d_mac_destroy_host(h, &alloc);
            return X3D_ERR_UNSUPPORTED;
        }
        X3dCGLError cerr = h->CGLCreateContext(pf, NULL, &h->cgl);
        (void)h->CGLDestroyPixelFormat(pf);
        if (cerr != X3D_CGL_NO_ERROR || !h->cgl) {
            x3d_mac_destroy_host(h, &alloc);
            return X3D_ERR_BACKEND;
        }
        h->own_cgl = true;
    }

    x3d_mac_probe_iosurface(h);

    XglHostHooks hooks;
    memset(&hooks, 0, sizeof(hooks));
    hooks.host_ctx = h;
    hooks.is_gles = false;
    hooks.has_bgra = true;
    hooks.supports_iosurface = h->has_iosurface;
    hooks.supports_dmabuf = false;
    hooks.make_current = x3d_mac_make_current;
    hooks.destroy_host = x3d_mac_destroy_host;
    if (h->has_iosurface) {
        hooks.create_shareable_surface = x3d_mac_create_iosurface;
        hooks.write_shareable_surface  = x3d_mac_write_iosurface;
        hooks.read_shareable_surface   = x3d_mac_read_iosurface;
        hooks.export_surface           = x3d_mac_export_surface;
        hooks.import_surface           = x3d_mac_import_surface;
        hooks.release_surface          = x3d_mac_release_surface;
    }

    return x3d_gl_common_init_device(X3D_BACKEND_GL, &alloc,
                                     cfg && cfg->enable_validation,
                                     x3d_mac_get_proc, h, &hooks, out_dev);
}

#elif !defined(_WIN32)
#include <dlfcn.h>
#include <fcntl.h>
#include <unistd.h>

#define X3D_GL_EGL_DEFAULT_DISPLAY          ((void *)0)
#define X3D_GL_EGL_NO_DISPLAY               ((void *)0)
#define X3D_GL_EGL_NO_CONTEXT               ((void *)0)
#define X3D_GL_EGL_NO_SURFACE               ((void *)0)
#define X3D_GL_EGL_NONE                     0x3038
#define X3D_GL_EGL_SURFACE_TYPE             0x3033
#define X3D_GL_EGL_PBUFFER_BIT              0x0001
#define X3D_GL_EGL_RENDERABLE_TYPE          0x3040
#define X3D_GL_EGL_OPENGL_BIT               0x0008
#define X3D_GL_EGL_OPENGL_API               0x30A2
#define X3D_GL_EGL_CONTEXT_MAJOR_VERSION    0x3098
#define X3D_GL_EGL_CONTEXT_MINOR_VERSION    0x30FB
#define X3D_GL_EGL_CONTEXT_PROFILE_MASK     0x30FD
#define X3D_GL_EGL_CORE_PROFILE_BIT         0x0001
#define X3D_GL_EGL_WIDTH                    0x3057
#define X3D_GL_EGL_HEIGHT                   0x3056
#define X3D_GL_EGL_EXTENSIONS               0x3055
#define X3D_GL_EGL_PLATFORM_GBM_KHR         0x31D7u
#define X3D_GL_EGL_PLATFORM_WAYLAND_KHR     0x31D8u
#define X3D_GL_EGL_PLATFORM_DEVICE_EXT      0x313Fu
#define X3D_GL_EGL_PLATFORM_SURFACELESS     0x31DDu

typedef struct {
    void *lib_gl;
    void *lib_egl;
    void *lib_gbm;
    void *gbm_dev;
    int   drm_fd;
    void (*gbm_device_destroy)(void *);

    void    *(*eglGetDisplay)(void *);
    void    *(*eglGetPlatformDisplay)(uint32_t, void *, const intptr_t *);
    void    *(*eglGetPlatformDisplayEXT)(uint32_t, void *, const int32_t *);
    uint32_t (*eglQueryDevicesEXT)(int32_t, void **, int32_t *);
    uint32_t (*eglInitialize)(void *, int32_t *, int32_t *);
    uint32_t (*eglTerminate)(void *);
    uint32_t (*eglBindAPI)(uint32_t);
    uint32_t (*eglChooseConfig)(void *, const int32_t *, void **, int32_t, int32_t *);
    void    *(*eglCreateContext)(void *, void *, void *, const int32_t *);
    uint32_t (*eglDestroyContext)(void *, void *);
    void    *(*eglCreatePbufferSurface)(void *, void *, const int32_t *);
    uint32_t (*eglDestroySurface)(void *, void *);
    uint32_t (*eglMakeCurrent)(void *, void *, void *, void *);
    void    *(*eglGetCurrentContext)(void);
    const char *(*eglQueryString)(void *, int32_t);
    void    *(*eglGetProcAddress)(const char *);

    void *egl_dpy;
    void *egl_ctx;
    void *egl_surf;
    bool  use_egl;
    bool  own_dpy;
    bool  own_ctx;
    bool  own_surf;
} X3dPosixGlHost;

static void *x3d_posix_get_proc(void *lctx, const char *name)
{
    X3dPosixGlHost *h = (X3dPosixGlHost *)lctx;
    if (!h || !name) return NULL;
    void *sym = NULL;
    if (h->eglGetProcAddress) sym = h->eglGetProcAddress(name);
    if (!sym && h->lib_gl) sym = dlsym(h->lib_gl, name);
    return sym;
}

static bool x3d_posix_make_current(void *ctx)
{
    X3dPosixGlHost *h = (X3dPosixGlHost *)ctx;
    if (!h) return false;
    if (!h->use_egl) return true;
    return h->egl_dpy && h->egl_ctx && h->eglMakeCurrent &&
           h->eglMakeCurrent(h->egl_dpy, h->egl_surf, h->egl_surf, h->egl_ctx) != 0u;
}

static void x3d_posix_destroy_host(void *ctx, const X3dAllocator *alloc)
{
    X3dPosixGlHost *h = (X3dPosixGlHost *)ctx;
    if (!h) return;
    if (h->use_egl && h->egl_dpy) {
        if (h->eglMakeCurrent) {
            (void)h->eglMakeCurrent(h->egl_dpy, X3D_GL_EGL_NO_SURFACE, X3D_GL_EGL_NO_SURFACE, X3D_GL_EGL_NO_CONTEXT);
        }
        if (h->own_surf && h->egl_surf && h->eglDestroySurface) (void)h->eglDestroySurface(h->egl_dpy, h->egl_surf);
        if (h->own_ctx && h->egl_ctx && h->eglDestroyContext) (void)h->eglDestroyContext(h->egl_dpy, h->egl_ctx);
        if (h->own_dpy && h->eglTerminate) (void)h->eglTerminate(h->egl_dpy);
    }
    if (h->gbm_dev && h->gbm_device_destroy) h->gbm_device_destroy(h->gbm_dev);
    if (h->drm_fd >= 0) close(h->drm_fd);
    if (h->lib_gbm) dlclose(h->lib_gbm);
    if (h->lib_gl) dlclose(h->lib_gl);
    if (h->lib_egl) dlclose(h->lib_egl);
    x3d_free(alloc, h, sizeof(X3dPosixGlHost));
}

static void *x3d_posix_try_egl_platform(X3dPosixGlHost *h, uint32_t platform, void *native_dpy)
{
    void *dpy = X3D_GL_EGL_NO_DISPLAY;
    if (h->eglGetPlatformDisplay) dpy = h->eglGetPlatformDisplay(platform, native_dpy, NULL);
    if (dpy == X3D_GL_EGL_NO_DISPLAY && h->eglGetPlatformDisplayEXT) {
        dpy = h->eglGetPlatformDisplayEXT(platform, native_dpy, NULL);
    }
    int32_t maj = 0, min = 0;
    if (dpy != X3D_GL_EGL_NO_DISPLAY && h->eglInitialize(dpy, &maj, &min)) return dpy;
    return X3D_GL_EGL_NO_DISPLAY;
}

static bool x3d_posix_open_egl_display_no_x11(X3dPosixGlHost *h, const X3dDeviceConfig *cfg)
{
    int32_t maj = 0, min = 0;
    if (cfg && cfg->native_display) {
        void *dpy = h->eglGetDisplay(cfg->native_display);
        if (dpy != X3D_GL_EGL_NO_DISPLAY && h->eglInitialize(dpy, &maj, &min)) {
            h->egl_dpy = dpy;
            h->own_dpy = false;
            return true;
        }
        dpy = x3d_posix_try_egl_platform(h, X3D_GL_EGL_PLATFORM_WAYLAND_KHR, cfg->native_display);
        if (dpy == X3D_GL_EGL_NO_DISPLAY) {
            dpy = x3d_posix_try_egl_platform(h, X3D_GL_EGL_PLATFORM_GBM_KHR, cfg->native_display);
        }
        if (dpy != X3D_GL_EGL_NO_DISPLAY) {
            h->egl_dpy = dpy;
            h->own_dpy = false;
            return true;
        }
        return false;
    }

    const char *cexts = h->eglQueryString(X3D_GL_EGL_NO_DISPLAY, X3D_GL_EGL_EXTENSIONS);

    if (!cexts || strstr(cexts, "EGL_MESA_platform_surfaceless") != NULL) {
        void *dpy = x3d_posix_try_egl_platform(h, X3D_GL_EGL_PLATFORM_SURFACELESS, NULL);
        if (dpy != X3D_GL_EGL_NO_DISPLAY) {
            h->egl_dpy = dpy;
            h->own_dpy = true;
            return true;
        }
    }

    if (!cexts || strstr(cexts, "platform_gbm") != NULL) {
        void *lgbm = dlopen("libgbm.so.1", RTLD_LAZY | RTLD_LOCAL);
        if (!lgbm) lgbm = dlopen("libgbm.so", RTLD_LAZY | RTLD_LOCAL);
        if (lgbm) {
            void *(*create_dev)(int) = NULL;
            void (*destroy_dev)(void *) = NULL;
            void *s_cr = dlsym(lgbm, "gbm_create_device");
            void *s_ds = dlsym(lgbm, "gbm_device_destroy");
            if (s_cr) memcpy(&create_dev, &s_cr, sizeof(s_cr));
            if (s_ds) memcpy(&destroy_dev, &s_ds, sizeof(s_ds));
            if (create_dev && destroy_dev) {
                char path[32];
                for (int pass = 0; pass < 2; ++pass) {
                    int base = (pass == 0) ? 128 : 0;
                    for (int idx = 0; idx < 8; ++idx) {
                        if (pass == 0) snprintf(path, sizeof(path), "/dev/dri/renderD%d", base + idx);
                        else           snprintf(path, sizeof(path), "/dev/dri/card%d", idx);
                        int fd = open(path, O_RDWR | O_CLOEXEC);
                        if (fd < 0) continue;
                        void *gdev = create_dev(fd);
                        if (gdev) {
                            void *dpy = x3d_posix_try_egl_platform(h, X3D_GL_EGL_PLATFORM_GBM_KHR, gdev);
                            if (dpy != X3D_GL_EGL_NO_DISPLAY) {
                                h->lib_gbm = lgbm;
                                h->gbm_dev = gdev;
                                h->drm_fd = fd;
                                h->gbm_device_destroy = destroy_dev;
                                h->egl_dpy = dpy;
                                h->own_dpy = true;
                                return true;
                            }
                            destroy_dev(gdev);
                        }
                        close(fd);
                    }
                }
            }
            dlclose(lgbm);
        }
    }

    if (h->eglQueryDevicesEXT && (!cexts || strstr(cexts, "EGL_EXT_platform_device") != NULL)) {
        void *devs[8];
        int32_t ndevs = 0;
        if (h->eglQueryDevicesEXT(8, devs, &ndevs) && ndevs > 0) {
            for (int32_t i = 0; i < ndevs && i < 8; ++i) {
                void *dpy = x3d_posix_try_egl_platform(h, X3D_GL_EGL_PLATFORM_DEVICE_EXT, devs[i]);
                if (dpy != X3D_GL_EGL_NO_DISPLAY) {
                    h->egl_dpy = dpy;
                    h->own_dpy = true;
                    return true;
                }
            }
        }
    }

    void *dpy = h->eglGetDisplay(X3D_GL_EGL_DEFAULT_DISPLAY);
    if (dpy != X3D_GL_EGL_NO_DISPLAY && h->eglInitialize(dpy, &maj, &min)) {
        h->egl_dpy = dpy;
        h->own_dpy = true;
        return true;
    }
    return false;
}

static bool x3d_posix_init_egl_gl_core(X3dPosixGlHost *h, const X3dDeviceConfig *cfg)
{
    h->lib_egl = dlopen("libEGL.so.1", RTLD_LAZY | RTLD_LOCAL);
    if (!h->lib_egl) h->lib_egl = dlopen("libEGL.so", RTLD_LAZY | RTLD_LOCAL);
    if (!h->lib_egl) return false;

    h->lib_gl = dlopen("libOpenGL.so.0", RTLD_LAZY | RTLD_LOCAL);
    if (!h->lib_gl) h->lib_gl = dlopen("libGL.so.1", RTLD_LAZY | RTLD_LOCAL);
    if (!h->lib_gl) h->lib_gl = dlopen("libGL.so", RTLD_LAZY | RTLD_LOCAL);
    if (!h->lib_gl) return false;

#define XPEL(fn) do { \
    void *s = dlsym(h->lib_egl, #fn); \
    if (!s) return false; \
    memcpy(&h->fn, &s, sizeof(s)); \
} while (0)
    XPEL(eglGetDisplay); XPEL(eglInitialize); XPEL(eglTerminate); XPEL(eglBindAPI);
    XPEL(eglChooseConfig); XPEL(eglCreateContext); XPEL(eglDestroyContext);
    XPEL(eglCreatePbufferSurface); XPEL(eglDestroySurface);
    XPEL(eglMakeCurrent); XPEL(eglGetCurrentContext);
    XPEL(eglQueryString); XPEL(eglGetProcAddress);
#undef XPEL

    void *gpd = dlsym(h->lib_egl, "eglGetPlatformDisplay");
    if (!gpd) gpd = h->eglGetProcAddress("eglGetPlatformDisplay");
    if (gpd) memcpy(&h->eglGetPlatformDisplay, &gpd, sizeof(gpd));

    void *gpde = h->eglGetProcAddress("eglGetPlatformDisplayEXT");
    if (gpde) memcpy(&h->eglGetPlatformDisplayEXT, &gpde, sizeof(gpde));

    void *qdev = h->eglGetProcAddress("eglQueryDevicesEXT");
    if (qdev) memcpy(&h->eglQueryDevicesEXT, &qdev, sizeof(qdev));

    /* Reuse host-current EGL desktop OpenGL context if already active */
    if (!cfg || (!cfg->native_device && !cfg->native_display)) {
        if (h->eglGetCurrentContext && h->eglGetCurrentContext() != X3D_GL_EGL_NO_CONTEXT) {
            return true;
        }
    }

    if (!x3d_posix_open_egl_display_no_x11(h, cfg)) return false;
    if (!h->eglBindAPI(X3D_GL_EGL_OPENGL_API)) return false;

    const char *exts = h->eglQueryString(h->egl_dpy, X3D_GL_EGL_EXTENSIONS);
    bool surfaceless = (exts && strstr(exts, "EGL_KHR_surfaceless_context") != NULL);

    void *ecfg = NULL;
    int32_t ncfg = 0;
    int32_t cattrs[] = {
        X3D_GL_EGL_SURFACE_TYPE, surfaceless ? 0 : X3D_GL_EGL_PBUFFER_BIT,
        X3D_GL_EGL_RENDERABLE_TYPE, X3D_GL_EGL_OPENGL_BIT,
        X3D_GL_EGL_NONE
    };
    if (!h->eglChooseConfig(h->egl_dpy, cattrs, &ecfg, 1, &ncfg) || ncfg == 0) return false;

    static const int32_t vers[3][2] = { {4, 5}, {4, 3}, {3, 3} };
    for (int i = 0; i < 3 && !h->egl_ctx; ++i) {
        int32_t ctx_attrs[] = {
            X3D_GL_EGL_CONTEXT_MAJOR_VERSION, vers[i][0],
            X3D_GL_EGL_CONTEXT_MINOR_VERSION, vers[i][1],
            X3D_GL_EGL_CONTEXT_PROFILE_MASK,  X3D_GL_EGL_CORE_PROFILE_BIT,
            X3D_GL_EGL_NONE
        };
        h->egl_ctx = h->eglCreateContext(h->egl_dpy, ecfg, X3D_GL_EGL_NO_CONTEXT, ctx_attrs);
    }
    if (!h->egl_ctx) return false;
    h->own_ctx = true;

    if (!surfaceless) {
        int32_t pb[] = { X3D_GL_EGL_WIDTH, 16, X3D_GL_EGL_HEIGHT, 16, X3D_GL_EGL_NONE };
        h->egl_surf = h->eglCreatePbufferSurface(h->egl_dpy, ecfg, pb);
        if (!h->egl_surf) return false;
        h->own_surf = true;
    }
    h->use_egl = true;
    return true;
}

X3dStatus x3d_gl_core_device_create(const X3dDeviceConfig *cfg, X3dDevice **out_dev)
{
    if (!out_dev) return X3D_ERR_INVALID_ARG;
    *out_dev = NULL;

    X3dAllocator alloc = (cfg && cfg->allocator.alloc && cfg->allocator.free_fn)
                             ? cfg->allocator : x3d_default_allocator();
    X3dPosixGlHost *h = (X3dPosixGlHost *)x3d_calloc(&alloc, 1u, sizeof(X3dPosixGlHost));
    if (!h) return X3D_ERR_NOMEM;
    h->drm_fd = -1;

    if (!x3d_posix_init_egl_gl_core(h, cfg)) {
        x3d_posix_destroy_host(h, &alloc);
        return X3D_ERR_UNSUPPORTED;
    }

    XglHostHooks hooks;
    memset(&hooks, 0, sizeof(hooks));
    hooks.host_ctx = h;
    hooks.is_gles = false;
    hooks.has_bgra = true;
    hooks.make_current = x3d_posix_make_current;
    hooks.destroy_host = x3d_posix_destroy_host;

    return x3d_gl_common_init_device(X3D_BACKEND_GL, &alloc,
                                     cfg && cfg->enable_validation,
                                     x3d_posix_get_proc, h, &hooks, out_dev);
}

#else
X3dStatus x3d_gl_core_device_create(const X3dDeviceConfig *cfg, X3dDevice **out_dev)
{
    (void)cfg;
    if (!out_dev) return X3D_ERR_INVALID_ARG;
    *out_dev = NULL;
    return X3D_ERR_UNSUPPORTED;
}
#endif
