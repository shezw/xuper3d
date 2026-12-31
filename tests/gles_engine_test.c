/* xuper3d | Comprehensive Stateful WebGL 1.0 & 2.0 (GLES 2.0/3.0) Engine Verification Suite | 2026-12-31
 * Verifies full WebGL 1/2 state tracking, O(1) OOB index guard, buffer exclusivity, FBO feedback-loop
 * guard, 64-bit PSO hash cache (0 steady-state mallocs), pixel unpack/pack + PBOs, bottom-left readPixels
 * vs top-left Roman ARGB & zero-copy IOSurface export, and strict zero-leak (live_bytes == 0).
 * @link: https://shezw.com | @author: shezw | @email: hello@shezw.com */

#include "gles/x3d_gles_internal.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ==========================================================================
 * Strict Leak-Tracking Allocator
 * ========================================================================== */

#define TEST_ALLOC_MAGIC 0x583344474C455331ULL

typedef struct {
    uint64_t magic;
    size_t   size;
    uint64_t pad[2];
} TrackHdr;

typedef struct {
    size_t live_blocks;
    size_t live_bytes;
    size_t total_allocs;
    bool   corrupted;
} TrackStats;

static void *track_alloc(void *ud, size_t bytes)
{
    TrackStats *st = (TrackStats *)ud;
    size_t req = bytes ? bytes : 1u;
    TrackHdr *h = (TrackHdr *)malloc(sizeof(TrackHdr) + req);
    if (!h) return NULL;
    h->magic = TEST_ALLOC_MAGIC;
    h->size = req;
    h->pad[0] = 0u;
    h->pad[1] = 0u;
    st->live_blocks++;
    st->live_bytes += req;
    st->total_allocs++;
    return (void *)(h + 1);
}

static void track_free(void *ud, void *ptr, size_t bytes)
{
    if (!ptr) return;
    TrackStats *st = (TrackStats *)ud;
    TrackHdr *h = ((TrackHdr *)ptr) - 1;
    if (h->magic != TEST_ALLOC_MAGIC) {
        fprintf(stderr, "[CORRUPT] bad magic on free!\n");
        st->corrupted = true;
        return;
    }
    (void)bytes;
    h->magic = 0u;
    st->live_blocks--;
    st->live_bytes -= h->size;
    free(h);
}

static void *track_realloc(void *ud, void *ptr, size_t old_bytes, size_t new_bytes)
{
    if (!ptr) return track_alloc(ud, new_bytes);
    TrackStats *st = (TrackStats *)ud;
    TrackHdr *oh = ((TrackHdr *)ptr) - 1;
    if (oh->magic != TEST_ALLOC_MAGIC) {
        fprintf(stderr, "[CORRUPT] bad magic on realloc!\n");
        st->corrupted = true;
        return NULL;
    }
    size_t req = new_bytes ? new_bytes : 1u;
    void *np = track_alloc(ud, req);
    if (!np) return NULL;
    size_t cn = oh->size < req ? oh->size : req;
    if (old_bytes > 0u && old_bytes < cn) cn = old_bytes;
    memcpy(np, ptr, cn);
    track_free(ud, ptr, old_bytes);
    return np;
}

static X3dAllocator make_tracker(TrackStats *st)
{
    memset(st, 0, sizeof(*st));
    X3dAllocator a;
    a.user_data = st;
    a.alloc = track_alloc;
    a.realloc_fn = track_realloc;
    a.free_fn = track_free;
    return a;
}

#define ASSERT_TRUE(cond, msg) do { \
    if (!(cond)) { \
        fprintf(stderr, "[FAIL] %s:%d: %s\n", __FILE__, __LINE__, (msg)); \
        return false; \
    } \
} while (0)

/* ==========================================================================
 * Self-Contained Mock RHI Device (Backed by Real x3d_compile_shader)
 * ========================================================================== */

struct X3dBuffer {
    uint64_t size;
    uint32_t usage;
    uint8_t *data;
};

struct X3dTexture {
    X3dTextureDesc desc;
    size_t         mip_offsets[16];
    size_t         mip_slice_bytes[16];
    size_t         total_bytes;
    uint8_t       *data;
};

struct X3dSampler {
    X3dSamplerDesc desc;
};

struct X3dShader {
    X3dShaderStage stage;
};

struct X3dRenderPipeline {
    X3dTopology topo;
    uint32_t    color_count;
};

struct X3dQuerySet {
    X3dQueryType type;
    uint32_t     count;
    uint64_t    *vals;
};

typedef struct {
    X3dDeviceCaps caps;
    uint32_t      passes_opened;
    uint32_t      psos_created;
    uint32_t      draws_issued;
    uint32_t      indexed_draws_issued;
    uint32_t      last_draw_count;
    X3dTopology   last_pso_topo;
    X3dTexture   *last_sampled_tex;
    X3dTexture   *active_color_tex;
    X3dTexture   *active_resolve_tex;
} MockRhiState;

static uint32_t mock_mip_dim(uint32_t b, uint32_t m)
{
    uint32_t v = b >> (m < 31u ? m : 31u);
    return v ? v : 1u;
}

static void mock_destroy(X3dDevice *dev)
{
    if (!dev) return;
    X3dAllocator a = dev->alloc;
    if (dev->impl) x3d_free(&a, dev->impl, sizeof(MockRhiState));
    x3d_free(&a, dev, sizeof(X3dDevice));
}

static X3dStatus mock_get_caps(X3dDevice *dev, X3dDeviceCaps *out)
{
    MockRhiState *m = (MockRhiState *)dev->impl;
    *out = m->caps;
    return X3D_OK;
}

static X3dStatus mock_create_buf(X3dDevice *dev, uint64_t sz, uint32_t usage, const void *init, X3dBuffer **out)
{
    X3dBuffer *b = (X3dBuffer *)x3d_calloc(&dev->alloc, 1u, sizeof(X3dBuffer));
    if (!b) return X3D_ERR_NOMEM;
    b->size = sz ? sz : 16u;
    b->usage = usage;
    b->data = (uint8_t *)x3d_calloc(&dev->alloc, 1u, (size_t)b->size);
    if (!b->data) { x3d_free(&dev->alloc, b, sizeof(X3dBuffer)); return X3D_ERR_NOMEM; }
    if (init && sz > 0u) memcpy(b->data, init, (size_t)sz);
    *out = b;
    return X3D_OK;
}

static void mock_destroy_buf(X3dDevice *dev, X3dBuffer *b)
{
    if (!b) return;
    x3d_free(&dev->alloc, b->data, (size_t)b->size);
    x3d_free(&dev->alloc, b, sizeof(X3dBuffer));
}

static X3dStatus mock_write_buf(X3dDevice *dev, X3dBuffer *b, uint64_t off, const void *data, uint64_t bytes)
{
    (void)dev;
    if (!b || off + bytes > b->size) return X3D_ERR_INVALID_ARG;
    if (bytes && data) memcpy(b->data + off, data, (size_t)bytes);
    return X3D_OK;
}

static X3dStatus mock_read_buf(X3dDevice *dev, X3dBuffer *b, uint64_t off, void *dst, uint64_t bytes)
{
    (void)dev;
    if (!b || off + bytes > b->size) return X3D_ERR_INVALID_ARG;
    if (bytes && dst) memcpy(dst, b->data + off, (size_t)bytes);
    return X3D_OK;
}

static X3dStatus mock_create_tex(X3dDevice *dev, const X3dTextureDesc *d, X3dTexture **out)
{
    X3dTexture *t = (X3dTexture *)x3d_calloc(&dev->alloc, 1u, sizeof(X3dTexture));
    if (!t) return X3D_ERR_NOMEM;
    t->desc = *d;
    if (!t->desc.mip_level_count) t->desc.mip_level_count = 1u;
    if (!t->desc.depth_or_array_layers) t->desc.depth_or_array_layers = 1u;
    if (t->desc.dim == X3D_TEX_DIM_RHI_CUBE) t->desc.depth_or_array_layers = 6u;
    uint32_t bpp = x3d_format_bytes_per_pixel(d->format);
    if (!bpp) bpp = 4u;
    size_t off = 0u;
    for (uint32_t m = 0u; m < t->desc.mip_level_count && m < 16u; ++m) {
        uint32_t mw = mock_mip_dim(d->width, m);
        uint32_t mh = mock_mip_dim(d->height, m);
        uint32_t md = (d->dim == X3D_TEX_DIM_RHI_3D)
                          ? mock_mip_dim(t->desc.depth_or_array_layers, m)
                          : t->desc.depth_or_array_layers;
        t->mip_offsets[m] = off;
        t->mip_slice_bytes[m] = (size_t)mw * mh * bpp;
        off += t->mip_slice_bytes[m] * md;
    }
    t->total_bytes = off ? off : 16u;
    t->data = (uint8_t *)x3d_calloc(&dev->alloc, 1u, t->total_bytes);
    if (!t->data) { x3d_free(&dev->alloc, t, sizeof(X3dTexture)); return X3D_ERR_NOMEM; }
    *out = t;
    return X3D_OK;
}

static void mock_destroy_tex(X3dDevice *dev, X3dTexture *t)
{
    if (!t) return;
    x3d_free(&dev->alloc, t->data, t->total_bytes);
    x3d_free(&dev->alloc, t, sizeof(X3dTexture));
}

static X3dStatus mock_write_tex(X3dDevice *dev, X3dTexture *t, uint32_t mip, uint32_t x, uint32_t y, uint32_t z,
                                uint32_t w, uint32_t h, uint32_t dl, const void *px, uint32_t bpr, uint32_t rpi)
{
    (void)dev;
    if (!t || mip >= t->desc.mip_level_count || !px) return X3D_ERR_INVALID_ARG;
    uint32_t bpp = x3d_format_bytes_per_pixel(t->desc.format);
    if (!bpp) return X3D_OK;
    uint32_t mw = mock_mip_dim(t->desc.width, mip);
    if (!bpr) bpr = w * bpp;
    if (!rpi) rpi = h;
    size_t src_slice = (size_t)bpr * rpi;
    for (uint32_t l = 0u; l < dl; ++l) {
        uint8_t *dst_sl = t->data + t->mip_offsets[mip] + (size_t)(z + l) * t->mip_slice_bytes[mip];
        const uint8_t *src_sl = (const uint8_t *)px + (size_t)l * src_slice;
        for (uint32_t r = 0u; r < h; ++r) {
            memcpy(dst_sl + ((size_t)(y + r) * mw + x) * bpp, src_sl + (size_t)r * bpr, (size_t)w * bpp);
        }
    }
    return X3D_OK;
}

static X3dStatus mock_read_tex(X3dDevice *dev, X3dTexture *t, uint32_t mip, uint32_t x, uint32_t y, uint32_t z,
                               uint32_t w, uint32_t h, void *dst, uint32_t dst_bpr)
{
    (void)dev;
    if (!t || mip >= t->desc.mip_level_count || !dst) return X3D_ERR_INVALID_ARG;
    uint32_t bpp = x3d_format_bytes_per_pixel(t->desc.format);
    if (!bpp) return X3D_ERR_UNSUPPORTED;
    uint32_t mw = mock_mip_dim(t->desc.width, mip);
    if (!dst_bpr) dst_bpr = w * bpp;
    const uint8_t *src_sl = t->data + t->mip_offsets[mip] + (size_t)z * t->mip_slice_bytes[mip];
    for (uint32_t r = 0u; r < h; ++r) {
        memcpy((uint8_t *)dst + (size_t)r * dst_bpr, src_sl + ((size_t)(y + r) * mw + x) * bpp, (size_t)w * bpp);
    }
    return X3D_OK;
}

static X3dStatus mock_export_surface(X3dDevice *dev, X3dTexture *t, X3dExternalSurfaceDesc *out)
{
    (void)dev;
    if (!t || !out) return X3D_ERR_INVALID_ARG;
    out->kind = X3D_EXT_SURFACE_IOSURFACE;
    out->handle = (void *)t->data;
    out->width = t->desc.width;
    out->height = t->desc.height;
    out->stride_bytes = t->desc.width * 4u;
    out->format = t->desc.format;
    return X3D_OK;
}

static X3dStatus mock_create_smp(X3dDevice *dev, const X3dSamplerDesc *d, X3dSampler **out)
{
    X3dSampler *s = (X3dSampler *)x3d_calloc(&dev->alloc, 1u, sizeof(X3dSampler));
    if (!s) return X3D_ERR_NOMEM;
    s->desc = *d;
    *out = s;
    return X3D_OK;
}

static void mock_destroy_smp(X3dDevice *dev, X3dSampler *s)
{
    if (s) x3d_free(&dev->alloc, s, sizeof(X3dSampler));
}

static X3dStatus mock_create_sh(X3dDevice *dev, const char *src, size_t len, const X3dCompileOptions *opts,
                                X3dCompileResult *out_c, X3dShader **out_sh)
{
    X3dCompileResult cr;
    memset(&cr, 0, sizeof(cr));
    X3dStatus st = x3d_compile_shader(&dev->alloc, src, len ? len : strlen(src), opts, &cr);
    if (st != X3D_OK) {
        if (out_c) *out_c = cr; else x3d_compile_result_free(&cr);
        return st;
    }
    X3dShader *sh = (X3dShader *)x3d_calloc(&dev->alloc, 1u, sizeof(X3dShader));
    if (!sh) { x3d_compile_result_free(&cr); return X3D_ERR_NOMEM; }
    sh->stage = opts->stage;
    if (out_c) *out_c = cr; else x3d_compile_result_free(&cr);
    *out_sh = sh;
    return X3D_OK;
}

static void mock_destroy_sh(X3dDevice *dev, X3dShader *sh)
{
    if (sh) x3d_free(&dev->alloc, sh, sizeof(X3dShader));
}

static X3dStatus mock_create_rpipe(X3dDevice *dev, const X3dRenderPipelineDesc *d, X3dRenderPipeline **out)
{
    MockRhiState *m = (MockRhiState *)dev->impl;
    X3dRenderPipeline *p = (X3dRenderPipeline *)x3d_calloc(&dev->alloc, 1u, sizeof(X3dRenderPipeline));
    if (!p) return X3D_ERR_NOMEM;
    p->topo = d->topology;
    p->color_count = d->color_target_count;
    m->psos_created++;
    *out = p;
    return X3D_OK;
}

static void mock_destroy_rpipe(X3dDevice *dev, X3dRenderPipeline *p)
{
    if (p) x3d_free(&dev->alloc, p, sizeof(X3dRenderPipeline));
}

static X3dStatus mock_create_qs(X3dDevice *dev, X3dQueryType t, uint32_t cnt, X3dQuerySet **out)
{
    X3dQuerySet *qs = (X3dQuerySet *)x3d_calloc(&dev->alloc, 1u, sizeof(X3dQuerySet));
    if (!qs) return X3D_ERR_NOMEM;
    qs->type = t; qs->count = cnt;
    qs->vals = (uint64_t *)x3d_calloc(&dev->alloc, cnt, sizeof(uint64_t));
    if (!qs->vals) { x3d_free(&dev->alloc, qs, sizeof(X3dQuerySet)); return X3D_ERR_NOMEM; }
    *out = qs;
    return X3D_OK;
}

static void mock_destroy_qs(X3dDevice *dev, X3dQuerySet *qs)
{
    if (!qs) return;
    x3d_free(&dev->alloc, qs->vals, (size_t)qs->count * sizeof(uint64_t));
    x3d_free(&dev->alloc, qs, sizeof(X3dQuerySet));
}

static X3dStatus mock_read_qs(X3dDevice *dev, X3dQuerySet *qs, uint32_t first, uint32_t cnt, uint64_t *out)
{
    (void)dev;
    memcpy(out, qs->vals + first, (size_t)cnt * sizeof(uint64_t));
    return X3D_OK;
}

static X3dStatus mock_noop_dev(X3dDevice *dev) { (void)dev; return X3D_OK; }

static void mock_fill_tex_clear(X3dTexture *t, uint32_t mip, uint32_t slice, const float cc[4])
{
    if (!t || mip >= t->desc.mip_level_count) return;
    uint32_t bpp = x3d_format_bytes_per_pixel(t->desc.format);
    if (bpp != 4u) return;
    uint32_t mw = mock_mip_dim(t->desc.width, mip);
    uint32_t mh = mock_mip_dim(t->desc.height, mip);
    uint8_t px[4];
    uint8_t r = cc[0] <= 0.0f ? 0u : (cc[0] >= 1.0f ? 255u : (uint8_t)(cc[0] * 255.0f + 0.5f));
    uint8_t g = cc[1] <= 0.0f ? 0u : (cc[1] >= 1.0f ? 255u : (uint8_t)(cc[1] * 255.0f + 0.5f));
    uint8_t b = cc[2] <= 0.0f ? 0u : (cc[2] >= 1.0f ? 255u : (uint8_t)(cc[2] * 255.0f + 0.5f));
    uint8_t a = cc[3] <= 0.0f ? 0u : (cc[3] >= 1.0f ? 255u : (uint8_t)(cc[3] * 255.0f + 0.5f));
    if (t->desc.format == X3D_FMT_BGRA8_UNORM || t->desc.format == X3D_FMT_BGRA8_UNORM_SRGB) {
        px[0] = b; px[1] = g; px[2] = r; px[3] = a;
    } else {
        px[0] = r; px[1] = g; px[2] = b; px[3] = a;
    }
    uint8_t *base = t->data + t->mip_offsets[mip] + (size_t)slice * t->mip_slice_bytes[mip];
    for (size_t i = 0u; i < (size_t)mw * mh; ++i) memcpy(base + i * 4u, px, 4u);
}

static X3dStatus mock_begin_rp(X3dDevice *dev, const X3dRenderPassDesc *d)
{
    MockRhiState *m = (MockRhiState *)dev->impl;
    m->passes_opened++;
    m->active_color_tex = NULL;
    m->active_resolve_tex = NULL;
    for (uint32_t i = 0u; i < d->color_attachment_count; ++i) {
        const X3dColorAttachment *ca = &d->color_attachments[i];
        if (!ca->texture) continue;
        if (i == 0u) { m->active_color_tex = ca->texture; m->active_resolve_tex = ca->resolve_target; }
        if (ca->load_op == X3D_LOAD_CLEAR) {
            mock_fill_tex_clear(ca->texture, ca->mip_level, ca->slice, ca->clear_color);
        }
    }
    return X3D_OK;
}

static X3dStatus mock_end_rp(X3dDevice *dev)
{
    MockRhiState *m = (MockRhiState *)dev->impl;
    if (m->active_color_tex && m->active_resolve_tex &&
        m->active_color_tex->total_bytes == m->active_resolve_tex->total_bytes) {
        memcpy(m->active_resolve_tex->data, m->active_color_tex->data, m->active_color_tex->total_bytes);
    }
    m->active_color_tex = NULL;
    m->active_resolve_tex = NULL;
    return X3D_OK;
}

static X3dStatus mock_set_rpipe(X3dDevice *dev, X3dRenderPipeline *p)
{
    MockRhiState *m = (MockRhiState *)dev->impl;
    m->last_pso_topo = p->topo;
    return X3D_OK;
}

static X3dStatus mock_set_vp(X3dDevice *dev, float x, float y, float w, float h, float n, float f)
{
    (void)dev; (void)x; (void)y; (void)w; (void)h; (void)n; (void)f;
    return X3D_OK;
}

static X3dStatus mock_set_sc(X3dDevice *dev, int32_t x, int32_t y, uint32_t w, uint32_t h)
{
    (void)dev; (void)x; (void)y; (void)w; (void)h;
    return X3D_OK;
}

static X3dStatus mock_set_bc(X3dDevice *dev, const float c[4]) { (void)dev; (void)c; return X3D_OK; }
static X3dStatus mock_set_sr(X3dDevice *dev, uint32_t f, uint32_t b) { (void)dev; (void)f; (void)b; return X3D_OK; }
static X3dStatus mock_set_vb(X3dDevice *dev, uint32_t s, X3dBuffer *b, uint64_t o) { (void)dev; (void)s; (void)b; (void)o; return X3D_OK; }
static X3dStatus mock_set_ib(X3dDevice *dev, X3dBuffer *b, uint64_t o, X3dIndexFormat f) { (void)dev; (void)b; (void)o; (void)f; return X3D_OK; }

static X3dStatus mock_set_res(X3dDevice *dev, const X3dResourceBindings *rb)
{
    MockRhiState *m = (MockRhiState *)dev->impl;
    if (rb->texture_count > 0u) m->last_sampled_tex = rb->textures[0].texture;
    return X3D_OK;
}

static X3dStatus mock_begin_q(X3dDevice *dev, X3dQuerySet *qs, uint32_t idx)
{
    (void)dev;
    if (qs && idx < qs->count) qs->vals[idx] = 42ULL;
    return X3D_OK;
}

static X3dStatus mock_end_q(X3dDevice *dev, X3dQuerySet *qs, uint32_t idx)
{
    (void)dev; (void)qs; (void)idx;
    return X3D_OK;
}

static X3dStatus mock_draw(X3dDevice *dev, uint32_t vc, uint32_t ic, uint32_t fv, uint32_t fi)
{
    (void)ic; (void)fv; (void)fi;
    MockRhiState *m = (MockRhiState *)dev->impl;
    m->draws_issued++;
    m->last_draw_count = vc;
    return X3D_OK;
}

static X3dStatus mock_draw_idx(X3dDevice *dev, uint32_t icnt, uint32_t inst, uint32_t fi, int32_t bv, uint32_t finst)
{
    (void)inst; (void)fi; (void)bv; (void)finst;
    MockRhiState *m = (MockRhiState *)dev->impl;
    m->draws_issued++;
    m->indexed_draws_issued++;
    m->last_draw_count = icnt;
    return X3D_OK;
}

static X3dStatus mock_blit_tex(X3dDevice *dev, X3dTexture *src, uint32_t smip, uint32_t ssl,
                               int32_t sx0, int32_t sy0, int32_t sx1, int32_t sy1,
                               X3dTexture *dst, uint32_t dmip, uint32_t dsl,
                               int32_t dx0, int32_t dy0, int32_t dx1, int32_t dy1, X3dFilterMode f)
{
    (void)dev; (void)f;
    if (dy0 > dy1) { int32_t t = dy0; dy0 = dy1; dy1 = t; t = sy0; sy0 = sy1; sy1 = t; }
    if (dx0 > dx1) { int32_t t = dx0; dx0 = dx1; dx1 = t; t = sx0; sx0 = sx1; sx1 = t; }
    uint32_t bpp = x3d_format_bytes_per_pixel(src->desc.format);
    if (bpp != 4u || bpp != x3d_format_bytes_per_pixel(dst->desc.format)) return X3D_OK;
    uint32_t sw = mock_mip_dim(src->desc.width, smip), sh = mock_mip_dim(src->desc.height, smip);
    uint32_t dw = mock_mip_dim(dst->desc.width, dmip), dh = mock_mip_dim(dst->desc.height, dmip);
    const uint8_t *sbase = src->data + src->mip_offsets[smip] + (size_t)ssl * src->mip_slice_bytes[smip];
    uint8_t *dbase = dst->data + dst->mip_offsets[dmip] + (size_t)dsl * dst->mip_slice_bytes[dmip];
    for (int32_t dy = dy0; dy < dy1; ++dy) {
        if (dy < 0 || (uint32_t)dy >= dh) continue;
        float ty = ((float)(dy - dy0) + 0.5f) / (float)(dy1 - dy0);
        int32_t sy = (int32_t)floorf((float)sy0 + ty * (float)(sy1 - sy0));
        if (sy < 0 || (uint32_t)sy >= sh) continue;
        for (int32_t dx = dx0; dx < dx1; ++dx) {
            if (dx < 0 || (uint32_t)dx >= dw) continue;
            float tx = ((float)(dx - dx0) + 0.5f) / (float)(dx1 - dx0);
            int32_t sx = (int32_t)floorf((float)sx0 + tx * (float)(sx1 - sx0));
            if (sx < 0 || (uint32_t)sx >= sw) continue;
            memcpy(dbase + ((size_t)dy * dw + (uint32_t)dx) * 4u,
                   sbase + ((size_t)sy * sw + (uint32_t)sx) * 4u, 4u);
        }
    }
    return X3D_OK;
}

static X3dStatus mock_submit(X3dDevice *dev, bool wait) { (void)dev; (void)wait; return X3D_OK; }

static const X3dDeviceOps k_mock_ops = {
    .destroy = mock_destroy,
    .get_caps = mock_get_caps,
    .create_buffer = mock_create_buf,
    .destroy_buffer = mock_destroy_buf,
    .write_buffer = mock_write_buf,
    .read_buffer = mock_read_buf,
    .create_texture = mock_create_tex,
    .destroy_texture = mock_destroy_tex,
    .write_texture = mock_write_tex,
    .read_texture = mock_read_tex,
    .export_surface = mock_export_surface,
    .create_sampler = mock_create_smp,
    .destroy_sampler = mock_destroy_smp,
    .create_shader_from_source = mock_create_sh,
    .destroy_shader = mock_destroy_sh,
    .create_render_pipeline = mock_create_rpipe,
    .destroy_render_pipeline = mock_destroy_rpipe,
    .create_query_set = mock_create_qs,
    .destroy_query_set = mock_destroy_qs,
    .read_query_results = mock_read_qs,
    .begin_commands = mock_noop_dev,
    .begin_render_pass = mock_begin_rp,
    .set_render_pipeline = mock_set_rpipe,
    .set_viewport = mock_set_vp,
    .set_scissor = mock_set_sc,
    .set_blend_constant = mock_set_bc,
    .set_stencil_reference = mock_set_sr,
    .set_vertex_buffer = mock_set_vb,
    .set_index_buffer = mock_set_ib,
    .set_render_resources = mock_set_res,
    .begin_query = mock_begin_q,
    .end_query = mock_end_q,
    .draw = mock_draw,
    .draw_indexed = mock_draw_idx,
    .end_render_pass = mock_end_rp,
    .blit_texture = mock_blit_tex,
    .submit_commands = mock_submit,
    .wait_idle = mock_noop_dev
};

static X3dDevice *create_mock_device(const X3dAllocator *a, MockRhiState **out_state)
{
    X3dDevice *d = (X3dDevice *)x3d_calloc(a, 1u, sizeof(X3dDevice));
    MockRhiState *m = (MockRhiState *)x3d_calloc(a, 1u, sizeof(MockRhiState));
    d->abi_version = X3D_ABI_VERSION;
    d->kind = X3D_BACKEND_METAL;
    d->alloc = *a;
    d->ops = &k_mock_ops;
    d->impl = m;
    snprintf(m->caps.vendor_name, sizeof(m->caps.vendor_name), "xuper3d-mock");
    snprintf(m->caps.renderer_name, sizeof(m->caps.renderer_name), "Mock RHI Verifier");
    m->caps.max_texture_2d = 4096u;
    m->caps.max_texture_3d = 512u;
    m->caps.max_texture_cube = 4096u;
    m->caps.max_array_layers = 256u;
    m->caps.max_color_attachments = 8u;
    m->caps.max_vertex_attribs = 16u;
    m->caps.max_vertex_buffers = 16u;
    m->caps.max_uniform_block_bytes = 16384u;
    m->caps.max_anisotropy = 16.0f;
    m->caps.supports_float32_filterable = true;
    m->caps.supports_float_color_attachment = true;
    m->caps.supports_depth24_stencil8 = true;
    m->caps.supports_depth32f_stencil8 = true;
    m->caps.supports_msaa_4x = true;
    m->caps.supports_iosurface = true;
    *out_state = m;
    return d;
}

static X3dGLuint compile_and_link_helper(X3dGlContext *ctx, const char *vs_src, const char *fs_src,
                                         uint32_t xfb_cnt, const char *const *xfb_names, X3dGLenum xfb_mode)
{
    X3dGLuint vs = x3d_gl_create_shader(ctx, GL_VERTEX_SHADER);
    X3dGLuint fs = x3d_gl_create_shader(ctx, GL_FRAGMENT_SHADER);
    x3d_gl_shader_source(ctx, vs, vs_src, 0u);
    x3d_gl_compile_shader(ctx, vs);
    x3d_gl_shader_source(ctx, fs, fs_src, 0u);
    x3d_gl_compile_shader(ctx, fs);
    X3dGLint vok = 0, fok = 0;
    x3d_gl_get_shaderiv(ctx, vs, GL_COMPILE_STATUS, &vok);
    x3d_gl_get_shaderiv(ctx, fs, GL_COMPILE_STATUS, &fok);
    if (!vok || !fok) {
        fprintf(stderr, "VS log: %s\nFS log: %s\n",
                x3d_gl_get_shader_info_log(ctx, vs), x3d_gl_get_shader_info_log(ctx, fs));
        return 0u;
    }
    X3dGLuint prog = x3d_gl_create_program(ctx);
    x3d_gl_attach_shader(ctx, prog, vs);
    x3d_gl_attach_shader(ctx, prog, fs);
    if (xfb_cnt > 0u) {
        x3d_gl_transform_feedback_varyings(ctx, prog, (X3dGLsizei)xfb_cnt, xfb_names, xfb_mode);
    }
    x3d_gl_link_program(ctx, prog);
    x3d_gl_delete_shader(ctx, vs);
    x3d_gl_delete_shader(ctx, fs);
    X3dGLint lok = 0;
    x3d_gl_get_programiv(ctx, prog, GL_LINK_STATUS, &lok);
    if (!lok) {
        fprintf(stderr, "Program link log: %s\n", x3d_gl_get_program_info_log(ctx, prog));
        return 0u;
    }
    return prog;
}

/* ==========================================================================
 * Test 1: WebGL 1.0 State, Array Uniforms, Exclusivity, OOB, PSO Cache & Loss
 * ========================================================================== */

static bool test_webgl1_state_oob_pso_and_loss(void)
{
    TrackStats ts;
    X3dAllocator alloc = make_tracker(&ts);
    MockRhiState *ms = NULL;
    X3dDevice *mdev = create_mock_device(&alloc, &ms);

    X3dGlConfig cfg;
    x3d_gl_config_init(&cfg, false, 128u, 64u);
    cfg.allocator = alloc;
    cfg.shared_device = mdev;

    X3dGlContext *ctx = NULL;
    ASSERT_TRUE(x3d_gl_context_create(&cfg, &ctx) == X3D_OK && ctx != NULL, "WebGL1 create");

    /* Default state queries */
    X3dGLint vp[4] = {0};
    x3d_gl_get_integerv(ctx, GL_VIEWPORT, vp);
    ASSERT_TRUE(vp[2] == 128 && vp[3] == 64, "default viewport");
    ASSERT_TRUE(x3d_gl_is_enabled(ctx, GL_DITHER) == true, "GL_DITHER default true");
    ASSERT_TRUE(strstr(x3d_gl_get_string(ctx, GL_VERSION), "WebGL 1.0") != NULL, "WebGL 1.0 version");

    /* #version 300 es must be rejected in WebGL 1.0 */
    X3dGLuint bad300 = x3d_gl_create_shader(ctx, GL_VERTEX_SHADER);
    x3d_gl_shader_source(ctx, bad300, "#version 300 es\nvoid main(){ gl_Position=vec4(0.0); }\n", 0u);
    x3d_gl_compile_shader(ctx, bad300);
    X3dGLint ok300 = 1;
    x3d_gl_get_shaderiv(ctx, bad300, GL_COMPILE_STATUS, &ok300);
    ASSERT_TRUE(ok300 == 0, "ES 3.00 rejected in WebGL 1.0");
    x3d_gl_delete_shader(ctx, bad300);

    /* Compile & link GLSL ES 1.00 program with VS+FS uniforms, array uniform, and sampler */
    static const char *k_vs1 =
        "attribute vec3 a_pos;\n"
        "attribute vec4 a_color;\n"
        "uniform mat4 u_mvp;\n"
        "varying vec4 v_color;\n"
        "void main() { v_color = a_color; gl_Position = u_mvp * vec4(a_pos, 1.0); }\n";
    static const char *k_fs1 =
        "precision mediump float;\n"
        "uniform vec4 u_weights[4];\n"
        "uniform sampler2D u_tex;\n"
        "varying vec4 v_color;\n"
        "void main() { gl_FragColor = v_color * u_weights[2] + texture2D(u_tex, v_color.xy); }\n";

    X3dGLuint prog = compile_and_link_helper(ctx, k_vs1, k_fs1, 0u, NULL, 0u);
    ASSERT_TRUE(prog != 0u, "WebGL1 program linked");
    x3d_gl_use_program(ctx, prog);

    /* Array uniform element locations u_weights, u_weights[0..3], u_weights[4] == -1 */
    X3dGLint loc_base = x3d_gl_get_uniform_location(ctx, prog, "u_weights");
    X3dGLint loc_0    = x3d_gl_get_uniform_location(ctx, prog, "u_weights[0]");
    X3dGLint loc_2    = x3d_gl_get_uniform_location(ctx, prog, "u_weights[2]");
    X3dGLint loc_4    = x3d_gl_get_uniform_location(ctx, prog, "u_weights[4]");
    ASSERT_TRUE(loc_base >= 0 && loc_base == loc_0 && loc_2 == loc_0 + 2 && loc_4 == -1,
                "array uniform element locations");

    float w2[4] = {0.25f, 0.5f, 0.75f, 1.0f};
    x3d_gl_uniform_f(ctx, loc_2, 4u, 1, w2);
    float w2_read[4] = {0}; uint32_t wcnt = 0u;
    ASSERT_TRUE(x3d_gl_get_uniformfv(ctx, prog, loc_2, w2_read, &wcnt) && wcnt == 4u &&
                fabsf(w2_read[2] - 0.75f) < 1e-6f, "getUniformfv on u_weights[2]");

    /* WebGL 1 forbids transpose == true in uniformMatrix* */
    X3dGLint loc_mvp = x3d_gl_get_uniform_location(ctx, prog, "u_mvp");
    float ident[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
    x3d_gl_uniform_matrix(ctx, loc_mvp, 4u, 4u, 1, true, ident);
    ASSERT_TRUE(x3d_gl_get_error(ctx) == GL_INVALID_VALUE, "WebGL1 transpose=true -> GL_INVALID_VALUE");
    x3d_gl_uniform_matrix(ctx, loc_mvp, 4u, 4u, 1, false, ident);
    ASSERT_TRUE(x3d_gl_get_error(ctx) == GL_NO_ERROR, "WebGL1 transpose=false OK");

    /* Buffer target exclusivity */
    X3dGLuint vbo = x3d_gl_create_buffer(ctx);
    X3dGLuint ibo = x3d_gl_create_buffer(ctx);
    x3d_gl_bind_buffer(ctx, GL_ARRAY_BUFFER, vbo);
    x3d_gl_bind_buffer(ctx, GL_ELEMENT_ARRAY_BUFFER, vbo);
    ASSERT_TRUE(x3d_gl_get_error(ctx) == GL_INVALID_OPERATION, "ARRAY_BUFFER cannot bind to ELEMENT_ARRAY_BUFFER");
    x3d_gl_bind_buffer(ctx, GL_ELEMENT_ARRAY_BUFFER, ibo);
    x3d_gl_bind_buffer(ctx, GL_ARRAY_BUFFER, ibo);
    ASSERT_TRUE(x3d_gl_get_error(ctx) == GL_INVALID_OPERATION, "ELEMENT_ARRAY_BUFFER cannot bind to ARRAY_BUFFER");

    /* Enabled vertex attribute without bound buffer -> GL_INVALID_OPERATION */
    X3dGLint loc_pos = x3d_gl_get_attrib_location(ctx, prog, "a_pos");
    X3dGLint loc_col = x3d_gl_get_attrib_location(ctx, prog, "a_color");
    ASSERT_TRUE(loc_pos >= 0 && loc_col >= 0, "active attrib locations");
    x3d_gl_bind_buffer(ctx, GL_ARRAY_BUFFER, 0u);
    x3d_gl_enable_vertex_attrib_array(ctx, (X3dGLuint)loc_pos);
    x3d_gl_draw_arrays(ctx, GL_TRIANGLES, 0, 3);
    ASSERT_TRUE(x3d_gl_get_error(ctx) == GL_INVALID_OPERATION, "enabled attrib without buffer -> INVALID_OPERATION");

    /* Upload 5 vertices (5 * 3 floats = 60 bytes) and set constant generic a_color */
    float verts[15] = {
        -1, -1, 0,   1, -1, 0,   1, 1, 0,   -1, 1, 0,   0, 0, 0
    };
    x3d_gl_bind_buffer(ctx, GL_ARRAY_BUFFER, vbo);
    x3d_gl_buffer_data(ctx, GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);
    x3d_gl_vertex_attrib_pointer(ctx, (X3dGLuint)loc_pos, 3, GL_FLOAT, false, 12, 0);
    x3d_gl_disable_vertex_attrib_array(ctx, (X3dGLuint)loc_col);
    x3d_gl_vertex_attrib4f(ctx, (X3dGLuint)loc_col, 1.0f, 0.5f, 0.25f, 1.0f);

    /* OOB Index Security: index 5 exceeds 5-vertex VBO (valid 0..4) -> GL_INVALID_OPERATION! */
    uint8_t bad_u8[3] = {0u, 1u, 5u};
    x3d_gl_buffer_data(ctx, GL_ELEMENT_ARRAY_BUFFER, sizeof(bad_u8), bad_u8, GL_STATIC_DRAW);
    x3d_gl_draw_elements(ctx, GL_TRIANGLES, 3, GL_UNSIGNED_BYTE, 0);
    ASSERT_TRUE(x3d_gl_get_error(ctx) == GL_INVALID_OPERATION, "OOB index 5 on 5-vertex VBO -> GL_INVALID_OPERATION");

    /* OOB drawArrays: first=3, count=3 requires 6 vertices -> GL_INVALID_OPERATION! */
    x3d_gl_draw_arrays(ctx, GL_TRIANGLES, 3, 3);
    ASSERT_TRUE(x3d_gl_get_error(ctx) == GL_INVALID_OPERATION, "OOB drawArrays -> GL_INVALID_OPERATION");

    /* NPOT Incomplete Texture Black Fallback in WebGL 1.0 */
    X3dGLuint npot = x3d_gl_create_texture(ctx);
    x3d_gl_bind_texture(ctx, GL_TEXTURE_2D, npot);
    uint8_t npot_px[3 * 5 * 4];
    memset(npot_px, 0xCC, sizeof(npot_px));
    x3d_gl_tex_image_2d(ctx, GL_TEXTURE_2D, 0, GL_RGBA, 3, 5, 0, GL_RGBA, GL_UNSIGNED_BYTE, npot_px, sizeof(npot_px));
    /* Default wrap is GL_REPEAT -> NPOT is incomplete in WebGL 1 -> must bind 1x1 black dummy_tex_2d! */
    uint8_t ok_u8[3] = {0u, 1u, 2u};
    x3d_gl_buffer_data(ctx, GL_ELEMENT_ARRAY_BUFFER, sizeof(ok_u8), ok_u8, GL_STATIC_DRAW);
    x3d_gl_draw_elements(ctx, GL_TRIANGLES, 3, GL_UNSIGNED_BYTE, 0);
    ASSERT_TRUE(x3d_gl_get_error(ctx) == GL_NO_ERROR, "valid u8 drawElements");
    ASSERT_TRUE(ms->last_sampled_tex == ctx->dummy_tex_2d, "NPOT with REPEAT binds 1x1 black dummy_tex_2d");

    /* Make NPOT complete in WebGL 1 (CLAMP_TO_EDGE + LINEAR) -> must bind real texture! */
    x3d_gl_tex_parameteri(ctx, GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    x3d_gl_tex_parameteri(ctx, GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    x3d_gl_tex_parameteri(ctx, GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    x3d_gl_draw_elements(ctx, GL_TRIANGLES, 3, GL_UNSIGNED_BYTE, 0);
    ASSERT_TRUE(ms->last_sampled_tex != ctx->dummy_tex_2d && ms->last_sampled_tex != NULL,
                "Complete NPOT binds real RHI texture");

    /* GL_LINE_LOOP (4 verts -> 8 line-list indices) & GL_TRIANGLE_FAN (5 verts -> 9 triangle-list indices) */
    x3d_gl_draw_arrays(ctx, GL_LINE_LOOP, 0, 4);
    ASSERT_TRUE(ms->last_pso_topo == X3D_TOPO_LINE_LIST && ms->last_draw_count == 8u,
                "GL_LINE_LOOP promoted to 8 LINE_LIST indices");
    x3d_gl_draw_arrays(ctx, GL_TRIANGLE_FAN, 0, 5);
    ASSERT_TRUE(ms->last_pso_topo == X3D_TOPO_TRIANGLE_LIST && ms->last_draw_count == 9u,
                "GL_TRIANGLE_FAN promoted to 9 TRIANGLE_LIST indices");

    /* Steady-State PSO Hash Cache (>99% hit rate) & Render-Pass Batching & 0 Per-Frame Mallocs! */
    uint16_t tri_u16[3] = {0u, 1u, 2u};
    x3d_gl_buffer_data(ctx, GL_ELEMENT_ARRAY_BUFFER, sizeof(tri_u16), tri_u16, GL_STATIC_DRAW);
    x3d_gl_draw_elements(ctx, GL_TRIANGLES, 3, GL_UNSIGNED_SHORT, 0); /* warm cache once */

    uint32_t passes_before = ms->passes_opened;
    uint32_t psos_before = ms->psos_created;
    size_t allocs_before = ts.total_allocs;
    for (int frame_draw = 0; frame_draw < 200; ++frame_draw) {
        x3d_gl_draw_elements(ctx, GL_TRIANGLES, 3, GL_UNSIGNED_SHORT, 0);
    }
    ASSERT_TRUE(ms->psos_created == psos_before, "100% PSO hash cache hit rate across 200 draws");
    ASSERT_TRUE(ms->passes_opened == passes_before, "Render-pass batching kept 1 open pass across 200 draws");
    ASSERT_TRUE(ts.total_allocs == allocs_before, "ZERO heap allocations across 200 steady-state draw calls");

    /* Context Loss & Restore semantics */
    x3d_gl_lose_context(ctx);
    ASSERT_TRUE(x3d_gl_is_context_lost(ctx) == true, "context is lost");
    ASSERT_TRUE(x3d_gl_get_error(ctx) == GL_CONTEXT_LOST_WEBGL, "first getError returns GL_CONTEXT_LOST_WEBGL");
    ASSERT_TRUE(x3d_gl_get_error(ctx) == GL_NO_ERROR, "second getError while lost returns GL_NO_ERROR");
    ASSERT_TRUE(x3d_gl_restore_context(ctx) == X3D_OK && !x3d_gl_is_context_lost(ctx), "context restored");

    x3d_gl_context_destroy(ctx);
    x3d_device_destroy(mdev);
    ASSERT_TRUE(!ts.corrupted && ts.live_blocks == 0u && ts.live_bytes == 0u,
                "WebGL1 zero memory leaks (live_blocks == 0 && live_bytes == 0)");
    printf("[PASS] test_webgl1_state_oob_pso_and_loss\n");
    return true;
}

/* ==========================================================================
 * Test 2: Pixel Unpack/Pack, PBOs, Bottom-Left readPixels & Top-Left Roman Present
 * ========================================================================== */

static bool test_pixel_unpack_pack_pbo_and_present(void)
{
    TrackStats ts;
    X3dAllocator alloc = make_tracker(&ts);
    MockRhiState *ms = NULL;
    X3dDevice *mdev = create_mock_device(&alloc, &ms);

    X3dGlConfig cfg;
    x3d_gl_config_init(&cfg, true, 4u, 2u);
    cfg.premultiplied_alpha = false; /* Test Roman premultiplication on present! */
    cfg.preserve_drawing_buffer = false;
    cfg.allocator = alloc;
    cfg.shared_device = mdev;

    X3dGlContext *ctx = NULL;
    ASSERT_TRUE(x3d_gl_context_create(&cfg, &ctx) == X3D_OK, "WebGL2 pixel ctx create");

    /* 1. Test FLIP_Y + PREMULTIPLY_ALPHA + ROW_LENGTH + SKIP_PIXELS + SKIP_ROWS */
    x3d_gl_pixel_storei(ctx, GL_UNPACK_FLIP_Y_WEBGL, 1);
    x3d_gl_pixel_storei(ctx, GL_UNPACK_PREMULTIPLY_ALPHA_WEBGL, 1);
    x3d_gl_pixel_storei(ctx, GL_UNPACK_ROW_LENGTH, 4);
    x3d_gl_pixel_storei(ctx, GL_UNPACK_SKIP_PIXELS, 1);
    x3d_gl_pixel_storei(ctx, GL_UNPACK_SKIP_ROWS, 1);

    /* 4x3 source RGBA8 image; subrect at (1,1) size 2x2:
     * row 1: (200, 100, 50, 128), (10, 20, 30, 255)
     * row 2: (255, 0,   0,  64),  (0,  255, 0,  255) */
    uint8_t src_img[4 * 3 * 4];
    memset(src_img, 0, sizeof(src_img));
    uint8_t *r1p1 = src_img + (1 * 4 + 1) * 4;
    r1p1[0] = 200; r1p1[1] = 100; r1p1[2] = 50; r1p1[3] = 128;
    uint8_t *r1p2 = src_img + (1 * 4 + 2) * 4;
    r1p2[0] = 10;  r1p2[1] = 20;  r1p2[2] = 30; r1p2[3] = 255;
    uint8_t *r2p1 = src_img + (2 * 4 + 1) * 4;
    r2p1[0] = 255; r2p1[1] = 0;   r2p1[2] = 0;  r2p1[3] = 64;
    uint8_t *r2p2 = src_img + (2 * 4 + 2) * 4;
    r2p2[0] = 0;   r2p2[1] = 255; r2p2[2] = 0;  r2p2[3] = 255;

    /* Upload via PIXEL_UNPACK_BUFFER (PBO)! */
    X3dGLuint upbo = x3d_gl_create_buffer(ctx);
    x3d_gl_bind_buffer(ctx, GL_PIXEL_UNPACK_BUFFER, upbo);
    x3d_gl_buffer_data(ctx, GL_PIXEL_UNPACK_BUFFER, sizeof(src_img), src_img, GL_STATIC_DRAW);

    X3dGLuint tex = x3d_gl_create_texture(ctx);
    x3d_gl_bind_texture(ctx, GL_TEXTURE_2D, tex);
    x3d_gl_tex_image_2d(ctx, GL_TEXTURE_2D, 0, GL_RGBA8, 2, 2, 0, GL_RGBA, GL_UNSIGNED_BYTE, (const void *)0, 0u);
    ASSERT_TRUE(x3d_gl_get_error(ctx) == GL_NO_ERROR, "PBO texImage2D unpack");
    x3d_gl_bind_buffer(ctx, GL_PIXEL_UNPACK_BUFFER, 0u);

    /* Because FLIP_Y=1, texture row 0 received src row 2 premultiplied: (255*64/255=64, 0, 0, 64) */
    const X3dGlesTexture *gtex = x3d_gles_get_texture(ctx, tex);
    ASSERT_TRUE(gtex && gtex->mips[0][0].data[0] == 64u && gtex->mips[0][0].data[3] == 64u,
                "FLIP_Y + PREMULTIPLY_ALPHA + SKIP/ROW_LENGTH + PBO exact texel");
    /* Texture row 1 received src row 1 premultiplied: (200*128/255=100, 100*128/255=50, 25, 128) */
    ASSERT_TRUE(gtex->mips[0][0].data[8] == 100u && gtex->mips[0][0].data[9] == 50u,
                "second flipped row premultiplied");

    /* Reset unpack state & test RGB->RGBA, 565, 4444, 5551, 10_10_10_2, LUMINANCE, ALPHA, F16, F32, 3D */
    x3d_gl_pixel_storei(ctx, GL_UNPACK_FLIP_Y_WEBGL, 0);
    x3d_gl_pixel_storei(ctx, GL_UNPACK_PREMULTIPLY_ALPHA_WEBGL, 0);
    x3d_gl_pixel_storei(ctx, GL_UNPACK_ROW_LENGTH, 0);
    x3d_gl_pixel_storei(ctx, GL_UNPACK_SKIP_PIXELS, 0);
    x3d_gl_pixel_storei(ctx, GL_UNPACK_SKIP_ROWS, 0);

    uint8_t rgb1[3] = {12, 34, 56}; /* 3 bytes tightly sized with UNPACK_ALIGNMENT=4! */
    x3d_gl_tex_image_2d(ctx, GL_TEXTURE_2D, 0, GL_RGB, 1, 1, 0, GL_RGB, GL_UNSIGNED_BYTE, rgb1, sizeof(rgb1));
    ASSERT_TRUE(x3d_gl_get_error(ctx) == GL_NO_ERROR &&
                gtex->mips[0][0].data[0] == 12u && gtex->mips[0][0].data[2] == 56u && gtex->mips[0][0].data[3] == 255u,
                "RGB->RGBA expansion with A=255");

    uint16_t px565 = (31u << 11u) | (0u << 5u) | 31u; /* pure magenta */
    x3d_gl_tex_image_2d(ctx, GL_TEXTURE_2D, 0, GL_RGB, 1, 1, 0, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, &px565, sizeof(px565));
    ASSERT_TRUE(gtex->mips[0][0].data[0] == 255u && gtex->mips[0][0].data[1] == 0u && gtex->mips[0][0].data[2] == 255u,
                "RGB565 unpack");

    uint8_t lum = 77u;
    x3d_gl_tex_image_2d(ctx, GL_TEXTURE_2D, 0, GL_LUMINANCE, 1, 1, 0, GL_LUMINANCE, GL_UNSIGNED_BYTE, &lum, 1u);
    ASSERT_TRUE(gtex->mips[0][0].data[0] == 77u && gtex->mips[0][0].data[1] == 77u &&
                gtex->mips[0][0].data[2] == 77u && gtex->mips[0][0].data[3] == 255u,
                "LUMINANCE -> (L,L,L,255)");

    uint32_t p10 = 1023u | (512u << 10u) | (0u << 20u) | (3u << 30u);
    x3d_gl_tex_image_2d(ctx, GL_TEXTURE_2D, 0, GL_RGB10_A2, 1, 1, 0, GL_RGBA, GL_UNSIGNED_INT_2_10_10_10_REV, &p10, 4u);
    ASSERT_TRUE(x3d_gl_get_error(ctx) == GL_NO_ERROR && gtex->rhi_format == X3D_FMT_RGB10A2_UNORM, "RGB10_A2 unpack");

    uint16_t hf[4] = { x3d_f32_to_f16(0.5f), x3d_f32_to_f16(1.5f), x3d_f32_to_f16(-2.0f), x3d_f32_to_f16(1.0f) };
    x3d_gl_tex_image_2d(ctx, GL_TEXTURE_2D, 0, GL_RGBA16F, 1, 1, 0, GL_RGBA, GL_HALF_FLOAT, hf, sizeof(hf));
    ASSERT_TRUE(x3d_gl_get_error(ctx) == GL_NO_ERROR && gtex->rhi_format == X3D_FMT_RGBA16_FLOAT, "RGBA16F unpack");

    /* 3D Texture with SKIP_IMAGES + IMAGE_HEIGHT + generateMipmap */
    X3dGLuint tex3d = x3d_gl_create_texture(ctx);
    x3d_gl_bind_texture(ctx, GL_TEXTURE_3D, tex3d);
    x3d_gl_tex_storage_3d(ctx, GL_TEXTURE_3D, 2, GL_RGBA8, 2, 2, 2);
    uint8_t vol[2 * 2 * 3 * 4]; /* 3 slices of 2x2, skip 1st slice! */
    memset(vol, 99, sizeof(vol));
    x3d_gl_pixel_storei(ctx, GL_UNPACK_SKIP_IMAGES, 1);
    x3d_gl_tex_sub_image_3d(ctx, GL_TEXTURE_3D, 0, 0, 0, 0, 2, 2, 2, GL_RGBA, GL_UNSIGNED_BYTE, vol, sizeof(vol));
    x3d_gl_pixel_storei(ctx, GL_UNPACK_SKIP_IMAGES, 0);
    x3d_gl_generate_mipmap(ctx, GL_TEXTURE_3D);
    ASSERT_TRUE(x3d_gl_get_error(ctx) == GL_NO_ERROR &&
                x3d_gles_get_texture(ctx, tex3d)->mips[0][1].data[0] == 99u, "3D texStorage + subImage + generateMipmap");

    /* 2. Verify readPixels (GL bottom-left origin!) vs present_readback_argb (top-left premultiplied 0xAARRGGBB!) */
    /* Paint top row (RHI y=0) RED (200, 0, 0, 128) and bottom row (RHI y=1) BLUE (0, 0, 200, 255) directly */
    x3d_gles_ensure_default_fb_cleared(ctx);
    x3d_gles_flush_commands(ctx, true);
    uint8_t top_red[4 * 4], bot_blue[4 * 4];
    bool is_bgra = (ctx->default_color_fmt == X3D_FMT_BGRA8_UNORM);
    for (int i = 0; i < 4; ++i) {
        top_red[i * 4 + 0] = is_bgra ? 0   : 200;
        top_red[i * 4 + 1] = 0;
        top_red[i * 4 + 2] = is_bgra ? 200 : 0;
        top_red[i * 4 + 3] = 128;
        bot_blue[i * 4 + 0] = is_bgra ? 200 : 0;
        bot_blue[i * 4 + 1] = 0;
        bot_blue[i * 4 + 2] = is_bgra ? 0   : 200;
        bot_blue[i * 4 + 3] = 255;
    }
    mock_write_tex(mdev, ctx->default_color_tex, 0u, 0u, 0u, 0u, 4u, 1u, 1u, top_red, 16u, 1u);
    mock_write_tex(mdev, ctx->default_color_tex, 0u, 0u, 1u, 0u, 4u, 1u, 1u, bot_blue, 16u, 1u);

    /* glReadPixels via PIXEL_PACK_BUFFER: row 0 MUST be bottom-left (BLUE: R=0, G=0, B=200, A=255),
     * row 1 MUST be top-left (RED: R=200, G=0, B=0, A=128)! */
    X3dGLuint ppbo = x3d_gl_create_buffer(ctx);
    x3d_gl_bind_buffer(ctx, GL_PIXEL_PACK_BUFFER, ppbo);
    x3d_gl_buffer_data(ctx, GL_PIXEL_PACK_BUFFER, 4 * 2 * 4, NULL, GL_DYNAMIC_READ);
    x3d_gl_read_pixels(ctx, 0, 0, 4, 2, GL_RGBA, GL_UNSIGNED_BYTE, (void *)0, 0u);
    uint8_t rp_out[4 * 2 * 4] = {0};
    x3d_gl_get_buffer_sub_data(ctx, GL_PIXEL_PACK_BUFFER, 0, sizeof(rp_out), rp_out);
    x3d_gl_bind_buffer(ctx, GL_PIXEL_PACK_BUFFER, 0u);
    ASSERT_TRUE(rp_out[0] == 0u && rp_out[2] == 200u && rp_out[3] == 255u,
                "readPixels row 0 is GL bottom-left (BLUE)");
    ASSERT_TRUE(rp_out[16 + 0] == 200u && rp_out[16 + 2] == 0u && rp_out[16 + 3] == 128u,
                "readPixels row 1 is GL top-left (RED)");

    /* x3d_gl_present_readback_argb: row 0 MUST be top-left premultiplied 0xAARRGGBB:
     * A=128 (0x80), R=200*128/255=100 (0x64), G=0, B=0 -> 0x80640000!
     * row 1 MUST be bottom-left 0xFF0000C8! */
    uint32_t argb[4 * 2] = {0};
    ASSERT_TRUE(x3d_gl_present_readback_argb(ctx, argb, 4u, true) == X3D_OK, "present_readback_argb");
    ASSERT_TRUE(argb[0] == 0x80640000u, "Roman compositor row 0 is top-left premultiplied 0x80640000");
    ASSERT_TRUE(argb[4] == 0xFF0000C8u, "Roman compositor row 1 is bottom-left 0xFF0000C8");

    /* Because preserveDrawingBuffer == false & mark_composited == true, next readback auto-clears to 0! */
    X3dExternalSurfaceDesc surf;
    ASSERT_TRUE(x3d_gl_present_export_surface(ctx, &surf, false) == X3D_OK &&
                surf.kind == X3D_EXT_SURFACE_IOSURFACE && surf.width == 4u && surf.height == 2u,
                "present_export_surface zero-copy IOSurface");
    ASSERT_TRUE(x3d_gl_present_readback_argb(ctx, argb, 4u, false) == X3D_OK && argb[0] == 0u && argb[4] == 0u,
                "preserveDrawingBuffer=false auto-clears after composite");

    x3d_gl_context_destroy(ctx);
    x3d_device_destroy(mdev);
    ASSERT_TRUE(!ts.corrupted && ts.live_blocks == 0u && ts.live_bytes == 0u,
                "Pixel & Present zero memory leaks");
    printf("[PASS] test_pixel_unpack_pack_pbo_and_present\n");
    return true;
}

/* ==========================================================================
 * Test 3: WebGL 2.0 VAO, UBO, Samplers, MRT FBO, Feedback Loop, XFB & Sync
 * ========================================================================== */

static bool test_webgl2_vao_ubo_mrt_xfb_queries_and_sync(void)
{
    TrackStats ts;
    X3dAllocator alloc = make_tracker(&ts);
    MockRhiState *ms = NULL;
    X3dDevice *mdev = create_mock_device(&alloc, &ms);

    X3dGlConfig cfg;
    x3d_gl_config_init(&cfg, true, 64u, 64u);
    cfg.allocator = alloc;
    cfg.shared_device = mdev;

    X3dGlContext *ctx = NULL;
    ASSERT_TRUE(x3d_gl_context_create(&cfg, &ctx) == X3D_OK, "WebGL2 ctx create");

    static const char *k_vs2 =
        "#version 300 es\n"
        "in vec4 a_pos;\n"
        "in vec4 a_inst;\n"
        "uniform SceneBlock {\n"
        "    mat4 u_proj;\n"
        "    vec4 u_tint;\n"
        "};\n"
        "out vec4 v_out;\n"
        "void main() {\n"
        "    v_out = a_pos + a_inst + u_tint;\n"
        "    gl_Position = u_proj * a_pos;\n"
        "}\n";
    static const char *k_fs2 =
        "#version 300 es\n"
        "precision highp float;\n"
        "in vec4 v_out;\n"
        "uniform sampler2D u_map;\n"
        "layout(location = 0) out vec4 o_c0;\n"
        "layout(location = 1) out vec4 o_c1;\n"
        "void main() {\n"
        "    vec4 s = texture(u_map, v_out.xy);\n"
        "    o_c0 = v_out + s;\n"
        "    o_c1 = v_out * 0.5;\n"
        "}\n";

    const char *xfb_vars[1] = { "v_out" };
    X3dGLuint prog = compile_and_link_helper(ctx, k_vs2, k_fs2, 1u, xfb_vars, GL_INTERLEAVED_ATTRIBS);
    ASSERT_TRUE(prog != 0u, "WebGL2 ES 3.00 UBO+MRT+XFB program linked");
    x3d_gl_use_program(ctx, prog);

    /* XFB varying reflection */
    char xname[64] = {0}; X3dGLint xsz = 0; X3dGLenum xty = 0u;
    ASSERT_TRUE(x3d_gl_get_transform_feedback_varying(ctx, prog, 0u, xname, sizeof(xname), &xsz, &xty) &&
                strcmp(xname, "v_out") == 0 && xty == GL_FLOAT_VEC4, "XFB varying reflection");

    /* UBO reflection & binding */
    X3dGLuint blk_idx = x3d_gl_get_uniform_block_index(ctx, prog, "SceneBlock");
    ASSERT_TRUE(blk_idx != GL_INVALID_INDEX, "SceneBlock UBO found");
    X3dGLint blk_sz = 0;
    x3d_gl_get_active_uniform_blockiv(ctx, prog, blk_idx, GL_UNIFORM_BLOCK_DATA_SIZE, &blk_sz);
    ASSERT_TRUE(blk_sz == 80, "SceneBlock std140 size == 80 (mat4=64 + vec4=16)");
    x3d_gl_uniform_block_binding(ctx, prog, blk_idx, 2u);

    const char *unames[2] = { "u_proj", "u_tint" };
    X3dGLuint uindices[2] = {0};
    x3d_gl_get_uniform_indices(ctx, prog, 2, unames, uindices);
    X3dGLint uoffs[2] = {-1, -1};
    x3d_gl_get_active_uniformsiv(ctx, prog, 2, uindices, GL_UNIFORM_OFFSET, uoffs);
    ASSERT_TRUE(uoffs[0] == 0 && uoffs[1] == 64, "UBO member offsets 0 and 64");

    X3dGLuint ubo = x3d_gl_create_buffer(ctx);
    x3d_gl_bind_buffer(ctx, GL_UNIFORM_BUFFER, ubo);
    uint8_t ubo_bytes[512];
    memset(ubo_bytes, 0, sizeof(ubo_bytes));
    x3d_gl_buffer_data(ctx, GL_UNIFORM_BUFFER, sizeof(ubo_bytes), ubo_bytes, GL_DYNAMIC_DRAW);
    /* Unaligned bindBufferRange (offset 16 != multiple of 256) -> GL_INVALID_VALUE */
    x3d_gl_bind_buffer_range(ctx, GL_UNIFORM_BUFFER, 2u, ubo, 16, 80);
    ASSERT_TRUE(x3d_gl_get_error(ctx) == GL_INVALID_VALUE, "unaligned UBO bindBufferRange -> GL_INVALID_VALUE");
    x3d_gl_bind_buffer_range(ctx, GL_UNIFORM_BUFFER, 2u, ubo, 256, 80);
    ASSERT_TRUE(x3d_gl_get_error(ctx) == GL_NO_ERROR, "256B-aligned UBO bindBufferRange OK");

    /* copyBufferSubData same-buffer overlap check -> GL_INVALID_VALUE */
    x3d_gl_copy_buffer_sub_data(ctx, GL_UNIFORM_BUFFER, GL_UNIFORM_BUFFER, 0, 32, 64);
    ASSERT_TRUE(x3d_gl_get_error(ctx) == GL_INVALID_VALUE, "overlapping copyBufferSubData -> GL_INVALID_VALUE");
    x3d_gl_copy_buffer_sub_data(ctx, GL_UNIFORM_BUFFER, GL_UNIFORM_BUFFER, 0, 128, 64);
    ASSERT_TRUE(x3d_gl_get_error(ctx) == GL_NO_ERROR, "disjoint copyBufferSubData OK");

    /* VAO + Instanced attributes */
    X3dGLuint vao = x3d_gl_create_vertex_array(ctx);
    x3d_gl_bind_vertex_array(ctx, vao);
    X3dGLuint vbo = x3d_gl_create_buffer(ctx);
    x3d_gl_bind_buffer(ctx, GL_ARRAY_BUFFER, vbo);
    float vdata[6 * 4];
    for (int i = 0; i < 24; ++i) vdata[i] = (float)i * 0.1f;
    x3d_gl_buffer_data(ctx, GL_ARRAY_BUFFER, sizeof(vdata), vdata, GL_STATIC_DRAW);

    X3dGLint l_pos  = x3d_gl_get_attrib_location(ctx, prog, "a_pos");
    X3dGLint l_inst = x3d_gl_get_attrib_location(ctx, prog, "a_inst");
    x3d_gl_enable_vertex_attrib_array(ctx, (X3dGLuint)l_pos);
    x3d_gl_vertex_attrib_pointer(ctx, (X3dGLuint)l_pos, 4, GL_FLOAT, false, 16, 0);
    x3d_gl_enable_vertex_attrib_array(ctx, (X3dGLuint)l_inst);
    x3d_gl_vertex_attrib_pointer(ctx, (X3dGLuint)l_inst, 4, GL_FLOAT, false, 16, 0);
    x3d_gl_vertex_attrib_divisor(ctx, (X3dGLuint)l_inst, 1u);

    /* Sampler object */
    X3dGLuint smp = x3d_gl_create_sampler(ctx);
    x3d_gl_sampler_parameteri(ctx, smp, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    x3d_gl_sampler_parameteri(ctx, smp, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    x3d_gl_bind_sampler(ctx, 0u, smp);

    /* MRT FBO + Feedback-Loop Security Check */
    X3dGLuint fbo = x3d_gl_create_framebuffer(ctx);
    X3dGLuint ct0 = x3d_gl_create_texture(ctx);
    X3dGLuint ct1 = x3d_gl_create_texture(ctx);
    x3d_gl_bind_texture(ctx, GL_TEXTURE_2D, ct0);
    x3d_gl_tex_storage_2d(ctx, GL_TEXTURE_2D, 1, GL_RGBA8, 32, 32);
    x3d_gl_bind_texture(ctx, GL_TEXTURE_2D, ct1);
    x3d_gl_tex_storage_2d(ctx, GL_TEXTURE_2D, 1, GL_RGBA8, 32, 32);

    x3d_gl_bind_framebuffer(ctx, GL_FRAMEBUFFER, fbo);
    x3d_gl_framebuffer_texture_2d(ctx, GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, ct0, 0);
    x3d_gl_framebuffer_texture_2d(ctx, GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, ct1, 0);
    const X3dGLenum dbufs[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
    x3d_gl_draw_buffers(ctx, 2, dbufs);
    ASSERT_TRUE(x3d_gl_check_framebuffer_status(ctx, GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE, "MRT FBO complete");

    /* ct1 is currently bound to active texture unit 0 AND attached to fbo -> feedback loop! */
    x3d_gl_draw_arrays_instanced(ctx, GL_TRIANGLES, 0, 3, 2);
    ASSERT_TRUE(x3d_gl_get_error(ctx) == GL_INVALID_OPERATION, "FBO<->Texture feedback loop -> GL_INVALID_OPERATION");

    /* Unbind ct1 from unit 0, clearBufferfv MRT, and draw cleanly */
    x3d_gl_bind_texture(ctx, GL_TEXTURE_2D, 0u);
    const float c0_clear[4] = {0.0f, 1.0f, 0.0f, 1.0f};
    x3d_gl_clear_bufferfv(ctx, GL_COLOR, 0, c0_clear);
    ASSERT_TRUE(x3d_gl_get_error(ctx) == GL_NO_ERROR, "clearBufferfv MRT");

    /* Blit into 4x MSAA default FBO 0 must raise GL_INVALID_OPERATION per GLES 3.0;
     * Blit from 4x MSAA RBO FBO -> 1x texture FBO resolves cleanly with GL_NO_ERROR! */
    x3d_gl_bind_framebuffer(ctx, GL_READ_FRAMEBUFFER, fbo);
    x3d_gl_bind_framebuffer(ctx, GL_DRAW_FRAMEBUFFER, 0u);
    x3d_gl_blit_framebuffer(ctx, 0, 0, 32, 32, 0, 0, 32, 32, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    ASSERT_TRUE(x3d_gl_get_error(ctx) == GL_INVALID_OPERATION, "blit into 4x MSAA draw FBO -> INVALID_OPERATION");

    X3dGLuint msaa_fbo = x3d_gl_create_framebuffer(ctx);
    X3dGLuint msaa_rbo = x3d_gl_create_renderbuffer(ctx);
    x3d_gl_bind_renderbuffer(ctx, GL_RENDERBUFFER, msaa_rbo);
    x3d_gl_renderbuffer_storage_multisample(ctx, GL_RENDERBUFFER, 4, GL_RGBA8, 32, 32);
    x3d_gl_bind_framebuffer(ctx, GL_READ_FRAMEBUFFER, msaa_fbo);
    x3d_gl_framebuffer_renderbuffer(ctx, GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, msaa_rbo);
    x3d_gl_bind_framebuffer(ctx, GL_DRAW_FRAMEBUFFER, fbo);
    x3d_gl_blit_framebuffer(ctx, 0, 0, 32, 32, 0, 0, 32, 32, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    ASSERT_TRUE(x3d_gl_get_error(ctx) == GL_NO_ERROR, "blitFramebuffer 4x MSAA RBO -> 1x FBO resolve");
    x3d_gl_bind_framebuffer(ctx, GL_FRAMEBUFFER, 0u);

    /* Transform Feedback Capture + Primitives-Written Query + Overflow Security */
    X3dGLuint xfb_obj = x3d_gl_create_transform_feedback(ctx);
    X3dGLuint xfb_buf = x3d_gl_create_buffer(ctx);
    x3d_gl_bind_transform_feedback(ctx, GL_TRANSFORM_FEEDBACK, xfb_obj);
    x3d_gl_bind_buffer(ctx, GL_TRANSFORM_FEEDBACK_BUFFER, xfb_buf);
    x3d_gl_buffer_data(ctx, GL_TRANSFORM_FEEDBACK_BUFFER, 6 * 16, NULL, GL_DYNAMIC_READ); /* room for 6 vec4s = 2 tris */
    x3d_gl_bind_buffer_base(ctx, GL_TRANSFORM_FEEDBACK_BUFFER, 0u, xfb_buf);

    X3dGLuint q_xfb = x3d_gl_create_query(ctx);
    x3d_gl_begin_query(ctx, GL_TRANSFORM_FEEDBACK_PRIMITIVES_WRITTEN, q_xfb);
    x3d_gl_begin_transform_feedback(ctx, GL_TRIANGLES);

    /* Indexed draw while XFB active & unpaused MUST fail with GL_INVALID_OPERATION */
    X3dGLuint ibo = x3d_gl_create_buffer(ctx);
    uint16_t idx[3] = {0, 1, 2};
    x3d_gl_bind_buffer(ctx, GL_ELEMENT_ARRAY_BUFFER, ibo);
    x3d_gl_buffer_data(ctx, GL_ELEMENT_ARRAY_BUFFER, sizeof(idx), idx, GL_STATIC_DRAW);
    x3d_gl_draw_elements(ctx, GL_TRIANGLES, 3, GL_UNSIGNED_SHORT, 0);
    ASSERT_TRUE(x3d_gl_get_error(ctx) == GL_INVALID_OPERATION, "drawElements during active XFB -> INVALID_OPERATION");

    /* Pause XFB -> drawRangeElements allowed while paused! */
    x3d_gl_pause_transform_feedback(ctx);
    x3d_gl_draw_range_elements(ctx, GL_TRIANGLES, 0u, 2u, 3, GL_UNSIGNED_SHORT, 0);
    ASSERT_TRUE(x3d_gl_get_error(ctx) == GL_NO_ERROR, "drawRangeElements while XFB paused OK");
    x3d_gl_resume_transform_feedback(ctx);

    /* Capture 2 instanced triangles (6 vertices = 96 bytes, exact fit!) */
    x3d_gl_draw_arrays_instanced(ctx, GL_TRIANGLES, 0, 3, 2);
    ASSERT_TRUE(x3d_gl_get_error(ctx) == GL_NO_ERROR, "XFB instanced capture OK");
    /* Third triangle overflows 96-byte XFB buffer -> GL_INVALID_OPERATION! */
    x3d_gl_draw_arrays(ctx, GL_TRIANGLES, 0, 3);
    ASSERT_TRUE(x3d_gl_get_error(ctx) == GL_INVALID_OPERATION, "XFB buffer overflow -> GL_INVALID_OPERATION");

    x3d_gl_end_transform_feedback(ctx);
    x3d_gl_end_query(ctx, GL_TRANSFORM_FEEDBACK_PRIMITIVES_WRITTEN);
    X3dGLuint prims_written = 0u;
    x3d_gl_get_query_objectuiv(ctx, q_xfb, GL_QUERY_RESULT, &prims_written);
    ASSERT_TRUE(prims_written == 2u, "XFB primitives written query == 2");

    /* Occlusion query & Sync Fence */
    X3dGLuint q_occ = x3d_gl_create_query(ctx);
    x3d_gl_begin_query(ctx, GL_ANY_SAMPLES_PASSED, q_occ);
    x3d_gl_draw_arrays(ctx, GL_TRIANGLES, 0, 3);
    x3d_gl_end_query(ctx, GL_ANY_SAMPLES_PASSED);
    X3dGLuint occ_res = 0u;
    x3d_gl_get_query_objectuiv(ctx, q_occ, GL_QUERY_RESULT, &occ_res);
    ASSERT_TRUE(occ_res == 1u, "ANY_SAMPLES_PASSED query == 1");

    X3dGLsync fence = x3d_gl_fence_sync(ctx, GL_SYNC_GPU_COMMANDS_COMPLETE, 0u);
    ASSERT_TRUE(fence != NULL && x3d_gl_is_sync(ctx, fence), "fenceSync created");
    ASSERT_TRUE(x3d_gl_client_wait_sync(ctx, fence, GL_SYNC_FLUSH_COMMANDS_BIT, 1000ULL) == GL_ALREADY_SIGNALED,
                "clientWaitSync signaled");
    x3d_gl_wait_sync(ctx, fence, 0u, GL_TIMEOUT_IGNORED);
    X3dGLint sync_st = 0;
    x3d_gl_get_synciv(ctx, fence, GL_SYNC_STATUS, &sync_st);
    ASSERT_TRUE(sync_st == (X3dGLint)GL_SIGNALED, "getSynciv GL_SIGNALED");
    x3d_gl_delete_sync(ctx, fence);

    x3d_gl_context_destroy(ctx);
    x3d_device_destroy(mdev);
    ASSERT_TRUE(!ts.corrupted && ts.live_blocks == 0u && ts.live_bytes == 0u,
                "WebGL2 zero memory leaks (live_blocks == 0 && live_bytes == 0)");
    printf("[PASS] test_webgl2_vao_ubo_mrt_xfb_queries_and_sync\n");
    return true;
}

/* ==========================================================================
 * Test 4: Optional Native Hardware GPU End-to-End Render + Zero-Copy IOSurface
 * ========================================================================== */

static bool test_native_hardware_gpu_if_available(void)
{
    if (!x3d_backend_compiled(X3D_BACKEND_AUTO)) {
        printf("[SKIP] test_native_hardware_gpu_if_available (standalone mock build)\n");
        return true;
    }

    TrackStats ts;
    X3dAllocator alloc = make_tracker(&ts);
    X3dGlConfig cfg;
    x3d_gl_config_init(&cfg, true, 64u, 64u);
    cfg.allocator = alloc;
    cfg.antialias = true; /* Exercise 4x MSAA resolve -> 1x IOSurface! */
    cfg.preserve_drawing_buffer = false;

    X3dGlContext *ctx = NULL;
    if (x3d_gl_context_create(&cfg, &ctx) != X3D_OK || !ctx) {
        ASSERT_TRUE(ts.live_blocks == 0u && ts.live_bytes == 0u, "clean failure allocs");
        printf("[SKIP] test_native_hardware_gpu_if_available (no headless GPU device)\n");
        return true;
    }

    static const char *k_hw_vs =
        "#version 300 es\n"
        "in vec2 a_pos;\n"
        "uniform float u_scale;\n"
        "out vec2 v_ndc;\n"
        "void main() { v_ndc = a_pos; gl_Position = vec4(a_pos * u_scale, 0.0, 1.0); }\n";
    static const char *k_hw_fs =
        "#version 300 es\n"
        "precision highp float;\n"
        "in vec2 v_ndc;\n"
        "uniform vec4 u_top_col;\n"
        "uniform vec4 u_bot_col;\n"
        "out vec4 o_frag;\n"
        "void main() { o_frag = (v_ndc.y >= 0.0) ? u_top_col : u_bot_col; }\n";

    X3dGLuint prog = compile_and_link_helper(ctx, k_hw_vs, k_hw_fs, 0u, NULL, 0u);
    ASSERT_TRUE(prog != 0u, "Hardware GPU WebGL2 shader compiled & linked");
    x3d_gl_use_program(ctx, prog);

    float sc = 1.0f;
    float top_c[4] = {1.0f, 0.0f, 0.0f, 1.0f}; /* RED at NDC +Y (top) */
    float bot_c[4] = {0.0f, 1.0f, 0.0f, 1.0f}; /* GREEN at NDC -Y (bottom) */
    x3d_gl_uniform_f(ctx, x3d_gl_get_uniform_location(ctx, prog, "u_scale"), 1u, 1, &sc);
    x3d_gl_uniform_f(ctx, x3d_gl_get_uniform_location(ctx, prog, "u_top_col"), 4u, 1, top_c);
    x3d_gl_uniform_f(ctx, x3d_gl_get_uniform_location(ctx, prog, "u_bot_col"), 4u, 1, bot_c);

    float quad[8] = { -1.0f, -1.0f,  1.0f, -1.0f,  -1.0f, 1.0f,  1.0f, 1.0f };
    X3dGLuint vbo = x3d_gl_create_buffer(ctx);
    x3d_gl_bind_buffer(ctx, GL_ARRAY_BUFFER, vbo);
    x3d_gl_buffer_data(ctx, GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    X3dGLint lp = x3d_gl_get_attrib_location(ctx, prog, "a_pos");
    x3d_gl_enable_vertex_attrib_array(ctx, (X3dGLuint)lp);
    x3d_gl_vertex_attrib_pointer(ctx, (X3dGLuint)lp, 2, GL_FLOAT, false, 8, 0);

    x3d_gl_draw_arrays(ctx, GL_TRIANGLE_STRIP, 0, 4);
    ASSERT_TRUE(x3d_gl_get_error(ctx) == GL_NO_ERROR, "Hardware GPU drawArrays");

    /* 1. glReadPixels(0, 0) = bottom-left = GREEN; glReadPixels(0, 63) = top-left = RED */
    uint8_t px_bot[4] = {0}, px_top[4] = {0};
    x3d_gl_read_pixels(ctx, 32, 4,  1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px_bot, 4u);
    x3d_gl_read_pixels(ctx, 32, 60, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px_top, 4u);
    ASSERT_TRUE(px_bot[1] > 240u && px_bot[0] < 15u, "Hardware glReadPixels bottom-left is GREEN");
    ASSERT_TRUE(px_top[0] > 240u && px_top[1] < 15u, "Hardware glReadPixels top-left is RED");

    /* 2. Roman compositor readback: top row (y=4) is RED (0xFFFF0000), bottom row (y=60) is GREEN (0xFF00FF00) */
    uint32_t argb[64 * 64];
    ASSERT_TRUE(x3d_gl_present_readback_argb(ctx, argb, 64u, false) == X3D_OK, "Hardware Roman ARGB readback");
    ASSERT_TRUE(((argb[4 * 64 + 32] >> 16u) & 0xFFu) > 240u, "Hardware Roman top-left row is RED");
    ASSERT_TRUE(((argb[60 * 64 + 32] >> 8u) & 0xFFu) > 240u, "Hardware Roman bottom-left row is GREEN");

    /* 3. Zero-copy IOSurface export on macOS Metal */
    if (ctx->caps.supports_iosurface) {
        X3dExternalSurfaceDesc surf;
        ASSERT_TRUE(x3d_gl_present_export_surface(ctx, &surf, true) == X3D_OK &&
                    surf.kind == X3D_EXT_SURFACE_IOSURFACE && surf.handle != NULL,
                    "Hardware zero-copy IOSurface export");
    }

    x3d_gl_context_destroy(ctx);
    ASSERT_TRUE(!ts.corrupted && ts.live_blocks == 0u && ts.live_bytes == 0u,
                "Hardware GPU WebGL2 zero memory leaks (live_bytes == 0)");
    printf("[PASS] test_native_hardware_gpu_if_available\n");
    return true;
}

int main(void)
{
    if (!test_webgl1_state_oob_pso_and_loss()) return 1;
    if (!test_pixel_unpack_pack_pbo_and_present()) return 1;
    if (!test_webgl2_vao_ubo_mrt_xfb_queries_and_sync()) return 1;
    if (!test_native_hardware_gpu_if_available()) return 1;
    printf("=== ALL XUPER3D GLES 2.0/3.0 (WEBGL 1.0/2.0) ENGINE TESTS PASSED (0 LEAKS) ===\n");
    return 0;
}
