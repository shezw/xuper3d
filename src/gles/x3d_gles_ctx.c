/* xuper3d | Stateful WebGL 1.0 & 2.0 (GLES 2.0/3.0) Context, Objects & Programs | 2026-12-31
 * @link: https://shezw.com | @author: shezw | @email: hello@shezw.com */
#include "x3d_gles_internal.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

/* ==========================================================================
 * Internal Lookup, Scratch & Reflection Type Helpers
 * ========================================================================== */

uint8_t *x3d_gles_scratch(X3dGlContext *ctx, size_t min_bytes)
{
    if (!ctx) return NULL;
    if (min_bytes == 0u) min_bytes = 16u;
    if (min_bytes <= ctx->scratch_cap && ctx->scratch_buf) {
        return ctx->scratch_buf;
    }
    size_t ncap = ctx->scratch_cap ? ctx->scratch_cap : 4096u;
    while (ncap < min_bytes) {
        if (ncap > SIZE_MAX / 2u) { ncap = min_bytes; break; }
        ncap *= 2u;
    }
    uint8_t *nb = (uint8_t *)x3d_realloc(&ctx->alloc, ctx->scratch_buf, ctx->scratch_cap, ncap);
    if (!nb) return NULL;
    ctx->scratch_buf = nb;
    ctx->scratch_cap = ncap;
    return nb;
}

X3dGlesVao *x3d_gles_current_vao(X3dGlContext *ctx)
{
    if (!ctx) return NULL;
    if (ctx->bound_vao != 0u && ctx->bound_vao < ctx->vao_cap && ctx->vaos[ctx->bound_vao].alive) {
        return &ctx->vaos[ctx->bound_vao];
    }
    return &ctx->default_vao;
}

X3dGlesTransformFeedback *x3d_gles_current_xfb(X3dGlContext *ctx)
{
    if (!ctx) return NULL;
    if (ctx->bound_xfb != 0u && ctx->bound_xfb < ctx->xfb_cap && ctx->xfbs[ctx->bound_xfb].alive) {
        return &ctx->xfbs[ctx->bound_xfb];
    }
    return &ctx->default_xfb;
}

X3dGlesBuffer *x3d_gles_get_buffer(X3dGlContext *ctx, X3dGLuint id)
{
    if (!ctx || id == 0u || id >= ctx->buffer_cap || !ctx->buffers[id].alive) return NULL;
    return &ctx->buffers[id];
}

X3dGlesTexture *x3d_gles_get_texture(X3dGlContext *ctx, X3dGLuint id)
{
    if (!ctx || id == 0u || id >= ctx->texture_cap || !ctx->textures[id].alive) return NULL;
    return &ctx->textures[id];
}

X3dGlesTexture *x3d_gles_bound_texture(X3dGlContext *ctx, X3dGLenum target, X3dGLuint *out_id)
{
    if (out_id) *out_id = 0u;
    if (!ctx) return NULL;
    const X3dGlesTexUnit *u = &ctx->tex_units[ctx->active_tex_unit];
    X3dGLuint id = 0u;
    switch (target) {
        case GL_TEXTURE_2D:
            id = u->tex_2d;
            break;
        case GL_TEXTURE_CUBE_MAP:
        case GL_TEXTURE_CUBE_MAP_POSITIVE_X:
        case GL_TEXTURE_CUBE_MAP_NEGATIVE_X:
        case GL_TEXTURE_CUBE_MAP_POSITIVE_Y:
        case GL_TEXTURE_CUBE_MAP_NEGATIVE_Y:
        case GL_TEXTURE_CUBE_MAP_POSITIVE_Z:
        case GL_TEXTURE_CUBE_MAP_NEGATIVE_Z:
            id = u->tex_cube;
            break;
        case GL_TEXTURE_3D:
            if (!ctx->cfg.is_webgl2) return NULL;
            id = u->tex_3d;
            break;
        case GL_TEXTURE_2D_ARRAY:
            if (!ctx->cfg.is_webgl2) return NULL;
            id = u->tex_2d_array;
            break;
        default:
            return NULL;
    }
    if (out_id) *out_id = id;
    return x3d_gles_get_texture(ctx, id);
}

X3dGlesRenderbuffer *x3d_gles_get_renderbuffer(X3dGlContext *ctx, X3dGLuint id)
{
    if (!ctx || id == 0u || id >= ctx->renderbuffer_cap || !ctx->renderbuffers[id].alive) return NULL;
    return &ctx->renderbuffers[id];
}

X3dGlesFramebuffer *x3d_gles_get_framebuffer(X3dGlContext *ctx, X3dGLuint id)
{
    if (!ctx || id == 0u || id >= ctx->framebuffer_cap || !ctx->framebuffers[id].alive) return NULL;
    return &ctx->framebuffers[id];
}

X3dGlesProgram *x3d_gles_get_program(X3dGlContext *ctx, X3dGLuint id)
{
    if (!ctx || id == 0u || id >= ctx->program_cap || !ctx->programs[id].alive) return NULL;
    return &ctx->programs[id];
}

static X3dGlesShader *get_shader(X3dGlContext *ctx, X3dGLuint id)
{
    if (!ctx || id == 0u || id >= ctx->shader_cap || !ctx->shaders[id].alive) return NULL;
    return &ctx->shaders[id];
}

static X3dGLenum refl_to_gl_type(X3dReflType rt, uint32_t *out_elem_bytes, uint8_t *out_cols, uint8_t *out_rows)
{
    uint8_t c = 1u, r = 1u;
    X3dGLenum gt = GL_FLOAT;
    switch (rt) {
        case X3D_REFL_FLOAT: gt = GL_FLOAT; c = 1u; break;
        case X3D_REFL_VEC2:  gt = GL_FLOAT_VEC2; c = 2u; break;
        case X3D_REFL_VEC3:  gt = GL_FLOAT_VEC3; c = 3u; break;
        case X3D_REFL_VEC4:  gt = GL_FLOAT_VEC4; c = 4u; break;
        case X3D_REFL_INT:   gt = GL_INT; c = 1u; break;
        case X3D_REFL_IVEC2: gt = GL_INT_VEC2; c = 2u; break;
        case X3D_REFL_IVEC3: gt = GL_INT_VEC3; c = 3u; break;
        case X3D_REFL_IVEC4: gt = GL_INT_VEC4; c = 4u; break;
        case X3D_REFL_UINT:  gt = GL_UNSIGNED_INT; c = 1u; break;
        case X3D_REFL_UVEC2: gt = GL_UNSIGNED_INT_VEC2; c = 2u; break;
        case X3D_REFL_UVEC3: gt = GL_UNSIGNED_INT_VEC3; c = 3u; break;
        case X3D_REFL_UVEC4: gt = GL_UNSIGNED_INT_VEC4; c = 4u; break;
        case X3D_REFL_BOOL:  gt = GL_BOOL; c = 1u; break;
        case X3D_REFL_BVEC2: gt = GL_BOOL_VEC2; c = 2u; break;
        case X3D_REFL_BVEC3: gt = GL_BOOL_VEC3; c = 3u; break;
        case X3D_REFL_BVEC4: gt = GL_BOOL_VEC4; c = 4u; break;
        case X3D_REFL_MAT2:   gt = GL_FLOAT_MAT2;   c = 2u; r = 2u; break;
        case X3D_REFL_MAT3:   gt = GL_FLOAT_MAT3;   c = 3u; r = 3u; break;
        case X3D_REFL_MAT4:   gt = GL_FLOAT_MAT4;   c = 4u; r = 4u; break;
        case X3D_REFL_MAT2X3: gt = GL_FLOAT_MAT2x3; c = 2u; r = 3u; break;
        case X3D_REFL_MAT2X4: gt = GL_FLOAT_MAT2x4; c = 2u; r = 4u; break;
        case X3D_REFL_MAT3X2: gt = GL_FLOAT_MAT3x2; c = 3u; r = 2u; break;
        case X3D_REFL_MAT3X4: gt = GL_FLOAT_MAT3x4; c = 3u; r = 4u; break;
        case X3D_REFL_MAT4X2: gt = GL_FLOAT_MAT4x2; c = 4u; r = 2u; break;
        case X3D_REFL_MAT4X3: gt = GL_FLOAT_MAT4x3; c = 4u; r = 3u; break;
        case X3D_REFL_SAMPLER_2D:              gt = GL_SAMPLER_2D; break;
        case X3D_REFL_SAMPLER_CUBE:            gt = GL_SAMPLER_CUBE; break;
        case X3D_REFL_SAMPLER_3D:              gt = GL_SAMPLER_3D; break;
        case X3D_REFL_SAMPLER_2D_ARRAY:        gt = GL_SAMPLER_2D_ARRAY; break;
        case X3D_REFL_SAMPLER_2D_SHADOW:       gt = GL_SAMPLER_2D_SHADOW; break;
        case X3D_REFL_SAMPLER_CUBE_SHADOW:     gt = GL_SAMPLER_CUBE_SHADOW; break;
        case X3D_REFL_SAMPLER_2D_ARRAY_SHADOW: gt = GL_SAMPLER_2D_ARRAY_SHADOW; break;
        case X3D_REFL_ISAMPLER_2D:             gt = GL_INT_SAMPLER_2D; break;
        case X3D_REFL_ISAMPLER_3D:             gt = GL_INT_SAMPLER_3D; break;
        case X3D_REFL_ISAMPLER_CUBE:           gt = GL_INT_SAMPLER_CUBE; break;
        case X3D_REFL_ISAMPLER_2D_ARRAY:       gt = GL_INT_SAMPLER_2D_ARRAY; break;
        case X3D_REFL_USAMPLER_2D:             gt = GL_UNSIGNED_INT_SAMPLER_2D; break;
        case X3D_REFL_USAMPLER_3D:             gt = GL_UNSIGNED_INT_SAMPLER_3D; break;
        case X3D_REFL_USAMPLER_CUBE:           gt = GL_UNSIGNED_INT_SAMPLER_CUBE; break;
        case X3D_REFL_USAMPLER_2D_ARRAY:       gt = GL_UNSIGNED_INT_SAMPLER_2D_ARRAY; break;
        default: gt = GL_INT; break;
    }
    if (out_elem_bytes) *out_elem_bytes = (uint32_t)c * (uint32_t)r * 4u;
    if (out_cols) *out_cols = c;
    if (out_rows) *out_rows = r;
    return gt;
}

/* ==========================================================================
 * Object & Context Teardown Helpers
 * ========================================================================== */

static void stage_release(X3dGlContext *ctx, X3dGlesCompiledStage *st)
{
    if (!ctx || !st) return;
    if (st->ref_count > 1u) {
        st->ref_count--;
        return;
    }
    x3d_gles_invalidate_pso_for_shader(ctx, st->serial);
    if (st->rhi_shader && ctx->dev && ctx->dev->ops->destroy_shader) {
        ctx->dev->ops->destroy_shader(ctx->dev, st->rhi_shader);
    }
    x3d_compile_result_free(&st->compiled);
    x3d_free(&ctx->alloc, st, sizeof(X3dGlesCompiledStage));
}

static void free_shader_obj(X3dGlContext *ctx, X3dGlesShader *sh)
{
    if (!sh) return;
    if (sh->source) x3d_free(&ctx->alloc, sh->source, sh->source_cap);
    if (sh->info_log) x3d_free(&ctx->alloc, sh->info_log, sh->info_log_cap);
    if (sh->stage) stage_release(ctx, sh->stage);
    memset(sh, 0, sizeof(*sh));
}

static void free_program_linked_state(X3dGlContext *ctx, X3dGlesProgram *p)
{
    if (p->vs_stage) { stage_release(ctx, p->vs_stage); p->vs_stage = NULL; }
    if (p->vs_stage_yflip) { stage_release(ctx, p->vs_stage_yflip); p->vs_stage_yflip = NULL; }
    if (p->fs_stage) { stage_release(ctx, p->fs_stage); p->fs_stage = NULL; }
    if (p->linked_vs_src) {
        x3d_free(&ctx->alloc, p->linked_vs_src, p->linked_vs_src_len + 1u);
        p->linked_vs_src = NULL;
        p->linked_vs_src_len = 0u;
    }
    if (p->attribs) {
        x3d_free(&ctx->alloc, p->attribs, (size_t)p->attrib_cap * sizeof(X3dGlesActiveAttrib));
        p->attribs = NULL; p->attrib_count = 0u; p->attrib_cap = 0u;
    }
    if (p->uniforms) {
        x3d_free(&ctx->alloc, p->uniforms, (size_t)p->uniform_cap * sizeof(X3dGlesProgramUniform));
        p->uniforms = NULL; p->uniform_count = 0u; p->uniform_cap = 0u;
    }
    if (p->loc_table) {
        x3d_free(&ctx->alloc, p->loc_table, (size_t)p->loc_cap * sizeof(X3dGlesUniformLocEntry));
        p->loc_table = NULL; p->loc_count = 0u; p->loc_cap = 0u;
    }
    if (p->cpu_uniform_buf) {
        x3d_free(&ctx->alloc, p->cpu_uniform_buf, p->cpu_uniform_cap);
        p->cpu_uniform_buf = NULL; p->cpu_uniform_cap = 0u;
    }
    if (p->inline_uniform_buf) {
        x3d_free(&ctx->alloc, p->inline_uniform_buf, p->inline_uniform_cap);
        p->inline_uniform_buf = NULL; p->inline_uniform_bytes = 0u; p->inline_uniform_cap = 0u;
    }
    if (p->blocks) {
        for (uint32_t i = 0u; i < p->block_count; ++i) {
            if (p->blocks[i].member_indices) {
                x3d_free(&ctx->alloc, p->blocks[i].member_indices,
                         (size_t)p->blocks[i].member_cap * sizeof(uint32_t));
            }
        }
        x3d_free(&ctx->alloc, p->blocks, (size_t)p->block_cap * sizeof(X3dGlesUniformBlock));
        p->blocks = NULL; p->block_count = 0u; p->block_cap = 0u;
    }
    if (p->linked_xfb) {
        x3d_free(&ctx->alloc, p->linked_xfb, (size_t)p->linked_xfb_cap * sizeof(X3dGlesXfbVaryingInfo));
        p->linked_xfb = NULL; p->linked_xfb_count = 0u; p->linked_xfb_cap = 0u;
    }
    p->linked_xfb_mode = 0u;
    p->linked_xfb_stride = 0u;
}

static void detach_program_shader_ref(X3dGlContext *ctx, X3dGLuint sh_id)
{
    if (sh_id == 0u || sh_id >= ctx->shader_cap) return;
    X3dGlesShader *sh = &ctx->shaders[sh_id];
    if (!sh->alive) return;
    if (sh->attach_count > 0u) sh->attach_count--;
    if (sh->attach_count == 0u && sh->delete_pending) {
        free_shader_obj(ctx, sh);
    }
}

static void free_program_obj(X3dGlContext *ctx, X3dGlesProgram *p)
{
    if (!p) return;
    detach_program_shader_ref(ctx, p->attached_vs);
    detach_program_shader_ref(ctx, p->attached_fs);
    p->attached_vs = 0u;
    p->attached_fs = 0u;
    free_program_linked_state(ctx, p);
    if (p->info_log) x3d_free(&ctx->alloc, p->info_log, p->info_log_cap);
    if (p->pending_attrs) {
        for (uint32_t i = 0u; i < p->pending_attr_count; ++i) {
            if (p->pending_attrs[i].name) {
                x3d_free(&ctx->alloc, p->pending_attrs[i].name, strlen(p->pending_attrs[i].name) + 1u);
            }
        }
        x3d_free(&ctx->alloc, p->pending_attrs, (size_t)p->pending_attr_cap * sizeof(X3dGlesExplicitAttr));
    }
    if (p->pending_xfb_names) {
        for (uint32_t i = 0u; i < p->pending_xfb_count; ++i) {
            if (p->pending_xfb_names[i]) {
                x3d_free(&ctx->alloc, p->pending_xfb_names[i], strlen(p->pending_xfb_names[i]) + 1u);
            }
        }
        x3d_free(&ctx->alloc, p->pending_xfb_names, (size_t)p->pending_xfb_cap * sizeof(char *));
    }
    memset(p, 0, sizeof(*p));
}

static void free_texture_obj(X3dGlContext *ctx, X3dGlesTexture *t)
{
    if (!t) return;
    for (uint32_t f = 0u; f < 6u; ++f) {
        for (uint32_t m = 0u; m < X3D_GLES_MAX_MIP_LEVELS; ++m) {
            if (t->mips[f][m].data) {
                x3d_free(&ctx->alloc, t->mips[f][m].data, t->mips[f][m].data_cap);
            }
        }
    }
    if (t->rhi_tex && ctx->dev && ctx->dev->ops->destroy_texture) {
        ctx->dev->ops->destroy_texture(ctx->dev, t->rhi_tex);
    }
    memset(t, 0, sizeof(*t));
}

static void destroy_default_fb(X3dGlContext *ctx)
{
    if (!ctx || !ctx->dev) return;
    if (ctx->default_color_tex) {
        ctx->dev->ops->destroy_texture(ctx->dev, ctx->default_color_tex);
        ctx->default_color_tex = NULL;
    }
    if (ctx->default_msaa_tex) {
        ctx->dev->ops->destroy_texture(ctx->dev, ctx->default_msaa_tex);
        ctx->default_msaa_tex = NULL;
    }
    if (ctx->default_ds_tex) {
        ctx->dev->ops->destroy_texture(ctx->dev, ctx->default_ds_tex);
        ctx->default_ds_tex = NULL;
    }
    ctx->default_ds_fmt = X3D_FMT_UNDEFINED;
    ctx->default_color_fmt = X3D_FMT_UNDEFINED;
    ctx->default_fb_initialized = false;
}

static X3dStatus create_default_fb(X3dGlContext *ctx, uint32_t w, uint32_t h)
{
    destroy_default_fb(ctx);
    if (w == 0u) w = 1u;
    if (h == 0u) h = 1u;
    if (ctx->caps.max_texture_2d > 0u) {
        if (w > ctx->caps.max_texture_2d) w = ctx->caps.max_texture_2d;
        if (h > ctx->caps.max_texture_2d) h = ctx->caps.max_texture_2d;
    }

    uint32_t base_usage = X3D_TEX_SAMPLED | X3D_TEX_RENDER_ATTACHMENT | X3D_TEX_COPY_SRC | X3D_TEX_COPY_DST;
    bool want_share = ctx->caps.supports_iosurface || ctx->caps.supports_dmabuf;

    X3dTextureDesc cd;
    memset(&cd, 0, sizeof(cd));
    cd.dim = X3D_TEX_DIM_RHI_2D;
    cd.width = w;
    cd.height = h;
    cd.depth_or_array_layers = 1u;
    cd.mip_level_count = 1u;
    cd.sample_count = 1u;

    X3dStatus st = X3D_ERR_UNSUPPORTED;
    if (want_share) {
        cd.format = X3D_FMT_BGRA8_UNORM;
        cd.usage = base_usage | X3D_TEX_SHAREABLE_SURFACE;
        st = ctx->dev->ops->create_texture(ctx->dev, &cd, &ctx->default_color_tex);
        if (st != X3D_OK) {
            cd.format = X3D_FMT_RGBA8_UNORM;
            st = ctx->dev->ops->create_texture(ctx->dev, &cd, &ctx->default_color_tex);
        }
    }
    if (st != X3D_OK) {
        cd.usage = base_usage;
        cd.format = X3D_FMT_RGBA8_UNORM;
        st = ctx->dev->ops->create_texture(ctx->dev, &cd, &ctx->default_color_tex);
        if (st != X3D_OK) {
            cd.format = X3D_FMT_BGRA8_UNORM;
            st = ctx->dev->ops->create_texture(ctx->dev, &cd, &ctx->default_color_tex);
        }
    }
    if (st != X3D_OK || !ctx->default_color_tex) return st != X3D_OK ? st : X3D_ERR_BACKEND;
    ctx->default_color_fmt = cd.format;

    ctx->default_samples = 1u;
    if (ctx->cfg.antialias && ctx->caps.supports_msaa_4x) {
        X3dTextureDesc md = cd;
        md.sample_count = 4u;
        md.usage = X3D_TEX_RENDER_ATTACHMENT;
        if (ctx->dev->ops->create_texture(ctx->dev, &md, &ctx->default_msaa_tex) == X3D_OK &&
            ctx->default_msaa_tex) {
            ctx->default_samples = 4u;
        }
    }

    if (ctx->cfg.depth || ctx->cfg.stencil) {
        X3dTextureDesc dd;
        memset(&dd, 0, sizeof(dd));
        dd.dim = X3D_TEX_DIM_RHI_2D;
        dd.width = w;
        dd.height = h;
        dd.depth_or_array_layers = 1u;
        dd.mip_level_count = 1u;
        dd.sample_count = ctx->default_samples;
        dd.usage = X3D_TEX_RENDER_ATTACHMENT;

        const X3dTextureFormat both_candidates[] = {
            X3D_FMT_DEPTH24_PLUS_STENCIL8, X3D_FMT_DEPTH32_FLOAT_STENCIL8
        };
        const X3dTextureFormat depth_candidates[] = {
            X3D_FMT_DEPTH24_PLUS, X3D_FMT_DEPTH32_FLOAT, X3D_FMT_DEPTH16_UNORM, X3D_FMT_DEPTH24_PLUS_STENCIL8
        };
        const X3dTextureFormat stencil_candidates[] = {
            X3D_FMT_STENCIL8, X3D_FMT_DEPTH24_PLUS_STENCIL8, X3D_FMT_DEPTH32_FLOAT_STENCIL8
        };
        const X3dTextureFormat *cands = both_candidates;
        size_t ncand = 2u;
        if (ctx->cfg.depth && !ctx->cfg.stencil) { cands = depth_candidates; ncand = 4u; }
        else if (!ctx->cfg.depth && ctx->cfg.stencil) { cands = stencil_candidates; ncand = 3u; }

        for (size_t i = 0u; i < ncand; ++i) {
            dd.format = cands[i];
            if (ctx->dev->ops->create_texture(ctx->dev, &dd, &ctx->default_ds_tex) == X3D_OK &&
                ctx->default_ds_tex) {
                ctx->default_ds_fmt = dd.format;
                break;
            }
        }
    }

    ctx->width = w;
    ctx->height = h;
    ctx->cfg.width = w;
    ctx->cfg.height = h;
    ctx->default_fb_needs_clear = true;
    ctx->default_fb_initialized = false;
    return X3D_OK;
}

static void destroy_dummy_textures(X3dGlContext *ctx)
{
    if (!ctx || !ctx->dev) return;
    if (ctx->dummy_tex_2d)       { ctx->dev->ops->destroy_texture(ctx->dev, ctx->dummy_tex_2d); ctx->dummy_tex_2d = NULL; }
    if (ctx->dummy_tex_cube)     { ctx->dev->ops->destroy_texture(ctx->dev, ctx->dummy_tex_cube); ctx->dummy_tex_cube = NULL; }
    if (ctx->dummy_tex_3d)       { ctx->dev->ops->destroy_texture(ctx->dev, ctx->dummy_tex_3d); ctx->dummy_tex_3d = NULL; }
    if (ctx->dummy_tex_2d_array) { ctx->dev->ops->destroy_texture(ctx->dev, ctx->dummy_tex_2d_array); ctx->dummy_tex_2d_array = NULL; }
}

static X3dStatus create_one_dummy_tex(X3dGlContext *ctx, X3dTextureDim dim, uint32_t layers, X3dTexture **out_tex)
{
    X3dTextureDesc d;
    memset(&d, 0, sizeof(d));
    d.dim = dim;
    d.format = X3D_FMT_RGBA8_UNORM;
    d.width = 1u;
    d.height = 1u;
    d.depth_or_array_layers = layers;
    d.mip_level_count = 1u;
    d.sample_count = 1u;
    d.usage = X3D_TEX_SAMPLED | X3D_TEX_COPY_DST;
    X3dStatus st = ctx->dev->ops->create_texture(ctx->dev, &d, out_tex);
    if (st != X3D_OK || !*out_tex) return st != X3D_OK ? st : X3D_ERR_BACKEND;

    uint8_t black_slices[6 * 4];
    for (uint32_t i = 0u; i < layers && i < 6u; ++i) {
        black_slices[i * 4u + 0u] = 0u;
        black_slices[i * 4u + 1u] = 0u;
        black_slices[i * 4u + 2u] = 0u;
        black_slices[i * 4u + 3u] = 255u;
    }
    if (ctx->dev->ops->write_texture) {
        ctx->dev->ops->write_texture(ctx->dev, *out_tex, 0u, 0u, 0u, 0u, 1u, 1u, layers,
                                     black_slices, 4u, 1u);
    }
    return X3D_OK;
}

static X3dStatus create_dummy_textures(X3dGlContext *ctx)
{
    destroy_dummy_textures(ctx);
    X3dStatus st = create_one_dummy_tex(ctx, X3D_TEX_DIM_RHI_2D, 1u, &ctx->dummy_tex_2d);
    if (st != X3D_OK) return st;
    (void)create_one_dummy_tex(ctx, X3D_TEX_DIM_RHI_CUBE, 6u, &ctx->dummy_tex_cube);
    (void)create_one_dummy_tex(ctx, X3D_TEX_DIM_RHI_3D, 1u, &ctx->dummy_tex_3d);
    (void)create_one_dummy_tex(ctx, X3D_TEX_DIM_RHI_2D_ARRAY, 1u, &ctx->dummy_tex_2d_array);
    return X3D_OK;
}

static void destroy_all_objects_and_caches(X3dGlContext *ctx)
{
    if (!ctx) return;
    x3d_gles_flush_commands(ctx, true);
    if (ctx->dev && ctx->dev->ops->wait_idle) {
        ctx->dev->ops->wait_idle(ctx->dev);
    }

    x3d_gles_destroy_pso_cache(ctx);
    x3d_gles_destroy_sampler_cache(ctx);

    if (ctx->clear_vs && ctx->dev && ctx->dev->ops->destroy_shader) {
        ctx->dev->ops->destroy_shader(ctx->dev, ctx->clear_vs);
        ctx->clear_vs = NULL;
    }
    if (ctx->clear_fs && ctx->dev && ctx->dev->ops->destroy_shader) {
        ctx->dev->ops->destroy_shader(ctx->dev, ctx->clear_fs);
        ctx->clear_fs = NULL;
    }

    if (ctx->const_attrib_ring && ctx->dev) {
        ctx->dev->ops->destroy_buffer(ctx->dev, ctx->const_attrib_ring);
        ctx->const_attrib_ring = NULL;
        ctx->const_attrib_ring_cap = 0u;
        ctx->const_attrib_ring_cursor = 0u;
    }
    if (ctx->dyn_vbo_ring && ctx->dev) {
        ctx->dev->ops->destroy_buffer(ctx->dev, ctx->dyn_vbo_ring);
        ctx->dyn_vbo_ring = NULL;
        ctx->dyn_vbo_ring_cap = 0u;
        ctx->dyn_vbo_ring_cursor = 0u;
    }
    if (ctx->dyn_ibo_ring && ctx->dev) {
        ctx->dev->ops->destroy_buffer(ctx->dev, ctx->dyn_ibo_ring);
        ctx->dyn_ibo_ring = NULL;
        ctx->dyn_ibo_ring_cap = 0u;
        ctx->dyn_ibo_ring_cursor = 0u;
    }
    if (ctx->scratch_buf) {
        x3d_free(&ctx->alloc, ctx->scratch_buf, ctx->scratch_cap);
        ctx->scratch_buf = NULL;
        ctx->scratch_cap = 0u;
    }

    if (ctx->programs) {
        for (uint32_t i = 1u; i < ctx->program_cap; ++i) {
            if (ctx->programs[i].alive) free_program_obj(ctx, &ctx->programs[i]);
        }
        x3d_free(&ctx->alloc, ctx->programs, (size_t)ctx->program_cap * sizeof(X3dGlesProgram));
        ctx->programs = NULL;
        ctx->program_cap = 0u;
    }
    if (ctx->shaders) {
        for (uint32_t i = 1u; i < ctx->shader_cap; ++i) {
            if (ctx->shaders[i].alive) free_shader_obj(ctx, &ctx->shaders[i]);
        }
        x3d_free(&ctx->alloc, ctx->shaders, (size_t)ctx->shader_cap * sizeof(X3dGlesShader));
        ctx->shaders = NULL;
        ctx->shader_cap = 0u;
    }
    if (ctx->buffers) {
        for (uint32_t i = 1u; i < ctx->buffer_cap; ++i) {
            if (ctx->buffers[i].alive) {
                if (ctx->buffers[i].shadow) {
                    x3d_free(&ctx->alloc, ctx->buffers[i].shadow, ctx->buffers[i].shadow_cap);
                }
                if (ctx->buffers[i].rhi_buf && ctx->dev) {
                    ctx->dev->ops->destroy_buffer(ctx->dev, ctx->buffers[i].rhi_buf);
                }
            }
        }
        x3d_free(&ctx->alloc, ctx->buffers, (size_t)ctx->buffer_cap * sizeof(X3dGlesBuffer));
        ctx->buffers = NULL;
        ctx->buffer_cap = 0u;
    }
    if (ctx->textures) {
        for (uint32_t i = 1u; i < ctx->texture_cap; ++i) {
            if (ctx->textures[i].alive) free_texture_obj(ctx, &ctx->textures[i]);
        }
        x3d_free(&ctx->alloc, ctx->textures, (size_t)ctx->texture_cap * sizeof(X3dGlesTexture));
        ctx->textures = NULL;
        ctx->texture_cap = 0u;
    }
    if (ctx->samplers) {
        x3d_free(&ctx->alloc, ctx->samplers, (size_t)ctx->sampler_cap * sizeof(X3dGlesSamplerObj));
        ctx->samplers = NULL;
        ctx->sampler_cap = 0u;
    }
    if (ctx->renderbuffers) {
        for (uint32_t i = 1u; i < ctx->renderbuffer_cap; ++i) {
            if (ctx->renderbuffers[i].alive && ctx->renderbuffers[i].rhi_tex && ctx->dev) {
                ctx->dev->ops->destroy_texture(ctx->dev, ctx->renderbuffers[i].rhi_tex);
            }
        }
        x3d_free(&ctx->alloc, ctx->renderbuffers, (size_t)ctx->renderbuffer_cap * sizeof(X3dGlesRenderbuffer));
        ctx->renderbuffers = NULL;
        ctx->renderbuffer_cap = 0u;
    }
    if (ctx->framebuffers) {
        x3d_free(&ctx->alloc, ctx->framebuffers, (size_t)ctx->framebuffer_cap * sizeof(X3dGlesFramebuffer));
        ctx->framebuffers = NULL;
        ctx->framebuffer_cap = 0u;
    }
    if (ctx->vaos) {
        x3d_free(&ctx->alloc, ctx->vaos, (size_t)ctx->vao_cap * sizeof(X3dGlesVao));
        ctx->vaos = NULL;
        ctx->vao_cap = 0u;
    }
    if (ctx->xfbs) {
        x3d_free(&ctx->alloc, ctx->xfbs, (size_t)ctx->xfb_cap * sizeof(X3dGlesTransformFeedback));
        ctx->xfbs = NULL;
        ctx->xfb_cap = 0u;
    }
    if (ctx->queries) {
        for (uint32_t i = 1u; i < ctx->query_cap; ++i) {
            if (ctx->queries[i].alive && ctx->queries[i].rhi_qs && ctx->dev && ctx->dev->ops->destroy_query_set) {
                ctx->dev->ops->destroy_query_set(ctx->dev, ctx->queries[i].rhi_qs);
            }
        }
        x3d_free(&ctx->alloc, ctx->queries, (size_t)ctx->query_cap * sizeof(X3dGlesQuery));
        ctx->queries = NULL;
        ctx->query_cap = 0u;
    }
    if (ctx->syncs) {
        for (uint32_t i = 0u; i < ctx->sync_count; ++i) {
            if (ctx->syncs[i]) x3d_free(&ctx->alloc, ctx->syncs[i], sizeof(struct X3dGLsyncObj));
        }
        x3d_free(&ctx->alloc, ctx->syncs, (size_t)ctx->sync_cap * sizeof(X3dGLsync));
        ctx->syncs = NULL;
        ctx->sync_count = 0u;
        ctx->sync_cap = 0u;
    }
}

static void init_vao_defaults(X3dGlesVao *vao)
{
    memset(vao, 0, sizeof(*vao));
    vao->alive = true;
    for (uint32_t i = 0u; i < X3D_GLES_MAX_VERTEX_ATTRIBS; ++i) {
        vao->attribs[i].size = 4;
        vao->attribs[i].type = GL_FLOAT;
    }
}

static void reset_gl_state_defaults(X3dGlContext *ctx, uint32_t w, uint32_t h)
{
    ctx->viewport[0] = 0; ctx->viewport[1] = 0;
    ctx->viewport[2] = (int32_t)w; ctx->viewport[3] = (int32_t)h;
    ctx->scissor[0] = 0; ctx->scissor[1] = 0;
    ctx->scissor[2] = (int32_t)w; ctx->scissor[3] = (int32_t)h;
    ctx->depth_range[0] = 0.0f; ctx->depth_range[1] = 1.0f;
    memset(ctx->clear_color, 0, sizeof(ctx->clear_color));
    ctx->clear_depth = 1.0f;
    ctx->clear_stencil = 0;
    memset(ctx->blend_color, 0, sizeof(ctx->blend_color));
    ctx->line_width = 1.0f;
    ctx->polygon_offset_factor = 0.0f;
    ctx->polygon_offset_units = 0.0f;
    ctx->sample_coverage_val = 1.0f;
    ctx->sample_coverage_invert = false;

    ctx->cull_face_enabled = false;
    ctx->cull_face_mode = GL_BACK;
    ctx->front_face_mode = GL_CCW;
    ctx->depth_test_enabled = false;
    ctx->depth_writemask = true;
    ctx->depth_func = GL_LESS;
    ctx->stencil_test_enabled = false;
    ctx->stencil_front_func = GL_ALWAYS;
    ctx->stencil_front_ref = 0;
    ctx->stencil_front_valuemask = 0xFFFFFFFFu;
    ctx->stencil_front_writemask = 0xFFFFFFFFu;
    ctx->stencil_front_fail = GL_KEEP;
    ctx->stencil_front_zfail = GL_KEEP;
    ctx->stencil_front_zpass = GL_KEEP;
    ctx->stencil_back_func = GL_ALWAYS;
    ctx->stencil_back_ref = 0;
    ctx->stencil_back_valuemask = 0xFFFFFFFFu;
    ctx->stencil_back_writemask = 0xFFFFFFFFu;
    ctx->stencil_back_fail = GL_KEEP;
    ctx->stencil_back_zfail = GL_KEEP;
    ctx->stencil_back_zpass = GL_KEEP;

    ctx->blend_enabled = false;
    ctx->blend_src_rgb = GL_ONE;
    ctx->blend_dst_rgb = GL_ZERO;
    ctx->blend_src_alpha = GL_ONE;
    ctx->blend_dst_alpha = GL_ZERO;
    ctx->blend_eq_rgb = GL_FUNC_ADD;
    ctx->blend_eq_alpha = GL_FUNC_ADD;
    ctx->color_mask[0] = true; ctx->color_mask[1] = true;
    ctx->color_mask[2] = true; ctx->color_mask[3] = true;

    ctx->dither_enabled = true;
    ctx->scissor_test_enabled = false;
    ctx->polygon_offset_fill_enabled = false;
    ctx->sample_alpha_to_coverage_enabled = false;
    ctx->sample_coverage_enabled = false;
    ctx->rasterizer_discard_enabled = false;
    ctx->prim_restart_enabled = false;

    ctx->generate_mipmap_hint = GL_DONT_CARE;
    ctx->fragment_derivative_hint = GL_DONT_CARE;

    ctx->default_draw_buffer = GL_BACK;
    ctx->default_read_buffer = GL_BACK;

    ctx->current_program = 0u;
    ctx->bound_vao = 0u;
    ctx->bound_draw_fbo = 0u;
    ctx->bound_read_fbo = 0u;
    ctx->bound_rbo = 0u;
    ctx->bound_xfb = 0u;
    ctx->bound_array_buffer = 0u;
    ctx->bound_copy_read_buffer = 0u;
    ctx->bound_copy_write_buffer = 0u;
    ctx->bound_pixel_pack_buffer = 0u;
    ctx->bound_pixel_unpack_buffer = 0u;
    ctx->bound_uniform_buffer = 0u;
    ctx->bound_xfb_buffer = 0u;
    memset(ctx->ubo_bindings, 0, sizeof(ctx->ubo_bindings));

    ctx->active_tex_unit = 0u;
    memset(ctx->tex_units, 0, sizeof(ctx->tex_units));

    init_vao_defaults(&ctx->default_vao);
    memset(&ctx->default_xfb, 0, sizeof(ctx->default_xfb));
    ctx->default_xfb.alive = true;

    for (uint32_t i = 0u; i < X3D_GLES_MAX_VERTEX_ATTRIBS; ++i) {
        ctx->generic_attribs[i].kind = 0u;
        ctx->generic_attribs[i].v.f[0] = 0.0f;
        ctx->generic_attribs[i].v.f[1] = 0.0f;
        ctx->generic_attribs[i].v.f[2] = 0.0f;
        ctx->generic_attribs[i].v.f[3] = 1.0f;
    }
    ctx->const_attrib_dirty = true;

    ctx->unpack.alignment = 4;
    ctx->unpack.row_length = 0;
    ctx->unpack.image_height = 0;
    ctx->unpack.skip_pixels = 0;
    ctx->unpack.skip_rows = 0;
    ctx->unpack.skip_images = 0;
    ctx->unpack.flip_y = false;
    ctx->unpack.premultiply_alpha = false;
    ctx->unpack.colorspace_conversion = GL_BROWSER_DEFAULT_WEBGL;

    ctx->pack.alignment = 4;
    ctx->pack.row_length = 0;
    ctx->pack.skip_pixels = 0;
    ctx->pack.skip_rows = 0;

    ctx->active_query_any_samples = 0u;
    ctx->active_query_any_samples_conservative = 0u;
    ctx->active_query_xfb_primitives = 0u;
    ctx->active_query_time_elapsed = 0u;
}

/* ==========================================================================
 * Context Creation, Destruction, Resize & Context Loss/Restore
 * ========================================================================== */

void x3d_gl_config_init(X3dGlConfig *cfg, bool is_webgl2, uint32_t width, uint32_t height)
{
    if (!cfg) return;
    memset(cfg, 0, sizeof(*cfg));
    cfg->is_webgl2 = is_webgl2;
    cfg->width = width ? width : 1u;
    cfg->height = height ? height : 1u;
    cfg->alpha = true;
    cfg->depth = true;
    cfg->stencil = false;
    cfg->antialias = true;
    cfg->premultiplied_alpha = true;
    cfg->preserve_drawing_buffer = false;
    cfg->fail_if_major_performance_caveat = false;
    cfg->preferred_backend = X3D_BACKEND_AUTO;
    cfg->allocator = x3d_default_allocator();
    cfg->shared_device = NULL;
}

X3dStatus x3d_gl_context_create(const X3dGlConfig *cfg, X3dGlContext **out_ctx)
{
    if (!out_ctx) return X3D_ERR_INVALID_ARG;
    *out_ctx = NULL;
    if (!cfg) return X3D_ERR_INVALID_ARG;

    X3dAllocator alloc = (cfg->allocator.alloc && cfg->allocator.free_fn)
                             ? cfg->allocator
                             : x3d_default_allocator();
    X3dGlContext *ctx = (X3dGlContext *)x3d_calloc(&alloc, 1u, sizeof(X3dGlContext));
    if (!ctx) return X3D_ERR_NOMEM;

    ctx->alloc = alloc;
    ctx->cfg = *cfg;
    ctx->cfg.allocator = alloc;
    if (ctx->cfg.width == 0u) ctx->cfg.width = 1u;
    if (ctx->cfg.height == 0u) ctx->cfg.height = 1u;
    ctx->next_shader_serial = 1u;
    ctx->cmd_epoch = 1u;

    if (cfg->shared_device) {
        ctx->dev = cfg->shared_device;
        ctx->owns_device = false;
    } else {
        X3dDeviceConfig dcfg;
        memset(&dcfg, 0, sizeof(dcfg));
        dcfg.preferred_backend = cfg->preferred_backend;
        dcfg.allocator = alloc;
        X3dStatus st = x3d_device_create(&dcfg, &ctx->dev);
        if (st != X3D_OK || !ctx->dev) {
            x3d_free(&alloc, ctx, sizeof(X3dGlContext));
            return st != X3D_OK ? st : X3D_ERR_UNSUPPORTED;
        }
        ctx->owns_device = true;
    }

    if (ctx->dev->ops->get_caps) {
        ctx->dev->ops->get_caps(ctx->dev, &ctx->caps);
    }
    if (ctx->caps.max_texture_2d == 0u) ctx->caps.max_texture_2d = 4096u;
    if (ctx->caps.max_texture_3d == 0u) ctx->caps.max_texture_3d = 512u;
    if (ctx->caps.max_texture_cube == 0u) ctx->caps.max_texture_cube = 4096u;
    if (ctx->caps.max_array_layers == 0u) ctx->caps.max_array_layers = 256u;
    if (ctx->caps.max_color_attachments == 0u) ctx->caps.max_color_attachments = 8u;
    if (ctx->caps.max_vertex_attribs == 0u) ctx->caps.max_vertex_attribs = 16u;
    if (ctx->caps.max_uniform_block_bytes == 0u) ctx->caps.max_uniform_block_bytes = 16384u;

    if (ctx->cfg.is_webgl2) {
        snprintf(ctx->version_str, sizeof(ctx->version_str), "WebGL 2.0 (OpenGL ES 3.0 xuper3d)");
        snprintf(ctx->sl_version_str, sizeof(ctx->sl_version_str), "WebGL GLSL ES 3.00 (OpenGL ES GLSL ES 3.0 xuper3d)");
    } else {
        snprintf(ctx->version_str, sizeof(ctx->version_str), "WebGL 1.0 (OpenGL ES 2.0 xuper3d)");
        snprintf(ctx->sl_version_str, sizeof(ctx->sl_version_str), "WebGL GLSL ES 1.00 (OpenGL ES GLSL ES 1.0 xuper3d)");
    }
    snprintf(ctx->extensions_str, sizeof(ctx->extensions_str),
             "OES_vertex_array_object ANGLE_instanced_arrays OES_element_index_uint "
             "OES_texture_float OES_texture_half_float EXT_color_buffer_float "
             "EXT_texture_filter_anisotropic WEBGL_depth_texture WEBGL_draw_buffers "
             "WEBGL_lose_context WEBGL_debug_renderer_info WEBGL_debug_shaders%s%s%s",
             ctx->caps.supports_bc_compression ? " WEBGL_compressed_texture_s3tc" : "",
             ctx->caps.supports_etc2_compression ? " WEBGL_compressed_texture_etc" : "",
             ctx->caps.supports_astc_compression ? " WEBGL_compressed_texture_astc" : "");

    reset_gl_state_defaults(ctx, ctx->cfg.width, ctx->cfg.height);

    X3dStatus st = create_dummy_textures(ctx);
    if (st != X3D_OK) {
        x3d_gl_context_destroy(ctx);
        return st;
    }
    st = create_default_fb(ctx, ctx->cfg.width, ctx->cfg.height);
    if (st != X3D_OK) {
        x3d_gl_context_destroy(ctx);
        return st;
    }

    *out_ctx = ctx;
    return X3D_OK;
}

void x3d_gl_context_destroy(X3dGlContext *ctx)
{
    if (!ctx) return;
    X3dAllocator alloc = ctx->alloc;
    destroy_all_objects_and_caches(ctx);
    destroy_dummy_textures(ctx);
    destroy_default_fb(ctx);
    if (ctx->owns_device && ctx->dev) {
        x3d_device_destroy(ctx->dev);
        ctx->dev = NULL;
    }
    x3d_free(&alloc, ctx, sizeof(X3dGlContext));
}

X3dStatus x3d_gl_resize(X3dGlContext *ctx, uint32_t width, uint32_t height)
{
    if (!ctx) return X3D_ERR_INVALID_ARG;
    if (ctx->context_lost) return X3D_ERR_DEVICE_LOST;
    x3d_gles_flush_commands(ctx, true);
    return create_default_fb(ctx, width, height);
}

void x3d_gl_get_drawing_buffer_size(const X3dGlContext *ctx, uint32_t *out_w, uint32_t *out_h)
{
    if (out_w) *out_w = (ctx && !ctx->context_lost) ? ctx->width : 0u;
    if (out_h) *out_h = (ctx && !ctx->context_lost) ? ctx->height : 0u;
}

const X3dGlConfig *x3d_gl_get_config(const X3dGlContext *ctx)
{
    return ctx ? &ctx->cfg : NULL;
}

X3dDevice *x3d_gl_get_device(const X3dGlContext *ctx)
{
    return ctx ? ctx->dev : NULL;
}

bool x3d_gl_is_context_lost(const X3dGlContext *ctx)
{
    return ctx ? ctx->context_lost : true;
}

void x3d_gl_lose_context(X3dGlContext *ctx)
{
    if (!ctx || ctx->context_lost) return;
    destroy_all_objects_and_caches(ctx);
    destroy_dummy_textures(ctx);
    destroy_default_fb(ctx);
    ctx->context_lost = true;
    ctx->context_lost_reported = false;
}

X3dStatus x3d_gl_restore_context(X3dGlContext *ctx)
{
    if (!ctx) return X3D_ERR_INVALID_ARG;
    if (!ctx->context_lost) return X3D_OK;
    reset_gl_state_defaults(ctx, ctx->width ? ctx->width : 1u, ctx->height ? ctx->height : 1u);
    X3dStatus st = create_dummy_textures(ctx);
    if (st != X3D_OK) return st;
    st = create_default_fb(ctx, ctx->width ? ctx->width : 1u, ctx->height ? ctx->height : 1u);
    if (st != X3D_OK) return st;
    ctx->context_lost = false;
    ctx->context_lost_reported = false;
    ctx->last_error = GL_NO_ERROR;
    return X3D_OK;
}

X3dGLenum x3d_gl_get_error(X3dGlContext *ctx)
{
    if (!ctx) return GL_INVALID_OPERATION;
    if (ctx->context_lost) {
        if (!ctx->context_lost_reported) {
            ctx->context_lost_reported = true;
            return GL_CONTEXT_LOST_WEBGL;
        }
        return GL_NO_ERROR;
    }
    X3dGLenum e = ctx->last_error;
    ctx->last_error = GL_NO_ERROR;
    return e;
}

/* ==========================================================================
 * Core GL State Setters & Capability Toggles
 * ========================================================================== */

static float clamp01f(float v)
{
    if (v < 0.0f) return 0.0f;
    if (v > 1.0f) return 1.0f;
    return v;
}

static bool valid_cmp_func(X3dGLenum f)
{
    return f >= GL_NEVER && f <= GL_ALWAYS;
}

static bool valid_stencil_op(X3dGLenum op)
{
    switch (op) {
        case GL_ZERO: case GL_KEEP: case GL_REPLACE: case GL_INCR:
        case GL_DECR: case GL_INVERT: case GL_INCR_WRAP: case GL_DECR_WRAP:
            return true;
        default:
            return false;
    }
}

static bool valid_blend_eq(const X3dGlContext *ctx, X3dGLenum eq)
{
    if (eq == GL_FUNC_ADD || eq == GL_FUNC_SUBTRACT || eq == GL_FUNC_REVERSE_SUBTRACT) return true;
    if (ctx->cfg.is_webgl2 && (eq == GL_MIN || eq == GL_MAX)) return true;
    return false;
}

static bool valid_blend_factor(X3dGLenum f, bool is_dst)
{
    switch (f) {
        case GL_ZERO: case GL_ONE:
        case GL_SRC_COLOR: case GL_ONE_MINUS_SRC_COLOR:
        case GL_DST_COLOR: case GL_ONE_MINUS_DST_COLOR:
        case GL_SRC_ALPHA: case GL_ONE_MINUS_SRC_ALPHA:
        case GL_DST_ALPHA: case GL_ONE_MINUS_DST_ALPHA:
        case GL_CONSTANT_COLOR: case GL_ONE_MINUS_CONSTANT_COLOR:
        case GL_CONSTANT_ALPHA: case GL_ONE_MINUS_CONSTANT_ALPHA:
            return true;
        case GL_SRC_ALPHA_SATURATE:
            return !is_dst || true; /* GLES 3.0 allows DST, WebGL 1 checked below */
        default:
            return false;
    }
}

static bool is_const_color_factor(X3dGLenum f)
{
    return f == GL_CONSTANT_COLOR || f == GL_ONE_MINUS_CONSTANT_COLOR;
}

static bool is_const_alpha_factor(X3dGLenum f)
{
    return f == GL_CONSTANT_ALPHA || f == GL_ONE_MINUS_CONSTANT_ALPHA;
}

void x3d_gl_active_texture(X3dGlContext *ctx, X3dGLenum texture)
{
    if (!ctx || ctx->context_lost) return;
    if (texture < GL_TEXTURE0 || (texture - GL_TEXTURE0) >= X3D_GLES_MAX_TEX_UNITS) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM);
        return;
    }
    ctx->active_tex_unit = texture - GL_TEXTURE0;
}

void x3d_gl_blend_color(X3dGlContext *ctx, float r, float g, float b, float a)
{
    if (!ctx || ctx->context_lost) return;
    ctx->blend_color[0] = r; ctx->blend_color[1] = g;
    ctx->blend_color[2] = b; ctx->blend_color[3] = a;
}

void x3d_gl_blend_equation(X3dGlContext *ctx, X3dGLenum mode)
{
    x3d_gl_blend_equation_separate(ctx, mode, mode);
}

void x3d_gl_blend_equation_separate(X3dGlContext *ctx, X3dGLenum mode_rgb, X3dGLenum mode_alpha)
{
    if (!ctx || ctx->context_lost) return;
    if (!valid_blend_eq(ctx, mode_rgb) || !valid_blend_eq(ctx, mode_alpha)) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM);
        return;
    }
    ctx->blend_eq_rgb = mode_rgb;
    ctx->blend_eq_alpha = mode_alpha;
}

void x3d_gl_blend_func(X3dGlContext *ctx, X3dGLenum sfactor, X3dGLenum dfactor)
{
    x3d_gl_blend_func_separate(ctx, sfactor, dfactor, sfactor, dfactor);
}

void x3d_gl_blend_func_separate(X3dGlContext *ctx, X3dGLenum src_rgb, X3dGLenum dst_rgb,
                                X3dGLenum src_alpha, X3dGLenum dst_alpha)
{
    if (!ctx || ctx->context_lost) return;
    if (!valid_blend_factor(src_rgb, false) || !valid_blend_factor(dst_rgb, true) ||
        !valid_blend_factor(src_alpha, false) || !valid_blend_factor(dst_alpha, true)) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM);
        return;
    }
    if (!ctx->cfg.is_webgl2 && (dst_rgb == GL_SRC_ALPHA_SATURATE || dst_alpha == GL_SRC_ALPHA_SATURATE)) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM);
        return;
    }
    if ((is_const_color_factor(src_rgb) && is_const_alpha_factor(dst_rgb)) ||
        (is_const_alpha_factor(src_rgb) && is_const_color_factor(dst_rgb))) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION);
        return;
    }
    ctx->blend_src_rgb = src_rgb;
    ctx->blend_dst_rgb = dst_rgb;
    ctx->blend_src_alpha = src_alpha;
    ctx->blend_dst_alpha = dst_alpha;
}

void x3d_gl_clear_color(X3dGlContext *ctx, float r, float g, float b, float a)
{
    if (!ctx || ctx->context_lost) return;
    ctx->clear_color[0] = r; ctx->clear_color[1] = g;
    ctx->clear_color[2] = b; ctx->clear_color[3] = a;
}

void x3d_gl_clear_depth(X3dGlContext *ctx, float depth)
{
    if (!ctx || ctx->context_lost) return;
    ctx->clear_depth = clamp01f(depth);
}

void x3d_gl_clear_stencil(X3dGlContext *ctx, X3dGLint s)
{
    if (!ctx || ctx->context_lost) return;
    ctx->clear_stencil = s;
}

void x3d_gl_color_mask(X3dGlContext *ctx, bool r, bool g, bool b, bool a)
{
    if (!ctx || ctx->context_lost) return;
    ctx->color_mask[0] = r; ctx->color_mask[1] = g;
    ctx->color_mask[2] = b; ctx->color_mask[3] = a;
}

void x3d_gl_cull_face(X3dGlContext *ctx, X3dGLenum mode)
{
    if (!ctx || ctx->context_lost) return;
    if (mode != GL_FRONT && mode != GL_BACK && mode != GL_FRONT_AND_BACK) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM);
        return;
    }
    ctx->cull_face_mode = mode;
}

void x3d_gl_depth_func(X3dGlContext *ctx, X3dGLenum func)
{
    if (!ctx || ctx->context_lost) return;
    if (!valid_cmp_func(func)) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM);
        return;
    }
    ctx->depth_func = func;
}

void x3d_gl_depth_mask(X3dGlContext *ctx, bool flag)
{
    if (!ctx || ctx->context_lost) return;
    ctx->depth_writemask = flag;
}

void x3d_gl_depth_range(X3dGlContext *ctx, float z_near, float z_far)
{
    if (!ctx || ctx->context_lost) return;
    if (z_near > z_far) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION);
        return;
    }
    ctx->depth_range[0] = clamp01f(z_near);
    ctx->depth_range[1] = clamp01f(z_far);
}

void x3d_gl_front_face(X3dGlContext *ctx, X3dGLenum mode)
{
    if (!ctx || ctx->context_lost) return;
    if (mode != GL_CW && mode != GL_CCW) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM);
        return;
    }
    ctx->front_face_mode = mode;
}

void x3d_gl_line_width(X3dGlContext *ctx, float width)
{
    if (!ctx || ctx->context_lost) return;
    if (!(width > 0.0f)) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE);
        return;
    }
    ctx->line_width = width;
}

void x3d_gl_polygon_offset(X3dGlContext *ctx, float factor, float units)
{
    if (!ctx || ctx->context_lost) return;
    ctx->polygon_offset_factor = factor;
    ctx->polygon_offset_units = units;
}

void x3d_gl_sample_coverage(X3dGlContext *ctx, float value, bool invert)
{
    if (!ctx || ctx->context_lost) return;
    ctx->sample_coverage_val = clamp01f(value);
    ctx->sample_coverage_invert = invert;
}

void x3d_gl_scissor(X3dGlContext *ctx, X3dGLint x, X3dGLint y, X3dGLsizei width, X3dGLsizei height)
{
    if (!ctx || ctx->context_lost) return;
    if (width < 0 || height < 0) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE);
        return;
    }
    ctx->scissor[0] = x; ctx->scissor[1] = y;
    ctx->scissor[2] = width; ctx->scissor[3] = height;
}

void x3d_gl_viewport(X3dGlContext *ctx, X3dGLint x, X3dGLint y, X3dGLsizei width, X3dGLsizei height)
{
    if (!ctx || ctx->context_lost) return;
    if (width < 0 || height < 0) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE);
        return;
    }
    int32_t max_d = (int32_t)(ctx->caps.max_texture_2d ? ctx->caps.max_texture_2d : 16384u);
    if (width > max_d) width = max_d;
    if (height > max_d) height = max_d;
    ctx->viewport[0] = x; ctx->viewport[1] = y;
    ctx->viewport[2] = width; ctx->viewport[3] = height;
}

void x3d_gl_stencil_func(X3dGlContext *ctx, X3dGLenum func, X3dGLint ref, X3dGLuint mask)
{
    x3d_gl_stencil_func_separate(ctx, GL_FRONT_AND_BACK, func, ref, mask);
}

void x3d_gl_stencil_func_separate(X3dGlContext *ctx, X3dGLenum face, X3dGLenum func, X3dGLint ref, X3dGLuint mask)
{
    if (!ctx || ctx->context_lost) return;
    if ((face != GL_FRONT && face != GL_BACK && face != GL_FRONT_AND_BACK) || !valid_cmp_func(func)) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM);
        return;
    }
    if (face == GL_FRONT || face == GL_FRONT_AND_BACK) {
        ctx->stencil_front_func = func;
        ctx->stencil_front_ref = ref;
        ctx->stencil_front_valuemask = mask;
    }
    if (face == GL_BACK || face == GL_FRONT_AND_BACK) {
        ctx->stencil_back_func = func;
        ctx->stencil_back_ref = ref;
        ctx->stencil_back_valuemask = mask;
    }
}

void x3d_gl_stencil_mask(X3dGlContext *ctx, X3dGLuint mask)
{
    x3d_gl_stencil_mask_separate(ctx, GL_FRONT_AND_BACK, mask);
}

void x3d_gl_stencil_mask_separate(X3dGlContext *ctx, X3dGLenum face, X3dGLuint mask)
{
    if (!ctx || ctx->context_lost) return;
    if (face != GL_FRONT && face != GL_BACK && face != GL_FRONT_AND_BACK) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM);
        return;
    }
    if (face == GL_FRONT || face == GL_FRONT_AND_BACK) ctx->stencil_front_writemask = mask;
    if (face == GL_BACK || face == GL_FRONT_AND_BACK)  ctx->stencil_back_writemask = mask;
}

void x3d_gl_stencil_op(X3dGlContext *ctx, X3dGLenum fail, X3dGLenum zfail, X3dGLenum zpass)
{
    x3d_gl_stencil_op_separate(ctx, GL_FRONT_AND_BACK, fail, zfail, zpass);
}

void x3d_gl_stencil_op_separate(X3dGlContext *ctx, X3dGLenum face, X3dGLenum fail, X3dGLenum zfail, X3dGLenum zpass)
{
    if (!ctx || ctx->context_lost) return;
    if ((face != GL_FRONT && face != GL_BACK && face != GL_FRONT_AND_BACK) ||
        !valid_stencil_op(fail) || !valid_stencil_op(zfail) || !valid_stencil_op(zpass)) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM);
        return;
    }
    if (face == GL_FRONT || face == GL_FRONT_AND_BACK) {
        ctx->stencil_front_fail = fail;
        ctx->stencil_front_zfail = zfail;
        ctx->stencil_front_zpass = zpass;
    }
    if (face == GL_BACK || face == GL_FRONT_AND_BACK) {
        ctx->stencil_back_fail = fail;
        ctx->stencil_back_zfail = zfail;
        ctx->stencil_back_zpass = zpass;
    }
}

void x3d_gl_hint(X3dGlContext *ctx, X3dGLenum target, X3dGLenum mode)
{
    if (!ctx || ctx->context_lost) return;
    if (mode != GL_FASTEST && mode != GL_NICEST && mode != GL_DONT_CARE) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM);
        return;
    }
    if (target == GL_GENERATE_MIPMAP_HINT) {
        ctx->generate_mipmap_hint = mode;
    } else if (target == GL_FRAGMENT_SHADER_DERIVATIVE_HINT && ctx->cfg.is_webgl2) {
        ctx->fragment_derivative_hint = mode;
    } else {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM);
    }
}

static bool *resolve_cap_flag(X3dGlContext *ctx, X3dGLenum cap)
{
    switch (cap) {
        case GL_BLEND:                    return &ctx->blend_enabled;
        case GL_CULL_FACE:                return &ctx->cull_face_enabled;
        case GL_DEPTH_TEST:               return &ctx->depth_test_enabled;
        case GL_DITHER:                   return &ctx->dither_enabled;
        case GL_POLYGON_OFFSET_FILL:      return &ctx->polygon_offset_fill_enabled;
        case GL_SAMPLE_ALPHA_TO_COVERAGE: return &ctx->sample_alpha_to_coverage_enabled;
        case GL_SAMPLE_COVERAGE:          return &ctx->sample_coverage_enabled;
        case GL_SCISSOR_TEST:             return &ctx->scissor_test_enabled;
        case GL_STENCIL_TEST:             return &ctx->stencil_test_enabled;
        case GL_RASTERIZER_DISCARD:
            return ctx->cfg.is_webgl2 ? &ctx->rasterizer_discard_enabled : NULL;
        case GL_PRIMITIVE_RESTART_FIXED_INDEX:
            return ctx->cfg.is_webgl2 ? &ctx->prim_restart_enabled : NULL;
        default:
            return NULL;
    }
}

void x3d_gl_enable(X3dGlContext *ctx, X3dGLenum cap)
{
    if (!ctx || ctx->context_lost) return;
    bool *f = resolve_cap_flag(ctx, cap);
    if (!f) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }
    *f = true;
}

void x3d_gl_disable(X3dGlContext *ctx, X3dGLenum cap)
{
    if (!ctx || ctx->context_lost) return;
    bool *f = resolve_cap_flag(ctx, cap);
    if (!f) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }
    *f = false;
}

bool x3d_gl_is_enabled(X3dGlContext *ctx, X3dGLenum cap)
{
    if (!ctx || ctx->context_lost) return false;
    bool *f = resolve_cap_flag(ctx, cap);
    if (!f) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return false; }
    return *f;
}

/* ==========================================================================
 * Buffer Objects, Target Exclusivity & O(1) Index Bounds Cache
 * ========================================================================== */

void x3d_gles_buffer_invalidate_index_cache(X3dGlesBuffer *buf)
{
    if (!buf) return;
    buf->valid_u8 = false;
    buf->valid_u16 = false;
    buf->valid_u32 = false;
    buf->range_cursor = 0u;
    for (uint32_t i = 0u; i < X3D_GLES_INDEX_CACHE_SLOTS; ++i) {
        buf->ranges[i].valid = false;
    }
}

bool x3d_gles_buffer_max_index(const X3dGlContext *ctx, X3dGlesBuffer *buf,
                               size_t byte_offset, size_t count, X3dGLenum type,
                               uint32_t *out_max_idx, bool *out_has_idx)
{
    if (out_max_idx) *out_max_idx = 0u;
    if (out_has_idx) *out_has_idx = false;
    if (!ctx || !buf || !buf->shadow) return false;

    size_t elem_sz = 0u;
    if (type == GL_UNSIGNED_BYTE) elem_sz = 1u;
    else if (type == GL_UNSIGNED_SHORT) elem_sz = 2u;
    else if (type == GL_UNSIGNED_INT) elem_sz = 4u;
    else return false;

    if (byte_offset > buf->size || count > (buf->size - byte_offset) / elem_sz) {
        return false;
    }
    if (count == 0u) return true;

    bool prim_restart = ctx->cfg.is_webgl2 && ctx->prim_restart_enabled;
    /* In WebGL 2.0, PRIMITIVE_RESTART_FIXED_INDEX is always active per WebGL 2 spec 4.3.2 */
    if (ctx->cfg.is_webgl2) prim_restart = true;

    bool full_buf = (byte_offset == 0u && count * elem_sz == buf->size && !prim_restart);
    if (full_buf) {
        if (type == GL_UNSIGNED_BYTE && buf->valid_u8) {
            if (out_max_idx) *out_max_idx = buf->max_u8;
            if (out_has_idx) *out_has_idx = true;
            return true;
        }
        if (type == GL_UNSIGNED_SHORT && buf->valid_u16) {
            if (out_max_idx) *out_max_idx = buf->max_u16;
            if (out_has_idx) *out_has_idx = true;
            return true;
        }
        if (type == GL_UNSIGNED_INT && buf->valid_u32) {
            if (out_max_idx) *out_max_idx = buf->max_u32;
            if (out_has_idx) *out_has_idx = true;
            return true;
        }
    }

    for (uint32_t s = 0u; s < X3D_GLES_INDEX_CACHE_SLOTS; ++s) {
        const X3dGlesIdxRangeCache *rc = &buf->ranges[s];
        if (rc->valid && rc->byte_offset == byte_offset &&
            rc->elem_count == count && rc->type == type) {
            if (out_max_idx) *out_max_idx = rc->max_index;
            if (out_has_idx) *out_has_idx = rc->has_non_restart;
            return true;
        }
    }

    const uint8_t *p = buf->shadow + byte_offset;
    uint32_t max_v = 0u;
    bool has_any = false;
    if (type == GL_UNSIGNED_BYTE) {
        for (size_t i = 0u; i < count; ++i) {
            uint32_t v = p[i];
            if (prim_restart && v == 0xFFu) continue;
            has_any = true;
            if (v > max_v) max_v = v;
        }
    } else if (type == GL_UNSIGNED_SHORT) {
        for (size_t i = 0u; i < count; ++i) {
            uint16_t v16;
            memcpy(&v16, p + i * 2u, 2u);
            if (prim_restart && v16 == 0xFFFFu) continue;
            has_any = true;
            if ((uint32_t)v16 > max_v) max_v = (uint32_t)v16;
        }
    } else {
        for (size_t i = 0u; i < count; ++i) {
            uint32_t v32;
            memcpy(&v32, p + i * 4u, 4u);
            if (prim_restart && v32 == 0xFFFFFFFFu) continue;
            has_any = true;
            if (v32 > max_v) max_v = v32;
        }
    }

    if (full_buf) {
        if (type == GL_UNSIGNED_BYTE)  { buf->valid_u8 = true;  buf->max_u8 = max_v; }
        if (type == GL_UNSIGNED_SHORT) { buf->valid_u16 = true; buf->max_u16 = max_v; }
        if (type == GL_UNSIGNED_INT)   { buf->valid_u32 = true; buf->max_u32 = max_v; }
    }
    uint32_t slot = buf->range_cursor % X3D_GLES_INDEX_CACHE_SLOTS;
    buf->range_cursor++;
    buf->ranges[slot].valid = true;
    buf->ranges[slot].byte_offset = byte_offset;
    buf->ranges[slot].elem_count = count;
    buf->ranges[slot].type = type;
    buf->ranges[slot].max_index = max_v;
    buf->ranges[slot].has_non_restart = has_any;

    if (out_max_idx) *out_max_idx = max_v;
    if (out_has_idx) *out_has_idx = has_any;
    return true;
}

static X3dGLuint *resolve_buffer_binding_ptr(X3dGlContext *ctx, X3dGLenum target, X3dGlesBufRole *out_role)
{
    if (out_role) *out_role = X3D_BUF_ROLE_OTHER;
    switch (target) {
        case GL_ARRAY_BUFFER:
            return &ctx->bound_array_buffer;
        case GL_ELEMENT_ARRAY_BUFFER:
            if (out_role) *out_role = X3D_BUF_ROLE_ELEMENT;
            return &x3d_gles_current_vao(ctx)->element_array_buffer;
        case GL_COPY_READ_BUFFER:
            return ctx->cfg.is_webgl2 ? &ctx->bound_copy_read_buffer : NULL;
        case GL_COPY_WRITE_BUFFER:
            return ctx->cfg.is_webgl2 ? &ctx->bound_copy_write_buffer : NULL;
        case GL_PIXEL_PACK_BUFFER:
            return ctx->cfg.is_webgl2 ? &ctx->bound_pixel_pack_buffer : NULL;
        case GL_PIXEL_UNPACK_BUFFER:
            return ctx->cfg.is_webgl2 ? &ctx->bound_pixel_unpack_buffer : NULL;
        case GL_UNIFORM_BUFFER:
            return ctx->cfg.is_webgl2 ? &ctx->bound_uniform_buffer : NULL;
        case GL_TRANSFORM_FEEDBACK_BUFFER:
            return ctx->cfg.is_webgl2 ? &ctx->bound_xfb_buffer : NULL;
        default:
            return NULL;
    }
}

static bool buf_captured_by_active_xfb(X3dGlContext *ctx, X3dGLuint buf_id)
{
    if (buf_id == 0u || !ctx->cfg.is_webgl2) return false;
    const X3dGlesTransformFeedback *xfb = x3d_gles_current_xfb(ctx);
    if (!xfb || !xfb->active) return false;
    for (uint32_t i = 0u; i < X3D_GLES_MAX_XFB_BINDINGS; ++i) {
        if (xfb->bindings[i].buffer == buf_id) return true;
    }
    return false;
}

static bool valid_buffer_usage(const X3dGlContext *ctx, X3dGLenum usage)
{
    if (usage == GL_STREAM_DRAW || usage == GL_STATIC_DRAW || usage == GL_DYNAMIC_DRAW) return true;
    if (ctx->cfg.is_webgl2) {
        switch (usage) {
            case GL_STREAM_READ: case GL_STREAM_COPY:
            case GL_STATIC_READ: case GL_STATIC_COPY:
            case GL_DYNAMIC_READ: case GL_DYNAMIC_COPY:
                return true;
            default:
                break;
        }
    }
    return false;
}

X3dGLuint x3d_gl_create_buffer(X3dGlContext *ctx)
{
    if (!ctx || ctx->context_lost) return 0u;
    for (uint32_t i = 1u; i < ctx->buffer_cap; ++i) {
        if (!ctx->buffers[i].alive) {
            memset(&ctx->buffers[i], 0, sizeof(X3dGlesBuffer));
            ctx->buffers[i].alive = true;
            ctx->buffers[i].usage = GL_STATIC_DRAW;
            return i;
        }
    }
    uint32_t ncap = ctx->buffer_cap ? ctx->buffer_cap * 2u : 32u;
    X3dGlesBuffer *nb = (X3dGlesBuffer *)x3d_realloc(
        &ctx->alloc, ctx->buffers,
        (size_t)ctx->buffer_cap * sizeof(X3dGlesBuffer),
        (size_t)ncap * sizeof(X3dGlesBuffer));
    if (!nb) { x3d_gles_set_error(ctx, GL_OUT_OF_MEMORY); return 0u; }
    memset(nb + ctx->buffer_cap, 0, (size_t)(ncap - ctx->buffer_cap) * sizeof(X3dGlesBuffer));
    uint32_t id = ctx->buffer_cap ? ctx->buffer_cap : 1u;
    ctx->buffers = nb;
    ctx->buffer_cap = ncap;
    ctx->buffers[id].alive = true;
    ctx->buffers[id].usage = GL_STATIC_DRAW;
    return id;
}

void x3d_gl_delete_buffer(X3dGlContext *ctx, X3dGLuint buffer)
{
    if (!ctx || ctx->context_lost || buffer == 0u) return;
    X3dGlesBuffer *b = x3d_gles_get_buffer(ctx, buffer);
    if (!b) return;
    if (buf_captured_by_active_xfb(ctx, buffer)) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION);
        return;
    }

    x3d_gles_flush_if_in_flight(ctx, b->last_used_epoch);

    if (ctx->bound_array_buffer == buffer) ctx->bound_array_buffer = 0u;
    if (ctx->bound_copy_read_buffer == buffer) ctx->bound_copy_read_buffer = 0u;
    if (ctx->bound_copy_write_buffer == buffer) ctx->bound_copy_write_buffer = 0u;
    if (ctx->bound_pixel_pack_buffer == buffer) ctx->bound_pixel_pack_buffer = 0u;
    if (ctx->bound_pixel_unpack_buffer == buffer) ctx->bound_pixel_unpack_buffer = 0u;
    if (ctx->bound_uniform_buffer == buffer) ctx->bound_uniform_buffer = 0u;
    if (ctx->bound_xfb_buffer == buffer) ctx->bound_xfb_buffer = 0u;

    for (uint32_t i = 0u; i < X3D_GLES_MAX_UBO_BINDINGS; ++i) {
        if (ctx->ubo_bindings[i].buffer == buffer) {
            memset(&ctx->ubo_bindings[i], 0, sizeof(ctx->ubo_bindings[i]));
        }
    }
    X3dGlesTransformFeedback *xfb = x3d_gles_current_xfb(ctx);
    for (uint32_t i = 0u; i < X3D_GLES_MAX_XFB_BINDINGS; ++i) {
        if (ctx->default_xfb.bindings[i].buffer == buffer) {
            memset(&ctx->default_xfb.bindings[i], 0, sizeof(ctx->default_xfb.bindings[i]));
        }
        if (xfb && xfb->bindings[i].buffer == buffer) {
            memset(&xfb->bindings[i], 0, sizeof(xfb->bindings[i]));
        }
    }

    X3dGlesVao *vao = x3d_gles_current_vao(ctx);
    if (vao->element_array_buffer == buffer) vao->element_array_buffer = 0u;
    if (ctx->default_vao.element_array_buffer == buffer) ctx->default_vao.element_array_buffer = 0u;
    for (uint32_t i = 0u; i < X3D_GLES_MAX_VERTEX_ATTRIBS; ++i) {
        if (vao->attribs[i].buffer == buffer) vao->attribs[i].buffer = 0u;
        if (ctx->default_vao.attribs[i].buffer == buffer) ctx->default_vao.attribs[i].buffer = 0u;
    }

    if (b->shadow) x3d_free(&ctx->alloc, b->shadow, b->shadow_cap);
    if (b->rhi_buf && ctx->dev) ctx->dev->ops->destroy_buffer(ctx->dev, b->rhi_buf);
    memset(b, 0, sizeof(*b));
}

bool x3d_gl_is_buffer(X3dGlContext *ctx, X3dGLuint buffer)
{
    if (!ctx || ctx->context_lost) return false;
    const X3dGlesBuffer *b = x3d_gles_get_buffer(ctx, buffer);
    return b && b->role != X3D_BUF_ROLE_UNBOUND;
}

static bool assign_or_check_buf_role(X3dGlContext *ctx, X3dGlesBuffer *b, X3dGlesBufRole want)
{
    if (b->role == X3D_BUF_ROLE_UNBOUND) {
        b->role = want;
        return true;
    }
    if (b->role != want) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION);
        return false;
    }
    return true;
}

void x3d_gl_bind_buffer(X3dGlContext *ctx, X3dGLenum target, X3dGLuint buffer)
{
    if (!ctx || ctx->context_lost) return;
    X3dGlesBufRole role = X3D_BUF_ROLE_OTHER;
    X3dGLuint *slot = resolve_buffer_binding_ptr(ctx, target, &role);
    if (!slot) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }
    if (buffer == 0u) {
        *slot = 0u;
        return;
    }
    X3dGlesBuffer *b = x3d_gles_get_buffer(ctx, buffer);
    if (!b) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    if (!assign_or_check_buf_role(ctx, b, role)) return;
    *slot = buffer;
}

void x3d_gl_bind_buffer_base(X3dGlContext *ctx, X3dGLenum target, X3dGLuint index, X3dGLuint buffer)
{
    if (!ctx || ctx->context_lost) return;
    if (!ctx->cfg.is_webgl2 || (target != GL_UNIFORM_BUFFER && target != GL_TRANSFORM_FEEDBACK_BUFFER)) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM);
        return;
    }
    uint32_t max_idx = (target == GL_UNIFORM_BUFFER) ? X3D_GLES_MAX_UBO_BINDINGS : X3D_GLES_MAX_XFB_BINDINGS;
    if (index >= max_idx) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }

    X3dGlesTransformFeedback *xfb = x3d_gles_current_xfb(ctx);
    if (target == GL_TRANSFORM_FEEDBACK_BUFFER && xfb->active) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION);
        return;
    }
    if (buffer != 0u) {
        X3dGlesBuffer *b = x3d_gles_get_buffer(ctx, buffer);
        if (!b || !assign_or_check_buf_role(ctx, b, X3D_BUF_ROLE_OTHER)) {
            if (!b) x3d_gles_set_error(ctx, GL_INVALID_OPERATION);
            return;
        }
    }
    X3dGlesIndexedBufBinding *ib = (target == GL_UNIFORM_BUFFER)
                                       ? &ctx->ubo_bindings[index]
                                       : &xfb->bindings[index];
    ib->buffer = buffer;
    ib->offset = 0u;
    ib->size = 0u;
    ib->is_range = false;
    if (target == GL_UNIFORM_BUFFER) ctx->bound_uniform_buffer = buffer;
    else ctx->bound_xfb_buffer = buffer;
}

void x3d_gl_bind_buffer_range(X3dGlContext *ctx, X3dGLenum target, X3dGLuint index, X3dGLuint buffer,
                              X3dGLintptr offset, X3dGLsizeiptr size)
{
    if (!ctx || ctx->context_lost) return;
    if (!ctx->cfg.is_webgl2 || (target != GL_UNIFORM_BUFFER && target != GL_TRANSFORM_FEEDBACK_BUFFER)) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM);
        return;
    }
    uint32_t max_idx = (target == GL_UNIFORM_BUFFER) ? X3D_GLES_MAX_UBO_BINDINGS : X3D_GLES_MAX_XFB_BINDINGS;
    if (index >= max_idx) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
    if (buffer != 0u && (offset < 0 || size <= 0)) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE);
        return;
    }
    if (target == GL_UNIFORM_BUFFER && buffer != 0u && (offset % 256) != 0) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE);
        return;
    }
    if (target == GL_TRANSFORM_FEEDBACK_BUFFER) {
        X3dGlesTransformFeedback *xfb = x3d_gles_current_xfb(ctx);
        if (xfb->active) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
        if (buffer != 0u && (((offset & 3) != 0) || ((size & 3) != 0))) {
            x3d_gles_set_error(ctx, GL_INVALID_VALUE);
            return;
        }
    }
    if (buffer != 0u) {
        X3dGlesBuffer *b = x3d_gles_get_buffer(ctx, buffer);
        if (!b || !assign_or_check_buf_role(ctx, b, X3D_BUF_ROLE_OTHER)) {
            if (!b) x3d_gles_set_error(ctx, GL_INVALID_OPERATION);
            return;
        }
    }
    X3dGlesIndexedBufBinding *ib = (target == GL_UNIFORM_BUFFER)
                                       ? &ctx->ubo_bindings[index]
                                       : &x3d_gles_current_xfb(ctx)->bindings[index];
    ib->buffer = buffer;
    ib->offset = buffer ? (uint64_t)offset : 0u;
    ib->size = buffer ? (uint64_t)size : 0u;
    ib->is_range = (buffer != 0u);
    if (target == GL_UNIFORM_BUFFER) ctx->bound_uniform_buffer = buffer;
    else ctx->bound_xfb_buffer = buffer;
}

void x3d_gl_buffer_data(X3dGlContext *ctx, X3dGLenum target, X3dGLsizeiptr size,
                        const void *data, X3dGLenum usage)
{
    if (!ctx || ctx->context_lost) return;
    X3dGLuint *slot = resolve_buffer_binding_ptr(ctx, target, NULL);
    if (!slot) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }
    if (!valid_buffer_usage(ctx, usage)) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }
    if (size < 0) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
    X3dGlesBuffer *b = x3d_gles_get_buffer(ctx, *slot);
    if (!b || buf_captured_by_active_xfb(ctx, *slot)) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION);
        return;
    }

    x3d_gles_flush_if_in_flight(ctx, b->last_used_epoch);

    size_t sz = (size_t)size;
    size_t alloc_sz = sz >= 16u ? sz : 16u;
    if (alloc_sz > b->shadow_cap || !b->shadow) {
        uint8_t *ns = (uint8_t *)x3d_realloc(&ctx->alloc, b->shadow, b->shadow_cap, alloc_sz);
        if (!ns) { x3d_gles_set_error(ctx, GL_OUT_OF_MEMORY); return; }
        b->shadow = ns;
        b->shadow_cap = alloc_sz;
    }
    memset(b->shadow, 0, alloc_sz);
    if (sz > 0u && data) {
        memcpy(b->shadow, data, sz);
    }

    if (b->rhi_buf) {
        ctx->dev->ops->destroy_buffer(ctx->dev, b->rhi_buf);
        b->rhi_buf = NULL;
    }
    uint32_t rhi_usage = X3D_BUF_VERTEX | X3D_BUF_INDEX | X3D_BUF_UNIFORM |
                         X3D_BUF_STORAGE | X3D_BUF_COPY_SRC | X3D_BUF_COPY_DST;
    uint64_t rhi_sz = sz >= 16u ? (uint64_t)sz : 16ULL;
    X3dStatus st = ctx->dev->ops->create_buffer(ctx->dev, rhi_sz, rhi_usage, b->shadow, &b->rhi_buf);
    if (st != X3D_OK) {
        x3d_gles_set_error(ctx, GL_OUT_OF_MEMORY);
        return;
    }

    b->size = sz;
    b->usage = usage;
    x3d_gles_buffer_invalidate_index_cache(b);
}

void x3d_gl_buffer_sub_data(X3dGlContext *ctx, X3dGLenum target, X3dGLintptr offset,
                            X3dGLsizeiptr size, const void *data)
{
    if (!ctx || ctx->context_lost) return;
    X3dGLuint *slot = resolve_buffer_binding_ptr(ctx, target, NULL);
    if (!slot) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }
    if (offset < 0 || size < 0) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
    X3dGlesBuffer *b = x3d_gles_get_buffer(ctx, *slot);
    if (!b || buf_captured_by_active_xfb(ctx, *slot)) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION);
        return;
    }
    if ((size_t)offset > b->size || (size_t)size > b->size - (size_t)offset) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE);
        return;
    }
    if (size == 0) return;
    if (!data) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }

    x3d_gles_flush_if_in_flight(ctx, b->last_used_epoch);
    memcpy(b->shadow + (size_t)offset, data, (size_t)size);
    if (b->rhi_buf) {
        x3d_gles_end_pass(ctx);
        ctx->dev->ops->write_buffer(ctx->dev, b->rhi_buf, (uint64_t)offset, data, (uint64_t)size);
    }
    x3d_gles_buffer_invalidate_index_cache(b);
}

void x3d_gl_copy_buffer_sub_data(X3dGlContext *ctx, X3dGLenum read_target, X3dGLenum write_target,
                                 X3dGLintptr read_offset, X3dGLintptr write_offset, X3dGLsizeiptr size)
{
    if (!ctx || ctx->context_lost) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    X3dGLuint *rslot = resolve_buffer_binding_ptr(ctx, read_target, NULL);
    X3dGLuint *wslot = resolve_buffer_binding_ptr(ctx, write_target, NULL);
    if (!rslot || !wslot) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }
    if (read_offset < 0 || write_offset < 0 || size < 0) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE);
        return;
    }
    X3dGlesBuffer *rb = x3d_gles_get_buffer(ctx, *rslot);
    X3dGlesBuffer *wb = x3d_gles_get_buffer(ctx, *wslot);
    if (!rb || !wb || rb->role != wb->role ||
        buf_captured_by_active_xfb(ctx, *rslot) || buf_captured_by_active_xfb(ctx, *wslot)) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION);
        return;
    }
    if ((size_t)read_offset > rb->size || (size_t)size > rb->size - (size_t)read_offset ||
        (size_t)write_offset > wb->size || (size_t)size > wb->size - (size_t)write_offset) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE);
        return;
    }
    if (rb == wb && size > 0) {
        size_t r0 = (size_t)read_offset, r1 = r0 + (size_t)size;
        size_t w0 = (size_t)write_offset, w1 = w0 + (size_t)size;
        if (r0 < w1 && w0 < r1) {
            x3d_gles_set_error(ctx, GL_INVALID_VALUE);
            return;
        }
    }
    if (size == 0) return;

    x3d_gles_end_pass(ctx);
    x3d_gles_flush_if_in_flight(ctx, rb->last_used_epoch);
    x3d_gles_flush_if_in_flight(ctx, wb->last_used_epoch);

    if (rb->rhi_buf && ctx->dev->ops->read_buffer) {
        ctx->dev->ops->read_buffer(ctx->dev, rb->rhi_buf, (uint64_t)read_offset,
                                   rb->shadow + (size_t)read_offset, (uint64_t)size);
    }
    memcpy(wb->shadow + (size_t)write_offset, rb->shadow + (size_t)read_offset, (size_t)size);
    if (wb->rhi_buf) {
        ctx->dev->ops->write_buffer(ctx->dev, wb->rhi_buf, (uint64_t)write_offset,
                                    wb->shadow + (size_t)write_offset, (uint64_t)size);
    }
    x3d_gles_buffer_invalidate_index_cache(wb);
}

void x3d_gl_get_buffer_sub_data(X3dGlContext *ctx, X3dGLenum target, X3dGLintptr offset,
                                X3dGLsizeiptr size, void *dst_data)
{
    if (!ctx || ctx->context_lost) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    X3dGLuint *slot = resolve_buffer_binding_ptr(ctx, target, NULL);
    if (!slot) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }
    if (offset < 0 || size < 0) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
    X3dGlesBuffer *b = x3d_gles_get_buffer(ctx, *slot);
    if (!b || buf_captured_by_active_xfb(ctx, *slot)) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION);
        return;
    }
    if ((size_t)offset > b->size || (size_t)size > b->size - (size_t)offset) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE);
        return;
    }
    if (size == 0) return;
    if (!dst_data) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }

    x3d_gles_flush_commands(ctx, true);
    if (b->rhi_buf && ctx->dev->ops->read_buffer) {
        if (ctx->dev->ops->read_buffer(ctx->dev, b->rhi_buf, (uint64_t)offset, dst_data, (uint64_t)size) == X3D_OK) {
            memcpy(b->shadow + (size_t)offset, dst_data, (size_t)size);
            return;
        }
    }
    memcpy(dst_data, b->shadow + (size_t)offset, (size_t)size);
}

void x3d_gl_get_buffer_parameteriv(X3dGlContext *ctx, X3dGLenum target, X3dGLenum pname, X3dGLint *params)
{
    if (!ctx || ctx->context_lost || !params) return;
    X3dGLuint *slot = resolve_buffer_binding_ptr(ctx, target, NULL);
    if (!slot) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }
    const X3dGlesBuffer *b = x3d_gles_get_buffer(ctx, *slot);
    if (!b) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    if (pname == GL_BUFFER_SIZE) *params = (X3dGLint)b->size;
    else if (pname == GL_BUFFER_USAGE) *params = (X3dGLint)b->usage;
    else x3d_gles_set_error(ctx, GL_INVALID_ENUM);
}

/* ==========================================================================
 * Textures, Samplers, Renderbuffers & Framebuffers
 * ========================================================================== */

static void init_default_sampler_params(X3dGlesSamplerParams *sp)
{
    sp->wrap_s = GL_REPEAT;
    sp->wrap_t = GL_REPEAT;
    sp->wrap_r = GL_REPEAT;
    sp->min_filter = GL_NEAREST_MIPMAP_LINEAR;
    sp->mag_filter = GL_LINEAR;
    sp->min_lod = -1000.0f;
    sp->max_lod = 1000.0f;
    sp->base_level = 0;
    sp->max_level = 1000;
    sp->compare_mode = GL_NONE;
    sp->compare_func = GL_LEQUAL;
    sp->max_anisotropy = 1.0f;
}

static void detach_obj_from_fbo(X3dGlContext *ctx, X3dGLuint fbo_id, X3dGlesAttKind kind, X3dGLuint obj_id)
{
    X3dGlesFramebuffer *fb = x3d_gles_get_framebuffer(ctx, fbo_id);
    if (!fb || obj_id == 0u) return;
    if (ctx->pass_open && ctx->pass_fbo == fbo_id) x3d_gles_end_pass(ctx);
    for (uint32_t i = 0u; i < X3D_GLES_MAX_COLOR_ATT; ++i) {
        if (fb->color[i].kind == kind && fb->color[i].object_id == obj_id) {
            memset(&fb->color[i], 0, sizeof(fb->color[i]));
        }
    }
    if (fb->depth.kind == kind && fb->depth.object_id == obj_id) {
        memset(&fb->depth, 0, sizeof(fb->depth));
        fb->depth_stencil_paired = false;
    }
    if (fb->stencil.kind == kind && fb->stencil.object_id == obj_id) {
        memset(&fb->stencil, 0, sizeof(fb->stencil));
        fb->depth_stencil_paired = false;
    }
}

X3dGLuint x3d_gl_create_texture(X3dGlContext *ctx)
{
    if (!ctx || ctx->context_lost) return 0u;
    for (uint32_t i = 1u; i < ctx->texture_cap; ++i) {
        if (!ctx->textures[i].alive) {
            memset(&ctx->textures[i], 0, sizeof(X3dGlesTexture));
            ctx->textures[i].alive = true;
            init_default_sampler_params(&ctx->textures[i].params);
            return i;
        }
    }
    uint32_t ncap = ctx->texture_cap ? ctx->texture_cap * 2u : 32u;
    X3dGlesTexture *nt = (X3dGlesTexture *)x3d_realloc(
        &ctx->alloc, ctx->textures,
        (size_t)ctx->texture_cap * sizeof(X3dGlesTexture),
        (size_t)ncap * sizeof(X3dGlesTexture));
    if (!nt) { x3d_gles_set_error(ctx, GL_OUT_OF_MEMORY); return 0u; }
    memset(nt + ctx->texture_cap, 0, (size_t)(ncap - ctx->texture_cap) * sizeof(X3dGlesTexture));
    uint32_t id = ctx->texture_cap ? ctx->texture_cap : 1u;
    ctx->textures = nt;
    ctx->texture_cap = ncap;
    ctx->textures[id].alive = true;
    init_default_sampler_params(&ctx->textures[id].params);
    return id;
}

void x3d_gl_delete_texture(X3dGlContext *ctx, X3dGLuint texture)
{
    if (!ctx || ctx->context_lost || texture == 0u) return;
    X3dGlesTexture *t = x3d_gles_get_texture(ctx, texture);
    if (!t) return;
    x3d_gles_flush_if_in_flight(ctx, t->last_used_epoch);
    detach_obj_from_fbo(ctx, ctx->bound_draw_fbo, X3D_FBO_ATT_TEXTURE, texture);
    if (ctx->bound_read_fbo != ctx->bound_draw_fbo) {
        detach_obj_from_fbo(ctx, ctx->bound_read_fbo, X3D_FBO_ATT_TEXTURE, texture);
    }
    for (uint32_t u = 0u; u < X3D_GLES_MAX_TEX_UNITS; ++u) {
        if (ctx->tex_units[u].tex_2d == texture)       ctx->tex_units[u].tex_2d = 0u;
        if (ctx->tex_units[u].tex_cube == texture)     ctx->tex_units[u].tex_cube = 0u;
        if (ctx->tex_units[u].tex_3d == texture)       ctx->tex_units[u].tex_3d = 0u;
        if (ctx->tex_units[u].tex_2d_array == texture) ctx->tex_units[u].tex_2d_array = 0u;
    }
    free_texture_obj(ctx, t);
}

bool x3d_gl_is_texture(X3dGlContext *ctx, X3dGLuint texture)
{
    if (!ctx || ctx->context_lost) return false;
    const X3dGlesTexture *t = x3d_gles_get_texture(ctx, texture);
    return t && t->target != 0u;
}

void x3d_gl_bind_texture(X3dGlContext *ctx, X3dGLenum target, X3dGLuint texture)
{
    if (!ctx || ctx->context_lost) return;
    X3dGlesTexUnit *u = &ctx->tex_units[ctx->active_tex_unit];
    X3dGLuint *slot = NULL;
    if (target == GL_TEXTURE_2D) slot = &u->tex_2d;
    else if (target == GL_TEXTURE_CUBE_MAP) slot = &u->tex_cube;
    else if (target == GL_TEXTURE_3D && ctx->cfg.is_webgl2) slot = &u->tex_3d;
    else if (target == GL_TEXTURE_2D_ARRAY && ctx->cfg.is_webgl2) slot = &u->tex_2d_array;
    else { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }

    if (texture == 0u) { *slot = 0u; return; }
    X3dGlesTexture *t = x3d_gles_get_texture(ctx, texture);
    if (!t) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    if (t->target == 0u) t->target = target;
    else if (t->target != target) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    *slot = texture;
}

static bool apply_sampler_param(X3dGlContext *ctx, X3dGlesSamplerParams *sp, bool is_tex,
                                X3dGLenum pname, X3dGLint iparam, float fparam, bool is_float)
{
    switch (pname) {
        case GL_TEXTURE_WRAP_S:
        case GL_TEXTURE_WRAP_T:
        case GL_TEXTURE_WRAP_R:
            if (pname == GL_TEXTURE_WRAP_R && !ctx->cfg.is_webgl2) {
                x3d_gles_set_error(ctx, GL_INVALID_ENUM); return false;
            }
            if (iparam != (X3dGLint)GL_CLAMP_TO_EDGE &&
                iparam != (X3dGLint)GL_REPEAT &&
                iparam != (X3dGLint)GL_MIRRORED_REPEAT) {
                x3d_gles_set_error(ctx, GL_INVALID_ENUM); return false;
            }
            if (pname == GL_TEXTURE_WRAP_S) sp->wrap_s = (X3dGLenum)iparam;
            else if (pname == GL_TEXTURE_WRAP_T) sp->wrap_t = (X3dGLenum)iparam;
            else sp->wrap_r = (X3dGLenum)iparam;
            return true;
        case GL_TEXTURE_MAG_FILTER:
            if (iparam != (X3dGLint)GL_NEAREST && iparam != (X3dGLint)GL_LINEAR) {
                x3d_gles_set_error(ctx, GL_INVALID_ENUM); return false;
            }
            sp->mag_filter = (X3dGLenum)iparam;
            return true;
        case GL_TEXTURE_MIN_FILTER:
            switch ((X3dGLenum)iparam) {
                case GL_NEAREST: case GL_LINEAR:
                case GL_NEAREST_MIPMAP_NEAREST: case GL_LINEAR_MIPMAP_NEAREST:
                case GL_NEAREST_MIPMAP_LINEAR:  case GL_LINEAR_MIPMAP_LINEAR:
                    sp->min_filter = (X3dGLenum)iparam;
                    return true;
                default:
                    x3d_gles_set_error(ctx, GL_INVALID_ENUM);
                    return false;
            }
        case GL_TEXTURE_MAX_ANISOTROPY_EXT: {
            float v = is_float ? fparam : (float)iparam;
            if (!(v >= 1.0f)) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return false; }
            float mx = ctx->caps.max_anisotropy >= 1.0f ? ctx->caps.max_anisotropy : 16.0f;
            if (v > mx) v = mx;
            sp->max_anisotropy = v;
            return true;
        }
        case GL_TEXTURE_MIN_LOD:
        case GL_TEXTURE_MAX_LOD:
            if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return false; }
            if (pname == GL_TEXTURE_MIN_LOD) sp->min_lod = is_float ? fparam : (float)iparam;
            else sp->max_lod = is_float ? fparam : (float)iparam;
            return true;
        case GL_TEXTURE_COMPARE_MODE:
            if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return false; }
            if (iparam != (X3dGLint)GL_NONE && iparam != (X3dGLint)GL_COMPARE_REF_TO_TEXTURE) {
                x3d_gles_set_error(ctx, GL_INVALID_ENUM); return false;
            }
            sp->compare_mode = (X3dGLenum)iparam;
            return true;
        case GL_TEXTURE_COMPARE_FUNC:
            if (!ctx->cfg.is_webgl2 || !valid_cmp_func((X3dGLenum)iparam)) {
                x3d_gles_set_error(ctx, GL_INVALID_ENUM); return false;
            }
            sp->compare_func = (X3dGLenum)iparam;
            return true;
        case GL_TEXTURE_BASE_LEVEL:
        case GL_TEXTURE_MAX_LEVEL:
            if (!is_tex || !ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return false; }
            if (iparam < 0) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return false; }
            if (pname == GL_TEXTURE_BASE_LEVEL) sp->base_level = iparam;
            else sp->max_level = iparam;
            return true;
        default:
            x3d_gles_set_error(ctx, GL_INVALID_ENUM);
            return false;
    }
}

static bool query_sampler_param(X3dGlContext *ctx, const X3dGlesSamplerParams *sp,
                                const X3dGlesTexture *tex, X3dGLenum pname, X3dGLint *oi, float *of)
{
    X3dGLint iv = 0;
    float fv = 0.0f;
    bool is_f = false;
    switch (pname) {
        case GL_TEXTURE_WRAP_S: iv = (X3dGLint)sp->wrap_s; break;
        case GL_TEXTURE_WRAP_T: iv = (X3dGLint)sp->wrap_t; break;
        case GL_TEXTURE_WRAP_R:
            if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return false; }
            iv = (X3dGLint)sp->wrap_r; break;
        case GL_TEXTURE_MAG_FILTER: iv = (X3dGLint)sp->mag_filter; break;
        case GL_TEXTURE_MIN_FILTER: iv = (X3dGLint)sp->min_filter; break;
        case GL_TEXTURE_MAX_ANISOTROPY_EXT: fv = sp->max_anisotropy; is_f = true; break;
        case GL_TEXTURE_MIN_LOD:
            if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return false; }
            fv = sp->min_lod; is_f = true; break;
        case GL_TEXTURE_MAX_LOD:
            if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return false; }
            fv = sp->max_lod; is_f = true; break;
        case GL_TEXTURE_COMPARE_MODE:
            if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return false; }
            iv = (X3dGLint)sp->compare_mode; break;
        case GL_TEXTURE_COMPARE_FUNC:
            if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return false; }
            iv = (X3dGLint)sp->compare_func; break;
        case GL_TEXTURE_BASE_LEVEL:
            if (!tex || !ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return false; }
            iv = sp->base_level; break;
        case GL_TEXTURE_MAX_LEVEL:
            if (!tex || !ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return false; }
            iv = sp->max_level; break;
        case GL_TEXTURE_IMMUTABLE_FORMAT:
            if (!tex || !ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return false; }
            iv = tex->immutable ? 1 : 0; break;
        case GL_TEXTURE_IMMUTABLE_LEVELS:
            if (!tex || !ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return false; }
            iv = (X3dGLint)tex->immutable_levels; break;
        default:
            x3d_gles_set_error(ctx, GL_INVALID_ENUM);
            return false;
    }
    if (oi) *oi = is_f ? (X3dGLint)fv : iv;
    if (of) *of = is_f ? fv : (float)iv;
    return true;
}

static bool valid_tex_param_target(const X3dGlContext *ctx, X3dGLenum target)
{
    if (target == GL_TEXTURE_2D || target == GL_TEXTURE_CUBE_MAP) return true;
    if (ctx->cfg.is_webgl2 && (target == GL_TEXTURE_3D || target == GL_TEXTURE_2D_ARRAY)) return true;
    return false;
}

void x3d_gl_tex_parameteri(X3dGlContext *ctx, X3dGLenum target, X3dGLenum pname, X3dGLint param)
{
    if (!ctx || ctx->context_lost) return;
    if (!valid_tex_param_target(ctx, target)) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }
    X3dGlesTexture *t = x3d_gles_bound_texture(ctx, target, NULL);
    if (!t) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    apply_sampler_param(ctx, &t->params, true, pname, param, (float)param, false);
}

void x3d_gl_tex_parameterf(X3dGlContext *ctx, X3dGLenum target, X3dGLenum pname, float param)
{
    if (!ctx || ctx->context_lost) return;
    if (!valid_tex_param_target(ctx, target)) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }
    X3dGlesTexture *t = x3d_gles_bound_texture(ctx, target, NULL);
    if (!t) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    apply_sampler_param(ctx, &t->params, true, pname, (X3dGLint)param, param, true);
}

void x3d_gl_get_tex_parameteriv(X3dGlContext *ctx, X3dGLenum target, X3dGLenum pname, X3dGLint *params)
{
    if (!ctx || ctx->context_lost || !params) return;
    if (!valid_tex_param_target(ctx, target)) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }
    const X3dGlesTexture *t = x3d_gles_bound_texture(ctx, target, NULL);
    if (!t) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    query_sampler_param(ctx, &t->params, t, pname, params, NULL);
}

void x3d_gl_get_tex_parameterfv(X3dGlContext *ctx, X3dGLenum target, X3dGLenum pname, float *params)
{
    if (!ctx || ctx->context_lost || !params) return;
    if (!valid_tex_param_target(ctx, target)) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }
    const X3dGlesTexture *t = x3d_gles_bound_texture(ctx, target, NULL);
    if (!t) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    query_sampler_param(ctx, &t->params, t, pname, NULL, params);
}

X3dGLuint x3d_gl_create_sampler(X3dGlContext *ctx)
{
    if (!ctx || ctx->context_lost) return 0u;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return 0u; }
    for (uint32_t i = 1u; i < ctx->sampler_cap; ++i) {
        if (!ctx->samplers[i].alive) {
            ctx->samplers[i].alive = true;
            init_default_sampler_params(&ctx->samplers[i].params);
            return i;
        }
    }
    uint32_t ncap = ctx->sampler_cap ? ctx->sampler_cap * 2u : 16u;
    X3dGlesSamplerObj *ns = (X3dGlesSamplerObj *)x3d_realloc(
        &ctx->alloc, ctx->samplers,
        (size_t)ctx->sampler_cap * sizeof(X3dGlesSamplerObj),
        (size_t)ncap * sizeof(X3dGlesSamplerObj));
    if (!ns) { x3d_gles_set_error(ctx, GL_OUT_OF_MEMORY); return 0u; }
    memset(ns + ctx->sampler_cap, 0, (size_t)(ncap - ctx->sampler_cap) * sizeof(X3dGlesSamplerObj));
    uint32_t id = ctx->sampler_cap ? ctx->sampler_cap : 1u;
    ctx->samplers = ns;
    ctx->sampler_cap = ncap;
    ctx->samplers[id].alive = true;
    init_default_sampler_params(&ctx->samplers[id].params);
    return id;
}

void x3d_gl_delete_sampler(X3dGlContext *ctx, X3dGLuint sampler)
{
    if (!ctx || ctx->context_lost || sampler == 0u) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    if (sampler >= ctx->sampler_cap || !ctx->samplers[sampler].alive) return;
    for (uint32_t u = 0u; u < X3D_GLES_MAX_TEX_UNITS; ++u) {
        if (ctx->tex_units[u].sampler == sampler) ctx->tex_units[u].sampler = 0u;
    }
    memset(&ctx->samplers[sampler], 0, sizeof(X3dGlesSamplerObj));
}

bool x3d_gl_is_sampler(X3dGlContext *ctx, X3dGLuint sampler)
{
    if (!ctx || ctx->context_lost || !ctx->cfg.is_webgl2) return false;
    return sampler != 0u && sampler < ctx->sampler_cap && ctx->samplers[sampler].alive;
}

void x3d_gl_bind_sampler(X3dGlContext *ctx, X3dGLuint unit, X3dGLuint sampler)
{
    if (!ctx || ctx->context_lost) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    if (unit >= X3D_GLES_MAX_TEX_UNITS) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
    if (sampler != 0u && (sampler >= ctx->sampler_cap || !ctx->samplers[sampler].alive)) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION);
        return;
    }
    ctx->tex_units[unit].sampler = sampler;
}

void x3d_gl_sampler_parameteri(X3dGlContext *ctx, X3dGLuint sampler, X3dGLenum pname, X3dGLint param)
{
    if (!ctx || ctx->context_lost) return;
    if (!x3d_gl_is_sampler(ctx, sampler)) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    apply_sampler_param(ctx, &ctx->samplers[sampler].params, false, pname, param, (float)param, false);
}

void x3d_gl_sampler_parameterf(X3dGlContext *ctx, X3dGLuint sampler, X3dGLenum pname, float param)
{
    if (!ctx || ctx->context_lost) return;
    if (!x3d_gl_is_sampler(ctx, sampler)) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    apply_sampler_param(ctx, &ctx->samplers[sampler].params, false, pname, (X3dGLint)param, param, true);
}

void x3d_gl_get_sampler_parameteriv(X3dGlContext *ctx, X3dGLuint sampler, X3dGLenum pname, X3dGLint *params)
{
    if (!ctx || ctx->context_lost || !params) return;
    if (!x3d_gl_is_sampler(ctx, sampler)) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    query_sampler_param(ctx, &ctx->samplers[sampler].params, NULL, pname, params, NULL);
}

void x3d_gl_get_sampler_parameterfv(X3dGlContext *ctx, X3dGLuint sampler, X3dGLenum pname, float *params)
{
    if (!ctx || ctx->context_lost || !params) return;
    if (!x3d_gl_is_sampler(ctx, sampler)) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    query_sampler_param(ctx, &ctx->samplers[sampler].params, NULL, pname, NULL, params);
}

/* ==========================================================================
 * Renderbuffers & Framebuffers (MRT, Multisample, Layer Attachments)
 * ========================================================================== */

static void rhi_fmt_channel_bits(X3dTextureFormat fmt, X3dGLint *r, X3dGLint *g, X3dGLint *b,
                                 X3dGLint *a, X3dGLint *d, X3dGLint *s,
                                 X3dGLenum *comp_type, X3dGLenum *encoding)
{
    *r = 0; *g = 0; *b = 0; *a = 0; *d = 0; *s = 0;
    *comp_type = GL_UNSIGNED_NORMALIZED;
    *encoding = GL_LINEAR;
    switch (fmt) {
        case X3D_FMT_R8_UNORM:     *r = 8; break;
        case X3D_FMT_R8_SNORM:     *r = 8; *comp_type = GL_SIGNED_NORMALIZED; break;
        case X3D_FMT_R8_UINT:      *r = 8; *comp_type = GL_UNSIGNED_INT; break;
        case X3D_FMT_R8_SINT:      *r = 8; *comp_type = GL_INT; break;
        case X3D_FMT_R16_UINT:     *r = 16; *comp_type = GL_UNSIGNED_INT; break;
        case X3D_FMT_R16_SINT:     *r = 16; *comp_type = GL_INT; break;
        case X3D_FMT_R16_FLOAT:    *r = 16; *comp_type = GL_FLOAT; break;
        case X3D_FMT_RG8_UNORM:    *r = 8; *g = 8; break;
        case X3D_FMT_RG8_SNORM:    *r = 8; *g = 8; *comp_type = GL_SIGNED_NORMALIZED; break;
        case X3D_FMT_RG8_UINT:     *r = 8; *g = 8; *comp_type = GL_UNSIGNED_INT; break;
        case X3D_FMT_RG8_SINT:     *r = 8; *g = 8; *comp_type = GL_INT; break;
        case X3D_FMT_R32_FLOAT:    *r = 32; *comp_type = GL_FLOAT; break;
        case X3D_FMT_R32_UINT:     *r = 32; *comp_type = GL_UNSIGNED_INT; break;
        case X3D_FMT_R32_SINT:     *r = 32; *comp_type = GL_INT; break;
        case X3D_FMT_RG16_UINT:    *r = 16; *g = 16; *comp_type = GL_UNSIGNED_INT; break;
        case X3D_FMT_RG16_SINT:    *r = 16; *g = 16; *comp_type = GL_INT; break;
        case X3D_FMT_RG16_FLOAT:   *r = 16; *g = 16; *comp_type = GL_FLOAT; break;
        case X3D_FMT_RGBA8_UNORM:
        case X3D_FMT_BGRA8_UNORM:  *r = 8; *g = 8; *b = 8; *a = 8; break;
        case X3D_FMT_RGBA8_UNORM_SRGB:
        case X3D_FMT_BGRA8_UNORM_SRGB: *r = 8; *g = 8; *b = 8; *a = 8; *encoding = GL_SRGB; break;
        case X3D_FMT_RGBA8_SNORM:  *r = 8; *g = 8; *b = 8; *a = 8; *comp_type = GL_SIGNED_NORMALIZED; break;
        case X3D_FMT_RGBA8_UINT:   *r = 8; *g = 8; *b = 8; *a = 8; *comp_type = GL_UNSIGNED_INT; break;
        case X3D_FMT_RGBA8_SINT:   *r = 8; *g = 8; *b = 8; *a = 8; *comp_type = GL_INT; break;
        case X3D_FMT_RGB10A2_UNORM:*r = 10; *g = 10; *b = 10; *a = 2; break;
        case X3D_FMT_RGB10A2_UINT: *r = 10; *g = 10; *b = 10; *a = 2; *comp_type = GL_UNSIGNED_INT; break;
        case X3D_FMT_RG11B10_UFLOAT:*r = 11; *g = 11; *b = 10; *comp_type = GL_FLOAT; break;
        case X3D_FMT_RG32_FLOAT:   *r = 32; *g = 32; *comp_type = GL_FLOAT; break;
        case X3D_FMT_RG32_UINT:    *r = 32; *g = 32; *comp_type = GL_UNSIGNED_INT; break;
        case X3D_FMT_RG32_SINT:    *r = 32; *g = 32; *comp_type = GL_INT; break;
        case X3D_FMT_RGBA16_UINT:  *r = 16; *g = 16; *b = 16; *a = 16; *comp_type = GL_UNSIGNED_INT; break;
        case X3D_FMT_RGBA16_SINT:  *r = 16; *g = 16; *b = 16; *a = 16; *comp_type = GL_INT; break;
        case X3D_FMT_RGBA16_FLOAT: *r = 16; *g = 16; *b = 16; *a = 16; *comp_type = GL_FLOAT; break;
        case X3D_FMT_RGBA32_FLOAT: *r = 32; *g = 32; *b = 32; *a = 32; *comp_type = GL_FLOAT; break;
        case X3D_FMT_RGBA32_UINT:  *r = 32; *g = 32; *b = 32; *a = 32; *comp_type = GL_UNSIGNED_INT; break;
        case X3D_FMT_RGBA32_SINT:  *r = 32; *g = 32; *b = 32; *a = 32; *comp_type = GL_INT; break;
        case X3D_FMT_DEPTH16_UNORM:*d = 16; break;
        case X3D_FMT_DEPTH24_PLUS: *d = 24; break;
        case X3D_FMT_DEPTH24_PLUS_STENCIL8: *d = 24; *s = 8; break;
        case X3D_FMT_DEPTH32_FLOAT:*d = 32; *comp_type = GL_FLOAT; break;
        case X3D_FMT_DEPTH32_FLOAT_STENCIL8:*d = 32; *s = 8; *comp_type = GL_FLOAT; break;
        case X3D_FMT_STENCIL8:     *s = 8; *comp_type = GL_UNSIGNED_INT; break;
        default: break;
    }
}

X3dGLuint x3d_gl_create_renderbuffer(X3dGlContext *ctx)
{
    if (!ctx || ctx->context_lost) return 0u;
    for (uint32_t i = 1u; i < ctx->renderbuffer_cap; ++i) {
        if (!ctx->renderbuffers[i].alive) {
            memset(&ctx->renderbuffers[i], 0, sizeof(X3dGlesRenderbuffer));
            ctx->renderbuffers[i].alive = true;
            ctx->renderbuffers[i].internal_format = GL_RGBA4;
            return i;
        }
    }
    uint32_t ncap = ctx->renderbuffer_cap ? ctx->renderbuffer_cap * 2u : 16u;
    X3dGlesRenderbuffer *nr = (X3dGlesRenderbuffer *)x3d_realloc(
        &ctx->alloc, ctx->renderbuffers,
        (size_t)ctx->renderbuffer_cap * sizeof(X3dGlesRenderbuffer),
        (size_t)ncap * sizeof(X3dGlesRenderbuffer));
    if (!nr) { x3d_gles_set_error(ctx, GL_OUT_OF_MEMORY); return 0u; }
    memset(nr + ctx->renderbuffer_cap, 0, (size_t)(ncap - ctx->renderbuffer_cap) * sizeof(X3dGlesRenderbuffer));
    uint32_t id = ctx->renderbuffer_cap ? ctx->renderbuffer_cap : 1u;
    ctx->renderbuffers = nr;
    ctx->renderbuffer_cap = ncap;
    ctx->renderbuffers[id].alive = true;
    ctx->renderbuffers[id].internal_format = GL_RGBA4;
    return id;
}

void x3d_gl_delete_renderbuffer(X3dGlContext *ctx, X3dGLuint renderbuffer)
{
    if (!ctx || ctx->context_lost || renderbuffer == 0u) return;
    X3dGlesRenderbuffer *rb = x3d_gles_get_renderbuffer(ctx, renderbuffer);
    if (!rb) return;
    x3d_gles_flush_if_in_flight(ctx, rb->last_used_epoch);
    detach_obj_from_fbo(ctx, ctx->bound_draw_fbo, X3D_FBO_ATT_RENDERBUFFER, renderbuffer);
    if (ctx->bound_read_fbo != ctx->bound_draw_fbo) {
        detach_obj_from_fbo(ctx, ctx->bound_read_fbo, X3D_FBO_ATT_RENDERBUFFER, renderbuffer);
    }
    if (ctx->bound_rbo == renderbuffer) ctx->bound_rbo = 0u;
    if (rb->rhi_tex && ctx->dev) ctx->dev->ops->destroy_texture(ctx->dev, rb->rhi_tex);
    memset(rb, 0, sizeof(*rb));
}

bool x3d_gl_is_renderbuffer(X3dGlContext *ctx, X3dGLuint renderbuffer)
{
    if (!ctx || ctx->context_lost) return false;
    const X3dGlesRenderbuffer *rb = x3d_gles_get_renderbuffer(ctx, renderbuffer);
    return rb != NULL;
}

void x3d_gl_bind_renderbuffer(X3dGlContext *ctx, X3dGLenum target, X3dGLuint renderbuffer)
{
    if (!ctx || ctx->context_lost) return;
    if (target != GL_RENDERBUFFER) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }
    if (renderbuffer != 0u && !x3d_gles_get_renderbuffer(ctx, renderbuffer)) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION);
        return;
    }
    ctx->bound_rbo = renderbuffer;
}

static void rbo_storage_impl(X3dGlContext *ctx, X3dGLenum target, X3dGLsizei samples,
                             X3dGLenum internalformat, X3dGLsizei width, X3dGLsizei height, bool allow_msaa)
{
    if (!ctx || ctx->context_lost) return;
    if (target != GL_RENDERBUFFER) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }
    X3dGlesRenderbuffer *rb = x3d_gles_get_renderbuffer(ctx, ctx->bound_rbo);
    if (!rb) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    uint32_t max_sz = ctx->caps.max_texture_2d ? ctx->caps.max_texture_2d : 4096u;
    uint32_t max_smp = ctx->caps.supports_msaa_4x ? 4u : 0u;
    if (width < 0 || height < 0 || samples < 0 ||
        (uint32_t)width > max_sz || (uint32_t)height > max_sz ||
        (allow_msaa && (uint32_t)samples > max_smp)) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE);
        return;
    }

    X3dTextureFormat rhi_fmt = X3D_FMT_UNDEFINED;
    if (!x3d_gles_resolve_renderbuffer_format(ctx, internalformat, &rhi_fmt)) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM);
        return;
    }
    if (samples > 0 && (rhi_fmt == X3D_FMT_RGBA8_UINT || rhi_fmt == X3D_FMT_RGBA8_SINT ||
                        rhi_fmt == X3D_FMT_RGBA16_UINT || rhi_fmt == X3D_FMT_RGBA16_SINT ||
                        rhi_fmt == X3D_FMT_RGBA32_UINT || rhi_fmt == X3D_FMT_RGBA32_SINT ||
                        rhi_fmt == X3D_FMT_R32_UINT || rhi_fmt == X3D_FMT_R32_SINT ||
                        rhi_fmt == X3D_FMT_RG32_UINT || rhi_fmt == X3D_FMT_RG32_SINT)) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION);
        return;
    }

    if (ctx->pass_open) x3d_gles_end_pass(ctx);
    x3d_gles_flush_if_in_flight(ctx, rb->last_used_epoch);
    if (rb->rhi_tex) {
        ctx->dev->ops->destroy_texture(ctx->dev, rb->rhi_tex);
        rb->rhi_tex = NULL;
    }

    uint32_t rhi_samples = (allow_msaa && samples > 0 && ctx->caps.supports_msaa_4x) ? 4u : 1u;
    if (width > 0 && height > 0) {
        X3dTextureDesc td;
        memset(&td, 0, sizeof(td));
        td.dim = X3D_TEX_DIM_RHI_2D;
        td.format = rhi_fmt;
        td.width = (uint32_t)width;
        td.height = (uint32_t)height;
        td.depth_or_array_layers = 1u;
        td.mip_level_count = 1u;
        td.sample_count = rhi_samples;
        td.usage = X3D_TEX_RENDER_ATTACHMENT | (rhi_samples == 1u ? (X3D_TEX_SAMPLED | X3D_TEX_COPY_SRC | X3D_TEX_COPY_DST) : 0u);
        if (ctx->dev->ops->create_texture(ctx->dev, &td, &rb->rhi_tex) != X3D_OK) {
            x3d_gles_set_error(ctx, GL_OUT_OF_MEMORY);
            return;
        }
    }

    rb->width = (uint32_t)width;
    rb->height = (uint32_t)height;
    rb->samples = (allow_msaa && samples > 0) ? rhi_samples : 0u;
    rb->rhi_samples = rhi_samples;
    rb->internal_format = internalformat;
    rb->rhi_format = rhi_fmt;
}

void x3d_gl_renderbuffer_storage(X3dGlContext *ctx, X3dGLenum target, X3dGLenum internalformat,
                                 X3dGLsizei width, X3dGLsizei height)
{
    rbo_storage_impl(ctx, target, 0, internalformat, width, height, false);
}

void x3d_gl_renderbuffer_storage_multisample(X3dGlContext *ctx, X3dGLenum target, X3dGLsizei samples,
                                             X3dGLenum internalformat, X3dGLsizei width, X3dGLsizei height)
{
    if (!ctx || ctx->context_lost) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    rbo_storage_impl(ctx, target, samples, internalformat, width, height, true);
}

void x3d_gl_get_renderbuffer_parameteriv(X3dGlContext *ctx, X3dGLenum target, X3dGLenum pname, X3dGLint *params)
{
    if (!ctx || ctx->context_lost || !params) return;
    if (target != GL_RENDERBUFFER) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }
    const X3dGlesRenderbuffer *rb = x3d_gles_get_renderbuffer(ctx, ctx->bound_rbo);
    if (!rb) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }

    X3dGLint r, g, b, a, d, s;
    X3dGLenum ct, enc;
    rhi_fmt_channel_bits(rb->rhi_format, &r, &g, &b, &a, &d, &s, &ct, &enc);
    if (rb->internal_format == GL_RGBA4) { r = 4; g = 4; b = 4; a = 4; }
    else if (rb->internal_format == GL_RGB565) { r = 5; g = 6; b = 5; a = 0; }
    else if (rb->internal_format == GL_RGB5_A1) { r = 5; g = 5; b = 5; a = 1; }
    else if (rb->internal_format == GL_RGB8) { r = 8; g = 8; b = 8; a = 0; }

    switch (pname) {
        case GL_RENDERBUFFER_WIDTH:           *params = (X3dGLint)rb->width; break;
        case GL_RENDERBUFFER_HEIGHT:          *params = (X3dGLint)rb->height; break;
        case GL_RENDERBUFFER_INTERNAL_FORMAT: *params = (X3dGLint)rb->internal_format; break;
        case GL_RENDERBUFFER_SAMPLES:
            if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }
            *params = (X3dGLint)rb->samples; break;
        case GL_RENDERBUFFER_RED_SIZE:        *params = r; break;
        case GL_RENDERBUFFER_GREEN_SIZE:      *params = g; break;
        case GL_RENDERBUFFER_BLUE_SIZE:       *params = b; break;
        case GL_RENDERBUFFER_ALPHA_SIZE:      *params = a; break;
        case GL_RENDERBUFFER_DEPTH_SIZE:      *params = d; break;
        case GL_RENDERBUFFER_STENCIL_SIZE:    *params = s; break;
        default: x3d_gles_set_error(ctx, GL_INVALID_ENUM); break;
    }
}

X3dGLuint x3d_gl_create_framebuffer(X3dGlContext *ctx)
{
    if (!ctx || ctx->context_lost) return 0u;
    for (uint32_t i = 1u; i < ctx->framebuffer_cap; ++i) {
        if (!ctx->framebuffers[i].alive) {
            memset(&ctx->framebuffers[i], 0, sizeof(X3dGlesFramebuffer));
            ctx->framebuffers[i].alive = true;
            ctx->framebuffers[i].draw_buffers[0] = GL_COLOR_ATTACHMENT0;
            ctx->framebuffers[i].draw_buffer_count = 1u;
            ctx->framebuffers[i].read_buffer = GL_COLOR_ATTACHMENT0;
            return i;
        }
    }
    uint32_t ncap = ctx->framebuffer_cap ? ctx->framebuffer_cap * 2u : 16u;
    X3dGlesFramebuffer *nf = (X3dGlesFramebuffer *)x3d_realloc(
        &ctx->alloc, ctx->framebuffers,
        (size_t)ctx->framebuffer_cap * sizeof(X3dGlesFramebuffer),
        (size_t)ncap * sizeof(X3dGlesFramebuffer));
    if (!nf) { x3d_gles_set_error(ctx, GL_OUT_OF_MEMORY); return 0u; }
    memset(nf + ctx->framebuffer_cap, 0, (size_t)(ncap - ctx->framebuffer_cap) * sizeof(X3dGlesFramebuffer));
    uint32_t id = ctx->framebuffer_cap ? ctx->framebuffer_cap : 1u;
    ctx->framebuffers = nf;
    ctx->framebuffer_cap = ncap;
    ctx->framebuffers[id].alive = true;
    ctx->framebuffers[id].draw_buffers[0] = GL_COLOR_ATTACHMENT0;
    ctx->framebuffers[id].draw_buffer_count = 1u;
    ctx->framebuffers[id].read_buffer = GL_COLOR_ATTACHMENT0;
    return id;
}

void x3d_gl_delete_framebuffer(X3dGlContext *ctx, X3dGLuint framebuffer)
{
    if (!ctx || ctx->context_lost || framebuffer == 0u) return;
    X3dGlesFramebuffer *fb = x3d_gles_get_framebuffer(ctx, framebuffer);
    if (!fb) return;
    if (ctx->pass_open && ctx->pass_fbo == framebuffer) x3d_gles_end_pass(ctx);
    if (ctx->bound_draw_fbo == framebuffer) ctx->bound_draw_fbo = 0u;
    if (ctx->bound_read_fbo == framebuffer) ctx->bound_read_fbo = 0u;
    memset(fb, 0, sizeof(*fb));
}

bool x3d_gl_is_framebuffer(X3dGlContext *ctx, X3dGLuint framebuffer)
{
    if (!ctx || ctx->context_lost) return false;
    return x3d_gles_get_framebuffer(ctx, framebuffer) != NULL;
}

static bool resolve_fbo_target_id(const X3dGlContext *ctx, X3dGLenum target, X3dGLuint *out_id)
{
    if (target == GL_FRAMEBUFFER) { *out_id = ctx->bound_draw_fbo; return true; }
    if (ctx->cfg.is_webgl2 && target == GL_DRAW_FRAMEBUFFER) { *out_id = ctx->bound_draw_fbo; return true; }
    if (ctx->cfg.is_webgl2 && target == GL_READ_FRAMEBUFFER) { *out_id = ctx->bound_read_fbo; return true; }
    return false;
}

void x3d_gl_bind_framebuffer(X3dGlContext *ctx, X3dGLenum target, X3dGLuint framebuffer)
{
    if (!ctx || ctx->context_lost) return;
    bool set_draw = false, set_read = false;
    if (target == GL_FRAMEBUFFER) { set_draw = true; set_read = true; }
    else if (ctx->cfg.is_webgl2 && target == GL_DRAW_FRAMEBUFFER) set_draw = true;
    else if (ctx->cfg.is_webgl2 && target == GL_READ_FRAMEBUFFER) set_read = true;
    else { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }

    if (framebuffer != 0u && !x3d_gles_get_framebuffer(ctx, framebuffer)) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION);
        return;
    }
    if (set_draw && ctx->bound_draw_fbo != framebuffer) {
        if (ctx->pass_open) x3d_gles_end_pass(ctx);
        ctx->bound_draw_fbo = framebuffer;
    }
    if (set_read) ctx->bound_read_fbo = framebuffer;
}

static bool resolve_fbo_att_slots(X3dGlContext *ctx, X3dGlesFramebuffer *fb, X3dGLenum attachment,
                                  X3dGlesFboAttachment **out_a, X3dGlesFboAttachment **out_b, bool *out_paired)
{
    *out_a = NULL; *out_b = NULL; *out_paired = false;
    uint32_t max_c = ctx->caps.max_color_attachments ? ctx->caps.max_color_attachments : 8u;
    if (max_c > X3D_GLES_MAX_COLOR_ATT) max_c = X3D_GLES_MAX_COLOR_ATT;
    if (attachment >= GL_COLOR_ATTACHMENT0 && attachment < GL_COLOR_ATTACHMENT0 + max_c) {
        *out_a = &fb->color[attachment - GL_COLOR_ATTACHMENT0];
        return true;
    }
    if (attachment == GL_DEPTH_ATTACHMENT)   { *out_a = &fb->depth; return true; }
    if (attachment == GL_STENCIL_ATTACHMENT) { *out_a = &fb->stencil; return true; }
    if (attachment == GL_DEPTH_STENCIL_ATTACHMENT) {
        *out_a = &fb->depth; *out_b = &fb->stencil; *out_paired = true;
        return true;
    }
    return false;
}

void x3d_gl_framebuffer_renderbuffer(X3dGlContext *ctx, X3dGLenum target, X3dGLenum attachment,
                                     X3dGLenum renderbuffertarget, X3dGLuint renderbuffer)
{
    if (!ctx || ctx->context_lost) return;
    X3dGLuint fbo_id = 0u;
    if (!resolve_fbo_target_id(ctx, target, &fbo_id)) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }
    if (renderbuffer != 0u && renderbuffertarget != GL_RENDERBUFFER) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM); return;
    }
    X3dGlesFramebuffer *fb = x3d_gles_get_framebuffer(ctx, fbo_id);
    if (!fb) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    if (renderbuffer != 0u && !x3d_gles_get_renderbuffer(ctx, renderbuffer)) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
    }
    X3dGlesFboAttachment *a = NULL, *b = NULL;
    bool paired = false;
    if (!resolve_fbo_att_slots(ctx, fb, attachment, &a, &b, &paired)) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM); return;
    }
    if (ctx->pass_open && ctx->pass_fbo == fbo_id) x3d_gles_end_pass(ctx);

    X3dGlesFboAttachment val;
    memset(&val, 0, sizeof(val));
    if (renderbuffer != 0u) {
        val.kind = X3D_FBO_ATT_RENDERBUFFER;
        val.object_id = renderbuffer;
    }
    *a = val;
    if (b) *b = val;
    if (attachment == GL_DEPTH_STENCIL_ATTACHMENT) fb->depth_stencil_paired = (renderbuffer != 0u);
    else if (attachment == GL_DEPTH_ATTACHMENT || attachment == GL_STENCIL_ATTACHMENT) fb->depth_stencil_paired = false;
}

void x3d_gl_framebuffer_texture_2d(X3dGlContext *ctx, X3dGLenum target, X3dGLenum attachment,
                                   X3dGLenum textarget, X3dGLuint texture, X3dGLint level)
{
    if (!ctx || ctx->context_lost) return;
    X3dGLuint fbo_id = 0u;
    if (!resolve_fbo_target_id(ctx, target, &fbo_id)) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }
    X3dGlesFramebuffer *fb = x3d_gles_get_framebuffer(ctx, fbo_id);
    if (!fb) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    X3dGlesFboAttachment *a = NULL, *b = NULL;
    bool paired = false;
    if (!resolve_fbo_att_slots(ctx, fb, attachment, &a, &b, &paired)) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM); return;
    }

    int32_t layer = 0;
    if (texture != 0u) {
        bool is_cube_face = (textarget >= GL_TEXTURE_CUBE_MAP_POSITIVE_X &&
                             textarget <= GL_TEXTURE_CUBE_MAP_NEGATIVE_Z);
        if (textarget != GL_TEXTURE_2D && !is_cube_face) {
            x3d_gles_set_error(ctx, GL_INVALID_ENUM); return;
        }
        if (level < 0 || (!ctx->cfg.is_webgl2 && level != 0) || level >= X3D_GLES_MAX_MIP_LEVELS) {
            x3d_gles_set_error(ctx, GL_INVALID_VALUE); return;
        }
        const X3dGlesTexture *t = x3d_gles_get_texture(ctx, texture);
        if (!t || (textarget == GL_TEXTURE_2D && t->target != GL_TEXTURE_2D) ||
            (is_cube_face && t->target != GL_TEXTURE_CUBE_MAP)) {
            x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
        }
        if (is_cube_face) layer = (int32_t)(textarget - GL_TEXTURE_CUBE_MAP_POSITIVE_X);
    }

    if (ctx->pass_open && ctx->pass_fbo == fbo_id) x3d_gles_end_pass(ctx);
    X3dGlesFboAttachment val;
    memset(&val, 0, sizeof(val));
    if (texture != 0u) {
        val.kind = X3D_FBO_ATT_TEXTURE;
        val.object_id = texture;
        val.tex_target = textarget;
        val.mip_level = level;
        val.layer = layer;
    }
    *a = val;
    if (b) *b = val;
    if (attachment == GL_DEPTH_STENCIL_ATTACHMENT) fb->depth_stencil_paired = (texture != 0u);
    else if (attachment == GL_DEPTH_ATTACHMENT || attachment == GL_STENCIL_ATTACHMENT) fb->depth_stencil_paired = false;
}

void x3d_gl_framebuffer_texture_layer(X3dGlContext *ctx, X3dGLenum target, X3dGLenum attachment,
                                      X3dGLuint texture, X3dGLint level, X3dGLint layer)
{
    if (!ctx || ctx->context_lost) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    X3dGLuint fbo_id = 0u;
    if (!resolve_fbo_target_id(ctx, target, &fbo_id)) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }
    X3dGlesFramebuffer *fb = x3d_gles_get_framebuffer(ctx, fbo_id);
    if (!fb) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    X3dGlesFboAttachment *a = NULL, *b = NULL;
    bool paired = false;
    if (!resolve_fbo_att_slots(ctx, fb, attachment, &a, &b, &paired)) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM); return;
    }

    X3dGLenum ttarget = 0u;
    if (texture != 0u) {
        if (level < 0 || level >= X3D_GLES_MAX_MIP_LEVELS || layer < 0) {
            x3d_gles_set_error(ctx, GL_INVALID_VALUE); return;
        }
        const X3dGlesTexture *t = x3d_gles_get_texture(ctx, texture);
        if (!t || (t->target != GL_TEXTURE_3D && t->target != GL_TEXTURE_2D_ARRAY)) {
            x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
        }
        uint32_t max_l = (t->target == GL_TEXTURE_3D) ? ctx->caps.max_texture_3d : ctx->caps.max_array_layers;
        if (max_l && (uint32_t)layer >= max_l) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
        ttarget = t->target;
    }

    if (ctx->pass_open && ctx->pass_fbo == fbo_id) x3d_gles_end_pass(ctx);
    X3dGlesFboAttachment val;
    memset(&val, 0, sizeof(val));
    if (texture != 0u) {
        val.kind = X3D_FBO_ATT_TEXTURE;
        val.object_id = texture;
        val.tex_target = ttarget;
        val.mip_level = level;
        val.layer = layer;
    }
    *a = val;
    if (b) *b = val;
    if (attachment == GL_DEPTH_STENCIL_ATTACHMENT) fb->depth_stencil_paired = (texture != 0u);
    else if (attachment == GL_DEPTH_ATTACHMENT || attachment == GL_STENCIL_ATTACHMENT) fb->depth_stencil_paired = false;
}

X3dGLenum x3d_gl_check_framebuffer_status(X3dGlContext *ctx, X3dGLenum target)
{
    if (!ctx) return 0u;
    if (ctx->context_lost) return GL_FRAMEBUFFER_UNSUPPORTED;
    X3dGLuint fbo_id = 0u;
    if (!resolve_fbo_target_id(ctx, target, &fbo_id)) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM);
        return 0u;
    }
    return x3d_gles_check_fbo_status_internal(ctx, fbo_id, NULL, NULL, NULL);
}

void x3d_gl_draw_buffers(X3dGlContext *ctx, X3dGLsizei n, const X3dGLenum *bufs)
{
    if (!ctx || ctx->context_lost) return;
    uint32_t max_c = ctx->caps.max_color_attachments ? ctx->caps.max_color_attachments : 8u;
    if (max_c > X3D_GLES_MAX_COLOR_ATT) max_c = X3D_GLES_MAX_COLOR_ATT;
    if (n < 0 || (uint32_t)n > max_c || (n > 0 && !bufs)) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE); return;
    }
    if (ctx->bound_draw_fbo == 0u) {
        if (n != 1 || (bufs[0] != GL_NONE && bufs[0] != GL_BACK)) {
            x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
        }
        ctx->default_draw_buffer = bufs[0];
        return;
    }
    X3dGlesFramebuffer *fb = x3d_gles_get_framebuffer(ctx, ctx->bound_draw_fbo);
    if (!fb) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    for (X3dGLsizei i = 0; i < n; ++i) {
        if (bufs[i] != GL_NONE && bufs[i] != (GL_COLOR_ATTACHMENT0 + (X3dGLenum)i)) {
            x3d_gles_set_error(ctx, bufs[i] >= GL_COLOR_ATTACHMENT0 && bufs[i] < GL_COLOR_ATTACHMENT0 + 16u
                                        ? GL_INVALID_OPERATION : GL_INVALID_ENUM);
            return;
        }
    }
    if (ctx->pass_open && ctx->pass_fbo == ctx->bound_draw_fbo) x3d_gles_end_pass(ctx);
    memset(fb->draw_buffers, 0, sizeof(fb->draw_buffers));
    for (X3dGLsizei i = 0; i < n; ++i) fb->draw_buffers[i] = bufs[i];
    fb->draw_buffer_count = (uint32_t)n;
}

void x3d_gl_read_buffer(X3dGlContext *ctx, X3dGLenum src)
{
    if (!ctx || ctx->context_lost) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    if (ctx->bound_read_fbo == 0u) {
        if (src != GL_NONE && src != GL_BACK) {
            x3d_gles_set_error(ctx, src >= GL_COLOR_ATTACHMENT0 && src < GL_COLOR_ATTACHMENT0 + 16u
                                        ? GL_INVALID_OPERATION : GL_INVALID_ENUM);
            return;
        }
        ctx->default_read_buffer = src;
        return;
    }
    X3dGlesFramebuffer *fb = x3d_gles_get_framebuffer(ctx, ctx->bound_read_fbo);
    if (!fb) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    uint32_t max_c = ctx->caps.max_color_attachments ? ctx->caps.max_color_attachments : 8u;
    if (src != GL_NONE && (src < GL_COLOR_ATTACHMENT0 || src >= GL_COLOR_ATTACHMENT0 + max_c)) {
        x3d_gles_set_error(ctx, src == GL_BACK ? GL_INVALID_OPERATION : GL_INVALID_ENUM);
        return;
    }
    fb->read_buffer = src;
}

void x3d_gl_invalidate_framebuffer(X3dGlContext *ctx, X3dGLenum target, X3dGLsizei num_attachments,
                                   const X3dGLenum *attachments)
{
    if (!ctx || ctx->context_lost) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    X3dGLuint fbo_id = 0u;
    if (!resolve_fbo_target_id(ctx, target, &fbo_id)) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }
    if (num_attachments < 0 || (num_attachments > 0 && !attachments)) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE); return;
    }
    for (X3dGLsizei i = 0; i < num_attachments; ++i) {
        X3dGLenum a = attachments[i];
        if (fbo_id == 0u) {
            if (a != GL_COLOR && a != GL_DEPTH && a != GL_STENCIL && a != GL_BACK) {
                x3d_gles_set_error(ctx, GL_INVALID_ENUM); return;
            }
        } else {
            if (!(a >= GL_COLOR_ATTACHMENT0 && a < GL_COLOR_ATTACHMENT0 + X3D_GLES_MAX_COLOR_ATT) &&
                a != GL_DEPTH_ATTACHMENT && a != GL_STENCIL_ATTACHMENT && a != GL_DEPTH_STENCIL_ATTACHMENT) {
                x3d_gles_set_error(ctx, GL_INVALID_ENUM); return;
            }
        }
    }
}

void x3d_gl_get_framebuffer_attachment_parameteriv(X3dGlContext *ctx, X3dGLenum target,
                                                   X3dGLenum attachment, X3dGLenum pname, X3dGLint *params)
{
    if (!ctx || ctx->context_lost || !params) return;
    X3dGLuint fbo_id = 0u;
    if (!resolve_fbo_target_id(ctx, target, &fbo_id)) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }

    if (fbo_id == 0u) {
        if (!ctx->cfg.is_webgl2 || (attachment != GL_BACK && attachment != GL_DEPTH && attachment != GL_STENCIL)) {
            x3d_gles_set_error(ctx, ctx->cfg.is_webgl2 ? GL_INVALID_ENUM : GL_INVALID_OPERATION);
            return;
        }
        bool present = (attachment == GL_BACK) ||
                       (attachment == GL_DEPTH && ctx->cfg.depth) ||
                       (attachment == GL_STENCIL && ctx->cfg.stencil);
        if (pname == GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE) {
            *params = present ? (X3dGLint)GL_FRAMEBUFFER_DEFAULT : (X3dGLint)GL_NONE;
            return;
        }
        if (!present) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
        X3dGLint r, g, b, a, d, s;
        X3dGLenum ct, enc;
        rhi_fmt_channel_bits(attachment == GL_BACK ? ctx->default_color_fmt : ctx->default_ds_fmt,
                             &r, &g, &b, &a, &d, &s, &ct, &enc);
        if (!ctx->cfg.alpha) a = 0;
        switch (pname) {
            case GL_FRAMEBUFFER_ATTACHMENT_RED_SIZE:     *params = (attachment == GL_BACK) ? r : 0; break;
            case GL_FRAMEBUFFER_ATTACHMENT_GREEN_SIZE:   *params = (attachment == GL_BACK) ? g : 0; break;
            case GL_FRAMEBUFFER_ATTACHMENT_BLUE_SIZE:    *params = (attachment == GL_BACK) ? b : 0; break;
            case GL_FRAMEBUFFER_ATTACHMENT_ALPHA_SIZE:   *params = (attachment == GL_BACK) ? a : 0; break;
            case GL_FRAMEBUFFER_ATTACHMENT_DEPTH_SIZE:   *params = (attachment == GL_DEPTH) ? d : 0; break;
            case GL_FRAMEBUFFER_ATTACHMENT_STENCIL_SIZE: *params = (attachment == GL_STENCIL) ? s : 0; break;
            case GL_FRAMEBUFFER_ATTACHMENT_COMPONENT_TYPE: *params = (X3dGLint)ct; break;
            case GL_FRAMEBUFFER_ATTACHMENT_COLOR_ENCODING: *params = (X3dGLint)enc; break;
            default: x3d_gles_set_error(ctx, GL_INVALID_ENUM); break;
        }
        return;
    }

    X3dGlesFramebuffer *fb = x3d_gles_get_framebuffer(ctx, fbo_id);
    if (!fb) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    X3dGlesFboAttachment *att = NULL, *att2 = NULL;
    bool paired = false;
    if (!resolve_fbo_att_slots(ctx, fb, attachment, &att, &att2, &paired)) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM); return;
    }
    if (attachment == GL_DEPTH_STENCIL_ATTACHMENT &&
        (fb->depth.kind != fb->stencil.kind || fb->depth.object_id != fb->stencil.object_id)) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
    }
    if (pname == GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE) {
        if (att->kind == X3D_FBO_ATT_TEXTURE) *params = (X3dGLint)GL_TEXTURE;
        else if (att->kind == X3D_FBO_ATT_RENDERBUFFER) *params = (X3dGLint)GL_RENDERBUFFER;
        else *params = (X3dGLint)GL_NONE;
        return;
    }
    if (att->kind == X3D_FBO_ATT_NONE) {
        if (pname == GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME) { *params = 0; return; }
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
    }
    if (pname == GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME) { *params = (X3dGLint)att->object_id; return; }

    X3dTexture *rtex = NULL;
    X3dTextureFormat rfmt = X3D_FMT_UNDEFINED;
    (void)x3d_gles_resolve_fbo_attachment(ctx, att, &rtex, &rfmt, NULL, NULL, NULL, NULL, NULL, NULL);
    X3dGLint r, g, b, a, d, s;
    X3dGLenum ct, enc;
    rhi_fmt_channel_bits(rfmt, &r, &g, &b, &a, &d, &s, &ct, &enc);

    switch (pname) {
        case GL_FRAMEBUFFER_ATTACHMENT_TEXTURE_LEVEL:
            if (att->kind != X3D_FBO_ATT_TEXTURE) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }
            *params = att->mip_level; break;
        case GL_FRAMEBUFFER_ATTACHMENT_TEXTURE_CUBE_MAP_FACE:
            if (att->kind != X3D_FBO_ATT_TEXTURE) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }
            *params = (att->tex_target >= GL_TEXTURE_CUBE_MAP_POSITIVE_X &&
                       att->tex_target <= GL_TEXTURE_CUBE_MAP_NEGATIVE_Z) ? (X3dGLint)att->tex_target : 0;
            break;
        case GL_FRAMEBUFFER_ATTACHMENT_TEXTURE_LAYER:
            if (!ctx->cfg.is_webgl2 || att->kind != X3D_FBO_ATT_TEXTURE) {
                x3d_gles_set_error(ctx, GL_INVALID_ENUM); return;
            }
            *params = att->layer; break;
        case GL_FRAMEBUFFER_ATTACHMENT_RED_SIZE:     if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; } *params = r; break;
        case GL_FRAMEBUFFER_ATTACHMENT_GREEN_SIZE:   if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; } *params = g; break;
        case GL_FRAMEBUFFER_ATTACHMENT_BLUE_SIZE:    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; } *params = b; break;
        case GL_FRAMEBUFFER_ATTACHMENT_ALPHA_SIZE:   if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; } *params = a; break;
        case GL_FRAMEBUFFER_ATTACHMENT_DEPTH_SIZE:   if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; } *params = d; break;
        case GL_FRAMEBUFFER_ATTACHMENT_STENCIL_SIZE: if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; } *params = s; break;
        case GL_FRAMEBUFFER_ATTACHMENT_COMPONENT_TYPE: if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; } *params = (X3dGLint)ct; break;
        case GL_FRAMEBUFFER_ATTACHMENT_COLOR_ENCODING: if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; } *params = (X3dGLint)enc; break;
        default: x3d_gles_set_error(ctx, GL_INVALID_ENUM); break;
    }
}

/* ==========================================================================
 * Shaders & Programs (Compilation, Linking, Reflection, XFB & UBOs)
 * ========================================================================== */

static void set_obj_log(const X3dAllocator *a, char **dst, size_t *dst_cap, const char *msg)
{
    if (!msg) msg = "";
    size_t need = strlen(msg) + 1u;
    if (need > *dst_cap || !*dst) {
        char *nb = (char *)x3d_realloc(a, *dst, *dst_cap, need);
        if (!nb) return;
        *dst = nb;
        *dst_cap = need;
    }
    memcpy(*dst, msg, need);
}

static bool detect_glsl_es_300(const char *src, size_t len)
{
    size_t i = 0u;
    while (i < len) {
        char c = src[i];
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') { i++; continue; }
        if (c == '/' && i + 1u < len && src[i + 1u] == '/') {
            i += 2u;
            while (i < len && src[i] != '\n') i++;
            continue;
        }
        if (c == '/' && i + 1u < len && src[i + 1u] == '*') {
            i += 2u;
            while (i + 1u < len && !(src[i] == '*' && src[i + 1u] == '/')) i++;
            i += 2u;
            continue;
        }
        break;
    }
    if (i < len && src[i] == '#') {
        i++;
        while (i < len && (src[i] == ' ' || src[i] == '\t')) i++;
        if (i + 7u <= len && memcmp(src + i, "version", 7u) == 0) {
            i += 7u;
            while (i < len && (src[i] == ' ' || src[i] == '\t')) i++;
            if (i + 3u <= len && memcmp(src + i, "300", 3u) == 0) return true;
        }
    }
    return false;
}

static X3dStatus compile_stage_source(X3dGlContext *ctx, const char *src, size_t len,
                                      X3dShaderLang lang, X3dShaderStage stage, bool flip_ndc_y,
                                      const X3dAttrBinding *attrs, uint32_t attr_count,
                                      const char *const *xfb_vars, uint32_t xfb_count,
                                      X3dGlesCompiledStage **out_stage, char **log_dst, size_t *log_cap)
{
    *out_stage = NULL;
    X3dTargetLang tgt = X3D_TARGET_MSL;
    if (ctx->dev->kind == X3D_BACKEND_VULKAN) tgt = X3D_TARGET_SPIRV;
    else if (ctx->dev->kind == X3D_BACKEND_GLES) tgt = X3D_TARGET_GLSL_ES3;
    else if (ctx->dev->kind == X3D_BACKEND_GL) tgt = X3D_TARGET_GLSL_330;

    X3dCompileOptions opts;
    x3d_compile_options_init(&opts, lang, stage, tgt);
    opts.flip_ndc_y = flip_ndc_y;
    opts.explicit_attrs = attrs;
    opts.explicit_attr_count = attr_count;
    opts.xfb_varyings = xfb_vars;
    opts.xfb_varying_count = xfb_count;
    opts.max_vertex_attribs = ctx->caps.max_vertex_attribs ? ctx->caps.max_vertex_attribs : 16u;
    opts.max_draw_buffers = ctx->caps.max_color_attachments ? ctx->caps.max_color_attachments : 8u;

    X3dGlesCompiledStage *cs = (X3dGlesCompiledStage *)x3d_calloc(&ctx->alloc, 1u, sizeof(X3dGlesCompiledStage));
    if (!cs) return X3D_ERR_NOMEM;

    X3dStatus st = ctx->dev->ops->create_shader_from_source(
        ctx->dev, src, len, &opts, &cs->compiled, &cs->rhi_shader);
    if (log_dst && log_cap) {
        set_obj_log(&ctx->alloc, log_dst, log_cap, cs->compiled.info_log ? cs->compiled.info_log : "");
    }
    if (st != X3D_OK || !cs->rhi_shader) {
        if (cs->rhi_shader && ctx->dev->ops->destroy_shader) {
            ctx->dev->ops->destroy_shader(ctx->dev, cs->rhi_shader);
        }
        x3d_compile_result_free(&cs->compiled);
        x3d_free(&ctx->alloc, cs, sizeof(X3dGlesCompiledStage));
        return st != X3D_OK ? st : X3D_ERR_COMPILE;
    }

    cs->ref_count = 1u;
    cs->serial = ++ctx->next_shader_serial;
    cs->lang = lang;
    cs->stage = stage;
    *out_stage = cs;
    return X3D_OK;
}

static char *build_padded_fs_source(X3dGlContext *ctx, const char *src, size_t len,
                                    uint32_t pad_vec4s, uint32_t pad_samplers, size_t *out_len)
{
    /* Find insertion point right after any leading #version / #extension lines */
    size_t ins = 0u;
    size_t pos = 0u;
    while (pos < len) {
        size_t line_start = pos;
        while (pos < len && (src[pos] == ' ' || src[pos] == '\t' || src[pos] == '\r')) pos++;
        if (pos < len && src[pos] == '\n') { pos++; continue; }
        if (pos + 1u < len && src[pos] == '/' && src[pos + 1u] == '/') {
            while (pos < len && src[pos] != '\n') pos++;
            if (pos < len) pos++;
            continue;
        }
        if (pos < len && src[pos] == '#') {
            size_t p2 = pos + 1u;
            while (p2 < len && (src[p2] == ' ' || src[p2] == '\t')) p2++;
            bool is_ver = (p2 + 7u <= len && memcmp(src + p2, "version", 7u) == 0);
            bool is_ext = (p2 + 9u <= len && memcmp(src + p2, "extension", 9u) == 0);
            if (is_ver || is_ext) {
                while (pos < len && src[pos] != '\n') pos++;
                if (pos < len) pos++;
                ins = pos;
                continue;
            }
        }
        pos = line_start;
        break;
    }

    X3dStrBuf sb;
    x3d_sb_init(&sb, &ctx->alloc);
    if (ins > 0u) x3d_sb_append_n(&sb, src, ins);
    if (pad_vec4s > 0u) {
        x3d_sb_printf(&sb, "uniform mediump vec4 _x3d_pad_u[%u];\n", pad_vec4s);
    }
    for (uint32_t s = 0u; s < pad_samplers; ++s) {
        x3d_sb_printf(&sb, "uniform lowp sampler2D _x3d_pad_s%u;\n", s);
    }
    if (ins < len) x3d_sb_append_n(&sb, src + ins, len - ins);
    return x3d_sb_detach(&sb, out_len);
}

X3dGLuint x3d_gl_create_shader(X3dGlContext *ctx, X3dGLenum type)
{
    if (!ctx || ctx->context_lost) return 0u;
    if (type != GL_VERTEX_SHADER && type != GL_FRAGMENT_SHADER) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM);
        return 0u;
    }
    for (uint32_t i = 1u; i < ctx->shader_cap; ++i) {
        if (!ctx->shaders[i].alive) {
            memset(&ctx->shaders[i], 0, sizeof(X3dGlesShader));
            ctx->shaders[i].alive = true;
            ctx->shaders[i].type = type;
            return i;
        }
    }
    uint32_t ncap = ctx->shader_cap ? ctx->shader_cap * 2u : 16u;
    X3dGlesShader *ns = (X3dGlesShader *)x3d_realloc(
        &ctx->alloc, ctx->shaders,
        (size_t)ctx->shader_cap * sizeof(X3dGlesShader),
        (size_t)ncap * sizeof(X3dGlesShader));
    if (!ns) { x3d_gles_set_error(ctx, GL_OUT_OF_MEMORY); return 0u; }
    memset(ns + ctx->shader_cap, 0, (size_t)(ncap - ctx->shader_cap) * sizeof(X3dGlesShader));
    uint32_t id = ctx->shader_cap ? ctx->shader_cap : 1u;
    ctx->shaders = ns;
    ctx->shader_cap = ncap;
    ctx->shaders[id].alive = true;
    ctx->shaders[id].type = type;
    return id;
}

void x3d_gl_delete_shader(X3dGlContext *ctx, X3dGLuint shader)
{
    if (!ctx || ctx->context_lost || shader == 0u) return;
    X3dGlesShader *sh = get_shader(ctx, shader);
    if (!sh) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
    if (sh->attach_count > 0u) {
        sh->delete_pending = true;
        return;
    }
    free_shader_obj(ctx, sh);
}

bool x3d_gl_is_shader(X3dGlContext *ctx, X3dGLuint shader)
{
    if (!ctx || ctx->context_lost) return false;
    return get_shader(ctx, shader) != NULL;
}

void x3d_gl_shader_source(X3dGlContext *ctx, X3dGLuint shader, const char *source, size_t length)
{
    if (!ctx || ctx->context_lost) return;
    X3dGlesShader *sh = get_shader(ctx, shader);
    if (!sh) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
    if (!source) { source = ""; length = 0u; }
    else if (length == 0u) length = strlen(source);

    size_t need = length + 1u;
    if (need > sh->source_cap || !sh->source) {
        char *nb = (char *)x3d_realloc(&ctx->alloc, sh->source, sh->source_cap, need);
        if (!nb) { x3d_gles_set_error(ctx, GL_OUT_OF_MEMORY); return; }
        sh->source = nb;
        sh->source_cap = need;
    }
    if (length > 0u) memcpy(sh->source, source, length);
    sh->source[length] = '\0';
    sh->source_len = length;
}

void x3d_gl_compile_shader(X3dGlContext *ctx, X3dGLuint shader)
{
    if (!ctx || ctx->context_lost) return;
    X3dGlesShader *sh = get_shader(ctx, shader);
    if (!sh) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }

    if (sh->stage) {
        stage_release(ctx, sh->stage);
        sh->stage = NULL;
    }
    sh->compile_status = false;

    const char *src = sh->source ? sh->source : "";
    size_t len = sh->source ? sh->source_len : 0u;
    bool is_300 = detect_glsl_es_300(src, len);
    if (is_300 && !ctx->cfg.is_webgl2) {
        set_obj_log(&ctx->alloc, &sh->info_log, &sh->info_log_cap,
                    "ERROR: #version 300 es is not supported in WebGL 1.0");
        return;
    }

    X3dShaderLang lang = is_300 ? X3D_SHADER_LANG_GLSL_ES_300 : X3D_SHADER_LANG_GLSL_ES_100;
    X3dShaderStage stg = (sh->type == GL_VERTEX_SHADER) ? X3D_STAGE_VERTEX : X3D_STAGE_FRAGMENT;
    X3dGlesCompiledStage *cs = NULL;
    X3dStatus st = compile_stage_source(ctx, src, len, lang, stg, false, NULL, 0u, NULL, 0u,
                                        &cs, &sh->info_log, &sh->info_log_cap);
    if (st == X3D_OK && cs) {
        sh->stage = cs;
        sh->compile_status = true;
    } else if (!sh->info_log || !sh->info_log[0]) {
        set_obj_log(&ctx->alloc, &sh->info_log, &sh->info_log_cap, "ERROR: shader compilation failed");
    }
}

void x3d_gl_get_shaderiv(X3dGlContext *ctx, X3dGLuint shader, X3dGLenum pname, X3dGLint *params)
{
    if (!ctx || ctx->context_lost || !params) return;
    const X3dGlesShader *sh = get_shader(ctx, shader);
    if (!sh) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
    switch (pname) {
        case GL_SHADER_TYPE:          *params = (X3dGLint)sh->type; break;
        case GL_DELETE_STATUS:        *params = sh->delete_pending ? 1 : 0; break;
        case GL_COMPILE_STATUS:       *params = sh->compile_status ? 1 : 0; break;
        case GL_INFO_LOG_LENGTH:      *params = (sh->info_log && sh->info_log[0]) ? (X3dGLint)(strlen(sh->info_log) + 1u) : 0; break;
        case GL_SHADER_SOURCE_LENGTH: *params = sh->source ? (X3dGLint)(sh->source_len + 1u) : 0; break;
        default: x3d_gles_set_error(ctx, GL_INVALID_ENUM); break;
    }
}

const char *x3d_gl_get_shader_info_log(X3dGlContext *ctx, X3dGLuint shader)
{
    if (!ctx || ctx->context_lost) return "";
    const X3dGlesShader *sh = get_shader(ctx, shader);
    if (!sh) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return ""; }
    return sh->info_log ? sh->info_log : "";
}

const char *x3d_gl_get_shader_source(X3dGlContext *ctx, X3dGLuint shader)
{
    if (!ctx || ctx->context_lost) return "";
    const X3dGlesShader *sh = get_shader(ctx, shader);
    if (!sh) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return ""; }
    return sh->source ? sh->source : "";
}

const char *x3d_gl_get_translated_shader_source(X3dGlContext *ctx, X3dGLuint shader)
{
    if (!ctx || ctx->context_lost) return "";
    const X3dGlesShader *sh = get_shader(ctx, shader);
    if (!sh) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return ""; }
    if (sh->stage && sh->stage->compiled.text_code) return sh->stage->compiled.text_code;
    return "";
}

void x3d_gl_get_shader_precision_format(X3dGlContext *ctx, X3dGLenum shadertype, X3dGLenum precisiontype,
                                        X3dGLint range[2], X3dGLint *precision)
{
    if (!ctx || ctx->context_lost || !range || !precision) return;
    if (shadertype != GL_VERTEX_SHADER && shadertype != GL_FRAGMENT_SHADER) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM); return;
    }
    switch (precisiontype) {
        case GL_LOW_FLOAT:
        case GL_MEDIUM_FLOAT:
        case GL_HIGH_FLOAT:
            range[0] = 127; range[1] = 127; *precision = 23;
            break;
        case GL_LOW_INT:
        case GL_MEDIUM_INT:
        case GL_HIGH_INT:
            range[0] = 31; range[1] = 30; *precision = 0;
            break;
        default:
            x3d_gles_set_error(ctx, GL_INVALID_ENUM);
            break;
    }
}

X3dGLuint x3d_gl_create_program(X3dGlContext *ctx)
{
    if (!ctx || ctx->context_lost) return 0u;
    for (uint32_t i = 1u; i < ctx->program_cap; ++i) {
        if (!ctx->programs[i].alive) {
            memset(&ctx->programs[i], 0, sizeof(X3dGlesProgram));
            ctx->programs[i].alive = true;
            ctx->programs[i].pending_xfb_mode = GL_INTERLEAVED_ATTRIBS;
            return i;
        }
    }
    uint32_t ncap = ctx->program_cap ? ctx->program_cap * 2u : 16u;
    X3dGlesProgram *np = (X3dGlesProgram *)x3d_realloc(
        &ctx->alloc, ctx->programs,
        (size_t)ctx->program_cap * sizeof(X3dGlesProgram),
        (size_t)ncap * sizeof(X3dGlesProgram));
    if (!np) { x3d_gles_set_error(ctx, GL_OUT_OF_MEMORY); return 0u; }
    memset(np + ctx->program_cap, 0, (size_t)(ncap - ctx->program_cap) * sizeof(X3dGlesProgram));
    uint32_t id = ctx->program_cap ? ctx->program_cap : 1u;
    ctx->programs = np;
    ctx->program_cap = ncap;
    ctx->programs[id].alive = true;
    ctx->programs[id].pending_xfb_mode = GL_INTERLEAVED_ATTRIBS;
    return id;
}

void x3d_gl_delete_program(X3dGlContext *ctx, X3dGLuint program)
{
    if (!ctx || ctx->context_lost || program == 0u) return;
    X3dGlesProgram *p = x3d_gles_get_program(ctx, program);
    if (!p) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
    if (ctx->current_program == program) {
        p->delete_pending = true;
        return;
    }
    free_program_obj(ctx, p);
}

bool x3d_gl_is_program(X3dGlContext *ctx, X3dGLuint program)
{
    if (!ctx || ctx->context_lost) return false;
    return x3d_gles_get_program(ctx, program) != NULL;
}

void x3d_gl_attach_shader(X3dGlContext *ctx, X3dGLuint program, X3dGLuint shader)
{
    if (!ctx || ctx->context_lost) return;
    X3dGlesProgram *p = x3d_gles_get_program(ctx, program);
    X3dGlesShader *sh = get_shader(ctx, shader);
    if (!p || !sh) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
    if (sh->type == GL_VERTEX_SHADER) {
        if (p->attached_vs != 0u) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
        p->attached_vs = shader;
    } else {
        if (p->attached_fs != 0u) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
        p->attached_fs = shader;
    }
    sh->attach_count++;
}

void x3d_gl_detach_shader(X3dGlContext *ctx, X3dGLuint program, X3dGLuint shader)
{
    if (!ctx || ctx->context_lost) return;
    X3dGlesProgram *p = x3d_gles_get_program(ctx, program);
    X3dGlesShader *sh = get_shader(ctx, shader);
    if (!p || !sh) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
    if (p->attached_vs == shader) p->attached_vs = 0u;
    else if (p->attached_fs == shader) p->attached_fs = 0u;
    else { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    detach_program_shader_ref(ctx, shader);
}

void x3d_gl_bind_attrib_location(X3dGlContext *ctx, X3dGLuint program, X3dGLuint index, const char *name)
{
    if (!ctx || ctx->context_lost) return;
    X3dGlesProgram *p = x3d_gles_get_program(ctx, program);
    if (!p || !name) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
    uint32_t max_a = ctx->caps.max_vertex_attribs ? ctx->caps.max_vertex_attribs : 16u;
    if (index >= max_a) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
    if (strncmp(name, "gl_", 3u) == 0) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }

    for (uint32_t i = 0u; i < p->pending_attr_count; ++i) {
        if (p->pending_attrs[i].name && strcmp(p->pending_attrs[i].name, name) == 0) {
            p->pending_attrs[i].location = index;
            return;
        }
    }
    if (p->pending_attr_count == p->pending_attr_cap) {
        uint32_t ncap = p->pending_attr_cap ? p->pending_attr_cap * 2u : 8u;
        X3dGlesExplicitAttr *na = (X3dGlesExplicitAttr *)x3d_realloc(
            &ctx->alloc, p->pending_attrs,
            (size_t)p->pending_attr_cap * sizeof(X3dGlesExplicitAttr),
            (size_t)ncap * sizeof(X3dGlesExplicitAttr));
        if (!na) { x3d_gles_set_error(ctx, GL_OUT_OF_MEMORY); return; }
        p->pending_attrs = na;
        p->pending_attr_cap = ncap;
    }
    char *copy = x3d_strdup(&ctx->alloc, name);
    if (!copy) { x3d_gles_set_error(ctx, GL_OUT_OF_MEMORY); return; }
    p->pending_attrs[p->pending_attr_count].name = copy;
    p->pending_attrs[p->pending_attr_count].location = index;
    p->pending_attr_count++;
}

void x3d_gl_transform_feedback_varyings(X3dGlContext *ctx, X3dGLuint program, X3dGLsizei count,
                                        const char *const *varyings, X3dGLenum buffer_mode)
{
    if (!ctx || ctx->context_lost) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    if (buffer_mode != GL_INTERLEAVED_ATTRIBS && buffer_mode != GL_SEPARATE_ATTRIBS) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM); return;
    }
    if (count < 0 || (count > 0 && !varyings) ||
        (buffer_mode == GL_SEPARATE_ATTRIBS && (uint32_t)count > X3D_GLES_MAX_XFB_BINDINGS)) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE); return;
    }
    X3dGlesProgram *p = x3d_gles_get_program(ctx, program);
    if (!p) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }

    for (uint32_t i = 0u; i < p->pending_xfb_count; ++i) {
        if (p->pending_xfb_names[i]) {
            x3d_free(&ctx->alloc, p->pending_xfb_names[i], strlen(p->pending_xfb_names[i]) + 1u);
            p->pending_xfb_names[i] = NULL;
        }
    }
    p->pending_xfb_count = 0u;
    p->pending_xfb_mode = buffer_mode;
    if (count == 0) return;

    if ((uint32_t)count > p->pending_xfb_cap) {
        char **nn = (char **)x3d_realloc(&ctx->alloc, p->pending_xfb_names,
                                         (size_t)p->pending_xfb_cap * sizeof(char *),
                                         (size_t)count * sizeof(char *));
        if (!nn) { x3d_gles_set_error(ctx, GL_OUT_OF_MEMORY); return; }
        p->pending_xfb_names = nn;
        p->pending_xfb_cap = (uint32_t)count;
    }
    for (X3dGLsizei i = 0; i < count; ++i) {
        char *c = x3d_strdup(&ctx->alloc, varyings[i] ? varyings[i] : "");
        if (!c) { x3d_gles_set_error(ctx, GL_OUT_OF_MEMORY); return; }
        p->pending_xfb_names[p->pending_xfb_count++] = c;
    }
}

static bool add_prog_uniform_from_refl(X3dGlContext *ctx, X3dGlesProgram *p, const X3dReflUniform *ru,
                                       bool is_vs, int32_t mapped_ubo_idx, char *err_buf, size_t err_cap)
{
    if (strncmp(ru->name, "_x3d_pad_", 9u) == 0) return true;

    for (uint32_t i = 0u; i < p->uniform_count; ++i) {
        X3dGlesProgramUniform *eu = &p->uniforms[i];
        if (strcmp(eu->base_name, ru->name) == 0 && eu->ubo_index == mapped_ubo_idx) {
            uint32_t r_arr = ru->array_size ? ru->array_size : 1u;
            if (eu->refl_type != ru->type || eu->array_size != r_arr) {
                snprintf(err_buf, err_cap, "LINK ERROR: uniform '%s' type/size mismatch across stages", ru->name);
                return false;
            }
            if (!is_vs) {
                if (mapped_ubo_idx < 0 && ru->texture_slot < 0 && ru->sampler_slot < 0) {
                    eu->fs_byte_offset = (int32_t)ru->byte_offset;
                }
                if (ru->texture_slot >= 0) eu->fs_tex_slot = ru->texture_slot;
                if (ru->sampler_slot >= 0) eu->fs_samp_slot = ru->sampler_slot;
            }
            return true;
        }
    }

    if (p->uniform_count == p->uniform_cap) {
        uint32_t ncap = p->uniform_cap ? p->uniform_cap * 2u : 16u;
        X3dGlesProgramUniform *nu = (X3dGlesProgramUniform *)x3d_realloc(
            &ctx->alloc, p->uniforms,
            (size_t)p->uniform_cap * sizeof(X3dGlesProgramUniform),
            (size_t)ncap * sizeof(X3dGlesProgramUniform));
        if (!nu) {
            snprintf(err_buf, err_cap, "LINK ERROR: out of memory");
            return false;
        }
        p->uniforms = nu;
        p->uniform_cap = ncap;
    }

    X3dGlesProgramUniform *u = &p->uniforms[p->uniform_count];
    memset(u, 0, sizeof(*u));
    snprintf(u->base_name, sizeof(u->base_name), "%s", ru->name);
    u->array_size = ru->array_size ? ru->array_size : 1u;
    u->is_array = (ru->is_array || u->array_size > 1u || ru->array_stride > 0u);
    if (u->is_array) {
        snprintf(u->active_name, sizeof(u->active_name), "%s[0]", u->base_name);
    } else {
        snprintf(u->active_name, sizeof(u->active_name), "%s", u->base_name);
    }
    u->refl_type = ru->type;
    u->gl_type = refl_to_gl_type(ru->type, &u->cpu_elem_bytes, NULL, NULL);
    u->base_location = -1;
    u->ubo_index = mapped_ubo_idx;
    u->vs_byte_offset = -1;
    u->fs_byte_offset = -1;
    u->vs_tex_slot = -1;
    u->vs_samp_slot = -1;
    u->fs_tex_slot = -1;
    u->fs_samp_slot = -1;
    u->block_offset = (mapped_ubo_idx >= 0) ? ru->byte_offset : 0u;
    u->array_stride = ru->array_stride;
    u->matrix_stride = ru->matrix_stride;
    u->is_row_major = ru->is_row_major;
    u->group = ru->group;
    u->binding = ru->binding;

    if (is_vs) {
        if (mapped_ubo_idx < 0 && ru->texture_slot < 0 && ru->sampler_slot < 0) {
            u->vs_byte_offset = (int32_t)ru->byte_offset;
        }
        u->vs_tex_slot = ru->texture_slot;
        u->vs_samp_slot = ru->sampler_slot;
    } else {
        if (mapped_ubo_idx < 0 && ru->texture_slot < 0 && ru->sampler_slot < 0) {
            u->fs_byte_offset = (int32_t)ru->byte_offset;
        }
        u->fs_tex_slot = ru->texture_slot;
        u->fs_samp_slot = ru->sampler_slot;
    }

    uint32_t uidx = p->uniform_count++;
    if (mapped_ubo_idx >= 0 && (uint32_t)mapped_ubo_idx < p->block_count) {
        X3dGlesUniformBlock *blk = &p->blocks[mapped_ubo_idx];
        if (blk->member_count == blk->member_cap) {
            uint32_t ncap = blk->member_cap ? blk->member_cap * 2u : 8u;
            uint32_t *nm = (uint32_t *)x3d_realloc(&ctx->alloc, blk->member_indices,
                                                   (size_t)blk->member_cap * sizeof(uint32_t),
                                                   (size_t)ncap * sizeof(uint32_t));
            if (nm) { blk->member_indices = nm; blk->member_cap = ncap; }
        }
        if (blk->member_count < blk->member_cap) {
            blk->member_indices[blk->member_count++] = uidx;
        }
    }
    return true;
}

static bool fs_collides_with_vs_resources(const X3dShaderReflection *vr, const X3dShaderReflection *fr,
                                          uint32_t *out_pad_vec4s, uint32_t *out_pad_samplers)
{
    *out_pad_vec4s = 0u;
    *out_pad_samplers = 0u;
    bool byte_collide = false;
    bool samp_collide = false;
    uint32_t max_vs_tex_end = 0u;

    for (uint32_t i = 0u; i < vr->uniform_count; ++i) {
        const X3dReflUniform *vu = &vr->uniforms[i];
        if (vu->ubo_index >= 0) continue;
        if (vu->texture_slot >= 0) {
            uint32_t end = (uint32_t)vu->texture_slot + (vu->array_size ? vu->array_size : 1u);
            if (end > max_vs_tex_end) max_vs_tex_end = end;
        }
    }

    for (uint32_t j = 0u; j < fr->uniform_count; ++j) {
        const X3dReflUniform *fu = &fr->uniforms[j];
        if (fu->ubo_index >= 0) continue;
        if (fu->texture_slot >= 0) {
            uint32_t f0 = (uint32_t)fu->texture_slot;
            uint32_t f1 = f0 + (fu->array_size ? fu->array_size : 1u);
            for (uint32_t i = 0u; i < vr->uniform_count; ++i) {
                const X3dReflUniform *vu = &vr->uniforms[i];
                if (vu->ubo_index >= 0 || vu->texture_slot < 0) continue;
                uint32_t v0 = (uint32_t)vu->texture_slot;
                uint32_t v1 = v0 + (vu->array_size ? vu->array_size : 1u);
                if (f0 < v1 && v0 < f1 && (strcmp(vu->name, fu->name) != 0 || f0 != v0)) {
                    samp_collide = true;
                }
            }
        } else if (fu->byte_size > 0u) {
            uint32_t f0 = fu->byte_offset;
            uint32_t f1 = f0 + fu->byte_size;
            for (uint32_t i = 0u; i < vr->uniform_count; ++i) {
                const X3dReflUniform *vu = &vr->uniforms[i];
                if (vu->ubo_index >= 0 || vu->texture_slot >= 0 || vu->byte_size == 0u) continue;
                uint32_t v0 = vu->byte_offset;
                uint32_t v1 = v0 + vu->byte_size;
                if (f0 < v1 && v0 < f1 && (strcmp(vu->name, fu->name) != 0 || f0 != v0)) {
                    byte_collide = true;
                }
            }
        }
    }

    if (byte_collide && vr->default_uniform_bytes > 0u) {
        *out_pad_vec4s = (vr->default_uniform_bytes + 15u) / 16u;
    }
    if (samp_collide && max_vs_tex_end > 0u) {
        *out_pad_samplers = max_vs_tex_end;
    }
    return (*out_pad_vec4s > 0u) || (*out_pad_samplers > 0u);
}

void x3d_gl_link_program(X3dGlContext *ctx, X3dGLuint program)
{
    if (!ctx || ctx->context_lost) return;
    X3dGlesProgram *p = x3d_gles_get_program(ctx, program);
    if (!p) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
    if (ctx->current_program == program && x3d_gles_current_xfb(ctx)->active) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION);
        return;
    }

    free_program_linked_state(ctx, p);
    p->link_status = false;
    set_obj_log(&ctx->alloc, &p->info_log, &p->info_log_cap, "");

    X3dGlesShader *vs = get_shader(ctx, p->attached_vs);
    X3dGlesShader *fs = get_shader(ctx, p->attached_fs);
    if (!vs || !fs || !vs->compile_status || !fs->compile_status || !vs->stage || !fs->stage) {
        set_obj_log(&ctx->alloc, &p->info_log, &p->info_log_cap,
                    "LINK ERROR: missing or uncompiled vertex/fragment shader");
        return;
    }
    if (vs->stage->lang != fs->stage->lang) {
        set_obj_log(&ctx->alloc, &p->info_log, &p->info_log_cap,
                    "LINK ERROR: vertex and fragment shader GLSL versions do not match");
        return;
    }

    /* 1. Build or retain linked VS stage (recompiling if bindAttribLocation or XFB varyings exist) */
    X3dGlesCompiledStage *vs_stg = NULL;
    if (p->pending_attr_count > 0u || p->pending_xfb_count > 0u) {
        X3dAttrBinding stack_attrs[32];
        X3dAttrBinding *heap_attrs = NULL;
        X3dAttrBinding *ab = stack_attrs;
        if (p->pending_attr_count > 32u) {
            heap_attrs = (X3dAttrBinding *)x3d_calloc(&ctx->alloc, p->pending_attr_count, sizeof(X3dAttrBinding));
            ab = heap_attrs;
        }
        if (ab) {
            for (uint32_t i = 0u; i < p->pending_attr_count; ++i) {
                ab[i].attr_name = p->pending_attrs[i].name;
                ab[i].location = p->pending_attrs[i].location;
            }
        }
        X3dStatus st = compile_stage_source(
            ctx, vs->source ? vs->source : "", vs->source_len, vs->stage->lang, X3D_STAGE_VERTEX, false,
            ab, ab ? p->pending_attr_count : 0u,
            (const char *const *)p->pending_xfb_names, p->pending_xfb_count,
            &vs_stg, &p->info_log, &p->info_log_cap);
        if (heap_attrs) x3d_free(&ctx->alloc, heap_attrs, (size_t)p->pending_attr_count * sizeof(X3dAttrBinding));
        if (st != X3D_OK || !vs_stg) return;
    } else {
        vs_stg = vs->stage;
        vs_stg->ref_count++;
    }

    /* 2. Validate FS inputs against VS outputs */
    const X3dShaderReflection *vr = &vs_stg->compiled.reflection;
    const X3dShaderReflection *fr_orig = &fs->stage->compiled.reflection;
    char err_msg[256];
    err_msg[0] = '\0';

    for (uint32_t fi = 0u; fi < fr_orig->input_count; ++fi) {
        const X3dReflStageVar *fin = &fr_orig->inputs[fi];
        bool matched = false;
        for (uint32_t vi = 0u; vi < vr->output_count; ++vi) {
            const X3dReflStageVar *vout = &vr->outputs[vi];
            if (strcmp(fin->name, vout->name) == 0) {
                if (fin->type != vout->type || fin->array_size != vout->array_size) {
                    snprintf(err_msg, sizeof(err_msg),
                             "LINK ERROR: varying '%s' type/size mismatch between VS and FS", fin->name);
                    stage_release(ctx, vs_stg);
                    set_obj_log(&ctx->alloc, &p->info_log, &p->info_log_cap, err_msg);
                    return;
                }
                matched = true;
                break;
            }
        }
        if (!matched) {
            snprintf(err_msg, sizeof(err_msg),
                     "LINK ERROR: fragment input '%s' not written by vertex shader", fin->name);
            stage_release(ctx, vs_stg);
            set_obj_log(&ctx->alloc, &p->info_log, &p->info_log_cap, err_msg);
            return;
        }
    }

    /* 3. Validate & reflect Transform Feedback varyings */
    if (p->pending_xfb_count > 0u) {
        p->linked_xfb = (X3dGlesXfbVaryingInfo *)x3d_calloc(
            &ctx->alloc, p->pending_xfb_count, sizeof(X3dGlesXfbVaryingInfo));
        if (!p->linked_xfb) {
            stage_release(ctx, vs_stg);
            x3d_gles_set_error(ctx, GL_OUT_OF_MEMORY);
            return;
        }
        p->linked_xfb_cap = p->pending_xfb_count;
        p->linked_xfb_mode = p->pending_xfb_mode;
        uint32_t total_stride = 0u;
        for (uint32_t i = 0u; i < p->pending_xfb_count; ++i) {
            const char *xname = p->pending_xfb_names[i];
            for (uint32_t j = 0u; j < i; ++j) {
                if (strcmp(xname, p->pending_xfb_names[j]) == 0) {
                    snprintf(err_msg, sizeof(err_msg), "LINK ERROR: duplicate XFB varying '%s'", xname);
                    stage_release(ctx, vs_stg);
                    free_program_linked_state(ctx, p);
                    set_obj_log(&ctx->alloc, &p->info_log, &p->info_log_cap, err_msg);
                    return;
                }
            }
            X3dGLenum xgl = 0u;
            uint32_t xarr = 1u, xeb = 0u;
            if (strcmp(xname, "gl_Position") == 0) {
                xgl = GL_FLOAT_VEC4; xeb = 16u;
            } else if (strcmp(xname, "gl_PointSize") == 0) {
                xgl = GL_FLOAT; xeb = 4u;
            } else {
                bool found = false;
                for (uint32_t vi = 0u; vi < vr->output_count; ++vi) {
                    if (strcmp(vr->outputs[vi].name, xname) == 0) {
                        xarr = vr->outputs[vi].array_size ? vr->outputs[vi].array_size : 1u;
                        xgl = refl_to_gl_type(vr->outputs[vi].type, &xeb, NULL, NULL);
                        found = true;
                        break;
                    }
                }
                if (!found) {
                    snprintf(err_msg, sizeof(err_msg), "LINK ERROR: XFB varying '%s' not found in VS", xname);
                    stage_release(ctx, vs_stg);
                    free_program_linked_state(ctx, p);
                    set_obj_log(&ctx->alloc, &p->info_log, &p->info_log_cap, err_msg);
                    return;
                }
            }
            X3dGlesXfbVaryingInfo *xi = &p->linked_xfb[p->linked_xfb_count++];
            snprintf(xi->name, sizeof(xi->name), "%s", xname);
            xi->gl_type = xgl;
            xi->array_size = xarr;
            xi->byte_size = xeb * xarr;
            total_stride += xi->byte_size;
        }
        p->linked_xfb_stride = total_stride;
    }

    /* 4. Build or retain linked FS stage (padding non-overlapping VS default uniforms/samplers) */
    X3dGlesCompiledStage *fs_stg = NULL;
    uint32_t pad_vec4s = 0u, pad_samps = 0u;
    if (fs->source && fs->source_len > 0u &&
        fs_collides_with_vs_resources(vr, fr_orig, &pad_vec4s, &pad_samps)) {
        size_t plen = 0u;
        char *psrc = build_padded_fs_source(ctx, fs->source, fs->source_len, pad_vec4s, pad_samps, &plen);
        if (psrc) {
            (void)compile_stage_source(ctx, psrc, plen, fs->stage->lang, X3D_STAGE_FRAGMENT, false,
                                       NULL, 0u, NULL, 0u, &fs_stg, NULL, NULL);
            x3d_free(&ctx->alloc, psrc, plen + 1u);
        }
    }
    if (!fs_stg) {
        fs_stg = fs->stage;
        fs_stg->ref_count++;
    }
    const X3dShaderReflection *fr = &fs_stg->compiled.reflection;

    p->vs_stage = vs_stg;
    p->fs_stage = fs_stg;
    p->linked_vs_lang = vs->stage->lang;
    {
        const char *vsrc = vs->source ? vs->source : "";
        size_t vlen = vs->source ? vs->source_len : 0u;
        p->linked_vs_src = (char *)x3d_alloc(&ctx->alloc, vlen + 1u);
        if (p->linked_vs_src) {
            if (vlen > 0u) memcpy(p->linked_vs_src, vsrc, vlen);
            p->linked_vs_src[vlen] = '\0';
            p->linked_vs_src_len = vlen;
        }
    }

    /* 5. Reflect active vertex attributes */
    if (vr->input_count > 0u) {
        p->attribs = (X3dGlesActiveAttrib *)x3d_calloc(&ctx->alloc, vr->input_count, sizeof(X3dGlesActiveAttrib));
        if (!p->attribs) { free_program_linked_state(ctx, p); x3d_gles_set_error(ctx, GL_OUT_OF_MEMORY); return; }
        p->attrib_cap = vr->input_count;
        for (uint32_t i = 0u; i < vr->input_count; ++i) {
            X3dGlesActiveAttrib *aa = &p->attribs[p->attrib_count++];
            snprintf(aa->name, sizeof(aa->name), "%s", vr->inputs[i].name);
            aa->refl_type = vr->inputs[i].type;
            aa->gl_type = refl_to_gl_type(vr->inputs[i].type, NULL, NULL, NULL);
            aa->array_size = vr->inputs[i].array_size ? vr->inputs[i].array_size : 1u;
            aa->location = vr->inputs[i].location;
        }
    }

    /* 6. Merge UBO blocks across VS and FS */
    int32_t vs_blk_map[64];
    int32_t fs_blk_map[64];
    uint32_t total_blks = vr->block_count + fr->block_count;
    if (total_blks > 0u) {
        p->blocks = (X3dGlesUniformBlock *)x3d_calloc(&ctx->alloc, total_blks, sizeof(X3dGlesUniformBlock));
        if (!p->blocks) { free_program_linked_state(ctx, p); x3d_gles_set_error(ctx, GL_OUT_OF_MEMORY); return; }
        p->block_cap = total_blks;
    }
    for (uint32_t i = 0u; i < vr->block_count && i < 64u; ++i) {
        const X3dReflBlock *rb = &vr->blocks[i];
        if (rb->is_storage) { vs_blk_map[i] = -1; continue; }
        X3dGlesUniformBlock *ub = &p->blocks[p->block_count];
        snprintf(ub->name, sizeof(ub->name), "%s", rb->name);
        ub->byte_size = rb->byte_size;
        ub->binding_point = 0u;
        ub->shader_group = rb->group;
        ub->shader_binding = rb->binding;
        ub->ref_by_vs = true;
        vs_blk_map[i] = (int32_t)p->block_count++;
    }
    for (uint32_t i = 0u; i < fr->block_count && i < 64u; ++i) {
        const X3dReflBlock *rb = &fr->blocks[i];
        if (rb->is_storage) { fs_blk_map[i] = -1; continue; }
        int32_t found = -1;
        for (uint32_t b = 0u; b < p->block_count; ++b) {
            if (strcmp(p->blocks[b].name, rb->name) == 0) {
                if (p->blocks[b].byte_size != rb->byte_size) {
                    free_program_linked_state(ctx, p);
                    set_obj_log(&ctx->alloc, &p->info_log, &p->info_log_cap,
                                "LINK ERROR: uniform block size mismatch between VS and FS");
                    return;
                }
                p->blocks[b].ref_by_fs = true;
                found = (int32_t)b;
                break;
            }
        }
        if (found < 0) {
            X3dGlesUniformBlock *ub = &p->blocks[p->block_count];
            snprintf(ub->name, sizeof(ub->name), "%s", rb->name);
            ub->byte_size = rb->byte_size;
            ub->binding_point = 0u;
            ub->shader_group = rb->group;
            ub->shader_binding = rb->binding;
            ub->ref_by_fs = true;
            found = (int32_t)p->block_count++;
        }
        fs_blk_map[i] = found;
    }

    /* 7. Merge active uniforms & build O(1) location table + byte stores */
    for (uint32_t i = 0u; i < vr->uniform_count; ++i) {
        const X3dReflUniform *ru = &vr->uniforms[i];
        int32_t mubo = (ru->ubo_index >= 0 && (uint32_t)ru->ubo_index < 64u) ? vs_blk_map[ru->ubo_index] : -1;
        if (!add_prog_uniform_from_refl(ctx, p, ru, true, mubo, err_msg, sizeof(err_msg))) {
            free_program_linked_state(ctx, p);
            set_obj_log(&ctx->alloc, &p->info_log, &p->info_log_cap, err_msg);
            return;
        }
    }
    for (uint32_t i = 0u; i < fr->uniform_count; ++i) {
        const X3dReflUniform *ru = &fr->uniforms[i];
        int32_t mubo = (ru->ubo_index >= 0 && (uint32_t)ru->ubo_index < 64u) ? fs_blk_map[ru->ubo_index] : -1;
        if (!add_prog_uniform_from_refl(ctx, p, ru, false, mubo, err_msg, sizeof(err_msg))) {
            free_program_linked_state(ctx, p);
            set_obj_log(&ctx->alloc, &p->info_log, &p->info_log_cap, err_msg);
            return;
        }
    }

    uint32_t total_locs = 0u;
    uint32_t cpu_bytes = 0u;
    for (uint32_t i = 0u; i < p->uniform_count; ++i) {
        X3dGlesProgramUniform *u = &p->uniforms[i];
        if (u->ubo_index >= 0) continue;
        u->base_location = (int32_t)total_locs;
        u->cpu_offset = cpu_bytes;
        total_locs += u->array_size;
        cpu_bytes += u->cpu_elem_bytes * u->array_size;
    }
    if (total_locs > 0u) {
        p->loc_table = (X3dGlesUniformLocEntry *)x3d_calloc(&ctx->alloc, total_locs, sizeof(X3dGlesUniformLocEntry));
        if (!p->loc_table) { free_program_linked_state(ctx, p); x3d_gles_set_error(ctx, GL_OUT_OF_MEMORY); return; }
        p->loc_cap = total_locs;
        for (uint32_t i = 0u; i < p->uniform_count; ++i) {
            const X3dGlesProgramUniform *u = &p->uniforms[i];
            if (u->ubo_index >= 0) continue;
            for (uint32_t e = 0u; e < u->array_size; ++e) {
                p->loc_table[p->loc_count].uniform_idx = i;
                p->loc_table[p->loc_count].array_elem = e;
                p->loc_count++;
            }
        }
    }
    if (cpu_bytes > 0u) {
        p->cpu_uniform_buf = (uint8_t *)x3d_calloc(&ctx->alloc, 1u, cpu_bytes);
        if (!p->cpu_uniform_buf) { free_program_linked_state(ctx, p); x3d_gles_set_error(ctx, GL_OUT_OF_MEMORY); return; }
        p->cpu_uniform_cap = cpu_bytes;
    }
    uint32_t inl_bytes = vr->default_uniform_bytes > fr->default_uniform_bytes
                             ? vr->default_uniform_bytes : fr->default_uniform_bytes;
    inl_bytes = (inl_bytes + 15u) & ~15u;
    if (inl_bytes > 0u) {
        p->inline_uniform_buf = (uint8_t *)x3d_calloc(&ctx->alloc, 1u, inl_bytes);
        if (!p->inline_uniform_buf) { free_program_linked_state(ctx, p); x3d_gles_set_error(ctx, GL_OUT_OF_MEMORY); return; }
        p->inline_uniform_bytes = inl_bytes;
        p->inline_uniform_cap = inl_bytes;
    }

    p->link_status = true;
}

X3dGlesCompiledStage *x3d_gles_get_program_yflip_vs(X3dGlContext *ctx, X3dGlesProgram *p)
{
    if (!ctx || !p || !p->vs_stage) return NULL;
    if (p->vs_stage_yflip) return p->vs_stage_yflip;
    if (!p->linked_vs_src) return p->vs_stage;

    X3dAttrBinding stack_attrs[32];
    X3dAttrBinding *heap_attrs = NULL;
    X3dAttrBinding *ab = NULL;
    if (p->attrib_count > 0u) {
        ab = stack_attrs;
        if (p->attrib_count > 32u) {
            heap_attrs = (X3dAttrBinding *)x3d_calloc(&ctx->alloc, p->attrib_count, sizeof(X3dAttrBinding));
            ab = heap_attrs;
        }
        if (ab) {
            for (uint32_t i = 0u; i < p->attrib_count; ++i) {
                ab[i].attr_name = p->attribs[i].name;
                ab[i].location = (p->attribs[i].location >= 0) ? (uint32_t)p->attribs[i].location : 0u;
            }
        }
    }

    const char *stack_xfb[16];
    const char **heap_xfb = NULL;
    const char **xfb_names = NULL;
    if (p->linked_xfb_count > 0u) {
        xfb_names = stack_xfb;
        if (p->linked_xfb_count > 16u) {
            heap_xfb = (const char **)x3d_calloc(&ctx->alloc, p->linked_xfb_count, sizeof(const char *));
            xfb_names = heap_xfb;
        }
        if (xfb_names) {
            for (uint32_t i = 0u; i < p->linked_xfb_count; ++i) {
                xfb_names[i] = p->linked_xfb[i].name;
            }
        }
    }

    X3dGlesCompiledStage *yf = NULL;
    (void)compile_stage_source(ctx, p->linked_vs_src, p->linked_vs_src_len,
                               p->linked_vs_lang, X3D_STAGE_VERTEX, true,
                               ab, ab ? p->attrib_count : 0u,
                               xfb_names, xfb_names ? p->linked_xfb_count : 0u,
                               &yf, NULL, NULL);
    if (heap_attrs) x3d_free(&ctx->alloc, heap_attrs, (size_t)p->attrib_count * sizeof(X3dAttrBinding));
    if (heap_xfb) x3d_free(&ctx->alloc, (void *)heap_xfb, (size_t)p->linked_xfb_count * sizeof(const char *));

    if (yf) {
        p->vs_stage_yflip = yf;
        return yf;
    }
    return p->vs_stage;
}

static uint8_t sampler_gl_type_kind(X3dGLenum gt)
{
    switch (gt) {
        case GL_SAMPLER_2D: case GL_SAMPLER_2D_SHADOW:
        case GL_INT_SAMPLER_2D: case GL_UNSIGNED_INT_SAMPLER_2D:
            return 1u;
        case GL_SAMPLER_CUBE: case GL_SAMPLER_CUBE_SHADOW:
        case GL_INT_SAMPLER_CUBE: case GL_UNSIGNED_INT_SAMPLER_CUBE:
            return 2u;
        case GL_SAMPLER_3D: case GL_INT_SAMPLER_3D: case GL_UNSIGNED_INT_SAMPLER_3D:
            return 3u;
        case GL_SAMPLER_2D_ARRAY: case GL_SAMPLER_2D_ARRAY_SHADOW:
        case GL_INT_SAMPLER_2D_ARRAY: case GL_UNSIGNED_INT_SAMPLER_2D_ARRAY:
            return 4u;
        default:
            return 0u;
    }
}

void x3d_gl_validate_program(X3dGlContext *ctx, X3dGLuint program)
{
    if (!ctx || ctx->context_lost) return;
    X3dGlesProgram *p = x3d_gles_get_program(ctx, program);
    if (!p) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
    if (!p->link_status) {
        p->validate_status = false;
        return;
    }
    uint8_t unit_kind[X3D_GLES_MAX_TEX_UNITS];
    memset(unit_kind, 0, sizeof(unit_kind));
    p->validate_status = true;
    for (uint32_t i = 0u; i < p->uniform_count; ++i) {
        const X3dGlesProgramUniform *u = &p->uniforms[i];
        uint8_t sk = sampler_gl_type_kind(u->gl_type);
        if (sk == 0u || !p->cpu_uniform_buf) continue;
        for (uint32_t e = 0u; e < u->array_size; ++e) {
            int32_t unit = 0;
            memcpy(&unit, p->cpu_uniform_buf + u->cpu_offset + e * 4u, 4u);
            if (unit < 0 || (uint32_t)unit >= X3D_GLES_MAX_TEX_UNITS) {
                p->validate_status = false;
                break;
            }
            if (unit_kind[unit] != 0u && unit_kind[unit] != sk) {
                p->validate_status = false;
                set_obj_log(&ctx->alloc, &p->info_log, &p->info_log_cap,
                            "VALIDATE ERROR: incompatible sampler types share the same texture unit");
                break;
            }
            unit_kind[unit] = sk;
        }
    }
}

void x3d_gl_use_program(X3dGlContext *ctx, X3dGLuint program)
{
    if (!ctx || ctx->context_lost) return;
    const X3dGlesTransformFeedback *xfb = x3d_gles_current_xfb(ctx);
    if (xfb->active && !xfb->paused) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION);
        return;
    }
    if (program != 0u) {
        const X3dGlesProgram *p = x3d_gles_get_program(ctx, program);
        if (!p) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
        if (!p->link_status) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    }
    X3dGLuint old = ctx->current_program;
    ctx->current_program = program;
    if (old != 0u && old != program) {
        X3dGlesProgram *op = x3d_gles_get_program(ctx, old);
        if (op && op->delete_pending) {
            free_program_obj(ctx, op);
        }
    }
}

void x3d_gl_get_programiv(X3dGlContext *ctx, X3dGLuint program, X3dGLenum pname, X3dGLint *params)
{
    if (!ctx || ctx->context_lost || !params) return;
    const X3dGlesProgram *p = x3d_gles_get_program(ctx, program);
    if (!p) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
    switch (pname) {
        case GL_DELETE_STATUS:   *params = p->delete_pending ? 1 : 0; break;
        case GL_LINK_STATUS:     *params = p->link_status ? 1 : 0; break;
        case GL_VALIDATE_STATUS: *params = p->validate_status ? 1 : 0; break;
        case GL_INFO_LOG_LENGTH: *params = (p->info_log && p->info_log[0]) ? (X3dGLint)(strlen(p->info_log) + 1u) : 0; break;
        case GL_ATTACHED_SHADERS:
            *params = (p->attached_vs ? 1 : 0) + (p->attached_fs ? 1 : 0);
            break;
        case GL_ACTIVE_ATTRIBUTES:
            *params = (X3dGLint)p->attrib_count;
            break;
        case GL_ACTIVE_ATTRIBUTE_MAX_LENGTH: {
            size_t mx = 0u;
            for (uint32_t i = 0u; i < p->attrib_count; ++i) {
                size_t l = strlen(p->attribs[i].name) + 1u;
                if (l > mx) mx = l;
            }
            *params = (X3dGLint)mx;
            break;
        }
        case GL_ACTIVE_UNIFORMS:
            *params = (X3dGLint)p->uniform_count;
            break;
        case GL_ACTIVE_UNIFORM_MAX_LENGTH: {
            size_t mx = 0u;
            for (uint32_t i = 0u; i < p->uniform_count; ++i) {
                size_t l = strlen(p->uniforms[i].active_name) + 1u;
                if (l > mx) mx = l;
            }
            *params = (X3dGLint)mx;
            break;
        }
        case GL_ACTIVE_UNIFORM_BLOCKS:
            if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }
            *params = (X3dGLint)p->block_count;
            break;
        case GL_ACTIVE_UNIFORM_BLOCK_MAX_NAME_LENGTH: {
            if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }
            size_t mx = 0u;
            for (uint32_t i = 0u; i < p->block_count; ++i) {
                size_t l = strlen(p->blocks[i].name) + 1u;
                if (l > mx) mx = l;
            }
            *params = (X3dGLint)mx;
            break;
        }
        case GL_TRANSFORM_FEEDBACK_BUFFER_MODE:
            if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }
            *params = (X3dGLint)(p->linked_xfb_mode ? p->linked_xfb_mode : p->pending_xfb_mode);
            break;
        case GL_TRANSFORM_FEEDBACK_VARYINGS:
            if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }
            *params = (X3dGLint)p->linked_xfb_count;
            break;
        case GL_TRANSFORM_FEEDBACK_VARYING_MAX_LENGTH: {
            if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }
            size_t mx = 0u;
            for (uint32_t i = 0u; i < p->linked_xfb_count; ++i) {
                size_t l = strlen(p->linked_xfb[i].name) + 1u;
                if (l > mx) mx = l;
            }
            *params = (X3dGLint)mx;
            break;
        }
        default:
            x3d_gles_set_error(ctx, GL_INVALID_ENUM);
            break;
    }
}

const char *x3d_gl_get_program_info_log(X3dGlContext *ctx, X3dGLuint program)
{
    if (!ctx || ctx->context_lost) return "";
    const X3dGlesProgram *p = x3d_gles_get_program(ctx, program);
    if (!p) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return ""; }
    return p->info_log ? p->info_log : "";
}

bool x3d_gl_get_active_attrib(X3dGlContext *ctx, X3dGLuint program, X3dGLuint index,
                              char *name_buf, size_t name_cap, X3dGLint *out_size, X3dGLenum *out_type)
{
    if (!ctx || ctx->context_lost) return false;
    const X3dGlesProgram *p = x3d_gles_get_program(ctx, program);
    if (!p || index >= p->attrib_count) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE);
        return false;
    }
    const X3dGlesActiveAttrib *a = &p->attribs[index];
    if (name_buf && name_cap > 0u) snprintf(name_buf, name_cap, "%s", a->name);
    if (out_size) *out_size = (X3dGLint)a->array_size;
    if (out_type) *out_type = a->gl_type;
    return true;
}

X3dGLint x3d_gl_get_attrib_location(X3dGlContext *ctx, X3dGLuint program, const char *name)
{
    if (!ctx || ctx->context_lost || !name) return -1;
    const X3dGlesProgram *p = x3d_gles_get_program(ctx, program);
    if (!p) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return -1; }
    if (!p->link_status) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return -1; }
    if (strncmp(name, "gl_", 3u) == 0) return -1;
    for (uint32_t i = 0u; i < p->attrib_count; ++i) {
        if (strcmp(p->attribs[i].name, name) == 0) return p->attribs[i].location;
    }
    return -1;
}

bool x3d_gl_get_active_uniform(X3dGlContext *ctx, X3dGLuint program, X3dGLuint index,
                               char *name_buf, size_t name_cap, X3dGLint *out_size, X3dGLenum *out_type)
{
    if (!ctx || ctx->context_lost) return false;
    const X3dGlesProgram *p = x3d_gles_get_program(ctx, program);
    if (!p || index >= p->uniform_count) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE);
        return false;
    }
    const X3dGlesProgramUniform *u = &p->uniforms[index];
    if (name_buf && name_cap > 0u) snprintf(name_buf, name_cap, "%s", u->active_name);
    if (out_size) *out_size = (X3dGLint)u->array_size;
    if (out_type) *out_type = u->gl_type;
    return true;
}

static bool parse_trailing_array_index(const char *name, char *out_base, size_t base_cap, uint32_t *out_idx)
{
    size_t len = strlen(name);
    if (len < 4u || name[len - 1u] != ']') return false;
    const char *lb = strrchr(name, '[');
    if (!lb || lb == name) return false;
    const char *dig = lb + 1;
    size_t dlen = (size_t)(name + len - 1u - dig);
    if (dlen == 0u || (dlen > 1u && dig[0] == '0')) return false;
    uint64_t val = 0u;
    for (size_t i = 0u; i < dlen; ++i) {
        if (dig[i] < '0' || dig[i] > '9') return false;
        val = val * 10u + (uint64_t)(dig[i] - '0');
        if (val > 0x7FFFFFFFu) return false;
    }
    size_t blen = (size_t)(lb - name);
    if (blen >= base_cap) return false;
    memcpy(out_base, name, blen);
    out_base[blen] = '\0';
    *out_idx = (uint32_t)val;
    return true;
}

X3dGLint x3d_gl_get_uniform_location(X3dGlContext *ctx, X3dGLuint program, const char *name)
{
    if (!ctx || ctx->context_lost || !name) return -1;
    const X3dGlesProgram *p = x3d_gles_get_program(ctx, program);
    if (!p) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return -1; }
    if (!p->link_status) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return -1; }
    if (strncmp(name, "gl_", 3u) == 0) return -1;

    for (uint32_t i = 0u; i < p->uniform_count; ++i) {
        const X3dGlesProgramUniform *u = &p->uniforms[i];
        if (u->ubo_index >= 0 || u->base_location < 0) continue;
        if (strcmp(u->base_name, name) == 0) return u->base_location;
    }

    char base[128];
    uint32_t elem = 0u;
    if (parse_trailing_array_index(name, base, sizeof(base), &elem)) {
        for (uint32_t i = 0u; i < p->uniform_count; ++i) {
            const X3dGlesProgramUniform *u = &p->uniforms[i];
            if (u->ubo_index >= 0 || u->base_location < 0 || !u->is_array) continue;
            if (strcmp(u->base_name, base) == 0) {
                if (elem < u->array_size) return u->base_location + (X3dGLint)elem;
                return -1;
            }
        }
    }
    return -1;
}

static void write_inline_elem_std140(uint8_t *inl, size_t cap, int32_t base_off,
                                     const X3dGlesProgramUniform *u, uint32_t elem_idx,
                                     uint8_t cols, uint8_t rows, const uint32_t *words)
{
    if (!inl || base_off < 0) return;
    uint32_t elem_stride = u->array_stride ? u->array_stride : (cols > 1u ? (uint32_t)cols * 16u : 16u);
    size_t off = (size_t)base_off + (u->is_array ? (size_t)elem_idx * elem_stride : 0u);
    if (cols <= 1u) {
        size_t nb = (size_t)rows * 4u;
        if (off + nb <= cap) memcpy(inl + off, words, nb);
    } else {
        uint32_t col_stride = u->matrix_stride ? u->matrix_stride : 16u;
        size_t col_bytes = (size_t)rows * 4u;
        for (uint8_t c = 0u; c < cols; ++c) {
            size_t coff = off + (size_t)c * col_stride;
            if (coff + col_bytes <= cap) {
                memcpy(inl + coff, words + (size_t)c * rows, col_bytes);
            }
        }
    }
}

static bool resolve_active_uniform_loc(X3dGlContext *ctx, X3dGLint loc, X3dGLsizei count,
                                       X3dGlesProgram **out_p, X3dGlesProgramUniform **out_u,
                                       uint32_t *out_elem, uint32_t *out_write_n)
{
    if (count < 0) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return false; }
    X3dGlesProgram *p = x3d_gles_get_program(ctx, ctx->current_program);
    if (!p || !p->link_status) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return false; }
    if (loc == -1) { *out_p = NULL; return true; }
    if (loc < 0 || (uint32_t)loc >= p->loc_count) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION);
        return false;
    }
    const X3dGlesUniformLocEntry *le = &p->loc_table[loc];
    X3dGlesProgramUniform *u = &p->uniforms[le->uniform_idx];
    if (!u->is_array && count > 1) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION);
        return false;
    }
    uint32_t rem = u->array_size - le->array_elem;
    uint32_t wn = (uint32_t)count < rem ? (uint32_t)count : rem;
    *out_p = p;
    *out_u = u;
    *out_elem = le->array_elem;
    *out_write_n = wn;
    return true;
}

void x3d_gl_uniform_f(X3dGlContext *ctx, X3dGLint loc, uint8_t comps, X3dGLsizei count, const float *v)
{
    if (!ctx || ctx->context_lost) return;
    if (comps < 1u || comps > 4u || (count > 0 && !v)) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
    X3dGlesProgram *p = NULL; X3dGlesProgramUniform *u = NULL;
    uint32_t elem = 0u, wn = 0u;
    if (!resolve_active_uniform_loc(ctx, loc, count, &p, &u, &elem, &wn) || !p) return;

    X3dGLenum want_f = (comps == 1u) ? GL_FLOAT : (GL_FLOAT_VEC2 + (comps - 2u));
    X3dGLenum want_b = (comps == 1u) ? GL_BOOL  : (GL_BOOL_VEC2  + (comps - 2u));
    if (u->gl_type != want_f && u->gl_type != want_b) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION);
        return;
    }
    bool is_bool = (u->gl_type == want_b);
    for (uint32_t e = 0u; e < wn; ++e) {
        uint32_t words[4] = {0u, 0u, 0u, 0u};
        for (uint8_t c = 0u; c < comps; ++c) {
            float fv = v[(size_t)e * comps + c];
            if (is_bool) words[c] = (fv != 0.0f) ? 1u : 0u;
            else memcpy(&words[c], &fv, 4u);
        }
        memcpy(p->cpu_uniform_buf + u->cpu_offset + (elem + e) * u->cpu_elem_bytes, words, (size_t)comps * 4u);
        write_inline_elem_std140(p->inline_uniform_buf, p->inline_uniform_cap, u->vs_byte_offset, u, elem + e, 1u, comps, words);
        write_inline_elem_std140(p->inline_uniform_buf, p->inline_uniform_cap, u->fs_byte_offset, u, elem + e, 1u, comps, words);
    }
}

void x3d_gl_uniform_i(X3dGlContext *ctx, X3dGLint loc, uint8_t comps, X3dGLsizei count, const X3dGLint *v)
{
    if (!ctx || ctx->context_lost) return;
    if (comps < 1u || comps > 4u || (count > 0 && !v)) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
    X3dGlesProgram *p = NULL; X3dGlesProgramUniform *u = NULL;
    uint32_t elem = 0u, wn = 0u;
    if (!resolve_active_uniform_loc(ctx, loc, count, &p, &u, &elem, &wn) || !p) return;

    X3dGLenum want_i = (comps == 1u) ? GL_INT  : (GL_INT_VEC2  + (comps - 2u));
    X3dGLenum want_b = (comps == 1u) ? GL_BOOL : (GL_BOOL_VEC2 + (comps - 2u));
    bool is_samp = (comps == 1u && sampler_gl_type_kind(u->gl_type) != 0u);
    if (u->gl_type != want_i && u->gl_type != want_b && !is_samp) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION);
        return;
    }
    if (is_samp) {
        for (uint32_t e = 0u; e < wn; ++e) {
            if (v[e] < 0 || (uint32_t)v[e] >= X3D_GLES_MAX_TEX_UNITS) {
                x3d_gles_set_error(ctx, GL_INVALID_VALUE);
                return;
            }
        }
    }
    bool is_bool = (u->gl_type == want_b);
    for (uint32_t e = 0u; e < wn; ++e) {
        uint32_t words[4] = {0u, 0u, 0u, 0u};
        for (uint8_t c = 0u; c < comps; ++c) {
            int32_t iv = v[(size_t)e * comps + c];
            if (is_bool) words[c] = (iv != 0) ? 1u : 0u;
            else memcpy(&words[c], &iv, 4u);
        }
        memcpy(p->cpu_uniform_buf + u->cpu_offset + (elem + e) * u->cpu_elem_bytes, words, (size_t)comps * 4u);
        if (!is_samp) {
            write_inline_elem_std140(p->inline_uniform_buf, p->inline_uniform_cap, u->vs_byte_offset, u, elem + e, 1u, comps, words);
            write_inline_elem_std140(p->inline_uniform_buf, p->inline_uniform_cap, u->fs_byte_offset, u, elem + e, 1u, comps, words);
        }
    }
}

void x3d_gl_uniform_ui(X3dGlContext *ctx, X3dGLint loc, uint8_t comps, X3dGLsizei count, const X3dGLuint *v)
{
    if (!ctx || ctx->context_lost) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    if (comps < 1u || comps > 4u || (count > 0 && !v)) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
    X3dGlesProgram *p = NULL; X3dGlesProgramUniform *u = NULL;
    uint32_t elem = 0u, wn = 0u;
    if (!resolve_active_uniform_loc(ctx, loc, count, &p, &u, &elem, &wn) || !p) return;

    X3dGLenum want_u = (comps == 1u) ? GL_UNSIGNED_INT : (GL_UNSIGNED_INT_VEC2 + (comps - 2u));
    X3dGLenum want_b = (comps == 1u) ? GL_BOOL         : (GL_BOOL_VEC2         + (comps - 2u));
    if (u->gl_type != want_u && u->gl_type != want_b) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION);
        return;
    }
    bool is_bool = (u->gl_type == want_b);
    for (uint32_t e = 0u; e < wn; ++e) {
        uint32_t words[4] = {0u, 0u, 0u, 0u};
        for (uint8_t c = 0u; c < comps; ++c) {
            uint32_t uv = v[(size_t)e * comps + c];
            words[c] = is_bool ? (uv != 0u ? 1u : 0u) : uv;
        }
        memcpy(p->cpu_uniform_buf + u->cpu_offset + (elem + e) * u->cpu_elem_bytes, words, (size_t)comps * 4u);
        write_inline_elem_std140(p->inline_uniform_buf, p->inline_uniform_cap, u->vs_byte_offset, u, elem + e, 1u, comps, words);
        write_inline_elem_std140(p->inline_uniform_buf, p->inline_uniform_cap, u->fs_byte_offset, u, elem + e, 1u, comps, words);
    }
}

void x3d_gl_uniform_matrix(X3dGlContext *ctx, X3dGLint loc, uint8_t cols, uint8_t rows,
                           X3dGLsizei count, bool transpose, const float *v)
{
    if (!ctx || ctx->context_lost) return;
    if (cols < 2u || cols > 4u || rows < 2u || rows > 4u || (count > 0 && !v)) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE); return;
    }
    if (!ctx->cfg.is_webgl2 && (transpose || cols != rows)) {
        x3d_gles_set_error(ctx, transpose ? GL_INVALID_VALUE : GL_INVALID_OPERATION);
        return;
    }
    X3dGlesProgram *p = NULL; X3dGlesProgramUniform *u = NULL;
    uint32_t elem = 0u, wn = 0u;
    if (!resolve_active_uniform_loc(ctx, loc, count, &p, &u, &elem, &wn) || !p) return;

    uint8_t uc = 0u, ur = 0u;
    (void)refl_to_gl_type(u->refl_type, NULL, &uc, &ur);
    if (uc != cols || ur != rows) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION);
        return;
    }
    uint32_t nfloats = (uint32_t)cols * (uint32_t)rows;
    for (uint32_t e = 0u; e < wn; ++e) {
        const float *src = v + (size_t)e * nfloats;
        uint32_t words[16];
        if (!transpose) {
            memcpy(words, src, (size_t)nfloats * 4u);
        } else {
            for (uint8_t c = 0u; c < cols; ++c) {
                for (uint8_t r = 0u; r < rows; ++r) {
                    float fv = src[(size_t)r * cols + c];
                    memcpy(&words[(size_t)c * rows + r], &fv, 4u);
                }
            }
        }
        memcpy(p->cpu_uniform_buf + u->cpu_offset + (elem + e) * u->cpu_elem_bytes, words, (size_t)nfloats * 4u);
        write_inline_elem_std140(p->inline_uniform_buf, p->inline_uniform_cap, u->vs_byte_offset, u, elem + e, cols, rows, words);
        write_inline_elem_std140(p->inline_uniform_buf, p->inline_uniform_cap, u->fs_byte_offset, u, elem + e, cols, rows, words);
    }
}

static bool read_uniform_words(X3dGlContext *ctx, X3dGLuint program, X3dGLint location,
                               const X3dGlesProgramUniform **out_u, const uint8_t **out_ptr, uint32_t *out_nwords)
{
    const X3dGlesProgram *p = x3d_gles_get_program(ctx, program);
    if (!p) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return false; }
    if (!p->link_status || location < 0 || (uint32_t)location >= p->loc_count || !p->cpu_uniform_buf) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION);
        return false;
    }
    const X3dGlesUniformLocEntry *le = &p->loc_table[location];
    const X3dGlesProgramUniform *u = &p->uniforms[le->uniform_idx];
    *out_u = u;
    *out_ptr = p->cpu_uniform_buf + u->cpu_offset + le->array_elem * u->cpu_elem_bytes;
    *out_nwords = u->cpu_elem_bytes / 4u;
    return true;
}

static bool gl_type_is_float_base(X3dGLenum gt)
{
    return gt == GL_FLOAT || (gt >= GL_FLOAT_VEC2 && gt <= GL_FLOAT_VEC4) ||
           (gt >= GL_FLOAT_MAT2 && gt <= GL_FLOAT_MAT4) ||
           (gt >= GL_FLOAT_MAT2x3 && gt <= GL_FLOAT_MAT4x3);
}

static bool gl_type_is_uint_base(X3dGLenum gt)
{
    return gt == GL_UNSIGNED_INT || (gt >= GL_UNSIGNED_INT_VEC2 && gt <= GL_UNSIGNED_INT_VEC4);
}

bool x3d_gl_get_uniformfv(X3dGlContext *ctx, X3dGLuint program, X3dGLint location, float *out_vals, uint32_t *out_count)
{
    if (out_count) *out_count = 0u;
    if (!ctx || ctx->context_lost) return false;
    const X3dGlesProgramUniform *u = NULL; const uint8_t *ptr = NULL; uint32_t n = 0u;
    if (!read_uniform_words(ctx, program, location, &u, &ptr, &n)) return false;
    if (out_count) *out_count = n;
    if (!out_vals) return true;
    for (uint32_t i = 0u; i < n; ++i) {
        if (gl_type_is_float_base(u->gl_type)) {
            memcpy(&out_vals[i], ptr + i * 4u, 4u);
        } else if (gl_type_is_uint_base(u->gl_type)) {
            uint32_t uv; memcpy(&uv, ptr + i * 4u, 4u);
            out_vals[i] = (float)uv;
        } else {
            int32_t iv; memcpy(&iv, ptr + i * 4u, 4u);
            out_vals[i] = (float)iv;
        }
    }
    return true;
}

bool x3d_gl_get_uniformiv(X3dGlContext *ctx, X3dGLuint program, X3dGLint location, X3dGLint *out_vals, uint32_t *out_count)
{
    if (out_count) *out_count = 0u;
    if (!ctx || ctx->context_lost) return false;
    const X3dGlesProgramUniform *u = NULL; const uint8_t *ptr = NULL; uint32_t n = 0u;
    if (!read_uniform_words(ctx, program, location, &u, &ptr, &n)) return false;
    if (out_count) *out_count = n;
    if (!out_vals) return true;
    for (uint32_t i = 0u; i < n; ++i) {
        if (gl_type_is_float_base(u->gl_type)) {
            float fv; memcpy(&fv, ptr + i * 4u, 4u);
            out_vals[i] = (X3dGLint)fv;
        } else if (gl_type_is_uint_base(u->gl_type)) {
            uint32_t uv; memcpy(&uv, ptr + i * 4u, 4u);
            out_vals[i] = (X3dGLint)uv;
        } else {
            memcpy(&out_vals[i], ptr + i * 4u, 4u);
        }
    }
    return true;
}

bool x3d_gl_get_uniformuiv(X3dGlContext *ctx, X3dGLuint program, X3dGLint location, X3dGLuint *out_vals, uint32_t *out_count)
{
    if (out_count) *out_count = 0u;
    if (!ctx || ctx->context_lost) return false;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return false; }
    const X3dGlesProgramUniform *u = NULL; const uint8_t *ptr = NULL; uint32_t n = 0u;
    if (!read_uniform_words(ctx, program, location, &u, &ptr, &n)) return false;
    if (out_count) *out_count = n;
    if (!out_vals) return true;
    for (uint32_t i = 0u; i < n; ++i) {
        if (gl_type_is_float_base(u->gl_type)) {
            float fv; memcpy(&fv, ptr + i * 4u, 4u);
            out_vals[i] = fv > 0.0f ? (X3dGLuint)fv : 0u;
        } else if (gl_type_is_uint_base(u->gl_type)) {
            memcpy(&out_vals[i], ptr + i * 4u, 4u);
        } else {
            int32_t iv; memcpy(&iv, ptr + i * 4u, 4u);
            out_vals[i] = (X3dGLuint)iv;
        }
    }
    return true;
}

X3dGLuint x3d_gl_get_uniform_block_index(X3dGlContext *ctx, X3dGLuint program, const char *block_name)
{
    if (!ctx || ctx->context_lost || !block_name) return GL_INVALID_INDEX;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return GL_INVALID_INDEX; }
    const X3dGlesProgram *p = x3d_gles_get_program(ctx, program);
    if (!p) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return GL_INVALID_INDEX; }
    if (!p->link_status) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return GL_INVALID_INDEX; }
    for (uint32_t i = 0u; i < p->block_count; ++i) {
        if (strcmp(p->blocks[i].name, block_name) == 0) return i;
    }
    return GL_INVALID_INDEX;
}

void x3d_gl_uniform_block_binding(X3dGlContext *ctx, X3dGLuint program,
                                  X3dGLuint block_index, X3dGLuint block_binding)
{
    if (!ctx || ctx->context_lost) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    X3dGlesProgram *p = x3d_gles_get_program(ctx, program);
    if (!p) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
    if (!p->link_status) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    if (block_index >= p->block_count || block_binding >= X3D_GLES_MAX_UBO_BINDINGS) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE);
        return;
    }
    p->blocks[block_index].binding_point = block_binding;
}

void x3d_gl_get_active_uniform_blockiv(X3dGlContext *ctx, X3dGLuint program,
                                       X3dGLuint block_index, X3dGLenum pname, X3dGLint *params)
{
    if (!ctx || ctx->context_lost || !params) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    const X3dGlesProgram *p = x3d_gles_get_program(ctx, program);
    if (!p || block_index >= p->block_count) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
    const X3dGlesUniformBlock *b = &p->blocks[block_index];
    switch (pname) {
        case GL_UNIFORM_BLOCK_BINDING:   *params = (X3dGLint)b->binding_point; break;
        case GL_UNIFORM_BLOCK_DATA_SIZE: *params = (X3dGLint)b->byte_size; break;
        case GL_UNIFORM_BLOCK_NAME_LENGTH: *params = (X3dGLint)(strlen(b->name) + 1u); break;
        case GL_UNIFORM_BLOCK_ACTIVE_UNIFORMS: *params = (X3dGLint)b->member_count; break;
        case GL_UNIFORM_BLOCK_ACTIVE_UNIFORM_INDICES:
            for (uint32_t i = 0u; i < b->member_count; ++i) params[i] = (X3dGLint)b->member_indices[i];
            break;
        case GL_UNIFORM_BLOCK_REFERENCED_BY_VERTEX_SHADER:   *params = b->ref_by_vs ? 1 : 0; break;
        case GL_UNIFORM_BLOCK_REFERENCED_BY_FRAGMENT_SHADER: *params = b->ref_by_fs ? 1 : 0; break;
        default: x3d_gles_set_error(ctx, GL_INVALID_ENUM); break;
    }
}

const char *x3d_gl_get_active_uniform_block_name(X3dGlContext *ctx, X3dGLuint program, X3dGLuint block_index)
{
    if (!ctx || ctx->context_lost) return "";
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return ""; }
    const X3dGlesProgram *p = x3d_gles_get_program(ctx, program);
    if (!p || block_index >= p->block_count) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return ""; }
    return p->blocks[block_index].name;
}

void x3d_gl_get_uniform_indices(X3dGlContext *ctx, X3dGLuint program, X3dGLsizei count,
                                const char *const *names, X3dGLuint *out_indices)
{
    if (!ctx || ctx->context_lost) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    if (count < 0 || (count > 0 && (!names || !out_indices))) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE); return;
    }
    const X3dGlesProgram *p = x3d_gles_get_program(ctx, program);
    if (!p) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
    if (!p->link_status) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }

    for (X3dGLsizei k = 0; k < count; ++k) {
        const char *nm = names[k] ? names[k] : "";
        X3dGLuint found = GL_INVALID_INDEX;
        for (uint32_t i = 0u; i < p->uniform_count; ++i) {
            if (strcmp(p->uniforms[i].base_name, nm) == 0 ||
                strcmp(p->uniforms[i].active_name, nm) == 0) {
                found = i;
                break;
            }
        }
        out_indices[k] = found;
    }
}

void x3d_gl_get_active_uniformsiv(X3dGlContext *ctx, X3dGLuint program, X3dGLsizei count,
                                  const X3dGLuint *indices, X3dGLenum pname, X3dGLint *params)
{
    if (!ctx || ctx->context_lost) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    if (count < 0 || (count > 0 && (!indices || !params))) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE); return;
    }
    const X3dGlesProgram *p = x3d_gles_get_program(ctx, program);
    if (!p) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
    for (X3dGLsizei k = 0; k < count; ++k) {
        if (indices[k] >= p->uniform_count) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
    }
    for (X3dGLsizei k = 0; k < count; ++k) {
        const X3dGlesProgramUniform *u = &p->uniforms[indices[k]];
        switch (pname) {
            case GL_UNIFORM_TYPE:          params[k] = (X3dGLint)u->gl_type; break;
            case GL_UNIFORM_SIZE:          params[k] = (X3dGLint)u->array_size; break;
            case GL_UNIFORM_NAME_LENGTH:   params[k] = (X3dGLint)(strlen(u->active_name) + 1u); break;
            case GL_UNIFORM_BLOCK_INDEX:   params[k] = u->ubo_index; break;
            case GL_UNIFORM_OFFSET:        params[k] = (u->ubo_index >= 0) ? (X3dGLint)u->block_offset : -1; break;
            case GL_UNIFORM_ARRAY_STRIDE:  params[k] = (u->ubo_index >= 0) ? (X3dGLint)u->array_stride : -1; break;
            case GL_UNIFORM_MATRIX_STRIDE: params[k] = (u->ubo_index >= 0) ? (X3dGLint)u->matrix_stride : -1; break;
            case GL_UNIFORM_IS_ROW_MAJOR:  params[k] = (u->ubo_index >= 0) ? (u->is_row_major ? 1 : 0) : 0; break;
            default: x3d_gles_set_error(ctx, GL_INVALID_ENUM); return;
        }
    }
}

bool x3d_gl_get_transform_feedback_varying(X3dGlContext *ctx, X3dGLuint program, X3dGLuint index,
                                           char *name_buf, size_t name_cap,
                                           X3dGLint *out_size, X3dGLenum *out_type)
{
    if (!ctx || ctx->context_lost) return false;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return false; }
    const X3dGlesProgram *p = x3d_gles_get_program(ctx, program);
    if (!p || index >= p->linked_xfb_count) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE);
        return false;
    }
    if (!p->link_status) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return false; }
    const X3dGlesXfbVaryingInfo *xi = &p->linked_xfb[index];
    if (name_buf && name_cap > 0u) snprintf(name_buf, name_cap, "%s", xi->name);
    if (out_size) *out_size = (X3dGLint)xi->array_size;
    if (out_type) *out_type = xi->gl_type;
    return true;
}

/* ==========================================================================
 * Vertex Array Objects (VAOs) & Vertex Attributes
 * ========================================================================== */

X3dGLuint x3d_gl_create_vertex_array(X3dGlContext *ctx)
{
    if (!ctx || ctx->context_lost) return 0u;
    for (uint32_t i = 1u; i < ctx->vao_cap; ++i) {
        if (!ctx->vaos[i].alive) {
            init_vao_defaults(&ctx->vaos[i]);
            return i;
        }
    }
    uint32_t ncap = ctx->vao_cap ? ctx->vao_cap * 2u : 16u;
    X3dGlesVao *nv = (X3dGlesVao *)x3d_realloc(
        &ctx->alloc, ctx->vaos,
        (size_t)ctx->vao_cap * sizeof(X3dGlesVao),
        (size_t)ncap * sizeof(X3dGlesVao));
    if (!nv) { x3d_gles_set_error(ctx, GL_OUT_OF_MEMORY); return 0u; }
    memset(nv + ctx->vao_cap, 0, (size_t)(ncap - ctx->vao_cap) * sizeof(X3dGlesVao));
    uint32_t id = ctx->vao_cap ? ctx->vao_cap : 1u;
    ctx->vaos = nv;
    ctx->vao_cap = ncap;
    init_vao_defaults(&ctx->vaos[id]);
    return id;
}

void x3d_gl_delete_vertex_array(X3dGlContext *ctx, X3dGLuint vao)
{
    if (!ctx || ctx->context_lost || vao == 0u) return;
    if (vao >= ctx->vao_cap || !ctx->vaos[vao].alive) return;
    if (ctx->bound_vao == vao) ctx->bound_vao = 0u;
    memset(&ctx->vaos[vao], 0, sizeof(X3dGlesVao));
}

bool x3d_gl_is_vertex_array(X3dGlContext *ctx, X3dGLuint vao)
{
    if (!ctx || ctx->context_lost) return false;
    return vao != 0u && vao < ctx->vao_cap && ctx->vaos[vao].alive;
}

void x3d_gl_bind_vertex_array(X3dGlContext *ctx, X3dGLuint vao)
{
    if (!ctx || ctx->context_lost) return;
    if (vao != 0u && (vao >= ctx->vao_cap || !ctx->vaos[vao].alive)) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION);
        return;
    }
    ctx->bound_vao = vao;
}

void x3d_gl_enable_vertex_attrib_array(X3dGlContext *ctx, X3dGLuint index)
{
    if (!ctx || ctx->context_lost) return;
    if (index >= X3D_GLES_MAX_VERTEX_ATTRIBS) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
    x3d_gles_current_vao(ctx)->attribs[index].enabled = true;
}

void x3d_gl_disable_vertex_attrib_array(X3dGlContext *ctx, X3dGLuint index)
{
    if (!ctx || ctx->context_lost) return;
    if (index >= X3D_GLES_MAX_VERTEX_ATTRIBS) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
    x3d_gles_current_vao(ctx)->attribs[index].enabled = false;
}

void x3d_gl_vertex_attrib4f(X3dGlContext *ctx, X3dGLuint index, float x, float y, float z, float w)
{
    if (!ctx || ctx->context_lost) return;
    if (index >= X3D_GLES_MAX_VERTEX_ATTRIBS) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
    ctx->generic_attribs[index].kind = 0u;
    ctx->generic_attribs[index].v.f[0] = x;
    ctx->generic_attribs[index].v.f[1] = y;
    ctx->generic_attribs[index].v.f[2] = z;
    ctx->generic_attribs[index].v.f[3] = w;
    ctx->const_attrib_dirty = true;
}

void x3d_gl_vertex_attrib_i4i(X3dGlContext *ctx, X3dGLuint index, X3dGLint x, X3dGLint y, X3dGLint z, X3dGLint w)
{
    if (!ctx || ctx->context_lost) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    if (index >= X3D_GLES_MAX_VERTEX_ATTRIBS) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
    ctx->generic_attribs[index].kind = 1u;
    ctx->generic_attribs[index].v.i[0] = x;
    ctx->generic_attribs[index].v.i[1] = y;
    ctx->generic_attribs[index].v.i[2] = z;
    ctx->generic_attribs[index].v.i[3] = w;
    ctx->const_attrib_dirty = true;
}

void x3d_gl_vertex_attrib_i4ui(X3dGlContext *ctx, X3dGLuint index, X3dGLuint x, X3dGLuint y, X3dGLuint z, X3dGLuint w)
{
    if (!ctx || ctx->context_lost) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    if (index >= X3D_GLES_MAX_VERTEX_ATTRIBS) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
    ctx->generic_attribs[index].kind = 2u;
    ctx->generic_attribs[index].v.u[0] = x;
    ctx->generic_attribs[index].v.u[1] = y;
    ctx->generic_attribs[index].v.u[2] = z;
    ctx->generic_attribs[index].v.u[3] = w;
    ctx->const_attrib_dirty = true;
}

static uint32_t attrib_type_align_bytes(const X3dGlContext *ctx, X3dGLenum type, bool integer_only)
{
    switch (type) {
        case GL_BYTE: case GL_UNSIGNED_BYTE:
            return 1u;
        case GL_SHORT: case GL_UNSIGNED_SHORT:
            return 2u;
        case GL_INT: case GL_UNSIGNED_INT:
            return (integer_only || ctx->cfg.is_webgl2) ? 4u : 0u;
        case GL_FLOAT: case GL_FIXED:
            return integer_only ? 0u : 4u;
        case GL_HALF_FLOAT_OES:
            return integer_only ? 0u : 2u;
        case GL_HALF_FLOAT:
            return (!integer_only && ctx->cfg.is_webgl2) ? 2u : 0u;
        case GL_INT_2_10_10_10_REV:
        case GL_UNSIGNED_INT_2_10_10_10_REV:
            return (!integer_only && ctx->cfg.is_webgl2) ? 4u : 0u;
        default:
            return 0u;
    }
}

void x3d_gl_vertex_attrib_pointer(X3dGlContext *ctx, X3dGLuint index, X3dGLint size, X3dGLenum type,
                                  bool normalized, X3dGLsizei stride, X3dGLintptr offset)
{
    if (!ctx || ctx->context_lost) return;
    if (index >= X3D_GLES_MAX_VERTEX_ATTRIBS || size < 1 || size > 4 || stride < 0 || stride > 255 || offset < 0) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE); return;
    }
    uint32_t align = attrib_type_align_bytes(ctx, type, false);
    if (align == 0u) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }
    if ((type == GL_INT_2_10_10_10_REV || type == GL_UNSIGNED_INT_2_10_10_10_REV) && size != 4) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
    }
    if ((ctx->bound_array_buffer == 0u && offset != 0) ||
        (((size_t)offset % align) != 0u) || (((size_t)stride % align) != 0u)) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
    }
    X3dGlesVertexAttribState *a = &x3d_gles_current_vao(ctx)->attribs[index];
    a->size = size;
    a->type = type;
    a->normalized = normalized;
    a->is_integer = false;
    a->stride = stride;
    a->offset = offset;
    a->buffer = ctx->bound_array_buffer;
}

void x3d_gl_vertex_attrib_ipointer(X3dGlContext *ctx, X3dGLuint index, X3dGLint size, X3dGLenum type,
                                   X3dGLsizei stride, X3dGLintptr offset)
{
    if (!ctx || ctx->context_lost) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    if (index >= X3D_GLES_MAX_VERTEX_ATTRIBS || size < 1 || size > 4 || stride < 0 || stride > 255 || offset < 0) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE); return;
    }
    uint32_t align = attrib_type_align_bytes(ctx, type, true);
    if (align == 0u) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }
    if ((ctx->bound_array_buffer == 0u && offset != 0) ||
        (((size_t)offset % align) != 0u) || (((size_t)stride % align) != 0u)) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
    }
    X3dGlesVertexAttribState *a = &x3d_gles_current_vao(ctx)->attribs[index];
    a->size = size;
    a->type = type;
    a->normalized = false;
    a->is_integer = true;
    a->stride = stride;
    a->offset = offset;
    a->buffer = ctx->bound_array_buffer;
}

void x3d_gl_vertex_attrib_divisor(X3dGlContext *ctx, X3dGLuint index, X3dGLuint divisor)
{
    if (!ctx || ctx->context_lost) return;
    if (index >= X3D_GLES_MAX_VERTEX_ATTRIBS) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
    x3d_gles_current_vao(ctx)->attribs[index].divisor = divisor;
}

void x3d_gl_get_vertex_attribfv(X3dGlContext *ctx, X3dGLuint index, X3dGLenum pname, float *params)
{
    if (!ctx || ctx->context_lost || !params) return;
    if (index >= X3D_GLES_MAX_VERTEX_ATTRIBS) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
    if (pname == GL_CURRENT_VERTEX_ATTRIB) {
        const X3dGlesGenericAttrib *ga = &ctx->generic_attribs[index];
        for (int i = 0; i < 4; ++i) {
            if (ga->kind == 0u) params[i] = ga->v.f[i];
            else if (ga->kind == 1u) params[i] = (float)ga->v.i[i];
            else params[i] = (float)ga->v.u[i];
        }
        return;
    }
    X3dGLint iv = 0;
    X3dGLenum prev_err = ctx->last_error;
    x3d_gl_get_vertex_attribiv(ctx, index, pname, &iv);
    if (ctx->last_error == prev_err) *params = (float)iv;
}

void x3d_gl_get_vertex_attribiv(X3dGlContext *ctx, X3dGLuint index, X3dGLenum pname, X3dGLint *params)
{
    if (!ctx || ctx->context_lost || !params) return;
    if (index >= X3D_GLES_MAX_VERTEX_ATTRIBS) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
    const X3dGlesVertexAttribState *a = &x3d_gles_current_vao(ctx)->attribs[index];
    switch (pname) {
        case GL_VERTEX_ATTRIB_ARRAY_BUFFER_BINDING: *params = (X3dGLint)a->buffer; break;
        case GL_VERTEX_ATTRIB_ARRAY_ENABLED:        *params = a->enabled ? 1 : 0; break;
        case GL_VERTEX_ATTRIB_ARRAY_SIZE:           *params = a->size; break;
        case GL_VERTEX_ATTRIB_ARRAY_STRIDE:         *params = a->stride; break;
        case GL_VERTEX_ATTRIB_ARRAY_TYPE:           *params = (X3dGLint)a->type; break;
        case GL_VERTEX_ATTRIB_ARRAY_NORMALIZED:     *params = a->normalized ? 1 : 0; break;
        case GL_VERTEX_ATTRIB_ARRAY_DIVISOR:        *params = (X3dGLint)a->divisor; break;
        case GL_VERTEX_ATTRIB_ARRAY_INTEGER:
            if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }
            *params = a->is_integer ? 1 : 0;
            break;
        case GL_CURRENT_VERTEX_ATTRIB: {
            const X3dGlesGenericAttrib *ga = &ctx->generic_attribs[index];
            for (int i = 0; i < 4; ++i) {
                if (ga->kind == 0u) params[i] = (X3dGLint)ga->v.f[i];
                else if (ga->kind == 1u) params[i] = ga->v.i[i];
                else params[i] = (X3dGLint)ga->v.u[i];
            }
            break;
        }
        default: x3d_gles_set_error(ctx, GL_INVALID_ENUM); break;
    }
}

X3dGLintptr x3d_gl_get_vertex_attrib_offset(X3dGlContext *ctx, X3dGLuint index)
{
    if (!ctx || ctx->context_lost) return 0;
    if (index >= X3D_GLES_MAX_VERTEX_ATTRIBS) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return 0; }
    return x3d_gles_current_vao(ctx)->attribs[index].offset;
}

/* ==========================================================================
 * Transform Feedback Objects
 * ========================================================================== */

X3dGLuint x3d_gl_create_transform_feedback(X3dGlContext *ctx)
{
    if (!ctx || ctx->context_lost) return 0u;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return 0u; }
    for (uint32_t i = 1u; i < ctx->xfb_cap; ++i) {
        if (!ctx->xfbs[i].alive) {
            memset(&ctx->xfbs[i], 0, sizeof(X3dGlesTransformFeedback));
            ctx->xfbs[i].alive = true;
            return i;
        }
    }
    uint32_t ncap = ctx->xfb_cap ? ctx->xfb_cap * 2u : 8u;
    X3dGlesTransformFeedback *nx = (X3dGlesTransformFeedback *)x3d_realloc(
        &ctx->alloc, ctx->xfbs,
        (size_t)ctx->xfb_cap * sizeof(X3dGlesTransformFeedback),
        (size_t)ncap * sizeof(X3dGlesTransformFeedback));
    if (!nx) { x3d_gles_set_error(ctx, GL_OUT_OF_MEMORY); return 0u; }
    memset(nx + ctx->xfb_cap, 0, (size_t)(ncap - ctx->xfb_cap) * sizeof(X3dGlesTransformFeedback));
    uint32_t id = ctx->xfb_cap ? ctx->xfb_cap : 1u;
    ctx->xfbs = nx;
    ctx->xfb_cap = ncap;
    ctx->xfbs[id].alive = true;
    return id;
}

void x3d_gl_delete_transform_feedback(X3dGlContext *ctx, X3dGLuint tf)
{
    if (!ctx || ctx->context_lost || tf == 0u) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    if (tf >= ctx->xfb_cap || !ctx->xfbs[tf].alive) return;
    if (ctx->xfbs[tf].active) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    if (ctx->bound_xfb == tf) ctx->bound_xfb = 0u;
    memset(&ctx->xfbs[tf], 0, sizeof(X3dGlesTransformFeedback));
}

bool x3d_gl_is_transform_feedback(X3dGlContext *ctx, X3dGLuint tf)
{
    if (!ctx || ctx->context_lost || !ctx->cfg.is_webgl2) return false;
    return tf != 0u && tf < ctx->xfb_cap && ctx->xfbs[tf].alive;
}

void x3d_gl_bind_transform_feedback(X3dGlContext *ctx, X3dGLenum target, X3dGLuint tf)
{
    if (!ctx || ctx->context_lost) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    if (target != GL_TRANSFORM_FEEDBACK) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }
    const X3dGlesTransformFeedback *cur = x3d_gles_current_xfb(ctx);
    if (cur->active && !cur->paused) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    if (tf != 0u && (tf >= ctx->xfb_cap || !ctx->xfbs[tf].alive)) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
    }
    ctx->bound_xfb = tf;
}

void x3d_gl_begin_transform_feedback(X3dGlContext *ctx, X3dGLenum primitive_mode)
{
    if (!ctx || ctx->context_lost) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    if (primitive_mode != GL_POINTS && primitive_mode != GL_LINES && primitive_mode != GL_TRIANGLES) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM); return;
    }
    X3dGlesTransformFeedback *xfb = x3d_gles_current_xfb(ctx);
    const X3dGlesProgram *p = x3d_gles_get_program(ctx, ctx->current_program);
    if (xfb->active || !p || !p->link_status || p->linked_xfb_count == 0u) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
    }
    uint32_t req_bufs = (p->linked_xfb_mode == GL_SEPARATE_ATTRIBS) ? p->linked_xfb_count : 1u;
    for (uint32_t i = 0u; i < req_bufs; ++i) {
        if (!x3d_gles_get_buffer(ctx, xfb->bindings[i].buffer)) {
            x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
        }
    }
    xfb->active = true;
    xfb->paused = false;
    xfb->primitive_mode = primitive_mode;
    xfb->write_byte_cursor = 0u;
    xfb->primitives_written = 0u;
}

void x3d_gl_end_transform_feedback(X3dGlContext *ctx)
{
    if (!ctx || ctx->context_lost) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    X3dGlesTransformFeedback *xfb = x3d_gles_current_xfb(ctx);
    if (!xfb->active) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    xfb->active = false;
    xfb->paused = false;
}

void x3d_gl_pause_transform_feedback(X3dGlContext *ctx)
{
    if (!ctx || ctx->context_lost) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    X3dGlesTransformFeedback *xfb = x3d_gles_current_xfb(ctx);
    if (!xfb->active || xfb->paused) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    xfb->paused = true;
}

void x3d_gl_resume_transform_feedback(X3dGlContext *ctx)
{
    if (!ctx || ctx->context_lost) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    X3dGlesTransformFeedback *xfb = x3d_gles_current_xfb(ctx);
    if (!xfb->active || !xfb->paused) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    xfb->paused = false;
}

/* ==========================================================================
 * Queries & Sync Fences
 * ========================================================================== */

static X3dGLuint *resolve_active_query_slot(X3dGlContext *ctx, X3dGLenum target)
{
    switch (target) {
        case GL_ANY_SAMPLES_PASSED:              return &ctx->active_query_any_samples;
        case GL_ANY_SAMPLES_PASSED_CONSERVATIVE: return &ctx->active_query_any_samples_conservative;
        case GL_TRANSFORM_FEEDBACK_PRIMITIVES_WRITTEN: return &ctx->active_query_xfb_primitives;
        case GL_TIME_ELAPSED_EXT:                return &ctx->active_query_time_elapsed;
        default:                                 return NULL;
    }
}

X3dGLuint x3d_gl_create_query(X3dGlContext *ctx)
{
    if (!ctx || ctx->context_lost) return 0u;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return 0u; }
    for (uint32_t i = 1u; i < ctx->query_cap; ++i) {
        if (!ctx->queries[i].alive) {
            memset(&ctx->queries[i], 0, sizeof(X3dGlesQuery));
            ctx->queries[i].alive = true;
            return i;
        }
    }
    uint32_t ncap = ctx->query_cap ? ctx->query_cap * 2u : 16u;
    X3dGlesQuery *nq = (X3dGlesQuery *)x3d_realloc(
        &ctx->alloc, ctx->queries,
        (size_t)ctx->query_cap * sizeof(X3dGlesQuery),
        (size_t)ncap * sizeof(X3dGlesQuery));
    if (!nq) { x3d_gles_set_error(ctx, GL_OUT_OF_MEMORY); return 0u; }
    memset(nq + ctx->query_cap, 0, (size_t)(ncap - ctx->query_cap) * sizeof(X3dGlesQuery));
    uint32_t id = ctx->query_cap ? ctx->query_cap : 1u;
    ctx->queries = nq;
    ctx->query_cap = ncap;
    ctx->queries[id].alive = true;
    return id;
}

void x3d_gl_delete_query(X3dGlContext *ctx, X3dGLuint query)
{
    if (!ctx || ctx->context_lost || query == 0u) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    if (query >= ctx->query_cap || !ctx->queries[query].alive) return;
    X3dGlesQuery *q = &ctx->queries[query];
    if (q->active && q->target != 0u) {
        X3dGLuint *sl = resolve_active_query_slot(ctx, q->target);
        if (sl && *sl == query) {
            if (ctx->pass_open && (q->target == GL_ANY_SAMPLES_PASSED ||
                                   q->target == GL_ANY_SAMPLES_PASSED_CONSERVATIVE)) {
                x3d_gles_end_pass(ctx);
            }
            *sl = 0u;
        }
    }
    if (q->rhi_qs && ctx->dev && ctx->dev->ops->destroy_query_set) {
        x3d_gles_flush_commands(ctx, true);
        ctx->dev->ops->destroy_query_set(ctx->dev, q->rhi_qs);
    }
    memset(q, 0, sizeof(*q));
}

bool x3d_gl_is_query(X3dGlContext *ctx, X3dGLuint query)
{
    if (!ctx || ctx->context_lost || !ctx->cfg.is_webgl2) return false;
    return query != 0u && query < ctx->query_cap && ctx->queries[query].alive && ctx->queries[query].target != 0u;
}

void x3d_gl_begin_query(X3dGlContext *ctx, X3dGLenum target, X3dGLuint query)
{
    if (!ctx || ctx->context_lost) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    X3dGLuint *slot = resolve_active_query_slot(ctx, target);
    if (!slot) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }
    if (query == 0u || query >= ctx->query_cap || !ctx->queries[query].alive) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
    }
    /* Both ANY_SAMPLES_PASSED targets cannot be active simultaneously in GLES 3.0 */
    if ((target == GL_ANY_SAMPLES_PASSED || target == GL_ANY_SAMPLES_PASSED_CONSERVATIVE) &&
        (ctx->active_query_any_samples != 0u || ctx->active_query_any_samples_conservative != 0u)) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
    }
    if (*slot != 0u) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }

    X3dGlesQuery *q = &ctx->queries[query];
    if (q->active || (q->target != 0u && q->target != target)) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
    }
    if ((target == GL_ANY_SAMPLES_PASSED || target == GL_ANY_SAMPLES_PASSED_CONSERVATIVE)) {
        if (ctx->pass_open) x3d_gles_end_pass(ctx);
        if (!q->rhi_qs && ctx->dev->ops->create_query_set) {
            (void)ctx->dev->ops->create_query_set(ctx->dev, X3D_QUERY_OCCLUSION, 1u, &q->rhi_qs);
        }
    }
    q->target = target;
    q->active = true;
    q->result_ready = false;
    q->result = 0u;
    *slot = query;
}

void x3d_gl_end_query(X3dGlContext *ctx, X3dGLenum target)
{
    if (!ctx || ctx->context_lost) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    X3dGLuint *slot = resolve_active_query_slot(ctx, target);
    if (!slot) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }
    if (*slot == 0u) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }

    X3dGlesQuery *q = &ctx->queries[*slot];
    if ((target == GL_ANY_SAMPLES_PASSED || target == GL_ANY_SAMPLES_PASSED_CONSERVATIVE) && ctx->pass_open) {
        if (q->rhi_qs && ctx->dev->ops->end_query) {
            ctx->dev->ops->end_query(ctx->dev, q->rhi_qs, 0u);
        }
        x3d_gles_end_pass(ctx);
    }
    q->active = false;
    q->result_ready = true;
    *slot = 0u;
}

X3dGLuint x3d_gl_get_query(X3dGlContext *ctx, X3dGLenum target, X3dGLenum pname)
{
    if (!ctx || ctx->context_lost) return 0u;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return 0u; }
    X3dGLuint *slot = resolve_active_query_slot(ctx, target);
    if (!slot || pname != GL_CURRENT_QUERY) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM); return 0u;
    }
    return *slot;
}

static bool query_resolve_u64(X3dGlContext *ctx, X3dGLuint query, X3dGLenum pname, uint64_t *out)
{
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return false; }
    if (query == 0u || query >= ctx->query_cap || !ctx->queries[query].alive || ctx->queries[query].target == 0u ||
        ctx->queries[query].active) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return false;
    }
    X3dGlesQuery *q = &ctx->queries[query];
    if (pname == GL_QUERY_RESULT_AVAILABLE) {
        *out = q->result_ready ? 1ULL : 0ULL;
        return true;
    }
    if (pname == GL_QUERY_RESULT) {
        if ((q->target == GL_ANY_SAMPLES_PASSED || q->target == GL_ANY_SAMPLES_PASSED_CONSERVATIVE) &&
            q->rhi_qs && ctx->dev->ops->read_query_results) {
            uint64_t val = 0ULL;
            x3d_gles_flush_commands(ctx, true);
            if (ctx->dev->ops->read_query_results(ctx->dev, q->rhi_qs, 0u, 1u, &val) == X3D_OK) {
                q->result = (val > 0ULL) ? 1ULL : q->result;
            }
        }
        *out = q->result;
        return true;
    }
    x3d_gles_set_error(ctx, GL_INVALID_ENUM);
    return false;
}

void x3d_gl_get_query_objectuiv(X3dGlContext *ctx, X3dGLuint query, X3dGLenum pname, X3dGLuint *params)
{
    if (!ctx || ctx->context_lost || !params) return;
    uint64_t v = 0ULL;
    if (query_resolve_u64(ctx, query, pname, &v)) *params = (X3dGLuint)v;
}

void x3d_gl_get_query_objectui64v(X3dGlContext *ctx, X3dGLuint query, X3dGLenum pname, X3dGLuint64 *params)
{
    if (!ctx || ctx->context_lost || !params) return;
    uint64_t v = 0ULL;
    if (query_resolve_u64(ctx, query, pname, &v)) *params = v;
}

X3dGLsync x3d_gl_fence_sync(X3dGlContext *ctx, X3dGLenum condition, X3dGLbitfield flags)
{
    if (!ctx || ctx->context_lost) return NULL;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return NULL; }
    if (condition != GL_SYNC_GPU_COMMANDS_COMPLETE) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return NULL; }
    if (flags != 0u) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return NULL; }

    if (ctx->sync_count == ctx->sync_cap) {
        uint32_t ncap = ctx->sync_cap ? ctx->sync_cap * 2u : 8u;
        X3dGLsync *ns = (X3dGLsync *)x3d_realloc(&ctx->alloc, ctx->syncs,
                                                 (size_t)ctx->sync_cap * sizeof(X3dGLsync),
                                                 (size_t)ncap * sizeof(X3dGLsync));
        if (!ns) { x3d_gles_set_error(ctx, GL_OUT_OF_MEMORY); return NULL; }
        ctx->syncs = ns;
        ctx->sync_cap = ncap;
    }
    X3dGLsync s = (X3dGLsync)x3d_calloc(&ctx->alloc, 1u, sizeof(struct X3dGLsyncObj));
    if (!s) { x3d_gles_set_error(ctx, GL_OUT_OF_MEMORY); return NULL; }
    s->condition = condition;
    s->flags = flags;
    s->signaled = true;
    x3d_gles_flush_commands(ctx, false);
    ctx->syncs[ctx->sync_count++] = s;
    return s;
}

bool x3d_gl_is_sync(X3dGlContext *ctx, X3dGLsync sync)
{
    if (!ctx || ctx->context_lost || !ctx->cfg.is_webgl2 || !sync) return false;
    for (uint32_t i = 0u; i < ctx->sync_count; ++i) {
        if (ctx->syncs[i] == sync) return true;
    }
    return false;
}

void x3d_gl_delete_sync(X3dGlContext *ctx, X3dGLsync sync)
{
    if (!ctx || ctx->context_lost || !sync) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    for (uint32_t i = 0u; i < ctx->sync_count; ++i) {
        if (ctx->syncs[i] == sync) {
            x3d_free(&ctx->alloc, sync, sizeof(struct X3dGLsyncObj));
            ctx->syncs[i] = ctx->syncs[ctx->sync_count - 1u];
            ctx->sync_count--;
            return;
        }
    }
    x3d_gles_set_error(ctx, GL_INVALID_VALUE);
}

X3dGLenum x3d_gl_client_wait_sync(X3dGlContext *ctx, X3dGLsync sync, X3dGLbitfield flags, X3dGLuint64 timeout_ns)
{
    (void)timeout_ns;
    if (!ctx || ctx->context_lost) return GL_WAIT_FAILED;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return GL_WAIT_FAILED; }
    if (!x3d_gl_is_sync(ctx, sync)) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return GL_WAIT_FAILED; }
    if ((flags & ~GL_SYNC_FLUSH_COMMANDS_BIT) != 0u) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE); return GL_WAIT_FAILED;
    }
    if (flags & GL_SYNC_FLUSH_COMMANDS_BIT) x3d_gles_flush_commands(ctx, true);
    else if (ctx->dev && ctx->dev->ops->wait_idle) ctx->dev->ops->wait_idle(ctx->dev);
    sync->signaled = true;
    return GL_ALREADY_SIGNALED;
}

void x3d_gl_wait_sync(X3dGlContext *ctx, X3dGLsync sync, X3dGLbitfield flags, X3dGLuint64 timeout_ns)
{
    if (!ctx || ctx->context_lost) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    if (!x3d_gl_is_sync(ctx, sync) || flags != 0u || timeout_ns != GL_TIMEOUT_IGNORED) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE); return;
    }
    x3d_gles_flush_commands(ctx, false);
}

void x3d_gl_get_synciv(X3dGlContext *ctx, X3dGLsync sync, X3dGLenum pname, X3dGLint *out_val)
{
    if (!ctx || ctx->context_lost || !out_val) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    if (!x3d_gl_is_sync(ctx, sync)) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
    switch (pname) {
        case GL_OBJECT_TYPE:    *out_val = (X3dGLint)GL_SYNC_FENCE; break;
        case GL_SYNC_CONDITION: *out_val = (X3dGLint)sync->condition; break;
        case GL_SYNC_STATUS:    *out_val = (X3dGLint)(sync->signaled ? GL_SIGNALED : GL_UNSIGNALED); break;
        case GL_SYNC_FLAGS:     *out_val = (X3dGLint)sync->flags; break;
        default: x3d_gles_set_error(ctx, GL_INVALID_ENUM); break;
    }
}

/* ==========================================================================
 * Global State & Implementation Limit Queries (glGetString / glGet*v)
 * ========================================================================== */

const char *x3d_gl_get_string(X3dGlContext *ctx, X3dGLenum name)
{
    if (!ctx || ctx->context_lost) return NULL;
    switch (name) {
        case GL_VENDOR:                   return "xuper3d";
        case GL_RENDERER:                 return "xuper3d WebGL Hardware Engine";
        case GL_VERSION:                  return ctx->version_str;
        case GL_SHADING_LANGUAGE_VERSION: return ctx->sl_version_str;
        case GL_EXTENSIONS:               return ctx->extensions_str;
        case GL_UNMASKED_VENDOR_WEBGL:    return ctx->caps.vendor_name[0] ? ctx->caps.vendor_name : "xuper3d";
        case GL_UNMASKED_RENDERER_WEBGL:  return ctx->caps.renderer_name[0] ? ctx->caps.renderer_name : "xuper3d RHI";
        default:
            x3d_gles_set_error(ctx, GL_INVALID_ENUM);
            return NULL;
    }
}

static bool query_state_vals(X3dGlContext *ctx, X3dGLenum pname,
                             int64_t iv[4], float fv[4], bool *out_is_float, uint32_t *out_n)
{
    *out_is_float = false;
    *out_n = 1u;
    const X3dGlesTexUnit *tu = &ctx->tex_units[ctx->active_tex_unit];

    if (pname >= GL_DRAW_BUFFER0 && pname < GL_DRAW_BUFFER0 + X3D_GLES_MAX_COLOR_ATT) {
        uint32_t idx = pname - GL_DRAW_BUFFER0;
        if (ctx->bound_draw_fbo == 0u) {
            iv[0] = (idx == 0u) ? (int64_t)ctx->default_draw_buffer : (int64_t)GL_NONE;
        } else {
            const X3dGlesFramebuffer *fb = x3d_gles_get_framebuffer(ctx, ctx->bound_draw_fbo);
            iv[0] = (fb && idx < fb->draw_buffer_count) ? (int64_t)fb->draw_buffers[idx] : (int64_t)GL_NONE;
        }
        return true;
    }

    switch (pname) {
        case GL_VIEWPORT:
            for (int i = 0; i < 4; ++i) iv[i] = ctx->viewport[i];
            *out_n = 4u; return true;
        case GL_SCISSOR_BOX:
            for (int i = 0; i < 4; ++i) iv[i] = ctx->scissor[i];
            *out_n = 4u; return true;
        case GL_COLOR_CLEAR_VALUE:
            for (int i = 0; i < 4; ++i) fv[i] = ctx->clear_color[i];
            *out_is_float = true; *out_n = 4u; return true;
        case GL_BLEND_COLOR:
            for (int i = 0; i < 4; ++i) fv[i] = ctx->blend_color[i];
            *out_is_float = true; *out_n = 4u; return true;
        case GL_DEPTH_RANGE:
            fv[0] = ctx->depth_range[0]; fv[1] = ctx->depth_range[1];
            *out_is_float = true; *out_n = 2u; return true;
        case GL_COLOR_WRITEMASK:
            for (int i = 0; i < 4; ++i) iv[i] = ctx->color_mask[i] ? 1 : 0;
            *out_n = 4u; return true;
        case GL_MAX_VIEWPORT_DIMS:
            iv[0] = (int64_t)ctx->caps.max_texture_2d; iv[1] = (int64_t)ctx->caps.max_texture_2d;
            *out_n = 2u; return true;
        case GL_ALIASED_POINT_SIZE_RANGE:
            fv[0] = 1.0f; fv[1] = 64.0f; *out_is_float = true; *out_n = 2u; return true;
        case GL_ALIASED_LINE_WIDTH_RANGE:
            fv[0] = 1.0f; fv[1] = 1.0f; *out_is_float = true; *out_n = 2u; return true;

        case GL_DEPTH_CLEAR_VALUE:      fv[0] = ctx->clear_depth; *out_is_float = true; return true;
        case GL_LINE_WIDTH:             fv[0] = ctx->line_width; *out_is_float = true; return true;
        case GL_POLYGON_OFFSET_FACTOR:  fv[0] = ctx->polygon_offset_factor; *out_is_float = true; return true;
        case GL_POLYGON_OFFSET_UNITS:   fv[0] = ctx->polygon_offset_units; *out_is_float = true; return true;
        case GL_SAMPLE_COVERAGE_VALUE:  fv[0] = ctx->sample_coverage_val; *out_is_float = true; return true;
        case GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT:
            fv[0] = ctx->caps.max_anisotropy >= 1.0f ? ctx->caps.max_anisotropy : 16.0f;
            *out_is_float = true; return true;
        case GL_MAX_TEXTURE_LOD_BIAS:
            if (!ctx->cfg.is_webgl2) break;
            fv[0] = 15.0f; *out_is_float = true; return true;

        case GL_STENCIL_CLEAR_VALUE:    iv[0] = ctx->clear_stencil; return true;
        case GL_SAMPLE_COVERAGE_INVERT: iv[0] = ctx->sample_coverage_invert ? 1 : 0; return true;
        case GL_CULL_FACE:              iv[0] = ctx->cull_face_enabled ? 1 : 0; return true;
        case GL_CULL_FACE_MODE:         iv[0] = ctx->cull_face_mode; return true;
        case GL_FRONT_FACE:             iv[0] = ctx->front_face_mode; return true;
        case GL_DEPTH_TEST:             iv[0] = ctx->depth_test_enabled ? 1 : 0; return true;
        case GL_DEPTH_WRITEMASK:        iv[0] = ctx->depth_writemask ? 1 : 0; return true;
        case GL_DEPTH_FUNC:             iv[0] = ctx->depth_func; return true;
        case GL_STENCIL_TEST:           iv[0] = ctx->stencil_test_enabled ? 1 : 0; return true;
        case GL_STENCIL_FUNC:           iv[0] = ctx->stencil_front_func; return true;
        case GL_STENCIL_REF:            iv[0] = ctx->stencil_front_ref; return true;
        case GL_STENCIL_VALUE_MASK:     iv[0] = ctx->stencil_front_valuemask; return true;
        case GL_STENCIL_WRITEMASK:      iv[0] = ctx->stencil_front_writemask; return true;
        case GL_STENCIL_FAIL:           iv[0] = ctx->stencil_front_fail; return true;
        case GL_STENCIL_PASS_DEPTH_FAIL:iv[0] = ctx->stencil_front_zfail; return true;
        case GL_STENCIL_PASS_DEPTH_PASS:iv[0] = ctx->stencil_front_zpass; return true;
        case GL_STENCIL_BACK_FUNC:      iv[0] = ctx->stencil_back_func; return true;
        case GL_STENCIL_BACK_REF:       iv[0] = ctx->stencil_back_ref; return true;
        case GL_STENCIL_BACK_VALUE_MASK:iv[0] = ctx->stencil_back_valuemask; return true;
        case GL_STENCIL_BACK_WRITEMASK: iv[0] = ctx->stencil_back_writemask; return true;
        case GL_STENCIL_BACK_FAIL:      iv[0] = ctx->stencil_back_fail; return true;
        case GL_STENCIL_BACK_PASS_DEPTH_FAIL: iv[0] = ctx->stencil_back_zfail; return true;
        case GL_STENCIL_BACK_PASS_DEPTH_PASS: iv[0] = ctx->stencil_back_zpass; return true;

        case GL_BLEND:                  iv[0] = ctx->blend_enabled ? 1 : 0; return true;
        case GL_BLEND_SRC_RGB:          iv[0] = ctx->blend_src_rgb; return true;
        case GL_BLEND_DST_RGB:          iv[0] = ctx->blend_dst_rgb; return true;
        case GL_BLEND_SRC_ALPHA:        iv[0] = ctx->blend_src_alpha; return true;
        case GL_BLEND_DST_ALPHA:        iv[0] = ctx->blend_dst_alpha; return true;
        case GL_BLEND_EQUATION_RGB:     iv[0] = ctx->blend_eq_rgb; return true;
        case GL_BLEND_EQUATION_ALPHA:   iv[0] = ctx->blend_eq_alpha; return true;

        case GL_DITHER:                 iv[0] = ctx->dither_enabled ? 1 : 0; return true;
        case GL_SCISSOR_TEST:           iv[0] = ctx->scissor_test_enabled ? 1 : 0; return true;
        case GL_POLYGON_OFFSET_FILL:    iv[0] = ctx->polygon_offset_fill_enabled ? 1 : 0; return true;
        case GL_SAMPLE_ALPHA_TO_COVERAGE: iv[0] = ctx->sample_alpha_to_coverage_enabled ? 1 : 0; return true;
        case GL_SAMPLE_COVERAGE:        iv[0] = ctx->sample_coverage_enabled ? 1 : 0; return true;
        case GL_RASTERIZER_DISCARD:     if (!ctx->cfg.is_webgl2) break; iv[0] = ctx->rasterizer_discard_enabled ? 1 : 0; return true;
        case GL_PRIMITIVE_RESTART_FIXED_INDEX: if (!ctx->cfg.is_webgl2) break; iv[0] = ctx->prim_restart_enabled ? 1 : 0; return true;

        case GL_GENERATE_MIPMAP_HINT:   iv[0] = ctx->generate_mipmap_hint; return true;
        case GL_FRAGMENT_SHADER_DERIVATIVE_HINT: if (!ctx->cfg.is_webgl2) break; iv[0] = ctx->fragment_derivative_hint; return true;

        case GL_ACTIVE_TEXTURE:         iv[0] = (int64_t)(GL_TEXTURE0 + ctx->active_tex_unit); return true;
        case GL_TEXTURE_BINDING_2D:     iv[0] = tu->tex_2d; return true;
        case GL_TEXTURE_BINDING_CUBE_MAP: iv[0] = tu->tex_cube; return true;
        case GL_TEXTURE_BINDING_3D:     if (!ctx->cfg.is_webgl2) break; iv[0] = tu->tex_3d; return true;
        case GL_TEXTURE_BINDING_2D_ARRAY: if (!ctx->cfg.is_webgl2) break; iv[0] = tu->tex_2d_array; return true;
        case GL_SAMPLER_BINDING:        if (!ctx->cfg.is_webgl2) break; iv[0] = tu->sampler; return true;

        case GL_CURRENT_PROGRAM:        iv[0] = ctx->current_program; return true;
        case GL_VERTEX_ARRAY_BINDING:   iv[0] = ctx->bound_vao; return true;
        case GL_ARRAY_BUFFER_BINDING:   iv[0] = ctx->bound_array_buffer; return true;
        case GL_ELEMENT_ARRAY_BUFFER_BINDING: iv[0] = x3d_gles_current_vao(ctx)->element_array_buffer; return true;
        case GL_COPY_READ_BUFFER_BINDING:  if (!ctx->cfg.is_webgl2) break; iv[0] = ctx->bound_copy_read_buffer; return true;
        case GL_COPY_WRITE_BUFFER_BINDING: if (!ctx->cfg.is_webgl2) break; iv[0] = ctx->bound_copy_write_buffer; return true;
        case GL_PIXEL_PACK_BUFFER_BINDING:   if (!ctx->cfg.is_webgl2) break; iv[0] = ctx->bound_pixel_pack_buffer; return true;
        case GL_PIXEL_UNPACK_BUFFER_BINDING: if (!ctx->cfg.is_webgl2) break; iv[0] = ctx->bound_pixel_unpack_buffer; return true;
        case GL_UNIFORM_BUFFER_BINDING:      if (!ctx->cfg.is_webgl2) break; iv[0] = ctx->bound_uniform_buffer; return true;
        case GL_TRANSFORM_FEEDBACK_BUFFER_BINDING: if (!ctx->cfg.is_webgl2) break; iv[0] = ctx->bound_xfb_buffer; return true;
        case GL_TRANSFORM_FEEDBACK_BINDING:  if (!ctx->cfg.is_webgl2) break; iv[0] = ctx->bound_xfb; return true;
        case GL_TRANSFORM_FEEDBACK_ACTIVE:   if (!ctx->cfg.is_webgl2) break; iv[0] = x3d_gles_current_xfb(ctx)->active ? 1 : 0; return true;
        case GL_TRANSFORM_FEEDBACK_PAUSED:   if (!ctx->cfg.is_webgl2) break; iv[0] = x3d_gles_current_xfb(ctx)->paused ? 1 : 0; return true;

        case GL_FRAMEBUFFER_BINDING:    iv[0] = ctx->bound_draw_fbo; return true;
        case GL_READ_FRAMEBUFFER_BINDING: if (!ctx->cfg.is_webgl2) break; iv[0] = ctx->bound_read_fbo; return true;
        case GL_RENDERBUFFER_BINDING:   iv[0] = ctx->bound_rbo; return true;
        case GL_READ_BUFFER: {
            if (!ctx->cfg.is_webgl2) break;
            if (ctx->bound_read_fbo == 0u) iv[0] = ctx->default_read_buffer;
            else {
                const X3dGlesFramebuffer *fb = x3d_gles_get_framebuffer(ctx, ctx->bound_read_fbo);
                iv[0] = fb ? fb->read_buffer : GL_NONE;
            }
            return true;
        }

        case GL_UNPACK_ALIGNMENT:       iv[0] = ctx->unpack.alignment; return true;
        case GL_PACK_ALIGNMENT:         iv[0] = ctx->pack.alignment; return true;
        case GL_UNPACK_ROW_LENGTH:      if (!ctx->cfg.is_webgl2) break; iv[0] = ctx->unpack.row_length; return true;
        case GL_UNPACK_SKIP_ROWS:       if (!ctx->cfg.is_webgl2) break; iv[0] = ctx->unpack.skip_rows; return true;
        case GL_UNPACK_SKIP_PIXELS:     if (!ctx->cfg.is_webgl2) break; iv[0] = ctx->unpack.skip_pixels; return true;
        case GL_UNPACK_SKIP_IMAGES:     if (!ctx->cfg.is_webgl2) break; iv[0] = ctx->unpack.skip_images; return true;
        case GL_UNPACK_IMAGE_HEIGHT:    if (!ctx->cfg.is_webgl2) break; iv[0] = ctx->unpack.image_height; return true;
        case GL_PACK_ROW_LENGTH:        if (!ctx->cfg.is_webgl2) break; iv[0] = ctx->pack.row_length; return true;
        case GL_PACK_SKIP_ROWS:         if (!ctx->cfg.is_webgl2) break; iv[0] = ctx->pack.skip_rows; return true;
        case GL_PACK_SKIP_PIXELS:       if (!ctx->cfg.is_webgl2) break; iv[0] = ctx->pack.skip_pixels; return true;
        case GL_UNPACK_FLIP_Y_WEBGL:    iv[0] = ctx->unpack.flip_y ? 1 : 0; return true;
        case GL_UNPACK_PREMULTIPLY_ALPHA_WEBGL: iv[0] = ctx->unpack.premultiply_alpha ? 1 : 0; return true;
        case GL_UNPACK_COLORSPACE_CONVERSION_WEBGL: iv[0] = ctx->unpack.colorspace_conversion; return true;

        case GL_SUBPIXEL_BITS:          iv[0] = 4; return true;
        case GL_RED_BITS:               iv[0] = 8; return true;
        case GL_GREEN_BITS:             iv[0] = 8; return true;
        case GL_BLUE_BITS:              iv[0] = 8; return true;
        case GL_ALPHA_BITS:             iv[0] = ctx->cfg.alpha ? 8 : 0; return true;
        case GL_DEPTH_BITS:             iv[0] = ctx->cfg.depth ? 24 : 0; return true;
        case GL_STENCIL_BITS:           iv[0] = ctx->cfg.stencil ? 8 : 0; return true;
        case GL_SAMPLE_BUFFERS: {
            uint32_t smp = ctx->default_samples;
            if (ctx->bound_draw_fbo != 0u) (void)x3d_gles_check_fbo_status_internal(ctx, ctx->bound_draw_fbo, NULL, NULL, &smp);
            iv[0] = (smp > 1u) ? 1 : 0; return true;
        }
        case GL_SAMPLES: {
            uint32_t smp = ctx->default_samples;
            if (ctx->bound_draw_fbo != 0u) (void)x3d_gles_check_fbo_status_internal(ctx, ctx->bound_draw_fbo, NULL, NULL, &smp);
            iv[0] = (smp > 1u) ? (int64_t)smp : 0; return true;
        }
        case GL_IMPLEMENTATION_COLOR_READ_FORMAT: iv[0] = GL_RGBA; return true;
        case GL_IMPLEMENTATION_COLOR_READ_TYPE:   iv[0] = GL_UNSIGNED_BYTE; return true;

        case GL_MAX_TEXTURE_SIZE:
        case GL_MAX_RENDERBUFFER_SIZE:  iv[0] = ctx->caps.max_texture_2d; return true;
        case GL_MAX_CUBE_MAP_TEXTURE_SIZE: iv[0] = ctx->caps.max_texture_cube; return true;
        case GL_MAX_3D_TEXTURE_SIZE:    if (!ctx->cfg.is_webgl2) break; iv[0] = ctx->caps.max_texture_3d; return true;
        case GL_MAX_ARRAY_TEXTURE_LAYERS: if (!ctx->cfg.is_webgl2) break; iv[0] = ctx->caps.max_array_layers; return true;
        case GL_MAX_VERTEX_ATTRIBS:     iv[0] = X3D_GLES_MAX_VERTEX_ATTRIBS; return true;
        case GL_MAX_TEXTURE_IMAGE_UNITS:
        case GL_MAX_VERTEX_TEXTURE_IMAGE_UNITS: iv[0] = 16; return true;
        case GL_MAX_COMBINED_TEXTURE_IMAGE_UNITS: iv[0] = X3D_GLES_MAX_TEX_UNITS; return true;
        case GL_MAX_VERTEX_UNIFORM_VECTORS:
        case GL_MAX_FRAGMENT_UNIFORM_VECTORS: iv[0] = 1024; return true;
        case GL_MAX_VARYING_VECTORS:    iv[0] = 16; return true;
        case GL_MAX_VERTEX_UNIFORM_COMPONENTS:
        case GL_MAX_FRAGMENT_UNIFORM_COMPONENTS: if (!ctx->cfg.is_webgl2) break; iv[0] = 4096; return true;
        case GL_MAX_COLOR_ATTACHMENTS:
        case GL_MAX_DRAW_BUFFERS:       iv[0] = ctx->caps.max_color_attachments; return true;
        case GL_MAX_SAMPLES:            if (!ctx->cfg.is_webgl2) break; iv[0] = ctx->caps.supports_msaa_4x ? 4 : 0; return true;
        case GL_MAX_ELEMENTS_VERTICES:
        case GL_MAX_ELEMENTS_INDICES:   if (!ctx->cfg.is_webgl2) break; iv[0] = 1048576; return true;
        case GL_MAX_UNIFORM_BUFFER_BINDINGS: if (!ctx->cfg.is_webgl2) break; iv[0] = X3D_GLES_MAX_UBO_BINDINGS; return true;
        case GL_MAX_UNIFORM_BLOCK_SIZE: if (!ctx->cfg.is_webgl2) break; iv[0] = ctx->caps.max_uniform_block_bytes; return true;
        case GL_MAX_VERTEX_UNIFORM_BLOCKS:
        case GL_MAX_FRAGMENT_UNIFORM_BLOCKS: if (!ctx->cfg.is_webgl2) break; iv[0] = 12; return true;
        case GL_MAX_COMBINED_UNIFORM_BLOCKS: if (!ctx->cfg.is_webgl2) break; iv[0] = 24; return true;
        case GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT: if (!ctx->cfg.is_webgl2) break; iv[0] = 256; return true;
        case GL_MAX_TRANSFORM_FEEDBACK_INTERLEAVED_COMPONENTS: if (!ctx->cfg.is_webgl2) break; iv[0] = 64; return true;
        case GL_MAX_TRANSFORM_FEEDBACK_SEPARATE_ATTRIBS: if (!ctx->cfg.is_webgl2) break; iv[0] = X3D_GLES_MAX_XFB_BINDINGS; return true;
        case GL_MAX_TRANSFORM_FEEDBACK_SEPARATE_COMPONENTS: if (!ctx->cfg.is_webgl2) break; iv[0] = 4; return true;
        default: break;
    }
    x3d_gles_set_error(ctx, GL_INVALID_ENUM);
    return false;
}

void x3d_gl_get_integerv(X3dGlContext *ctx, X3dGLenum pname, X3dGLint *params)
{
    if (!ctx || ctx->context_lost || !params) return;
    int64_t iv[4] = {0}; float fv[4] = {0}; bool is_f = false; uint32_t n = 0u;
    if (!query_state_vals(ctx, pname, iv, fv, &is_f, &n)) return;
    for (uint32_t i = 0u; i < n; ++i) {
        params[i] = is_f ? (X3dGLint)lroundf(fv[i]) : (X3dGLint)iv[i];
    }
}

void x3d_gl_get_integer64v(X3dGlContext *ctx, X3dGLenum pname, X3dGLint64 *params)
{
    if (!ctx || ctx->context_lost || !params) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    int64_t iv[4] = {0}; float fv[4] = {0}; bool is_f = false; uint32_t n = 0u;
    if (!query_state_vals(ctx, pname, iv, fv, &is_f, &n)) return;
    for (uint32_t i = 0u; i < n; ++i) {
        params[i] = is_f ? (X3dGLint64)llroundf(fv[i]) : (X3dGLint64)iv[i];
    }
}

void x3d_gl_get_floatv(X3dGlContext *ctx, X3dGLenum pname, float *params)
{
    if (!ctx || ctx->context_lost || !params) return;
    int64_t iv[4] = {0}; float fv[4] = {0}; bool is_f = false; uint32_t n = 0u;
    if (!query_state_vals(ctx, pname, iv, fv, &is_f, &n)) return;
    for (uint32_t i = 0u; i < n; ++i) {
        params[i] = is_f ? fv[i] : (float)iv[i];
    }
}

void x3d_gl_get_booleanv(X3dGlContext *ctx, X3dGLenum pname, X3dGLboolean *params)
{
    if (!ctx || ctx->context_lost || !params) return;
    int64_t iv[4] = {0}; float fv[4] = {0}; bool is_f = false; uint32_t n = 0u;
    if (!query_state_vals(ctx, pname, iv, fv, &is_f, &n)) return;
    for (uint32_t i = 0u; i < n; ++i) {
        params[i] = (is_f ? (fv[i] != 0.0f) : (iv[i] != 0)) ? GL_TRUE : GL_FALSE;
    }
}
