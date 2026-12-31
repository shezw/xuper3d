/* xuper3d | Cross-Platform Pure-C11 Windowing, Input, Screenshot & Verification Harness | 2026-12-31
 * - macOS: Pure-C11 Cocoa (<objc/runtime.h>/<objc/message.h>) + zero-copy IOSurface / CGImage CALayer
 * - Linux: Pure-C11 Wayland (xdg-shell/wl_shm), DRM/KMS (double-buffered dumb FB), and fbdev (/dev/fb0) + evdev (Zero X11!)
 * - Win32: Pure-C11 CreateWindowExW + StretchDIBits 32-bit top-down BGRA DIB + QueryPerformanceCounter
 * @link: https://github.com/shezw/xuper3d | @author: shezw | @email: hello@shezw.com */

#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif

#include "platform.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__APPLE__)
#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <IOSurface/IOSurfaceRef.h>
#include <mach/mach_time.h>
#include <objc/message.h>
#include <objc/runtime.h>
#elif defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#elif defined(__linux__)
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/time.h>
#include <linux/fb.h>
#include <linux/input.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>
#else
#include <time.h>
#endif

/* ==========================================================================
 * Monotonic High-Resolution Nanosecond Clock
 * ========================================================================== */

uint64_t x3d_plat_now_ns(void)
{
#if defined(__APPLE__)
    static mach_timebase_info_data_t tb = { 0u, 0u };
    if (tb.denom == 0u) {
        (void)mach_timebase_info(&tb);
    }
    uint64_t ticks = mach_absolute_time();
    return (ticks / tb.denom) * tb.numer + ((ticks % tb.denom) * tb.numer) / tb.denom;
#elif defined(_WIN32)
    static LARGE_INTEGER freq = { 0 };
    if (freq.QuadPart == 0) {
        (void)QueryPerformanceFrequency(&freq);
    }
    LARGE_INTEGER now;
    (void)QueryPerformanceCounter(&now);
    uint64_t q = (uint64_t)now.QuadPart;
    uint64_t f = (uint64_t)(freq.QuadPart > 0 ? freq.QuadPart : 1);
    return (q / f) * 1000000000ULL + ((q % f) * 1000000000ULL) / f;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
#endif
}

const char *x3d_plat_backend_name(X3dBackendKind kind)
{
    switch (kind) {
        case X3D_BACKEND_METAL:  return "Metal";
        case X3D_BACKEND_VULKAN: return "Vulkan";
        case X3D_BACKEND_GLES:   return "GLES3";
        case X3D_BACKEND_GL:     return "GLCore";
        default:                 return "Auto";
    }
}

const char *x3d_plat_linux_display_name(X3dLinuxDisplayKind kind)
{
    switch (kind) {
        case X3D_LINUX_DISPLAY_WAYLAND: return "Wayland";
        case X3D_LINUX_DISPLAY_DRM:     return "DRM/KMS";
        case X3D_LINUX_DISPLAY_FBDEV:   return "fbdev";
        default:                        return "Auto";
    }
}

/* ==========================================================================
 * Strict 32-Byte Header Guarded Leak-Tracking X3dAllocator
 * ========================================================================== */

#define X3D_PLAT_ALLOC_MAGIC 0x583344504C41544DULL

typedef struct {
    _Alignas(16) uint64_t magic;
    size_t   bytes;
    uint64_t pad[2];
} X3dPlatAllocHdr;

static void *plat_track_alloc(void *ud, size_t bytes)
{
    X3dPlatMemTracker *tr = (X3dPlatMemTracker *)ud;
    size_t req = bytes ? bytes : 1u;
    X3dPlatAllocHdr *h = (X3dPlatAllocHdr *)malloc(sizeof(X3dPlatAllocHdr) + req);
    if (!h) return NULL;
    h->magic = X3D_PLAT_ALLOC_MAGIC;
    h->bytes = req;
    h->pad[0] = 0ULL;
    h->pad[1] = 0ULL;
    tr->live_blocks++;
    tr->live_bytes += req;
    tr->total_allocs++;
    if (tr->live_bytes > tr->peak_bytes) tr->peak_bytes = tr->live_bytes;
    return (void *)(h + 1);
}

static void plat_track_free(void *ud, void *ptr, size_t bytes)
{
    if (!ptr) return;
    (void)bytes;
    X3dPlatMemTracker *tr = (X3dPlatMemTracker *)ud;
    X3dPlatAllocHdr *h = ((X3dPlatAllocHdr *)ptr) - 1;
    if (h->magic != X3D_PLAT_ALLOC_MAGIC) {
        fprintf(stderr, "[x3d_plat] ALLOCATOR CORRUPTION: bad magic on free!\n");
        tr->corrupted = true;
        return;
    }
    h->magic = 0ULL;
    if (tr->live_blocks > 0u) tr->live_blocks--;
    if (tr->live_bytes >= h->bytes) tr->live_bytes -= h->bytes;
    else tr->live_bytes = 0u;
    free(h);
}

static void *plat_track_realloc(void *ud, void *ptr, size_t old_bytes, size_t new_bytes)
{
    if (!ptr) return plat_track_alloc(ud, new_bytes);
    X3dPlatMemTracker *tr = (X3dPlatMemTracker *)ud;
    X3dPlatAllocHdr *oh = ((X3dPlatAllocHdr *)ptr) - 1;
    if (oh->magic != X3D_PLAT_ALLOC_MAGIC) {
        fprintf(stderr, "[x3d_plat] ALLOCATOR CORRUPTION: bad magic on realloc!\n");
        tr->corrupted = true;
        return NULL;
    }
    size_t req = new_bytes ? new_bytes : 1u;
    void *np = plat_track_alloc(ud, req);
    if (!np) return NULL;
    size_t copy_n = oh->bytes < req ? oh->bytes : req;
    if (old_bytes > 0u && old_bytes < copy_n) copy_n = old_bytes;
    memcpy(np, ptr, copy_n);
    plat_track_free(ud, ptr, old_bytes);
    return np;
}

X3dAllocator x3d_plat_init_mem_tracker(X3dPlatMemTracker *tracker)
{
    memset(tracker, 0, sizeof(*tracker));
    X3dAllocator a;
    a.user_data  = tracker;
    a.alloc      = plat_track_alloc;
    a.realloc_fn = plat_track_realloc;
    a.free_fn    = plat_track_free;
    return a;
}

bool x3d_plat_verify_no_leaks(const X3dPlatMemTracker *tracker, const char *label)
{
    if (!tracker) return false;
    const char *tag = label ? label : "x3d_example";
    if (tracker->corrupted || tracker->live_blocks != 0u || tracker->live_bytes != 0u) {
        fprintf(stderr, "[FAIL] %s leaked memory: live_blocks=%zu live_bytes=%zu corrupted=%d\n",
                tag, tracker->live_blocks, tracker->live_bytes, (int)tracker->corrupted);
        return false;
    }
    printf("[MEM OK] %s: allocs=%zu peak_bytes=%zu live_blocks=0 live_bytes=0\n",
           tag, tracker->total_allocs, tracker->peak_bytes);
    return true;
}

/* ==========================================================================
 * CLI Parsing & Software Adapter Gating
 * ========================================================================== */

static bool str_eq_ci(const char *a, const char *b)
{
    if (!a || !b) return false;
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return false;
        ++a;
        ++b;
    }
    return *a == '\0' && *b == '\0';
}

static bool str_ends_with_ci(const char *s, const char *suffix)
{
    if (!s || !suffix) return false;
    size_t sl = strlen(s);
    size_t fl = strlen(suffix);
    if (fl > sl) return false;
    return str_eq_ci(s + (sl - fl), suffix);
}

void x3d_plat_config_init(X3dPlatConfig *cfg, const char *default_title)
{
    if (!cfg) return;
    memset(cfg, 0, sizeof(*cfg));
    cfg->title             = default_title ? default_title : "xuper3d Example";
    cfg->width             = 960u;
    cfg->height            = 640u;
    cfg->max_frames        = 0u;
    cfg->headless          = false;
    cfg->preferred_backend = X3D_BACKEND_AUTO;
    cfg->linux_display     = X3D_LINUX_DISPLAY_AUTO;
    cfg->display_device    = NULL;
    cfg->dump_path         = NULL;

    const char *disp_env = getenv("X3D_LINUX_DISPLAY");
    if (disp_env && disp_env[0]) {
        if (str_eq_ci(disp_env, "wayland"))    cfg->linux_display = X3D_LINUX_DISPLAY_WAYLAND;
        else if (str_eq_ci(disp_env, "drm"))   cfg->linux_display = X3D_LINUX_DISPLAY_DRM;
        else if (str_eq_ci(disp_env, "kms"))   cfg->linux_display = X3D_LINUX_DISPLAY_DRM;
        else if (str_eq_ci(disp_env, "fbdev")) cfg->linux_display = X3D_LINUX_DISPLAY_FBDEV;
        else if (str_eq_ci(disp_env, "fb"))    cfg->linux_display = X3D_LINUX_DISPLAY_FBDEV;
    }

    const char *sw_env = getenv("LIBGL_ALWAYS_SOFTWARE");
    cfg->allow_software_adapter = (sw_env != NULL && strcmp(sw_env, "1") == 0);
}

bool x3d_plat_parse_args(X3dPlatConfig *cfg, int argc, char **argv)
{
    if (!cfg) return false;
    const char *sw_env = getenv("LIBGL_ALWAYS_SOFTWARE");
    if (sw_env != NULL && strcmp(sw_env, "1") == 0) {
        cfg->allow_software_adapter = true;
    }

    for (int i = 1; i < argc; ++i) {
        const char *arg = argv[i];
        if (!arg) continue;
        if (strcmp(arg, "--headless") == 0) {
            cfg->headless = true;
        } else if (strcmp(arg, "--allow-software") == 0) {
            cfg->allow_software_adapter = true;
        } else if (strcmp(arg, "--frames") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Missing value after --frames\n");
                return false;
            }
            long v = strtol(argv[++i], NULL, 10);
            if (v < 0 || v > 10000000L) {
                fprintf(stderr, "Invalid --frames count: %ld\n", v);
                return false;
            }
            cfg->max_frames = (uint32_t)v;
            cfg->frames_explicit = true;
        } else if (strcmp(arg, "--width") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Missing value after --width\n");
                return false;
            }
            long v = strtol(argv[++i], NULL, 10);
            if (v < 16 || v > 8192) {
                fprintf(stderr, "Invalid --width (must be 16..8192): %ld\n", v);
                return false;
            }
            cfg->width = (uint32_t)v;
            cfg->width_explicit = true;
        } else if (strcmp(arg, "--height") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Missing value after --height\n");
                return false;
            }
            long v = strtol(argv[++i], NULL, 10);
            if (v < 16 || v > 8192) {
                fprintf(stderr, "Invalid --height (must be 16..8192): %ld\n", v);
                return false;
            }
            cfg->height = (uint32_t)v;
            cfg->height_explicit = true;
        } else if (strcmp(arg, "--backend") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Missing value after --backend\n");
                return false;
            }
            const char *b = argv[++i];
            if (str_eq_ci(b, "auto"))        cfg->preferred_backend = X3D_BACKEND_AUTO;
            else if (str_eq_ci(b, "metal"))  cfg->preferred_backend = X3D_BACKEND_METAL;
            else if (str_eq_ci(b, "vulkan")) cfg->preferred_backend = X3D_BACKEND_VULKAN;
            else if (str_eq_ci(b, "gles"))   cfg->preferred_backend = X3D_BACKEND_GLES;
            else if (str_eq_ci(b, "gl"))     cfg->preferred_backend = X3D_BACKEND_GL;
            else {
                fprintf(stderr, "Unknown --backend '%s' (expected auto|metal|vulkan|gles|gl)\n", b);
                return false;
            }
        } else if (strcmp(arg, "--display") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Missing value after --display\n");
                return false;
            }
            const char *d = argv[++i];
            if (str_eq_ci(d, "auto"))         cfg->linux_display = X3D_LINUX_DISPLAY_AUTO;
            else if (str_eq_ci(d, "wayland")) cfg->linux_display = X3D_LINUX_DISPLAY_WAYLAND;
            else if (str_eq_ci(d, "drm") || str_eq_ci(d, "kms")) cfg->linux_display = X3D_LINUX_DISPLAY_DRM;
            else if (str_eq_ci(d, "fbdev") || str_eq_ci(d, "fb")) cfg->linux_display = X3D_LINUX_DISPLAY_FBDEV;
            else {
                fprintf(stderr, "Unknown --display '%s' (expected auto|wayland|drm|fbdev; X11 is not used)\n", d);
                return false;
            }
        } else if (strcmp(arg, "--drm-device") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Missing path after --drm-device\n");
                return false;
            }
            cfg->display_device = argv[++i];
            if (cfg->linux_display == X3D_LINUX_DISPLAY_AUTO) {
                cfg->linux_display = X3D_LINUX_DISPLAY_DRM;
            }
        } else if (strcmp(arg, "--fb-device") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Missing path after --fb-device\n");
                return false;
            }
            cfg->display_device = argv[++i];
            if (cfg->linux_display == X3D_LINUX_DISPLAY_AUTO) {
                cfg->linux_display = X3D_LINUX_DISPLAY_FBDEV;
            }
        } else if (strcmp(arg, "--dump") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Missing path after --dump\n");
                return false;
            }
            cfg->dump_path = argv[++i];
        } else if (strcmp(arg, "--help") == 0 || strcmp(arg, "-h") == 0) {
            printf("Usage: %s [--headless] [--frames <N>] [--width <W>] [--height <H>]\n"
                   "          [--backend <auto|metal|vulkan|gles|gl>] [--allow-software]\n"
                   "          [--display <auto|wayland|drm|fbdev>] [--drm-device <path>] [--fb-device <path>]\n"
                   "          [--dump <path.bmp|path.ppm>]\n",
                   argv[0] ? argv[0] : "x3d_example");
            exit(0);
        } else {
            fprintf(stderr, "Unknown argument: %s\n", arg);
            return false;
        }
    }

    if (cfg->headless) {
        if (!cfg->frames_explicit) cfg->max_frames = 3u;
        if (!cfg->width_explicit)  cfg->width      = 320u;
        if (!cfg->height_explicit) cfg->height     = 240u;
    }
    return true;
}

bool x3d_plat_is_software_renderer(const X3dDeviceCaps *caps)
{
    if (!caps) return false;
    const char *r = caps->renderer_name;
    return (strstr(r, "llvmpipe") != NULL ||
            strstr(r, "softpipe") != NULL ||
            strstr(r, "lavapipe") != NULL ||
            strstr(r, "SwiftShader") != NULL ||
            strstr(r, "Software Renderer") != NULL);
}

bool x3d_plat_check_device_caps(const X3dPlatConfig *cfg, const X3dDeviceCaps *caps)
{
    if (!cfg || !caps) return false;
    if (!cfg->allow_software_adapter && x3d_plat_is_software_renderer(caps)) {
        fprintf(stderr, "[x3d_plat] Software adapter '%s' rejected (pass --allow-software to enable)\n",
                caps->renderer_name);
        return false;
    }
    return true;
}

/* ==========================================================================
 * Platform-Specific Native Window Backends
 * - macOS: Cocoa + IOSurface/CGImage
 * - Linux: Wayland (xdg-shell/wl_shm), DRM/KMS (dumb FB), fbdev (/dev/fb0) — Zero X11
 * - Win32: CreateWindowExW + StretchDIBits
 * ========================================================================== */

static float clamp_f32(float v, float lo, float hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

#if defined(__APPLE__)

/* Strict typed objc_msgSend function pointer signatures (arm64 & x86_64 safe!) */
typedef id             (*ObjcId0)(id, SEL);
typedef id             (*ObjcIdCStr)(id, SEL, const char *);
typedef id             (*ObjcInitWin)(id, SEL, CGRect, unsigned long, unsigned long, BOOL);
typedef id             (*ObjcInitView)(id, SEL, CGRect);
typedef id             (*ObjcNextEvent)(id, SEL, unsigned long, id, id, BOOL);
typedef void           (*ObjcVoid0)(id, SEL);
typedef void           (*ObjcVoidId)(id, SEL, id);
typedef void           (*ObjcVoidBool)(id, SEL, BOOL);
typedef void           (*ObjcVoidCGFloat)(id, SEL, CGFloat);
typedef BOOL           (*ObjcBool0)(id, SEL);
typedef BOOL           (*ObjcBoolLong)(id, SEL, long);
typedef unsigned long  (*ObjcULong0)(id, SEL);
typedef unsigned short (*ObjcUShort0)(id, SEL);
typedef CGFloat        (*ObjcCGFloat0)(id, SEL);
typedef CGPoint        (*ObjcPoint0)(id, SEL);
typedef CGRect         (*ObjcRect0)(id, SEL);

#if defined(__x86_64__)
#define X3D_OBJC_MSG_RECT ((ObjcRect0)objc_msgSend_stret)
#else
#define X3D_OBJC_MSG_RECT ((ObjcRect0)objc_msgSend)
#endif

typedef struct {
    id               app;
    id               window;
    id               view;
    id               delegate;
    CGColorSpaceRef  color_space;
    CGFloat          backing_scale;
    uint8_t         *present_rgba;
    size_t           present_cap;
    bool             dragging;
    double           last_mx;
    double           last_my;
} X3dMacState;

static X3dPlatform *g_mac_active_plat = NULL;

static BOOL x3d_cocoa_window_should_close(id self, SEL _cmd, id sender)
{
    (void)self;
    (void)_cmd;
    (void)sender;
    if (g_mac_active_plat) {
        g_mac_active_plat->should_close = true;
    }
    return (BOOL)0;
}

static Class x3d_cocoa_get_delegate_class(void)
{
    static Class cls = NULL;
    if (!cls) {
        cls = objc_getClass("X3dCocoaWinDelegate");
        if (!cls) {
            Class nsobj = objc_getClass("NSObject");
            cls = objc_allocateClassPair(nsobj, "X3dCocoaWinDelegate", 0);
            if (cls) {
                (void)class_addMethod(cls, sel_registerName("windowShouldClose:"),
                                      (IMP)x3d_cocoa_window_should_close, "c@:@");
                objc_registerClassPair(cls);
            }
        }
    }
    return cls;
}

static void mac_set_window_title(X3dMacState *ms, const char *utf8)
{
    if (!ms || !ms->window || !utf8) return;
    id pool = ((ObjcId0)objc_msgSend)((id)objc_getClass("NSAutoreleasePool"), sel_registerName("new"));
    id ns_str = ((ObjcIdCStr)objc_msgSend)((id)objc_getClass("NSString"),
                                           sel_registerName("stringWithUTF8String:"), utf8);
    if (ns_str) {
        ((ObjcVoidId)objc_msgSend)(ms->window, sel_registerName("setTitle:"), ns_str);
    }
    if (pool) ((ObjcVoid0)objc_msgSend)(pool, sel_registerName("drain"));
}

static bool native_window_open(X3dPlatform *plat)
{
    X3dMacState *ms = (X3dMacState *)calloc(1u, sizeof(X3dMacState));
    if (!ms) return false;

    id pool = ((ObjcId0)objc_msgSend)((id)objc_getClass("NSAutoreleasePool"), sel_registerName("new"));

    id app = ((ObjcId0)objc_msgSend)((id)objc_getClass("NSApplication"),
                                     sel_registerName("sharedApplication"));
    if (!app) {
        if (pool) ((ObjcVoid0)objc_msgSend)(pool, sel_registerName("drain"));
        free(ms);
        return false;
    }
    /* NSApplicationActivationPolicyRegular = 0 */
    (void)((ObjcBoolLong)objc_msgSend)(app, sel_registerName("setActivationPolicy:"), 0L);

    CGRect rect = CGRectMake(120.0, 120.0, (CGFloat)plat->width, (CGFloat)plat->height);
    /* Titled(1) | Closable(2) | Miniaturizable(4) | Resizable(8) = 15, BackingStoreBuffered = 2 */
    id win_alloc = ((ObjcId0)objc_msgSend)((id)objc_getClass("NSWindow"), sel_registerName("alloc"));
    id win = ((ObjcInitWin)objc_msgSend)(win_alloc,
                                         sel_registerName("initWithContentRect:styleMask:backing:defer:"),
                                         rect, 15UL, 2UL, (BOOL)0);
    if (!win) {
        if (pool) ((ObjcVoid0)objc_msgSend)(pool, sel_registerName("drain"));
        free(ms);
        return false;
    }
    ((ObjcVoidBool)objc_msgSend)(win, sel_registerName("setReleasedWhenClosed:"), (BOOL)0);

    Class del_cls = x3d_cocoa_get_delegate_class();
    if (del_cls) {
        ms->delegate = ((ObjcId0)objc_msgSend)((id)del_cls, sel_registerName("new"));
        if (ms->delegate) {
            ((ObjcVoidId)objc_msgSend)(win, sel_registerName("setDelegate:"), ms->delegate);
        }
    }

    id view_alloc = ((ObjcId0)objc_msgSend)((id)objc_getClass("NSView"), sel_registerName("alloc"));
    CGRect vrect = CGRectMake(0.0, 0.0, (CGFloat)plat->width, (CGFloat)plat->height);
    id view = ((ObjcInitView)objc_msgSend)(view_alloc, sel_registerName("initWithFrame:"), vrect);
    ((ObjcVoidBool)objc_msgSend)(view, sel_registerName("setWantsLayer:"), (BOOL)1);
    ((ObjcVoidId)objc_msgSend)(win, sel_registerName("setContentView:"), view);
    ((ObjcVoid0)objc_msgSend)(win, sel_registerName("center"));

    ms->app = app;
    ms->window = win;
    ms->view = view;
    ms->color_space = CGColorSpaceCreateDeviceRGB();
    g_mac_active_plat = plat;

    mac_set_window_title(ms, plat->config.title);
    ((ObjcVoidId)objc_msgSend)(win, sel_registerName("makeKeyAndOrderFront:"), (id)0);
    ((ObjcVoidBool)objc_msgSend)(app, sel_registerName("activateIgnoringOtherApps:"), (BOOL)1);
    ((ObjcVoid0)objc_msgSend)(app, sel_registerName("finishLaunching"));

    /* Query Retina HiDPI backingScaleFactor and size render buffer in physical pixels */
    CGFloat scale = ((ObjcCGFloat0)objc_msgSend)(win, sel_registerName("backingScaleFactor"));
    if (!(scale >= 1.0)) scale = 1.0;
    ms->backing_scale = scale;
    id layer = ((ObjcId0)objc_msgSend)(view, sel_registerName("layer"));
    if (layer) {
        ((ObjcVoidCGFloat)objc_msgSend)(layer, sel_registerName("setContentsScale:"), scale);
    }
    CGRect bounds = X3D_OBJC_MSG_RECT(view, sel_registerName("bounds"));
    uint32_t bw = (bounds.size.width * scale >= 16.0) ? (uint32_t)lround(bounds.size.width * scale) : 16u;
    uint32_t bh = (bounds.size.height * scale >= 16.0) ? (uint32_t)lround(bounds.size.height * scale) : 16u;
    if (bw != plat->width || bh != plat->height) {
        plat->width = bw;
        plat->height = bh;
        plat->resized = true;
    }

    if (pool) ((ObjcVoid0)objc_msgSend)(pool, sel_registerName("drain"));
    plat->native_state = ms;
    return true;
}

static void native_window_close(X3dPlatform *plat)
{
    X3dMacState *ms = (X3dMacState *)plat->native_state;
    if (!ms) return;

    id pool = ((ObjcId0)objc_msgSend)((id)objc_getClass("NSAutoreleasePool"), sel_registerName("new"));
    if (g_mac_active_plat == plat) g_mac_active_plat = NULL;
    if (ms->window) {
        ((ObjcVoidId)objc_msgSend)(ms->window, sel_registerName("setDelegate:"), (id)0);
        ((ObjcVoidId)objc_msgSend)(ms->window, sel_registerName("orderOut:"), (id)0);
        ((ObjcVoid0)objc_msgSend)(ms->window, sel_registerName("close"));
        ((ObjcVoid0)objc_msgSend)(ms->window, sel_registerName("release"));
    }
    if (ms->view) {
        ((ObjcVoid0)objc_msgSend)(ms->view, sel_registerName("release"));
    }
    if (ms->delegate) {
        ((ObjcVoid0)objc_msgSend)(ms->delegate, sel_registerName("release"));
    }
    if (pool) ((ObjcVoid0)objc_msgSend)(pool, sel_registerName("drain"));

    if (ms->color_space) CGColorSpaceRelease(ms->color_space);
    free(ms->present_rgba);
    free(ms);
    plat->native_state = NULL;
}

static void native_window_poll(X3dPlatform *plat)
{
    X3dMacState *ms = (X3dMacState *)plat->native_state;
    if (!ms || !ms->app || !ms->window) return;

    id pool = ((ObjcId0)objc_msgSend)((id)objc_getClass("NSAutoreleasePool"), sel_registerName("new"));
    SEL sel_next = sel_registerName("nextEventMatchingMask:untilDate:inMode:dequeue:");
    SEL sel_send = sel_registerName("sendEvent:");
    SEL sel_type = sel_registerName("type");
    id distant_past = ((ObjcId0)objc_msgSend)((id)objc_getClass("NSDate"),
                                              sel_registerName("distantPast"));

    for (;;) {
        id ev = ((ObjcNextEvent)objc_msgSend)(ms->app, sel_next, ~0UL, distant_past,
                                              (id)kCFRunLoopDefaultMode, (BOOL)1);
        if (!ev) break;

        unsigned long etype = ((ObjcULong0)objc_msgSend)(ev, sel_type);
        bool swallow = false;

        if (etype == 1UL) { /* NSEventTypeLeftMouseDown */
            CGPoint pt = ((ObjcPoint0)objc_msgSend)(ev, sel_registerName("locationInWindow"));
            CGRect vb = X3D_OBJC_MSG_RECT(ms->view, sel_registerName("bounds"));
            if (pt.y >= 0.0 && pt.y <= vb.size.height) {
                ms->dragging = true;
                ms->last_mx = pt.x;
                ms->last_my = pt.y;
            }
        } else if (etype == 2UL) { /* NSEventTypeLeftMouseUp */
            ms->dragging = false;
        } else if (etype == 6UL && ms->dragging) { /* NSEventTypeLeftMouseDragged */
            CGPoint pt = ((ObjcPoint0)objc_msgSend)(ev, sel_registerName("locationInWindow"));
            double dx = pt.x - ms->last_mx;
            double dy = pt.y - ms->last_my;
            ms->last_mx = pt.x;
            ms->last_my = pt.y;
            plat->orbit_yaw += (float)dx * 0.008f;
            plat->orbit_pitch = clamp_f32(plat->orbit_pitch - (float)dy * 0.008f, -1.45f, 1.45f);
        } else if (etype == 22UL) { /* NSEventTypeScrollWheel */
            CGFloat sy = ((ObjcCGFloat0)objc_msgSend)(ev, sel_registerName("scrollingDeltaY"));
            plat->camera_distance = clamp_f32(plat->camera_distance * (1.0f - (float)sy * 0.015f),
                                              plat->min_distance, plat->max_distance);
        } else if (etype == 10UL) { /* NSEventTypeKeyDown */
            unsigned short kc = ((ObjcUShort0)objc_msgSend)(ev, sel_registerName("keyCode"));
            unsigned long mods = ((ObjcULong0)objc_msgSend)(ev, sel_registerName("modifierFlags"));
            if (kc == 53u || kc == 12u) { /* Esc (53) or Q (12) */
                plat->should_close = true;
                swallow = true;
            } else if (kc == 49u) { /* Space (49) */
                plat->paused = !plat->paused;
                swallow = true;
            } else if ((mods & (1UL << 20)) == 0UL) {
                /* Swallow plain keys so macOS does not play system alert beep */
                swallow = true;
            }
        } else if (etype == 11UL) { /* NSEventTypeKeyUp */
            swallow = true;
        }

        if (!swallow) {
            ((ObjcVoidId)objc_msgSend)(ms->app, sel_send, ev);
        }
    }

    ((ObjcVoid0)objc_msgSend)(ms->app, sel_registerName("updateWindows"));

    CGFloat scale = ((ObjcCGFloat0)objc_msgSend)(ms->window, sel_registerName("backingScaleFactor"));
    if (!(scale >= 1.0)) scale = 1.0;
    if (scale != ms->backing_scale) {
        ms->backing_scale = scale;
        id layer = ((ObjcId0)objc_msgSend)(ms->view, sel_registerName("layer"));
        if (layer) {
            ((ObjcVoidCGFloat)objc_msgSend)(layer, sel_registerName("setContentsScale:"), scale);
        }
    }
    CGRect bounds = X3D_OBJC_MSG_RECT(ms->view, sel_registerName("bounds"));
    uint32_t nw = (bounds.size.width * scale >= 16.0) ? (uint32_t)lround(bounds.size.width * scale) : 16u;
    uint32_t nh = (bounds.size.height * scale >= 16.0) ? (uint32_t)lround(bounds.size.height * scale) : 16u;
    if (nw != plat->width || nh != plat->height) {
        plat->width = nw;
        plat->height = nh;
        plat->resized = true;
    }

    if (!((ObjcBool0)objc_msgSend)(ms->window, sel_registerName("isVisible"))) {
        plat->should_close = true;
    }

    if (pool) ((ObjcVoid0)objc_msgSend)(pool, sel_registerName("drain"));
}

static void native_window_set_title(X3dPlatform *plat, const char *title)
{
    mac_set_window_title((X3dMacState *)plat->native_state, title);
}

static bool native_present_iosurface(X3dPlatform *plat, void *iosurface_handle)
{
    X3dMacState *ms = (X3dMacState *)plat->native_state;
    if (!ms || !ms->view || !iosurface_handle) return false;

    id pool = ((ObjcId0)objc_msgSend)((id)objc_getClass("NSAutoreleasePool"), sel_registerName("new"));
    id layer = ((ObjcId0)objc_msgSend)(ms->view, sel_registerName("layer"));
    if (layer) {
        id cat = (id)objc_getClass("CATransaction");
        ((ObjcVoid0)objc_msgSend)(cat, sel_registerName("begin"));
        ((ObjcVoidBool)objc_msgSend)(cat, sel_registerName("setDisableActions:"), (BOOL)1);
        if (ms->backing_scale >= 1.0) {
            ((ObjcVoidCGFloat)objc_msgSend)(layer, sel_registerName("setContentsScale:"), ms->backing_scale);
        }
        ((ObjcVoidId)objc_msgSend)(layer, sel_registerName("setContents:"), (id)0);
        ((ObjcVoidId)objc_msgSend)(layer, sel_registerName("setContents:"), (id)iosurface_handle);
        ((ObjcVoid0)objc_msgSend)(cat, sel_registerName("commit"));
    }
    if (pool) ((ObjcVoid0)objc_msgSend)(pool, sel_registerName("drain"));
    return layer != (id)0;
}

static bool native_present_rgba8(X3dPlatform *plat, const uint8_t *rgba,
                                 uint32_t w, uint32_t h, uint32_t stride, bool flip_y)
{
    X3dMacState *ms = (X3dMacState *)plat->native_state;
    if (!ms || !ms->view || !rgba || w == 0u || h == 0u) return false;

    size_t row_bytes = (size_t)w * 4u;
    size_t needed = row_bytes * (size_t)h;
    if (needed > ms->present_cap) {
        uint8_t *nb = (uint8_t *)realloc(ms->present_rgba, needed);
        if (!nb) return false;
        ms->present_rgba = nb;
        ms->present_cap = needed;
    }

    uint32_t src_stride = stride ? stride : (w * 4u);
    for (uint32_t y = 0u; y < h; ++y) {
        uint32_t sy = flip_y ? (h - 1u - y) : y;
        memcpy(ms->present_rgba + (size_t)y * row_bytes,
               rgba + (size_t)sy * src_stride, row_bytes);
    }

    CGDataProviderRef prov = CGDataProviderCreateWithData(NULL, ms->present_rgba, needed, NULL);
    if (!prov) return false;

    CGBitmapInfo binfo = (CGBitmapInfo)((uint32_t)kCGImageAlphaNoneSkipLast |
                                        (uint32_t)kCGBitmapByteOrder32Big);
    CGImageRef img = CGImageCreate(w, h, 8u, 32u, row_bytes, ms->color_space,
                                   binfo, prov, NULL, false, kCGRenderingIntentDefault);
    CGDataProviderRelease(prov);
    if (!img) return false;

    id pool = ((ObjcId0)objc_msgSend)((id)objc_getClass("NSAutoreleasePool"), sel_registerName("new"));
    id layer = ((ObjcId0)objc_msgSend)(ms->view, sel_registerName("layer"));
    if (layer) {
        id cat = (id)objc_getClass("CATransaction");
        ((ObjcVoid0)objc_msgSend)(cat, sel_registerName("begin"));
        ((ObjcVoidBool)objc_msgSend)(cat, sel_registerName("setDisableActions:"), (BOOL)1);
        if (ms->backing_scale >= 1.0) {
            ((ObjcVoidCGFloat)objc_msgSend)(layer, sel_registerName("setContentsScale:"), ms->backing_scale);
        }
        ((ObjcVoidId)objc_msgSend)(layer, sel_registerName("setContents:"), (id)img);
        ((ObjcVoid0)objc_msgSend)(cat, sel_registerName("commit"));
    }
    if (pool) ((ObjcVoid0)objc_msgSend)(pool, sel_registerName("drain"));
    CGImageRelease(img);
    return true;
}

#elif defined(_WIN32)

typedef struct {
    HWND     hwnd;
    uint8_t *bgra_buf;
    size_t   bgra_cap;
    bool     dragging;
    int      last_mx;
    int      last_my;
} X3dWinState;

static LRESULT CALLBACK x3d_win32_wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    X3dPlatform *plat = (X3dPlatform *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (!plat || !plat->native_state) {
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    X3dWinState *ws = (X3dWinState *)plat->native_state;

    switch (msg) {
        case WM_CLOSE:
        case WM_DESTROY:
            plat->should_close = true;
            return 0;
        case WM_KEYDOWN:
            if (wp == VK_ESCAPE || wp == 'Q') {
                plat->should_close = true;
            } else if (wp == VK_SPACE) {
                plat->paused = !plat->paused;
            }
            return 0;
        case WM_LBUTTONDOWN:
            ws->dragging = true;
            ws->last_mx = GET_X_LPARAM(lp);
            ws->last_my = GET_Y_LPARAM(lp);
            SetCapture(hwnd);
            return 0;
        case WM_LBUTTONUP:
            ws->dragging = false;
            ReleaseCapture();
            return 0;
        case WM_MOUSEMOVE:
            if (ws->dragging) {
                int mx = GET_X_LPARAM(lp);
                int my = GET_Y_LPARAM(lp);
                int dx = mx - ws->last_mx;
                int dy = my - ws->last_my;
                ws->last_mx = mx;
                ws->last_my = my;
                plat->orbit_yaw += (float)dx * 0.008f;
                plat->orbit_pitch = clamp_f32(plat->orbit_pitch + (float)dy * 0.008f, -1.45f, 1.45f);
            }
            return 0;
        case WM_MOUSEWHEEL: {
            short delta = GET_WHEEL_DELTA_WPARAM(wp);
            plat->camera_distance = clamp_f32(plat->camera_distance * (1.0f - ((float)delta / 120.0f) * 0.08f),
                                              plat->min_distance, plat->max_distance);
            return 0;
        }
        case WM_SIZE: {
            uint32_t nw = LOWORD(lp) >= 16 ? (uint32_t)LOWORD(lp) : 16u;
            uint32_t nh = HIWORD(lp) >= 16 ? (uint32_t)HIWORD(lp) : 16u;
            if (nw != plat->width || nh != plat->height) {
                plat->width = nw;
                plat->height = nh;
                plat->resized = true;
            }
            return 0;
        }
        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void win32_set_title_utf8(HWND hwnd, const char *utf8)
{
    if (!hwnd || !utf8) return;
    WCHAR wbuf[256];
    int n = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, wbuf, 255);
    if (n > 0) {
        wbuf[255] = L'\0';
        SetWindowTextW(hwnd, wbuf);
    }
}

static bool native_window_open(X3dPlatform *plat)
{
    static bool registered = false;
    HINSTANCE hinst = GetModuleHandleW(NULL);
    if (!registered) {
        WNDCLASSEXW wc;
        memset(&wc, 0, sizeof(wc));
        wc.cbSize        = sizeof(wc);
        wc.style         = CS_HREDRAW | CS_VREDRAW | CS_OWNDC;
        wc.lpfnWndProc   = x3d_win32_wndproc;
        wc.hInstance     = hinst;
        wc.hCursor       = LoadCursor(NULL, IDC_ARROW);
        wc.lpszClassName = L"Xuper3dExampleWindow";
        if (!RegisterClassExW(&wc)) return false;
        registered = true;
    }

    RECT rc = { 0, 0, (LONG)plat->width, (LONG)plat->height };
    DWORD style = WS_OVERLAPPEDWINDOW;
    AdjustWindowRectEx(&rc, style, FALSE, 0);

    HWND hwnd = CreateWindowExW(0, L"Xuper3dExampleWindow", L"xuper3d",
                                style, CW_USEDEFAULT, CW_USEDEFAULT,
                                rc.right - rc.left, rc.bottom - rc.top,
                                NULL, NULL, hinst, NULL);
    if (!hwnd) return false;

    X3dWinState *ws = (X3dWinState *)calloc(1u, sizeof(X3dWinState));
    if (!ws) {
        DestroyWindow(hwnd);
        return false;
    }
    ws->hwnd = hwnd;
    plat->native_state = ws;
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)plat);
    win32_set_title_utf8(hwnd, plat->config.title);
    ShowWindow(hwnd, SW_SHOW);
    return true;
}

static void native_window_close(X3dPlatform *plat)
{
    X3dWinState *ws = (X3dWinState *)plat->native_state;
    if (!ws) return;
    if (ws->hwnd) {
        SetWindowLongPtrW(ws->hwnd, GWLP_USERDATA, 0);
        DestroyWindow(ws->hwnd);
    }
    free(ws->bgra_buf);
    free(ws);
    plat->native_state = NULL;
}

static void native_window_poll(X3dPlatform *plat)
{
    MSG msg;
    while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) {
            plat->should_close = true;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}

static void native_window_set_title(X3dPlatform *plat, const char *title)
{
    X3dWinState *ws = (X3dWinState *)plat->native_state;
    if (ws && ws->hwnd) win32_set_title_utf8(ws->hwnd, title);
}

static bool native_present_iosurface(X3dPlatform *plat, void *handle)
{
    (void)plat;
    (void)handle;
    return false;
}

static bool native_present_rgba8(X3dPlatform *plat, const uint8_t *rgba,
                                 uint32_t w, uint32_t h, uint32_t stride, bool flip_y)
{
    X3dWinState *ws = (X3dWinState *)plat->native_state;
    if (!ws || !ws->hwnd || !rgba || w == 0u || h == 0u) return false;

    size_t needed = (size_t)w * (size_t)h * 4u;
    if (needed > ws->bgra_cap) {
        uint8_t *nb = (uint8_t *)realloc(ws->bgra_buf, needed);
        if (!nb) return false;
        ws->bgra_buf = nb;
        ws->bgra_cap = needed;
    }

    uint32_t src_stride = stride ? stride : (w * 4u);
    for (uint32_t y = 0u; y < h; ++y) {
        uint32_t sy = flip_y ? (h - 1u - y) : y;
        const uint8_t *sp = rgba + (size_t)sy * src_stride;
        uint8_t *dp = ws->bgra_buf + (size_t)y * (size_t)w * 4u;
        for (uint32_t x = 0u; x < w; ++x) {
            dp[x * 4u + 0u] = sp[x * 4u + 2u];
            dp[x * 4u + 1u] = sp[x * 4u + 1u];
            dp[x * 4u + 2u] = sp[x * 4u + 0u];
            dp[x * 4u + 3u] = 255u;
        }
    }

    BITMAPINFO bmi;
    memset(&bmi, 0, sizeof(bmi));
    bmi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth       = (LONG)w;
    bmi.bmiHeader.biHeight      = -(LONG)h; /* Top-down DIB */
    bmi.bmiHeader.biPlanes      = 1;
    bmi.bmiHeader.biBitCount    = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    HDC hdc = GetDC(ws->hwnd);
    if (!hdc) return false;
    (void)StretchDIBits(hdc, 0, 0, (int)plat->width, (int)plat->height,
                        0, 0, (int)w, (int)h, ws->bgra_buf, &bmi, DIB_RGB_COLORS, SRCCOPY);
    ReleaseDC(ws->hwnd, hdc);
    return true;
}

#elif defined(__linux__)

/* ==========================================================================
 * Pure-C11 Linux Display & Input Subsystem (Zero X11!)
 * Supports:
 *   1. Wayland  : dynamic libwayland-client.so.0 (xdg-shell / wl_shell + double-buffered wl_shm)
 *   2. DRM/KMS  : dynamic libdrm.so.2 (connector/CRTC auto-discovery + double-buffered dumb FB)
 *   3. fbdev    : direct Linux kernel /dev/fb0 ioctl + mmap (16/24/32-bpp + double-buffer pan)
 *   + Input     : Wayland wl_seat (pointer + keyboard), Linux evdev (/dev/input/event* mouse,
 *                 keyboard & touchscreen), non-blocking TTY keys, and SIGINT/SIGTERM clean exit.
 * ========================================================================== */

static volatile sig_atomic_t g_x3d_linux_quit_sig = 0;

static void x3d_linux_on_signal(int sig)
{
    (void)sig;
    g_x3d_linux_quit_sig = 1;
}

/* --------------------------------------------------------------------------
 * Shared Console Signal, TTY Raw Key & Linux evdev (/dev/input/event*) Poller
 * -------------------------------------------------------------------------- */

#define X3D_MAX_EVDEV_FDS 16

typedef struct {
    int  fd;
    bool has_abs;
    int  abs_min_x;
    int  abs_max_x;
    int  abs_min_y;
    int  abs_max_y;
    int  cur_abs_x;
    int  cur_abs_y;
    bool abs_x_valid;
    bool abs_y_valid;
} X3dEvdevNode;

typedef struct {
    X3dEvdevNode     nodes[X3D_MAX_EVDEV_FDS];
    uint32_t         node_count;
    bool             dragging;
    bool             touch_down;
    bool             have_last_abs;
    float            last_norm_x;
    float            last_norm_y;
    bool             tty_active;
    struct termios   saved_termios;
    bool             sig_installed;
    struct sigaction prev_sigint;
    struct sigaction prev_sigterm;
} X3dLinuxInput;

static void linux_input_init(X3dLinuxInput *inp)
{
    memset(inp, 0, sizeof(*inp));
    for (uint32_t i = 0u; i < X3D_MAX_EVDEV_FDS; ++i) {
        inp->nodes[i].fd = -1;
    }

    g_x3d_linux_quit_sig = 0;
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = x3d_linux_on_signal;
    sigemptyset(&sa.sa_mask);
    if (sigaction(SIGINT, &sa, &inp->prev_sigint) == 0) {
        (void)sigaction(SIGTERM, &sa, &inp->prev_sigterm);
        inp->sig_installed = true;
    }

    const char *no_tty = getenv("X3D_NO_TTY_INPUT");
    if ((!no_tty || strcmp(no_tty, "1") != 0) && isatty(STDIN_FILENO)) {
        if (tcgetattr(STDIN_FILENO, &inp->saved_termios) == 0) {
            struct termios raw = inp->saved_termios;
            raw.c_lflag &= (tcflag_t)~(ICANON | ECHO);
            raw.c_cc[VMIN]  = 0;
            raw.c_cc[VTIME] = 0;
            if (tcsetattr(STDIN_FILENO, TCSANOW, &raw) == 0) {
                inp->tty_active = true;
            }
        }
    }

    for (uint32_t i = 0u; i < X3D_MAX_EVDEV_FDS; ++i) {
        char path[32];
        snprintf(path, sizeof(path), "/dev/input/event%u", i);
        int fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0) continue;

        X3dEvdevNode *nd = &inp->nodes[inp->node_count++];
        nd->fd = fd;

        struct input_absinfo abs_x;
        struct input_absinfo abs_y;
        memset(&abs_x, 0, sizeof(abs_x));
        memset(&abs_y, 0, sizeof(abs_y));
        if (ioctl(fd, EVIOCGABS(ABS_X), &abs_x) == 0 &&
            ioctl(fd, EVIOCGABS(ABS_Y), &abs_y) == 0 &&
            abs_x.maximum > abs_x.minimum &&
            abs_y.maximum > abs_y.minimum) {
            nd->has_abs   = true;
            nd->abs_min_x = abs_x.minimum;
            nd->abs_max_x = abs_x.maximum;
            nd->abs_min_y = abs_y.minimum;
            nd->abs_max_y = abs_y.maximum;
        } else if (ioctl(fd, EVIOCGABS(0x35 /* ABS_MT_POSITION_X */), &abs_x) == 0 &&
                   ioctl(fd, EVIOCGABS(0x36 /* ABS_MT_POSITION_Y */), &abs_y) == 0 &&
                   abs_x.maximum > abs_x.minimum &&
                   abs_y.maximum > abs_y.minimum) {
            nd->has_abs   = true;
            nd->abs_min_x = abs_x.minimum;
            nd->abs_max_x = abs_x.maximum;
            nd->abs_min_y = abs_y.minimum;
            nd->abs_max_y = abs_y.maximum;
        }
    }
}

static void linux_input_shutdown(X3dLinuxInput *inp)
{
    if (!inp) return;
    for (uint32_t i = 0u; i < inp->node_count; ++i) {
        if (inp->nodes[i].fd >= 0) {
            close(inp->nodes[i].fd);
            inp->nodes[i].fd = -1;
        }
    }
    inp->node_count = 0u;

    if (inp->tty_active) {
        (void)tcsetattr(STDIN_FILENO, TCSANOW, &inp->saved_termios);
        inp->tty_active = false;
    }
    if (inp->sig_installed) {
        (void)sigaction(SIGINT, &inp->prev_sigint, NULL);
        (void)sigaction(SIGTERM, &inp->prev_sigterm, NULL);
        inp->sig_installed = false;
    }
}

static void linux_input_poll(X3dLinuxInput *inp, X3dPlatform *plat)
{
    if (g_x3d_linux_quit_sig) {
        plat->should_close = true;
        return;
    }

    if (inp->tty_active) {
        struct pollfd pfd;
        pfd.fd      = STDIN_FILENO;
        pfd.events  = POLLIN;
        pfd.revents = 0;
        while (poll(&pfd, 1u, 0) > 0 && (pfd.revents & POLLIN) != 0) {
            uint8_t ch = 0u;
            ssize_t nr = read(STDIN_FILENO, &ch, 1u);
            if (nr <= 0) break;
            if (ch == 'q' || ch == 'Q' || ch == 0x1Bu || ch == 0x03u) {
                plat->should_close = true;
            } else if (ch == ' ') {
                plat->paused = !plat->paused;
            }
        }
    }

    for (uint32_t i = 0u; i < inp->node_count; ++i) {
        X3dEvdevNode *nd = &inp->nodes[i];
        if (nd->fd < 0) continue;

        struct input_event evs[32];
        for (;;) {
            ssize_t nbytes = read(nd->fd, evs, sizeof(evs));
            if (nbytes < (ssize_t)sizeof(struct input_event)) break;
            size_t count = (size_t)nbytes / sizeof(struct input_event);
            for (size_t k = 0u; k < count; ++k) {
                const struct input_event *ev = &evs[k];
                if (ev->type == EV_KEY) {
                    if (ev->value == 1) { /* Key/button press */
                        if (ev->code == KEY_ESC || ev->code == KEY_Q) {
                            plat->should_close = true;
                        } else if (ev->code == KEY_SPACE) {
                            plat->paused = !plat->paused;
                        } else if (ev->code == BTN_LEFT) {
                            inp->dragging = true;
                        } else if (ev->code == BTN_TOUCH) {
                            inp->touch_down = true;
                            inp->have_last_abs = false;
                        }
                    } else if (ev->value == 0) { /* Release */
                        if (ev->code == BTN_LEFT) {
                            inp->dragging = false;
                        } else if (ev->code == BTN_TOUCH) {
                            inp->touch_down = false;
                            inp->have_last_abs = false;
                        }
                    }
                } else if (ev->type == EV_REL) {
                    if (ev->code == REL_X && inp->dragging) {
                        plat->orbit_yaw += (float)ev->value * 0.008f;
                    } else if (ev->code == REL_Y && inp->dragging) {
                        plat->orbit_pitch = clamp_f32(plat->orbit_pitch + (float)ev->value * 0.008f,
                                                      -1.45f, 1.45f);
                    } else if (ev->code == REL_WHEEL) {
                        plat->camera_distance = clamp_f32(
                            plat->camera_distance * (1.0f - (float)ev->value * 0.08f),
                            plat->min_distance, plat->max_distance);
                    }
                } else if (ev->type == EV_ABS && nd->has_abs) {
                    if (ev->code == ABS_X || ev->code == 0x35 /* ABS_MT_POSITION_X */) {
                        nd->cur_abs_x = ev->value;
                        nd->abs_x_valid = true;
                    } else if (ev->code == ABS_Y || ev->code == 0x36 /* ABS_MT_POSITION_Y */) {
                        nd->cur_abs_y = ev->value;
                        nd->abs_y_valid = true;
                    }
                } else if (ev->type == EV_SYN && ev->code == SYN_REPORT) {
                    if (inp->touch_down && nd->has_abs && nd->abs_x_valid && nd->abs_y_valid) {
                        float nx = (float)(nd->cur_abs_x - nd->abs_min_x) /
                                   (float)(nd->abs_max_x - nd->abs_min_x);
                        float ny = (float)(nd->cur_abs_y - nd->abs_min_y) /
                                   (float)(nd->abs_max_y - nd->abs_min_y);
                        if (inp->have_last_abs) {
                            float dx = (nx - inp->last_norm_x) * (float)plat->width;
                            float dy = (ny - inp->last_norm_y) * (float)plat->height;
                            plat->orbit_yaw += dx * 0.008f;
                            plat->orbit_pitch = clamp_f32(plat->orbit_pitch + dy * 0.008f,
                                                          -1.45f, 1.45f);
                        }
                        inp->last_norm_x = nx;
                        inp->last_norm_y = ny;
                        inp->have_last_abs = true;
                    }
                }
            }
        }
    }
}

/* --------------------------------------------------------------------------
 * Backend 1: Pure-C11 Wayland Client (Dynamic libwayland-client.so.0)
 * Supports stable xdg-shell (xdg_wm_base) + legacy wl_shell fallback + wl_shm
 * -------------------------------------------------------------------------- */

struct X3dWlProxy;
struct X3dWlDisplay;

typedef struct X3dWlMessage {
    const char                 *name;
    const char                 *signature;
    const struct X3dWlInterface **types;
} X3dWlMessage;

typedef struct X3dWlInterface {
    const char         *name;
    int                 version;
    int                 method_count;
    const X3dWlMessage *methods;
    int                 event_count;
    const X3dWlMessage *events;
} X3dWlInterface;

typedef struct {
    size_t size;
    size_t alloc;
    void  *data;
} X3dWlArray;

static const X3dWlInterface *g_x3d_wl_null_types[4] = { NULL, NULL, NULL, NULL };
static const X3dWlInterface  g_x3d_xdg_surface_interface;
static const X3dWlInterface  g_x3d_xdg_toplevel_interface;
static const X3dWlInterface *g_x3d_xdg_get_surface_types[2] = { &g_x3d_xdg_surface_interface, NULL };
static const X3dWlInterface *g_x3d_xdg_get_toplevel_types[1] = { &g_x3d_xdg_toplevel_interface };

static const X3dWlMessage g_x3d_xdg_wm_base_methods[4] = {
    { "destroy",           "",   g_x3d_wl_null_types },
    { "create_positioner", "n",  g_x3d_wl_null_types },
    { "get_xdg_surface",   "no", g_x3d_xdg_get_surface_types },
    { "pong",              "u",  g_x3d_wl_null_types }
};
static const X3dWlMessage g_x3d_xdg_wm_base_events[1] = {
    { "ping", "u", g_x3d_wl_null_types }
};
static const X3dWlInterface g_x3d_xdg_wm_base_interface = {
    "xdg_wm_base", 1, 4, g_x3d_xdg_wm_base_methods, 1, g_x3d_xdg_wm_base_events
};

static const X3dWlMessage g_x3d_xdg_surface_methods[5] = {
    { "destroy",             "",     g_x3d_wl_null_types },
    { "get_toplevel",        "n",    g_x3d_xdg_get_toplevel_types },
    { "get_popup",           "n?oo", g_x3d_wl_null_types },
    { "set_window_geometry", "iiii", g_x3d_wl_null_types },
    { "ack_configure",       "u",    g_x3d_wl_null_types }
};
static const X3dWlMessage g_x3d_xdg_surface_events[1] = {
    { "configure", "u", g_x3d_wl_null_types }
};
static const X3dWlInterface g_x3d_xdg_surface_interface = {
    "xdg_surface", 1, 5, g_x3d_xdg_surface_methods, 1, g_x3d_xdg_surface_events
};

static const X3dWlMessage g_x3d_xdg_toplevel_methods[14] = {
    { "destroy",          "",     g_x3d_wl_null_types },
    { "set_parent",       "?o",   g_x3d_xdg_get_toplevel_types },
    { "set_title",        "s",    g_x3d_wl_null_types },
    { "set_app_id",       "s",    g_x3d_wl_null_types },
    { "show_window_menu", "ouii", g_x3d_wl_null_types },
    { "move",             "ou",   g_x3d_wl_null_types },
    { "resize",           "ouu",  g_x3d_wl_null_types },
    { "set_max_size",     "ii",   g_x3d_wl_null_types },
    { "set_min_size",     "ii",   g_x3d_wl_null_types },
    { "set_maximized",    "",     g_x3d_wl_null_types },
    { "unset_maximized",  "",     g_x3d_wl_null_types },
    { "set_fullscreen",   "?o",   g_x3d_wl_null_types },
    { "unset_fullscreen", "",     g_x3d_wl_null_types },
    { "set_minimized",    "",     g_x3d_wl_null_types }
};
static const X3dWlMessage g_x3d_xdg_toplevel_events[2] = {
    { "configure", "iia", g_x3d_wl_null_types },
    { "close",     "",    g_x3d_wl_null_types }
};
static const X3dWlInterface g_x3d_xdg_toplevel_interface = {
    "xdg_toplevel", 1, 14, g_x3d_xdg_toplevel_methods, 2, g_x3d_xdg_toplevel_events
};

typedef struct X3dWaylandState X3dWaylandState;

typedef struct {
    struct X3dWlProxy *buffer;
    uint8_t           *pixels;
    bool               busy;
    X3dWaylandState   *owner;
} X3dWlShmSlot;

struct X3dWaylandState {
    X3dPlatform        *plat;
    void               *lib;
    struct X3dWlDisplay *display;
    struct X3dWlProxy   *registry;
    struct X3dWlProxy   *compositor;
    struct X3dWlProxy   *shm;
    struct X3dWlProxy   *xdg_wm_base;
    struct X3dWlProxy   *wl_shell;
    struct X3dWlProxy   *surface;
    struct X3dWlProxy   *xdg_surface;
    struct X3dWlProxy   *xdg_toplevel;
    struct X3dWlProxy   *shell_surface;
    struct X3dWlProxy   *seat;
    struct X3dWlProxy   *pointer;
    struct X3dWlProxy   *keyboard;

    struct X3dWlProxy   *shm_pool;
    int                  shm_fd;
    uint8_t             *shm_map;
    size_t               shm_bytes;
    uint32_t             buf_w;
    uint32_t             buf_h;
    uint32_t             cur_slot;
    X3dWlShmSlot         slots[2];

    bool                 configured;
    uint32_t             pending_w;
    uint32_t             pending_h;
    bool                 dragging;
    double               ptr_x;
    double               ptr_y;
    double               last_mx;
    double               last_my;

    struct X3dWlDisplay *(*wl_display_connect)(const char *);
    void                 (*wl_display_disconnect)(struct X3dWlDisplay *);
    int                  (*wl_display_dispatch)(struct X3dWlDisplay *);
    int                  (*wl_display_dispatch_pending)(struct X3dWlDisplay *);
    int                  (*wl_display_roundtrip)(struct X3dWlDisplay *);
    int                  (*wl_display_flush)(struct X3dWlDisplay *);
    int                  (*wl_display_get_fd)(struct X3dWlDisplay *);
    int                  (*wl_display_prepare_read)(struct X3dWlDisplay *);
    int                  (*wl_display_read_events)(struct X3dWlDisplay *);
    void                 (*wl_display_cancel_read)(struct X3dWlDisplay *);

    struct X3dWlProxy   *(*wl_proxy_marshal_flags)(struct X3dWlProxy *, uint32_t,
                                                   const X3dWlInterface *, uint32_t, uint32_t, ...);
    void                 (*wl_proxy_marshal)(struct X3dWlProxy *, uint32_t, ...);
    struct X3dWlProxy   *(*wl_proxy_marshal_constructor)(struct X3dWlProxy *, uint32_t,
                                                         const X3dWlInterface *, ...);
    struct X3dWlProxy   *(*wl_proxy_marshal_constructor_versioned)(struct X3dWlProxy *, uint32_t,
                                                                   const X3dWlInterface *, uint32_t, ...);
    int                  (*wl_proxy_add_listener)(struct X3dWlProxy *, const void *, void *);
    void                 (*wl_proxy_destroy)(struct X3dWlProxy *);
    uint32_t             (*wl_proxy_get_version)(struct X3dWlProxy *);

    const X3dWlInterface *iface_registry;
    const X3dWlInterface *iface_compositor;
    const X3dWlInterface *iface_shm;
    const X3dWlInterface *iface_shm_pool;
    const X3dWlInterface *iface_buffer;
    const X3dWlInterface *iface_surface;
    const X3dWlInterface *iface_seat;
    const X3dWlInterface *iface_pointer;
    const X3dWlInterface *iface_keyboard;
    const X3dWlInterface *iface_shell;
    const X3dWlInterface *iface_shell_surface;
};

#define X3D_WL_MARSHAL_FLAG_DESTROY 1u

static void wl_send_destroy_req(X3dWaylandState *wl, struct X3dWlProxy *p, uint32_t opcode)
{
    if (!wl || !p) return;
    if (wl->wl_proxy_marshal_flags) {
        uint32_t ver = wl->wl_proxy_get_version ? wl->wl_proxy_get_version(p) : 1u;
        (void)wl->wl_proxy_marshal_flags(p, opcode, NULL, ver, X3D_WL_MARSHAL_FLAG_DESTROY);
    } else {
        wl->wl_proxy_marshal(p, opcode);
        wl->wl_proxy_destroy(p);
    }
}

static struct X3dWlProxy *wl_bind_global(X3dWaylandState *wl, uint32_t name,
                                         const X3dWlInterface *iface, uint32_t version)
{
    if (wl->wl_proxy_marshal_flags) {
        return wl->wl_proxy_marshal_flags(wl->registry, 0u /* WL_REGISTRY_BIND */,
                                          iface, version, 0u,
                                          name, iface->name, version, NULL);
    }
    return wl->wl_proxy_marshal_constructor_versioned(wl->registry, 0u /* WL_REGISTRY_BIND */,
                                                      iface, version,
                                                      name, iface->name, version, NULL);
}

static void wl_on_buffer_release(void *data, struct X3dWlProxy *buffer)
{
    (void)buffer;
    X3dWlShmSlot *slot = (X3dWlShmSlot *)data;
    if (slot) slot->busy = false;
}

typedef struct {
    void (*release)(void *, struct X3dWlProxy *);
} X3dWlBufferListener;

static const X3dWlBufferListener g_x3d_wl_buffer_listener = {
    wl_on_buffer_release
};

static void wl_on_xdg_wm_ping(void *data, struct X3dWlProxy *wm_base, uint32_t serial)
{
    X3dWaylandState *wl = (X3dWaylandState *)data;
    if (!wl || !wm_base) return;
    if (wl->wl_proxy_marshal_flags) {
        (void)wl->wl_proxy_marshal_flags(wm_base, 3u /* pong */, NULL, 1u, 0u, serial);
    } else {
        wl->wl_proxy_marshal(wm_base, 3u /* pong */, serial);
    }
}

typedef struct {
    void (*ping)(void *, struct X3dWlProxy *, uint32_t);
} X3dXdgWmListener;

static const X3dXdgWmListener g_x3d_xdg_wm_listener = {
    wl_on_xdg_wm_ping
};

static void wl_on_xdg_surface_configure(void *data, struct X3dWlProxy *xdg_surf, uint32_t serial)
{
    X3dWaylandState *wl = (X3dWaylandState *)data;
    if (!wl || !xdg_surf) return;
    if (wl->wl_proxy_marshal_flags) {
        (void)wl->wl_proxy_marshal_flags(xdg_surf, 4u /* ack_configure */, NULL, 1u, 0u, serial);
    } else {
        wl->wl_proxy_marshal(xdg_surf, 4u /* ack_configure */, serial);
    }
    wl->configured = true;
    if (wl->pending_w >= 16u && wl->pending_h >= 16u && wl->plat) {
        if (wl->pending_w != wl->plat->width || wl->pending_h != wl->plat->height) {
            wl->plat->width   = wl->pending_w;
            wl->plat->height  = wl->pending_h;
            wl->plat->resized = true;
        }
    }
}

typedef struct {
    void (*configure)(void *, struct X3dWlProxy *, uint32_t);
} X3dXdgSurfaceListener;

static const X3dXdgSurfaceListener g_x3d_xdg_surface_listener = {
    wl_on_xdg_surface_configure
};

static void wl_on_xdg_toplevel_configure(void *data, struct X3dWlProxy *top,
                                         int32_t width, int32_t height, X3dWlArray *states)
{
    (void)top;
    (void)states;
    X3dWaylandState *wl = (X3dWaylandState *)data;
    if (!wl) return;
    if (width >= 16 && height >= 16) {
        wl->pending_w = (uint32_t)width;
        wl->pending_h = (uint32_t)height;
    }
}

static void wl_on_xdg_toplevel_close(void *data, struct X3dWlProxy *top)
{
    (void)top;
    X3dWaylandState *wl = (X3dWaylandState *)data;
    if (wl && wl->plat) wl->plat->should_close = true;
}

typedef struct {
    void (*configure)(void *, struct X3dWlProxy *, int32_t, int32_t, X3dWlArray *);
    void (*close)(void *, struct X3dWlProxy *);
} X3dXdgToplevelListener;

static const X3dXdgToplevelListener g_x3d_xdg_toplevel_listener = {
    wl_on_xdg_toplevel_configure,
    wl_on_xdg_toplevel_close
};

static void wl_on_shell_ping(void *data, struct X3dWlProxy *sh_surf, uint32_t serial)
{
    X3dWaylandState *wl = (X3dWaylandState *)data;
    if (!wl || !sh_surf) return;
    if (wl->wl_proxy_marshal_flags) {
        (void)wl->wl_proxy_marshal_flags(sh_surf, 0u /* pong */, NULL, 1u, 0u, serial);
    } else {
        wl->wl_proxy_marshal(sh_surf, 0u /* pong */, serial);
    }
}

static void wl_on_shell_configure(void *data, struct X3dWlProxy *sh_surf,
                                  uint32_t edges, int32_t width, int32_t height)
{
    (void)sh_surf;
    (void)edges;
    X3dWaylandState *wl = (X3dWaylandState *)data;
    if (!wl || !wl->plat) return;
    if (width >= 16 && height >= 16) {
        uint32_t nw = (uint32_t)width;
        uint32_t nh = (uint32_t)height;
        if (nw != wl->plat->width || nh != wl->plat->height) {
            wl->plat->width   = nw;
            wl->plat->height  = nh;
            wl->plat->resized = true;
        }
    }
}

static void wl_on_shell_popup_done(void *data, struct X3dWlProxy *sh_surf)
{
    (void)data;
    (void)sh_surf;
}

typedef struct {
    void (*ping)(void *, struct X3dWlProxy *, uint32_t);
    void (*configure)(void *, struct X3dWlProxy *, uint32_t, int32_t, int32_t);
    void (*popup_done)(void *, struct X3dWlProxy *);
} X3dWlShellSurfaceListener;

static const X3dWlShellSurfaceListener g_x3d_shell_surface_listener = {
    wl_on_shell_ping,
    wl_on_shell_configure,
    wl_on_shell_popup_done
};

static void wl_on_ptr_enter(void *data, struct X3dWlProxy *ptr, uint32_t serial,
                            struct X3dWlProxy *surf, int32_t sx_fixed, int32_t sy_fixed)
{
    (void)ptr;
    (void)serial;
    (void)surf;
    X3dWaylandState *wl = (X3dWaylandState *)data;
    if (!wl) return;
    wl->ptr_x = (double)sx_fixed / 256.0;
    wl->ptr_y = (double)sy_fixed / 256.0;
}

static void wl_on_ptr_leave(void *data, struct X3dWlProxy *ptr, uint32_t serial,
                            struct X3dWlProxy *surf)
{
    (void)ptr;
    (void)serial;
    (void)surf;
    X3dWaylandState *wl = (X3dWaylandState *)data;
    if (wl) wl->dragging = false;
}

static void wl_on_ptr_motion(void *data, struct X3dWlProxy *ptr, uint32_t time_ms,
                             int32_t sx_fixed, int32_t sy_fixed)
{
    (void)ptr;
    (void)time_ms;
    X3dWaylandState *wl = (X3dWaylandState *)data;
    if (!wl || !wl->plat) return;
    wl->ptr_x = (double)sx_fixed / 256.0;
    wl->ptr_y = (double)sy_fixed / 256.0;
    if (wl->dragging) {
        double dx = wl->ptr_x - wl->last_mx;
        double dy = wl->ptr_y - wl->last_my;
        wl->last_mx = wl->ptr_x;
        wl->last_my = wl->ptr_y;
        wl->plat->orbit_yaw += (float)dx * 0.008f;
        wl->plat->orbit_pitch = clamp_f32(wl->plat->orbit_pitch + (float)dy * 0.008f,
                                          -1.45f, 1.45f);
    }
}

static void wl_on_ptr_button(void *data, struct X3dWlProxy *ptr, uint32_t serial,
                             uint32_t time_ms, uint32_t button, uint32_t state)
{
    (void)ptr;
    (void)serial;
    (void)time_ms;
    X3dWaylandState *wl = (X3dWaylandState *)data;
    if (!wl) return;
    if (button == BTN_LEFT) {
        wl->dragging = (state == 1u);
        wl->last_mx  = wl->ptr_x;
        wl->last_my  = wl->ptr_y;
    }
}

static void wl_on_ptr_axis(void *data, struct X3dWlProxy *ptr, uint32_t time_ms,
                           uint32_t axis, int32_t value_fixed)
{
    (void)ptr;
    (void)time_ms;
    X3dWaylandState *wl = (X3dWaylandState *)data;
    if (!wl || !wl->plat || axis != 0u /* vertical scroll */) return;
    double step = (double)value_fixed / 256.0;
    wl->plat->camera_distance = clamp_f32(
        wl->plat->camera_distance * (1.0f + (float)step * 0.008f),
        wl->plat->min_distance, wl->plat->max_distance);
}

typedef struct {
    void (*enter)(void *, struct X3dWlProxy *, uint32_t, struct X3dWlProxy *, int32_t, int32_t);
    void (*leave)(void *, struct X3dWlProxy *, uint32_t, struct X3dWlProxy *);
    void (*motion)(void *, struct X3dWlProxy *, uint32_t, int32_t, int32_t);
    void (*button)(void *, struct X3dWlProxy *, uint32_t, uint32_t, uint32_t, uint32_t);
    void (*axis)(void *, struct X3dWlProxy *, uint32_t, uint32_t, int32_t);
} X3dWlPointerListener;

static const X3dWlPointerListener g_x3d_pointer_listener = {
    wl_on_ptr_enter,
    wl_on_ptr_leave,
    wl_on_ptr_motion,
    wl_on_ptr_button,
    wl_on_ptr_axis
};

static void wl_on_kbd_keymap(void *data, struct X3dWlProxy *kbd, uint32_t format,
                             int32_t fd, uint32_t size)
{
    (void)data;
    (void)kbd;
    (void)format;
    (void)size;
    if (fd >= 0) close(fd);
}

static void wl_on_kbd_enter(void *data, struct X3dWlProxy *kbd, uint32_t serial,
                            struct X3dWlProxy *surf, X3dWlArray *keys)
{
    (void)data;
    (void)kbd;
    (void)serial;
    (void)surf;
    (void)keys;
}

static void wl_on_kbd_leave(void *data, struct X3dWlProxy *kbd, uint32_t serial,
                            struct X3dWlProxy *surf)
{
    (void)data;
    (void)kbd;
    (void)serial;
    (void)surf;
}

static void wl_on_kbd_key(void *data, struct X3dWlProxy *kbd, uint32_t serial,
                          uint32_t time_ms, uint32_t key, uint32_t state)
{
    (void)kbd;
    (void)serial;
    (void)time_ms;
    X3dWaylandState *wl = (X3dWaylandState *)data;
    if (!wl || !wl->plat || state != 1u) return;
    if (key == KEY_ESC || key == KEY_Q) {
        wl->plat->should_close = true;
    } else if (key == KEY_SPACE) {
        wl->plat->paused = !wl->plat->paused;
    }
}

static void wl_on_kbd_modifiers(void *data, struct X3dWlProxy *kbd, uint32_t serial,
                                uint32_t dep, uint32_t lat, uint32_t lck, uint32_t grp)
{
    (void)data;
    (void)kbd;
    (void)serial;
    (void)dep;
    (void)lat;
    (void)lck;
    (void)grp;
}

typedef struct {
    void (*keymap)(void *, struct X3dWlProxy *, uint32_t, int32_t, uint32_t);
    void (*enter)(void *, struct X3dWlProxy *, uint32_t, struct X3dWlProxy *, X3dWlArray *);
    void (*leave)(void *, struct X3dWlProxy *, uint32_t, struct X3dWlProxy *);
    void (*key)(void *, struct X3dWlProxy *, uint32_t, uint32_t, uint32_t, uint32_t);
    void (*modifiers)(void *, struct X3dWlProxy *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
} X3dWlKeyboardListener;

static const X3dWlKeyboardListener g_x3d_keyboard_listener = {
    wl_on_kbd_keymap,
    wl_on_kbd_enter,
    wl_on_kbd_leave,
    wl_on_kbd_key,
    wl_on_kbd_modifiers
};

static void wl_on_seat_capabilities(void *data, struct X3dWlProxy *seat, uint32_t caps)
{
    X3dWaylandState *wl = (X3dWaylandState *)data;
    if (!wl || !seat) return;

    if ((caps & 1u /* WL_SEAT_CAPABILITY_POINTER */) != 0u && !wl->pointer) {
        if (wl->wl_proxy_marshal_flags) {
            wl->pointer = wl->wl_proxy_marshal_flags(seat, 0u, wl->iface_pointer, 1u, 0u, NULL);
        } else {
            wl->pointer = wl->wl_proxy_marshal_constructor(seat, 0u, wl->iface_pointer, NULL);
        }
        if (wl->pointer) {
            (void)wl->wl_proxy_add_listener(wl->pointer, &g_x3d_pointer_listener, wl);
        }
    }
    if ((caps & 2u /* WL_SEAT_CAPABILITY_KEYBOARD */) != 0u && !wl->keyboard) {
        if (wl->wl_proxy_marshal_flags) {
            wl->keyboard = wl->wl_proxy_marshal_flags(seat, 1u, wl->iface_keyboard, 1u, 0u, NULL);
        } else {
            wl->keyboard = wl->wl_proxy_marshal_constructor(seat, 1u, wl->iface_keyboard, NULL);
        }
        if (wl->keyboard) {
            (void)wl->wl_proxy_add_listener(wl->keyboard, &g_x3d_keyboard_listener, wl);
        }
    }
}

typedef struct {
    void (*capabilities)(void *, struct X3dWlProxy *, uint32_t);
} X3dWlSeatListener;

static const X3dWlSeatListener g_x3d_seat_listener = {
    wl_on_seat_capabilities
};

static void wl_on_registry_global(void *data, struct X3dWlProxy *reg, uint32_t name,
                                  const char *iface, uint32_t version)
{
    (void)reg;
    X3dWaylandState *wl = (X3dWaylandState *)data;
    if (!wl || !iface) return;

    if (strcmp(iface, "wl_compositor") == 0 && !wl->compositor) {
        uint32_t v = version >= 3u ? 3u : version;
        wl->compositor = wl_bind_global(wl, name, wl->iface_compositor, v);
    } else if (strcmp(iface, "wl_shm") == 0 && !wl->shm) {
        wl->shm = wl_bind_global(wl, name, wl->iface_shm, 1u);
    } else if (strcmp(iface, "xdg_wm_base") == 0 && !wl->xdg_wm_base) {
        wl->xdg_wm_base = wl_bind_global(wl, name, &g_x3d_xdg_wm_base_interface, 1u);
        if (wl->xdg_wm_base) {
            (void)wl->wl_proxy_add_listener(wl->xdg_wm_base, &g_x3d_xdg_wm_listener, wl);
        }
    } else if (strcmp(iface, "wl_shell") == 0 && !wl->wl_shell && wl->iface_shell) {
        wl->wl_shell = wl_bind_global(wl, name, wl->iface_shell, 1u);
    } else if (strcmp(iface, "wl_seat") == 0 && !wl->seat) {
        wl->seat = wl_bind_global(wl, name, wl->iface_seat, 1u);
        if (wl->seat) {
            (void)wl->wl_proxy_add_listener(wl->seat, &g_x3d_seat_listener, wl);
        }
    }
}

static void wl_on_registry_remove(void *data, struct X3dWlProxy *reg, uint32_t name)
{
    (void)data;
    (void)reg;
    (void)name;
}

typedef struct {
    void (*global)(void *, struct X3dWlProxy *, uint32_t, const char *, uint32_t);
    void (*global_remove)(void *, struct X3dWlProxy *, uint32_t);
} X3dWlRegistryListener;

static const X3dWlRegistryListener g_x3d_registry_listener = {
    wl_on_registry_global,
    wl_on_registry_remove
};

static int wl_create_anon_shm_fd(size_t bytes)
{
    int fd = -1;
    void *self = dlopen(NULL, RTLD_LAZY);
    if (self) {
        int (*fn_memfd)(const char *, unsigned int) = NULL;
        void *sym = dlsym(self, "memfd_create");
        if (sym) {
            memcpy(&fn_memfd, &sym, sizeof(fn_memfd));
            fd = fn_memfd("xuper3d-wl-shm", 1u /* MFD_CLOEXEC */);
        }
        dlclose(self);
    }
    if (fd < 0) {
        const char *rt = getenv("XDG_RUNTIME_DIR");
        if (!rt || !rt[0]) rt = "/dev/shm";
        char tmpl[256];
        snprintf(tmpl, sizeof(tmpl), "%s/xuper3d-wl-XXXXXX", rt);
        fd = mkstemp(tmpl);
        if (fd >= 0) {
            (void)unlink(tmpl);
            int fl = fcntl(fd, F_GETFD);
            if (fl >= 0) (void)fcntl(fd, F_SETFD, fl | FD_CLOEXEC);
        }
    }
    if (fd < 0) return -1;
    if (ftruncate(fd, (off_t)bytes) != 0) {
        close(fd);
        return -1;
    }
    return fd;
}

static void wl_release_shm(X3dWaylandState *wl)
{
    for (int i = 0; i < 2; ++i) {
        if (wl->slots[i].buffer) {
            wl_send_destroy_req(wl, wl->slots[i].buffer, 0u /* WL_BUFFER_DESTROY */);
            wl->slots[i].buffer = NULL;
        }
        wl->slots[i].pixels = NULL;
        wl->slots[i].busy   = false;
    }
    if (wl->shm_pool) {
        wl_send_destroy_req(wl, wl->shm_pool, 1u /* WL_SHM_POOL_DESTROY */);
        wl->shm_pool = NULL;
    }
    if (wl->shm_map && wl->shm_map != MAP_FAILED && wl->shm_bytes > 0u) {
        (void)munmap(wl->shm_map, wl->shm_bytes);
    }
    wl->shm_map   = NULL;
    wl->shm_bytes = 0u;
    if (wl->shm_fd >= 0) {
        close(wl->shm_fd);
        wl->shm_fd = -1;
    }
    wl->buf_w = 0u;
    wl->buf_h = 0u;
}

static bool wl_ensure_shm_buffers(X3dWaylandState *wl, uint32_t w, uint32_t h)
{
    if (wl->shm_map && wl->buf_w == w && wl->buf_h == h &&
        wl->slots[0].buffer && wl->slots[1].buffer) {
        return true;
    }
    wl_release_shm(wl);

    size_t frame_bytes = (size_t)w * (size_t)h * 4u;
    size_t pool_bytes  = frame_bytes * 2u;
    int fd = wl_create_anon_shm_fd(pool_bytes);
    if (fd < 0) return false;

    void *map = mmap(NULL, pool_bytes, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (map == MAP_FAILED) {
        close(fd);
        return false;
    }

    struct X3dWlProxy *pool = NULL;
    if (wl->wl_proxy_marshal_flags) {
        pool = wl->wl_proxy_marshal_flags(wl->shm, 0u /* create_pool */,
                                          wl->iface_shm_pool, 1u, 0u,
                                          NULL, (int32_t)fd, (int32_t)pool_bytes);
    } else {
        pool = wl->wl_proxy_marshal_constructor(wl->shm, 0u /* create_pool */,
                                                wl->iface_shm_pool,
                                                NULL, (int32_t)fd, (int32_t)pool_bytes);
    }
    if (!pool) {
        (void)munmap(map, pool_bytes);
        close(fd);
        return false;
    }

    wl->shm_fd    = fd;
    wl->shm_map   = (uint8_t *)map;
    wl->shm_bytes = pool_bytes;
    wl->shm_pool  = pool;
    wl->buf_w     = w;
    wl->buf_h     = h;
    wl->cur_slot  = 0u;

    for (int i = 0; i < 2; ++i) {
        int32_t offset = (int32_t)((size_t)i * frame_bytes);
        int32_t stride = (int32_t)(w * 4u);
        uint32_t fmt   = 1u; /* WL_SHM_FORMAT_XRGB8888 */
        struct X3dWlProxy *buf = NULL;
        if (wl->wl_proxy_marshal_flags) {
            buf = wl->wl_proxy_marshal_flags(pool, 0u /* create_buffer */,
                                             wl->iface_buffer, 1u, 0u,
                                             NULL, offset, (int32_t)w, (int32_t)h, stride, fmt);
        } else {
            buf = wl->wl_proxy_marshal_constructor(pool, 0u /* create_buffer */,
                                                   wl->iface_buffer,
                                                   NULL, offset, (int32_t)w, (int32_t)h, stride, fmt);
        }
        if (!buf) {
            wl_release_shm(wl);
            return false;
        }
        wl->slots[i].buffer = buf;
        wl->slots[i].pixels = wl->shm_map + (size_t)offset;
        wl->slots[i].busy   = false;
        wl->slots[i].owner  = wl;
        (void)wl->wl_proxy_add_listener(buf, &g_x3d_wl_buffer_listener, &wl->slots[i]);
    }
    return true;
}

static void wl_backend_close(X3dWaylandState *wl)
{
    if (!wl) return;
    wl_release_shm(wl);
    if (wl->pointer)       wl->wl_proxy_destroy(wl->pointer);
    if (wl->keyboard)      wl->wl_proxy_destroy(wl->keyboard);
    if (wl->seat)          wl->wl_proxy_destroy(wl->seat);
    if (wl->xdg_toplevel)  wl_send_destroy_req(wl, wl->xdg_toplevel, 0u);
    if (wl->xdg_surface)   wl_send_destroy_req(wl, wl->xdg_surface, 0u);
    if (wl->shell_surface) wl->wl_proxy_destroy(wl->shell_surface);
    if (wl->surface)       wl_send_destroy_req(wl, wl->surface, 0u);
    if (wl->xdg_wm_base)   wl_send_destroy_req(wl, wl->xdg_wm_base, 0u);
    if (wl->wl_shell)      wl->wl_proxy_destroy(wl->wl_shell);
    if (wl->shm)           wl->wl_proxy_destroy(wl->shm);
    if (wl->compositor)    wl->wl_proxy_destroy(wl->compositor);
    if (wl->registry)      wl->wl_proxy_destroy(wl->registry);
    if (wl->display) {
        (void)wl->wl_display_flush(wl->display);
        wl->wl_display_disconnect(wl->display);
    }
    if (wl->lib) dlclose(wl->lib);
    free(wl);
}

static void wl_backend_set_title(X3dWaylandState *wl, const char *title)
{
    if (!wl || !title) return;
    if (wl->xdg_toplevel) {
        if (wl->wl_proxy_marshal_flags) {
            (void)wl->wl_proxy_marshal_flags(wl->xdg_toplevel, 2u /* set_title */, NULL, 1u, 0u, title);
        } else {
            wl->wl_proxy_marshal(wl->xdg_toplevel, 2u /* set_title */, title);
        }
    } else if (wl->shell_surface) {
        if (wl->wl_proxy_marshal_flags) {
            (void)wl->wl_proxy_marshal_flags(wl->shell_surface, 8u /* set_title */, NULL, 1u, 0u, title);
        } else {
            wl->wl_proxy_marshal(wl->shell_surface, 8u /* set_title */, title);
        }
    }
}

static bool wl_backend_open(X3dPlatform *plat, X3dWaylandState **out_wl)
{
    *out_wl = NULL;
    const char *wd = getenv("WAYLAND_DISPLAY");
    const char *ws = getenv("WAYLAND_SOCKET");
    if (plat->config.linux_display == X3D_LINUX_DISPLAY_AUTO &&
        (!wd || !wd[0]) && (!ws || !ws[0])) {
        return false;
    }

    X3dWaylandState *wl = (X3dWaylandState *)calloc(1u, sizeof(X3dWaylandState));
    if (!wl) return false;
    wl->plat   = plat;
    wl->shm_fd = -1;

    wl->lib = dlopen("libwayland-client.so.0", RTLD_LAZY | RTLD_LOCAL);
    if (!wl->lib) wl->lib = dlopen("libwayland-client.so", RTLD_LAZY | RTLD_LOCAL);
    if (!wl->lib) {
        free(wl);
        return false;
    }

#define X3D_WL_FN(name) do { \
    void *_s = dlsym(wl->lib, #name); \
    if (!_s) { dlclose(wl->lib); free(wl); return false; } \
    memcpy(&wl->name, &_s, sizeof(wl->name)); \
} while (0)
    X3D_WL_FN(wl_display_connect);
    X3D_WL_FN(wl_display_disconnect);
    X3D_WL_FN(wl_display_dispatch);
    X3D_WL_FN(wl_display_dispatch_pending);
    X3D_WL_FN(wl_display_roundtrip);
    X3D_WL_FN(wl_display_flush);
    X3D_WL_FN(wl_display_get_fd);
    X3D_WL_FN(wl_display_prepare_read);
    X3D_WL_FN(wl_display_read_events);
    X3D_WL_FN(wl_display_cancel_read);
    X3D_WL_FN(wl_proxy_add_listener);
    X3D_WL_FN(wl_proxy_destroy);
#undef X3D_WL_FN

    void *s_mf = dlsym(wl->lib, "wl_proxy_marshal_flags");
    if (s_mf) memcpy(&wl->wl_proxy_marshal_flags, &s_mf, sizeof(s_mf));
    void *s_m  = dlsym(wl->lib, "wl_proxy_marshal");
    if (s_m)  memcpy(&wl->wl_proxy_marshal, &s_m, sizeof(s_m));
    void *s_mc = dlsym(wl->lib, "wl_proxy_marshal_constructor");
    if (s_mc) memcpy(&wl->wl_proxy_marshal_constructor, &s_mc, sizeof(s_mc));
    void *s_mv = dlsym(wl->lib, "wl_proxy_marshal_constructor_versioned");
    if (s_mv) memcpy(&wl->wl_proxy_marshal_constructor_versioned, &s_mv, sizeof(s_mv));
    void *s_gv = dlsym(wl->lib, "wl_proxy_get_version");
    if (s_gv) memcpy(&wl->wl_proxy_get_version, &s_gv, sizeof(s_gv));

    if (!wl->wl_proxy_marshal_flags &&
        (!wl->wl_proxy_marshal || !wl->wl_proxy_marshal_constructor ||
         !wl->wl_proxy_marshal_constructor_versioned)) {
        dlclose(wl->lib);
        free(wl);
        return false;
    }

    wl->iface_registry      = (const X3dWlInterface *)dlsym(wl->lib, "wl_registry_interface");
    wl->iface_compositor    = (const X3dWlInterface *)dlsym(wl->lib, "wl_compositor_interface");
    wl->iface_shm           = (const X3dWlInterface *)dlsym(wl->lib, "wl_shm_interface");
    wl->iface_shm_pool      = (const X3dWlInterface *)dlsym(wl->lib, "wl_shm_pool_interface");
    wl->iface_buffer        = (const X3dWlInterface *)dlsym(wl->lib, "wl_buffer_interface");
    wl->iface_surface       = (const X3dWlInterface *)dlsym(wl->lib, "wl_surface_interface");
    wl->iface_seat          = (const X3dWlInterface *)dlsym(wl->lib, "wl_seat_interface");
    wl->iface_pointer       = (const X3dWlInterface *)dlsym(wl->lib, "wl_pointer_interface");
    wl->iface_keyboard      = (const X3dWlInterface *)dlsym(wl->lib, "wl_keyboard_interface");
    wl->iface_shell         = (const X3dWlInterface *)dlsym(wl->lib, "wl_shell_interface");
    wl->iface_shell_surface = (const X3dWlInterface *)dlsym(wl->lib, "wl_shell_surface_interface");

    if (!wl->iface_registry || !wl->iface_compositor || !wl->iface_shm ||
        !wl->iface_shm_pool || !wl->iface_buffer || !wl->iface_surface ||
        !wl->iface_seat || !wl->iface_pointer || !wl->iface_keyboard) {
        dlclose(wl->lib);
        free(wl);
        return false;
    }
    g_x3d_xdg_get_surface_types[1] = wl->iface_surface;

    wl->display = wl->wl_display_connect(NULL);
    if (!wl->display) {
        dlclose(wl->lib);
        free(wl);
        return false;
    }

    if (wl->wl_proxy_marshal_flags) {
        wl->registry = wl->wl_proxy_marshal_flags((struct X3dWlProxy *)wl->display,
                                                  1u /* WL_DISPLAY_GET_REGISTRY */,
                                                  wl->iface_registry, 1u, 0u, NULL);
    } else {
        wl->registry = wl->wl_proxy_marshal_constructor((struct X3dWlProxy *)wl->display,
                                                        1u /* WL_DISPLAY_GET_REGISTRY */,
                                                        wl->iface_registry, NULL);
    }
    if (!wl->registry) {
        wl_backend_close(wl);
        return false;
    }
    (void)wl->wl_proxy_add_listener(wl->registry, &g_x3d_registry_listener, wl);
    if (wl->wl_display_roundtrip(wl->display) < 0 || !wl->compositor || !wl->shm ||
        (!wl->xdg_wm_base && !wl->wl_shell)) {
        wl_backend_close(wl);
        return false;
    }

    uint32_t cver = wl->wl_proxy_get_version ? wl->wl_proxy_get_version(wl->compositor) : 1u;
    if (wl->wl_proxy_marshal_flags) {
        wl->surface = wl->wl_proxy_marshal_flags(wl->compositor, 0u /* create_surface */,
                                                 wl->iface_surface, cver, 0u, NULL);
    } else {
        wl->surface = wl->wl_proxy_marshal_constructor(wl->compositor, 0u /* create_surface */,
                                                       wl->iface_surface, NULL);
    }
    if (!wl->surface) {
        wl_backend_close(wl);
        return false;
    }

    if (wl->xdg_wm_base) {
        if (wl->wl_proxy_marshal_flags) {
            wl->xdg_surface = wl->wl_proxy_marshal_flags(wl->xdg_wm_base, 2u /* get_xdg_surface */,
                                                         &g_x3d_xdg_surface_interface, 1u, 0u,
                                                         NULL, wl->surface);
        } else {
            wl->xdg_surface = wl->wl_proxy_marshal_constructor(wl->xdg_wm_base, 2u /* get_xdg_surface */,
                                                               &g_x3d_xdg_surface_interface,
                                                               NULL, wl->surface);
        }
        if (!wl->xdg_surface) {
            wl_backend_close(wl);
            return false;
        }
        (void)wl->wl_proxy_add_listener(wl->xdg_surface, &g_x3d_xdg_surface_listener, wl);

        if (wl->wl_proxy_marshal_flags) {
            wl->xdg_toplevel = wl->wl_proxy_marshal_flags(wl->xdg_surface, 1u /* get_toplevel */,
                                                          &g_x3d_xdg_toplevel_interface, 1u, 0u, NULL);
        } else {
            wl->xdg_toplevel = wl->wl_proxy_marshal_constructor(wl->xdg_surface, 1u /* get_toplevel */,
                                                                &g_x3d_xdg_toplevel_interface, NULL);
        }
        if (!wl->xdg_toplevel) {
            wl_backend_close(wl);
            return false;
        }
        (void)wl->wl_proxy_add_listener(wl->xdg_toplevel, &g_x3d_xdg_toplevel_listener, wl);
        wl_backend_set_title(wl, plat->config.title);
        if (wl->wl_proxy_marshal_flags) {
            (void)wl->wl_proxy_marshal_flags(wl->xdg_toplevel, 3u /* set_app_id */, NULL, 1u, 0u, "xuper3d");
            (void)wl->wl_proxy_marshal_flags(wl->surface, 6u /* commit */, NULL, cver, 0u);
        } else {
            wl->wl_proxy_marshal(wl->xdg_toplevel, 3u /* set_app_id */, "xuper3d");
            wl->wl_proxy_marshal(wl->surface, 6u /* commit */);
        }
        (void)wl->wl_display_roundtrip(wl->display);
    } else if (wl->wl_shell && wl->iface_shell_surface) {
        if (wl->wl_proxy_marshal_flags) {
            wl->shell_surface = wl->wl_proxy_marshal_flags(wl->wl_shell, 0u /* get_shell_surface */,
                                                           wl->iface_shell_surface, 1u, 0u,
                                                           NULL, wl->surface);
        } else {
            wl->shell_surface = wl->wl_proxy_marshal_constructor(wl->wl_shell, 0u /* get_shell_surface */,
                                                                 wl->iface_shell_surface,
                                                                 NULL, wl->surface);
        }
        if (!wl->shell_surface) {
            wl_backend_close(wl);
            return false;
        }
        (void)wl->wl_proxy_add_listener(wl->shell_surface, &g_x3d_shell_surface_listener, wl);
        if (wl->wl_proxy_marshal_flags) {
            (void)wl->wl_proxy_marshal_flags(wl->shell_surface, 3u /* set_toplevel */, NULL, 1u, 0u);
        } else {
            wl->wl_proxy_marshal(wl->shell_surface, 3u /* set_toplevel */);
        }
        wl_backend_set_title(wl, plat->config.title);
        wl->configured = true;
        (void)wl->wl_display_roundtrip(wl->display);
    }

    *out_wl = wl;
    return true;
}

static void wl_backend_poll(X3dWaylandState *wl)
{
    if (!wl || !wl->display) return;
    while (wl->wl_display_prepare_read(wl->display) != 0) {
        if (wl->wl_display_dispatch_pending(wl->display) < 0) {
            wl->plat->should_close = true;
            return;
        }
    }
    (void)wl->wl_display_flush(wl->display);

    struct pollfd pfd;
    pfd.fd      = wl->wl_display_get_fd(wl->display);
    pfd.events  = POLLIN;
    pfd.revents = 0;
    if (poll(&pfd, 1u, 0) > 0 && (pfd.revents & (POLLIN | POLLERR | POLLHUP)) != 0) {
        if (wl->wl_display_read_events(wl->display) < 0) {
            wl->plat->should_close = true;
            return;
        }
    } else {
        wl->wl_display_cancel_read(wl->display);
    }

    if (wl->wl_display_dispatch_pending(wl->display) < 0) {
        wl->plat->should_close = true;
    }
}

static bool wl_backend_present_rgba8(X3dWaylandState *wl, const uint8_t *rgba,
                                     uint32_t w, uint32_t h, uint32_t stride, bool flip_y)
{
    if (!wl || !wl->surface || !rgba || w == 0u || h == 0u) return false;
    if (!wl_ensure_shm_buffers(wl, w, h)) return false;

    uint32_t idx = wl->cur_slot & 1u;
    if (wl->slots[idx].busy && !wl->slots[idx ^ 1u].busy) {
        idx ^= 1u;
    }
    X3dWlShmSlot *slot = &wl->slots[idx];
    wl->cur_slot = idx ^ 1u;

    uint32_t src_stride = stride ? stride : (w * 4u);
    for (uint32_t y = 0u; y < h; ++y) {
        uint32_t sy = flip_y ? (h - 1u - y) : y;
        const uint8_t *sp = rgba + (size_t)sy * src_stride;
        uint8_t *dp = slot->pixels + (size_t)y * (size_t)w * 4u;
        for (uint32_t x = 0u; x < w; ++x) {
            dp[x * 4u + 0u] = sp[x * 4u + 2u];
            dp[x * 4u + 1u] = sp[x * 4u + 1u];
            dp[x * 4u + 2u] = sp[x * 4u + 0u];
            dp[x * 4u + 3u] = 255u;
        }
    }
    slot->busy = true;

    uint32_t sver = wl->wl_proxy_get_version ? wl->wl_proxy_get_version(wl->surface) : 1u;
    if (wl->wl_proxy_marshal_flags) {
        (void)wl->wl_proxy_marshal_flags(wl->surface, 1u /* attach */, NULL, sver, 0u, slot->buffer, 0, 0);
        (void)wl->wl_proxy_marshal_flags(wl->surface, 2u /* damage */, NULL, sver, 0u, 0, 0, (int32_t)w, (int32_t)h);
        (void)wl->wl_proxy_marshal_flags(wl->surface, 6u /* commit */, NULL, sver, 0u);
    } else {
        wl->wl_proxy_marshal(wl->surface, 1u /* attach */, slot->buffer, 0, 0);
        wl->wl_proxy_marshal(wl->surface, 2u /* damage */, 0, 0, (int32_t)w, (int32_t)h);
        wl->wl_proxy_marshal(wl->surface, 6u /* commit */);
    }
    (void)wl->wl_display_flush(wl->display);
    return true;
}

/* --------------------------------------------------------------------------
 * Backend 2: Pure-C11 Linux DRM/KMS Scanout (Dynamic libdrm.so.2)
 * Connector/CRTC auto-discovery + tear-free double-buffered dumb framebuffers
 * -------------------------------------------------------------------------- */

typedef struct {
    int       count_fbs;
    uint32_t *fbs;
    int       count_crtcs;
    uint32_t *crtcs;
    int       count_connectors;
    uint32_t *connectors;
    int       count_encoders;
    uint32_t *encoders;
    uint32_t  min_width, max_width;
    uint32_t  min_height, max_height;
} X3dDrmRes;

typedef struct {
    uint32_t clock;
    uint16_t hdisplay, hsync_start, hsync_end, htotal, hskew;
    uint16_t vdisplay, vsync_start, vsync_end, vtotal, vscan;
    uint32_t vrefresh;
    uint32_t flags;
    uint32_t type;
    char     name[32];
} X3dDrmModeInfo;

typedef struct {
    uint32_t        connector_id;
    uint32_t        encoder_id;
    uint32_t        connector_type;
    uint32_t        connector_type_id;
    uint32_t        connection; /* 1 = DRM_MODE_CONNECTED */
    uint32_t        mmWidth, mmHeight;
    uint32_t        subpixel;
    int             count_modes;
    X3dDrmModeInfo *modes;
    int             count_props;
    uint32_t       *props;
    uint64_t       *prop_values;
    int             count_encoders;
    uint32_t       *encoders;
} X3dDrmConnector;

typedef struct {
    uint32_t encoder_id;
    uint32_t encoder_type;
    uint32_t crtc_id;
    uint32_t possible_crtcs;
    uint32_t possible_clones;
} X3dDrmEncoder;

typedef struct {
    uint32_t       crtc_id;
    uint32_t       buffer_id;
    uint32_t       x, y;
    uint32_t       width, height;
    int            mode_valid;
    X3dDrmModeInfo mode;
    int            gamma_size;
} X3dDrmCrtc;

typedef struct {
    uint32_t height;
    uint32_t width;
    uint32_t bpp;
    uint32_t flags;
    uint32_t handle;
    uint32_t pitch;
    uint64_t size;
} X3dDrmCreateDumb;

typedef struct {
    uint32_t handle;
    uint32_t pad;
    uint64_t offset;
} X3dDrmMapDumb;

typedef struct {
    uint32_t handle;
} X3dDrmDestroyDumb;

typedef struct {
    int version;
    void (*vblank_handler)(int, unsigned int, unsigned int, unsigned int, void *);
    void (*page_flip_handler)(int, unsigned int, unsigned int, unsigned int, void *);
    void (*page_flip_handler2)(int, unsigned int, unsigned int, unsigned int, unsigned int, void *);
    void (*sequence_handler)(int, uint64_t, uint64_t, uint64_t);
} X3dDrmEventContext;

#ifdef _IOWR
#define X3D_DRM_IOCTL_CREATE_DUMB  _IOWR('d', 0xB2, X3dDrmCreateDumb)
#define X3D_DRM_IOCTL_MAP_DUMB     _IOWR('d', 0xB3, X3dDrmMapDumb)
#define X3D_DRM_IOCTL_DESTROY_DUMB _IOWR('d', 0xB4, X3dDrmDestroyDumb)
#else
#define X3D_DRM_IOCTL_CREATE_DUMB  0xC02064B2UL
#define X3D_DRM_IOCTL_MAP_DUMB     0xC01064B3UL
#define X3D_DRM_IOCTL_DESTROY_DUMB 0xC00464B4UL
#endif

typedef struct {
    uint32_t handle;
    uint32_t fb_id;
    uint32_t pitch;
    uint64_t size;
    uint8_t *map;
} X3dDrmDumbBuf;

typedef struct {
    void           *lib;
    int             fd;
    uint32_t        conn_id;
    uint32_t        crtc_id;
    X3dDrmModeInfo  mode;
    X3dDrmCrtc     *saved_crtc;
    X3dDrmDumbBuf   bufs[2];
    uint32_t        back_idx;
    bool            crtc_armed;
    bool            can_page_flip;
    bool            flip_pending;

    int              (*drmIoctl)(int, unsigned long, void *);
    int              (*drmSetMaster)(int);
    int              (*drmDropMaster)(int);
    X3dDrmRes       *(*drmModeGetResources)(int);
    void             (*drmModeFreeResources)(X3dDrmRes *);
    X3dDrmConnector *(*drmModeGetConnector)(int, uint32_t);
    void             (*drmModeFreeConnector)(X3dDrmConnector *);
    X3dDrmEncoder   *(*drmModeGetEncoder)(int, uint32_t);
    void             (*drmModeFreeEncoder)(X3dDrmEncoder *);
    X3dDrmCrtc      *(*drmModeGetCrtc)(int, uint32_t);
    void             (*drmModeFreeCrtc)(X3dDrmCrtc *);
    int              (*drmModeSetCrtc)(int, uint32_t, uint32_t, uint32_t, uint32_t,
                                       uint32_t *, int, X3dDrmModeInfo *);
    int              (*drmModeAddFB)(int, uint32_t, uint32_t, uint8_t, uint8_t,
                                     uint32_t, uint32_t, uint32_t *);
    int              (*drmModeRmFB)(int, uint32_t);
    int              (*drmModePageFlip)(int, uint32_t, uint32_t, uint32_t, void *);
    int              (*drmHandleEvent)(int, X3dDrmEventContext *);
} X3dDrmState;

static void drm_on_page_flip(int fd, unsigned int seq, unsigned int sec,
                             unsigned int usec, void *ud)
{
    (void)fd;
    (void)seq;
    (void)sec;
    (void)usec;
    X3dDrmState *ds = (X3dDrmState *)ud;
    if (ds) ds->flip_pending = false;
}

static void drm_wait_flip(X3dDrmState *ds, int timeout_ms)
{
    if (!ds || !ds->flip_pending) return;
    X3dDrmEventContext evc;
    memset(&evc, 0, sizeof(evc));
    evc.version           = 2;
    evc.page_flip_handler = drm_on_page_flip;

    struct pollfd pfd;
    pfd.fd      = ds->fd;
    pfd.events  = POLLIN;
    pfd.revents = 0;
    if (poll(&pfd, 1u, timeout_ms) > 0 && (pfd.revents & POLLIN) != 0) {
        (void)ds->drmHandleEvent(ds->fd, &evc);
    } else {
        ds->flip_pending = false;
    }
}

static void drm_destroy_dumb(X3dDrmState *ds, X3dDrmDumbBuf *b)
{
    if (!b) return;
    if (b->fb_id && ds->drmModeRmFB) {
        (void)ds->drmModeRmFB(ds->fd, b->fb_id);
        b->fb_id = 0u;
    }
    if (b->map && b->map != MAP_FAILED && b->size > 0u) {
        (void)munmap(b->map, (size_t)b->size);
        b->map = NULL;
    }
    if (b->handle && ds->drmIoctl) {
        X3dDrmDestroyDumb dd;
        dd.handle = b->handle;
        (void)ds->drmIoctl(ds->fd, X3D_DRM_IOCTL_DESTROY_DUMB, &dd);
        b->handle = 0u;
    }
}

static bool drm_create_dumb(X3dDrmState *ds, uint32_t w, uint32_t h, X3dDrmDumbBuf *out_b)
{
    memset(out_b, 0, sizeof(*out_b));
    X3dDrmCreateDumb cd;
    memset(&cd, 0, sizeof(cd));
    cd.width  = w;
    cd.height = h;
    cd.bpp    = 32u;
    if (ds->drmIoctl(ds->fd, X3D_DRM_IOCTL_CREATE_DUMB, &cd) != 0) return false;

    out_b->handle = cd.handle;
    out_b->pitch  = cd.pitch;
    out_b->size   = cd.size;

    if (ds->drmModeAddFB(ds->fd, w, h, 24u, 32u, cd.pitch, cd.handle, &out_b->fb_id) != 0) {
        drm_destroy_dumb(ds, out_b);
        return false;
    }

    X3dDrmMapDumb md;
    memset(&md, 0, sizeof(md));
    md.handle = cd.handle;
    if (ds->drmIoctl(ds->fd, X3D_DRM_IOCTL_MAP_DUMB, &md) != 0) {
        drm_destroy_dumb(ds, out_b);
        return false;
    }

    void *map = mmap(NULL, (size_t)cd.size, PROT_READ | PROT_WRITE, MAP_SHARED,
                     ds->fd, (off_t)md.offset);
    if (map == MAP_FAILED) {
        drm_destroy_dumb(ds, out_b);
        return false;
    }
    out_b->map = (uint8_t *)map;
    memset(out_b->map, 0, (size_t)cd.size);
    return true;
}

static void drm_backend_close(X3dDrmState *ds)
{
    if (!ds) return;
    if (ds->fd >= 0) {
        drm_wait_flip(ds, 50);
        if (ds->saved_crtc && ds->saved_crtc->mode_valid && ds->drmModeSetCrtc) {
            (void)ds->drmModeSetCrtc(ds->fd, ds->saved_crtc->crtc_id, ds->saved_crtc->buffer_id,
                                     ds->saved_crtc->x, ds->saved_crtc->y,
                                     &ds->conn_id, 1, &ds->saved_crtc->mode);
        }
        if (ds->saved_crtc && ds->drmModeFreeCrtc) {
            ds->drmModeFreeCrtc(ds->saved_crtc);
        }
        drm_destroy_dumb(ds, &ds->bufs[0]);
        drm_destroy_dumb(ds, &ds->bufs[1]);
        if (ds->drmDropMaster) (void)ds->drmDropMaster(ds->fd);
        close(ds->fd);
    }
    if (ds->lib) dlclose(ds->lib);
    free(ds);
}

static bool drm_try_open_card(X3dDrmState *ds, const char *card_path, const X3dPlatform *plat)
{
    int fd = open(card_path, O_RDWR | O_CLOEXEC);
    if (fd < 0) return false;
    if (ds->drmSetMaster) (void)ds->drmSetMaster(fd);

    X3dDrmRes *res = ds->drmModeGetResources(fd);
    if (!res) {
        close(fd);
        return false;
    }

    bool found = false;
    for (int ci = 0; ci < res->count_connectors && !found; ++ci) {
        X3dDrmConnector *conn = ds->drmModeGetConnector(fd, res->connectors[ci]);
        if (!conn) continue;
        if (conn->connection == 1u /* DRM_MODE_CONNECTED */ && conn->count_modes > 0) {
            int best_mi = 0;
            for (int mi = 0; mi < conn->count_modes; ++mi) {
                if (plat->config.width_explicit && plat->config.height_explicit &&
                    conn->modes[mi].hdisplay == plat->width &&
                    conn->modes[mi].vdisplay == plat->height) {
                    best_mi = mi;
                    break;
                }
                if ((conn->modes[mi].type & (1u << 3) /* DRM_MODE_TYPE_PREFERRED */) != 0u) {
                    best_mi = mi;
                    break;
                }
            }

            uint32_t crtc_id = 0u;
            if (conn->encoder_id) {
                X3dDrmEncoder *enc = ds->drmModeGetEncoder(fd, conn->encoder_id);
                if (enc) {
                    crtc_id = enc->crtc_id;
                    ds->drmModeFreeEncoder(enc);
                }
            }
            for (int ei = 0; ei < conn->count_encoders && crtc_id == 0u; ++ei) {
                X3dDrmEncoder *enc = ds->drmModeGetEncoder(fd, conn->encoders[ei]);
                if (!enc) continue;
                for (int k = 0; k < res->count_crtcs; ++k) {
                    if ((enc->possible_crtcs & (1u << k)) != 0u) {
                        crtc_id = res->crtcs[k];
                        break;
                    }
                }
                ds->drmModeFreeEncoder(enc);
            }

            if (crtc_id != 0u) {
                ds->fd      = fd;
                ds->conn_id = conn->connector_id;
                ds->crtc_id = crtc_id;
                ds->mode    = conn->modes[best_mi];
                found       = true;
            }
        }
        ds->drmModeFreeConnector(conn);
    }

    ds->drmModeFreeResources(res);
    if (!found) {
        if (ds->drmDropMaster) (void)ds->drmDropMaster(fd);
        close(fd);
        return false;
    }

    ds->saved_crtc    = ds->drmModeGetCrtc(fd, ds->crtc_id);
    ds->can_page_flip = (ds->drmModePageFlip != NULL && ds->drmHandleEvent != NULL);
    if (!drm_create_dumb(ds, ds->mode.hdisplay, ds->mode.vdisplay, &ds->bufs[0]) ||
        !drm_create_dumb(ds, ds->mode.hdisplay, ds->mode.vdisplay, &ds->bufs[1])) {
        drm_destroy_dumb(ds, &ds->bufs[0]);
        drm_destroy_dumb(ds, &ds->bufs[1]);
        if (ds->saved_crtc) ds->drmModeFreeCrtc(ds->saved_crtc);
        ds->saved_crtc = NULL;
        if (ds->drmDropMaster) (void)ds->drmDropMaster(fd);
        close(fd);
        ds->fd = -1;
        return false;
    }
    return true;
}

static bool drm_backend_open(X3dPlatform *plat, X3dDrmState **out_ds)
{
    *out_ds = NULL;
    X3dDrmState *ds = (X3dDrmState *)calloc(1u, sizeof(X3dDrmState));
    if (!ds) return false;
    ds->fd = -1;

    ds->lib = dlopen("libdrm.so.2", RTLD_LAZY | RTLD_LOCAL);
    if (!ds->lib) ds->lib = dlopen("libdrm.so", RTLD_LAZY | RTLD_LOCAL);
    if (!ds->lib) {
        free(ds);
        return false;
    }

#define X3D_DRM_FN(name) do { \
    void *_s = dlsym(ds->lib, #name); \
    if (!_s) { dlclose(ds->lib); free(ds); return false; } \
    memcpy(&ds->name, &_s, sizeof(ds->name)); \
} while (0)
    X3D_DRM_FN(drmIoctl);
    X3D_DRM_FN(drmModeGetResources);
    X3D_DRM_FN(drmModeFreeResources);
    X3D_DRM_FN(drmModeGetConnector);
    X3D_DRM_FN(drmModeFreeConnector);
    X3D_DRM_FN(drmModeGetEncoder);
    X3D_DRM_FN(drmModeFreeEncoder);
    X3D_DRM_FN(drmModeGetCrtc);
    X3D_DRM_FN(drmModeFreeCrtc);
    X3D_DRM_FN(drmModeSetCrtc);
    X3D_DRM_FN(drmModeAddFB);
    X3D_DRM_FN(drmModeRmFB);
#undef X3D_DRM_FN

    void *s_sm = dlsym(ds->lib, "drmSetMaster");
    if (s_sm) memcpy(&ds->drmSetMaster, &s_sm, sizeof(s_sm));
    void *s_dm = dlsym(ds->lib, "drmDropMaster");
    if (s_dm) memcpy(&ds->drmDropMaster, &s_dm, sizeof(s_dm));
    void *s_pf = dlsym(ds->lib, "drmModePageFlip");
    if (s_pf) memcpy(&ds->drmModePageFlip, &s_pf, sizeof(s_pf));
    void *s_he = dlsym(ds->lib, "drmHandleEvent");
    if (s_he) memcpy(&ds->drmHandleEvent, &s_he, sizeof(s_he));

    const char *explicit_dev = plat->config.display_device;
    if (!explicit_dev || !explicit_dev[0]) explicit_dev = getenv("X3D_DRM_DEVICE");

    bool ok = false;
    if (explicit_dev && explicit_dev[0]) {
        ok = drm_try_open_card(ds, explicit_dev, plat);
    } else {
        for (int i = 0; i < 8 && !ok; ++i) {
            char path[32];
            snprintf(path, sizeof(path), "/dev/dri/card%d", i);
            ok = drm_try_open_card(ds, path, plat);
        }
    }
    if (!ok) {
        dlclose(ds->lib);
        free(ds);
        return false;
    }

    if (!plat->config.width_explicit)  plat->width  = ds->mode.hdisplay;
    if (!plat->config.height_explicit) plat->height = ds->mode.vdisplay;
    *out_ds = ds;
    return true;
}

static bool drm_backend_present_rgba8(X3dDrmState *ds, const uint8_t *rgba,
                                      uint32_t w, uint32_t h, uint32_t stride, bool flip_y)
{
    if (!ds || ds->fd < 0 || !rgba || w == 0u || h == 0u) return false;
    drm_wait_flip(ds, 100);

    X3dDrmDumbBuf *b = &ds->bufs[ds->back_idx & 1u];
    uint32_t dw = ds->mode.hdisplay;
    uint32_t dh = ds->mode.vdisplay;
    uint32_t src_stride = stride ? stride : (w * 4u);

    if (w == dw && h == dh) {
        for (uint32_t y = 0u; y < dh; ++y) {
            uint32_t sy = flip_y ? (h - 1u - y) : y;
            const uint8_t *sp = rgba + (size_t)sy * src_stride;
            uint8_t *dp = b->map + (size_t)y * b->pitch;
            for (uint32_t x = 0u; x < dw; ++x) {
                dp[x * 4u + 0u] = sp[x * 4u + 2u];
                dp[x * 4u + 1u] = sp[x * 4u + 1u];
                dp[x * 4u + 2u] = sp[x * 4u + 0u];
                dp[x * 4u + 3u] = 255u;
            }
        }
    } else {
        for (uint32_t y = 0u; y < dh; ++y) {
            uint32_t sy = (y * h) / dh;
            if (flip_y) sy = h - 1u - sy;
            const uint8_t *sp = rgba + (size_t)sy * src_stride;
            uint8_t *dp = b->map + (size_t)y * b->pitch;
            for (uint32_t x = 0u; x < dw; ++x) {
                uint32_t sx = (x * w) / dw;
                dp[x * 4u + 0u] = sp[sx * 4u + 2u];
                dp[x * 4u + 1u] = sp[sx * 4u + 1u];
                dp[x * 4u + 2u] = sp[sx * 4u + 0u];
                dp[x * 4u + 3u] = 255u;
            }
        }
    }

    if (!ds->crtc_armed) {
        if (ds->drmModeSetCrtc(ds->fd, ds->crtc_id, b->fb_id, 0u, 0u,
                               &ds->conn_id, 1, &ds->mode) != 0) {
            return false;
        }
        ds->crtc_armed = true;
    } else if (ds->can_page_flip) {
        /* DRM_MODE_PAGE_FLIP_EVENT = 0x01 */
        if (ds->drmModePageFlip(ds->fd, ds->crtc_id, b->fb_id, 1u, ds) == 0) {
            ds->flip_pending = true;
        } else {
            ds->can_page_flip = false;
            (void)ds->drmModeSetCrtc(ds->fd, ds->crtc_id, b->fb_id, 0u, 0u,
                                     &ds->conn_id, 1, &ds->mode);
        }
    } else {
        (void)ds->drmModeSetCrtc(ds->fd, ds->crtc_id, b->fb_id, 0u, 0u,
                                 &ds->conn_id, 1, &ds->mode);
    }

    ds->back_idx ^= 1u;
    return true;
}

/* --------------------------------------------------------------------------
 * Backend 3: Pure-C11 Linux fbdev (/dev/fb0) Scanout
 * Supports 32-bpp, 24-bpp, and 16-bpp (RGB565/arbitrary bitfields) + yoffset pan
 * -------------------------------------------------------------------------- */

typedef struct {
    int                      fd;
    struct fb_fix_screeninfo finfo;
    struct fb_var_screeninfo vinfo;
    struct fb_var_screeninfo saved_vinfo;
    uint8_t                 *fb_map;
    size_t                   map_bytes;
    uint8_t                 *shadow_buf;
    size_t                   shadow_bytes;
    bool                     can_pan;
    uint32_t                 back_page;
} X3dFbdevState;

static void fbdev_backend_close(X3dFbdevState *fb)
{
    if (!fb) return;
    if (fb->fd >= 0) {
        if (fb->can_pan) {
            (void)ioctl(fb->fd, FBIOPAN_DISPLAY, &fb->saved_vinfo);
        }
        if (fb->fb_map && fb->fb_map != MAP_FAILED && fb->map_bytes > 0u) {
            (void)munmap(fb->fb_map, fb->map_bytes);
        }
        close(fb->fd);
    }
    free(fb->shadow_buf);
    free(fb);
}

static bool fbdev_backend_open(X3dPlatform *plat, X3dFbdevState **out_fb)
{
    *out_fb = NULL;
    const char *dev_path = plat->config.display_device;
    if (!dev_path || !dev_path[0]) dev_path = getenv("X3D_FB_DEVICE");
    if (!dev_path || !dev_path[0]) dev_path = getenv("FRAMEBUFFER");
    if (!dev_path || !dev_path[0]) dev_path = "/dev/fb0";

    int fd = open(dev_path, O_RDWR | O_CLOEXEC);
    if (fd < 0) return false;

    X3dFbdevState *fb = (X3dFbdevState *)calloc(1u, sizeof(X3dFbdevState));
    if (!fb) {
        close(fd);
        return false;
    }
    fb->fd = fd;

    if (ioctl(fd, FBIOGET_FSCREENINFO, &fb->finfo) != 0 ||
        ioctl(fd, FBIOGET_VSCREENINFO, &fb->vinfo) != 0) {
        close(fd);
        free(fb);
        return false;
    }
    fb->saved_vinfo = fb->vinfo;

    uint32_t bpp = fb->vinfo.bits_per_pixel;
    if (fb->vinfo.xres == 0u || fb->vinfo.yres == 0u || fb->finfo.smem_len == 0u ||
        (bpp != 16u && bpp != 24u && bpp != 32u)) {
        close(fd);
        free(fb);
        return false;
    }

    fb->map_bytes = (size_t)fb->finfo.smem_len;
    void *map = mmap(NULL, fb->map_bytes, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (map == MAP_FAILED) {
        close(fd);
        free(fb);
        return false;
    }
    fb->fb_map = (uint8_t *)map;

    uint32_t line_bytes = fb->finfo.line_length ? fb->finfo.line_length : (fb->vinfo.xres * (bpp / 8u));
    if (fb->vinfo.yres_virtual >= fb->vinfo.yres * 2u &&
        (size_t)line_bytes * (size_t)fb->vinfo.yres * 2u <= fb->map_bytes) {
        fb->can_pan   = true;
        fb->back_page = 1u;
    } else {
        fb->shadow_bytes = (size_t)line_bytes * (size_t)fb->vinfo.yres;
        fb->shadow_buf   = (uint8_t *)calloc(1u, fb->shadow_bytes);
        if (!fb->shadow_buf) {
            (void)munmap(fb->fb_map, fb->map_bytes);
            close(fd);
            free(fb);
            return false;
        }
    }

    if (!plat->config.width_explicit)  plat->width  = fb->vinfo.xres;
    if (!plat->config.height_explicit) plat->height = fb->vinfo.yres;
    *out_fb = fb;
    return true;
}

static inline uint32_t fb_pack_chan(uint8_t v, const struct fb_bitfield *bf)
{
    if (bf->length == 0u || bf->length > 16u || bf->offset >= 32u) return 0u;
    uint32_t scaled = (bf->length >= 8u)
                          ? ((uint32_t)v << (bf->length - 8u))
                          : ((uint32_t)v >> (8u - bf->length));
    return scaled << bf->offset;
}

static bool fbdev_backend_present_rgba8(X3dFbdevState *fb, const uint8_t *rgba,
                                        uint32_t w, uint32_t h, uint32_t stride, bool flip_y)
{
    if (!fb || fb->fd < 0 || !fb->fb_map || !rgba || w == 0u || h == 0u) return false;

    uint32_t dw         = fb->vinfo.xres;
    uint32_t dh         = fb->vinfo.yres;
    uint32_t bpp        = fb->vinfo.bits_per_pixel;
    uint32_t dst_pitch  = fb->finfo.line_length ? fb->finfo.line_length : (dw * (bpp / 8u));
    uint32_t src_stride = stride ? stride : (w * 4u);

    uint8_t *dst_base = fb->shadow_buf;
    if (fb->can_pan) {
        size_t page_off = (size_t)(fb->back_page & 1u) * (size_t)dh * (size_t)dst_pitch +
                          (size_t)fb->vinfo.xoffset * (size_t)(bpp / 8u);
        dst_base = fb->fb_map + page_off;
    }

    bool fast_xrgb32 = (bpp == 32u &&
                        fb->vinfo.red.offset == 16u && fb->vinfo.red.length == 8u &&
                        fb->vinfo.green.offset == 8u && fb->vinfo.green.length == 8u &&
                        fb->vinfo.blue.offset == 0u && fb->vinfo.blue.length == 8u);
    bool fast_rgb565 = (bpp == 16u &&
                        fb->vinfo.red.offset == 11u && fb->vinfo.red.length == 5u &&
                        fb->vinfo.green.offset == 5u && fb->vinfo.green.length == 6u &&
                        fb->vinfo.blue.offset == 0u && fb->vinfo.blue.length == 5u);

    for (uint32_t y = 0u; y < dh; ++y) {
        uint32_t sy = (w == dw && h == dh) ? y : ((y * h) / dh);
        if (flip_y) sy = h - 1u - sy;
        const uint8_t *sp = rgba + (size_t)sy * src_stride;
        uint8_t *dp = dst_base + (size_t)y * dst_pitch;

        if (fast_xrgb32) {
            if (w == dw) {
                for (uint32_t x = 0u; x < dw; ++x) {
                    dp[x * 4u + 0u] = sp[x * 4u + 2u];
                    dp[x * 4u + 1u] = sp[x * 4u + 1u];
                    dp[x * 4u + 2u] = sp[x * 4u + 0u];
                    dp[x * 4u + 3u] = 255u;
                }
            } else {
                for (uint32_t x = 0u; x < dw; ++x) {
                    uint32_t sx = (x * w) / dw;
                    dp[x * 4u + 0u] = sp[sx * 4u + 2u];
                    dp[x * 4u + 1u] = sp[sx * 4u + 1u];
                    dp[x * 4u + 2u] = sp[sx * 4u + 0u];
                    dp[x * 4u + 3u] = 255u;
                }
            }
        } else if (fast_rgb565) {
            uint16_t *dp16 = (uint16_t *)dp;
            for (uint32_t x = 0u; x < dw; ++x) {
                uint32_t sx = (w == dw) ? x : ((x * w) / dw);
                uint16_t r5 = (uint16_t)(sp[sx * 4u + 0u] >> 3u);
                uint16_t g6 = (uint16_t)(sp[sx * 4u + 1u] >> 2u);
                uint16_t b5 = (uint16_t)(sp[sx * 4u + 2u] >> 3u);
                dp16[x] = (uint16_t)((r5 << 11u) | (g6 << 5u) | b5);
            }
        } else if (bpp == 32u) {
            uint32_t *dp32 = (uint32_t *)dp;
            uint32_t a_bits = fb_pack_chan(255u, &fb->vinfo.transp);
            for (uint32_t x = 0u; x < dw; ++x) {
                uint32_t sx = (w == dw) ? x : ((x * w) / dw);
                dp32[x] = fb_pack_chan(sp[sx * 4u + 0u], &fb->vinfo.red) |
                          fb_pack_chan(sp[sx * 4u + 1u], &fb->vinfo.green) |
                          fb_pack_chan(sp[sx * 4u + 2u], &fb->vinfo.blue) |
                          a_bits;
            }
        } else if (bpp == 24u) {
            bool bgr = (fb->vinfo.blue.offset == 0u);
            for (uint32_t x = 0u; x < dw; ++x) {
                uint32_t sx = (w == dw) ? x : ((x * w) / dw);
                if (bgr) {
                    dp[x * 3u + 0u] = sp[sx * 4u + 2u];
                    dp[x * 3u + 1u] = sp[sx * 4u + 1u];
                    dp[x * 3u + 2u] = sp[sx * 4u + 0u];
                } else {
                    dp[x * 3u + 0u] = sp[sx * 4u + 0u];
                    dp[x * 3u + 1u] = sp[sx * 4u + 1u];
                    dp[x * 3u + 2u] = sp[sx * 4u + 2u];
                }
            }
        } else if (bpp == 16u) {
            uint16_t *dp16 = (uint16_t *)dp;
            uint32_t a_bits = fb_pack_chan(255u, &fb->vinfo.transp);
            for (uint32_t x = 0u; x < dw; ++x) {
                uint32_t sx = (w == dw) ? x : ((x * w) / dw);
                dp16[x] = (uint16_t)(fb_pack_chan(sp[sx * 4u + 0u], &fb->vinfo.red) |
                                     fb_pack_chan(sp[sx * 4u + 1u], &fb->vinfo.green) |
                                     fb_pack_chan(sp[sx * 4u + 2u], &fb->vinfo.blue) |
                                     a_bits);
            }
        }
    }

    if (fb->can_pan) {
        fb->vinfo.yoffset = (fb->back_page & 1u) * dh;
#ifdef FBIO_WAITFORVSYNC
        {
            uint32_t crt = 0u;
            (void)ioctl(fb->fd, FBIO_WAITFORVSYNC, &crt);
        }
#endif
        if (ioctl(fb->fd, FBIOPAN_DISPLAY, &fb->vinfo) == 0) {
            fb->back_page ^= 1u;
        } else {
            /* Driver rejected pan: copy back page to offset 0 and switch to shadow mode */
            size_t copy_n = (size_t)dh * (size_t)dst_pitch;
            if (copy_n <= fb->map_bytes) memcpy(fb->fb_map, dst_base, copy_n);
            fb->can_pan = false;
            fb->shadow_bytes = copy_n;
            fb->shadow_buf = (uint8_t *)calloc(1u, copy_n);
            if (!fb->shadow_buf) return false;
        }
    } else {
        size_t base_off = (size_t)fb->vinfo.yoffset * (size_t)dst_pitch +
                          (size_t)fb->vinfo.xoffset * (size_t)(bpp / 8u);
        if (base_off + fb->shadow_bytes <= fb->map_bytes) {
            memcpy(fb->fb_map + base_off, fb->shadow_buf, fb->shadow_bytes);
        }
    }
    return true;
}

/* --------------------------------------------------------------------------
 * Unified Linux Display Dispatcher (Wayland -> DRM/KMS -> fbdev)
 * -------------------------------------------------------------------------- */

typedef struct {
    X3dLinuxDisplayKind kind;
    X3dWaylandState    *wayland;
    X3dDrmState        *drm;
    X3dFbdevState      *fbdev;
    X3dLinuxInput       input;
    bool                has_console_input;
} X3dLinuxState;

static bool native_window_open(X3dPlatform *plat)
{
    X3dLinuxState *ls = (X3dLinuxState *)calloc(1u, sizeof(X3dLinuxState));
    if (!ls) return false;

    X3dLinuxDisplayKind req = plat->config.linux_display;

    if (req == X3D_LINUX_DISPLAY_WAYLAND || req == X3D_LINUX_DISPLAY_AUTO) {
        if (wl_backend_open(plat, &ls->wayland)) {
            ls->kind = X3D_LINUX_DISPLAY_WAYLAND;
        } else if (req == X3D_LINUX_DISPLAY_WAYLAND) {
            fprintf(stderr, "[x3d_plat] Failed to connect to Wayland compositor (check WAYLAND_DISPLAY).\n");
            free(ls);
            return false;
        }
    }

    if (ls->kind == X3D_LINUX_DISPLAY_AUTO &&
        (req == X3D_LINUX_DISPLAY_DRM || req == X3D_LINUX_DISPLAY_AUTO)) {
        if (drm_backend_open(plat, &ls->drm)) {
            ls->kind = X3D_LINUX_DISPLAY_DRM;
        } else if (req == X3D_LINUX_DISPLAY_DRM) {
            fprintf(stderr, "[x3d_plat] Failed to open Linux DRM/KMS display connector.\n");
            free(ls);
            return false;
        }
    }

    if (ls->kind == X3D_LINUX_DISPLAY_AUTO &&
        (req == X3D_LINUX_DISPLAY_FBDEV || req == X3D_LINUX_DISPLAY_AUTO)) {
        if (fbdev_backend_open(plat, &ls->fbdev)) {
            ls->kind = X3D_LINUX_DISPLAY_FBDEV;
        } else if (req == X3D_LINUX_DISPLAY_FBDEV) {
            fprintf(stderr, "[x3d_plat] Failed to open Linux fbdev framebuffer device.\n");
            free(ls);
            return false;
        }
    }

    if (ls->kind == X3D_LINUX_DISPLAY_AUTO) {
        free(ls);
        fprintf(stderr, "[x3d_plat] No Wayland, DRM/KMS, or fbdev display available; running headless.\n");
        plat->headless = true;
        if (plat->config.max_frames == 0u) plat->config.max_frames = 3u;
        return true;
    }

    if (ls->kind == X3D_LINUX_DISPLAY_DRM || ls->kind == X3D_LINUX_DISPLAY_FBDEV) {
        linux_input_init(&ls->input);
        ls->has_console_input = true;
    }

    plat->active_linux_display = ls->kind;
    snprintf(plat->display_tag, sizeof(plat->display_tag), "%s",
             x3d_plat_linux_display_name(ls->kind));
    plat->native_state = ls;
    return true;
}

static void native_window_close(X3dPlatform *plat)
{
    X3dLinuxState *ls = (X3dLinuxState *)plat->native_state;
    if (!ls) return;
    if (ls->has_console_input) linux_input_shutdown(&ls->input);
    if (ls->wayland) wl_backend_close(ls->wayland);
    if (ls->drm)     drm_backend_close(ls->drm);
    if (ls->fbdev)   fbdev_backend_close(ls->fbdev);
    free(ls);
    plat->native_state = NULL;
}

static void native_window_poll(X3dPlatform *plat)
{
    X3dLinuxState *ls = (X3dLinuxState *)plat->native_state;
    if (!ls) return;
    if (ls->wayland) wl_backend_poll(ls->wayland);
    if (ls->has_console_input) linux_input_poll(&ls->input, plat);
}

static void native_window_set_title(X3dPlatform *plat, const char *title)
{
    X3dLinuxState *ls = (X3dLinuxState *)plat->native_state;
    if (ls && ls->wayland) wl_backend_set_title(ls->wayland, title);
}

static bool native_present_iosurface(X3dPlatform *plat, void *handle)
{
    (void)plat;
    (void)handle;
    return false;
}

static bool native_present_rgba8(X3dPlatform *plat, const uint8_t *rgba,
                                 uint32_t w, uint32_t h, uint32_t stride, bool flip_y)
{
    X3dLinuxState *ls = (X3dLinuxState *)plat->native_state;
    if (!ls) return false;
    switch (ls->kind) {
        case X3D_LINUX_DISPLAY_WAYLAND:
            return wl_backend_present_rgba8(ls->wayland, rgba, w, h, stride, flip_y);
        case X3D_LINUX_DISPLAY_DRM:
            return drm_backend_present_rgba8(ls->drm, rgba, w, h, stride, flip_y);
        case X3D_LINUX_DISPLAY_FBDEV:
            return fbdev_backend_present_rgba8(ls->fbdev, rgba, w, h, stride, flip_y);
        default:
            return false;
    }
}

#else /* Other POSIX targets: Headless Only */

static bool native_window_open(X3dPlatform *plat)
{
    plat->headless = true;
    if (plat->config.max_frames == 0u) plat->config.max_frames = 3u;
    return true;
}

static void native_window_close(X3dPlatform *plat) { (void)plat; }
static void native_window_poll(X3dPlatform *plat) { (void)plat; }
static void native_window_set_title(X3dPlatform *plat, const char *t) { (void)plat; (void)t; }
static bool native_present_iosurface(X3dPlatform *plat, void *h) { (void)plat; (void)h; return false; }
static bool native_present_rgba8(X3dPlatform *plat, const uint8_t *r, uint32_t w, uint32_t h,
                                 uint32_t s, bool fy)
{
    (void)plat; (void)r; (void)w; (void)h; (void)s; (void)fy;
    return false;
}

#endif

/* ==========================================================================
 * Unified Platform Lifecycle, Frame Loop & Presentation API
 * ========================================================================== */

bool x3d_plat_init(X3dPlatform *plat, const X3dPlatConfig *cfg)
{
    if (!plat || !cfg) return false;
    memset(plat, 0, sizeof(*plat));
    plat->config          = *cfg;
    plat->width           = cfg->width ? cfg->width : 960u;
    plat->height          = cfg->height ? cfg->height : 640u;
    plat->headless        = cfg->headless;
    plat->orbit_yaw       = 0.55f;
    plat->orbit_pitch     = 0.35f;
    plat->camera_distance = 4.2f;
    plat->min_distance    = 1.2f;
    plat->max_distance    = 40.0f;
    snprintf(plat->backend_tag, sizeof(plat->backend_tag), "%s",
             x3d_plat_backend_name(cfg->preferred_backend));

    if (!plat->headless) {
        if (!native_window_open(plat)) return false;
    }

    uint64_t now = x3d_plat_now_ns();
    plat->start_ns      = now;
    plat->last_frame_ns = now;
    plat->fps_window_ns = now;
    return true;
}

void x3d_plat_shutdown(X3dPlatform *plat)
{
    if (!plat) return;
    if (plat->native_state) {
        native_window_close(plat);
    }
}

void x3d_plat_set_backend_label(X3dPlatform *plat, X3dBackendKind kind, const char *renderer)
{
    if (!plat) return;
    if (plat->display_tag[0] && renderer && renderer[0]) {
        snprintf(plat->backend_tag, sizeof(plat->backend_tag), "%s | %s | %s",
                 plat->display_tag, x3d_plat_backend_name(kind), renderer);
    } else if (renderer && renderer[0]) {
        snprintf(plat->backend_tag, sizeof(plat->backend_tag), "%s | %s",
                 x3d_plat_backend_name(kind), renderer);
    } else if (plat->display_tag[0]) {
        snprintf(plat->backend_tag, sizeof(plat->backend_tag), "%s | %s",
                 plat->display_tag, x3d_plat_backend_name(kind));
    } else {
        snprintf(plat->backend_tag, sizeof(plat->backend_tag), "%s",
                 x3d_plat_backend_name(kind));
    }
}

bool x3d_plat_poll_events(X3dPlatform *plat)
{
    if (!plat) return false;
    plat->resized = false;

    if (plat->config.max_frames > 0u && plat->frame_index >= plat->config.max_frames) {
        return false;
    }

    if (!plat->headless) {
        native_window_poll(plat);
    }
    if (plat->should_close) return false;

    uint64_t now = x3d_plat_now_ns();
    if (plat->headless) {
        /* Deterministic 60 Hz step in headless test/screenshot mode */
        plat->dt_sec = 1.0 / 60.0;
        if (!plat->paused) plat->time_sec = (double)plat->frame_index * (1.0 / 60.0) + 0.65;
    } else {
        double dt = (double)(now - plat->last_frame_ns) * 1e-9;
        if (dt < 0.0 || dt > 0.25) dt = 1.0 / 60.0;
        plat->dt_sec = plat->paused ? 0.0 : dt;
        plat->time_sec += plat->dt_sec;
    }
    plat->last_frame_ns = now;
    return true;
}

void x3d_plat_end_frame(X3dPlatform *plat)
{
    if (!plat) return;
    plat->frame_index++;
    plat->fps_frame_accum++;

    if (!plat->headless) {
        uint64_t now = x3d_plat_now_ns();
        uint64_t elapsed = now - plat->fps_window_ns;
        if (elapsed >= 250000000ULL) {
            plat->fps = (double)plat->fps_frame_accum / ((double)elapsed * 1e-9);
            plat->fps_frame_accum = 0u;
            plat->fps_window_ns = now;

            char title_buf[256];
            snprintf(title_buf, sizeof(title_buf), "%s  [%s | %.1f FPS | %ux%u%s]",
                     plat->config.title, plat->backend_tag, plat->fps,
                     plat->width, plat->height, plat->paused ? " | PAUSED" : "");
            native_window_set_title(plat, title_buf);
        }
    }
}

bool x3d_plat_present_ext_surface(X3dPlatform *plat, const X3dExternalSurfaceDesc *surf)
{
    if (!plat || plat->headless) return true;
    if (!surf || surf->kind != X3D_EXT_SURFACE_IOSURFACE || !surf->handle) return false;
    return native_present_iosurface(plat, surf->handle);
}

bool x3d_plat_present_rgba8(X3dPlatform *plat, const uint8_t *rgba,
                            uint32_t width, uint32_t height,
                            uint32_t stride_bytes, bool flip_y)
{
    if (!plat || plat->headless) return true;
    return native_present_rgba8(plat, rgba, width, height, stride_bytes, flip_y);
}

bool x3d_plat_readback_rhi_rgba8(X3dDevice *dev, X3dTexture *tex, X3dTextureFormat fmt,
                                 uint32_t width, uint32_t height, uint8_t *out_rgba)
{
    if (!dev || !tex || !out_rgba || width == 0u || height == 0u) return false;
    if (dev->ops->read_texture(dev, tex, 0u, 0u, 0u, 0u,
                               width, height, out_rgba, width * 4u) != X3D_OK) {
        return false;
    }
    if (fmt == X3D_FMT_BGRA8_UNORM || fmt == X3D_FMT_BGRA8_UNORM_SRGB) {
        size_t n = (size_t)width * (size_t)height;
        for (size_t i = 0u; i < n; ++i) {
            uint8_t b = out_rgba[i * 4u + 0u];
            uint8_t r = out_rgba[i * 4u + 2u];
            out_rgba[i * 4u + 0u] = r;
            out_rgba[i * 4u + 2u] = b;
        }
    }
    return true;
}

bool x3d_plat_present_rhi_texture(X3dPlatform *plat, X3dDevice *dev,
                                  X3dTexture *tex, X3dTextureFormat fmt,
                                  uint32_t width, uint32_t height, uint8_t *scratch_rgba)
{
    if (!plat || !dev || !tex) return false;
    if (plat->headless) return true;

    if (dev->ops->export_surface) {
        X3dExternalSurfaceDesc ext;
        memset(&ext, 0, sizeof(ext));
        if (dev->ops->export_surface(dev, tex, &ext) == X3D_OK &&
            ext.kind == X3D_EXT_SURFACE_IOSURFACE && ext.handle != NULL) {
            if (x3d_plat_present_ext_surface(plat, &ext)) {
                return true;
            }
        }
    }

    if (!scratch_rgba) return false;
    if (!x3d_plat_readback_rhi_rgba8(dev, tex, fmt, width, height, scratch_rgba)) {
        return false;
    }
    return x3d_plat_present_rgba8(plat, scratch_rgba, width, height, width * 4u, false);
}

bool x3d_plat_present_gles(X3dPlatform *plat, X3dGlContext *gl_ctx, uint8_t *scratch_rgba)
{
    if (!plat || !gl_ctx) return false;
    if (plat->headless) {
        x3d_gl_finish(gl_ctx);
        return true;
    }

    X3dExternalSurfaceDesc ext;
    memset(&ext, 0, sizeof(ext));
    if (x3d_gl_present_export_surface(gl_ctx, &ext, false) == X3D_OK &&
        ext.kind == X3D_EXT_SURFACE_IOSURFACE && ext.handle != NULL) {
        if (x3d_plat_present_ext_surface(plat, &ext)) {
            return true;
        }
    }

    if (!scratch_rgba) return false;
    uint32_t w = 0u, h = 0u;
    x3d_gl_get_drawing_buffer_size(gl_ctx, &w, &h);
    size_t cap = (size_t)w * (size_t)h * 4u;
    x3d_gl_read_pixels(gl_ctx, 0, 0, (X3dGLsizei)w, (X3dGLsizei)h,
                       GL_RGBA, GL_UNSIGNED_BYTE, scratch_rgba, cap);
    return x3d_plat_present_rgba8(plat, scratch_rgba, w, h, w * 4u, true);
}

/* ==========================================================================
 * Screenshot Export (.bmp / .ppm) & Headless Pixel Self-Verification
 * ========================================================================== */

static void write_le16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8u) & 0xFFu);
}

static void write_le32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8u) & 0xFFu);
    p[2] = (uint8_t)((v >> 16u) & 0xFFu);
    p[3] = (uint8_t)((v >> 24u) & 0xFFu);
}

bool x3d_plat_dump_rgba8(const char *path, const uint8_t *rgba,
                         uint32_t width, uint32_t height,
                         uint32_t stride_bytes, bool flip_y)
{
    if (!path || !path[0] || !rgba || width == 0u || height == 0u) return false;

    FILE *fp = fopen(path, "wb");
    if (!fp) {
        fprintf(stderr, "[x3d_plat] Cannot open dump file for writing: %s\n", path);
        return false;
    }

    uint32_t src_stride = stride_bytes ? stride_bytes : (width * 4u);

    if (str_ends_with_ci(path, ".ppm")) {
        fprintf(fp, "P6\n%u %u\n255\n", width, height);
        uint8_t *row_rgb = (uint8_t *)malloc((size_t)width * 3u);
        if (!row_rgb) {
            fclose(fp);
            return false;
        }
        bool ok = true;
        for (uint32_t y = 0u; y < height; ++y) {
            /* PPM is top-down: if input is bottom-up GL (flip_y=true), invert row */
            uint32_t sy = flip_y ? (height - 1u - y) : y;
            const uint8_t *sp = rgba + (size_t)sy * src_stride;
            for (uint32_t x = 0u; x < width; ++x) {
                row_rgb[x * 3u + 0u] = sp[x * 4u + 0u];
                row_rgb[x * 3u + 1u] = sp[x * 4u + 1u];
                row_rgb[x * 3u + 2u] = sp[x * 4u + 2u];
            }
            if (fwrite(row_rgb, 1u, (size_t)width * 3u, fp) != (size_t)width * 3u) {
                ok = false;
                break;
            }
        }
        free(row_rgb);
        fclose(fp);
        return ok;
    }

    /* Standard 24-bit BGR bottom-up uncompressed BMP */
    uint32_t row_bytes = (width * 3u + 3u) & ~3u;
    uint32_t img_bytes = row_bytes * height;
    uint32_t file_size = 54u + img_bytes;

    uint8_t hdr[54];
    memset(hdr, 0, sizeof(hdr));
    hdr[0] = 'B';
    hdr[1] = 'M';
    write_le32(&hdr[2],  file_size);
    write_le32(&hdr[10], 54u);
    write_le32(&hdr[14], 40u);
    write_le32(&hdr[18], width);
    write_le32(&hdr[22], height); /* positive height = bottom-up rows */
    write_le16(&hdr[26], 1u);
    write_le16(&hdr[28], 24u);
    write_le32(&hdr[34], img_bytes);

    if (fwrite(hdr, 1u, sizeof(hdr), fp) != sizeof(hdr)) {
        fclose(fp);
        return false;
    }

    uint8_t *row_bgr = (uint8_t *)calloc(1u, row_bytes);
    if (!row_bgr) {
        fclose(fp);
        return false;
    }

    bool ok = true;
    for (uint32_t bmp_y = 0u; bmp_y < height; ++bmp_y) {
        /* bmp_y = 0 is bottom of image:
         * - if input is top-down (flip_y == false), bottom is row (height - 1 - bmp_y)
         * - if input is bottom-up GL (flip_y == true), bottom is row bmp_y */
        uint32_t sy = flip_y ? bmp_y : (height - 1u - bmp_y);
        const uint8_t *sp = rgba + (size_t)sy * src_stride;
        for (uint32_t x = 0u; x < width; ++x) {
            row_bgr[x * 3u + 0u] = sp[x * 4u + 2u];
            row_bgr[x * 3u + 1u] = sp[x * 4u + 1u];
            row_bgr[x * 3u + 2u] = sp[x * 4u + 0u];
        }
        if (fwrite(row_bgr, 1u, row_bytes, fp) != row_bytes) {
            ok = false;
            break;
        }
    }

    free(row_bgr);
    fclose(fp);
    return ok;
}

bool x3d_plat_verify_frame_rgba8(const uint8_t *rgba, uint32_t width, uint32_t height,
                                 const char *label)
{
    if (!rgba || width == 0u || height == 0u) return false;
    const char *tag = label ? label : "frame";
    size_t total_px = (size_t)width * (size_t)height;

    double sum_luma = 0.0;
    double sum_luma_sq = 0.0;
    double min_luma = 255.0;
    double max_luma = 0.0;
    size_t lit_px = 0u;
    uint32_t hist[16];
    memset(hist, 0, sizeof(hist));

    for (size_t i = 0u; i < total_px; ++i) {
        double r = (double)rgba[i * 4u + 0u];
        double g = (double)rgba[i * 4u + 1u];
        double b = (double)rgba[i * 4u + 2u];
        double y = 0.2126 * r + 0.7152 * g + 0.0722 * b;
        sum_luma += y;
        sum_luma_sq += y * y;
        if (y < min_luma) min_luma = y;
        if (y > max_luma) max_luma = y;
        if (y > 22.0) lit_px++;
        uint32_t bin = (uint32_t)(y / 16.0);
        if (bin > 15u) bin = 15u;
        hist[bin]++;
    }

    double mean = sum_luma / (double)total_px;
    double var  = (sum_luma_sq / (double)total_px) - (mean * mean);
    if (var < 0.0) var = 0.0;
    double stddev = sqrt(var);

    uint32_t populated_bins = 0u;
    for (uint32_t b = 0u; b < 16u; ++b) {
        if (hist[b] > 0u) populated_bins++;
    }

    printf("[IMG OK] %s (%ux%u): mean_luma=%.1f stddev=%.1f range=[%.0f..%.0f] bins=%u/16 lit_px=%zu\n",
           tag, width, height, mean, stddev, min_luma, max_luma, populated_bins, lit_px);

    if (stddev < 4.0 || (max_luma - min_luma) < 35.0 || populated_bins < 4u || lit_px < total_px / 100u) {
        fprintf(stderr, "[FAIL] %s produced trivial/blank frame (mean=%.1f stddev=%.1f bins=%u)\n",
                tag, mean, stddev, populated_bins);
        return false;
    }
    return true;
}

X3dGLuint x3d_plat_gl_build_program(X3dGlContext *ctx, const char *vs_src, const char *fs_src)
{
    if (!ctx || !vs_src || !fs_src) return 0u;

    X3dGLuint vs = x3d_gl_create_shader(ctx, GL_VERTEX_SHADER);
    x3d_gl_shader_source(ctx, vs, vs_src, strlen(vs_src));
    x3d_gl_compile_shader(ctx, vs);
    X3dGLint ok = 0;
    x3d_gl_get_shaderiv(ctx, vs, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        fprintf(stderr, "[GLES VS COMPILE ERROR]\n%s\n", x3d_gl_get_shader_info_log(ctx, vs));
        x3d_gl_delete_shader(ctx, vs);
        return 0u;
    }

    X3dGLuint fs = x3d_gl_create_shader(ctx, GL_FRAGMENT_SHADER);
    x3d_gl_shader_source(ctx, fs, fs_src, strlen(fs_src));
    x3d_gl_compile_shader(ctx, fs);
    x3d_gl_get_shaderiv(ctx, fs, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        fprintf(stderr, "[GLES FS COMPILE ERROR]\n%s\n", x3d_gl_get_shader_info_log(ctx, fs));
        x3d_gl_delete_shader(ctx, vs);
        x3d_gl_delete_shader(ctx, fs);
        return 0u;
    }

    X3dGLuint prog = x3d_gl_create_program(ctx);
    x3d_gl_attach_shader(ctx, prog, vs);
    x3d_gl_attach_shader(ctx, prog, fs);
    x3d_gl_link_program(ctx, prog);
    x3d_gl_delete_shader(ctx, vs);
    x3d_gl_delete_shader(ctx, fs);

    x3d_gl_get_programiv(ctx, prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        fprintf(stderr, "[GLES PROGRAM LINK ERROR]\n%s\n", x3d_gl_get_program_info_log(ctx, prog));
        x3d_gl_delete_program(ctx, prog);
        return 0u;
    }
    return prog;
}
