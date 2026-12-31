/* xuper3d | Render-Pass Batching, 64-bit PSO Cache, OOB Guard, Clear, Blit & Draw | 2026-12-31
 * @link: https://shezw.com | @author: shezw | @email: hello@shezw.com */
#include "x3d_gles_internal.h"
#include <math.h>
#include <string.h>

/* ==========================================================================
 * Command Buffer, Render Pass Lifecycle & Sampler / Texture Completeness
 * ========================================================================== */

static void x3d_gles_flush_owner_cb(void *owner)
{
    X3dGlContext *other = (X3dGlContext *)owner;
    if (other) {
        x3d_gles_flush_commands(other, false);
    }
}

X3dStatus x3d_gles_ensure_commands(X3dGlContext *ctx)
{
    if (!ctx || !ctx->dev || ctx->context_lost) return X3D_ERR_DEVICE_LOST;
    if (ctx->dev->active_cmd_owner && ctx->dev->active_cmd_owner != ctx && ctx->dev->flush_cmd_owner) {
        ctx->dev->flush_cmd_owner(ctx->dev->active_cmd_owner);
    }
    if (ctx->cmd_recording) return X3D_OK;
    X3dStatus st = ctx->dev->ops->begin_commands(ctx->dev);
    if (st == X3D_OK) {
        ctx->cmd_recording = true;
        ctx->dev->active_cmd_owner = ctx;
        ctx->dev->flush_cmd_owner = x3d_gles_flush_owner_cb;
    }
    return st;
}

void x3d_gles_end_pass(X3dGlContext *ctx)
{
    if (!ctx || !ctx->pass_open) return;
    if (ctx->dev && ctx->dev->ops->end_render_pass) {
        X3dGLuint occ_id = ctx->active_query_any_samples
                               ? ctx->active_query_any_samples
                               : ctx->active_query_any_samples_conservative;
        if (occ_id != 0u && occ_id < ctx->query_cap && ctx->queries[occ_id].alive &&
            ctx->queries[occ_id].rhi_qs && ctx->dev->ops->end_query) {
            ctx->dev->ops->end_query(ctx->dev, ctx->queries[occ_id].rhi_qs, 0u);
        }
        ctx->dev->ops->end_render_pass(ctx->dev);
    }
    ctx->pass_open = false;
    ctx->pass_fbo = 0u;
    ctx->bound_pso = NULL;
}

void x3d_gles_flush_commands(X3dGlContext *ctx, bool wait)
{
    if (!ctx || !ctx->dev) return;
    if (wait && ctx->dev->active_cmd_owner && ctx->dev->active_cmd_owner != ctx && ctx->dev->flush_cmd_owner) {
        ctx->dev->flush_cmd_owner(ctx->dev->active_cmd_owner);
    }
    x3d_gles_end_pass(ctx);
    if (ctx->cmd_recording) {
        if (ctx->dev->active_cmd_owner == ctx) {
            ctx->dev->active_cmd_owner = NULL;
            ctx->dev->flush_cmd_owner = NULL;
        }
        ctx->dev->ops->submit_commands(ctx->dev, wait);
        ctx->cmd_recording = false;
        ctx->cmd_epoch++;
    } else if (wait && ctx->dev->ops->wait_idle) {
        if (ctx->dev->active_cmd_owner == ctx) {
            ctx->dev->active_cmd_owner = NULL;
            ctx->dev->flush_cmd_owner = NULL;
        }
        ctx->dev->ops->wait_idle(ctx->dev);
    }
}

void x3d_gles_flush_if_in_flight(X3dGlContext *ctx, uint64_t obj_last_epoch)
{
    if (!ctx || obj_last_epoch == 0u) return;
    if (ctx->cmd_recording && obj_last_epoch == ctx->cmd_epoch) {
        x3d_gles_flush_commands(ctx, true);
    }
}

void x3d_gles_invalidate_pso_for_shader(X3dGlContext *ctx, uint32_t shader_serial)
{
    if (!ctx || shader_serial == 0u) return;
    bool flushed = false;
    for (uint32_t i = 0u; i < X3D_GLES_PSO_CACHE_CAP; ++i) {
        X3dGlesPsoCacheEntry *e = &ctx->pso_cache[i];
        if (!e->occupied) continue;
        if (e->key.vs_serial == shader_serial || e->key.fs_serial == shader_serial) {
            if (!flushed) {
                x3d_gles_flush_commands(ctx, true);
                flushed = true;
            }
            if (e->pipeline && ctx->dev && ctx->dev->ops->destroy_render_pipeline) {
                ctx->dev->ops->destroy_render_pipeline(ctx->dev, e->pipeline);
            }
            memset(e, 0, sizeof(*e));
        }
    }
}

void x3d_gles_destroy_pso_cache(X3dGlContext *ctx)
{
    if (!ctx) return;
    for (uint32_t i = 0u; i < X3D_GLES_PSO_CACHE_CAP; ++i) {
        if (ctx->pso_cache[i].occupied && ctx->pso_cache[i].pipeline &&
            ctx->dev && ctx->dev->ops->destroy_render_pipeline) {
            ctx->dev->ops->destroy_render_pipeline(ctx->dev, ctx->pso_cache[i].pipeline);
        }
        memset(&ctx->pso_cache[i], 0, sizeof(ctx->pso_cache[i]));
    }
}

void x3d_gles_destroy_sampler_cache(X3dGlContext *ctx)
{
    if (!ctx) return;
    for (uint32_t i = 0u; i < X3D_GLES_SAMPLER_CACHE_CAP; ++i) {
        if (ctx->sampler_cache[i].occupied && ctx->sampler_cache[i].sampler &&
            ctx->dev && ctx->dev->ops->destroy_sampler) {
            ctx->dev->ops->destroy_sampler(ctx->dev, ctx->sampler_cache[i].sampler);
        }
        memset(&ctx->sampler_cache[i], 0, sizeof(ctx->sampler_cache[i]));
    }
}

static X3dAddressMode map_gl_wrap(X3dGLenum w)
{
    if (w == GL_REPEAT) return X3D_ADDRESS_REPEAT;
    if (w == GL_MIRRORED_REPEAT) return X3D_ADDRESS_MIRROR_REPEAT;
    return X3D_ADDRESS_CLAMP_TO_EDGE;
}

static X3dCompareFunc map_gl_cmp(X3dGLenum f)
{
    switch (f) {
        case GL_NEVER:    return X3D_CMP_NEVER;
        case GL_LESS:     return X3D_CMP_LESS;
        case GL_EQUAL:    return X3D_CMP_EQUAL;
        case GL_LEQUAL:   return X3D_CMP_LESS_EQUAL;
        case GL_GREATER:  return X3D_CMP_GREATER;
        case GL_NOTEQUAL: return X3D_CMP_NOT_EQUAL;
        case GL_GEQUAL:   return X3D_CMP_GREATER_EQUAL;
        case GL_ALWAYS:   default: return X3D_CMP_ALWAYS;
    }
}

X3dSampler *x3d_gles_get_rhi_sampler(X3dGlContext *ctx, const X3dSamplerDesc *desc)
{
    if (!ctx || !desc || !ctx->dev) return NULL;
    uint32_t empty_slot = X3D_GLES_SAMPLER_CACHE_CAP;
    for (uint32_t i = 0u; i < X3D_GLES_SAMPLER_CACHE_CAP; ++i) {
        if (!ctx->sampler_cache[i].occupied) {
            if (empty_slot == X3D_GLES_SAMPLER_CACHE_CAP) empty_slot = i;
            continue;
        }
        if (memcmp(&ctx->sampler_cache[i].desc, desc, sizeof(*desc)) == 0) {
            return ctx->sampler_cache[i].sampler;
        }
    }
    X3dSampler *smp = NULL;
    if (ctx->dev->ops->create_sampler(ctx->dev, desc, &smp) != X3D_OK || !smp) {
        return NULL;
    }
    if (empty_slot == X3D_GLES_SAMPLER_CACHE_CAP) {
        x3d_gles_flush_commands(ctx, true);
        ctx->dev->ops->destroy_sampler(ctx->dev, ctx->sampler_cache[0].sampler);
        empty_slot = 0u;
    }
    ctx->sampler_cache[empty_slot].occupied = true;
    ctx->sampler_cache[empty_slot].desc = *desc;
    ctx->sampler_cache[empty_slot].sampler = smp;
    return smp;
}

bool x3d_gles_texture_is_complete(const X3dGlContext *ctx, const X3dGlesTexture *tex,
                                  const X3dGlesSamplerParams *sp, uint32_t *out_max_mip)
{
    if (out_max_mip) *out_max_mip = 0u;
    if (!ctx || !tex || !tex->rhi_tex || !sp || tex->target == 0u) return false;

    uint32_t base_lv = (ctx->cfg.is_webgl2 && tex->params.base_level > 0) ? (uint32_t)tex->params.base_level : 0u;
    if (tex->immutable && base_lv >= tex->immutable_levels) base_lv = tex->immutable_levels - 1u;
    if (base_lv >= X3D_GLES_MAX_MIP_LEVELS) return false;

    uint32_t faces = (tex->target == GL_TEXTURE_CUBE_MAP) ? 6u : 1u;
    const X3dGlesMipImage *b0 = &tex->mips[0][base_lv];
    if (!b0->defined || b0->width == 0u || b0->height == 0u || b0->depth == 0u) return false;
    if (tex->target == GL_TEXTURE_CUBE_MAP && b0->width != b0->height) return false;

    for (uint32_t f = 1u; f < faces; ++f) {
        const X3dGlesMipImage *bf = &tex->mips[f][base_lv];
        if (!bf->defined || bf->width != b0->width || bf->height != b0->height || bf->rhi_format != b0->rhi_format) {
            return false;
        }
    }

    bool uses_mips = (sp->min_filter != GL_NEAREST && sp->min_filter != GL_LINEAR);
    bool uses_linear = (sp->mag_filter == GL_LINEAR || sp->min_filter == GL_LINEAR ||
                        sp->min_filter == GL_LINEAR_MIPMAP_NEAREST ||
                        sp->min_filter == GL_NEAREST_MIPMAP_LINEAR ||
                        sp->min_filter == GL_LINEAR_MIPMAP_LINEAR);

    if (!ctx->cfg.is_webgl2) {
        bool pot = x3d_gles_is_pot(b0->width) && x3d_gles_is_pot(b0->height);
        if (!pot) {
            if (uses_mips) return false;
            if (sp->wrap_s != GL_CLAMP_TO_EDGE || sp->wrap_t != GL_CLAMP_TO_EDGE) return false;
        }
    }

    if ((b0->rhi_format == X3D_FMT_R32_FLOAT || b0->rhi_format == X3D_FMT_RG32_FLOAT ||
         b0->rhi_format == X3D_FMT_RGBA32_FLOAT) && !ctx->caps.supports_float32_filterable && uses_linear) {
        return false;
    }
    if ((b0->rhi_format >= X3D_FMT_R8_UINT && b0->rhi_format <= X3D_FMT_R8_SINT) ||
        (b0->rhi_format >= X3D_FMT_R16_UINT && b0->rhi_format <= X3D_FMT_R16_SINT) ||
        (b0->rhi_format >= X3D_FMT_RG8_UINT && b0->rhi_format <= X3D_FMT_RG8_SINT) ||
        (b0->rhi_format >= X3D_FMT_R32_UINT && b0->rhi_format <= X3D_FMT_R32_SINT) ||
        (b0->rhi_format >= X3D_FMT_RG16_UINT && b0->rhi_format <= X3D_FMT_RG16_SINT) ||
        (b0->rhi_format >= X3D_FMT_RGBA8_UINT && b0->rhi_format <= X3D_FMT_RGBA8_SINT) ||
        b0->rhi_format == X3D_FMT_RGB10A2_UINT ||
        (b0->rhi_format >= X3D_FMT_RG32_UINT && b0->rhi_format <= X3D_FMT_RGBA16_SINT) ||
        (b0->rhi_format >= X3D_FMT_RGBA32_UINT && b0->rhi_format <= X3D_FMT_RGBA32_SINT)) {
        if (uses_linear) return false;
    }

    if (!uses_mips) {
        if (out_max_mip) *out_max_mip = base_lv;
        return base_lv < tex->rhi_mip_count;
    }

    uint32_t max_dim = b0->width > b0->height ? b0->width : b0->height;
    if (tex->target == GL_TEXTURE_3D && b0->depth > max_dim) max_dim = b0->depth;
    uint32_t p = 0u;
    while ((max_dim >> (p + 1u)) > 0u) p++;
    uint32_t q = base_lv + p;
    if (ctx->cfg.is_webgl2 && tex->params.max_level >= 0 && (uint32_t)tex->params.max_level < q) {
        q = (uint32_t)tex->params.max_level;
    }
    if (tex->immutable && tex->immutable_levels > 0u && (tex->immutable_levels - 1u) < q) {
        q = tex->immutable_levels - 1u;
    }
    if (q >= tex->rhi_mip_count) return false;

    for (uint32_t lv = base_lv + 1u; lv <= q; ++lv) {
        uint32_t step = lv - base_lv;
        uint32_t ew = (b0->width >> step) ? (b0->width >> step) : 1u;
        uint32_t eh = (b0->height >> step) ? (b0->height >> step) : 1u;
        uint32_t ed = (tex->target == GL_TEXTURE_3D) ? ((b0->depth >> step) ? (b0->depth >> step) : 1u) : b0->depth;
        for (uint32_t f = 0u; f < faces; ++f) {
            const X3dGlesMipImage *im = &tex->mips[f][lv];
            if (!im->defined || im->width != ew || im->height != eh || im->depth != ed ||
                im->rhi_format != b0->rhi_format) {
                return false;
            }
        }
    }
    if (out_max_mip) *out_max_mip = q;
    return true;
}

/* ==========================================================================
 * Render Pass Opening, Default FBO Auto-Clear, glFlush, glFinish & glClear*
 * ========================================================================== */

static X3dStatus begin_fbo_pass(X3dGlContext *ctx, X3dGLuint fbo_id,
                                uint32_t clear_color_mask, const float custom_cc[4],
                                bool clear_depth, float custom_cd,
                                bool clear_stencil, uint32_t custom_cs)
{
    x3d_gles_end_pass(ctx);
    X3dStatus st = x3d_gles_ensure_commands(ctx);
    if (st != X3D_OK) return st;

    X3dColorAttachment colors[X3D_MAX_COLOR_ATTACHMENTS];
    memset(colors, 0, sizeof(colors));
    uint32_t color_count = 0u;
    X3dDepthStencilAttachment ds;
    memset(&ds, 0, sizeof(ds));
    bool has_ds = false;

    if (fbo_id == 0u) {
        if (ctx->default_fb_needs_clear) {
            if ((clear_color_mask & 1u) == 0u) {
                clear_color_mask |= 1u;
                static const float zero_cc[4] = {0.0f, 0.0f, 0.0f, 0.0f};
                custom_cc = zero_cc;
            }
            if (!clear_depth && ctx->cfg.depth) { clear_depth = true; custom_cd = 1.0f; }
            if (!clear_stencil && ctx->cfg.stencil) { clear_stencil = true; custom_cs = 0u; }
            ctx->default_fb_needs_clear = false;
        }
        if (ctx->default_draw_buffer != GL_NONE && ctx->default_color_tex) {
            color_count = 1u;
            if (ctx->default_samples > 1u && ctx->default_msaa_tex) {
                colors[0].texture = ctx->default_msaa_tex;
                colors[0].resolve_target = ctx->default_color_tex;
            } else {
                colors[0].texture = ctx->default_color_tex;
            }
            colors[0].load_op = (clear_color_mask & 1u) ? X3D_LOAD_CLEAR : X3D_LOAD_LOAD;
            colors[0].store_op = X3D_STORE_STORE;
            if (custom_cc) memcpy(colors[0].clear_color, custom_cc, 16u);
            if (!ctx->cfg.alpha) colors[0].clear_color[3] = 1.0f;
        }
        if (ctx->default_ds_tex) {
            has_ds = true;
            ds.texture = ctx->default_ds_tex;
            ds.depth_load_op = clear_depth ? X3D_LOAD_CLEAR : X3D_LOAD_LOAD;
            ds.depth_store_op = X3D_STORE_STORE;
            ds.clear_depth = custom_cd;
            ds.stencil_load_op = clear_stencil ? X3D_LOAD_CLEAR : X3D_LOAD_LOAD;
            ds.stencil_store_op = X3D_STORE_STORE;
            ds.clear_stencil = custom_cs & 0xFFu;
        }
    } else {
        X3dGlesFramebuffer *fb = x3d_gles_get_framebuffer(ctx, fbo_id);
        if (!fb) return X3D_ERR_VALIDATION;
        for (uint32_t i = 0u; i < fb->draw_buffer_count && i < X3D_MAX_COLOR_ATTACHMENTS; ++i) {
            if (fb->draw_buffers[i] == GL_NONE || fb->color[i].kind == X3D_FBO_ATT_NONE) continue;
            X3dTexture *rt = NULL; uint32_t mip = 0u, sl = 0u;
            if (x3d_gles_resolve_fbo_attachment(ctx, &fb->color[i], &rt, NULL, NULL, NULL, NULL, &mip, &sl, NULL) && rt) {
                colors[i].texture = rt;
                colors[i].mip_level = mip;
                colors[i].slice = sl;
                colors[i].load_op = (clear_color_mask & (1u << i)) ? X3D_LOAD_CLEAR : X3D_LOAD_LOAD;
                colors[i].store_op = X3D_STORE_STORE;
                if (custom_cc) memcpy(colors[i].clear_color, custom_cc, 16u);
                color_count = i + 1u;
                if (fb->color[i].kind == X3D_FBO_ATT_TEXTURE) {
                    X3dGlesTexture *gt = x3d_gles_get_texture(ctx, fb->color[i].object_id);
                    if (gt) { gt->gpu_modified = true; gt->last_used_epoch = ctx->cmd_epoch; }
                } else {
                    X3dGlesRenderbuffer *rb = x3d_gles_get_renderbuffer(ctx, fb->color[i].object_id);
                    if (rb) rb->last_used_epoch = ctx->cmd_epoch;
                }
            }
        }
        const X3dGlesFboAttachment *datt = (fb->depth.kind != X3D_FBO_ATT_NONE) ? &fb->depth :
                                           ((fb->stencil.kind != X3D_FBO_ATT_NONE) ? &fb->stencil : NULL);
        if (datt) {
            X3dTexture *dt = NULL; uint32_t mip = 0u, sl = 0u;
            if (x3d_gles_resolve_fbo_attachment(ctx, datt, &dt, NULL, NULL, NULL, NULL, &mip, &sl, NULL) && dt) {
                has_ds = true;
                ds.texture = dt;
                ds.mip_level = mip;
                ds.slice = sl;
                ds.depth_load_op = clear_depth ? X3D_LOAD_CLEAR : X3D_LOAD_LOAD;
                ds.depth_store_op = X3D_STORE_STORE;
                ds.clear_depth = custom_cd;
                ds.stencil_load_op = clear_stencil ? X3D_LOAD_CLEAR : X3D_LOAD_LOAD;
                ds.stencil_store_op = X3D_STORE_STORE;
                ds.clear_stencil = custom_cs & 0xFFu;
                if (datt->kind == X3D_FBO_ATT_TEXTURE) {
                    X3dGlesTexture *gt = x3d_gles_get_texture(ctx, datt->object_id);
                    if (gt) { gt->gpu_modified = true; gt->last_used_epoch = ctx->cmd_epoch; }
                } else {
                    X3dGlesRenderbuffer *rb = x3d_gles_get_renderbuffer(ctx, datt->object_id);
                    if (rb) rb->last_used_epoch = ctx->cmd_epoch;
                }
            }
        }
    }

    X3dRenderPassDesc rp;
    memset(&rp, 0, sizeof(rp));
    rp.color_attachment_count = color_count;
    rp.color_attachments = color_count ? colors : NULL;
    rp.depth_stencil_attachment = has_ds ? &ds : NULL;

    X3dGLuint occ_id = ctx->active_query_any_samples
                           ? ctx->active_query_any_samples
                           : ctx->active_query_any_samples_conservative;
    if (occ_id != 0u && occ_id < ctx->query_cap && ctx->queries[occ_id].alive && ctx->queries[occ_id].rhi_qs) {
        rp.occlusion_query_set = ctx->queries[occ_id].rhi_qs;
    }

    st = ctx->dev->ops->begin_render_pass(ctx->dev, &rp);
    if (st == X3D_OK) {
        ctx->pass_open = true;
        ctx->pass_fbo = fbo_id;
        ctx->bound_pso = NULL;
        if (fbo_id == 0u) ctx->default_fb_initialized = true;
        if (rp.occlusion_query_set && ctx->dev->ops->begin_query) {
            ctx->dev->ops->begin_query(ctx->dev, rp.occlusion_query_set, 0u);
        }
    }
    return st;
}

void x3d_gles_ensure_default_fb_cleared(X3dGlContext *ctx)
{
    if (!ctx || !ctx->default_fb_needs_clear || ctx->context_lost) return;
    static const float zero_cc[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    if (begin_fbo_pass(ctx, 0u, 1u, zero_cc, true, 1.0f, true, 0u) == X3D_OK) {
        if (ctx->bound_draw_fbo != 0u) {
            x3d_gles_end_pass(ctx);
        }
    }
}

void x3d_gl_flush(X3dGlContext *ctx)
{
    if (!ctx || ctx->context_lost) return;
    x3d_gles_flush_commands(ctx, false);
}

void x3d_gl_finish(X3dGlContext *ctx)
{
    if (!ctx || ctx->context_lost) return;
    x3d_gles_flush_commands(ctx, true);
}

/* ==========================================================================
 * Dynamic Zero-Malloc Ring Allocator & 64-Bit PSO Hash Cache
 * ========================================================================== */

static bool ring_upload(X3dGlContext *ctx, X3dBuffer **ring_buf, size_t *ring_cap,
                        size_t *ring_cursor, size_t min_init_cap,
                        const void *data, size_t bytes, size_t align, uint64_t *out_offset)
{
    if (bytes == 0u) bytes = 16u;
    if (align < 16u) align = 16u;

    size_t aligned_cur = (*ring_cursor + align - 1u) & ~(align - 1u);
    if (!*ring_buf || aligned_cur + bytes > *ring_cap) {
        x3d_gles_flush_commands(ctx, true);
        if (!*ring_buf || bytes > *ring_cap) {
            if (*ring_buf) {
                ctx->dev->ops->destroy_buffer(ctx->dev, *ring_buf);
                *ring_buf = NULL;
            }
            size_t ncap = *ring_cap ? *ring_cap * 2u : min_init_cap;
            while (ncap < bytes) ncap *= 2u;
            uint32_t usage = X3D_BUF_VERTEX | X3D_BUF_INDEX | X3D_BUF_UNIFORM | X3D_BUF_COPY_DST;
            if (ctx->dev->ops->create_buffer(ctx->dev, ncap, usage, NULL, ring_buf) != X3D_OK || !*ring_buf) {
                *ring_cap = 0u;
                *ring_cursor = 0u;
                return false;
            }
            *ring_cap = ncap;
        }
        aligned_cur = 0u;
    }

    if (data) {
        if (ctx->dev->ops->write_buffer(ctx->dev, *ring_buf, aligned_cur, data, bytes) != X3D_OK) {
            return false;
        }
    }
    *ring_cursor = aligned_cur + bytes;
    *out_offset = (uint64_t)aligned_cur;
    return true;
}

static X3dStencilOp map_gl_stencil_op(X3dGLenum op)
{
    switch (op) {
        case GL_ZERO:      return X3D_STENCIL_ZERO;
        case GL_REPLACE:   return X3D_STENCIL_REPLACE;
        case GL_INCR:      return X3D_STENCIL_INCR_CLAMP;
        case GL_DECR:      return X3D_STENCIL_DECR_CLAMP;
        case GL_INVERT:    return X3D_STENCIL_INVERT;
        case GL_INCR_WRAP: return X3D_STENCIL_INCR_WRAP;
        case GL_DECR_WRAP: return X3D_STENCIL_DECR_WRAP;
        case GL_KEEP: default: return X3D_STENCIL_KEEP;
    }
}

static X3dBlendFactor map_gl_blend_factor(X3dGLenum f, bool force_dst_alpha_one)
{
    if (force_dst_alpha_one) {
        if (f == GL_DST_ALPHA) return X3D_BLEND_ONE;
        if (f == GL_ONE_MINUS_DST_ALPHA) return X3D_BLEND_ZERO;
    }
    switch (f) {
        case GL_ZERO:                     return X3D_BLEND_ZERO;
        case GL_ONE:                      return X3D_BLEND_ONE;
        case GL_SRC_COLOR:                return X3D_BLEND_SRC;
        case GL_ONE_MINUS_SRC_COLOR:      return X3D_BLEND_ONE_MINUS_SRC;
        case GL_SRC_ALPHA:                return X3D_BLEND_SRC_ALPHA;
        case GL_ONE_MINUS_SRC_ALPHA:      return X3D_BLEND_ONE_MINUS_SRC_ALPHA;
        case GL_DST_COLOR:                return X3D_BLEND_DST;
        case GL_ONE_MINUS_DST_COLOR:      return X3D_BLEND_ONE_MINUS_DST;
        case GL_DST_ALPHA:                return X3D_BLEND_DST_ALPHA;
        case GL_ONE_MINUS_DST_ALPHA:      return X3D_BLEND_ONE_MINUS_DST_ALPHA;
        case GL_SRC_ALPHA_SATURATE:       return X3D_BLEND_SRC_ALPHA_SATURATED;
        case GL_CONSTANT_COLOR:
        case GL_CONSTANT_ALPHA:           return X3D_BLEND_CONSTANT;
        case GL_ONE_MINUS_CONSTANT_COLOR:
        case GL_ONE_MINUS_CONSTANT_ALPHA: return X3D_BLEND_ONE_MINUS_CONSTANT;
        default:                          return X3D_BLEND_ONE;
    }
}

static X3dBlendOp map_gl_blend_op(X3dGLenum eq)
{
    switch (eq) {
        case GL_FUNC_SUBTRACT:         return X3D_BLEND_OP_SUBTRACT;
        case GL_FUNC_REVERSE_SUBTRACT: return X3D_BLEND_OP_REVERSE_SUBTRACT;
        case GL_MIN:                   return X3D_BLEND_OP_MIN;
        case GL_MAX:                   return X3D_BLEND_OP_MAX;
        case GL_FUNC_ADD: default:     return X3D_BLEND_OP_ADD;
    }
}

static X3dRenderPipeline *lookup_or_create_pso(X3dGlContext *ctx, const X3dGlesPsoKey *key,
                                               X3dShader *vs_sh, X3dShader *fs_sh)
{
    uint64_t h = x3d_hash64(key, sizeof(*key), 0x5833445F474C5053ULL);
    uint32_t mask = X3D_GLES_PSO_CACHE_CAP - 1u;
    uint32_t base = (uint32_t)h & mask;
    uint32_t victim = base;
    uint64_t oldest = UINT64_MAX;
    bool found_empty = false;

    ctx->pso_tick++;
    for (uint32_t p = 0u; p < 8u; ++p) {
        uint32_t slot = (base + p) & mask;
        X3dGlesPsoCacheEntry *e = &ctx->pso_cache[slot];
        if (!e->occupied) {
            if (!found_empty) { victim = slot; found_empty = true; }
            break;
        }
        if (e->hash == h && memcmp(&e->key, key, sizeof(*key)) == 0) {
            e->last_used = ctx->pso_tick;
            return e->pipeline;
        }
        if (!found_empty && e->last_used < oldest) {
            oldest = e->last_used;
            victim = slot;
        }
    }

    X3dRenderPipelineDesc desc;
    memset(&desc, 0, sizeof(desc));
    desc.vertex_shader = vs_sh;
    desc.fragment_shader = fs_sh;
    desc.vertex_buffer_count = key->vertex_buffer_count;
    desc.vertex_buffers = key->vertex_buffer_count ? key->vertex_buffers : NULL;
    desc.vertex_attr_count = key->vertex_attr_count;
    desc.vertex_attrs = key->vertex_attr_count ? key->vertex_attrs : NULL;
    desc.topology = (X3dTopology)key->topology;
    desc.cull_mode = (X3dCullMode)key->cull_mode;
    desc.front_face = (X3dFrontFace)key->front_face;
    desc.depth_bias_enable = (key->flags & 1u) != 0u;
    desc.depth_bias_constant = key->depth_bias_constant;
    desc.depth_bias_slope = key->depth_bias_slope;
    desc.depth_stencil_format = (X3dTextureFormat)key->depth_stencil_format;
    desc.depth_test_enable = (key->flags & 2u) != 0u;
    desc.depth_write_enable = (key->flags & 4u) != 0u;
    desc.depth_compare = (X3dCompareFunc)key->depth_compare;
    desc.stencil_test_enable = (key->flags & 8u) != 0u;
    desc.stencil_front = key->stencil_front;
    desc.stencil_back = key->stencil_back;
    desc.stencil_read_mask = key->stencil_read_mask;
    desc.stencil_write_mask = key->stencil_write_mask;
    desc.sample_count = key->sample_count;
    desc.alpha_to_coverage = (key->flags & 16u) != 0u;
    desc.color_target_count = key->color_target_count;
    desc.color_targets = key->color_target_count ? key->color_targets : NULL;

    X3dRenderPipeline *pipe = NULL;
    if (ctx->dev->ops->create_render_pipeline(ctx->dev, &desc, &pipe) != X3D_OK || !pipe) {
        return NULL;
    }

    X3dGlesPsoCacheEntry *ve = &ctx->pso_cache[victim];
    if (ve->occupied && ve->pipeline) {
        x3d_gles_flush_commands(ctx, true);
        ctx->dev->ops->destroy_render_pipeline(ctx->dev, ve->pipeline);
    }
    ve->occupied = true;
    ve->hash = h;
    ve->last_used = ctx->pso_tick;
    ve->key = *key;
    ve->pipeline = pipe;
    return pipe;
}

static void inspect_draw_fbo_targets(X3dGlContext *ctx, X3dGLuint fbo_id,
                                     X3dTextureFormat color_fmts[X3D_MAX_COLOR_ATTACHMENTS],
                                     uint32_t *out_color_count, X3dTextureFormat *out_ds_fmt)
{
    memset(color_fmts, 0, sizeof(X3dTextureFormat) * X3D_MAX_COLOR_ATTACHMENTS);
    *out_color_count = 0u;
    *out_ds_fmt = X3D_FMT_UNDEFINED;

    if (fbo_id == 0u) {
        if (ctx->default_draw_buffer != GL_NONE && ctx->default_color_tex) {
            color_fmts[0] = ctx->default_color_fmt;
            *out_color_count = 1u;
        }
        if (ctx->default_ds_tex) *out_ds_fmt = ctx->default_ds_fmt;
        return;
    }
    X3dGlesFramebuffer *fb = x3d_gles_get_framebuffer(ctx, fbo_id);
    if (!fb) return;
    for (uint32_t i = 0u; i < fb->draw_buffer_count && i < X3D_MAX_COLOR_ATTACHMENTS; ++i) {
        if (fb->draw_buffers[i] == GL_NONE || fb->color[i].kind == X3D_FBO_ATT_NONE) continue;
        X3dTextureFormat fmt = X3D_FMT_UNDEFINED;
        if (x3d_gles_resolve_fbo_attachment(ctx, &fb->color[i], NULL, &fmt, NULL, NULL, NULL, NULL, NULL, NULL)) {
            color_fmts[i] = fmt;
            *out_color_count = i + 1u;
        }
    }
    const X3dGlesFboAttachment *datt = (fb->depth.kind != X3D_FBO_ATT_NONE) ? &fb->depth :
                                       ((fb->stencil.kind != X3D_FBO_ATT_NONE) ? &fb->stencil : NULL);
    if (datt) {
        (void)x3d_gles_resolve_fbo_attachment(ctx, datt, NULL, out_ds_fmt, NULL, NULL, NULL, NULL, NULL, NULL);
    }
}

static bool apply_viewport_and_scissor(X3dGlContext *ctx, uint32_t fb_w, uint32_t fb_h, bool full_vp)
{
    bool user_fbo = (ctx->bound_draw_fbo != 0u);
    if (full_vp) {
        ctx->dev->ops->set_viewport(ctx->dev, 0.0f, 0.0f, (float)fb_w, (float)fb_h, 0.0f, 1.0f);
    } else {
        float vp_x = (float)ctx->viewport[0];
        float vp_w = (float)ctx->viewport[2];
        float vp_h = (float)ctx->viewport[3];
        float vp_y = user_fbo
                         ? (float)ctx->viewport[1]
                         : (float)((int64_t)fb_h - ((int64_t)ctx->viewport[1] + (int64_t)ctx->viewport[3]));
        ctx->dev->ops->set_viewport(ctx->dev, vp_x, vp_y, vp_w, vp_h, ctx->depth_range[0], ctx->depth_range[1]);
    }

    if (!ctx->scissor_test_enabled) {
        ctx->dev->ops->set_scissor(ctx->dev, 0, 0, fb_w, fb_h);
        return fb_w > 0u && fb_h > 0u;
    }

    int64_t gx0 = ctx->scissor[0];
    int64_t gy0 = ctx->scissor[1];
    int64_t gx1 = gx0 + (int64_t)ctx->scissor[2];
    int64_t gy1 = gy0 + (int64_t)ctx->scissor[3];
    if (gx0 < 0) gx0 = 0;
    if (gy0 < 0) gy0 = 0;
    if (gx1 > (int64_t)fb_w) gx1 = (int64_t)fb_w;
    if (gy1 > (int64_t)fb_h) gy1 = (int64_t)fb_h;
    if (gx1 <= gx0 || gy1 <= gy0) {
        ctx->dev->ops->set_scissor(ctx->dev, 0, 0, 0u, 0u);
        return false;
    }
    int32_t rhi_y = user_fbo ? (int32_t)gy0 : (int32_t)((int64_t)fb_h - gy1);
    ctx->dev->ops->set_scissor(ctx->dev, (int32_t)gx0, rhi_y, (uint32_t)(gx1 - gx0), (uint32_t)(gy1 - gy0));
    return true;
}

static bool scissor_covers_full_fb(const X3dGlContext *ctx, uint32_t fb_w, uint32_t fb_h)
{
    if (!ctx->scissor_test_enabled) return true;
    int64_t x0 = ctx->scissor[0];
    int64_t y0 = ctx->scissor[1];
    int64_t x1 = x0 + (int64_t)ctx->scissor[2];
    int64_t y1 = y0 + (int64_t)ctx->scissor[3];
    return x0 <= 0 && y0 <= 0 && x1 >= (int64_t)fb_w && y1 >= (int64_t)fb_h;
}

static bool emit_masked_quad_clear(X3dGlContext *ctx, uint32_t fb_w, uint32_t fb_h, uint32_t fb_samples,
                                   uint32_t drawbuf_mask, const float rgba[4],
                                   bool do_depth, float depth_val,
                                   bool do_stencil, uint32_t stencil_val)
{
    static const char *k_vs =
        "attribute vec2 a_pos;\n"
        "uniform highp vec4 u_color;\n"
        "uniform highp vec4 u_depth;\n"
        "void main() { gl_Position = vec4(a_pos, u_depth.x * 2.0 - 1.0, 1.0); }\n";
    static const char *k_fs =
        "precision highp float;\n"
        "uniform highp vec4 u_color;\n"
        "uniform highp vec4 u_depth;\n"
        "void main() { gl_FragColor = u_color; }\n";

    if (!ctx->clear_vs || !ctx->clear_fs) {
        X3dTargetLang tgt = X3D_TARGET_MSL;
        if (ctx->dev->kind == X3D_BACKEND_VULKAN) tgt = X3D_TARGET_SPIRV;
        else if (ctx->dev->kind == X3D_BACKEND_GLES) tgt = X3D_TARGET_GLSL_ES3;
        else if (ctx->dev->kind == X3D_BACKEND_GL) tgt = X3D_TARGET_GLSL_330;

        X3dCompileOptions opts;
        X3dCompileResult cr;
        if (!ctx->clear_vs) {
            x3d_compile_options_init(&opts, X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_VERTEX, tgt);
            memset(&cr, 0, sizeof(cr));
            (void)ctx->dev->ops->create_shader_from_source(ctx->dev, k_vs, strlen(k_vs), &opts, &cr, &ctx->clear_vs);
            x3d_compile_result_free(&cr);
            ctx->clear_vs_serial = ++ctx->next_shader_serial;
        }
        if (!ctx->clear_fs) {
            x3d_compile_options_init(&opts, X3D_SHADER_LANG_GLSL_ES_100, X3D_STAGE_FRAGMENT, tgt);
            memset(&cr, 0, sizeof(cr));
            (void)ctx->dev->ops->create_shader_from_source(ctx->dev, k_fs, strlen(k_fs), &opts, &cr, &ctx->clear_fs);
            x3d_compile_result_free(&cr);
            ctx->clear_fs_serial = ++ctx->next_shader_serial;
        }
        if (!ctx->clear_vs || !ctx->clear_fs) return false;
    }

    static const float quad_xy[8] = { -1.0f, -1.0f, 1.0f, -1.0f, -1.0f, 1.0f, 1.0f, 1.0f };
    uint64_t vbo_off = 0u;
    if (!ring_upload(ctx, &ctx->dyn_vbo_ring, &ctx->dyn_vbo_ring_cap, &ctx->dyn_vbo_ring_cursor,
                     65536u, quad_xy, sizeof(quad_xy), 16u, &vbo_off)) {
        return false;
    }

    if (!ctx->pass_open || ctx->pass_fbo != ctx->bound_draw_fbo) {
        if (begin_fbo_pass(ctx, ctx->bound_draw_fbo, 0u, NULL, false, 1.0f, false, 0u) != X3D_OK) return false;
    }
    if (!apply_viewport_and_scissor(ctx, fb_w, fb_h, true)) return true;

    X3dTextureFormat cfmts[X3D_MAX_COLOR_ATTACHMENTS];
    uint32_t ccount = 0u;
    X3dTextureFormat dsfmt = X3D_FMT_UNDEFINED;
    inspect_draw_fbo_targets(ctx, ctx->bound_draw_fbo, cfmts, &ccount, &dsfmt);

    X3dGlesPsoKey key;
    memset(&key, 0, sizeof(key));
    key.vs_serial = ctx->clear_vs_serial;
    key.fs_serial = ctx->clear_fs_serial;
    key.topology = (uint8_t)X3D_TOPO_TRIANGLE_STRIP;
    key.cull_mode = (uint8_t)X3D_CULL_NONE;
    key.front_face = (uint8_t)X3D_FRONT_CCW;
    key.sample_count = (uint8_t)(fb_samples ? fb_samples : 1u);
    key.depth_stencil_format = (uint8_t)dsfmt;
    if (do_depth && dsfmt != X3D_FMT_UNDEFINED) {
        key.flags |= (2u | 4u);
        key.depth_compare = (uint8_t)X3D_CMP_ALWAYS;
    }
    if (do_stencil && dsfmt != X3D_FMT_UNDEFINED) {
        key.flags |= 8u;
        key.stencil_front.compare = X3D_CMP_ALWAYS;
        key.stencil_front.fail_op = X3D_STENCIL_REPLACE;
        key.stencil_front.depth_fail_op = X3D_STENCIL_REPLACE;
        key.stencil_front.pass_op = X3D_STENCIL_REPLACE;
        key.stencil_back = key.stencil_front;
        key.stencil_read_mask = 0xFFu;
        key.stencil_write_mask = ctx->stencil_front_writemask & 0xFFu;
    }
    uint8_t user_cmask = (ctx->color_mask[0] ? 1u : 0u) | (ctx->color_mask[1] ? 2u : 0u) |
                         (ctx->color_mask[2] ? 4u : 0u) | (ctx->color_mask[3] ? 8u : 0u);
    if (ctx->bound_draw_fbo == 0u && !ctx->cfg.alpha) user_cmask &= (uint8_t)~8u;

    key.color_target_count = (uint8_t)ccount;
    for (uint32_t i = 0u; i < ccount; ++i) {
        key.color_targets[i].format = cfmts[i] != X3D_FMT_UNDEFINED ? cfmts[i] : X3D_FMT_RGBA8_UNORM;
        key.color_targets[i].write_mask = ((drawbuf_mask & (1u << i)) && cfmts[i] != X3D_FMT_UNDEFINED) ? user_cmask : 0u;
    }
    key.vertex_buffer_count = 1u;
    key.vertex_buffers[0].array_stride = 8u;
    key.vertex_attr_count = 1u;
    key.vertex_attrs[0].shader_location = 0u;
    key.vertex_attrs[0].buffer_slot = 0u;
    key.vertex_attrs[0].offset = 0u;
    key.vertex_attrs[0].format = X3D_VERT_FMT_FLOAT32X2;

    X3dRenderPipeline *pso = lookup_or_create_pso(ctx, &key, ctx->clear_vs, ctx->clear_fs);
    if (!pso) return false;

    float udata[8] = { rgba[0], rgba[1], rgba[2], rgba[3], depth_val, 0.0f, 0.0f, 0.0f };
    if (ctx->bound_draw_fbo == 0u && !ctx->cfg.alpha) udata[3] = 1.0f;
    X3dResourceBindings rb;
    memset(&rb, 0, sizeof(rb));
    rb.inline_uniform_data = udata;
    rb.inline_uniform_bytes = sizeof(udata);

    ctx->dev->ops->set_render_pipeline(ctx->dev, pso);
    ctx->bound_pso = pso;
    if (do_stencil) ctx->dev->ops->set_stencil_reference(ctx->dev, stencil_val & 0xFFu, stencil_val & 0xFFu);
    ctx->dev->ops->set_vertex_buffer(ctx->dev, 0u, ctx->dyn_vbo_ring, vbo_off);
    ctx->dev->ops->set_render_resources(ctx->dev, &rb);
    ctx->dev->ops->draw(ctx->dev, 4u, 1u, 0u, 0u);
    return true;
}

void x3d_gl_clear(X3dGlContext *ctx, X3dGLbitfield mask)
{
    if (!ctx || ctx->context_lost) return;
    const X3dGLbitfield valid = GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT;
    if ((mask & ~valid) != 0u) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE);
        return;
    }
    uint32_t fb_w = 0u, fb_h = 0u, fb_smp = 1u;
    if (x3d_gles_check_fbo_status_internal(ctx, ctx->bound_draw_fbo, &fb_w, &fb_h, &fb_smp) != GL_FRAMEBUFFER_COMPLETE) {
        x3d_gles_set_error(ctx, GL_INVALID_FRAMEBUFFER_OPERATION);
        return;
    }
    if (mask == 0u || (ctx->cfg.is_webgl2 && ctx->rasterizer_discard_enabled)) return;

    bool do_c = (mask & GL_COLOR_BUFFER_BIT) != 0u;
    bool do_d = (mask & GL_DEPTH_BUFFER_BIT) != 0u && ctx->depth_writemask;
    bool do_s = (mask & GL_STENCIL_BUFFER_BIT) != 0u && ((ctx->stencil_front_writemask & 0xFFu) != 0u);
    if (!do_c && !do_d && !do_s) return;

    bool full_cmask = ctx->color_mask[0] && ctx->color_mask[1] && ctx->color_mask[2] &&
                      (ctx->color_mask[3] || (ctx->bound_draw_fbo == 0u && !ctx->cfg.alpha));
    if (do_c && !ctx->color_mask[0] && !ctx->color_mask[1] && !ctx->color_mask[2] && !ctx->color_mask[3]) {
        do_c = false;
        if (!do_d && !do_s) return;
    }
    bool full_smask = ((ctx->stencil_front_writemask & 0xFFu) == 0xFFu);
    bool full_sc = scissor_covers_full_fb(ctx, fb_w, fb_h);

    if (full_sc && (!do_c || full_cmask) && (!do_s || full_smask)) {
        float cc[4] = {
            ctx->clear_color[0], ctx->clear_color[1], ctx->clear_color[2],
            (ctx->bound_draw_fbo == 0u && !ctx->cfg.alpha) ? 1.0f : ctx->clear_color[3]
        };
        (void)begin_fbo_pass(ctx, ctx->bound_draw_fbo, do_c ? 0xFFu : 0u, cc,
                             do_d, ctx->clear_depth, do_s, (uint32_t)ctx->clear_stencil);
        return;
    }

    if (ctx->bound_draw_fbo == 0u && ctx->default_fb_needs_clear) {
        x3d_gles_ensure_default_fb_cleared(ctx);
    }
    if (!emit_masked_quad_clear(ctx, fb_w, fb_h, fb_smp, do_c ? 0xFFu : 0u, ctx->clear_color,
                                do_d, ctx->clear_depth, do_s, (uint32_t)ctx->clear_stencil)) {
        float cc[4] = { ctx->clear_color[0], ctx->clear_color[1], ctx->clear_color[2], ctx->clear_color[3] };
        (void)begin_fbo_pass(ctx, ctx->bound_draw_fbo, do_c ? 0xFFu : 0u, cc,
                             do_d, ctx->clear_depth, do_s, (uint32_t)ctx->clear_stencil);
    }
}

static bool check_clear_color_drawbuf_kind(X3dGlContext *ctx, X3dGLint drawbuffer,
                                           int want_kind /* 0=float/norm, 1=sint, 2=uint */,
                                           uint32_t *out_w, uint32_t *out_h, uint32_t *out_smp, bool *out_active)
{
    uint32_t max_c = ctx->caps.max_color_attachments ? ctx->caps.max_color_attachments : 8u;
    if (drawbuffer < 0 || (uint32_t)drawbuffer >= max_c) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE); return false;
    }
    if (x3d_gles_check_fbo_status_internal(ctx, ctx->bound_draw_fbo, out_w, out_h, out_smp) != GL_FRAMEBUFFER_COMPLETE) {
        x3d_gles_set_error(ctx, GL_INVALID_FRAMEBUFFER_OPERATION); return false;
    }
    X3dTextureFormat cfmts[X3D_MAX_COLOR_ATTACHMENTS];
    uint32_t ccount = 0u;
    X3dTextureFormat dsfmt = X3D_FMT_UNDEFINED;
    inspect_draw_fbo_targets(ctx, ctx->bound_draw_fbo, cfmts, &ccount, &dsfmt);
    if ((uint32_t)drawbuffer >= ccount || cfmts[drawbuffer] == X3D_FMT_UNDEFINED) {
        *out_active = false;
        return true;
    }
    X3dTextureFormat f = cfmts[drawbuffer];
    int actual = 0;
    if (f == X3D_FMT_R8_SINT || f == X3D_FMT_R16_SINT || f == X3D_FMT_R32_SINT ||
        f == X3D_FMT_RG8_SINT || f == X3D_FMT_RG16_SINT || f == X3D_FMT_RG32_SINT ||
        f == X3D_FMT_RGBA8_SINT || f == X3D_FMT_RGBA16_SINT || f == X3D_FMT_RGBA32_SINT) {
        actual = 1;
    } else if (f == X3D_FMT_R8_UINT || f == X3D_FMT_R16_UINT || f == X3D_FMT_R32_UINT ||
               f == X3D_FMT_RG8_UINT || f == X3D_FMT_RG16_UINT || f == X3D_FMT_RG32_UINT ||
               f == X3D_FMT_RGBA8_UINT || f == X3D_FMT_RGBA16_UINT || f == X3D_FMT_RGBA32_UINT ||
               f == X3D_FMT_RGB10A2_UINT) {
        actual = 2;
    }
    if (actual != want_kind) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION);
        return false;
    }
    *out_active = true;
    return true;
}

void x3d_gl_clear_bufferfv(X3dGlContext *ctx, X3dGLenum buffer, X3dGLint drawbuffer, const float *value)
{
    if (!ctx || ctx->context_lost) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    if (!value) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }

    uint32_t fw = 0u, fh = 0u, fsmp = 1u;
    if (buffer == GL_COLOR) {
        bool active = false;
        if (!check_clear_color_drawbuf_kind(ctx, drawbuffer, 0, &fw, &fh, &fsmp, &active)) return;
        if (!active || ctx->rasterizer_discard_enabled) return;
        bool full_cmask = ctx->color_mask[0] && ctx->color_mask[1] && ctx->color_mask[2] &&
                          (ctx->color_mask[3] || (ctx->bound_draw_fbo == 0u && !ctx->cfg.alpha));
        if (scissor_covers_full_fb(ctx, fw, fh) && full_cmask) {
            (void)begin_fbo_pass(ctx, ctx->bound_draw_fbo, 1u << (uint32_t)drawbuffer, value, false, 1.0f, false, 0u);
        } else {
            (void)emit_masked_quad_clear(ctx, fw, fh, fsmp, 1u << (uint32_t)drawbuffer, value, false, 1.0f, false, 0u);
        }
        return;
    }
    if (buffer == GL_DEPTH) {
        if (drawbuffer != 0) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
        if (x3d_gles_check_fbo_status_internal(ctx, ctx->bound_draw_fbo, &fw, &fh, &fsmp) != GL_FRAMEBUFFER_COMPLETE) {
            x3d_gles_set_error(ctx, GL_INVALID_FRAMEBUFFER_OPERATION); return;
        }
        if (ctx->rasterizer_discard_enabled || !ctx->depth_writemask) return;
        float dv = value[0] < 0.0f ? 0.0f : (value[0] > 1.0f ? 1.0f : value[0]);
        if (scissor_covers_full_fb(ctx, fw, fh)) {
            (void)begin_fbo_pass(ctx, ctx->bound_draw_fbo, 0u, NULL, true, dv, false, 0u);
        } else {
            static const float zc[4] = {0};
            (void)emit_masked_quad_clear(ctx, fw, fh, fsmp, 0u, zc, true, dv, false, 0u);
        }
        return;
    }
    x3d_gles_set_error(ctx, GL_INVALID_ENUM);
}

void x3d_gl_clear_bufferiv(X3dGlContext *ctx, X3dGLenum buffer, X3dGLint drawbuffer, const X3dGLint *value)
{
    if (!ctx || ctx->context_lost) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    if (!value) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }

    uint32_t fw = 0u, fh = 0u, fsmp = 1u;
    if (buffer == GL_COLOR) {
        bool active = false;
        if (!check_clear_color_drawbuf_kind(ctx, drawbuffer, 1, &fw, &fh, &fsmp, &active)) return;
        if (!active || ctx->rasterizer_discard_enabled) return;
        float fv[4] = { (float)value[0], (float)value[1], (float)value[2], (float)value[3] };
        (void)begin_fbo_pass(ctx, ctx->bound_draw_fbo, 1u << (uint32_t)drawbuffer, fv, false, 1.0f, false, 0u);
        return;
    }
    if (buffer == GL_STENCIL) {
        if (drawbuffer != 0) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
        if (x3d_gles_check_fbo_status_internal(ctx, ctx->bound_draw_fbo, &fw, &fh, &fsmp) != GL_FRAMEBUFFER_COMPLETE) {
            x3d_gles_set_error(ctx, GL_INVALID_FRAMEBUFFER_OPERATION); return;
        }
        if (ctx->rasterizer_discard_enabled || (ctx->stencil_front_writemask & 0xFFu) == 0u) return;
        if (scissor_covers_full_fb(ctx, fw, fh) && (ctx->stencil_front_writemask & 0xFFu) == 0xFFu) {
            (void)begin_fbo_pass(ctx, ctx->bound_draw_fbo, 0u, NULL, false, 1.0f, true, (uint32_t)value[0]);
        } else {
            static const float zc[4] = {0};
            (void)emit_masked_quad_clear(ctx, fw, fh, fsmp, 0u, zc, false, 1.0f, true, (uint32_t)value[0]);
        }
        return;
    }
    x3d_gles_set_error(ctx, GL_INVALID_ENUM);
}

void x3d_gl_clear_bufferuiv(X3dGlContext *ctx, X3dGLenum buffer, X3dGLint drawbuffer, const X3dGLuint *value)
{
    if (!ctx || ctx->context_lost) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    if (!value) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
    if (buffer != GL_COLOR) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }

    uint32_t fw = 0u, fh = 0u, fsmp = 1u;
    bool active = false;
    if (!check_clear_color_drawbuf_kind(ctx, drawbuffer, 2, &fw, &fh, &fsmp, &active)) return;
    if (!active || ctx->rasterizer_discard_enabled) return;
    float fv[4] = { (float)value[0], (float)value[1], (float)value[2], (float)value[3] };
    (void)begin_fbo_pass(ctx, ctx->bound_draw_fbo, 1u << (uint32_t)drawbuffer, fv, false, 1.0f, false, 0u);
}

void x3d_gl_clear_bufferfi(X3dGlContext *ctx, X3dGLenum buffer, X3dGLint drawbuffer, float depth, X3dGLint stencil)
{
    if (!ctx || ctx->context_lost) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    if (buffer != GL_DEPTH_STENCIL) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }
    if (drawbuffer != 0) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }

    uint32_t fw = 0u, fh = 0u, fsmp = 1u;
    if (x3d_gles_check_fbo_status_internal(ctx, ctx->bound_draw_fbo, &fw, &fh, &fsmp) != GL_FRAMEBUFFER_COMPLETE) {
        x3d_gles_set_error(ctx, GL_INVALID_FRAMEBUFFER_OPERATION); return;
    }
    if (ctx->rasterizer_discard_enabled) return;
    bool do_d = ctx->depth_writemask;
    bool do_s = (ctx->stencil_front_writemask & 0xFFu) != 0u;
    if (!do_d && !do_s) return;
    float dv = depth < 0.0f ? 0.0f : (depth > 1.0f ? 1.0f : depth);
    if (scissor_covers_full_fb(ctx, fw, fh) && (!do_s || (ctx->stencil_front_writemask & 0xFFu) == 0xFFu)) {
        (void)begin_fbo_pass(ctx, ctx->bound_draw_fbo, 0u, NULL, do_d, dv, do_s, (uint32_t)stencil);
    } else {
        static const float zc[4] = {0};
        (void)emit_masked_quad_clear(ctx, fw, fh, fsmp, 0u, zc, do_d, dv, do_s, (uint32_t)stencil);
    }
}

void x3d_gl_blit_framebuffer(X3dGlContext *ctx, X3dGLint srcX0, X3dGLint srcY0, X3dGLint srcX1, X3dGLint srcY1,
                             X3dGLint dstX0, X3dGLint dstY0, X3dGLint dstX1, X3dGLint dstY1,
                             X3dGLbitfield mask, X3dGLenum filter)
{
    if (!ctx || ctx->context_lost) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    const X3dGLbitfield valid = GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT;
    if ((mask & ~valid) != 0u) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
    if (filter != GL_NEAREST && filter != GL_LINEAR) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }
    if (filter == GL_LINEAR && (mask & (GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT)) != 0u) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
    }

    uint32_t sw = 0u, sh = 0u, ssmp = 1u;
    uint32_t dw = 0u, dh = 0u, dsmp = 1u;
    if (x3d_gles_check_fbo_status_internal(ctx, ctx->bound_read_fbo, &sw, &sh, &ssmp) != GL_FRAMEBUFFER_COMPLETE ||
        x3d_gles_check_fbo_status_internal(ctx, ctx->bound_draw_fbo, &dw, &dh, &dsmp) != GL_FRAMEBUFFER_COMPLETE) {
        x3d_gles_set_error(ctx, GL_INVALID_FRAMEBUFFER_OPERATION); return;
    }
    /* WebGL 2 forbids blitting when read & draw framebuffers share buffers / are identical */
    if (ctx->bound_read_fbo == ctx->bound_draw_fbo) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
    }
    if (dsmp > 1u) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
    }
    if (ssmp > 1u) {
        int64_t sdx = (int64_t)srcX1 - srcX0, sdy = (int64_t)srcY1 - srcY0;
        int64_t ddx = (int64_t)dstX1 - dstX0, ddy = (int64_t)dstY1 - dstY0;
        if ((sdx < 0 ? -sdx : sdx) != (ddx < 0 ? -ddx : ddx) ||
            (sdy < 0 ? -sdy : sdy) != (ddy < 0 ? -ddy : ddy)) {
            x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
        }
    }
    if (mask == 0u) return;

    if (ctx->bound_read_fbo == 0u) x3d_gles_ensure_default_fb_cleared(ctx);
    if (ctx->bound_draw_fbo == 0u) x3d_gles_ensure_default_fb_cleared(ctx);
    x3d_gles_end_pass(ctx);
    if (x3d_gles_ensure_commands(ctx) != X3D_OK) return;

    if ((mask & GL_COLOR_BUFFER_BIT) && ctx->dev->ops->blit_texture) {
        X3dTexture *src_tex = NULL; uint32_t smip = 0u, sslice = 0u;
        if (ctx->bound_read_fbo == 0u) {
            if (ctx->default_read_buffer != GL_NONE) src_tex = ctx->default_color_tex;
        } else {
            const X3dGlesFramebuffer *rfb = x3d_gles_get_framebuffer(ctx, ctx->bound_read_fbo);
            if (rfb && rfb->read_buffer != GL_NONE) {
                uint32_t ai = rfb->read_buffer - GL_COLOR_ATTACHMENT0;
                if (ai < X3D_GLES_MAX_COLOR_ATT) {
                    (void)x3d_gles_resolve_fbo_attachment(ctx, &rfb->color[ai], &src_tex, NULL, NULL, NULL, NULL, &smip, &sslice, NULL);
                }
            }
        }
        if (src_tex) {
            int32_t rsy0 = (ctx->bound_read_fbo == 0u) ? ((int32_t)sh - srcY0) : srcY0;
            int32_t rsy1 = (ctx->bound_read_fbo == 0u) ? ((int32_t)sh - srcY1) : srcY1;
            int32_t rdy0 = (ctx->bound_draw_fbo == 0u) ? ((int32_t)dh - dstY0) : dstY0;
            int32_t rdy1 = (ctx->bound_draw_fbo == 0u) ? ((int32_t)dh - dstY1) : dstY1;
            X3dFilterMode rfilt = (filter == GL_LINEAR) ? X3D_FILTER_LINEAR : X3D_FILTER_NEAREST;

            if (ctx->bound_draw_fbo == 0u) {
                if (ctx->default_draw_buffer != GL_NONE && ctx->default_color_tex) {
                    (void)ctx->dev->ops->blit_texture(ctx->dev, src_tex, smip, sslice,
                                                      srcX0, rsy0, srcX1, rsy1,
                                                      ctx->default_color_tex, 0u, 0u,
                                                      dstX0, rdy0, dstX1, rdy1, rfilt);
                    ctx->default_fb_initialized = true;
                }
            } else {
                X3dGlesFramebuffer *dfb = x3d_gles_get_framebuffer(ctx, ctx->bound_draw_fbo);
                if (dfb) {
                    for (uint32_t i = 0u; i < dfb->draw_buffer_count && i < X3D_GLES_MAX_COLOR_ATT; ++i) {
                        if (dfb->draw_buffers[i] == GL_NONE || dfb->color[i].kind == X3D_FBO_ATT_NONE) continue;
                        X3dTexture *dt = NULL; uint32_t dmip = 0u, dslice = 0u;
                        if (x3d_gles_resolve_fbo_attachment(ctx, &dfb->color[i], &dt, NULL, NULL, NULL, NULL, &dmip, &dslice, NULL) && dt) {
                            (void)ctx->dev->ops->blit_texture(ctx->dev, src_tex, smip, sslice,
                                                              srcX0, rsy0, srcX1, rsy1,
                                                              dt, dmip, dslice,
                                                              dstX0, rdy0, dstX1, rdy1, rfilt);
                            if (dfb->color[i].kind == X3D_FBO_ATT_TEXTURE) {
                                X3dGlesTexture *gt = x3d_gles_get_texture(ctx, dfb->color[i].object_id);
                                if (gt) gt->gpu_modified = true;
                            }
                        }
                    }
                }
            }
        }
    }
}

/* ==========================================================================
 * Vertex Attribute Format Mapping, Promotion & Index Topology Conversion
 * ========================================================================== */

static uint32_t vertex_attrib_elem_bytes(const X3dGlesVertexAttribState *a)
{
    if (a->type == GL_INT_2_10_10_10_REV || a->type == GL_UNSIGNED_INT_2_10_10_10_REV) {
        return 4u;
    }
    uint32_t comp = 4u;
    switch (a->type) {
        case GL_BYTE: case GL_UNSIGNED_BYTE: comp = 1u; break;
        case GL_SHORT: case GL_UNSIGNED_SHORT:
        case GL_HALF_FLOAT: case GL_HALF_FLOAT_OES: comp = 2u; break;
        default: comp = 4u; break;
    }
    return (uint32_t)a->size * comp;
}

static bool try_map_direct_vert_fmt(const X3dGlesVertexAttribState *a, uint32_t eff_stride, X3dVertexFormat *out_fmt)
{
    if (((size_t)a->offset & 3u) != 0u || (eff_stride & 3u) != 0u) return false;
    if (a->is_integer) {
        switch (a->type) {
            case GL_BYTE:
                if (a->size == 4) { *out_fmt = X3D_VERT_FMT_SINT8X4; return true; }
                return false;
            case GL_UNSIGNED_BYTE:
                if (a->size == 4) { *out_fmt = X3D_VERT_FMT_UINT8X4; return true; }
                return false;
            case GL_SHORT:
                if (a->size == 2) { *out_fmt = X3D_VERT_FMT_SINT16X2; return true; }
                if (a->size == 4) { *out_fmt = X3D_VERT_FMT_SINT16X4; return true; }
                return false;
            case GL_UNSIGNED_SHORT:
                if (a->size == 2) { *out_fmt = X3D_VERT_FMT_UINT16X2; return true; }
                if (a->size == 4) { *out_fmt = X3D_VERT_FMT_UINT16X4; return true; }
                return false;
            case GL_INT:
                *out_fmt = (X3dVertexFormat)(X3D_VERT_FMT_SINT32 + (a->size - 1));
                return true;
            case GL_UNSIGNED_INT:
                *out_fmt = (X3dVertexFormat)(X3D_VERT_FMT_UINT32 + (a->size - 1));
                return true;
            default:
                return false;
        }
    }

    switch (a->type) {
        case GL_FLOAT:
            *out_fmt = (X3dVertexFormat)(X3D_VERT_FMT_FLOAT32 + (a->size - 1));
            return true;
        case GL_HALF_FLOAT:
        case GL_HALF_FLOAT_OES:
            if (a->size == 2) { *out_fmt = X3D_VERT_FMT_FLOAT16X2; return true; }
            if (a->size == 4) { *out_fmt = X3D_VERT_FMT_FLOAT16X4; return true; }
            return false;
        case GL_BYTE:
            if (a->normalized && a->size == 4) { *out_fmt = X3D_VERT_FMT_SNORM8X4; return true; }
            return false;
        case GL_UNSIGNED_BYTE:
            if (a->normalized && a->size == 4) { *out_fmt = X3D_VERT_FMT_UNORM8X4; return true; }
            return false;
        case GL_SHORT:
            if (a->normalized && a->size == 2) { *out_fmt = X3D_VERT_FMT_SNORM16X2; return true; }
            if (a->normalized && a->size == 4) { *out_fmt = X3D_VERT_FMT_SNORM16X4; return true; }
            return false;
        case GL_UNSIGNED_SHORT:
            if (a->normalized && a->size == 2) { *out_fmt = X3D_VERT_FMT_UNORM16X2; return true; }
            if (a->normalized && a->size == 4) { *out_fmt = X3D_VERT_FMT_UNORM16X4; return true; }
            return false;
        default:
            return false;
    }
}

static int32_t sign_ext_10(uint32_t v)
{
    return (v & 0x200u) ? (int32_t)(v | ~0x3FFu) : (int32_t)(v & 0x3FFu);
}

static int32_t sign_ext_2(uint32_t v)
{
    return (v & 0x2u) ? (int32_t)(v | ~0x3u) : (int32_t)(v & 0x3u);
}

static bool promote_attrib_to_ring(X3dGlContext *ctx, const X3dGlesVertexAttribState *a,
                                   const X3dGlesBuffer *vbo, uint32_t elem_count,
                                   uint64_t *out_ring_off, X3dVertexFormat *out_fmt)
{
    size_t dst_bytes = (size_t)elem_count * 16u;
    uint8_t *tmp = x3d_gles_scratch(ctx, dst_bytes ? dst_bytes : 16u);
    if (!tmp) return false;

    uint32_t ebytes = vertex_attrib_elem_bytes(a);
    uint32_t stride = (a->stride > 0) ? (uint32_t)a->stride : ebytes;

    for (uint32_t i = 0u; i < elem_count; ++i) {
        const uint8_t *sp = vbo->shadow + (size_t)a->offset + (size_t)i * stride;
        if (a->is_integer) {
            bool is_u = (a->type == GL_UNSIGNED_BYTE || a->type == GL_UNSIGNED_SHORT || a->type == GL_UNSIGNED_INT);
            if (is_u) {
                uint32_t uv[4] = {0u, 0u, 0u, 1u};
                for (int c = 0; c < a->size; ++c) {
                    if (a->type == GL_UNSIGNED_BYTE) uv[c] = sp[c];
                    else if (a->type == GL_UNSIGNED_SHORT) { uint16_t s; memcpy(&s, sp + c * 2, 2u); uv[c] = s; }
                    else { memcpy(&uv[c], sp + c * 4, 4u); }
                }
                memcpy(tmp + (size_t)i * 16u, uv, 16u);
                *out_fmt = X3D_VERT_FMT_UINT32X4;
            } else {
                int32_t iv[4] = {0, 0, 0, 1};
                for (int c = 0; c < a->size; ++c) {
                    if (a->type == GL_BYTE) iv[c] = (int8_t)sp[c];
                    else if (a->type == GL_SHORT) { int16_t s; memcpy(&s, sp + c * 2, 2u); iv[c] = s; }
                    else { memcpy(&iv[c], sp + c * 4, 4u); }
                }
                memcpy(tmp + (size_t)i * 16u, iv, 16u);
                *out_fmt = X3D_VERT_FMT_SINT32X4;
            }
        } else {
            float fv[4] = {0.0f, 0.0f, 0.0f, 1.0f};
            if (a->type == GL_INT_2_10_10_10_REV) {
                uint32_t p; memcpy(&p, sp, 4u);
                int32_t c0 = sign_ext_10(p & 0x3FFu);
                int32_t c1 = sign_ext_10((p >> 10u) & 0x3FFu);
                int32_t c2 = sign_ext_10((p >> 20u) & 0x3FFu);
                int32_t c3 = sign_ext_2((p >> 30u) & 0x3u);
                if (a->normalized) {
                    fv[0] = (2.0f * (float)c0 + 1.0f) / 1023.0f;
                    fv[1] = (2.0f * (float)c1 + 1.0f) / 1023.0f;
                    fv[2] = (2.0f * (float)c2 + 1.0f) / 1023.0f;
                    fv[3] = (2.0f * (float)c3 + 1.0f) / 3.0f;
                } else {
                    fv[0] = (float)c0; fv[1] = (float)c1; fv[2] = (float)c2; fv[3] = (float)c3;
                }
            } else if (a->type == GL_UNSIGNED_INT_2_10_10_10_REV) {
                uint32_t p; memcpy(&p, sp, 4u);
                uint32_t c0 = p & 0x3FFu, c1 = (p >> 10u) & 0x3FFu, c2 = (p >> 20u) & 0x3FFu, c3 = (p >> 30u) & 0x3u;
                if (a->normalized) {
                    fv[0] = (float)c0 / 1023.0f; fv[1] = (float)c1 / 1023.0f;
                    fv[2] = (float)c2 / 1023.0f; fv[3] = (float)c3 / 3.0f;
                } else {
                    fv[0] = (float)c0; fv[1] = (float)c1; fv[2] = (float)c2; fv[3] = (float)c3;
                }
            } else {
                for (int c = 0; c < a->size; ++c) {
                    switch (a->type) {
                        case GL_FLOAT: memcpy(&fv[c], sp + c * 4, 4u); break;
                        case GL_FIXED: { int32_t fx; memcpy(&fx, sp + c * 4, 4u); fv[c] = (float)fx / 65536.0f; break; }
                        case GL_HALF_FLOAT:
                        case GL_HALF_FLOAT_OES: { uint16_t h; memcpy(&h, sp + c * 2, 2u); fv[c] = x3d_f16_to_f32(h); break; }
                        case GL_BYTE: {
                            int8_t b = (int8_t)sp[c];
                            fv[c] = a->normalized ? (b <= -127 ? -1.0f : (float)b / 127.0f) : (float)b;
                            break;
                        }
                        case GL_UNSIGNED_BYTE:
                            fv[c] = a->normalized ? ((float)sp[c] / 255.0f) : (float)sp[c];
                            break;
                        case GL_SHORT: {
                            int16_t s; memcpy(&s, sp + c * 2, 2u);
                            fv[c] = a->normalized ? (s <= -32767 ? -1.0f : (float)s / 32767.0f) : (float)s;
                            break;
                        }
                        case GL_UNSIGNED_SHORT: {
                            uint16_t s; memcpy(&s, sp + c * 2, 2u);
                            fv[c] = a->normalized ? ((float)s / 65535.0f) : (float)s;
                            break;
                        }
                        case GL_INT: {
                            int32_t iv; memcpy(&iv, sp + c * 4, 4u);
                            fv[c] = a->normalized ? (float)((double)iv / 2147483647.0) : (float)iv;
                            break;
                        }
                        case GL_UNSIGNED_INT: {
                            uint32_t uv; memcpy(&uv, sp + c * 4, 4u);
                            fv[c] = a->normalized ? (float)((double)uv / 4294967295.0) : (float)uv;
                            break;
                        }
                        default: break;
                    }
                }
            }
            memcpy(tmp + (size_t)i * 16u, fv, 16u);
            *out_fmt = X3D_VERT_FMT_FLOAT32X4;
        }
    }

    if (elem_count == 0u) *out_fmt = a->is_integer ? X3D_VERT_FMT_SINT32X4 : X3D_VERT_FMT_FLOAT32X4;
    return ring_upload(ctx, &ctx->dyn_vbo_ring, &ctx->dyn_vbo_ring_cap, &ctx->dyn_vbo_ring_cursor,
                       262144u, tmp, dst_bytes, 16u, out_ring_off);
}

static uint32_t read_raw_index(const uint8_t *base, X3dGLenum type, uint32_t i, bool prim_restart, bool *out_restart)
{
    *out_restart = false;
    if (type == GL_UNSIGNED_BYTE) {
        uint32_t v = base[i];
        if (prim_restart && v == 0xFFu) *out_restart = true;
        return v;
    }
    if (type == GL_UNSIGNED_SHORT) {
        uint16_t v; memcpy(&v, base + (size_t)i * 2u, 2u);
        if (prim_restart && v == 0xFFFFu) *out_restart = true;
        return v;
    }
    uint32_t v; memcpy(&v, base + (size_t)i * 4u, 4u);
    if (prim_restart && v == 0xFFFFFFFFu) *out_restart = true;
    return v;
}

static bool convert_topology_or_indices(X3dGlContext *ctx, X3dGLenum mode, bool is_indexed,
                                        uint32_t first, uint32_t count,
                                        const uint8_t *src_idx_ptr, X3dGLenum idx_type,
                                        X3dTopology *out_topo, bool *out_use_dyn_ibo,
                                        uint64_t *out_ibo_off, X3dIndexFormat *out_ifmt,
                                        uint32_t *out_final_count)
{
    *out_use_dyn_ibo = false;
    *out_ibo_off = 0u;
    *out_ifmt = (idx_type == GL_UNSIGNED_INT) ? X3D_INDEX_UINT32 : X3D_INDEX_UINT16;
    *out_final_count = count;

    bool need_conv = (mode == GL_LINE_LOOP || mode == GL_TRIANGLE_FAN ||
                      (is_indexed && idx_type == GL_UNSIGNED_BYTE));
    switch (mode) {
        case GL_POINTS:         *out_topo = X3D_TOPO_POINT_LIST; break;
        case GL_LINES:          *out_topo = X3D_TOPO_LINE_LIST; break;
        case GL_LINE_STRIP:     *out_topo = X3D_TOPO_LINE_STRIP; break;
        case GL_LINE_LOOP:      *out_topo = X3D_TOPO_LINE_LIST; break;
        case GL_TRIANGLES:      *out_topo = X3D_TOPO_TRIANGLE_LIST; break;
        case GL_TRIANGLE_STRIP: *out_topo = X3D_TOPO_TRIANGLE_STRIP; break;
        case GL_TRIANGLE_FAN:   *out_topo = X3D_TOPO_TRIANGLE_LIST; break;
        default:                return false;
    }
    if (!need_conv) return true;

    if ((mode == GL_LINE_LOOP && count < 2u) || (mode == GL_TRIANGLE_FAN && count < 3u)) {
        *out_final_count = 0u;
        return true;
    }

    size_t max_out = count;
    if (mode == GL_LINE_LOOP) max_out = (size_t)count * 2u;
    else if (mode == GL_TRIANGLE_FAN) max_out = (size_t)(count - 2u) * 3u;

    uint32_t *tmp = (uint32_t *)x3d_gles_scratch(ctx, max_out * sizeof(uint32_t));
    if (!tmp) return false;

    bool prim_restart = is_indexed && ctx->cfg.is_webgl2;
    uint32_t out_n = 0u;

    if (mode == GL_LINE_LOOP) {
        uint32_t seg_start = 0u, prev = 0u, seg_len = 0u;
        for (uint32_t i = 0u; i < count; ++i) {
            bool rst = false;
            uint32_t idx = is_indexed ? read_raw_index(src_idx_ptr, idx_type, i, prim_restart, &rst) : (first + i);
            if (rst) {
                if (seg_len >= 2u) { tmp[out_n++] = prev; tmp[out_n++] = seg_start; }
                seg_len = 0u;
                continue;
            }
            if (seg_len == 0u) seg_start = idx;
            else { tmp[out_n++] = prev; tmp[out_n++] = idx; }
            prev = idx;
            seg_len++;
        }
        if (seg_len >= 2u) { tmp[out_n++] = prev; tmp[out_n++] = seg_start; }
    } else if (mode == GL_TRIANGLE_FAN) {
        uint32_t hub = 0u, prev = 0u, seg_len = 0u;
        for (uint32_t i = 0u; i < count; ++i) {
            bool rst = false;
            uint32_t idx = is_indexed ? read_raw_index(src_idx_ptr, idx_type, i, prim_restart, &rst) : (first + i);
            if (rst) { seg_len = 0u; continue; }
            if (seg_len == 0u) hub = idx;
            else if (seg_len >= 2u) {
                tmp[out_n++] = hub;
                tmp[out_n++] = prev;
                tmp[out_n++] = idx;
            }
            prev = idx;
            seg_len++;
        }
    } else {
        /* GL_UNSIGNED_BYTE -> uint16/uint32 promotion */
        for (uint32_t i = 0u; i < count; ++i) {
            bool rst = false;
            uint32_t idx = read_raw_index(src_idx_ptr, GL_UNSIGNED_BYTE, i, prim_restart, &rst);
            tmp[out_n++] = rst ? 0xFFFFFFFFu : idx;
        }
    }

    *out_final_count = out_n;
    if (out_n == 0u) return true;
    *out_ifmt = X3D_INDEX_UINT32;
    *out_use_dyn_ibo = true;
    return ring_upload(ctx, &ctx->dyn_ibo_ring, &ctx->dyn_ibo_ring_cap, &ctx->dyn_ibo_ring_cursor,
                       262144u, tmp, (size_t)out_n * sizeof(uint32_t), 16u, out_ibo_off);
}

/* ==========================================================================
 * Resource Bindings, FBO Feedback-Loop Guard & Transform Feedback Capture
 * ========================================================================== */

static void fill_rhi_sampler_desc(const X3dGlContext *ctx, const X3dGlesSamplerParams *sp,
                                  bool complete_mips, X3dSamplerDesc *out)
{
    memset(out, 0, sizeof(*out));
    out->address_u = map_gl_wrap(sp->wrap_s);
    out->address_v = map_gl_wrap(sp->wrap_t);
    out->address_w = map_gl_wrap(sp->wrap_r);
    out->mag_filter = (sp->mag_filter == GL_LINEAR) ? X3D_FILTER_LINEAR : X3D_FILTER_NEAREST;

    switch (sp->min_filter) {
        case GL_LINEAR:
            out->min_filter = X3D_FILTER_LINEAR;
            out->use_mipmaps = false;
            break;
        case GL_NEAREST_MIPMAP_NEAREST:
            out->min_filter = X3D_FILTER_NEAREST;
            out->mipmap_filter = X3D_FILTER_NEAREST;
            out->use_mipmaps = complete_mips;
            break;
        case GL_LINEAR_MIPMAP_NEAREST:
            out->min_filter = X3D_FILTER_LINEAR;
            out->mipmap_filter = X3D_FILTER_NEAREST;
            out->use_mipmaps = complete_mips;
            break;
        case GL_NEAREST_MIPMAP_LINEAR:
            out->min_filter = X3D_FILTER_NEAREST;
            out->mipmap_filter = X3D_FILTER_LINEAR;
            out->use_mipmaps = complete_mips;
            break;
        case GL_LINEAR_MIPMAP_LINEAR:
            out->min_filter = X3D_FILTER_LINEAR;
            out->mipmap_filter = X3D_FILTER_LINEAR;
            out->use_mipmaps = complete_mips;
            break;
        case GL_NEAREST:
        default:
            out->min_filter = X3D_FILTER_NEAREST;
            out->use_mipmaps = false;
            break;
    }
    out->lod_min_clamp = ctx->cfg.is_webgl2 ? (sp->min_lod > 0.0f ? sp->min_lod : 0.0f) : 0.0f;
    out->lod_max_clamp = ctx->cfg.is_webgl2 ? (sp->max_lod > 0.0f ? sp->max_lod : 1000.0f) : 1000.0f;
    out->compare_enable = (ctx->cfg.is_webgl2 && sp->compare_mode == GL_COMPARE_REF_TO_TEXTURE);
    out->compare = map_gl_cmp(sp->compare_func);
    out->max_anisotropy = sp->max_anisotropy >= 1.0f ? (uint16_t)sp->max_anisotropy : 1u;
}

static bool fbo_attaches_tex_mip(const X3dGlContext *ctx, const X3dGlesFramebuffer *fb,
                                 X3dGLuint tex_id, uint32_t base_mip, uint32_t max_mip)
{
    if (!fb || tex_id == 0u) return false;
    for (uint32_t i = 0u; i < X3D_GLES_MAX_COLOR_ATT; ++i) {
        if (fb->color[i].kind == X3D_FBO_ATT_TEXTURE && fb->color[i].object_id == tex_id) {
            if (!ctx->cfg.is_webgl2) return true;
            uint32_t m = (uint32_t)(fb->color[i].mip_level >= 0 ? fb->color[i].mip_level : 0);
            if (m >= base_mip && m <= max_mip) return true;
        }
    }
    if (fb->depth.kind == X3D_FBO_ATT_TEXTURE && fb->depth.object_id == tex_id) {
        if (!ctx->cfg.is_webgl2) return true;
        uint32_t m = (uint32_t)(fb->depth.mip_level >= 0 ? fb->depth.mip_level : 0);
        if (m >= base_mip && m <= max_mip) return true;
    }
    if (fb->stencil.kind == X3D_FBO_ATT_TEXTURE && fb->stencil.object_id == tex_id) {
        if (!ctx->cfg.is_webgl2) return true;
        uint32_t m = (uint32_t)(fb->stencil.mip_level >= 0 ? fb->stencil.mip_level : 0);
        if (m >= base_mip && m <= max_mip) return true;
    }
    return false;
}

static bool prepare_program_resources(X3dGlContext *ctx, const X3dGlesProgram *p,
                                      X3dBufferBinding *ubo_out, uint32_t *out_ubo_count,
                                      X3dTextureBinding *tex_out, uint32_t *out_tex_count)
{
    *out_ubo_count = 0u;
    *out_tex_count = 0u;

    /* 1. Uniform Buffer Objects */
    for (uint32_t b = 0u; b < p->block_count && *out_ubo_count < X3D_MAX_BIND_BUFFERS; ++b) {
        const X3dGlesUniformBlock *ub = &p->blocks[b];
        if (ub->binding_point >= X3D_GLES_MAX_UBO_BINDINGS) {
            x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return false;
        }
        const X3dGlesIndexedBufBinding *ib = &ctx->ubo_bindings[ub->binding_point];
        X3dGlesBuffer *gbuf = x3d_gles_get_buffer(ctx, ib->buffer);
        if (!gbuf || !gbuf->rhi_buf) {
            x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return false;
        }
        uint64_t avail = ib->is_range ? ib->size : (gbuf->size > ib->offset ? gbuf->size - ib->offset : 0u);
        if (ib->offset > gbuf->size || (ib->is_range && ib->size > gbuf->size - ib->offset) ||
            avail < (uint64_t)ub->byte_size) {
            x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return false;
        }
        /* Active XFB buffer cannot simultaneously be read as a UBO */
        const X3dGlesTransformFeedback *xfb = x3d_gles_current_xfb(ctx);
        if (xfb->active) {
            for (uint32_t x = 0u; x < X3D_GLES_MAX_XFB_BINDINGS; ++x) {
                if (xfb->bindings[x].buffer == ib->buffer) {
                    x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return false;
                }
            }
        }
        gbuf->last_used_epoch = ctx->cmd_epoch;
        X3dBufferBinding *dst = &ubo_out[(*out_ubo_count)++];
        memset(dst, 0, sizeof(*dst));
        dst->group = ub->shader_group;
        dst->binding = ub->shader_binding;
        dst->buffer = gbuf->rhi_buf;
        dst->offset = ib->offset;
        dst->size = avail;
        dst->is_storage = false;
        dst->read_only = true;
    }

    /* 2. Textures, Samplers & FBO Feedback-Loop Check */
    const X3dGlesFramebuffer *dfb = (ctx->bound_draw_fbo != 0u)
                                        ? x3d_gles_get_framebuffer(ctx, ctx->bound_draw_fbo) : NULL;
    uint8_t unit_seen_kind[X3D_GLES_MAX_TEX_UNITS];
    memset(unit_seen_kind, 0, sizeof(unit_seen_kind));

    for (uint32_t i = 0u; i < p->uniform_count; ++i) {
        const X3dGlesProgramUniform *u = &p->uniforms[i];
        if (u->vs_tex_slot < 0 && u->fs_tex_slot < 0) continue;

        uint8_t sk = 1u; /* 1=2D, 2=Cube, 3=3D, 4=2DArray */
        if (u->gl_type == GL_SAMPLER_CUBE || u->gl_type == GL_SAMPLER_CUBE_SHADOW ||
            u->gl_type == GL_INT_SAMPLER_CUBE || u->gl_type == GL_UNSIGNED_INT_SAMPLER_CUBE) sk = 2u;
        else if (u->gl_type == GL_SAMPLER_3D || u->gl_type == GL_INT_SAMPLER_3D ||
                 u->gl_type == GL_UNSIGNED_INT_SAMPLER_3D) sk = 3u;
        else if (u->gl_type == GL_SAMPLER_2D_ARRAY || u->gl_type == GL_SAMPLER_2D_ARRAY_SHADOW ||
                 u->gl_type == GL_INT_SAMPLER_2D_ARRAY || u->gl_type == GL_UNSIGNED_INT_SAMPLER_2D_ARRAY) sk = 4u;

        for (uint32_t e = 0u; e < u->array_size; ++e) {
            int32_t unit_idx = 0;
            if (p->cpu_uniform_buf) {
                memcpy(&unit_idx, p->cpu_uniform_buf + u->cpu_offset + e * 4u, 4u);
            }
            if (unit_idx < 0 || (uint32_t)unit_idx >= X3D_GLES_MAX_TEX_UNITS) {
                x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return false;
            }
            if (unit_seen_kind[unit_idx] != 0u && unit_seen_kind[unit_idx] != sk) {
                /* Two active samplers of incompatible targets bound to the same texture unit */
                x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return false;
            }
            unit_seen_kind[unit_idx] = sk;

            const X3dGlesTexUnit *tu = &ctx->tex_units[unit_idx];
            X3dGLuint tid = (sk == 1u) ? tu->tex_2d : (sk == 2u ? tu->tex_cube : (sk == 3u ? tu->tex_3d : tu->tex_2d_array));
            X3dGlesTexture *gt = x3d_gles_get_texture(ctx, tid);
            const X3dGlesSamplerParams *sp = NULL;
            if (ctx->cfg.is_webgl2 && tu->sampler != 0u && tu->sampler < ctx->sampler_cap && ctx->samplers[tu->sampler].alive) {
                sp = &ctx->samplers[tu->sampler].params;
            } else if (gt) {
                sp = &gt->params;
            }

            uint32_t max_mip = 0u;
            bool complete = (gt && sp) ? x3d_gles_texture_is_complete(ctx, gt, sp, &max_mip) : false;
            uint32_t base_mip = (gt && ctx->cfg.is_webgl2 && gt->params.base_level > 0) ? (uint32_t)gt->params.base_level : 0u;
            if (dfb && tid != 0u && fbo_attaches_tex_mip(ctx, dfb, tid, base_mip, complete ? max_mip : base_mip)) {
                x3d_gles_set_error(ctx, GL_INVALID_OPERATION);
                return false;
            }

            X3dTexture *rtex = ctx->dummy_tex_2d;
            if (sk == 2u && ctx->dummy_tex_cube) rtex = ctx->dummy_tex_cube;
            else if (sk == 3u && ctx->dummy_tex_3d) rtex = ctx->dummy_tex_3d;
            else if (sk == 4u && ctx->dummy_tex_2d_array) rtex = ctx->dummy_tex_2d_array;

            X3dSamplerDesc sdesc;
            if (complete && gt && gt->rhi_tex) {
                rtex = gt->rhi_tex;
                gt->last_used_epoch = ctx->cmd_epoch;
                fill_rhi_sampler_desc(ctx, sp, max_mip > base_mip, &sdesc);
            } else {
                memset(&sdesc, 0, sizeof(sdesc));
                sdesc.max_anisotropy = 1u;
            }
            X3dSampler *rsmp = x3d_gles_get_rhi_sampler(ctx, &sdesc);

            int32_t slots[2] = {
                (u->vs_tex_slot >= 0) ? (u->vs_tex_slot + (int32_t)e) : -1,
                (u->fs_tex_slot >= 0 && u->fs_tex_slot != u->vs_tex_slot) ? (u->fs_tex_slot + (int32_t)e) : -1
            };
            for (int s = 0; s < 2; ++s) {
                if (slots[s] < 0 || *out_tex_count >= X3D_MAX_BIND_TEXTURES) continue;
                X3dTextureBinding *tb = &tex_out[(*out_tex_count)++];
                memset(tb, 0, sizeof(*tb));
                tb->texture_slot = (uint32_t)slots[s];
                tb->sampler_slot = (uint32_t)slots[s];
                tb->group = u->group;
                tb->texture_binding = u->binding + e;
                tb->sampler_binding = u->binding + e;
                tb->texture = rtex;
                tb->base_mip = complete ? base_mip : 0u;
                tb->mip_count = complete ? (max_mip - base_mip + 1u) : 1u;
                tb->sampler = rsmp;
            }
        }
    }
    return true;
}

static bool prepare_xfb_capture(X3dGlContext *ctx, const X3dGlesProgram *p, X3dGLenum mode,
                                bool is_indexed, uint32_t count, uint32_t instance_count,
                                X3dResourceBindings *rb, uint64_t *out_byte_advance, uint64_t *out_prims)
{
    *out_byte_advance = 0u;
    *out_prims = 0u;
    if (!ctx->cfg.is_webgl2) return true;
    X3dGlesTransformFeedback *xfb = x3d_gles_current_xfb(ctx);
    if (!xfb->active || xfb->paused) return true;

    if (is_indexed || p->linked_xfb_count == 0u) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return false;
    }
    uint64_t prims_per_inst = 0u;
    uint64_t verts_per_prim = 1u;
    if (xfb->primitive_mode == GL_POINTS) {
        if (mode != GL_POINTS) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return false; }
        prims_per_inst = count;
        verts_per_prim = 1u;
    } else if (xfb->primitive_mode == GL_LINES) {
        verts_per_prim = 2u;
        if (mode == GL_LINES) prims_per_inst = count / 2u;
        else if (mode == GL_LINE_STRIP) prims_per_inst = count >= 2u ? (count - 1u) : 0u;
        else if (mode == GL_LINE_LOOP)  prims_per_inst = count >= 2u ? count : 0u;
        else { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return false; }
    } else if (xfb->primitive_mode == GL_TRIANGLES) {
        verts_per_prim = 3u;
        if (mode == GL_TRIANGLES) prims_per_inst = count / 3u;
        else if (mode == GL_TRIANGLE_STRIP || mode == GL_TRIANGLE_FAN) prims_per_inst = count >= 3u ? (count - 2u) : 0u;
        else { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return false; }
    } else {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return false;
    }

    uint64_t total_prims = prims_per_inst * (uint64_t)instance_count;
    uint64_t total_verts = total_prims * verts_per_prim;
    uint32_t req_bufs = (p->linked_xfb_mode == GL_SEPARATE_ATTRIBS) ? p->linked_xfb_count : 1u;

    for (uint32_t i = 0u; i < req_bufs; ++i) {
        const X3dGlesIndexedBufBinding *ib = &xfb->bindings[i];
        X3dGlesBuffer *xb = x3d_gles_get_buffer(ctx, ib->buffer);
        if (!xb || !xb->rhi_buf) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return false; }
        uint64_t cap = ib->is_range ? ib->size : (xb->size > ib->offset ? xb->size - ib->offset : 0u);
        if (ib->offset > xb->size || (ib->is_range && ib->size > xb->size - ib->offset)) {
            x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return false;
        }
        uint32_t stride = (p->linked_xfb_mode == GL_SEPARATE_ATTRIBS) ? p->linked_xfb[i].byte_size : p->linked_xfb_stride;
        uint64_t cursor = (p->linked_xfb_mode == GL_SEPARATE_ATTRIBS && p->linked_xfb_stride > 0u)
                              ? (xfb->write_byte_cursor / p->linked_xfb_stride) * stride
                              : xfb->write_byte_cursor;
        uint64_t needed = total_verts * (uint64_t)stride;
        if (cursor > cap || needed > cap - cursor) {
            x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return false;
        }
        xb->last_used_epoch = ctx->cmd_epoch;
        if (i == 0u) {
            rb->xfb_buffer = xb->rhi_buf;
            rb->xfb_offset = ib->offset + cursor;
            rb->xfb_size = cap - cursor;
        }
    }

    *out_byte_advance = total_verts * (uint64_t)p->linked_xfb_stride;
    *out_prims = total_prims;
    return true;
}

/* ==========================================================================
 * Unified WebGL 1.0 & 2.0 Draw Execution Engine
 * ========================================================================== */

static void execute_draw(X3dGlContext *ctx, X3dGLenum mode, bool is_indexed,
                         X3dGLint first, X3dGLsizei count,
                         X3dGLenum idx_type, X3dGLintptr idx_offset, X3dGLsizei instance_count)
{
    if (!ctx || ctx->context_lost) return;
    if (mode > GL_TRIANGLE_FAN) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM); return;
    }
    if (count < 0 || instance_count < 0 || (!is_indexed && first < 0) || (is_indexed && idx_offset < 0)) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE); return;
    }

    size_t idx_elem_sz = 0u;
    if (is_indexed) {
        if (idx_type == GL_UNSIGNED_BYTE) idx_elem_sz = 1u;
        else if (idx_type == GL_UNSIGNED_SHORT) idx_elem_sz = 2u;
        else if (idx_type == GL_UNSIGNED_INT) idx_elem_sz = 4u;
        else { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }
        if (((size_t)idx_offset % idx_elem_sz) != 0u) {
            x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
        }
    }

    uint32_t fb_w = 0u, fb_h = 0u, fb_smp = 1u;
    if (x3d_gles_check_fbo_status_internal(ctx, ctx->bound_draw_fbo, &fb_w, &fb_h, &fb_smp) != GL_FRAMEBUFFER_COMPLETE) {
        x3d_gles_set_error(ctx, GL_INVALID_FRAMEBUFFER_OPERATION); return;
    }

    X3dGlesProgram *p = x3d_gles_get_program(ctx, ctx->current_program);
    if (!p || !p->link_status || !p->vs_stage || !p->fs_stage) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
    }

    X3dGlesVao *vao = x3d_gles_current_vao(ctx);
    const X3dGlesTransformFeedback *xfb = x3d_gles_current_xfb(ctx);

    /* WebGL requires EVERY enabled vertex attribute array to have a bound buffer (even if count == 0) */
    for (uint32_t i = 0u; i < X3D_GLES_MAX_VERTEX_ATTRIBS; ++i) {
        if (!vao->attribs[i].enabled) continue;
        if (!x3d_gles_get_buffer(ctx, vao->attribs[i].buffer)) {
            x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
        }
        if (ctx->cfg.is_webgl2 && xfb->active) {
            for (uint32_t x = 0u; x < X3D_GLES_MAX_XFB_BINDINGS; ++x) {
                if (xfb->bindings[x].buffer == vao->attribs[i].buffer) {
                    x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
                }
            }
        }
    }

    X3dGlesBuffer *ibo = NULL;
    uint32_t max_vert_idx = 0u;
    bool has_verts = (count > 0 && instance_count > 0);
    if (is_indexed) {
        ibo = x3d_gles_get_buffer(ctx, vao->element_array_buffer);
        if (!ibo || !ibo->rhi_buf) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
        if ((size_t)idx_offset > ibo->size || (size_t)count > (ibo->size - (size_t)idx_offset) / idx_elem_sz) {
            x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
        }
        if (has_verts) {
            bool any_non_rst = false;
            if (!x3d_gles_buffer_max_index(ctx, ibo, (size_t)idx_offset, (size_t)count, idx_type,
                                           &max_vert_idx, &any_non_rst)) {
                x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
            }
            if (!any_non_rst) has_verts = false;
        }
    } else if (has_verts) {
        uint64_t end_v = (uint64_t)(uint32_t)first + (uint64_t)(uint32_t)count;
        if (end_v > 0xFFFFFFFFULL) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
        max_vert_idx = (uint32_t)(end_v - 1ULL);
    }

    /* WebGL OOB Vertex Attribute Buffer Range Validation */
    if (has_verts) {
        for (uint32_t i = 0u; i < X3D_GLES_MAX_VERTEX_ATTRIBS; ++i) {
            const X3dGlesVertexAttribState *a = &vao->attribs[i];
            if (!a->enabled) continue;
            const X3dGlesBuffer *vb = x3d_gles_get_buffer(ctx, a->buffer);
            uint32_t ebytes = vertex_attrib_elem_bytes(a);
            uint64_t stride = (a->stride > 0) ? (uint64_t)a->stride : (uint64_t)ebytes;
            uint64_t max_el = (a->divisor == 0u)
                                  ? (uint64_t)max_vert_idx
                                  : (((uint64_t)(uint32_t)instance_count - 1ULL) / (uint64_t)a->divisor);
            if (max_el > (UINT64_MAX - (uint64_t)a->offset - ebytes) / (stride ? stride : 1ULL)) {
                x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
            }
            uint64_t req = (uint64_t)a->offset + max_el * stride + ebytes;
            if (req > vb->size) {
                x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
            }
        }
    }

    X3dBufferBinding ubo_binds[X3D_MAX_BIND_BUFFERS];
    uint32_t ubo_count = 0u;
    X3dTextureBinding tex_binds[X3D_MAX_BIND_TEXTURES];
    uint32_t tex_count = 0u;
    if (!prepare_program_resources(ctx, p, ubo_binds, &ubo_count, tex_binds, &tex_count)) {
        return;
    }

    X3dResourceBindings res;
    memset(&res, 0, sizeof(res));
    res.inline_uniform_data = p->inline_uniform_bytes ? p->inline_uniform_buf : NULL;
    res.inline_uniform_bytes = (uint32_t)p->inline_uniform_bytes;
    res.buffer_count = ubo_count;
    res.buffers = ubo_count ? ubo_binds : NULL;
    res.texture_count = tex_count;
    res.textures = tex_count ? tex_binds : NULL;

    uint64_t xfb_byte_adv = 0u, xfb_prims = 0u;
    if (!prepare_xfb_capture(ctx, p, mode, is_indexed, (uint32_t)count, (uint32_t)instance_count,
                             &res, &xfb_byte_adv, &xfb_prims)) {
        return;
    }

    if (count == 0 || instance_count == 0 || !has_verts) return;

    /* Prepare Vertex Buffers, Constant Generic Attributes & Topology/Index Promotion */
    X3dGlesPsoKey key;
    memset(&key, 0, sizeof(key));
    X3dBuffer *vb_handles[X3D_MAX_VERTEX_BUFFERS];
    uint64_t vb_offsets[X3D_MAX_VERTEX_BUFFERS];
    uint32_t vb_count = 0u;
    int32_t const_vb_slot = -1;

    for (uint32_t ai = 0u; ai < p->attrib_count && key.vertex_attr_count < X3D_MAX_VERTEX_ATTRIBS; ++ai) {
        int32_t base_loc = p->attribs[ai].location;
        if (base_loc < 0) continue;

        uint32_t mat_cols = 1u;
        switch (p->attribs[ai].refl_type) {
            case X3D_REFL_MAT2: case X3D_REFL_MAT2X3: case X3D_REFL_MAT2X4: mat_cols = 2u; break;
            case X3D_REFL_MAT3: case X3D_REFL_MAT3X2: case X3D_REFL_MAT3X4: mat_cols = 3u; break;
            case X3D_REFL_MAT4: case X3D_REFL_MAT4X2: case X3D_REFL_MAT4X3: mat_cols = 4u; break;
            default: mat_cols = 1u; break;
        }
        uint32_t total_slots = mat_cols * (p->attribs[ai].array_size ? p->attribs[ai].array_size : 1u);

        for (uint32_t sub = 0u; sub < total_slots && key.vertex_attr_count < X3D_MAX_VERTEX_ATTRIBS; ++sub) {
            int32_t loc = base_loc + (int32_t)sub;
            if (loc < 0 || loc >= X3D_GLES_MAX_VERTEX_ATTRIBS) continue;
            const X3dGlesVertexAttribState *a = &vao->attribs[loc];

            if (!a->enabled) {
                if (const_vb_slot < 0) {
                    if (vb_count >= X3D_MAX_VERTEX_BUFFERS) { x3d_gles_set_error(ctx, GL_OUT_OF_MEMORY); return; }
                    if (ctx->const_attrib_dirty || !ctx->const_attrib_ring) {
                        uint8_t cbytes[X3D_GLES_MAX_VERTEX_ATTRIBS * 16u];
                        for (uint32_t g = 0u; g < X3D_GLES_MAX_VERTEX_ATTRIBS; ++g) {
                            memcpy(cbytes + g * 16u, ctx->generic_attribs[g].v.u, 16u);
                        }
                        if (!ring_upload(ctx, &ctx->const_attrib_ring, &ctx->const_attrib_ring_cap,
                                         &ctx->const_attrib_ring_cursor, 65536u, cbytes, sizeof(cbytes),
                                         256u, &ctx->const_attrib_base_off)) {
                            x3d_gles_set_error(ctx, GL_OUT_OF_MEMORY); return;
                        }
                        ctx->const_attrib_dirty = false;
                    }
                    const_vb_slot = (int32_t)vb_count++;
                    vb_handles[const_vb_slot] = ctx->const_attrib_ring;
                    vb_offsets[const_vb_slot] = ctx->const_attrib_base_off;
                    key.vertex_buffers[const_vb_slot].array_stride = 256u;
                    key.vertex_buffers[const_vb_slot].step_per_instance = true;
                    key.vertex_buffers[const_vb_slot].instance_step_rate = 0u;
                }
                X3dVertexAttr *va = &key.vertex_attrs[key.vertex_attr_count++];
                va->shader_location = (uint32_t)loc;
                va->buffer_slot = (uint32_t)const_vb_slot;
                va->offset = (uint32_t)loc * 16u;
                uint8_t gk = ctx->generic_attribs[loc].kind;
                va->format = (gk == 1u) ? X3D_VERT_FMT_SINT32X4 : ((gk == 2u) ? X3D_VERT_FMT_UINT32X4 : X3D_VERT_FMT_FLOAT32X4);
                continue;
            }

            X3dGlesBuffer *vbo = x3d_gles_get_buffer(ctx, a->buffer);
            vbo->last_used_epoch = ctx->cmd_epoch;
            uint32_t ebytes = vertex_attrib_elem_bytes(a);
            uint32_t eff_stride = (a->stride > 0) ? (uint32_t)a->stride : ebytes;
            X3dVertexFormat vfmt = X3D_VERT_FMT_FLOAT32X4;
            bool step_inst = (a->divisor > 0u);
            uint32_t step_rate = step_inst ? a->divisor : 1u;

            if (try_map_direct_vert_fmt(a, eff_stride, &vfmt)) {
                /* Share one VBO binding slot among interleaved/matrix attributes from the same buffer + stride + divisor */
                int32_t reuse_slot = -1;
                for (uint32_t s = 0u; s < vb_count; ++s) {
                    if ((int32_t)s == const_vb_slot) continue;
                    if (vb_handles[s] == vbo->rhi_buf &&
                        key.vertex_buffers[s].array_stride == eff_stride &&
                        key.vertex_buffers[s].step_per_instance == step_inst &&
                        key.vertex_buffers[s].instance_step_rate == step_rate &&
                        (uint64_t)a->offset >= vb_offsets[s] &&
                        (uint64_t)a->offset - vb_offsets[s] <= 2048u) {
                        reuse_slot = (int32_t)s;
                        break;
                    }
                }
                uint32_t slot;
                uint32_t rel_off = 0u;
                if (reuse_slot >= 0) {
                    slot = (uint32_t)reuse_slot;
                    rel_off = (uint32_t)((uint64_t)a->offset - vb_offsets[slot]);
                } else {
                    if (vb_count >= X3D_MAX_VERTEX_BUFFERS) { x3d_gles_set_error(ctx, GL_OUT_OF_MEMORY); return; }
                    slot = vb_count++;
                    vb_handles[slot] = vbo->rhi_buf;
                    vb_offsets[slot] = (uint64_t)a->offset;
                    key.vertex_buffers[slot].array_stride = eff_stride;
                    key.vertex_buffers[slot].step_per_instance = step_inst;
                    key.vertex_buffers[slot].instance_step_rate = step_rate;
                }
                X3dVertexAttr *va = &key.vertex_attrs[key.vertex_attr_count++];
                va->shader_location = (uint32_t)loc;
                va->buffer_slot = slot;
                va->offset = rel_off;
                va->format = vfmt;
            } else {
                if (vb_count >= X3D_MAX_VERTEX_BUFFERS) { x3d_gles_set_error(ctx, GL_OUT_OF_MEMORY); return; }
                uint32_t nelems = (a->divisor == 0u)
                                      ? (max_vert_idx + 1u)
                                      : ((((uint32_t)instance_count - 1u) / a->divisor) + 1u);
                uint64_t roff = 0u;
                if (!promote_attrib_to_ring(ctx, a, vbo, nelems, &roff, &vfmt)) {
                    x3d_gles_set_error(ctx, GL_OUT_OF_MEMORY); return;
                }
                uint32_t slot = vb_count++;
                vb_handles[slot] = ctx->dyn_vbo_ring;
                vb_offsets[slot] = roff;
                key.vertex_buffers[slot].array_stride = 16u;
                key.vertex_buffers[slot].step_per_instance = step_inst;
                key.vertex_buffers[slot].instance_step_rate = step_rate;

                X3dVertexAttr *va = &key.vertex_attrs[key.vertex_attr_count++];
                va->shader_location = (uint32_t)loc;
                va->buffer_slot = slot;
                va->offset = 0u;
                va->format = vfmt;
            }
        }
    }
    key.vertex_buffer_count = (uint8_t)vb_count;

    X3dTopology topo = X3D_TOPO_TRIANGLE_LIST;
    bool use_dyn_ibo = false;
    uint64_t dyn_ibo_off = 0u;
    X3dIndexFormat ifmt = X3D_INDEX_UINT16;
    uint32_t final_count = (uint32_t)count;
    const uint8_t *src_idx_ptr = (is_indexed && ibo) ? (ibo->shadow + (size_t)idx_offset) : NULL;
    if (!convert_topology_or_indices(ctx, mode, is_indexed, (uint32_t)(is_indexed ? 0 : first), (uint32_t)count,
                                     src_idx_ptr, idx_type, &topo, &use_dyn_ibo, &dyn_ibo_off, &ifmt, &final_count)) {
        x3d_gles_set_error(ctx, GL_OUT_OF_MEMORY); return;
    }
    if (final_count == 0u) return;

    /* Ensure Render Pass is Open on bound_draw_fbo */
    if (!ctx->pass_open || ctx->pass_fbo != ctx->bound_draw_fbo) {
        if (begin_fbo_pass(ctx, ctx->bound_draw_fbo, 0u, NULL, false, 1.0f, false, 0u) != X3D_OK) {
            x3d_gles_set_error(ctx, GL_OUT_OF_MEMORY); return;
        }
    }

    bool discard = (ctx->cfg.is_webgl2 && ctx->rasterizer_discard_enabled) ||
                   (ctx->cull_face_enabled && ctx->cull_face_mode == GL_FRONT_AND_BACK &&
                    (topo == X3D_TOPO_TRIANGLE_LIST || topo == X3D_TOPO_TRIANGLE_STRIP));

    X3dTextureFormat cfmts[X3D_MAX_COLOR_ATTACHMENTS];
    uint32_t ccount = 0u;
    X3dTextureFormat dsfmt = X3D_FMT_UNDEFINED;
    inspect_draw_fbo_targets(ctx, ctx->bound_draw_fbo, cfmts, &ccount, &dsfmt);

    bool user_fbo = (ctx->bound_draw_fbo != 0u);
    X3dGlesCompiledStage *active_vs = user_fbo ? x3d_gles_get_program_yflip_vs(ctx, p) : p->vs_stage;
    if (!active_vs) active_vs = p->vs_stage;

    key.vs_serial = active_vs->serial;
    key.fs_serial = p->fs_stage->serial;
    key.topology = (uint8_t)topo;
    if (ctx->cull_face_enabled && ctx->cull_face_mode != GL_FRONT_AND_BACK) {
        key.cull_mode = (uint8_t)(ctx->cull_face_mode == GL_FRONT ? X3D_CULL_FRONT : X3D_CULL_BACK);
    } else {
        key.cull_mode = (uint8_t)X3D_CULL_NONE;
    }
    {
        bool ccw = (ctx->front_face_mode != GL_CW);
        if (user_fbo) ccw = !ccw;
        key.front_face = (uint8_t)(ccw ? X3D_FRONT_CCW : X3D_FRONT_CW);
    }
    key.sample_count = (uint8_t)(fb_smp ? fb_smp : 1u);
    key.depth_stencil_format = (uint8_t)dsfmt;
    if (ctx->polygon_offset_fill_enabled && (topo == X3D_TOPO_TRIANGLE_LIST || topo == X3D_TOPO_TRIANGLE_STRIP)) {
        key.flags |= 1u;
        key.depth_bias_constant = ctx->polygon_offset_units;
        key.depth_bias_slope = ctx->polygon_offset_factor;
    }
    if (!discard && ctx->depth_test_enabled && dsfmt != X3D_FMT_UNDEFINED) {
        key.flags |= 2u;
        if (ctx->depth_writemask) key.flags |= 4u;
        key.depth_compare = (uint8_t)map_gl_cmp(ctx->depth_func);
    }
    if (!discard && ctx->stencil_test_enabled && dsfmt != X3D_FMT_UNDEFINED) {
        key.flags |= 8u;
        key.stencil_front.compare = map_gl_cmp(ctx->stencil_front_func);
        key.stencil_front.fail_op = map_gl_stencil_op(ctx->stencil_front_fail);
        key.stencil_front.depth_fail_op = map_gl_stencil_op(ctx->stencil_front_zfail);
        key.stencil_front.pass_op = map_gl_stencil_op(ctx->stencil_front_zpass);
        key.stencil_back.compare = map_gl_cmp(ctx->stencil_back_func);
        key.stencil_back.fail_op = map_gl_stencil_op(ctx->stencil_back_fail);
        key.stencil_back.depth_fail_op = map_gl_stencil_op(ctx->stencil_back_zfail);
        key.stencil_back.pass_op = map_gl_stencil_op(ctx->stencil_back_zpass);
        key.stencil_read_mask = ctx->stencil_front_valuemask;
        key.stencil_write_mask = ctx->stencil_front_writemask;
    }
    if (ctx->sample_alpha_to_coverage_enabled && fb_smp > 1u) key.flags |= 16u;

    uint8_t wmask = discard ? 0u : ((ctx->color_mask[0] ? 1u : 0u) | (ctx->color_mask[1] ? 2u : 0u) |
                                    (ctx->color_mask[2] ? 4u : 0u) | (ctx->color_mask[3] ? 8u : 0u));
    bool force_dst_a1 = (ctx->bound_draw_fbo == 0u && !ctx->cfg.alpha);
    if (force_dst_a1) wmask &= (uint8_t)~8u;

    key.color_target_count = (uint8_t)ccount;
    for (uint32_t i = 0u; i < ccount; ++i) {
        X3dColorTargetState *ct = &key.color_targets[i];
        ct->format = (cfmts[i] != X3D_FMT_UNDEFINED) ? cfmts[i] : X3D_FMT_RGBA8_UNORM;
        ct->write_mask = (cfmts[i] != X3D_FMT_UNDEFINED) ? wmask : 0u;
        bool is_int_target = (ct->format >= X3D_FMT_R8_UINT && ct->format <= X3D_FMT_R16_SINT) ||
                             (ct->format >= X3D_FMT_RG8_UINT && ct->format <= X3D_FMT_RG8_SINT) ||
                             (ct->format >= X3D_FMT_R32_UINT && ct->format <= X3D_FMT_RG16_SINT) ||
                             (ct->format >= X3D_FMT_RGBA8_UINT && ct->format <= X3D_FMT_RGBA8_SINT) ||
                             ct->format == X3D_FMT_RGB10A2_UINT ||
                             (ct->format >= X3D_FMT_RG32_UINT && ct->format <= X3D_FMT_RGBA16_SINT) ||
                             (ct->format >= X3D_FMT_RGBA32_UINT && ct->format <= X3D_FMT_RGBA32_SINT);
        if (!discard && ctx->blend_enabled && !is_int_target && cfmts[i] != X3D_FMT_UNDEFINED) {
            ct->blend_enable = true;
            ct->color_src = map_gl_blend_factor(ctx->blend_src_rgb, force_dst_a1);
            ct->color_dst = map_gl_blend_factor(ctx->blend_dst_rgb, force_dst_a1);
            ct->color_op = map_gl_blend_op(ctx->blend_eq_rgb);
            ct->alpha_src = map_gl_blend_factor(ctx->blend_src_alpha, force_dst_a1);
            ct->alpha_dst = map_gl_blend_factor(ctx->blend_dst_alpha, force_dst_a1);
            ct->alpha_op = map_gl_blend_op(ctx->blend_eq_alpha);
        }
    }

    X3dRenderPipeline *pso = lookup_or_create_pso(ctx, &key, active_vs->rhi_shader, p->fs_stage->rhi_shader);
    if (!pso) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }

    bool sc_nonempty = apply_viewport_and_scissor(ctx, fb_w, fb_h, false);
    if (!sc_nonempty && res.xfb_buffer == NULL) return;

    if (ctx->bound_pso != pso) {
        ctx->dev->ops->set_render_pipeline(ctx->dev, pso);
        ctx->bound_pso = pso;
    }
    ctx->dev->ops->set_blend_constant(ctx->dev, ctx->blend_color);
    ctx->dev->ops->set_stencil_reference(ctx->dev, (uint32_t)ctx->stencil_front_ref, (uint32_t)ctx->stencil_back_ref);

    for (uint32_t s = 0u; s < vb_count; ++s) {
        ctx->dev->ops->set_vertex_buffer(ctx->dev, s, vb_handles[s], vb_offsets[s]);
    }
    ctx->dev->ops->set_render_resources(ctx->dev, &res);

    if (use_dyn_ibo) {
        ctx->dev->ops->set_index_buffer(ctx->dev, ctx->dyn_ibo_ring, dyn_ibo_off, ifmt);
        ctx->dev->ops->draw_indexed(ctx->dev, final_count, (uint32_t)instance_count, 0u, 0, 0u);
    } else if (is_indexed) {
        ibo->last_used_epoch = ctx->cmd_epoch;
        ctx->dev->ops->set_index_buffer(ctx->dev, ibo->rhi_buf, (uint64_t)idx_offset, ifmt);
        ctx->dev->ops->draw_indexed(ctx->dev, final_count, (uint32_t)instance_count, 0u, 0, 0u);
    } else {
        ctx->dev->ops->draw(ctx->dev, final_count, (uint32_t)instance_count, (uint32_t)first, 0u);
    }

    if (xfb_prims > 0u || xfb_byte_adv > 0u) {
        X3dGlesTransformFeedback *mxfb = x3d_gles_current_xfb(ctx);
        mxfb->write_byte_cursor += xfb_byte_adv;
        mxfb->primitives_written += xfb_prims;
        if (ctx->active_query_xfb_primitives != 0u && ctx->active_query_xfb_primitives < ctx->query_cap) {
            ctx->queries[ctx->active_query_xfb_primitives].result += xfb_prims;
        }
    }
    if (!discard && sc_nonempty) {
        X3dGLuint occ = ctx->active_query_any_samples ? ctx->active_query_any_samples : ctx->active_query_any_samples_conservative;
        if (occ != 0u && occ < ctx->query_cap && !ctx->queries[occ].rhi_qs) {
            ctx->queries[occ].result = 1ULL;
        }
    }
}

void x3d_gl_draw_arrays(X3dGlContext *ctx, X3dGLenum mode, X3dGLint first, X3dGLsizei count)
{
    execute_draw(ctx, mode, false, first, count, 0u, 0, 1);
}

void x3d_gl_draw_elements(X3dGlContext *ctx, X3dGLenum mode, X3dGLsizei count,
                          X3dGLenum type, X3dGLintptr offset)
{
    if (ctx && !ctx->context_lost && !ctx->cfg.is_webgl2 && type == GL_UNSIGNED_INT) {
        /* OES_element_index_uint is enabled in our WebGL 1 extensions_str, so GL_UNSIGNED_INT is allowed! */
    }
    execute_draw(ctx, mode, true, 0, count, type, offset, 1);
}

void x3d_gl_draw_arrays_instanced(X3dGlContext *ctx, X3dGLenum mode, X3dGLint first,
                                  X3dGLsizei count, X3dGLsizei instance_count)
{
    execute_draw(ctx, mode, false, first, count, 0u, 0, instance_count);
}

void x3d_gl_draw_elements_instanced(X3dGlContext *ctx, X3dGLenum mode, X3dGLsizei count,
                                    X3dGLenum type, X3dGLintptr offset, X3dGLsizei instance_count)
{
    execute_draw(ctx, mode, true, 0, count, type, offset, instance_count);
}

void x3d_gl_draw_range_elements(X3dGlContext *ctx, X3dGLenum mode, X3dGLuint start, X3dGLuint end,
                                X3dGLsizei count, X3dGLenum type, X3dGLintptr offset)
{
    if (!ctx || ctx->context_lost) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    if (end < start) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
    execute_draw(ctx, mode, true, 0, count, type, offset, 1);
}
