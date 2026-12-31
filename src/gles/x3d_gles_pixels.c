/* xuper3d | WebGL 1.0 & 2.0 Pixel Unpack/Pack, Texture Storage, ReadPixels & Present | 2026-12-31
 * @link: https://shezw.com | @author: shezw | @email: hello@shezw.com */
#include "x3d_gles_internal.h"
#include <math.h>
#include <string.h>

/* ==========================================================================
 * Renderbuffer & Framebuffer Format / Completeness Resolution
 * ========================================================================== */

static uint32_t mip_dim_u32(uint32_t base, uint32_t level)
{
    uint32_t v = base >> (level < 31u ? level : 31u);
    return v ? v : 1u;
}

static bool rhi_fmt_is_color_renderable(const X3dGlContext *ctx, X3dTextureFormat fmt)
{
    switch (fmt) {
        case X3D_FMT_R8_UNORM:
        case X3D_FMT_RG8_UNORM:
        case X3D_FMT_RGBA8_UNORM:
        case X3D_FMT_RGBA8_UNORM_SRGB:
        case X3D_FMT_BGRA8_UNORM:
        case X3D_FMT_BGRA8_UNORM_SRGB:
        case X3D_FMT_RGB10A2_UNORM:
        case X3D_FMT_RGB10A2_UINT:
        case X3D_FMT_R8_UINT: case X3D_FMT_R8_SINT:
        case X3D_FMT_R16_UINT: case X3D_FMT_R16_SINT:
        case X3D_FMT_R32_UINT: case X3D_FMT_R32_SINT:
        case X3D_FMT_RG8_UINT: case X3D_FMT_RG8_SINT:
        case X3D_FMT_RG16_UINT: case X3D_FMT_RG16_SINT:
        case X3D_FMT_RG32_UINT: case X3D_FMT_RG32_SINT:
        case X3D_FMT_RGBA8_UINT: case X3D_FMT_RGBA8_SINT:
        case X3D_FMT_RGBA16_UINT: case X3D_FMT_RGBA16_SINT:
        case X3D_FMT_RGBA32_UINT: case X3D_FMT_RGBA32_SINT:
            return true;
        case X3D_FMT_R16_FLOAT:
        case X3D_FMT_RG16_FLOAT:
        case X3D_FMT_RGBA16_FLOAT:
        case X3D_FMT_R32_FLOAT:
        case X3D_FMT_RG32_FLOAT:
        case X3D_FMT_RGBA32_FLOAT:
        case X3D_FMT_RG11B10_UFLOAT:
            return ctx->caps.supports_float_color_attachment || true;
        default:
            return false;
    }
}

static bool rhi_fmt_has_depth(X3dTextureFormat fmt)
{
    return fmt == X3D_FMT_DEPTH16_UNORM || fmt == X3D_FMT_DEPTH24_PLUS ||
           fmt == X3D_FMT_DEPTH24_PLUS_STENCIL8 || fmt == X3D_FMT_DEPTH32_FLOAT ||
           fmt == X3D_FMT_DEPTH32_FLOAT_STENCIL8;
}

static bool rhi_fmt_has_stencil(X3dTextureFormat fmt)
{
    return fmt == X3D_FMT_STENCIL8 || fmt == X3D_FMT_DEPTH24_PLUS_STENCIL8 ||
           fmt == X3D_FMT_DEPTH32_FLOAT_STENCIL8;
}

static bool rhi_fmt_is_integer(X3dTextureFormat fmt)
{
    switch (fmt) {
        case X3D_FMT_R8_UINT: case X3D_FMT_R8_SINT:
        case X3D_FMT_R16_UINT: case X3D_FMT_R16_SINT:
        case X3D_FMT_R32_UINT: case X3D_FMT_R32_SINT:
        case X3D_FMT_RG8_UINT: case X3D_FMT_RG8_SINT:
        case X3D_FMT_RG16_UINT: case X3D_FMT_RG16_SINT:
        case X3D_FMT_RG32_UINT: case X3D_FMT_RG32_SINT:
        case X3D_FMT_RGBA8_UINT: case X3D_FMT_RGBA8_SINT:
        case X3D_FMT_RGBA16_UINT: case X3D_FMT_RGBA16_SINT:
        case X3D_FMT_RGBA32_UINT: case X3D_FMT_RGBA32_SINT:
        case X3D_FMT_RGB10A2_UINT:
            return true;
        default:
            return false;
    }
}

static bool rhi_fmt_is_signed_int(X3dTextureFormat fmt)
{
    switch (fmt) {
        case X3D_FMT_R8_SINT: case X3D_FMT_R16_SINT: case X3D_FMT_R32_SINT:
        case X3D_FMT_RG8_SINT: case X3D_FMT_RG16_SINT: case X3D_FMT_RG32_SINT:
        case X3D_FMT_RGBA8_SINT: case X3D_FMT_RGBA16_SINT: case X3D_FMT_RGBA32_SINT:
            return true;
        default:
            return false;
    }
}

bool x3d_gles_resolve_renderbuffer_format(const X3dGlContext *ctx, X3dGLenum internal_fmt,
                                          X3dTextureFormat *out_rhi_fmt)
{
    X3dTextureFormat f = X3D_FMT_UNDEFINED;
    bool w2 = ctx->cfg.is_webgl2;
    switch (internal_fmt) {
        case GL_RGBA4:
        case GL_RGB5_A1:
        case GL_RGB565:
            f = X3D_FMT_RGBA8_UNORM; break;
        case GL_DEPTH_COMPONENT16:
            f = X3D_FMT_DEPTH16_UNORM; break;
        case GL_STENCIL_INDEX8:
            f = X3D_FMT_STENCIL8; break;
        case GL_DEPTH_STENCIL:
            f = X3D_FMT_DEPTH24_PLUS_STENCIL8; break;
        case GL_SRGB8_ALPHA8:
            f = X3D_FMT_RGBA8_UNORM_SRGB; break;
        case GL_RGBA8:
        case GL_RGB8:
            if (!w2) return false;
            f = X3D_FMT_RGBA8_UNORM; break;
        case GL_R8:       if (!w2) return false; f = X3D_FMT_R8_UNORM; break;
        case GL_RG8:      if (!w2) return false; f = X3D_FMT_RG8_UNORM; break;
        case GL_RGB10_A2: if (!w2) return false; f = X3D_FMT_RGB10A2_UNORM; break;
        case GL_RGB10_A2UI: if (!w2) return false; f = X3D_FMT_RGB10A2_UINT; break;
        case GL_R8I:      if (!w2) return false; f = X3D_FMT_R8_SINT; break;
        case GL_R8UI:     if (!w2) return false; f = X3D_FMT_R8_UINT; break;
        case GL_R16I:     if (!w2) return false; f = X3D_FMT_R16_SINT; break;
        case GL_R16UI:    if (!w2) return false; f = X3D_FMT_R16_UINT; break;
        case GL_R32I:     if (!w2) return false; f = X3D_FMT_R32_SINT; break;
        case GL_R32UI:    if (!w2) return false; f = X3D_FMT_R32_UINT; break;
        case GL_RG8I:     if (!w2) return false; f = X3D_FMT_RG8_SINT; break;
        case GL_RG8UI:    if (!w2) return false; f = X3D_FMT_RG8_UINT; break;
        case GL_RG16I:    if (!w2) return false; f = X3D_FMT_RG16_SINT; break;
        case GL_RG16UI:   if (!w2) return false; f = X3D_FMT_RG16_UINT; break;
        case GL_RG32I:    if (!w2) return false; f = X3D_FMT_RG32_SINT; break;
        case GL_RG32UI:   if (!w2) return false; f = X3D_FMT_RG32_UINT; break;
        case GL_RGBA8I:   if (!w2) return false; f = X3D_FMT_RGBA8_SINT; break;
        case GL_RGBA8UI:  if (!w2) return false; f = X3D_FMT_RGBA8_UINT; break;
        case GL_RGBA16I:  if (!w2) return false; f = X3D_FMT_RGBA16_SINT; break;
        case GL_RGBA16UI: if (!w2) return false; f = X3D_FMT_RGBA16_UINT; break;
        case GL_RGBA32I:  if (!w2) return false; f = X3D_FMT_RGBA32_SINT; break;
        case GL_RGBA32UI: if (!w2) return false; f = X3D_FMT_RGBA32_UINT; break;
        case GL_R16F:     f = X3D_FMT_R16_FLOAT; break;
        case GL_RG16F:    f = X3D_FMT_RG16_FLOAT; break;
        case GL_RGBA16F:  f = X3D_FMT_RGBA16_FLOAT; break;
        case GL_R32F:     f = X3D_FMT_R32_FLOAT; break;
        case GL_RG32F:    f = X3D_FMT_RG32_FLOAT; break;
        case GL_RGBA32F:  f = X3D_FMT_RGBA32_FLOAT; break;
        case GL_R11F_G11F_B10F: f = X3D_FMT_RG11B10_UFLOAT; break;
        case GL_DEPTH_COMPONENT24:  if (!w2) return false; f = X3D_FMT_DEPTH24_PLUS; break;
        case GL_DEPTH_COMPONENT32F: if (!w2) return false; f = X3D_FMT_DEPTH32_FLOAT; break;
        case GL_DEPTH24_STENCIL8:   if (!w2) return false; f = X3D_FMT_DEPTH24_PLUS_STENCIL8; break;
        case GL_DEPTH32F_STENCIL8:  if (!w2) return false; f = X3D_FMT_DEPTH32_FLOAT_STENCIL8; break;
        default:
            return false;
    }
    if (out_rhi_fmt) *out_rhi_fmt = f;
    return true;
}

bool x3d_gles_resolve_fbo_attachment(X3dGlContext *ctx, const X3dGlesFboAttachment *att,
                                     X3dTexture **out_tex, X3dTextureFormat *out_fmt,
                                     uint32_t *out_w, uint32_t *out_h,
                                     uint32_t *out_samples, uint32_t *out_mip,
                                     uint32_t *out_slice, X3dGLenum *out_gl_intfmt)
{
    if (!ctx || !att || att->kind == X3D_FBO_ATT_NONE) return false;
    if (att->kind == X3D_FBO_ATT_RENDERBUFFER) {
        X3dGlesRenderbuffer *rb = x3d_gles_get_renderbuffer(ctx, att->object_id);
        if (!rb || rb->width == 0u || rb->height == 0u || !rb->rhi_tex) return false;
        if (out_tex) *out_tex = rb->rhi_tex;
        if (out_fmt) *out_fmt = rb->rhi_format;
        if (out_w) *out_w = rb->width;
        if (out_h) *out_h = rb->height;
        if (out_samples) *out_samples = rb->rhi_samples ? rb->rhi_samples : 1u;
        if (out_mip) *out_mip = 0u;
        if (out_slice) *out_slice = 0u;
        if (out_gl_intfmt) *out_gl_intfmt = rb->internal_format;
        return true;
    }
    if (att->kind == X3D_FBO_ATT_TEXTURE) {
        X3dGlesTexture *t = x3d_gles_get_texture(ctx, att->object_id);
        if (!t || att->mip_level < 0 || att->mip_level >= X3D_GLES_MAX_MIP_LEVELS) return false;
        uint32_t face = 0u;
        if (t->target == GL_TEXTURE_CUBE_MAP) {
            if (att->layer < 0 || att->layer >= 6) return false;
            face = (uint32_t)att->layer;
        }
        const X3dGlesMipImage *m = &t->mips[face][att->mip_level];
        if (!m->defined || m->width == 0u || m->height == 0u || !t->rhi_tex) return false;
        if ((t->target == GL_TEXTURE_3D || t->target == GL_TEXTURE_2D_ARRAY) &&
            (att->layer < 0 || (uint32_t)att->layer >= m->depth)) {
            return false;
        }
        if ((uint32_t)att->mip_level >= t->rhi_mip_count) return false;
        if (out_tex) *out_tex = t->rhi_tex;
        if (out_fmt) *out_fmt = m->rhi_format;
        if (out_w) *out_w = m->width;
        if (out_h) *out_h = m->height;
        if (out_samples) *out_samples = 1u;
        if (out_mip) *out_mip = (uint32_t)att->mip_level;
        if (out_slice) *out_slice = (uint32_t)(att->layer >= 0 ? att->layer : 0);
        if (out_gl_intfmt) *out_gl_intfmt = m->internal_format;
        return true;
    }
    return false;
}

X3dGLenum x3d_gles_check_fbo_status_internal(X3dGlContext *ctx, X3dGLuint fbo_id,
                                             uint32_t *out_w, uint32_t *out_h,
                                             uint32_t *out_samples)
{
    if (!ctx || ctx->context_lost) return GL_FRAMEBUFFER_UNSUPPORTED;
    if (fbo_id == 0u) {
        if (out_w) *out_w = ctx->width;
        if (out_h) *out_h = ctx->height;
        if (out_samples) *out_samples = ctx->default_samples ? ctx->default_samples : 1u;
        return GL_FRAMEBUFFER_COMPLETE;
    }
    X3dGlesFramebuffer *fb = x3d_gles_get_framebuffer(ctx, fbo_id);
    if (!fb) return 0u;

    uint32_t ref_w = 0u, ref_h = 0u, ref_samples = 0u;
    bool any_att = false;

    for (uint32_t i = 0u; i < X3D_GLES_MAX_COLOR_ATT; ++i) {
        if (fb->color[i].kind == X3D_FBO_ATT_NONE) continue;
        any_att = true;
        X3dTextureFormat fmt = X3D_FMT_UNDEFINED;
        uint32_t w = 0u, h = 0u, smp = 1u;
        if (!x3d_gles_resolve_fbo_attachment(ctx, &fb->color[i], NULL, &fmt, &w, &h, &smp, NULL, NULL, NULL)) {
            return GL_FRAMEBUFFER_INCOMPLETE_ATTACHMENT;
        }
        if (!rhi_fmt_is_color_renderable(ctx, fmt)) {
            return GL_FRAMEBUFFER_INCOMPLETE_ATTACHMENT;
        }
        if (ref_w == 0u) {
            ref_w = w; ref_h = h; ref_samples = smp;
        } else {
            if (w != ref_w || h != ref_h) return GL_FRAMEBUFFER_INCOMPLETE_DIMENSIONS;
            if (smp != ref_samples) return GL_FRAMEBUFFER_INCOMPLETE_MULTISAMPLE;
        }
    }

    if (fb->depth.kind != X3D_FBO_ATT_NONE && fb->stencil.kind != X3D_FBO_ATT_NONE) {
        if (fb->depth.kind != fb->stencil.kind ||
            fb->depth.object_id != fb->stencil.object_id ||
            fb->depth.mip_level != fb->stencil.mip_level ||
            fb->depth.layer != fb->stencil.layer) {
            return GL_FRAMEBUFFER_UNSUPPORTED;
        }
    }

    if (fb->depth.kind != X3D_FBO_ATT_NONE) {
        any_att = true;
        X3dTextureFormat fmt = X3D_FMT_UNDEFINED;
        uint32_t w = 0u, h = 0u, smp = 1u;
        if (!x3d_gles_resolve_fbo_attachment(ctx, &fb->depth, NULL, &fmt, &w, &h, &smp, NULL, NULL, NULL) ||
            !rhi_fmt_has_depth(fmt)) {
            return GL_FRAMEBUFFER_INCOMPLETE_ATTACHMENT;
        }
        if (ref_w == 0u) { ref_w = w; ref_h = h; ref_samples = smp; }
        else {
            if (w != ref_w || h != ref_h) return GL_FRAMEBUFFER_INCOMPLETE_DIMENSIONS;
            if (smp != ref_samples) return GL_FRAMEBUFFER_INCOMPLETE_MULTISAMPLE;
        }
    }

    if (fb->stencil.kind != X3D_FBO_ATT_NONE) {
        any_att = true;
        X3dTextureFormat fmt = X3D_FMT_UNDEFINED;
        uint32_t w = 0u, h = 0u, smp = 1u;
        if (!x3d_gles_resolve_fbo_attachment(ctx, &fb->stencil, NULL, &fmt, &w, &h, &smp, NULL, NULL, NULL) ||
            !rhi_fmt_has_stencil(fmt)) {
            return GL_FRAMEBUFFER_INCOMPLETE_ATTACHMENT;
        }
        if (ref_w == 0u) { ref_w = w; ref_h = h; ref_samples = smp; }
        else {
            if (w != ref_w || h != ref_h) return GL_FRAMEBUFFER_INCOMPLETE_DIMENSIONS;
            if (smp != ref_samples) return GL_FRAMEBUFFER_INCOMPLETE_MULTISAMPLE;
        }
    }

    if (!any_att) return GL_FRAMEBUFFER_INCOMPLETE_MISSING_ATTACHMENT;
    if (out_w) *out_w = ref_w;
    if (out_h) *out_h = ref_h;
    if (out_samples) *out_samples = ref_samples ? ref_samples : 1u;
    return GL_FRAMEBUFFER_COMPLETE;
}

/* ==========================================================================
 * PixelStorei
 * ========================================================================== */

void x3d_gl_pixel_storei(X3dGlContext *ctx, X3dGLenum pname, X3dGLint param)
{
    if (!ctx || ctx->context_lost) return;
    switch (pname) {
        case GL_UNPACK_ALIGNMENT:
            if (param != 1 && param != 2 && param != 4 && param != 8) {
                x3d_gles_set_error(ctx, GL_INVALID_VALUE); return;
            }
            ctx->unpack.alignment = param;
            return;
        case GL_PACK_ALIGNMENT:
            if (param != 1 && param != 2 && param != 4 && param != 8) {
                x3d_gles_set_error(ctx, GL_INVALID_VALUE); return;
            }
            ctx->pack.alignment = param;
            return;
        case GL_UNPACK_FLIP_Y_WEBGL:
            ctx->unpack.flip_y = (param != 0);
            return;
        case GL_UNPACK_PREMULTIPLY_ALPHA_WEBGL:
            ctx->unpack.premultiply_alpha = (param != 0);
            return;
        case GL_UNPACK_COLORSPACE_CONVERSION_WEBGL:
            if (param != (X3dGLint)GL_NONE && param != (X3dGLint)GL_BROWSER_DEFAULT_WEBGL) {
                x3d_gles_set_error(ctx, GL_INVALID_ENUM); return;
            }
            ctx->unpack.colorspace_conversion = (X3dGLenum)param;
            return;
        case GL_UNPACK_ROW_LENGTH:
        case GL_UNPACK_IMAGE_HEIGHT:
        case GL_UNPACK_SKIP_PIXELS:
        case GL_UNPACK_SKIP_ROWS:
        case GL_UNPACK_SKIP_IMAGES:
        case GL_PACK_ROW_LENGTH:
        case GL_PACK_SKIP_PIXELS:
        case GL_PACK_SKIP_ROWS:
            if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_ENUM); return; }
            if (param < 0) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
            if (pname == GL_UNPACK_ROW_LENGTH)        ctx->unpack.row_length = param;
            else if (pname == GL_UNPACK_IMAGE_HEIGHT) ctx->unpack.image_height = param;
            else if (pname == GL_UNPACK_SKIP_PIXELS)  ctx->unpack.skip_pixels = param;
            else if (pname == GL_UNPACK_SKIP_ROWS)    ctx->unpack.skip_rows = param;
            else if (pname == GL_UNPACK_SKIP_IMAGES)  ctx->unpack.skip_images = param;
            else if (pname == GL_PACK_ROW_LENGTH)     ctx->pack.row_length = param;
            else if (pname == GL_PACK_SKIP_PIXELS)    ctx->pack.skip_pixels = param;
            else                                      ctx->pack.skip_rows = param;
            return;
        default:
            x3d_gles_set_error(ctx, GL_INVALID_ENUM);
            return;
    }
}

/* ==========================================================================
 * Format Validation & Universal WebGL 1/2 Pixel Unpack Converter
 * ========================================================================== */

static bool resolve_sized_storage_format(const X3dGlContext *ctx, X3dGLenum internalfmt, X3dTextureFormat *out_rhi)
{
    if (!ctx->cfg.is_webgl2) return false;
    switch (internalfmt) {
        case GL_R8:                 *out_rhi = X3D_FMT_R8_UNORM; return true;
        case GL_R8_SNORM:           *out_rhi = X3D_FMT_R8_SNORM; return true;
        case GL_R16F:               *out_rhi = X3D_FMT_R16_FLOAT; return true;
        case GL_R32F:               *out_rhi = X3D_FMT_R32_FLOAT; return true;
        case GL_R8UI:               *out_rhi = X3D_FMT_R8_UINT; return true;
        case GL_R8I:                *out_rhi = X3D_FMT_R8_SINT; return true;
        case GL_R16UI:              *out_rhi = X3D_FMT_R16_UINT; return true;
        case GL_R16I:               *out_rhi = X3D_FMT_R16_SINT; return true;
        case GL_R32UI:              *out_rhi = X3D_FMT_R32_UINT; return true;
        case GL_R32I:               *out_rhi = X3D_FMT_R32_SINT; return true;
        case GL_RG8:                *out_rhi = X3D_FMT_RG8_UNORM; return true;
        case GL_RG8_SNORM:          *out_rhi = X3D_FMT_RG8_SNORM; return true;
        case GL_RG16F:              *out_rhi = X3D_FMT_RG16_FLOAT; return true;
        case GL_RG32F:              *out_rhi = X3D_FMT_RG32_FLOAT; return true;
        case GL_RG8UI:              *out_rhi = X3D_FMT_RG8_UINT; return true;
        case GL_RG8I:               *out_rhi = X3D_FMT_RG8_SINT; return true;
        case GL_RG16UI:             *out_rhi = X3D_FMT_RG16_UINT; return true;
        case GL_RG16I:              *out_rhi = X3D_FMT_RG16_SINT; return true;
        case GL_RG32UI:             *out_rhi = X3D_FMT_RG32_UINT; return true;
        case GL_RG32I:              *out_rhi = X3D_FMT_RG32_SINT; return true;
        case GL_RGB8:               *out_rhi = X3D_FMT_RGBA8_UNORM; return true;
        case GL_SRGB8:              *out_rhi = X3D_FMT_RGBA8_UNORM_SRGB; return true;
        case GL_RGB565:             *out_rhi = X3D_FMT_RGBA8_UNORM; return true;
        case GL_RGB8_SNORM:         *out_rhi = X3D_FMT_RGBA8_SNORM; return true;
        case GL_R11F_G11F_B10F:     *out_rhi = X3D_FMT_RG11B10_UFLOAT; return true;
        case GL_RGB9_E5:            *out_rhi = X3D_FMT_RGB9E5_UFLOAT; return true;
        case GL_RGB16F:             *out_rhi = X3D_FMT_RGBA16_FLOAT; return true;
        case GL_RGB32F:             *out_rhi = X3D_FMT_RGBA32_FLOAT; return true;
        case GL_RGB8UI:             *out_rhi = X3D_FMT_RGBA8_UINT; return true;
        case GL_RGB8I:              *out_rhi = X3D_FMT_RGBA8_SINT; return true;
        case GL_RGB16UI:            *out_rhi = X3D_FMT_RGBA16_UINT; return true;
        case GL_RGB16I:             *out_rhi = X3D_FMT_RGBA16_SINT; return true;
        case GL_RGB32UI:            *out_rhi = X3D_FMT_RGBA32_UINT; return true;
        case GL_RGB32I:             *out_rhi = X3D_FMT_RGBA32_SINT; return true;
        case GL_RGBA8:              *out_rhi = X3D_FMT_RGBA8_UNORM; return true;
        case GL_SRGB8_ALPHA8:       *out_rhi = X3D_FMT_RGBA8_UNORM_SRGB; return true;
        case GL_RGBA8_SNORM:        *out_rhi = X3D_FMT_RGBA8_SNORM; return true;
        case GL_RGB5_A1:            *out_rhi = X3D_FMT_RGBA8_UNORM; return true;
        case GL_RGBA4:              *out_rhi = X3D_FMT_RGBA8_UNORM; return true;
        case GL_RGB10_A2:           *out_rhi = X3D_FMT_RGB10A2_UNORM; return true;
        case GL_RGBA16F:            *out_rhi = X3D_FMT_RGBA16_FLOAT; return true;
        case GL_RGBA32F:            *out_rhi = X3D_FMT_RGBA32_FLOAT; return true;
        case GL_RGBA8UI:            *out_rhi = X3D_FMT_RGBA8_UINT; return true;
        case GL_RGBA8I:             *out_rhi = X3D_FMT_RGBA8_SINT; return true;
        case GL_RGB10_A2UI:         *out_rhi = X3D_FMT_RGB10A2_UINT; return true;
        case GL_RGBA16UI:           *out_rhi = X3D_FMT_RGBA16_UINT; return true;
        case GL_RGBA16I:            *out_rhi = X3D_FMT_RGBA16_SINT; return true;
        case GL_RGBA32UI:           *out_rhi = X3D_FMT_RGBA32_UINT; return true;
        case GL_RGBA32I:            *out_rhi = X3D_FMT_RGBA32_SINT; return true;
        case GL_DEPTH_COMPONENT16:  *out_rhi = X3D_FMT_DEPTH16_UNORM; return true;
        case GL_DEPTH_COMPONENT24:  *out_rhi = X3D_FMT_DEPTH24_PLUS; return true;
        case GL_DEPTH_COMPONENT32F: *out_rhi = X3D_FMT_DEPTH32_FLOAT; return true;
        case GL_DEPTH24_STENCIL8:   *out_rhi = X3D_FMT_DEPTH24_PLUS_STENCIL8; return true;
        case GL_DEPTH32F_STENCIL8:  *out_rhi = X3D_FMT_DEPTH32_FLOAT_STENCIL8; return true;
        default:                    return false;
    }
}

static bool src_format_info(X3dGLenum format, uint32_t *out_comps, bool *out_is_int, bool *out_is_ds)
{
    *out_is_int = false;
    *out_is_ds = false;
    switch (format) {
        case GL_ALPHA: case GL_LUMINANCE: case GL_RED:
            *out_comps = 1u; return true;
        case GL_LUMINANCE_ALPHA: case GL_RG:
            *out_comps = 2u; return true;
        case GL_RGB: case GL_SRGB:
            *out_comps = 3u; return true;
        case GL_RGBA: case GL_SRGB_ALPHA_EXT: case GL_BGRA_EXT:
            *out_comps = 4u; return true;
        case GL_RED_INTEGER:
            *out_comps = 1u; *out_is_int = true; return true;
        case GL_RG_INTEGER:
            *out_comps = 2u; *out_is_int = true; return true;
        case GL_RGB_INTEGER:
            *out_comps = 3u; *out_is_int = true; return true;
        case GL_RGBA_INTEGER:
            *out_comps = 4u; *out_is_int = true; return true;
        case GL_DEPTH_COMPONENT:
        case GL_DEPTH_STENCIL:
            *out_comps = 1u; *out_is_ds = true; return true;
        default:
            return false;
    }
}

static uint32_t src_pixel_bytes(X3dGLenum format, X3dGLenum type)
{
    uint32_t comps = 0u;
    bool is_int = false, is_ds = false;
    if (!src_format_info(format, &comps, &is_int, &is_ds)) return 0u;

    switch (type) {
        case GL_UNSIGNED_BYTE:
        case GL_BYTE:
            return is_ds ? 0u : comps * 1u;
        case GL_UNSIGNED_SHORT:
        case GL_SHORT:
            if (format == GL_DEPTH_COMPONENT && type == GL_UNSIGNED_SHORT) return 2u;
            return is_ds ? 0u : comps * 2u;
        case GL_HALF_FLOAT:
        case GL_HALF_FLOAT_OES:
            return (is_int || is_ds) ? 0u : comps * 2u;
        case GL_UNSIGNED_INT:
        case GL_INT:
            if (format == GL_DEPTH_COMPONENT && type == GL_UNSIGNED_INT) return 4u;
            return is_ds ? 0u : comps * 4u;
        case GL_FLOAT:
            if (format == GL_DEPTH_COMPONENT) return 4u;
            return (is_int || is_ds) ? 0u : comps * 4u;
        case GL_UNSIGNED_SHORT_5_6_5:
            return (format == GL_RGB) ? 2u : 0u;
        case GL_UNSIGNED_SHORT_4_4_4_4:
        case GL_UNSIGNED_SHORT_5_5_5_1:
            return (format == GL_RGBA) ? 2u : 0u;
        case GL_UNSIGNED_INT_2_10_10_10_REV:
            return (format == GL_RGBA || format == GL_RGBA_INTEGER) ? 4u : 0u;
        case GL_UNSIGNED_INT_10F_11F_11F_REV:
        case GL_UNSIGNED_INT_5_9_9_9_REV:
            return (format == GL_RGB) ? 4u : 0u;
        case GL_UNSIGNED_INT_24_8:
            return (format == GL_DEPTH_STENCIL) ? 4u : 0u;
        case GL_FLOAT_32_UNSIGNED_INT_24_8_REV:
            return (format == GL_DEPTH_STENCIL) ? 8u : 0u;
        default:
            return 0u;
    }
}

static X3dGLenum resolve_tex_upload_combo(const X3dGlContext *ctx, X3dGLenum internalfmt,
                                          X3dGLenum format, X3dGLenum type,
                                          bool is_subimage, X3dTextureFormat existing_rhi,
                                          X3dTextureFormat *out_rhi)
{
    uint32_t comps = 0u;
    bool src_int = false, src_ds = false;
    if (!src_format_info(format, &comps, &src_int, &src_ds)) return GL_INVALID_ENUM;
    if (!ctx->cfg.is_webgl2 && (src_int || format == GL_RED || format == GL_RG ||
        type == GL_HALF_FLOAT || type == GL_BYTE || type == GL_SHORT || type == GL_INT ||
        type == GL_UNSIGNED_INT_2_10_10_10_REV || type == GL_UNSIGNED_INT_10F_11F_11F_REV ||
        type == GL_UNSIGNED_INT_5_9_9_9_REV || type == GL_FLOAT_32_UNSIGNED_INT_24_8_REV)) {
        return GL_INVALID_ENUM;
    }
    if (ctx->cfg.is_webgl2 && type == GL_HALF_FLOAT_OES && !is_subimage && internalfmt != format) {
        return GL_INVALID_OPERATION;
    }
    if (src_pixel_bytes(format, type) == 0u) return GL_INVALID_OPERATION;

    if (is_subimage) {
        bool dst_int = rhi_fmt_is_integer(existing_rhi);
        bool dst_ds = x3d_format_is_depth_stencil(existing_rhi);
        if (src_int != dst_int || src_ds != dst_ds) return GL_INVALID_OPERATION;
        *out_rhi = existing_rhi;
        return GL_NO_ERROR;
    }

    /* Unsized WebGL 1 / GLES 2 internalformats */
    if (internalfmt == format || (internalfmt == GL_RGBA && format == GL_BGRA_EXT)) {
        if (src_int) return GL_INVALID_OPERATION;
        switch (internalfmt) {
            case GL_RGBA: case GL_RGB: case GL_LUMINANCE: case GL_ALPHA: case GL_LUMINANCE_ALPHA:
                if (type == GL_FLOAT) *out_rhi = X3D_FMT_RGBA32_FLOAT;
                else if (type == GL_HALF_FLOAT || type == GL_HALF_FLOAT_OES) *out_rhi = X3D_FMT_RGBA16_FLOAT;
                else if (type == GL_UNSIGNED_BYTE || type == GL_UNSIGNED_SHORT_5_6_5 ||
                         type == GL_UNSIGNED_SHORT_4_4_4_4 || type == GL_UNSIGNED_SHORT_5_5_5_1) {
                    *out_rhi = X3D_FMT_RGBA8_UNORM;
                } else return GL_INVALID_OPERATION;
                return GL_NO_ERROR;
            case GL_SRGB: case GL_SRGB_ALPHA_EXT:
                if (type != GL_UNSIGNED_BYTE) return GL_INVALID_OPERATION;
                *out_rhi = X3D_FMT_RGBA8_UNORM_SRGB;
                return GL_NO_ERROR;
            case GL_DEPTH_COMPONENT:
                if (type == GL_UNSIGNED_SHORT) *out_rhi = X3D_FMT_DEPTH16_UNORM;
                else if (type == GL_UNSIGNED_INT) *out_rhi = X3D_FMT_DEPTH32_FLOAT;
                else return GL_INVALID_OPERATION;
                return GL_NO_ERROR;
            case GL_DEPTH_STENCIL:
                if (type != GL_UNSIGNED_INT_24_8) return GL_INVALID_OPERATION;
                *out_rhi = X3D_FMT_DEPTH24_PLUS_STENCIL8;
                return GL_NO_ERROR;
            default:
                return GL_INVALID_ENUM;
        }
    }

    if (!ctx->cfg.is_webgl2) {
        /* Check if internalfmt is a known enum at all to choose INVALID_ENUM vs INVALID_OPERATION */
        uint32_t dummy_c = 0u; bool di = false, dd = false;
        if (src_format_info(internalfmt, &dummy_c, &di, &dd)) return GL_INVALID_OPERATION;
        return GL_INVALID_ENUM;
    }

    X3dTextureFormat rhi = X3D_FMT_UNDEFINED;
    if (!resolve_sized_storage_format(ctx, internalfmt, &rhi)) return GL_INVALID_ENUM;

    bool dst_int = rhi_fmt_is_integer(rhi);
    bool dst_ds = x3d_format_is_depth_stencil(rhi);
    if (src_int != dst_int || src_ds != dst_ds) return GL_INVALID_OPERATION;
    if (dst_ds) {
        if (rhi_fmt_has_stencil(rhi) && format != GL_DEPTH_STENCIL) return GL_INVALID_OPERATION;
        if (!rhi_fmt_has_stencil(rhi) && format != GL_DEPTH_COMPONENT) return GL_INVALID_OPERATION;
    }
    if (dst_int) {
        bool dst_signed = rhi_fmt_is_signed_int(rhi);
        bool src_signed = (type == GL_BYTE || type == GL_SHORT || type == GL_INT);
        if (dst_signed != src_signed) return GL_INVALID_OPERATION;
    }
    *out_rhi = rhi;
    return GL_NO_ERROR;
}

static float ufloat11_to_f32(uint32_t v)
{
    uint32_t e = (v >> 6u) & 0x1Fu;
    uint32_t m = v & 0x3Fu;
    uint16_t h16 = (uint16_t)((e << 10u) | (m << 4u));
    return x3d_f16_to_f32(h16);
}

static float ufloat10_to_f32(uint32_t v)
{
    uint32_t e = (v >> 5u) & 0x1Fu;
    uint32_t m = v & 0x1Fu;
    uint16_t h16 = (uint16_t)((e << 10u) | (m << 5u));
    return x3d_f16_to_f32(h16);
}

static uint32_t f32_to_ufloat11(float f)
{
    if (!(f > 0.0f)) return 0u;
    uint16_t h = x3d_f32_to_f16(f);
    if (h & 0x8000u) return 0u;
    return (((uint32_t)(h >> 10u) & 0x1Fu) << 6u) | (((uint32_t)h >> 4u) & 0x3Fu);
}

static uint32_t f32_to_ufloat10(float f)
{
    if (!(f > 0.0f)) return 0u;
    uint16_t h = x3d_f32_to_f16(f);
    if (h & 0x8000u) return 0u;
    return (((uint32_t)(h >> 10u) & 0x1Fu) << 5u) | (((uint32_t)h >> 5u) & 0x1Fu);
}

static void decode_src_rgba_f(const uint8_t *p, X3dGLenum format, X3dGLenum type, float out[4])
{
    out[0] = 0.0f; out[1] = 0.0f; out[2] = 0.0f; out[3] = 1.0f;
    if (type == GL_UNSIGNED_SHORT_5_6_5) {
        uint16_t v; memcpy(&v, p, 2u);
        out[0] = (float)((v >> 11u) & 31u) / 31.0f;
        out[1] = (float)((v >> 5u)  & 63u) / 63.0f;
        out[2] = (float)(v & 31u) / 31.0f;
        return;
    }
    if (type == GL_UNSIGNED_SHORT_4_4_4_4) {
        uint16_t v; memcpy(&v, p, 2u);
        out[0] = (float)((v >> 12u) & 15u) / 15.0f;
        out[1] = (float)((v >> 8u)  & 15u) / 15.0f;
        out[2] = (float)((v >> 4u)  & 15u) / 15.0f;
        out[3] = (float)(v & 15u) / 15.0f;
        return;
    }
    if (type == GL_UNSIGNED_SHORT_5_5_5_1) {
        uint16_t v; memcpy(&v, p, 2u);
        out[0] = (float)((v >> 11u) & 31u) / 31.0f;
        out[1] = (float)((v >> 6u)  & 31u) / 31.0f;
        out[2] = (float)((v >> 1u)  & 31u) / 31.0f;
        out[3] = (v & 1u) ? 1.0f : 0.0f;
        return;
    }
    if (type == GL_UNSIGNED_INT_2_10_10_10_REV) {
        uint32_t v; memcpy(&v, p, 4u);
        out[0] = (float)(v & 0x3FFu) / 1023.0f;
        out[1] = (float)((v >> 10u) & 0x3FFu) / 1023.0f;
        out[2] = (float)((v >> 20u) & 0x3FFu) / 1023.0f;
        out[3] = (float)((v >> 30u) & 0x3u) / 3.0f;
        return;
    }
    if (type == GL_UNSIGNED_INT_10F_11F_11F_REV) {
        uint32_t v; memcpy(&v, p, 4u);
        out[0] = ufloat11_to_f32(v & 0x7FFu);
        out[1] = ufloat11_to_f32((v >> 11u) & 0x7FFu);
        out[2] = ufloat10_to_f32((v >> 22u) & 0x3FFu);
        return;
    }
    if (type == GL_UNSIGNED_INT_5_9_9_9_REV) {
        uint32_t v; memcpy(&v, p, 4u);
        int32_t exp = (int32_t)((v >> 27u) & 0x1Fu) - 15 - 9;
        float scale = ldexpf(1.0f, exp);
        out[0] = (float)(v & 0x1FFu) * scale;
        out[1] = (float)((v >> 9u) & 0x1FFu) * scale;
        out[2] = (float)((v >> 18u) & 0x1FFu) * scale;
        return;
    }

    uint32_t comps = 0u; bool is_i = false, is_ds = false;
    src_format_info(format, &comps, &is_i, &is_ds);
    float raw[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    for (uint32_t c = 0u; c < comps; ++c) {
        switch (type) {
            case GL_UNSIGNED_BYTE:
                raw[c] = (float)p[c] / 255.0f; break;
            case GL_BYTE: {
                int8_t sv = (int8_t)p[c];
                raw[c] = sv <= -127 ? -1.0f : (float)sv / 127.0f;
                break;
            }
            case GL_UNSIGNED_SHORT: {
                uint16_t uv; memcpy(&uv, p + c * 2u, 2u);
                raw[c] = (float)uv / 65535.0f;
                break;
            }
            case GL_SHORT: {
                int16_t sv; memcpy(&sv, p + c * 2u, 2u);
                raw[c] = sv <= -32767 ? -1.0f : (float)sv / 32767.0f;
                break;
            }
            case GL_UNSIGNED_INT: {
                uint32_t uv; memcpy(&uv, p + c * 4u, 4u);
                raw[c] = (float)((double)uv / 4294967295.0);
                break;
            }
            case GL_HALF_FLOAT:
            case GL_HALF_FLOAT_OES: {
                uint16_t hv; memcpy(&hv, p + c * 2u, 2u);
                raw[c] = x3d_f16_to_f32(hv);
                break;
            }
            case GL_FLOAT:
                memcpy(&raw[c], p + c * 4u, 4u);
                break;
            default:
                break;
        }
    }

    switch (format) {
        case GL_LUMINANCE:       out[0] = raw[0]; out[1] = raw[0]; out[2] = raw[0]; out[3] = 1.0f; break;
        case GL_ALPHA:           out[0] = 0.0f;   out[1] = 0.0f;   out[2] = 0.0f;   out[3] = raw[0]; break;
        case GL_LUMINANCE_ALPHA: out[0] = raw[0]; out[1] = raw[0]; out[2] = raw[0]; out[3] = raw[1]; break;
        case GL_BGRA_EXT:        out[0] = raw[2]; out[1] = raw[1]; out[2] = raw[0]; out[3] = raw[3]; break;
        case GL_RED: case GL_DEPTH_COMPONENT: out[0] = raw[0]; break;
        case GL_RG:              out[0] = raw[0]; out[1] = raw[1]; break;
        case GL_RGB: case GL_SRGB: out[0] = raw[0]; out[1] = raw[1]; out[2] = raw[2]; out[3] = 1.0f; break;
        default:                 out[0] = raw[0]; out[1] = raw[1]; out[2] = raw[2]; out[3] = raw[3]; break;
    }
}

static uint8_t f_to_u8(float f)
{
    if (f <= 0.0f) return 0u;
    if (f >= 1.0f) return 255u;
    return (uint8_t)(f * 255.0f + 0.5f);
}

static int8_t f_to_s8(float f)
{
    if (f <= -1.0f) return -127;
    if (f >= 1.0f) return 127;
    return (int8_t)lroundf(f * 127.0f);
}

static void encode_rhi_pixel_f(uint8_t *dst, X3dTextureFormat fmt, const float rgba[4])
{
    switch (fmt) {
        case X3D_FMT_R8_UNORM:  dst[0] = f_to_u8(rgba[0]); break;
        case X3D_FMT_R8_SNORM:  dst[0] = (uint8_t)f_to_s8(rgba[0]); break;
        case X3D_FMT_RG8_UNORM: dst[0] = f_to_u8(rgba[0]); dst[1] = f_to_u8(rgba[1]); break;
        case X3D_FMT_RG8_SNORM: dst[0] = (uint8_t)f_to_s8(rgba[0]); dst[1] = (uint8_t)f_to_s8(rgba[1]); break;
        case X3D_FMT_RGBA8_UNORM:
        case X3D_FMT_RGBA8_UNORM_SRGB:
            dst[0] = f_to_u8(rgba[0]); dst[1] = f_to_u8(rgba[1]);
            dst[2] = f_to_u8(rgba[2]); dst[3] = f_to_u8(rgba[3]);
            break;
        case X3D_FMT_BGRA8_UNORM:
        case X3D_FMT_BGRA8_UNORM_SRGB:
            dst[0] = f_to_u8(rgba[2]); dst[1] = f_to_u8(rgba[1]);
            dst[2] = f_to_u8(rgba[0]); dst[3] = f_to_u8(rgba[3]);
            break;
        case X3D_FMT_RGBA8_SNORM:
            for (int c = 0; c < 4; ++c) dst[c] = (uint8_t)f_to_s8(rgba[c]);
            break;
        case X3D_FMT_RGB10A2_UNORM: {
            uint32_t r = rgba[0] <= 0.0f ? 0u : (rgba[0] >= 1.0f ? 1023u : (uint32_t)(rgba[0] * 1023.0f + 0.5f));
            uint32_t g = rgba[1] <= 0.0f ? 0u : (rgba[1] >= 1.0f ? 1023u : (uint32_t)(rgba[1] * 1023.0f + 0.5f));
            uint32_t b = rgba[2] <= 0.0f ? 0u : (rgba[2] >= 1.0f ? 1023u : (uint32_t)(rgba[2] * 1023.0f + 0.5f));
            uint32_t a = rgba[3] <= 0.0f ? 0u : (rgba[3] >= 1.0f ? 3u    : (uint32_t)(rgba[3] * 3.0f + 0.5f));
            uint32_t v = r | (g << 10u) | (b << 20u) | (a << 30u);
            memcpy(dst, &v, 4u);
            break;
        }
        case X3D_FMT_RG11B10_UFLOAT: {
            uint32_t v = f32_to_ufloat11(rgba[0]) | (f32_to_ufloat11(rgba[1]) << 11u) | (f32_to_ufloat10(rgba[2]) << 22u);
            memcpy(dst, &v, 4u);
            break;
        }
        case X3D_FMT_RGB9E5_UFLOAT: {
            float mr = rgba[0] > 0.0f ? rgba[0] : 0.0f;
            float mg = rgba[1] > 0.0f ? rgba[1] : 0.0f;
            float mb = rgba[2] > 0.0f ? rgba[2] : 0.0f;
            float mx = mr > mg ? mr : mg;
            if (mb > mx) mx = mb;
            uint32_t v = 0u;
            if (mx >= 1e-6f) {
                int exp = 0;
                (void)frexpf(mx, &exp);
                int se = exp + 15;
                if (se < 0) se = 0;
                if (se > 31) se = 31;
                float denom = ldexpf(1.0f, se - 15 - 9);
                uint32_t r9 = (uint32_t)(mr / denom + 0.5f); if (r9 > 511u) r9 = 511u;
                uint32_t g9 = (uint32_t)(mg / denom + 0.5f); if (g9 > 511u) g9 = 511u;
                uint32_t b9 = (uint32_t)(mb / denom + 0.5f); if (b9 > 511u) b9 = 511u;
                v = r9 | (g9 << 9u) | (b9 << 18u) | ((uint32_t)se << 27u);
            }
            memcpy(dst, &v, 4u);
            break;
        }
        case X3D_FMT_R16_FLOAT:
        case X3D_FMT_RG16_FLOAT:
        case X3D_FMT_RGBA16_FLOAT: {
            int n = (fmt == X3D_FMT_R16_FLOAT) ? 1 : ((fmt == X3D_FMT_RG16_FLOAT) ? 2 : 4);
            for (int c = 0; c < n; ++c) {
                uint16_t hv = x3d_f32_to_f16(rgba[c]);
                memcpy(dst + c * 2, &hv, 2u);
            }
            break;
        }
        case X3D_FMT_R32_FLOAT:
        case X3D_FMT_DEPTH24_PLUS:
        case X3D_FMT_DEPTH32_FLOAT:
            memcpy(dst, &rgba[0], 4u);
            break;
        case X3D_FMT_RG32_FLOAT:
            memcpy(dst, rgba, 8u);
            break;
        case X3D_FMT_RGBA32_FLOAT:
            memcpy(dst, rgba, 16u);
            break;
        case X3D_FMT_DEPTH16_UNORM: {
            float d = rgba[0] < 0.0f ? 0.0f : (rgba[0] > 1.0f ? 1.0f : rgba[0]);
            uint16_t u16 = (uint16_t)(d * 65535.0f + 0.5f);
            memcpy(dst, &u16, 2u);
            break;
        }
        default:
            break;
    }
}

static void convert_one_pixel_to_rhi(const uint8_t *src, X3dGLenum format, X3dGLenum type,
                                     X3dTextureFormat dst_fmt, bool premul_alpha, uint8_t *dst)
{
    if (dst_fmt == X3D_FMT_DEPTH24_PLUS_STENCIL8) {
        if (type == GL_UNSIGNED_INT_24_8) {
            uint32_t v; memcpy(&v, src, 4u);
            uint32_t d24 = (v >> 8u) & 0xFFFFFFu;
            uint32_t s8  = v & 0xFFu;
            uint32_t packed = d24 | (s8 << 24u);
            memcpy(dst, &packed, 4u);
        }
        return;
    }
    if (dst_fmt == X3D_FMT_DEPTH32_FLOAT_STENCIL8) {
        if (type == GL_FLOAT_32_UNSIGNED_INT_24_8_REV) {
            memcpy(dst, src, 8u);
        }
        return;
    }
    if (rhi_fmt_is_integer(dst_fmt)) {
        if (type == GL_UNSIGNED_INT_2_10_10_10_REV && dst_fmt == X3D_FMT_RGB10A2_UINT) {
            memcpy(dst, src, 4u);
            return;
        }
        uint32_t comps = 0u; bool ii = false, ids = false;
        src_format_info(format, &comps, &ii, &ids);
        if (rhi_fmt_is_signed_int(dst_fmt)) {
            int32_t iv[4] = {0, 0, 0, 1};
            for (uint32_t c = 0u; c < comps; ++c) {
                if (type == GL_BYTE) iv[c] = (int8_t)src[c];
                else if (type == GL_SHORT) { int16_t s; memcpy(&s, src + c * 2u, 2u); iv[c] = s; }
                else if (type == GL_INT)   { memcpy(&iv[c], src + c * 4u, 4u); }
            }
            switch (dst_fmt) {
                case X3D_FMT_R8_SINT:     dst[0] = (uint8_t)(int8_t)iv[0]; break;
                case X3D_FMT_RG8_SINT:    dst[0] = (uint8_t)(int8_t)iv[0]; dst[1] = (uint8_t)(int8_t)iv[1]; break;
                case X3D_FMT_RGBA8_SINT:  for (int i = 0; i < 4; ++i) dst[i] = (uint8_t)(int8_t)iv[i]; break;
                case X3D_FMT_R16_SINT:    { int16_t s = (int16_t)iv[0]; memcpy(dst, &s, 2u); break; }
                case X3D_FMT_RG16_SINT:   for (int i = 0; i < 2; ++i) { int16_t s = (int16_t)iv[i]; memcpy(dst + i * 2, &s, 2u); } break;
                case X3D_FMT_RGBA16_SINT: for (int i = 0; i < 4; ++i) { int16_t s = (int16_t)iv[i]; memcpy(dst + i * 2, &s, 2u); } break;
                case X3D_FMT_R32_SINT:    memcpy(dst, &iv[0], 4u); break;
                case X3D_FMT_RG32_SINT:   memcpy(dst, iv, 8u); break;
                case X3D_FMT_RGBA32_SINT: memcpy(dst, iv, 16u); break;
                default: break;
            }
        } else {
            uint32_t uv[4] = {0u, 0u, 0u, 1u};
            for (uint32_t c = 0u; c < comps; ++c) {
                if (type == GL_UNSIGNED_BYTE) uv[c] = src[c];
                else if (type == GL_UNSIGNED_SHORT) { uint16_t s; memcpy(&s, src + c * 2u, 2u); uv[c] = s; }
                else if (type == GL_UNSIGNED_INT)   { memcpy(&uv[c], src + c * 4u, 4u); }
            }
            switch (dst_fmt) {
                case X3D_FMT_R8_UINT:     dst[0] = (uint8_t)uv[0]; break;
                case X3D_FMT_RG8_UINT:    dst[0] = (uint8_t)uv[0]; dst[1] = (uint8_t)uv[1]; break;
                case X3D_FMT_RGBA8_UINT:  for (int i = 0; i < 4; ++i) dst[i] = (uint8_t)uv[i]; break;
                case X3D_FMT_R16_UINT:    { uint16_t s = (uint16_t)uv[0]; memcpy(dst, &s, 2u); break; }
                case X3D_FMT_RG16_UINT:   for (int i = 0; i < 2; ++i) { uint16_t s = (uint16_t)uv[i]; memcpy(dst + i * 2, &s, 2u); } break;
                case X3D_FMT_RGBA16_UINT: for (int i = 0; i < 4; ++i) { uint16_t s = (uint16_t)uv[i]; memcpy(dst + i * 2, &s, 2u); } break;
                case X3D_FMT_R32_UINT:    memcpy(dst, &uv[0], 4u); break;
                case X3D_FMT_RG32_UINT:   memcpy(dst, uv, 8u); break;
                case X3D_FMT_RGBA32_UINT: memcpy(dst, uv, 16u); break;
                default: break;
            }
        }
        return;
    }

    float rgba[4];
    decode_src_rgba_f(src, format, type, rgba);
    if (premul_alpha && !x3d_format_is_depth_stencil(dst_fmt)) {
        rgba[0] *= rgba[3];
        rgba[1] *= rgba[3];
        rgba[2] *= rgba[3];
    }
    encode_rhi_pixel_f(dst, dst_fmt, rgba);
}

static bool unpack_pixels_to_rhi(X3dGlContext *ctx, uint32_t w, uint32_t h, uint32_t d,
                                 bool is_3d_op, X3dGLenum format, X3dGLenum type,
                                 const void *pixels, size_t pixels_byte_len,
                                 X3dTextureFormat dst_fmt, uint8_t *dst_buf)
{
    uint32_t dst_bpp = x3d_format_bytes_per_pixel(dst_fmt);
    if (dst_bpp == 0u) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return false; }
    size_t dst_total = (size_t)w * (size_t)h * (size_t)d * (size_t)dst_bpp;
    if (w == 0u || h == 0u || d == 0u) return true;

    const uint8_t *src_base = NULL;
    size_t src_avail = 0u;
    if (ctx->cfg.is_webgl2 && ctx->bound_pixel_unpack_buffer != 0u) {
        X3dGlesBuffer *pbo = x3d_gles_get_buffer(ctx, ctx->bound_pixel_unpack_buffer);
        if (!pbo || !pbo->shadow) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return false; }
        size_t pbo_off = (size_t)(uintptr_t)pixels;
        if (pbo_off > pbo->size) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return false; }
        if (pbo->rhi_buf && ctx->dev->ops->read_buffer) {
            x3d_gles_flush_commands(ctx, true);
            (void)ctx->dev->ops->read_buffer(ctx->dev, pbo->rhi_buf, 0u, pbo->shadow, pbo->size);
        }
        src_base = pbo->shadow + pbo_off;
        src_avail = pbo->size - pbo_off;
    } else {
        if (!pixels) {
            memset(dst_buf, 0, dst_total);
            return true;
        }
        src_base = (const uint8_t *)pixels;
        src_avail = pixels_byte_len;
    }

    uint32_t src_bpp = src_pixel_bytes(format, type);
    if (src_bpp == 0u) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return false; }

    bool use_w2_store = ctx->cfg.is_webgl2;
    uint32_t row_len = (use_w2_store && ctx->unpack.row_length > 0) ? (uint32_t)ctx->unpack.row_length : w;
    uint32_t img_h   = (use_w2_store && is_3d_op && ctx->unpack.image_height > 0) ? (uint32_t)ctx->unpack.image_height : h;
    uint32_t skip_px = use_w2_store ? (uint32_t)ctx->unpack.skip_pixels : 0u;
    uint32_t skip_rw = use_w2_store ? (uint32_t)ctx->unpack.skip_rows : 0u;
    uint32_t skip_im = (use_w2_store && is_3d_op) ? (uint32_t)ctx->unpack.skip_images : 0u;

    if (skip_px + w > row_len && ctx->unpack.row_length > 0) {
        /* Allowed in GLES 3.0 as long as total byte span fits in buffer */
    }

    size_t align = (size_t)ctx->unpack.alignment;
    size_t raw_row = (size_t)row_len * (size_t)src_bpp;
    size_t row_stride = (raw_row + align - 1u) & ~(align - 1u);
    size_t img_stride = row_stride * (size_t)img_h;

    size_t first_off = (size_t)skip_im * img_stride + (size_t)skip_rw * row_stride + (size_t)skip_px * (size_t)src_bpp;
    size_t needed = first_off + (size_t)(d - 1u) * img_stride + (size_t)(h - 1u) * row_stride + (size_t)w * (size_t)src_bpp;
    if (src_avail < needed) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION);
        return false;
    }

    bool flip_y = ctx->unpack.flip_y;
    bool premul = ctx->unpack.premultiply_alpha && !rhi_fmt_is_integer(dst_fmt) && !x3d_format_is_depth_stencil(dst_fmt);

    /* Fast path: RGBA8 -> RGBA8 without premultiply */
    bool direct_rgba8 = (format == GL_RGBA && type == GL_UNSIGNED_BYTE &&
                         (dst_fmt == X3D_FMT_RGBA8_UNORM || dst_fmt == X3D_FMT_RGBA8_UNORM_SRGB) && !premul);

    size_t dst_row_bytes = (size_t)w * (size_t)dst_bpp;
    size_t dst_img_bytes = dst_row_bytes * (size_t)h;

    for (uint32_t z = 0u; z < d; ++z) {
        const uint8_t *src_img = src_base + first_off + (size_t)z * img_stride;
        uint8_t *dst_img = dst_buf + (size_t)z * dst_img_bytes;
        for (uint32_t y = 0u; y < h; ++y) {
            uint32_t sy = flip_y ? (h - 1u - y) : y;
            const uint8_t *src_row = src_img + (size_t)sy * row_stride;
            uint8_t *dst_row = dst_img + (size_t)y * dst_row_bytes;
            if (direct_rgba8) {
                memcpy(dst_row, src_row, dst_row_bytes);
            } else {
                for (uint32_t x = 0u; x < w; ++x) {
                    convert_one_pixel_to_rhi(src_row + (size_t)x * src_bpp, format, type,
                                             dst_fmt, premul, dst_row + (size_t)x * dst_bpp);
                }
            }
        }
    }
    return true;
}

/* ==========================================================================
 * Texture RHI Backing Synchronization & Upload Entry Points
 * ========================================================================== */

static X3dTextureDim gl_target_to_rhi_dim(X3dGLenum target)
{
    switch (target) {
        case GL_TEXTURE_CUBE_MAP: return X3D_TEX_DIM_RHI_CUBE;
        case GL_TEXTURE_3D:       return X3D_TEX_DIM_RHI_3D;
        case GL_TEXTURE_2D_ARRAY: return X3D_TEX_DIM_RHI_2D_ARRAY;
        default:                  return X3D_TEX_DIM_RHI_2D;
    }
}

static uint32_t compute_valid_mip_chain(const X3dGlesTexture *t)
{
    if (t->immutable) return t->immutable_levels ? t->immutable_levels : 1u;
    uint32_t faces = (t->target == GL_TEXTURE_CUBE_MAP) ? 6u : 1u;
    const X3dGlesMipImage *b0 = &t->mips[0][0];
    if (!b0->defined || b0->width == 0u || b0->height == 0u || b0->depth == 0u) return 0u;
    if (t->target == GL_TEXTURE_CUBE_MAP && b0->width != b0->height) return 0u;
    for (uint32_t f = 1u; f < faces; ++f) {
        const X3dGlesMipImage *bf = &t->mips[f][0];
        if (!bf->defined || bf->width != b0->width || bf->height != b0->height ||
            bf->rhi_format != b0->rhi_format) {
            return 0u;
        }
    }

    uint32_t max_dim = b0->width > b0->height ? b0->width : b0->height;
    if (t->target == GL_TEXTURE_3D && b0->depth > max_dim) max_dim = b0->depth;
    uint32_t max_possible = 1u;
    while ((max_dim >> max_possible) > 0u && max_possible < X3D_GLES_MAX_MIP_LEVELS) {
        max_possible++;
    }

    uint32_t valid = 1u;
    for (uint32_t m = 1u; m < max_possible; ++m) {
        uint32_t ew = mip_dim_u32(b0->width, m);
        uint32_t eh = mip_dim_u32(b0->height, m);
        uint32_t ed = (t->target == GL_TEXTURE_3D) ? mip_dim_u32(b0->depth, m) : b0->depth;
        bool ok = true;
        for (uint32_t f = 0u; f < faces; ++f) {
            const X3dGlesMipImage *im = &t->mips[f][m];
            if (!im->defined || im->width != ew || im->height != eh || im->depth != ed ||
                im->rhi_format != b0->rhi_format) {
                ok = false; break;
            }
        }
        if (!ok) break;
        valid++;
    }
    return valid;
}

static void sync_texture_rhi_full(X3dGlContext *ctx, X3dGlesTexture *t)
{
    uint32_t mips = compute_valid_mip_chain(t);
    if (mips == 0u) {
        if (t->rhi_tex) {
            x3d_gles_flush_if_in_flight(ctx, t->last_used_epoch);
            ctx->dev->ops->destroy_texture(ctx->dev, t->rhi_tex);
            t->rhi_tex = NULL;
        }
        t->rhi_mip_count = 0u;
        return;
    }

    const X3dGlesMipImage *b0 = &t->mips[0][0];
    X3dTextureDim dim = gl_target_to_rhi_dim(t->target);
    uint32_t layers = (t->target == GL_TEXTURE_CUBE_MAP) ? 6u : b0->depth;

    bool need_recreate = (!t->rhi_tex || t->rhi_dim != dim || t->rhi_format != b0->rhi_format ||
                          t->rhi_w != b0->width || t->rhi_h != b0->height ||
                          t->rhi_depth_layers != layers || t->rhi_mip_count != mips);
    if (need_recreate) {
        if (ctx->pass_open) x3d_gles_end_pass(ctx);
        x3d_gles_flush_if_in_flight(ctx, t->last_used_epoch);
        if (t->rhi_tex) {
            ctx->dev->ops->destroy_texture(ctx->dev, t->rhi_tex);
            t->rhi_tex = NULL;
        }
        X3dTextureDesc td;
        memset(&td, 0, sizeof(td));
        td.dim = dim;
        td.format = b0->rhi_format;
        td.width = b0->width;
        td.height = b0->height;
        td.depth_or_array_layers = layers;
        td.mip_level_count = mips;
        td.sample_count = 1u;
        td.usage = X3D_TEX_SAMPLED | X3D_TEX_COPY_SRC | X3D_TEX_COPY_DST;
        if (rhi_fmt_is_color_renderable(ctx, b0->rhi_format) || x3d_format_is_depth_stencil(b0->rhi_format)) {
            td.usage |= X3D_TEX_RENDER_ATTACHMENT;
        }
        if (ctx->dev->ops->create_texture(ctx->dev, &td, &t->rhi_tex) != X3D_OK || !t->rhi_tex) {
            t->rhi_mip_count = 0u;
            return;
        }
        t->rhi_dim = dim;
        t->rhi_format = b0->rhi_format;
        t->rhi_w = b0->width;
        t->rhi_h = b0->height;
        t->rhi_depth_layers = layers;
        t->rhi_mip_count = mips;
    }

    if (ctx->pass_open) x3d_gles_end_pass(ctx);
    uint32_t faces = (t->target == GL_TEXTURE_CUBE_MAP) ? 6u : 1u;
    uint32_t bpp = x3d_format_bytes_per_pixel(b0->rhi_format);
    for (uint32_t m = 0u; m < mips; ++m) {
        for (uint32_t f = 0u; f < faces; ++f) {
            const X3dGlesMipImage *im = &t->mips[f][m];
            if (!im->defined || !im->data) continue;
            uint32_t bpr = bpp ? im->width * bpp : 0u;
            uint32_t slice = (t->target == GL_TEXTURE_CUBE_MAP) ? f : 0u;
            uint32_t dl = (t->target == GL_TEXTURE_CUBE_MAP) ? 1u : im->depth;
            (void)ctx->dev->ops->write_texture(ctx->dev, t->rhi_tex, m, 0u, 0u, slice,
                                               im->width, im->height, dl, im->data, bpr, im->height);
        }
    }
}

static bool alloc_mip_storage(X3dGlContext *ctx, X3dGlesMipImage *im, uint32_t w, uint32_t h, uint32_t d,
                              X3dGLenum gl_intfmt, X3dTextureFormat rhi_fmt, size_t explicit_bytes)
{
    uint32_t bpp = x3d_format_bytes_per_pixel(rhi_fmt);
    size_t nbytes = explicit_bytes ? explicit_bytes : ((size_t)w * (size_t)h * (size_t)d * (size_t)bpp);
    size_t alloc_sz = nbytes ? nbytes : 16u;
    if (alloc_sz > im->data_cap || !im->data) {
        uint8_t *nd = (uint8_t *)x3d_realloc(&ctx->alloc, im->data, im->data_cap, alloc_sz);
        if (!nd) { x3d_gles_set_error(ctx, GL_OUT_OF_MEMORY); return false; }
        im->data = nd;
        im->data_cap = alloc_sz;
    }
    memset(im->data, 0, alloc_sz);
    im->defined = true;
    im->width = w;
    im->height = h;
    im->depth = d;
    im->internal_format = gl_intfmt;
    im->rhi_format = rhi_fmt;
    im->data_bytes = nbytes;
    return true;
}

static bool resolve_2d_upload_face(const X3dGlContext *ctx, X3dGLenum target,
                                   X3dGLenum *out_bind_target, uint32_t *out_face)
{
    (void)ctx;
    if (target == GL_TEXTURE_2D) {
        *out_bind_target = GL_TEXTURE_2D; *out_face = 0u; return true;
    }
    if (target >= GL_TEXTURE_CUBE_MAP_POSITIVE_X && target <= GL_TEXTURE_CUBE_MAP_NEGATIVE_Z) {
        *out_bind_target = GL_TEXTURE_CUBE_MAP;
        *out_face = target - GL_TEXTURE_CUBE_MAP_POSITIVE_X;
        return true;
    }
    return false;
}

void x3d_gl_tex_storage_2d(X3dGlContext *ctx, X3dGLenum target, X3dGLsizei levels,
                           X3dGLenum internalformat, X3dGLsizei width, X3dGLsizei height)
{
    if (!ctx || ctx->context_lost) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    if (target != GL_TEXTURE_2D && target != GL_TEXTURE_CUBE_MAP) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM); return;
    }
    if (levels < 1 || width < 1 || height < 1 ||
        (target == GL_TEXTURE_CUBE_MAP && width != height)) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE); return;
    }
    uint32_t max_sz = (target == GL_TEXTURE_CUBE_MAP) ? ctx->caps.max_texture_cube : ctx->caps.max_texture_2d;
    if ((uint32_t)width > max_sz || (uint32_t)height > max_sz) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE); return;
    }
    uint32_t max_dim = (uint32_t)(width > height ? width : height);
    uint32_t max_lv = 1u;
    while ((max_dim >> max_lv) > 0u) max_lv++;
    if ((uint32_t)levels > max_lv || levels > X3D_GLES_MAX_MIP_LEVELS) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
    }
    X3dGlesTexture *t = x3d_gles_bound_texture(ctx, target, NULL);
    if (!t || t->immutable) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }

    X3dTextureFormat rhi_fmt = X3D_FMT_UNDEFINED;
    if (!resolve_sized_storage_format(ctx, internalformat, &rhi_fmt)) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM); return;
    }

    uint32_t faces = (target == GL_TEXTURE_CUBE_MAP) ? 6u : 1u;
    for (uint32_t m = 0u; m < (uint32_t)levels; ++m) {
        uint32_t mw = mip_dim_u32((uint32_t)width, m);
        uint32_t mh = mip_dim_u32((uint32_t)height, m);
        for (uint32_t f = 0u; f < faces; ++f) {
            if (!alloc_mip_storage(ctx, &t->mips[f][m], mw, mh, 1u, internalformat, rhi_fmt, 0u)) return;
        }
    }
    t->immutable = true;
    t->immutable_levels = (uint32_t)levels;
    sync_texture_rhi_full(ctx, t);
}

void x3d_gl_tex_storage_3d(X3dGlContext *ctx, X3dGLenum target, X3dGLsizei levels,
                           X3dGLenum internalformat, X3dGLsizei width, X3dGLsizei height, X3dGLsizei depth)
{
    if (!ctx || ctx->context_lost) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    if (target != GL_TEXTURE_3D && target != GL_TEXTURE_2D_ARRAY) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM); return;
    }
    if (levels < 1 || width < 1 || height < 1 || depth < 1) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE); return;
    }
    uint32_t max_xy = (target == GL_TEXTURE_3D) ? ctx->caps.max_texture_3d : ctx->caps.max_texture_2d;
    uint32_t max_z  = (target == GL_TEXTURE_3D) ? ctx->caps.max_texture_3d : ctx->caps.max_array_layers;
    if ((uint32_t)width > max_xy || (uint32_t)height > max_xy || (uint32_t)depth > max_z) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE); return;
    }
    uint32_t max_dim = (uint32_t)(width > height ? width : height);
    if (target == GL_TEXTURE_3D && (uint32_t)depth > max_dim) max_dim = (uint32_t)depth;
    uint32_t max_lv = 1u;
    while ((max_dim >> max_lv) > 0u) max_lv++;
    if ((uint32_t)levels > max_lv || levels > X3D_GLES_MAX_MIP_LEVELS) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
    }
    X3dGlesTexture *t = x3d_gles_bound_texture(ctx, target, NULL);
    if (!t || t->immutable) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }

    X3dTextureFormat rhi_fmt = X3D_FMT_UNDEFINED;
    if (!resolve_sized_storage_format(ctx, internalformat, &rhi_fmt)) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM); return;
    }
    if (target == GL_TEXTURE_3D && x3d_format_is_depth_stencil(rhi_fmt)) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
    }

    for (uint32_t m = 0u; m < (uint32_t)levels; ++m) {
        uint32_t mw = mip_dim_u32((uint32_t)width, m);
        uint32_t mh = mip_dim_u32((uint32_t)height, m);
        uint32_t md = (target == GL_TEXTURE_3D) ? mip_dim_u32((uint32_t)depth, m) : (uint32_t)depth;
        if (!alloc_mip_storage(ctx, &t->mips[0][m], mw, mh, md, internalformat, rhi_fmt, 0u)) return;
    }
    t->immutable = true;
    t->immutable_levels = (uint32_t)levels;
    sync_texture_rhi_full(ctx, t);
}

void x3d_gl_tex_image_2d(X3dGlContext *ctx, X3dGLenum target, X3dGLint level, X3dGLint internalformat,
                         X3dGLsizei width, X3dGLsizei height, X3dGLint border,
                         X3dGLenum format, X3dGLenum type, const void *pixels, size_t pixels_byte_len)
{
    if (!ctx || ctx->context_lost) return;
    X3dGLenum bind_tgt = 0u; uint32_t face = 0u;
    if (!resolve_2d_upload_face(ctx, target, &bind_tgt, &face)) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM); return;
    }
    if (border != 0 || level < 0 || level >= X3D_GLES_MAX_MIP_LEVELS || width < 0 || height < 0) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE); return;
    }
    uint32_t max_sz = (bind_tgt == GL_TEXTURE_CUBE_MAP) ? ctx->caps.max_texture_cube : ctx->caps.max_texture_2d;
    if ((uint32_t)width > (max_sz >> level) && (max_sz >> level) > 0u) {
        if ((uint32_t)width > max_sz || (uint32_t)height > max_sz) {
            x3d_gles_set_error(ctx, GL_INVALID_VALUE); return;
        }
    } else if ((uint32_t)width > max_sz || (uint32_t)height > max_sz) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE); return;
    }
    if (bind_tgt == GL_TEXTURE_CUBE_MAP && width != height) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE); return;
    }
    X3dGlesTexture *t = x3d_gles_bound_texture(ctx, bind_tgt, NULL);
    if (!t || t->immutable) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }

    X3dTextureFormat rhi_fmt = X3D_FMT_UNDEFINED;
    X3dGLenum err = resolve_tex_upload_combo(ctx, (X3dGLenum)internalformat, format, type, false, X3D_FMT_UNDEFINED, &rhi_fmt);
    if (err != GL_NO_ERROR) { x3d_gles_set_error(ctx, err); return; }
    if (x3d_format_is_depth_stencil(rhi_fmt) && (bind_tgt != GL_TEXTURE_2D || (!ctx->cfg.is_webgl2 && level != 0))) {
        if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    }

    uint32_t bpp = x3d_format_bytes_per_pixel(rhi_fmt);
    size_t dst_bytes = (size_t)width * (size_t)height * (size_t)bpp;
    uint8_t *tmp = dst_bytes ? x3d_gles_scratch(ctx, dst_bytes) : NULL;
    if (dst_bytes && !tmp) { x3d_gles_set_error(ctx, GL_OUT_OF_MEMORY); return; }

    if (!unpack_pixels_to_rhi(ctx, (uint32_t)width, (uint32_t)height, 1u, false,
                              format, type, pixels, pixels_byte_len, rhi_fmt, tmp)) {
        return;
    }
    X3dGlesMipImage *im = &t->mips[face][level];
    if (!alloc_mip_storage(ctx, im, (uint32_t)width, (uint32_t)height, 1u, (X3dGLenum)internalformat, rhi_fmt, dst_bytes)) {
        return;
    }
    if (dst_bytes) memcpy(im->data, tmp, dst_bytes);
    t->gpu_modified = false;
    sync_texture_rhi_full(ctx, t);
}

void x3d_gl_tex_sub_image_2d(X3dGlContext *ctx, X3dGLenum target, X3dGLint level,
                             X3dGLint xoffset, X3dGLint yoffset, X3dGLsizei width, X3dGLsizei height,
                             X3dGLenum format, X3dGLenum type, const void *pixels, size_t pixels_byte_len)
{
    if (!ctx || ctx->context_lost) return;
    X3dGLenum bind_tgt = 0u; uint32_t face = 0u;
    if (!resolve_2d_upload_face(ctx, target, &bind_tgt, &face)) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM); return;
    }
    if (level < 0 || level >= X3D_GLES_MAX_MIP_LEVELS || xoffset < 0 || yoffset < 0 || width < 0 || height < 0) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE); return;
    }
    X3dGlesTexture *t = x3d_gles_bound_texture(ctx, bind_tgt, NULL);
    if (!t) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    X3dGlesMipImage *im = &t->mips[face][level];
    if (!im->defined) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    if ((uint32_t)xoffset > im->width || (uint32_t)width > im->width - (uint32_t)xoffset ||
        (uint32_t)yoffset > im->height || (uint32_t)height > im->height - (uint32_t)yoffset) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE); return;
    }
    if (!pixels && !(ctx->cfg.is_webgl2 && ctx->bound_pixel_unpack_buffer != 0u) && width > 0 && height > 0) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE); return;
    }

    X3dTextureFormat rhi_fmt = im->rhi_format;
    X3dGLenum err = resolve_tex_upload_combo(ctx, im->internal_format, format, type, true, im->rhi_format, &rhi_fmt);
    if (err != GL_NO_ERROR) { x3d_gles_set_error(ctx, err); return; }
    if (width == 0 || height == 0) return;

    uint32_t bpp = x3d_format_bytes_per_pixel(rhi_fmt);
    size_t sub_bytes = (size_t)width * (size_t)height * (size_t)bpp;
    uint8_t *tmp = x3d_gles_scratch(ctx, sub_bytes);
    if (!tmp) { x3d_gles_set_error(ctx, GL_OUT_OF_MEMORY); return; }

    if (!unpack_pixels_to_rhi(ctx, (uint32_t)width, (uint32_t)height, 1u, false,
                              format, type, pixels, pixels_byte_len, rhi_fmt, tmp)) {
        return;
    }
    for (uint32_t y = 0u; y < (uint32_t)height; ++y) {
        size_t dst_off = ((size_t)((uint32_t)yoffset + y) * im->width + (uint32_t)xoffset) * bpp;
        memcpy(im->data + dst_off, tmp + (size_t)y * (uint32_t)width * bpp, (size_t)width * bpp);
    }
    if (t->rhi_tex && (uint32_t)level < t->rhi_mip_count) {
        if (ctx->pass_open) x3d_gles_end_pass(ctx);
        uint32_t slice = (bind_tgt == GL_TEXTURE_CUBE_MAP) ? face : 0u;
        (void)ctx->dev->ops->write_texture(ctx->dev, t->rhi_tex, (uint32_t)level,
                                           (uint32_t)xoffset, (uint32_t)yoffset, slice,
                                           (uint32_t)width, (uint32_t)height, 1u,
                                           tmp, (uint32_t)width * bpp, (uint32_t)height);
    }
}

void x3d_gl_tex_image_3d(X3dGlContext *ctx, X3dGLenum target, X3dGLint level, X3dGLint internalformat,
                         X3dGLsizei width, X3dGLsizei height, X3dGLsizei depth, X3dGLint border,
                         X3dGLenum format, X3dGLenum type, const void *pixels, size_t pixels_byte_len)
{
    if (!ctx || ctx->context_lost) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    if (target != GL_TEXTURE_3D && target != GL_TEXTURE_2D_ARRAY) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM); return;
    }
    if (border != 0 || level < 0 || level >= X3D_GLES_MAX_MIP_LEVELS || width < 0 || height < 0 || depth < 0) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE); return;
    }
    uint32_t max_xy = (target == GL_TEXTURE_3D) ? ctx->caps.max_texture_3d : ctx->caps.max_texture_2d;
    uint32_t max_z  = (target == GL_TEXTURE_3D) ? ctx->caps.max_texture_3d : ctx->caps.max_array_layers;
    if ((uint32_t)width > max_xy || (uint32_t)height > max_xy || (uint32_t)depth > max_z) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE); return;
    }
    X3dGlesTexture *t = x3d_gles_bound_texture(ctx, target, NULL);
    if (!t || t->immutable) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }

    X3dTextureFormat rhi_fmt = X3D_FMT_UNDEFINED;
    X3dGLenum err = resolve_tex_upload_combo(ctx, (X3dGLenum)internalformat, format, type, false, X3D_FMT_UNDEFINED, &rhi_fmt);
    if (err != GL_NO_ERROR) { x3d_gles_set_error(ctx, err); return; }
    if (target == GL_TEXTURE_3D && x3d_format_is_depth_stencil(rhi_fmt)) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
    }

    uint32_t bpp = x3d_format_bytes_per_pixel(rhi_fmt);
    size_t dst_bytes = (size_t)width * (size_t)height * (size_t)depth * (size_t)bpp;
    uint8_t *tmp = dst_bytes ? x3d_gles_scratch(ctx, dst_bytes) : NULL;
    if (dst_bytes && !tmp) { x3d_gles_set_error(ctx, GL_OUT_OF_MEMORY); return; }

    if (!unpack_pixels_to_rhi(ctx, (uint32_t)width, (uint32_t)height, (uint32_t)depth, true,
                              format, type, pixels, pixels_byte_len, rhi_fmt, tmp)) {
        return;
    }
    X3dGlesMipImage *im = &t->mips[0][level];
    if (!alloc_mip_storage(ctx, im, (uint32_t)width, (uint32_t)height, (uint32_t)depth,
                           (X3dGLenum)internalformat, rhi_fmt, dst_bytes)) {
        return;
    }
    if (dst_bytes) memcpy(im->data, tmp, dst_bytes);
    t->gpu_modified = false;
    sync_texture_rhi_full(ctx, t);
}

void x3d_gl_tex_sub_image_3d(X3dGlContext *ctx, X3dGLenum target, X3dGLint level,
                             X3dGLint xoffset, X3dGLint yoffset, X3dGLint zoffset,
                             X3dGLsizei width, X3dGLsizei height, X3dGLsizei depth,
                             X3dGLenum format, X3dGLenum type, const void *pixels, size_t pixels_byte_len)
{
    if (!ctx || ctx->context_lost) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    if (target != GL_TEXTURE_3D && target != GL_TEXTURE_2D_ARRAY) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM); return;
    }
    if (level < 0 || level >= X3D_GLES_MAX_MIP_LEVELS ||
        xoffset < 0 || yoffset < 0 || zoffset < 0 || width < 0 || height < 0 || depth < 0) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE); return;
    }
    X3dGlesTexture *t = x3d_gles_bound_texture(ctx, target, NULL);
    if (!t) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    X3dGlesMipImage *im = &t->mips[0][level];
    if (!im->defined) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    if ((uint32_t)xoffset > im->width || (uint32_t)width > im->width - (uint32_t)xoffset ||
        (uint32_t)yoffset > im->height || (uint32_t)height > im->height - (uint32_t)yoffset ||
        (uint32_t)zoffset > im->depth || (uint32_t)depth > im->depth - (uint32_t)zoffset) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE); return;
    }
    if (!pixels && ctx->bound_pixel_unpack_buffer == 0u && width > 0 && height > 0 && depth > 0) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE); return;
    }

    X3dTextureFormat rhi_fmt = im->rhi_format;
    X3dGLenum err = resolve_tex_upload_combo(ctx, im->internal_format, format, type, true, im->rhi_format, &rhi_fmt);
    if (err != GL_NO_ERROR) { x3d_gles_set_error(ctx, err); return; }
    if (width == 0 || height == 0 || depth == 0) return;

    uint32_t bpp = x3d_format_bytes_per_pixel(rhi_fmt);
    size_t sub_bytes = (size_t)width * (size_t)height * (size_t)depth * (size_t)bpp;
    uint8_t *tmp = x3d_gles_scratch(ctx, sub_bytes);
    if (!tmp) { x3d_gles_set_error(ctx, GL_OUT_OF_MEMORY); return; }

    if (!unpack_pixels_to_rhi(ctx, (uint32_t)width, (uint32_t)height, (uint32_t)depth, true,
                              format, type, pixels, pixels_byte_len, rhi_fmt, tmp)) {
        return;
    }
    size_t slice_bytes = (size_t)width * (size_t)height * bpp;
    for (uint32_t z = 0u; z < (uint32_t)depth; ++z) {
        for (uint32_t y = 0u; y < (uint32_t)height; ++y) {
            size_t dst_off = (((size_t)((uint32_t)zoffset + z) * im->height + ((uint32_t)yoffset + y)) * im->width + (uint32_t)xoffset) * bpp;
            memcpy(im->data + dst_off, tmp + (size_t)z * slice_bytes + (size_t)y * (uint32_t)width * bpp, (size_t)width * bpp);
        }
    }
    if (t->rhi_tex && (uint32_t)level < t->rhi_mip_count) {
        if (ctx->pass_open) x3d_gles_end_pass(ctx);
        (void)ctx->dev->ops->write_texture(ctx->dev, t->rhi_tex, (uint32_t)level,
                                           (uint32_t)xoffset, (uint32_t)yoffset, (uint32_t)zoffset,
                                           (uint32_t)width, (uint32_t)height, (uint32_t)depth,
                                           tmp, (uint32_t)width * bpp, (uint32_t)height);
    }
}

static bool resolve_compressed_fmt(const X3dGlContext *ctx, X3dGLenum internalfmt,
                                   X3dTextureFormat *out_rhi, uint32_t *out_block_bytes)
{
    switch (internalfmt) {
        case GL_COMPRESSED_RGB_S3TC_DXT1_EXT:
        case GL_COMPRESSED_RGBA_S3TC_DXT1_EXT:
            if (!ctx->caps.supports_bc_compression) return false;
            *out_rhi = X3D_FMT_BC1_RGBA_UNORM; *out_block_bytes = 8u; return true;
        case GL_COMPRESSED_SRGB_S3TC_DXT1_EXT:
        case GL_COMPRESSED_SRGB_ALPHA_S3TC_DXT1_EXT:
            if (!ctx->caps.supports_bc_compression) return false;
            *out_rhi = X3D_FMT_BC1_RGBA_UNORM_SRGB; *out_block_bytes = 8u; return true;
        case GL_COMPRESSED_RGBA_S3TC_DXT3_EXT:
            if (!ctx->caps.supports_bc_compression) return false;
            *out_rhi = X3D_FMT_BC2_RGBA_UNORM; *out_block_bytes = 16u; return true;
        case GL_COMPRESSED_RGBA_S3TC_DXT5_EXT:
            if (!ctx->caps.supports_bc_compression) return false;
            *out_rhi = X3D_FMT_BC3_RGBA_UNORM; *out_block_bytes = 16u; return true;
        case GL_COMPRESSED_RGBA_BPTC_UNORM_EXT:
            if (!ctx->caps.supports_bc_compression) return false;
            *out_rhi = X3D_FMT_BC7_RGBA_UNORM; *out_block_bytes = 16u; return true;
        case GL_COMPRESSED_RGB8_ETC2:
            if (!ctx->caps.supports_etc2_compression) return false;
            *out_rhi = X3D_FMT_ETC2_RGB8_UNORM; *out_block_bytes = 8u; return true;
        case GL_COMPRESSED_SRGB8_ETC2:
            if (!ctx->caps.supports_etc2_compression) return false;
            *out_rhi = X3D_FMT_ETC2_RGB8_UNORM_SRGB; *out_block_bytes = 8u; return true;
        case GL_COMPRESSED_RGBA8_ETC2_EAC:
            if (!ctx->caps.supports_etc2_compression) return false;
            *out_rhi = X3D_FMT_ETC2_RGBA8_UNORM; *out_block_bytes = 16u; return true;
        case GL_COMPRESSED_SRGB8_ALPHA8_ETC2_EAC:
            if (!ctx->caps.supports_etc2_compression) return false;
            *out_rhi = X3D_FMT_ETC2_RGBA8_UNORM_SRGB; *out_block_bytes = 16u; return true;
        case GL_COMPRESSED_RGBA_ASTC_4x4_KHR:
            if (!ctx->caps.supports_astc_compression) return false;
            *out_rhi = X3D_FMT_ASTC_4X4_UNORM; *out_block_bytes = 16u; return true;
        case GL_COMPRESSED_SRGB8_ALPHA8_ASTC_4x4_KHR:
            if (!ctx->caps.supports_astc_compression) return false;
            *out_rhi = X3D_FMT_ASTC_4X4_UNORM_SRGB; *out_block_bytes = 16u; return true;
        default:
            return false;
    }
}

void x3d_gl_compressed_tex_image_2d(X3dGlContext *ctx, X3dGLenum target, X3dGLint level,
                                    X3dGLenum internalformat, X3dGLsizei width, X3dGLsizei height,
                                    X3dGLint border, X3dGLsizei image_size, const void *data)
{
    if (!ctx || ctx->context_lost) return;
    X3dGLenum bind_tgt = 0u; uint32_t face = 0u;
    if (!resolve_2d_upload_face(ctx, target, &bind_tgt, &face)) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM); return;
    }
    X3dTextureFormat rhi_fmt = X3D_FMT_UNDEFINED;
    uint32_t blk_bytes = 0u;
    if (!resolve_compressed_fmt(ctx, internalformat, &rhi_fmt, &blk_bytes)) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM); return;
    }
    if (border != 0 || level < 0 || level >= X3D_GLES_MAX_MIP_LEVELS || width < 0 || height < 0 || image_size < 0) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE); return;
    }
    size_t expect = (width > 0 && height > 0)
                        ? (size_t)(((uint32_t)width + 3u) / 4u) * (size_t)(((uint32_t)height + 3u) / 4u) * blk_bytes
                        : 0u;
    if ((size_t)image_size != expect) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }

    X3dGlesTexture *t = x3d_gles_bound_texture(ctx, bind_tgt, NULL);
    if (!t || t->immutable) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }

    const uint8_t *src = (const uint8_t *)data;
    if (ctx->cfg.is_webgl2 && ctx->bound_pixel_unpack_buffer != 0u) {
        X3dGlesBuffer *pbo = x3d_gles_get_buffer(ctx, ctx->bound_pixel_unpack_buffer);
        size_t off = (size_t)(uintptr_t)data;
        if (!pbo || off > pbo->size || expect > pbo->size - off) {
            x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
        }
        src = pbo->shadow + off;
    } else if (!src && expect > 0u) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE); return;
    }

    X3dGlesMipImage *im = &t->mips[face][level];
    if (!alloc_mip_storage(ctx, im, (uint32_t)width, (uint32_t)height, 1u, internalformat, rhi_fmt, expect)) return;
    if (expect > 0u) memcpy(im->data, src, expect);
    sync_texture_rhi_full(ctx, t);
}

void x3d_gl_compressed_tex_sub_image_2d(X3dGlContext *ctx, X3dGLenum target, X3dGLint level,
                                        X3dGLint xoffset, X3dGLint yoffset,
                                        X3dGLsizei width, X3dGLsizei height,
                                        X3dGLenum format, X3dGLsizei image_size, const void *data)
{
    if (!ctx || ctx->context_lost) return;
    X3dGLenum bind_tgt = 0u; uint32_t face = 0u;
    if (!resolve_2d_upload_face(ctx, target, &bind_tgt, &face)) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM); return;
    }
    X3dTextureFormat rhi_fmt = X3D_FMT_UNDEFINED;
    uint32_t blk_bytes = 0u;
    if (!resolve_compressed_fmt(ctx, format, &rhi_fmt, &blk_bytes)) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM); return;
    }
    if (level < 0 || level >= X3D_GLES_MAX_MIP_LEVELS || xoffset < 0 || yoffset < 0 ||
        width < 0 || height < 0 || image_size < 0 || ((xoffset & 3) != 0) || ((yoffset & 3) != 0)) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
    }
    X3dGlesTexture *t = x3d_gles_bound_texture(ctx, bind_tgt, NULL);
    if (!t) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    X3dGlesMipImage *im = &t->mips[face][level];
    if (!im->defined || im->internal_format != format) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
    }
    if ((uint32_t)xoffset > im->width || (uint32_t)width > im->width - (uint32_t)xoffset ||
        (uint32_t)yoffset > im->height || (uint32_t)height > im->height - (uint32_t)yoffset) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE); return;
    }
    size_t expect = (width > 0 && height > 0)
                        ? (size_t)(((uint32_t)width + 3u) / 4u) * (size_t)(((uint32_t)height + 3u) / 4u) * blk_bytes
                        : 0u;
    if ((size_t)image_size != expect) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }
    if (expect == 0u) return;

    const uint8_t *src = (const uint8_t *)data;
    if (ctx->cfg.is_webgl2 && ctx->bound_pixel_unpack_buffer != 0u) {
        X3dGlesBuffer *pbo = x3d_gles_get_buffer(ctx, ctx->bound_pixel_unpack_buffer);
        size_t off = (size_t)(uintptr_t)data;
        if (!pbo || off > pbo->size || expect > pbo->size - off) {
            x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
        }
        src = pbo->shadow + off;
    } else if (!src) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE); return;
    }

    uint32_t dst_bw = (im->width + 3u) / 4u;
    uint32_t sub_bw = ((uint32_t)width + 3u) / 4u;
    uint32_t sub_bh = ((uint32_t)height + 3u) / 4u;
    uint32_t bx0 = (uint32_t)xoffset / 4u;
    uint32_t by0 = (uint32_t)yoffset / 4u;
    for (uint32_t by = 0u; by < sub_bh; ++by) {
        memcpy(im->data + ((size_t)(by0 + by) * dst_bw + bx0) * blk_bytes,
               src + (size_t)by * sub_bw * blk_bytes,
               (size_t)sub_bw * blk_bytes);
    }
    if (t->rhi_tex && (uint32_t)level < t->rhi_mip_count) {
        if (ctx->pass_open) x3d_gles_end_pass(ctx);
        uint32_t slice = (bind_tgt == GL_TEXTURE_CUBE_MAP) ? face : 0u;
        (void)ctx->dev->ops->write_texture(ctx->dev, t->rhi_tex, (uint32_t)level,
                                           (uint32_t)xoffset, (uint32_t)yoffset, slice,
                                           (uint32_t)width, (uint32_t)height, 1u,
                                           src, sub_bw * blk_bytes, sub_bh);
    }
}

/* ==========================================================================
 * Mipmap Generation & FBO Readback / CopyTex*
 * ========================================================================== */

static void decode_rhi_pixel_f(const uint8_t *src, X3dTextureFormat fmt, float out[4])
{
    out[0] = 0.0f; out[1] = 0.0f; out[2] = 0.0f; out[3] = 1.0f;
    switch (fmt) {
        case X3D_FMT_R8_UNORM:  out[0] = (float)src[0] / 255.0f; break;
        case X3D_FMT_R8_SNORM:  { int8_t s = (int8_t)src[0]; out[0] = s <= -127 ? -1.0f : (float)s / 127.0f; break; }
        case X3D_FMT_RG8_UNORM: out[0] = (float)src[0] / 255.0f; out[1] = (float)src[1] / 255.0f; break;
        case X3D_FMT_RG8_SNORM:
            for (int c = 0; c < 2; ++c) { int8_t s = (int8_t)src[c]; out[c] = s <= -127 ? -1.0f : (float)s / 127.0f; }
            break;
        case X3D_FMT_RGBA8_UNORM:
        case X3D_FMT_RGBA8_UNORM_SRGB:
            for (int c = 0; c < 4; ++c) out[c] = (float)src[c] / 255.0f;
            break;
        case X3D_FMT_BGRA8_UNORM:
        case X3D_FMT_BGRA8_UNORM_SRGB:
            out[0] = (float)src[2] / 255.0f; out[1] = (float)src[1] / 255.0f;
            out[2] = (float)src[0] / 255.0f; out[3] = (float)src[3] / 255.0f;
            break;
        case X3D_FMT_RGBA8_SNORM:
            for (int c = 0; c < 4; ++c) { int8_t s = (int8_t)src[c]; out[c] = s <= -127 ? -1.0f : (float)s / 127.0f; }
            break;
        case X3D_FMT_RGB10A2_UNORM: {
            uint32_t v; memcpy(&v, src, 4u);
            out[0] = (float)(v & 0x3FFu) / 1023.0f;
            out[1] = (float)((v >> 10u) & 0x3FFu) / 1023.0f;
            out[2] = (float)((v >> 20u) & 0x3FFu) / 1023.0f;
            out[3] = (float)((v >> 30u) & 0x3u) / 3.0f;
            break;
        }
        case X3D_FMT_RG11B10_UFLOAT: {
            uint32_t v; memcpy(&v, src, 4u);
            out[0] = ufloat11_to_f32(v & 0x7FFu);
            out[1] = ufloat11_to_f32((v >> 11u) & 0x7FFu);
            out[2] = ufloat10_to_f32((v >> 22u) & 0x3FFu);
            break;
        }
        case X3D_FMT_R16_FLOAT:
        case X3D_FMT_RG16_FLOAT:
        case X3D_FMT_RGBA16_FLOAT: {
            int n = (fmt == X3D_FMT_R16_FLOAT) ? 1 : ((fmt == X3D_FMT_RG16_FLOAT) ? 2 : 4);
            for (int c = 0; c < n; ++c) {
                uint16_t hv; memcpy(&hv, src + c * 2, 2u);
                out[c] = x3d_f16_to_f32(hv);
            }
            break;
        }
        case X3D_FMT_R32_FLOAT:    memcpy(&out[0], src, 4u); break;
        case X3D_FMT_RG32_FLOAT:   memcpy(out, src, 8u); break;
        case X3D_FMT_RGBA32_FLOAT: memcpy(out, src, 16u); break;
        default: break;
    }
}

void x3d_gl_generate_mipmap(X3dGlContext *ctx, X3dGLenum target)
{
    if (!ctx || ctx->context_lost) return;
    if (target != GL_TEXTURE_2D && target != GL_TEXTURE_CUBE_MAP &&
        !(ctx->cfg.is_webgl2 && (target == GL_TEXTURE_3D || target == GL_TEXTURE_2D_ARRAY))) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM); return;
    }
    X3dGlesTexture *t = x3d_gles_bound_texture(ctx, target, NULL);
    if (!t) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }

    uint32_t base_lv = (ctx->cfg.is_webgl2 && t->params.base_level > 0) ? (uint32_t)t->params.base_level : 0u;
    if (base_lv >= X3D_GLES_MAX_MIP_LEVELS) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    uint32_t faces = (target == GL_TEXTURE_CUBE_MAP) ? 6u : 1u;
    const X3dGlesMipImage *b0 = &t->mips[0][base_lv];
    if (!b0->defined || b0->width == 0u || b0->height == 0u || b0->depth == 0u) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
    }
    if (!ctx->cfg.is_webgl2 && (!x3d_gles_is_pot(b0->width) || !x3d_gles_is_pot(b0->height))) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
    }
    if (target == GL_TEXTURE_CUBE_MAP && b0->width != b0->height) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
    }
    for (uint32_t f = 1u; f < faces; ++f) {
        const X3dGlesMipImage *bf = &t->mips[f][base_lv];
        if (!bf->defined || bf->width != b0->width || bf->height != b0->height || bf->rhi_format != b0->rhi_format) {
            x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
        }
    }
    uint32_t bpp = x3d_format_bytes_per_pixel(b0->rhi_format);
    if (bpp == 0u || x3d_format_is_depth_stencil(b0->rhi_format) || rhi_fmt_is_integer(b0->rhi_format) ||
        !rhi_fmt_is_color_renderable(ctx, b0->rhi_format)) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
    }

    if (t->gpu_modified && t->rhi_tex && ctx->dev->ops->read_texture && base_lv < t->rhi_mip_count) {
        x3d_gles_flush_commands(ctx, true);
        for (uint32_t f = 0u; f < faces; ++f) {
            X3dGlesMipImage *bf = &t->mips[f][base_lv];
            for (uint32_t z = 0u; z < bf->depth; ++z) {
                uint32_t sl = (target == GL_TEXTURE_CUBE_MAP) ? f : z;
                (void)ctx->dev->ops->read_texture(
                    ctx->dev, t->rhi_tex, base_lv, 0u, 0u, sl, bf->width, bf->height,
                    bf->data + (size_t)z * bf->width * bf->height * bpp, bf->width * bpp);
            }
        }
        t->gpu_modified = false;
    }

    uint32_t max_dim = b0->width > b0->height ? b0->width : b0->height;
    if (target == GL_TEXTURE_3D && b0->depth > max_dim) max_dim = b0->depth;
    uint32_t max_chain = 1u;
    while ((max_dim >> max_chain) > 0u && base_lv + max_chain < X3D_GLES_MAX_MIP_LEVELS) max_chain++;
    uint32_t end_lv = base_lv + max_chain - 1u;
    if (ctx->cfg.is_webgl2 && (uint32_t)t->params.max_level < end_lv) end_lv = (uint32_t)t->params.max_level;
    if (t->immutable && t->immutable_levels > 0u && (t->immutable_levels - 1u) < end_lv) {
        end_lv = t->immutable_levels - 1u;
    }

    for (uint32_t lv = base_lv + 1u; lv <= end_lv; ++lv) {
        for (uint32_t f = 0u; f < faces; ++f) {
            const X3dGlesMipImage *prev = &t->mips[f][lv - 1u];
            uint32_t nw = prev->width > 1u ? (prev->width >> 1u) : 1u;
            uint32_t nh = prev->height > 1u ? (prev->height >> 1u) : 1u;
            uint32_t nd = (target == GL_TEXTURE_3D) ? (prev->depth > 1u ? (prev->depth >> 1u) : 1u) : prev->depth;
            X3dGlesMipImage *dst = &t->mips[f][lv];
            if (!t->immutable) {
                if (!alloc_mip_storage(ctx, dst, nw, nh, nd, prev->internal_format, prev->rhi_format, 0u)) return;
            }
            bool is_3d = (target == GL_TEXTURE_3D);
            uint32_t kz = is_3d && prev->depth > 1u ? 2u : 1u;
            uint32_t ky = prev->height > 1u ? 2u : 1u;
            uint32_t kx = prev->width > 1u ? 2u : 1u;
            float inv = 1.0f / (float)(kx * ky * kz);

            for (uint32_t z = 0u; z < nd; ++z) {
                for (uint32_t y = 0u; y < nh; ++y) {
                    for (uint32_t x = 0u; x < nw; ++x) {
                        float acc[4] = {0.0f, 0.0f, 0.0f, 0.0f};
                        for (uint32_t dz = 0u; dz < kz; ++dz) {
                            uint32_t sz = is_3d ? (z * 2u + dz) : z;
                            if (sz >= prev->depth) sz = prev->depth - 1u;
                            for (uint32_t dy = 0u; dy < ky; ++dy) {
                                uint32_t sy = y * 2u + dy;
                                if (sy >= prev->height) sy = prev->height - 1u;
                                for (uint32_t dx = 0u; dx < kx; ++dx) {
                                    uint32_t sx = x * 2u + dx;
                                    if (sx >= prev->width) sx = prev->width - 1u;
                                    float px[4];
                                    const uint8_t *sp = prev->data + (((size_t)sz * prev->height + sy) * prev->width + sx) * bpp;
                                    decode_rhi_pixel_f(sp, prev->rhi_format, px);
                                    for (int c = 0; c < 4; ++c) acc[c] += px[c];
                                }
                            }
                        }
                        for (int c = 0; c < 4; ++c) acc[c] *= inv;
                        uint8_t *dp = dst->data + (((size_t)z * nh + y) * nw + x) * bpp;
                        encode_rhi_pixel_f(dp, dst->rhi_format, acc);
                    }
                }
            }
        }
    }

    sync_texture_rhi_full(ctx, t);
}

static bool resolve_read_color_source(X3dGlContext *ctx, X3dTexture **out_tex, X3dTextureFormat *out_fmt,
                                      uint32_t *out_w, uint32_t *out_h, uint32_t *out_mip,
                                      uint32_t *out_slice, bool *out_force_opaque_alpha, X3dGLenum *out_err)
{
    *out_err = GL_NO_ERROR;
    *out_force_opaque_alpha = false;
    uint32_t fw = 0u, fh = 0u, fsmp = 1u;
    if (x3d_gles_check_fbo_status_internal(ctx, ctx->bound_read_fbo, &fw, &fh, &fsmp) != GL_FRAMEBUFFER_COMPLETE) {
        *out_err = GL_INVALID_FRAMEBUFFER_OPERATION;
        return false;
    }
    if (ctx->bound_read_fbo == 0u) {
        if (ctx->default_read_buffer == GL_NONE) {
            *out_err = GL_INVALID_OPERATION; return false;
        }
        if (!ctx->default_fb_initialized) {
            x3d_gles_ensure_default_fb_cleared(ctx);
        }
        *out_tex = ctx->default_color_tex;
        *out_fmt = ctx->default_color_fmt;
        *out_w = ctx->width;
        *out_h = ctx->height;
        *out_mip = 0u;
        *out_slice = 0u;
        *out_force_opaque_alpha = !ctx->cfg.alpha;
        return true;
    }
    if (fsmp > 1u) {
        *out_err = GL_INVALID_OPERATION;
        return false;
    }
    const X3dGlesFramebuffer *fb = x3d_gles_get_framebuffer(ctx, ctx->bound_read_fbo);
    if (!fb || fb->read_buffer == GL_NONE) {
        *out_err = GL_INVALID_OPERATION; return false;
    }
    uint32_t att_idx = fb->read_buffer - GL_COLOR_ATTACHMENT0;
    if (att_idx >= X3D_GLES_MAX_COLOR_ATT || fb->color[att_idx].kind == X3D_FBO_ATT_NONE) {
        *out_err = GL_INVALID_OPERATION; return false;
    }
    if (!x3d_gles_resolve_fbo_attachment(ctx, &fb->color[att_idx], out_tex, out_fmt,
                                         out_w, out_h, NULL, out_mip, out_slice, NULL)) {
        *out_err = GL_INVALID_FRAMEBUFFER_OPERATION;
        return false;
    }
    return true;
}

/* Read a GL bottom-left origin rectangle [gx, gy, w, h] into tightly-packed RHI-format rows (row 0 = GL gy). */
static bool read_fbo_rect_bottom_left_raw(X3dGlContext *ctx, X3dTexture *src_tex, X3dTextureFormat src_fmt,
                                          uint32_t fb_w, uint32_t fb_h, uint32_t mip, uint32_t slice,
                                          int32_t gx, int32_t gy, uint32_t w, uint32_t h,
                                          uint8_t *dst_raw)
{
    uint32_t bpp = x3d_format_bytes_per_pixel(src_fmt);
    if (bpp == 0u) return false;
    size_t dst_row = (size_t)w * bpp;
    memset(dst_raw, 0, dst_row * h);
    if (w == 0u || h == 0u || !src_tex || !ctx->dev->ops->read_texture) return true;

    int64_t x0 = gx, y0 = gy;
    int64_t x1 = x0 + (int64_t)w, y1 = y0 + (int64_t)h;
    int64_t cx0 = x0 < 0 ? 0 : x0;
    int64_t cy0 = y0 < 0 ? 0 : y0;
    int64_t cx1 = x1 > (int64_t)fb_w ? (int64_t)fb_w : x1;
    int64_t cy1 = y1 > (int64_t)fb_h ? (int64_t)fb_h : y1;
    if (cx0 >= cx1 || cy0 >= cy1) return true;

    bool user_fbo = (ctx->bound_read_fbo != 0u);
    uint32_t cw = (uint32_t)(cx1 - cx0);
    uint32_t ch = (uint32_t)(cy1 - cy0);

    /* When preserveDrawingBuffer:false armed default_fb_needs_clear after composition,
     * synthesize cleared bytes for JS glReadPixels / glCopyTex* without wiping default_color_tex
     * so pure DOM/selection repaints in the host compositor retain the last presented 3D frame. */
    if (!user_fbo && ctx->default_fb_needs_clear && ctx->default_fb_initialized) {
        if (!ctx->cfg.alpha && bpp == 4u) {
            uint32_t dx_off = (uint32_t)(cx0 - x0);
            uint32_t dy_off = (uint32_t)(cy0 - y0);
            for (uint32_t r = 0u; r < ch; ++r) {
                uint8_t *row_p = dst_raw + (size_t)(dy_off + r) * dst_row + (size_t)dx_off * 4u;
                for (uint32_t c = 0u; c < cw; ++c) {
                    row_p[c * 4u + 3u] = 255u;
                }
            }
        }
        return true;
    }

    uint32_t rhi_x = (uint32_t)cx0;
    uint32_t rhi_y = user_fbo ? (uint32_t)cy0 : (uint32_t)((int64_t)fb_h - cy1);

    x3d_gles_flush_commands(ctx, true);
    size_t tmp_row = (size_t)cw * bpp;
    uint8_t *tmp = (uint8_t *)x3d_alloc(&ctx->alloc, tmp_row * ch);
    if (!tmp) return false;

    X3dStatus st = ctx->dev->ops->read_texture(ctx->dev, src_tex, mip, rhi_x, rhi_y, slice,
                                               cw, ch, tmp, (uint32_t)tmp_row);
    if (st == X3D_OK) {
        uint32_t dx_off = (uint32_t)(cx0 - x0);
        uint32_t dy_off = (uint32_t)(cy0 - y0);
        for (uint32_t r = 0u; r < ch; ++r) {
            uint32_t src_row = user_fbo ? r : (ch - 1u - r);
            memcpy(dst_raw + (size_t)(dy_off + r) * dst_row + (size_t)dx_off * bpp,
                   tmp + (size_t)src_row * tmp_row,
                   tmp_row);
        }
    }
    x3d_free(&ctx->alloc, tmp, tmp_row * ch);
    return st == X3D_OK;
}

static bool copy_fbo_into_mip_slice(X3dGlContext *ctx, X3dGlesMipImage *im, uint32_t xoff, uint32_t yoff, uint32_t zoff,
                                    int32_t gx, int32_t gy, uint32_t w, uint32_t h)
{
    X3dTexture *stex = NULL;
    X3dTextureFormat sfmt = X3D_FMT_UNDEFINED;
    uint32_t fw = 0u, fh = 0u, smip = 0u, sslice = 0u;
    bool force_opaque = false;
    X3dGLenum err = GL_NO_ERROR;
    if (!resolve_read_color_source(ctx, &stex, &sfmt, &fw, &fh, &smip, &sslice, &force_opaque, &err)) {
        x3d_gles_set_error(ctx, err);
        return false;
    }
    if (rhi_fmt_is_integer(sfmt) != rhi_fmt_is_integer(im->rhi_format) ||
        x3d_format_is_depth_stencil(im->rhi_format)) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION);
        return false;
    }
    if (w == 0u || h == 0u) return true;

    uint32_t sbpp = x3d_format_bytes_per_pixel(sfmt);
    uint32_t dbpp = x3d_format_bytes_per_pixel(im->rhi_format);
    size_t raw_bytes = (size_t)w * (size_t)h * sbpp;
    uint8_t *raw = (uint8_t *)x3d_alloc(&ctx->alloc, raw_bytes);
    if (!raw) { x3d_gles_set_error(ctx, GL_OUT_OF_MEMORY); return false; }

    bool ok = read_fbo_rect_bottom_left_raw(ctx, stex, sfmt, fw, fh, smip, sslice, gx, gy, w, h, raw);
    if (ok) {
        size_t slice_base = (size_t)zoff * im->width * im->height * dbpp;
        for (uint32_t r = 0u; r < h; ++r) {
            for (uint32_t c = 0u; c < w; ++c) {
                const uint8_t *sp = raw + ((size_t)r * w + c) * sbpp;
                uint8_t *dp = im->data + slice_base + ((size_t)(yoff + r) * im->width + (xoff + c)) * dbpp;
                if (rhi_fmt_is_integer(sfmt) && sfmt == im->rhi_format) {
                    memcpy(dp, sp, dbpp);
                } else {
                    float rgba[4];
                    decode_rhi_pixel_f(sp, sfmt, rgba);
                    if (force_opaque || im->internal_format == GL_RGB || im->internal_format == GL_RGB8 ||
                        im->internal_format == GL_LUMINANCE) {
                        rgba[3] = 1.0f;
                    }
                    if (im->internal_format == GL_ALPHA) {
                        rgba[0] = 0.0f; rgba[1] = 0.0f; rgba[2] = 0.0f;
                    } else if (im->internal_format == GL_LUMINANCE || im->internal_format == GL_LUMINANCE_ALPHA) {
                        rgba[1] = rgba[0]; rgba[2] = rgba[0];
                    }
                    encode_rhi_pixel_f(dp, im->rhi_format, rgba);
                }
            }
        }
    }
    x3d_free(&ctx->alloc, raw, raw_bytes);
    return ok;
}

void x3d_gl_copy_tex_image_2d(X3dGlContext *ctx, X3dGLenum target, X3dGLint level,
                              X3dGLenum internalformat, X3dGLint x, X3dGLint y,
                              X3dGLsizei width, X3dGLsizei height, X3dGLint border)
{
    if (!ctx || ctx->context_lost) return;
    X3dGLenum bind_tgt = 0u; uint32_t face = 0u;
    if (!resolve_2d_upload_face(ctx, target, &bind_tgt, &face)) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM); return;
    }
    if (border != 0 || level < 0 || level >= X3D_GLES_MAX_MIP_LEVELS || width < 0 || height < 0 ||
        (bind_tgt == GL_TEXTURE_CUBE_MAP && width != height)) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE); return;
    }
    X3dGlesTexture *t = x3d_gles_bound_texture(ctx, bind_tgt, NULL);
    if (!t || t->immutable) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }

    X3dTextureFormat rhi_fmt = X3D_FMT_UNDEFINED;
    if (internalformat == GL_RGBA || internalformat == GL_RGB ||
        internalformat == GL_LUMINANCE || internalformat == GL_ALPHA || internalformat == GL_LUMINANCE_ALPHA) {
        rhi_fmt = X3D_FMT_RGBA8_UNORM;
    } else if (internalformat == GL_SRGB || internalformat == GL_SRGB_ALPHA_EXT) {
        rhi_fmt = X3D_FMT_RGBA8_UNORM_SRGB;
    } else if (!resolve_sized_storage_format(ctx, internalformat, &rhi_fmt) || x3d_format_is_depth_stencil(rhi_fmt)) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM); return;
    }

    X3dGlesMipImage *im = &t->mips[face][level];
    if (!alloc_mip_storage(ctx, im, (uint32_t)width, (uint32_t)height, 1u, internalformat, rhi_fmt, 0u)) return;
    if (!copy_fbo_into_mip_slice(ctx, im, 0u, 0u, 0u, x, y, (uint32_t)width, (uint32_t)height)) return;
    t->gpu_modified = false;
    sync_texture_rhi_full(ctx, t);
}

void x3d_gl_copy_tex_sub_image_2d(X3dGlContext *ctx, X3dGLenum target, X3dGLint level,
                                  X3dGLint xoffset, X3dGLint yoffset, X3dGLint x, X3dGLint y,
                                  X3dGLsizei width, X3dGLsizei height)
{
    if (!ctx || ctx->context_lost) return;
    X3dGLenum bind_tgt = 0u; uint32_t face = 0u;
    if (!resolve_2d_upload_face(ctx, target, &bind_tgt, &face)) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM); return;
    }
    if (level < 0 || level >= X3D_GLES_MAX_MIP_LEVELS || xoffset < 0 || yoffset < 0 || width < 0 || height < 0) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE); return;
    }
    X3dGlesTexture *t = x3d_gles_bound_texture(ctx, bind_tgt, NULL);
    if (!t) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    X3dGlesMipImage *im = &t->mips[face][level];
    if (!im->defined) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    if ((uint32_t)xoffset > im->width || (uint32_t)width > im->width - (uint32_t)xoffset ||
        (uint32_t)yoffset > im->height || (uint32_t)height > im->height - (uint32_t)yoffset) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE); return;
    }
    if (!copy_fbo_into_mip_slice(ctx, im, (uint32_t)xoffset, (uint32_t)yoffset, 0u, x, y,
                                 (uint32_t)width, (uint32_t)height)) {
        return;
    }
    sync_texture_rhi_full(ctx, t);
}

void x3d_gl_copy_tex_sub_image_3d(X3dGlContext *ctx, X3dGLenum target, X3dGLint level,
                                  X3dGLint xoffset, X3dGLint yoffset, X3dGLint zoffset,
                                  X3dGLint x, X3dGLint y, X3dGLsizei width, X3dGLsizei height)
{
    if (!ctx || ctx->context_lost) return;
    if (!ctx->cfg.is_webgl2) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    if (target != GL_TEXTURE_3D && target != GL_TEXTURE_2D_ARRAY) {
        x3d_gles_set_error(ctx, GL_INVALID_ENUM); return;
    }
    if (level < 0 || level >= X3D_GLES_MAX_MIP_LEVELS ||
        xoffset < 0 || yoffset < 0 || zoffset < 0 || width < 0 || height < 0) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE); return;
    }
    X3dGlesTexture *t = x3d_gles_bound_texture(ctx, target, NULL);
    if (!t) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    X3dGlesMipImage *im = &t->mips[0][level];
    if (!im->defined) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
    if ((uint32_t)xoffset > im->width || (uint32_t)width > im->width - (uint32_t)xoffset ||
        (uint32_t)yoffset > im->height || (uint32_t)height > im->height - (uint32_t)yoffset ||
        (uint32_t)zoffset >= im->depth) {
        x3d_gles_set_error(ctx, GL_INVALID_VALUE); return;
    }
    if (!copy_fbo_into_mip_slice(ctx, im, (uint32_t)xoffset, (uint32_t)yoffset, (uint32_t)zoffset,
                                 x, y, (uint32_t)width, (uint32_t)height)) {
        return;
    }
    sync_texture_rhi_full(ctx, t);
}

/* ==========================================================================
 * glReadPixels (GL Bottom-Left Origin!) & Compositor Present Exports
 * ========================================================================== */

static float clamp01_px(float v)
{
    return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

static void pack_one_pixel(const uint8_t *src_rhi, X3dTextureFormat src_fmt, bool force_opaque,
                           X3dGLenum dst_format, X3dGLenum dst_type, uint8_t *dst)
{
    if (dst_format == GL_RGBA_INTEGER) {
        int32_t iv[4] = {0, 0, 0, 1};
        uint32_t uv[4] = {0u, 0u, 0u, 1u};
        switch (src_fmt) {
            case X3D_FMT_R8_SINT:     iv[0] = (int8_t)src_rhi[0]; break;
            case X3D_FMT_RG8_SINT:    iv[0] = (int8_t)src_rhi[0]; iv[1] = (int8_t)src_rhi[1]; break;
            case X3D_FMT_RGBA8_SINT:  for (int i = 0; i < 4; ++i) iv[i] = (int8_t)src_rhi[i]; break;
            case X3D_FMT_R16_SINT:    { int16_t s; memcpy(&s, src_rhi, 2u); iv[0] = s; break; }
            case X3D_FMT_RG16_SINT:   for (int i = 0; i < 2; ++i) { int16_t s; memcpy(&s, src_rhi + i * 2, 2u); iv[i] = s; } break;
            case X3D_FMT_RGBA16_SINT: for (int i = 0; i < 4; ++i) { int16_t s; memcpy(&s, src_rhi + i * 2, 2u); iv[i] = s; } break;
            case X3D_FMT_R32_SINT:    memcpy(&iv[0], src_rhi, 4u); break;
            case X3D_FMT_RG32_SINT:   memcpy(iv, src_rhi, 8u); break;
            case X3D_FMT_RGBA32_SINT: memcpy(iv, src_rhi, 16u); break;
            case X3D_FMT_R8_UINT:     uv[0] = src_rhi[0]; break;
            case X3D_FMT_RG8_UINT:    uv[0] = src_rhi[0]; uv[1] = src_rhi[1]; break;
            case X3D_FMT_RGBA8_UINT:  for (int i = 0; i < 4; ++i) uv[i] = src_rhi[i]; break;
            case X3D_FMT_R16_UINT:    { uint16_t s; memcpy(&s, src_rhi, 2u); uv[0] = s; break; }
            case X3D_FMT_RG16_UINT:   for (int i = 0; i < 2; ++i) { uint16_t s; memcpy(&s, src_rhi + i * 2, 2u); uv[i] = s; } break;
            case X3D_FMT_RGBA16_UINT: for (int i = 0; i < 4; ++i) { uint16_t s; memcpy(&s, src_rhi + i * 2, 2u); uv[i] = s; } break;
            case X3D_FMT_R32_UINT:    memcpy(&uv[0], src_rhi, 4u); break;
            case X3D_FMT_RG32_UINT:   memcpy(uv, src_rhi, 8u); break;
            case X3D_FMT_RGBA32_UINT: memcpy(uv, src_rhi, 16u); break;
            case X3D_FMT_RGB10A2_UINT: {
                uint32_t p; memcpy(&p, src_rhi, 4u);
                uv[0] = p & 0x3FFu; uv[1] = (p >> 10u) & 0x3FFu;
                uv[2] = (p >> 20u) & 0x3FFu; uv[3] = (p >> 30u) & 0x3u;
                break;
            }
            default: break;
        }
        if (dst_type == GL_INT) memcpy(dst, iv, 16u);
        else if (dst_type == GL_UNSIGNED_INT) memcpy(dst, uv, 16u);
        else if (dst_type == GL_UNSIGNED_INT_2_10_10_10_REV) {
            uint32_t p = (uv[0] & 0x3FFu) | ((uv[1] & 0x3FFu) << 10u) |
                         ((uv[2] & 0x3FFu) << 20u) | ((uv[3] & 0x3u) << 30u);
            memcpy(dst, &p, 4u);
        }
        return;
    }

    float rgba[4];
    decode_rhi_pixel_f(src_rhi, src_fmt, rgba);
    if (force_opaque) rgba[3] = 1.0f;

    uint32_t comps = (dst_format == GL_RED || dst_format == GL_ALPHA) ? 1u :
                     (dst_format == GL_RG ? 2u : (dst_format == GL_RGB ? 3u : 4u));
    if (dst_type == GL_UNSIGNED_BYTE) {
        if (dst_format == GL_ALPHA) {
            dst[0] = f_to_u8(rgba[3]);
        } else {
            for (uint32_t c = 0u; c < comps; ++c) dst[c] = f_to_u8(rgba[c]);
        }
    } else if (dst_type == GL_FLOAT) {
        if (dst_format == GL_ALPHA) memcpy(dst, &rgba[3], 4u);
        else memcpy(dst, rgba, (size_t)comps * 4u);
    } else if (dst_type == GL_HALF_FLOAT || dst_type == GL_HALF_FLOAT_OES) {
        for (uint32_t c = 0u; c < comps; ++c) {
            uint16_t h = x3d_f32_to_f16(dst_format == GL_ALPHA ? rgba[3] : rgba[c]);
            memcpy(dst + c * 2u, &h, 2u);
        }
    } else if (dst_type == GL_UNSIGNED_SHORT_5_6_5) {
        uint16_t r5 = (uint16_t)(clamp01_px(rgba[0]) * 31.0f + 0.5f);
        uint16_t g6 = (uint16_t)(clamp01_px(rgba[1]) * 63.0f + 0.5f);
        uint16_t b5 = (uint16_t)(clamp01_px(rgba[2]) * 31.0f + 0.5f);
        uint16_t v = (uint16_t)((r5 << 11u) | (g6 << 5u) | b5);
        memcpy(dst, &v, 2u);
    } else if (dst_type == GL_UNSIGNED_SHORT_4_4_4_4) {
        uint16_t r4 = (uint16_t)(clamp01_px(rgba[0]) * 15.0f + 0.5f);
        uint16_t g4 = (uint16_t)(clamp01_px(rgba[1]) * 15.0f + 0.5f);
        uint16_t b4 = (uint16_t)(clamp01_px(rgba[2]) * 15.0f + 0.5f);
        uint16_t a4 = (uint16_t)(clamp01_px(rgba[3]) * 15.0f + 0.5f);
        uint16_t v = (uint16_t)((r4 << 12u) | (g4 << 8u) | (b4 << 4u) | a4);
        memcpy(dst, &v, 2u);
    } else if (dst_type == GL_UNSIGNED_SHORT_5_5_5_1) {
        uint16_t r5 = (uint16_t)(clamp01_px(rgba[0]) * 31.0f + 0.5f);
        uint16_t g5 = (uint16_t)(clamp01_px(rgba[1]) * 31.0f + 0.5f);
        uint16_t b5 = (uint16_t)(clamp01_px(rgba[2]) * 31.0f + 0.5f);
        uint16_t a1 = (rgba[3] >= 0.5f) ? 1u : 0u;
        uint16_t v = (uint16_t)((r5 << 11u) | (g5 << 6u) | (b5 << 1u) | a1);
        memcpy(dst, &v, 2u);
    } else if (dst_type == GL_UNSIGNED_INT_2_10_10_10_REV) {
        encode_rhi_pixel_f(dst, X3D_FMT_RGB10A2_UNORM, rgba);
    }
}

void x3d_gl_read_pixels(X3dGlContext *ctx, X3dGLint x, X3dGLint y, X3dGLsizei width, X3dGLsizei height,
                        X3dGLenum format, X3dGLenum type, void *pixels, size_t pixels_byte_cap)
{
    if (!ctx || ctx->context_lost) return;
    if (width < 0 || height < 0) { x3d_gles_set_error(ctx, GL_INVALID_VALUE); return; }

    uint32_t dst_bpp = src_pixel_bytes(format, type);
    if (dst_bpp == 0u || format == GL_DEPTH_COMPONENT || format == GL_DEPTH_STENCIL ||
        format == GL_LUMINANCE || format == GL_LUMINANCE_ALPHA) {
        uint32_t dc = 0u; bool di = false, dd = false;
        x3d_gles_set_error(ctx, src_format_info(format, &dc, &di, &dd) ? GL_INVALID_OPERATION : GL_INVALID_ENUM);
        return;
    }

    X3dTexture *stex = NULL;
    X3dTextureFormat sfmt = X3D_FMT_UNDEFINED;
    uint32_t fw = 0u, fh = 0u, smip = 0u, sslice = 0u;
    bool force_opaque = false;
    X3dGLenum err = GL_NO_ERROR;
    if (!resolve_read_color_source(ctx, &stex, &sfmt, &fw, &fh, &smip, &sslice, &force_opaque, &err)) {
        x3d_gles_set_error(ctx, err);
        return;
    }

    bool src_int = rhi_fmt_is_integer(sfmt);
    bool dst_int = (format == GL_RGBA_INTEGER);
    if (src_int != dst_int) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION);
        return;
    }
    if (src_int) {
        if (sfmt == X3D_FMT_RGB10A2_UINT) {
            if (type != GL_UNSIGNED_INT && type != GL_UNSIGNED_INT_2_10_10_10_REV) {
                x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return;
            }
        } else if (rhi_fmt_is_signed_int(sfmt)) {
            if (type != GL_INT) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
        } else {
            if (type != GL_UNSIGNED_INT) { x3d_gles_set_error(ctx, GL_INVALID_OPERATION); return; }
        }
    }

    if (width == 0 || height == 0) return;

    bool use_w2 = ctx->cfg.is_webgl2;
    uint32_t row_len = (use_w2 && ctx->pack.row_length > 0) ? (uint32_t)ctx->pack.row_length : (uint32_t)width;
    uint32_t skip_px = use_w2 ? (uint32_t)ctx->pack.skip_pixels : 0u;
    uint32_t skip_rw = use_w2 ? (uint32_t)ctx->pack.skip_rows : 0u;
    size_t align = (size_t)ctx->pack.alignment;
    size_t raw_row = (size_t)row_len * dst_bpp;
    size_t row_stride = (raw_row + align - 1u) & ~(align - 1u);
    size_t first_off = (size_t)skip_rw * row_stride + (size_t)skip_px * dst_bpp;
    size_t needed = first_off + (size_t)((uint32_t)height - 1u) * row_stride + (size_t)width * dst_bpp;

    uint8_t *dst_base = NULL;
    X3dGlesBuffer *pbo = NULL;
    size_t pbo_off = 0u;
    if (use_w2 && ctx->bound_pixel_pack_buffer != 0u) {
        pbo = x3d_gles_get_buffer(ctx, ctx->bound_pixel_pack_buffer);
        pbo_off = (size_t)(uintptr_t)pixels;
        if (!pbo || pbo_off > pbo->size || needed > pbo->size - pbo_off) {
            x3d_gles_set_error(ctx, GL_INVALID_OPERATION);
            return;
        }
        dst_base = pbo->shadow + pbo_off;
    } else {
        if (!pixels || pixels_byte_cap < needed) {
            x3d_gles_set_error(ctx, pixels ? GL_INVALID_OPERATION : GL_INVALID_VALUE);
            return;
        }
        dst_base = (uint8_t *)pixels;
    }

    uint32_t sbpp = x3d_format_bytes_per_pixel(sfmt);
    size_t raw_bytes = (size_t)width * (size_t)height * sbpp;
    uint8_t *raw = x3d_gles_scratch(ctx, raw_bytes);
    if (!raw) { x3d_gles_set_error(ctx, GL_OUT_OF_MEMORY); return; }

    if (!read_fbo_rect_bottom_left_raw(ctx, stex, sfmt, fw, fh, smip, sslice,
                                       x, y, (uint32_t)width, (uint32_t)height, raw)) {
        x3d_gles_set_error(ctx, GL_INVALID_OPERATION);
        return;
    }

    for (uint32_t r = 0u; r < (uint32_t)height; ++r) {
        uint8_t *dst_row = dst_base + first_off + (size_t)r * row_stride;
        const uint8_t *src_row = raw + (size_t)r * (uint32_t)width * sbpp;
        for (uint32_t c = 0u; c < (uint32_t)width; ++c) {
            pack_one_pixel(src_row + (size_t)c * sbpp, sfmt, force_opaque,
                           format, type, dst_row + (size_t)c * dst_bpp);
        }
    }

    if (pbo && pbo->rhi_buf) {
        ctx->dev->ops->write_buffer(ctx->dev, pbo->rhi_buf, (uint64_t)pbo_off,
                                    pbo->shadow + pbo_off, (uint64_t)needed);
        x3d_gles_buffer_invalidate_index_cache(pbo);
    }
}

X3dStatus x3d_gl_present_readback_argb(X3dGlContext *ctx, uint32_t *dst_argb, uint32_t dst_stride_px,
                                       bool mark_composited)
{
    if (!ctx || !dst_argb) return X3D_ERR_INVALID_ARG;
    if (ctx->context_lost) return X3D_ERR_DEVICE_LOST;
    if (!ctx->default_color_tex || !ctx->dev->ops->read_texture) return X3D_ERR_UNSUPPORTED;

    if (!ctx->default_fb_initialized) {
        x3d_gles_ensure_default_fb_cleared(ctx);
    }
    x3d_gles_flush_commands(ctx, true);

    uint32_t w = ctx->width;
    uint32_t h = ctx->height;
    uint32_t stride = dst_stride_px ? dst_stride_px : w;
    if (stride < w) return X3D_ERR_INVALID_ARG;

    if (!mark_composited && ctx->default_fb_needs_clear && ctx->default_fb_initialized) {
        uint32_t fill = ctx->cfg.alpha ? 0x00000000u : 0xFF000000u;
        for (uint32_t y = 0u; y < h; ++y) {
            uint32_t *out_row = dst_argb + (size_t)y * stride;
            for (uint32_t x = 0u; x < w; ++x) out_row[x] = fill;
        }
        return X3D_OK;
    }

    size_t row_bytes = (size_t)w * 4u;
    uint8_t *raw = x3d_gles_scratch(ctx, row_bytes * h);
    if (!raw) return X3D_ERR_NOMEM;

    X3dStatus st = ctx->dev->ops->read_texture(ctx->dev, ctx->default_color_tex, 0u, 0u, 0u, 0u,
                                               w, h, raw, (uint32_t)row_bytes);
    if (st != X3D_OK) return st;

    bool is_bgra = (ctx->default_color_fmt == X3D_FMT_BGRA8_UNORM ||
                    ctx->default_color_fmt == X3D_FMT_BGRA8_UNORM_SRGB);
    bool has_alpha = ctx->cfg.alpha;
    bool already_premul = ctx->cfg.premultiplied_alpha;

    for (uint32_t y = 0u; y < h; ++y) {
        const uint8_t *src_row = raw + (size_t)y * row_bytes;
        uint32_t *out_row = dst_argb + (size_t)y * stride;
        for (uint32_t x = 0u; x < w; ++x) {
            const uint8_t *p = src_row + (size_t)x * 4u;
            uint32_t r = is_bgra ? p[2] : p[0];
            uint32_t g = p[1];
            uint32_t b = is_bgra ? p[0] : p[2];
            uint32_t a = has_alpha ? p[3] : 255u;
            if (has_alpha && !already_premul && a < 255u) {
                r = (r * a + 127u) / 255u;
                g = (g * a + 127u) / 255u;
                b = (b * a + 127u) / 255u;
            }
            out_row[x] = (a << 24u) | (r << 16u) | (g << 8u) | b;
        }
    }

    if (mark_composited && !ctx->cfg.preserve_drawing_buffer) {
        ctx->default_fb_needs_clear = true;
    }
    return X3D_OK;
}

X3dStatus x3d_gl_present_export_surface(X3dGlContext *ctx, X3dExternalSurfaceDesc *out_surface,
                                        bool mark_composited)
{
    if (!ctx || !out_surface) return X3D_ERR_INVALID_ARG;
    memset(out_surface, 0, sizeof(*out_surface));
    if (ctx->context_lost) return X3D_ERR_DEVICE_LOST;
    if (!ctx->default_color_tex || !ctx->dev->ops->export_surface) return X3D_ERR_UNSUPPORTED;

    if (!ctx->default_fb_initialized) {
        x3d_gles_ensure_default_fb_cleared(ctx);
    }
    x3d_gles_flush_commands(ctx, true);

    X3dStatus st = ctx->dev->ops->export_surface(ctx->dev, ctx->default_color_tex, out_surface);
    if (st != X3D_OK) return st;

    if (mark_composited && !ctx->cfg.preserve_drawing_buffer) {
        ctx->default_fb_needs_clear = true;
    }
    return X3D_OK;
}
