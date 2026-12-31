/* xuper3d | Standalone Shader Compiler 150+ Corpus, Security & Zero-Leak Suite | 2026-12-31
 * @link: https://shezw.com | @author: shezw | @email: hello@shezw.com */
#include "xuper3d/x3d_compiler.h"
#include "xuper3d/x3d_rhi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ==========================================================================
 * Strict Byte-Exact Zero-Leak Tracking Allocator
 * ========================================================================== */

typedef struct {
    size_t   size;
    uint64_t magic;
} TestAllocHdr;

typedef struct {
    size_t active_blocks;
    size_t active_bytes;
    size_t peak_bytes;
    size_t total_allocs;
    size_t size_mismatches;
} TestAllocStats;

#define TEST_ALLOC_MAGIC 0x5833445F54455354ULL

static void *test_alloc_fn(void *ud, size_t bytes)
{
    TestAllocStats *st = (TestAllocStats *)ud;
    size_t payload = bytes ? bytes : 1u;
    TestAllocHdr *h = (TestAllocHdr *)malloc(sizeof(TestAllocHdr) + payload);
    if (!h) return NULL;
    h->size = bytes;
    h->magic = TEST_ALLOC_MAGIC;
    st->active_blocks++;
    st->active_bytes += bytes;
    st->total_allocs++;
    if (st->active_bytes > st->peak_bytes) st->peak_bytes = st->active_bytes;
    return (void *)(h + 1);
}

static void *test_realloc_fn(void *ud, void *ptr, size_t old_bytes, size_t new_bytes)
{
    if (!ptr) return test_alloc_fn(ud, new_bytes);
    TestAllocStats *st = (TestAllocStats *)ud;
    TestAllocHdr *h = ((TestAllocHdr *)ptr) - 1;
    if (h->magic != TEST_ALLOC_MAGIC) {
        st->size_mismatches++;
    }
    (void)old_bytes;
    st->active_bytes -= h->size;
    size_t payload = new_bytes ? new_bytes : 1u;
    TestAllocHdr *nh = (TestAllocHdr *)realloc(h, sizeof(TestAllocHdr) + payload);
    if (!nh) {
        st->active_bytes += h->size;
        return NULL;
    }
    nh->size = new_bytes;
    st->active_bytes += new_bytes;
    if (st->active_bytes > st->peak_bytes) st->peak_bytes = st->active_bytes;
    return (void *)(nh + 1);
}

static void test_free_fn(void *ud, void *ptr, size_t bytes)
{
    if (!ptr) return;
    TestAllocStats *st = (TestAllocStats *)ud;
    TestAllocHdr *h = ((TestAllocHdr *)ptr) - 1;
    if (h->magic != TEST_ALLOC_MAGIC) {
        fprintf(stderr, "[ALLOC CORRUPTION] invalid magic on free (bytes=%zu)\n", bytes);
        st->size_mismatches++;
    }
    (void)bytes;
    h->magic = 0ULL;
    st->active_blocks--;
    st->active_bytes -= h->size;
    free(h);
}

/* ==========================================================================
 * Corpus Descriptor & Multi-Target Verification Harness
 * ========================================================================== */

typedef struct {
    const char    *name;
    X3dShaderLang  lang;
    X3dShaderStage stage;
    const char    *entry; /* NULL -> "main" */
    const char    *src;
} ShaderCase;

#define FAIL_AT(msg, ...) do { \
    fprintf(stderr, "[FAIL %s:%d] " msg "\n", __FILE__, __LINE__, ##__VA_ARGS__); \
    exit(1); \
} while (0)

#define CHECK_TRUE(cond, msg, ...) do { \
    if (!(cond)) FAIL_AT(msg, ##__VA_ARGS__); \
} while (0)

static void verify_positive_case(const X3dAllocator *al, X3dDevice *mtl_dev, const ShaderCase *tc)
{
    static const X3dTargetLang k_targets[4] = {
        X3D_TARGET_MSL,
        X3D_TARGET_SPIRV,
        X3D_TARGET_GLSL_ES3,
        X3D_TARGET_GLSL_330
    };
    static const char *const k_tnames[4] = { "MSL", "SPIR-V", "GLSL_ES3", "GLSL_330" };

    size_t slen = strlen(tc->src);
    for (int ti = 0; ti < 4; ++ti) {
        X3dCompileOptions opts;
        x3d_compile_options_init(&opts, tc->lang, tc->stage, k_targets[ti]);
        if (tc->entry) opts.entry_point = tc->entry;

        X3dCompileResult res;
        X3dStatus st = x3d_compile_shader(al, tc->src, slen, &opts, &res);
        if (st != X3D_OK) {
            FAIL_AT("Case '%s' -> %s failed (%s):\n%s",
                    tc->name, k_tnames[ti], x3d_status_str(st),
                    res.info_log ? res.info_log : "<no log>");
        }

        if (k_targets[ti] == X3D_TARGET_SPIRV) {
            CHECK_TRUE(res.spirv_words != NULL && res.spirv_word_count >= 5u,
                       "Case '%s' produced empty SPIR-V", tc->name);
            char verr[256] = {0};
            X3dStatus vst = x3d_spirv_verify(res.spirv_words, res.spirv_word_count, verr, sizeof(verr));
            CHECK_TRUE(vst == X3D_OK, "Case '%s' SPIR-V verify failed: %s", tc->name, verr);
        } else {
            CHECK_TRUE(res.text_code != NULL && res.text_len > 0u &&
                       strlen(res.text_code) == res.text_len,
                       "Case '%s' -> %s invalid text output", tc->name, k_tnames[ti]);
            if (k_targets[ti] == X3D_TARGET_MSL) {
                CHECK_TRUE(strstr(res.text_code, "#include <metal_stdlib>") != NULL,
                           "Case '%s' MSL missing metal_stdlib header", tc->name);
                const char *exp_ep = (tc->stage == X3D_STAGE_VERTEX) ? "x3d_vs_main" :
                                     ((tc->stage == X3D_STAGE_FRAGMENT) ? "x3d_fs_main" : "x3d_cs_main");
                CHECK_TRUE(strcmp(res.entry_name, exp_ep) == 0,
                           "Case '%s' MSL entry_name='%s' expected '%s'", tc->name, res.entry_name, exp_ep);
            } else {
                CHECK_TRUE(strcmp(res.entry_name, "main") == 0,
                           "Case '%s' GLSL entry_name='%s' expected 'main'", tc->name, res.entry_name);
                CHECK_TRUE(strncmp(res.text_code, "#version ", 9) == 0,
                           "Case '%s' GLSL missing #version directive", tc->name);
            }
        }

        x3d_compile_result_free(&res);
    }

    /* Live Apple Metal hardware library & function compilation when Metal backend is active */
    if (mtl_dev && mtl_dev->ops && mtl_dev->ops->create_shader_from_source) {
        X3dCompileOptions mopts;
        x3d_compile_options_init(&mopts, tc->lang, tc->stage, X3D_TARGET_MSL);
        if (tc->entry) mopts.entry_point = tc->entry;
        X3dShader *hw_sh = NULL;
        X3dCompileResult mres;
        memset(&mres, 0, sizeof(mres));
        X3dStatus mst = mtl_dev->ops->create_shader_from_source(mtl_dev, tc->src, slen, &mopts, &mres, &hw_sh);
        if (mst != X3D_OK || !hw_sh) {
            FAIL_AT("Case '%s' live Metal MTLLibrary compilation failed (%s):\n%s",
                    tc->name, x3d_status_str(mst), mres.text_code ? mres.text_code : "");
        }
        x3d_compile_result_free(&mres);
        mtl_dev->ops->destroy_shader(mtl_dev, hw_sh);
    }
}

/* ==========================================================================
 * Section A: 42 GLSL ES 1.00 (WebGL 1.0) Corpus Shaders
 * ========================================================================== */

static const ShaderCase k_es100_cases[] = {
    { "es100_01_min_vs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_VERTEX, NULL,
      "attribute vec4 a_pos;\nvoid main() { gl_Position = a_pos; }\n" },
    { "es100_02_min_fs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_FRAGMENT, NULL,
      "precision mediump float;\nvoid main() { gl_FragColor = vec4(1.0, 0.2, 0.4, 1.0); }\n" },
    { "es100_03_mvp_color_vs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_VERTEX, NULL,
      "attribute vec3 a_pos; attribute vec4 a_col; uniform mat4 u_mvp; varying vec4 v_col;\n"
      "void main() { v_col = a_col; gl_Position = u_mvp * vec4(a_pos, 1.0); }\n" },
    { "es100_04_varying_color_fs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_FRAGMENT, NULL,
      "precision mediump float; varying vec4 v_col; uniform float u_gain;\n"
      "void main() { gl_FragColor = v_col * u_gain; }\n" },
    { "es100_05_point_size_vs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_VERTEX, NULL,
      "attribute vec3 a_pos; attribute float a_size; uniform mat4 u_mvp;\n"
      "void main() { gl_Position = u_mvp * vec4(a_pos, 1.0); gl_PointSize = max(a_size, 1.0); }\n" },
    { "es100_06_point_coord_discard_fs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_FRAGMENT, NULL,
      "precision mediump float; uniform vec4 u_color;\n"
      "void main() {\n"
      "  vec2 d = gl_PointCoord - vec2(0.5);\n"
      "  if (dot(d, d) > 0.25) discard;\n"
      "  gl_FragColor = u_color;\n"
      "}\n" },
    { "es100_07_fragcoord_frontfacing_fs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_FRAGMENT, NULL,
      "precision highp float; uniform vec2 u_res;\n"
      "void main() {\n"
      "  vec2 uv = gl_FragCoord.xy / u_res;\n"
      "  vec3 c = gl_FrontFacing ? vec3(uv, 0.2) : vec3(0.2, uv);\n"
      "  gl_FragColor = vec4(c, 1.0);\n"
      "}\n" },
    { "es100_08_tex2d_fs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_FRAGMENT, NULL,
      "precision mediump float; uniform sampler2D u_tex; varying vec2 v_uv;\n"
      "void main() { gl_FragColor = texture2D(u_tex, v_uv); }\n" },
    { "es100_09_tex2d_bias_fs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_FRAGMENT, NULL,
      "precision mediump float; uniform sampler2D u_tex; varying vec2 v_uv;\n"
      "void main() { gl_FragColor = texture2D(u_tex, v_uv, -0.5); }\n" },
    { "es100_10_tex2d_proj3_fs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_FRAGMENT, NULL,
      "precision mediump float; uniform sampler2D u_tex; varying vec3 v_puv;\n"
      "void main() { gl_FragColor = texture2DProj(u_tex, v_puv); }\n" },
    { "es100_11_tex2d_proj4_fs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_FRAGMENT, NULL,
      "precision mediump float; uniform sampler2D u_tex; varying vec4 v_puv;\n"
      "void main() { gl_FragColor = texture2DProj(u_tex, v_puv); }\n" },
    { "es100_12_texcube_fs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_FRAGMENT, NULL,
      "precision mediump float; uniform samplerCube u_env; varying vec3 v_dir;\n"
      "void main() { gl_FragColor = textureCube(u_env, normalize(v_dir)); }\n" },
    { "es100_13_oes_derivatives_fs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_FRAGMENT, NULL,
      "#extension GL_OES_standard_derivatives : enable\n"
      "precision highp float; varying vec2 v_uv;\n"
      "void main() {\n"
      "  vec2 fw = fwidth(v_uv) + abs(dFdx(v_uv)) + abs(dFdy(v_uv));\n"
      "  gl_FragColor = vec4(fw, 0.0, 1.0);\n"
      "}\n" },
    { "es100_14_ext_texture_lod_fs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_FRAGMENT, NULL,
      "#extension GL_EXT_shader_texture_lod : enable\n"
      "precision mediump float; uniform sampler2D u_tex; uniform samplerCube u_cube; varying vec3 v_dir;\n"
      "void main() {\n"
      "  vec4 a = texture2DLodEXT(u_tex, v_dir.xy, 2.0);\n"
      "  vec4 b = textureCubeLodEXT(u_cube, v_dir, 1.0);\n"
      "  gl_FragColor = 0.5 * (a + b);\n"
      "}\n" },
    { "es100_15_ext_draw_buffers_fs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_FRAGMENT, NULL,
      "#extension GL_EXT_draw_buffers : require\n"
      "precision mediump float; varying vec3 v_n; varying vec4 v_c;\n"
      "void main() {\n"
      "  gl_FragData[0] = v_c;\n"
      "  gl_FragData[1] = vec4(normalize(v_n) * 0.5 + 0.5, 1.0);\n"
      "}\n" },
    { "es100_16_ext_frag_depth_fs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_FRAGMENT, NULL,
      "#extension GL_EXT_frag_depth : enable\n"
      "precision highp float; varying float v_depth;\n"
      "void main() { gl_FragColor = vec4(1.0); gl_FragDepthEXT = clamp(v_depth, 0.0, 1.0); }\n" },
    { "es100_17_pp_macros_vs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_VERTEX, NULL,
      "#define SCALE_POS(p, s) ((p) * (s))\n"
      "#define USE_OFFSET 1\n"
      "attribute vec3 a_pos; uniform float u_s;\n"
      "void main() {\n"
      "  vec3 p = SCALE_POS(a_pos, u_s);\n"
      "#ifdef USE_OFFSET\n"
      "  p += vec3(0.1, 0.2, 0.3);\n"
      "#endif\n"
      "  gl_Position = vec4(p, 1.0);\n"
      "}\n" },
    { "es100_18_pp_if_expr_fs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_FRAGMENT, NULL,
      "#define MODE 3\n"
      "precision mediump float;\n"
      "void main() {\n"
      "#if defined(MODE) && (MODE * 2 == 6)\n"
      "  gl_FragColor = vec4(0.0, 1.0, 0.0, 1.0);\n"
      "#else\n"
      "  gl_FragColor = vec4(1.0, 0.0, 0.0, 1.0);\n"
      "#endif\n"
      "}\n" },
    { "es100_19_lambert_vs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_VERTEX, NULL,
      "attribute vec3 a_pos; attribute vec3 a_nrm;\n"
      "uniform mat4 u_mvp; uniform mat3 u_nmat; uniform vec3 u_ldir;\n"
      "varying float v_ndotl;\n"
      "void main() {\n"
      "  v_ndotl = max(dot(normalize(u_nmat * a_nrm), normalize(u_ldir)), 0.0);\n"
      "  gl_Position = u_mvp * vec4(a_pos, 1.0);\n"
      "}\n" },
    { "es100_20_blinn_phong_fs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_FRAGMENT, NULL,
      "precision highp float; varying vec3 v_n; varying vec3 v_v;\n"
      "uniform vec3 u_l; uniform vec3 u_albedo;\n"
      "void main() {\n"
      "  vec3 n = normalize(v_n); vec3 l = normalize(u_l); vec3 v = normalize(v_v);\n"
      "  vec3 h = normalize(l + v);\n"
      "  float diff = max(dot(n, l), 0.0);\n"
      "  float spec = pow(max(dot(n, h), 0.0), 32.0);\n"
      "  gl_FragColor = vec4(u_albedo * (0.1 + diff) + vec3(spec), 1.0);\n"
      "}\n" },
    { "es100_21_tbn_vs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_VERTEX, NULL,
      "attribute vec3 a_pos; attribute vec3 a_n; attribute vec4 a_t; uniform mat4 u_m; uniform mat4 u_vp;\n"
      "varying vec3 v_t; varying vec3 v_b; varying vec3 v_n;\n"
      "void main() {\n"
      "  mat3 m3 = mat3(u_m);\n"
      "  v_n = normalize(m3 * a_n); v_t = normalize(m3 * a_t.xyz);\n"
      "  v_b = cross(v_n, v_t) * a_t.w;\n"
      "  gl_Position = u_vp * (u_m * vec4(a_pos, 1.0));\n"
      "}\n" },
    { "es100_22_tbn_fs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_FRAGMENT, NULL,
      "precision mediump float; uniform sampler2D u_nmap; varying vec2 v_uv;\n"
      "varying vec3 v_t; varying vec3 v_b; varying vec3 v_n;\n"
      "void main() {\n"
      "  vec3 tn = texture2D(u_nmap, v_uv).xyz * 2.0 - 1.0;\n"
      "  mat3 tbn = mat3(normalize(v_t), normalize(v_b), normalize(v_n));\n"
      "  vec3 wn = normalize(tbn * tn);\n"
      "  gl_FragColor = vec4(wn * 0.5 + 0.5, 1.0);\n"
      "}\n" },
    { "es100_23_skinning_clamped_vs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_VERTEX, NULL,
      "attribute vec3 a_pos; attribute vec4 a_idx; attribute vec4 a_w;\n"
      "uniform mat4 u_bones[16]; uniform mat4 u_vp;\n"
      "void main() {\n"
      "  vec4 p = vec4(a_pos, 1.0);\n"
      "  vec4 s = u_bones[int(a_idx.x)] * p * a_w.x + u_bones[int(a_idx.y)] * p * a_w.y +\n"
      "           u_bones[int(a_idx.z)] * p * a_w.z + u_bones[int(a_idx.w)] * p * a_w.w;\n"
      "  gl_Position = u_vp * s;\n"
      "}\n" },
    { "es100_24_fresnel_rim_fs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_FRAGMENT, NULL,
      "precision mediump float; varying vec3 v_n; varying vec3 v_v; uniform vec3 u_rim;\n"
      "void main() {\n"
      "  float f = pow(1.0 - clamp(dot(normalize(v_n), normalize(v_v)), 0.0, 1.0), 4.0);\n"
      "  gl_FragColor = vec4(u_rim * f, f);\n"
      "}\n" },
    { "es100_25_exp2_fog_fs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_FRAGMENT, NULL,
      "precision mediump float; varying float v_dist; uniform vec3 u_fog; uniform float u_dens;\n"
      "void main() {\n"
      "  float f = clamp(exp2(-u_dens * u_dens * v_dist * v_dist * 1.442695), 0.0, 1.0);\n"
      "  gl_FragColor = vec4(mix(u_fog, vec3(0.8, 0.9, 1.0), f), 1.0);\n"
      "}\n" },
    { "es100_26_reflect_refract_fs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_FRAGMENT, NULL,
      "precision mediump float; uniform samplerCube u_env; varying vec3 v_i; varying vec3 v_n;\n"
      "void main() {\n"
      "  vec3 n = faceforward(normalize(v_n), normalize(v_i), normalize(v_n));\n"
      "  vec3 r1 = reflect(normalize(v_i), n);\n"
      "  vec3 r2 = refract(normalize(v_i), n, 0.75);\n"
      "  gl_FragColor = mix(textureCube(u_env, r1), textureCube(u_env, r2), 0.5);\n"
      "}\n" },
    { "es100_27_mat_comp_mult_vs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_VERTEX, NULL,
      "attribute vec4 a_pos; uniform mat4 u_a;\n"
      "void main() { mat4 m = matrixCompMult(u_a, mat4(2.0)); gl_Position = m * a_pos; }\n" },
    { "es100_28_trunc_ctors_vs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_VERTEX, NULL,
      "attribute vec4 a_pos; uniform mat4 u_m;\n"
      "void main() { vec3 p3 = vec3(a_pos); mat3 m3 = mat3(u_m); gl_Position = vec4(m3 * p3, 1.0); }\n" },
    { "es100_29_scalar_mat2_vs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_VERTEX, NULL,
      "attribute vec2 a_pos; uniform float u_a; varying vec2 v_uv;\n"
      "void main() {\n"
      "  float c = cos(u_a), s = sin(u_a);\n"
      "  mat2 r = mat2(c, s, -s, c);\n"
      "  v_uv = r * a_pos;\n"
      "  gl_Position = vec4(v_uv, 0.0, 1.0);\n"
      "}\n" },
    { "es100_30_trig_wave_vs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_VERTEX, NULL,
      "attribute vec3 a_pos; uniform float u_deg;\n"
      "void main() {\n"
      "  float r = radians(u_deg); float d = degrees(r) * 0.001;\n"
      "  float y = sin(a_pos.x + r) + cos(a_pos.z + r) + 0.01 * tan(d);\n"
      "  gl_Position = vec4(a_pos.x, a_pos.y + y, a_pos.z, 1.0);\n"
      "}\n" },
    { "es100_31_invtrig_exp_fs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_FRAGMENT, NULL,
      "precision highp float; varying vec2 v_uv;\n"
      "void main() {\n"
      "  vec2 c = clamp(v_uv, -0.9, 0.9);\n"
      "  float a = asin(c.x) + acos(c.y) + atan(c.y, c.x) + atan(c.x);\n"
      "  float b = exp(c.x) + log(abs(c.y) + 1.0) + log2(abs(c.x) + 1.0) + sqrt(abs(a)) + inversesqrt(abs(a) + 1.0);\n"
      "  gl_FragColor = vec4(a * 0.1, b * 0.1, 0.5, 1.0);\n"
      "}\n" },
    { "es100_32_shaping_math_fs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_FRAGMENT, NULL,
      "precision mediump float; varying vec2 v_uv;\n"
      "void main() {\n"
      "  vec2 a = floor(v_uv * 4.0) + ceil(v_uv) + fract(v_uv * 8.0) + mod(v_uv, 0.25);\n"
      "  vec2 b = step(vec2(0.5), v_uv) * smoothstep(vec2(0.1), vec2(0.9), v_uv);\n"
      "  float s = sign(v_uv.x - 0.5) + min(a.x, b.x) + max(a.y, b.y);\n"
      "  gl_FragColor = vec4(a * 0.1, b.x * s, 1.0);\n"
      "}\n" },
    { "es100_33_vec_relational_fs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_FRAGMENT, NULL,
      "precision mediump float; varying vec3 v_a; varying vec3 v_b;\n"
      "void main() {\n"
      "  bvec3 lt = lessThan(v_a, v_b); bvec3 ge = greaterThanEqual(v_a, v_b);\n"
      "  bvec3 eq = equal(v_a, v_b); bvec3 ne = not(notEqual(v_a, v_b));\n"
      "  float v = (any(lt) && all(ge)) || any(eq) || any(ne) ? 1.0 : 0.25;\n"
      "  gl_FragColor = vec4(vec3(v), 1.0);\n"
      "}\n" },
    { "es100_34_for_blur_fs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_FRAGMENT, NULL,
      "precision mediump float; uniform sampler2D u_tex; varying vec2 v_uv;\n"
      "void main() {\n"
      "  vec4 acc = vec4(0.0);\n"
      "  for (int i = -2; i <= 2; ++i) {\n"
      "    acc += texture2D(u_tex, v_uv + vec2(float(i) * 0.005, 0.0));\n"
      "  }\n"
      "  gl_FragColor = acc * 0.2;\n"
      "}\n" },
    { "es100_35_while_dowhile_fs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_FRAGMENT, NULL,
      "precision mediump float; varying float v_x;\n"
      "void main() {\n"
      "  float t = 0.0; int i = 0;\n"
      "  while (i < 4) { t += v_x * 0.25; i++; }\n"
      "  do { t *= 0.9; i--; } while (i > 0);\n"
      "  gl_FragColor = vec4(t, t, t, 1.0);\n"
      "}\n" },
    { "es100_36_break_continue_fs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_FRAGMENT, NULL,
      "precision mediump float; uniform int u_stop;\n"
      "void main() {\n"
      "  float s = 0.0;\n"
      "  for (int i = 0; i < 10; i++) {\n"
      "    if (i == 2) continue;\n"
      "    if (i == u_stop) break;\n"
      "    s += float(i);\n"
      "  }\n"
      "  gl_FragColor = vec4(s * 0.05, 0.0, 0.0, 1.0);\n"
      "}\n" },
    { "es100_37_early_return_vs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_VERTEX, NULL,
      "attribute vec4 a_pos; uniform int u_bypass;\n"
      "void main() {\n"
      "  if (u_bypass != 0) { gl_Position = vec4(0.0, 0.0, 0.0, 1.0); return; }\n"
      "  gl_Position = a_pos;\n"
      "}\n" },
    { "es100_38_out_inout_swizzle_fs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_FRAGMENT, NULL,
      "precision mediump float; varying vec4 v_c;\n"
      "void make_pair(in float x, out vec2 o, inout vec2 io) { o = vec2(x, 1.0 - x); io = io.yx + o; }\n"
      "void main() {\n"
      "  vec4 r = v_c; vec2 tmp;\n"
      "  make_pair(0.25, tmp, r.xy);\n"
      "  gl_FragColor = vec4(r.xy + tmp, r.zw);\n"
      "}\n" },
    { "es100_39_proto_chain_fs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_FRAGMENT, NULL,
      "precision mediump float; varying vec2 v_uv;\n"
      "float f2(float x); float f1(float x);\n"
      "float f2(float x) { return sin(x); }\n"
      "float f1(float x) { return f2(x * 2.0) + 0.1; }\n"
      "void main() { gl_FragColor = vec4(f1(v_uv.x), f1(v_uv.y), 0.5, 1.0); }\n" },
    { "es100_40_nested_structs_fs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_FRAGMENT, NULL,
      "precision mediump float;\n"
      "struct Rim { vec3 col; float power; };\n"
      "struct Mat { vec3 base; float rough; Rim rim; };\n"
      "uniform Mat u_mat;\n"
      "void main() {\n"
      "  Mat m = Mat(u_mat.base * 0.5, u_mat.rough, Rim(vec3(1.0), 2.0));\n"
      "  gl_FragColor = vec4(m.base + m.rim.col * m.rough, 1.0);\n"
      "}\n" },
    { "es100_41_struct_array_uniform_fs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_FRAGMENT, NULL,
      "precision mediump float;\n"
      "struct PtLight { vec3 pos; float rad; vec3 col; };\n"
      "uniform PtLight u_lights[3]; varying vec3 v_wp;\n"
      "void main() {\n"
      "  vec3 acc = vec3(0.0);\n"
      "  for (int i = 0; i < 3; ++i) {\n"
      "    float d = length(u_lights[i].pos - v_wp);\n"
      "    acc += u_lights[i].col * clamp(1.0 - d / max(u_lights[i].rad, 0.01), 0.0, 1.0);\n"
      "  }\n"
      "  gl_FragColor = vec4(acc, 1.0);\n"
      "}\n" },
    { "es100_42_logical_xor_swizzles_fs", X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_FRAGMENT, NULL,
      "precision mediump float; varying vec4 v_c;\n"
      "void main() {\n"
      "  bool x = (v_c.r > 0.5) ^^ (v_c.g > 0.5);\n"
      "  vec4 o = v_c.abgr;\n"
      "  o.st = x ? v_c.pq : v_c.ts;\n"
      "  gl_FragColor = (o == v_c) ? vec4(1.0) : o;\n"
      "}\n" }
};

/* ==========================================================================
 * Section B: 48 GLSL ES 3.00 (WebGL 2.0) Corpus Shaders
 * ========================================================================== */

static const ShaderCase k_es300_cases[] = {
    { "es300_01_layout_in_vs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_VERTEX, NULL,
      "#version 300 es\n"
      "layout(location = 0) in vec3 a_pos;\n"
      "layout(location = 1) in vec2 a_uv;\n"
      "out vec2 v_uv;\n"
      "void main() { v_uv = a_uv; gl_Position = vec4(a_pos, 1.0); }\n" },
    { "es300_02_layout_out_fs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT, NULL,
      "#version 300 es\nprecision highp float;\n"
      "in vec2 v_uv;\nlayout(location = 0) out vec4 o_col;\n"
      "void main() { o_col = vec4(v_uv, 0.5, 1.0); }\n" },
    { "es300_03_fullscreen_vid_vs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_VERTEX, NULL,
      "#version 300 es\nout vec2 v_uv;\n"
      "void main() {\n"
      "  float x = float((gl_VertexID & 1) << 2) - 1.0;\n"
      "  float y = float((gl_VertexID & 2) << 1) - 1.0;\n"
      "  v_uv = vec2(x, y) * 0.5 + 0.5;\n"
      "  gl_Position = vec4(x, y, 0.0, 1.0);\n"
      "}\n" },
    { "es300_04_instanced_grid_vs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_VERTEX, NULL,
      "#version 300 es\nlayout(location = 0) in vec2 a_quad;\nuniform mat4 u_vp;\n"
      "void main() {\n"
      "  int gx = gl_InstanceID % 16; int gy = gl_InstanceID / 16;\n"
      "  vec3 p = vec3(a_quad + vec2(float(gx), float(gy)) * 2.0, float(gl_VertexID) * 0.01);\n"
      "  gl_Position = u_vp * vec4(p, 1.0);\n"
      "}\n" },
    { "es300_05_flat_int_out_vs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_VERTEX, NULL,
      "#version 300 es\nlayout(location = 0) in vec3 a_pos;\n"
      "flat out int v_iid; flat out uvec2 v_pair;\n"
      "void main() {\n"
      "  v_iid = gl_InstanceID;\n"
      "  v_pair = uvec2(uint(gl_VertexID), uint(gl_InstanceID) + 1u);\n"
      "  gl_Position = vec4(a_pos, 1.0);\n"
      "}\n" },
    { "es300_06_flat_int_in_fs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT, NULL,
      "#version 300 es\nprecision highp float; precision highp int;\n"
      "flat in int v_iid; flat in uvec2 v_pair;\nlayout(location = 0) out vec4 o_col;\n"
      "void main() {\n"
      "  o_col = vec4(float(v_iid & 7) / 7.0, float(v_pair.x & 3u) / 3.0, float(v_pair.y & 3u) / 3.0, 1.0);\n"
      "}\n" },
    { "es300_07_centroid_invariant_vs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_VERTEX, NULL,
      "#version 300 es\ninvariant gl_Position;\nlayout(location = 0) in vec4 a_pos;\n"
      "centroid out vec2 v_uv;\n"
      "void main() { v_uv = a_pos.xy; gl_Position = a_pos; }\n" },
    { "es300_08_centroid_fragdepth_fs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT, NULL,
      "#version 300 es\nprecision highp float;\ncentroid in vec2 v_uv;\n"
      "layout(location = 0) out vec4 o_col;\n"
      "void main() { o_col = vec4(v_uv, 0.0, 1.0); gl_FragDepth = clamp(v_uv.x, 0.0, 1.0); }\n" },
    { "es300_09_mrt4_gbuffer_fs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT, NULL,
      "#version 300 es\nprecision highp float;\nin vec3 v_pos; in vec3 v_nrm; in vec2 v_uv;\n"
      "layout(location = 0) out vec4 g_albedo;\nlayout(location = 1) out vec4 g_normal;\n"
      "layout(location = 2) out vec4 g_pos;\nlayout(location = 3) out vec4 g_meta;\n"
      "void main() {\n"
      "  g_albedo = vec4(v_uv, 0.5, 1.0);\n  g_normal = vec4(normalize(v_nrm), 1.0);\n"
      "  g_pos = vec4(v_pos, 1.0);\n  g_meta = vec4(0.2, 0.8, 0.0, 1.0);\n"
      "}\n" },
    { "es300_10_named_ubo_vs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_VERTEX, NULL,
      "#version 300 es\nlayout(location = 0) in vec3 a_pos;\n"
      "layout(std140) uniform CameraBlock { mat4 vp; vec3 eye; float exposure; } cam;\n"
      "out float v_exp;\n"
      "void main() { v_exp = cam.exposure; gl_Position = cam.vp * vec4(a_pos - cam.eye, 1.0); }\n" },
    { "es300_11_unnamed_ubo_fs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT, NULL,
      "#version 300 es\nprecision highp float;\n"
      "layout(std140) uniform SceneBlock { vec3 u_sun_dir; float u_sun_power; vec4 u_ambient; };\n"
      "in vec3 v_nrm;\nlayout(location = 0) out vec4 o_col;\n"
      "void main() {\n"
      "  float d = max(dot(normalize(v_nrm), normalize(u_sun_dir)), 0.0) * u_sun_power;\n"
      "  o_col = vec4(u_ambient.rgb + vec3(d), 1.0);\n"
      "}\n" },
    { "es300_12_multi_ubo_default_vs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_VERTEX, NULL,
      "#version 300 es\nlayout(location = 0) in vec3 a_pos;\n"
      "layout(std140) uniform FrameUBO { mat4 u_vp; } f_ubo;\n"
      "layout(std140) uniform ObjectUBO { mat4 u_world; vec4 u_tint; } o_ubo;\n"
      "uniform float u_push_scale;\nout vec4 v_tint;\n"
      "void main() {\n"
      "  v_tint = o_ubo.u_tint;\n"
      "  gl_Position = f_ubo.u_vp * (o_ubo.u_world * vec4(a_pos * u_push_scale, 1.0));\n"
      "}\n" },
    { "es300_13_row_major_ubo_vs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_VERTEX, NULL,
      "#version 300 es\nlayout(location = 0) in vec4 a_pos;\n"
      "layout(std140, row_major) uniform RowBlock { mat4 u_rm; layout(column_major) mat4 u_cm; };\n"
      "void main() { gl_Position = u_cm * (u_rm * a_pos); }\n" },
    { "es300_14_nonsquare_mats_vs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_VERTEX, NULL,
      "#version 300 es\nlayout(location = 0) in vec3 a_pos;\n"
      "uniform mat4x3 u_m43; uniform vec2 u_v2; uniform vec3 u_v3;\n"
      "void main() {\n"
      "  mat2x3 op = outerProduct(u_v3, u_v2);\n"
      "  mat3x2 tp = transpose(op);\n"
      "  vec3 p = u_m43 * vec4(a_pos, 1.0);\n"
      "  vec2 q = tp * p;\n"
      "  gl_Position = vec4(q, p.z, 1.0);\n"
      "}\n" },
    { "es300_15_det_inverse_fs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT, NULL,
      "#version 300 es\nprecision highp float;\n"
      "uniform mat2 u_m2; uniform mat3 u_m3; uniform mat4 u_m4;\n"
      "layout(location = 0) out vec4 o_col;\n"
      "void main() {\n"
      "  float d = determinant(u_m2) + determinant(u_m3) + determinant(u_m4);\n"
      "  vec2 r2 = inverse(u_m2) * vec2(1.0, 0.5);\n"
      "  vec3 r3 = inverse(u_m3) * vec3(r2, 1.0);\n"
      "  vec4 r4 = inverse(u_m4) * vec4(r3, 1.0);\n"
      "  o_col = r4 * (d != 0.0 ? 1.0 : 0.5);\n"
      "}\n" },
    { "es300_16_sampler3d_fs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT, NULL,
      "#version 300 es\nprecision highp float;\n"
      "uniform highp sampler3D u_vol; in vec3 v_uvw;\nlayout(location = 0) out vec4 o_col;\n"
      "void main() {\n"
      "  ivec3 sz = textureSize(u_vol, 0);\n"
      "  o_col = 0.5 * (texture(u_vol, v_uvw) + textureLod(u_vol, v_uvw, 1.0)) + vec4(float(sz.x) * 0.0001);\n"
      "}\n" },
    { "es300_17_sampler2d_array_fs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT, NULL,
      "#version 300 es\nprecision highp float;\n"
      "uniform highp sampler2DArray u_arr; in vec3 v_uvl;\nlayout(location = 0) out vec4 o_col;\n"
      "void main() {\n"
      "  ivec3 sz = textureSize(u_arr, 0);\n"
      "  vec4 a = texture(u_arr, v_uvl);\n"
      "  vec4 b = texelFetch(u_arr, ivec3(0, 0, clamp(int(v_uvl.z), 0, max(sz.z - 1, 0))), 0);\n"
      "  o_col = mix(a, b, 0.25);\n"
      "}\n" },
    { "es300_18_sampler2d_shadow_fs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT, NULL,
      "#version 300 es\nprecision highp float;\n"
      "uniform highp sampler2DShadow u_sh; in vec3 v_sc;\nlayout(location = 0) out vec4 o_col;\n"
      "void main() {\n"
      "  float s0 = texture(u_sh, v_sc);\n"
      "  float s1 = textureLod(u_sh, v_sc, 0.0);\n"
      "  o_col = vec4(vec3(0.5 * (s0 + s1)), 1.0);\n"
      "}\n" },
    { "es300_19_sampler_cube_shadow_fs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT, NULL,
      "#version 300 es\nprecision highp float;\n"
      "uniform highp samplerCubeShadow u_csh; in vec4 v_dir_d;\nlayout(location = 0) out vec4 o_col;\n"
      "void main() { float v = texture(u_csh, v_dir_d); o_col = vec4(vec3(v), 1.0); }\n" },
    { "es300_20_sampler_2d_array_shadow_fs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT, NULL,
      "#version 300 es\nprecision highp float;\n"
      "uniform highp sampler2DArrayShadow u_ash; in vec4 v_uvld;\nlayout(location = 0) out vec4 o_col;\n"
      "void main() { float v = texture(u_ash, v_uvld); o_col = vec4(vec3(v), 1.0); }\n" },
    { "es300_21_isampler2d_fs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT, NULL,
      "#version 300 es\nprecision highp float; precision highp int;\n"
      "uniform highp isampler2D u_itex;\nlayout(location = 0) out vec4 o_col;\n"
      "void main() {\n"
      "  ivec2 sz = textureSize(u_itex, 0);\n"
      "  ivec4 t = texelFetch(u_itex, min(ivec2(gl_FragCoord.xy), max(sz - ivec2(1), ivec2(0))), 0);\n"
      "  o_col = vec4(t) / 255.0;\n"
      "}\n" },
    { "es300_22_usampler2d_fs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT, NULL,
      "#version 300 es\nprecision highp float; precision highp int;\n"
      "uniform highp usampler2D u_utex; in vec2 v_uv;\nlayout(location = 0) out vec4 o_col;\n"
      "void main() {\n"
      "  uvec4 t = texture(u_utex, v_uv) + texelFetch(u_utex, ivec2(0), 0);\n"
      "  o_col = vec4(t) / 255.0;\n"
      "}\n" },
    { "es300_23_vertex_tex_fetch_vs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_VERTEX, NULL,
      "#version 300 es\nlayout(location = 0) in vec2 a_xz;\nuniform highp sampler2D u_hmap;\n"
      "void main() {\n"
      "  float h1 = texture(u_hmap, a_xz * 0.5 + 0.5).r;\n"
      "  float h2 = texelFetch(u_hmap, ivec2(0, 0), 0).r;\n"
      "  gl_Position = vec4(a_xz.x, h1 + h2 * 0.1, a_xz.y, 1.0);\n"
      "}\n" },
    { "es300_24_texture_grad_fs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT, NULL,
      "#version 300 es\nprecision highp float;\nuniform sampler2D u_tex; in vec2 v_uv;\n"
      "layout(location = 0) out vec4 o_col;\n"
      "void main() { o_col = textureGrad(u_tex, v_uv, dFdx(v_uv) * 0.5, dFdy(v_uv) * 0.5); }\n" },
    { "es300_25_texture_proj_lod_fs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT, NULL,
      "#version 300 es\nprecision highp float;\nuniform sampler2D u_tex; in vec4 v_p;\n"
      "layout(location = 0) out vec4 o_col;\n"
      "void main() { o_col = 0.5 * (textureProj(u_tex, v_p) + textureProjLod(u_tex, v_p, 1.0)); }\n" },
    { "es300_26_bitwise_uint_fs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT, NULL,
      "#version 300 es\nprecision highp float; precision highp int;\n"
      "uniform uint u_seed;\nlayout(location = 0) out vec4 o_col;\n"
      "void main() {\n"
      "  uint x = u_seed ^ 0x9E3779B9u;\n"
      "  x ^= (x << 13u); x ^= (x >> 17u); x &= ~0u; x |= 1u; x = x % 1024u;\n"
      "  o_col = vec4(float(x) / 1024.0, 0.2, 0.4, 1.0);\n"
      "}\n" },
    { "es300_27_hyperbolic_fs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT, NULL,
      "#version 300 es\nprecision highp float;\nin vec2 v_uv;\nlayout(location = 0) out vec4 o_col;\n"
      "void main() {\n"
      "  float x = clamp(v_uv.x, -0.5, 0.5);\n"
      "  float a = sinh(x) + cosh(x) + tanh(x);\n"
      "  float b = asinh(x) + acosh(1.5 + abs(x)) + atanh(x);\n"
      "  o_col = vec4(a * 0.1, b * 0.1, 0.5, 1.0);\n"
      "}\n" },
    { "es300_28_round_trunc_nan_fs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT, NULL,
      "#version 300 es\nprecision highp float;\nin vec2 v_uv;\nlayout(location = 0) out vec4 o_col;\n"
      "void main() {\n"
      "  vec2 r = round(v_uv * 10.0) + roundEven(v_uv * 5.0) + trunc(v_uv * 3.0);\n"
      "  float safe = (isnan(r.x) || isinf(r.y)) ? 0.0 : (r.x + r.y) * 0.02;\n"
      "  o_col = vec4(safe, 0.5, 0.5, 1.0);\n"
      "}\n" },
    { "es300_29_bitcasts_fs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT, NULL,
      "#version 300 es\nprecision highp float; precision highp int;\n"
      "in vec2 v_uv;\nlayout(location = 0) out vec4 o_col;\n"
      "void main() {\n"
      "  int bi = floatBitsToInt(v_uv.x); uint bu = floatBitsToUint(v_uv.y);\n"
      "  o_col = vec4(intBitsToFloat(bi), uintBitsToFloat(bu), 0.0, 1.0);\n"
      "}\n" },
    { "es300_30_pack_half_fs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT, NULL,
      "#version 300 es\nprecision highp float;\nin vec2 v_uv;\nlayout(location = 0) out vec4 o_col;\n"
      "void main() { uint p = packHalf2x16(v_uv); o_col = vec4(unpackHalf2x16(p), 0.0, 1.0); }\n" },
    { "es300_31_bool_mix_fs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT, NULL,
      "#version 300 es\nprecision highp float;\nin vec4 v_a; in vec4 v_b;\n"
      "layout(location = 0) out vec4 o_col;\n"
      "void main() { o_col = mix(v_a, v_b, greaterThan(v_a, v_b)); }\n" },
    { "es300_32_switch_signed_fs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT, NULL,
      "#version 300 es\nprecision highp float;\nuniform int u_mode;\n"
      "layout(location = 0) out vec4 o_col;\n"
      "void main() {\n"
      "  vec4 c = vec4(0.0);\n"
      "  switch (u_mode) {\n"
      "    case 0:\n    case 1: { float v = 0.5; c = vec4(v, 0.0, 0.0, 1.0); break; }\n"
      "    case 2: { float v = 0.9; c = vec4(0.0, v, 0.0, 1.0); break; }\n"
      "    default: c = vec4(0.0, 0.0, 1.0, 1.0); break;\n"
      "  }\n"
      "  o_col = c;\n"
      "}\n" },
    { "es300_33_switch_uint_fs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT, NULL,
      "#version 300 es\nprecision highp float;\nuniform uint u_op;\n"
      "layout(location = 0) out vec4 o_col;\n"
      "void main() {\n"
      "  switch (u_op) {\n"
      "    case 10u: o_col = vec4(1.0, 0.0, 0.0, 1.0); break;\n"
      "    default:  o_col = vec4(0.2, 0.4, 0.6, 1.0); break;\n"
      "  }\n"
      "}\n" },
    { "es300_34_array_ctor_assign_fs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT, NULL,
      "#version 300 es\nprecision highp float;\nuniform int u_i;\n"
      "layout(location = 0) out vec4 o_col;\n"
      "void main() {\n"
      "  float a[4] = float[4](0.1, 0.3, 0.6, 0.9);\n"
      "  float b[4]; b = a;\n"
      "  o_col = vec4(b[u_i], b[0], b[3], 1.0);\n"
      "}\n" },
    { "es300_35_struct_with_array_fs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT, NULL,
      "#version 300 es\nprecision highp float;\n"
      "struct Kernel { float w[3]; vec3 tint; };\n"
      "uniform Kernel u_k;\nlayout(location = 0) out vec4 o_col;\n"
      "void main() {\n"
      "  float s = u_k.w[0] + u_k.w[1] + u_k.w[2];\n"
      "  o_col = vec4(u_k.tint * s, 1.0);\n"
      "}\n" },
    { "es300_36_msl_keyword_collision_fs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT, NULL,
      "#version 300 es\nprecision highp float;\n"
      "uniform float u_x;\nlayout(location = 0) out vec4 o_col;\n"
      "float saturate(float device) { float half_v = device * 0.5; return clamp(half_v, 0.0, 1.0); }\n"
      "void main() {\n"
      "  float metal = saturate(u_x);\n"
      "  float kernel = metal * 0.5;\n"
      "  o_col = vec4(metal, kernel, 0.0, 1.0);\n"
      "}\n" },
    { "es300_37_mat4_attrib_vs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_VERTEX, NULL,
      "#version 300 es\nlayout(location = 0) in vec3 a_pos;\n"
      "layout(location = 2) in mat4 a_inst_world;\nuniform mat4 u_vp;\n"
      "void main() { gl_Position = u_vp * (a_inst_world * vec4(a_pos, 1.0)); }\n" },
    { "es300_38_array_varying_vs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_VERTEX, NULL,
      "#version 300 es\nlayout(location = 0) in vec4 a_pos;\nout vec4 v_arr[2];\n"
      "void main() { v_arr[0] = a_pos; v_arr[1] = a_pos * 0.5; gl_Position = a_pos; }\n" },
    { "es300_39_array_varying_fs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT, NULL,
      "#version 300 es\nprecision highp float;\nin vec4 v_arr[2];\n"
      "layout(location = 0) out vec4 o_col;\n"
      "void main() { o_col = v_arr[0] + v_arr[1]; }\n" },
    { "es300_40_depth_only_discard_fs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT, NULL,
      "#version 300 es\nprecision highp float;\nuniform sampler2D u_mask; in vec2 v_uv;\n"
      "void main() { if (texture(u_mask, v_uv).a < 0.5) discard; }\n" },
    { "es300_41_std140_vec3_float_pack_fs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT, NULL,
      "#version 300 es\nprecision highp float;\n"
      "uniform vec3 u_c0; uniform float u_a0; uniform vec3 u_c1; uniform float u_a1;\n"
      "layout(location = 0) out vec4 o_col;\n"
      "void main() { o_col = vec4(u_c0 * u_a0 + u_c1 * u_a1, 1.0); }\n" },
    { "es300_42_std140_mat2_arr_vs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_VERTEX, NULL,
      "#version 300 es\nlayout(location = 0) in vec2 a_pos;\n"
      "uniform mat2 u_m2; uniform vec2 u_offs[3]; uniform bool u_flip;\n"
      "void main() {\n"
      "  vec2 p = u_m2 * a_pos + u_offs[gl_VertexID & 3];\n"
      "  gl_Position = vec4(u_flip ? -p : p, 0.0, 1.0);\n"
      "}\n" },
    { "es300_43_sampler_array_fs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT, NULL,
      "#version 300 es\nprecision highp float;\n"
      "uniform sampler2D u_layers[2]; in vec2 v_uv;\nlayout(location = 0) out vec4 o_col;\n"
      "void main() { o_col = 0.5 * (texture(u_layers[0], v_uv) + texture(u_layers[1], v_uv)); }\n" },
    { "es300_44_nested_loop_continue_fs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT, NULL,
      "#version 300 es\nprecision highp float;\nuniform int u_skip;\n"
      "layout(location = 0) out vec4 o_col;\n"
      "void main() {\n"
      "  int sum = 0;\n"
      "  for (int y = 0; y < 3; ++y) {\n"
      "    for (int x = 0; x < 3; ++x) {\n"
      "      if (x == u_skip) continue;\n"
      "      sum += x + y;\n"
      "    }\n"
      "  }\n"
      "  o_col = vec4(float(sum) * 0.02, 0.1, 0.2, 1.0);\n"
      "}\n" },
    { "es300_45_inc_dec_comma_fs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT, NULL,
      "#version 300 es\nprecision highp float;\nlayout(location = 0) out vec4 o_col;\n"
      "void main() {\n"
      "  int a = 1, b = 5;\n"
      "  int c = (++a, b--) + (a++, --b);\n"
      "  o_col = vec4(float(c) * 0.05, float(a) * 0.1, float(b) * 0.1, 1.0);\n"
      "}\n" },
    { "es300_46_hex_octal_int_fs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT, NULL,
      "#version 300 es\nprecision highp float; precision highp int;\n"
      "layout(location = 0) out vec4 o_col;\n"
      "void main() {\n"
      "  int o = 077; uint h = 0xFFu; int sg = sign(-42);\n"
      "  o_col = vec4(float(o) / 64.0, float(h) / 255.0, float(sg + 1) * 0.5, 1.0);\n"
      "}\n" },
    { "es300_47_shadowed_scopes_fs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT, NULL,
      "#version 300 es\nprecision highp float;\nin vec2 v_uv;\n"
      "layout(location = 0) out vec4 o_col;\n"
      "void main() {\n"
      "  float x = v_uv.x;\n"
      "  { float x = v_uv.y * 2.0; o_col.x = x; }\n"
      "  { float x = v_uv.x + 0.5; o_col.y = x; }\n"
      "  o_col.zw = vec2(x, 1.0);\n"
      "}\n" },
    { "es300_48_const_array_lut_fs", X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT, NULL,
      "#version 300 es\nprecision highp float;\nuniform int u_idx;\n"
      "const vec3 k_pal[4] = vec3[4](vec3(1.0,0.0,0.0), vec3(0.0,1.0,0.0), vec3(0.0,0.0,1.0), vec3(1.0,1.0,0.0));\n"
      "layout(location = 0) out vec4 o_col;\n"
      "void main() { o_col = vec4(k_pal[u_idx], 1.0); }\n" }
};

/* ==========================================================================
 * Section C: 42 WGSL (WebGPU) Corpus Shaders (Vertex, Fragment & Compute)
 * ========================================================================== */

static const ShaderCase k_wgsl_cases[] = {
    { "wgsl_01_min_vs", X3D_SHADER_LANG_WGSL, X3D_STAGE_VERTEX, "vs_main",
      "@vertex fn vs_main(@location(0) pos: vec3<f32>) -> @builtin(position) vec4<f32> {\n"
      "  return vec4<f32>(pos, 1.0);\n"
      "}\n" },
    { "wgsl_02_min_fs", X3D_SHADER_LANG_WGSL, X3D_STAGE_FRAGMENT, "fs_main",
      "@fragment fn fs_main(@location(0) uv: vec2<f32>) -> @location(0) vec4<f32> {\n"
      "  return vec4<f32>(uv, 0.5, 1.0);\n"
      "}\n" },
    { "wgsl_03_struct_io_vs", X3D_SHADER_LANG_WGSL, X3D_STAGE_VERTEX, "main",
      "struct VsIn {\n"
      "  @location(0) pos: vec3<f32>,\n"
      "  @location(1) uv: vec2<f32>,\n"
      "  @builtin(vertex_index) vid: u32,\n"
      "  @builtin(instance_index) iid: u32,\n"
      "};\n"
      "struct VsOut {\n"
      "  @builtin(position) clip: vec4<f32>,\n"
      "  @location(0) uv: vec2<f32>,\n"
      "  @location(1) @interpolate(flat) id: u32,\n"
      "};\n"
      "@vertex fn main(in: VsIn) -> VsOut {\n"
      "  var out: VsOut;\n"
      "  out.clip = vec4<f32>(in.pos, 1.0);\n"
      "  out.uv = in.uv;\n"
      "  out.id = in.vid + in.iid;\n"
      "  return out;\n"
      "}\n" },
    { "wgsl_04_struct_mrt_fs", X3D_SHADER_LANG_WGSL, X3D_STAGE_FRAGMENT, "main",
      "struct FsIn {\n"
      "  @builtin(position) fpos: vec4<f32>,\n"
      "  @builtin(front_facing) front: bool,\n"
      "  @location(0) uv: vec2<f32>,\n"
      "  @location(1) @interpolate(flat) id: u32,\n"
      "};\n"
      "struct FsOut {\n"
      "  @location(0) c0: vec4<f32>,\n"
      "  @location(1) c1: vec4<f32>,\n"
      "};\n"
      "@fragment fn main(in: FsIn) -> FsOut {\n"
      "  var out: FsOut;\n"
      "  let side = select(0.25, 1.0, in.front);\n"
      "  out.c0 = vec4<f32>(in.uv * side, f32(in.id & 7u) / 7.0, 1.0);\n"
      "  out.c1 = in.fpos * 0.001;\n"
      "  return out;\n"
      "}\n" },
    { "wgsl_05_multientry_vs", X3D_SHADER_LANG_WGSL, X3D_STAGE_VERTEX, "vs_entry",
      "struct Vary { @builtin(position) pos: vec4<f32>, @location(0) col: vec3<f32> };\n"
      "@vertex fn vs_entry(@location(0) p: vec3<f32>) -> Vary {\n"
      "  var o: Vary; o.pos = vec4<f32>(p, 1.0); o.col = p * 0.5 + vec3<f32>(0.5); return o;\n"
      "}\n"
      "@fragment fn fs_entry(in: Vary) -> @location(0) vec4<f32> {\n"
      "  return vec4<f32>(in.col, 1.0);\n"
      "}\n" },
    { "wgsl_06_multientry_fs", X3D_SHADER_LANG_WGSL, X3D_STAGE_FRAGMENT, "fs_entry",
      "struct Vary { @builtin(position) pos: vec4<f32>, @location(0) col: vec3<f32> };\n"
      "@vertex fn vs_entry(@location(0) p: vec3<f32>) -> Vary {\n"
      "  var o: Vary; o.pos = vec4<f32>(p, 1.0); o.col = p * 0.5 + vec3<f32>(0.5); return o;\n"
      "}\n"
      "@fragment fn fs_entry(in: Vary) -> @location(0) vec4<f32> {\n"
      "  return vec4<f32>(in.col, 1.0);\n"
      "}\n" },
    { "wgsl_07_flat_centroid_vs", X3D_SHADER_LANG_WGSL, X3D_STAGE_VERTEX, "main",
      "struct Out {\n"
      "  @builtin(position) pos: vec4<f32>,\n"
      "  @location(0) @interpolate(perspective, centroid) uv: vec2<f32>,\n"
      "  @location(1) @interpolate(flat) mat_id: i32,\n"
      "};\n"
      "@vertex fn main(@location(0) p: vec3<f32>, @location(1) id: i32) -> Out {\n"
      "  var o: Out; o.pos = vec4<f32>(p, 1.0); o.uv = p.xy; o.mat_id = id; return o;\n"
      "}\n" },
    { "wgsl_08_flat_centroid_fs", X3D_SHADER_LANG_WGSL, X3D_STAGE_FRAGMENT, "main",
      "@fragment fn main(@location(0) @interpolate(perspective, centroid) uv: vec2<f32>,\n"
      "                  @location(1) @interpolate(flat) mat_id: i32) -> @location(0) vec4<f32> {\n"
      "  return vec4<f32>(uv, f32(mat_id) * 0.1, 1.0);\n"
      "}\n" },
    { "wgsl_09_frag_depth_discard_fs", X3D_SHADER_LANG_WGSL, X3D_STAGE_FRAGMENT, "main",
      "struct FsOut { @location(0) col: vec4<f32>, @builtin(frag_depth) depth: f32 };\n"
      "@fragment fn main(@location(0) uv: vec2<f32>) -> FsOut {\n"
      "  if (uv.x < 0.05) { discard; }\n"
      "  var o: FsOut; o.col = vec4<f32>(uv, 0.0, 1.0); o.depth = clamp(uv.y, 0.0, 1.0); return o;\n"
      "}\n" },
    { "wgsl_10_ubo_struct_vs", X3D_SHADER_LANG_WGSL, X3D_STAGE_VERTEX, "main",
      "struct Camera { vp: mat4x4<f32>, eye: vec3<f32>, time: f32 };\n"
      "@group(0) @binding(0) var<uniform> cam: Camera;\n"
      "@vertex fn main(@location(0) pos: vec3<f32>) -> @builtin(position) vec4<f32> {\n"
      "  return cam.vp * vec4<f32>(pos + cam.eye * cam.time * 0.01, 1.0);\n"
      "}\n" },
    { "wgsl_11_multi_group_storage_vs", X3D_SHADER_LANG_WGSL, X3D_STAGE_VERTEX, "main",
      "struct Scene { vp: mat4x4<f32> };\n"
      "struct Instances { matrices: array<mat4x4<f32>> };\n"
      "@group(0) @binding(0) var<uniform> scene: Scene;\n"
      "@group(1) @binding(0) var<storage, read> inst: Instances;\n"
      "@vertex fn main(@location(0) pos: vec3<f32>, @builtin(instance_index) iid: u32) -> @builtin(position) vec4<f32> {\n"
      "  let m = inst.matrices[iid];\n"
      "  return scene.vp * (m * vec4<f32>(pos, 1.0));\n"
      "}\n" },
    { "wgsl_12_tex2d_sample_bias_fs", X3D_SHADER_LANG_WGSL, X3D_STAGE_FRAGMENT, "main",
      "@group(0) @binding(0) var t_diff: texture_2d<f32>;\n"
      "@group(0) @binding(1) var s_diff: sampler;\n"
      "@fragment fn main(@location(0) uv: vec2<f32>) -> @location(0) vec4<f32> {\n"
      "  return 0.5 * (textureSample(t_diff, s_diff, uv) + textureSampleBias(t_diff, s_diff, uv, -0.5));\n"
      "}\n" },
    { "wgsl_13_tex2d_level_grad_fs", X3D_SHADER_LANG_WGSL, X3D_STAGE_FRAGMENT, "main",
      "@group(0) @binding(0) var t: texture_2d<f32>;\n"
      "@group(0) @binding(1) var s: sampler;\n"
      "@fragment fn main(@location(0) uv: vec2<f32>) -> @location(0) vec4<f32> {\n"
      "  let a = textureSampleLevel(t, s, uv, 1.0);\n"
      "  let b = textureSampleGrad(t, s, uv, dpdx(uv), dpdy(uv));\n"
      "  return mix(a, b, 0.5);\n"
      "}\n" },
    { "wgsl_14_tex3d_dim_fs", X3D_SHADER_LANG_WGSL, X3D_STAGE_FRAGMENT, "main",
      "@group(0) @binding(0) var t3: texture_3d<f32>;\n"
      "@group(0) @binding(1) var s3: sampler;\n"
      "@fragment fn main(@location(0) uvw: vec3<f32>) -> @location(0) vec4<f32> {\n"
      "  let dim = textureDimensions(t3, 0u);\n"
      "  return textureSample(t3, s3, uvw) + vec4<f32>(f32(dim.x) * 0.0001);\n"
      "}\n" },
    { "wgsl_15_texcube_fs", X3D_SHADER_LANG_WGSL, X3D_STAGE_FRAGMENT, "main",
      "@group(0) @binding(0) var tc: texture_cube<f32>;\n"
      "@group(0) @binding(1) var sc: sampler;\n"
      "@fragment fn main(@location(0) dir: vec3<f32>) -> @location(0) vec4<f32> {\n"
      "  return 0.5 * (textureSample(tc, sc, dir) + textureSampleLevel(tc, sc, dir, 2.0));\n"
      "}\n" },
    { "wgsl_16_tex2d_array_fs", X3D_SHADER_LANG_WGSL, X3D_STAGE_FRAGMENT, "main",
      "@group(0) @binding(0) var ta: texture_2d_array<f32>;\n"
      "@group(0) @binding(1) var sa: sampler;\n"
      "@fragment fn main(@location(0) uv: vec2<f32>) -> @location(0) vec4<f32> {\n"
      "  let dim = textureDimensions(ta, 0u);\n"
      "  let c0 = textureSample(ta, sa, uv, 1i);\n"
      "  let c1 = textureLoad(ta, vec2<i32>(0, 0), 0i, 0i);\n"
      "  return (c0 + c1) * select(1.0, 0.5, dim.x > 0u);\n"
      "}\n" },
    { "wgsl_17_depth2d_compare_fs", X3D_SHADER_LANG_WGSL, X3D_STAGE_FRAGMENT, "main",
      "@group(0) @binding(0) var td: texture_depth_2d;\n"
      "@group(0) @binding(1) var sc: sampler_comparison;\n"
      "@fragment fn main(@location(0) sc_pos: vec3<f32>) -> @location(0) vec4<f32> {\n"
      "  let v0 = textureSampleCompare(td, sc, sc_pos.xy, sc_pos.z);\n"
      "  let v1 = textureSampleCompareLevel(td, sc, sc_pos.xy, sc_pos.z);\n"
      "  return vec4<f32>(vec3<f32>(0.5 * (v0 + v1)), 1.0);\n"
      "}\n" },
    { "wgsl_18_depth_cube_compare_fs", X3D_SHADER_LANG_WGSL, X3D_STAGE_FRAGMENT, "main",
      "@group(0) @binding(0) var td: texture_depth_cube;\n"
      "@group(0) @binding(1) var sc: sampler_comparison;\n"
      "@fragment fn main(@location(0) dir: vec3<f32>) -> @location(0) vec4<f32> {\n"
      "  let v = textureSampleCompare(td, sc, normalize(dir), 0.5);\n"
      "  return vec4<f32>(v, v, v, 1.0);\n"
      "}\n" },
    { "wgsl_19_depth_array_compare_fs", X3D_SHADER_LANG_WGSL, X3D_STAGE_FRAGMENT, "main",
      "@group(0) @binding(0) var td: texture_depth_2d_array;\n"
      "@group(0) @binding(1) var sc: sampler_comparison;\n"
      "@fragment fn main(@location(0) uv: vec2<f32>) -> @location(0) vec4<f32> {\n"
      "  let v = textureSampleCompare(td, sc, uv, 0i, 0.5);\n"
      "  return vec4<f32>(vec3<f32>(v), 1.0);\n"
      "}\n" },
    { "wgsl_20_depth2d_unfiltered_load_fs", X3D_SHADER_LANG_WGSL, X3D_STAGE_FRAGMENT, "main",
      "@group(0) @binding(0) var td: texture_depth_2d;\n"
      "@group(0) @binding(1) var s: sampler;\n"
      "@fragment fn main(@location(0) uv: vec2<f32>) -> @location(0) vec4<f32> {\n"
      "  let d0 = textureSampleLevel(td, s, uv, 0i);\n"
      "  let d1 = textureLoad(td, vec2<i32>(0, 0), 0i);\n"
      "  return vec4<f32>(d0, d1, 0.0, 1.0);\n"
      "}\n" },
    { "wgsl_21_uint_int_texload_fs", X3D_SHADER_LANG_WGSL, X3D_STAGE_FRAGMENT, "main",
      "@group(0) @binding(0) var tu: texture_2d<u32>;\n"
      "@group(0) @binding(1) var ti: texture_2d<i32>;\n"
      "@fragment fn main(@builtin(position) p: vec4<f32>) -> @location(0) vec4<f32> {\n"
      "  let c = vec2<i32>(p.xy);\n"
      "  let u = textureLoad(tu, c, 0i);\n"
      "  let s = textureLoad(ti, c, 0i);\n"
      "  return (vec4<f32>(u) + vec4<f32>(s)) / 255.0;\n"
      "}\n" },
    { "wgsl_22_const_alias_inferred_fs", X3D_SHADER_LANG_WGSL, X3D_STAGE_FRAGMENT, "main",
      "alias Color3 = vec3<f32>;\n"
      "const kGain = 0.75;\n"
      "const kMask = 0xFFu;\n"
      "@fragment fn main(@location(0) uv: vec2<f32>) -> @location(0) vec4<f32> {\n"
      "  let c: Color3 = vec3(uv.x, uv.y, f32(kMask & 3u) * 0.25) * kGain;\n"
      "  return vec4(c, 1.0);\n"
      "}\n" },
    { "wgsl_23_ptr_params_and_let_fs", X3D_SHADER_LANG_WGSL, X3D_STAGE_FRAGMENT, "main",
      "fn bump(p: ptr<function, f32>, delta: f32) { *p = *p + delta; }\n"
      "@fragment fn main(@location(0) uv: vec2<f32>) -> @location(0) vec4<f32> {\n"
      "  var acc: f32 = uv.x;\n"
      "  let alias_p = &acc;\n"
      "  *alias_p = *alias_p * 2.0;\n"
      "  bump(&acc, uv.y);\n"
      "  return vec4<f32>(acc, 0.0, 0.0, 1.0);\n"
      "}\n" },
    { "wgsl_24_private_var_helpers_fs", X3D_SHADER_LANG_WGSL, X3D_STAGE_FRAGMENT, "main",
      "var<private> g_acc: vec3<f32> = vec3<f32>(0.1, 0.2, 0.3);\n"
      "fn add_tint(v: vec2<f32>) { g_acc += vec3<f32>(v, 0.1); }\n"
      "@fragment fn main(@location(0) uv: vec2<f32>) -> @location(0) vec4<f32> {\n"
      "  add_tint(uv);\n"
      "  return vec4<f32>(g_acc, 1.0);\n"
      "}\n" },
    { "wgsl_25_loop_continuing_fs", X3D_SHADER_LANG_WGSL, X3D_STAGE_FRAGMENT, "main",
      "@fragment fn main(@location(0) uv: vec2<f32>) -> @location(0) vec4<f32> {\n"
      "  var i: i32 = 0;\n"
      "  var sum: f32 = 0.0;\n"
      "  loop {\n"
      "    if (i == 2) { continue; }\n"
      "    sum += uv.x * 0.1;\n"
      "    continuing {\n"
      "      i += 1;\n"
      "      break if i >= 6;\n"
      "    }\n"
      "  }\n"
      "  return vec4<f32>(sum, uv.y, 0.0, 1.0);\n"
      "}\n" },
    { "wgsl_26_switch_multicase_fs", X3D_SHADER_LANG_WGSL, X3D_STAGE_FRAGMENT, "main",
      "@fragment fn main(@location(0) @interpolate(flat) mode: i32) -> @location(0) vec4<f32> {\n"
      "  var c = vec3<f32>(0.0);\n"
      "  switch (mode) {\n"
      "    case 0, 1: { c = vec3<f32>(1.0, 0.2, 0.0); }\n"
      "    case 2:    { c = vec3<f32>(0.0, 1.0, 0.2); }\n"
      "    default:   { c = vec3<f32>(0.2, 0.4, 1.0); }\n"
      "  }\n"
      "  return vec4<f32>(c, 1.0);\n"
      "}\n" },
    { "wgsl_27_vec_select_relational_fs", X3D_SHADER_LANG_WGSL, X3D_STAGE_FRAGMENT, "main",
      "@fragment fn main(@location(0) a: vec3<f32>, @location(1) b: vec3<f32>) -> @location(0) vec4<f32> {\n"
      "  let m = a < b;\n"
      "  let r = select(a, b, m);\n"
      "  let ok = select(0.5, 1.0, any(a == b) || all(!m));\n"
      "  return vec4<f32>(r * ok, 1.0);\n"
      "}\n" },
    { "wgsl_28_bitcast_fs", X3D_SHADER_LANG_WGSL, X3D_STAGE_FRAGMENT, "main",
      "@fragment fn main(@location(0) uv: vec2<f32>) -> @location(0) vec4<f32> {\n"
      "  let u = bitcast<vec2<u32>>(uv);\n"
      "  let s = bitcast<i32>(uv.x);\n"
      "  let f = bitcast<vec2<f32>>(u);\n"
      "  return vec4<f32>(f, bitcast<f32>(s), 1.0);\n"
      "}\n" },
    { "wgsl_29_pack_unpack_all_fs", X3D_SHADER_LANG_WGSL, X3D_STAGE_FRAGMENT, "main",
      "@fragment fn main(@location(0) c: vec4<f32>) -> @location(0) vec4<f32> {\n"
      "  let h = unpack2x16float(pack2x16float(c.xy));\n"
      "  let u = unpack4x8unorm(pack4x8unorm(c));\n"
      "  let s = unpack4x8snorm(pack4x8snorm(c));\n"
      "  return (u + s) * 0.5 + vec4<f32>(h, 0.0, 0.0) * 0.01;\n"
      "}\n" },
    { "wgsl_30_math_deriv_fmod_fs", X3D_SHADER_LANG_WGSL, X3D_STAGE_FRAGMENT, "main",
      "@fragment fn main(@location(0) uv: vec2<f32>) -> @location(0) vec4<f32> {\n"
      "  let ang = atan2(uv.y, uv.x) + radians(degrees(0.5));\n"
      "  let m = fma(uv, vec2<f32>(2.0), vec2<f32>(0.1)) % vec2<f32>(0.5);\n"
      "  let d = fwidth(uv) + abs(dpdx(uv)) + abs(dpdy(uv));\n"
      "  let s = saturate(ang * inverseSqrt(dot(m, m) + 1.0));\n"
      "  return vec4<f32>(m + d, s, 1.0);\n"
      "}\n" },
    { "wgsl_31_cs_saxpy", X3D_SHADER_LANG_WGSL, X3D_STAGE_COMPUTE, "main",
      "struct Params { alpha: f32 };\n"
      "@group(0) @binding(0) var<uniform> p: Params;\n"
      "@group(0) @binding(1) var<storage, read> x: array<f32>;\n"
      "@group(0) @binding(2) var<storage, read_write> y: array<f32>;\n"
      "@compute @workgroup_size(64, 1, 1)\n"
      "fn main(@builtin(global_invocation_id) gid: vec3<u32>) {\n"
      "  let i = gid.x;\n"
      "  if (i < arrayLength(&y)) {\n"
      "    y[i] = p.alpha * x[i] + y[i];\n"
      "  }\n"
      "}\n" },
    { "wgsl_32_cs_tiled_transpose", X3D_SHADER_LANG_WGSL, X3D_STAGE_COMPUTE, "main",
      "var<workgroup> tile: array<f32, 256>;\n"
      "@group(0) @binding(0) var<storage, read> src: array<f32>;\n"
      "@group(0) @binding(1) var<storage, read_write> dst: array<f32>;\n"
      "@compute @workgroup_size(16, 16, 1)\n"
      "fn main(@builtin(local_invocation_id) lid: vec3<u32>,\n"
      "        @builtin(workgroup_id) wgid: vec3<u32>) {\n"
      "  let gx = wgid.x * 16u + lid.x;\n"
      "  let gy = wgid.y * 16u + lid.y;\n"
      "  tile[lid.y * 16u + lid.x] = src[gy * 64u + gx];\n"
      "  workgroupBarrier();\n"
      "  let ox = wgid.y * 16u + lid.x;\n"
      "  let oy = wgid.x * 16u + lid.y;\n"
      "  dst[oy * 64u + ox] = tile[lid.x * 16u + lid.y];\n"
      "}\n" },
    { "wgsl_33_cs_reduction_builtins", X3D_SHADER_LANG_WGSL, X3D_STAGE_COMPUTE, "main",
      "var<workgroup> sdata: array<f32, 64>;\n"
      "@group(0) @binding(0) var<storage, read> inp: array<f32>;\n"
      "@group(0) @binding(1) var<storage, read_write> outp: array<f32>;\n"
      "@compute @workgroup_size(64)\n"
      "fn main(@builtin(global_invocation_id) gid: vec3<u32>,\n"
      "        @builtin(local_invocation_index) tid: u32,\n"
      "        @builtin(workgroup_id) wid: vec3<u32>,\n"
      "        @builtin(num_workgroups) nwg: vec3<u32>) {\n"
      "  sdata[tid] = inp[gid.x] + f32(nwg.x) * 0.0;\n"
      "  workgroupBarrier();\n"
      "  var s: u32 = 32u;\n"
      "  while (s > 0u) {\n"
      "    if (tid < s) { sdata[tid] += sdata[tid + s]; }\n"
      "    workgroupBarrier();\n"
      "    s = s >> 1u;\n"
      "  }\n"
      "  if (tid == 0u) { outp[wid.x] = sdata[0]; }\n"
      "}\n" },
    { "wgsl_34_cs_struct_array_length", X3D_SHADER_LANG_WGSL, X3D_STAGE_COMPUTE, "main",
      "struct Buf { scale: f32, data: array<vec4<f32>> };\n"
      "@group(0) @binding(0) var<storage, read_write> b: Buf;\n"
      "@compute @workgroup_size(32)\n"
      "fn main(@builtin(global_invocation_id) gid: vec3<u32>) {\n"
      "  let n = arrayLength(&b.data);\n"
      "  if (gid.x < n) {\n"
      "    b.data[gid.x] = b.data[gid.x] * b.scale;\n"
      "  }\n"
      "}\n" },
    { "wgsl_35_cs_atomics_u32", X3D_SHADER_LANG_WGSL, X3D_STAGE_COMPUTE, "main",
      "struct Counters { a: atomic<u32>, b: atomic<u32> };\n"
      "@group(0) @binding(0) var<storage, read_write> c: Counters;\n"
      "@compute @workgroup_size(32)\n"
      "fn main(@builtin(local_invocation_index) tid: u32) {\n"
      "  if (tid == 0u) { atomicStore(&c.a, 0u); }\n"
      "  storageBarrier();\n"
      "  let r0 = atomicAdd(&c.a, 1u) + atomicSub(&c.b, 1u);\n"
      "  let r1 = atomicMax(&c.a, tid) + atomicMin(&c.b, tid);\n"
      "  let r2 = atomicAnd(&c.a, 0xFFFFu) + atomicOr(&c.b, 1u) + atomicXor(&c.a, tid);\n"
      "  let r3 = atomicExchange(&c.b, atomicLoad(&c.a) + r0 + r1 + r2);\n"
      "  if (r3 == 999999u) { atomicStore(&c.a, 1u); }\n"
      "}\n" },
    { "wgsl_36_cs_atomics_i32_wg", X3D_SHADER_LANG_WGSL, X3D_STAGE_COMPUTE, "main",
      "var<workgroup> wg_acc: atomic<i32>;\n"
      "@group(0) @binding(0) var<storage, read_write> out_v: array<i32>;\n"
      "@compute @workgroup_size(32)\n"
      "fn main(@builtin(local_invocation_index) tid: u32) {\n"
      "  if (tid == 0u) { atomicStore(&wg_acc, 0i); }\n"
      "  workgroupBarrier();\n"
      "  let prev = atomicAdd(&wg_acc, i32(tid)) - atomicSub(&wg_acc, 1i);\n"
      "  workgroupBarrier();\n"
      "  if (tid == 0u) { out_v[0] = atomicLoad(&wg_acc) + prev * 0i; }\n"
      "}\n" },
    { "wgsl_37_cs_storage_tex_write", X3D_SHADER_LANG_WGSL, X3D_STAGE_COMPUTE, "main",
      "@group(0) @binding(0) var out_img: texture_storage_2d<rgba8unorm, write>;\n"
      "@compute @workgroup_size(8, 8, 1)\n"
      "fn main(@builtin(global_invocation_id) gid: vec3<u32>) {\n"
      "  let dim = textureDimensions(out_img);\n"
      "  if (gid.x < dim.x && gid.y < dim.y) {\n"
      "    let uv = vec2<f32>(gid.xy) / vec2<f32>(dim);\n"
      "    textureStore(out_img, vec2<i32>(gid.xy), vec4<f32>(uv, 0.5, 1.0));\n"
      "  }\n"
      "}\n" },
    { "wgsl_38_cs_particles_vec3_pack", X3D_SHADER_LANG_WGSL, X3D_STAGE_COMPUTE, "main",
      "struct Particle { pos: vec3<f32>, mass: f32, vel: vec3<f32>, life: f32 };\n"
      "struct Sim { dt: f32, gravity: vec3<f32> };\n"
      "@group(0) @binding(0) var<uniform> sim: Sim;\n"
      "@group(0) @binding(1) var<storage, read_write> pts: array<Particle>;\n"
      "@compute @workgroup_size(64)\n"
      "fn main(@builtin(global_invocation_id) gid: vec3<u32>) {\n"
      "  let i = gid.x;\n"
      "  if (i < arrayLength(&pts)) {\n"
      "    var p = pts[i];\n"
      "    p.vel += sim.gravity * (sim.dt / max(p.mass, 0.01));\n"
      "    p.pos += p.vel * sim.dt;\n"
      "    p.life -= sim.dt;\n"
      "    pts[i] = p;\n"
      "  }\n"
      "}\n" },
    { "wgsl_39_vs_tex_fetch", X3D_SHADER_LANG_WGSL, X3D_STAGE_VERTEX, "main",
      "@group(0) @binding(0) var hmap: texture_2d<f32>;\n"
      "@group(0) @binding(1) var hsmp: sampler;\n"
      "@vertex fn main(@location(0) xz: vec2<f32>) -> @builtin(position) vec4<f32> {\n"
      "  let h0 = textureSampleLevel(hmap, hsmp, xz * 0.5 + 0.5, 0.0).x;\n"
      "  let h1 = textureLoad(hmap, vec2<i32>(0, 0), 0i).x;\n"
      "  return vec4<f32>(xz.x, h0 + h1 * 0.1, xz.y, 1.0);\n"
      "}\n" },
    { "wgsl_40_mat_transpose_det_vs", X3D_SHADER_LANG_WGSL, X3D_STAGE_VERTEX, "main",
      "struct Ubo { m: mat3x3<f32> };\n"
      "@group(0) @binding(0) var<uniform> u: Ubo;\n"
      "@vertex fn main(@location(0) p: vec3<f32>) -> @builtin(position) vec4<f32> {\n"
      "  let d = determinant(u.m);\n"
      "  let q = transpose(u.m) * p;\n"
      "  return vec4<f32>(q * select(0.5, 1.0, d != 0.0), 1.0);\n"
      "}\n" },
    { "wgsl_41_dyn_array_clamp_fs", X3D_SHADER_LANG_WGSL, X3D_STAGE_FRAGMENT, "main",
      "@fragment fn main(@location(0) @interpolate(flat) idx: i32) -> @location(0) vec4<f32> {\n"
      "  var lut = array<vec3<f32>, 4>(\n"
      "    vec3<f32>(1.0, 0.0, 0.0), vec3<f32>(0.0, 1.0, 0.0),\n"
      "    vec3<f32>(0.0, 0.0, 1.0), vec3<f32>(1.0, 1.0, 0.0));\n"
      "  lut[idx] = lut[idx] * 0.5;\n"
      "  return vec4<f32>(lut[idx], 1.0);\n"
      "}\n" },
    { "wgsl_42_zero_init_locals_fs", X3D_SHADER_LANG_WGSL, X3D_STAGE_FRAGMENT, "main",
      "struct Pair { a: vec2<f32>, b: vec2<f32> };\n"
      "@fragment fn main(@location(0) uv: vec2<f32>) -> @location(0) vec4<f32> {\n"
      "  var arr: array<vec4<f32>, 2>;\n"
      "  var pr: Pair;\n"
      "  return arr[0] + arr[1] + vec4<f32>(pr.a + pr.b + uv, 0.0, 1.0);\n"
      "}\n" }
};

/* ==========================================================================
 * Section D: Explicit Safety Lowering, Reflection & Negative Security Checks
 * ========================================================================== */

static void verify_safety_and_reflection_contracts(const X3dAllocator *al, X3dDevice *mtl_dev)
{
    /* 1. Dynamic OOB clamping + zero-init + clip-space flip/remap + XFB + explicit_attrs */
    const char *vs_src =
        "#version 300 es\n"
        "in vec3 a_position;\n"
        "in vec2 a_texcoord;\n"
        "uniform vec3 u_tint;\n"
        "uniform float u_alpha;\n"
        "uniform float u_table[4];\n"
        "uniform int u_dyn_idx;\n"
        "out vec2 v_uv;\n"
        "void main() {\n"
        "  vec4 uninit_local;\n"
        "  float w = u_table[u_dyn_idx];\n"
        "  v_uv = a_texcoord * w + uninit_local.xy;\n"
        "  gl_Position = vec4(a_position * u_tint * u_alpha, 1.0);\n"
        "}\n";

    X3dAttrBinding attr_binds[2] = {
        { "a_position", 5u },
        { "a_texcoord", 3u }
    };
    const char *xfb_vars[2] = { "v_uv", "gl_Position" };

    X3dCompileOptions opts;
    x3d_compile_options_init(&opts, X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_VERTEX, X3D_TARGET_MSL);
    opts.clamp_array_indices = true;
    opts.zero_init_locals = true;
    opts.flip_ndc_y = true;
    opts.remap_depth_zero_to_one = true;
    opts.explicit_attr_count = 2u;
    opts.explicit_attrs = attr_binds;
    opts.xfb_varying_count = 2u;
    opts.xfb_varyings = xfb_vars;

    X3dCompileResult msl_res;
    X3dStatus st = x3d_compile_shader(al, vs_src, strlen(vs_src), &opts, &msl_res);
    CHECK_TRUE(st == X3D_OK, "Safety/XFB MSL compile failed: %s", msl_res.info_log ? msl_res.info_log : "");

    /* Verify dynamic clamp, clip-space transforms, and XFB slot 28 in emitted MSL */
    CHECK_TRUE(strstr(msl_res.text_code, "clamp(int(") != NULL, "MSL missing dynamic index clamp");
    CHECK_TRUE(strstr(msl_res.text_code, "_out._pos.y = -_out._pos.y;") != NULL, "MSL missing flip_ndc_y");
    CHECK_TRUE(strstr(msl_res.text_code, "_out._pos.z = 0.5f * (_out._pos.z + _out._pos.w);") != NULL,
               "MSL missing remap_depth_zero_to_one");
    CHECK_TRUE(strstr(msl_res.text_code, "[[buffer(28)]]") != NULL, "MSL missing XFB buffer(28)");

    /* Verify explicit attribute locations & std140 vec3+float tight byte_offset == 12 */
    bool found_pos5 = false, found_uv3 = false, found_tint0 = false, found_alpha12 = false;
    for (uint32_t i = 0u; i < msl_res.reflection.input_count; ++i) {
        if (strcmp(msl_res.reflection.inputs[i].name, "a_position") == 0 &&
            msl_res.reflection.inputs[i].location == 5) found_pos5 = true;
        if (strcmp(msl_res.reflection.inputs[i].name, "a_texcoord") == 0 &&
            msl_res.reflection.inputs[i].location == 3) found_uv3 = true;
    }
    for (uint32_t i = 0u; i < msl_res.reflection.uniform_count; ++i) {
        if (strcmp(msl_res.reflection.uniforms[i].name, "u_tint") == 0 &&
            msl_res.reflection.uniforms[i].byte_offset == 0u) found_tint0 = true;
        if (strcmp(msl_res.reflection.uniforms[i].name, "u_alpha") == 0 &&
            msl_res.reflection.uniforms[i].byte_offset == 12u) found_alpha12 = true;
    }
    CHECK_TRUE(found_pos5 && found_uv3, "explicit_attrs override failed in reflection");
    CHECK_TRUE(found_tint0 && found_alpha12, "std140 vec3+float byte_offset reflection mismatch");

    if (mtl_dev && mtl_dev->ops && mtl_dev->ops->create_shader_from_source) {
        X3dShader *hw = NULL;
        CHECK_TRUE(mtl_dev->ops->create_shader_from_source(mtl_dev, vs_src, strlen(vs_src), &opts, NULL, &hw) == X3D_OK,
                   "Live Metal XFB shader compile failed");
        mtl_dev->ops->destroy_shader(mtl_dev, hw);
    }
    x3d_compile_result_free(&msl_res);

    /* Verify GLSL target also emits clamp, X3dDefaultUniforms, and clip-space transforms */
    opts.target_lang = X3D_TARGET_GLSL_330;
    X3dCompileResult gl_res;
    st = x3d_compile_shader(al, vs_src, strlen(vs_src), &opts, &gl_res);
    CHECK_TRUE(st == X3D_OK, "Safety GLSL 330 compile failed");
    CHECK_TRUE(strstr(gl_res.text_code, "X3dDefaultUniforms") != NULL, "GLSL missing X3dDefaultUniforms");
    CHECK_TRUE(strstr(gl_res.text_code, "clamp(int(") != NULL, "GLSL missing dynamic index clamp");
    CHECK_TRUE(strstr(gl_res.text_code, "gl_Position.y = -gl_Position.y;") != NULL, "GLSL missing flip_ndc_y");
    CHECK_TRUE(strstr(gl_res.text_code, "gl_Position.z = 0.5 * (gl_Position.z + gl_Position.w);") != NULL,
               "GLSL missing remap_depth_zero_to_one");
    x3d_compile_result_free(&gl_res);
}

static void expect_compile_failure(const X3dAllocator *al, const char *label,
                                   X3dShaderLang lang, X3dShaderStage stage,
                                   const char *src, X3dStatus expected_st,
                                   uint32_t max_attribs, uint32_t max_draw_bufs)
{
    X3dCompileOptions opts;
    x3d_compile_options_init(&opts, lang, stage, X3D_TARGET_MSL);
    if (max_attribs) opts.max_vertex_attribs = max_attribs;
    if (max_draw_bufs) opts.max_draw_buffers = max_draw_bufs;

    X3dCompileResult res;
    X3dStatus st = x3d_compile_shader(al, src, strlen(src), &opts, &res);
    if (st == X3D_OK) {
        x3d_compile_result_free(&res);
        FAIL_AT("Negative case '%s' unexpectedly succeeded!", label);
    }
    if (expected_st != X3D_OK && st != expected_st) {
        X3dStatus got = st;
        x3d_compile_result_free(&res);
        FAIL_AT("Negative case '%s' returned %s, expected %s",
                label, x3d_status_str(got), x3d_status_str(expected_st));
    }
    x3d_compile_result_free(&res);
}

static void verify_negative_security_cases(const X3dAllocator *al)
{
    /* 1. Static negative & >= len OOB array indices */
    expect_compile_failure(al, "neg_01_glsl_static_neg_oob",
        X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT,
        "#version 300 es\nprecision highp float;\nlayout(location=0) out vec4 o;\n"
        "void main() { float a[4]; o = vec4(a[-1]); }\n",
        X3D_ERR_COMPILE, 0u, 0u);

    expect_compile_failure(al, "neg_02_glsl_static_hi_oob",
        X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT,
        "#version 300 es\nprecision highp float;\nlayout(location=0) out vec4 o;\n"
        "void main() { float a[4]; o = vec4(a[4]); }\n",
        X3D_ERR_COMPILE, 0u, 0u);

    expect_compile_failure(al, "neg_03_wgsl_static_oob",
        X3D_SHADER_LANG_WGSL, X3D_STAGE_FRAGMENT,
        "@fragment fn main() -> @location(0) vec4<f32> {\n"
        "  var a: array<f32, 4>;\n"
        "  return vec4<f32>(a[4]);\n"
        "}\n",
        X3D_ERR_COMPILE, 0u, 0u);

    /* 2. Direct & indirect recursion rejection in GLSL and WGSL */
    expect_compile_failure(al, "neg_04_glsl_direct_recursion",
        X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT,
        "#version 300 es\nprecision highp float;\nlayout(location=0) out vec4 o;\n"
        "float rec(int n) { return n <= 0 ? 1.0 : rec(n - 1) * 2.0; }\n"
        "void main() { o = vec4(rec(3)); }\n",
        X3D_ERR_COMPILE, 0u, 0u);

    expect_compile_failure(al, "neg_05_glsl_indirect_3cycle_recursion",
        X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT,
        "#version 300 es\nprecision highp float;\nlayout(location=0) out vec4 o;\n"
        "float fa(float x);\n"
        "float fc(float x) { return fa(x - 1.0); }\n"
        "float fb(float x) { return fc(x * 0.5); }\n"
        "float fa(float x) { return x > 0.0 ? fb(x) : 0.0; }\n"
        "void main() { o = vec4(fa(2.0)); }\n",
        X3D_ERR_COMPILE, 0u, 0u);

    expect_compile_failure(al, "neg_06_wgsl_direct_recursion",
        X3D_SHADER_LANG_WGSL, X3D_STAGE_FRAGMENT,
        "fn rec(x: f32) -> f32 { if (x <= 0.0) { return 0.0; } return rec(x - 1.0); }\n"
        "@fragment fn main() -> @location(0) vec4<f32> { return vec4<f32>(rec(2.0)); }\n",
        X3D_ERR_COMPILE, 0u, 0u);

    expect_compile_failure(al, "neg_07_wgsl_mutual_recursion",
        X3D_SHADER_LANG_WGSL, X3D_STAGE_FRAGMENT,
        "fn ping(x: f32) -> f32 { return pong(x - 1.0); }\n"
        "fn pong(x: f32) -> f32 { if (x <= 0.0) { return 1.0; } return ping(x); }\n"
        "@fragment fn main() -> @location(0) vec4<f32> { return vec4<f32>(ping(3.0)); }\n",
        X3D_ERR_COMPILE, 0u, 0u);

    /* 3. Stage illegal operations & resource limits */
    expect_compile_failure(al, "neg_08_glsl_discard_in_vs",
        X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_VERTEX,
        "#version 300 es\nvoid main() { discard; gl_Position = vec4(0.0); }\n",
        X3D_ERR_COMPILE, 0u, 0u);

    expect_compile_failure(al, "neg_09_wgsl_discard_in_cs",
        X3D_SHADER_LANG_WGSL, X3D_STAGE_COMPUTE,
        "@compute @workgroup_size(1) fn main() { discard; }\n",
        X3D_ERR_COMPILE, 0u, 0u);

    expect_compile_failure(al, "neg_10_exceed_max_vertex_attribs",
        X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_VERTEX,
        "#version 300 es\n"
        "layout(location=0) in vec4 a0;\nlayout(location=1) in vec4 a1;\nlayout(location=2) in vec4 a2;\n"
        "void main() { gl_Position = a0 + a1 + a2; }\n",
        X3D_ERR_LIMIT, 2u, 8u);

    expect_compile_failure(al, "neg_11_exceed_max_draw_buffers",
        X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT,
        "#version 300 es\nprecision highp float;\n"
        "layout(location=3) out vec4 c3;\n"
        "void main() { c3 = vec4(1.0); }\n",
        X3D_ERR_LIMIT, 16u, 2u);

    expect_compile_failure(al, "neg_12_wgsl_write_readonly_storage",
        X3D_SHADER_LANG_WGSL, X3D_STAGE_COMPUTE,
        "@group(0) @binding(0) var<storage, read> ro_buf: array<f32>;\n"
        "@compute @workgroup_size(1) fn main() { ro_buf[0] = 1.0; }\n",
        X3D_ERR_COMPILE, 0u, 0u);

    expect_compile_failure(al, "neg_13_glsl_swizzle_oob",
        X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT,
        "#version 300 es\nprecision highp float;\nlayout(location=0) out vec4 o;\n"
        "void main() { vec2 v = vec2(1.0); o = vec4(v.z); }\n",
        X3D_ERR_COMPILE, 0u, 0u);

    expect_compile_failure(al, "neg_14_undeclared_identifier",
        X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_FRAGMENT,
        "precision mediump float;\nvoid main() { gl_FragColor = unknown_symbol; }\n",
        X3D_ERR_COMPILE, 0u, 0u);
}

static void verify_corrupted_spirv_rejection(const X3dAllocator *al)
{
    /* Compile a branching shader to obtain a valid baseline SPIR-V stream */
    const char *src =
        "#version 300 es\nprecision highp float;\nuniform float u_x;\n"
        "layout(location = 0) out vec4 o;\n"
        "void main() {\n"
        "  float v = 0.0;\n"
        "  if (u_x > 0.5) { v = u_x * 2.0; } else { v = u_x + 1.0; }\n"
        "  o = vec4(v, 0.0, 0.0, 1.0);\n"
        "}\n";
    X3dCompileOptions opts;
    x3d_compile_options_init(&opts, X3D_SHADER_LANG_GLSL_ES_300, X3D_STAGE_FRAGMENT, X3D_TARGET_SPIRV);
    X3dCompileResult base;
    CHECK_TRUE(x3d_compile_shader(al, src, strlen(src), &opts, &base) == X3D_OK, "Baseline SPIR-V compile failed");
    CHECK_TRUE(base.spirv_word_count > 20u, "Baseline SPIR-V unexpectedly tiny");

    char err[256];
    size_t wc = base.spirv_word_count;
    uint32_t *mut = (uint32_t *)x3d_alloc(al, wc * sizeof(uint32_t));
    CHECK_TRUE(mut != NULL, "OOM allocating SPIR-V mutation buffer");

    /* 1. Too short (< 5 words) */
    CHECK_TRUE(x3d_spirv_verify(base.spirv_words, 4u, err, sizeof(err)) == X3D_ERR_VALIDATION,
               "Expected rejection for <5 word SPIR-V");

    /* 2. Bad magic word */
    memcpy(mut, base.spirv_words, wc * sizeof(uint32_t));
    mut[0] = 0xDEADBEEFu;
    CHECK_TRUE(x3d_spirv_verify(mut, wc, err, sizeof(err)) == X3D_ERR_VALIDATION,
               "Expected rejection for bad SPIR-V magic");

    /* 3. Unsupported major version (2.0) */
    memcpy(mut, base.spirv_words, wc * sizeof(uint32_t));
    mut[1] = 0x00020000u;
    CHECK_TRUE(x3d_spirv_verify(mut, wc, err, sizeof(err)) == X3D_ERR_VALIDATION,
               "Expected rejection for bad SPIR-V version");

    /* 4. Zero ID bound */
    memcpy(mut, base.spirv_words, wc * sizeof(uint32_t));
    mut[3] = 0u;
    CHECK_TRUE(x3d_spirv_verify(mut, wc, err, sizeof(err)) == X3D_ERR_VALIDATION,
               "Expected rejection for bound=0");

    /* 5. Non-zero reserved schema word */
    memcpy(mut, base.spirv_words, wc * sizeof(uint32_t));
    mut[4] = 1u;
    CHECK_TRUE(x3d_spirv_verify(mut, wc, err, sizeof(err)) == X3D_ERR_VALIDATION,
               "Expected rejection for schema!=0");

    /* 6. Truncated instruction word count running past end of module */
    memcpy(mut, base.spirv_words, wc * sizeof(uint32_t));
    mut[wc - 1u] = (10u << 16) | 56u; /* OpFunctionEnd claiming 10 words at EOF */
    CHECK_TRUE(x3d_spirv_verify(mut, wc, err, sizeof(err)) == X3D_ERR_VALIDATION,
               "Expected rejection for truncated instruction past EOF");

    /* 7. Out-of-bounds result ID (>= bound) on first OpTypeVoid */
    memcpy(mut, base.spirv_words, wc * sizeof(uint32_t));
    for (size_t pc = 5u; pc < wc; pc += (base.spirv_words[pc] >> 16)) {
        if ((base.spirv_words[pc] & 0xFFFFu) == 19u) { /* OpTypeVoid */
            mut[pc + 1u] = mut[3] + 5u;
            break;
        }
    }
    CHECK_TRUE(x3d_spirv_verify(mut, wc, err, sizeof(err)) == X3D_ERR_VALIDATION,
               "Expected rejection for out-of-bounds ID");

    /* 8. Duplicate result ID definition */
    memcpy(mut, base.spirv_words, wc * sizeof(uint32_t));
    uint32_t first_type_id = 0u;
    for (size_t pc = 5u; pc < wc; pc += (base.spirv_words[pc] >> 16)) {
        uint32_t op = base.spirv_words[pc] & 0xFFFFu;
        if (op == 19u || op == 20u || op == 22u) {
            if (first_type_id == 0u) {
                first_type_id = mut[pc + 1u];
            } else {
                mut[pc + 1u] = first_type_id;
                break;
            }
        }
    }
    CHECK_TRUE(x3d_spirv_verify(mut, wc, err, sizeof(err)) == X3D_ERR_VALIDATION,
               "Expected rejection for duplicate result ID");

    /* 9. OpBranch targeting a non-label type ID */
    memcpy(mut, base.spirv_words, wc * sizeof(uint32_t));
    for (size_t pc = 5u; pc < wc; pc += (base.spirv_words[pc] >> 16)) {
        if ((base.spirv_words[pc] & 0xFFFFu) == 249u) { /* OpBranch */
            mut[pc + 1u] = first_type_id ? first_type_id : 1u;
            break;
        }
    }
    CHECK_TRUE(x3d_spirv_verify(mut, wc, err, sizeof(err)) == X3D_ERR_VALIDATION,
               "Expected rejection for OpBranch to non-label ID");

    /* 10. Hand-crafted minimal SPIR-V with SSA dominance violation (use of sibling branch SSA ID in merge) */
    const uint32_t bad_ssa[] = {
        0x07230203u, 0x00010300u, 0u, 16u, 0u,
        (2u << 16) | 17u, 1u,                       /* OpCapability Shader */
        (3u << 16) | 14u, 0u, 1u,                   /* OpMemoryModel Logical GLSL450 */
        (5u << 16) | 15u, 4u, 6u, 0x6E69616Du, 0u,  /* OpEntryPoint Fragment %6 "main" */
        (3u << 16) | 16u, 6u, 7u,                   /* OpExecutionMode %6 OriginUpperLeft */
        (2u << 16) | 19u, 1u,                       /* %1 = OpTypeVoid */
        (3u << 16) | 33u, 2u, 1u,                   /* %2 = OpTypeFunction %1 */
        (2u << 16) | 20u, 3u,                       /* %3 = OpTypeBool */
        (3u << 16) | 41u, 3u, 4u,                   /* %4 = OpConstantTrue %3 */
        (3u << 16) | 22u, 5u, 32u,                  /* %5 = OpTypeFloat 32 */
        (4u << 16) | 43u, 5u, 7u, 0x3F800000u,      /* %7 = OpConstant %5 1.0 */
        (5u << 16) | 54u, 1u, 6u, 0u, 2u,           /* %6 = OpFunction %1 None %2 */
        (2u << 16) | 248u, 8u,                      /* %8 = OpLabel (entry) */
        (3u << 16) | 247u, 11u, 0u,                 /* OpSelectionMerge %11 None */
        (4u << 16) | 250u, 4u, 9u, 10u,             /* OpBranchConditional %4 %9 %10 */
        (2u << 16) | 248u, 9u,                      /* %9 = OpLabel (then) */
        (5u << 16) | 129u, 5u, 12u, 7u, 7u,         /* %12 = OpFAdd %5 %7 %7 (defined ONLY in %9!) */
        (2u << 16) | 249u, 11u,                     /* OpBranch %11 */
        (2u << 16) | 248u, 10u,                     /* %10 = OpLabel (else) */
        (2u << 16) | 249u, 11u,                     /* OpBranch %11 */
        (2u << 16) | 248u, 11u,                     /* %11 = OpLabel (merge - NOT dominated by %9!) */
        (5u << 16) | 129u, 5u, 13u, 12u, 7u,        /* %13 = OpFAdd %5 %12 %7 -> DOMINANCE VIOLATION! */
        (1u << 16) | 253u,                          /* OpReturn */
        (1u << 16) | 56u                            /* OpFunctionEnd */
    };
    CHECK_TRUE(x3d_spirv_verify(bad_ssa, sizeof(bad_ssa) / sizeof(bad_ssa[0]), err, sizeof(err)) == X3D_ERR_VALIDATION,
               "Expected rejection for SSA dominance violation");

    x3d_free(al, mut, wc * sizeof(uint32_t));
    x3d_compile_result_free(&base);
}

int main(void)
{
    TestAllocStats stats;
    memset(&stats, 0, sizeof(stats));
    X3dAllocator al;
    al.user_data = &stats;
    al.alloc = test_alloc_fn;
    al.realloc_fn = test_realloc_fn;
    al.free_fn = test_free_fn;

    X3dDevice *mtl_dev = NULL;
    if (x3d_backend_compiled(X3D_BACKEND_METAL)) {
        X3dDeviceConfig dcfg;
        memset(&dcfg, 0, sizeof(dcfg));
        dcfg.preferred_backend = X3D_BACKEND_METAL;
        dcfg.allocator = al;
        dcfg.enable_validation = false;
        if (x3d_device_create(&dcfg, &mtl_dev) != X3D_OK) {
            mtl_dev = NULL;
        }
    }

    size_t n_es100 = sizeof(k_es100_cases) / sizeof(k_es100_cases[0]);
    size_t n_es300 = sizeof(k_es300_cases) / sizeof(k_es300_cases[0]);
    size_t n_wgsl  = sizeof(k_wgsl_cases) / sizeof(k_wgsl_cases[0]);

    for (size_t i = 0u; i < n_es100; ++i) verify_positive_case(&al, mtl_dev, &k_es100_cases[i]);
    for (size_t i = 0u; i < n_es300; ++i) verify_positive_case(&al, mtl_dev, &k_es300_cases[i]);
    for (size_t i = 0u; i < n_wgsl; ++i)  verify_positive_case(&al, mtl_dev, &k_wgsl_cases[i]);

    verify_safety_and_reflection_contracts(&al, mtl_dev);
    verify_negative_security_cases(&al);
    verify_corrupted_spirv_rejection(&al);

    if (mtl_dev) {
        x3d_device_destroy(mtl_dev);
        mtl_dev = NULL;
    }

    size_t total_cases = n_es100 + n_es300 + n_wgsl + 2u + 14u + 10u;
    printf("[x3d_compiler_test] PASS: %zu test cases (%zu positive shaders x 4 targets%s + 26 safety/security/SPIR-V checks)\n",
           total_cases, n_es100 + n_es300 + n_wgsl,
           x3d_backend_compiled(X3D_BACKEND_METAL) ? " + live Apple Metal compilation" : "");
    printf("[x3d_compiler_test] Allocator: total_allocs=%zu peak_bytes=%zu active_blocks=%zu active_bytes=%zu mismatches=%zu\n",
           stats.total_allocs, stats.peak_bytes, stats.active_blocks, stats.active_bytes, stats.size_mismatches);

    CHECK_TRUE(stats.active_blocks == 0u && stats.active_bytes == 0u && stats.size_mismatches == 0u,
               "Memory leak or allocation size mismatch detected!");
    return 0;
}
