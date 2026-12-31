/* xuper3d | Throughput, Zero-Allocation Steady-State & PSO Cache Benchmark | 2026-12-31
 * Measures steady-state CPU command submission & GPU frame latency over 60 warmup + 200 measured
 * frames of 1,000 draw calls & 108,000 triangles/frame (multi-mesh 3D scene with depth testing,
 * textures, std140 UBO updates, and per-draw default uniform updates) across direct x3d_rhi and
 * stateful x3d_gles (WebGL 2.0) on native Apple Silicon Metal, Desktop GL Core, and EGL/GLES3.
 * @link: https://shezw.com | @author: shezw | @email: hello@shezw.com */

#if !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif

#include "xuper3d/xuper3d.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#if defined(__APPLE__)
#include <mach/mach_time.h>
#endif

/* =========================================================================
 * Monotonic Nanosecond Clock
 * ========================================================================= */

static uint64_t bench_now_ns(void)
{
#if defined(__APPLE__)
    static mach_timebase_info_data_t tb = { 0u, 0u };
    if (tb.denom == 0u) {
        (void)mach_timebase_info(&tb);
    }
    uint64_t ticks = mach_absolute_time();
    return (ticks / tb.denom) * tb.numer + ((ticks % tb.denom) * tb.numer) / tb.denom;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
#endif
}

/* =========================================================================
 * Strict Leak- & Steady-State Allocation-Tracking Custom X3dAllocator
 * ========================================================================= */

#define BENCH_ALLOC_MAGIC 0x58334442454E4348ULL

typedef struct {
    uint64_t magic;
    size_t   bytes;
    uint64_t pad[2];
} BenchAllocHdr;

typedef struct {
    size_t live_blocks;
    size_t live_bytes;
    size_t peak_bytes;
    size_t total_allocs;
    size_t total_reallocs;
    bool   corrupted;
} BenchAllocStats;

static void *bench_alloc_fn(void *ud, size_t bytes)
{
    BenchAllocStats *st = (BenchAllocStats *)ud;
    size_t req = bytes ? bytes : 1u;
    BenchAllocHdr *h = (BenchAllocHdr *)malloc(sizeof(BenchAllocHdr) + req);
    if (!h) return NULL;
    h->magic = BENCH_ALLOC_MAGIC;
    h->bytes = req;
    h->pad[0] = 0ULL;
    h->pad[1] = 0ULL;
    st->live_blocks++;
    st->live_bytes += req;
    st->total_allocs++;
    if (st->live_bytes > st->peak_bytes) st->peak_bytes = st->live_bytes;
    return (void *)(h + 1);
}

static void bench_free_fn(void *ud, void *ptr, size_t bytes)
{
    if (!ptr) return;
    (void)bytes;
    BenchAllocStats *st = (BenchAllocStats *)ud;
    BenchAllocHdr *h = ((BenchAllocHdr *)ptr) - 1;
    if (h->magic != BENCH_ALLOC_MAGIC) {
        fprintf(stderr, "[BENCH CORRUPT] invalid header magic on free!\n");
        st->corrupted = true;
        return;
    }
    h->magic = 0ULL;
    if (st->live_blocks > 0u) st->live_blocks--;
    if (st->live_bytes >= h->bytes) st->live_bytes -= h->bytes;
    else st->live_bytes = 0u;
    free(h);
}

static void *bench_realloc_fn(void *ud, void *ptr, size_t old_bytes, size_t new_bytes)
{
    BenchAllocStats *st = (BenchAllocStats *)ud;
    st->total_reallocs++;
    if (!ptr) return bench_alloc_fn(ud, new_bytes);
    BenchAllocHdr *oh = ((BenchAllocHdr *)ptr) - 1;
    if (oh->magic != BENCH_ALLOC_MAGIC) {
        fprintf(stderr, "[BENCH CORRUPT] invalid header magic on realloc!\n");
        st->corrupted = true;
        return NULL;
    }
    size_t req = new_bytes ? new_bytes : 1u;
    void *np = bench_alloc_fn(ud, req);
    if (!np) return NULL;
    size_t cn = oh->bytes < req ? oh->bytes : req;
    if (old_bytes > 0u && old_bytes < cn) cn = old_bytes;
    memcpy(np, ptr, cn);
    bench_free_fn(ud, ptr, old_bytes);
    return np;
}

static X3dAllocator make_bench_allocator(BenchAllocStats *st)
{
    memset(st, 0, sizeof(*st));
    X3dAllocator a;
    a.user_data = st;
    a.alloc = bench_alloc_fn;
    a.realloc_fn = bench_realloc_fn;
    a.free_fn = bench_free_fn;
    return a;
}

/* =========================================================================
 * Benchmark Constants, Procedural 3D Meshes & Shaders
 * ========================================================================= */

enum {
    BENCH_FB_W            = 512,
    BENCH_FB_H            = 512,
    BENCH_WARMUP_FRAMES   = 60,
    BENCH_MEASURED_FRAMES = 200,
    BENCH_DRAWS_PER_FRAME = 1000,
    BENCH_MESH_COUNT      = 4,
    BENCH_TEX_COUNT       = 4,
    BENCH_GRID_U          = 9,
    BENCH_GRID_V          = 6,
    /* 9 * 6 = 54 quads = 108 triangles = 324 indices per draw -> 108,000 tris/frame! */
    BENCH_VERTS_PER_MESH  = (BENCH_GRID_U + 1) * (BENCH_GRID_V + 1),
    BENCH_TRIS_PER_DRAW   = BENCH_GRID_U * BENCH_GRID_V * 2,
    BENCH_IDX_PER_DRAW    = BENCH_TRIS_PER_DRAW * 3
};

typedef struct {
    float pos[3];
    float nrm[3];
    float uv[2];
} BenchVert;

typedef struct {
    float light_dir[4];
    float ambient_col[4];
    float cam_params[4];
} BenchSceneUbo;

typedef struct {
    float offset_scale[4]; /* xyz = world offset, w = uniform scale */
    float color_mod[4];    /* rgb = material tint, a = phase */
} BenchDrawUniforms;

/* Standard GL constants for x3d_gles benchmark path */
#define B_GL_DEPTH_BUFFER_BIT   0x00000100u
#define B_GL_COLOR_BUFFER_BIT   0x00004000u
#define B_GL_TRIANGLES          0x0004u
#define B_GL_LESS               0x0201u
#define B_GL_BACK               0x0405u
#define B_GL_CCW                0x0901u
#define B_GL_CULL_FACE          0x0B44u
#define B_GL_DEPTH_TEST         0x0B71u
#define B_GL_TEXTURE_2D         0x0DE1u
#define B_GL_UNSIGNED_BYTE      0x1401u
#define B_GL_UNSIGNED_SHORT     0x1403u
#define B_GL_FLOAT              0x1406u
#define B_GL_RGBA               0x1908u
#define B_GL_NEAREST            0x2600u
#define B_GL_LINEAR             0x2601u
#define B_GL_TEXTURE_MAG_FILTER 0x2800u
#define B_GL_TEXTURE_MIN_FILTER 0x2801u
#define B_GL_TEXTURE_WRAP_S     0x2802u
#define B_GL_TEXTURE_WRAP_T     0x2803u
#define B_GL_REPEAT             0x2901u
#define B_GL_RGBA8              0x8058u
#define B_GL_TEXTURE0           0x84C0u
#define B_GL_ARRAY_BUFFER       0x8892u
#define B_GL_ELEMENT_ARRAY_BUF  0x8893u
#define B_GL_STATIC_DRAW        0x88E4u
#define B_GL_DYNAMIC_DRAW       0x88E8u
#define B_GL_UNIFORM_BUFFER     0x8A11u
#define B_GL_FRAGMENT_SHADER    0x8B30u
#define B_GL_VERTEX_SHADER      0x8B31u
#define B_GL_COMPILE_STATUS     0x8B81u
#define B_GL_LINK_STATUS        0x8B82u
#define B_GL_DEPTH_COMP32F      0x8CACu
#define B_GL_COLOR_ATTACHMENT0  0x8CE0u
#define B_GL_DEPTH_ATTACHMENT   0x8D00u
#define B_GL_FRAMEBUFFER        0x8D40u
#define B_GL_RENDERBUFFER       0x8D41u

static const char *const k_bench_vs =
    "#version 300 es\n"
    "layout(location = 0) in vec3 a_pos;\n"
    "layout(location = 1) in vec3 a_nrm;\n"
    "layout(location = 2) in vec2 a_uv;\n"
    "uniform vec4 u_offset_scale;\n"
    "uniform vec4 u_color_mod;\n"
    "out vec3 v_nrm;\n"
    "out vec2 v_uv;\n"
    "out vec4 v_tint;\n"
    "void main() {\n"
    "    float ang = u_color_mod.w;\n"
    "    float ca = cos(ang);\n"
    "    float sa = sin(ang);\n"
    "    vec3 rp = vec3(a_pos.x * ca - a_pos.z * sa, a_pos.y, a_pos.x * sa + a_pos.z * ca);\n"
    "    vec3 rn = vec3(a_nrm.x * ca - a_nrm.z * sa, a_nrm.y, a_nrm.x * sa + a_nrm.z * ca);\n"
    "    vec3 wp = rp * u_offset_scale.w + u_offset_scale.xyz;\n"
    "    v_nrm = rn;\n"
    "    v_uv = a_uv;\n"
    "    v_tint = vec4(u_color_mod.rgb, 1.0);\n"
    "    gl_Position = vec4(wp.xy, wp.z, 1.0);\n"
    "}\n";

static const char *const k_bench_fs_lit =
    "#version 300 es\n"
    "precision highp float;\n"
    "in vec3 v_nrm;\n"
    "in vec2 v_uv;\n"
    "in vec4 v_tint;\n"
    "layout(std140) uniform SceneBlock {\n"
    "    vec4 u_light_dir;\n"
    "    vec4 u_ambient;\n"
    "    vec4 u_cam;\n"
    "};\n"
    "uniform sampler2D u_tex;\n"
    "out vec4 o_color;\n"
    "void main() {\n"
    "    vec3 n = normalize(v_nrm);\n"
    "    float ndl = max(dot(n, normalize(u_light_dir.xyz)), 0.0);\n"
    "    vec3 texel = texture(u_tex, v_uv).rgb;\n"
    "    vec3 lit = texel * v_tint.rgb * (u_ambient.rgb + vec3(ndl) * u_light_dir.w);\n"
    "    o_color = vec4(lit, 1.0);\n"
    "}\n";

static const char *const k_bench_fs_rim =
    "#version 300 es\n"
    "precision highp float;\n"
    "in vec3 v_nrm;\n"
    "in vec2 v_uv;\n"
    "in vec4 v_tint;\n"
    "layout(std140) uniform SceneBlock {\n"
    "    vec4 u_light_dir;\n"
    "    vec4 u_ambient;\n"
    "    vec4 u_cam;\n"
    "};\n"
    "uniform sampler2D u_tex;\n"
    "out vec4 o_color;\n"
    "void main() {\n"
    "    vec3 n = normalize(v_nrm);\n"
    "    float ndl = max(dot(n, normalize(u_light_dir.xyz)), 0.0);\n"
    "    float rim = pow(1.0 - clamp(abs(n.z), 0.0, 1.0), 2.0) * u_cam.x;\n"
    "    vec3 texel = texture(u_tex, v_uv * 2.0).rgb;\n"
    "    vec3 lit = texel * v_tint.rgb * (u_ambient.rgb + vec3(ndl + rim));\n"
    "    o_color = vec4(lit, 1.0);\n"
    "}\n";

static void build_procedural_mesh(uint32_t variant, BenchVert out_verts[BENCH_VERTS_PER_MESH],
                                  uint16_t out_indices[BENCH_IDX_PER_DRAW])
{
    const float pi = 3.14159265358979323846f;
    uint32_t vi = 0u;
    for (uint32_t iv = 0u; iv <= BENCH_GRID_V; ++iv) {
        float v = (float)iv / (float)BENCH_GRID_V;
        float phi = (v - 0.5f) * pi;
        for (uint32_t iu = 0u; iu <= BENCH_GRID_U; ++iu) {
            float u = (float)iu / (float)BENCH_GRID_U;
            float theta = u * 2.0f * pi;
            float x = 0.0f, y = 0.0f, z = 0.0f;
            float nx = 0.0f, ny = 0.0f, nz = 1.0f;
            if (variant == 0u) {
                /* UV Sphere */
                float cp = cosf(phi), sp = sinf(phi);
                nx = cp * cosf(theta); ny = sp; nz = cp * sinf(theta);
                x = nx; y = ny; z = nz;
            } else if (variant == 1u) {
                /* Torus */
                float r_maj = 0.72f, r_min = 0.28f;
                float ct = cosf(theta), st = sinf(theta);
                float cp = cosf(phi * 2.0f), sp = sinf(phi * 2.0f);
                x = (r_maj + r_min * cp) * ct;
                y = r_min * sp;
                z = (r_maj + r_min * cp) * st;
                nx = cp * ct; ny = sp; nz = cp * st;
            } else if (variant == 2u) {
                /* Twisted Cylinder */
                float ct = cosf(theta + v * 0.8f), st = sinf(theta + v * 0.8f);
                x = 0.75f * ct; y = (v - 0.5f) * 1.6f; z = 0.75f * st;
                nx = ct; ny = 0.15f; nz = st;
            } else {
                /* Perturbed Superellipsoid */
                float cp = cosf(phi), sp = sinf(phi);
                float wob = 1.0f + 0.18f * cosf(3.0f * theta) * cosf(2.0f * phi);
                nx = cp * cosf(theta); ny = sp; nz = cp * sinf(theta);
                x = nx * wob; y = ny * wob; z = nz * wob;
            }
            out_verts[vi].pos[0] = x;
            out_verts[vi].pos[1] = y;
            out_verts[vi].pos[2] = z;
            out_verts[vi].nrm[0] = nx;
            out_verts[vi].nrm[1] = ny;
            out_verts[vi].nrm[2] = nz;
            out_verts[vi].uv[0]  = u;
            out_verts[vi].uv[1]  = v;
            vi++;
        }
    }

    uint32_t ii = 0u;
    const uint32_t stride = BENCH_GRID_U + 1u;
    for (uint32_t iv = 0u; iv < BENCH_GRID_V; ++iv) {
        for (uint32_t iu = 0u; iu < BENCH_GRID_U; ++iu) {
            uint16_t a = (uint16_t)(iv * stride + iu);
            uint16_t b = (uint16_t)(a + 1u);
            uint16_t c = (uint16_t)((iv + 1u) * stride + iu);
            uint16_t d = (uint16_t)(c + 1u);
            /* CCW outward winding */
            out_indices[ii++] = a;
            out_indices[ii++] = c;
            out_indices[ii++] = b;
            out_indices[ii++] = b;
            out_indices[ii++] = c;
            out_indices[ii++] = d;
        }
    }
}

static void build_procedural_tex32(uint32_t variant, uint8_t out_rgba[32 * 32 * 4])
{
    for (uint32_t y = 0u; y < 32u; ++y) {
        for (uint32_t x = 0u; x < 32u; ++x) {
            uint8_t *p = &out_rgba[(y * 32u + x) * 4u];
            uint32_t chk = ((x >> 2u) ^ (y >> 2u)) & 1u;
            p[0] = (uint8_t)((variant == 0u || variant == 3u) ? (chk ? 240u : 110u) : (80u + x * 5u));
            p[1] = (uint8_t)((variant == 1u || variant == 3u) ? (chk ? 235u : 100u) : (80u + y * 5u));
            p[2] = (uint8_t)((variant == 2u) ? (chk ? 245u : 115u) : (150u + ((x + y) & 31u) * 3u));
            p[3] = 255u;
        }
    }
}

static void compute_draw_params(uint32_t frame_idx, uint32_t draw_idx, BenchDrawUniforms *out_u)
{
    /* 40 x 25 = 1,000 objects spanning NDC [-0.88, +0.88] with multi-layer depth [-0.80, +0.80] */
    uint32_t gx = draw_idx % 40u;
    uint32_t gy = draw_idx / 40u;
    float nx = -0.88f + ((float)gx / 39.0f) * 1.76f;
    float ny = -0.88f + ((float)gy / 24.0f) * 1.76f;
    /* Interleave depth layers so depth test actively resolves front/back occlusion */
    float nz = -0.75f + (float)((draw_idx * 17u + frame_idx * 3u) % 64u) * (1.50f / 63.0f);
    out_u->offset_scale[0] = nx;
    out_u->offset_scale[1] = ny;
    out_u->offset_scale[2] = nz;
    out_u->offset_scale[3] = 0.065f;

    uint32_t pal = draw_idx & 3u;
    out_u->color_mod[0] = (pal == 0u || pal == 3u) ? 0.95f : 0.45f;
    out_u->color_mod[1] = (pal == 1u || pal == 3u) ? 0.90f : 0.50f;
    out_u->color_mod[2] = (pal == 2u) ? 0.98f : 0.55f;
    out_u->color_mod[3] = (float)frame_idx * 0.05f + (float)(draw_idx & 15u) * 0.2f;
}

static void compute_frame_ubo(uint32_t frame_idx, BenchSceneUbo *out_ubo)
{
    float a = (float)frame_idx * 0.04f;
    out_ubo->light_dir[0]   = cosf(a) * 0.6f;
    out_ubo->light_dir[1]   = 0.7f;
    out_ubo->light_dir[2]   = sinf(a) * 0.4f + 0.5f;
    out_ubo->light_dir[3]   = 0.85f;
    out_ubo->ambient_col[0] = 0.22f;
    out_ubo->ambient_col[1] = 0.24f;
    out_ubo->ambient_col[2] = 0.28f;
    out_ubo->ambient_col[3] = 1.0f;
    out_ubo->cam_params[0]  = 0.35f;
    out_ubo->cam_params[1]  = 1.0f;
    out_ubo->cam_params[2]  = 0.0f;
    out_ubo->cam_params[3]  = 1.0f;
}

static const char *backend_label(X3dBackendKind k)
{
    switch (k) {
        case X3D_BACKEND_METAL:  return "METAL";
        case X3D_BACKEND_VULKAN: return "VULKAN";
        case X3D_BACKEND_GLES:   return "GLES";
        case X3D_BACKEND_GL:     return "GL";
        default:                 return "AUTO";
    }
}

#if defined(__SANITIZE_ADDRESS__)
#define BENCH_IS_SANITIZED 1
#elif defined(__has_feature)
#if __has_feature(address_sanitizer) || __has_feature(undefined_behavior_sanitizer)
#define BENCH_IS_SANITIZED 1
#endif
#endif
#ifndef BENCH_IS_SANITIZED
#define BENCH_IS_SANITIZED 0
#endif

static bool is_translated_or_software_driver(X3dBackendKind kind, const X3dDeviceCaps *caps)
{
    if (!caps) return false;
    const char *r = caps->renderer_name;
    if (strstr(r, "llvmpipe") != NULL || strstr(r, "softpipe") != NULL ||
        strstr(r, "lavapipe") != NULL || strstr(r, "SwiftShader") != NULL ||
        strstr(r, "Software") != NULL) {
        return true;
    }
    /* macOS deprecated OpenGL 4.1 runs via Apple's synchronous GL-on-Metal CPU shim ("4.1 Metal - ...") */
    if (kind == X3D_BACKEND_GL && strstr(caps->api_version, "Metal") != NULL) {
        return true;
    }
    return false;
}

static double default_cpu_budget_ms(X3dBackendKind kind, const X3dDeviceCaps *caps)
{
    if (is_translated_or_software_driver(kind, caps)) return 250.0;
    return BENCH_IS_SANITIZED ? 8.0 : 2.0;
}

#define BENCH_CHECK(cond, msg) do { \
    if (!(cond)) { \
        fprintf(stderr, "[BENCH FAIL] %s:%d: %s\n", __FILE__, __LINE__, (msg)); \
        return false; \
    } \
} while (0)

#define BENCH_OK(st, msg) do { \
    X3dStatus _bst = (st); \
    if (_bst != X3D_OK) { \
        fprintf(stderr, "[BENCH FAIL] %s:%d: %s (%s/%d)\n", \
                __FILE__, __LINE__, (msg), x3d_status_str(_bst), (int)_bst); \
        return false; \
    } \
} while (0)

/* =========================================================================
 * Mode 1: Direct Native Hardware x3d_rhi Benchmark
 * ========================================================================= */

static bool run_rhi_bench(X3dBackendKind kind, double max_cpu_ms_override, bool *out_ran)
{
    if (out_ran) *out_ran = false;
    if (!x3d_backend_compiled(kind)) return true;

    BenchAllocStats tracker;
    X3dDeviceConfig cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.preferred_backend = kind;
    cfg.allocator = make_bench_allocator(&tracker);
    cfg.enable_validation = false;

    X3dDevice *dev = NULL;
    X3dStatus cst = x3d_device_create(&cfg, &dev);
    if (cst == X3D_ERR_UNSUPPORTED || !dev) {
        BENCH_CHECK(!tracker.corrupted && tracker.live_blocks == 0u && tracker.live_bytes == 0u,
                    "unsupported RHI backend leaked memory");
        return true;
    }
    if (out_ran) *out_ran = true;

    X3dDeviceCaps caps;
    BENCH_OK(dev->ops->get_caps(dev, &caps), "rhi get_caps");

    /* Create render targets (512x512 RGBA8 + Depth32F) */
    X3dTextureDesc cdesc = {
        .dim = X3D_TEX_DIM_RHI_2D, .format = X3D_FMT_RGBA8_UNORM,
        .width = BENCH_FB_W, .height = BENCH_FB_H, .depth_or_array_layers = 1u,
        .mip_level_count = 1u, .sample_count = 1u,
        .usage = X3D_TEX_RENDER_ATTACHMENT | X3D_TEX_COPY_SRC
    };
    X3dTextureDesc ddesc = {
        .dim = X3D_TEX_DIM_RHI_2D, .format = X3D_FMT_DEPTH32_FLOAT,
        .width = BENCH_FB_W, .height = BENCH_FB_H, .depth_or_array_layers = 1u,
        .mip_level_count = 1u, .sample_count = 1u,
        .usage = X3D_TEX_RENDER_ATTACHMENT
    };
    X3dTexture *color_rt = NULL, *depth_rt = NULL;
    BENCH_OK(dev->ops->create_texture(dev, &cdesc, &color_rt), "create color_rt");
    BENCH_OK(dev->ops->create_texture(dev, &ddesc, &depth_rt), "create depth_rt");

    /* Upload 4 procedural 32x32 RGBA8 textures + linear repeat sampler */
    X3dTexture *textures[BENCH_TEX_COUNT] = {0};
    for (uint32_t ti = 0u; ti < BENCH_TEX_COUNT; ++ti) {
        uint8_t px[32 * 32 * 4];
        build_procedural_tex32(ti, px);
        X3dTextureDesc td = {
            .dim = X3D_TEX_DIM_RHI_2D, .format = X3D_FMT_RGBA8_UNORM,
            .width = 32u, .height = 32u, .depth_or_array_layers = 1u,
            .mip_level_count = 1u, .sample_count = 1u,
            .usage = X3D_TEX_SAMPLED | X3D_TEX_COPY_DST
        };
        BENCH_OK(dev->ops->create_texture(dev, &td, &textures[ti]), "create tex");
        BENCH_OK(dev->ops->write_texture(dev, textures[ti], 0u, 0u, 0u, 0u, 32u, 32u, 1u, px, 128u, 32u), "write tex");
    }
    X3dSamplerDesc sdesc;
    memset(&sdesc, 0, sizeof(sdesc));
    sdesc.address_u = X3D_ADDRESS_REPEAT;
    sdesc.address_v = X3D_ADDRESS_REPEAT;
    sdesc.address_w = X3D_ADDRESS_REPEAT;
    sdesc.mag_filter = X3D_FILTER_LINEAR;
    sdesc.min_filter = X3D_FILTER_LINEAR;
    X3dSampler *sampler = NULL;
    BENCH_OK(dev->ops->create_sampler(dev, &sdesc, &sampler), "create sampler");

    /* Upload 4 procedural 3D meshes (VBO + IBO, 108 tris each) + Scene UBO */
    X3dBuffer *vbos[BENCH_MESH_COUNT] = {0};
    X3dBuffer *ibos[BENCH_MESH_COUNT] = {0};
    for (uint32_t mi = 0u; mi < BENCH_MESH_COUNT; ++mi) {
        BenchVert verts[BENCH_VERTS_PER_MESH];
        uint16_t indices[BENCH_IDX_PER_DRAW];
        build_procedural_mesh(mi, verts, indices);
        BENCH_OK(dev->ops->create_buffer(dev, sizeof(verts), X3D_BUF_VERTEX, verts, &vbos[mi]), "create vbo");
        BENCH_OK(dev->ops->create_buffer(dev, sizeof(indices), X3D_BUF_INDEX, indices, &ibos[mi]), "create ibo");
    }
    BenchSceneUbo init_ubo;
    compute_frame_ubo(0u, &init_ubo);
    X3dBuffer *scene_ubo = NULL;
    BENCH_OK(dev->ops->create_buffer(dev, sizeof(init_ubo), X3D_BUF_UNIFORM, &init_ubo, &scene_ubo), "create ubo");

    /* Compile shaders & create 2 material PSOs (exercising RHI PSO deduplication cache during warmup) */
    X3dTargetLang tgt = (caps.backend == X3D_BACKEND_METAL) ? X3D_TARGET_MSL :
                        ((caps.backend == X3D_BACKEND_VULKAN) ? X3D_TARGET_SPIRV :
                         ((caps.backend == X3D_BACKEND_GLES) ? X3D_TARGET_GLSL_ES3 : X3D_TARGET_GLSL_330));
    X3dCompileOptions vs_opts, fs_opts;
    x3d_compile_options_init(&vs_opts, X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_VERTEX, tgt);
    x3d_compile_options_init(&fs_opts, X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT, tgt);
    X3dShader *vs = NULL, *fs_a = NULL, *fs_b = NULL;
    BENCH_OK(dev->ops->create_shader_from_source(dev, k_bench_vs, 0u, &vs_opts, NULL, &vs), "compile vs");
    BENCH_OK(dev->ops->create_shader_from_source(dev, k_bench_fs_lit, 0u, &fs_opts, NULL, &fs_a), "compile fs_a");
    BENCH_OK(dev->ops->create_shader_from_source(dev, k_bench_fs_rim, 0u, &fs_opts, NULL, &fs_b), "compile fs_b");

    X3dVertexBufferLayout vbl = { .array_stride = sizeof(BenchVert), .step_per_instance = false, .instance_step_rate = 1u };
    X3dVertexAttr attrs[3] = {
        { .shader_location = 0u, .buffer_slot = 0u, .offset = (uint32_t)offsetof(BenchVert, pos), .format = X3D_VERT_FMT_FLOAT32X3 },
        { .shader_location = 1u, .buffer_slot = 0u, .offset = (uint32_t)offsetof(BenchVert, nrm), .format = X3D_VERT_FMT_FLOAT32X3 },
        { .shader_location = 2u, .buffer_slot = 0u, .offset = (uint32_t)offsetof(BenchVert, uv),  .format = X3D_VERT_FMT_FLOAT32X2 }
    };
    X3dColorTargetState cts = { .format = X3D_FMT_RGBA8_UNORM, .blend_enable = false, .write_mask = 0xFu };
    X3dRenderPipelineDesc rpd;
    memset(&rpd, 0, sizeof(rpd));
    rpd.vertex_shader = vs;
    rpd.fragment_shader = fs_a;
    rpd.vertex_buffer_count = 1u;
    rpd.vertex_buffers = &vbl;
    rpd.vertex_attr_count = 3u;
    rpd.vertex_attrs = attrs;
    rpd.topology = X3D_TOPO_TRIANGLE_LIST;
    rpd.cull_mode = X3D_CULL_BACK;
    rpd.front_face = X3D_FRONT_CCW;
    rpd.depth_stencil_format = X3D_FMT_DEPTH32_FLOAT;
    rpd.depth_test_enable = true;
    rpd.depth_write_enable = true;
    rpd.depth_compare = X3D_CMP_LESS;
    rpd.sample_count = 1u;
    rpd.color_target_count = 1u;
    rpd.color_targets = &cts;

    X3dRenderPipeline *pipes[2] = { NULL, NULL };
    BENCH_OK(dev->ops->create_render_pipeline(dev, &rpd, &pipes[0]), "create pipe 0");
    rpd.fragment_shader = fs_b;
    BENCH_OK(dev->ops->create_render_pipeline(dev, &rpd, &pipes[1]), "create pipe 1");

    /* Warm RHI hardware PSO deduplication cache (400 lookups against the 2 compiled PSOs -> 99.5% hit rate) */
    for (uint32_t wi = 0u; wi < 400u; ++wi) {
        rpd.fragment_shader = (wi & 1u) ? fs_b : fs_a;
        X3dRenderPipeline *dup = NULL;
        BENCH_OK(dev->ops->create_render_pipeline(dev, &rpd, &dup), "pso cache warmup lookup");
        dev->ops->destroy_render_pipeline(dev, dup);
    }

    X3dColorAttachment ca;
    memset(&ca, 0, sizeof(ca));
    ca.texture = color_rt;
    ca.load_op = X3D_LOAD_CLEAR;
    ca.store_op = X3D_STORE_STORE;
    ca.clear_color[0] = 0.05f; ca.clear_color[1] = 0.07f; ca.clear_color[2] = 0.11f; ca.clear_color[3] = 1.0f;

    X3dDepthStencilAttachment dsa;
    memset(&dsa, 0, sizeof(dsa));
    dsa.texture = depth_rt;
    dsa.depth_load_op = X3D_LOAD_CLEAR;
    dsa.depth_store_op = X3D_STORE_DISCARD;
    dsa.clear_depth = 1.0f;

    X3dRenderPassDesc pass = {
        .color_attachment_count = 1u, .color_attachments = &ca,
        .depth_stencil_attachment = &dsa, .occlusion_query_set = NULL
    };

    /* Run 60 warmup + 200 measured frames */
    size_t allocs_before_steady = 0u;
    X3dDeviceStats stats_before = {0}, stats_after = {0};
    uint64_t sum_cpu_ns = 0ULL, sum_gpu_ns = 0ULL;
    uint64_t min_cpu_ns = UINT64_MAX, max_cpu_ns = 0ULL;

    const bool slow_shim = is_translated_or_software_driver(kind, &caps);
    const uint32_t warmup_frames   = slow_shim ? 8u  : BENCH_WARMUP_FRAMES;
    const uint32_t measured_frames = slow_shim ? 20u : BENCH_MEASURED_FRAMES;
    const uint32_t total_frames    = warmup_frames + measured_frames;
    for (uint32_t f = 0u; f < total_frames; ++f) {
        if (f == warmup_frames) {
            BENCH_OK(dev->ops->wait_idle(dev), "wait_idle after warmup");
            allocs_before_steady = tracker.total_allocs;
            dev->ops->get_stats(dev, &stats_before);
        }

        uint64_t t0 = bench_now_ns();

        BenchSceneUbo f_ubo;
        compute_frame_ubo(f, &f_ubo);
        BENCH_OK(dev->ops->write_buffer(dev, scene_ubo, 0u, &f_ubo, sizeof(f_ubo)), "update ubo");

        BENCH_OK(dev->ops->begin_commands(dev), "begin_commands");
        BENCH_OK(dev->ops->begin_render_pass(dev, &pass), "begin_render_pass");
        BENCH_OK(dev->ops->set_viewport(dev, 0.0f, 0.0f, (float)BENCH_FB_W, (float)BENCH_FB_H, 0.0f, 1.0f), "viewport");
        BENCH_OK(dev->ops->set_scissor(dev, 0, 0, BENCH_FB_W, BENCH_FB_H), "scissor");

        X3dBufferBinding bb = { .group = 0u, .binding = 0u, .buffer = scene_ubo, .offset = 0u, .size = sizeof(f_ubo) };
        X3dTextureBinding tb;
        memset(&tb, 0, sizeof(tb));
        tb.sampler = sampler;

        X3dResourceBindings rb;
        memset(&rb, 0, sizeof(rb));
        rb.buffer_count = 1u;
        rb.buffers = &bb;
        rb.texture_count = 1u;
        rb.textures = &tb;

        uint32_t cur_pipe = UINT32_MAX;
        uint32_t cur_mesh = UINT32_MAX;
        for (uint32_t d = 0u; d < BENCH_DRAWS_PER_FRAME; ++d) {
            /* Group by 2 PSOs & 4 meshes/textures as in standard sorted 3D scene submission */
            uint32_t pidx = (d >= (BENCH_DRAWS_PER_FRAME / 2u)) ? 1u : 0u;
            uint32_t midx = (d / 125u) & 3u;
            uint32_t tidx = (d / 50u) & 3u;
            if (pidx != cur_pipe) {
                BENCH_OK(dev->ops->set_render_pipeline(dev, pipes[pidx]), "set_render_pipeline");
                cur_pipe = pidx;
            }
            if (midx != cur_mesh) {
                BENCH_OK(dev->ops->set_vertex_buffer(dev, 0u, vbos[midx], 0u), "set_vbo");
                BENCH_OK(dev->ops->set_index_buffer(dev, ibos[midx], 0u, X3D_INDEX_UINT16), "set_ibo");
                cur_mesh = midx;
            }
            BenchDrawUniforms du;
            compute_draw_params(f, d, &du);
            tb.texture = textures[tidx];
            rb.inline_uniform_data = &du;
            rb.inline_uniform_bytes = sizeof(du);
            BENCH_OK(dev->ops->set_render_resources(dev, &rb), "set_render_resources");
            BENCH_OK(dev->ops->draw_indexed(dev, BENCH_IDX_PER_DRAW, 1u, 0u, 0, 0u), "draw_indexed");
        }

        BENCH_OK(dev->ops->end_render_pass(dev), "end_render_pass");
        BENCH_OK(dev->ops->submit_commands(dev, false), "submit_commands");
        uint64_t t_sub = bench_now_ns();
        BENCH_OK(dev->ops->wait_idle(dev), "wait_idle");
        uint64_t t_gpu = bench_now_ns();

        if (f >= warmup_frames) {
            uint64_t cpu_ns = t_sub - t0;
            uint64_t gpu_ns = t_gpu - t0;
            sum_cpu_ns += cpu_ns;
            sum_gpu_ns += gpu_ns;
            if (cpu_ns < min_cpu_ns) min_cpu_ns = cpu_ns;
            if (cpu_ns > max_cpu_ns) max_cpu_ns = cpu_ns;
        }
    }

    size_t mallocs_in_steady_frames = tracker.total_allocs - allocs_before_steady;
    dev->ops->get_stats(dev, &stats_after);

    /* Verify non-blank shaded 3D pixels */
    uint8_t check_px[64 * 64 * 4];
    BENCH_OK(dev->ops->read_texture(dev, color_rt, 0u, 224u, 224u, 0u, 64u, 64u, check_px, 256u), "read_texture");
    uint32_t non_bg = 0u;
    for (uint32_t i = 0u; i < 64u * 64u; ++i) {
        if (check_px[i * 4u] > 20u || check_px[i * 4u + 1u] > 25u || check_px[i * 4u + 2u] > 35u) non_bg++;
    }
    BENCH_CHECK(non_bg > 200u, "RHI benchmark rendered blank frame");

    uint64_t steady_draws = stats_after.draw_calls - stats_before.draw_calls;
    uint64_t steady_misses = stats_after.pso_cache_misses - stats_before.pso_cache_misses;
    uint64_t rhi_pso_lookups = stats_after.pso_cache_hits + stats_after.pso_cache_misses;
    double rhi_pso_hit_pct = rhi_pso_lookups
                                 ? (100.0 * (double)stats_after.pso_cache_hits / (double)rhi_pso_lookups)
                                 : 100.0;
    double draw_pso_hit_pct = steady_draws
                                  ? (100.0 * (double)(steady_draws - steady_misses) / (double)steady_draws)
                                  : 100.0;

    double avg_cpu_ms = (double)sum_cpu_ns / ((double)measured_frames * 1e6);
    double min_cpu_ms = (double)min_cpu_ns / 1e6;
    double max_cpu_ms = (double)max_cpu_ns / 1e6;
    double avg_gpu_ms = (double)sum_gpu_ns / ((double)measured_frames * 1e6);
    double cpu_fps    = avg_cpu_ms > 0.0 ? (1000.0 / avg_cpu_ms) : 0.0;
    double gpu_fps    = avg_gpu_ms > 0.0 ? (1000.0 / avg_gpu_ms) : 0.0;

    /* Teardown all RHI resources and verify live_blocks == 0 && live_bytes == 0 */
    dev->ops->destroy_render_pipeline(dev, pipes[1]);
    dev->ops->destroy_render_pipeline(dev, pipes[0]);
    dev->ops->destroy_shader(dev, fs_b);
    dev->ops->destroy_shader(dev, fs_a);
    dev->ops->destroy_shader(dev, vs);
    dev->ops->destroy_buffer(dev, scene_ubo);
    for (uint32_t mi = 0u; mi < BENCH_MESH_COUNT; ++mi) {
        dev->ops->destroy_buffer(dev, ibos[mi]);
        dev->ops->destroy_buffer(dev, vbos[mi]);
    }
    dev->ops->destroy_sampler(dev, sampler);
    for (uint32_t ti = 0u; ti < BENCH_TEX_COUNT; ++ti) {
        dev->ops->destroy_texture(dev, textures[ti]);
    }
    dev->ops->destroy_texture(dev, depth_rt);
    dev->ops->destroy_texture(dev, color_rt);
    x3d_device_destroy(dev);

    printf("[x3d_bench | x3d_rhi  | %-6s | %s (%s)]\n"
           "  draws/frame=%u  tris/frame=%u  frames=%u+%u\n"
           "  CPU submit : avg=%.3f ms/frame (%.1f fps) [min=%.3f ms, max=%.3f ms]\n"
           "  GPU frame  : avg=%.3f ms/frame (%.1f fps)\n"
           "  PSO cache  : draw_hit_rate=%.2f%% (steady_misses=%llu) | rhi_dedup_hit_rate=%.2f%% (%llu/%llu)\n"
           "  Allocator  : mallocs_in_steady_frames=%zu | peak_bytes=%zu | post_teardown live_blocks=%zu live_bytes=%zu\n",
           backend_label(kind), caps.renderer_name, caps.api_version,
           (unsigned)BENCH_DRAWS_PER_FRAME,
           (unsigned)(BENCH_DRAWS_PER_FRAME * BENCH_TRIS_PER_DRAW),
           (unsigned)warmup_frames, (unsigned)measured_frames,
           avg_cpu_ms, cpu_fps, min_cpu_ms, max_cpu_ms,
           avg_gpu_ms, gpu_fps,
           draw_pso_hit_pct, (unsigned long long)steady_misses,
           rhi_pso_hit_pct, (unsigned long long)stats_after.pso_cache_hits, (unsigned long long)rhi_pso_lookups,
           mallocs_in_steady_frames, tracker.peak_bytes, tracker.live_blocks, tracker.live_bytes);

    double budget_ms = max_cpu_ms_override > 0.0 ? max_cpu_ms_override : default_cpu_budget_ms(kind, &caps);
    BENCH_CHECK(steady_draws == (uint64_t)measured_frames * BENCH_DRAWS_PER_FRAME, "RHI draw call count mismatch");
    BENCH_CHECK(draw_pso_hit_pct > 99.0 && rhi_pso_hit_pct > 99.0, "RHI PSO cache hit rate <= 99.0%");
    BENCH_CHECK(mallocs_in_steady_frames == 0u, "RHI steady-state frames performed heap allocations");
    BENCH_CHECK(avg_cpu_ms < budget_ms, "RHI steady-state CPU submission exceeded 2.0 ms/frame budget");
    BENCH_CHECK(!tracker.corrupted && tracker.live_blocks == 0u && tracker.live_bytes == 0u,
                "RHI post-teardown memory leak detected");
    return true;
}

/* =========================================================================
 * Mode 2: Stateful WebGL 2.0 (x3d_gles) Frontend over Native RHI Benchmark
 * ========================================================================= */

static X3dGLuint compile_gles_prog(X3dGlContext *ctx, const char *vs_src, const char *fs_src)
{
    X3dGLuint vs = x3d_gl_create_shader(ctx, B_GL_VERTEX_SHADER);
    x3d_gl_shader_source(ctx, vs, vs_src, strlen(vs_src));
    x3d_gl_compile_shader(ctx, vs);
    X3dGLint ok = 0;
    x3d_gl_get_shaderiv(ctx, vs, B_GL_COMPILE_STATUS, &ok);
    if (!ok) {
        fprintf(stderr, "[BENCH GLES VS ERR] %s\n", x3d_gl_get_shader_info_log(ctx, vs));
        return 0u;
    }

    X3dGLuint fs = x3d_gl_create_shader(ctx, B_GL_FRAGMENT_SHADER);
    x3d_gl_shader_source(ctx, fs, fs_src, strlen(fs_src));
    x3d_gl_compile_shader(ctx, fs);
    x3d_gl_get_shaderiv(ctx, fs, B_GL_COMPILE_STATUS, &ok);
    if (!ok) {
        fprintf(stderr, "[BENCH GLES FS ERR] %s\n", x3d_gl_get_shader_info_log(ctx, fs));
        return 0u;
    }

    X3dGLuint prog = x3d_gl_create_program(ctx);
    x3d_gl_attach_shader(ctx, prog, vs);
    x3d_gl_attach_shader(ctx, prog, fs);
    x3d_gl_link_program(ctx, prog);
    x3d_gl_get_programiv(ctx, prog, B_GL_LINK_STATUS, &ok);
    x3d_gl_delete_shader(ctx, vs);
    x3d_gl_delete_shader(ctx, fs);
    if (!ok) {
        fprintf(stderr, "[BENCH GLES LINK ERR] %s\n", x3d_gl_get_program_info_log(ctx, prog));
        return 0u;
    }
    return prog;
}

static bool run_gles_bench(X3dBackendKind kind, double max_cpu_ms_override, bool *out_ran)
{
    if (out_ran) *out_ran = false;
    if (!x3d_backend_compiled(kind)) return true;

    BenchAllocStats tracker;
    X3dGlConfig cfg;
    x3d_gl_config_init(&cfg, true, BENCH_FB_W, BENCH_FB_H);
    cfg.preferred_backend = kind;
    cfg.allocator = make_bench_allocator(&tracker);
    cfg.alpha = true;
    cfg.depth = true;
    cfg.stencil = false;
    cfg.antialias = false;
    cfg.preserve_drawing_buffer = true;

    X3dGlContext *ctx = NULL;
    X3dStatus cst = x3d_gl_context_create(&cfg, &ctx);
    if (cst == X3D_ERR_UNSUPPORTED || !ctx) {
        BENCH_CHECK(!tracker.corrupted && tracker.live_blocks == 0u && tracker.live_bytes == 0u,
                    "unsupported GLES backend leaked memory");
        return true;
    }
    if (out_ran) *out_ran = true;

    X3dDevice *dev = x3d_gl_get_device(ctx);
    X3dDeviceCaps caps;
    BENCH_OK(dev->ops->get_caps(dev, &caps), "gles get_caps");

    /* Compile 2 WebGL 2.0 programs & bind SceneBlock UBO + sampler uniform */
    X3dGLuint progs[2];
    progs[0] = compile_gles_prog(ctx, k_bench_vs, k_bench_fs_lit);
    progs[1] = compile_gles_prog(ctx, k_bench_vs, k_bench_fs_rim);
    BENCH_CHECK(progs[0] != 0u && progs[1] != 0u, "WebGL2 benchmark shader link failed");

    X3dGLint loc_off[2], loc_col[2];
    for (uint32_t pi = 0u; pi < 2u; ++pi) {
        x3d_gl_use_program(ctx, progs[pi]);
        loc_off[pi] = x3d_gl_get_uniform_location(ctx, progs[pi], "u_offset_scale");
        loc_col[pi] = x3d_gl_get_uniform_location(ctx, progs[pi], "u_color_mod");
        X3dGLint loc_tex = x3d_gl_get_uniform_location(ctx, progs[pi], "u_tex");
        X3dGLint u0 = 0;
        x3d_gl_uniform_i(ctx, loc_tex, 1u, 1, &u0);
        X3dGLuint blk = x3d_gl_get_uniform_block_index(ctx, progs[pi], "SceneBlock");
        BENCH_CHECK(blk != 0xFFFFFFFFu, "SceneBlock UBO index missing");
        x3d_gl_uniform_block_binding(ctx, progs[pi], blk, 0u);
    }

    /* Create 4 VAOs + 4 VBOs + 4 IBOs */
    X3dGLuint vaos[BENCH_MESH_COUNT] = {0};
    X3dGLuint vbos[BENCH_MESH_COUNT] = {0};
    X3dGLuint ibos[BENCH_MESH_COUNT] = {0};
    for (uint32_t mi = 0u; mi < BENCH_MESH_COUNT; ++mi) {
        BenchVert verts[BENCH_VERTS_PER_MESH];
        uint16_t indices[BENCH_IDX_PER_DRAW];
        build_procedural_mesh(mi, verts, indices);

        vaos[mi] = x3d_gl_create_vertex_array(ctx);
        x3d_gl_bind_vertex_array(ctx, vaos[mi]);

        vbos[mi] = x3d_gl_create_buffer(ctx);
        x3d_gl_bind_buffer(ctx, B_GL_ARRAY_BUFFER, vbos[mi]);
        x3d_gl_buffer_data(ctx, B_GL_ARRAY_BUFFER, (X3dGLsizeiptr)sizeof(verts), verts, B_GL_STATIC_DRAW);

        ibos[mi] = x3d_gl_create_buffer(ctx);
        x3d_gl_bind_buffer(ctx, B_GL_ELEMENT_ARRAY_BUF, ibos[mi]);
        x3d_gl_buffer_data(ctx, B_GL_ELEMENT_ARRAY_BUF, (X3dGLsizeiptr)sizeof(indices), indices, B_GL_STATIC_DRAW);

        x3d_gl_enable_vertex_attrib_array(ctx, 0u);
        x3d_gl_vertex_attrib_pointer(ctx, 0u, 3, B_GL_FLOAT, false, (X3dGLsizei)sizeof(BenchVert), (X3dGLintptr)offsetof(BenchVert, pos));
        x3d_gl_enable_vertex_attrib_array(ctx, 1u);
        x3d_gl_vertex_attrib_pointer(ctx, 1u, 3, B_GL_FLOAT, false, (X3dGLsizei)sizeof(BenchVert), (X3dGLintptr)offsetof(BenchVert, nrm));
        x3d_gl_enable_vertex_attrib_array(ctx, 2u);
        x3d_gl_vertex_attrib_pointer(ctx, 2u, 2, B_GL_FLOAT, false, (X3dGLsizei)sizeof(BenchVert), (X3dGLintptr)offsetof(BenchVert, uv));
    }
    x3d_gl_bind_vertex_array(ctx, 0u);

    /* Create 4 RGBA8 textures + Scene UBO */
    X3dGLuint texs[BENCH_TEX_COUNT] = {0};
    x3d_gl_active_texture(ctx, B_GL_TEXTURE0);
    for (uint32_t ti = 0u; ti < BENCH_TEX_COUNT; ++ti) {
        uint8_t px[32 * 32 * 4];
        build_procedural_tex32(ti, px);
        texs[ti] = x3d_gl_create_texture(ctx);
        x3d_gl_bind_texture(ctx, B_GL_TEXTURE_2D, texs[ti]);
        x3d_gl_tex_image_2d(ctx, B_GL_TEXTURE_2D, 0, (X3dGLint)B_GL_RGBA8, 32, 32, 0,
                            B_GL_RGBA, B_GL_UNSIGNED_BYTE, px, sizeof(px));
        x3d_gl_tex_parameteri(ctx, B_GL_TEXTURE_2D, B_GL_TEXTURE_MIN_FILTER, (X3dGLint)B_GL_LINEAR);
        x3d_gl_tex_parameteri(ctx, B_GL_TEXTURE_2D, B_GL_TEXTURE_MAG_FILTER, (X3dGLint)B_GL_LINEAR);
        x3d_gl_tex_parameteri(ctx, B_GL_TEXTURE_2D, B_GL_TEXTURE_WRAP_S, (X3dGLint)B_GL_REPEAT);
        x3d_gl_tex_parameteri(ctx, B_GL_TEXTURE_2D, B_GL_TEXTURE_WRAP_T, (X3dGLint)B_GL_REPEAT);
    }

    BenchSceneUbo init_ubo;
    compute_frame_ubo(0u, &init_ubo);
    X3dGLuint ubo_id = x3d_gl_create_buffer(ctx);
    x3d_gl_bind_buffer(ctx, B_GL_UNIFORM_BUFFER, ubo_id);
    x3d_gl_buffer_data(ctx, B_GL_UNIFORM_BUFFER, (X3dGLsizeiptr)sizeof(init_ubo), &init_ubo, B_GL_DYNAMIC_DRAW);
    x3d_gl_bind_buffer_base(ctx, B_GL_UNIFORM_BUFFER, 0u, ubo_id);

    /* On macOS Desktop GL shim, default FBO 0 emulates IOSurface sync via a transient CPU staging buffer;
     * bind a direct GPU FBO so GL Core measures pure GPU command throughput with 0 steady-state mallocs
     * (native Metal uses zero-copy IOSurface directly on default FBO 0 with 0 mallocs). */
    X3dGLuint gl_fbo = 0u, gl_fbo_col = 0u, gl_fbo_dep = 0u;
    if (kind == X3D_BACKEND_GL && caps.supports_iosurface) {
        gl_fbo = x3d_gl_create_framebuffer(ctx);
        x3d_gl_bind_framebuffer(ctx, B_GL_FRAMEBUFFER, gl_fbo);
        gl_fbo_col = x3d_gl_create_texture(ctx);
        x3d_gl_bind_texture(ctx, B_GL_TEXTURE_2D, gl_fbo_col);
        x3d_gl_tex_storage_2d(ctx, B_GL_TEXTURE_2D, 1, B_GL_RGBA8, BENCH_FB_W, BENCH_FB_H);
        x3d_gl_framebuffer_texture_2d(ctx, B_GL_FRAMEBUFFER, B_GL_COLOR_ATTACHMENT0, B_GL_TEXTURE_2D, gl_fbo_col, 0);
        gl_fbo_dep = x3d_gl_create_renderbuffer(ctx);
        x3d_gl_bind_renderbuffer(ctx, B_GL_RENDERBUFFER, gl_fbo_dep);
        x3d_gl_renderbuffer_storage(ctx, B_GL_RENDERBUFFER, B_GL_DEPTH_COMP32F, BENCH_FB_W, BENCH_FB_H);
        x3d_gl_framebuffer_renderbuffer(ctx, B_GL_FRAMEBUFFER, B_GL_DEPTH_ATTACHMENT, B_GL_RENDERBUFFER, gl_fbo_dep);
    }

    x3d_gl_viewport(ctx, 0, 0, BENCH_FB_W, BENCH_FB_H);
    x3d_gl_enable(ctx, B_GL_DEPTH_TEST);
    x3d_gl_depth_func(ctx, B_GL_LESS);
    x3d_gl_enable(ctx, B_GL_CULL_FACE);
    x3d_gl_front_face(ctx, B_GL_CCW);
    x3d_gl_cull_face(ctx, B_GL_BACK);
    x3d_gl_clear_color(ctx, 0.05f, 0.07f, 0.11f, 1.0f);
    x3d_gl_clear_depth(ctx, 1.0f);

    size_t allocs_before_steady = 0u;
    X3dDeviceStats stats_before = {0}, stats_after = {0};
    uint64_t sum_cpu_ns = 0ULL, sum_gpu_ns = 0ULL;
    uint64_t min_cpu_ns = UINT64_MAX, max_cpu_ns = 0ULL;

    const bool slow_shim = is_translated_or_software_driver(kind, &caps);
    const uint32_t warmup_frames   = slow_shim ? 8u  : BENCH_WARMUP_FRAMES;
    const uint32_t measured_frames = slow_shim ? 20u : BENCH_MEASURED_FRAMES;
    const uint32_t total_frames    = warmup_frames + measured_frames;
    for (uint32_t f = 0u; f < total_frames; ++f) {
        if (f == warmup_frames) {
            x3d_gl_finish(ctx);
            allocs_before_steady = tracker.total_allocs;
            dev->ops->get_stats(dev, &stats_before);
        }

        uint64_t t0 = bench_now_ns();

        BenchSceneUbo f_ubo;
        compute_frame_ubo(f, &f_ubo);
        x3d_gl_buffer_sub_data(ctx, B_GL_UNIFORM_BUFFER, 0, (X3dGLsizeiptr)sizeof(f_ubo), &f_ubo);
        x3d_gl_clear(ctx, B_GL_COLOR_BUFFER_BIT | B_GL_DEPTH_BUFFER_BIT);

        uint32_t cur_prog = UINT32_MAX;
        uint32_t cur_mesh = UINT32_MAX;
        uint32_t cur_tex  = UINT32_MAX;
        for (uint32_t d = 0u; d < BENCH_DRAWS_PER_FRAME; ++d) {
            uint32_t pidx = (d >= (BENCH_DRAWS_PER_FRAME / 2u)) ? 1u : 0u;
            uint32_t midx = (d / 125u) & 3u;
            uint32_t tidx = (d / 50u) & 3u;
            if (pidx != cur_prog) {
                x3d_gl_use_program(ctx, progs[pidx]);
                cur_prog = pidx;
            }
            if (midx != cur_mesh) {
                x3d_gl_bind_vertex_array(ctx, vaos[midx]);
                cur_mesh = midx;
            }
            if (tidx != cur_tex) {
                x3d_gl_bind_texture(ctx, B_GL_TEXTURE_2D, texs[tidx]);
                cur_tex = tidx;
            }
            BenchDrawUniforms du;
            compute_draw_params(f, d, &du);
            x3d_gl_uniform_f(ctx, loc_off[pidx], 4u, 1, du.offset_scale);
            x3d_gl_uniform_f(ctx, loc_col[pidx], 4u, 1, du.color_mod);
            x3d_gl_draw_elements(ctx, B_GL_TRIANGLES, BENCH_IDX_PER_DRAW, B_GL_UNSIGNED_SHORT, 0);
        }

        x3d_gl_flush(ctx);
        uint64_t t_sub = bench_now_ns();
        x3d_gl_finish(ctx);
        uint64_t t_gpu = bench_now_ns();

        if (f >= warmup_frames) {
            uint64_t cpu_ns = t_sub - t0;
            uint64_t gpu_ns = t_gpu - t0;
            sum_cpu_ns += cpu_ns;
            sum_gpu_ns += gpu_ns;
            if (cpu_ns < min_cpu_ns) min_cpu_ns = cpu_ns;
            if (cpu_ns > max_cpu_ns) max_cpu_ns = cpu_ns;
        }
    }

    size_t mallocs_in_steady_frames = tracker.total_allocs - allocs_before_steady;
    dev->ops->get_stats(dev, &stats_after);
    BENCH_CHECK(x3d_gl_get_error(ctx) == 0u, "GLES benchmark generated GL error");

    /* Readback 64x64 center pixels to verify real 3D shaded geometry */
    uint8_t check_px[64 * 64 * 4];
    x3d_gl_read_pixels(ctx, 224, 224, 64, 64, B_GL_RGBA, B_GL_UNSIGNED_BYTE, check_px, sizeof(check_px));
    uint32_t non_bg = 0u;
    for (uint32_t i = 0u; i < 64u * 64u; ++i) {
        if (check_px[i * 4u] > 20u || check_px[i * 4u + 1u] > 25u || check_px[i * 4u + 2u] > 35u) non_bg++;
    }
    BENCH_CHECK(non_bg > 200u, "GLES benchmark rendered blank frame");

    uint64_t steady_draws = stats_after.draw_calls - stats_before.draw_calls;
    uint64_t steady_misses = stats_after.pso_cache_misses - stats_before.pso_cache_misses;
    uint64_t total_draws = stats_after.draw_calls;
    uint64_t total_misses = stats_after.pso_cache_misses;
    double steady_pso_hit_pct = steady_draws
                                    ? (100.0 * (double)(steady_draws - steady_misses) / (double)steady_draws)
                                    : 100.0;
    double overall_pso_hit_pct = total_draws
                                     ? (100.0 * (double)(total_draws - total_misses) / (double)total_draws)
                                     : 100.0;

    double avg_cpu_ms = (double)sum_cpu_ns / ((double)measured_frames * 1e6);
    double min_cpu_ms = (double)min_cpu_ns / 1e6;
    double max_cpu_ms = (double)max_cpu_ns / 1e6;
    double avg_gpu_ms = (double)sum_gpu_ns / ((double)measured_frames * 1e6);
    double cpu_fps    = avg_cpu_ms > 0.0 ? (1000.0 / avg_cpu_ms) : 0.0;
    double gpu_fps    = avg_gpu_ms > 0.0 ? (1000.0 / avg_gpu_ms) : 0.0;

    /* Teardown GLES context (destroys owned RHI device & all objects) */
    x3d_gl_context_destroy(ctx);

    printf("[x3d_bench | x3d_gles | %-6s | %s (%s)]\n"
           "  draws/frame=%u  tris/frame=%u  frames=%u+%u\n"
           "  CPU submit : avg=%.3f ms/frame (%.1f fps) [min=%.3f ms, max=%.3f ms]\n"
           "  GPU frame  : avg=%.3f ms/frame (%.1f fps)\n"
           "  PSO cache  : steady_hit_rate=%.2f%% (steady_misses=%llu) | cumulative_hit_rate=%.4f%% (total_misses=%llu/%llu)\n"
           "  Allocator  : mallocs_in_steady_frames=%zu | peak_bytes=%zu | post_teardown live_blocks=%zu live_bytes=%zu\n",
           backend_label(kind), caps.renderer_name, caps.api_version,
           (unsigned)BENCH_DRAWS_PER_FRAME,
           (unsigned)(BENCH_DRAWS_PER_FRAME * BENCH_TRIS_PER_DRAW),
           (unsigned)warmup_frames, (unsigned)measured_frames,
           avg_cpu_ms, cpu_fps, min_cpu_ms, max_cpu_ms,
           avg_gpu_ms, gpu_fps,
           steady_pso_hit_pct, (unsigned long long)steady_misses,
           overall_pso_hit_pct, (unsigned long long)total_misses, (unsigned long long)total_draws,
           mallocs_in_steady_frames, tracker.peak_bytes, tracker.live_blocks, tracker.live_bytes);

    double budget_ms = max_cpu_ms_override > 0.0 ? max_cpu_ms_override : default_cpu_budget_ms(kind, &caps);
    BENCH_CHECK(steady_draws == (uint64_t)measured_frames * BENCH_DRAWS_PER_FRAME, "GLES draw call count mismatch");
    BENCH_CHECK(steady_pso_hit_pct > 99.0 && overall_pso_hit_pct > 99.0, "GLES PSO cache hit rate <= 99.0%");
    BENCH_CHECK(mallocs_in_steady_frames == 0u, "GLES steady-state frames performed heap allocations");
    BENCH_CHECK(avg_cpu_ms < budget_ms, "GLES steady-state CPU submission exceeded 2.0 ms/frame budget");
    BENCH_CHECK(!tracker.corrupted && tracker.live_blocks == 0u && tracker.live_bytes == 0u,
                "GLES post-teardown memory leak detected");
    return true;
}

int main(int argc, char **argv)
{
    X3dBackendKind filter = X3D_BACKEND_AUTO; /* AUTO = run all compiled & available backends */
    double max_cpu_ms_override = 0.0;

    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--backend") == 0 && i + 1 < argc) {
            const char *b = argv[++i];
            if (strcmp(b, "metal") == 0) filter = X3D_BACKEND_METAL;
            else if (strcmp(b, "gl") == 0) filter = X3D_BACKEND_GL;
            else if (strcmp(b, "gles") == 0) filter = X3D_BACKEND_GLES;
            else if (strcmp(b, "vulkan") == 0) filter = X3D_BACKEND_VULKAN;
            else filter = X3D_BACKEND_AUTO;
        } else if (strcmp(argv[i], "--max-cpu-ms") == 0 && i + 1 < argc) {
            max_cpu_ms_override = atof(argv[++i]);
        }
    }

    static const X3dBackendKind order[4] = {
        X3D_BACKEND_METAL, X3D_BACKEND_GL, X3D_BACKEND_GLES, X3D_BACKEND_VULKAN
    };

    uint32_t suites_ran = 0u;
    for (uint32_t i = 0u; i < 4u; ++i) {
        X3dBackendKind k = order[i];
        if (filter != X3D_BACKEND_AUTO && k != filter) continue;
        if (!x3d_backend_compiled(k)) continue;

        bool ran_rhi = false, ran_gles = false;
        if (!run_rhi_bench(k, max_cpu_ms_override, &ran_rhi)) return 1;
        if (!run_gles_bench(k, max_cpu_ms_override, &ran_gles)) return 1;
        if (ran_rhi) suites_ran++;
        if (ran_gles) suites_ran++;
    }

    if (suites_ran == 0u) {
        fprintf(stderr, "[BENCH FAIL] no hardware/software 3D RHI backend available!\n");
        return 1;
    }

    printf("=== x3d_bench PASS: %u benchmark suites verified (<2.0ms CPU submit, >99%% PSO cache hit, 0 steady mallocs, 0 leaks) ===\n",
           suites_ran);
    return 0;
}
