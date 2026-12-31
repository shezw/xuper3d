/* xuper3d | Shared Typed Structured IR for GLSL ES 1.00/3.00, WGSL, and Native Emitters | 2026-12-31
 * @link: https://shezw.com | @author: shezw | @email: hello@shezw.com */
#ifndef XUPER3D_IR_H
#define XUPER3D_IR_H

#include "x3d_compiler.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef uint32_t X3dTypeId;
typedef uint32_t X3dVarId;
typedef uint32_t X3dFuncId;

#define X3D_INVALID_ID UINT32_MAX

typedef enum {
    X3D_TYPE_VOID = 0,
    X3D_TYPE_BOOL,
    X3D_TYPE_I32,
    X3D_TYPE_U32,
    X3D_TYPE_F32,
    X3D_TYPE_F16,
    X3D_TYPE_VEC,
    X3D_TYPE_MAT,
    X3D_TYPE_ARRAY,
    X3D_TYPE_RUNTIME_ARRAY,
    X3D_TYPE_STRUCT,
    X3D_TYPE_TEXTURE,
    X3D_TYPE_SAMPLER,
    X3D_TYPE_COMBINED_SAMPLER,
    X3D_TYPE_ATOMIC,
    X3D_TYPE_PTR
} X3dIrTypeKind;

typedef enum {
    X3D_TEX_DIM_2D = 0,
    X3D_TEX_DIM_3D,
    X3D_TEX_DIM_CUBE,
    X3D_TEX_DIM_2D_ARRAY
} X3dIrTexDim;

typedef enum {
    X3D_INTERP_SMOOTH = 0,
    X3D_INTERP_FLAT,
    X3D_INTERP_CENTROID
} X3dIrInterp;

typedef enum {
    X3D_PRECISION_NONE = 0,
    X3D_PRECISION_LOWP,
    X3D_PRECISION_MEDIUMP,
    X3D_PRECISION_HIGHP
} X3dIrPrecision;

typedef enum {
    X3D_STORAGE_FUNCTION = 0,
    X3D_STORAGE_PRIVATE,
    X3D_STORAGE_WORKGROUP,
    X3D_STORAGE_UNIFORM_CONSTANT, /* GL default uniform / sampler / texture */
    X3D_STORAGE_UNIFORM,          /* UBO / WGSL var<uniform> */
    X3D_STORAGE_STORAGE,          /* SSBO / WGSL var<storage> */
    X3D_STORAGE_STAGE_IN,         /* attribute / vertex in / fragment in / compute builtin */
    X3D_STORAGE_STAGE_OUT         /* varying / vertex out / fragment out */
} X3dStorageClass;

typedef enum {
    X3D_BUILTIN_NONE = 0,
    X3D_BUILTIN_POSITION,
    X3D_BUILTIN_POINT_SIZE,
    X3D_BUILTIN_VERTEX_INDEX,
    X3D_BUILTIN_INSTANCE_INDEX,
    X3D_BUILTIN_FRAG_COORD,
    X3D_BUILTIN_FRONT_FACING,
    X3D_BUILTIN_POINT_COORD,
    X3D_BUILTIN_FRAG_DEPTH,
    X3D_BUILTIN_SAMPLE_INDEX,
    X3D_BUILTIN_SAMPLE_MASK,
    X3D_BUILTIN_GLOBAL_INVOCATION_ID,
    X3D_BUILTIN_LOCAL_INVOCATION_ID,
    X3D_BUILTIN_LOCAL_INVOCATION_INDEX,
    X3D_BUILTIN_WORKGROUP_ID,
    X3D_BUILTIN_NUM_WORKGROUPS
} X3dBuiltin;

typedef struct {
    const char    *name;
    X3dTypeId      type;
    int32_t        location;
    X3dBuiltin     builtin;
    X3dIrInterp    interp;
    uint32_t       offset;
    uint32_t       align;
    bool           is_row_major;
} X3dIrField;

typedef struct {
    X3dIrTypeKind   kind;
    X3dTypeId       elem_type;     /* Scalar base for VEC/MAT/ARRAY/ATOMIC/PTR/TEXTURE sampled scalar */
    uint8_t         cols;          /* VEC: 2..4 components; MAT: 2..4 columns */
    uint8_t         rows;          /* MAT: 2..4 rows */
    uint32_t        array_len;     /* ARRAY length */
    uint32_t        byte_stride;   /* Optional std140/std430 array or matrix stride */
    X3dIrTexDim     tex_dim;
    bool            is_depth_tex;
    bool            is_multisampled;
    bool            is_storage_tex;
    bool            is_comparison_sampler;
    X3dStorageClass ptr_storage;
    const char     *struct_name;
    uint32_t        field_count;
    X3dIrField     *fields;
} X3dIrType;

typedef struct X3dIrExpr X3dIrExpr;
typedef struct X3dIrStmt X3dIrStmt;

typedef struct {
    const char     *name;
    X3dTypeId       type;
    X3dStorageClass storage;
    X3dIrPrecision  precision;
    X3dBuiltin      builtin;
    X3dIrInterp     interp;
    int32_t         location;      /* -1 if unassigned */
    uint32_t        group;         /* Descriptor set / WGSL @group */
    uint32_t        binding;       /* Descriptor binding / WGSL @binding */
    int32_t         texture_slot;  /* Assigned by reflection pass for samplers/textures */
    int32_t         sampler_slot;  /* Assigned by reflection pass for samplers */
    uint32_t        byte_offset;   /* Assigned offset in default uniform block */
    bool            is_const;
    bool            read_only;
    bool            invariant;
    X3dIrExpr      *init_expr;
} X3dIrVar;

typedef enum {
    X3D_UNARY_NEG = 0,
    X3D_UNARY_NOT,
    X3D_UNARY_BIT_NOT,
    X3D_UNARY_PRE_INC,
    X3D_UNARY_PRE_DEC,
    X3D_UNARY_POST_INC,
    X3D_UNARY_POST_DEC
} X3dUnaryOp;

typedef enum {
    X3D_BIN_ADD = 0,
    X3D_BIN_SUB,
    X3D_BIN_MUL,
    X3D_BIN_DIV,
    X3D_BIN_MOD,
    X3D_BIN_BIT_AND,
    X3D_BIN_BIT_OR,
    X3D_BIN_BIT_XOR,
    X3D_BIN_SHL,
    X3D_BIN_SHR,
    X3D_BIN_EQ,
    X3D_BIN_NE,
    X3D_BIN_LT,
    X3D_BIN_LE,
    X3D_BIN_GT,
    X3D_BIN_GE,
    X3D_BIN_LOGICAL_AND,
    X3D_BIN_LOGICAL_OR,
    X3D_BIN_LOGICAL_XOR,
    X3D_BIN_SEQ
} X3dBinaryOp;

typedef enum {
    X3D_BFN_SIN = 0, X3D_BFN_COS, X3D_BFN_TAN, X3D_BFN_ASIN, X3D_BFN_ACOS, X3D_BFN_ATAN, X3D_BFN_ATAN2,
    X3D_BFN_SINH, X3D_BFN_COSH, X3D_BFN_TANH, X3D_BFN_ASINH, X3D_BFN_ACOSH, X3D_BFN_ATANH,
    X3D_BFN_RADIANS, X3D_BFN_DEGREES,
    X3D_BFN_POW, X3D_BFN_EXP, X3D_BFN_LOG, X3D_BFN_EXP2, X3D_BFN_LOG2, X3D_BFN_SQRT, X3D_BFN_INVERSE_SQRT,
    X3D_BFN_ABS, X3D_BFN_SIGN, X3D_BFN_FLOOR, X3D_BFN_TRUNC, X3D_BFN_ROUND, X3D_BFN_CEIL, X3D_BFN_FRACT,
    X3D_BFN_MOD, X3D_BFN_MIN, X3D_BFN_MAX, X3D_BFN_CLAMP, X3D_BFN_MIX, X3D_BFN_STEP, X3D_BFN_SMOOTHSTEP,
    X3D_BFN_ISNAN, X3D_BFN_ISINF, X3D_BFN_FMA,
    X3D_BFN_LENGTH, X3D_BFN_DISTANCE, X3D_BFN_DOT, X3D_BFN_CROSS, X3D_BFN_NORMALIZE,
    X3D_BFN_FACEFORWARD, X3D_BFN_REFLECT, X3D_BFN_REFRACT,
    X3D_BFN_MATRIX_COMP_MULT, X3D_BFN_OUTER_PRODUCT, X3D_BFN_TRANSPOSE, X3D_BFN_DETERMINANT, X3D_BFN_INVERSE,
    X3D_BFN_LESS_THAN, X3D_BFN_LESS_THAN_EQUAL, X3D_BFN_GREATER_THAN, X3D_BFN_GREATER_THAN_EQUAL,
    X3D_BFN_EQUAL_VEC, X3D_BFN_NOT_EQUAL_VEC, X3D_BFN_ANY, X3D_BFN_ALL, X3D_BFN_NOT_VEC,
    X3D_BFN_DPDX, X3D_BFN_DPDY, X3D_BFN_FWIDTH,
    X3D_BFN_FLOAT_BITS_TO_INT, X3D_BFN_FLOAT_BITS_TO_UINT, X3D_BFN_INT_BITS_TO_FLOAT, X3D_BFN_UINT_BITS_TO_FLOAT,
    X3D_BFN_PACK_HALF_2X16, X3D_BFN_UNPACK_HALF_2X16,
    X3D_BFN_PACK_UNORM_4X8, X3D_BFN_UNPACK_UNORM_4X8,
    X3D_BFN_PACK_SNORM_4X8, X3D_BFN_UNPACK_SNORM_4X8,
    X3D_BFN_TEX_SAMPLE,          /* texture(sampler, uv [, bias]) or textureSample(t, s, uv) */
    X3D_BFN_TEX_SAMPLE_BIAS,
    X3D_BFN_TEX_SAMPLE_LOD,      /* textureLod / textureSampleLevel */
    X3D_BFN_TEX_SAMPLE_GRAD,     /* textureGrad / textureSampleGrad */
    X3D_BFN_TEX_SAMPLE_PROJ,     /* textureProj */
    X3D_BFN_TEX_SAMPLE_PROJ_LOD,
    X3D_BFN_TEX_SAMPLE_CMP,      /* shadow comparison */
    X3D_BFN_TEX_SAMPLE_CMP_LOD,
    X3D_BFN_TEX_FETCH,           /* texelFetch / textureLoad */
    X3D_BFN_TEX_SIZE,            /* textureSize / textureDimensions */
    X3D_BFN_TEX_STORE,           /* storage texture write */
    X3D_BFN_ARRAY_LENGTH,        /* WGSL arrayLength(&buf.arr) */
    X3D_BFN_WORKGROUP_BARRIER,
    X3D_BFN_STORAGE_BARRIER,
    X3D_BFN_ATOMIC_LOAD,
    X3D_BFN_ATOMIC_STORE,
    X3D_BFN_ATOMIC_ADD,
    X3D_BFN_ATOMIC_SUB,
    X3D_BFN_ATOMIC_MAX,
    X3D_BFN_ATOMIC_MIN,
    X3D_BFN_ATOMIC_AND,
    X3D_BFN_ATOMIC_OR,
    X3D_BFN_ATOMIC_XOR,
    X3D_BFN_ATOMIC_EXCHANGE
} X3dBuiltinFn;

typedef enum {
    X3D_EXPR_LIT_BOOL = 0,
    X3D_EXPR_LIT_INT,
    X3D_EXPR_LIT_UINT,
    X3D_EXPR_LIT_FLOAT,
    X3D_EXPR_VAR,
    X3D_EXPR_SWIZZLE,
    X3D_EXPR_MEMBER,
    X3D_EXPR_INDEX,
    X3D_EXPR_CONSTRUCT,
    X3D_EXPR_CAST,
    X3D_EXPR_UNARY,
    X3D_EXPR_BINARY,
    X3D_EXPR_SELECT,
    X3D_EXPR_CALL_FUNC,
    X3D_EXPR_CALL_BUILTIN
} X3dIrExprKind;

struct X3dIrExpr {
    X3dIrExprKind kind;
    X3dTypeId     type;
    uint32_t      line;
    union {
        bool        bval;
        int32_t     ival;
        uint32_t    uval;
        float       fval;
        X3dVarId    var_id;
        struct { X3dIrExpr *base; uint8_t comps[4]; uint8_t len; } swizzle;
        struct { X3dIrExpr *base; uint32_t field_idx; } member;
        struct { X3dIrExpr *base; X3dIrExpr *index; uint32_t clamp_len; } index;
        struct { X3dIrExpr **args; uint32_t arg_count; } construct;
        struct { X3dIrExpr *arg; } cast;
        struct { X3dUnaryOp op; X3dIrExpr *arg; } unary;
        struct { X3dBinaryOp op; X3dIrExpr *lhs; X3dIrExpr *rhs; } binary;
        struct { X3dIrExpr *cond; X3dIrExpr *then_e; X3dIrExpr *else_e; } select;
        struct { X3dFuncId func_id; X3dIrExpr **args; uint32_t arg_count; } call_func;
        struct { X3dBuiltinFn fn; X3dIrExpr **args; uint32_t arg_count; } call_builtin;
    } u;
};

typedef enum {
    X3D_ASSIGN_EQ = 0,
    X3D_ASSIGN_ADD,
    X3D_ASSIGN_SUB,
    X3D_ASSIGN_MUL,
    X3D_ASSIGN_DIV,
    X3D_ASSIGN_MOD,
    X3D_ASSIGN_AND,
    X3D_ASSIGN_OR,
    X3D_ASSIGN_XOR,
    X3D_ASSIGN_SHL,
    X3D_ASSIGN_SHR
} X3dAssignOp;

typedef enum {
    X3D_STMT_BLOCK = 0,
    X3D_STMT_VAR_DECL,
    X3D_STMT_ASSIGN,
    X3D_STMT_IF,
    X3D_STMT_FOR,
    X3D_STMT_WHILE,
    X3D_STMT_DO_WHILE,
    X3D_STMT_SWITCH,
    X3D_STMT_BREAK,
    X3D_STMT_CONTINUE,
    X3D_STMT_DISCARD,
    X3D_STMT_RETURN,
    X3D_STMT_EXPR
} X3dIrStmtKind;

typedef struct {
    bool       is_default;
    int32_t    value;
    X3dIrStmt *body; /* BLOCK statement */
} X3dIrSwitchCase;

struct X3dIrStmt {
    X3dIrStmtKind kind;
    uint32_t      line;
    union {
        struct { X3dIrStmt **stmts; uint32_t count; uint32_t cap; } block;
        struct { X3dVarId var_id; X3dIrExpr *init; } var_decl;
        struct { X3dAssignOp op; X3dIrExpr *lhs; X3dIrExpr *rhs; } assign;
        struct { X3dIrExpr *cond; X3dIrStmt *then_s; X3dIrStmt *else_s; } if_s;
        struct { X3dIrStmt *init; X3dIrExpr *cond; X3dIrExpr *step; X3dIrStmt *body; } for_s;
        struct { X3dIrExpr *cond; X3dIrStmt *body; } loop_s;
        struct { X3dIrExpr *selector; X3dIrSwitchCase *cases; uint32_t case_count; } switch_s;
        struct { X3dIrExpr *value; } ret;
        struct { X3dIrExpr *expr; } expr_s;
    } u;
};

typedef enum {
    X3D_PARAM_IN = 0,
    X3D_PARAM_OUT,
    X3D_PARAM_INOUT
} X3dParamDir;

typedef struct {
    X3dVarId    var_id;
    X3dParamDir dir;
} X3dIrParam;

typedef struct {
    const char    *name;
    X3dTypeId      return_type;
    uint32_t       param_count;
    X3dIrParam    *params;
    uint32_t       local_count;
    X3dVarId      *locals;
    X3dIrStmt     *body; /* BLOCK statement */
    bool           is_entry;
    X3dShaderStage entry_stage;
    uint32_t       workgroup_size[3];
} X3dIrFunc;

typedef struct {
    X3dArena       *arena;
    X3dShaderLang   source_lang;
    X3dShaderStage  stage;

    X3dIrType      *types;
    uint32_t        type_count;
    uint32_t        type_cap;

    X3dIrVar       *vars;
    uint32_t        var_count;
    uint32_t        var_cap;

    X3dVarId       *globals;
    uint32_t        global_count;
    uint32_t        global_cap;

    X3dIrFunc      *funcs;
    uint32_t        func_count;
    uint32_t        func_cap;

    X3dFuncId       entry_func;
    X3dStrBuf       diagnostics;

    /* Pre-registered primitive type IDs */
    X3dTypeId       t_void, t_bool, t_i32, t_u32, t_f32, t_f16;
} X3dIrModule;

/* IR lifecycle & builder APIs (implemented in src/compiler/x3d_ir.c) */
void       x3d_ir_module_init(X3dIrModule *m, X3dArena *arena, const X3dAllocator *diag_alloc,
                              X3dShaderLang lang, X3dShaderStage stage);
void       x3d_ir_module_free_diag(X3dIrModule *m);

X3dTypeId  x3d_ir_add_type(X3dIrModule *m, const X3dIrType *t);
X3dTypeId  x3d_ir_type_vec(X3dIrModule *m, X3dTypeId scalar_elem, uint8_t cols);
X3dTypeId  x3d_ir_type_mat(X3dIrModule *m, uint8_t cols, uint8_t rows);
X3dTypeId  x3d_ir_type_array(X3dIrModule *m, X3dTypeId elem, uint32_t len);
X3dTypeId  x3d_ir_type_runtime_array(X3dIrModule *m, X3dTypeId elem);
X3dTypeId  x3d_ir_type_ptr(X3dIrModule *m, X3dTypeId pointee, X3dStorageClass sc);
bool       x3d_ir_type_equals(const X3dIrModule *m, X3dTypeId a, X3dTypeId b);
uint32_t   x3d_ir_type_std140_size(const X3dIrModule *m, X3dTypeId t, uint32_t *out_align);

X3dVarId   x3d_ir_add_var(X3dIrModule *m, const X3dIrVar *v, bool is_global);
X3dFuncId  x3d_ir_add_func(X3dIrModule *m, const X3dIrFunc *f);
void       x3d_ir_func_add_local(X3dIrModule *m, X3dFuncId fn, X3dVarId local_var);

X3dIrExpr *x3d_ir_expr_new(X3dIrModule *m, X3dIrExprKind kind, X3dTypeId type, uint32_t line);
X3dIrExpr *x3d_ir_zero_expr(X3dIrModule *m, X3dTypeId type, uint32_t line);
X3dIrStmt *x3d_ir_stmt_new(X3dIrModule *m, X3dIrStmtKind kind, uint32_t line);
void       x3d_ir_block_push(X3dIrModule *m, X3dIrStmt *block, X3dIrStmt *child);

/* Frontends */
X3dStatus  x3d_parse_glsl(X3dIrModule *m, const char *src, size_t len, const X3dCompileOptions *opts);
X3dStatus  x3d_parse_wgsl(X3dIrModule *m, const char *src, size_t len, const X3dCompileOptions *opts);

/* Validation, Safety Transformation & Reflection */
X3dStatus  x3d_validate_and_lower_ir(X3dIrModule *m, const X3dCompileOptions *opts);
X3dStatus  x3d_build_reflection(X3dIrModule *m, const X3dCompileOptions *opts,
                                const X3dAllocator *out_alloc, X3dShaderReflection *out_refl);

/* Backend Code Generators */
X3dStatus  x3d_emit_msl(const X3dIrModule *m, const X3dCompileOptions *opts,
                        const X3dShaderReflection *refl, const X3dAllocator *out_alloc,
                        X3dCompileResult *out_res);
X3dStatus  x3d_emit_spirv(const X3dIrModule *m, const X3dCompileOptions *opts,
                          const X3dShaderReflection *refl, const X3dAllocator *out_alloc,
                          X3dCompileResult *out_res);
X3dStatus  x3d_emit_glsl(const X3dIrModule *m, const X3dCompileOptions *opts,
                         const X3dShaderReflection *refl, const X3dAllocator *out_alloc,
                         X3dCompileResult *out_res);

#ifdef __cplusplus
}
#endif

#endif /* XUPER3D_IR_H */
