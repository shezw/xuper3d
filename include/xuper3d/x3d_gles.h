/* xuper3d | Pure-C11 Stateful WebGL 1.0 & WebGL 2.0 (GLES 2.0/3.0) Engine over x3d_rhi | 2026-12-31
 * @link: https://shezw.com | @author: shezw | @email: hello@shezw.com */
#ifndef XUPER3D_GLES_H
#define XUPER3D_GLES_H

#include "x3d_rhi.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef uint32_t X3dGLenum;
typedef uint8_t  X3dGLboolean;
typedef uint32_t X3dGLbitfield;
typedef int8_t   X3dGLbyte;
typedef int16_t  X3dGLshort;
typedef int32_t  X3dGLint;
typedef int32_t  X3dGLsizei;
typedef uint8_t  X3dGLubyte;
typedef uint16_t X3dGLushort;
typedef uint32_t X3dGLuint;
typedef float    X3dGLfloat;
typedef float    X3dGLclampf;
typedef intptr_t X3dGLintptr;
typedef intptr_t X3dGLsizeiptr;
typedef int64_t  X3dGLint64;
typedef uint64_t X3dGLuint64;
typedef struct X3dGLsyncObj *X3dGLsync;

typedef struct X3dGlContext X3dGlContext;

typedef struct {
    bool           is_webgl2;              /* false = WebGL 1.0, true = WebGL 2.0 */
    uint32_t       width;
    uint32_t       height;
    bool           alpha;                  /* default true */
    bool           depth;                  /* default true */
    bool           stencil;                /* default false */
    bool           antialias;              /* default true (4x MSAA where supported) */
    bool           premultiplied_alpha;    /* default true */
    bool           preserve_drawing_buffer;/* default false */
    bool           fail_if_major_performance_caveat;
    X3dBackendKind preferred_backend;
    X3dAllocator   allocator;
    X3dDevice     *shared_device;          /* Optional borrowed X3dDevice */
} X3dGlConfig;

void      x3d_gl_config_init(X3dGlConfig *cfg, bool is_webgl2, uint32_t width, uint32_t height);
X3dStatus x3d_gl_context_create(const X3dGlConfig *cfg, X3dGlContext **out_ctx);
void      x3d_gl_context_destroy(X3dGlContext *ctx);

/* Drawing buffer lifecycle, resize, context loss simulation/recovery, and zero-copy compositing */
X3dStatus  x3d_gl_resize(X3dGlContext *ctx, uint32_t width, uint32_t height);
void       x3d_gl_get_drawing_buffer_size(const X3dGlContext *ctx, uint32_t *out_w, uint32_t *out_h);
const X3dGlConfig *x3d_gl_get_config(const X3dGlContext *ctx);
X3dDevice *x3d_gl_get_device(const X3dGlContext *ctx);
bool       x3d_gl_is_context_lost(const X3dGlContext *ctx);
void       x3d_gl_lose_context(X3dGlContext *ctx);
X3dStatus  x3d_gl_restore_context(X3dGlContext *ctx);

/* Resolve MSAA, flush pending commands, and export top-left premultiplied ARGB8888 (0xAARRGGBB)
 * or external GPU surface for page compositing, respecting preserveDrawingBuffer & premultipliedAlpha. */
X3dStatus  x3d_gl_present_readback_argb(X3dGlContext *ctx, uint32_t *dst_argb, uint32_t dst_stride_px,
                                        bool mark_composited);
X3dStatus  x3d_gl_present_export_surface(X3dGlContext *ctx, X3dExternalSurfaceDesc *out_surface,
                                         bool mark_composited);

/* Core GLES 2.0 / WebGL 1.0 Entry Points */
X3dGLenum  x3d_gl_get_error(X3dGlContext *ctx);
void       x3d_gl_active_texture(X3dGlContext *ctx, X3dGLenum texture);
void       x3d_gl_attach_shader(X3dGlContext *ctx, X3dGLuint program, X3dGLuint shader);
void       x3d_gl_bind_attrib_location(X3dGlContext *ctx, X3dGLuint program, X3dGLuint index, const char *name);
void       x3d_gl_bind_buffer(X3dGlContext *ctx, X3dGLenum target, X3dGLuint buffer);
void       x3d_gl_bind_framebuffer(X3dGlContext *ctx, X3dGLenum target, X3dGLuint framebuffer);
void       x3d_gl_bind_renderbuffer(X3dGlContext *ctx, X3dGLenum target, X3dGLuint renderbuffer);
void       x3d_gl_bind_texture(X3dGlContext *ctx, X3dGLenum target, X3dGLuint texture);
void       x3d_gl_blend_color(X3dGlContext *ctx, float r, float g, float b, float a);
void       x3d_gl_blend_equation(X3dGlContext *ctx, X3dGLenum mode);
void       x3d_gl_blend_equation_separate(X3dGlContext *ctx, X3dGLenum mode_rgb, X3dGLenum mode_alpha);
void       x3d_gl_blend_func(X3dGlContext *ctx, X3dGLenum sfactor, X3dGLenum dfactor);
void       x3d_gl_blend_func_separate(X3dGlContext *ctx, X3dGLenum src_rgb, X3dGLenum dst_rgb,
                                      X3dGLenum src_alpha, X3dGLenum dst_alpha);
void       x3d_gl_buffer_data(X3dGlContext *ctx, X3dGLenum target, X3dGLsizeiptr size,
                              const void *data, X3dGLenum usage);
void       x3d_gl_buffer_sub_data(X3dGlContext *ctx, X3dGLenum target, X3dGLintptr offset,
                                  X3dGLsizeiptr size, const void *data);
X3dGLenum  x3d_gl_check_framebuffer_status(X3dGlContext *ctx, X3dGLenum target);
void       x3d_gl_clear(X3dGlContext *ctx, X3dGLbitfield mask);
void       x3d_gl_clear_color(X3dGlContext *ctx, float r, float g, float b, float a);
void       x3d_gl_clear_depth(X3dGlContext *ctx, float depth);
void       x3d_gl_clear_stencil(X3dGlContext *ctx, X3dGLint s);
void       x3d_gl_color_mask(X3dGlContext *ctx, bool r, bool g, bool b, bool a);
void       x3d_gl_compile_shader(X3dGlContext *ctx, X3dGLuint shader);
void       x3d_gl_compressed_tex_image_2d(X3dGlContext *ctx, X3dGLenum target, X3dGLint level,
                                          X3dGLenum internalformat, X3dGLsizei width, X3dGLsizei height,
                                          X3dGLint border, X3dGLsizei image_size, const void *data);
void       x3d_gl_compressed_tex_sub_image_2d(X3dGlContext *ctx, X3dGLenum target, X3dGLint level,
                                              X3dGLint xoffset, X3dGLint yoffset,
                                              X3dGLsizei width, X3dGLsizei height,
                                              X3dGLenum format, X3dGLsizei image_size, const void *data);
void       x3d_gl_copy_tex_image_2d(X3dGlContext *ctx, X3dGLenum target, X3dGLint level,
                                    X3dGLenum internalformat, X3dGLint x, X3dGLint y,
                                    X3dGLsizei width, X3dGLsizei height, X3dGLint border);
void       x3d_gl_copy_tex_sub_image_2d(X3dGlContext *ctx, X3dGLenum target, X3dGLint level,
                                        X3dGLint xoffset, X3dGLint yoffset, X3dGLint x, X3dGLint y,
                                        X3dGLsizei width, X3dGLsizei height);
X3dGLuint  x3d_gl_create_buffer(X3dGlContext *ctx);
X3dGLuint  x3d_gl_create_framebuffer(X3dGlContext *ctx);
X3dGLuint  x3d_gl_create_program(X3dGlContext *ctx);
X3dGLuint  x3d_gl_create_renderbuffer(X3dGlContext *ctx);
X3dGLuint  x3d_gl_create_shader(X3dGlContext *ctx, X3dGLenum type);
X3dGLuint  x3d_gl_create_texture(X3dGlContext *ctx);
void       x3d_gl_cull_face(X3dGlContext *ctx, X3dGLenum mode);
void       x3d_gl_delete_buffer(X3dGlContext *ctx, X3dGLuint buffer);
void       x3d_gl_delete_framebuffer(X3dGlContext *ctx, X3dGLuint framebuffer);
void       x3d_gl_delete_program(X3dGlContext *ctx, X3dGLuint program);
void       x3d_gl_delete_renderbuffer(X3dGlContext *ctx, X3dGLuint renderbuffer);
void       x3d_gl_delete_shader(X3dGlContext *ctx, X3dGLuint shader);
void       x3d_gl_delete_texture(X3dGlContext *ctx, X3dGLuint texture);
void       x3d_gl_depth_func(X3dGlContext *ctx, X3dGLenum func);
void       x3d_gl_depth_mask(X3dGlContext *ctx, bool flag);
void       x3d_gl_depth_range(X3dGlContext *ctx, float z_near, float z_far);
void       x3d_gl_detach_shader(X3dGlContext *ctx, X3dGLuint program, X3dGLuint shader);
void       x3d_gl_disable(X3dGlContext *ctx, X3dGLenum cap);
void       x3d_gl_disable_vertex_attrib_array(X3dGlContext *ctx, X3dGLuint index);
void       x3d_gl_draw_arrays(X3dGlContext *ctx, X3dGLenum mode, X3dGLint first, X3dGLsizei count);
void       x3d_gl_draw_elements(X3dGlContext *ctx, X3dGLenum mode, X3dGLsizei count,
                                X3dGLenum type, X3dGLintptr offset);
void       x3d_gl_enable(X3dGlContext *ctx, X3dGLenum cap);
void       x3d_gl_enable_vertex_attrib_array(X3dGlContext *ctx, X3dGLuint index);
void       x3d_gl_finish(X3dGlContext *ctx);
void       x3d_gl_flush(X3dGlContext *ctx);
void       x3d_gl_framebuffer_renderbuffer(X3dGlContext *ctx, X3dGLenum target, X3dGLenum attachment,
                                           X3dGLenum renderbuffertarget, X3dGLuint renderbuffer);
void       x3d_gl_framebuffer_texture_2d(X3dGlContext *ctx, X3dGLenum target, X3dGLenum attachment,
                                         X3dGLenum textarget, X3dGLuint texture, X3dGLint level);
void       x3d_gl_front_face(X3dGlContext *ctx, X3dGLenum mode);
void       x3d_gl_generate_mipmap(X3dGlContext *ctx, X3dGLenum target);
bool       x3d_gl_get_active_attrib(X3dGlContext *ctx, X3dGLuint program, X3dGLuint index,
                                    char *name_buf, size_t name_cap, X3dGLint *out_size, X3dGLenum *out_type);
bool       x3d_gl_get_active_uniform(X3dGlContext *ctx, X3dGLuint program, X3dGLuint index,
                                     char *name_buf, size_t name_cap, X3dGLint *out_size, X3dGLenum *out_type);
X3dGLint   x3d_gl_get_attrib_location(X3dGlContext *ctx, X3dGLuint program, const char *name);
void       x3d_gl_get_booleanv(X3dGlContext *ctx, X3dGLenum pname, X3dGLboolean *params);
void       x3d_gl_get_buffer_parameteriv(X3dGlContext *ctx, X3dGLenum target, X3dGLenum pname, X3dGLint *params);
void       x3d_gl_get_floatv(X3dGlContext *ctx, X3dGLenum pname, float *params);
void       x3d_gl_get_framebuffer_attachment_parameteriv(X3dGlContext *ctx, X3dGLenum target,
                                                         X3dGLenum attachment, X3dGLenum pname, X3dGLint *params);
void       x3d_gl_get_integerv(X3dGlContext *ctx, X3dGLenum pname, X3dGLint *params);
void       x3d_gl_get_integer64v(X3dGlContext *ctx, X3dGLenum pname, X3dGLint64 *params);
void       x3d_gl_get_programiv(X3dGlContext *ctx, X3dGLuint program, X3dGLenum pname, X3dGLint *params);
const char *x3d_gl_get_program_info_log(X3dGlContext *ctx, X3dGLuint program);
void       x3d_gl_get_renderbuffer_parameteriv(X3dGlContext *ctx, X3dGLenum target, X3dGLenum pname, X3dGLint *params);
void       x3d_gl_get_shaderiv(X3dGlContext *ctx, X3dGLuint shader, X3dGLenum pname, X3dGLint *params);
const char *x3d_gl_get_shader_info_log(X3dGlContext *ctx, X3dGLuint shader);
const char *x3d_gl_get_shader_source(X3dGlContext *ctx, X3dGLuint shader);
const char *x3d_gl_get_translated_shader_source(X3dGlContext *ctx, X3dGLuint shader);
void       x3d_gl_get_shader_precision_format(X3dGlContext *ctx, X3dGLenum shadertype, X3dGLenum precisiontype,
                                              X3dGLint range[2], X3dGLint *precision);
const char *x3d_gl_get_string(X3dGlContext *ctx, X3dGLenum name);
void       x3d_gl_get_tex_parameterfv(X3dGlContext *ctx, X3dGLenum target, X3dGLenum pname, float *params);
void       x3d_gl_get_tex_parameteriv(X3dGlContext *ctx, X3dGLenum target, X3dGLenum pname, X3dGLint *params);
bool       x3d_gl_get_uniformfv(X3dGlContext *ctx, X3dGLuint program, X3dGLint location, float *out_vals, uint32_t *out_count);
bool       x3d_gl_get_uniformiv(X3dGlContext *ctx, X3dGLuint program, X3dGLint location, X3dGLint *out_vals, uint32_t *out_count);
bool       x3d_gl_get_uniformuiv(X3dGlContext *ctx, X3dGLuint program, X3dGLint location, X3dGLuint *out_vals, uint32_t *out_count);
X3dGLint   x3d_gl_get_uniform_location(X3dGlContext *ctx, X3dGLuint program, const char *name);
void       x3d_gl_get_vertex_attribfv(X3dGlContext *ctx, X3dGLuint index, X3dGLenum pname, float *params);
void       x3d_gl_get_vertex_attribiv(X3dGlContext *ctx, X3dGLuint index, X3dGLenum pname, X3dGLint *params);
X3dGLintptr x3d_gl_get_vertex_attrib_offset(X3dGlContext *ctx, X3dGLuint index);
void       x3d_gl_hint(X3dGlContext *ctx, X3dGLenum target, X3dGLenum mode);
bool       x3d_gl_is_buffer(X3dGlContext *ctx, X3dGLuint buffer);
bool       x3d_gl_is_enabled(X3dGlContext *ctx, X3dGLenum cap);
bool       x3d_gl_is_framebuffer(X3dGlContext *ctx, X3dGLuint framebuffer);
bool       x3d_gl_is_program(X3dGlContext *ctx, X3dGLuint program);
bool       x3d_gl_is_renderbuffer(X3dGlContext *ctx, X3dGLuint renderbuffer);
bool       x3d_gl_is_shader(X3dGlContext *ctx, X3dGLuint shader);
bool       x3d_gl_is_texture(X3dGlContext *ctx, X3dGLuint texture);
void       x3d_gl_line_width(X3dGlContext *ctx, float width);
void       x3d_gl_link_program(X3dGlContext *ctx, X3dGLuint program);
void       x3d_gl_pixel_storei(X3dGlContext *ctx, X3dGLenum pname, X3dGLint param);
void       x3d_gl_polygon_offset(X3dGlContext *ctx, float factor, float units);
void       x3d_gl_read_pixels(X3dGlContext *ctx, X3dGLint x, X3dGLint y, X3dGLsizei width, X3dGLsizei height,
                              X3dGLenum format, X3dGLenum type, void *pixels, size_t pixels_byte_cap);
void       x3d_gl_renderbuffer_storage(X3dGlContext *ctx, X3dGLenum target, X3dGLenum internalformat,
                                       X3dGLsizei width, X3dGLsizei height);
void       x3d_gl_sample_coverage(X3dGlContext *ctx, float value, bool invert);
void       x3d_gl_scissor(X3dGlContext *ctx, X3dGLint x, X3dGLint y, X3dGLsizei width, X3dGLsizei height);
void       x3d_gl_shader_source(X3dGlContext *ctx, X3dGLuint shader, const char *source, size_t length);
void       x3d_gl_stencil_func(X3dGlContext *ctx, X3dGLenum func, X3dGLint ref, X3dGLuint mask);
void       x3d_gl_stencil_func_separate(X3dGlContext *ctx, X3dGLenum face, X3dGLenum func, X3dGLint ref, X3dGLuint mask);
void       x3d_gl_stencil_mask(X3dGlContext *ctx, X3dGLuint mask);
void       x3d_gl_stencil_mask_separate(X3dGlContext *ctx, X3dGLenum face, X3dGLuint mask);
void       x3d_gl_stencil_op(X3dGlContext *ctx, X3dGLenum fail, X3dGLenum zfail, X3dGLenum zpass);
void       x3d_gl_stencil_op_separate(X3dGlContext *ctx, X3dGLenum face, X3dGLenum fail, X3dGLenum zfail, X3dGLenum zpass);
void       x3d_gl_tex_image_2d(X3dGlContext *ctx, X3dGLenum target, X3dGLint level, X3dGLint internalformat,
                               X3dGLsizei width, X3dGLsizei height, X3dGLint border,
                               X3dGLenum format, X3dGLenum type, const void *pixels, size_t pixels_byte_len);
void       x3d_gl_tex_parameterf(X3dGlContext *ctx, X3dGLenum target, X3dGLenum pname, float param);
void       x3d_gl_tex_parameteri(X3dGlContext *ctx, X3dGLenum target, X3dGLenum pname, X3dGLint param);
void       x3d_gl_tex_sub_image_2d(X3dGlContext *ctx, X3dGLenum target, X3dGLint level,
                                   X3dGLint xoffset, X3dGLint yoffset, X3dGLsizei width, X3dGLsizei height,
                                   X3dGLenum format, X3dGLenum type, const void *pixels, size_t pixels_byte_len);
void       x3d_gl_uniform_f(X3dGlContext *ctx, X3dGLint loc, uint8_t comps, X3dGLsizei count, const float *v);
void       x3d_gl_uniform_i(X3dGlContext *ctx, X3dGLint loc, uint8_t comps, X3dGLsizei count, const X3dGLint *v);
void       x3d_gl_uniform_ui(X3dGlContext *ctx, X3dGLint loc, uint8_t comps, X3dGLsizei count, const X3dGLuint *v);
void       x3d_gl_uniform_matrix(X3dGlContext *ctx, X3dGLint loc, uint8_t cols, uint8_t rows,
                                 X3dGLsizei count, bool transpose, const float *v);
void       x3d_gl_use_program(X3dGlContext *ctx, X3dGLuint program);
void       x3d_gl_validate_program(X3dGlContext *ctx, X3dGLuint program);
void       x3d_gl_vertex_attrib4f(X3dGlContext *ctx, X3dGLuint index, float x, float y, float z, float w);
void       x3d_gl_vertex_attrib_i4i(X3dGlContext *ctx, X3dGLuint index, X3dGLint x, X3dGLint y, X3dGLint z, X3dGLint w);
void       x3d_gl_vertex_attrib_i4ui(X3dGlContext *ctx, X3dGLuint index, X3dGLuint x, X3dGLuint y, X3dGLuint z, X3dGLuint w);
void       x3d_gl_vertex_attrib_pointer(X3dGlContext *ctx, X3dGLuint index, X3dGLint size, X3dGLenum type,
                                        bool normalized, X3dGLsizei stride, X3dGLintptr offset);
void       x3d_gl_vertex_attrib_ipointer(X3dGlContext *ctx, X3dGLuint index, X3dGLint size, X3dGLenum type,
                                         X3dGLsizei stride, X3dGLintptr offset);
void       x3d_gl_viewport(X3dGlContext *ctx, X3dGLint x, X3dGLint y, X3dGLsizei width, X3dGLsizei height);

/* GLES 3.0 / WebGL 2.0 (& WebGL 1 Extensions: VAO, Instancing, MRT, etc.) Entry Points */
X3dGLuint  x3d_gl_create_vertex_array(X3dGlContext *ctx);
void       x3d_gl_delete_vertex_array(X3dGlContext *ctx, X3dGLuint vao);
bool       x3d_gl_is_vertex_array(X3dGlContext *ctx, X3dGLuint vao);
void       x3d_gl_bind_vertex_array(X3dGlContext *ctx, X3dGLuint vao);

void       x3d_gl_vertex_attrib_divisor(X3dGlContext *ctx, X3dGLuint index, X3dGLuint divisor);
void       x3d_gl_draw_arrays_instanced(X3dGlContext *ctx, X3dGLenum mode, X3dGLint first,
                                        X3dGLsizei count, X3dGLsizei instance_count);
void       x3d_gl_draw_elements_instanced(X3dGlContext *ctx, X3dGLenum mode, X3dGLsizei count,
                                          X3dGLenum type, X3dGLintptr offset, X3dGLsizei instance_count);
void       x3d_gl_draw_range_elements(X3dGlContext *ctx, X3dGLenum mode, X3dGLuint start, X3dGLuint end,
                                      X3dGLsizei count, X3dGLenum type, X3dGLintptr offset);

void       x3d_gl_draw_buffers(X3dGlContext *ctx, X3dGLsizei n, const X3dGLenum *bufs);
void       x3d_gl_read_buffer(X3dGlContext *ctx, X3dGLenum src);
void       x3d_gl_clear_bufferfv(X3dGlContext *ctx, X3dGLenum buffer, X3dGLint drawbuffer, const float *value);
void       x3d_gl_clear_bufferiv(X3dGlContext *ctx, X3dGLenum buffer, X3dGLint drawbuffer, const X3dGLint *value);
void       x3d_gl_clear_bufferuiv(X3dGlContext *ctx, X3dGLenum buffer, X3dGLint drawbuffer, const X3dGLuint *value);
void       x3d_gl_clear_bufferfi(X3dGlContext *ctx, X3dGLenum buffer, X3dGLint drawbuffer, float depth, X3dGLint stencil);
void       x3d_gl_blit_framebuffer(X3dGlContext *ctx, X3dGLint srcX0, X3dGLint srcY0, X3dGLint srcX1, X3dGLint srcY1,
                                   X3dGLint dstX0, X3dGLint dstY0, X3dGLint dstX1, X3dGLint dstY1,
                                   X3dGLbitfield mask, X3dGLenum filter);
void       x3d_gl_renderbuffer_storage_multisample(X3dGlContext *ctx, X3dGLenum target, X3dGLsizei samples,
                                                   X3dGLenum internalformat, X3dGLsizei width, X3dGLsizei height);
void       x3d_gl_invalidate_framebuffer(X3dGlContext *ctx, X3dGLenum target, X3dGLsizei num_attachments,
                                         const X3dGLenum *attachments);
void       x3d_gl_framebuffer_texture_layer(X3dGlContext *ctx, X3dGLenum target, X3dGLenum attachment,
                                            X3dGLuint texture, X3dGLint level, X3dGLint layer);

void       x3d_gl_tex_storage_2d(X3dGlContext *ctx, X3dGLenum target, X3dGLsizei levels,
                                 X3dGLenum internalformat, X3dGLsizei width, X3dGLsizei height);
void       x3d_gl_tex_storage_3d(X3dGlContext *ctx, X3dGLenum target, X3dGLsizei levels,
                                 X3dGLenum internalformat, X3dGLsizei width, X3dGLsizei height, X3dGLsizei depth);
void       x3d_gl_tex_image_3d(X3dGlContext *ctx, X3dGLenum target, X3dGLint level, X3dGLint internalformat,
                               X3dGLsizei width, X3dGLsizei height, X3dGLsizei depth, X3dGLint border,
                               X3dGLenum format, X3dGLenum type, const void *pixels, size_t pixels_byte_len);
void       x3d_gl_tex_sub_image_3d(X3dGlContext *ctx, X3dGLenum target, X3dGLint level,
                                   X3dGLint xoffset, X3dGLint yoffset, X3dGLint zoffset,
                                   X3dGLsizei width, X3dGLsizei height, X3dGLsizei depth,
                                   X3dGLenum format, X3dGLenum type, const void *pixels, size_t pixels_byte_len);
void       x3d_gl_copy_tex_sub_image_3d(X3dGlContext *ctx, X3dGLenum target, X3dGLint level,
                                        X3dGLint xoffset, X3dGLint yoffset, X3dGLint zoffset,
                                        X3dGLint x, X3dGLint y, X3dGLsizei width, X3dGLsizei height);

/* UBOs & Indexed Buffer Targets */
void       x3d_gl_bind_buffer_base(X3dGlContext *ctx, X3dGLenum target, X3dGLuint index, X3dGLuint buffer);
void       x3d_gl_bind_buffer_range(X3dGlContext *ctx, X3dGLenum target, X3dGLuint index, X3dGLuint buffer,
                                    X3dGLintptr offset, X3dGLsizeiptr size);
void       x3d_gl_copy_buffer_sub_data(X3dGlContext *ctx, X3dGLenum read_target, X3dGLenum write_target,
                                       X3dGLintptr read_offset, X3dGLintptr write_offset, X3dGLsizeiptr size);
void       x3d_gl_get_buffer_sub_data(X3dGlContext *ctx, X3dGLenum target, X3dGLintptr offset,
                                      X3dGLsizeiptr size, void *dst_data);
X3dGLuint  x3d_gl_get_uniform_block_index(X3dGlContext *ctx, X3dGLuint program, const char *block_name);
void       x3d_gl_uniform_block_binding(X3dGlContext *ctx, X3dGLuint program,
                                        X3dGLuint block_index, X3dGLuint block_binding);
void       x3d_gl_get_active_uniform_blockiv(X3dGlContext *ctx, X3dGLuint program,
                                             X3dGLuint block_index, X3dGLenum pname, X3dGLint *params);
const char *x3d_gl_get_active_uniform_block_name(X3dGlContext *ctx, X3dGLuint program, X3dGLuint block_index);
void       x3d_gl_get_uniform_indices(X3dGlContext *ctx, X3dGLuint program, X3dGLsizei count,
                                      const char *const *names, X3dGLuint *out_indices);
void       x3d_gl_get_active_uniformsiv(X3dGlContext *ctx, X3dGLuint program, X3dGLsizei count,
                                        const X3dGLuint *indices, X3dGLenum pname, X3dGLint *params);

/* Samplers */
X3dGLuint  x3d_gl_create_sampler(X3dGlContext *ctx);
void       x3d_gl_delete_sampler(X3dGlContext *ctx, X3dGLuint sampler);
bool       x3d_gl_is_sampler(X3dGlContext *ctx, X3dGLuint sampler);
void       x3d_gl_bind_sampler(X3dGlContext *ctx, X3dGLuint unit, X3dGLuint sampler);
void       x3d_gl_sampler_parameteri(X3dGlContext *ctx, X3dGLuint sampler, X3dGLenum pname, X3dGLint param);
void       x3d_gl_sampler_parameterf(X3dGlContext *ctx, X3dGLuint sampler, X3dGLenum pname, float param);
void       x3d_gl_get_sampler_parameteriv(X3dGlContext *ctx, X3dGLuint sampler, X3dGLenum pname, X3dGLint *params);
void       x3d_gl_get_sampler_parameterfv(X3dGlContext *ctx, X3dGLuint sampler, X3dGLenum pname, float *params);

/* Transform Feedback */
X3dGLuint  x3d_gl_create_transform_feedback(X3dGlContext *ctx);
void       x3d_gl_delete_transform_feedback(X3dGlContext *ctx, X3dGLuint tf);
bool       x3d_gl_is_transform_feedback(X3dGlContext *ctx, X3dGLuint tf);
void       x3d_gl_bind_transform_feedback(X3dGlContext *ctx, X3dGLenum target, X3dGLuint tf);
void       x3d_gl_begin_transform_feedback(X3dGlContext *ctx, X3dGLenum primitive_mode);
void       x3d_gl_end_transform_feedback(X3dGlContext *ctx);
void       x3d_gl_pause_transform_feedback(X3dGlContext *ctx);
void       x3d_gl_resume_transform_feedback(X3dGlContext *ctx);
void       x3d_gl_transform_feedback_varyings(X3dGlContext *ctx, X3dGLuint program, X3dGLsizei count,
                                              const char *const *varyings, X3dGLenum buffer_mode);
bool       x3d_gl_get_transform_feedback_varying(X3dGlContext *ctx, X3dGLuint program, X3dGLuint index,
                                                 char *name_buf, size_t name_cap,
                                                 X3dGLint *out_size, X3dGLenum *out_type);

/* Queries & Sync Fences */
X3dGLuint  x3d_gl_create_query(X3dGlContext *ctx);
void       x3d_gl_delete_query(X3dGlContext *ctx, X3dGLuint query);
bool       x3d_gl_is_query(X3dGlContext *ctx, X3dGLuint query);
void       x3d_gl_begin_query(X3dGlContext *ctx, X3dGLenum target, X3dGLuint query);
void       x3d_gl_end_query(X3dGlContext *ctx, X3dGLenum target);
X3dGLuint  x3d_gl_get_query(X3dGlContext *ctx, X3dGLenum target, X3dGLenum pname);
void       x3d_gl_get_query_objectuiv(X3dGlContext *ctx, X3dGLuint query, X3dGLenum pname, X3dGLuint *params);
void       x3d_gl_get_query_objectui64v(X3dGlContext *ctx, X3dGLuint query, X3dGLenum pname, X3dGLuint64 *params);

X3dGLsync  x3d_gl_fence_sync(X3dGlContext *ctx, X3dGLenum condition, X3dGLbitfield flags);
bool       x3d_gl_is_sync(X3dGlContext *ctx, X3dGLsync sync);
void       x3d_gl_delete_sync(X3dGlContext *ctx, X3dGLsync sync);
X3dGLenum  x3d_gl_client_wait_sync(X3dGlContext *ctx, X3dGLsync sync, X3dGLbitfield flags, X3dGLuint64 timeout_ns);
void       x3d_gl_wait_sync(X3dGlContext *ctx, X3dGLsync sync, X3dGLbitfield flags, X3dGLuint64 timeout_ns);
void       x3d_gl_get_synciv(X3dGlContext *ctx, X3dGLsync sync, X3dGLenum pname, X3dGLint *out_val);

#ifdef __cplusplus
}
#endif

#endif /* XUPER3D_GLES_H */
