/* xuper3d | Example 03: Direct RHI Hardware-Instanced 4,096-Tower 3D City Skyline | 2026-12-31
 * Renders 4,096 (64x64 grid) animated 3D stepped architectural towers in a SINGLE instanced
 * indexed draw call (instance_count = 4096) with per-instance height, phase & color attributes,
 * procedural lit facade windows, directional golden-hour sunlight, sky gradient & exponential fog.
 * @link: https://github.com/shezw/xuper3d | @author: shezw | @email: hello@shezw.com */

#include "platform.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    CITY_GRID      = 64,
    CITY_INSTANCES = CITY_GRID * CITY_GRID, /* 4,096 towers */
    TOWER_VERTS    = 48,
    TOWER_INDICES  = 72
};

typedef struct {
    float pos[3];
    float nrm[3];
    float uv[2];
} TowerVert;

typedef struct {
    float xz_width_height[4]; /* x, z, footprint_scale, base_height */
    float color_phase[4];     /* r, g, b, wave_phase */
} TowerInstance;

typedef struct {
    float vp[16];
    float eye_time[4];   /* xyz = camera eye, w = time_sec */
    float sun_fog[4];    /* xyz = sun_dir, w = fog_density */
} CityUbo;

static const char *const k_sky_wgsl =
    "struct SkyOut {\n"
    "    @builtin(position) clip: vec4<f32>,\n"
    "    @location(0) ndc_y: f32,\n"
    "};\n"
    "@vertex\n"
    "fn vs_sky(@builtin(vertex_index) vid: u32) -> SkyOut {\n"
    "    var out: SkyOut;\n"
    "    let x = select(-1.0, 3.0, vid == 1u);\n"
    "    let y = select(-1.0, 3.0, vid == 2u);\n"
    "    out.clip  = vec4<f32>(x, y, 0.9999, 1.0);\n"
    "    out.ndc_y = y;\n"
    "    return out;\n"
    "}\n"
    "@fragment\n"
    "fn fs_sky(in: SkyOut) -> @location(0) vec4<f32> {\n"
    "    let t = clamp(in.ndc_y * 0.5 + 0.5, 0.0, 1.0);\n"
    "    let zenith  = vec3<f32>(0.06, 0.10, 0.24);\n"
    "    let mid     = vec3<f32>(0.32, 0.26, 0.46);\n"
    "    let horizon = vec3<f32>(0.84, 0.52, 0.36);\n"
    "    var sky = mix(horizon, mid, smoothstep(0.32, 0.74, t));\n"
    "    sky     = mix(sky, zenith, smoothstep(0.72, 1.00, t));\n"
    "    return vec4<f32>(sky, 1.0);\n"
    "}\n";

static const char *const k_city_wgsl =
    "struct CityUbo {\n"
    "    vp:       mat4x4<f32>,\n"
    "    eye_time: vec4<f32>,\n"
    "    sun_fog:  vec4<f32>,\n"
    "};\n"
    "@group(0) @binding(0) var<uniform> u_city: CityUbo;\n"
    "\n"
    "struct VsIn {\n"
    "    @location(0) pos:         vec3<f32>,\n"
    "    @location(1) nrm:         vec3<f32>,\n"
    "    @location(2) uv:          vec2<f32>,\n"
    "    @location(3) inst_geom:   vec4<f32>,\n"
    "    @location(4) inst_style:  vec4<f32>,\n"
    "};\n"
    "\n"
    "struct VsOut {\n"
    "    @builtin(position) clip: vec4<f32>,\n"
    "    @location(0) wpos:       vec3<f32>,\n"
    "    @location(1) wnrm:       vec3<f32>,\n"
    "    @location(2) uv_h:       vec3<f32>,\n"
    "    @location(3) color_seed: vec4<f32>,\n"
    "};\n"
    "\n"
    "@vertex\n"
    "fn vs_city(in: VsIn) -> VsOut {\n"
    "    var out: VsOut;\n"
    "    let time = u_city.eye_time.w;\n"
    "    let wave = 1.0 + 0.22 * sin(time * 1.65 + in.inst_style.w);\n"
    "    let h    = in.inst_geom.w * wave;\n"
    "    let w    = in.inst_geom.z;\n"
    "\n"
    "    let wp = vec3<f32>(in.pos.x * w + in.inst_geom.x,\n"
    "                       in.pos.y * h,\n"
    "                       in.pos.z * w + in.inst_geom.y);\n"
    "    out.clip       = u_city.vp * vec4<f32>(wp, 1.0);\n"
    "    out.wpos       = wp;\n"
    "    out.wnrm       = in.nrm;\n"
    "    out.uv_h       = vec3<f32>(in.uv.x, in.uv.y * h, h);\n"
    "    out.color_seed = in.inst_style;\n"
    "    return out;\n"
    "}\n"
    "\n"
    "@fragment\n"
    "fn fs_city(in: VsOut) -> @location(0) vec4<f32> {\n"
    "    let n   = normalize(in.wnrm);\n"
    "    let sun = normalize(u_city.sun_fog.xyz);\n"
    "    let v   = normalize(u_city.eye_time.xyz - in.wpos);\n"
    "    let h   = normalize(sun + v);\n"
    "\n"
    "    let ndl  = max(dot(n, sun), 0.0);\n"
    "    let spec = pow(max(dot(n, h), 0.0), 36.0) * 0.45;\n"
    "    let sky_amb = mix(vec3<f32>(0.10, 0.11, 0.18), vec3<f32>(0.24, 0.30, 0.48), n.y * 0.5 + 0.5);\n"
    "\n"
    "    var col = in.color_seed.rgb * (sky_amb + vec3<f32>(1.05, 0.78, 0.56) * ndl) +\n"
    "              vec3<f32>(1.0, 0.85, 0.70) * spec;\n"
    "\n"
    "    /* Procedural illuminated skyscraper window grid on vertical facades */\n"
    "    if (abs(n.y) < 0.5) {\n"
    "        let wx = fract(in.uv_h.x * 4.0);\n"
    "        let wy = fract(in.uv_h.y * 2.4);\n"
    "        let in_pane = step(0.20, wx) * step(wx, 0.80) * step(0.22, wy) * step(wy, 0.82);\n"
    "        let floor_id = floor(in.uv_h.y * 2.4);\n"
    "        let col_id   = floor(in.uv_h.x * 4.0);\n"
    "        let hash_v   = fract(sin(floor_id * 12.9898 + col_id * 78.233 + in.color_seed.w * 19.1) * 43758.5453);\n"
    "        let lit_mask = step(0.42, hash_v) * in_pane;\n"
    "        let win_col  = mix(vec3<f32>(1.0, 0.82, 0.48), vec3<f32>(0.45, 0.82, 1.0), step(0.76, hash_v));\n"
    "        col += win_col * lit_mask * 0.55;\n"
    "    }\n"
    "\n"
    "    /* Exponential distance fog blending into golden-hour horizon */\n"
    "    let dist     = length(u_city.eye_time.xyz - in.wpos);\n"
    "    let fog_f    = 1.0 - exp(-pow(dist * u_city.sun_fog.w, 1.35));\n"
    "    let fog_col  = vec3<f32>(0.62, 0.42, 0.36);\n"
    "    let final_c  = mix(col, fog_col, clamp(fog_f, 0.0, 1.0));\n"
    "    return vec4<f32>(final_c, 1.0);\n"
    "}\n";

static void append_box_part(TowerVert *v_out, uint16_t *i_out,
                            uint32_t *v_cursor, uint32_t *i_cursor,
                            float half_xz, float y0, float y1)
{
    uint16_t base = (uint16_t)(*v_cursor);
    const float r = half_xz;
    const TowerVert faces[24] = {
        /* +Z */
        { {-r, y0,  r}, { 0, 0,  1}, {0, 0} }, { { r, y0,  r}, { 0, 0,  1}, {1, 0} },
        { { r, y1,  r}, { 0, 0,  1}, {1, 1} }, { {-r, y1,  r}, { 0, 0,  1}, {0, 1} },
        /* -Z */
        { { r, y0, -r}, { 0, 0, -1}, {0, 0} }, { {-r, y0, -r}, { 0, 0, -1}, {1, 0} },
        { {-r, y1, -r}, { 0, 0, -1}, {1, 1} }, { { r, y1, -r}, { 0, 0, -1}, {0, 1} },
        /* +X */
        { { r, y0,  r}, { 1, 0,  0}, {0, 0} }, { { r, y0, -r}, { 1, 0,  0}, {1, 0} },
        { { r, y1, -r}, { 1, 0,  0}, {1, 1} }, { { r, y1,  r}, { 1, 0,  0}, {0, 1} },
        /* -X */
        { {-r, y0, -r}, {-1, 0,  0}, {0, 0} }, { {-r, y0,  r}, {-1, 0,  0}, {1, 0} },
        { {-r, y1,  r}, {-1, 0,  0}, {1, 1} }, { {-r, y1, -r}, {-1, 0,  0}, {0, 1} },
        /* +Y Roof */
        { {-r, y1,  r}, { 0, 1,  0}, {0, 0} }, { { r, y1,  r}, { 0, 1,  0}, {1, 0} },
        { { r, y1, -r}, { 0, 1,  0}, {1, 1} }, { {-r, y1, -r}, { 0, 1,  0}, {0, 1} },
        /* -Y Base */
        { {-r, y0, -r}, { 0,-1,  0}, {0, 0} }, { { r, y0, -r}, { 0,-1,  0}, {1, 0} },
        { { r, y0,  r}, { 0,-1,  0}, {1, 1} }, { {-r, y0,  r}, { 0,-1,  0}, {0, 1} }
    };
    memcpy(&v_out[*v_cursor], faces, sizeof(faces));
    *v_cursor += 24u;

    for (uint16_t f = 0u; f < 6u; ++f) {
        uint16_t o = (uint16_t)(base + f * 4u);
        i_out[(*i_cursor)++] = o;
        i_out[(*i_cursor)++] = (uint16_t)(o + 1u);
        i_out[(*i_cursor)++] = (uint16_t)(o + 2u);
        i_out[(*i_cursor)++] = o;
        i_out[(*i_cursor)++] = (uint16_t)(o + 2u);
        i_out[(*i_cursor)++] = (uint16_t)(o + 3u);
    }
}

static uint32_t lcg_next(uint32_t *state)
{
    *state = (*state * 1664525u) + 1013904223u;
    return *state;
}

static float lcg_f01(uint32_t *state)
{
    return (float)(lcg_next(state) >> 8u) * (1.0f / 16777216.0f);
}

static void populate_city_instances(TowerInstance *inst)
{
    uint32_t rng = 0x58334443u;
    const float spacing = 1.18f;
    const float half_span = (float)(CITY_GRID - 1) * spacing * 0.5f;

    for (uint32_t gz = 0u; gz < CITY_GRID; ++gz) {
        for (uint32_t gx = 0u; gx < CITY_GRID; ++gx) {
            uint32_t idx = gz * CITY_GRID + gx;
            float x = (float)gx * spacing - half_span;
            float z = (float)gz * spacing - half_span;

            /* Wider boulevard spacing every 8 blocks */
            x += (float)((int)(gx / 8u) - 4) * 0.42f;
            z += (float)((int)(gz / 8u) - 4) * 0.42f;

            float dist_center = sqrtf(x * x + z * z);
            float downtown = expf(-dist_center * dist_center * 0.0028f);
            float r0 = lcg_f01(&rng);
            float r1 = lcg_f01(&rng);
            float r2 = lcg_f01(&rng);

            float height = 0.85f + r0 * 2.8f + downtown * (3.5f + r1 * 7.2f);
            float width  = 0.72f + r2 * 0.24f;

            uint32_t pal = idx & 3u;
            float cr = 0.34f, cg = 0.40f, cb = 0.52f;
            if (pal == 0u)      { cr = 0.58f; cg = 0.54f; cb = 0.50f; } /* Limestone */
            else if (pal == 1u) { cr = 0.28f; cg = 0.46f; cb = 0.62f; } /* Curtain Glass */
            else if (pal == 2u) { cr = 0.56f; cg = 0.38f; cb = 0.32f; } /* Terracotta Steel */

            inst[idx].xz_width_height[0] = x;
            inst[idx].xz_width_height[1] = z;
            inst[idx].xz_width_height[2] = width;
            inst[idx].xz_width_height[3] = height;
            inst[idx].color_phase[0]     = cr;
            inst[idx].color_phase[1]     = cg;
            inst[idx].color_phase[2]     = cb;
            inst[idx].color_phase[3]     = dist_center * 0.25f + r1 * 3.14f;
        }
    }
}

int main(int argc, char **argv)
{
    X3dPlatConfig pcfg;
    x3d_plat_config_init(&pcfg, "xuper3d 03 - Direct RHI 4,096-Instance 3D City Skyline");
    if (!x3d_plat_parse_args(&pcfg, argc, argv)) return 1;

    X3dPlatMemTracker tracker;
    X3dAllocator alloc = x3d_plat_init_mem_tracker(&tracker);

    X3dPlatform plat;
    if (!x3d_plat_init(&plat, &pcfg)) return 1;
    plat.orbit_yaw       = 0.72f;
    plat.orbit_pitch     = 0.23f;
    plat.camera_distance = 34.0f;
    plat.min_distance    = 6.0f;
    plat.max_distance    = 85.0f;

    X3dDeviceConfig dcfg;
    memset(&dcfg, 0, sizeof(dcfg));
    dcfg.preferred_backend = pcfg.preferred_backend;
    dcfg.allocator         = alloc;
    dcfg.enable_validation = true;

    X3dDevice *dev = NULL;
    if (x3d_device_create(&dcfg, &dev) != X3D_OK || !dev) {
        fprintf(stderr, "[03_instanced_city] Failed to create X3dDevice\n");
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
    X3dTexture *msaa_rt = NULL, *resolve_rt = NULL, *depth_rt = NULL;
    X3dTextureFormat color_fmt = X3D_FMT_RGBA8_UNORM;
    X3dTextureFormat depth_fmt = X3D_FMT_DEPTH24_PLUS;
    uint32_t samples = caps.supports_msaa_4x ? 4u : 1u;

    X3dShader *sky_vs = NULL, *sky_fs = NULL, *city_vs = NULL, *city_fs = NULL;
    X3dRenderPipeline *sky_pipe = NULL, *city_pipe = NULL;
    X3dBuffer *mesh_vbo = NULL, *mesh_ibo = NULL, *inst_vbo = NULL, *city_ubo = NULL;
    uint8_t *readback_rgba = NULL;
    size_t readback_cap = 0u;

    /* Helper lambda-style block for RT allocation/resize */
    uint32_t rt_w = 0u, rt_h = 0u;
    for (int init_pass = 0; init_pass < 1; ++init_pass) {
        rt_w = plat.width;
        rt_h = plat.height;
        X3dTextureDesc cd = {
            .dim = X3D_TEX_DIM_RHI_2D, .format = X3D_FMT_BGRA8_UNORM,
            .width = rt_w, .height = rt_h, .depth_or_array_layers = 1u,
            .mip_level_count = 1u, .sample_count = 1u,
            .usage = X3D_TEX_RENDER_ATTACHMENT | X3D_TEX_COPY_SRC | X3D_TEX_SHAREABLE_SURFACE
        };
        if (!caps.supports_iosurface || dev->ops->create_texture(dev, &cd, &resolve_rt) != X3D_OK) {
            cd.format = X3D_FMT_RGBA8_UNORM;
            cd.usage  = X3D_TEX_RENDER_ATTACHMENT | X3D_TEX_COPY_SRC;
            if (dev->ops->create_texture(dev, &cd, &resolve_rt) != X3D_OK) goto cleanup;
        }
        color_fmt = cd.format;
        if (samples > 1u) {
            X3dTextureDesc md = cd;
            md.sample_count = samples;
            md.usage = X3D_TEX_RENDER_ATTACHMENT;
            if (dev->ops->create_texture(dev, &md, &msaa_rt) != X3D_OK) samples = 1u;
        }
        X3dTextureDesc dd = {
            .dim = X3D_TEX_DIM_RHI_2D, .format = X3D_FMT_DEPTH24_PLUS,
            .width = rt_w, .height = rt_h, .depth_or_array_layers = 1u,
            .mip_level_count = 1u, .sample_count = samples, .usage = X3D_TEX_RENDER_ATTACHMENT
        };
        if (dev->ops->create_texture(dev, &dd, &depth_rt) != X3D_OK) {
            dd.format = X3D_FMT_DEPTH32_FLOAT;
            if (dev->ops->create_texture(dev, &dd, &depth_rt) != X3D_OK) goto cleanup;
        }
        depth_fmt = dd.format;
    }

    /* Compile Sky + Instanced City WGSL Pipelines */
    {
        X3dCompileOptions vo, fo;
        x3d_compile_options_init(&vo, X3D_SHADER_LANG_WGSL, X3D_STAGE_VERTEX, X3D_TARGET_MSL);
        x3d_compile_options_init(&fo, X3D_SHADER_LANG_WGSL, X3D_STAGE_FRAGMENT, X3D_TARGET_MSL);

        vo.entry_point = "vs_sky";
        fo.entry_point = "fs_sky";
        if (dev->ops->create_shader_from_source(dev, k_sky_wgsl, 0u, &vo, NULL, &sky_vs) != X3D_OK ||
            dev->ops->create_shader_from_source(dev, k_sky_wgsl, 0u, &fo, NULL, &sky_fs) != X3D_OK) {
            goto cleanup;
        }

        vo.entry_point = "vs_city";
        fo.entry_point = "fs_city";
        if (dev->ops->create_shader_from_source(dev, k_city_wgsl, 0u, &vo, NULL, &city_vs) != X3D_OK ||
            dev->ops->create_shader_from_source(dev, k_city_wgsl, 0u, &fo, NULL, &city_fs) != X3D_OK) {
            goto cleanup;
        }

        X3dColorTargetState cts;
        memset(&cts, 0, sizeof(cts));
        cts.format     = color_fmt;
        cts.write_mask = 0xFu;

        X3dRenderPipelineDesc srp;
        memset(&srp, 0, sizeof(srp));
        srp.vertex_shader        = sky_vs;
        srp.fragment_shader      = sky_fs;
        srp.topology             = X3D_TOPO_TRIANGLE_LIST;
        srp.cull_mode            = X3D_CULL_NONE;
        srp.depth_stencil_format = depth_fmt;
        srp.depth_test_enable    = false;
        srp.depth_write_enable   = false;
        srp.sample_count         = samples;
        srp.color_target_count   = 1u;
        srp.color_targets        = &cts;
        if (dev->ops->create_render_pipeline(dev, &srp, &sky_pipe) != X3D_OK) goto cleanup;

        X3dVertexBufferLayout vbls[2] = {
            { .array_stride = sizeof(TowerVert),     .step_per_instance = false, .instance_step_rate = 1u },
            { .array_stride = sizeof(TowerInstance), .step_per_instance = true,  .instance_step_rate = 1u }
        };
        X3dVertexAttr attrs[5] = {
            { 0u, 0u, (uint32_t)offsetof(TowerVert, pos),                 X3D_VERT_FMT_FLOAT32X3 },
            { 1u, 0u, (uint32_t)offsetof(TowerVert, nrm),                 X3D_VERT_FMT_FLOAT32X3 },
            { 2u, 0u, (uint32_t)offsetof(TowerVert, uv),                  X3D_VERT_FMT_FLOAT32X2 },
            { 3u, 1u, (uint32_t)offsetof(TowerInstance, xz_width_height), X3D_VERT_FMT_FLOAT32X4 },
            { 4u, 1u, (uint32_t)offsetof(TowerInstance, color_phase),     X3D_VERT_FMT_FLOAT32X4 }
        };

        X3dRenderPipelineDesc crp;
        memset(&crp, 0, sizeof(crp));
        crp.vertex_shader        = city_vs;
        crp.fragment_shader      = city_fs;
        crp.vertex_buffer_count  = 2u;
        crp.vertex_buffers       = vbls;
        crp.vertex_attr_count    = 5u;
        crp.vertex_attrs         = attrs;
        crp.topology             = X3D_TOPO_TRIANGLE_LIST;
        crp.cull_mode            = X3D_CULL_BACK;
        crp.front_face           = X3D_FRONT_CCW;
        crp.depth_stencil_format = depth_fmt;
        crp.depth_test_enable    = true;
        crp.depth_write_enable   = true;
        crp.depth_compare        = X3D_CMP_LESS;
        crp.sample_count         = samples;
        crp.color_target_count   = 1u;
        crp.color_targets        = &cts;
        if (dev->ops->create_render_pipeline(dev, &crp, &city_pipe) != X3D_OK) goto cleanup;
    }

    /* Build Stepped Architectural Tower Mesh + 4,096 Per-Instance Records */
    {
        TowerVert tverts[TOWER_VERTS];
        uint16_t tidx[TOWER_INDICES];
        uint32_t vc = 0u, ic = 0u;
        append_box_part(tverts, tidx, &vc, &ic, 0.45f, 0.00f, 0.78f);
        append_box_part(tverts, tidx, &vc, &ic, 0.30f, 0.78f, 1.00f);

        TowerInstance *instances = (TowerInstance *)malloc(sizeof(TowerInstance) * CITY_INSTANCES);
        if (!instances) goto cleanup;
        populate_city_instances(instances);

        CityUbo zubo;
        memset(&zubo, 0, sizeof(zubo));
        X3dStatus s0 = dev->ops->create_buffer(dev, sizeof(tverts), X3D_BUF_VERTEX, tverts, &mesh_vbo);
        X3dStatus s1 = dev->ops->create_buffer(dev, sizeof(tidx), X3D_BUF_INDEX, tidx, &mesh_ibo);
        X3dStatus s2 = dev->ops->create_buffer(dev, sizeof(TowerInstance) * CITY_INSTANCES,
                                               X3D_BUF_VERTEX, instances, &inst_vbo);
        X3dStatus s3 = dev->ops->create_buffer(dev, sizeof(zubo), X3D_BUF_UNIFORM, &zubo, &city_ubo);
        free(instances);
        if (s0 != X3D_OK || s1 != X3D_OK || s2 != X3D_OK || s3 != X3D_OK) goto cleanup;
    }

    while (x3d_plat_poll_events(&plat)) {
        if (plat.resized && (plat.width != rt_w || plat.height != rt_h)) {
            if (msaa_rt)    { dev->ops->destroy_texture(dev, msaa_rt);    msaa_rt = NULL; }
            if (resolve_rt) { dev->ops->destroy_texture(dev, resolve_rt); resolve_rt = NULL; }
            if (depth_rt)   { dev->ops->destroy_texture(dev, depth_rt);   depth_rt = NULL; }
            rt_w = plat.width;
            rt_h = plat.height;
            X3dTextureDesc cd = {
                .dim = X3D_TEX_DIM_RHI_2D, .format = color_fmt,
                .width = rt_w, .height = rt_h, .depth_or_array_layers = 1u,
                .mip_level_count = 1u, .sample_count = 1u,
                .usage = X3D_TEX_RENDER_ATTACHMENT | X3D_TEX_COPY_SRC |
                         (caps.supports_iosurface && color_fmt == X3D_FMT_BGRA8_UNORM ? X3D_TEX_SHAREABLE_SURFACE : 0u)
            };
            if (dev->ops->create_texture(dev, &cd, &resolve_rt) != X3D_OK) goto cleanup;
            if (samples > 1u) {
                X3dTextureDesc md = cd;
                md.sample_count = samples;
                md.usage = X3D_TEX_RENDER_ATTACHMENT;
                if (dev->ops->create_texture(dev, &md, &msaa_rt) != X3D_OK) goto cleanup;
            }
            X3dTextureDesc dd = {
                .dim = X3D_TEX_DIM_RHI_2D, .format = depth_fmt,
                .width = rt_w, .height = rt_h, .depth_or_array_layers = 1u,
                .mip_level_count = 1u, .sample_count = samples, .usage = X3D_TEX_RENDER_ATTACHMENT
            };
            if (dev->ops->create_texture(dev, &dd, &depth_rt) != X3D_OK) goto cleanup;
        }

        size_t need = (size_t)rt_w * (size_t)rt_h * 4u;
        if (need > readback_cap) {
            uint8_t *nb = (uint8_t *)realloc(readback_rgba, need);
            if (!nb) goto cleanup;
            readback_rgba = nb;
            readback_cap = need;
        }

        float t = (float)plat.time_sec;
        X3dVec3 target = x3d_vec3(0.0f, 5.2f, 0.0f);
        X3dVec3 eye    = x3d_plat_orbit_eye(&plat, target);

        float proj[16], view[16];
        CityUbo ubo_data;
        x3d_mat4_perspective_zo(proj, 46.0f * (X3D_PI / 180.0f),
                                (float)rt_w / (float)rt_h, 0.4f, 160.0f);
        x3d_mat4_look_at(view, eye, target, x3d_vec3(0.0f, 1.0f, 0.0f));
        x3d_mat4_mul(ubo_data.vp, proj, view);
        ubo_data.eye_time[0] = eye.x;
        ubo_data.eye_time[1] = eye.y;
        ubo_data.eye_time[2] = eye.z;
        ubo_data.eye_time[3] = t;
        ubo_data.sun_fog[0]  = -0.62f;
        ubo_data.sun_fog[1]  =  0.48f;
        ubo_data.sun_fog[2]  = -0.58f;
        ubo_data.sun_fog[3]  =  0.017f;
        dev->ops->write_buffer(dev, city_ubo, 0u, &ubo_data, sizeof(ubo_data));

        X3dColorAttachment ca;
        memset(&ca, 0, sizeof(ca));
        ca.texture        = msaa_rt ? msaa_rt : resolve_rt;
        ca.resolve_target = msaa_rt ? resolve_rt : NULL;
        ca.load_op        = X3D_LOAD_CLEAR;
        ca.store_op       = msaa_rt ? X3D_STORE_DISCARD : X3D_STORE_STORE;
        ca.clear_color[0] = 0.08f;
        ca.clear_color[1] = 0.10f;
        ca.clear_color[2] = 0.18f;
        ca.clear_color[3] = 1.0f;

        X3dDepthStencilAttachment dsa;
        memset(&dsa, 0, sizeof(dsa));
        dsa.texture        = depth_rt;
        dsa.depth_load_op  = X3D_LOAD_CLEAR;
        dsa.depth_store_op = X3D_STORE_DISCARD;
        dsa.clear_depth    = 1.0f;

        X3dRenderPassDesc pass = {
            .color_attachment_count = 1u, .color_attachments = &ca,
            .depth_stencil_attachment = &dsa, .occlusion_query_set = NULL
        };

        X3dBufferBinding bb = {
            .group = 0u, .binding = 0u, .buffer = city_ubo,
            .offset = 0u, .size = sizeof(ubo_data)
        };
        X3dResourceBindings rb;
        memset(&rb, 0, sizeof(rb));
        rb.buffer_count = 1u;
        rb.buffers      = &bb;

        dev->ops->begin_commands(dev);
        dev->ops->begin_render_pass(dev, &pass);
        dev->ops->set_viewport(dev, 0.0f, 0.0f, (float)rt_w, (float)rt_h, 0.0f, 1.0f);
        dev->ops->set_scissor(dev, 0, 0, rt_w, rt_h);

        /* Draw Twilight Sky Gradient Background */
        dev->ops->set_render_pipeline(dev, sky_pipe);
        dev->ops->draw(dev, 3u, 1u, 0u, 0u);

        /* Draw All 4,096 Animated Architectural Towers in ONE Instanced Draw Call */
        dev->ops->set_render_pipeline(dev, city_pipe);
        dev->ops->set_vertex_buffer(dev, 0u, mesh_vbo, 0u);
        dev->ops->set_vertex_buffer(dev, 1u, inst_vbo, 0u);
        dev->ops->set_index_buffer(dev, mesh_ibo, 0u, X3D_INDEX_UINT16);
        dev->ops->set_render_resources(dev, &rb);
        dev->ops->draw_indexed(dev, TOWER_INDICES, CITY_INSTANCES, 0u, 0, 0u);

        dev->ops->end_render_pass(dev);
        dev->ops->submit_commands(dev, true);

        if (!x3d_plat_present_rhi_texture(&plat, dev, resolve_rt, color_fmt,
                                          rt_w, rt_h, readback_rgba)) {
            goto cleanup;
        }
        x3d_plat_end_frame(&plat);
    }

    if (plat.headless || pcfg.dump_path) {
        if (!x3d_plat_readback_rhi_rgba8(dev, resolve_rt, color_fmt, rt_w, rt_h, readback_rgba)) {
            goto cleanup;
        }
        if (pcfg.dump_path &&
            !x3d_plat_dump_rgba8(pcfg.dump_path, readback_rgba, rt_w, rt_h, rt_w * 4u, false)) {
            goto cleanup;
        }
        if (plat.headless &&
            !x3d_plat_verify_frame_rgba8(readback_rgba, rt_w, rt_h, "x3d_ex_instanced_city")) {
            goto cleanup;
        }
    }
    exit_code = 0;

cleanup:
    free(readback_rgba);
    if (city_ubo)   dev->ops->destroy_buffer(dev, city_ubo);
    if (inst_vbo)   dev->ops->destroy_buffer(dev, inst_vbo);
    if (mesh_ibo)   dev->ops->destroy_buffer(dev, mesh_ibo);
    if (mesh_vbo)   dev->ops->destroy_buffer(dev, mesh_vbo);
    if (city_pipe)  dev->ops->destroy_render_pipeline(dev, city_pipe);
    if (sky_pipe)   dev->ops->destroy_render_pipeline(dev, sky_pipe);
    if (city_fs)    dev->ops->destroy_shader(dev, city_fs);
    if (city_vs)    dev->ops->destroy_shader(dev, city_vs);
    if (sky_fs)     dev->ops->destroy_shader(dev, sky_fs);
    if (sky_vs)     dev->ops->destroy_shader(dev, sky_vs);
    if (depth_rt)   dev->ops->destroy_texture(dev, depth_rt);
    if (msaa_rt)    dev->ops->destroy_texture(dev, msaa_rt);
    if (resolve_rt) dev->ops->destroy_texture(dev, resolve_rt);
    x3d_device_destroy(dev);
    x3d_plat_shutdown(&plat);
    if (!x3d_plat_verify_no_leaks(&tracker, "x3d_ex_instanced_city")) {
        return 1;
    }
    return exit_code;
}
