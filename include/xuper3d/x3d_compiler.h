/* xuper3d | Multi-language Shader Compiler ABI (GLSL ES 1.00/3.00 & WGSL) | 2026-12-31
 * @link: https://shezw.com | @author: shezw | @email: hello@shezw.com */
#ifndef XUPER3D_COMPILER_H
#define XUPER3D_COMPILER_H

#include "x3d_common.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    X3D_SHADER_LANG_GLSL_ES_100 = 0,
    X3D_SHADER_LANG_GLSL_ES_300 = 1,
    X3D_SHADER_LANG_WGSL        = 2
} X3dShaderLang;

typedef enum {
    X3D_STAGE_VERTEX   = 0,
    X3D_STAGE_FRAGMENT = 1,
    X3D_STAGE_COMPUTE  = 2
} X3dShaderStage;

typedef enum {
    X3D_TARGET_MSL      = 0, /* Apple Metal Shading Language 2.1+ */
    X3D_TARGET_SPIRV    = 1, /* Vulkan Binary SPIR-V 1.3 */
    X3D_TARGET_GLSL_ES3 = 2, /* OpenGL ES 3.00 */
    X3D_TARGET_GLSL_330 = 3  /* Desktop OpenGL 3.3 / 4.1 Core */
} X3dTargetLang;

typedef enum {
    X3D_REFL_FLOAT = 0,
    X3D_REFL_VEC2,
    X3D_REFL_VEC3,
    X3D_REFL_VEC4,
    X3D_REFL_INT,
    X3D_REFL_IVEC2,
    X3D_REFL_IVEC3,
    X3D_REFL_IVEC4,
    X3D_REFL_UINT,
    X3D_REFL_UVEC2,
    X3D_REFL_UVEC3,
    X3D_REFL_UVEC4,
    X3D_REFL_BOOL,
    X3D_REFL_BVEC2,
    X3D_REFL_BVEC3,
    X3D_REFL_BVEC4,
    X3D_REFL_MAT2,
    X3D_REFL_MAT3,
    X3D_REFL_MAT4,
    X3D_REFL_MAT2X3,
    X3D_REFL_MAT2X4,
    X3D_REFL_MAT3X2,
    X3D_REFL_MAT3X4,
    X3D_REFL_MAT4X2,
    X3D_REFL_MAT4X3,
    X3D_REFL_SAMPLER_2D,
    X3D_REFL_SAMPLER_CUBE,
    X3D_REFL_SAMPLER_3D,
    X3D_REFL_SAMPLER_2D_ARRAY,
    X3D_REFL_SAMPLER_2D_SHADOW,
    X3D_REFL_SAMPLER_CUBE_SHADOW,
    X3D_REFL_SAMPLER_2D_ARRAY_SHADOW,
    X3D_REFL_ISAMPLER_2D,
    X3D_REFL_ISAMPLER_3D,
    X3D_REFL_ISAMPLER_CUBE,
    X3D_REFL_ISAMPLER_2D_ARRAY,
    X3D_REFL_USAMPLER_2D,
    X3D_REFL_USAMPLER_3D,
    X3D_REFL_USAMPLER_CUBE,
    X3D_REFL_USAMPLER_2D_ARRAY,
    X3D_REFL_TEXTURE_ONLY,
    X3D_REFL_SAMPLER_ONLY,
    X3D_REFL_STORAGE_BUFFER
} X3dReflType;

typedef struct {
    char        name[128];
    X3dReflType type;
    uint32_t    array_size; /* 1 for scalar/non-array */
    int32_t     location;   /* attribute/output location or -1 */
} X3dReflStageVar;

typedef struct {
    char        name[128];
    X3dReflType type;
    uint32_t    array_size;      /* 1 for non-array */
    uint32_t    byte_offset;     /* offset in default uniform block or UBO */
    uint32_t    byte_size;       /* total padded size in block */
    uint32_t    array_stride;
    uint32_t    matrix_stride;
    bool        is_array;
    bool        is_row_major;
    int32_t     ubo_index;       /* -1 for default GL uniform, >=0 for UBO member */
    int32_t     texture_slot;    /* >=0 for samplers/textures */
    int32_t     sampler_slot;    /* >=0 for samplers */
    uint32_t    group;           /* WGSL @group or descriptor set */
    uint32_t    binding;         /* WGSL @binding or descriptor binding */
} X3dReflUniform;

typedef struct {
    char     name[128];
    uint32_t group;
    uint32_t binding;
    uint32_t byte_size;
    uint32_t active_member_count;
    bool     is_storage;
    bool     read_only;
} X3dReflBlock;

typedef struct {
    uint32_t         input_count;
    X3dReflStageVar *inputs;
    uint32_t         output_count;
    X3dReflStageVar *outputs;
    uint32_t         uniform_count;
    X3dReflUniform  *uniforms;
    uint32_t         default_uniform_bytes; /* Total 16B-aligned size of default uniform block */
    uint32_t         block_count;
    X3dReflBlock    *blocks;
    uint32_t         workgroup_size[3];     /* Compute [x, y, z] */
    bool             uses_discard;
    bool             writes_frag_depth;
    bool             uses_point_coord;
    bool             uses_derivatives;
} X3dShaderReflection;

typedef struct {
    const char    *attr_name;
    uint32_t       location;
} X3dAttrBinding;

typedef struct {
    X3dShaderLang         source_lang;
    X3dShaderStage        stage;
    X3dTargetLang         target_lang;
    const char           *entry_point;          /* Defaults to "main" */
    bool                  clamp_array_indices;  /* WebGL/WebGPU OOB safety (default true) */
    bool                  zero_init_locals;     /* WebGL/WebGPU local init safety (default true) */
    bool                  remap_depth_zero_to_one; /* GL [-1,1] -> Metal/Vulkan [0,1] */
    bool                  flip_ndc_y;           /* Flip clip-space Y when needed */
    uint32_t              default_ubo_msl_slot; /* Metal buffer index for default uniform block (default 0) */
    uint32_t              vbo_base_msl_slot;    /* Base Metal buffer index for vertex buffers (default 16) */
    uint32_t              xfb_buffer_msl_slot;  /* Metal buffer index for Transform Feedback output (default 28) */
    uint32_t              xfb_varying_count;
    const char *const    *xfb_varyings;         /* Optional Transform Feedback varying names */
    uint32_t              explicit_attr_count;
    const X3dAttrBinding *explicit_attrs;       /* Optional glBindAttribLocation overrides */
    uint32_t              max_vertex_attribs;   /* 0 = default 16 */
    uint32_t              max_draw_buffers;     /* 0 = default 8 */
} X3dCompileOptions;

typedef struct {
    X3dAllocator        alloc;
    X3dTargetLang       target_lang;
    X3dShaderStage      stage;
    char               *text_code;       /* Owned NUL-terminated MSL / GLSL source (when text target) */
    size_t              text_len;
    uint32_t           *spirv_words;     /* Owned SPIR-V word stream (when X3D_TARGET_SPIRV) */
    size_t              spirv_word_count;
    char                entry_name[64];  /* Emitted entry function name (e.g. "x3d_vs_main" / "main") */
    X3dShaderReflection reflection;
    char               *info_log;        /* Warnings or error diagnostic log */
} X3dCompileResult;

void x3d_compile_options_init(X3dCompileOptions *opts, X3dShaderLang src, X3dShaderStage stage, X3dTargetLang dst);

X3dStatus x3d_compile_shader(const X3dAllocator *alloc,
                             const char *source_utf8,
                             size_t source_len,
                             const X3dCompileOptions *opts,
                             X3dCompileResult *out_result);

/* Validate a binary SPIR-V 1.0..1.6 module structurally (header, bounds, SSA dominance, CFG merges). */
X3dStatus x3d_spirv_verify(const uint32_t *words, size_t word_count, char *err_buf, size_t err_buf_cap);

void x3d_compile_result_free(X3dCompileResult *res);

#ifdef __cplusplus
}
#endif

#endif /* XUPER3D_COMPILER_H */
