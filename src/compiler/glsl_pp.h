/* xuper3d | GLSL ES 1.00 / 3.00 Preprocessor Internal Header | 2026-12-31
 * @link: https://shezw.com | @author: shezw | @email: hello@shezw.com */
#ifndef XUPER3D_GLSL_PP_H
#define XUPER3D_GLSL_PP_H

#include "xuper3d/x3d_compiler.h"

typedef struct {
    int32_t glsl_version; /* 100 or 300 */
    bool    is_es;
    bool    ext_standard_derivatives;
    bool    ext_shader_texture_lod;
    bool    ext_draw_buffers;
    bool    ext_frag_depth;
    bool    ext_color_buffer_float;
} X3dGlslPpMeta;

X3dStatus x3d_glsl_preprocess(const X3dAllocator *alloc,
                              const char *src,
                              size_t src_len,
                              X3dShaderLang default_lang,
                              X3dShaderStage stage,
                              char **out_expanded,
                              size_t *out_expanded_len,
                              X3dGlslPpMeta *out_meta,
                              X3dStrBuf *diag);

#endif /* XUPER3D_GLSL_PP_H */
