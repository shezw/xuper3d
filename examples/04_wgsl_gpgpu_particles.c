/* xuper3d | Example 04: Direct RHI WGSL @compute GPGPU 16,384-Particle Vortex Galaxy | 2026-12-31
 * Simulates 16,384 particles directly on the GPU via a WGSL @compute @workgroup_size(64) shader
 * under a 3D curl-swirl + triple orbiting attractor velocity field, then renders them directly
 * from the GPU storage buffer as additive-blended velocity-colored 3D camera-facing billboards
 * with zero CPU particle readback.
 * @link: https://github.com/shezw/xuper3d | @author: shezw | @email: hello@shezw.com */

#include "platform.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    PARTICLE_COUNT = 16384,
    WORKGROUP_SIZE = 64,
    WORKGROUP_CNT  = PARTICLE_COUNT / WORKGROUP_SIZE
};

typedef struct {
    float pos[4]; /* xyz = 3D position, w = billboard radius */
    float vel[4]; /* xyz = 3D velocity, w = speed magnitude  */
} GpuParticle;

typedef struct {
    float params[4]; /* x = dt, y = time, z = damping, w = curl_strength */
    float attr0[4];  /* xyz = attractor 0 pos, w = mass */
    float attr1[4];  /* xyz = attractor 1 pos, w = mass */
    float attr2[4];  /* xyz = attractor 2 pos, w = mass */
} SimUbo;

typedef struct {
    float vp[16];
    float cam_right[4];
    float cam_up[4];
} RenderUbo;

static const char *const k_particles_compute_wgsl =
    "struct Particle {\n"
    "    pos: vec4<f32>,\n"
    "    vel: vec4<f32>,\n"
    "};\n"
    "struct SimUbo {\n"
    "    params: vec4<f32>,\n"
    "    attr0:  vec4<f32>,\n"
    "    attr1:  vec4<f32>,\n"
    "    attr2:  vec4<f32>,\n"
    "};\n"
    "@group(0) @binding(0) var<uniform> u_sim: SimUbo;\n"
    "@group(0) @binding(1) var<storage, read_write> particles: array<Particle>;\n"
    "\n"
    "fn attractor_acc(p: vec3<f32>, a: vec4<f32>) -> vec3<f32> {\n"
    "    let d   = a.xyz - p;\n"
    "    let d2  = dot(d, d) + 0.18;\n"
    "    let inv = inverseSqrt(d2);\n"
    "    let sw  = cross(vec3<f32>(0.0, 1.0, 0.0), d) * (inv * inv * 0.65);\n"
    "    return d * (a.w * inv * inv * inv) + sw;\n"
    "}\n"
    "\n"
    "fn curl_field(p: vec3<f32>, t: f32) -> vec3<f32> {\n"
    "    let cx = sin(p.y * 1.35 + t * 0.9) - cos(p.z * 1.25 - t * 0.7);\n"
    "    let cy = sin(p.z * 1.35 + t * 0.8) - cos(p.x * 1.25 + t * 0.6);\n"
    "    let cz = sin(p.x * 1.35 - t * 0.7) - cos(p.y * 1.25 + t * 0.9);\n"
    "    return vec3<f32>(cx, cy, cz);\n"
    "}\n"
    "\n"
    "@compute @workgroup_size(64)\n"
    "fn cs_main(@builtin(global_invocation_id) gid: vec3<u32>) {\n"
    "    let idx = gid.x;\n"
    "    if (idx >= arrayLength(&particles)) {\n"
    "        return;\n"
    "    }\n"
    "    var pt   = particles[idx];\n"
    "    let dt   = u_sim.params.x;\n"
    "    let time = u_sim.params.y;\n"
    "    let damp = u_sim.params.z;\n"
    "    let cstr = u_sim.params.w;\n"
    "\n"
    "    var p = pt.pos.xyz;\n"
    "    var v = pt.vel.xyz;\n"
    "\n"
    "    var acc = attractor_acc(p, u_sim.attr0) +\n"
    "              attractor_acc(p, u_sim.attr1) +\n"
    "              attractor_acc(p, u_sim.attr2) +\n"
    "              curl_field(p, time) * cstr;\n"
    "\n"
    "    /* Soft spherical confinement keeps vortex ribbons dense inside view volume */\n"
    "    let r2 = dot(p, p);\n"
    "    if (r2 > 9.0) {\n"
    "        acc -= p * ((r2 - 9.0) * 0.55);\n"
    "    }\n"
    "\n"
    "    v = (v + acc * dt) * damp;\n"
    "    let spd = length(v);\n"
    "    if (spd > 6.5) {\n"
    "        v = v * (6.5 / spd);\n"
    "    }\n"
    "    p += v * dt;\n"
    "\n"
    "    pt.pos = vec4<f32>(p, pt.pos.w);\n"
    "    pt.vel = vec4<f32>(v, length(v));\n"
    "    particles[idx] = pt;\n"
    "}\n";

static const char *const k_particles_render_wgsl =
    "struct Particle {\n"
    "    pos: vec4<f32>,\n"
    "    vel: vec4<f32>,\n"
    "};\n"
    "struct RenderUbo {\n"
    "    vp:        mat4x4<f32>,\n"
    "    cam_right: vec4<f32>,\n"
    "    cam_up:    vec4<f32>,\n"
    "};\n"
    "@group(0) @binding(0) var<uniform> u_cam: RenderUbo;\n"
    "@group(0) @binding(1) var<storage, read> particles: array<Particle>;\n"
    "\n"
    "struct VsOut {\n"
    "    @builtin(position) clip: vec4<f32>,\n"
    "    @location(0) uv:         vec2<f32>,\n"
    "    @location(1) color:      vec3<f32>,\n"
    "};\n"
    "\n"
    "@vertex\n"
    "fn vs_main(@location(0) corner: vec2<f32>,\n"
    "           @builtin(instance_index) iid: u32) -> VsOut {\n"
    "    var out: VsOut;\n"
    "    let pt   = particles[iid];\n"
    "    let rad  = pt.pos.w;\n"
    "    let wpos = pt.pos.xyz +\n"
    "               (u_cam.cam_right.xyz * corner.x + u_cam.cam_up.xyz * corner.y) * rad;\n"
    "    out.clip = u_cam.vp * vec4<f32>(wpos, 1.0);\n"
    "    out.uv   = corner;\n"
    "\n"
    "    let spd  = clamp((pt.vel.w - 0.95) * 0.42 + sin(pt.pos.y * 1.3 + pt.pos.x * 0.7) * 0.18, 0.0, 1.0);\n"
    "    let slow = vec3<f32>(0.08, 0.56, 1.00);\n"
    "    let mid  = vec3<f32>(0.88, 0.20, 0.76);\n"
    "    let fast = vec3<f32>(1.00, 0.84, 0.28);\n"
    "    var c    = mix(slow, mid, smoothstep(0.0, 0.52, spd));\n"
    "    c        = mix(c, fast, smoothstep(0.48, 1.0, spd));\n"
    "    out.color = c;\n"
    "    return out;\n"
    "}\n"
    "\n"
    "@fragment\n"
    "fn fs_main(in: VsOut) -> @location(0) vec4<f32> {\n"
    "    let r2 = dot(in.uv, in.uv);\n"
    "    if (r2 > 1.0) {\n"
    "        discard;\n"
    "    }\n"
    "    let halo = exp(-4.4 * r2);\n"
    "    let core = exp(-16.0 * r2);\n"
    "    let col  = in.color * (halo * 0.28) + vec3<f32>(1.0, 0.96, 0.88) * (core * 0.24);\n"
    "    return vec4<f32>(col, halo);\n"
    "}\n";

static uint32_t rng_step(uint32_t *s)
{
    *s = (*s * 1664525u) + 1013904223u;
    return *s;
}

static float rng_f01(uint32_t *s)
{
    return (float)(rng_step(s) >> 8u) * (1.0f / 16777216.0f);
}

static void init_particles(GpuParticle *pts)
{
    uint32_t rng = 0x50415254u;
    for (uint32_t i = 0u; i < PARTICLE_COUNT; ++i) {
        uint32_t ring = i % 3u;
        float u = (float)i / (float)PARTICLE_COUNT;
        float theta = u * 2.0f * X3D_PI * 11.0f;
        float phi   = rng_f01(&rng) * 2.0f * X3D_PI;
        float tube  = 0.16f + 0.38f * sqrtf(rng_f01(&rng));
        float major = 1.65f + 0.35f * (float)ring;

        float x0 = (major + tube * cosf(phi)) * cosf(theta);
        float y0 = tube * sinf(phi) * 1.1f;
        float z0 = (major + tube * cosf(phi)) * sinf(theta);

        /* Tilt each of the 3 plasma streams along a distinct orbital plane */
        float tilt = (float)ring * (X3D_PI / 3.2f) - 0.45f;
        float ct = cosf(tilt), st = sinf(tilt);
        float px = x0;
        float py = y0 * ct - z0 * st;
        float pz = y0 * st + z0 * ct;

        float speed_scale = 0.85f + 1.85f * rng_f01(&rng);
        float vx0 = -sinf(theta) * speed_scale;
        float vy0 =  cosf(theta * 3.0f) * 0.45f * speed_scale;
        float vz0 =  cosf(theta) * speed_scale;
        float vx  = vx0;
        float vy  = vy0 * ct - vz0 * st;
        float vz  = vy0 * st + vz0 * ct;

        pts[i].pos[0] = px;
        pts[i].pos[1] = py;
        pts[i].pos[2] = pz;
        pts[i].pos[3] = 0.024f + rng_f01(&rng) * 0.026f;
        pts[i].vel[0] = vx;
        pts[i].vel[1] = vy;
        pts[i].vel[2] = vz;
        pts[i].vel[3] = sqrtf(vx * vx + vy * vy + vz * vz);
    }
}

int main(int argc, char **argv)
{
    X3dPlatConfig pcfg;
    x3d_plat_config_init(&pcfg, "xuper3d 04 - WGSL @compute GPGPU 16,384-Particle Vortex");
    if (!x3d_plat_parse_args(&pcfg, argc, argv)) return 1;

    X3dPlatMemTracker tracker;
    X3dAllocator alloc = x3d_plat_init_mem_tracker(&tracker);

    X3dPlatform plat;
    if (!x3d_plat_init(&plat, &pcfg)) return 1;
    plat.orbit_yaw       = 0.48f;
    plat.orbit_pitch     = 0.36f;
    plat.camera_distance = 5.4f;
    plat.min_distance    = 2.0f;
    plat.max_distance    = 18.0f;

    X3dDeviceConfig dcfg;
    memset(&dcfg, 0, sizeof(dcfg));
    dcfg.preferred_backend = pcfg.preferred_backend;
    dcfg.allocator         = alloc;
    dcfg.enable_validation = true;

    X3dDevice *dev = NULL;
    if (x3d_device_create(&dcfg, &dev) != X3D_OK || !dev) {
        fprintf(stderr, "[04_wgsl_gpgpu_particles] Failed to create X3dDevice\n");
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
    if (!caps.supports_compute) {
        printf("[SKIP] Backend %s (%s) does not support compute shaders\n",
               x3d_plat_backend_name(caps.backend), caps.renderer_name);
        x3d_device_destroy(dev);
        x3d_plat_shutdown(&plat);
        return x3d_plat_verify_no_leaks(&tracker, "x3d_ex_gpgpu_particles") ? 0 : 1;
    }
    x3d_plat_set_backend_label(&plat, caps.backend, caps.renderer_name);

    int exit_code = 1;
    X3dTexture *color_rt = NULL;
    X3dTextureFormat color_fmt = X3D_FMT_RGBA8_UNORM;
    uint32_t rt_w = plat.width, rt_h = plat.height;

    X3dShader *cs = NULL, *vs = NULL, *fs = NULL;
    X3dComputePipeline *comp_pipe = NULL;
    X3dRenderPipeline *rend_pipe = NULL;
    X3dBuffer *particle_ssbo = NULL, *quad_vbo = NULL, *sim_ubo = NULL, *cam_ubo = NULL;
    uint8_t *readback_rgba = NULL;
    size_t readback_cap = 0u;

    /* Create 1x Render Target (IOSurface-backed BGRA8 on macOS when supported) */
    {
        X3dTextureDesc cd = {
            .dim = X3D_TEX_DIM_RHI_2D, .format = X3D_FMT_BGRA8_UNORM,
            .width = rt_w, .height = rt_h, .depth_or_array_layers = 1u,
            .mip_level_count = 1u, .sample_count = 1u,
            .usage = X3D_TEX_RENDER_ATTACHMENT | X3D_TEX_COPY_SRC | X3D_TEX_SHAREABLE_SURFACE
        };
        if (!caps.supports_iosurface || dev->ops->create_texture(dev, &cd, &color_rt) != X3D_OK) {
            cd.format = X3D_FMT_RGBA8_UNORM;
            cd.usage  = X3D_TEX_RENDER_ATTACHMENT | X3D_TEX_COPY_SRC;
            if (dev->ops->create_texture(dev, &cd, &color_rt) != X3D_OK) goto cleanup;
        }
        color_fmt = cd.format;
    }

    /* Compile WGSL @compute, @vertex, and @fragment shaders & pipelines */
    {
        X3dCompileOptions copts, vopts, fopts;
        x3d_compile_options_init(&copts, X3D_SHADER_LANG_WGSL, X3D_STAGE_COMPUTE, X3D_TARGET_MSL);
        x3d_compile_options_init(&vopts, X3D_SHADER_LANG_WGSL, X3D_STAGE_VERTEX, X3D_TARGET_MSL);
        x3d_compile_options_init(&fopts, X3D_SHADER_LANG_WGSL, X3D_STAGE_FRAGMENT, X3D_TARGET_MSL);
        copts.entry_point = "cs_main";
        vopts.entry_point = "vs_main";
        fopts.entry_point = "fs_main";

        if (dev->ops->create_shader_from_source(dev, k_particles_compute_wgsl, 0u, &copts, NULL, &cs) != X3D_OK ||
            dev->ops->create_shader_from_source(dev, k_particles_render_wgsl,  0u, &vopts, NULL, &vs) != X3D_OK ||
            dev->ops->create_shader_from_source(dev, k_particles_render_wgsl,  0u, &fopts, NULL, &fs) != X3D_OK) {
            fprintf(stderr, "[04_wgsl_gpgpu_particles] WGSL shader compilation failed\n");
            goto cleanup;
        }

        X3dComputePipelineDesc cpd = { .compute_shader = cs };
        if (dev->ops->create_compute_pipeline(dev, &cpd, &comp_pipe) != X3D_OK) goto cleanup;

        X3dVertexBufferLayout vbl = {
            .array_stride = sizeof(float) * 2u,
            .step_per_instance = false,
            .instance_step_rate = 1u
        };
        X3dVertexAttr va = { 0u, 0u, 0u, X3D_VERT_FMT_FLOAT32X2 };

        /* Additive HDR-like glow blending (SRC = ONE, DST = ONE) */
        X3dColorTargetState cts;
        memset(&cts, 0, sizeof(cts));
        cts.format       = color_fmt;
        cts.blend_enable = true;
        cts.color_src    = X3D_BLEND_ONE;
        cts.color_dst    = X3D_BLEND_ONE;
        cts.color_op     = X3D_BLEND_OP_ADD;
        cts.alpha_src    = X3D_BLEND_ONE;
        cts.alpha_dst    = X3D_BLEND_ONE;
        cts.alpha_op     = X3D_BLEND_OP_ADD;
        cts.write_mask   = 0xFu;

        X3dRenderPipelineDesc rpd;
        memset(&rpd, 0, sizeof(rpd));
        rpd.vertex_shader       = vs;
        rpd.fragment_shader     = fs;
        rpd.vertex_buffer_count = 1u;
        rpd.vertex_buffers      = &vbl;
        rpd.vertex_attr_count   = 1u;
        rpd.vertex_attrs        = &va;
        rpd.topology            = X3D_TOPO_TRIANGLE_LIST;
        rpd.cull_mode           = X3D_CULL_NONE;
        rpd.sample_count        = 1u;
        rpd.color_target_count  = 1u;
        rpd.color_targets       = &cts;
        if (dev->ops->create_render_pipeline(dev, &rpd, &rend_pipe) != X3D_OK) goto cleanup;
    }

    /* Upload 16,384 Particles into GPU Storage Buffer + Billboard Quad VBO + UBOs */
    {
        GpuParticle *init_pts = (GpuParticle *)malloc(sizeof(GpuParticle) * PARTICLE_COUNT);
        if (!init_pts) goto cleanup;
        init_particles(init_pts);

        static const float k_quad[12] = {
            -1.0f, -1.0f,   1.0f, -1.0f,   1.0f,  1.0f,
            -1.0f, -1.0f,   1.0f,  1.0f,  -1.0f,  1.0f
        };
        SimUbo zsim;
        RenderUbo zcam;
        memset(&zsim, 0, sizeof(zsim));
        memset(&zcam, 0, sizeof(zcam));

        X3dStatus s0 = dev->ops->create_buffer(dev, sizeof(GpuParticle) * PARTICLE_COUNT,
                                               X3D_BUF_STORAGE, init_pts, &particle_ssbo);
        X3dStatus s1 = dev->ops->create_buffer(dev, sizeof(k_quad), X3D_BUF_VERTEX, k_quad, &quad_vbo);
        X3dStatus s2 = dev->ops->create_buffer(dev, sizeof(zsim), X3D_BUF_UNIFORM, &zsim, &sim_ubo);
        X3dStatus s3 = dev->ops->create_buffer(dev, sizeof(zcam), X3D_BUF_UNIFORM, &zcam, &cam_ubo);
        free(init_pts);
        if (s0 != X3D_OK || s1 != X3D_OK || s2 != X3D_OK || s3 != X3D_OK) goto cleanup;
    }

    while (x3d_plat_poll_events(&plat)) {
        if (plat.resized && (plat.width != rt_w || plat.height != rt_h)) {
            dev->ops->destroy_texture(dev, color_rt);
            color_rt = NULL;
            rt_w = plat.width;
            rt_h = plat.height;
            X3dTextureDesc cd = {
                .dim = X3D_TEX_DIM_RHI_2D, .format = color_fmt,
                .width = rt_w, .height = rt_h, .depth_or_array_layers = 1u,
                .mip_level_count = 1u, .sample_count = 1u,
                .usage = X3D_TEX_RENDER_ATTACHMENT | X3D_TEX_COPY_SRC |
                         (caps.supports_iosurface && color_fmt == X3D_FMT_BGRA8_UNORM ? X3D_TEX_SHAREABLE_SURFACE : 0u)
            };
            if (dev->ops->create_texture(dev, &cd, &color_rt) != X3D_OK) goto cleanup;
        }

        size_t need = (size_t)rt_w * (size_t)rt_h * 4u;
        if (need > readback_cap) {
            uint8_t *nb = (uint8_t *)realloc(readback_rgba, need);
            if (!nb) goto cleanup;
            readback_rgba = nb;
            readback_cap = need;
        }

        float t  = (float)plat.time_sec;
        float dt = plat.paused ? 0.0f : (float)plat.dt_sec;
        if (dt > 0.033f) dt = 0.033f;

        SimUbo sim_data;
        sim_data.params[0] = dt;
        sim_data.params[1] = t;
        sim_data.params[2] = 0.988f;
        sim_data.params[3] = 1.45f;
        sim_data.attr0[0]  = cosf(t * 0.9f) * 1.85f;
        sim_data.attr0[1]  = sinf(t * 1.3f) * 0.85f;
        sim_data.attr0[2]  = sinf(t * 0.9f) * 1.85f;
        sim_data.attr0[3]  = 3.4f;
        sim_data.attr1[0]  = cosf(t * 0.9f + 2.094f) * 1.85f;
        sim_data.attr1[1]  = cosf(t * 1.1f) * 0.95f;
        sim_data.attr1[2]  = sinf(t * 0.9f + 2.094f) * 1.85f;
        sim_data.attr1[3]  = 3.4f;
        sim_data.attr2[0]  = cosf(t * 0.9f + 4.188f) * 1.85f;
        sim_data.attr2[1]  = -sinf(t * 1.2f) * 0.90f;
        sim_data.attr2[2]  = sinf(t * 0.9f + 4.188f) * 1.85f;
        sim_data.attr2[3]  = 3.4f;
        dev->ops->write_buffer(dev, sim_ubo, 0u, &sim_data, sizeof(sim_data));

        X3dVec3 target = x3d_vec3(0.0f, 0.0f, 0.0f);
        X3dVec3 eye    = x3d_plat_orbit_eye(&plat, target);
        float proj[16], view[16];
        RenderUbo cam_data;
        x3d_mat4_perspective_zo(proj, 48.0f * (X3D_PI / 180.0f),
                                (float)rt_w / (float)rt_h, 0.1f, 60.0f);
        x3d_mat4_look_at(view, eye, target, x3d_vec3(0.0f, 1.0f, 0.0f));
        x3d_mat4_mul(cam_data.vp, proj, view);
        /* Extract camera right (row 0) & camera up (row 1) from column-major view matrix */
        cam_data.cam_right[0] = view[0];
        cam_data.cam_right[1] = view[4];
        cam_data.cam_right[2] = view[8];
        cam_data.cam_right[3] = 0.0f;
        cam_data.cam_up[0]    = view[1];
        cam_data.cam_up[1]    = view[5];
        cam_data.cam_up[2]    = view[9];
        cam_data.cam_up[3]    = 0.0f;
        dev->ops->write_buffer(dev, cam_ubo, 0u, &cam_data, sizeof(cam_data));

        dev->ops->begin_commands(dev);

        /* 1. GPGPU Compute Pass: Integrate 16,384 particles in-place on GPU */
        X3dBufferBinding comp_bufs[2] = {
            { .group = 0u, .binding = 0u, .buffer = sim_ubo,       .size = sizeof(sim_data), .is_storage = false, .read_only = true },
            { .group = 0u, .binding = 1u, .buffer = particle_ssbo, .size = sizeof(GpuParticle) * PARTICLE_COUNT, .is_storage = true, .read_only = false }
        };
        X3dResourceBindings comp_rb;
        memset(&comp_rb, 0, sizeof(comp_rb));
        comp_rb.buffer_count = 2u;
        comp_rb.buffers      = comp_bufs;

        dev->ops->begin_compute_pass(dev);
        dev->ops->set_compute_pipeline(dev, comp_pipe);
        dev->ops->set_compute_resources(dev, &comp_rb);
        dev->ops->dispatch_workgroups(dev, WORKGROUP_CNT, 1u, 1u);
        dev->ops->end_compute_pass(dev);

        /* 2. 3D Render Pass: Draw 16,384 additive glowing billboards directly from SSBO */
        X3dColorAttachment ca;
        memset(&ca, 0, sizeof(ca));
        ca.texture        = color_rt;
        ca.load_op        = X3D_LOAD_CLEAR;
        ca.store_op       = X3D_STORE_STORE;
        ca.clear_color[0] = 0.02f;
        ca.clear_color[1] = 0.03f;
        ca.clear_color[2] = 0.06f;
        ca.clear_color[3] = 1.0f;

        X3dRenderPassDesc rpass = {
            .color_attachment_count = 1u,
            .color_attachments = &ca,
            .depth_stencil_attachment = NULL,
            .occlusion_query_set = NULL
        };

        X3dBufferBinding rend_bufs[2] = {
            { .group = 0u, .binding = 0u, .buffer = cam_ubo,       .size = sizeof(cam_data), .is_storage = false, .read_only = true },
            { .group = 0u, .binding = 1u, .buffer = particle_ssbo, .size = sizeof(GpuParticle) * PARTICLE_COUNT, .is_storage = true, .read_only = true }
        };
        X3dResourceBindings rend_rb;
        memset(&rend_rb, 0, sizeof(rend_rb));
        rend_rb.buffer_count = 2u;
        rend_rb.buffers      = rend_bufs;

        dev->ops->begin_render_pass(dev, &rpass);
        dev->ops->set_render_pipeline(dev, rend_pipe);
        dev->ops->set_viewport(dev, 0.0f, 0.0f, (float)rt_w, (float)rt_h, 0.0f, 1.0f);
        dev->ops->set_scissor(dev, 0, 0, rt_w, rt_h);
        dev->ops->set_vertex_buffer(dev, 0u, quad_vbo, 0u);
        dev->ops->set_render_resources(dev, &rend_rb);
        dev->ops->draw(dev, 6u, PARTICLE_COUNT, 0u, 0u);
        dev->ops->end_render_pass(dev);

        dev->ops->submit_commands(dev, true);

        if (!x3d_plat_present_rhi_texture(&plat, dev, color_rt, color_fmt,
                                          rt_w, rt_h, readback_rgba)) {
            goto cleanup;
        }
        x3d_plat_end_frame(&plat);
    }

    if (plat.headless || pcfg.dump_path) {
        if (!x3d_plat_readback_rhi_rgba8(dev, color_rt, color_fmt, rt_w, rt_h, readback_rgba)) {
            goto cleanup;
        }
        if (pcfg.dump_path &&
            !x3d_plat_dump_rgba8(pcfg.dump_path, readback_rgba, rt_w, rt_h, rt_w * 4u, false)) {
            goto cleanup;
        }
        if (plat.headless &&
            !x3d_plat_verify_frame_rgba8(readback_rgba, rt_w, rt_h, "x3d_ex_gpgpu_particles")) {
            goto cleanup;
        }
    }
    exit_code = 0;

cleanup:
    free(readback_rgba);
    if (cam_ubo)       dev->ops->destroy_buffer(dev, cam_ubo);
    if (sim_ubo)       dev->ops->destroy_buffer(dev, sim_ubo);
    if (quad_vbo)      dev->ops->destroy_buffer(dev, quad_vbo);
    if (particle_ssbo) dev->ops->destroy_buffer(dev, particle_ssbo);
    if (rend_pipe)     dev->ops->destroy_render_pipeline(dev, rend_pipe);
    if (comp_pipe)     dev->ops->destroy_compute_pipeline(dev, comp_pipe);
    if (fs)            dev->ops->destroy_shader(dev, fs);
    if (vs)            dev->ops->destroy_shader(dev, vs);
    if (cs)            dev->ops->destroy_shader(dev, cs);
    if (color_rt)      dev->ops->destroy_texture(dev, color_rt);
    x3d_device_destroy(dev);
    x3d_plat_shutdown(&plat);
    if (!x3d_plat_verify_no_leaks(&tracker, "x3d_ex_gpgpu_particles")) {
        return 1;
    }
    return exit_code;
}
