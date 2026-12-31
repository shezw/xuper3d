/* xuper3d | Common allocator, arena, buffers, hashing, and float16 | 2026-12-31
 * @link: https://shezw.com | @author: shezw | @email: hello@shezw.com */
#include "xuper3d/x3d_common.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *x3d_status_str(X3dStatus st)
{
    switch (st) {
        case X3D_OK:              return "OK";
        case X3D_ERR_INVALID_ARG: return "INVALID_ARG";
        case X3D_ERR_NOMEM:       return "NOMEM";
        case X3D_ERR_UNSUPPORTED: return "UNSUPPORTED";
        case X3D_ERR_COMPILE:     return "COMPILE_ERROR";
        case X3D_ERR_LINK:        return "LINK_ERROR";
        case X3D_ERR_VALIDATION:  return "VALIDATION_ERROR";
        case X3D_ERR_LIMIT:       return "LIMIT_EXCEEDED";
        case X3D_ERR_DEVICE_LOST: return "DEVICE_LOST";
        case X3D_ERR_BACKEND:     return "BACKEND_ERROR";
    }
    return "UNKNOWN";
}

static void *libc_alloc(void *ud, size_t bytes)
{
    (void)ud;
    return malloc(bytes ? bytes : 1u);
}

static void *libc_realloc(void *ud, void *ptr, size_t old_bytes, size_t new_bytes)
{
    (void)ud;
    (void)old_bytes;
    return realloc(ptr, new_bytes ? new_bytes : 1u);
}

static void libc_free(void *ud, void *ptr, size_t bytes)
{
    (void)ud;
    (void)bytes;
    free(ptr);
}

X3dAllocator x3d_default_allocator(void)
{
    X3dAllocator a;
    a.user_data = NULL;
    a.alloc = libc_alloc;
    a.realloc_fn = libc_realloc;
    a.free_fn = libc_free;
    return a;
}

static X3dAllocator norm_alloc(const X3dAllocator *a)
{
    return (a && a->alloc && a->free_fn) ? *a : x3d_default_allocator();
}

void *x3d_alloc(const X3dAllocator *a, size_t bytes)
{
    X3dAllocator al = norm_alloc(a);
    return al.alloc(al.user_data, bytes ? bytes : 1u);
}

void *x3d_calloc(const X3dAllocator *a, size_t count, size_t elem_bytes)
{
    if (count && elem_bytes > SIZE_MAX / count) return NULL;
    size_t total = count * elem_bytes;
    void *p = x3d_alloc(a, total ? total : 1u);
    if (p) memset(p, 0, total ? total : 1u);
    return p;
}

void *x3d_realloc(const X3dAllocator *a, void *ptr, size_t old_bytes, size_t new_bytes)
{
    X3dAllocator al = norm_alloc(a);
    if (!ptr) return x3d_alloc(&al, new_bytes);
    if (al.realloc_fn) return al.realloc_fn(al.user_data, ptr, old_bytes, new_bytes);
    void *np = al.alloc(al.user_data, new_bytes ? new_bytes : 1u);
    if (!np) return NULL;
    size_t copy_n = old_bytes < new_bytes ? old_bytes : new_bytes;
    if (copy_n) memcpy(np, ptr, copy_n);
    al.free_fn(al.user_data, ptr, old_bytes);
    return np;
}

void x3d_free(const X3dAllocator *a, void *ptr, size_t bytes)
{
    if (!ptr) return;
    X3dAllocator al = norm_alloc(a);
    al.free_fn(al.user_data, ptr, bytes);
}

char *x3d_strdup(const X3dAllocator *a, const char *s)
{
    if (!s) return NULL;
    size_t n = strlen(s);
    char *copy = (char *)x3d_alloc(a, n + 1u);
    if (!copy) return NULL;
    memcpy(copy, s, n + 1u);
    return copy;
}

void x3d_arena_init(X3dArena *arena, const X3dAllocator *alloc, size_t chunk_bytes)
{
    arena->alloc = norm_alloc(alloc);
    arena->head = NULL;
    arena->default_chunk_bytes = chunk_bytes >= 4096u ? chunk_bytes : 16384u;
}

void *x3d_arena_alloc(X3dArena *arena, size_t bytes, size_t align)
{
    if (!align) align = sizeof(void *);
    if (!bytes) bytes = 1u;
    X3dArenaChunk *c = arena->head;
    if (c) {
        size_t aligned = (c->used + (align - 1u)) & ~(align - 1u);
        if (aligned <= c->cap && bytes <= c->cap - aligned) {
            void *p = c->data + aligned;
            c->used = aligned + bytes;
            memset(p, 0, bytes);
            return p;
        }
    }
    size_t cap = arena->default_chunk_bytes;
    if (bytes + align > cap) cap = bytes + align;
    X3dArenaChunk *nc = (X3dArenaChunk *)x3d_alloc(&arena->alloc, sizeof(X3dArenaChunk) + cap);
    if (!nc) return NULL;
    nc->next = arena->head;
    nc->cap = cap;
    size_t aligned = (align - 1u) & ~(align - 1u);
    nc->used = aligned + bytes;
    arena->head = nc;
    memset(nc->data + aligned, 0, bytes);
    return nc->data + aligned;
}

char *x3d_arena_strndup(X3dArena *arena, const char *s, size_t len)
{
    char *p = (char *)x3d_arena_alloc(arena, len + 1u, 1u);
    if (!p) return NULL;
    if (len && s) memcpy(p, s, len);
    p[len] = '\0';
    return p;
}

char *x3d_arena_strdup(X3dArena *arena, const char *s)
{
    return s ? x3d_arena_strndup(arena, s, strlen(s)) : NULL;
}

void x3d_arena_reset(X3dArena *arena)
{
    if (!arena->head) return;
    X3dArenaChunk *cur = arena->head->next;
    while (cur) {
        X3dArenaChunk *next = cur->next;
        x3d_free(&arena->alloc, cur, sizeof(X3dArenaChunk) + cur->cap);
        cur = next;
    }
    arena->head->next = NULL;
    arena->head->used = 0u;
}

void x3d_arena_destroy(X3dArena *arena)
{
    X3dArenaChunk *cur = arena->head;
    while (cur) {
        X3dArenaChunk *next = cur->next;
        x3d_free(&arena->alloc, cur, sizeof(X3dArenaChunk) + cur->cap);
        cur = next;
    }
    arena->head = NULL;
}

void x3d_sb_init(X3dStrBuf *sb, const X3dAllocator *alloc)
{
    sb->alloc = norm_alloc(alloc);
    sb->data = NULL;
    sb->len = 0u;
    sb->cap = 0u;
    sb->oom = false;
}

bool x3d_sb_reserve(X3dStrBuf *sb, size_t extra)
{
    if (sb->oom) return false;
    if (extra > SIZE_MAX - sb->len - 1u) { sb->oom = true; return false; }
    size_t need = sb->len + extra + 1u;
    if (need <= sb->cap) return true;
    size_t ncap = sb->cap ? sb->cap * 2u : 256u;
    while (ncap < need) ncap *= 2u;
    char *nd = (char *)x3d_realloc(&sb->alloc, sb->data, sb->cap, ncap);
    if (!nd) { sb->oom = true; return false; }
    sb->data = nd;
    sb->cap = ncap;
    return true;
}

bool x3d_sb_append_n(X3dStrBuf *sb, const char *s, size_t n)
{
    if (!x3d_sb_reserve(sb, n)) return false;
    if (n && s) memcpy(sb->data + sb->len, s, n);
    sb->len += n;
    sb->data[sb->len] = '\0';
    return true;
}

bool x3d_sb_append(X3dStrBuf *sb, const char *s)
{
    return s ? x3d_sb_append_n(sb, s, strlen(s)) : true;
}

bool x3d_sb_append_c(X3dStrBuf *sb, char c)
{
    return x3d_sb_append_n(sb, &c, 1u);
}

bool x3d_sb_printf(X3dStrBuf *sb, const char *fmt, ...)
{
    if (sb->oom) return false;
    va_list ap, ap2;
    va_start(ap, fmt);
    va_copy(ap2, ap);
    int n = vsnprintf(NULL, 0u, fmt, ap);
    va_end(ap);
    if (n < 0 || !x3d_sb_reserve(sb, (size_t)n)) {
        va_end(ap2);
        sb->oom = true;
        return false;
    }
    vsnprintf(sb->data + sb->len, (size_t)n + 1u, fmt, ap2);
    va_end(ap2);
    sb->len += (size_t)n;
    return true;
}

char *x3d_sb_detach(X3dStrBuf *sb, size_t *out_len)
{
    if (sb->oom) {
        x3d_sb_free(sb);
        if (out_len) *out_len = 0u;
        return NULL;
    }
    if (!sb->data) x3d_sb_append_n(sb, "", 0u);
    char *res = sb->data;
    if (out_len) *out_len = sb->len;
    sb->data = NULL;
    sb->len = 0u;
    sb->cap = 0u;
    return res;
}

void x3d_sb_free(X3dStrBuf *sb)
{
    if (sb->data) x3d_free(&sb->alloc, sb->data, sb->cap);
    sb->data = NULL;
    sb->len = 0u;
    sb->cap = 0u;
}

void x3d_u32buf_init(X3dU32Buf *b, const X3dAllocator *alloc)
{
    b->alloc = norm_alloc(alloc);
    b->words = NULL;
    b->count = 0u;
    b->cap = 0u;
    b->oom = false;
}

bool x3d_u32buf_push_n(X3dU32Buf *b, const uint32_t *words, size_t n)
{
    if (b->oom) return false;
    if (n > (SIZE_MAX / sizeof(uint32_t)) - b->count) { b->oom = true; return false; }
    size_t need = b->count + n;
    if (need > b->cap) {
        size_t ncap = b->cap ? b->cap * 2u : 128u;
        while (ncap < need) ncap *= 2u;
        uint32_t *nw = (uint32_t *)x3d_realloc(&b->alloc, b->words,
                                               b->cap * sizeof(uint32_t),
                                               ncap * sizeof(uint32_t));
        if (!nw) { b->oom = true; return false; }
        b->words = nw;
        b->cap = ncap;
    }
    if (n && words) memcpy(b->words + b->count, words, n * sizeof(uint32_t));
    b->count += n;
    return true;
}

bool x3d_u32buf_push(X3dU32Buf *b, uint32_t word)
{
    return x3d_u32buf_push_n(b, &word, 1u);
}

bool x3d_u32buf_push_str(X3dU32Buf *b, const char *s)
{
    if (!s) s = "";
    size_t len = strlen(s);
    size_t words = (len + 4u) / 4u;
    for (size_t w = 0u; w < words; ++w) {
        uint32_t val = 0u;
        for (size_t j = 0u; j < 4u; ++j) {
            size_t idx = w * 4u + j;
            uint32_t byte = idx < len ? (uint8_t)s[idx] : 0u;
            val |= (byte << (j * 8u));
        }
        if (!x3d_u32buf_push(b, val)) return false;
    }
    return true;
}

uint32_t *x3d_u32buf_detach(X3dU32Buf *b, size_t *out_count)
{
    if (b->oom) {
        x3d_u32buf_free(b);
        if (out_count) *out_count = 0u;
        return NULL;
    }
    uint32_t *res = b->words;
    if (out_count) *out_count = b->count;
    b->words = NULL;
    b->count = 0u;
    b->cap = 0u;
    return res;
}

void x3d_u32buf_free(X3dU32Buf *b)
{
    if (b->words) x3d_free(&b->alloc, b->words, b->cap * sizeof(uint32_t));
    b->words = NULL;
    b->count = 0u;
    b->cap = 0u;
}

uint64_t x3d_hash64(const void *data, size_t bytes, uint64_t seed)
{
    const uint8_t *p = (const uint8_t *)data;
    uint64_t h = 14695981039346656037ULL ^ seed;
    for (size_t i = 0u; i < bytes; ++i) {
        h ^= (uint64_t)p[i];
        h *= 1099511628211ULL;
    }
    h ^= h >> 33;
    h *= 0xff51afd7ed558ccdULL;
    h ^= h >> 33;
    return h;
}

uint16_t x3d_f32_to_f16(float f)
{
    uint32_t x;
    memcpy(&x, &f, sizeof(x));
    uint32_t sign = (x >> 16) & 0x8000u;
    int32_t exp = (int32_t)((x >> 23) & 0xFFu) - 127 + 15;
    uint32_t mant = x & 0x7FFFFFu;
    if (exp <= 0) {
        if (exp < -10) return (uint16_t)sign;
        mant = (mant | 0x800000u) >> (1 - exp);
        return (uint16_t)(sign | ((mant + 0x1000u) >> 13));
    } else if (exp == 0xFF - 127 + 15) {
        return (uint16_t)(sign | 0x7C00u | (mant ? ((mant >> 13) | 1u) : 0u));
    }
    uint32_t rounded = mant + 0x1000u;
    if (rounded & 0x800000u) {
        rounded = 0u;
        exp++;
    }
    if (exp >= 31) return (uint16_t)(sign | 0x7C00u);
    return (uint16_t)(sign | ((uint32_t)exp << 10) | (rounded >> 13));
}

float x3d_f16_to_f32(uint16_t h)
{
    uint32_t sign = ((uint32_t)(h & 0x8000u)) << 16;
    uint32_t exp = (h >> 10) & 0x1Fu;
    uint32_t mant = h & 0x03FFu;
    uint32_t out;
    if (exp == 0u) {
        if (mant == 0u) {
            out = sign;
        } else {
            exp = 1u;
            while ((mant & 0x0400u) == 0u) {
                mant <<= 1;
                exp--;
            }
            mant &= 0x03FFu;
            out = sign | ((exp + (127u - 15u)) << 23) | (mant << 13);
        }
    } else if (exp == 31u) {
        out = sign | 0x7F800000u | (mant << 13);
    } else {
        out = sign | ((exp + (127u - 15u)) << 23) | (mant << 13);
    }
    float f;
    memcpy(&f, &out, sizeof(f));
    return f;
}
