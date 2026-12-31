/* xuper3d | Example 02: GLES 3.0 Cook-Torrance GGX PBR Gallery + 1024x1024 PCF Shadows | 2026-12-31
 * Pure-C11 stateful x3d_gles (WebGL 2.0 / GLES 3.0): 4x4 metallic-roughness PBR sphere gallery,
 * procedural tangent-space normal-mapped checkerboard floor, real-time 1024x1024 offscreen FBO
 * 9-tap PCF directional shadow mapping, and orbiting directional + dual colored point lights.
 * @link: https://github.com/shezw/xuper3d | @author: shezw | @email: hello@shezw.com */

#include "platform.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    SHADOW_RES  = 1024,
    SPH_SEG_U   = 28,
    SPH_SEG_V   = 20,
    SPH_VERTS   = (SPH_SEG_U + 1) * (SPH_SEG_V + 1),
    SPH_INDICES = SPH_SEG_U * SPH_SEG_V * 6
};

typedef struct {
    float pos[3];
    float nrm[3];
    float tan[3];
    float uv[2];
} PbrVert;

static const char *const k_shadow_vs =
    "#version 300 es\n"
    "layout(location = 0) in vec3 a_pos;\n"
    "uniform mat4 u_light_mvp;\n"
    "out vec4 v_clip;\n"
    "void main() {\n"
    "    vec4 cp = u_light_mvp * vec4(a_pos, 1.0);\n"
    "    v_clip = cp;\n"
    "    gl_Position = cp;\n"
    "}\n";

static const char *const k_shadow_fs =
    "#version 300 es\n"
    "precision highp float;\n"
    "in vec4 v_clip;\n"
    "out vec4 o_depth;\n"
    "void main() {\n"
    "    float d = clamp((v_clip.z / v_clip.w) * 0.5 + 0.5, 0.0, 1.0);\n"
    "    o_depth = vec4(d, d, d, 1.0);\n"
    "}\n";

static const char *const k_pbr_vs =
    "#version 300 es\n"
    "layout(location = 0) in vec3 a_pos;\n"
    "layout(location = 1) in vec3 a_nrm;\n"
    "layout(location = 2) in vec3 a_tan;\n"
    "layout(location = 3) in vec2 a_uv;\n"
    "uniform mat4 u_vp;\n"
    "uniform mat4 u_model;\n"
    "uniform mat4 u_light_vp;\n"
    "out vec3 v_wpos;\n"
    "out vec3 v_wnrm;\n"
    "out vec3 v_wtan;\n"
    "out vec2 v_uv;\n"
    "out vec4 v_lclip;\n"
    "void main() {\n"
    "    vec4 wp = u_model * vec4(a_pos, 1.0);\n"
    "    mat3 m3 = mat3(u_model);\n"
    "    v_wpos  = wp.xyz;\n"
    "    v_wnrm  = normalize(m3 * a_nrm);\n"
    "    v_wtan  = normalize(m3 * a_tan);\n"
    "    v_uv    = a_uv;\n"
    "    v_lclip = u_light_vp * wp;\n"
    "    gl_Position = u_vp * wp;\n"
    "}\n";

static const char *const k_pbr_fs =
    "#version 300 es\n"
    "precision highp float;\n"
    "in vec3 v_wpos;\n"
    "in vec3 v_wnrm;\n"
    "in vec3 v_wtan;\n"
    "in vec2 v_uv;\n"
    "in vec4 v_lclip;\n"
    "\n"
    "uniform vec4 u_mat;       /* rgb = albedo, w = use_floor_textures */\n"
    "uniform vec4 u_pbr;       /* x = metallic, y = roughness, z = ao */\n"
    "uniform vec3 u_eye;\n"
    "uniform vec3 u_sun_dir;\n"
    "uniform vec3 u_pt_pos0;\n"
    "uniform vec3 u_pt_col0;\n"
    "uniform vec3 u_pt_pos1;\n"
    "uniform vec3 u_pt_col1;\n"
    "\n"
    "uniform sampler2D u_shadow_map;\n"
    "uniform sampler2D u_floor_albedo;\n"
    "uniform sampler2D u_floor_normal;\n"
    "\n"
    "out vec4 o_color;\n"
    "\n"
    "const float PI = 3.14159265359;\n"
    "\n"
    "float dist_ggx(vec3 N, vec3 H, float rough) {\n"
    "    float a  = rough * rough;\n"
    "    float a2 = a * a;\n"
    "    float nh = max(dot(N, H), 0.0);\n"
    "    float d  = (nh * nh) * (a2 - 1.0) + 1.0;\n"
    "    return a2 / max(PI * d * d, 0.0001);\n"
    "}\n"
    "\n"
    "float geom_schlick_ggx(float nv, float rough) {\n"
    "    float r = rough + 1.0;\n"
    "    float k = (r * r) / 8.0;\n"
    "    return nv / max(nv * (1.0 - k) + k, 0.0001);\n"
    "}\n"
    "\n"
    "float geom_smith(vec3 N, vec3 V, vec3 L, float rough) {\n"
    "    return geom_schlick_ggx(max(dot(N, V), 0.0), rough) *\n"
    "           geom_schlick_ggx(max(dot(N, L), 0.0), rough);\n"
    "}\n"
    "\n"
    "vec3 fresnel_schlick(float cos_theta, vec3 F0) {\n"
    "    return F0 + (1.0 - F0) * pow(clamp(1.0 - cos_theta, 0.0, 1.0), 5.0);\n"
    "}\n"
    "\n"
    "vec3 eval_brdf(vec3 N, vec3 V, vec3 L, vec3 radiance, vec3 albedo, float metallic, float rough) {\n"
    "    vec3 H   = normalize(V + L);\n"
    "    vec3 F0  = mix(vec3(0.04), albedo, metallic);\n"
    "    float D  = dist_ggx(N, H, rough);\n"
    "    float G  = geom_smith(N, V, L, rough);\n"
    "    vec3  F  = fresnel_schlick(max(dot(H, V), 0.0), F0);\n"
    "    vec3  spec = (D * G * F) / max(4.0 * max(dot(N, V), 0.0) * max(dot(N, L), 0.0), 0.001);\n"
    "    vec3  kD   = (vec3(1.0) - F) * (1.0 - metallic);\n"
    "    float ndl  = max(dot(N, L), 0.0);\n"
    "    return (kD * albedo / PI + spec) * radiance * ndl;\n"
    "}\n"
    "\n"
    "float sample_pcf_shadow(vec4 lclip, vec3 N, vec3 L) {\n"
    "    vec3 proj = lclip.xyz / max(lclip.w, 0.0001);\n"
    "    vec2 uv   = proj.xy * 0.5 + 0.5;\n"
    "    float cur = proj.z * 0.5 + 0.5;\n"
    "    if (uv.x <= 0.002 || uv.x >= 0.998 || uv.y <= 0.002 || uv.y >= 0.998 || cur > 1.0) {\n"
    "        return 1.0;\n"
    "    }\n"
    "    float bias = max(0.0045 * (1.0 - dot(N, L)), 0.0018);\n"
    "    vec2 texel = vec2(1.0 / 1024.0);\n"
    "    float lit = 0.0;\n"
    "    for (int dy = -1; dy <= 1; ++dy) {\n"
    "        for (int dx = -1; dx <= 1; ++dx) {\n"
    "            float sd = texture(u_shadow_map, uv + vec2(float(dx), float(dy)) * texel).r;\n"
    "            lit += (cur - bias <= sd) ? 1.0 : 0.0;\n"
    "        }\n"
    "    }\n"
    "    return lit / 9.0;\n"
    "}\n"
    "\n"
    "void main() {\n"
    "    vec3 N = normalize(v_wnrm);\n"
    "    vec3 albedo   = u_mat.rgb;\n"
    "    float metallic = u_pbr.x;\n"
    "    float rough    = clamp(u_pbr.y, 0.06, 0.98);\n"
    "\n"
    "    if (u_mat.w > 0.5) {\n"
    "        albedo = texture(u_floor_albedo, v_uv).rgb;\n"
    "        vec3 tn = texture(u_floor_normal, v_uv).xyz * 2.0 - 1.0;\n"
    "        vec3 T  = normalize(v_wtan - N * dot(v_wtan, N));\n"
    "        vec3 B  = cross(N, T);\n"
    "        N       = normalize(T * tn.x + B * tn.y + N * tn.z);\n"
    "    }\n"
    "\n"
    "    vec3 V   = normalize(u_eye - v_wpos);\n"
    "    vec3 L_s = normalize(u_sun_dir);\n"
    "    float sh = sample_pcf_shadow(v_lclip, N, L_s);\n"
    "\n"
    "    vec3 Lo = eval_brdf(N, V, L_s, vec3(3.4, 3.15, 2.85) * sh, albedo, metallic, rough);\n"
    "\n"
    "    vec3 d0 = u_pt_pos0 - v_wpos;\n"
    "    float att0 = 1.0 / (1.0 + 0.14 * dot(d0, d0));\n"
    "    Lo += eval_brdf(N, V, normalize(d0), u_pt_col0 * att0, albedo, metallic, rough);\n"
    "\n"
    "    vec3 d1 = u_pt_pos1 - v_wpos;\n"
    "    float att1 = 1.0 / (1.0 + 0.14 * dot(d1, d1));\n"
    "    Lo += eval_brdf(N, V, normalize(d1), u_pt_col1 * att1, albedo, metallic, rough);\n"
    "\n"
    "    /* Analytical hemisphere + procedural sky reflection IBL approximation */\n"
    "    vec3 F0 = mix(vec3(0.04), albedo, metallic);\n"
    "    vec3 R  = reflect(-V, N);\n"
    "    vec3 sky_env = mix(vec3(0.07, 0.08, 0.11), vec3(0.32, 0.45, 0.68), clamp(R.y * 0.5 + 0.5, 0.0, 1.0));\n"
    "    float horizon = exp(-abs(R.y) * 5.0);\n"
    "    sky_env += vec3(0.35, 0.25, 0.16) * horizon;\n"
    "    vec3 F_env = fresnel_schlick(max(dot(N, V), 0.0), F0);\n"
    "    vec3 env_spec = sky_env * F_env * (1.0 - rough * 0.72);\n"
    "    vec3 env_diff = mix(vec3(0.06, 0.07, 0.09), vec3(0.16, 0.20, 0.28), N.y * 0.5 + 0.5) *\n"
    "                    albedo * (1.0 - metallic);\n"
    "\n"
    "    vec3 hdr = (env_diff + env_spec) * u_pbr.z + Lo;\n"
    "    /* ACES Filmic tone mapping + sRGB gamma */\n"
    "    vec3 mapped = (hdr * (2.51 * hdr + 0.03)) / (hdr * (2.43 * hdr + 0.59) + 0.14);\n"
    "    o_color = vec4(pow(clamp(mapped, 0.0, 1.0), vec3(1.0 / 2.2)), 1.0);\n"
    "}\n";

static void generate_uv_sphere(PbrVert *verts, uint16_t *indices)
{
    uint32_t vi = 0u;
    for (uint32_t iv = 0u; iv <= SPH_SEG_V; ++iv) {
        float v = (float)iv / (float)SPH_SEG_V;
        float phi = v * X3D_PI;
        float sp = sinf(phi), cp = cosf(phi);
        for (uint32_t iu = 0u; iu <= SPH_SEG_U; ++iu) {
            float u = (float)iu / (float)SPH_SEG_U;
            float theta = u * 2.0f * X3D_PI;
            float st = sinf(theta), ct = cosf(theta);

            float nx = sp * ct;
            float ny = cp;
            float nz = sp * st;

            verts[vi].pos[0] = nx;
            verts[vi].pos[1] = ny;
            verts[vi].pos[2] = nz;
            verts[vi].nrm[0] = nx;
            verts[vi].nrm[1] = ny;
            verts[vi].nrm[2] = nz;
            verts[vi].tan[0] = -st;
            verts[vi].tan[1] = 0.0f;
            verts[vi].tan[2] = ct;
            verts[vi].uv[0]  = u;
            verts[vi].uv[1]  = v;
            vi++;
        }
    }

    uint32_t ii = 0u;
    uint32_t stride = SPH_SEG_U + 1u;
    for (uint32_t iv = 0u; iv < SPH_SEG_V; ++iv) {
        for (uint32_t iu = 0u; iu < SPH_SEG_U; ++iu) {
            uint16_t a = (uint16_t)(iv * stride + iu);
            uint16_t b = (uint16_t)(a + 1u);
            uint16_t c = (uint16_t)((iv + 1u) * stride + iu);
            uint16_t d = (uint16_t)(c + 1u);
            /* Outward CCW winding */
            indices[ii++] = a;
            indices[ii++] = b;
            indices[ii++] = c;
            indices[ii++] = b;
            indices[ii++] = d;
            indices[ii++] = c;
        }
    }
}

static void generate_floor_textures(uint8_t *albedo_px, uint8_t *normal_px, uint32_t sz)
{
    for (uint32_t y = 0u; y < sz; ++y) {
        for (uint32_t x = 0u; x < sz; ++x) {
            uint32_t tx = x / 32u;
            uint32_t ty = y / 32u;
            int lx = (int)(x & 31u);
            int ly = (int)(y & 31u);
            bool light_tile = ((tx ^ ty) & 1u) == 0u;

            float wave = sinf((float)x * 0.25f) * cosf((float)y * 0.25f) * 6.0f;
            uint8_t base_r = (uint8_t)(light_tile ? (196.0f + wave) : (58.0f + wave * 0.5f));
            uint8_t base_g = (uint8_t)(light_tile ? (192.0f + wave) : (62.0f + wave * 0.5f));
            uint8_t base_b = (uint8_t)(light_tile ? (184.0f + wave) : (72.0f + wave * 0.5f));

            /* Tangent-space normal map: beveled tile grout seams + subtle brushed ripple */
            float nx = 0.0f;
            float ny = 0.0f;
            if (lx < 3)       nx = -0.65f * (float)(3 - lx) / 3.0f;
            else if (lx > 28) nx =  0.65f * (float)(lx - 28) / 3.0f;
            if (ly < 3)       ny = -0.65f * (float)(3 - ly) / 3.0f;
            else if (ly > 28) ny =  0.65f * (float)(ly - 28) / 3.0f;

            nx += 0.08f * cosf((float)x * 0.3927f);
            ny += 0.08f * sinf((float)y * 0.3927f);
            float nz = 1.0f;
            float inv = 1.0f / sqrtf(nx * nx + ny * ny + nz * nz);
            nx *= inv; ny *= inv; nz *= inv;

            bool grout = (lx == 0 || lx == 31 || ly == 0 || ly == 31);
            uint8_t *ap = &albedo_px[(y * sz + x) * 4u];
            ap[0] = grout ? 34u : base_r;
            ap[1] = grout ? 36u : base_g;
            ap[2] = grout ? 40u : base_b;
            ap[3] = 255u;

            uint8_t *np = &normal_px[(y * sz + x) * 4u];
            np[0] = (uint8_t)((nx * 0.5f + 0.5f) * 255.0f);
            np[1] = (uint8_t)((ny * 0.5f + 0.5f) * 255.0f);
            np[2] = (uint8_t)((nz * 0.5f + 0.5f) * 255.0f);
            np[3] = 255u;
        }
    }
}

int main(int argc, char **argv)
{
    X3dPlatConfig pcfg;
    x3d_plat_config_init(&pcfg, "xuper3d 02 - GLES 3.0 PBR Gallery & 1024x1024 PCF Shadows");
    if (!x3d_plat_parse_args(&pcfg, argc, argv)) return 1;

    X3dPlatMemTracker tracker;
    X3dAllocator alloc = x3d_plat_init_mem_tracker(&tracker);

    X3dPlatform plat;
    if (!x3d_plat_init(&plat, &pcfg)) return 1;
    plat.orbit_yaw       = 0.58f;
    plat.orbit_pitch     = 0.48f;
    plat.camera_distance = 8.4f;
    plat.min_distance    = 3.0f;
    plat.max_distance    = 24.0f;

    X3dGlConfig gcfg;
    x3d_gl_config_init(&gcfg, true, plat.width, plat.height);
    gcfg.allocator               = alloc;
    gcfg.preferred_backend       = pcfg.preferred_backend;
    gcfg.antialias               = true;
    gcfg.preserve_drawing_buffer = true;

    X3dGlContext *gl = NULL;
    if (x3d_gl_context_create(&gcfg, &gl) != X3D_OK || !gl) {
        fprintf(stderr, "[02_pbr_shadow_gallery] Failed to create GLES 3.0 context\n");
        x3d_plat_shutdown(&plat);
        return 1;
    }

    X3dDevice *dev = x3d_gl_get_device(gl);
    X3dDeviceCaps caps;
    dev->ops->get_caps(dev, &caps);
    if (!x3d_plat_check_device_caps(&pcfg, &caps)) {
        x3d_gl_context_destroy(gl);
        x3d_plat_shutdown(&plat);
        return 1;
    }
    x3d_plat_set_backend_label(&plat, caps.backend, caps.renderer_name);

    int exit_code = 1;
    uint8_t *readback_rgba = NULL;
    size_t readback_cap = 0u;

    X3dGLuint prog_shadow = x3d_plat_gl_build_program(gl, k_shadow_vs, k_shadow_fs);
    X3dGLuint prog_pbr    = x3d_plat_gl_build_program(gl, k_pbr_vs, k_pbr_fs);
    if (!prog_shadow || !prog_pbr) goto cleanup;

    /* 1024x1024 Shadow FBO (RGBA16F depth target + DEPTH_COMPONENT24 RBO) */
    X3dGLuint shadow_fbo = x3d_gl_create_framebuffer(gl);
    X3dGLuint shadow_tex = x3d_gl_create_texture(gl);
    X3dGLuint shadow_rbo = x3d_gl_create_renderbuffer(gl);

    x3d_gl_bind_texture(gl, GL_TEXTURE_2D, shadow_tex);
    x3d_gl_tex_storage_2d(gl, GL_TEXTURE_2D, 1, GL_RGBA16F, SHADOW_RES, SHADOW_RES);
    x3d_gl_tex_parameteri(gl, GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, (X3dGLint)GL_NEAREST);
    x3d_gl_tex_parameteri(gl, GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, (X3dGLint)GL_NEAREST);
    x3d_gl_tex_parameteri(gl, GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, (X3dGLint)GL_CLAMP_TO_EDGE);
    x3d_gl_tex_parameteri(gl, GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, (X3dGLint)GL_CLAMP_TO_EDGE);
    x3d_gl_bind_texture(gl, GL_TEXTURE_2D, 0u);

    x3d_gl_bind_renderbuffer(gl, GL_RENDERBUFFER, shadow_rbo);
    x3d_gl_renderbuffer_storage(gl, GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, SHADOW_RES, SHADOW_RES);
    x3d_gl_bind_renderbuffer(gl, GL_RENDERBUFFER, 0u);

    x3d_gl_bind_framebuffer(gl, GL_FRAMEBUFFER, shadow_fbo);
    x3d_gl_framebuffer_texture_2d(gl, GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, shadow_tex, 0);
    x3d_gl_framebuffer_renderbuffer(gl, GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, shadow_rbo);
    if (x3d_gl_check_framebuffer_status(gl, GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        fprintf(stderr, "[02_pbr_shadow_gallery] Shadow FBO incomplete\n");
        goto cleanup;
    }
    x3d_gl_bind_framebuffer(gl, GL_FRAMEBUFFER, 0u);

    /* Procedural Floor Albedo + Normal Map Textures */
    X3dGLuint floor_albedo = x3d_gl_create_texture(gl);
    X3dGLuint floor_normal = x3d_gl_create_texture(gl);
    {
        enum { FSZ = 256 };
        uint8_t *alb = (uint8_t *)malloc(FSZ * FSZ * 4u);
        uint8_t *nrm = (uint8_t *)malloc(FSZ * FSZ * 4u);
        if (!alb || !nrm) { free(alb); free(nrm); goto cleanup; }
        generate_floor_textures(alb, nrm, FSZ);

        x3d_gl_bind_texture(gl, GL_TEXTURE_2D, floor_albedo);
        x3d_gl_tex_image_2d(gl, GL_TEXTURE_2D, 0, (X3dGLint)GL_RGBA8, FSZ, FSZ, 0,
                            GL_RGBA, GL_UNSIGNED_BYTE, alb, FSZ * FSZ * 4u);
        x3d_gl_generate_mipmap(gl, GL_TEXTURE_2D);
        x3d_gl_tex_parameteri(gl, GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, (X3dGLint)GL_LINEAR_MIPMAP_LINEAR);
        x3d_gl_tex_parameteri(gl, GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, (X3dGLint)GL_LINEAR);
        x3d_gl_tex_parameteri(gl, GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, (X3dGLint)GL_REPEAT);
        x3d_gl_tex_parameteri(gl, GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, (X3dGLint)GL_REPEAT);

        x3d_gl_bind_texture(gl, GL_TEXTURE_2D, floor_normal);
        x3d_gl_tex_image_2d(gl, GL_TEXTURE_2D, 0, (X3dGLint)GL_RGBA8, FSZ, FSZ, 0,
                            GL_RGBA, GL_UNSIGNED_BYTE, nrm, FSZ * FSZ * 4u);
        x3d_gl_generate_mipmap(gl, GL_TEXTURE_2D);
        x3d_gl_tex_parameteri(gl, GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, (X3dGLint)GL_LINEAR_MIPMAP_LINEAR);
        x3d_gl_tex_parameteri(gl, GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, (X3dGLint)GL_LINEAR);
        x3d_gl_tex_parameteri(gl, GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, (X3dGLint)GL_REPEAT);
        x3d_gl_tex_parameteri(gl, GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, (X3dGLint)GL_REPEAT);
        x3d_gl_bind_texture(gl, GL_TEXTURE_2D, 0u);
        free(alb);
        free(nrm);
    }

    /* Sphere VAO + Floor VAO */
    X3dGLuint sph_vao = x3d_gl_create_vertex_array(gl);
    X3dGLuint sph_vbo = x3d_gl_create_buffer(gl);
    X3dGLuint sph_ibo = x3d_gl_create_buffer(gl);
    {
        PbrVert *sverts = (PbrVert *)malloc(sizeof(PbrVert) * SPH_VERTS);
        uint16_t *sidx  = (uint16_t *)malloc(sizeof(uint16_t) * SPH_INDICES);
        if (!sverts || !sidx) { free(sverts); free(sidx); goto cleanup; }
        generate_uv_sphere(sverts, sidx);

        x3d_gl_bind_vertex_array(gl, sph_vao);
        x3d_gl_bind_buffer(gl, GL_ARRAY_BUFFER, sph_vbo);
        x3d_gl_buffer_data(gl, GL_ARRAY_BUFFER, (X3dGLsizeiptr)(sizeof(PbrVert) * SPH_VERTS), sverts, GL_STATIC_DRAW);
        x3d_gl_bind_buffer(gl, GL_ELEMENT_ARRAY_BUFFER, sph_ibo);
        x3d_gl_buffer_data(gl, GL_ELEMENT_ARRAY_BUFFER, (X3dGLsizeiptr)(sizeof(uint16_t) * SPH_INDICES), sidx, GL_STATIC_DRAW);

        x3d_gl_enable_vertex_attrib_array(gl, 0u);
        x3d_gl_vertex_attrib_pointer(gl, 0u, 3, GL_FLOAT, false, sizeof(PbrVert), (X3dGLintptr)offsetof(PbrVert, pos));
        x3d_gl_enable_vertex_attrib_array(gl, 1u);
        x3d_gl_vertex_attrib_pointer(gl, 1u, 3, GL_FLOAT, false, sizeof(PbrVert), (X3dGLintptr)offsetof(PbrVert, nrm));
        x3d_gl_enable_vertex_attrib_array(gl, 2u);
        x3d_gl_vertex_attrib_pointer(gl, 2u, 3, GL_FLOAT, false, sizeof(PbrVert), (X3dGLintptr)offsetof(PbrVert, tan));
        x3d_gl_enable_vertex_attrib_array(gl, 3u);
        x3d_gl_vertex_attrib_pointer(gl, 3u, 2, GL_FLOAT, false, sizeof(PbrVert), (X3dGLintptr)offsetof(PbrVert, uv));
        x3d_gl_bind_vertex_array(gl, 0u);
        free(sverts);
        free(sidx);
    }

    X3dGLuint flr_vao = x3d_gl_create_vertex_array(gl);
    X3dGLuint flr_vbo = x3d_gl_create_buffer(gl);
    X3dGLuint flr_ibo = x3d_gl_create_buffer(gl);
    {
        static const PbrVert k_flr_v[4] = {
            { {-6.5f, 0.0f,  6.5f}, {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 5.0f} },
            { { 6.5f, 0.0f,  6.5f}, {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {5.0f, 5.0f} },
            { { 6.5f, 0.0f, -6.5f}, {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {5.0f, 0.0f} },
            { {-6.5f, 0.0f, -6.5f}, {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f} }
        };
        static const uint16_t k_flr_i[6] = { 0, 1, 2, 0, 2, 3 };
        x3d_gl_bind_vertex_array(gl, flr_vao);
        x3d_gl_bind_buffer(gl, GL_ARRAY_BUFFER, flr_vbo);
        x3d_gl_buffer_data(gl, GL_ARRAY_BUFFER, sizeof(k_flr_v), k_flr_v, GL_STATIC_DRAW);
        x3d_gl_bind_buffer(gl, GL_ELEMENT_ARRAY_BUFFER, flr_ibo);
        x3d_gl_buffer_data(gl, GL_ELEMENT_ARRAY_BUFFER, sizeof(k_flr_i), k_flr_i, GL_STATIC_DRAW);

        x3d_gl_enable_vertex_attrib_array(gl, 0u);
        x3d_gl_vertex_attrib_pointer(gl, 0u, 3, GL_FLOAT, false, sizeof(PbrVert), (X3dGLintptr)offsetof(PbrVert, pos));
        x3d_gl_enable_vertex_attrib_array(gl, 1u);
        x3d_gl_vertex_attrib_pointer(gl, 1u, 3, GL_FLOAT, false, sizeof(PbrVert), (X3dGLintptr)offsetof(PbrVert, nrm));
        x3d_gl_enable_vertex_attrib_array(gl, 2u);
        x3d_gl_vertex_attrib_pointer(gl, 2u, 3, GL_FLOAT, false, sizeof(PbrVert), (X3dGLintptr)offsetof(PbrVert, tan));
        x3d_gl_enable_vertex_attrib_array(gl, 3u);
        x3d_gl_vertex_attrib_pointer(gl, 3u, 2, GL_FLOAT, false, sizeof(PbrVert), (X3dGLintptr)offsetof(PbrVert, uv));
        x3d_gl_bind_vertex_array(gl, 0u);
    }

    /* Cache uniform locations */
    X3dGLint l_sh_mvp  = x3d_gl_get_uniform_location(gl, prog_shadow, "u_light_mvp");
    X3dGLint l_vp      = x3d_gl_get_uniform_location(gl, prog_pbr, "u_vp");
    X3dGLint l_model   = x3d_gl_get_uniform_location(gl, prog_pbr, "u_model");
    X3dGLint l_lvp     = x3d_gl_get_uniform_location(gl, prog_pbr, "u_light_vp");
    X3dGLint l_mat     = x3d_gl_get_uniform_location(gl, prog_pbr, "u_mat");
    X3dGLint l_pbr     = x3d_gl_get_uniform_location(gl, prog_pbr, "u_pbr");
    X3dGLint l_eye     = x3d_gl_get_uniform_location(gl, prog_pbr, "u_eye");
    X3dGLint l_sun     = x3d_gl_get_uniform_location(gl, prog_pbr, "u_sun_dir");
    X3dGLint l_ptp0    = x3d_gl_get_uniform_location(gl, prog_pbr, "u_pt_pos0");
    X3dGLint l_ptc0    = x3d_gl_get_uniform_location(gl, prog_pbr, "u_pt_col0");
    X3dGLint l_ptp1    = x3d_gl_get_uniform_location(gl, prog_pbr, "u_pt_pos1");
    X3dGLint l_ptc1    = x3d_gl_get_uniform_location(gl, prog_pbr, "u_pt_col1");

    x3d_gl_use_program(gl, prog_pbr);
    X3dGLint u0 = 0, u1 = 1, u2 = 2;
    x3d_gl_uniform_i(gl, x3d_gl_get_uniform_location(gl, prog_pbr, "u_shadow_map"),   1u, 1, &u0);
    x3d_gl_uniform_i(gl, x3d_gl_get_uniform_location(gl, prog_pbr, "u_floor_albedo"), 1u, 1, &u1);
    x3d_gl_uniform_i(gl, x3d_gl_get_uniform_location(gl, prog_pbr, "u_floor_normal"), 1u, 1, &u2);

    static const float k_row_colors[4][3] = {
        { 0.98f, 0.78f, 0.36f }, /* Row 0: Warm Gold */
        { 0.92f, 0.44f, 0.30f }, /* Row 1: Burnished Copper */
        { 0.28f, 0.62f, 0.96f }, /* Row 2: Cobalt Blue */
        { 0.90f, 0.92f, 0.95f }  /* Row 3: Brushed Titanium */
    };

    x3d_gl_enable(gl, GL_DEPTH_TEST);
    x3d_gl_depth_func(gl, GL_LESS);
    x3d_gl_enable(gl, GL_CULL_FACE);
    x3d_gl_cull_face(gl, GL_BACK);
    x3d_gl_front_face(gl, GL_CCW);

    while (x3d_plat_poll_events(&plat)) {
        if (plat.resized) {
            x3d_gl_resize(gl, plat.width, plat.height);
        }

        size_t need = (size_t)plat.width * (size_t)plat.height * 4u;
        if (need > readback_cap) {
            uint8_t *nb = (uint8_t *)realloc(readback_rgba, need);
            if (!nb) goto cleanup;
            readback_rgba = nb;
            readback_cap = need;
        }

        float t = (float)plat.time_sec;
        float sun_ang = t * 0.45f + 0.6f;
        X3dVec3 sun_dir = x3d_vec3_norm(x3d_vec3(cosf(sun_ang) * 0.75f, 1.05f, sinf(sun_ang) * 0.75f));
        X3dVec3 sun_pos = x3d_vec3(sun_dir.x * 11.0f, sun_dir.y * 11.0f, sun_dir.z * 11.0f);

        float l_proj[16], l_view[16], light_vp[16];
        x3d_mat4_ortho_gl(l_proj, -6.6f, 6.6f, -6.6f, 6.6f, 1.5f, 22.0f);
        x3d_mat4_look_at(l_view, sun_pos, x3d_vec3(0.0f, 0.3f, 0.0f), x3d_vec3(0.0f, 1.0f, 0.0f));
        x3d_mat4_mul(light_vp, l_proj, l_view);

        /* Precompute 16 sphere model matrices */
        float sph_models[16][16];
        for (int r = 0; r < 4; ++r) {
            for (int c = 0; c < 4; ++c) {
                int idx = r * 4 + c;
                float sx = -2.7f + (float)c * 1.8f;
                float sz = -2.7f + (float)r * 1.8f;
                float sy = 0.58f + 0.06f * sinf(t * 1.6f + (float)(r + c));
                float tr[16], sc[16];
                x3d_mat4_translation(tr, sx, sy, sz);
                x3d_mat4_scale(sc, 0.55f, 0.55f, 0.55f);
                x3d_mat4_mul(sph_models[idx], tr, sc);
            }
        }
        float floor_model[16];
        x3d_mat4_identity(floor_model);

        /* Pass 1: 1024x1024 Offscreen Shadow Map FBO (unbind unit 0 first to avoid feedback loop) */
        x3d_gl_active_texture(gl, GL_TEXTURE0);
        x3d_gl_bind_texture(gl, GL_TEXTURE_2D, 0u);

        x3d_gl_bind_framebuffer(gl, GL_FRAMEBUFFER, shadow_fbo);
        x3d_gl_viewport(gl, 0, 0, SHADOW_RES, SHADOW_RES);
        x3d_gl_clear_color(gl, 1.0f, 1.0f, 1.0f, 1.0f);
        x3d_gl_clear(gl, GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        x3d_gl_use_program(gl, prog_shadow);
        x3d_gl_bind_vertex_array(gl, sph_vao);
        for (int i = 0; i < 16; ++i) {
            float lmvp[16];
            x3d_mat4_mul(lmvp, light_vp, sph_models[i]);
            x3d_gl_uniform_matrix(gl, l_sh_mvp, 4u, 4u, 1, false, lmvp);
            x3d_gl_draw_elements(gl, GL_TRIANGLES, SPH_INDICES, GL_UNSIGNED_SHORT, 0);
        }

        /* Pass 2: Main Cook-Torrance GGX PBR Scene + 9-Tap PCF Shadow Composite */
        x3d_gl_bind_framebuffer(gl, GL_FRAMEBUFFER, 0u);
        x3d_gl_viewport(gl, 0, 0, (X3dGLsizei)plat.width, (X3dGLsizei)plat.height);
        x3d_gl_clear_color(gl, 0.06f, 0.07f, 0.10f, 1.0f);
        x3d_gl_clear(gl, GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        X3dVec3 target = x3d_vec3(0.0f, 0.45f, 0.0f);
        X3dVec3 eye    = x3d_plat_orbit_eye(&plat, target);
        float c_proj[16], c_view[16], cam_vp[16];
        x3d_mat4_perspective_gl(c_proj, 44.0f * (X3D_PI / 180.0f),
                                (float)plat.width / (float)plat.height, 0.15f, 60.0f);
        x3d_mat4_look_at(c_view, eye, target, x3d_vec3(0.0f, 1.0f, 0.0f));
        x3d_mat4_mul(cam_vp, c_proj, c_view);

        x3d_gl_use_program(gl, prog_pbr);
        x3d_gl_uniform_matrix(gl, l_vp,  4u, 4u, 1, false, cam_vp);
        x3d_gl_uniform_matrix(gl, l_lvp, 4u, 4u, 1, false, light_vp);
        float eye_v[3] = { eye.x, eye.y, eye.z };
        float sun_v[3] = { sun_dir.x, sun_dir.y, sun_dir.z };
        float ptp0[3]  = { cosf(t * 0.9f) * 3.8f, 1.9f, sinf(t * 0.9f) * 3.8f };
        float ptc0[3]  = { 4.8f, 2.6f, 1.1f };
        float ptp1[3]  = { cosf(t * 0.9f + X3D_PI) * 3.8f, 1.8f, sinf(t * 0.9f + X3D_PI) * 3.8f };
        float ptc1[3]  = { 1.1f, 3.2f, 5.2f };
        x3d_gl_uniform_f(gl, l_eye,  3u, 1, eye_v);
        x3d_gl_uniform_f(gl, l_sun,  3u, 1, sun_v);
        x3d_gl_uniform_f(gl, l_ptp0, 3u, 1, ptp0);
        x3d_gl_uniform_f(gl, l_ptc0, 3u, 1, ptc0);
        x3d_gl_uniform_f(gl, l_ptp1, 3u, 1, ptp1);
        x3d_gl_uniform_f(gl, l_ptc1, 3u, 1, ptc1);

        x3d_gl_active_texture(gl, GL_TEXTURE0);
        x3d_gl_bind_texture(gl, GL_TEXTURE_2D, shadow_tex);
        x3d_gl_active_texture(gl, GL_TEXTURE1);
        x3d_gl_bind_texture(gl, GL_TEXTURE_2D, floor_albedo);
        x3d_gl_active_texture(gl, GL_TEXTURE2);
        x3d_gl_bind_texture(gl, GL_TEXTURE_2D, floor_normal);

        /* Draw Normal-Mapped Checkerboard Floor */
        x3d_gl_bind_vertex_array(gl, flr_vao);
        x3d_gl_uniform_matrix(gl, l_model, 4u, 4u, 1, false, floor_model);
        float flr_mat[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
        float flr_pbr[4] = { 0.15f, 0.34f, 1.0f, 0.0f };
        x3d_gl_uniform_f(gl, l_mat, 4u, 1, flr_mat);
        x3d_gl_uniform_f(gl, l_pbr, 4u, 1, flr_pbr);
        x3d_gl_draw_elements(gl, GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, 0);

        /* Draw 4x4 Metallic-Roughness PBR Sphere Gallery */
        x3d_gl_bind_vertex_array(gl, sph_vao);
        for (int r = 0; r < 4; ++r) {
            float metallic = 0.05f + (float)r * (0.93f / 3.0f);
            for (int c = 0; c < 4; ++c) {
                float roughness = 0.10f + (float)c * (0.76f / 3.0f);
                int idx = r * 4 + c;
                float smat[4] = {
                    k_row_colors[r][0], k_row_colors[r][1], k_row_colors[r][2], 0.0f
                };
                float spbr[4] = { metallic, roughness, 1.0f, 0.0f };
                x3d_gl_uniform_matrix(gl, l_model, 4u, 4u, 1, false, sph_models[idx]);
                x3d_gl_uniform_f(gl, l_mat, 4u, 1, smat);
                x3d_gl_uniform_f(gl, l_pbr, 4u, 1, spbr);
                x3d_gl_draw_elements(gl, GL_TRIANGLES, SPH_INDICES, GL_UNSIGNED_SHORT, 0);
            }
        }
        x3d_gl_bind_vertex_array(gl, 0u);

        if (!x3d_plat_present_gles(&plat, gl, readback_rgba)) goto cleanup;
        x3d_plat_end_frame(&plat);
    }

    if (plat.headless || pcfg.dump_path) {
        size_t cap = (size_t)plat.width * (size_t)plat.height * 4u;
        x3d_gl_read_pixels(gl, 0, 0, (X3dGLsizei)plat.width, (X3dGLsizei)plat.height,
                           GL_RGBA, GL_UNSIGNED_BYTE, readback_rgba, cap);
        if (pcfg.dump_path &&
            !x3d_plat_dump_rgba8(pcfg.dump_path, readback_rgba, plat.width, plat.height,
                                 plat.width * 4u, true)) {
            goto cleanup;
        }
        if (plat.headless &&
            !x3d_plat_verify_frame_rgba8(readback_rgba, plat.width, plat.height, "x3d_ex_pbr_shadows")) {
            goto cleanup;
        }
    }
    exit_code = 0;

cleanup:
    free(readback_rgba);
    x3d_gl_context_destroy(gl);
    x3d_plat_shutdown(&plat);
    if (!x3d_plat_verify_no_leaks(&tracker, "x3d_ex_pbr_shadows")) {
        return 1;
    }
    return exit_code;
}
