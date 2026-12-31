/* xuper3d | Common types, custom allocator, arena, buffers, and float16 | 2026-12-31
 * @link: https://shezw.com | @author: shezw | @email: hello@shezw.com */
#ifndef XUPER3D_COMMON_H
#define XUPER3D_COMMON_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdarg.h>

#ifdef __cplusplus
extern "C" {
#endif

#define X3D_ABI_VERSION 1u

typedef enum {
    X3D_OK               = 0,
    X3D_ERR_INVALID_ARG  = 1,
    X3D_ERR_NOMEM        = 2,
    X3D_ERR_UNSUPPORTED  = 3,
    X3D_ERR_COMPILE      = 4,
    X3D_ERR_LINK         = 5,
    X3D_ERR_VALIDATION   = 6,
    X3D_ERR_LIMIT        = 7,
    X3D_ERR_DEVICE_LOST  = 8,
    X3D_ERR_BACKEND      = 9
} X3dStatus;

const char *x3d_status_str(X3dStatus st);

typedef struct {
    void  *user_data;
    void *(*alloc)(void *user_data, size_t bytes);
    void *(*realloc_fn)(void *user_data, void *ptr, size_t old_bytes, size_t new_bytes);
    void  (*free_fn)(void *user_data, void *ptr, size_t bytes);
} X3dAllocator;

X3dAllocator x3d_default_allocator(void);
void *x3d_alloc(const X3dAllocator *a, size_t bytes);
void *x3d_calloc(const X3dAllocator *a, size_t count, size_t elem_bytes);
void *x3d_realloc(const X3dAllocator *a, void *ptr, size_t old_bytes, size_t new_bytes);
void  x3d_free(const X3dAllocator *a, void *ptr, size_t bytes);
char *x3d_strdup(const X3dAllocator *a, const char *s);

/* Fast bump-pointer arena backed by X3dAllocator for <1ms shader compilation. */
typedef struct X3dArenaChunk {
    struct X3dArenaChunk *next;
    size_t                cap;
    size_t                used;
    uint8_t               data[];
} X3dArenaChunk;

typedef struct {
    X3dAllocator   alloc;
    X3dArenaChunk *head;
    size_t         default_chunk_bytes;
} X3dArena;

void  x3d_arena_init(X3dArena *arena, const X3dAllocator *alloc, size_t chunk_bytes);
void *x3d_arena_alloc(X3dArena *arena, size_t bytes, size_t align);
char *x3d_arena_strdup(X3dArena *arena, const char *s);
char *x3d_arena_strndup(X3dArena *arena, const char *s, size_t len);
void  x3d_arena_reset(X3dArena *arena);
void  x3d_arena_destroy(X3dArena *arena);

/* Growable UTF-8 string builder for code generation and diagnostics. */
typedef struct {
    X3dAllocator alloc;
    char        *data;
    size_t       len;
    size_t       cap;
    bool         oom;
} X3dStrBuf;

void x3d_sb_init(X3dStrBuf *sb, const X3dAllocator *alloc);
bool x3d_sb_reserve(X3dStrBuf *sb, size_t extra);
bool x3d_sb_append_n(X3dStrBuf *sb, const char *s, size_t n);
bool x3d_sb_append(X3dStrBuf *sb, const char *s);
bool x3d_sb_append_c(X3dStrBuf *sb, char c);
bool x3d_sb_printf(X3dStrBuf *sb, const char *fmt, ...);
char *x3d_sb_detach(X3dStrBuf *sb, size_t *out_len);
void x3d_sb_free(X3dStrBuf *sb);

/* Growable uint32_t buffer for binary SPIR-V word streams. */
typedef struct {
    X3dAllocator alloc;
    uint32_t    *words;
    size_t       count;
    size_t       cap;
    bool         oom;
} X3dU32Buf;

void     x3d_u32buf_init(X3dU32Buf *b, const X3dAllocator *alloc);
bool     x3d_u32buf_push(X3dU32Buf *b, uint32_t word);
bool     x3d_u32buf_push_n(X3dU32Buf *b, const uint32_t *words, size_t n);
bool     x3d_u32buf_push_str(X3dU32Buf *b, const char *s);
uint32_t *x3d_u32buf_detach(X3dU32Buf *b, size_t *out_count);
void     x3d_u32buf_free(X3dU32Buf *b);

/* Deterministic 64-bit hash and IEEE-754 half-float conversions. */
uint64_t x3d_hash64(const void *data, size_t bytes, uint64_t seed);
uint16_t x3d_f32_to_f16(float f);
float    x3d_f16_to_f32(uint16_t h);

#ifdef __cplusplus
}
#endif

#endif /* XUPER3D_COMMON_H */
