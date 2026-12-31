/* xuper3d | Multi-Backend RHI Verification, Zero-Leak & Cross-API PSNR Parity Suite | 2026-12-31
 * Tests all compiled & available RHI backends (Metal, Desktop GL Core, EGL/GLES3, Vulkan)
 * under a strict leak-tracking X3dAllocator and verifies Metal vs GL pixel parity (PSNR >= 38 dB).
 * @link: https://shezw.com | @author: shezw | @email: hello@shezw.com */

#include "xuper3d/x3d_rhi.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* =========================================================================
 * Strict Leak-Tracking Custom Allocator (32B Header Guard)
 * ========================================================================= */

#define X3D_TEST_ALLOC_MAGIC 0x583344414C4C4F43ULL

typedef struct {
    uint64_t magic;
    size_t   size;
    uint64_t pad[2];
} TrackHdr;

typedef struct {
    size_t live_blocks;
    size_t live_bytes;
    size_t peak_bytes;
    size_t total_allocs;
    bool   corrupted;
} TrackStats;

static void *track_alloc_fn(void *ud, size_t bytes)
{
    TrackStats *st = (TrackStats *)ud;
    size_t req = bytes ? bytes : 1u;
    TrackHdr *h = (TrackHdr *)malloc(sizeof(TrackHdr) + req);
    if (!h) return NULL;
    h->magic = X3D_TEST_ALLOC_MAGIC;
    h->size = req;
    h->pad[0] = 0ULL;
    h->pad[1] = 0ULL;
    st->live_blocks++;
    st->live_bytes += req;
    st->total_allocs++;
    if (st->live_bytes > st->peak_bytes) st->peak_bytes = st->live_bytes;
    return (void *)(h + 1);
}

static void track_free_fn(void *ud, void *ptr, size_t bytes)
{
    if (!ptr) return;
    TrackStats *st = (TrackStats *)ud;
    TrackHdr *h = ((TrackHdr *)ptr) - 1;
    if (h->magic != X3D_TEST_ALLOC_MAGIC) {
        fprintf(stderr, "[ALLOC CORRUPTION] bad magic on free!\n");
        st->corrupted = true;
        return;
    }
    (void)bytes;
    h->magic = 0ULL;
    if (st->live_blocks > 0u) st->live_blocks--;
    if (st->live_bytes >= h->size) st->live_bytes -= h->size;
    else st->live_bytes = 0u;
    free(h);
}

static void *track_realloc_fn(void *ud, void *ptr, size_t old_bytes, size_t new_bytes)
{
    if (!ptr) return track_alloc_fn(ud, new_bytes);
    TrackStats *st = (TrackStats *)ud;
    TrackHdr *old_h = ((TrackHdr *)ptr) - 1;
    if (old_h->magic != X3D_TEST_ALLOC_MAGIC) {
        fprintf(stderr, "[ALLOC CORRUPTION] bad magic on realloc!\n");
        st->corrupted = true;
        return NULL;
    }
    size_t req = new_bytes ? new_bytes : 1u;
    void *np = track_alloc_fn(ud, req);
    if (!np) return NULL;
    size_t copy_n = old_h->size < req ? old_h->size : req;
    if (old_bytes > 0u && old_bytes < copy_n) copy_n = old_bytes;
    memcpy(np, ptr, copy_n);
    track_free_fn(ud, ptr, old_bytes);
    return np;
}

static X3dAllocator make_tracked_allocator(TrackStats *st)
{
    memset(st, 0, sizeof(*st));
    X3dAllocator a;
    a.user_data = st;
    a.alloc = track_alloc_fn;
    a.realloc_fn = track_realloc_fn;
    a.free_fn = track_free_fn;
    return a;
}

#define CHECK_TRUE(cond, msg) do { \
    if (!(cond)) { \
        fprintf(stderr, "[FAIL] %s:%d: %s\n", __FILE__, __LINE__, (msg)); \
        return false; \
    } \
} while (0)

#define CHECK_OK(st, msg) do { \
    X3dStatus _s = (st); \
    if (_s != X3D_OK) { \
        fprintf(stderr, "[FAIL] %s:%d: %s (status=%s/%d)\n", \
                __FILE__, __LINE__, (msg), x3d_status_str(_s), (int)_s); \
        return false; \
    } \
} while (0)

static const char *backend_name(X3dBackendKind k)
{
    switch (k) {
        case X3D_BACKEND_METAL:  return "METAL";
        case X3D_BACKEND_VULKAN: return "VULKAN";
        case X3D_BACKEND_GLES:   return "GLES";
        case X3D_BACKEND_GL:     return "GL";
        default:                 return "AUTO";
    }
}

/* =========================================================================
 * Canonical Offscreen 3D Scene Renderer (Shared for Single & Parity Tests)
 * ========================================================================= */

typedef struct {
    float pos[3];
    float uv[2];
    float col[4];
} SceneVert;

static const char *const k_scene_vs =
    "#version 300 es\n"
    "layout(location = 0) in vec3 a_pos;\n"
    "layout(location = 1) in vec2 a_uv;\n"
    "layout(location = 2) in vec4 a_col;\n"
    "uniform vec4 u_scale_bias;\n"
    "out vec2 v_uv;\n"
    "out vec4 v_col;\n"
    "void main() {\n"
    "    v_uv = a_uv;\n"
    "    v_col = a_col;\n"
    "    gl_Position = vec4(a_pos.xy * u_scale_bias.xy + u_scale_bias.zw, a_pos.z, 1.0);\n"
    "}\n";

static const char *const k_scene_fs =
    "#version 300 es\n"
    "precision highp float;\n"
    "in vec2 v_uv;\n"
    "in vec4 v_col;\n"
    "layout(std140) uniform TintBlock {\n"
    "    vec4 u_tint;\n"
    "};\n"
    "uniform sampler2D u_tex;\n"
    "out vec4 o_color;\n"
    "void main() {\n"
    "    vec4 t = texture(u_tex, v_uv);\n"
    "    o_color = vec4(v_col.rgb * mix(vec3(1.0), t.rgb, 0.35) * u_tint.rgb, 1.0);\n"
    "}\n";

static bool render_canonical_scene(X3dDevice *dev, uint32_t w, uint32_t h, uint32_t samples,
                                   uint8_t *out_rgba, float *out_center_depth)
{
    /* 1. Upload a 4x4 top-left Asymmetric RGBA8 pattern texture (red top-left, green top-right, blue bottom) */
    uint8_t pat[4 * 4 * 4];
    for (uint32_t y = 0u; y < 4u; ++y) {
        for (uint32_t x = 0u; x < 4u; ++x) {
            uint8_t *p = &pat[(y * 4u + x) * 4u];
            p[0] = (y < 2u && x < 2u) ? 255u : 80u;
            p[1] = (y < 2u && x >= 2u) ? 255u : 80u;
            p[2] = (y >= 2u) ? 255u : 80u;
            p[3] = 255u;
        }
    }

    X3dTextureDesc td = {
        .dim = X3D_TEX_DIM_RHI_2D, .format = X3D_FMT_RGBA8_UNORM,
        .width = 4u, .height = 4u, .depth_or_array_layers = 1u,
        .mip_level_count = 1u, .sample_count = 1u,
        .usage = X3D_TEX_SAMPLED | X3D_TEX_COPY_DST
    };
    X3dTexture *pat_tex = NULL;
    CHECK_OK(dev->ops->create_texture(dev, &td, &pat_tex), "create pattern tex");
    CHECK_OK(dev->ops->write_texture(dev, pat_tex, 0u, 0u, 0u, 0u, 4u, 4u, 1u, pat, 16u, 4u), "write pattern tex");

    X3dSamplerDesc sd;
    memset(&sd, 0, sizeof(sd));
    sd.address_u = X3D_ADDRESS_CLAMP_TO_EDGE;
    sd.address_v = X3D_ADDRESS_CLAMP_TO_EDGE;
    sd.address_w = X3D_ADDRESS_CLAMP_TO_EDGE;
    sd.mag_filter = X3D_FILTER_NEAREST;
    sd.min_filter = X3D_FILTER_NEAREST;
    X3dSampler *smp = NULL;
    CHECK_OK(dev->ops->create_sampler(dev, &sd, &smp), "create nearest sampler");

    /* 2. Color + Depth32F render targets (1x or 4x MSAA + optional 1x resolve target) */
    uint32_t sc = (samples == 4u) ? 4u : 1u;
    X3dTextureDesc cdesc = {
        .dim = X3D_TEX_DIM_RHI_2D, .format = X3D_FMT_RGBA8_UNORM,
        .width = w, .height = h, .depth_or_array_layers = 1u,
        .mip_level_count = 1u, .sample_count = sc,
        .usage = X3D_TEX_RENDER_ATTACHMENT | (sc == 1u ? (X3D_TEX_COPY_SRC | X3D_TEX_SAMPLED) : 0u)
    };
    X3dTextureDesc ddesc = {
        .dim = X3D_TEX_DIM_RHI_2D, .format = X3D_FMT_DEPTH32_FLOAT,
        .width = w, .height = h, .depth_or_array_layers = 1u,
        .mip_level_count = 1u, .sample_count = sc,
        .usage = X3D_TEX_RENDER_ATTACHMENT | (sc == 1u ? X3D_TEX_COPY_SRC : 0u)
    };
    X3dTexture *color_rt = NULL, *resolve_rt = NULL, *depth_rt = NULL;
    CHECK_OK(dev->ops->create_texture(dev, &cdesc, &color_rt), "create color rt");
    CHECK_OK(dev->ops->create_texture(dev, &ddesc, &depth_rt), "create depth rt");
    if (sc > 1u) {
        X3dTextureDesc rdesc = cdesc;
        rdesc.sample_count = 1u;
        rdesc.usage = X3D_TEX_RENDER_ATTACHMENT | X3D_TEX_COPY_SRC;
        CHECK_OK(dev->ops->create_texture(dev, &rdesc, &resolve_rt), "create resolve rt");
    }

    /* 3. Shaders & Pipeline (CCW front-face + back-face culling + LESS depth test) */
    X3dCompileOptions vs_opts, fs_opts;
    x3d_compile_options_init(&vs_opts, X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_VERTEX, X3D_TARGET_MSL);
    x3d_compile_options_init(&fs_opts, X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT, X3D_TARGET_MSL);
    X3dShader *vs = NULL, *fs = NULL;
    CHECK_OK(dev->ops->create_shader_from_source(dev, k_scene_vs, 0u, &vs_opts, NULL, &vs), "compile scene vs");
    CHECK_OK(dev->ops->create_shader_from_source(dev, k_scene_fs, 0u, &fs_opts, NULL, &fs), "compile scene fs");

    X3dVertexBufferLayout vbl = { .array_stride = sizeof(SceneVert), .step_per_instance = false, .instance_step_rate = 1u };
    X3dVertexAttr attrs[3] = {
        { .shader_location = 0u, .buffer_slot = 0u, .offset = (uint32_t)offsetof(SceneVert, pos), .format = X3D_VERT_FMT_FLOAT32X3 },
        { .shader_location = 1u, .buffer_slot = 0u, .offset = (uint32_t)offsetof(SceneVert, uv),  .format = X3D_VERT_FMT_FLOAT32X2 },
        { .shader_location = 2u, .buffer_slot = 0u, .offset = (uint32_t)offsetof(SceneVert, col), .format = X3D_VERT_FMT_FLOAT32X4 }
    };
    X3dColorTargetState cts = { .format = X3D_FMT_RGBA8_UNORM, .blend_enable = false, .write_mask = 0xFu };
    X3dRenderPipelineDesc rpd;
    memset(&rpd, 0, sizeof(rpd));
    rpd.vertex_shader = vs;
    rpd.fragment_shader = fs;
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
    rpd.sample_count = sc;
    rpd.color_target_count = 1u;
    rpd.color_targets = &cts;

    X3dRenderPipeline *pipe = NULL;
    CHECK_OK(dev->ops->create_render_pipeline(dev, &rpd, &pipe), "create scene pipeline");

    /* 4. Geometry:
     *    - Tri 0 (CCW, z = -0.3 near): large red/green/blue triangle pointing UP (+Y -> top row!)
     *    - Tri 1 (CCW, z = +0.4 far): overlapping yellow triangle behind Tri 0 (depth-occluded in overlap!)
     *    - Tri 2 (CW,  z = -0.8 nearest): back-facing magenta triangle (MUST be culled by X3D_CULL_BACK!) */
    static const SceneVert verts[9] = {
        /* Tri 0: CCW front-facing near */
        { {-0.75f, -0.70f, -0.3f}, {0.0f, 1.0f}, {1.0f, 0.2f, 0.2f, 1.0f} },
        { { 0.75f, -0.70f, -0.3f}, {1.0f, 1.0f}, {0.2f, 1.0f, 0.2f, 1.0f} },
        { { 0.00f,  0.80f, -0.3f}, {0.5f, 0.0f}, {0.2f, 0.4f, 1.0f, 1.0f} },
        /* Tri 1: CCW front-facing far */
        { {-0.80f,  0.65f,  0.4f}, {0.0f, 0.0f}, {1.0f, 0.9f, 0.1f, 1.0f} },
        { {-0.10f, -0.50f,  0.4f}, {0.5f, 1.0f}, {0.9f, 0.6f, 0.1f, 1.0f} },
        { { 0.80f,  0.65f,  0.4f}, {1.0f, 0.0f}, {0.1f, 0.9f, 0.9f, 1.0f} },
        /* Tri 2: CW back-facing (must be culled!) */
        { {-0.40f, -0.40f, -0.8f}, {0.0f, 0.0f}, {1.0f, 0.0f, 1.0f, 1.0f} },
        { { 0.00f,  0.50f, -0.8f}, {0.5f, 0.5f}, {1.0f, 0.0f, 1.0f, 1.0f} },
        { { 0.40f, -0.40f, -0.8f}, {1.0f, 1.0f}, {1.0f, 0.0f, 1.0f, 1.0f} }
    };
    static const uint16_t indices[9] = { 0, 1, 2, 3, 4, 5, 6, 7, 8 };

    X3dBuffer *vbo = NULL, *ibo = NULL, *ubo = NULL;
    float tint[4] = { 1.0f, 0.95f, 0.90f, 1.0f };
    CHECK_OK(dev->ops->create_buffer(dev, sizeof(verts), X3D_BUF_VERTEX, verts, &vbo), "create vbo");
    CHECK_OK(dev->ops->create_buffer(dev, sizeof(indices), X3D_BUF_INDEX, indices, &ibo), "create ibo");
    CHECK_OK(dev->ops->create_buffer(dev, sizeof(tint), X3D_BUF_UNIFORM, tint, &ubo), "create ubo");

    float inline_u[4] = { 1.0f, 1.0f, 0.0f, 0.0f };
    X3dBufferBinding bb = { .group = 0u, .binding = 0u, .buffer = ubo, .offset = 0u, .size = sizeof(tint) };
    X3dTextureBinding tb = { .texture_slot = 0u, .sampler_slot = 0u, .texture = pat_tex, .sampler = smp };
    X3dResourceBindings rb;
    memset(&rb, 0, sizeof(rb));
    rb.inline_uniform_data = inline_u;
    rb.inline_uniform_bytes = sizeof(inline_u);
    rb.buffer_count = 1u;
    rb.buffers = &bb;
    rb.texture_count = 1u;
    rb.textures = &tb;

    X3dColorAttachment ca;
    memset(&ca, 0, sizeof(ca));
    ca.texture = color_rt;
    ca.resolve_target = resolve_rt;
    ca.load_op = X3D_LOAD_CLEAR;
    ca.store_op = (sc > 1u) ? X3D_STORE_DISCARD : X3D_STORE_STORE;
    ca.clear_color[0] = 0.08f;
    ca.clear_color[1] = 0.10f;
    ca.clear_color[2] = 0.14f;
    ca.clear_color[3] = 1.0f;

    X3dDepthStencilAttachment dsa;
    memset(&dsa, 0, sizeof(dsa));
    dsa.texture = depth_rt;
    dsa.depth_load_op = X3D_LOAD_CLEAR;
    dsa.depth_store_op = X3D_STORE_STORE;
    dsa.clear_depth = 1.0f;

    X3dRenderPassDesc pass = {
        .color_attachment_count = 1u, .color_attachments = &ca,
        .depth_stencil_attachment = &dsa, .occlusion_query_set = NULL
    };

    CHECK_OK(dev->ops->begin_commands(dev), "begin_commands");
    CHECK_OK(dev->ops->begin_render_pass(dev, &pass), "begin_render_pass");
    CHECK_OK(dev->ops->set_render_pipeline(dev, pipe), "set_render_pipeline");
    CHECK_OK(dev->ops->set_viewport(dev, 0.0f, 0.0f, (float)w, (float)h, 0.0f, 1.0f), "set_viewport");
    CHECK_OK(dev->ops->set_scissor(dev, 0, 0, w, h), "set_scissor");
    CHECK_OK(dev->ops->set_vertex_buffer(dev, 0u, vbo, 0u), "set_vertex_buffer");
    CHECK_OK(dev->ops->set_index_buffer(dev, ibo, 0u, X3D_INDEX_UINT16), "set_index_buffer");
    CHECK_OK(dev->ops->set_render_resources(dev, &rb), "set_render_resources");
    CHECK_OK(dev->ops->draw_indexed(dev, 9u, 1u, 0u, 0, 0u), "draw_indexed");
    CHECK_OK(dev->ops->end_render_pass(dev), "end_render_pass");
    CHECK_OK(dev->ops->submit_commands(dev, true), "submit_commands");

    CHECK_OK(dev->ops->read_texture(dev, resolve_rt ? resolve_rt : color_rt,
                                    0u, 0u, 0u, 0u, w, h, out_rgba, w * 4u), "read_texture");
    if (out_center_depth && sc == 1u) {
        float dval = -1.0f;
        if (dev->ops->read_texture(dev, depth_rt, 0u, w / 2u, h / 2u, 0u, 1u, 1u, &dval, 4u) == X3D_OK) {
            *out_center_depth = dval;
        }
    }

    dev->ops->destroy_buffer(dev, ubo);
    dev->ops->destroy_buffer(dev, ibo);
    dev->ops->destroy_buffer(dev, vbo);
    dev->ops->destroy_render_pipeline(dev, pipe);
    dev->ops->destroy_shader(dev, fs);
    dev->ops->destroy_shader(dev, vs);
    if (resolve_rt) dev->ops->destroy_texture(dev, resolve_rt);
    dev->ops->destroy_texture(dev, depth_rt);
    dev->ops->destroy_texture(dev, color_rt);
    dev->ops->destroy_sampler(dev, smp);
    dev->ops->destroy_texture(dev, pat_tex);
    return true;
}

/* =========================================================================
 * Per-Backend Full Feature Verification Suite
 * ========================================================================= */

static bool run_single_backend_suite(X3dBackendKind kind)
{
    TrackStats ts;
    X3dDeviceConfig cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.preferred_backend = kind;
    cfg.allocator = make_tracked_allocator(&ts);
    cfg.enable_validation = true;

    X3dDevice *dev = NULL;
    X3dStatus cst = x3d_device_create(&cfg, &dev);
    if (cst == X3D_ERR_UNSUPPORTED || !dev) {
        printf("[SKIP] Backend %s unavailable on this host (%s), live_bytes=%zu\n",
               backend_name(kind), x3d_status_str(cst), ts.live_bytes);
        CHECK_TRUE(!ts.corrupted && ts.live_blocks == 0u && ts.live_bytes == 0u,
                   "skipped backend leaked host memory");
        return true;
    }

    X3dDeviceCaps caps;
    CHECK_OK(dev->ops->get_caps(dev, &caps), "get_caps");
    printf("[INFO] Testing %s: %s | %s | %s (compute=%d msaa4x=%d iosurface=%d dmabuf=%d)\n",
           backend_name(kind), caps.vendor_name, caps.renderer_name, caps.api_version,
           (int)caps.supports_compute, (int)caps.supports_msaa_4x,
           (int)caps.supports_iosurface, (int)caps.supports_dmabuf);

    CHECK_TRUE(caps.backend == kind, "caps.backend mismatch");
    CHECK_TRUE(caps.max_texture_2d >= 2048u, "max_texture_2d < 2048");
    CHECK_TRUE(caps.max_color_attachments >= 4u, "max_color_attachments < 4");
    CHECK_TRUE(caps.max_vertex_attribs >= 16u, "max_vertex_attribs < 16");

    /* 1. Buffer create / write / copy / read */
    uint32_t init_words[8] = { 10, 20, 30, 40, 50, 60, 70, 80 };
    uint32_t patch_words[2] = { 99, 101 };
    uint32_t read_words[8] = { 0 };
    X3dBuffer *b_src = NULL, *b_dst = NULL;
    CHECK_OK(dev->ops->create_buffer(dev, sizeof(init_words), X3D_BUF_COPY_SRC | X3D_BUF_MAP_WRITE, init_words, &b_src), "create b_src");
    CHECK_OK(dev->ops->create_buffer(dev, sizeof(init_words), X3D_BUF_COPY_DST | X3D_BUF_MAP_READ, NULL, &b_dst), "create b_dst");
    CHECK_OK(dev->ops->write_buffer(dev, b_src, 2u * sizeof(uint32_t), patch_words, sizeof(patch_words)), "write_buffer");
    CHECK_OK(dev->ops->begin_commands(dev), "begin_commands copy");
    CHECK_OK(dev->ops->copy_buffer_to_buffer(dev, b_src, 0u, b_dst, 0u, sizeof(init_words)), "copy_buffer_to_buffer");
    CHECK_OK(dev->ops->submit_commands(dev, true), "submit_commands copy");
    CHECK_OK(dev->ops->read_buffer(dev, b_dst, 0u, read_words, sizeof(read_words)), "read_buffer");
    CHECK_TRUE(read_words[0] == 10u && read_words[2] == 99u && read_words[3] == 101u && read_words[7] == 80u,
               "buffer copy/readback mismatch");
    dev->ops->destroy_buffer(dev, b_dst);
    dev->ops->destroy_buffer(dev, b_src);

    /* 2. 2D mipmaps, BGRA8, 2DArray, Cube, copy_texture_to_texture & scaled/flipped blit_texture */
    uint32_t bgra_px[16];
    for (int i = 0; i < 16; ++i) bgra_px[i] = 0xFF2060E0u; /* B=0xE0, G=0x60, R=0x20, A=0xFF */
    X3dTextureDesc t2d = {
        .dim = X3D_TEX_DIM_RHI_2D, .format = X3D_FMT_BGRA8_UNORM,
        .width = 4u, .height = 4u, .depth_or_array_layers = 1u,
        .mip_level_count = 3u, .sample_count = 1u,
        .usage = X3D_TEX_SAMPLED | X3D_TEX_RENDER_ATTACHMENT | X3D_TEX_COPY_SRC | X3D_TEX_COPY_DST
    };
    X3dTexture *tex_mip = NULL;
    CHECK_OK(dev->ops->create_texture(dev, &t2d, &tex_mip), "create mip tex");
    CHECK_OK(dev->ops->write_texture(dev, tex_mip, 0u, 0u, 0u, 0u, 4u, 4u, 1u, bgra_px, 16u, 4u), "write mip0");
    CHECK_OK(dev->ops->generate_mipmaps(dev, tex_mip), "generate_mipmaps");
    uint32_t mip1_px[4] = { 0 };
    CHECK_OK(dev->ops->read_texture(dev, tex_mip, 1u, 0u, 0u, 0u, 2u, 2u, mip1_px, 8u), "read mip1");
    CHECK_TRUE((mip1_px[0] & 0xFFu) >= 0xDCu && ((mip1_px[0] >> 16) & 0xFFu) <= 0x24u, "BGRA mip1 mismatch");

    /* Scaled & Y-flipped blit_texture test */
    X3dTextureDesc tblit_d = {
        .dim = X3D_TEX_DIM_RHI_2D, .format = X3D_FMT_BGRA8_UNORM,
        .width = 8u, .height = 8u, .depth_or_array_layers = 1u,
        .mip_level_count = 1u, .sample_count = 1u,
        .usage = X3D_TEX_RENDER_ATTACHMENT | X3D_TEX_COPY_SRC | X3D_TEX_COPY_DST
    };
    X3dTexture *tex_blit = NULL;
    CHECK_OK(dev->ops->create_texture(dev, &tblit_d, &tex_blit), "create blit dst");
    uint32_t top_bot[16];
    for (int i = 0; i < 8; ++i) top_bot[i] = 0xFFFF0000u;      /* top rows: R=0xFF in BGRA */
    for (int i = 8; i < 16; ++i) top_bot[i] = 0xFF0000FFu;     /* bottom rows: B=0xFF in BGRA */
    CHECK_OK(dev->ops->write_texture(dev, tex_mip, 0u, 0u, 0u, 0u, 4u, 4u, 1u, top_bot, 16u, 4u), "write top_bot");
    CHECK_OK(dev->ops->begin_commands(dev), "begin blit cmds");
    CHECK_OK(dev->ops->blit_texture(dev, tex_mip, 0u, 0u, 0, 4, 4, 0,
                                    tex_blit, 0u, 0u, 0, 0, 8, 8, X3D_FILTER_NEAREST), "flipped scaled blit");
    CHECK_OK(dev->ops->submit_commands(dev, true), "submit blit cmds");
    uint32_t blit_out[64] = { 0 };
    CHECK_OK(dev->ops->read_texture(dev, tex_blit, 0u, 0u, 0u, 0u, 8u, 8u, blit_out, 32u), "read flipped blit");
    CHECK_TRUE(blit_out[0] == 0xFF0000FFu && blit_out[63] == 0xFFFF0000u, "Y-flipped scaled blit pixel mismatch");
    dev->ops->destroy_texture(dev, tex_blit);
    dev->ops->destroy_texture(dev, tex_mip);

    /* 2DArray & Cube slice write/read */
    X3dTextureDesc tarr_d = {
        .dim = X3D_TEX_DIM_RHI_2D_ARRAY, .format = X3D_FMT_RGBA8_UNORM,
        .width = 2u, .height = 2u, .depth_or_array_layers = 3u,
        .mip_level_count = 1u, .sample_count = 1u,
        .usage = X3D_TEX_SAMPLED | X3D_TEX_COPY_SRC | X3D_TEX_COPY_DST | X3D_TEX_RENDER_ATTACHMENT
    };
    X3dTexture *tarr = NULL;
    uint32_t l2_px[4] = { 0xFF112233u, 0xFF112233u, 0xFF112233u, 0xFF112233u };
    uint32_t l2_rd[4] = { 0 };
    CHECK_OK(dev->ops->create_texture(dev, &tarr_d, &tarr), "create 2d array");
    CHECK_OK(dev->ops->write_texture(dev, tarr, 0u, 0u, 0u, 2u, 2u, 2u, 1u, l2_px, 8u, 2u), "write array layer 2");
    CHECK_OK(dev->ops->read_texture(dev, tarr, 0u, 0u, 0u, 2u, 2u, 2u, l2_rd, 8u), "read array layer 2");
    CHECK_TRUE(l2_rd[0] == 0xFF112233u, "2DArray slice readback mismatch");
    dev->ops->destroy_texture(dev, tarr);

    /* 3. Canonical 3D scene render + PSO cache hit check + top-left orientation check */
    enum { W = 64, H = 64 };
    uint8_t img[W * H * 4];
    memset(img, 0, sizeof(img));
    dev->ops->reset_stats(dev);
    float cdepth = -1.0f;
    CHECK_TRUE(render_canonical_scene(dev, W, H, 1u, img, &cdepth), "render_canonical_scene #1");
    CHECK_TRUE(render_canonical_scene(dev, W, H, 1u, img, &cdepth), "render_canonical_scene #2");
    if (cdepth >= 0.0f) {
        /* Tri 0 has z_ndc = -0.3 -> depth in [0,1] = (-0.3 + 1.0) * 0.5 = 0.35 */
        CHECK_TRUE(fabsf(cdepth - 0.35f) < 0.01f, "DEPTH32_FLOAT center readback mismatch (expected ~0.35)");
    }

    X3dDeviceStats stats;
    dev->ops->get_stats(dev, &stats);
    CHECK_TRUE(stats.draw_calls == 2u, "draw_calls stat mismatch");
    CHECK_TRUE(stats.pso_cache_misses >= 1u && stats.pso_cache_hits >= 1u, "PSO cache did not hit on 2nd run");

    /* Verify top apex of Tri 0 (x=32, y=10 near top!) is bluish and Tri 2 magenta was culled at center (32, 32) */
    const uint8_t *apex_px = &img[(10 * W + 32) * 4];
    const uint8_t *center_px = &img[(32 * W + 32) * 4];
    const uint8_t *corner_px = &img[(2 * W + 2) * 4];
    CHECK_TRUE(apex_px[2] > apex_px[0] && apex_px[2] > 120u, "top-left Y orientation wrong at triangle apex");
    CHECK_TRUE(!(center_px[0] > 200u && center_px[1] < 30u && center_px[2] > 200u), "CW back-face was not culled");
    CHECK_TRUE(corner_px[0] < 35u && corner_px[1] < 40u, "clear color mismatch at top-left corner");

    /* 4. 4x MSAA render pass + hardware resolve + Occlusion query */
    if (caps.supports_msaa_4x) {
        X3dTextureDesc ms_c = {
            .dim = X3D_TEX_DIM_RHI_2D, .format = X3D_FMT_RGBA8_UNORM,
            .width = 32u, .height = 32u, .depth_or_array_layers = 1u,
            .mip_level_count = 1u, .sample_count = 4u, .usage = X3D_TEX_RENDER_ATTACHMENT
        };
        X3dTextureDesc rs_c = ms_c;
        rs_c.sample_count = 1u;
        rs_c.usage = X3D_TEX_RENDER_ATTACHMENT | X3D_TEX_COPY_SRC;

        X3dTexture *ms_tex = NULL, *rs_tex = NULL;
        CHECK_OK(dev->ops->create_texture(dev, &ms_c, &ms_tex), "create 4x msaa tex");
        CHECK_OK(dev->ops->create_texture(dev, &rs_c, &rs_tex), "create 1x resolve tex");

        X3dQuerySet *oqs = NULL;
        CHECK_OK(dev->ops->create_query_set(dev, X3D_QUERY_OCCLUSION, 2u, &oqs), "create occlusion query");

        X3dCompileOptions vo, fo;
        x3d_compile_options_init(&vo, X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_VERTEX, X3D_TARGET_MSL);
        x3d_compile_options_init(&fo, X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT, X3D_TARGET_MSL);
        static const char *const k_ms_vs =
            "#version 300 es\n"
            "layout(location = 0) in vec2 a_p;\n"
            "void main() { gl_Position = vec4(a_p, 0.0, 1.0); }\n";
        static const char *const k_ms_fs =
            "#version 300 es\nprecision mediump float;\n"
            "out vec4 o_c;\nvoid main() { o_c = vec4(0.1, 0.85, 0.3, 1.0); }\n";
        X3dShader *mvs = NULL, *mfs = NULL;
        CHECK_OK(dev->ops->create_shader_from_source(dev, k_ms_vs, 0u, &vo, NULL, &mvs), "msaa vs");
        CHECK_OK(dev->ops->create_shader_from_source(dev, k_ms_fs, 0u, &fo, NULL, &mfs), "msaa fs");

        X3dVertexBufferLayout mvbl = { .array_stride = 8u };
        X3dVertexAttr mva = { .shader_location = 0u, .buffer_slot = 0u, .offset = 0u, .format = X3D_VERT_FMT_FLOAT32X2 };
        X3dColorTargetState mct = { .format = X3D_FMT_RGBA8_UNORM, .write_mask = 0xFu };
        X3dRenderPipelineDesc mrpd;
        memset(&mrpd, 0, sizeof(mrpd));
        mrpd.vertex_shader = mvs; mrpd.fragment_shader = mfs;
        mrpd.vertex_buffer_count = 1u; mrpd.vertex_buffers = &mvbl;
        mrpd.vertex_attr_count = 1u; mrpd.vertex_attrs = &mva;
        mrpd.topology = X3D_TOPO_TRIANGLE_LIST;
        mrpd.sample_count = 4u;
        mrpd.color_target_count = 1u; mrpd.color_targets = &mct;
        X3dRenderPipeline *mpipe = NULL;
        CHECK_OK(dev->ops->create_render_pipeline(dev, &mrpd, &mpipe), "create msaa pipe");

        const float tri2d[6] = { -0.8f, -0.8f, 0.8f, -0.8f, 0.0f, 0.8f };
        X3dBuffer *mvbo = NULL;
        CHECK_OK(dev->ops->create_buffer(dev, sizeof(tri2d), X3D_BUF_VERTEX, tri2d, &mvbo), "msaa vbo");

        X3dColorAttachment mca;
        memset(&mca, 0, sizeof(mca));
        mca.texture = ms_tex;
        mca.resolve_target = rs_tex;
        mca.load_op = X3D_LOAD_CLEAR;
        mca.store_op = X3D_STORE_DISCARD;
        mca.clear_color[3] = 1.0f;
        X3dRenderPassDesc mpass = { .color_attachment_count = 1u, .color_attachments = &mca, .occlusion_query_set = oqs };

        CHECK_OK(dev->ops->begin_commands(dev), "begin msaa cmds");
        CHECK_OK(dev->ops->begin_render_pass(dev, &mpass), "begin msaa pass");
        CHECK_OK(dev->ops->set_render_pipeline(dev, mpipe), "set msaa pipe");
        CHECK_OK(dev->ops->set_vertex_buffer(dev, 0u, mvbo, 0u), "set msaa vbo");
        CHECK_OK(dev->ops->begin_query(dev, oqs, 0u), "begin query 0");
        CHECK_OK(dev->ops->draw(dev, 3u, 1u, 0u, 0u), "draw msaa tri");
        CHECK_OK(dev->ops->end_query(dev, oqs, 0u), "end query 0");
        /* Empty scissor draw for query 1 -> 0 samples passed */
        CHECK_OK(dev->ops->set_scissor(dev, 0, 0, 0u, 0u), "empty scissor");
        CHECK_OK(dev->ops->begin_query(dev, oqs, 1u), "begin query 1");
        CHECK_OK(dev->ops->draw(dev, 3u, 1u, 0u, 0u), "draw culled by scissor");
        CHECK_OK(dev->ops->end_query(dev, oqs, 1u), "end query 1");
        CHECK_OK(dev->ops->end_render_pass(dev), "end msaa pass");
        CHECK_OK(dev->ops->submit_commands(dev, true), "submit msaa cmds");

        uint8_t rs_px[32 * 32 * 4];
        CHECK_OK(dev->ops->read_texture(dev, rs_tex, 0u, 0u, 0u, 0u, 32u, 32u, rs_px, 128u), "read resolved msaa");
        CHECK_TRUE(rs_px[(16 * 32 + 16) * 4 + 1] > 180u, "MSAA resolved center pixel not green");

        uint64_t qvals[2] = { 0ULL, 99ULL };
        CHECK_OK(dev->ops->read_query_results(dev, oqs, 0u, 2u, qvals), "read occlusion queries");
        CHECK_TRUE(qvals[0] > 0ULL && qvals[1] == 0ULL, "occlusion query results unexpected");

        dev->ops->destroy_buffer(dev, mvbo);
        dev->ops->destroy_render_pipeline(dev, mpipe);
        dev->ops->destroy_shader(dev, mfs);
        dev->ops->destroy_shader(dev, mvs);
        dev->ops->destroy_query_set(dev, oqs);
        dev->ops->destroy_texture(dev, rs_tex);
        dev->ops->destroy_texture(dev, ms_tex);
    }

    /* 5. Compute shader dispatch (when supported, e.g. Metal / Vulkan / GL 4.3+ / GLES 3.1+) */
    if (caps.supports_compute) {
        static const char *const k_wgsl_cs =
            "struct Buf { data: array<u32, 16> };\n"
            "@group(0) @binding(0) var<storage, read_write> buf: Buf;\n"
            "@compute @workgroup_size(16, 1, 1)\n"
            "fn main(@builtin(global_invocation_id) gid: vec3<u32>) {\n"
            "    buf.data[gid.x] = buf.data[gid.x] * 3u + 1u;\n"
            "}\n";
        X3dCompileOptions copts;
        x3d_compile_options_init(&copts, X3D_SHADER_LANG_WGSL, X3D_STAGE_COMPUTE, X3D_TARGET_MSL);
        X3dShader *csh = NULL;
        CHECK_OK(dev->ops->create_shader_from_source(dev, k_wgsl_cs, 0u, &copts, NULL, &csh), "compile wgsl compute");
        X3dComputePipelineDesc cpd = { .compute_shader = csh };
        X3dComputePipeline *cpipe = NULL;
        CHECK_OK(dev->ops->create_compute_pipeline(dev, &cpd, &cpipe), "create compute pipeline");

        uint32_t cdata[16];
        for (uint32_t i = 0u; i < 16u; ++i) cdata[i] = i + 1u;
        X3dBuffer *ssbo = NULL;
        CHECK_OK(dev->ops->create_buffer(dev, sizeof(cdata), X3D_BUF_STORAGE | X3D_BUF_MAP_READ, cdata, &ssbo), "create ssbo");
        X3dBufferBinding sbb = { .group = 0u, .binding = 0u, .buffer = ssbo, .size = sizeof(cdata), .is_storage = true };
        X3dResourceBindings crb;
        memset(&crb, 0, sizeof(crb));
        crb.buffer_count = 1u;
        crb.buffers = &sbb;

        CHECK_OK(dev->ops->begin_commands(dev), "begin compute cmds");
        CHECK_OK(dev->ops->begin_compute_pass(dev), "begin compute pass");
        CHECK_OK(dev->ops->set_compute_pipeline(dev, cpipe), "set compute pipe");
        CHECK_OK(dev->ops->set_compute_resources(dev, &crb), "set compute res");
        CHECK_OK(dev->ops->dispatch_workgroups(dev, 1u, 1u, 1u), "dispatch compute");
        CHECK_OK(dev->ops->end_compute_pass(dev), "end compute pass");
        CHECK_OK(dev->ops->submit_commands(dev, true), "submit compute");

        uint32_t cout[16] = { 0 };
        CHECK_OK(dev->ops->read_buffer(dev, ssbo, 0u, cout, sizeof(cout)), "read ssbo");
        for (uint32_t i = 0u; i < 16u; ++i) {
            CHECK_TRUE(cout[i] == (i + 1u) * 3u + 1u, "compute SSBO output mismatch");
        }
        dev->ops->destroy_buffer(dev, ssbo);
        dev->ops->destroy_compute_pipeline(dev, cpipe);
        dev->ops->destroy_shader(dev, csh);
    }

    x3d_device_destroy(dev);
    printf("[PASS] Backend %s complete (allocs=%zu, peak=%zu B, live_blocks=%zu, live_bytes=%zu)\n",
           backend_name(kind), ts.total_allocs, ts.peak_bytes, ts.live_blocks, ts.live_bytes);
    CHECK_TRUE(!ts.corrupted && ts.live_blocks == 0u && ts.live_bytes == 0u,
               "backend leaked X3dAllocator memory");
    return true;
}

/* =========================================================================
 * Cross-Backend Pixel Parity (PSNR >= 38 dB) & IOSurface Interop
 * ========================================================================= */

static double compute_psnr(const uint8_t *a, const uint8_t *b, size_t byte_count)
{
    double sum_sq = 0.0;
    for (size_t i = 0u; i < byte_count; ++i) {
        double d = (double)a[i] - (double)b[i];
        sum_sq += d * d;
    }
    double mse = sum_sq / (double)byte_count;
    if (mse <= 1e-9) return 99.99;
    return 10.0 * log10((255.0 * 255.0) / mse);
}

static bool run_cross_backend_parity(void)
{
    static const X3dBackendKind kinds[4] = {
        X3D_BACKEND_METAL, X3D_BACKEND_GL, X3D_BACKEND_GLES, X3D_BACKEND_VULKAN
    };
    enum { PW = 128, PH = 128, PBYTES = PW * PH * 4 };
    uint8_t *imgs[4] = { NULL, NULL, NULL, NULL };
    uint8_t *msaa_imgs[4] = { NULL, NULL, NULL, NULL };
    float depths[4] = { -1.0f, -1.0f, -1.0f, -1.0f };
    X3dBackendKind avail[4];
    uint32_t avail_n = 0u;

    for (uint32_t i = 0u; i < 4u; ++i) {
        if (!x3d_backend_compiled(kinds[i])) continue;
        TrackStats ts;
        X3dDeviceConfig cfg;
        memset(&cfg, 0, sizeof(cfg));
        cfg.preferred_backend = kinds[i];
        cfg.allocator = make_tracked_allocator(&ts);
        X3dDevice *dev = NULL;
        if (x3d_device_create(&cfg, &dev) != X3D_OK || !dev) continue;

        X3dDeviceCaps dc;
        dev->ops->get_caps(dev, &dc);

        uint8_t *buf = (uint8_t *)malloc(PBYTES);
        uint8_t *mbuf = dc.supports_msaa_4x ? (uint8_t *)malloc(PBYTES) : NULL;
        CHECK_TRUE(buf != NULL, "malloc parity image");
        bool ok = render_canonical_scene(dev, PW, PH, 1u, buf, &depths[avail_n]);
        if (ok && mbuf) {
            ok = render_canonical_scene(dev, PW, PH, 4u, mbuf, NULL);
        }
        x3d_device_destroy(dev);
        CHECK_TRUE(ok, "render_canonical_scene for parity");
        CHECK_TRUE(!ts.corrupted && ts.live_blocks == 0u && ts.live_bytes == 0u,
                   "parity render leaked memory");
        imgs[avail_n] = buf;
        msaa_imgs[avail_n] = mbuf;
        avail[avail_n] = kinds[i];
        avail_n++;
    }

    CHECK_TRUE(avail_n >= 1u, "at least one hardware RHI backend must be available");
    for (uint32_t i = 1u; i < avail_n; ++i) {
        double psnr = compute_psnr(imgs[0], imgs[i], PBYTES);
        printf("[PARITY 1x]   %s vs %s (%dx%d RGBA8): PSNR = %.2f dB (depth %.4f vs %.4f)\n",
               backend_name(avail[0]), backend_name(avail[i]), PW, PH, psnr, depths[0], depths[i]);
        double msaa_psnr = 99.99;
        if (msaa_imgs[0] && msaa_imgs[i]) {
            msaa_psnr = compute_psnr(msaa_imgs[0], msaa_imgs[i], PBYTES);
            printf("[PARITY 4xMS] %s vs %s (%dx%d RGBA8): PSNR = %.2f dB (threshold >= 38.00 dB)\n",
                   backend_name(avail[0]), backend_name(avail[i]), PW, PH, msaa_psnr);
        }
        if (psnr < 38.0 || msaa_psnr < 38.0 ||
            (depths[0] >= 0.0f && depths[i] >= 0.0f && fabsf(depths[0] - depths[i]) > 1e-4f)) {
            for (uint32_t k = 0u; k < avail_n; ++k) { free(imgs[k]); free(msaa_imgs[k]); }
            CHECK_TRUE(false, "cross-backend 1x/4xMSAA PSNR or depth parity failed");
        }
    }
    for (uint32_t k = 0u; k < avail_n; ++k) { free(imgs[k]); free(msaa_imgs[k]); }

    /* Cross-API IOSurface round-trip test when both METAL and GL are active */
    if (x3d_backend_compiled(X3D_BACKEND_METAL) && x3d_backend_compiled(X3D_BACKEND_GL)) {
        TrackStats ts;
        X3dDeviceConfig mcfg, gcfg;
        memset(&mcfg, 0, sizeof(mcfg));
        mcfg.preferred_backend = X3D_BACKEND_METAL;
        mcfg.allocator = make_tracked_allocator(&ts);
        gcfg = mcfg;
        gcfg.preferred_backend = X3D_BACKEND_GL;

        X3dDevice *mdev = NULL, *gdev = NULL;
        if (x3d_device_create(&mcfg, &mdev) == X3D_OK &&
            x3d_device_create(&gcfg, &gdev) == X3D_OK) {
            X3dDeviceCaps mc, gc;
            mdev->ops->get_caps(mdev, &mc);
            gdev->ops->get_caps(gdev, &gc);
            if (mc.supports_iosurface && gc.supports_iosurface) {
                X3dTextureDesc sd = {
                    .dim = X3D_TEX_DIM_RHI_2D, .format = X3D_FMT_BGRA8_UNORM,
                    .width = 16u, .height = 16u, .depth_or_array_layers = 1u,
                    .mip_level_count = 1u, .sample_count = 1u,
                    .usage = X3D_TEX_SAMPLED | X3D_TEX_RENDER_ATTACHMENT |
                             X3D_TEX_COPY_SRC | X3D_TEX_COPY_DST | X3D_TEX_SHAREABLE_SURFACE
                };
                X3dTexture *gtex = NULL, *mtex = NULL;
                CHECK_OK(gdev->ops->create_texture(gdev, &sd, &gtex), "create GL shareable tex");

                X3dColorAttachment ca;
                memset(&ca, 0, sizeof(ca));
                ca.texture = gtex;
                ca.load_op = X3D_LOAD_CLEAR;
                ca.store_op = X3D_STORE_STORE;
                ca.clear_color[0] = 0.25f;
                ca.clear_color[1] = 0.50f;
                ca.clear_color[2] = 0.75f;
                ca.clear_color[3] = 1.0f;
                X3dRenderPassDesc rp = { .color_attachment_count = 1u, .color_attachments = &ca };
                CHECK_OK(gdev->ops->begin_commands(gdev), "GL share begin");
                CHECK_OK(gdev->ops->begin_render_pass(gdev, &rp), "GL share pass");
                CHECK_OK(gdev->ops->end_render_pass(gdev), "GL share end pass");
                CHECK_OK(gdev->ops->submit_commands(gdev, true), "GL share submit");

                X3dExternalSurfaceDesc ext;
                CHECK_OK(gdev->ops->export_surface(gdev, gtex, &ext), "GL export IOSurface");
                CHECK_TRUE(ext.kind == X3D_EXT_SURFACE_IOSURFACE && ext.handle != NULL, "expected IOSurface");
                CHECK_OK(mdev->ops->import_surface(mdev, &ext, &mtex), "Metal import IOSurface");

                uint8_t mpx[16 * 16 * 4] = { 0 };
                CHECK_OK(mdev->ops->read_texture(mdev, mtex, 0u, 0u, 0u, 0u, 16u, 16u, mpx, 64u), "Metal read IOSurface");
                /* BGRA: B ~ 191, G ~ 128, R ~ 64, A = 255 */
                CHECK_TRUE(abs((int)mpx[0] - 191) <= 2 && abs((int)mpx[1] - 128) <= 2 &&
                           abs((int)mpx[2] - 64) <= 2 && mpx[3] == 255u,
                           "GL -> Metal IOSurface pixel mismatch");
                printf("[INTEROP] GL Core -> Metal IOSurface zero-copy share verified!\n");
                mdev->ops->destroy_texture(mdev, mtex);
                gdev->ops->destroy_texture(gdev, gtex);
            }
        }
        if (gdev) x3d_device_destroy(gdev);
        if (mdev) x3d_device_destroy(mdev);
        CHECK_TRUE(!ts.corrupted && ts.live_blocks == 0u && ts.live_bytes == 0u,
                   "IOSurface interop test leaked memory");
    }
    return true;
}

int main(void)
{
    static const X3dBackendKind order[4] = {
        X3D_BACKEND_METAL, X3D_BACKEND_GL, X3D_BACKEND_GLES, X3D_BACKEND_VULKAN
    };
    for (size_t i = 0u; i < 4u; ++i) {
        if (!x3d_backend_compiled(order[i])) {
            printf("[SKIP] Backend %s not compiled in this build\n", backend_name(order[i]));
            continue;
        }
        if (!run_single_backend_suite(order[i])) return 1;
    }

    /* Verify AUTO dispatcher picks an available backend with zero leaks */
    {
        TrackStats ts;
        X3dDeviceConfig acfg;
        memset(&acfg, 0, sizeof(acfg));
        acfg.preferred_backend = X3D_BACKEND_AUTO;
        acfg.allocator = make_tracked_allocator(&ts);
        X3dDevice *adev = NULL;
        CHECK_TRUE(x3d_device_create(&acfg, &adev) == X3D_OK && adev != NULL, "AUTO device creation failed");
        printf("[AUTO] Selected default backend: %s\n", backend_name(adev->kind));
        x3d_device_destroy(adev);
        CHECK_TRUE(!ts.corrupted && ts.live_blocks == 0u && ts.live_bytes == 0u, "AUTO device leaked memory");
    }

    if (!run_cross_backend_parity()) return 1;
    printf("[ALL RHI BACKEND TESTS PASSED]\n");
    return 0;
}
