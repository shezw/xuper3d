/* xuper3d | Cross-Platform Pure-C11 Windowing, Input, Screenshot & Verification Harness | 2026-12-31
 * - macOS: Pure-C11 Cocoa (<objc/runtime.h>/<objc/message.h>) + zero-copy IOSurface / CGImage CALayer
 * - Linux: Pure-C11 dynamic libX11.so.6 loader (dlopen/dlsym, zero compile-time X11 headers required)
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
#else
#include <dlfcn.h>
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
    cfg->dump_path         = NULL;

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
        } else if (strcmp(arg, "--dump") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Missing path after --dump\n");
                return false;
            }
            cfg->dump_path = argv[++i];
        } else if (strcmp(arg, "--help") == 0 || strcmp(arg, "-h") == 0) {
            printf("Usage: %s [--headless] [--frames <N>] [--width <W>] [--height <H>]\n"
                   "          [--backend <auto|metal|vulkan|gles|gl>] [--allow-software]\n"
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
 * Platform-Specific Native Window Backends (macOS / Linux X11 / Win32)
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

    CGRect bounds = X3D_OBJC_MSG_RECT(ms->view, sel_registerName("bounds"));
    uint32_t nw = bounds.size.width >= 16.0 ? (uint32_t)bounds.size.width : 16u;
    uint32_t nh = bounds.size.height >= 16.0 ? (uint32_t)bounds.size.height : 16u;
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

#else /* Linux / POSIX Dynamic X11 Loader (Zero libx11-dev headers required!) */

typedef struct _X11Display X11Display;
typedef struct _X11Visual  X11Visual;
typedef struct _X11GC     *X11GC;
typedef unsigned long      X11ID;
typedef unsigned long      X11Atom;
typedef unsigned long      X11KeySym;

typedef struct X11Image {
    int   width, height;
    int   xoffset, format;
    char *data;
    int   byte_order, bitmap_unit, bitmap_bit_order, bitmap_pad;
    int   depth, bytes_per_line, bits_per_pixel;
    unsigned long red_mask, green_mask, blue_mask;
    void *obdata;
    struct {
        struct X11Image *(*create_image)(void);
        int (*destroy_image)(struct X11Image *);
        unsigned long (*get_pixel)(struct X11Image *, int, int);
        int (*put_pixel)(struct X11Image *, int, int, unsigned long);
        struct X11Image *(*sub_image)(struct X11Image *, int, int, unsigned int, unsigned int);
        int (*add_pixel)(struct X11Image *, long);
    } f;
} X11Image;

typedef struct {
    int type;
    unsigned long serial;
    int send_event;
    X11Display *display;
    X11ID window;
} X11AnyEvent;

typedef struct {
    int type;
    unsigned long serial;
    int send_event;
    X11Display *display;
    X11ID window, root, subwindow;
    unsigned long time;
    int x, y, x_root, y_root;
    unsigned int state;
    unsigned int keycode_or_button;
    int same_screen;
} X11InputEvent;

typedef struct {
    int type;
    unsigned long serial;
    int send_event;
    X11Display *display;
    X11ID window, root, subwindow;
    unsigned long time;
    int x, y, x_root, y_root;
    unsigned int state;
    char is_hint;
    int same_screen;
} X11MotionEvent;

typedef struct {
    int type;
    unsigned long serial;
    int send_event;
    X11Display *display;
    X11ID event, window;
    int x, y, width, height, border_width;
    X11ID above;
    int override_redirect;
} X11ConfigureEvent;

typedef struct {
    int type;
    unsigned long serial;
    int send_event;
    X11Display *display;
    X11ID window;
    X11Atom message_type;
    int format;
    union {
        char b[20];
        short s[10];
        long l[5];
    } data;
} X11ClientMessageEvent;

typedef union {
    int                   type;
    X11AnyEvent           xany;
    X11InputEvent         xinput;
    X11MotionEvent        xmotion;
    X11ConfigureEvent     xconfigure;
    X11ClientMessageEvent xclient;
    long                  pad[24];
} X11Event;

typedef struct {
    void        *lib;
    X11Display  *dpy;
    int          screen;
    int          depth;
    X11Visual   *visual;
    X11GC        gc;
    X11ID        win;
    X11Atom      wm_delete;
    X11Image    *ximg;
    uint32_t     ximg_w;
    uint32_t     ximg_h;
    uint8_t     *bgrx_buf;
    size_t       bgrx_cap;
    bool         dragging;
    int          last_mx;
    int          last_my;

    X11Display *(*XOpenDisplay)(const char *);
    int         (*XCloseDisplay)(X11Display *);
    int         (*XDefaultScreen)(X11Display *);
    X11ID       (*XRootWindow)(X11Display *, int);
    X11Visual  *(*XDefaultVisual)(X11Display *, int);
    int         (*XDefaultDepth)(X11Display *, int);
    X11GC       (*XDefaultGC)(X11Display *, int);
    unsigned long (*XBlackPixel)(X11Display *, int);
    X11ID       (*XCreateSimpleWindow)(X11Display *, X11ID, int, int, unsigned int, unsigned int,
                                       unsigned int, unsigned long, unsigned long);
    int         (*XSelectInput)(X11Display *, X11ID, long);
    int         (*XStoreName)(X11Display *, X11ID, const char *);
    X11Atom     (*XInternAtom)(X11Display *, const char *, int);
    int         (*XSetWMProtocols)(X11Display *, X11ID, X11Atom *, int);
    int         (*XMapWindow)(X11Display *, X11ID);
    int         (*XDestroyWindow)(X11Display *, X11ID);
    int         (*XPending)(X11Display *);
    int         (*XNextEvent)(X11Display *, X11Event *);
    X11KeySym   (*XLookupKeysym)(X11InputEvent *, int);
    X11Image   *(*XCreateImage)(X11Display *, X11Visual *, unsigned int, int, int,
                                char *, unsigned int, unsigned int, int, int);
    int         (*XPutImage)(X11Display *, X11ID, X11GC, X11Image *, int, int, int, int,
                             unsigned int, unsigned int);
    int         (*XFlush)(X11Display *);
    int         (*XFree)(void *);
} X3dX11State;

#define X3D_LOAD_X11_SYM(st, name) do { \
    void *_sym = dlsym((st)->lib, #name); \
    if (!_sym) return false; \
    memcpy(&(st)->name, &_sym, sizeof((st)->name)); \
} while (0)

static bool load_x11_procs(X3dX11State *xs)
{
    xs->lib = dlopen("libX11.so.6", RTLD_LAZY);
    if (!xs->lib) xs->lib = dlopen("libX11.so", RTLD_LAZY);
    if (!xs->lib) return false;

    X3D_LOAD_X11_SYM(xs, XOpenDisplay);
    X3D_LOAD_X11_SYM(xs, XCloseDisplay);
    X3D_LOAD_X11_SYM(xs, XDefaultScreen);
    X3D_LOAD_X11_SYM(xs, XRootWindow);
    X3D_LOAD_X11_SYM(xs, XDefaultVisual);
    X3D_LOAD_X11_SYM(xs, XDefaultDepth);
    X3D_LOAD_X11_SYM(xs, XDefaultGC);
    X3D_LOAD_X11_SYM(xs, XBlackPixel);
    X3D_LOAD_X11_SYM(xs, XCreateSimpleWindow);
    X3D_LOAD_X11_SYM(xs, XSelectInput);
    X3D_LOAD_X11_SYM(xs, XStoreName);
    X3D_LOAD_X11_SYM(xs, XInternAtom);
    X3D_LOAD_X11_SYM(xs, XSetWMProtocols);
    X3D_LOAD_X11_SYM(xs, XMapWindow);
    X3D_LOAD_X11_SYM(xs, XDestroyWindow);
    X3D_LOAD_X11_SYM(xs, XPending);
    X3D_LOAD_X11_SYM(xs, XNextEvent);
    X3D_LOAD_X11_SYM(xs, XLookupKeysym);
    X3D_LOAD_X11_SYM(xs, XCreateImage);
    X3D_LOAD_X11_SYM(xs, XPutImage);
    X3D_LOAD_X11_SYM(xs, XFlush);
    X3D_LOAD_X11_SYM(xs, XFree);
    return true;
}

static bool native_window_open(X3dPlatform *plat)
{
    const char *disp_env = getenv("DISPLAY");
    if (!disp_env || !disp_env[0]) {
        fprintf(stderr, "[x3d_plat] DISPLAY not set; falling back to headless mode.\n");
        plat->headless = true;
        if (plat->config.max_frames == 0u) plat->config.max_frames = 3u;
        return true;
    }

    X3dX11State *xs = (X3dX11State *)calloc(1u, sizeof(X3dX11State));
    if (!xs) return false;

    if (!load_x11_procs(xs) || !(xs->dpy = xs->XOpenDisplay(NULL))) {
        if (xs->lib) dlclose(xs->lib);
        free(xs);
        fprintf(stderr, "[x3d_plat] libX11 unavailable; falling back to headless mode.\n");
        plat->headless = true;
        if (plat->config.max_frames == 0u) plat->config.max_frames = 3u;
        return true;
    }

    xs->screen = xs->XDefaultScreen(xs->dpy);
    xs->depth  = xs->XDefaultDepth(xs->dpy, xs->screen);
    xs->visual = xs->XDefaultVisual(xs->dpy, xs->screen);
    xs->gc     = xs->XDefaultGC(xs->dpy, xs->screen);
    unsigned long black = xs->XBlackPixel(xs->dpy, xs->screen);

    xs->win = xs->XCreateSimpleWindow(xs->dpy, xs->XRootWindow(xs->dpy, xs->screen),
                                      80, 80, plat->width, plat->height, 1u, black, black);
    /* KeyPress(1<<0) | ButtonPress(1<<2) | ButtonRelease(1<<3) | PointerMotion(1<<6) |
     * Exposure(1<<15) | StructureNotify(1<<17) */
    xs->XSelectInput(xs->dpy, xs->win,
                     (1L << 0) | (1L << 2) | (1L << 3) | (1L << 6) | (1L << 15) | (1L << 17));
    xs->XStoreName(xs->dpy, xs->win, plat->config.title);
    xs->wm_delete = xs->XInternAtom(xs->dpy, "WM_DELETE_WINDOW", 0);
    xs->XSetWMProtocols(xs->dpy, xs->win, &xs->wm_delete, 1);
    xs->XMapWindow(xs->dpy, xs->win);
    xs->XFlush(xs->dpy);

    plat->native_state = xs;
    return true;
}

static void native_window_close(X3dPlatform *plat)
{
    X3dX11State *xs = (X3dX11State *)plat->native_state;
    if (!xs) return;
    if (xs->ximg) {
        xs->ximg->data = NULL;
        xs->XFree(xs->ximg);
    }
    if (xs->dpy && xs->win) xs->XDestroyWindow(xs->dpy, xs->win);
    if (xs->dpy) xs->XCloseDisplay(xs->dpy);
    if (xs->lib) dlclose(xs->lib);
    free(xs->bgrx_buf);
    free(xs);
    plat->native_state = NULL;
}

static void native_window_poll(X3dPlatform *plat)
{
    X3dX11State *xs = (X3dX11State *)plat->native_state;
    if (!xs || !xs->dpy) return;

    while (xs->XPending(xs->dpy) > 0) {
        X11Event ev;
        xs->XNextEvent(xs->dpy, &ev);
        switch (ev.type) {
            case 2: { /* KeyPress */
                X11KeySym ks = xs->XLookupKeysym(&ev.xinput, 0);
                if (ks == 0xFF1BUL || ks == (X11KeySym)'q' || ks == (X11KeySym)'Q') {
                    plat->should_close = true;
                } else if (ks == (X11KeySym)' ') {
                    plat->paused = !plat->paused;
                }
                break;
            }
            case 4: /* ButtonPress */
                if (ev.xinput.keycode_or_button == 1u) {
                    xs->dragging = true;
                    xs->last_mx = ev.xinput.x;
                    xs->last_my = ev.xinput.y;
                } else if (ev.xinput.keycode_or_button == 4u) {
                    plat->camera_distance = clamp_f32(plat->camera_distance * 0.92f,
                                                      plat->min_distance, plat->max_distance);
                } else if (ev.xinput.keycode_or_button == 5u) {
                    plat->camera_distance = clamp_f32(plat->camera_distance * 1.08f,
                                                      plat->min_distance, plat->max_distance);
                }
                break;
            case 5: /* ButtonRelease */
                if (ev.xinput.keycode_or_button == 1u) xs->dragging = false;
                break;
            case 6: /* MotionNotify */
                if (xs->dragging) {
                    int dx = ev.xmotion.x - xs->last_mx;
                    int dy = ev.xmotion.y - xs->last_my;
                    xs->last_mx = ev.xmotion.x;
                    xs->last_my = ev.xmotion.y;
                    plat->orbit_yaw += (float)dx * 0.008f;
                    plat->orbit_pitch = clamp_f32(plat->orbit_pitch + (float)dy * 0.008f, -1.45f, 1.45f);
                }
                break;
            case 22: { /* ConfigureNotify */
                uint32_t nw = ev.xconfigure.width >= 16 ? (uint32_t)ev.xconfigure.width : 16u;
                uint32_t nh = ev.xconfigure.height >= 16 ? (uint32_t)ev.xconfigure.height : 16u;
                if (nw != plat->width || nh != plat->height) {
                    plat->width = nw;
                    plat->height = nh;
                    plat->resized = true;
                }
                break;
            }
            case 33: /* ClientMessage */
                if ((X11Atom)ev.xclient.data.l[0] == xs->wm_delete) {
                    plat->should_close = true;
                }
                break;
            default:
                break;
        }
    }
}

static void native_window_set_title(X3dPlatform *plat, const char *title)
{
    X3dX11State *xs = (X3dX11State *)plat->native_state;
    if (xs && xs->dpy && xs->win && title) {
        xs->XStoreName(xs->dpy, xs->win, title);
    }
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
    X3dX11State *xs = (X3dX11State *)plat->native_state;
    if (!xs || !xs->dpy || !xs->win || !rgba || w == 0u || h == 0u) return false;
    if (xs->depth != 24 && xs->depth != 32) return false;

    size_t needed = (size_t)w * (size_t)h * 4u;
    if (needed > xs->bgrx_cap) {
        uint8_t *nb = (uint8_t *)realloc(xs->bgrx_buf, needed);
        if (!nb) return false;
        xs->bgrx_buf = nb;
        xs->bgrx_cap = needed;
        if (xs->ximg) {
            xs->ximg->data = NULL;
            xs->XFree(xs->ximg);
            xs->ximg = NULL;
        }
    }

    if (!xs->ximg || xs->ximg_w != w || xs->ximg_h != h) {
        if (xs->ximg) {
            xs->ximg->data = NULL;
            xs->XFree(xs->ximg);
        }
        /* ZPixmap = 2 */
        xs->ximg = xs->XCreateImage(xs->dpy, xs->visual, (unsigned int)xs->depth, 2, 0,
                                    (char *)xs->bgrx_buf, w, h, 32, (int)(w * 4u));
        xs->ximg_w = w;
        xs->ximg_h = h;
    }
    if (!xs->ximg) return false;
    xs->ximg->data = (char *)xs->bgrx_buf;

    uint32_t src_stride = stride ? stride : (w * 4u);
    for (uint32_t y = 0u; y < h; ++y) {
        uint32_t sy = flip_y ? (h - 1u - y) : y;
        const uint8_t *sp = rgba + (size_t)sy * src_stride;
        uint8_t *dp = xs->bgrx_buf + (size_t)y * (size_t)w * 4u;
        for (uint32_t x = 0u; x < w; ++x) {
            dp[x * 4u + 0u] = sp[x * 4u + 2u];
            dp[x * 4u + 1u] = sp[x * 4u + 1u];
            dp[x * 4u + 2u] = sp[x * 4u + 0u];
            dp[x * 4u + 3u] = 255u;
        }
    }

    xs->XPutImage(xs->dpy, xs->win, xs->gc, xs->ximg, 0, 0, 0, 0, w, h);
    xs->XFlush(xs->dpy);
    return true;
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
    if (!plat->headless && plat->native_state) {
        native_window_close(plat);
    }
}

void x3d_plat_set_backend_label(X3dPlatform *plat, X3dBackendKind kind, const char *renderer)
{
    if (!plat) return;
    if (renderer && renderer[0]) {
        snprintf(plat->backend_tag, sizeof(plat->backend_tag), "%s | %s",
                 x3d_plat_backend_name(kind), renderer);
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
