/* xuper3d | Zero-SDK Dynamic EGL + OpenGL ES 3.0/3.1+ Native RHI Backend | 2026-12-31
 * Dynamically loads libEGL.so.1 + libGLESv2.so.2 with headless surfaceless/pbuffer
 * context creation and EGL_EXT_image_dma_buf_import zero-copy DMA-BUF import.
 * @link: https://shezw.com | @author: shezw | @email: hello@shezw.com */

#include "../gl/x3d_gl_rhi_common.inc"

#if !defined(_WIN32)
#include <dlfcn.h>

typedef void    *X3dEGLDisplay;
typedef void    *X3dEGLContext;
typedef void    *X3dEGLSurface;
typedef void    *X3dEGLConfig;
typedef void    *X3dEGLImage;
typedef int32_t  X3dEGLint;
typedef uint32_t X3dEGLBoolean;
typedef uint32_t X3dEGLenum;

#define X3D_EGL_DEFAULT_DISPLAY             ((void *)0)
#define X3D_EGL_NO_DISPLAY                  ((void *)0)
#define X3D_EGL_NO_CONTEXT                  ((void *)0)
#define X3D_EGL_NO_SURFACE                  ((void *)0)
#define X3D_EGL_NO_IMAGE                    ((void *)0)
#define X3D_EGL_NONE                        0x3038
#define X3D_EGL_SURFACE_TYPE                0x3033
#define X3D_EGL_PBUFFER_BIT                 0x0001
#define X3D_EGL_WINDOW_BIT                  0x0004
#define X3D_EGL_RED_SIZE                    0x3024
#define X3D_EGL_GREEN_SIZE                  0x3023
#define X3D_EGL_BLUE_SIZE                   0x3022
#define X3D_EGL_ALPHA_SIZE                  0x3021
#define X3D_EGL_RENDERABLE_TYPE             0x3040
#define X3D_EGL_OPENGL_ES3_BIT              0x0040
#define X3D_EGL_OPENGL_ES_API               0x30A0
#define X3D_EGL_CONTEXT_CLIENT_VERSION      0x3098
#define X3D_EGL_WIDTH                       0x3057
#define X3D_EGL_HEIGHT                      0x3056
#define X3D_EGL_EXTENSIONS                  0x3055
#define X3D_EGL_LINUX_DMA_BUF_EXT           0x3270
#define X3D_EGL_LINUX_DRM_FOURCC_EXT        0x3271
#define X3D_EGL_DMA_BUF_PLANE0_FD_EXT       0x3272
#define X3D_EGL_DMA_BUF_PLANE0_OFFSET_EXT   0x3273
#define X3D_EGL_DMA_BUF_PLANE0_PITCH_EXT    0x3274

#define X3D_DRM_FORMAT_ARGB8888             0x34325241u /* 'AR24' little-endian BGRA8 */
#define X3D_DRM_FORMAT_ABGR8888             0x34324241u /* 'AB24' little-endian RGBA8 */
#define X3D_DRM_FORMAT_R8                   0x20203852u /* 'R8  ' */
#define X3D_DRM_FORMAT_GR88                 0x38385247u /* 'GR88' */

typedef struct {
    void *lib_egl;
    void *lib_gles;

    X3dEGLDisplay (*eglGetDisplay)(void *native_display);
    X3dEGLBoolean (*eglInitialize)(X3dEGLDisplay, X3dEGLint *, X3dEGLint *);
    X3dEGLBoolean (*eglTerminate)(X3dEGLDisplay);
    X3dEGLBoolean (*eglBindAPI)(X3dEGLenum);
    X3dEGLBoolean (*eglChooseConfig)(X3dEGLDisplay, const X3dEGLint *, X3dEGLConfig *, X3dEGLint, X3dEGLint *);
    X3dEGLContext (*eglCreateContext)(X3dEGLDisplay, X3dEGLConfig, X3dEGLContext, const X3dEGLint *);
    X3dEGLBoolean (*eglDestroyContext)(X3dEGLDisplay, X3dEGLContext);
    X3dEGLSurface (*eglCreatePbufferSurface)(X3dEGLDisplay, X3dEGLConfig, const X3dEGLint *);
    X3dEGLSurface (*eglCreateWindowSurface)(X3dEGLDisplay, X3dEGLConfig, void *, const X3dEGLint *);
    X3dEGLBoolean (*eglDestroySurface)(X3dEGLDisplay, X3dEGLSurface);
    X3dEGLBoolean (*eglMakeCurrent)(X3dEGLDisplay, X3dEGLSurface, X3dEGLSurface, X3dEGLContext);
    const char   *(*eglQueryString)(X3dEGLDisplay, X3dEGLint);
    void         *(*eglGetProcAddress)(const char *);

    X3dEGLImage   (*eglCreateImageKHR)(X3dEGLDisplay, X3dEGLContext, X3dEGLenum, void *, const X3dEGLint *);
    X3dEGLBoolean (*eglDestroyImageKHR)(X3dEGLDisplay, X3dEGLImage);
    void          (*glEGLImageTargetTexture2DOES)(XglEnum target, X3dEGLImage image);
    void          (*glGenTextures)(XglSizei, XglUint *);
    void          (*glBindTexture)(XglEnum, XglUint);
    void          (*glTexParameteri)(XglEnum, XglEnum, XglInt);

    X3dEGLDisplay display;
    X3dEGLContext context;
    X3dEGLSurface surface;
    bool          own_display;
    bool          own_context;
    bool          own_surface;
    bool          has_dmabuf_ext;
} X3dEglHost;

static void *x3d_egl_get_proc(void *lctx, const char *name)
{
    X3dEglHost *h = (X3dEglHost *)lctx;
    if (!h || !name) return NULL;
    void *sym = NULL;
    if (h->lib_gles) sym = dlsym(h->lib_gles, name);
    if (!sym && h->eglGetProcAddress) sym = h->eglGetProcAddress(name);
    return sym;
}

static bool x3d_egl_make_current(void *ctx)
{
    X3dEglHost *h = (X3dEglHost *)ctx;
    if (!h || !h->display || !h->context || !h->eglMakeCurrent) return false;
    return h->eglMakeCurrent(h->display, h->surface, h->surface, h->context) != 0u;
}

static void x3d_egl_destroy_host(void *ctx, const X3dAllocator *alloc)
{
    X3dEglHost *h = (X3dEglHost *)ctx;
    if (!h) return;
    if (h->display && h->eglMakeCurrent) {
        (void)h->eglMakeCurrent(h->display, X3D_EGL_NO_SURFACE, X3D_EGL_NO_SURFACE, X3D_EGL_NO_CONTEXT);
    }
    if (h->own_surface && h->surface && h->eglDestroySurface) {
        (void)h->eglDestroySurface(h->display, h->surface);
    }
    if (h->own_context && h->context && h->eglDestroyContext) {
        (void)h->eglDestroyContext(h->display, h->context);
    }
    if (h->own_display && h->display && h->eglTerminate) {
        (void)h->eglTerminate(h->display);
    }
    if (h->lib_gles) dlclose(h->lib_gles);
    if (h->lib_egl) dlclose(h->lib_egl);
    x3d_free(alloc, h, sizeof(X3dEglHost));
}

static uint32_t x3d_egl_default_fourcc(X3dTextureFormat fmt)
{
    switch (fmt) {
        case X3D_FMT_RGBA8_UNORM:
        case X3D_FMT_RGBA8_UNORM_SRGB: return X3D_DRM_FORMAT_ABGR8888;
        case X3D_FMT_R8_UNORM:         return X3D_DRM_FORMAT_R8;
        case X3D_FMT_RG8_UNORM:        return X3D_DRM_FORMAT_GR88;
        default:                       return X3D_DRM_FORMAT_ARGB8888;
    }
}

static X3dStatus x3d_egl_import_surface(void *ctx, const X3dAllocator *alloc,
                                        const X3dExternalSurfaceDesc *desc,
                                        XglUint *out_gl_tex, bool *out_owned_gl_tex,
                                        void **out_surface, uint32_t *out_stride,
                                        uint8_t **out_initial_pixels, size_t *out_initial_bytes,
                                        uint32_t *out_w, uint32_t *out_h, X3dTextureFormat *out_fmt)
{
    (void)alloc;
    X3dEglHost *h = (X3dEglHost *)ctx;
    if (!h || !desc || desc->kind != X3D_EXT_SURFACE_DMABUF_FD) return X3D_ERR_UNSUPPORTED;
    if (!h->has_dmabuf_ext || !h->eglCreateImageKHR || !h->glEGLImageTargetTexture2DOES ||
        !h->glGenTextures || !h->glBindTexture) {
        return X3D_ERR_UNSUPPORTED;
    }
    if (!desc->width || !desc->height) return X3D_ERR_INVALID_ARG;

    X3dTextureFormat fmt = (desc->format != X3D_FMT_UNDEFINED) ? desc->format : X3D_FMT_BGRA8_UNORM;
    uint32_t bpp = x3d_format_bytes_per_pixel(fmt);
    if (!bpp) bpp = 4u;
    uint32_t pitch = desc->stride_bytes ? desc->stride_bytes : (desc->width * bpp);
    uint32_t fourcc = desc->drm_fourcc ? desc->drm_fourcc : x3d_egl_default_fourcc(fmt);
    int fd = (int)(intptr_t)desc->handle;

    X3dEGLint attrs[] = {
        X3D_EGL_WIDTH, (X3dEGLint)desc->width,
        X3D_EGL_HEIGHT, (X3dEGLint)desc->height,
        X3D_EGL_LINUX_DRM_FOURCC_EXT, (X3dEGLint)fourcc,
        X3D_EGL_DMA_BUF_PLANE0_FD_EXT, (X3dEGLint)fd,
        X3D_EGL_DMA_BUF_PLANE0_OFFSET_EXT, 0,
        X3D_EGL_DMA_BUF_PLANE0_PITCH_EXT, (X3dEGLint)pitch,
        X3D_EGL_NONE
    };
    X3dEGLImage img = h->eglCreateImageKHR(h->display, X3D_EGL_NO_CONTEXT,
                                           X3D_EGL_LINUX_DMA_BUF_EXT, NULL, attrs);
    if (img == X3D_EGL_NO_IMAGE) return X3D_ERR_BACKEND;

    XglUint tid = 0u;
    h->glGenTextures(1, &tid);
    if (!tid) {
        if (h->eglDestroyImageKHR) (void)h->eglDestroyImageKHR(h->display, img);
        return X3D_ERR_BACKEND;
    }
    h->glBindTexture(XGL_TEXTURE_2D, tid);
    if (h->glTexParameteri) {
        h->glTexParameteri(XGL_TEXTURE_2D, XGL_TEXTURE_MIN_FILTER, (XglInt)XGL_LINEAR);
        h->glTexParameteri(XGL_TEXTURE_2D, XGL_TEXTURE_MAG_FILTER, (XglInt)XGL_LINEAR);
        h->glTexParameteri(XGL_TEXTURE_2D, XGL_TEXTURE_WRAP_S, (XglInt)XGL_CLAMP_TO_EDGE);
        h->glTexParameteri(XGL_TEXTURE_2D, XGL_TEXTURE_WRAP_T, (XglInt)XGL_CLAMP_TO_EDGE);
    }
    h->glEGLImageTargetTexture2DOES(XGL_TEXTURE_2D, img);
    h->glBindTexture(XGL_TEXTURE_2D, 0u);

    *out_gl_tex = tid;
    *out_owned_gl_tex = true;
    *out_surface = img;
    *out_stride = pitch;
    *out_initial_pixels = NULL;
    *out_initial_bytes = 0u;
    *out_w = desc->width;
    *out_h = desc->height;
    *out_fmt = fmt;
    return X3D_OK;
}

static void x3d_egl_release_surface(void *ctx, void *surface)
{
    X3dEglHost *h = (X3dEglHost *)ctx;
    if (h && surface && h->eglDestroyImageKHR) {
        (void)h->eglDestroyImageKHR(h->display, (X3dEGLImage)surface);
    }
}

static bool x3d_egl_load_symbols(X3dEglHost *h)
{
#define XEL(fn) do { \
    void *s = dlsym(h->lib_egl, #fn); \
    if (!s) return false; \
    memcpy(&h->fn, &s, sizeof(s)); \
} while (0)
    XEL(eglGetDisplay); XEL(eglInitialize); XEL(eglTerminate); XEL(eglBindAPI);
    XEL(eglChooseConfig); XEL(eglCreateContext); XEL(eglDestroyContext);
    XEL(eglCreatePbufferSurface); XEL(eglCreateWindowSurface); XEL(eglDestroySurface);
    XEL(eglMakeCurrent); XEL(eglQueryString); XEL(eglGetProcAddress);
#undef XEL

    void *ci = h->eglGetProcAddress("eglCreateImageKHR");
    void *di = h->eglGetProcAddress("eglDestroyImageKHR");
    void *ti = h->eglGetProcAddress("glEGLImageTargetTexture2DOES");
    if (!ti) ti = x3d_egl_get_proc(h, "glEGLImageTargetTexture2DOES");
    if (ci) memcpy(&h->eglCreateImageKHR, &ci, sizeof(ci));
    if (di) memcpy(&h->eglDestroyImageKHR, &di, sizeof(di));
    if (ti) memcpy(&h->glEGLImageTargetTexture2DOES, &ti, sizeof(ti));

    void *gt = x3d_egl_get_proc(h, "glGenTextures");
    void *bt = x3d_egl_get_proc(h, "glBindTexture");
    void *tp = x3d_egl_get_proc(h, "glTexParameteri");
    if (gt) memcpy(&h->glGenTextures, &gt, sizeof(gt));
    if (bt) memcpy(&h->glBindTexture, &bt, sizeof(bt));
    if (tp) memcpy(&h->glTexParameteri, &tp, sizeof(tp));
    return true;
}

X3dStatus x3d_gles_device_create(const X3dDeviceConfig *cfg, X3dDevice **out_dev)
{
    if (!out_dev) return X3D_ERR_INVALID_ARG;
    *out_dev = NULL;

    X3dAllocator alloc = (cfg && cfg->allocator.alloc && cfg->allocator.free_fn)
                             ? cfg->allocator : x3d_default_allocator();
    X3dEglHost *h = (X3dEglHost *)x3d_calloc(&alloc, 1u, sizeof(X3dEglHost));
    if (!h) return X3D_ERR_NOMEM;

    h->lib_egl = dlopen("libEGL.so.1", RTLD_LAZY | RTLD_LOCAL);
    if (!h->lib_egl) h->lib_egl = dlopen("libEGL.so", RTLD_LAZY | RTLD_LOCAL);
    if (!h->lib_egl) h->lib_egl = dlopen("libEGL.dylib", RTLD_LAZY | RTLD_LOCAL);

    h->lib_gles = dlopen("libGLESv2.so.2", RTLD_LAZY | RTLD_LOCAL);
    if (!h->lib_gles) h->lib_gles = dlopen("libGLESv2.so", RTLD_LAZY | RTLD_LOCAL);
    if (!h->lib_gles) h->lib_gles = dlopen("libGLESv2.dylib", RTLD_LAZY | RTLD_LOCAL);

    if (!h->lib_egl || !h->lib_gles || !x3d_egl_load_symbols(h)) {
        x3d_egl_destroy_host(h, &alloc);
        return X3D_ERR_UNSUPPORTED;
    }

    h->display = h->eglGetDisplay((cfg && cfg->native_display) ? cfg->native_display : X3D_EGL_DEFAULT_DISPLAY);
    if (h->display == X3D_EGL_NO_DISPLAY) {
        x3d_egl_destroy_host(h, &alloc);
        return X3D_ERR_UNSUPPORTED;
    }
    X3dEGLint maj = 0, min = 0;
    if (!h->eglInitialize(h->display, &maj, &min)) {
        x3d_egl_destroy_host(h, &alloc);
        return X3D_ERR_BACKEND;
    }
    h->own_display = !(cfg && cfg->native_display);
    (void)h->eglBindAPI(X3D_EGL_OPENGL_ES_API);

    const char *exts = h->eglQueryString(h->display, X3D_EGL_EXTENSIONS);
    bool has_surfaceless = (exts && strstr(exts, "EGL_KHR_surfaceless_context") != NULL);
    h->has_dmabuf_ext = (exts && strstr(exts, "EGL_EXT_image_dma_buf_import") != NULL &&
                         h->eglCreateImageKHR != NULL && h->glEGLImageTargetTexture2DOES != NULL);

    if (cfg && cfg->native_device) {
        h->context = (X3dEGLContext)cfg->native_device;
        h->own_context = false;
    } else {
        X3dEGLConfig ecfg = NULL;
        X3dEGLint ncfg = 0;
        if (has_surfaceless && !(cfg && cfg->native_window)) {
            X3dEGLint sl_attrs[] = {
                X3D_EGL_RENDERABLE_TYPE, X3D_EGL_OPENGL_ES3_BIT,
                X3D_EGL_RED_SIZE, 8, X3D_EGL_GREEN_SIZE, 8, X3D_EGL_BLUE_SIZE, 8, X3D_EGL_ALPHA_SIZE, 8,
                X3D_EGL_NONE
            };
            (void)h->eglChooseConfig(h->display, sl_attrs, &ecfg, 1, &ncfg);
        }
        if (ncfg == 0) {
            X3dEGLint pb_cfg_attrs[] = {
                X3D_EGL_SURFACE_TYPE, (cfg && cfg->native_window) ? X3D_EGL_WINDOW_BIT : X3D_EGL_PBUFFER_BIT,
                X3D_EGL_RENDERABLE_TYPE, X3D_EGL_OPENGL_ES3_BIT,
                X3D_EGL_RED_SIZE, 8, X3D_EGL_GREEN_SIZE, 8, X3D_EGL_BLUE_SIZE, 8, X3D_EGL_ALPHA_SIZE, 8,
                X3D_EGL_NONE
            };
            if (!h->eglChooseConfig(h->display, pb_cfg_attrs, &ecfg, 1, &ncfg) || ncfg == 0) {
                x3d_egl_destroy_host(h, &alloc);
                return X3D_ERR_UNSUPPORTED;
            }
        }

        X3dEGLint ctx_attrs[] = { X3D_EGL_CONTEXT_CLIENT_VERSION, 3, X3D_EGL_NONE };
        h->context = h->eglCreateContext(h->display, ecfg, X3D_EGL_NO_CONTEXT, ctx_attrs);
        if (h->context == X3D_EGL_NO_CONTEXT) {
            x3d_egl_destroy_host(h, &alloc);
            return X3D_ERR_UNSUPPORTED;
        }
        h->own_context = true;

        if (cfg && cfg->native_window) {
            h->surface = h->eglCreateWindowSurface(h->display, ecfg, cfg->native_window, NULL);
            if (h->surface == X3D_EGL_NO_SURFACE) {
                x3d_egl_destroy_host(h, &alloc);
                return X3D_ERR_BACKEND;
            }
            h->own_surface = true;
        } else if (!has_surfaceless) {
            X3dEGLint pb_attrs[] = { X3D_EGL_WIDTH, 16, X3D_EGL_HEIGHT, 16, X3D_EGL_NONE };
            h->surface = h->eglCreatePbufferSurface(h->display, ecfg, pb_attrs);
            if (h->surface == X3D_EGL_NO_SURFACE) {
                x3d_egl_destroy_host(h, &alloc);
                return X3D_ERR_BACKEND;
            }
            h->own_surface = true;
        }
    }

    XglHostHooks hooks;
    memset(&hooks, 0, sizeof(hooks));
    hooks.host_ctx = h;
    hooks.is_gles = true;
    hooks.has_bgra = false;
    hooks.supports_iosurface = false;
    hooks.supports_dmabuf = h->has_dmabuf_ext;
    hooks.make_current = x3d_egl_make_current;
    hooks.destroy_host = x3d_egl_destroy_host;
    hooks.import_surface = h->has_dmabuf_ext ? x3d_egl_import_surface : NULL;
    hooks.release_surface = x3d_egl_release_surface;

    return x3d_gl_common_init_device(X3D_BACKEND_GLES, &alloc,
                                     cfg && cfg->enable_validation,
                                     x3d_egl_get_proc, h, &hooks, out_dev);
}

#else
X3dStatus x3d_gles_device_create(const X3dDeviceConfig *cfg, X3dDevice **out_dev)
{
    (void)cfg;
    if (!out_dev) return X3D_ERR_INVALID_ARG;
    *out_dev = NULL;
    return X3D_ERR_UNSUPPORTED;
}
#endif
