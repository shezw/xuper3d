/* xuper3d | Example 01: Direct RHI + WGSL Rotating Textured & Blinn-Phong Lit 3D Cube (4x MSAA) | 2026-12-31
 * Demonstrates explicit x3d_rhi device/pipeline creation, WGSL @vertex/@fragment compilation,
 * procedural mipmapped albedo texture generation, DEPTH24_PLUS depth testing, 4x MSAA hardware
 * resolve into a zero-copy IOSurface / RGBA8 target, and interactive mouse orbit camera.
 * @link: https://github.com/shezw/xuper3d | @author: shezw | @email: hello@shezw.com */

#include "platform.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    float pos[3];
    float nrm[3];
    float uv[2];
    float col[3];
} CubeVert;

typedef struct {
    float mvp[16];
    float model[16];
    float floor_mvp[16];
    float eye_pos[4];
    float light_dir[4];
} CubeSceneUbo;

static const char *const k_cube_wgsl =
    "struct SceneUbo {\n"
    "    mvp:       mat4x4<f32>,\n"
    "    model:     mat4x4<f32>,\n"
    "    floor_mvp: mat4x4<f32>,\n"
    "    eye_pos:   vec4<f32>,\n"
    "    light_dir: vec4<f32>,\n"
    "};\n"
    "@group(0) @binding(0) var<uniform> u_scene: SceneUbo;\n"
    "@group(0) @binding(1) var t_albedo: texture_2d<f32>;\n"
    "@group(0) @binding(2) var s_albedo: sampler;\n"
    "\n"
    "struct VsIn {\n"
    "    @location(0) pos: vec3<f32>,\n"
    "    @location(1) nrm: vec3<f32>,\n"
    "    @location(2) uv:  vec2<f32>,\n"
    "    @location(3) col: vec3<f32>,\n"
    "};\n"
    "\n"
    "struct VsOut {\n"
    "    @builtin(position) clip: vec4<f32>,\n"
    "    @location(0) world_pos:  vec3<f32>,\n"
    "    @location(1) world_nrm:  vec3<f32>,\n"
    "    @location(2) uv:         vec2<f32>,\n"
    "    @location(3) tint:       vec3<f32>,\n"
    "};\n"
    "\n"
    "@vertex\n"
    "fn vs_main(in: VsIn) -> VsOut {\n"
    "    var out: VsOut;\n"
    "    let is_floor = select(0.0, 1.0, in.col.x < 0.0);\n"
    "    if (is_floor > 0.5) {\n"
    "        out.world_pos = in.pos;\n"
    "        out.world_nrm = in.nrm;\n"
    "        out.clip      = u_scene.floor_mvp * vec4<f32>(in.pos, 1.0);\n"
    "        out.tint      = -in.col;\n"
    "    } else {\n"
    "        let wp        = u_scene.model * vec4<f32>(in.pos, 1.0);\n"
    "        let wn        = (u_scene.model * vec4<f32>(in.nrm, 0.0)).xyz;\n"
    "        out.world_pos = wp.xyz;\n"
    "        out.world_nrm = wn;\n"
    "        out.clip      = u_scene.mvp * vec4<f32>(in.pos, 1.0);\n"
    "        out.tint      = in.col;\n"
    "    }\n"
    "    out.uv = in.uv;\n"
    "    return out;\n"
    "}\n"
    "\n"
    "@fragment\n"
    "fn fs_main(in: VsOut) -> @location(0) vec4<f32> {\n"
    "    let n   = normalize(in.world_nrm);\n"
    "    let l   = normalize(u_scene.light_dir.xyz);\n"
    "    let v   = normalize(u_scene.eye_pos.xyz - in.world_pos);\n"
    "    let h   = normalize(l + v);\n"
    "\n"
    "    let tex  = mix(vec3<f32>(0.32), textureSample(t_albedo, s_albedo, in.uv).rgb, 0.78);\n"
    "    let base = tex * in.tint;\n"
    "\n"
    "    let ndl  = max(dot(n, l), 0.0);\n"
    "    let spec = pow(max(dot(n, h), 0.0), 56.0) * 0.48;\n"
    "    let hemi = mix(vec3<f32>(0.10, 0.12, 0.18), vec3<f32>(0.24, 0.28, 0.36), n.y * 0.5 + 0.5);\n"
    "    let rim  = pow(1.0 - clamp(dot(n, v), 0.0, 1.0), 3.0) * 0.18;\n"
    "\n"
    "    var lit = base * (hemi + vec3<f32>(0.98, 0.94, 0.88) * ndl * 0.82) +\n"
    "              vec3<f32>(1.0, 0.97, 0.92) * spec +\n"
    "              vec3<f32>(0.35, 0.62, 1.0) * rim;\n"
    "\n"
    "    let dist = length(in.world_pos.xz);\n"
    "    let fog  = clamp(exp(-dist * dist * 0.018), 0.0, 1.0);\n"
    "    lit      = mix(vec3<f32>(0.07, 0.09, 0.13), lit, fog);\n"
    "    return vec4<f32>(pow(clamp(lit, vec3<f32>(0.0), vec3<f32>(1.0)), vec3<f32>(1.0 / 2.2)), 1.0);\n"
    "}\n";

static void build_checkerboard_rgba8(uint8_t *out_px, uint32_t size)
{
    for (uint32_t y = 0u; y < size; ++y) {
        for (uint32_t x = 0u; x < size; ++x) {
            uint32_t tile_x = x / 32u;
            uint32_t tile_y = y / 32u;
            uint32_t lx = x & 31u;
            uint32_t ly = y & 31u;
            bool border = (lx == 0u || lx == 31u || ly == 0u || ly == 31u);
            bool even = ((tile_x ^ tile_y) & 1u) == 0u;

            uint8_t r = even ? 236u : 56u;
            uint8_t g = even ? 232u : 66u;
            uint8_t b = even ? 222u : 84u;
            if (border) {
                r = (uint8_t)((uint32_t)r * 3u / 4u);
                g = (uint8_t)((uint32_t)g * 3u / 4u);
                b = (uint8_t)((uint32_t)b * 3u / 4u);
            }
            uint8_t *p = &out_px[(y * size + x) * 4u];
            p[0] = r;
            p[1] = g;
            p[2] = b;
            p[3] = 255u;
        }
    }
}

typedef struct {
    X3dTexture      *msaa_color;
    X3dTexture      *resolve_color;
    X3dTexture      *depth_tex;
    X3dTextureFormat color_fmt;
    X3dTextureFormat depth_fmt;
    uint32_t         samples;
    uint32_t         w;
    uint32_t         h;
} CubeTargets;

static void destroy_cube_targets(X3dDevice *dev, CubeTargets *rt)
{
    if (rt->msaa_color)    { dev->ops->destroy_texture(dev, rt->msaa_color);    rt->msaa_color = NULL; }
    if (rt->resolve_color) { dev->ops->destroy_texture(dev, rt->resolve_color); rt->resolve_color = NULL; }
    if (rt->depth_tex)     { dev->ops->destroy_texture(dev, rt->depth_tex);     rt->depth_tex = NULL; }
}

static bool create_cube_targets(X3dDevice *dev, const X3dDeviceCaps *caps,
                                uint32_t w, uint32_t h, CubeTargets *rt)
{
    destroy_cube_targets(dev, rt);
    memset(rt, 0, sizeof(*rt));
    rt->w = w;
    rt->h = h;
    rt->samples = caps->supports_msaa_4x ? 4u : 1u;

    /* Create 1x final color target (IOSurface-backed BGRA8 on macOS when available) */
    X3dTextureDesc cdesc;
    memset(&cdesc, 0, sizeof(cdesc));
    cdesc.dim = X3D_TEX_DIM_RHI_2D;
    cdesc.width = w;
    cdesc.height = h;
    cdesc.depth_or_array_layers = 1u;
    cdesc.mip_level_count = 1u;
    cdesc.sample_count = 1u;

    X3dStatus st = X3D_ERR_UNSUPPORTED;
    if (caps->supports_iosurface) {
        cdesc.format = X3D_FMT_BGRA8_UNORM;
        cdesc.usage = X3D_TEX_RENDER_ATTACHMENT | X3D_TEX_COPY_SRC |
                      X3D_TEX_SAMPLED | X3D_TEX_SHAREABLE_SURFACE;
        st = dev->ops->create_texture(dev, &cdesc, &rt->resolve_color);
    }
    if (st != X3D_OK || !rt->resolve_color) {
        cdesc.format = X3D_FMT_RGBA8_UNORM;
        cdesc.usage = X3D_TEX_RENDER_ATTACHMENT | X3D_TEX_COPY_SRC | X3D_TEX_SAMPLED;
        if (dev->ops->create_texture(dev, &cdesc, &rt->resolve_color) != X3D_OK) {
            return false;
        }
    }
    rt->color_fmt = cdesc.format;

    if (rt->samples > 1u) {
        X3dTextureDesc mdesc = cdesc;
        mdesc.sample_count = rt->samples;
        mdesc.usage = X3D_TEX_RENDER_ATTACHMENT;
        if (dev->ops->create_texture(dev, &mdesc, &rt->msaa_color) != X3D_OK) {
            rt->samples = 1u;
        }
    }

    X3dTextureDesc ddesc;
    memset(&ddesc, 0, sizeof(ddesc));
    ddesc.dim = X3D_TEX_DIM_RHI_2D;
    ddesc.format = X3D_FMT_DEPTH24_PLUS;
    ddesc.width = w;
    ddesc.height = h;
    ddesc.depth_or_array_layers = 1u;
    ddesc.mip_level_count = 1u;
    ddesc.sample_count = rt->samples;
    ddesc.usage = X3D_TEX_RENDER_ATTACHMENT;
    if (dev->ops->create_texture(dev, &ddesc, &rt->depth_tex) != X3D_OK) {
        ddesc.format = X3D_FMT_DEPTH32_FLOAT;
        if (dev->ops->create_texture(dev, &ddesc, &rt->depth_tex) != X3D_OK) {
            destroy_cube_targets(dev, rt);
            return false;
        }
    }
    rt->depth_fmt = ddesc.format;
    return true;
}

int main(int argc, char **argv)
{
    X3dPlatConfig pcfg;
    x3d_plat_config_init(&pcfg, "xuper3d 01 - Hello RHI + WGSL 3D Cube (4x MSAA)");
    if (!x3d_plat_parse_args(&pcfg, argc, argv)) return 1;

    X3dPlatMemTracker tracker;
    X3dAllocator alloc = x3d_plat_init_mem_tracker(&tracker);

    X3dPlatform plat;
    if (!x3d_plat_init(&plat, &pcfg)) return 1;
    plat.orbit_yaw       = 0.62f;
    plat.orbit_pitch     = 0.42f;
    plat.camera_distance = 4.3f;

    X3dDeviceConfig dcfg;
    memset(&dcfg, 0, sizeof(dcfg));
    dcfg.preferred_backend = pcfg.preferred_backend;
    dcfg.allocator         = alloc;
    dcfg.enable_validation = true;

    X3dDevice *dev = NULL;
    if (x3d_device_create(&dcfg, &dev) != X3D_OK || !dev) {
        fprintf(stderr, "[01_hello_rhi_cube] Failed to create X3dDevice\n");
        x3d_plat_shutdown(&plat);
        return 1;
    }

    X3dDeviceCaps caps;
    dev->ops->get_caps(dev, &caps);
    if (!x3d_plat_check_device_caps(&pcfg, &caps)) {
        x3d_device_destroy(dev);
        x3d_plat_shutdown(&plat);
        return 1;
    }
    x3d_plat_set_backend_label(&plat, caps.backend, caps.renderer_name);

    int exit_code = 1;
    CubeTargets rt;
    memset(&rt, 0, sizeof(rt));
    X3dTexture *albedo_tex = NULL;
    X3dSampler *sampler = NULL;
    X3dShader *vs = NULL, *fs = NULL;
    X3dRenderPipeline *pipe = NULL;
    X3dBuffer *vbo = NULL, *ibo = NULL, *ubo = NULL;
    uint8_t *readback_rgba = NULL;
    size_t readback_cap = 0u;

    if (!create_cube_targets(dev, &caps, plat.width, plat.height, &rt)) {
        fprintf(stderr, "[01_hello_rhi_cube] Failed to create MSAA/depth render targets\n");
        goto cleanup;
    }

    /* Procedural 256x256 mipmapped checkerboard albedo texture */
    {
        enum { TEX_SZ = 256, MIP_CNT = 9 };
        uint8_t *px = (uint8_t *)malloc(TEX_SZ * TEX_SZ * 4u);
        if (!px) goto cleanup;
        build_checkerboard_rgba8(px, TEX_SZ);

        X3dTextureDesc td = {
            .dim = X3D_TEX_DIM_RHI_2D,
            .format = X3D_FMT_RGBA8_UNORM,
            .width = TEX_SZ,
            .height = TEX_SZ,
            .depth_or_array_layers = 1u,
            .mip_level_count = MIP_CNT,
            .sample_count = 1u,
            .usage = X3D_TEX_SAMPLED | X3D_TEX_RENDER_ATTACHMENT |
                     X3D_TEX_COPY_SRC | X3D_TEX_COPY_DST
        };
        X3dStatus st = dev->ops->create_texture(dev, &td, &albedo_tex);
        if (st == X3D_OK) {
            st = dev->ops->write_texture(dev, albedo_tex, 0u, 0u, 0u, 0u,
                                         TEX_SZ, TEX_SZ, 1u, px, TEX_SZ * 4u, TEX_SZ);
        }
        free(px);
        if (st != X3D_OK || dev->ops->generate_mipmaps(dev, albedo_tex) != X3D_OK) {
            fprintf(stderr, "[01_hello_rhi_cube] Failed to upload/mipmap albedo texture\n");
            goto cleanup;
        }

        X3dSamplerDesc sd;
        memset(&sd, 0, sizeof(sd));
        sd.address_u      = X3D_ADDRESS_REPEAT;
        sd.address_v      = X3D_ADDRESS_REPEAT;
        sd.address_w      = X3D_ADDRESS_REPEAT;
        sd.mag_filter     = X3D_FILTER_LINEAR;
        sd.min_filter     = X3D_FILTER_LINEAR;
        sd.mipmap_filter  = X3D_FILTER_LINEAR;
        sd.use_mipmaps    = true;
        sd.lod_min_clamp  = 0.0f;
        sd.lod_max_clamp  = 16.0f;
        sd.max_anisotropy = 8u;
        if (dev->ops->create_sampler(dev, &sd, &sampler) != X3D_OK) goto cleanup;
    }

    /* Compile WGSL @vertex & @fragment shaders */
    {
        X3dCompileOptions vopts, fopts;
        x3d_compile_options_init(&vopts, X3D_SHADER_LANG_WGSL, X3D_STAGE_VERTEX, X3D_TARGET_MSL);
        x3d_compile_options_init(&fopts, X3D_SHADER_LANG_WGSL, X3D_STAGE_FRAGMENT, X3D_TARGET_MSL);
        vopts.entry_point = "vs_main";
        fopts.entry_point = "fs_main";

        if (dev->ops->create_shader_from_source(dev, k_cube_wgsl, 0u, &vopts, NULL, &vs) != X3D_OK ||
            dev->ops->create_shader_from_source(dev, k_cube_wgsl, 0u, &fopts, NULL, &fs) != X3D_OK) {
            fprintf(stderr, "[01_hello_rhi_cube] WGSL shader compilation failed\n");
            goto cleanup;
        }

        X3dVertexBufferLayout vbl = {
            .array_stride = sizeof(CubeVert),
            .step_per_instance = false,
            .instance_step_rate = 1u
        };
        X3dVertexAttr attrs[4] = {
            { 0u, 0u, (uint32_t)offsetof(CubeVert, pos), X3D_VERT_FMT_FLOAT32X3 },
            { 1u, 0u, (uint32_t)offsetof(CubeVert, nrm), X3D_VERT_FMT_FLOAT32X3 },
            { 2u, 0u, (uint32_t)offsetof(CubeVert, uv),  X3D_VERT_FMT_FLOAT32X2 },
            { 3u, 0u, (uint32_t)offsetof(CubeVert, col), X3D_VERT_FMT_FLOAT32X3 }
        };
        X3dColorTargetState cts;
        memset(&cts, 0, sizeof(cts));
        cts.format     = rt.color_fmt;
        cts.write_mask = 0xFu;

        X3dRenderPipelineDesc rpd;
        memset(&rpd, 0, sizeof(rpd));
        rpd.vertex_shader        = vs;
        rpd.fragment_shader      = fs;
        rpd.vertex_buffer_count  = 1u;
        rpd.vertex_buffers       = &vbl;
        rpd.vertex_attr_count    = 4u;
        rpd.vertex_attrs         = attrs;
        rpd.topology             = X3D_TOPO_TRIANGLE_LIST;
        rpd.cull_mode            = X3D_CULL_BACK;
        rpd.front_face           = X3D_FRONT_CCW;
        rpd.depth_stencil_format = rt.depth_fmt;
        rpd.depth_test_enable    = true;
        rpd.depth_write_enable   = true;
        rpd.depth_compare        = X3D_CMP_LESS;
        rpd.sample_count         = rt.samples;
        rpd.color_target_count   = 1u;
        rpd.color_targets        = &cts;

        if (dev->ops->create_render_pipeline(dev, &rpd, &pipe) != X3D_OK) {
            fprintf(stderr, "[01_hello_rhi_cube] Failed to create render pipeline\n");
            goto cleanup;
        }
    }

    /* 24-vertex CCW cube + 4-vertex studio floor (negative tint tags static floor in VS) */
    {
        static const CubeVert k_verts[28] = {
            /* +Z Front (Coral) */
            { {-0.9f, -0.9f,  0.9f}, { 0.0f,  0.0f,  1.0f}, {0.0f, 1.0f}, {1.00f, 0.48f, 0.36f} },
            { { 0.9f, -0.9f,  0.9f}, { 0.0f,  0.0f,  1.0f}, {1.0f, 1.0f}, {1.00f, 0.48f, 0.36f} },
            { { 0.9f,  0.9f,  0.9f}, { 0.0f,  0.0f,  1.0f}, {1.0f, 0.0f}, {1.00f, 0.48f, 0.36f} },
            { {-0.9f,  0.9f,  0.9f}, { 0.0f,  0.0f,  1.0f}, {0.0f, 0.0f}, {1.00f, 0.48f, 0.36f} },
            /* -Z Back (Teal) */
            { { 0.9f, -0.9f, -0.9f}, { 0.0f,  0.0f, -1.0f}, {0.0f, 1.0f}, {0.26f, 0.86f, 0.78f} },
            { {-0.9f, -0.9f, -0.9f}, { 0.0f,  0.0f, -1.0f}, {1.0f, 1.0f}, {0.26f, 0.86f, 0.78f} },
            { {-0.9f,  0.9f, -0.9f}, { 0.0f,  0.0f, -1.0f}, {1.0f, 0.0f}, {0.26f, 0.86f, 0.78f} },
            { { 0.9f,  0.9f, -0.9f}, { 0.0f,  0.0f, -1.0f}, {0.0f, 0.0f}, {0.26f, 0.86f, 0.78f} },
            /* +X Right (Cobalt) */
            { { 0.9f, -0.9f,  0.9f}, { 1.0f,  0.0f,  0.0f}, {0.0f, 1.0f}, {0.36f, 0.64f, 1.00f} },
            { { 0.9f, -0.9f, -0.9f}, { 1.0f,  0.0f,  0.0f}, {1.0f, 1.0f}, {0.36f, 0.64f, 1.00f} },
            { { 0.9f,  0.9f, -0.9f}, { 1.0f,  0.0f,  0.0f}, {1.0f, 0.0f}, {0.36f, 0.64f, 1.00f} },
            { { 0.9f,  0.9f,  0.9f}, { 1.0f,  0.0f,  0.0f}, {0.0f, 0.0f}, {0.36f, 0.64f, 1.00f} },
            /* -X Left (Amber) */
            { {-0.9f, -0.9f, -0.9f}, {-1.0f,  0.0f,  0.0f}, {0.0f, 1.0f}, {1.00f, 0.78f, 0.28f} },
            { {-0.9f, -0.9f,  0.9f}, {-1.0f,  0.0f,  0.0f}, {1.0f, 1.0f}, {1.00f, 0.78f, 0.28f} },
            { {-0.9f,  0.9f,  0.9f}, {-1.0f,  0.0f,  0.0f}, {1.0f, 0.0f}, {1.00f, 0.78f, 0.28f} },
            { {-0.9f,  0.9f, -0.9f}, {-1.0f,  0.0f,  0.0f}, {0.0f, 0.0f}, {1.00f, 0.78f, 0.28f} },
            /* +Y Top (Emerald Mint) */
            { {-0.9f,  0.9f,  0.9f}, { 0.0f,  1.0f,  0.0f}, {0.0f, 1.0f}, {0.34f, 0.90f, 0.58f} },
            { { 0.9f,  0.9f,  0.9f}, { 0.0f,  1.0f,  0.0f}, {1.0f, 1.0f}, {0.34f, 0.90f, 0.58f} },
            { { 0.9f,  0.9f, -0.9f}, { 0.0f,  1.0f,  0.0f}, {1.0f, 0.0f}, {0.34f, 0.90f, 0.58f} },
            { {-0.9f,  0.9f, -0.9f}, { 0.0f,  1.0f,  0.0f}, {0.0f, 0.0f}, {0.34f, 0.90f, 0.58f} },
            /* -Y Bottom (Violet) */
            { {-0.9f, -0.9f, -0.9f}, { 0.0f, -1.0f,  0.0f}, {0.0f, 1.0f}, {0.74f, 0.46f, 0.96f} },
            { { 0.9f, -0.9f, -0.9f}, { 0.0f, -1.0f,  0.0f}, {1.0f, 1.0f}, {0.74f, 0.46f, 0.96f} },
            { { 0.9f, -0.9f,  0.9f}, { 0.0f, -1.0f,  0.0f}, {1.0f, 0.0f}, {0.74f, 0.46f, 0.96f} },
            { {-0.9f, -0.9f,  0.9f}, { 0.0f, -1.0f,  0.0f}, {0.0f, 0.0f}, {0.74f, 0.46f, 0.96f} },
            /* Studio Floor Quad at y = -1.65 (negative tint signals static floor transform) */
            { {-7.0f, -1.65f,  7.0f}, { 0.0f,  1.0f,  0.0f}, {0.0f, 6.0f}, {-0.52f, -0.56f, -0.66f} },
            { { 7.0f, -1.65f,  7.0f}, { 0.0f,  1.0f,  0.0f}, {6.0f, 6.0f}, {-0.52f, -0.56f, -0.66f} },
            { { 7.0f, -1.65f, -7.0f}, { 0.0f,  1.0f,  0.0f}, {6.0f, 0.0f}, {-0.52f, -0.56f, -0.66f} },
            { {-7.0f, -1.65f, -7.0f}, { 0.0f,  1.0f,  0.0f}, {0.0f, 0.0f}, {-0.52f, -0.56f, -0.66f} }
        };
        static const uint16_t k_indices[42] = {
             0,  1,  2,   0,  2,  3,
             4,  5,  6,   4,  6,  7,
             8,  9, 10,   8, 10, 11,
            12, 13, 14,  12, 14, 15,
            16, 17, 18,  16, 18, 19,
            20, 21, 22,  20, 22, 23,
            24, 25, 26,  24, 26, 27
        };

        CubeSceneUbo init_ubo;
        memset(&init_ubo, 0, sizeof(init_ubo));
        if (dev->ops->create_buffer(dev, sizeof(k_verts), X3D_BUF_VERTEX, k_verts, &vbo) != X3D_OK ||
            dev->ops->create_buffer(dev, sizeof(k_indices), X3D_BUF_INDEX, k_indices, &ibo) != X3D_OK ||
            dev->ops->create_buffer(dev, sizeof(init_ubo), X3D_BUF_UNIFORM, &init_ubo, &ubo) != X3D_OK) {
            goto cleanup;
        }
    }

    while (x3d_plat_poll_events(&plat)) {
        if (plat.resized) {
            if (!create_cube_targets(dev, &caps, plat.width, plat.height, &rt)) goto cleanup;
        }

        size_t need_bytes = (size_t)rt.w * (size_t)rt.h * 4u;
        if (need_bytes > readback_cap) {
            uint8_t *nb = (uint8_t *)realloc(readback_rgba, need_bytes);
            if (!nb) goto cleanup;
            readback_rgba = nb;
            readback_cap = need_bytes;
        }

        float t = (float)plat.time_sec;
        X3dVec3 target = x3d_vec3(0.0f, -0.15f, 0.0f);
        X3dVec3 eye    = x3d_plat_orbit_eye(&plat, target);

        float proj[16], view[16], vp[16], model[16];
        x3d_mat4_perspective_zo(proj, 45.0f * (X3D_PI / 180.0f),
                                (float)rt.w / (float)rt.h, 0.1f, 50.0f);
        x3d_mat4_look_at(view, eye, target, x3d_vec3(0.0f, 1.0f, 0.0f));
        x3d_mat4_mul(vp, proj, view);
        x3d_mat4_rot_euler(model, 0.25f + t * 0.35f, 0.48f + t * 0.62f, 0.10f + t * 0.18f);

        CubeSceneUbo udata;
        x3d_mat4_mul(udata.mvp, vp, model);
        memcpy(udata.model, model, sizeof(model));
        memcpy(udata.floor_mvp, vp, sizeof(vp));
        udata.eye_pos[0] = eye.x;
        udata.eye_pos[1] = eye.y;
        udata.eye_pos[2] = eye.z;
        udata.eye_pos[3] = 1.0f;
        udata.light_dir[0] = 0.55f;
        udata.light_dir[1] = 0.82f;
        udata.light_dir[2] = 0.45f;
        udata.light_dir[3] = 0.0f;
        dev->ops->write_buffer(dev, ubo, 0u, &udata, sizeof(udata));

        X3dColorAttachment ca;
        memset(&ca, 0, sizeof(ca));
        ca.texture        = rt.msaa_color ? rt.msaa_color : rt.resolve_color;
        ca.resolve_target = rt.msaa_color ? rt.resolve_color : NULL;
        ca.load_op        = X3D_LOAD_CLEAR;
        ca.store_op       = rt.msaa_color ? X3D_STORE_DISCARD : X3D_STORE_STORE;
        ca.clear_color[0] = 0.07f;
        ca.clear_color[1] = 0.09f;
        ca.clear_color[2] = 0.13f;
        ca.clear_color[3] = 1.0f;

        X3dDepthStencilAttachment dsa;
        memset(&dsa, 0, sizeof(dsa));
        dsa.texture        = rt.depth_tex;
        dsa.depth_load_op  = X3D_LOAD_CLEAR;
        dsa.depth_store_op = X3D_STORE_DISCARD;
        dsa.clear_depth    = 1.0f;

        X3dRenderPassDesc pass = {
            .color_attachment_count = 1u,
            .color_attachments = &ca,
            .depth_stencil_attachment = &dsa,
            .occlusion_query_set = NULL
        };

        X3dBufferBinding bb = {
            .group = 0u, .binding = 0u, .buffer = ubo,
            .offset = 0u, .size = sizeof(udata)
        };
        X3dTextureBinding tb;
        memset(&tb, 0, sizeof(tb));
        tb.texture_slot    = 0u;
        tb.sampler_slot    = 0u;
        tb.group           = 0u;
        tb.texture_binding = 1u;
        tb.sampler_binding = 2u;
        tb.texture         = albedo_tex;
        tb.sampler         = sampler;

        X3dResourceBindings rb;
        memset(&rb, 0, sizeof(rb));
        rb.buffer_count  = 1u;
        rb.buffers       = &bb;
        rb.texture_count = 1u;
        rb.textures      = &tb;

        dev->ops->begin_commands(dev);
        dev->ops->begin_render_pass(dev, &pass);
        dev->ops->set_render_pipeline(dev, pipe);
        dev->ops->set_viewport(dev, 0.0f, 0.0f, (float)rt.w, (float)rt.h, 0.0f, 1.0f);
        dev->ops->set_scissor(dev, 0, 0, rt.w, rt.h);
        dev->ops->set_vertex_buffer(dev, 0u, vbo, 0u);
        dev->ops->set_index_buffer(dev, ibo, 0u, X3D_INDEX_UINT16);
        dev->ops->set_render_resources(dev, &rb);
        dev->ops->draw_indexed(dev, 42u, 1u, 0u, 0, 0u);
        dev->ops->end_render_pass(dev);
        dev->ops->submit_commands(dev, true);

        if (!x3d_plat_present_rhi_texture(&plat, dev, rt.resolve_color, rt.color_fmt,
                                          rt.w, rt.h, readback_rgba)) {
            goto cleanup;
        }
        x3d_plat_end_frame(&plat);
    }

    /* Final headless verification & optional screenshot export */
    if (plat.headless || pcfg.dump_path) {
        if (!x3d_plat_readback_rhi_rgba8(dev, rt.resolve_color, rt.color_fmt,
                                         rt.w, rt.h, readback_rgba)) {
            goto cleanup;
        }
        if (pcfg.dump_path &&
            !x3d_plat_dump_rgba8(pcfg.dump_path, readback_rgba, rt.w, rt.h, rt.w * 4u, false)) {
            goto cleanup;
        }
        if (plat.headless &&
            !x3d_plat_verify_frame_rgba8(readback_rgba, rt.w, rt.h, "x3d_ex_hello_cube")) {
            goto cleanup;
        }
    }
    exit_code = 0;

cleanup:
    free(readback_rgba);
    if (ubo)        dev->ops->destroy_buffer(dev, ubo);
    if (ibo)        dev->ops->destroy_buffer(dev, ibo);
    if (vbo)        dev->ops->destroy_buffer(dev, vbo);
    if (pipe)       dev->ops->destroy_render_pipeline(dev, pipe);
    if (fs)         dev->ops->destroy_shader(dev, fs);
    if (vs)         dev->ops->destroy_shader(dev, vs);
    if (sampler)    dev->ops->destroy_sampler(dev, sampler);
    if (albedo_tex) dev->ops->destroy_texture(dev, albedo_tex);
    destroy_cube_targets(dev, &rt);
    x3d_device_destroy(dev);
    x3d_plat_shutdown(&plat);

    if (!x3d_plat_verify_no_leaks(&tracker, "x3d_ex_hello_cube")) {
        return 1;
    }
    return exit_code;
}
