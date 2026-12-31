/* xuper3d | Example 05: GLES 3.0 MRT RGBA16F HDR + Separable Bloom + ACES Tone Mapping | 2026-12-31
 * Pure-C11 stateful x3d_gles (WebGL 2.0 / GLES 3.0) multi-pass HDR post-processing pipeline:
 * - Pass 1: Renders 3D emissive neon torus rings & brushed-metallic pillars into a 2-attachment
 *           RGBA16F MRT FBO (COLOR_ATTACHMENT0 = full HDR, COLOR_ATTACHMENT1 = bright extract).
 * - Pass 2 & 3: Separable horizontal + vertical 9-tap Gaussian blur ping-pong FBOs.
 * - Pass 4: Composites HDR scene + multi-tap bloom with ACES Filmic tone mapping & sRGB gamma.
 * @link: https://github.com/shezw/xuper3d | @author: shezw | @email: hello@shezw.com */

#include "platform.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    TOR_MAJ_SEG = 40,
    TOR_MIN_SEG = 18,
    TOR_VERTS   = (TOR_MAJ_SEG + 1) * (TOR_MIN_SEG + 1),
    TOR_INDICES = TOR_MAJ_SEG * TOR_MIN_SEG * 6,

    CYL_SEG     = 24,
    CYL_VERTS   = (CYL_SEG + 1) * 2 + (CYL_SEG + 2) * 2,
    CYL_INDICES = CYL_SEG * 12
};

typedef struct {
    float pos[3];
    float nrm[3];
} HdrVert;

static const char *const k_mrt_scene_vs =
    "#version 300 es\n"
    "layout(location = 0) in vec3 a_pos;\n"
    "layout(location = 1) in vec3 a_nrm;\n"
    "uniform mat4 u_vp;\n"
    "uniform mat4 u_model;\n"
    "out vec3 v_wpos;\n"
    "out vec3 v_wnrm;\n"
    "void main() {\n"
    "    vec4 wp = u_model * vec4(a_pos, 1.0);\n"
    "    v_wpos = wp.xyz;\n"
    "    v_wnrm = normalize(mat3(u_model) * a_nrm);\n"
    "    gl_Position = u_vp * wp;\n"
    "}\n";

static const char *const k_mrt_scene_fs =
    "#version 300 es\n"
    "precision highp float;\n"
    "in vec3 v_wpos;\n"
    "in vec3 v_wnrm;\n"
    "\n"
    "uniform vec4 u_albedo_mode; /* rgb = base albedo, w: 0=metal, 1=emissive, 2=grid floor */\n"
    "uniform vec4 u_emissive;    /* rgb = HDR emissive radiance, w = shininess */\n"
    "uniform vec3 u_eye;\n"
    "uniform vec3 u_light_pos[3];\n"
    "uniform vec3 u_light_col[3];\n"
    "\n"
    "layout(location = 0) out vec4 o_hdr;\n"
    "layout(location = 1) out vec4 o_bright;\n"
    "\n"
    "void main() {\n"
    "    vec3 N = normalize(v_wnrm);\n"
    "    vec3 V = normalize(u_eye - v_wpos);\n"
    "    vec3 base = u_albedo_mode.rgb;\n"
    "    vec3 hdr  = vec3(0.0);\n"
    "\n"
    "    if (u_albedo_mode.w > 0.5 && u_albedo_mode.w < 1.5) {\n"
    "        /* Emissive HDR Neon Ring with hot Fresnel core */\n"
    "        float core = pow(max(dot(N, V), 0.0), 1.6);\n"
    "        hdr = u_emissive.rgb * (0.65 + 0.75 * core);\n"
    "    } else {\n"
    "        if (u_albedo_mode.w > 1.5) {\n"
    "            /* Dark Plaza Floor with subtle glowing neon grid lines */\n"
    "            vec2 g = abs(fract(v_wpos.xz * 0.85 - 0.5) - 0.5) / 0.035;\n"
    "            float line = 1.0 - clamp(min(g.x, g.y), 0.0, 1.0);\n"
    "            float fade = exp(-dot(v_wpos.xz, v_wpos.xz) * 0.028);\n"
    "            hdr += vec3(0.18, 0.75, 1.15) * (line * fade * 1.35);\n"
    "        }\n"
    "        vec3 amb = mix(vec3(0.03, 0.04, 0.07), vec3(0.08, 0.10, 0.16), N.y * 0.5 + 0.5);\n"
    "        hdr += base * amb;\n"
    "        for (int i = 0; i < 3; ++i) {\n"
    "            vec3 d   = u_light_pos[i] - v_wpos;\n"
    "            float r2 = dot(d, d) + 0.65;\n"
    "            vec3 L   = normalize(d);\n"
    "            vec3 H   = normalize(L + V);\n"
    "            float att  = 1.0 / r2;\n"
    "            float diff = max(dot(N, L), 0.0);\n"
    "            float spec = pow(max(dot(N, H), 0.0), u_emissive.w);\n"
    "            hdr += (base * diff * 0.55 + vec3(0.85) * spec * 1.15) * u_light_col[i] * att;\n"
    "        }\n"
    "    }\n"
    "\n"
    "    o_hdr = vec4(hdr, 1.0);\n"
    "    float luma = dot(hdr, vec3(0.2126, 0.7152, 0.0722));\n"
    "    vec3 bright = (luma > 1.0) ? (hdr * ((luma - 1.0) / luma)) : vec3(0.0);\n"
    "    o_bright = vec4(bright, 1.0);\n"
    "}\n";

static const char *const k_post_quad_vs =
    "#version 300 es\n"
    "layout(location = 0) in vec2 a_pos;\n"
    "out vec2 v_uv;\n"
    "void main() {\n"
    "    v_uv = a_pos * 0.5 + 0.5;\n"
    "    gl_Position = vec4(a_pos, 0.0, 1.0);\n"
    "}\n";

static const char *const k_blur_fs =
    "#version 300 es\n"
    "precision highp float;\n"
    "in vec2 v_uv;\n"
    "uniform sampler2D u_src;\n"
    "uniform vec2 u_step;\n"
    "out vec4 o_blur;\n"
    "void main() {\n"
    "    const float w0 = 0.227027;\n"
    "    const float w1 = 0.1945946;\n"
    "    const float w2 = 0.1216216;\n"
    "    const float w3 = 0.054054;\n"
    "    const float w4 = 0.016216;\n"
    "    vec3 acc = texture(u_src, v_uv).rgb * w0;\n"
    "    acc += (texture(u_src, v_uv + u_step * 1.0).rgb + texture(u_src, v_uv - u_step * 1.0).rgb) * w1;\n"
    "    acc += (texture(u_src, v_uv + u_step * 2.0).rgb + texture(u_src, v_uv - u_step * 2.0).rgb) * w2;\n"
    "    acc += (texture(u_src, v_uv + u_step * 3.0).rgb + texture(u_src, v_uv - u_step * 3.0).rgb) * w3;\n"
    "    acc += (texture(u_src, v_uv + u_step * 4.0).rgb + texture(u_src, v_uv - u_step * 4.0).rgb) * w4;\n"
    "    o_blur = vec4(acc, 1.0);\n"
    "}\n";

static const char *const k_aces_composite_fs =
    "#version 300 es\n"
    "precision highp float;\n"
    "in vec2 v_uv;\n"
    "uniform sampler2D u_hdr;\n"
    "uniform sampler2D u_bloom;\n"
    "out vec4 o_color;\n"
    "\n"
    "vec3 aces_filmic(vec3 x) {\n"
    "    return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);\n"
    "}\n"
    "\n"
    "void main() {\n"
    "    vec3 hdr   = texture(u_hdr, v_uv).rgb;\n"
    "    vec3 bloom = texture(u_bloom, v_uv).rgb;\n"
    "    vec3 col   = hdr + bloom * 1.35;\n"
    "\n"
    "    vec2 d = v_uv - vec2(0.5);\n"
    "    float vig = clamp(1.0 - dot(d, d) * 0.45, 0.55, 1.0);\n"
    "    vec3 mapped = aces_filmic(col * vig);\n"
    "    o_color = vec4(pow(mapped, vec3(1.0 / 2.2)), 1.0);\n"
    "}\n";

static void build_torus(HdrVert *verts, uint16_t *indices, float r_maj, float r_min)
{
    uint32_t vi = 0u;
    for (uint32_t i = 0u; i <= TOR_MAJ_SEG; ++i) {
        float u = (float)i / (float)TOR_MAJ_SEG * 2.0f * X3D_PI;
        float cu = cosf(u), su = sinf(u);
        for (uint32_t j = 0u; j <= TOR_MIN_SEG; ++j) {
            float v = (float)j / (float)TOR_MIN_SEG * 2.0f * X3D_PI;
            float cv = cosf(v), sv = sinf(v);
            verts[vi].pos[0] = (r_maj + r_min * cv) * cu;
            verts[vi].pos[1] = r_min * sv;
            verts[vi].pos[2] = (r_maj + r_min * cv) * su;
            verts[vi].nrm[0] = cv * cu;
            verts[vi].nrm[1] = sv;
            verts[vi].nrm[2] = cv * su;
            vi++;
        }
    }
    uint32_t ii = 0u;
    uint32_t stride = TOR_MIN_SEG + 1u;
    for (uint32_t i = 0u; i < TOR_MAJ_SEG; ++i) {
        for (uint32_t j = 0u; j < TOR_MIN_SEG; ++j) {
            uint16_t a = (uint16_t)(i * stride + j);
            uint16_t b = (uint16_t)((i + 1u) * stride + j);
            uint16_t c = (uint16_t)(a + 1u);
            uint16_t d = (uint16_t)(b + 1u);
            indices[ii++] = a; indices[ii++] = c; indices[ii++] = b;
            indices[ii++] = c; indices[ii++] = d; indices[ii++] = b;
        }
    }
}

static void build_pillar(HdrVert *verts, uint16_t *indices, float rad, float h)
{
    uint32_t vi = 0u, ii = 0u;
    float y0 = -h * 0.5f, y1 = h * 0.5f;

    /* Side wall */
    for (uint32_t s = 0u; s <= CYL_SEG; ++s) {
        float a = (float)s / (float)CYL_SEG * 2.0f * X3D_PI;
        float ca = cosf(a), sa = sinf(a);
        verts[vi].pos[0] = rad * ca; verts[vi].pos[1] = y0; verts[vi].pos[2] = rad * sa;
        verts[vi].nrm[0] = ca;       verts[vi].nrm[1] = 0;  verts[vi].nrm[2] = sa;
        vi++;
        verts[vi].pos[0] = rad * ca; verts[vi].pos[1] = y1; verts[vi].pos[2] = rad * sa;
        verts[vi].nrm[0] = ca;       verts[vi].nrm[1] = 0;  verts[vi].nrm[2] = sa;
        vi++;
    }
    for (uint32_t s = 0u; s < CYL_SEG; ++s) {
        uint16_t b0 = (uint16_t)(s * 2u);
        uint16_t t0 = (uint16_t)(b0 + 1u);
        uint16_t b1 = (uint16_t)(b0 + 2u);
        uint16_t t1 = (uint16_t)(b0 + 3u);
        indices[ii++] = b0; indices[ii++] = t0; indices[ii++] = b1;
        indices[ii++] = t0; indices[ii++] = t1; indices[ii++] = b1;
    }

    /* Top cap */
    uint16_t top_c = (uint16_t)vi;
    verts[vi].pos[0] = 0; verts[vi].pos[1] = y1; verts[vi].pos[2] = 0;
    verts[vi].nrm[0] = 0; verts[vi].nrm[1] = 1;  verts[vi].nrm[2] = 0;
    vi++;
    for (uint32_t s = 0u; s <= CYL_SEG; ++s) {
        float a = (float)s / (float)CYL_SEG * 2.0f * X3D_PI;
        verts[vi].pos[0] = rad * cosf(a); verts[vi].pos[1] = y1; verts[vi].pos[2] = rad * sinf(a);
        verts[vi].nrm[0] = 0;             verts[vi].nrm[1] = 1;  verts[vi].nrm[2] = 0;
        vi++;
    }
    for (uint32_t s = 0u; s < CYL_SEG; ++s) {
        indices[ii++] = top_c;
        indices[ii++] = (uint16_t)(top_c + 1u + s + 1u);
        indices[ii++] = (uint16_t)(top_c + 1u + s);
    }

    /* Bottom cap */
    uint16_t bot_c = (uint16_t)vi;
    verts[vi].pos[0] = 0; verts[vi].pos[1] = y0; verts[vi].pos[2] = 0;
    verts[vi].nrm[0] = 0; verts[vi].nrm[1] = -1; verts[vi].nrm[2] = 0;
    vi++;
    for (uint32_t s = 0u; s <= CYL_SEG; ++s) {
        float a = (float)s / (float)CYL_SEG * 2.0f * X3D_PI;
        verts[vi].pos[0] = rad * cosf(a); verts[vi].pos[1] = y0; verts[vi].pos[2] = rad * sinf(a);
        verts[vi].nrm[0] = 0;             verts[vi].nrm[1] = -1; verts[vi].nrm[2] = 0;
        vi++;
    }
    for (uint32_t s = 0u; s < CYL_SEG; ++s) {
        indices[ii++] = bot_c;
        indices[ii++] = (uint16_t)(bot_c + 1u + s);
        indices[ii++] = (uint16_t)(bot_c + 1u + s + 1u);
    }
}

typedef struct {
    X3dGLuint mrt_fbo;
    X3dGLuint hdr_tex;
    X3dGLuint bright_tex;
    X3dGLuint depth_rbo;
    X3dGLuint blur_fbo[2];
    X3dGLuint blur_tex[2];
    uint32_t  w;
    uint32_t  h;
    uint32_t  bw;
    uint32_t  bh;
} BloomFbos;

static void destroy_bloom_fbos(X3dGlContext *gl, BloomFbos *bf)
{
    if (bf->mrt_fbo)     x3d_gl_delete_framebuffer(gl, bf->mrt_fbo);
    if (bf->hdr_tex)     x3d_gl_delete_texture(gl, bf->hdr_tex);
    if (bf->bright_tex)  x3d_gl_delete_texture(gl, bf->bright_tex);
    if (bf->depth_rbo)   x3d_gl_delete_renderbuffer(gl, bf->depth_rbo);
    if (bf->blur_fbo[0]) x3d_gl_delete_framebuffer(gl, bf->blur_fbo[0]);
    if (bf->blur_fbo[1]) x3d_gl_delete_framebuffer(gl, bf->blur_fbo[1]);
    if (bf->blur_tex[0]) x3d_gl_delete_texture(gl, bf->blur_tex[0]);
    if (bf->blur_tex[1]) x3d_gl_delete_texture(gl, bf->blur_tex[1]);
    memset(bf, 0, sizeof(*bf));
}

static void setup_rgba16f_tex(X3dGlContext *gl, X3dGLuint tex, uint32_t w, uint32_t h)
{
    x3d_gl_bind_texture(gl, GL_TEXTURE_2D, tex);
    x3d_gl_tex_storage_2d(gl, GL_TEXTURE_2D, 1, GL_RGBA16F, (X3dGLsizei)w, (X3dGLsizei)h);
    x3d_gl_tex_parameteri(gl, GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, (X3dGLint)GL_LINEAR);
    x3d_gl_tex_parameteri(gl, GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, (X3dGLint)GL_LINEAR);
    x3d_gl_tex_parameteri(gl, GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, (X3dGLint)GL_CLAMP_TO_EDGE);
    x3d_gl_tex_parameteri(gl, GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, (X3dGLint)GL_CLAMP_TO_EDGE);
}

static bool create_bloom_fbos(X3dGlContext *gl, uint32_t w, uint32_t h, BloomFbos *bf)
{
    destroy_bloom_fbos(gl, bf);
    bf->w  = w;
    bf->h  = h;
    bf->bw = (w / 2u) > 8u ? (w / 2u) : 8u;
    bf->bh = (h / 2u) > 8u ? (h / 2u) : 8u;

    bf->mrt_fbo    = x3d_gl_create_framebuffer(gl);
    bf->hdr_tex    = x3d_gl_create_texture(gl);
    bf->bright_tex = x3d_gl_create_texture(gl);
    bf->depth_rbo  = x3d_gl_create_renderbuffer(gl);

    setup_rgba16f_tex(gl, bf->hdr_tex, w, h);
    setup_rgba16f_tex(gl, bf->bright_tex, w, h);
    x3d_gl_bind_texture(gl, GL_TEXTURE_2D, 0u);

    x3d_gl_bind_renderbuffer(gl, GL_RENDERBUFFER, bf->depth_rbo);
    x3d_gl_renderbuffer_storage(gl, GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, (X3dGLsizei)w, (X3dGLsizei)h);
    x3d_gl_bind_renderbuffer(gl, GL_RENDERBUFFER, 0u);

    x3d_gl_bind_framebuffer(gl, GL_FRAMEBUFFER, bf->mrt_fbo);
    x3d_gl_framebuffer_texture_2d(gl, GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, bf->hdr_tex, 0);
    x3d_gl_framebuffer_texture_2d(gl, GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, bf->bright_tex, 0);
    x3d_gl_framebuffer_renderbuffer(gl, GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, bf->depth_rbo);
    const X3dGLenum mrt_bufs[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
    x3d_gl_draw_buffers(gl, 2, mrt_bufs);
    if (x3d_gl_check_framebuffer_status(gl, GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        x3d_gl_bind_framebuffer(gl, GL_FRAMEBUFFER, 0u);
        return false;
    }

    for (int i = 0; i < 2; ++i) {
        bf->blur_fbo[i] = x3d_gl_create_framebuffer(gl);
        bf->blur_tex[i] = x3d_gl_create_texture(gl);
        setup_rgba16f_tex(gl, bf->blur_tex[i], bf->bw, bf->bh);
        x3d_gl_bind_texture(gl, GL_TEXTURE_2D, 0u);

        x3d_gl_bind_framebuffer(gl, GL_FRAMEBUFFER, bf->blur_fbo[i]);
        x3d_gl_framebuffer_texture_2d(gl, GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, bf->blur_tex[i], 0);
        if (x3d_gl_check_framebuffer_status(gl, GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
            x3d_gl_bind_framebuffer(gl, GL_FRAMEBUFFER, 0u);
            return false;
        }
    }
    x3d_gl_bind_framebuffer(gl, GL_FRAMEBUFFER, 0u);
    return true;
}

int main(int argc, char **argv)
{
    X3dPlatConfig pcfg;
    x3d_plat_config_init(&pcfg, "xuper3d 05 - GLES 3.0 MRT RGBA16F HDR + Bloom + ACES");
    if (!x3d_plat_parse_args(&pcfg, argc, argv)) return 1;

    X3dPlatMemTracker tracker;
    X3dAllocator alloc = x3d_plat_init_mem_tracker(&tracker);

    X3dPlatform plat;
    if (!x3d_plat_init(&plat, &pcfg)) return 1;
    plat.orbit_yaw       = 0.52f;
    plat.orbit_pitch     = 0.34f;
    plat.camera_distance = 6.8f;
    plat.min_distance    = 2.6f;
    plat.max_distance    = 20.0f;

    X3dGlConfig gcfg;
    x3d_gl_config_init(&gcfg, true, plat.width, plat.height);
    gcfg.allocator               = alloc;
    gcfg.preferred_backend       = pcfg.preferred_backend;
    gcfg.antialias               = false;
    gcfg.preserve_drawing_buffer = true;

    X3dGlContext *gl = NULL;
    if (x3d_gl_context_create(&gcfg, &gl) != X3D_OK || !gl) {
        fprintf(stderr, "[05_mrt_hdr_bloom] Failed to create GLES 3.0 context\n");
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
    BloomFbos fbos;
    memset(&fbos, 0, sizeof(fbos));

    X3dGLuint prog_scene = x3d_plat_gl_build_program(gl, k_mrt_scene_vs, k_mrt_scene_fs);
    X3dGLuint prog_blur  = x3d_plat_gl_build_program(gl, k_post_quad_vs, k_blur_fs);
    X3dGLuint prog_comp  = x3d_plat_gl_build_program(gl, k_post_quad_vs, k_aces_composite_fs);
    if (!prog_scene || !prog_blur || !prog_comp) goto cleanup;

    if (!create_bloom_fbos(gl, plat.width, plat.height, &fbos)) {
        fprintf(stderr, "[05_mrt_hdr_bloom] Failed to create RGBA16F MRT/Bloom FBOs\n");
        goto cleanup;
    }

    /* Geometry VAOs: Torus Ring, Metallic Pillar, Floor Plaza, Fullscreen Post Quad */
    X3dGLuint tor_vao = x3d_gl_create_vertex_array(gl);
    X3dGLuint tor_vbo = x3d_gl_create_buffer(gl);
    X3dGLuint tor_ibo = x3d_gl_create_buffer(gl);
    {
        HdrVert *tv = (HdrVert *)malloc(sizeof(HdrVert) * TOR_VERTS);
        uint16_t *ti = (uint16_t *)malloc(sizeof(uint16_t) * TOR_INDICES);
        if (!tv || !ti) { free(tv); free(ti); goto cleanup; }
        build_torus(tv, ti, 1.55f, 0.11f);
        x3d_gl_bind_vertex_array(gl, tor_vao);
        x3d_gl_bind_buffer(gl, GL_ARRAY_BUFFER, tor_vbo);
        x3d_gl_buffer_data(gl, GL_ARRAY_BUFFER, (X3dGLsizeiptr)(sizeof(HdrVert) * TOR_VERTS), tv, GL_STATIC_DRAW);
        x3d_gl_bind_buffer(gl, GL_ELEMENT_ARRAY_BUFFER, tor_ibo);
        x3d_gl_buffer_data(gl, GL_ELEMENT_ARRAY_BUFFER, (X3dGLsizeiptr)(sizeof(uint16_t) * TOR_INDICES), ti, GL_STATIC_DRAW);
        x3d_gl_enable_vertex_attrib_array(gl, 0u);
        x3d_gl_vertex_attrib_pointer(gl, 0u, 3, GL_FLOAT, false, sizeof(HdrVert), 0);
        x3d_gl_enable_vertex_attrib_array(gl, 1u);
        x3d_gl_vertex_attrib_pointer(gl, 1u, 3, GL_FLOAT, false, sizeof(HdrVert), (X3dGLintptr)offsetof(HdrVert, nrm));
        x3d_gl_bind_vertex_array(gl, 0u);
        free(tv);
        free(ti);
    }

    X3dGLuint cyl_vao = x3d_gl_create_vertex_array(gl);
    X3dGLuint cyl_vbo = x3d_gl_create_buffer(gl);
    X3dGLuint cyl_ibo = x3d_gl_create_buffer(gl);
    {
        HdrVert cv[CYL_VERTS];
        uint16_t ci[CYL_INDICES];
        build_pillar(cv, ci, 0.24f, 3.2f);
        x3d_gl_bind_vertex_array(gl, cyl_vao);
        x3d_gl_bind_buffer(gl, GL_ARRAY_BUFFER, cyl_vbo);
        x3d_gl_buffer_data(gl, GL_ARRAY_BUFFER, sizeof(cv), cv, GL_STATIC_DRAW);
        x3d_gl_bind_buffer(gl, GL_ELEMENT_ARRAY_BUFFER, cyl_ibo);
        x3d_gl_buffer_data(gl, GL_ELEMENT_ARRAY_BUFFER, sizeof(ci), ci, GL_STATIC_DRAW);
        x3d_gl_enable_vertex_attrib_array(gl, 0u);
        x3d_gl_vertex_attrib_pointer(gl, 0u, 3, GL_FLOAT, false, sizeof(HdrVert), 0);
        x3d_gl_enable_vertex_attrib_array(gl, 1u);
        x3d_gl_vertex_attrib_pointer(gl, 1u, 3, GL_FLOAT, false, sizeof(HdrVert), (X3dGLintptr)offsetof(HdrVert, nrm));
        x3d_gl_bind_vertex_array(gl, 0u);
    }

    X3dGLuint flr_vao = x3d_gl_create_vertex_array(gl);
    X3dGLuint flr_vbo = x3d_gl_create_buffer(gl);
    X3dGLuint flr_ibo = x3d_gl_create_buffer(gl);
    {
        static const HdrVert fv[4] = {
            { {-9.0f, -1.6f,  9.0f}, {0.0f, 1.0f, 0.0f} },
            { { 9.0f, -1.6f,  9.0f}, {0.0f, 1.0f, 0.0f} },
            { { 9.0f, -1.6f, -9.0f}, {0.0f, 1.0f, 0.0f} },
            { {-9.0f, -1.6f, -9.0f}, {0.0f, 1.0f, 0.0f} }
        };
        static const uint16_t fi[6] = { 0, 1, 2, 0, 2, 3 };
        x3d_gl_bind_vertex_array(gl, flr_vao);
        x3d_gl_bind_buffer(gl, GL_ARRAY_BUFFER, flr_vbo);
        x3d_gl_buffer_data(gl, GL_ARRAY_BUFFER, sizeof(fv), fv, GL_STATIC_DRAW);
        x3d_gl_bind_buffer(gl, GL_ELEMENT_ARRAY_BUFFER, flr_ibo);
        x3d_gl_buffer_data(gl, GL_ELEMENT_ARRAY_BUFFER, sizeof(fi), fi, GL_STATIC_DRAW);
        x3d_gl_enable_vertex_attrib_array(gl, 0u);
        x3d_gl_vertex_attrib_pointer(gl, 0u, 3, GL_FLOAT, false, sizeof(HdrVert), 0);
        x3d_gl_enable_vertex_attrib_array(gl, 1u);
        x3d_gl_vertex_attrib_pointer(gl, 1u, 3, GL_FLOAT, false, sizeof(HdrVert), (X3dGLintptr)offsetof(HdrVert, nrm));
        x3d_gl_bind_vertex_array(gl, 0u);
    }

    X3dGLuint quad_vao = x3d_gl_create_vertex_array(gl);
    X3dGLuint quad_vbo = x3d_gl_create_buffer(gl);
    {
        static const float qv[8] = { -1.0f, -1.0f,  1.0f, -1.0f,  -1.0f, 1.0f,  1.0f, 1.0f };
        x3d_gl_bind_vertex_array(gl, quad_vao);
        x3d_gl_bind_buffer(gl, GL_ARRAY_BUFFER, quad_vbo);
        x3d_gl_buffer_data(gl, GL_ARRAY_BUFFER, sizeof(qv), qv, GL_STATIC_DRAW);
        x3d_gl_enable_vertex_attrib_array(gl, 0u);
        x3d_gl_vertex_attrib_pointer(gl, 0u, 2, GL_FLOAT, false, 8, 0);
        x3d_gl_bind_vertex_array(gl, 0u);
    }

    /* Uniform locations */
    X3dGLint l_vp     = x3d_gl_get_uniform_location(gl, prog_scene, "u_vp");
    X3dGLint l_model  = x3d_gl_get_uniform_location(gl, prog_scene, "u_model");
    X3dGLint l_albedo = x3d_gl_get_uniform_location(gl, prog_scene, "u_albedo_mode");
    X3dGLint l_emiss  = x3d_gl_get_uniform_location(gl, prog_scene, "u_emissive");
    X3dGLint l_eye    = x3d_gl_get_uniform_location(gl, prog_scene, "u_eye");
    X3dGLint l_lpos   = x3d_gl_get_uniform_location(gl, prog_scene, "u_light_pos[0]");
    X3dGLint l_lcol   = x3d_gl_get_uniform_location(gl, prog_scene, "u_light_col[0]");
    if (l_lpos < 0) l_lpos = x3d_gl_get_uniform_location(gl, prog_scene, "u_light_pos");
    if (l_lcol < 0) l_lcol = x3d_gl_get_uniform_location(gl, prog_scene, "u_light_col");

    X3dGLint l_blur_step = x3d_gl_get_uniform_location(gl, prog_blur, "u_step");
    X3dGLint u0 = 0, u1 = 1;
    x3d_gl_use_program(gl, prog_blur);
    x3d_gl_uniform_i(gl, x3d_gl_get_uniform_location(gl, prog_blur, "u_src"), 1u, 1, &u0);
    x3d_gl_use_program(gl, prog_comp);
    x3d_gl_uniform_i(gl, x3d_gl_get_uniform_location(gl, prog_comp, "u_hdr"),   1u, 1, &u0);
    x3d_gl_uniform_i(gl, x3d_gl_get_uniform_location(gl, prog_comp, "u_bloom"), 1u, 1, &u1);

    while (x3d_plat_poll_events(&plat)) {
        if (plat.resized) {
            x3d_gl_resize(gl, plat.width, plat.height);
            if (!create_bloom_fbos(gl, plat.width, plat.height, &fbos)) goto cleanup;
        }

        size_t need = (size_t)plat.width * (size_t)plat.height * 4u;
        if (need > readback_cap) {
            uint8_t *nb = (uint8_t *)realloc(readback_rgba, need);
            if (!nb) goto cleanup;
            readback_rgba = nb;
            readback_cap = need;
        }

        float t = (float)plat.time_sec;
        X3dVec3 target = x3d_vec3(0.0f, -0.1f, 0.0f);
        X3dVec3 eye    = x3d_plat_orbit_eye(&plat, target);
        float proj[16], view[16], vp[16];
        x3d_mat4_perspective_gl(proj, 45.0f * (X3D_PI / 180.0f),
                                (float)plat.width / (float)plat.height, 0.15f, 50.0f);
        x3d_mat4_look_at(view, eye, target, x3d_vec3(0.0f, 1.0f, 0.0f));
        x3d_mat4_mul(vp, proj, view);

        /* Unbind texture units before rendering into MRT FBO */
        x3d_gl_active_texture(gl, GL_TEXTURE1);
        x3d_gl_bind_texture(gl, GL_TEXTURE_2D, 0u);
        x3d_gl_active_texture(gl, GL_TEXTURE0);
        x3d_gl_bind_texture(gl, GL_TEXTURE_2D, 0u);

        /* ==================================================================
         * Pass 1: Render 3D HDR Scene + Bright Extract into 2-Target MRT FBO
         * ================================================================== */
        x3d_gl_bind_framebuffer(gl, GL_FRAMEBUFFER, fbos.mrt_fbo);
        x3d_gl_viewport(gl, 0, 0, (X3dGLsizei)fbos.w, (X3dGLsizei)fbos.h);
        const float clear_bg[4] = { 0.015f, 0.020f, 0.035f, 1.0f };
        const float clear_zero[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        x3d_gl_clear_bufferfv(gl, 0x1800u /* GL_COLOR */, 0, clear_bg);
        x3d_gl_clear_bufferfv(gl, 0x1800u /* GL_COLOR */, 1, clear_zero);
        x3d_gl_clear(gl, GL_DEPTH_BUFFER_BIT);

        x3d_gl_enable(gl, GL_DEPTH_TEST);
        x3d_gl_depth_func(gl, GL_LESS);
        x3d_gl_enable(gl, GL_CULL_FACE);
        x3d_gl_cull_face(gl, GL_BACK);
        x3d_gl_front_face(gl, GL_CCW);

        x3d_gl_use_program(gl, prog_scene);
        x3d_gl_uniform_matrix(gl, l_vp, 4u, 4u, 1, false, vp);
        float eye_v[3] = { eye.x, eye.y, eye.z };
        x3d_gl_uniform_f(gl, l_eye, 3u, 1, eye_v);

        float lpos[9] = {
            cosf(t * 1.1f) * 1.5f,  0.4f, sinf(t * 1.1f) * 1.5f,
            cosf(t * 0.9f + 2.1f) * 1.5f, -0.2f, sinf(t * 0.9f + 2.1f) * 1.5f,
            0.0f, 0.9f + 0.3f * sinf(t * 1.5f), 0.0f
        };
        float lcol[9] = {
            0.4f, 6.2f, 8.8f,   /* Electric Cyan */
            8.4f, 0.6f, 4.8f,   /* Hot Magenta   */
            8.0f, 4.2f, 0.6f    /* Solar Amber   */
        };
        x3d_gl_uniform_f(gl, l_lpos, 3u, 3, lpos);
        x3d_gl_uniform_f(gl, l_lcol, 3u, 3, lcol);

        /* 1a. Reflective Dark Neon-Grid Plaza Floor */
        {
            float ident[16];
            x3d_mat4_identity(ident);
            float alb[4] = { 0.16f, 0.18f, 0.24f, 2.0f };
            float emi[4] = { 0.0f,  0.0f,  0.0f,  48.0f };
            x3d_gl_bind_vertex_array(gl, flr_vao);
            x3d_gl_uniform_matrix(gl, l_model, 4u, 4u, 1, false, ident);
            x3d_gl_uniform_f(gl, l_albedo, 4u, 1, alb);
            x3d_gl_uniform_f(gl, l_emiss,  4u, 1, emi);
            x3d_gl_draw_elements(gl, GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, 0);
        }

        /* 1b. 8 Brushed-Metallic Architectural Pillars in Circular Colonnade */
        x3d_gl_bind_vertex_array(gl, cyl_vao);
        for (int p = 0; p < 8; ++p) {
            float ang = (float)p * (2.0f * X3D_PI / 8.0f);
            float tr[16];
            x3d_mat4_translation(tr, cosf(ang) * 3.25f, 0.0f, sinf(ang) * 3.25f);
            float alb[4] = { 0.34f, 0.38f, 0.46f, 0.0f };
            float emi[4] = { 0.0f,  0.0f,  0.0f,  64.0f };
            x3d_gl_uniform_matrix(gl, l_model, 4u, 4u, 1, false, tr);
            x3d_gl_uniform_f(gl, l_albedo, 4u, 1, alb);
            x3d_gl_uniform_f(gl, l_emiss,  4u, 1, emi);
            x3d_gl_draw_elements(gl, GL_TRIANGLES, CYL_INDICES, GL_UNSIGNED_SHORT, 0);
        }

        /* 1c. 3 Interlocking Tilted Animated HDR Emissive Neon Rings */
        static const float k_ring_hdr[3][4] = {
            { 0.30f, 5.20f, 7.60f, 1.0f }, /* Electric Cyan (HDR > 1.0) */
            { 7.20f, 0.45f, 4.10f, 1.0f }, /* Neon Magenta  (HDR > 1.0) */
            { 6.80f, 3.60f, 0.45f, 1.0f }  /* Solar Amber   (HDR > 1.0) */
        };
        static const float k_ring_scales[3] = { 1.05f, 0.84f, 0.64f };
        x3d_gl_bind_vertex_array(gl, tor_vao);
        for (int r = 0; r < 3; ++r) {
            float rot[16], sc[16], m[16];
            x3d_mat4_rot_euler(rot,
                               t * (0.75f + 0.25f * (float)r) + (float)r * 1.05f,
                               t * (0.55f - 0.30f * (float)r) + (float)r * 0.80f,
                               (float)r * 0.65f);
            float s = k_ring_scales[r];
            x3d_mat4_scale(sc, s, s, s);
            x3d_mat4_mul(m, rot, sc);

            float alb[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
            x3d_gl_uniform_matrix(gl, l_model, 4u, 4u, 1, false, m);
            x3d_gl_uniform_f(gl, l_albedo, 4u, 1, alb);
            x3d_gl_uniform_f(gl, l_emiss,  4u, 1, k_ring_hdr[r]);
            x3d_gl_draw_elements(gl, GL_TRIANGLES, TOR_INDICES, GL_UNSIGNED_SHORT, 0);
        }

        /* ==================================================================
         * Pass 2 & Pass 3: Separable Horizontal + Vertical Gaussian Blur
         * ================================================================== */
        x3d_gl_disable(gl, GL_DEPTH_TEST);
        x3d_gl_disable(gl, GL_CULL_FACE);
        x3d_gl_use_program(gl, prog_blur);
        x3d_gl_bind_vertex_array(gl, quad_vao);
        x3d_gl_viewport(gl, 0, 0, (X3dGLsizei)fbos.bw, (X3dGLsizei)fbos.bh);

        float step_h[2] = { 1.35f / (float)fbos.bw, 0.0f };
        float step_v[2] = { 0.0f, 1.35f / (float)fbos.bh };

        for (int iter = 0; iter < 2; ++iter) {
            /* Horizontal blur -> blur_fbo[0] */
            x3d_gl_active_texture(gl, GL_TEXTURE0);
            x3d_gl_bind_texture(gl, GL_TEXTURE_2D, 0u);
            x3d_gl_bind_framebuffer(gl, GL_FRAMEBUFFER, fbos.blur_fbo[0]);
            x3d_gl_bind_texture(gl, GL_TEXTURE_2D, (iter == 0) ? fbos.bright_tex : fbos.blur_tex[1]);
            x3d_gl_uniform_f(gl, l_blur_step, 2u, 1, step_h);
            x3d_gl_draw_arrays(gl, GL_TRIANGLE_STRIP, 0, 4);

            /* Vertical blur -> blur_fbo[1] */
            x3d_gl_bind_texture(gl, GL_TEXTURE_2D, 0u);
            x3d_gl_bind_framebuffer(gl, GL_FRAMEBUFFER, fbos.blur_fbo[1]);
            x3d_gl_bind_texture(gl, GL_TEXTURE_2D, fbos.blur_tex[0]);
            x3d_gl_uniform_f(gl, l_blur_step, 2u, 1, step_v);
            x3d_gl_draw_arrays(gl, GL_TRIANGLE_STRIP, 0, 4);
        }

        /* ==================================================================
         * Pass 4: HDR + Bloom ACES Filmic Tone Mapping Composite to FBO 0
         * ================================================================== */
        x3d_gl_bind_texture(gl, GL_TEXTURE_2D, 0u);
        x3d_gl_bind_framebuffer(gl, GL_FRAMEBUFFER, 0u);
        x3d_gl_viewport(gl, 0, 0, (X3dGLsizei)plat.width, (X3dGLsizei)plat.height);

        x3d_gl_use_program(gl, prog_comp);
        x3d_gl_active_texture(gl, GL_TEXTURE0);
        x3d_gl_bind_texture(gl, GL_TEXTURE_2D, fbos.hdr_tex);
        x3d_gl_active_texture(gl, GL_TEXTURE1);
        x3d_gl_bind_texture(gl, GL_TEXTURE_2D, fbos.blur_tex[1]);
        x3d_gl_draw_arrays(gl, GL_TRIANGLE_STRIP, 0, 4);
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
            !x3d_plat_verify_frame_rgba8(readback_rgba, plat.width, plat.height, "x3d_ex_mrt_bloom")) {
            goto cleanup;
        }
    }
    exit_code = 0;

cleanup:
    free(readback_rgba);
    destroy_bloom_fbos(gl, &fbos);
    x3d_gl_context_destroy(gl);
    x3d_plat_shutdown(&plat);
    if (!x3d_plat_verify_no_leaks(&tracker, "x3d_ex_mrt_bloom")) {
        return 1;
    }
    return exit_code;
}
