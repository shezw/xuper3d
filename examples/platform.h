/* xuper3d | Cross-Platform Pure-C11 Windowing, Input, Math & Verification Harness | 2026-12-31
 * @link: https://github.com/shezw/xuper3d | @author: shezw | @email: hello@shezw.com */
#ifndef XUPER3D_EXAMPLE_PLATFORM_H
#define XUPER3D_EXAMPLE_PLATFORM_H

#include "xuper3d/xuper3d.h"
#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ==========================================================================
 * Standard Khronos OpenGL ES 3.0 Symbolic Constants for x3d_gles Examples
 * ========================================================================== */
#ifndef GL_NO_ERROR
#define GL_FALSE                        0u
#define GL_TRUE                         1u
#define GL_NONE                         0u
#define GL_ZERO                         0u
#define GL_ONE                          1u
#define GL_NO_ERROR                     0x0000u
#define GL_DEPTH_BUFFER_BIT             0x00000100u
#define GL_STENCIL_BUFFER_BIT           0x00000400u
#define GL_COLOR_BUFFER_BIT             0x00004000u
#define GL_POINTS                       0x0000u
#define GL_LINES                        0x0001u
#define GL_LINE_STRIP                   0x0003u
#define GL_TRIANGLES                    0x0004u
#define GL_TRIANGLE_STRIP               0x0005u
#define GL_LESS                         0x0201u
#define GL_LEQUAL                       0x0203u
#define GL_ALWAYS                       0x0207u
#define GL_SRC_ALPHA                    0x0302u
#define GL_ONE_MINUS_SRC_ALPHA          0x0303u
#define GL_FRONT                        0x0404u
#define GL_BACK                         0x0405u
#define GL_CW                           0x0900u
#define GL_CCW                          0x0901u
#define GL_CULL_FACE                    0x0B44u
#define GL_DEPTH_TEST                   0x0B71u
#define GL_BLEND                        0x0BE2u
#define GL_SCISSOR_TEST                 0x0C11u
#define GL_TEXTURE_2D                   0x0DE1u
#define GL_UNSIGNED_BYTE                0x1401u
#define GL_UNSIGNED_SHORT               0x1403u
#define GL_UNSIGNED_INT                 0x1405u
#define GL_FLOAT                        0x1406u
#define GL_HALF_FLOAT                   0x140Bu
#define GL_DEPTH_COMPONENT              0x1902u
#define GL_RGB                          0x1907u
#define GL_RGBA                         0x1908u
#define GL_NEAREST                      0x2600u
#define GL_LINEAR                       0x2601u
#define GL_NEAREST_MIPMAP_NEAREST       0x2700u
#define GL_LINEAR_MIPMAP_NEAREST        0x2701u
#define GL_NEAREST_MIPMAP_LINEAR        0x2702u
#define GL_LINEAR_MIPMAP_LINEAR         0x2703u
#define GL_TEXTURE_MAG_FILTER           0x2800u
#define GL_TEXTURE_MIN_FILTER           0x2801u
#define GL_TEXTURE_WRAP_S               0x2802u
#define GL_TEXTURE_WRAP_T               0x2803u
#define GL_REPEAT                       0x2901u
#define GL_CLAMP_TO_EDGE                0x812Fu
#define GL_RGBA8                        0x8058u
#define GL_DEPTH_COMPONENT16            0x81A5u
#define GL_DEPTH_COMPONENT24            0x81A6u
#define GL_DEPTH_COMPONENT32F           0x8CACu
#define GL_RGBA16F                      0x881Au
#define GL_RGBA32F                      0x8814u
#define GL_R16F                         0x822Du
#define GL_R32F                         0x822Eu
#define GL_RED                          0x1903u
#define GL_TEXTURE0                     0x84C0u
#define GL_TEXTURE1                     0x84C1u
#define GL_TEXTURE2                     0x84C2u
#define GL_TEXTURE3                     0x84C3u
#define GL_ARRAY_BUFFER                 0x8892u
#define GL_ELEMENT_ARRAY_BUFFER         0x8893u
#define GL_STATIC_DRAW                  0x88E4u
#define GL_DYNAMIC_DRAW                 0x88E8u
#define GL_UNIFORM_BUFFER               0x8A11u
#define GL_FRAGMENT_SHADER              0x8B30u
#define GL_VERTEX_SHADER                0x8B31u
#define GL_COMPILE_STATUS               0x8B81u
#define GL_LINK_STATUS                  0x8B82u
#define GL_FRAMEBUFFER_COMPLETE         0x8CD5u
#define GL_COLOR_ATTACHMENT0            0x8CE0u
#define GL_COLOR_ATTACHMENT1            0x8CE1u
#define GL_COLOR_ATTACHMENT2            0x8CE2u
#define GL_DEPTH_ATTACHMENT             0x8D00u
#define GL_FRAMEBUFFER                  0x8D40u
#define GL_READ_FRAMEBUFFER             0x8CA8u
#define GL_DRAW_FRAMEBUFFER             0x8CA9u
#define GL_RENDERBUFFER                 0x8D41u
#define GL_POLYGON_OFFSET_FILL          0x8037u
#endif /* GL_NO_ERROR */

/* ==========================================================================
 * CLI Configuration, Strict Leak Tracker & Platform Window State
 * ========================================================================== */

typedef enum {
    X3D_LINUX_DISPLAY_AUTO    = 0, /* Probe: Wayland -> DRM/KMS -> fbdev -> Headless */
    X3D_LINUX_DISPLAY_WAYLAND = 1, /* Native Wayland client (xdg-shell / wl_shell + wl_shm) */
    X3D_LINUX_DISPLAY_DRM     = 2, /* Direct Linux DRM/KMS scanout (double-buffered dumb FB) */
    X3D_LINUX_DISPLAY_FBDEV   = 3  /* Direct Linux fbdev (/dev/fb0, 16/24/32-bpp + pan) */
} X3dLinuxDisplayKind;

typedef struct {
    const char         *title;
    uint32_t            width;
    uint32_t            height;
    uint32_t            max_frames;             /* 0 = interactive until window closed */
    bool                headless;               /* --headless: run offscreen without OS window */
    bool                allow_software_adapter; /* --allow-software or LIBGL_ALWAYS_SOFTWARE=1 */
    X3dBackendKind      preferred_backend;      /* --backend <auto|metal|vulkan|gles|gl> */
    X3dLinuxDisplayKind linux_display;          /* --display <auto|wayland|drm|fbdev> (Linux, zero X11) */
    const char         *display_device;         /* --drm-device /dev/dri/card0 or --fb-device /dev/fb0 */
    const char         *dump_path;              /* --dump <path.bmp|path.ppm> */
    bool                width_explicit;
    bool                height_explicit;
    bool                frames_explicit;
} X3dPlatConfig;

typedef struct {
    size_t live_blocks;
    size_t live_bytes;
    size_t peak_bytes;
    size_t total_allocs;
    bool   corrupted;
} X3dPlatMemTracker;

typedef struct X3dPlatform {
    X3dPlatConfig config;
    uint32_t      width;
    uint32_t      height;
    uint32_t      frame_index;
    bool          headless;
    bool          should_close;
    bool          paused;
    bool          resized;

    /* Interactive orbit camera state (left-drag / touch yaw/pitch, wheel zoom) */
    float         orbit_yaw;
    float         orbit_pitch;
    float         camera_distance;
    float         min_distance;
    float         max_distance;

    /* Monotonic frame timing & live FPS readout */
    double        time_sec;
    double        dt_sec;
    double        fps;
    uint64_t      start_ns;
    uint64_t      last_frame_ns;
    uint64_t      fps_window_ns;
    uint32_t      fps_frame_accum;
    char          backend_tag[64];
    char          display_tag[48];
    X3dLinuxDisplayKind active_linux_display;

    void         *native_state;
} X3dPlatform;

/* Monotonic nanosecond clock */
uint64_t     x3d_plat_now_ns(void);
const char  *x3d_plat_backend_name(X3dBackendKind kind);
const char  *x3d_plat_linux_display_name(X3dLinuxDisplayKind kind);

/* Strict leak-tracking X3dAllocator */
X3dAllocator x3d_plat_init_mem_tracker(X3dPlatMemTracker *tracker);
bool         x3d_plat_verify_no_leaks(const X3dPlatMemTracker *tracker, const char *label);

/* CLI parsing & software-adapter gating */
void         x3d_plat_config_init(X3dPlatConfig *cfg, const char *default_title);
bool         x3d_plat_parse_args(X3dPlatConfig *cfg, int argc, char **argv);
bool         x3d_plat_is_software_renderer(const X3dDeviceCaps *caps);
bool         x3d_plat_check_device_caps(const X3dPlatConfig *cfg, const X3dDeviceCaps *caps);

/* Cross-platform window lifecycle & event pump */
bool         x3d_plat_init(X3dPlatform *plat, const X3dPlatConfig *cfg);
void         x3d_plat_shutdown(X3dPlatform *plat);
void         x3d_plat_set_backend_label(X3dPlatform *plat, X3dBackendKind kind, const char *renderer);
bool         x3d_plat_poll_events(X3dPlatform *plat); /* Advances dt/time & checks max_frames */
void         x3d_plat_end_frame(X3dPlatform *plat);   /* Increments frame_index & updates FPS title */

/* Frame presentation (Zero-copy IOSurface where available, or fast RGBA8 blit) */
bool         x3d_plat_present_ext_surface(X3dPlatform *plat, const X3dExternalSurfaceDesc *surf);
bool         x3d_plat_present_rgba8(X3dPlatform *plat, const uint8_t *rgba,
                                    uint32_t width, uint32_t height,
                                    uint32_t stride_bytes, bool flip_y);
bool         x3d_plat_readback_rhi_rgba8(X3dDevice *dev, X3dTexture *tex, X3dTextureFormat fmt,
                                         uint32_t width, uint32_t height, uint8_t *out_rgba);
bool         x3d_plat_present_rhi_texture(X3dPlatform *plat, X3dDevice *dev,
                                          X3dTexture *tex, X3dTextureFormat fmt,
                                          uint32_t width, uint32_t height, uint8_t *scratch_rgba);
bool         x3d_plat_present_gles(X3dPlatform *plat, X3dGlContext *gl_ctx, uint8_t *scratch_rgba);

/* Screenshot export (.bmp / .ppm) & headless pixel variance/luminance self-verification */
bool         x3d_plat_dump_rgba8(const char *path, const uint8_t *rgba,
                                 uint32_t width, uint32_t height,
                                 uint32_t stride_bytes, bool flip_y);
bool         x3d_plat_verify_frame_rgba8(const uint8_t *rgba, uint32_t width, uint32_t height,
                                         const char *label);

/* Helper to compile & link GLSL ES programs on X3dGlContext with clear error logs */
X3dGLuint    x3d_plat_gl_build_program(X3dGlContext *ctx, const char *vs_src, const char *fs_src);

/* ==========================================================================
 * Pure-C11 Column-Major 3D Linear Algebra Helpers
 * ========================================================================== */

#define X3D_PI 3.14159265358979323846f

typedef struct { float x, y, z; } X3dVec3;

static inline X3dVec3 x3d_vec3(float x, float y, float z)
{
    X3dVec3 v = { x, y, z };
    return v;
}

static inline X3dVec3 x3d_vec3_sub(X3dVec3 a, X3dVec3 b)
{
    return x3d_vec3(a.x - b.x, a.y - b.y, a.z - b.z);
}

static inline float x3d_vec3_dot(X3dVec3 a, X3dVec3 b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

static inline X3dVec3 x3d_vec3_cross(X3dVec3 a, X3dVec3 b)
{
    return x3d_vec3(a.y * b.z - a.z * b.y,
                    a.z * b.x - a.x * b.z,
                    a.x * b.y - a.y * b.x);
}

static inline X3dVec3 x3d_vec3_norm(X3dVec3 v)
{
    float l2 = x3d_vec3_dot(v, v);
    if (l2 <= 1e-12f) return x3d_vec3(0.0f, 1.0f, 0.0f);
    float inv = 1.0f / sqrtf(l2);
    return x3d_vec3(v.x * inv, v.y * inv, v.z * inv);
}

static inline X3dVec3 x3d_plat_orbit_eye(const X3dPlatform *p, X3dVec3 target)
{
    float cp = cosf(p->orbit_pitch);
    float sp = sinf(p->orbit_pitch);
    float cy = cosf(p->orbit_yaw);
    float sy = sinf(p->orbit_yaw);
    return x3d_vec3(target.x + p->camera_distance * cp * sy,
                    target.y + p->camera_distance * sp,
                    target.z + p->camera_distance * cp * cy);
}

static inline void x3d_mat4_identity(float out[16])
{
    for (int i = 0; i < 16; ++i) out[i] = 0.0f;
    out[0] = 1.0f; out[5] = 1.0f; out[10] = 1.0f; out[15] = 1.0f;
}

static inline void x3d_mat4_mul(float out[16], const float a[16], const float b[16])
{
    float r[16];
    for (int c = 0; c < 4; ++c) {
        for (int row = 0; row < 4; ++row) {
            r[c * 4 + row] = a[0 * 4 + row] * b[c * 4 + 0] +
                             a[1 * 4 + row] * b[c * 4 + 1] +
                             a[2 * 4 + row] * b[c * 4 + 2] +
                             a[3 * 4 + row] * b[c * 4 + 3];
        }
    }
    for (int i = 0; i < 16; ++i) out[i] = r[i];
}

static inline void x3d_mat4_look_at(float out[16], X3dVec3 eye, X3dVec3 center, X3dVec3 up)
{
    X3dVec3 f = x3d_vec3_norm(x3d_vec3_sub(center, eye));
    X3dVec3 s = x3d_vec3_norm(x3d_vec3_cross(f, up));
    X3dVec3 u = x3d_vec3_cross(s, f);

    out[0] = s.x;  out[4] = s.y;  out[8]  = s.z;  out[12] = -x3d_vec3_dot(s, eye);
    out[1] = u.x;  out[5] = u.y;  out[9]  = u.z;  out[13] = -x3d_vec3_dot(u, eye);
    out[2] = -f.x; out[6] = -f.y; out[10] = -f.z; out[14] =  x3d_vec3_dot(f, eye);
    out[3] = 0.0f; out[7] = 0.0f; out[11] = 0.0f; out[15] =  1.0f;
}

/* Right-handed perspective with clip-space Z in [0, 1] (WGSL / direct RHI) */
static inline void x3d_mat4_perspective_zo(float out[16], float fov_y_rad, float aspect,
                                           float z_near, float z_far)
{
    float f = 1.0f / tanf(fov_y_rad * 0.5f);
    for (int i = 0; i < 16; ++i) out[i] = 0.0f;
    out[0]  = f / (aspect > 1e-4f ? aspect : 1.0f);
    out[5]  = f;
    out[10] = z_far / (z_near - z_far);
    out[11] = -1.0f;
    out[14] = (z_near * z_far) / (z_near - z_far);
}

/* Right-handed perspective with clip-space Z in [-1, +1] (GLSL ES / x3d_gles) */
static inline void x3d_mat4_perspective_gl(float out[16], float fov_y_rad, float aspect,
                                           float z_near, float z_far)
{
    float f = 1.0f / tanf(fov_y_rad * 0.5f);
    for (int i = 0; i < 16; ++i) out[i] = 0.0f;
    out[0]  = f / (aspect > 1e-4f ? aspect : 1.0f);
    out[5]  = f;
    out[10] = (z_far + z_near) / (z_near - z_far);
    out[11] = -1.0f;
    out[14] = (2.0f * z_far * z_near) / (z_near - z_far);
}

/* Right-handed orthographic with clip-space Z in [-1, +1] (GLSL ES directional shadow map) */
static inline void x3d_mat4_ortho_gl(float out[16], float l, float r, float b, float t,
                                     float z_near, float z_far)
{
    for (int i = 0; i < 16; ++i) out[i] = 0.0f;
    out[0]  = 2.0f / (r - l);
    out[5]  = 2.0f / (t - b);
    out[10] = -2.0f / (z_far - z_near);
    out[12] = -(r + l) / (r - l);
    out[13] = -(t + b) / (t - b);
    out[14] = -(z_far + z_near) / (z_far - z_near);
    out[15] = 1.0f;
}

static inline void x3d_mat4_translation(float out[16], float tx, float ty, float tz)
{
    x3d_mat4_identity(out);
    out[12] = tx; out[13] = ty; out[14] = tz;
}

static inline void x3d_mat4_scale(float out[16], float sx, float sy, float sz)
{
    x3d_mat4_identity(out);
    out[0] = sx; out[5] = sy; out[10] = sz;
}

static inline void x3d_mat4_rot_euler(float out[16], float rx, float ry, float rz)
{
    float cx = cosf(rx), sx = sinf(rx);
    float cy = cosf(ry), sy = sinf(ry);
    float cz = cosf(rz), sz = sinf(rz);

    float mx[16], my[16], mz[16], t[16];
    x3d_mat4_identity(mx);
    mx[5] = cx; mx[6] = sx; mx[9] = -sx; mx[10] = cx;

    x3d_mat4_identity(my);
    my[0] = cy; my[2] = -sy; my[8] = sy; my[10] = cy;

    x3d_mat4_identity(mz);
    mz[0] = cz; mz[1] = sz; mz[4] = -sz; mz[5] = cz;

    x3d_mat4_mul(t, my, mx);
    x3d_mat4_mul(out, t, mz);
}

#ifdef __cplusplus
}
#endif

#endif /* XUPER3D_EXAMPLE_PLATFORM_H */
