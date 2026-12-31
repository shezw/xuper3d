/* xuper3d | Pure-C11 Binary SPIR-V 1.3 Code Generator | 2026-12-31
 * @link: https://shezw.com | @author: shezw | @email: hello@shezw.com */
#include "xuper3d/x3d_ir.h"
#include <stdio.h>
#include <string.h>

enum {
    SPV_MAGIC_NUMBER     = 0x07230203u,
    SPV_VERSION_1_3      = 0x00010300u,
    SPV_GENERATOR_X3D    = 0x58334401u,

    /* Capabilities */
    SPV_CAP_SHADER                = 1u,
    SPV_CAP_SAMPLE_RATE_SHADING   = 35u,
    SPV_CAP_IMAGE_QUERY           = 50u,
    SPV_CAP_DERIVATIVE_CONTROL    = 51u,

    /* Addressing & Memory Models */
    SPV_ADDR_LOGICAL              = 0u,
    SPV_MEM_GLSL450               = 1u,

    /* Execution Models */
    SPV_EXEC_MODEL_VERTEX         = 0u,
    SPV_EXEC_MODEL_FRAGMENT       = 4u,
    SPV_EXEC_MODEL_GLCOMPUTE      = 5u,

    /* Execution Modes */
    SPV_EXEC_MODE_ORIGIN_UPPER_LEFT = 7u,
    SPV_EXEC_MODE_DEPTH_REPLACING   = 12u,
    SPV_EXEC_MODE_LOCAL_SIZE        = 17u,

    /* Storage Classes */
    SPV_SC_UNIFORM_CONSTANT       = 0u,
    SPV_SC_INPUT                  = 1u,
    SPV_SC_UNIFORM                = 2u,
    SPV_SC_OUTPUT                 = 3u,
    SPV_SC_WORKGROUP              = 4u,
    SPV_SC_PRIVATE                = 6u,
    SPV_SC_FUNCTION               = 7u,
    SPV_SC_STORAGE_BUFFER         = 12u,

    /* Image Dimensions & Formats & Operands */
    SPV_DIM_2D                    = 1u,
    SPV_DIM_3D                    = 2u,
    SPV_DIM_CUBE                  = 3u,
    SPV_IMG_FMT_UNKNOWN           = 0u,
    SPV_IMG_FMT_RGBA32F           = 1u,
    SPV_IMG_FMT_RGBA32I           = 21u,
    SPV_IMG_FMT_RGBA32UI          = 30u,
    SPV_IMG_OP_BIAS               = 0x01u,
    SPV_IMG_OP_LOD                = 0x02u,
    SPV_IMG_OP_GRAD               = 0x04u,
    SPV_IMG_OP_SAMPLE             = 0x40u,

    /* Decorations */
    SPV_DEC_BLOCK                 = 2u,
    SPV_DEC_ROW_MAJOR             = 4u,
    SPV_DEC_COL_MAJOR             = 5u,
    SPV_DEC_ARRAY_STRIDE          = 6u,
    SPV_DEC_MATRIX_STRIDE         = 7u,
    SPV_DEC_BUILTIN               = 11u,
    SPV_DEC_NOPERSPECTIVE         = 13u,
    SPV_DEC_FLAT                  = 14u,
    SPV_DEC_CENTROID              = 16u,
    SPV_DEC_INVARIANT             = 18u,
    SPV_DEC_NON_WRITABLE          = 24u,
    SPV_DEC_LOCATION              = 30u,
    SPV_DEC_BINDING               = 33u,
    SPV_DEC_DESCRIPTOR_SET        = 34u,
    SPV_DEC_OFFSET                = 35u,

    /* BuiltIns */
    SPV_BI_POSITION               = 0u,
    SPV_BI_POINT_SIZE             = 1u,
    SPV_BI_FRAG_COORD             = 15u,
    SPV_BI_POINT_COORD            = 16u,
    SPV_BI_FRONT_FACING           = 17u,
    SPV_BI_SAMPLE_ID              = 18u,
    SPV_BI_SAMPLE_MASK            = 20u,
    SPV_BI_FRAG_DEPTH             = 22u,
    SPV_BI_NUM_WORKGROUPS         = 24u,
    SPV_BI_WORKGROUP_ID           = 26u,
    SPV_BI_LOCAL_INVOCATION_ID    = 27u,
    SPV_BI_GLOBAL_INVOCATION_ID   = 28u,
    SPV_BI_LOCAL_INVOCATION_INDEX = 29u,
    SPV_BI_VERTEX_INDEX           = 42u,
    SPV_BI_INSTANCE_INDEX         = 43u,

    /* Scopes & Memory Semantics */
    SPV_SCOPE_DEVICE              = 1u,
    SPV_SCOPE_WORKGROUP           = 2u,
    SPV_SEM_NONE                  = 0x000u,
    SPV_SEM_ACQ_REL_UNIFORM       = 0x048u,
    SPV_SEM_ACQ_REL_WORKGROUP     = 0x108u,

    /* Opcodes */
    SPV_OP_NAME                   = 5u,
    SPV_OP_MEMBER_NAME            = 6u,
    SPV_OP_EXT_INST_IMPORT        = 11u,
    SPV_OP_EXT_INST               = 12u,
    SPV_OP_MEMORY_MODEL           = 14u,
    SPV_OP_ENTRY_POINT            = 15u,
    SPV_OP_EXECUTION_MODE         = 16u,
    SPV_OP_CAPABILITY             = 17u,
    SPV_OP_TYPE_VOID              = 19u,
    SPV_OP_TYPE_BOOL              = 20u,
    SPV_OP_TYPE_INT               = 21u,
    SPV_OP_TYPE_FLOAT             = 22u,
    SPV_OP_TYPE_VECTOR            = 23u,
    SPV_OP_TYPE_MATRIX            = 24u,
    SPV_OP_TYPE_IMAGE             = 25u,
    SPV_OP_TYPE_SAMPLER           = 26u,
    SPV_OP_TYPE_SAMPLED_IMAGE     = 27u,
    SPV_OP_TYPE_ARRAY             = 28u,
    SPV_OP_TYPE_RUNTIME_ARRAY     = 29u,
    SPV_OP_TYPE_STRUCT            = 30u,
    SPV_OP_TYPE_POINTER           = 32u,
    SPV_OP_TYPE_FUNCTION          = 33u,
    SPV_OP_CONSTANT_TRUE          = 41u,
    SPV_OP_CONSTANT_FALSE         = 42u,
    SPV_OP_CONSTANT               = 43u,
    SPV_OP_CONSTANT_COMPOSITE     = 44u,
    SPV_OP_CONSTANT_NULL          = 46u,
    SPV_OP_FUNCTION               = 54u,
    SPV_OP_FUNCTION_PARAMETER     = 55u,
    SPV_OP_FUNCTION_END           = 56u,
    SPV_OP_FUNCTION_CALL          = 57u,
    SPV_OP_VARIABLE               = 59u,
    SPV_OP_LOAD                   = 61u,
    SPV_OP_STORE                  = 62u,
    SPV_OP_ACCESS_CHAIN           = 65u,
    SPV_OP_ARRAY_LENGTH           = 68u,
    SPV_OP_DECORATE               = 71u,
    SPV_OP_MEMBER_DECORATE        = 72u,
    SPV_OP_VECTOR_EXTRACT_DYNAMIC = 77u,
    SPV_OP_VECTOR_INSERT_DYNAMIC  = 78u,
    SPV_OP_VECTOR_SHUFFLE         = 79u,
    SPV_OP_COMPOSITE_CONSTRUCT    = 80u,
    SPV_OP_COMPOSITE_EXTRACT      = 81u,
    SPV_OP_COMPOSITE_INSERT       = 82u,
    SPV_OP_TRANSPOSE              = 84u,
    SPV_OP_SAMPLED_IMAGE          = 86u,
    SPV_OP_IMAGE_SAMPLE_IMPL_LOD  = 87u,
    SPV_OP_IMAGE_SAMPLE_EXPL_LOD  = 88u,
    SPV_OP_IMAGE_SAMPLE_DREF_IMPL = 89u,
    SPV_OP_IMAGE_SAMPLE_DREF_EXPL = 90u,
    SPV_OP_IMAGE_SAMPLE_PROJ_IMPL = 91u,
    SPV_OP_IMAGE_SAMPLE_PROJ_EXPL = 92u,
    SPV_OP_IMAGE_SAMPLE_PDREF_IMP = 93u,
    SPV_OP_IMAGE_SAMPLE_PDREF_EXP = 94u,
    SPV_OP_IMAGE_FETCH            = 95u,
    SPV_OP_IMAGE_READ             = 98u,
    SPV_OP_IMAGE_WRITE            = 99u,
    SPV_OP_IMAGE                  = 100u,
    SPV_OP_IMAGE_QUERY_SIZE_LOD   = 103u,
    SPV_OP_IMAGE_QUERY_SIZE       = 104u,
    SPV_OP_CONVERT_F_TO_U         = 109u,
    SPV_OP_CONVERT_F_TO_S         = 110u,
    SPV_OP_CONVERT_S_TO_F         = 111u,
    SPV_OP_CONVERT_U_TO_F         = 112u,
    SPV_OP_BITCAST                = 124u,
    SPV_OP_S_NEGATE               = 126u,
    SPV_OP_F_NEGATE               = 127u,
    SPV_OP_I_ADD                  = 128u,
    SPV_OP_F_ADD                  = 129u,
    SPV_OP_I_SUB                  = 130u,
    SPV_OP_F_SUB                  = 131u,
    SPV_OP_I_MUL                  = 132u,
    SPV_OP_F_MUL                  = 133u,
    SPV_OP_U_DIV                  = 134u,
    SPV_OP_S_DIV                  = 135u,
    SPV_OP_F_DIV                  = 136u,
    SPV_OP_U_MOD                  = 137u,
    SPV_OP_S_REM                  = 138u,
    SPV_OP_F_REM                  = 140u,
    SPV_OP_F_MOD                  = 141u,
    SPV_OP_VEC_TIMES_SCALAR       = 142u,
    SPV_OP_MAT_TIMES_SCALAR       = 143u,
    SPV_OP_VEC_TIMES_MAT          = 144u,
    SPV_OP_MAT_TIMES_VEC          = 145u,
    SPV_OP_MAT_TIMES_MAT          = 146u,
    SPV_OP_OUTER_PRODUCT          = 147u,
    SPV_OP_DOT                    = 148u,
    SPV_OP_ANY                    = 154u,
    SPV_OP_ALL                    = 155u,
    SPV_OP_IS_NAN                 = 156u,
    SPV_OP_IS_INF                 = 157u,
    SPV_OP_LOGICAL_EQUAL          = 164u,
    SPV_OP_LOGICAL_NOT_EQUAL      = 165u,
    SPV_OP_LOGICAL_OR             = 166u,
    SPV_OP_LOGICAL_AND            = 167u,
    SPV_OP_LOGICAL_NOT            = 168u,
    SPV_OP_SELECT                 = 169u,
    SPV_OP_I_EQUAL                = 170u,
    SPV_OP_I_NOT_EQUAL            = 171u,
    SPV_OP_U_GREATER_THAN         = 172u,
    SPV_OP_S_GREATER_THAN         = 173u,
    SPV_OP_U_GREATER_THAN_EQUAL   = 174u,
    SPV_OP_S_GREATER_THAN_EQUAL   = 175u,
    SPV_OP_U_LESS_THAN            = 176u,
    SPV_OP_S_LESS_THAN            = 177u,
    SPV_OP_U_LESS_THAN_EQUAL      = 178u,
    SPV_OP_S_LESS_THAN_EQUAL      = 179u,
    SPV_OP_F_ORD_EQUAL            = 180u,
    SPV_OP_F_UNORD_NOT_EQUAL      = 183u,
    SPV_OP_F_ORD_LESS_THAN        = 184u,
    SPV_OP_F_ORD_GREATER_THAN     = 186u,
    SPV_OP_F_ORD_LESS_THAN_EQUAL  = 188u,
    SPV_OP_F_ORD_GREATER_EQUAL    = 190u,
    SPV_OP_SHIFT_RIGHT_LOGICAL    = 194u,
    SPV_OP_SHIFT_RIGHT_ARITH      = 195u,
    SPV_OP_SHIFT_LEFT_LOGICAL     = 196u,
    SPV_OP_BITWISE_OR             = 197u,
    SPV_OP_BITWISE_XOR            = 198u,
    SPV_OP_BITWISE_AND            = 199u,
    SPV_OP_NOT                    = 200u,
    SPV_OP_DPDX                   = 207u,
    SPV_OP_DPDY                   = 208u,
    SPV_OP_FWIDTH                 = 209u,
    SPV_OP_CONTROL_BARRIER        = 224u,
    SPV_OP_ATOMIC_LOAD            = 227u,
    SPV_OP_ATOMIC_STORE           = 228u,
    SPV_OP_ATOMIC_EXCHANGE        = 229u,
    SPV_OP_ATOMIC_I_ADD           = 234u,
    SPV_OP_ATOMIC_I_SUB           = 235u,
    SPV_OP_ATOMIC_S_MIN           = 236u,
    SPV_OP_ATOMIC_U_MIN           = 237u,
    SPV_OP_ATOMIC_S_MAX           = 238u,
    SPV_OP_ATOMIC_U_MAX           = 239u,
    SPV_OP_ATOMIC_AND             = 240u,
    SPV_OP_ATOMIC_OR              = 241u,
    SPV_OP_ATOMIC_XOR             = 242u,
    SPV_OP_LOOP_MERGE             = 246u,
    SPV_OP_SELECTION_MERGE        = 247u,
    SPV_OP_LABEL                  = 248u,
    SPV_OP_BRANCH                 = 249u,
    SPV_OP_BRANCH_CONDITIONAL     = 250u,
    SPV_OP_SWITCH                 = 251u,
    SPV_OP_KILL                   = 252u,
    SPV_OP_RETURN                 = 253u,
    SPV_OP_RETURN_VALUE           = 254u,

    /* GLSL.std.450 Extended Instructions */
    GLSL450_ROUND                 = 1u,
    GLSL450_TRUNC                 = 3u,
    GLSL450_FABS                  = 4u,
    GLSL450_SABS                  = 5u,
    GLSL450_FSIGN                 = 6u,
    GLSL450_SSIGN                 = 7u,
    GLSL450_FLOOR                 = 8u,
    GLSL450_CEIL                  = 9u,
    GLSL450_FRACT                 = 10u,
    GLSL450_RADIANS               = 11u,
    GLSL450_DEGREES               = 12u,
    GLSL450_SIN                   = 13u,
    GLSL450_COS                   = 14u,
    GLSL450_TAN                   = 15u,
    GLSL450_ASIN                  = 16u,
    GLSL450_ACOS                  = 17u,
    GLSL450_ATAN                  = 18u,
    GLSL450_SINH                  = 19u,
    GLSL450_COSH                  = 20u,
    GLSL450_TANH                  = 21u,
    GLSL450_ASINH                 = 22u,
    GLSL450_ACOSH                 = 23u,
    GLSL450_ATANH                 = 24u,
    GLSL450_ATAN2                 = 25u,
    GLSL450_POW                   = 26u,
    GLSL450_EXP                   = 27u,
    GLSL450_LOG                   = 28u,
    GLSL450_EXP2                  = 29u,
    GLSL450_LOG2                  = 30u,
    GLSL450_SQRT                  = 31u,
    GLSL450_INVERSE_SQRT          = 32u,
    GLSL450_DETERMINANT           = 33u,
    GLSL450_MATRIX_INVERSE        = 34u,
    GLSL450_FMIN                  = 37u,
    GLSL450_UMIN                  = 38u,
    GLSL450_SMIN                  = 39u,
    GLSL450_FMAX                  = 40u,
    GLSL450_UMAX                  = 41u,
    GLSL450_SMAX                  = 42u,
    GLSL450_FCLAMP                = 43u,
    GLSL450_UCLAMP                = 44u,
    GLSL450_SCLAMP                = 45u,
    GLSL450_FMIX                  = 46u,
    GLSL450_STEP                  = 48u,
    GLSL450_SMOOTHSTEP            = 49u,
    GLSL450_FMA                   = 50u,
    GLSL450_PACK_SNORM_4X8        = 54u,
    GLSL450_PACK_UNORM_4X8        = 55u,
    GLSL450_PACK_HALF_2X16        = 58u,
    GLSL450_UNPACK_HALF_2X16      = 62u,
    GLSL450_UNPACK_SNORM_4X8      = 63u,
    GLSL450_UNPACK_UNORM_4X8      = 64u,
    GLSL450_LENGTH                = 66u,
    GLSL450_DISTANCE              = 67u,
    GLSL450_CROSS                 = 68u,
    GLSL450_NORMALIZE             = 69u,
    GLSL450_FACEFORWARD           = 70u,
    GLSL450_REFLECT               = 71u,
    GLSL450_REFRACT               = 72u
};

typedef enum {
    SPV_LAYOUT_NONE   = 0,
    SPV_LAYOUT_STD140 = 1,
    SPV_LAYOUT_STD430 = 2
} SpvLayout;

typedef struct {
    uint32_t spv_op;
    uint32_t args[12];
    uint32_t arg_count;
    uint32_t id;
} SpvDedupItem;

typedef enum {
    SPV_VK_NONE = 0,
    SPV_VK_PTR,           /* Direct OpVariable / pointer parameter */
    SPV_VK_DEFAULT_UNIF,  /* Member in default uniform block (set 0, binding 0) */
    SPV_VK_WRAPPED_BLOCK, /* Non-struct UBO/SSBO wrapped in 1-field Block struct */
    SPV_VK_COMBINED_SAMP, /* Global split into img_var_id + samp_var_id */
    SPV_VK_SAMPLE_MASK,   /* Scalar sample_mask wrapped in uint[1] */
    SPV_VK_VALUE,         /* Immutable SSA value parameter (opaque image/sampler) */
    SPV_VK_CONST_EXPR     /* Module-scope compile-time constant */
} SpvVarKind;

typedef struct {
    SpvVarKind kind;
    uint32_t   id;          /* Primary var/value ID */
    uint32_t   aux_id;      /* Sampler var ID for COMBINED_SAMP, or member index for DEFAULT_UNIF */
    uint32_t   spv_sc;      /* SPIR-V StorageClass */
    SpvLayout  layout;      /* Memory layout of underlying variable */
    uint32_t   pointee_spv; /* SPIR-V type ID of pointee (or image type for COMBINED_SAMP) */
    uint32_t   samp_spv;    /* SPIR-V type ID of sampler/array-of-sampler for COMBINED_SAMP */
    bool       is_io_var;   /* Stage Input/Output global OpVariable */
    bool       io_used;     /* Referenced by reachable call graph */
} SpvVarInfo;

typedef struct {
    uint32_t break_label;
    uint32_t continue_label; /* 0 for switch context without continue */
} SpvCtrlFrame;

typedef struct {
    const X3dIrModule         *m;
    const X3dCompileOptions   *opts;
    const X3dShaderReflection *refl;
    X3dAllocator               alloc;
    X3dArena                   arena;
    X3dStatus                  status;

    uint32_t next_id;
    uint32_t ext_glsl_id;

    bool cap_image_query;
    bool cap_deriv_ctrl;
    bool cap_sample_shading;

    /* Section buffers */
    X3dU32Buf sec_debug;
    X3dU32Buf sec_decor;
    X3dU32Buf sec_types_globals;
    X3dU32Buf sec_funcs;

    /* Deduplication tables */
    SpvDedupItem *type_cache;
    uint32_t      type_cache_count;
    uint32_t      type_cache_cap;
    uint32_t     *ir_type_map[3]; /* Indexed by [SpvLayout][X3dTypeId] */

    SpvDedupItem *const_cache;
    uint32_t      const_cache_count;
    uint32_t      const_cache_cap;

    /* Mapped IR variables & functions */
    SpvVarInfo *var_info;
    uint32_t   *func_ids;
    uint8_t    *func_reachable;

    /* Default uniform block */
    uint32_t def_ubo_var_id;
    uint32_t def_ubo_struct_spv;

    /* Vertex BuiltIn Position clip-space shadow handling */
    bool     use_pos_shadow;
    X3dVarId pos_ir_var;
    uint32_t pos_out_var_id;
    uint32_t pos_shadow_var_id;

    /* Active function emission state */
    X3dFuncId     cur_func_idx;
    bool          in_entry_func;
    X3dU32Buf    *fn_vars_buf;
    X3dU32Buf    *fn_code_buf;
    uint32_t      cur_block_id;
    SpvCtrlFrame  ctrl_stack[64];
    uint32_t      ctrl_depth;
} SpvCtx;

static uint32_t spv_align_up(uint32_t val, uint32_t align)
{
    if (align <= 1u) return val;
    return (val + (align - 1u)) & ~(align - 1u);
}

static uint32_t spv_alloc_id(SpvCtx *ctx)
{
    return ctx->next_id++;
}

static uint32_t spv_str_word_len(const char *s)
{
    size_t len = s ? strlen(s) : 0u;
    return (uint32_t)((len + 4u) / 4u);
}

static void spv_emit_op(X3dU32Buf *b, uint32_t op, const uint32_t *operands, uint32_t count)
{
    uint32_t w0 = ((count + 1u) << 16) | (op & 0xFFFFu);
    x3d_u32buf_push(b, w0);
    if (count > 0u && operands) {
        x3d_u32buf_push_n(b, operands, count);
    }
}

static void spv_op1(X3dU32Buf *b, uint32_t op, uint32_t a0)
{
    uint32_t args[1] = {a0};
    spv_emit_op(b, op, args, 1u);
}

static void spv_op2(X3dU32Buf *b, uint32_t op, uint32_t a0, uint32_t a1)
{
    uint32_t args[2] = {a0, a1};
    spv_emit_op(b, op, args, 2u);
}

static void spv_op3(X3dU32Buf *b, uint32_t op, uint32_t a0, uint32_t a1, uint32_t a2)
{
    uint32_t args[3] = {a0, a1, a2};
    spv_emit_op(b, op, args, 3u);
}

static void spv_op4(X3dU32Buf *b, uint32_t op, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3)
{
    uint32_t args[4] = {a0, a1, a2, a3};
    spv_emit_op(b, op, args, 4u);
}

static void spv_op5(X3dU32Buf *b, uint32_t op, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4)
{
    uint32_t args[5] = {a0, a1, a2, a3, a4};
    spv_emit_op(b, op, args, 5u);
}

static void spv_op6(X3dU32Buf *b, uint32_t op, uint32_t a0, uint32_t a1, uint32_t a2,
                    uint32_t a3, uint32_t a4, uint32_t a5)
{
    uint32_t args[6] = {a0, a1, a2, a3, a4, a5};
    spv_emit_op(b, op, args, 6u);
}

static void spv_emit_name(SpvCtx *ctx, uint32_t target_id, const char *name)
{
    if (!name || !name[0]) return;
    uint32_t wc = 2u + spv_str_word_len(name);
    x3d_u32buf_push(&ctx->sec_debug, (wc << 16) | SPV_OP_NAME);
    x3d_u32buf_push(&ctx->sec_debug, target_id);
    x3d_u32buf_push_str(&ctx->sec_debug, name);
}

static void spv_emit_member_name(SpvCtx *ctx, uint32_t struct_id, uint32_t member_idx, const char *name)
{
    if (!name || !name[0]) return;
    uint32_t wc = 3u + spv_str_word_len(name);
    x3d_u32buf_push(&ctx->sec_debug, (wc << 16) | SPV_OP_MEMBER_NAME);
    x3d_u32buf_push(&ctx->sec_debug, struct_id);
    x3d_u32buf_push(&ctx->sec_debug, member_idx);
    x3d_u32buf_push_str(&ctx->sec_debug, name);
}

static void spv_decorate0(SpvCtx *ctx, uint32_t target_id, uint32_t dec)
{
    spv_op2(&ctx->sec_decor, SPV_OP_DECORATE, target_id, dec);
}

static void spv_decorate1(SpvCtx *ctx, uint32_t target_id, uint32_t dec, uint32_t lit0)
{
    spv_op3(&ctx->sec_decor, SPV_OP_DECORATE, target_id, dec, lit0);
}

static void spv_member_decorate0(SpvCtx *ctx, uint32_t struct_id, uint32_t member_idx, uint32_t dec)
{
    spv_op3(&ctx->sec_decor, SPV_OP_MEMBER_DECORATE, struct_id, member_idx, dec);
}

static void spv_member_decorate1(SpvCtx *ctx, uint32_t struct_id, uint32_t member_idx, uint32_t dec, uint32_t lit0)
{
    spv_op4(&ctx->sec_decor, SPV_OP_MEMBER_DECORATE, struct_id, member_idx, dec, lit0);
}

static X3dIrTypeKind spv_scalar_kind(const X3dIrModule *m, X3dTypeId tid)
{
    if (tid >= m->type_count) return X3D_TYPE_F32;
    const X3dIrType *ty = &m->types[tid];
    switch (ty->kind) {
        case X3D_TYPE_BOOL: return X3D_TYPE_BOOL;
        case X3D_TYPE_I32:  return X3D_TYPE_I32;
        case X3D_TYPE_U32:  return X3D_TYPE_U32;
        case X3D_TYPE_F32:
        case X3D_TYPE_F16:  return X3D_TYPE_F32;
        case X3D_TYPE_VEC:
        case X3D_TYPE_MAT:
        case X3D_TYPE_ATOMIC:
        case X3D_TYPE_ARRAY:
        case X3D_TYPE_RUNTIME_ARRAY:
        case X3D_TYPE_TEXTURE:
        case X3D_TYPE_COMBINED_SAMPLER:
            return spv_scalar_kind(m, ty->elem_type);
        default:
            return X3D_TYPE_F32;
    }
}

static uint32_t spv_std430_size(const X3dIrModule *m, X3dTypeId t, uint32_t *out_align)
{
    if (!m || t >= m->type_count) {
        if (out_align) *out_align = 4u;
        return 0u;
    }
    const X3dIrType *ty = &m->types[t];
    uint32_t align = 4u;
    uint32_t size = 0u;

    switch (ty->kind) {
        case X3D_TYPE_BOOL:
        case X3D_TYPE_I32:
        case X3D_TYPE_U32:
        case X3D_TYPE_F32:
        case X3D_TYPE_F16:
        case X3D_TYPE_ATOMIC:
            align = 4u;
            size = 4u;
            break;
        case X3D_TYPE_VEC:
            if (ty->cols <= 1u) { align = 4u; size = 4u; }
            else if (ty->cols == 2u) { align = 8u; size = 8u; }
            else if (ty->cols == 3u) { align = 16u; size = 12u; }
            else { align = 16u; size = 16u; }
            break;
        case X3D_TYPE_MAT: {
            uint32_t col_stride = (ty->rows == 2u) ? 8u : 16u;
            align = col_stride;
            size = (uint32_t)ty->cols * col_stride;
            break;
        }
        case X3D_TYPE_ARRAY: {
            uint32_t ea = 4u;
            uint32_t esz = spv_std430_size(m, ty->elem_type, &ea);
            align = ea;
            uint32_t stride = ty->byte_stride ? ty->byte_stride : spv_align_up(esz, ea);
            uint32_t len = ty->array_len ? ty->array_len : 1u;
            size = stride * len;
            break;
        }
        case X3D_TYPE_RUNTIME_ARRAY: {
            uint32_t ea = 4u;
            uint32_t esz = spv_std430_size(m, ty->elem_type, &ea);
            align = ea;
            size = ty->byte_stride ? ty->byte_stride : spv_align_up(esz, ea);
            break;
        }
        case X3D_TYPE_STRUCT: {
            uint32_t off = 0u;
            uint32_t max_a = 4u;
            for (uint32_t i = 0u; i < ty->field_count; ++i) {
                const X3dIrField *f = &ty->fields[i];
                uint32_t fa = 4u;
                uint32_t fsz = spv_std430_size(m, f->type, &fa);
                if (f->is_row_major && f->type < m->type_count &&
                    m->types[f->type].kind == X3D_TYPE_MAT) {
                    uint32_t rstride = (m->types[f->type].cols == 2u) ? 8u : 16u;
                    fa = rstride;
                    fsz = (uint32_t)m->types[f->type].rows * rstride;
                }
                off = spv_align_up(off, fa);
                off += fsz;
                if (fa > max_a) max_a = fa;
            }
            align = max_a;
            size = spv_align_up(off, max_a);
            break;
        }
        default:
            align = 4u;
            size = 0u;
            break;
    }
    if (out_align) *out_align = align;
    return size;
}

static uint32_t spv_dedup_find(const SpvDedupItem *items, uint32_t count,
                               uint32_t op, const uint32_t *args, uint32_t argc)
{
    if (argc > 12u) return 0u;
    for (uint32_t i = 0u; i < count; ++i) {
        if (items[i].spv_op == op && items[i].arg_count == argc) {
            if (argc == 0u || memcmp(items[i].args, args, (size_t)argc * sizeof(uint32_t)) == 0) {
                return items[i].id;
            }
        }
    }
    return 0u;
}

static void spv_dedup_insert(X3dArena *arena, SpvDedupItem **items, uint32_t *count, uint32_t *cap,
                             uint32_t op, const uint32_t *args, uint32_t argc, uint32_t id)
{
    if (argc > 12u) return;
    if (*count >= *cap) {
        uint32_t ncap = *cap ? (*cap * 2u) : 128u;
        SpvDedupItem *ni = (SpvDedupItem *)x3d_arena_alloc(
            arena, (size_t)ncap * sizeof(SpvDedupItem), _Alignof(SpvDedupItem));
        if (!ni) return;
        if (*count && *items) {
            memcpy(ni, *items, (size_t)(*count) * sizeof(SpvDedupItem));
        }
        *items = ni;
        *cap = ncap;
    }
    SpvDedupItem * dst = &(*items)[(*count)++];
    dst->spv_op = op;
    dst->arg_count = argc;
    if (argc > 0u) memcpy(dst->args, args, (size_t)argc * sizeof(uint32_t));
    dst->id = id;
}

static uint32_t spv_type_cached(SpvCtx *ctx, uint32_t op, const uint32_t *emit_args, uint32_t emit_argc,
                                const uint32_t *key_args, uint32_t key_argc)
{
    uint32_t found = spv_dedup_find(ctx->type_cache, ctx->type_cache_count, op, key_args, key_argc);
    if (found != 0u) return found;

    uint32_t id = spv_alloc_id(ctx);
    uint32_t words[13];
    words[0] = id;
    for (uint32_t i = 0u; i < emit_argc && i < 12u; ++i) words[1u + i] = emit_args[i];
    spv_emit_op(&ctx->sec_types_globals, op, words, 1u + emit_argc);
    spv_dedup_insert(&ctx->arena, &ctx->type_cache, &ctx->type_cache_count, &ctx->type_cache_cap,
                     op, key_args, key_argc, id);
    return id;
}

static uint32_t spv_type_void(SpvCtx *ctx)
{
    return spv_type_cached(ctx, SPV_OP_TYPE_VOID, NULL, 0u, NULL, 0u);
}

static uint32_t spv_type_bool(SpvCtx *ctx)
{
    return spv_type_cached(ctx, SPV_OP_TYPE_BOOL, NULL, 0u, NULL, 0u);
}

static uint32_t spv_type_int(SpvCtx *ctx, bool is_signed)
{
    uint32_t args[2] = {32u, is_signed ? 1u : 0u};
    return spv_type_cached(ctx, SPV_OP_TYPE_INT, args, 2u, args, 2u);
}

static uint32_t spv_type_f32(SpvCtx *ctx)
{
    uint32_t args[1] = {32u};
    return spv_type_cached(ctx, SPV_OP_TYPE_FLOAT, args, 1u, args, 1u);
}

static uint32_t spv_type_vec(SpvCtx *ctx, uint32_t elem_spv, uint32_t cols)
{
    uint32_t args[2] = {elem_spv, cols};
    return spv_type_cached(ctx, SPV_OP_TYPE_VECTOR, args, 2u, args, 2u);
}

static uint32_t spv_type_mat(SpvCtx *ctx, uint32_t cols, uint32_t rows)
{
    uint32_t f32_id = spv_type_f32(ctx);
    uint32_t col_id = spv_type_vec(ctx, f32_id, rows);
    uint32_t args[2] = {col_id, cols};
    return spv_type_cached(ctx, SPV_OP_TYPE_MATRIX, args, 2u, args, 2u);
}

static uint32_t spv_type_sampler(SpvCtx *ctx)
{
    return spv_type_cached(ctx, SPV_OP_TYPE_SAMPLER, NULL, 0u, NULL, 0u);
}

static uint32_t spv_type_sampled_image(SpvCtx *ctx, uint32_t img_type_spv)
{
    uint32_t args[1] = {img_type_spv};
    return spv_type_cached(ctx, SPV_OP_TYPE_SAMPLED_IMAGE, args, 1u, args, 1u);
}

static uint32_t spv_type_ptr(SpvCtx *ctx, uint32_t spv_sc, uint32_t pointee_spv)
{
    uint32_t args[2] = {spv_sc, pointee_spv};
    return spv_type_cached(ctx, SPV_OP_TYPE_POINTER, args, 2u, args, 2u);
}

static uint32_t spv_type_image_from_ir(SpvCtx *ctx, const X3dIrType *ty)
{
    X3dIrTypeKind ek = spv_scalar_kind(ctx->m, ty->elem_type);
    uint32_t sampled_ty = spv_type_f32(ctx);
    if (!ty->is_depth_tex) {
        if (ek == X3D_TYPE_I32) sampled_ty = spv_type_int(ctx, true);
        else if (ek == X3D_TYPE_U32) sampled_ty = spv_type_int(ctx, false);
    }

    uint32_t dim = SPV_DIM_2D;
    uint32_t arrayed = 0u;
    if (ty->tex_dim == X3D_TEX_DIM_3D) dim = SPV_DIM_3D;
    else if (ty->tex_dim == X3D_TEX_DIM_CUBE) dim = SPV_DIM_CUBE;
    else if (ty->tex_dim == X3D_TEX_DIM_2D_ARRAY) { dim = SPV_DIM_2D; arrayed = 1u; }

    uint32_t depth = ty->is_depth_tex ? 1u : 0u;
    uint32_t ms = ty->is_multisampled ? 1u : 0u;
    uint32_t sampled = ty->is_storage_tex ? 2u : 1u;
    uint32_t fmt = SPV_IMG_FMT_UNKNOWN;
    if (ty->is_storage_tex) {
        if (ek == X3D_TYPE_I32) fmt = SPV_IMG_FMT_RGBA32I;
        else if (ek == X3D_TYPE_U32) fmt = SPV_IMG_FMT_RGBA32UI;
        else fmt = SPV_IMG_FMT_RGBA32F;
    }

    uint32_t args[7] = {sampled_ty, dim, depth, arrayed, ms, sampled, fmt};
    return spv_type_cached(ctx, SPV_OP_TYPE_IMAGE, args, 7u, args, 7u);
}

static uint32_t spv_const_bool(SpvCtx *ctx, bool val)
{
    uint32_t bty = spv_type_bool(ctx);
    uint32_t op = val ? SPV_OP_CONSTANT_TRUE : SPV_OP_CONSTANT_FALSE;
    uint32_t key[1] = {bty};
    uint32_t found = spv_dedup_find(ctx->const_cache, ctx->const_cache_count, op, key, 1u);
    if (found != 0u) return found;

    uint32_t id = spv_alloc_id(ctx);
    spv_op2(&ctx->sec_types_globals, op, bty, id);
    spv_dedup_insert(&ctx->arena, &ctx->const_cache, &ctx->const_cache_count, &ctx->const_cache_cap,
                     op, key, 1u, id);
    return id;
}

static uint32_t spv_const_scalar32(SpvCtx *ctx, uint32_t spv_ty, uint32_t bits)
{
    uint32_t key[2] = {spv_ty, bits};
    uint32_t found = spv_dedup_find(ctx->const_cache, ctx->const_cache_count, SPV_OP_CONSTANT, key, 2u);
    if (found != 0u) return found;

    uint32_t id = spv_alloc_id(ctx);
    spv_op3(&ctx->sec_types_globals, SPV_OP_CONSTANT, spv_ty, id, bits);
    spv_dedup_insert(&ctx->arena, &ctx->const_cache, &ctx->const_cache_count, &ctx->const_cache_cap,
                     SPV_OP_CONSTANT, key, 2u, id);
    return id;
}

static uint32_t spv_const_u32(SpvCtx *ctx, uint32_t val)
{
    return spv_const_scalar32(ctx, spv_type_int(ctx, false), val);
}

static uint32_t spv_const_i32(SpvCtx *ctx, int32_t val)
{
    return spv_const_scalar32(ctx, spv_type_int(ctx, true), (uint32_t)val);
}

static uint32_t spv_const_f32(SpvCtx *ctx, float val)
{
    uint32_t bits = 0u;
    memcpy(&bits, &val, sizeof(bits));
    return spv_const_scalar32(ctx, spv_type_f32(ctx), bits);
}

static uint32_t spv_const_null(SpvCtx *ctx, uint32_t spv_ty)
{
    uint32_t key[1] = {spv_ty};
    uint32_t found = spv_dedup_find(ctx->const_cache, ctx->const_cache_count, SPV_OP_CONSTANT_NULL, key, 1u);
    if (found != 0u) return found;

    uint32_t id = spv_alloc_id(ctx);
    spv_op2(&ctx->sec_types_globals, SPV_OP_CONSTANT_NULL, spv_ty, id);
    spv_dedup_insert(&ctx->arena, &ctx->const_cache, &ctx->const_cache_count, &ctx->const_cache_cap,
                     SPV_OP_CONSTANT_NULL, key, 1u, id);
    return id;
}

static uint32_t spv_const_composite(SpvCtx *ctx, uint32_t spv_ty, const uint32_t *elems, uint32_t count)
{
    if (count + 1u <= 12u) {
        uint32_t key[12];
        key[0] = spv_ty;
        for (uint32_t i = 0u; i < count; ++i) key[1u + i] = elems[i];
        uint32_t found = spv_dedup_find(ctx->const_cache, ctx->const_cache_count,
                                        SPV_OP_CONSTANT_COMPOSITE, key, count + 1u);
        if (found != 0u) return found;

        uint32_t id = spv_alloc_id(ctx);
        uint32_t words[14];
        words[0] = spv_ty;
        words[1] = id;
        for (uint32_t i = 0u; i < count; ++i) words[2u + i] = elems[i];
        spv_emit_op(&ctx->sec_types_globals, SPV_OP_CONSTANT_COMPOSITE, words, 2u + count);
        spv_dedup_insert(&ctx->arena, &ctx->const_cache, &ctx->const_cache_count, &ctx->const_cache_cap,
                         SPV_OP_CONSTANT_COMPOSITE, key, count + 1u, id);
        return id;
    }

    uint32_t id = spv_alloc_id(ctx);
    x3d_u32buf_push(&ctx->sec_types_globals, ((count + 3u) << 16) | SPV_OP_CONSTANT_COMPOSITE);
    x3d_u32buf_push(&ctx->sec_types_globals, spv_ty);
    x3d_u32buf_push(&ctx->sec_types_globals, id);
    x3d_u32buf_push_n(&ctx->sec_types_globals, elems, count);
    return id;
}

static uint32_t spv_type_array_strided(SpvCtx *ctx, uint32_t elem_spv, uint32_t len, uint32_t stride)
{
    uint32_t len_cid = spv_const_u32(ctx, len ? len : 1u);
    uint32_t emit_args[2] = {elem_spv, len_cid};
    uint32_t key_args[3]  = {elem_spv, len_cid, stride};
    uint32_t existing = spv_dedup_find(ctx->type_cache, ctx->type_cache_count, SPV_OP_TYPE_ARRAY, key_args, 3u);
    if (existing != 0u) return existing;

    uint32_t id = spv_type_cached(ctx, SPV_OP_TYPE_ARRAY, emit_args, 2u, key_args, 3u);
    if (stride > 0u) {
        spv_decorate1(ctx, id, SPV_DEC_ARRAY_STRIDE, stride);
    }
    return id;
}

static uint32_t spv_type_rt_array_strided(SpvCtx *ctx, uint32_t elem_spv, uint32_t stride)
{
    uint32_t emit_args[1] = {elem_spv};
    uint32_t key_args[2]  = {elem_spv, stride};
    uint32_t existing = spv_dedup_find(ctx->type_cache, ctx->type_cache_count,
                                       SPV_OP_TYPE_RUNTIME_ARRAY, key_args, 2u);
    if (existing != 0u) return existing;

    uint32_t id = spv_type_cached(ctx, SPV_OP_TYPE_RUNTIME_ARRAY, emit_args, 1u, key_args, 2u);
    if (stride > 0u) {
        spv_decorate1(ctx, id, SPV_DEC_ARRAY_STRIDE, stride);
    }
    return id;
}

static const X3dIrType *spv_unwrap_array_to_mat(const X3dIrModule *m, X3dTypeId tid)
{
    while (tid < m->type_count &&
           (m->types[tid].kind == X3D_TYPE_ARRAY || m->types[tid].kind == X3D_TYPE_RUNTIME_ARRAY)) {
        tid = m->types[tid].elem_type;
    }
    if (tid < m->type_count && m->types[tid].kind == X3D_TYPE_MAT) {
        return &m->types[tid];
    }
    return NULL;
}

static void spv_decorate_struct_field_layout(SpvCtx *ctx, uint32_t st_id, uint32_t member_idx,
                                             X3dTypeId field_tid, uint32_t byte_offset,
                                             bool is_row_major, SpvLayout layout)
{
    spv_member_decorate1(ctx, st_id, member_idx, SPV_DEC_OFFSET, byte_offset);
    const X3dIrType *mat_ty = spv_unwrap_array_to_mat(ctx->m, field_tid);
    if (mat_ty) {
        spv_member_decorate0(ctx, st_id, member_idx, is_row_major ? SPV_DEC_ROW_MAJOR : SPV_DEC_COL_MAJOR);
        uint32_t mstride = 16u;
        if (layout == SPV_LAYOUT_STD430) {
            mstride = is_row_major ? ((mat_ty->cols == 2u) ? 8u : 16u)
                                   : ((mat_ty->rows == 2u) ? 8u : 16u);
        }
        spv_member_decorate1(ctx, st_id, member_idx, SPV_DEC_MATRIX_STRIDE, mstride);
    }
}

static uint32_t spv_get_type(SpvCtx *ctx, X3dTypeId tid, SpvLayout layout);

static uint32_t spv_emit_struct_type(SpvCtx *ctx, const X3dIrType *ty, SpvLayout layout,
                                     bool is_block, bool force_readonly_members)
{
    uint32_t fc = ty->field_count;
    uint32_t *f_spv = NULL;
    if (fc > 0u) {
        f_spv = (uint32_t *)x3d_arena_alloc(&ctx->arena, (size_t)fc * sizeof(uint32_t), _Alignof(uint32_t));
        for (uint32_t i = 0u; i < fc; ++i) {
            f_spv[i] = spv_get_type(ctx, ty->fields[i].type, layout);
        }
    }

    uint32_t st_id = spv_alloc_id(ctx);
    x3d_u32buf_push(&ctx->sec_types_globals, ((fc + 2u) << 16) | SPV_OP_TYPE_STRUCT);
    x3d_u32buf_push(&ctx->sec_types_globals, st_id);
    if (fc > 0u) {
        x3d_u32buf_push_n(&ctx->sec_types_globals, f_spv, fc);
    }

    if (ty->struct_name && ty->struct_name[0]) {
        spv_emit_name(ctx, st_id, ty->struct_name);
    }
    if (is_block) {
        spv_decorate0(ctx, st_id, SPV_DEC_BLOCK);
    }

    uint32_t cur_off = 0u;
    for (uint32_t i = 0u; i < fc; ++i) {
        const X3dIrField *f = &ty->fields[i];
        if (f->name && f->name[0]) {
            spv_emit_member_name(ctx, st_id, i, f->name);
        }
        if (force_readonly_members) {
            spv_member_decorate0(ctx, st_id, i, SPV_DEC_NON_WRITABLE);
        }
        if (layout == SPV_LAYOUT_STD140) {
            uint32_t fa = 4u;
            uint32_t fsz = x3d_ir_type_std140_size(ctx->m, f->type, &fa);
            if (f->is_row_major && f->type < ctx->m->type_count &&
                ctx->m->types[f->type].kind == X3D_TYPE_MAT) {
                fa = 16u;
                fsz = (uint32_t)ctx->m->types[f->type].rows * 16u;
            }
            cur_off = spv_align_up(cur_off, fa);
            spv_decorate_struct_field_layout(ctx, st_id, i, f->type, cur_off, f->is_row_major, layout);
            cur_off += fsz;
        } else if (layout == SPV_LAYOUT_STD430) {
            uint32_t fa = 4u;
            uint32_t fsz = spv_std430_size(ctx->m, f->type, &fa);
            if (f->is_row_major && f->type < ctx->m->type_count &&
                ctx->m->types[f->type].kind == X3D_TYPE_MAT) {
                uint32_t rstride = (ctx->m->types[f->type].cols == 2u) ? 8u : 16u;
                fa = rstride;
                fsz = (uint32_t)ctx->m->types[f->type].rows * rstride;
            }
            cur_off = spv_align_up(cur_off, fa);
            spv_decorate_struct_field_layout(ctx, st_id, i, f->type, cur_off, f->is_row_major, layout);
            cur_off += fsz;
        }
    }
    return st_id;
}

static uint32_t spv_get_type(SpvCtx *ctx, X3dTypeId tid, SpvLayout layout)
{
    const X3dIrModule *m = ctx->m;
    if (tid >= m->type_count) return spv_type_void(ctx);
    if (ctx->ir_type_map[layout][tid] != 0u) {
        return ctx->ir_type_map[layout][tid];
    }

    const X3dIrType *ty = &m->types[tid];
    uint32_t res = 0u;
    switch (ty->kind) {
        case X3D_TYPE_VOID:
            res = spv_type_void(ctx);
            break;
        case X3D_TYPE_BOOL:
            res = (layout == SPV_LAYOUT_NONE) ? spv_type_bool(ctx) : spv_type_int(ctx, false);
            break;
        case X3D_TYPE_I32:
            res = spv_type_int(ctx, true);
            break;
        case X3D_TYPE_U32:
            res = spv_type_int(ctx, false);
            break;
        case X3D_TYPE_F32:
        case X3D_TYPE_F16:
            res = spv_type_f32(ctx);
            break;
        case X3D_TYPE_ATOMIC:
            res = spv_get_type(ctx, ty->elem_type, SPV_LAYOUT_NONE);
            break;
        case X3D_TYPE_VEC: {
            uint32_t espv = spv_get_type(ctx, ty->elem_type, layout);
            res = spv_type_vec(ctx, espv, ty->cols ? ty->cols : 4u);
            break;
        }
        case X3D_TYPE_MAT:
            res = spv_type_mat(ctx, ty->cols ? ty->cols : 4u, ty->rows ? ty->rows : 4u);
            break;
        case X3D_TYPE_ARRAY: {
            uint32_t espv = spv_get_type(ctx, ty->elem_type, layout);
            uint32_t stride = 0u;
            if (layout == SPV_LAYOUT_STD140) {
                uint32_t ea = 4u;
                uint32_t esz = x3d_ir_type_std140_size(m, ty->elem_type, &ea);
                stride = ty->byte_stride ? ty->byte_stride : spv_align_up(esz, spv_align_up(ea, 16u));
            } else if (layout == SPV_LAYOUT_STD430) {
                uint32_t ea = 4u;
                uint32_t esz = spv_std430_size(m, ty->elem_type, &ea);
                stride = ty->byte_stride ? ty->byte_stride : spv_align_up(esz, ea);
            }
            res = spv_type_array_strided(ctx, espv, ty->array_len, stride);
            break;
        }
        case X3D_TYPE_RUNTIME_ARRAY: {
            SpvLayout elay = (layout == SPV_LAYOUT_NONE) ? SPV_LAYOUT_STD430 : layout;
            uint32_t espv = spv_get_type(ctx, ty->elem_type, elay);
            uint32_t ea = 4u;
            uint32_t esz = (elay == SPV_LAYOUT_STD140) ? x3d_ir_type_std140_size(m, ty->elem_type, &ea)
                                                       : spv_std430_size(m, ty->elem_type, &ea);
            uint32_t align = (elay == SPV_LAYOUT_STD140) ? spv_align_up(ea, 16u) : ea;
            uint32_t stride = ty->byte_stride ? ty->byte_stride : spv_align_up(esz, align);
            res = spv_type_rt_array_strided(ctx, espv, stride);
            break;
        }
        case X3D_TYPE_STRUCT:
            res = spv_emit_struct_type(ctx, ty, layout, false, false);
            break;
        case X3D_TYPE_TEXTURE:
            res = spv_type_image_from_ir(ctx, ty);
            break;
        case X3D_TYPE_SAMPLER:
            res = spv_type_sampler(ctx);
            break;
        case X3D_TYPE_COMBINED_SAMPLER: {
            uint32_t img_ty = spv_type_image_from_ir(ctx, ty);
            res = spv_type_sampled_image(ctx, img_ty);
            break;
        }
        case X3D_TYPE_PTR: {
            uint32_t pt = spv_get_type(ctx, ty->elem_type, SPV_LAYOUT_NONE);
            res = spv_type_ptr(ctx, SPV_SC_FUNCTION, pt);
            break;
        }
    }

    ctx->ir_type_map[layout][tid] = res;
    return res;
}

static uint32_t spv_get_image_res_type(SpvCtx *ctx, X3dTypeId tid)
{
    const X3dIrType *ty = &ctx->m->types[tid];
    if (ty->kind == X3D_TYPE_ARRAY) {
        uint32_t elem = spv_get_image_res_type(ctx, ty->elem_type);
        return spv_type_array_strided(ctx, elem, ty->array_len, 0u);
    }
    return spv_type_image_from_ir(ctx, ty);
}

static uint32_t spv_get_sampler_res_type(SpvCtx *ctx, X3dTypeId tid)
{
    const X3dIrType *ty = &ctx->m->types[tid];
    if (ty->kind == X3D_TYPE_ARRAY) {
        uint32_t elem = spv_get_sampler_res_type(ctx, ty->elem_type);
        return spv_type_array_strided(ctx, elem, ty->array_len, 0u);
    }
    return spv_type_sampler(ctx);
}

static uint32_t spv_type_func(SpvCtx *ctx, uint32_t ret_spv, const uint32_t *param_spv, uint32_t param_count)
{
    if (param_count + 1u <= 12u) {
        uint32_t args[12];
        args[0] = ret_spv;
        for (uint32_t i = 0u; i < param_count; ++i) args[1u + i] = param_spv[i];
        return spv_type_cached(ctx, SPV_OP_TYPE_FUNCTION, args, param_count + 1u, args, param_count + 1u);
    }
    uint32_t id = spv_alloc_id(ctx);
    x3d_u32buf_push(&ctx->sec_types_globals, ((param_count + 3u) << 16) | SPV_OP_TYPE_FUNCTION);
    x3d_u32buf_push(&ctx->sec_types_globals, id);
    x3d_u32buf_push(&ctx->sec_types_globals, ret_spv);
    x3d_u32buf_push_n(&ctx->sec_types_globals, param_spv, param_count);
    return id;
}

static uint32_t spv_zero_const_for_ir_type(SpvCtx *ctx, X3dTypeId tid)
{
    if (tid >= ctx->m->type_count) return 0u;
    const X3dIrType *ty = &ctx->m->types[tid];
    if (ty->kind == X3D_TYPE_BOOL) return spv_const_bool(ctx, false);
    if (ty->kind == X3D_TYPE_I32)  return spv_const_i32(ctx, 0);
    if (ty->kind == X3D_TYPE_U32)  return spv_const_u32(ctx, 0u);
    if (ty->kind == X3D_TYPE_F32 || ty->kind == X3D_TYPE_F16) return spv_const_f32(ctx, 0.0f);
    uint32_t spv_ty = spv_get_type(ctx, tid, SPV_LAYOUT_NONE);
    return spv_const_null(ctx, spv_ty);
}

static uint32_t spv_try_emit_const_expr(SpvCtx *ctx, const X3dIrExpr *e)
{
    if (!e || e->type >= ctx->m->type_count) return 0u;
    const X3dIrModule *m = ctx->m;
    switch (e->kind) {
        case X3D_EXPR_LIT_BOOL:
            return spv_const_bool(ctx, e->u.bval);
        case X3D_EXPR_LIT_INT:
            return spv_const_i32(ctx, e->u.ival);
        case X3D_EXPR_LIT_UINT:
            return spv_const_u32(ctx, e->u.uval);
        case X3D_EXPR_LIT_FLOAT:
            return spv_const_f32(ctx, e->u.fval);
        case X3D_EXPR_VAR:
            if (e->u.var_id < m->var_count && m->vars[e->u.var_id].is_const &&
                m->vars[e->u.var_id].init_expr) {
                return spv_try_emit_const_expr(ctx, m->vars[e->u.var_id].init_expr);
            }
            return 0u;
        case X3D_EXPR_UNARY:
            if (e->u.unary.op == X3D_UNARY_NEG && e->u.unary.arg) {
                const X3dIrExpr *a = e->u.unary.arg;
                if (a->kind == X3D_EXPR_LIT_FLOAT) return spv_const_f32(ctx, -a->u.fval);
                if (a->kind == X3D_EXPR_LIT_INT)   return spv_const_i32(ctx, (int32_t)(-(int64_t)a->u.ival));
                if (a->kind == X3D_EXPR_LIT_UINT)  return spv_const_u32(ctx, 0u - a->u.uval);
            } else if (e->u.unary.op == X3D_UNARY_NOT && e->u.unary.arg &&
                       e->u.unary.arg->kind == X3D_EXPR_LIT_BOOL) {
                return spv_const_bool(ctx, !e->u.unary.arg->u.bval);
            }
            return 0u;
        case X3D_EXPR_CONSTRUCT: {
            const X3dIrType *ty = &m->types[e->type];
            uint32_t spv_ty = spv_get_type(ctx, e->type, SPV_LAYOUT_NONE);
            uint32_t ac = e->u.construct.arg_count;
            if (ac == 0u) return spv_const_null(ctx, spv_ty);
            if (ty->kind == X3D_TYPE_VEC && ac == 1u &&
                m->types[e->u.construct.args[0]->type].kind != X3D_TYPE_VEC) {
                uint32_t c0 = spv_try_emit_const_expr(ctx, e->u.construct.args[0]);
                if (!c0) return 0u;
                uint32_t elems[4] = {c0, c0, c0, c0};
                return spv_const_composite(ctx, spv_ty, elems, ty->cols);
            }
            bool exact_constituents =
                (ty->kind == X3D_TYPE_VEC && ac == ty->cols) ||
                (ty->kind == X3D_TYPE_MAT && ac == ty->cols &&
                 m->types[e->u.construct.args[0]->type].kind == X3D_TYPE_VEC) ||
                (ty->kind == X3D_TYPE_ARRAY && ac == ty->array_len) ||
                (ty->kind == X3D_TYPE_STRUCT && ac == ty->field_count);
            if (!exact_constituents) return 0u;
            uint32_t *cids = (uint32_t *)x3d_arena_alloc(
                &ctx->arena, (size_t)ac * sizeof(uint32_t), _Alignof(uint32_t));
            for (uint32_t i = 0u; i < ac; ++i) {
                cids[i] = spv_try_emit_const_expr(ctx, e->u.construct.args[i]);
                if (!cids[i]) return 0u;
            }
            return spv_const_composite(ctx, spv_ty, cids, ac);
        }
        default:
            return 0u;
    }
}

static uint32_t spv_alloc_local_var(SpvCtx *ctx, uint32_t pointee_spv)
{
    uint32_t ptr_ty = spv_type_ptr(ctx, SPV_SC_FUNCTION, pointee_spv);
    uint32_t vid = spv_alloc_id(ctx);
    spv_op3(ctx->fn_vars_buf, SPV_OP_VARIABLE, ptr_ty, vid, SPV_SC_FUNCTION);
    return vid;
}

static void spv_start_block(SpvCtx *ctx, uint32_t label_id)
{
    spv_op1(ctx->fn_code_buf, SPV_OP_LABEL, label_id);
    ctx->cur_block_id = label_id;
}

static uint32_t spv_splat_scalar(SpvCtx *ctx, uint32_t scalar_id, uint32_t vec_spv_ty, uint32_t cols)
{
    uint32_t res = spv_alloc_id(ctx);
    uint32_t words[6];
    words[0] = vec_spv_ty;
    words[1] = res;
    for (uint32_t i = 0u; i < cols && i < 4u; ++i) words[2u + i] = scalar_id;
    spv_emit_op(ctx->fn_code_buf, SPV_OP_COMPOSITE_CONSTRUCT, words, 2u + cols);
    return res;
}

static uint32_t spv_zero_or_one_for_shape(SpvCtx *ctx, X3dIrTypeKind scalar_k, uint32_t cols, bool is_one)
{
    uint32_t s = 0u;
    uint32_t elem_spv = 0u;
    if (scalar_k == X3D_TYPE_BOOL) {
        s = spv_const_bool(ctx, is_one);
        elem_spv = spv_type_bool(ctx);
    } else if (scalar_k == X3D_TYPE_I32) {
        s = spv_const_i32(ctx, is_one ? 1 : 0);
        elem_spv = spv_type_int(ctx, true);
    } else if (scalar_k == X3D_TYPE_U32) {
        s = spv_const_u32(ctx, is_one ? 1u : 0u);
        elem_spv = spv_type_int(ctx, false);
    } else {
        s = spv_const_f32(ctx, is_one ? 1.0f : 0.0f);
        elem_spv = spv_type_f32(ctx);
    }
    if (cols <= 1u) return s;
    uint32_t vty = spv_type_vec(ctx, elem_spv, cols);
    uint32_t elems[4] = {s, s, s, s};
    return spv_const_composite(ctx, vty, elems, cols);
}

static uint32_t spv_convert_val(SpvCtx *ctx, uint32_t val_id, X3dTypeId src_tid, X3dTypeId dst_tid)
{
    const X3dIrModule *m = ctx->m;
    if (src_tid == dst_tid || src_tid >= m->type_count || dst_tid >= m->type_count) return val_id;

    uint32_t src_spv = spv_get_type(ctx, src_tid, SPV_LAYOUT_NONE);
    uint32_t dst_spv = spv_get_type(ctx, dst_tid, SPV_LAYOUT_NONE);
    if (src_spv == dst_spv) return val_id;

    const X3dIrType *sty = &m->types[src_tid];
    const X3dIrType *dty = &m->types[dst_tid];
    uint32_t cols = (dty->kind == X3D_TYPE_VEC) ? dty->cols : 1u;

    /* Splat scalar to vector if needed before converting */
    if (sty->kind != X3D_TYPE_VEC && dty->kind == X3D_TYPE_VEC) {
        uint32_t s_elem_spv = spv_get_type(ctx, src_tid, SPV_LAYOUT_NONE);
        uint32_t s_vec_spv = spv_type_vec(ctx, s_elem_spv, cols);
        val_id = spv_splat_scalar(ctx, val_id, s_vec_spv, cols);
    }

    X3dIrTypeKind sk = spv_scalar_kind(m, src_tid);
    X3dIrTypeKind dk = spv_scalar_kind(m, dst_tid);
    if (sk == dk) return val_id;

    uint32_t res = spv_alloc_id(ctx);
    if (dk == X3D_TYPE_BOOL) {
        uint32_t z = spv_zero_or_one_for_shape(ctx, sk, cols, false);
        uint32_t op = (sk == X3D_TYPE_F32) ? SPV_OP_F_UNORD_NOT_EQUAL : SPV_OP_I_NOT_EQUAL;
        spv_op4(ctx->fn_code_buf, op, dst_spv, res, val_id, z);
        return res;
    }
    if (sk == X3D_TYPE_BOOL) {
        uint32_t one = spv_zero_or_one_for_shape(ctx, dk, cols, true);
        uint32_t zero = spv_zero_or_one_for_shape(ctx, dk, cols, false);
        spv_op5(ctx->fn_code_buf, SPV_OP_SELECT, dst_spv, res, val_id, one, zero);
        return res;
    }
    if ((sk == X3D_TYPE_I32 && dk == X3D_TYPE_U32) || (sk == X3D_TYPE_U32 && dk == X3D_TYPE_I32)) {
        spv_op3(ctx->fn_code_buf, SPV_OP_BITCAST, dst_spv, res, val_id);
        return res;
    }
    if (sk == X3D_TYPE_I32 && dk == X3D_TYPE_F32) {
        spv_op3(ctx->fn_code_buf, SPV_OP_CONVERT_S_TO_F, dst_spv, res, val_id);
        return res;
    }
    if (sk == X3D_TYPE_U32 && dk == X3D_TYPE_F32) {
        spv_op3(ctx->fn_code_buf, SPV_OP_CONVERT_U_TO_F, dst_spv, res, val_id);
        return res;
    }
    if (sk == X3D_TYPE_F32 && dk == X3D_TYPE_I32) {
        spv_op3(ctx->fn_code_buf, SPV_OP_CONVERT_F_TO_S, dst_spv, res, val_id);
        return res;
    }
    if (sk == X3D_TYPE_F32 && dk == X3D_TYPE_U32) {
        spv_op3(ctx->fn_code_buf, SPV_OP_CONVERT_F_TO_U, dst_spv, res, val_id);
        return res;
    }
    return val_id;
}

static uint32_t spv_convert_layout_val(SpvCtx *ctx, uint32_t val_id, X3dTypeId tid,
                                       SpvLayout src_lay, SpvLayout dst_lay)
{
    if (src_lay == dst_lay || tid >= ctx->m->type_count) return val_id;
    uint32_t src_spv = spv_get_type(ctx, tid, src_lay);
    uint32_t dst_spv = spv_get_type(ctx, tid, dst_lay);
    if (src_spv == dst_spv) return val_id;

    const X3dIrType *ty = &ctx->m->types[tid];
    if (ty->kind == X3D_TYPE_BOOL || (ty->kind == X3D_TYPE_VEC && spv_scalar_kind(ctx->m, tid) == X3D_TYPE_BOOL)) {
        uint32_t cols = (ty->kind == X3D_TYPE_VEC) ? ty->cols : 1u;
        uint32_t z = spv_zero_or_one_for_shape(ctx, X3D_TYPE_U32, cols, false);
        uint32_t res = spv_alloc_id(ctx);
        if (dst_lay == SPV_LAYOUT_NONE) {
            spv_op4(ctx->fn_code_buf, SPV_OP_I_NOT_EQUAL, dst_spv, res, val_id, z);
        } else {
            uint32_t one = spv_zero_or_one_for_shape(ctx, X3D_TYPE_U32, cols, true);
            spv_op5(ctx->fn_code_buf, SPV_OP_SELECT, dst_spv, res, val_id, one, z);
        }
        return res;
    }
    if (ty->kind == X3D_TYPE_ARRAY) {
        uint32_t len = ty->array_len ? ty->array_len : 1u;
        uint32_t *elems = (uint32_t *)x3d_arena_alloc(&ctx->arena, (size_t)len * sizeof(uint32_t), _Alignof(uint32_t));
        uint32_t src_elem_spv = spv_get_type(ctx, ty->elem_type, src_lay);
        for (uint32_t i = 0u; i < len; ++i) {
            uint32_t ex = spv_alloc_id(ctx);
            spv_op4(ctx->fn_code_buf, SPV_OP_COMPOSITE_EXTRACT, src_elem_spv, ex, val_id, i);
            elems[i] = spv_convert_layout_val(ctx, ex, ty->elem_type, src_lay, dst_lay);
        }
        uint32_t res = spv_alloc_id(ctx);
        x3d_u32buf_push(ctx->fn_code_buf, ((len + 3u) << 16) | SPV_OP_COMPOSITE_CONSTRUCT);
        x3d_u32buf_push(ctx->fn_code_buf, dst_spv);
        x3d_u32buf_push(ctx->fn_code_buf, res);
        x3d_u32buf_push_n(ctx->fn_code_buf, elems, len);
        return res;
    }
    if (ty->kind == X3D_TYPE_STRUCT) {
        uint32_t fc = ty->field_count;
        uint32_t *fvals = (uint32_t *)x3d_arena_alloc(&ctx->arena, (size_t)fc * sizeof(uint32_t), _Alignof(uint32_t));
        for (uint32_t i = 0u; i < fc; ++i) {
            uint32_t ftid = ty->fields[i].type;
            uint32_t f_src_spv = spv_get_type(ctx, ftid, src_lay);
            uint32_t ex = spv_alloc_id(ctx);
            spv_op4(ctx->fn_code_buf, SPV_OP_COMPOSITE_EXTRACT, f_src_spv, ex, val_id, i);
            fvals[i] = spv_convert_layout_val(ctx, ex, ftid, src_lay, dst_lay);
        }
        uint32_t res = spv_alloc_id(ctx);
        x3d_u32buf_push(ctx->fn_code_buf, ((fc + 3u) << 16) | SPV_OP_COMPOSITE_CONSTRUCT);
        x3d_u32buf_push(ctx->fn_code_buf, dst_spv);
        x3d_u32buf_push(ctx->fn_code_buf, res);
        x3d_u32buf_push_n(ctx->fn_code_buf, fvals, fc);
        return res;
    }
    return val_id;
}

static uint32_t spv_emit_expr(SpvCtx *ctx, const X3dIrExpr *e);

static uint32_t spv_emit_clamped_index(SpvCtx *ctx, const X3dIrExpr *idx_expr, uint32_t clamp_len)
{
    uint32_t idx_id = spv_emit_expr(ctx, idx_expr);
    if (clamp_len == 0u || !idx_expr) return idx_id;

    uint32_t max_v = clamp_len - 1u;
    X3dIrTypeKind ik = spv_scalar_kind(ctx->m, idx_expr->type);
    uint32_t res = spv_alloc_id(ctx);
    if (ik == X3D_TYPE_U32) {
        uint32_t u32_ty = spv_type_int(ctx, false);
        uint32_t max_c = spv_const_u32(ctx, max_v);
        spv_op6(ctx->fn_code_buf, SPV_OP_EXT_INST, u32_ty, res, ctx->ext_glsl_id,
                GLSL450_UMIN, idx_id, max_c);
    } else {
        uint32_t i32_ty = spv_type_int(ctx, true);
        uint32_t z_c = spv_const_i32(ctx, 0);
        uint32_t max_c = spv_const_i32(ctx, (int32_t)max_v);
        uint32_t args[7] = {i32_ty, res, ctx->ext_glsl_id, GLSL450_SCLAMP, idx_id, z_c, max_c};
        spv_emit_op(ctx->fn_code_buf, SPV_OP_EXT_INST, args, 7u);
    }
    return res;
}

typedef struct {
    uint32_t  ptr_id;
    uint32_t  spv_sc;
    SpvLayout layout;
    X3dTypeId base_tid;
    X3dTypeId val_tid;
    bool      is_swizzle;
    uint8_t   comps[4];
    uint8_t   swiz_len;
} SpvLVal;

static bool spv_is_addressable_expr(const SpvCtx *ctx, const X3dIrExpr *e)
{
    while (e) {
        if (e->kind == X3D_EXPR_SWIZZLE) { e = e->u.swizzle.base; continue; }
        if (e->kind == X3D_EXPR_MEMBER)  { e = e->u.member.base; continue; }
        if (e->kind == X3D_EXPR_INDEX)   { e = e->u.index.base; continue; }
        if (e->kind == X3D_EXPR_CAST && ctx->m->types[e->type].kind == X3D_TYPE_PTR) {
            e = e->u.cast.arg;
            continue;
        }
        if (e->kind == X3D_EXPR_VAR && e->u.var_id < ctx->m->var_count) {
            SpvVarKind vk = ctx->var_info[e->u.var_id].kind;
            return vk == SPV_VK_PTR || vk == SPV_VK_DEFAULT_UNIF ||
                   vk == SPV_VK_WRAPPED_BLOCK || vk == SPV_VK_SAMPLE_MASK;
        }
        return false;
    }
    return false;
}

static bool spv_eval_lval(SpvCtx *ctx, const X3dIrExpr *e, SpvLVal *out_lv)
{
    memset(out_lv, 0, sizeof(*out_lv));
    if (!e) return false;
    out_lv->val_tid = e->type;

    const X3dIrExpr *cur = e;
    if (cur->kind == X3D_EXPR_SWIZZLE) {
        out_lv->is_swizzle = true;
        out_lv->swiz_len = cur->u.swizzle.len;
        for (uint8_t i = 0u; i < 4u; ++i) out_lv->comps[i] = cur->u.swizzle.comps[i];
        cur = cur->u.swizzle.base;
        while (cur && cur->kind == X3D_EXPR_SWIZZLE) {
            uint8_t composed[4] = {0, 0, 0, 0};
            for (uint8_t i = 0u; i < out_lv->swiz_len; ++i) {
                uint8_t c = out_lv->comps[i];
                composed[i] = (c < cur->u.swizzle.len) ? cur->u.swizzle.comps[c] : 0u;
            }
            memcpy(out_lv->comps, composed, sizeof(composed));
            cur = cur->u.swizzle.base;
        }
    }

    if (!cur) return false;
    out_lv->base_tid = cur->type;
    if (ctx->m->types[out_lv->base_tid].kind == X3D_TYPE_PTR) {
        out_lv->base_tid = ctx->m->types[out_lv->base_tid].elem_type;
    }

    const X3dIrExpr *steps[32];
    uint32_t step_count = 0u;
    while (cur && (cur->kind == X3D_EXPR_MEMBER || cur->kind == X3D_EXPR_INDEX ||
                   (cur->kind == X3D_EXPR_CAST && ctx->m->types[cur->type].kind == X3D_TYPE_PTR))) {
        if (cur->kind == X3D_EXPR_CAST) {
            cur = cur->u.cast.arg;
            continue;
        }
        if (step_count >= 30u) return false;
        steps[step_count++] = cur;
        cur = (cur->kind == X3D_EXPR_MEMBER) ? cur->u.member.base : cur->u.index.base;
    }

    if (!cur || cur->kind != X3D_EXPR_VAR || cur->u.var_id >= ctx->m->var_count) return false;
    SpvVarInfo *vi = &ctx->var_info[cur->u.var_id];
    if (vi->is_io_var && ctx->func_reachable[ctx->cur_func_idx]) {
        vi->io_used = true;
    }

    uint32_t idx_ids[34];
    uint32_t idx_count = 0u;
    uint32_t root_ptr = vi->id;
    out_lv->spv_sc = vi->spv_sc;
    out_lv->layout = vi->layout;

    if (vi->kind == SPV_VK_DEFAULT_UNIF) {
        root_ptr = ctx->def_ubo_var_id;
        idx_ids[idx_count++] = spv_const_u32(ctx, vi->aux_id);
    } else if (vi->kind == SPV_VK_WRAPPED_BLOCK || vi->kind == SPV_VK_SAMPLE_MASK) {
        idx_ids[idx_count++] = spv_const_u32(ctx, 0u);
    } else if (vi->kind != SPV_VK_PTR) {
        return false;
    }

    for (uint32_t s = step_count; s > 0u; --s) {
        const X3dIrExpr *st = steps[s - 1u];
        if (st->kind == X3D_EXPR_MEMBER) {
            idx_ids[idx_count++] = spv_const_u32(ctx, st->u.member.field_idx);
        } else {
            idx_ids[idx_count++] = spv_emit_clamped_index(ctx, st->u.index.index, st->u.index.clamp_len);
        }
    }

    if (idx_count == 0u) {
        out_lv->ptr_id = root_ptr;
    } else {
        uint32_t leaf_spv = spv_get_type(ctx, out_lv->base_tid, out_lv->layout);
        uint32_t leaf_ptr_ty = spv_type_ptr(ctx, out_lv->spv_sc, leaf_spv);
        uint32_t ac_id = spv_alloc_id(ctx);
        x3d_u32buf_push(ctx->fn_code_buf, ((idx_count + 4u) << 16) | SPV_OP_ACCESS_CHAIN);
        x3d_u32buf_push(ctx->fn_code_buf, leaf_ptr_ty);
        x3d_u32buf_push(ctx->fn_code_buf, ac_id);
        x3d_u32buf_push(ctx->fn_code_buf, root_ptr);
        x3d_u32buf_push_n(ctx->fn_code_buf, idx_ids, idx_count);
        out_lv->ptr_id = ac_id;
    }
    return true;
}

static uint32_t spv_lval_load(SpvCtx *ctx, const SpvLVal *lv)
{
    uint32_t mem_spv = spv_get_type(ctx, lv->base_tid, lv->layout);
    uint32_t raw_id = spv_alloc_id(ctx);
    spv_op3(ctx->fn_code_buf, SPV_OP_LOAD, mem_spv, raw_id, lv->ptr_id);
    uint32_t base_val = spv_convert_layout_val(ctx, raw_id, lv->base_tid, lv->layout, SPV_LAYOUT_NONE);

    if (!lv->is_swizzle) return base_val;

    uint32_t res_spv = spv_get_type(ctx, lv->val_tid, SPV_LAYOUT_NONE);
    uint32_t res_id = spv_alloc_id(ctx);
    if (lv->swiz_len == 1u) {
        spv_op4(ctx->fn_code_buf, SPV_OP_COMPOSITE_EXTRACT, res_spv, res_id, base_val, lv->comps[0]);
    } else {
        uint32_t words[8] = {res_spv, res_id, base_val, base_val, 0, 0, 0, 0};
        for (uint8_t i = 0u; i < lv->swiz_len; ++i) words[4u + i] = lv->comps[i];
        spv_emit_op(ctx->fn_code_buf, SPV_OP_VECTOR_SHUFFLE, words, 4u + lv->swiz_len);
    }
    return res_id;
}

static void spv_lval_store(SpvCtx *ctx, const SpvLVal *lv, uint32_t val_id)
{
    if (!lv->is_swizzle) {
        uint32_t mem_val = spv_convert_layout_val(ctx, val_id, lv->base_tid, SPV_LAYOUT_NONE, lv->layout);
        spv_op2(ctx->fn_code_buf, SPV_OP_STORE, lv->ptr_id, mem_val);
        return;
    }

    uint32_t mem_spv = spv_get_type(ctx, lv->base_tid, lv->layout);
    uint32_t raw_cur = spv_alloc_id(ctx);
    spv_op3(ctx->fn_code_buf, SPV_OP_LOAD, mem_spv, raw_cur, lv->ptr_id);
    uint32_t cur_vec = spv_convert_layout_val(ctx, raw_cur, lv->base_tid, lv->layout, SPV_LAYOUT_NONE);

    uint32_t vec_spv = spv_get_type(ctx, lv->base_tid, SPV_LAYOUT_NONE);
    uint32_t vec_cols = ctx->m->types[lv->base_tid].cols;
    uint32_t upd_vec = spv_alloc_id(ctx);

    if (lv->swiz_len == 1u) {
        spv_op5(ctx->fn_code_buf, SPV_OP_COMPOSITE_INSERT, vec_spv, upd_vec, val_id, cur_vec, lv->comps[0]);
    } else {
        uint32_t words[8] = {vec_spv, upd_vec, cur_vec, val_id, 0u, 1u, 2u, 3u};
        for (uint8_t i = 0u; i < lv->swiz_len; ++i) {
            if (lv->comps[i] < vec_cols) {
                words[4u + lv->comps[i]] = vec_cols + i;
            }
        }
        spv_emit_op(ctx->fn_code_buf, SPV_OP_VECTOR_SHUFFLE, words, 4u + vec_cols);
    }

    uint32_t mem_upd = spv_convert_layout_val(ctx, upd_vec, lv->base_tid, SPV_LAYOUT_NONE, lv->layout);
    spv_op2(ctx->fn_code_buf, SPV_OP_STORE, lv->ptr_id, mem_upd);
}

static uint32_t spv_emit_composite_eq(SpvCtx *ctx, uint32_t lhs_id, uint32_t rhs_id,
                                      X3dTypeId operand_tid, bool is_not_equal)
{
    const X3dIrModule *m = ctx->m;
    const X3dIrType *oty = &m->types[operand_tid];
    uint32_t bool_spv = spv_type_bool(ctx);

    if (oty->kind == X3D_TYPE_VEC) {
        uint32_t bvec_spv = spv_type_vec(ctx, bool_spv, oty->cols);
        X3dIrTypeKind sk = spv_scalar_kind(m, operand_tid);
        uint32_t cmp_op = is_not_equal
            ? (sk == X3D_TYPE_F32 ? SPV_OP_F_UNORD_NOT_EQUAL :
               (sk == X3D_TYPE_BOOL ? SPV_OP_LOGICAL_NOT_EQUAL : SPV_OP_I_NOT_EQUAL))
            : (sk == X3D_TYPE_F32 ? SPV_OP_F_ORD_EQUAL :
               (sk == X3D_TYPE_BOOL ? SPV_OP_LOGICAL_EQUAL : SPV_OP_I_EQUAL));
        uint32_t bvec_id = spv_alloc_id(ctx);
        spv_op4(ctx->fn_code_buf, cmp_op, bvec_spv, bvec_id, lhs_id, rhs_id);
        uint32_t red_id = spv_alloc_id(ctx);
        spv_op3(ctx->fn_code_buf, is_not_equal ? SPV_OP_ANY : SPV_OP_ALL, bool_spv, red_id, bvec_id);
        return red_id;
    }

    uint32_t count = 0u;
    if (oty->kind == X3D_TYPE_MAT) count = oty->cols;
    else if (oty->kind == X3D_TYPE_ARRAY) count = oty->array_len;
    else if (oty->kind == X3D_TYPE_STRUCT) count = oty->field_count;
    if (count == 0u) return spv_const_bool(ctx, !is_not_equal);

    uint32_t acc = 0u;
    for (uint32_t i = 0u; i < count; ++i) {
        X3dTypeId sub_tid = m->t_f32;
        uint32_t sub_spv = 0u;
        if (oty->kind == X3D_TYPE_MAT) {
            /* Synthesize column vector comparison */
            uint32_t f32_spv = spv_type_f32(ctx);
            sub_spv = spv_type_vec(ctx, f32_spv, oty->rows);
            uint32_t bvec_spv = spv_type_vec(ctx, bool_spv, oty->rows);
            uint32_t lc = spv_alloc_id(ctx);
            uint32_t rc = spv_alloc_id(ctx);
            spv_op4(ctx->fn_code_buf, SPV_OP_COMPOSITE_EXTRACT, sub_spv, lc, lhs_id, i);
            spv_op4(ctx->fn_code_buf, SPV_OP_COMPOSITE_EXTRACT, sub_spv, rc, rhs_id, i);
            uint32_t bv = spv_alloc_id(ctx);
            spv_op4(ctx->fn_code_buf, is_not_equal ? SPV_OP_F_UNORD_NOT_EQUAL : SPV_OP_F_ORD_EQUAL,
                    bvec_spv, bv, lc, rc);
            uint32_t part = spv_alloc_id(ctx);
            spv_op3(ctx->fn_code_buf, is_not_equal ? SPV_OP_ANY : SPV_OP_ALL, bool_spv, part, bv);
            if (acc == 0u) acc = part;
            else {
                uint32_t next_acc = spv_alloc_id(ctx);
                spv_op4(ctx->fn_code_buf, is_not_equal ? SPV_OP_LOGICAL_OR : SPV_OP_LOGICAL_AND,
                        bool_spv, next_acc, acc, part);
                acc = next_acc;
            }
            continue;
        }
        sub_tid = (oty->kind == X3D_TYPE_ARRAY) ? oty->elem_type : oty->fields[i].type;
        sub_spv = spv_get_type(ctx, sub_tid, SPV_LAYOUT_NONE);
        uint32_t le = spv_alloc_id(ctx);
        uint32_t re = spv_alloc_id(ctx);
        spv_op4(ctx->fn_code_buf, SPV_OP_COMPOSITE_EXTRACT, sub_spv, le, lhs_id, i);
        spv_op4(ctx->fn_code_buf, SPV_OP_COMPOSITE_EXTRACT, sub_spv, re, rhs_id, i);

        uint32_t part = 0u;
        const X3dIrType *sty = &m->types[sub_tid];
        if (sty->kind == X3D_TYPE_VEC || sty->kind == X3D_TYPE_MAT ||
            sty->kind == X3D_TYPE_ARRAY || sty->kind == X3D_TYPE_STRUCT) {
            part = spv_emit_composite_eq(ctx, le, re, sub_tid, is_not_equal);
        } else {
            X3dIrTypeKind sk = spv_scalar_kind(m, sub_tid);
            uint32_t cop = is_not_equal
                ? (sk == X3D_TYPE_F32 ? SPV_OP_F_UNORD_NOT_EQUAL :
                   (sk == X3D_TYPE_BOOL ? SPV_OP_LOGICAL_NOT_EQUAL : SPV_OP_I_NOT_EQUAL))
                : (sk == X3D_TYPE_F32 ? SPV_OP_F_ORD_EQUAL :
                   (sk == X3D_TYPE_BOOL ? SPV_OP_LOGICAL_EQUAL : SPV_OP_I_EQUAL));
            part = spv_alloc_id(ctx);
            spv_op4(ctx->fn_code_buf, cop, bool_spv, part, le, re);
        }
        if (acc == 0u) acc = part;
        else {
            uint32_t next_acc = spv_alloc_id(ctx);
            spv_op4(ctx->fn_code_buf, is_not_equal ? SPV_OP_LOGICAL_OR : SPV_OP_LOGICAL_AND,
                    bool_spv, next_acc, acc, part);
            acc = next_acc;
        }
    }
    return acc;
}

static uint32_t spv_emit_binary_vals(SpvCtx *ctx, X3dBinaryOp op, X3dTypeId res_tid,
                                     uint32_t lhs_id, X3dTypeId lhs_tid,
                                     uint32_t rhs_id, X3dTypeId rhs_tid)
{
    const X3dIrModule *m = ctx->m;
    const X3dIrType *lty = &m->types[lhs_tid];
    const X3dIrType *rty = &m->types[rhs_tid];
    const X3dIrType *oty = &m->types[res_tid];
    uint32_t res_spv = spv_get_type(ctx, res_tid, SPV_LAYOUT_NONE);

    /* Matrix multiplication & vector-matrix / scalar-matrix / scalar-floatvec products */
    if (op == X3D_BIN_MUL) {
        uint32_t res = spv_alloc_id(ctx);
        if (lty->kind == X3D_TYPE_MAT && rty->kind == X3D_TYPE_MAT) {
            spv_op4(ctx->fn_code_buf, SPV_OP_MAT_TIMES_MAT, res_spv, res, lhs_id, rhs_id);
            return res;
        }
        if (lty->kind == X3D_TYPE_MAT && rty->kind == X3D_TYPE_VEC) {
            spv_op4(ctx->fn_code_buf, SPV_OP_MAT_TIMES_VEC, res_spv, res, lhs_id, rhs_id);
            return res;
        }
        if (lty->kind == X3D_TYPE_VEC && rty->kind == X3D_TYPE_MAT) {
            spv_op4(ctx->fn_code_buf, SPV_OP_VEC_TIMES_MAT, res_spv, res, lhs_id, rhs_id);
            return res;
        }
        if (lty->kind == X3D_TYPE_MAT && rty->kind != X3D_TYPE_VEC) {
            spv_op4(ctx->fn_code_buf, SPV_OP_MAT_TIMES_SCALAR, res_spv, res, lhs_id, rhs_id);
            return res;
        }
        if (lty->kind != X3D_TYPE_VEC && rty->kind == X3D_TYPE_MAT) {
            spv_op4(ctx->fn_code_buf, SPV_OP_MAT_TIMES_SCALAR, res_spv, res, rhs_id, lhs_id);
            return res;
        }
        if (lty->kind == X3D_TYPE_VEC && rty->kind != X3D_TYPE_VEC && spv_scalar_kind(m, res_tid) == X3D_TYPE_F32) {
            spv_op4(ctx->fn_code_buf, SPV_OP_VEC_TIMES_SCALAR, res_spv, res, lhs_id, rhs_id);
            return res;
        }
        if (lty->kind != X3D_TYPE_VEC && rty->kind == X3D_TYPE_VEC && spv_scalar_kind(m, res_tid) == X3D_TYPE_F32) {
            spv_op4(ctx->fn_code_buf, SPV_OP_VEC_TIMES_SCALAR, res_spv, res, rhs_id, lhs_id);
            return res;
        }
    }

    /* Component-wise matrix +, -, / */
    if (oty->kind == X3D_TYPE_MAT && (op == X3D_BIN_ADD || op == X3D_BIN_SUB || op == X3D_BIN_DIV)) {
        uint32_t f32_spv = spv_type_f32(ctx);
        uint32_t col_spv = spv_type_vec(ctx, f32_spv, oty->rows);
        uint32_t spv_op = (op == X3D_BIN_ADD) ? SPV_OP_F_ADD :
                          ((op == X3D_BIN_SUB) ? SPV_OP_F_SUB : SPV_OP_F_DIV);
        uint32_t cols[4] = {0, 0, 0, 0};
        uint32_t l_splat = (lty->kind != X3D_TYPE_MAT) ? spv_splat_scalar(ctx, lhs_id, col_spv, oty->rows) : 0u;
        uint32_t r_splat = (rty->kind != X3D_TYPE_MAT) ? spv_splat_scalar(ctx, rhs_id, col_spv, oty->rows) : 0u;
        for (uint32_t c = 0u; c < oty->cols; ++c) {
            uint32_t lc = l_splat;
            if (!lc) {
                lc = spv_alloc_id(ctx);
                spv_op4(ctx->fn_code_buf, SPV_OP_COMPOSITE_EXTRACT, col_spv, lc, lhs_id, c);
            }
            uint32_t rc = r_splat;
            if (!rc) {
                rc = spv_alloc_id(ctx);
                spv_op4(ctx->fn_code_buf, SPV_OP_COMPOSITE_EXTRACT, col_spv, rc, rhs_id, c);
            }
            cols[c] = spv_alloc_id(ctx);
            spv_op4(ctx->fn_code_buf, spv_op, col_spv, cols[c], lc, rc);
        }
        uint32_t res = spv_alloc_id(ctx);
        uint32_t words[6] = {res_spv, res, cols[0], cols[1], cols[2], cols[3]};
        spv_emit_op(ctx->fn_code_buf, SPV_OP_COMPOSITE_CONSTRUCT, words, 2u + oty->cols);
        return res;
    }

    /* GLSL composite == / != reducing to scalar bool */
    if ((op == X3D_BIN_EQ || op == X3D_BIN_NE) && oty->kind == X3D_TYPE_BOOL &&
        (lty->kind == X3D_TYPE_VEC || lty->kind == X3D_TYPE_MAT ||
         lty->kind == X3D_TYPE_ARRAY || lty->kind == X3D_TYPE_STRUCT)) {
        return spv_emit_composite_eq(ctx, lhs_id, rhs_id, lhs_tid, op == X3D_BIN_NE);
    }

    /* Promote mismatched numeric scalar kinds (e.g. GLSL float + int) & broadcast scalar to vector */
    X3dIrTypeKind sk_l = spv_scalar_kind(m, lhs_tid);
    X3dIrTypeKind sk_r = spv_scalar_kind(m, rhs_tid);
    X3dIrTypeKind sk = sk_l;
    if (op != X3D_BIN_SHL && op != X3D_BIN_SHR && sk_l != sk_r) {
        if (sk_l == X3D_TYPE_F32 || sk_r == X3D_TYPE_F32) sk = X3D_TYPE_F32;
        else if (sk_l == X3D_TYPE_U32 || sk_r == X3D_TYPE_U32) sk = X3D_TYPE_U32;
    }
    if (lty->kind == X3D_TYPE_VEC && rty->kind != X3D_TYPE_VEC) {
        rhs_id = spv_convert_val(ctx, rhs_id, rhs_tid, lhs_tid);
    } else if (lty->kind != X3D_TYPE_VEC && rty->kind == X3D_TYPE_VEC) {
        X3dTypeId target_v_tid = (op == X3D_BIN_SHL || op == X3D_BIN_SHR) ? res_tid : rhs_tid;
        lhs_id = spv_convert_val(ctx, lhs_id, lhs_tid, target_v_tid);
    } else if (op != X3D_BIN_SHL && op != X3D_BIN_SHR && sk_l != sk_r) {
        if (sk_l != sk) lhs_id = spv_convert_val(ctx, lhs_id, lhs_tid, rhs_tid);
        if (sk_r != sk) rhs_id = spv_convert_val(ctx, rhs_id, rhs_tid, lhs_tid);
    }

    uint32_t spv_op = SPV_OP_F_ADD;
    switch (op) {
        case X3D_BIN_ADD: spv_op = (sk == X3D_TYPE_F32) ? SPV_OP_F_ADD : SPV_OP_I_ADD; break;
        case X3D_BIN_SUB: spv_op = (sk == X3D_TYPE_F32) ? SPV_OP_F_SUB : SPV_OP_I_SUB; break;
        case X3D_BIN_MUL: spv_op = (sk == X3D_TYPE_F32) ? SPV_OP_F_MUL : SPV_OP_I_MUL; break;
        case X3D_BIN_DIV:
            spv_op = (sk == X3D_TYPE_F32) ? SPV_OP_F_DIV :
                     ((sk == X3D_TYPE_I32) ? SPV_OP_S_DIV : SPV_OP_U_DIV);
            break;
        case X3D_BIN_MOD:
            spv_op = (sk == X3D_TYPE_F32) ? SPV_OP_F_REM :
                     ((sk == X3D_TYPE_I32) ? SPV_OP_S_REM : SPV_OP_U_MOD);
            break;
        case X3D_BIN_BIT_AND:
            spv_op = (sk == X3D_TYPE_BOOL) ? SPV_OP_LOGICAL_AND : SPV_OP_BITWISE_AND;
            break;
        case X3D_BIN_BIT_OR:
            spv_op = (sk == X3D_TYPE_BOOL) ? SPV_OP_LOGICAL_OR : SPV_OP_BITWISE_OR;
            break;
        case X3D_BIN_BIT_XOR:
            spv_op = (sk == X3D_TYPE_BOOL) ? SPV_OP_LOGICAL_NOT_EQUAL : SPV_OP_BITWISE_XOR;
            break;
        case X3D_BIN_SHL:
            spv_op = SPV_OP_SHIFT_LEFT_LOGICAL;
            break;
        case X3D_BIN_SHR:
            spv_op = (sk == X3D_TYPE_I32) ? SPV_OP_SHIFT_RIGHT_ARITH : SPV_OP_SHIFT_RIGHT_LOGICAL;
            break;
        case X3D_BIN_EQ:
            spv_op = (sk == X3D_TYPE_F32) ? SPV_OP_F_ORD_EQUAL :
                     ((sk == X3D_TYPE_BOOL) ? SPV_OP_LOGICAL_EQUAL : SPV_OP_I_EQUAL);
            break;
        case X3D_BIN_NE:
            spv_op = (sk == X3D_TYPE_F32) ? SPV_OP_F_UNORD_NOT_EQUAL :
                     ((sk == X3D_TYPE_BOOL) ? SPV_OP_LOGICAL_NOT_EQUAL : SPV_OP_I_NOT_EQUAL);
            break;
        case X3D_BIN_LT:
            spv_op = (sk == X3D_TYPE_F32) ? SPV_OP_F_ORD_LESS_THAN :
                     ((sk == X3D_TYPE_I32) ? SPV_OP_S_LESS_THAN : SPV_OP_U_LESS_THAN);
            break;
        case X3D_BIN_LE:
            spv_op = (sk == X3D_TYPE_F32) ? SPV_OP_F_ORD_LESS_THAN_EQUAL :
                     ((sk == X3D_TYPE_I32) ? SPV_OP_S_LESS_THAN_EQUAL : SPV_OP_U_LESS_THAN_EQUAL);
            break;
        case X3D_BIN_GT:
            spv_op = (sk == X3D_TYPE_F32) ? SPV_OP_F_ORD_GREATER_THAN :
                     ((sk == X3D_TYPE_I32) ? SPV_OP_S_GREATER_THAN : SPV_OP_U_GREATER_THAN);
            break;
        case X3D_BIN_GE:
            spv_op = (sk == X3D_TYPE_F32) ? SPV_OP_F_ORD_GREATER_EQUAL :
                     ((sk == X3D_TYPE_I32) ? SPV_OP_S_GREATER_THAN_EQUAL : SPV_OP_U_GREATER_THAN_EQUAL);
            break;
        case X3D_BIN_LOGICAL_AND:
            spv_op = SPV_OP_LOGICAL_AND;
            break;
        case X3D_BIN_LOGICAL_OR:
            spv_op = SPV_OP_LOGICAL_OR;
            break;
        case X3D_BIN_LOGICAL_XOR:
            spv_op = SPV_OP_LOGICAL_NOT_EQUAL;
            break;
        case X3D_BIN_SEQ:
            return rhs_id;
    }

    uint32_t res = spv_alloc_id(ctx);
    spv_op4(ctx->fn_code_buf, spv_op, res_spv, res, lhs_id, rhs_id);
    return res;
}

static X3dTypeId spv_prim_ir_type(const X3dIrModule *m, X3dIrTypeKind sk)
{
    if (sk == X3D_TYPE_BOOL) return m->t_bool;
    if (sk == X3D_TYPE_I32)  return m->t_i32;
    if (sk == X3D_TYPE_U32)  return m->t_u32;
    return m->t_f32;
}

static void spv_flatten_arg_scalars(SpvCtx *ctx, uint32_t val_id, X3dTypeId src_tid, X3dTypeId dst_scalar_tid,
                                    uint32_t *out_scalars, uint32_t *io_count, uint32_t max_count)
{
    const X3dIrModule *m = ctx->m;
    const X3dIrType *sty = &m->types[src_tid];
    X3dTypeId src_scalar_tid = spv_prim_ir_type(m, spv_scalar_kind(m, src_tid));

    if (sty->kind == X3D_TYPE_VEC) {
        uint32_t elem_spv = spv_get_type(ctx, src_scalar_tid, SPV_LAYOUT_NONE);
        for (uint32_t i = 0u; i < sty->cols && *io_count < max_count; ++i) {
            uint32_t ex = spv_alloc_id(ctx);
            spv_op4(ctx->fn_code_buf, SPV_OP_COMPOSITE_EXTRACT, elem_spv, ex, val_id, i);
            out_scalars[(*io_count)++] = spv_convert_val(ctx, ex, src_scalar_tid, dst_scalar_tid);
        }
    } else if (sty->kind == X3D_TYPE_MAT) {
        uint32_t f32_spv = spv_type_f32(ctx);
        for (uint32_t c = 0u; c < sty->cols && *io_count < max_count; ++c) {
            for (uint32_t r = 0u; r < sty->rows && *io_count < max_count; ++r) {
                uint32_t ex = spv_alloc_id(ctx);
                spv_op5(ctx->fn_code_buf, SPV_OP_COMPOSITE_EXTRACT, f32_spv, ex, val_id, c, r);
                out_scalars[(*io_count)++] = spv_convert_val(ctx, ex, m->t_f32, dst_scalar_tid);
            }
        }
    } else if (*io_count < max_count) {
        out_scalars[(*io_count)++] = spv_convert_val(ctx, val_id, src_scalar_tid, dst_scalar_tid);
    }
}

static uint32_t spv_emit_construct(SpvCtx *ctx, const X3dIrExpr *e)
{
    const X3dIrModule *m = ctx->m;
    const X3dIrType *ty = &m->types[e->type];
    uint32_t res_spv = spv_get_type(ctx, e->type, SPV_LAYOUT_NONE);
    uint32_t ac = e->u.construct.arg_count;

    if (ac == 0u) {
        return spv_zero_const_for_ir_type(ctx, e->type);
    }

    uint32_t arg_vals[16];
    uint32_t *av = arg_vals;
    if (ac > 16u) {
        av = (uint32_t *)x3d_arena_alloc(&ctx->arena, (size_t)ac * sizeof(uint32_t), _Alignof(uint32_t));
    }
    for (uint32_t i = 0u; i < ac; ++i) {
        av[i] = spv_emit_expr(ctx, e->u.construct.args[i]);
    }

    /* Scalar constructor */
    if (ty->kind == X3D_TYPE_BOOL || ty->kind == X3D_TYPE_I32 ||
        ty->kind == X3D_TYPE_U32  || ty->kind == X3D_TYPE_F32 || ty->kind == X3D_TYPE_F16) {
        uint32_t sc = 0u;
        uint32_t cnt = 0u;
        spv_flatten_arg_scalars(ctx, av[0], e->u.construct.args[0]->type, e->type, &sc, &cnt, 1u);
        return sc;
    }

    /* Vector constructor */
    if (ty->kind == X3D_TYPE_VEC) {
        X3dTypeId elem_tid = spv_prim_ir_type(m, spv_scalar_kind(m, e->type));
        const X3dIrType *a0_ty = &m->types[e->u.construct.args[0]->type];
        if (ac == 1u && a0_ty->kind != X3D_TYPE_VEC && a0_ty->kind != X3D_TYPE_MAT) {
            uint32_t s = spv_convert_val(ctx, av[0], e->u.construct.args[0]->type, elem_tid);
            return spv_splat_scalar(ctx, s, res_spv, ty->cols);
        }
        if (ac == 1u && a0_ty->kind == X3D_TYPE_VEC && a0_ty->cols == ty->cols) {
            return spv_convert_val(ctx, av[0], e->u.construct.args[0]->type, e->type);
        }
        uint32_t comps[4] = {0, 0, 0, 0};
        uint32_t cnt = 0u;
        for (uint32_t i = 0u; i < ac && cnt < ty->cols; ++i) {
            spv_flatten_arg_scalars(ctx, av[i], e->u.construct.args[i]->type, elem_tid, comps, &cnt, ty->cols);
        }
        while (cnt < ty->cols) {
            comps[cnt++] = spv_zero_const_for_ir_type(ctx, elem_tid);
        }
        uint32_t res = spv_alloc_id(ctx);
        uint32_t words[6] = {res_spv, res, comps[0], comps[1], comps[2], comps[3]};
        spv_emit_op(ctx->fn_code_buf, SPV_OP_COMPOSITE_CONSTRUCT, words, 2u + ty->cols);
        return res;
    }

    /* Matrix constructor */
    if (ty->kind == X3D_TYPE_MAT) {
        uint32_t f32_spv = spv_type_f32(ctx);
        uint32_t col_spv = spv_type_vec(ctx, f32_spv, ty->rows);
        const X3dIrType *a0_ty = &m->types[e->u.construct.args[0]->type];
        uint32_t zero_f = spv_const_f32(ctx, 0.0f);
        uint32_t one_f  = spv_const_f32(ctx, 1.0f);

        /* 1. Diagonal matrix from single scalar: matCxR(s) */
        if (ac == 1u && a0_ty->kind != X3D_TYPE_VEC && a0_ty->kind != X3D_TYPE_MAT) {
            uint32_t diag = spv_convert_val(ctx, av[0], e->u.construct.args[0]->type, m->t_f32);
            uint32_t cols[4] = {0, 0, 0, 0};
            for (uint32_t c = 0u; c < ty->cols; ++c) {
                uint32_t cw[6] = {col_spv, spv_alloc_id(ctx), zero_f, zero_f, zero_f, zero_f};
                if (c < ty->rows) cw[2u + c] = diag;
                spv_emit_op(ctx->fn_code_buf, SPV_OP_COMPOSITE_CONSTRUCT, cw, 2u + ty->rows);
                cols[c] = cw[1];
            }
            uint32_t res = spv_alloc_id(ctx);
            uint32_t mw[6] = {res_spv, res, cols[0], cols[1], cols[2], cols[3]};
            spv_emit_op(ctx->fn_code_buf, SPV_OP_COMPOSITE_CONSTRUCT, mw, 2u + ty->cols);
            return res;
        }
        /* 2. Matrix from matrix: matCxR(matSxT) */
        if (ac == 1u && a0_ty->kind == X3D_TYPE_MAT) {
            uint32_t cols[4] = {0, 0, 0, 0};
            for (uint32_t c = 0u; c < ty->cols; ++c) {
                uint32_t cw[6] = {col_spv, spv_alloc_id(ctx), zero_f, zero_f, zero_f, zero_f};
                for (uint32_t r = 0u; r < ty->rows; ++r) {
                    if (c < a0_ty->cols && r < a0_ty->rows) {
                        uint32_t ex = spv_alloc_id(ctx);
                        spv_op5(ctx->fn_code_buf, SPV_OP_COMPOSITE_EXTRACT, f32_spv, ex, av[0], c, r);
                        cw[2u + r] = ex;
                    } else {
                        cw[2u + r] = (c == r) ? one_f : zero_f;
                    }
                }
                spv_emit_op(ctx->fn_code_buf, SPV_OP_COMPOSITE_CONSTRUCT, cw, 2u + ty->rows);
                cols[c] = cw[1];
            }
            uint32_t res = spv_alloc_id(ctx);
            uint32_t mw[6] = {res_spv, res, cols[0], cols[1], cols[2], cols[3]};
            spv_emit_op(ctx->fn_code_buf, SPV_OP_COMPOSITE_CONSTRUCT, mw, 2u + ty->cols);
            return res;
        }
        /* 3. Matrix from exact C column vectors */
        bool all_col_vecs = (ac == ty->cols);
        for (uint32_t i = 0u; all_col_vecs && i < ac; ++i) {
            const X3dIrType *ity = &m->types[e->u.construct.args[i]->type];
            if (ity->kind != X3D_TYPE_VEC || ity->cols != ty->rows) all_col_vecs = false;
        }
        if (all_col_vecs) {
            uint32_t res = spv_alloc_id(ctx);
            uint32_t mw[6] = {res_spv, res, 0, 0, 0, 0};
            for (uint32_t c = 0u; c < ty->cols; ++c) mw[2u + c] = av[c];
            spv_emit_op(ctx->fn_code_buf, SPV_OP_COMPOSITE_CONSTRUCT, mw, 2u + ty->cols);
            return res;
        }
        /* 4. Matrix from flattened scalars / mixed vectors */
        uint32_t need = (uint32_t)ty->cols * (uint32_t)ty->rows;
        uint32_t sc[16];
        uint32_t cnt = 0u;
        for (uint32_t i = 0u; i < ac && cnt < need; ++i) {
            spv_flatten_arg_scalars(ctx, av[i], e->u.construct.args[i]->type, m->t_f32, sc, &cnt, need);
        }
        while (cnt < need) sc[cnt++] = zero_f;
        uint32_t cols[4] = {0, 0, 0, 0};
        for (uint32_t c = 0u; c < ty->cols; ++c) {
            uint32_t cw[6] = {col_spv, spv_alloc_id(ctx), 0, 0, 0, 0};
            for (uint32_t r = 0u; r < ty->rows; ++r) cw[2u + r] = sc[c * ty->rows + r];
            spv_emit_op(ctx->fn_code_buf, SPV_OP_COMPOSITE_CONSTRUCT, cw, 2u + ty->rows);
            cols[c] = cw[1];
        }
        uint32_t res = spv_alloc_id(ctx);
        uint32_t mw[6] = {res_spv, res, cols[0], cols[1], cols[2], cols[3]};
        spv_emit_op(ctx->fn_code_buf, SPV_OP_COMPOSITE_CONSTRUCT, mw, 2u + ty->cols);
        return res;
    }

    /* Array or Struct constructor */
    if (ty->kind == X3D_TYPE_ARRAY) {
        for (uint32_t i = 0u; i < ac; ++i) {
            av[i] = spv_convert_val(ctx, av[i], e->u.construct.args[i]->type, ty->elem_type);
        }
    } else if (ty->kind == X3D_TYPE_STRUCT) {
        for (uint32_t i = 0u; i < ac && i < ty->field_count; ++i) {
            av[i] = spv_convert_val(ctx, av[i], e->u.construct.args[i]->type, ty->fields[i].type);
        }
    }
    uint32_t res = spv_alloc_id(ctx);
    x3d_u32buf_push(ctx->fn_code_buf, ((ac + 3u) << 16) | SPV_OP_COMPOSITE_CONSTRUCT);
    x3d_u32buf_push(ctx->fn_code_buf, res_spv);
    x3d_u32buf_push(ctx->fn_code_buf, res);
    x3d_u32buf_push_n(ctx->fn_code_buf, av, ac);
    return res;
}

static uint32_t spv_ext_inst1(SpvCtx *ctx, uint32_t res_spv, uint32_t glsl_op, uint32_t a0)
{
    uint32_t res = spv_alloc_id(ctx);
    spv_op5(ctx->fn_code_buf, SPV_OP_EXT_INST, res_spv, res, ctx->ext_glsl_id, glsl_op, a0);
    return res;
}

static uint32_t spv_ext_inst2(SpvCtx *ctx, uint32_t res_spv, uint32_t glsl_op, uint32_t a0, uint32_t a1)
{
    uint32_t res = spv_alloc_id(ctx);
    spv_op6(ctx->fn_code_buf, SPV_OP_EXT_INST, res_spv, res, ctx->ext_glsl_id, glsl_op, a0, a1);
    return res;
}

static uint32_t spv_ext_inst3(SpvCtx *ctx, uint32_t res_spv, uint32_t glsl_op,
                              uint32_t a0, uint32_t a1, uint32_t a2)
{
    uint32_t res = spv_alloc_id(ctx);
    uint32_t args[7] = {res_spv, res, ctx->ext_glsl_id, glsl_op, a0, a1, a2};
    spv_emit_op(ctx->fn_code_buf, SPV_OP_EXT_INST, args, 7u);
    return res;
}

static uint32_t spv_match_vec_arg(SpvCtx *ctx, const X3dIrExpr *arg_e, X3dTypeId target_tid)
{
    uint32_t v = spv_emit_expr(ctx, arg_e);
    return spv_convert_val(ctx, v, arg_e->type, target_tid);
}

static uint32_t spv_prepare_sampled_image(SpvCtx *ctx, X3dIrExpr **args, uint32_t argc,
                                          uint32_t *out_next_arg, const X3dIrType **out_tex_ty)
{
    const X3dIrModule *m = ctx->m;
    const X3dIrType *t0 = &m->types[args[0]->type];
    if (t0->kind == X3D_TYPE_TEXTURE && argc >= 2u && m->types[args[1]->type].kind == X3D_TYPE_SAMPLER) {
        uint32_t img_id = spv_emit_expr(ctx, args[0]);
        uint32_t smp_id = spv_emit_expr(ctx, args[1]);
        uint32_t img_spv = spv_get_type(ctx, args[0]->type, SPV_LAYOUT_NONE);
        uint32_t si_spv = spv_type_sampled_image(ctx, img_spv);
        uint32_t si_id = spv_alloc_id(ctx);
        spv_op4(ctx->fn_code_buf, SPV_OP_SAMPLED_IMAGE, si_spv, si_id, img_id, smp_id);
        *out_next_arg = 2u;
        *out_tex_ty = t0;
        return si_id;
    }
    uint32_t si_id = spv_emit_expr(ctx, args[0]);
    *out_next_arg = 1u;
    *out_tex_ty = t0;
    return si_id;
}

static uint32_t spv_prepare_raw_image(SpvCtx *ctx, const X3dIrExpr *arg0, const X3dIrType **out_tex_ty)
{
    const X3dIrType *t0 = &ctx->m->types[arg0->type];
    *out_tex_ty = t0;
    uint32_t v0 = spv_emit_expr(ctx, arg0);
    if (t0->kind == X3D_TYPE_COMBINED_SAMPLER) {
        uint32_t img_spv = spv_type_image_from_ir(ctx, t0);
        uint32_t img_id = spv_alloc_id(ctx);
        spv_op3(ctx->fn_code_buf, SPV_OP_IMAGE, img_spv, img_id, v0);
        return img_id;
    }
    return v0;
}

static uint32_t spv_pack_2d_array_coord(SpvCtx *ctx, const X3dIrType *tex_ty,
                                        X3dIrExpr **args, uint32_t argc, uint32_t *io_idx,
                                        bool float_coord)
{
    const X3dIrModule *m = ctx->m;
    const X3dIrExpr *ce = args[(*io_idx)++];
    uint32_t cid = spv_emit_expr(ctx, ce);
    const X3dIrType *cty = &m->types[ce->type];
    if (tex_ty && tex_ty->tex_dim == X3D_TEX_DIM_2D_ARRAY &&
        cty->kind == X3D_TYPE_VEC && cty->cols == 2u && *io_idx < argc) {
        const X3dIrExpr *le = args[*io_idx];
        X3dIrTypeKind lk = spv_scalar_kind(m, le->type);
        if (lk == X3D_TYPE_I32 || lk == X3D_TYPE_U32) {
            (*io_idx)++;
            uint32_t lid = spv_emit_expr(ctx, le);
            X3dTypeId elem_tid = float_coord ? m->t_f32 : spv_prim_ir_type(m, spv_scalar_kind(m, ce->type));
            uint32_t elem_spv = spv_get_type(ctx, elem_tid, SPV_LAYOUT_NONE);
            uint32_t vec3_spv = spv_type_vec(ctx, elem_spv, 3u);
            uint32_t c0 = spv_alloc_id(ctx);
            uint32_t c1 = spv_alloc_id(ctx);
            spv_op4(ctx->fn_code_buf, SPV_OP_COMPOSITE_EXTRACT, elem_spv, c0, cid, 0u);
            spv_op4(ctx->fn_code_buf, SPV_OP_COMPOSITE_EXTRACT, elem_spv, c1, cid, 1u);
            uint32_t c2 = spv_convert_val(ctx, lid, le->type, elem_tid);
            uint32_t res = spv_alloc_id(ctx);
            spv_op5(ctx->fn_code_buf, SPV_OP_COMPOSITE_CONSTRUCT, vec3_spv, res, c0, c1, c2);
            return res;
        }
    }
    return cid;
}

static uint32_t spv_tex_vec4_spv_type(SpvCtx *ctx, const X3dIrType *tex_ty)
{
    X3dIrTypeKind ek = tex_ty ? spv_scalar_kind(ctx->m, tex_ty->elem_type) : X3D_TYPE_F32;
    if (tex_ty && tex_ty->is_depth_tex) ek = X3D_TYPE_F32;
    uint32_t espv = spv_type_f32(ctx);
    if (ek == X3D_TYPE_I32) espv = spv_type_int(ctx, true);
    else if (ek == X3D_TYPE_U32) espv = spv_type_int(ctx, false);
    return spv_type_vec(ctx, espv, 4u);
}

static uint32_t spv_adapt_tex_result(SpvCtx *ctx, uint32_t vec4_id, X3dTypeId dst_tid)
{
    const X3dIrType *dty = &ctx->m->types[dst_tid];
    if (dty->kind == X3D_TYPE_VEC && dty->cols == 4u) return vec4_id;
    uint32_t dst_spv = spv_get_type(ctx, dst_tid, SPV_LAYOUT_NONE);
    uint32_t res = spv_alloc_id(ctx);
    if (dty->kind != X3D_TYPE_VEC) {
        spv_op4(ctx->fn_code_buf, SPV_OP_COMPOSITE_EXTRACT, dst_spv, res, vec4_id, 0u);
        return res;
    }
    uint32_t w[8] = {dst_spv, res, vec4_id, vec4_id, 0u, 1u, 2u, 3u};
    spv_emit_op(ctx->fn_code_buf, SPV_OP_VECTOR_SHUFFLE, w, 4u + dty->cols);
    return res;
}

static uint32_t spv_emit_builtin(SpvCtx *ctx, const X3dIrExpr *e)
{
    const X3dIrModule *m = ctx->m;
    X3dBuiltinFn fn = e->u.call_builtin.fn;
    X3dIrExpr **args = e->u.call_builtin.args;
    uint32_t argc = e->u.call_builtin.arg_count;
    uint32_t res_spv = spv_get_type(ctx, e->type, SPV_LAYOUT_NONE);
    X3dIrTypeKind sk0 = (argc > 0u) ? spv_scalar_kind(m, args[0]->type) : X3D_TYPE_F32;

    switch (fn) {
        case X3D_BFN_SIN:          return spv_ext_inst1(ctx, res_spv, GLSL450_SIN, spv_emit_expr(ctx, args[0]));
        case X3D_BFN_COS:          return spv_ext_inst1(ctx, res_spv, GLSL450_COS, spv_emit_expr(ctx, args[0]));
        case X3D_BFN_TAN:          return spv_ext_inst1(ctx, res_spv, GLSL450_TAN, spv_emit_expr(ctx, args[0]));
        case X3D_BFN_ASIN:         return spv_ext_inst1(ctx, res_spv, GLSL450_ASIN, spv_emit_expr(ctx, args[0]));
        case X3D_BFN_ACOS:         return spv_ext_inst1(ctx, res_spv, GLSL450_ACOS, spv_emit_expr(ctx, args[0]));
        case X3D_BFN_ATAN:
            if (argc >= 2u) {
                uint32_t a0 = spv_emit_expr(ctx, args[0]);
                uint32_t a1 = spv_emit_expr(ctx, args[1]);
                return spv_ext_inst2(ctx, res_spv, GLSL450_ATAN2, a0, a1);
            }
            return spv_ext_inst1(ctx, res_spv, GLSL450_ATAN, spv_emit_expr(ctx, args[0]));
        case X3D_BFN_ATAN2: {
            uint32_t a0 = spv_emit_expr(ctx, args[0]);
            uint32_t a1 = spv_emit_expr(ctx, args[1]);
            return spv_ext_inst2(ctx, res_spv, GLSL450_ATAN2, a0, a1);
        }
        case X3D_BFN_SINH:         return spv_ext_inst1(ctx, res_spv, GLSL450_SINH, spv_emit_expr(ctx, args[0]));
        case X3D_BFN_COSH:         return spv_ext_inst1(ctx, res_spv, GLSL450_COSH, spv_emit_expr(ctx, args[0]));
        case X3D_BFN_TANH:         return spv_ext_inst1(ctx, res_spv, GLSL450_TANH, spv_emit_expr(ctx, args[0]));
        case X3D_BFN_ASINH:        return spv_ext_inst1(ctx, res_spv, GLSL450_ASINH, spv_emit_expr(ctx, args[0]));
        case X3D_BFN_ACOSH:        return spv_ext_inst1(ctx, res_spv, GLSL450_ACOSH, spv_emit_expr(ctx, args[0]));
        case X3D_BFN_ATANH:        return spv_ext_inst1(ctx, res_spv, GLSL450_ATANH, spv_emit_expr(ctx, args[0]));
        case X3D_BFN_RADIANS:      return spv_ext_inst1(ctx, res_spv, GLSL450_RADIANS, spv_emit_expr(ctx, args[0]));
        case X3D_BFN_DEGREES:      return spv_ext_inst1(ctx, res_spv, GLSL450_DEGREES, spv_emit_expr(ctx, args[0]));
        case X3D_BFN_POW: {
            uint32_t a0 = spv_emit_expr(ctx, args[0]);
            uint32_t a1 = spv_match_vec_arg(ctx, args[1], e->type);
            return spv_ext_inst2(ctx, res_spv, GLSL450_POW, a0, a1);
        }
        case X3D_BFN_EXP:          return spv_ext_inst1(ctx, res_spv, GLSL450_EXP, spv_emit_expr(ctx, args[0]));
        case X3D_BFN_LOG:          return spv_ext_inst1(ctx, res_spv, GLSL450_LOG, spv_emit_expr(ctx, args[0]));
        case X3D_BFN_EXP2:         return spv_ext_inst1(ctx, res_spv, GLSL450_EXP2, spv_emit_expr(ctx, args[0]));
        case X3D_BFN_LOG2:         return spv_ext_inst1(ctx, res_spv, GLSL450_LOG2, spv_emit_expr(ctx, args[0]));
        case X3D_BFN_SQRT:         return spv_ext_inst1(ctx, res_spv, GLSL450_SQRT, spv_emit_expr(ctx, args[0]));
        case X3D_BFN_INVERSE_SQRT: return spv_ext_inst1(ctx, res_spv, GLSL450_INVERSE_SQRT, spv_emit_expr(ctx, args[0]));
        case X3D_BFN_ABS:
            if (sk0 == X3D_TYPE_U32) return spv_emit_expr(ctx, args[0]);
            return spv_ext_inst1(ctx, res_spv, (sk0 == X3D_TYPE_I32) ? GLSL450_SABS : GLSL450_FABS,
                                 spv_emit_expr(ctx, args[0]));
        case X3D_BFN_SIGN:
            return spv_ext_inst1(ctx, res_spv, (sk0 == X3D_TYPE_I32) ? GLSL450_SSIGN : GLSL450_FSIGN,
                                 spv_emit_expr(ctx, args[0]));
        case X3D_BFN_FLOOR:        return spv_ext_inst1(ctx, res_spv, GLSL450_FLOOR, spv_emit_expr(ctx, args[0]));
        case X3D_BFN_TRUNC:        return spv_ext_inst1(ctx, res_spv, GLSL450_TRUNC, spv_emit_expr(ctx, args[0]));
        case X3D_BFN_ROUND:        return spv_ext_inst1(ctx, res_spv, GLSL450_ROUND, spv_emit_expr(ctx, args[0]));
        case X3D_BFN_CEIL:         return spv_ext_inst1(ctx, res_spv, GLSL450_CEIL, spv_emit_expr(ctx, args[0]));
        case X3D_BFN_FRACT:        return spv_ext_inst1(ctx, res_spv, GLSL450_FRACT, spv_emit_expr(ctx, args[0]));
        case X3D_BFN_MOD: {
            uint32_t a0 = spv_emit_expr(ctx, args[0]);
            uint32_t a1 = spv_match_vec_arg(ctx, args[1], e->type);
            uint32_t res = spv_alloc_id(ctx);
            spv_op4(ctx->fn_code_buf, SPV_OP_F_MOD, res_spv, res, a0, a1);
            return res;
        }
        case X3D_BFN_MIN: {
            uint32_t a0 = spv_match_vec_arg(ctx, args[0], e->type);
            uint32_t a1 = spv_match_vec_arg(ctx, args[1], e->type);
            uint32_t gop = (sk0 == X3D_TYPE_I32) ? GLSL450_SMIN :
                           ((sk0 == X3D_TYPE_U32) ? GLSL450_UMIN : GLSL450_FMIN);
            return spv_ext_inst2(ctx, res_spv, gop, a0, a1);
        }
        case X3D_BFN_MAX: {
            uint32_t a0 = spv_match_vec_arg(ctx, args[0], e->type);
            uint32_t a1 = spv_match_vec_arg(ctx, args[1], e->type);
            uint32_t gop = (sk0 == X3D_TYPE_I32) ? GLSL450_SMAX :
                           ((sk0 == X3D_TYPE_U32) ? GLSL450_UMAX : GLSL450_FMAX);
            return spv_ext_inst2(ctx, res_spv, gop, a0, a1);
        }
        case X3D_BFN_CLAMP: {
            uint32_t a0 = spv_match_vec_arg(ctx, args[0], e->type);
            uint32_t a1 = spv_match_vec_arg(ctx, args[1], e->type);
            uint32_t a2 = spv_match_vec_arg(ctx, args[2], e->type);
            uint32_t gop = (sk0 == X3D_TYPE_I32) ? GLSL450_SCLAMP :
                           ((sk0 == X3D_TYPE_U32) ? GLSL450_UCLAMP : GLSL450_FCLAMP);
            return spv_ext_inst3(ctx, res_spv, gop, a0, a1, a2);
        }
        case X3D_BFN_MIX: {
            uint32_t a0 = spv_match_vec_arg(ctx, args[0], e->type);
            uint32_t a1 = spv_match_vec_arg(ctx, args[1], e->type);
            if (spv_scalar_kind(m, args[2]->type) == X3D_TYPE_BOOL) {
                uint32_t cond = spv_emit_expr(ctx, args[2]);
                if (m->types[e->type].kind == X3D_TYPE_VEC && m->types[args[2]->type].kind != X3D_TYPE_VEC) {
                    uint32_t bv_spv = spv_type_vec(ctx, spv_type_bool(ctx), m->types[e->type].cols);
                    cond = spv_splat_scalar(ctx, cond, bv_spv, m->types[e->type].cols);
                }
                uint32_t res = spv_alloc_id(ctx);
                spv_op5(ctx->fn_code_buf, SPV_OP_SELECT, res_spv, res, cond, a1, a0);
                return res;
            }
            uint32_t a2 = spv_match_vec_arg(ctx, args[2], e->type);
            return spv_ext_inst3(ctx, res_spv, GLSL450_FMIX, a0, a1, a2);
        }
        case X3D_BFN_STEP: {
            uint32_t a0 = spv_match_vec_arg(ctx, args[0], e->type);
            uint32_t a1 = spv_match_vec_arg(ctx, args[1], e->type);
            return spv_ext_inst2(ctx, res_spv, GLSL450_STEP, a0, a1);
        }
        case X3D_BFN_SMOOTHSTEP: {
            uint32_t a0 = spv_match_vec_arg(ctx, args[0], e->type);
            uint32_t a1 = spv_match_vec_arg(ctx, args[1], e->type);
            uint32_t a2 = spv_match_vec_arg(ctx, args[2], e->type);
            return spv_ext_inst3(ctx, res_spv, GLSL450_SMOOTHSTEP, a0, a1, a2);
        }
        case X3D_BFN_ISNAN: {
            uint32_t res = spv_alloc_id(ctx);
            spv_op3(ctx->fn_code_buf, SPV_OP_IS_NAN, res_spv, res, spv_emit_expr(ctx, args[0]));
            return res;
        }
        case X3D_BFN_ISINF: {
            uint32_t res = spv_alloc_id(ctx);
            spv_op3(ctx->fn_code_buf, SPV_OP_IS_INF, res_spv, res, spv_emit_expr(ctx, args[0]));
            return res;
        }
        case X3D_BFN_FMA: {
            uint32_t a0 = spv_match_vec_arg(ctx, args[0], e->type);
            uint32_t a1 = spv_match_vec_arg(ctx, args[1], e->type);
            uint32_t a2 = spv_match_vec_arg(ctx, args[2], e->type);
            return spv_ext_inst3(ctx, res_spv, GLSL450_FMA, a0, a1, a2);
        }
        case X3D_BFN_LENGTH:      return spv_ext_inst1(ctx, res_spv, GLSL450_LENGTH, spv_emit_expr(ctx, args[0]));
        case X3D_BFN_DISTANCE: {
            uint32_t a0 = spv_emit_expr(ctx, args[0]);
            uint32_t a1 = spv_emit_expr(ctx, args[1]);
            return spv_ext_inst2(ctx, res_spv, GLSL450_DISTANCE, a0, a1);
        }
        case X3D_BFN_DOT: {
            uint32_t a0 = spv_emit_expr(ctx, args[0]);
            uint32_t a1 = spv_emit_expr(ctx, args[1]);
            uint32_t res = spv_alloc_id(ctx);
            uint32_t op = (m->types[args[0]->type].kind == X3D_TYPE_VEC) ? SPV_OP_DOT : SPV_OP_F_MUL;
            spv_op4(ctx->fn_code_buf, op, res_spv, res, a0, a1);
            return res;
        }
        case X3D_BFN_CROSS: {
            uint32_t a0 = spv_emit_expr(ctx, args[0]);
            uint32_t a1 = spv_emit_expr(ctx, args[1]);
            return spv_ext_inst2(ctx, res_spv, GLSL450_CROSS, a0, a1);
        }
        case X3D_BFN_NORMALIZE:   return spv_ext_inst1(ctx, res_spv, GLSL450_NORMALIZE, spv_emit_expr(ctx, args[0]));
        case X3D_BFN_FACEFORWARD: {
            uint32_t a0 = spv_emit_expr(ctx, args[0]);
            uint32_t a1 = spv_emit_expr(ctx, args[1]);
            uint32_t a2 = spv_emit_expr(ctx, args[2]);
            return spv_ext_inst3(ctx, res_spv, GLSL450_FACEFORWARD, a0, a1, a2);
        }
        case X3D_BFN_REFLECT: {
            uint32_t a0 = spv_emit_expr(ctx, args[0]);
            uint32_t a1 = spv_emit_expr(ctx, args[1]);
            return spv_ext_inst2(ctx, res_spv, GLSL450_REFLECT, a0, a1);
        }
        case X3D_BFN_REFRACT: {
            uint32_t a0 = spv_emit_expr(ctx, args[0]);
            uint32_t a1 = spv_emit_expr(ctx, args[1]);
            uint32_t a2 = spv_emit_expr(ctx, args[2]);
            return spv_ext_inst3(ctx, res_spv, GLSL450_REFRACT, a0, a1, a2);
        }
        case X3D_BFN_MATRIX_COMP_MULT: {
            const X3dIrType *mty = &m->types[e->type];
            uint32_t m0 = spv_emit_expr(ctx, args[0]);
            uint32_t m1 = spv_emit_expr(ctx, args[1]);
            uint32_t col_spv = spv_type_vec(ctx, spv_type_f32(ctx), mty->rows);
            uint32_t cols[4] = {0, 0, 0, 0};
            for (uint32_t c = 0u; c < mty->cols; ++c) {
                uint32_t c0 = spv_alloc_id(ctx);
                uint32_t c1 = spv_alloc_id(ctx);
                cols[c] = spv_alloc_id(ctx);
                spv_op4(ctx->fn_code_buf, SPV_OP_COMPOSITE_EXTRACT, col_spv, c0, m0, c);
                spv_op4(ctx->fn_code_buf, SPV_OP_COMPOSITE_EXTRACT, col_spv, c1, m1, c);
                spv_op4(ctx->fn_code_buf, SPV_OP_F_MUL, col_spv, cols[c], c0, c1);
            }
            uint32_t res = spv_alloc_id(ctx);
            uint32_t mw[6] = {res_spv, res, cols[0], cols[1], cols[2], cols[3]};
            spv_emit_op(ctx->fn_code_buf, SPV_OP_COMPOSITE_CONSTRUCT, mw, 2u + mty->cols);
            return res;
        }
        case X3D_BFN_OUTER_PRODUCT: {
            uint32_t a0 = spv_emit_expr(ctx, args[0]);
            uint32_t a1 = spv_emit_expr(ctx, args[1]);
            uint32_t res = spv_alloc_id(ctx);
            spv_op4(ctx->fn_code_buf, SPV_OP_OUTER_PRODUCT, res_spv, res, a0, a1);
            return res;
        }
        case X3D_BFN_TRANSPOSE: {
            uint32_t a0 = spv_emit_expr(ctx, args[0]);
            uint32_t res = spv_alloc_id(ctx);
            spv_op3(ctx->fn_code_buf, SPV_OP_TRANSPOSE, res_spv, res, a0);
            return res;
        }
        case X3D_BFN_DETERMINANT: return spv_ext_inst1(ctx, res_spv, GLSL450_DETERMINANT, spv_emit_expr(ctx, args[0]));
        case X3D_BFN_INVERSE:     return spv_ext_inst1(ctx, res_spv, GLSL450_MATRIX_INVERSE, spv_emit_expr(ctx, args[0]));
        case X3D_BFN_LESS_THAN:
        case X3D_BFN_LESS_THAN_EQUAL:
        case X3D_BFN_GREATER_THAN:
        case X3D_BFN_GREATER_THAN_EQUAL:
        case X3D_BFN_EQUAL_VEC:
        case X3D_BFN_NOT_EQUAL_VEC: {
            uint32_t a0 = spv_emit_expr(ctx, args[0]);
            uint32_t a1 = spv_emit_expr(ctx, args[1]);
            X3dBinaryOp bop = X3D_BIN_EQ;
            if (fn == X3D_BFN_LESS_THAN) bop = X3D_BIN_LT;
            else if (fn == X3D_BFN_LESS_THAN_EQUAL) bop = X3D_BIN_LE;
            else if (fn == X3D_BFN_GREATER_THAN) bop = X3D_BIN_GT;
            else if (fn == X3D_BFN_GREATER_THAN_EQUAL) bop = X3D_BIN_GE;
            else if (fn == X3D_BFN_NOT_EQUAL_VEC) bop = X3D_BIN_NE;
            /* Componentwise vector comparison */
            uint32_t res = spv_alloc_id(ctx);
            uint32_t op = SPV_OP_F_ORD_EQUAL;
            if (bop == X3D_BIN_LT) op = (sk0 == X3D_TYPE_F32) ? SPV_OP_F_ORD_LESS_THAN : ((sk0 == X3D_TYPE_I32) ? SPV_OP_S_LESS_THAN : SPV_OP_U_LESS_THAN);
            else if (bop == X3D_BIN_LE) op = (sk0 == X3D_TYPE_F32) ? SPV_OP_F_ORD_LESS_THAN_EQUAL : ((sk0 == X3D_TYPE_I32) ? SPV_OP_S_LESS_THAN_EQUAL : SPV_OP_U_LESS_THAN_EQUAL);
            else if (bop == X3D_BIN_GT) op = (sk0 == X3D_TYPE_F32) ? SPV_OP_F_ORD_GREATER_THAN : ((sk0 == X3D_TYPE_I32) ? SPV_OP_S_GREATER_THAN : SPV_OP_U_GREATER_THAN);
            else if (bop == X3D_BIN_GE) op = (sk0 == X3D_TYPE_F32) ? SPV_OP_F_ORD_GREATER_EQUAL : ((sk0 == X3D_TYPE_I32) ? SPV_OP_S_GREATER_THAN_EQUAL : SPV_OP_U_GREATER_THAN_EQUAL);
            else if (bop == X3D_BIN_EQ) op = (sk0 == X3D_TYPE_F32) ? SPV_OP_F_ORD_EQUAL : ((sk0 == X3D_TYPE_BOOL) ? SPV_OP_LOGICAL_EQUAL : SPV_OP_I_EQUAL);
            else op = (sk0 == X3D_TYPE_F32) ? SPV_OP_F_UNORD_NOT_EQUAL : ((sk0 == X3D_TYPE_BOOL) ? SPV_OP_LOGICAL_NOT_EQUAL : SPV_OP_I_NOT_EQUAL);
            spv_op4(ctx->fn_code_buf, op, res_spv, res, a0, a1);
            return res;
        }
        case X3D_BFN_ANY:
        case X3D_BFN_ALL:
        case X3D_BFN_NOT_VEC: {
            uint32_t a0 = spv_emit_expr(ctx, args[0]);
            uint32_t res = spv_alloc_id(ctx);
            uint32_t op = (fn == X3D_BFN_ANY) ? SPV_OP_ANY : ((fn == X3D_BFN_ALL) ? SPV_OP_ALL : SPV_OP_LOGICAL_NOT);
            spv_op3(ctx->fn_code_buf, op, res_spv, res, a0);
            return res;
        }
        case X3D_BFN_DPDX:
        case X3D_BFN_DPDY:
        case X3D_BFN_FWIDTH: {
            ctx->cap_deriv_ctrl = true;
            uint32_t a0 = spv_emit_expr(ctx, args[0]);
            uint32_t res = spv_alloc_id(ctx);
            uint32_t op = (fn == X3D_BFN_DPDX) ? SPV_OP_DPDX : ((fn == X3D_BFN_DPDY) ? SPV_OP_DPDY : SPV_OP_FWIDTH);
            spv_op3(ctx->fn_code_buf, op, res_spv, res, a0);
            return res;
        }
        case X3D_BFN_FLOAT_BITS_TO_INT:
        case X3D_BFN_FLOAT_BITS_TO_UINT:
        case X3D_BFN_INT_BITS_TO_FLOAT:
        case X3D_BFN_UINT_BITS_TO_FLOAT: {
            uint32_t a0 = spv_emit_expr(ctx, args[0]);
            uint32_t res = spv_alloc_id(ctx);
            spv_op3(ctx->fn_code_buf, SPV_OP_BITCAST, res_spv, res, a0);
            return res;
        }
        case X3D_BFN_PACK_HALF_2X16:   return spv_ext_inst1(ctx, res_spv, GLSL450_PACK_HALF_2X16, spv_emit_expr(ctx, args[0]));
        case X3D_BFN_UNPACK_HALF_2X16: return spv_ext_inst1(ctx, res_spv, GLSL450_UNPACK_HALF_2X16, spv_emit_expr(ctx, args[0]));
        case X3D_BFN_PACK_UNORM_4X8:   return spv_ext_inst1(ctx, res_spv, GLSL450_PACK_UNORM_4X8, spv_emit_expr(ctx, args[0]));
        case X3D_BFN_UNPACK_UNORM_4X8: return spv_ext_inst1(ctx, res_spv, GLSL450_UNPACK_UNORM_4X8, spv_emit_expr(ctx, args[0]));
        case X3D_BFN_PACK_SNORM_4X8:   return spv_ext_inst1(ctx, res_spv, GLSL450_PACK_SNORM_4X8, spv_emit_expr(ctx, args[0]));
        case X3D_BFN_UNPACK_SNORM_4X8: return spv_ext_inst1(ctx, res_spv, GLSL450_UNPACK_SNORM_4X8, spv_emit_expr(ctx, args[0]));

        case X3D_BFN_TEX_SAMPLE:
        case X3D_BFN_TEX_SAMPLE_BIAS:
        case X3D_BFN_TEX_SAMPLE_LOD:
        case X3D_BFN_TEX_SAMPLE_GRAD:
        case X3D_BFN_TEX_SAMPLE_PROJ:
        case X3D_BFN_TEX_SAMPLE_PROJ_LOD: {
            uint32_t next_arg = 0u;
            const X3dIrType *tex_ty = NULL;
            uint32_t si_id = spv_prepare_sampled_image(ctx, args, argc, &next_arg, &tex_ty);
            bool is_proj = (fn == X3D_BFN_TEX_SAMPLE_PROJ || fn == X3D_BFN_TEX_SAMPLE_PROJ_LOD);
            uint32_t coord_id = is_proj ? spv_emit_expr(ctx, args[next_arg++])
                                        : spv_pack_2d_array_coord(ctx, tex_ty, args, argc, &next_arg, true);
            uint32_t vec4_spv = spv_tex_vec4_spv_type(ctx, tex_ty);
            uint32_t raw_res = spv_alloc_id(ctx);

            if (fn == X3D_BFN_TEX_SAMPLE_GRAD && next_arg + 1u < argc) {
                uint32_t ddx = spv_emit_expr(ctx, args[next_arg]);
                uint32_t ddy = spv_emit_expr(ctx, args[next_arg + 1u]);
                uint32_t w[7] = {vec4_spv, raw_res, si_id, coord_id, SPV_IMG_OP_GRAD, ddx, ddy};
                spv_emit_op(ctx->fn_code_buf, SPV_OP_IMAGE_SAMPLE_EXPL_LOD, w, 7u);
            } else if (fn == X3D_BFN_TEX_SAMPLE_LOD || fn == X3D_BFN_TEX_SAMPLE_PROJ_LOD) {
                uint32_t lod = (next_arg < argc)
                    ? spv_convert_val(ctx, spv_emit_expr(ctx, args[next_arg]), args[next_arg]->type, m->t_f32)
                    : spv_const_f32(ctx, 0.0f);
                uint32_t op = is_proj ? SPV_OP_IMAGE_SAMPLE_PROJ_EXPL : SPV_OP_IMAGE_SAMPLE_EXPL_LOD;
                spv_op6(ctx->fn_code_buf, op, vec4_spv, raw_res, si_id, coord_id, SPV_IMG_OP_LOD, lod);
            } else if (ctx->opts->stage != X3D_STAGE_FRAGMENT) {
                uint32_t lod0 = spv_const_f32(ctx, 0.0f);
                uint32_t op = is_proj ? SPV_OP_IMAGE_SAMPLE_PROJ_EXPL : SPV_OP_IMAGE_SAMPLE_EXPL_LOD;
                spv_op6(ctx->fn_code_buf, op, vec4_spv, raw_res, si_id, coord_id, SPV_IMG_OP_LOD, lod0);
            } else if ((fn == X3D_BFN_TEX_SAMPLE_BIAS || next_arg < argc) &&
                       next_arg < argc && spv_scalar_kind(m, args[next_arg]->type) == X3D_TYPE_F32) {
                uint32_t bias = spv_emit_expr(ctx, args[next_arg]);
                uint32_t op = is_proj ? SPV_OP_IMAGE_SAMPLE_PROJ_IMPL : SPV_OP_IMAGE_SAMPLE_IMPL_LOD;
                spv_op6(ctx->fn_code_buf, op, vec4_spv, raw_res, si_id, coord_id, SPV_IMG_OP_BIAS, bias);
            } else {
                uint32_t op = is_proj ? SPV_OP_IMAGE_SAMPLE_PROJ_IMPL : SPV_OP_IMAGE_SAMPLE_IMPL_LOD;
                spv_op4(ctx->fn_code_buf, op, vec4_spv, raw_res, si_id, coord_id);
            }
            return spv_adapt_tex_result(ctx, raw_res, e->type);
        }

        case X3D_BFN_TEX_SAMPLE_CMP:
        case X3D_BFN_TEX_SAMPLE_CMP_LOD: {
            uint32_t next_arg = 0u;
            const X3dIrType *tex_ty = NULL;
            uint32_t si_id = spv_prepare_sampled_image(ctx, args, argc, &next_arg, &tex_ty);
            const X3dIrExpr *ce = args[next_arg];
            const X3dIrType *cty = &m->types[ce->type];
            uint32_t expected_c = (tex_ty && (tex_ty->tex_dim == X3D_TEX_DIM_CUBE ||
                                              tex_ty->tex_dim == X3D_TEX_DIM_2D_ARRAY)) ? 3u : 2u;
            uint32_t coord_id = 0u;
            uint32_t dref_id = 0u;
            if (cty->kind == X3D_TYPE_VEC && cty->cols == expected_c + 1u) {
                uint32_t full = spv_emit_expr(ctx, ce);
                next_arg++;
                uint32_t f32_spv = spv_type_f32(ctx);
                uint32_t c_spv = spv_type_vec(ctx, f32_spv, expected_c);
                coord_id = spv_alloc_id(ctx);
                uint32_t sw[7] = {c_spv, coord_id, full, full, 0u, 1u, 2u};
                spv_emit_op(ctx->fn_code_buf, SPV_OP_VECTOR_SHUFFLE, sw, 4u + expected_c);
                dref_id = spv_alloc_id(ctx);
                spv_op4(ctx->fn_code_buf, SPV_OP_COMPOSITE_EXTRACT, f32_spv, dref_id, full, expected_c);
            } else {
                coord_id = spv_pack_2d_array_coord(ctx, tex_ty, args, argc, &next_arg, true);
                if (next_arg < argc) {
                    const X3dIrExpr *de = args[next_arg++];
                    dref_id = spv_convert_val(ctx, spv_emit_expr(ctx, de), de->type, m->t_f32);
                } else {
                    dref_id = spv_const_f32(ctx, 0.0f);
                }
            }
            uint32_t f32_spv = spv_type_f32(ctx);
            uint32_t res = spv_alloc_id(ctx);
            if (fn == X3D_BFN_TEX_SAMPLE_CMP_LOD || ctx->opts->stage != X3D_STAGE_FRAGMENT) {
                uint32_t lod = (next_arg < argc)
                    ? spv_convert_val(ctx, spv_emit_expr(ctx, args[next_arg]), args[next_arg]->type, m->t_f32)
                    : spv_const_f32(ctx, 0.0f);
                uint32_t w[7] = {f32_spv, res, si_id, coord_id, dref_id, SPV_IMG_OP_LOD, lod};
                spv_emit_op(ctx->fn_code_buf, SPV_OP_IMAGE_SAMPLE_DREF_EXPL, w, 7u);
            } else {
                spv_op5(ctx->fn_code_buf, SPV_OP_IMAGE_SAMPLE_DREF_IMPL, f32_spv, res, si_id, coord_id, dref_id);
            }
            return res;
        }

        case X3D_BFN_TEX_FETCH: {
            const X3dIrType *tex_ty = NULL;
            uint32_t img_id = spv_prepare_raw_image(ctx, args[0], &tex_ty);
            uint32_t next_arg = 1u;
            uint32_t coord_id = spv_pack_2d_array_coord(ctx, tex_ty, args, argc, &next_arg, false);
            uint32_t vec4_spv = spv_tex_vec4_spv_type(ctx, tex_ty);
            uint32_t raw_res = spv_alloc_id(ctx);
            if (tex_ty && tex_ty->is_storage_tex) {
                spv_op4(ctx->fn_code_buf, SPV_OP_IMAGE_READ, vec4_spv, raw_res, img_id, coord_id);
            } else if (tex_ty && tex_ty->is_multisampled) {
                uint32_t sidx = (next_arg < argc) ? spv_emit_expr(ctx, args[next_arg]) : spv_const_i32(ctx, 0);
                spv_op6(ctx->fn_code_buf, SPV_OP_IMAGE_FETCH, vec4_spv, raw_res, img_id, coord_id, SPV_IMG_OP_SAMPLE, sidx);
            } else {
                uint32_t lod = (next_arg < argc) ? spv_emit_expr(ctx, args[next_arg]) : spv_const_i32(ctx, 0);
                spv_op6(ctx->fn_code_buf, SPV_OP_IMAGE_FETCH, vec4_spv, raw_res, img_id, coord_id, SPV_IMG_OP_LOD, lod);
            }
            return spv_adapt_tex_result(ctx, raw_res, e->type);
        }

        case X3D_BFN_TEX_SIZE: {
            ctx->cap_image_query = true;
            const X3dIrType *tex_ty = NULL;
            uint32_t img_id = spv_prepare_raw_image(ctx, args[0], &tex_ty);
            uint32_t q_cols = (tex_ty && (tex_ty->tex_dim == X3D_TEX_DIM_3D ||
                                          tex_ty->tex_dim == X3D_TEX_DIM_2D_ARRAY)) ? 3u : 2u;
            X3dIrTypeKind rk = spv_scalar_kind(m, e->type);
            uint32_t elem_spv = spv_type_int(ctx, rk != X3D_TYPE_U32);
            uint32_t q_spv = spv_type_vec(ctx, elem_spv, q_cols);
            uint32_t q_res = spv_alloc_id(ctx);
            if (tex_ty && (tex_ty->is_multisampled || tex_ty->is_storage_tex)) {
                spv_op3(ctx->fn_code_buf, SPV_OP_IMAGE_QUERY_SIZE, q_spv, q_res, img_id);
            } else {
                uint32_t lod = (argc >= 2u) ? spv_emit_expr(ctx, args[1]) : spv_const_i32(ctx, 0);
                spv_op4(ctx->fn_code_buf, SPV_OP_IMAGE_QUERY_SIZE_LOD, q_spv, q_res, img_id, lod);
            }
            const X3dIrType *ety = &m->types[e->type];
            if (ety->kind == X3D_TYPE_VEC && ety->cols < q_cols) {
                uint32_t shuf_id = spv_alloc_id(ctx);
                uint32_t w[7] = {res_spv, shuf_id, q_res, q_res, 0u, 1u, 2u};
                spv_emit_op(ctx->fn_code_buf, SPV_OP_VECTOR_SHUFFLE, w, 4u + ety->cols);
                return shuf_id;
            }
            return q_res;
        }

        case X3D_BFN_TEX_STORE: {
            const X3dIrType *tex_ty = NULL;
            uint32_t img_id = spv_prepare_raw_image(ctx, args[0], &tex_ty);
            uint32_t next_arg = 1u;
            uint32_t coord_id = spv_pack_2d_array_coord(ctx, tex_ty, args, argc, &next_arg, false);
            uint32_t texel_id = (next_arg < argc) ? spv_emit_expr(ctx, args[next_arg]) : spv_const_f32(ctx, 0.0f);
            spv_op3(ctx->fn_code_buf, SPV_OP_IMAGE_WRITE, img_id, coord_id, texel_id);
            return 0u;
        }

        case X3D_BFN_ARRAY_LENGTH: {
            const X3dIrExpr *target = args[0];
            while (target && target->kind == X3D_EXPR_CAST) target = target->u.cast.arg;
            uint32_t st_ptr = 0u;
            uint32_t mem_idx = 0u;
            if (target && target->kind == X3D_EXPR_MEMBER && target->u.member.base &&
                target->u.member.base->kind == X3D_EXPR_VAR) {
                st_ptr = ctx->var_info[target->u.member.base->u.var_id].id;
                mem_idx = target->u.member.field_idx;
            } else if (target && target->kind == X3D_EXPR_VAR && target->u.var_id < m->var_count) {
                const SpvVarInfo *vi = &ctx->var_info[target->u.var_id];
                st_ptr = vi->id;
                const X3dIrType *vty = &m->types[m->vars[target->u.var_id].type];
                mem_idx = (vi->kind == SPV_VK_WRAPPED_BLOCK || vty->field_count == 0u) ? 0u : (vty->field_count - 1u);
            }
            uint32_t u32_spv = spv_type_int(ctx, false);
            uint32_t len_id = spv_alloc_id(ctx);
            spv_op4(ctx->fn_code_buf, SPV_OP_ARRAY_LENGTH, u32_spv, len_id, st_ptr, mem_idx);
            return spv_convert_val(ctx, len_id, m->t_u32, e->type);
        }

        case X3D_BFN_WORKGROUP_BARRIER:
        case X3D_BFN_STORAGE_BARRIER: {
            uint32_t wg_c = spv_const_u32(ctx, SPV_SCOPE_WORKGROUP);
            uint32_t sem_c = spv_const_u32(ctx, (fn == X3D_BFN_WORKGROUP_BARRIER)
                                                ? SPV_SEM_ACQ_REL_WORKGROUP : SPV_SEM_ACQ_REL_UNIFORM);
            spv_op3(ctx->fn_code_buf, SPV_OP_CONTROL_BARRIER, wg_c, wg_c, sem_c);
            return 0u;
        }

        case X3D_BFN_ATOMIC_LOAD:
        case X3D_BFN_ATOMIC_STORE:
        case X3D_BFN_ATOMIC_ADD:
        case X3D_BFN_ATOMIC_SUB:
        case X3D_BFN_ATOMIC_MAX:
        case X3D_BFN_ATOMIC_MIN:
        case X3D_BFN_ATOMIC_AND:
        case X3D_BFN_ATOMIC_OR:
        case X3D_BFN_ATOMIC_XOR:
        case X3D_BFN_ATOMIC_EXCHANGE: {
            SpvLVal lv;
            spv_eval_lval(ctx, args[0], &lv);
            uint32_t scope_c = spv_const_u32(ctx, (lv.spv_sc == SPV_SC_WORKGROUP) ? SPV_SCOPE_WORKGROUP : SPV_SCOPE_DEVICE);
            uint32_t sem_c   = spv_const_u32(ctx, SPV_SEM_NONE);
            bool is_signed   = (spv_scalar_kind(m, lv.base_tid) == X3D_TYPE_I32);

            if (fn == X3D_BFN_ATOMIC_LOAD) {
                uint32_t res = spv_alloc_id(ctx);
                spv_op5(ctx->fn_code_buf, SPV_OP_ATOMIC_LOAD, res_spv, res, lv.ptr_id, scope_c, sem_c);
                return res;
            }
            uint32_t val_id = spv_emit_expr(ctx, args[1]);
            if (fn == X3D_BFN_ATOMIC_STORE) {
                spv_op4(ctx->fn_code_buf, SPV_OP_ATOMIC_STORE, lv.ptr_id, scope_c, sem_c, val_id);
                return 0u;
            }
            uint32_t aop = SPV_OP_ATOMIC_I_ADD;
            if (fn == X3D_BFN_ATOMIC_SUB) aop = SPV_OP_ATOMIC_I_SUB;
            else if (fn == X3D_BFN_ATOMIC_MAX) aop = is_signed ? SPV_OP_ATOMIC_S_MAX : SPV_OP_ATOMIC_U_MAX;
            else if (fn == X3D_BFN_ATOMIC_MIN) aop = is_signed ? SPV_OP_ATOMIC_S_MIN : SPV_OP_ATOMIC_U_MIN;
            else if (fn == X3D_BFN_ATOMIC_AND) aop = SPV_OP_ATOMIC_AND;
            else if (fn == X3D_BFN_ATOMIC_OR)  aop = SPV_OP_ATOMIC_OR;
            else if (fn == X3D_BFN_ATOMIC_XOR) aop = SPV_OP_ATOMIC_XOR;
            else if (fn == X3D_BFN_ATOMIC_EXCHANGE) aop = SPV_OP_ATOMIC_EXCHANGE;
            uint32_t res = spv_alloc_id(ctx);
            spv_op6(ctx->fn_code_buf, aop, res_spv, res, lv.ptr_id, scope_c, sem_c, val_id);
            return res;
        }
    }
    return 0u;
}

static uint32_t spv_emit_expr(SpvCtx *ctx, const X3dIrExpr *e)
{
    if (!e) return 0u;
    const X3dIrModule *m = ctx->m;
    uint32_t res_spv = spv_get_type(ctx, e->type, SPV_LAYOUT_NONE);

    switch (e->kind) {
        case X3D_EXPR_LIT_BOOL:  return spv_const_bool(ctx, e->u.bval);
        case X3D_EXPR_LIT_INT:   return spv_const_i32(ctx, e->u.ival);
        case X3D_EXPR_LIT_UINT:  return spv_const_u32(ctx, e->u.uval);
        case X3D_EXPR_LIT_FLOAT: return spv_const_f32(ctx, e->u.fval);

        case X3D_EXPR_VAR: {
            if (e->u.var_id >= m->var_count) return spv_zero_const_for_ir_type(ctx, e->type);
            SpvVarInfo *vi = &ctx->var_info[e->u.var_id];
            if (vi->is_io_var && ctx->func_reachable[ctx->cur_func_idx]) {
                vi->io_used = true;
            }
            if (vi->kind == SPV_VK_CONST_EXPR) {
                const X3dIrExpr *ie = m->vars[e->u.var_id].init_expr;
                uint32_t cid = spv_try_emit_const_expr(ctx, ie);
                return cid ? cid : spv_emit_expr(ctx, ie);
            }
            if (vi->kind == SPV_VK_VALUE) {
                return vi->id;
            }
            if (vi->kind == SPV_VK_COMBINED_SAMP) {
                uint32_t img_id = spv_alloc_id(ctx);
                uint32_t smp_id = spv_alloc_id(ctx);
                uint32_t si_id  = spv_alloc_id(ctx);
                spv_op3(ctx->fn_code_buf, SPV_OP_LOAD, vi->pointee_spv, img_id, vi->id);
                spv_op3(ctx->fn_code_buf, SPV_OP_LOAD, vi->samp_spv, smp_id, vi->aux_id);
                spv_op4(ctx->fn_code_buf, SPV_OP_SAMPLED_IMAGE, res_spv, si_id, img_id, smp_id);
                return si_id;
            }
            SpvLVal lv;
            if (spv_eval_lval(ctx, e, &lv)) {
                return spv_lval_load(ctx, &lv);
            }
            return spv_zero_const_for_ir_type(ctx, e->type);
        }

        case X3D_EXPR_SWIZZLE: {
            uint32_t base_id = spv_emit_expr(ctx, e->u.swizzle.base);
            const X3dIrType *bty = &m->types[e->u.swizzle.base->type];
            if (bty->kind != X3D_TYPE_VEC) {
                if (e->u.swizzle.len <= 1u) return base_id;
                return spv_splat_scalar(ctx, base_id, res_spv, e->u.swizzle.len);
            }
            uint32_t res = spv_alloc_id(ctx);
            if (e->u.swizzle.len == 1u) {
                spv_op4(ctx->fn_code_buf, SPV_OP_COMPOSITE_EXTRACT, res_spv, res, base_id, e->u.swizzle.comps[0]);
            } else {
                uint32_t w[8] = {res_spv, res, base_id, base_id, 0u, 0u, 0u, 0u};
                for (uint8_t i = 0u; i < e->u.swizzle.len; ++i) w[4u + i] = e->u.swizzle.comps[i];
                spv_emit_op(ctx->fn_code_buf, SPV_OP_VECTOR_SHUFFLE, w, 4u + e->u.swizzle.len);
            }
            return res;
        }

        case X3D_EXPR_MEMBER: {
            if (spv_is_addressable_expr(ctx, e)) {
                SpvLVal lv;
                if (spv_eval_lval(ctx, e, &lv)) return spv_lval_load(ctx, &lv);
            }
            uint32_t base_id = spv_emit_expr(ctx, e->u.member.base);
            uint32_t res = spv_alloc_id(ctx);
            spv_op4(ctx->fn_code_buf, SPV_OP_COMPOSITE_EXTRACT, res_spv, res, base_id, e->u.member.field_idx);
            return res;
        }

        case X3D_EXPR_INDEX: {
            /* Combined sampler array indexing: u_tex[idx] */
            const X3dIrExpr *root = e;
            const X3dIrExpr *steps[16];
            uint32_t scnt = 0u;
            while (root && root->kind == X3D_EXPR_INDEX && scnt < 16u) {
                steps[scnt++] = root;
                root = root->u.index.base;
            }
            if (root && root->kind == X3D_EXPR_VAR && root->u.var_id < m->var_count &&
                ctx->var_info[root->u.var_id].kind == SPV_VK_COMBINED_SAMP &&
                m->types[e->type].kind == X3D_TYPE_COMBINED_SAMPLER) {
                const SpvVarInfo *vi = &ctx->var_info[root->u.var_id];
                uint32_t idx_ids[16];
                for (uint32_t s = 0u; s < scnt; ++s) {
                    const X3dIrExpr *st = steps[scnt - 1u - s];
                    idx_ids[s] = spv_emit_clamped_index(ctx, st->u.index.index, st->u.index.clamp_len);
                }
                uint32_t leaf_img_spv = spv_type_image_from_ir(ctx, &m->types[e->type]);
                uint32_t leaf_smp_spv = spv_type_sampler(ctx);
                uint32_t p_img_ty = spv_type_ptr(ctx, SPV_SC_UNIFORM_CONSTANT, leaf_img_spv);
                uint32_t p_smp_ty = spv_type_ptr(ctx, SPV_SC_UNIFORM_CONSTANT, leaf_smp_spv);
                uint32_t ac_img = spv_alloc_id(ctx);
                uint32_t ac_smp = spv_alloc_id(ctx);

                x3d_u32buf_push(ctx->fn_code_buf, ((scnt + 4u) << 16) | SPV_OP_ACCESS_CHAIN);
                x3d_u32buf_push(ctx->fn_code_buf, p_img_ty);
                x3d_u32buf_push(ctx->fn_code_buf, ac_img);
                x3d_u32buf_push(ctx->fn_code_buf, vi->id);
                x3d_u32buf_push_n(ctx->fn_code_buf, idx_ids, scnt);

                x3d_u32buf_push(ctx->fn_code_buf, ((scnt + 4u) << 16) | SPV_OP_ACCESS_CHAIN);
                x3d_u32buf_push(ctx->fn_code_buf, p_smp_ty);
                x3d_u32buf_push(ctx->fn_code_buf, ac_smp);
                x3d_u32buf_push(ctx->fn_code_buf, vi->aux_id);
                x3d_u32buf_push_n(ctx->fn_code_buf, idx_ids, scnt);

                uint32_t img_id = spv_alloc_id(ctx);
                uint32_t smp_id = spv_alloc_id(ctx);
                uint32_t si_id  = spv_alloc_id(ctx);
                spv_op3(ctx->fn_code_buf, SPV_OP_LOAD, leaf_img_spv, img_id, ac_img);
                spv_op3(ctx->fn_code_buf, SPV_OP_LOAD, leaf_smp_spv, smp_id, ac_smp);
                spv_op4(ctx->fn_code_buf, SPV_OP_SAMPLED_IMAGE, res_spv, si_id, img_id, smp_id);
                return si_id;
            }

            if (spv_is_addressable_expr(ctx, e)) {
                SpvLVal lv;
                if (spv_eval_lval(ctx, e, &lv)) return spv_lval_load(ctx, &lv);
            }

            /* Non-addressable SSA composite indexing */
            uint32_t base_id = spv_emit_expr(ctx, e->u.index.base);
            const X3dIrExpr *ie = e->u.index.index;
            if (ie->kind == X3D_EXPR_LIT_INT && ie->u.ival >= 0) {
                uint32_t res = spv_alloc_id(ctx);
                spv_op4(ctx->fn_code_buf, SPV_OP_COMPOSITE_EXTRACT, res_spv, res, base_id, (uint32_t)ie->u.ival);
                return res;
            }
            if (ie->kind == X3D_EXPR_LIT_UINT) {
                uint32_t res = spv_alloc_id(ctx);
                spv_op4(ctx->fn_code_buf, SPV_OP_COMPOSITE_EXTRACT, res_spv, res, base_id, ie->u.uval);
                return res;
            }
            uint32_t idx_id = spv_emit_clamped_index(ctx, ie, e->u.index.clamp_len);
            const X3dIrType *bty = &m->types[e->u.index.base->type];
            if (bty->kind == X3D_TYPE_VEC) {
                uint32_t res = spv_alloc_id(ctx);
                spv_op4(ctx->fn_code_buf, SPV_OP_VECTOR_EXTRACT_DYNAMIC, res_spv, res, base_id, idx_id);
                return res;
            }
            /* Spill matrix/array rvalue to local var for dynamic indexing */
            uint32_t base_spv = spv_get_type(ctx, e->u.index.base->type, SPV_LAYOUT_NONE);
            uint32_t tmp_var = spv_alloc_local_var(ctx, base_spv);
            spv_op2(ctx->fn_code_buf, SPV_OP_STORE, tmp_var, base_id);
            uint32_t elem_ptr_ty = spv_type_ptr(ctx, SPV_SC_FUNCTION, res_spv);
            uint32_t elem_ptr = spv_alloc_id(ctx);
            spv_op4(ctx->fn_code_buf, SPV_OP_ACCESS_CHAIN, elem_ptr_ty, elem_ptr, tmp_var, idx_id);
            uint32_t res = spv_alloc_id(ctx);
            spv_op3(ctx->fn_code_buf, SPV_OP_LOAD, res_spv, res, elem_ptr);
            return res;
        }

        case X3D_EXPR_CONSTRUCT:
            return spv_emit_construct(ctx, e);

        case X3D_EXPR_CAST: {
            if (m->types[e->type].kind == X3D_TYPE_PTR) {
                SpvLVal lv;
                if (spv_eval_lval(ctx, e->u.cast.arg, &lv)) return lv.ptr_id;
            }
            uint32_t arg_id = spv_emit_expr(ctx, e->u.cast.arg);
            return spv_convert_val(ctx, arg_id, e->u.cast.arg->type, e->type);
        }

        case X3D_EXPR_UNARY: {
            X3dUnaryOp op = e->u.unary.op;
            const X3dIrExpr *arg = e->u.unary.arg;
            if (op == X3D_UNARY_NEG) {
                uint32_t a = spv_emit_expr(ctx, arg);
                const X3dIrType *oty = &m->types[e->type];
                if (oty->kind == X3D_TYPE_MAT) {
                    uint32_t col_spv = spv_type_vec(ctx, spv_type_f32(ctx), oty->rows);
                    uint32_t cols[4] = {0, 0, 0, 0};
                    for (uint32_t c = 0u; c < oty->cols; ++c) {
                        uint32_t ex = spv_alloc_id(ctx);
                        cols[c] = spv_alloc_id(ctx);
                        spv_op4(ctx->fn_code_buf, SPV_OP_COMPOSITE_EXTRACT, col_spv, ex, a, c);
                        spv_op3(ctx->fn_code_buf, SPV_OP_F_NEGATE, col_spv, cols[c], ex);
                    }
                    uint32_t res = spv_alloc_id(ctx);
                    uint32_t mw[6] = {res_spv, res, cols[0], cols[1], cols[2], cols[3]};
                    spv_emit_op(ctx->fn_code_buf, SPV_OP_COMPOSITE_CONSTRUCT, mw, 2u + oty->cols);
                    return res;
                }
                uint32_t res = spv_alloc_id(ctx);
                uint32_t sop = (spv_scalar_kind(m, e->type) == X3D_TYPE_F32) ? SPV_OP_F_NEGATE : SPV_OP_S_NEGATE;
                spv_op3(ctx->fn_code_buf, sop, res_spv, res, a);
                return res;
            }
            if (op == X3D_UNARY_NOT) {
                uint32_t a = spv_convert_val(ctx, spv_emit_expr(ctx, arg), arg->type, e->type);
                uint32_t res = spv_alloc_id(ctx);
                spv_op3(ctx->fn_code_buf, SPV_OP_LOGICAL_NOT, res_spv, res, a);
                return res;
            }
            if (op == X3D_UNARY_BIT_NOT) {
                uint32_t a = spv_emit_expr(ctx, arg);
                uint32_t res = spv_alloc_id(ctx);
                spv_op3(ctx->fn_code_buf, SPV_OP_NOT, res_spv, res, a);
                return res;
            }
            /* Pre/Post Increment & Decrement */
            SpvLVal lv;
            spv_eval_lval(ctx, arg, &lv);
            uint32_t old_v = spv_lval_load(ctx, &lv);
            const X3dIrType *aty = &m->types[arg->type];
            uint32_t cols = (aty->kind == X3D_TYPE_VEC) ? aty->cols : 1u;
            X3dIrTypeKind sk = spv_scalar_kind(m, arg->type);
            uint32_t one = spv_zero_or_one_for_shape(ctx, sk, cols, true);
            X3dTypeId one_tid = (aty->kind == X3D_TYPE_VEC) ? arg->type : spv_prim_ir_type(m, sk);
            X3dBinaryOp bop = (op == X3D_UNARY_PRE_INC || op == X3D_UNARY_POST_INC) ? X3D_BIN_ADD : X3D_BIN_SUB;
            uint32_t new_v = spv_emit_binary_vals(ctx, bop, arg->type, old_v, arg->type, one, one_tid);
            spv_lval_store(ctx, &lv, new_v);
            return (op == X3D_UNARY_PRE_INC || op == X3D_UNARY_PRE_DEC) ? new_v : old_v;
        }

        case X3D_EXPR_BINARY: {
            X3dBinaryOp op = e->u.binary.op;
            if (op == X3D_BIN_SEQ) {
                (void)spv_emit_expr(ctx, e->u.binary.lhs);
                return spv_emit_expr(ctx, e->u.binary.rhs);
            }
            if ((op == X3D_BIN_LOGICAL_AND || op == X3D_BIN_LOGICAL_OR) &&
                m->types[e->type].kind == X3D_TYPE_BOOL) {
                uint32_t bool_spv = spv_type_bool(ctx);
                uint32_t tmp_var = spv_alloc_local_var(ctx, bool_spv);
                uint32_t lhs_v = spv_emit_expr(ctx, e->u.binary.lhs);
                spv_op2(ctx->fn_code_buf, SPV_OP_STORE, tmp_var, lhs_v);
                uint32_t lbl_rhs = spv_alloc_id(ctx);
                uint32_t lbl_mrg = spv_alloc_id(ctx);
                spv_op2(ctx->fn_code_buf, SPV_OP_SELECTION_MERGE, lbl_mrg, 0u);
                if (op == X3D_BIN_LOGICAL_AND) {
                    spv_op3(ctx->fn_code_buf, SPV_OP_BRANCH_CONDITIONAL, lhs_v, lbl_rhs, lbl_mrg);
                } else {
                    spv_op3(ctx->fn_code_buf, SPV_OP_BRANCH_CONDITIONAL, lhs_v, lbl_mrg, lbl_rhs);
                }
                spv_start_block(ctx, lbl_rhs);
                uint32_t rhs_v = spv_emit_expr(ctx, e->u.binary.rhs);
                spv_op2(ctx->fn_code_buf, SPV_OP_STORE, tmp_var, rhs_v);
                spv_op1(ctx->fn_code_buf, SPV_OP_BRANCH, lbl_mrg);
                spv_start_block(ctx, lbl_mrg);
                uint32_t res = spv_alloc_id(ctx);
                spv_op3(ctx->fn_code_buf, SPV_OP_LOAD, bool_spv, res, tmp_var);
                return res;
            }
            uint32_t lv = spv_emit_expr(ctx, e->u.binary.lhs);
            uint32_t rv = spv_emit_expr(ctx, e->u.binary.rhs);
            return spv_emit_binary_vals(ctx, op, e->type, lv, e->u.binary.lhs->type, rv, e->u.binary.rhs->type);
        }

        case X3D_EXPR_SELECT: {
            const X3dIrType *cty = &m->types[e->u.select.cond->type];
            if (cty->kind == X3D_TYPE_VEC) {
                uint32_t cv = spv_emit_expr(ctx, e->u.select.cond);
                uint32_t tv = spv_emit_expr(ctx, e->u.select.then_e);
                uint32_t fv = spv_emit_expr(ctx, e->u.select.else_e);
                uint32_t res = spv_alloc_id(ctx);
                spv_op5(ctx->fn_code_buf, SPV_OP_SELECT, res_spv, res, cv, tv, fv);
                return res;
            }
            bool is_void = (m->types[e->type].kind == X3D_TYPE_VOID);
            uint32_t tmp_var = is_void ? 0u : spv_alloc_local_var(ctx, res_spv);
            uint32_t cv = spv_convert_val(ctx, spv_emit_expr(ctx, e->u.select.cond),
                                          e->u.select.cond->type, m->t_bool);
            uint32_t lbl_t = spv_alloc_id(ctx);
            uint32_t lbl_f = spv_alloc_id(ctx);
            uint32_t lbl_m = spv_alloc_id(ctx);
            spv_op2(ctx->fn_code_buf, SPV_OP_SELECTION_MERGE, lbl_m, 0u);
            spv_op3(ctx->fn_code_buf, SPV_OP_BRANCH_CONDITIONAL, cv, lbl_t, lbl_f);

            spv_start_block(ctx, lbl_t);
            uint32_t tv = spv_emit_expr(ctx, e->u.select.then_e);
            if (!is_void) {
                tv = spv_convert_val(ctx, tv, e->u.select.then_e->type, e->type);
                spv_op2(ctx->fn_code_buf, SPV_OP_STORE, tmp_var, tv);
            }
            spv_op1(ctx->fn_code_buf, SPV_OP_BRANCH, lbl_m);

            spv_start_block(ctx, lbl_f);
            uint32_t fv = spv_emit_expr(ctx, e->u.select.else_e);
            if (!is_void) {
                fv = spv_convert_val(ctx, fv, e->u.select.else_e->type, e->type);
                spv_op2(ctx->fn_code_buf, SPV_OP_STORE, tmp_var, fv);
            }
            spv_op1(ctx->fn_code_buf, SPV_OP_BRANCH, lbl_m);

            spv_start_block(ctx, lbl_m);
            if (is_void) return 0u;
            uint32_t res = spv_alloc_id(ctx);
            spv_op3(ctx->fn_code_buf, SPV_OP_LOAD, res_spv, res, tmp_var);
            return res;
        }

        case X3D_EXPR_CALL_FUNC: {
            X3dFuncId fid = e->u.call_func.func_id;
            if (fid >= m->func_count) return 0u;
            const X3dIrFunc *callee = &m->funcs[fid];
            uint32_t pc = callee->param_count;
            uint32_t *cargs = NULL;
            SpvLVal *staged_lv = NULL;
            if (pc > 0u) {
                cargs = (uint32_t *)x3d_arena_alloc(&ctx->arena, (size_t)pc * sizeof(uint32_t), _Alignof(uint32_t));
                staged_lv = (SpvLVal *)x3d_arena_alloc(&ctx->arena, (size_t)pc * sizeof(SpvLVal), _Alignof(SpvLVal));
            }
            for (uint32_t i = 0u; i < pc; ++i) {
                X3dParamDir dir = callee->params[i].dir;
                X3dTypeId ptid = m->vars[callee->params[i].var_id].type;
                const X3dIrExpr *ae = (i < e->u.call_func.arg_count) ? e->u.call_func.args[i] : NULL;
                if (dir == X3D_PARAM_IN) {
                    cargs[i] = ae ? spv_convert_val(ctx, spv_emit_expr(ctx, ae), ae->type, ptid)
                                  : spv_zero_const_for_ir_type(ctx, ptid);
                } else {
                    uint32_t p_spv = spv_get_type(ctx, ptid, SPV_LAYOUT_NONE);
                    uint32_t stage_var = spv_alloc_local_var(ctx, p_spv);
                    if (ae) spv_eval_lval(ctx, ae, &staged_lv[i]);
                    if (dir == X3D_PARAM_INOUT && ae) {
                        uint32_t cur_v = spv_lval_load(ctx, &staged_lv[i]);
                        spv_op2(ctx->fn_code_buf, SPV_OP_STORE, stage_var, cur_v);
                    }
                    cargs[i] = stage_var;
                }
            }
            uint32_t call_res = spv_alloc_id(ctx);
            x3d_u32buf_push(ctx->fn_code_buf, ((pc + 4u) << 16) | SPV_OP_FUNCTION_CALL);
            x3d_u32buf_push(ctx->fn_code_buf, res_spv);
            x3d_u32buf_push(ctx->fn_code_buf, call_res);
            x3d_u32buf_push(ctx->fn_code_buf, ctx->func_ids[fid]);
            if (pc > 0u) x3d_u32buf_push_n(ctx->fn_code_buf, cargs, pc);

            for (uint32_t i = 0u; i < pc; ++i) {
                X3dParamDir dir = callee->params[i].dir;
                if ((dir == X3D_PARAM_OUT || dir == X3D_PARAM_INOUT) && i < e->u.call_func.arg_count) {
                    X3dTypeId ptid = m->vars[callee->params[i].var_id].type;
                    uint32_t p_spv = spv_get_type(ctx, ptid, SPV_LAYOUT_NONE);
                    uint32_t out_v = spv_alloc_id(ctx);
                    spv_op3(ctx->fn_code_buf, SPV_OP_LOAD, p_spv, out_v, cargs[i]);
                    spv_lval_store(ctx, &staged_lv[i], out_v);
                }
            }
            return call_res;
        }

        case X3D_EXPR_CALL_BUILTIN:
            return spv_emit_builtin(ctx, e);
    }
    return 0u;
}

static void spv_emit_vertex_position_epilogue(SpvCtx *ctx)
{
    if (!ctx->in_entry_func || !ctx->use_pos_shadow) return;
    if (ctx->pos_ir_var < ctx->m->var_count) {
        ctx->var_info[ctx->pos_ir_var].io_used = true;
    }
    uint32_t f32_spv = spv_type_f32(ctx);
    uint32_t vec4_spv = spv_type_vec(ctx, f32_spv, 4u);

    uint32_t pos = spv_alloc_id(ctx);
    spv_op3(ctx->fn_code_buf, SPV_OP_LOAD, vec4_spv, pos, ctx->pos_shadow_var_id);

    if (ctx->opts->flip_ndc_y) {
        uint32_t y  = spv_alloc_id(ctx);
        uint32_t ny = spv_alloc_id(ctx);
        uint32_t np = spv_alloc_id(ctx);
        spv_op4(ctx->fn_code_buf, SPV_OP_COMPOSITE_EXTRACT, f32_spv, y, pos, 1u);
        spv_op3(ctx->fn_code_buf, SPV_OP_F_NEGATE, f32_spv, ny, y);
        spv_op5(ctx->fn_code_buf, SPV_OP_COMPOSITE_INSERT, vec4_spv, np, ny, pos, 1u);
        pos = np;
    }

    if (ctx->opts->remap_depth_zero_to_one) {
        uint32_t z    = spv_alloc_id(ctx);
        uint32_t w    = spv_alloc_id(ctx);
        uint32_t zw   = spv_alloc_id(ctx);
        uint32_t nz   = spv_alloc_id(ctx);
        uint32_t np   = spv_alloc_id(ctx);
        uint32_t half = spv_const_f32(ctx, 0.5f);
        spv_op4(ctx->fn_code_buf, SPV_OP_COMPOSITE_EXTRACT, f32_spv, z, pos, 2u);
        spv_op4(ctx->fn_code_buf, SPV_OP_COMPOSITE_EXTRACT, f32_spv, w, pos, 3u);
        spv_op4(ctx->fn_code_buf, SPV_OP_F_ADD, f32_spv, zw, z, w);
        spv_op4(ctx->fn_code_buf, SPV_OP_F_MUL, f32_spv, nz, zw, half);
        spv_op5(ctx->fn_code_buf, SPV_OP_COMPOSITE_INSERT, vec4_spv, np, nz, pos, 2u);
        pos = np;
    }

    spv_op2(ctx->fn_code_buf, SPV_OP_STORE, ctx->pos_out_var_id, pos);
}

static bool spv_expr_splits_cfg(const X3dIrModule *m, const X3dIrExpr *e)
{
    if (!e) return false;
    switch (e->kind) {
        case X3D_EXPR_SELECT:
            return m->types[e->u.select.cond->type].kind != X3D_TYPE_VEC;
        case X3D_EXPR_BINARY:
            if ((e->u.binary.op == X3D_BIN_LOGICAL_AND || e->u.binary.op == X3D_BIN_LOGICAL_OR) &&
                m->types[e->type].kind == X3D_TYPE_BOOL) {
                return true;
            }
            return spv_expr_splits_cfg(m, e->u.binary.lhs) || spv_expr_splits_cfg(m, e->u.binary.rhs);
        case X3D_EXPR_UNARY:
            return spv_expr_splits_cfg(m, e->u.unary.arg);
        case X3D_EXPR_CAST:
            return spv_expr_splits_cfg(m, e->u.cast.arg);
        case X3D_EXPR_SWIZZLE:
            return spv_expr_splits_cfg(m, e->u.swizzle.base);
        case X3D_EXPR_MEMBER:
            return spv_expr_splits_cfg(m, e->u.member.base);
        case X3D_EXPR_INDEX:
            return spv_expr_splits_cfg(m, e->u.index.base) || spv_expr_splits_cfg(m, e->u.index.index);
        case X3D_EXPR_CONSTRUCT:
            for (uint32_t i = 0u; i < e->u.construct.arg_count; ++i) {
                if (spv_expr_splits_cfg(m, e->u.construct.args[i])) return true;
            }
            return false;
        case X3D_EXPR_CALL_FUNC:
            for (uint32_t i = 0u; i < e->u.call_func.arg_count; ++i) {
                if (spv_expr_splits_cfg(m, e->u.call_func.args[i])) return true;
            }
            return false;
        case X3D_EXPR_CALL_BUILTIN:
            for (uint32_t i = 0u; i < e->u.call_builtin.arg_count; ++i) {
                if (spv_expr_splits_cfg(m, e->u.call_builtin.args[i])) return true;
            }
            return false;
        default:
            return false;
    }
}

static X3dBinaryOp spv_assign_to_binop(X3dAssignOp aop)
{
    switch (aop) {
        case X3D_ASSIGN_ADD: return X3D_BIN_ADD;
        case X3D_ASSIGN_SUB: return X3D_BIN_SUB;
        case X3D_ASSIGN_MUL: return X3D_BIN_MUL;
        case X3D_ASSIGN_DIV: return X3D_BIN_DIV;
        case X3D_ASSIGN_MOD: return X3D_BIN_MOD;
        case X3D_ASSIGN_AND: return X3D_BIN_BIT_AND;
        case X3D_ASSIGN_OR:  return X3D_BIN_BIT_OR;
        case X3D_ASSIGN_XOR: return X3D_BIN_BIT_XOR;
        case X3D_ASSIGN_SHL: return X3D_BIN_SHL;
        case X3D_ASSIGN_SHR: return X3D_BIN_SHR;
        default:             return X3D_BIN_ADD;
    }
}

static void spv_emit_stmt(SpvCtx *ctx, const X3dIrStmt *s)
{
    if (!s || ctx->cur_block_id == 0u) return;
    const X3dIrModule *m = ctx->m;

    switch (s->kind) {
        case X3D_STMT_BLOCK:
            for (uint32_t i = 0u; i < s->u.block.count; ++i) {
                if (ctx->cur_block_id == 0u) break;
                spv_emit_stmt(ctx, s->u.block.stmts[i]);
            }
            break;

        case X3D_STMT_VAR_DECL: {
            X3dVarId vid = s->u.var_decl.var_id;
            if (vid >= m->var_count) break;
            SpvVarInfo *vi = &ctx->var_info[vid];
            if (vi->kind == SPV_VK_NONE) {
                uint32_t vspv = spv_get_type(ctx, m->vars[vid].type, SPV_LAYOUT_NONE);
                vi->kind = SPV_VK_PTR;
                vi->id = spv_alloc_local_var(ctx, vspv);
                vi->spv_sc = SPV_SC_FUNCTION;
                vi->layout = SPV_LAYOUT_NONE;
                vi->pointee_spv = vspv;
                if (m->vars[vid].name) spv_emit_name(ctx, vi->id, m->vars[vid].name);
            }
            const X3dIrExpr *ie = s->u.var_decl.init ? s->u.var_decl.init : m->vars[vid].init_expr;
            if (ie && vi->kind == SPV_VK_PTR) {
                uint32_t iv = spv_emit_expr(ctx, ie);
                iv = spv_convert_val(ctx, iv, ie->type, m->vars[vid].type);
                spv_op2(ctx->fn_code_buf, SPV_OP_STORE, vi->id, iv);
            }
            break;
        }

        case X3D_STMT_ASSIGN: {
            if (!s->u.assign.lhs || !s->u.assign.rhs) break;
            if (s->u.assign.op == X3D_ASSIGN_EQ) {
                uint32_t rv = spv_emit_expr(ctx, s->u.assign.rhs);
                rv = spv_convert_val(ctx, rv, s->u.assign.rhs->type, s->u.assign.lhs->type);
                SpvLVal lv;
                if (spv_eval_lval(ctx, s->u.assign.lhs, &lv)) {
                    spv_lval_store(ctx, &lv, rv);
                }
            } else {
                SpvLVal lv;
                if (spv_eval_lval(ctx, s->u.assign.lhs, &lv)) {
                    uint32_t old_v = spv_lval_load(ctx, &lv);
                    uint32_t rv = spv_emit_expr(ctx, s->u.assign.rhs);
                    X3dBinaryOp bop = spv_assign_to_binop(s->u.assign.op);
                    uint32_t new_v = spv_emit_binary_vals(ctx, bop, s->u.assign.lhs->type,
                                                          old_v, s->u.assign.lhs->type,
                                                          rv, s->u.assign.rhs->type);
                    spv_lval_store(ctx, &lv, new_v);
                }
            }
            break;
        }

        case X3D_STMT_IF: {
            uint32_t cv = spv_convert_val(ctx, spv_emit_expr(ctx, s->u.if_s.cond),
                                          s->u.if_s.cond->type, m->t_bool);
            uint32_t lbl_then  = spv_alloc_id(ctx);
            uint32_t lbl_merge = spv_alloc_id(ctx);
            uint32_t lbl_else  = s->u.if_s.else_s ? spv_alloc_id(ctx) : lbl_merge;

            spv_op2(ctx->fn_code_buf, SPV_OP_SELECTION_MERGE, lbl_merge, 0u);
            spv_op3(ctx->fn_code_buf, SPV_OP_BRANCH_CONDITIONAL, cv, lbl_then, lbl_else);
            ctx->cur_block_id = 0u;

            spv_start_block(ctx, lbl_then);
            spv_emit_stmt(ctx, s->u.if_s.then_s);
            if (ctx->cur_block_id != 0u) {
                spv_op1(ctx->fn_code_buf, SPV_OP_BRANCH, lbl_merge);
                ctx->cur_block_id = 0u;
            }

            if (s->u.if_s.else_s) {
                spv_start_block(ctx, lbl_else);
                spv_emit_stmt(ctx, s->u.if_s.else_s);
                if (ctx->cur_block_id != 0u) {
                    spv_op1(ctx->fn_code_buf, SPV_OP_BRANCH, lbl_merge);
                    ctx->cur_block_id = 0u;
                }
            }

            spv_start_block(ctx, lbl_merge);
            break;
        }

        case X3D_STMT_FOR:
        case X3D_STMT_WHILE: {
            bool is_for = (s->kind == X3D_STMT_FOR);
            if (is_for && s->u.for_s.init) {
                spv_emit_stmt(ctx, s->u.for_s.init);
                if (ctx->cur_block_id == 0u) break;
            }
            const X3dIrExpr *cond = is_for ? s->u.for_s.cond : s->u.loop_s.cond;
            const X3dIrExpr *step = is_for ? s->u.for_s.step : NULL;
            const X3dIrStmt *body = is_for ? s->u.for_s.body : s->u.loop_s.body;

            uint32_t lbl_hdr  = spv_alloc_id(ctx);
            uint32_t lbl_body = spv_alloc_id(ctx);
            uint32_t lbl_cont = spv_alloc_id(ctx);
            uint32_t lbl_mrg  = spv_alloc_id(ctx);

            spv_op1(ctx->fn_code_buf, SPV_OP_BRANCH, lbl_hdr);
            ctx->cur_block_id = 0u;

            spv_start_block(ctx, lbl_hdr);
            if (!cond) {
                spv_op3(ctx->fn_code_buf, SPV_OP_LOOP_MERGE, lbl_mrg, lbl_cont, 0u);
                spv_op1(ctx->fn_code_buf, SPV_OP_BRANCH, lbl_body);
                ctx->cur_block_id = 0u;
            } else if (!spv_expr_splits_cfg(m, cond)) {
                uint32_t cv = spv_convert_val(ctx, spv_emit_expr(ctx, cond), cond->type, m->t_bool);
                spv_op3(ctx->fn_code_buf, SPV_OP_LOOP_MERGE, lbl_mrg, lbl_cont, 0u);
                spv_op3(ctx->fn_code_buf, SPV_OP_BRANCH_CONDITIONAL, cv, lbl_body, lbl_mrg);
                ctx->cur_block_id = 0u;
            } else {
                uint32_t lbl_cond = spv_alloc_id(ctx);
                spv_op3(ctx->fn_code_buf, SPV_OP_LOOP_MERGE, lbl_mrg, lbl_cont, 0u);
                spv_op1(ctx->fn_code_buf, SPV_OP_BRANCH, lbl_cond);
                ctx->cur_block_id = 0u;
                spv_start_block(ctx, lbl_cond);
                uint32_t cv = spv_convert_val(ctx, spv_emit_expr(ctx, cond), cond->type, m->t_bool);
                spv_op3(ctx->fn_code_buf, SPV_OP_BRANCH_CONDITIONAL, cv, lbl_body, lbl_mrg);
                ctx->cur_block_id = 0u;
            }

            if (ctx->ctrl_depth < 64u) {
                ctx->ctrl_stack[ctx->ctrl_depth].break_label = lbl_mrg;
                ctx->ctrl_stack[ctx->ctrl_depth].continue_label = lbl_cont;
                ctx->ctrl_depth++;
            }

            spv_start_block(ctx, lbl_body);
            spv_emit_stmt(ctx, body);
            if (ctx->cur_block_id != 0u) {
                spv_op1(ctx->fn_code_buf, SPV_OP_BRANCH, lbl_cont);
                ctx->cur_block_id = 0u;
            }

            if (ctx->ctrl_depth > 0u) ctx->ctrl_depth--;

            spv_start_block(ctx, lbl_cont);
            if (step) (void)spv_emit_expr(ctx, step);
            spv_op1(ctx->fn_code_buf, SPV_OP_BRANCH, lbl_hdr);
            ctx->cur_block_id = 0u;

            spv_start_block(ctx, lbl_mrg);
            break;
        }

        case X3D_STMT_DO_WHILE: {
            uint32_t lbl_hdr  = spv_alloc_id(ctx);
            uint32_t lbl_body = spv_alloc_id(ctx);
            uint32_t lbl_cont = spv_alloc_id(ctx);
            uint32_t lbl_mrg  = spv_alloc_id(ctx);

            spv_op1(ctx->fn_code_buf, SPV_OP_BRANCH, lbl_hdr);
            ctx->cur_block_id = 0u;

            spv_start_block(ctx, lbl_hdr);
            spv_op3(ctx->fn_code_buf, SPV_OP_LOOP_MERGE, lbl_mrg, lbl_cont, 0u);
            spv_op1(ctx->fn_code_buf, SPV_OP_BRANCH, lbl_body);
            ctx->cur_block_id = 0u;

            if (ctx->ctrl_depth < 64u) {
                ctx->ctrl_stack[ctx->ctrl_depth].break_label = lbl_mrg;
                ctx->ctrl_stack[ctx->ctrl_depth].continue_label = lbl_cont;
                ctx->ctrl_depth++;
            }

            spv_start_block(ctx, lbl_body);
            spv_emit_stmt(ctx, s->u.loop_s.body);
            if (ctx->cur_block_id != 0u) {
                spv_op1(ctx->fn_code_buf, SPV_OP_BRANCH, lbl_cont);
                ctx->cur_block_id = 0u;
            }

            if (ctx->ctrl_depth > 0u) ctx->ctrl_depth--;

            spv_start_block(ctx, lbl_cont);
            uint32_t cv = s->u.loop_s.cond
                ? spv_convert_val(ctx, spv_emit_expr(ctx, s->u.loop_s.cond), s->u.loop_s.cond->type, m->t_bool)
                : spv_const_bool(ctx, true);
            spv_op3(ctx->fn_code_buf, SPV_OP_BRANCH_CONDITIONAL, cv, lbl_hdr, lbl_mrg);
            ctx->cur_block_id = 0u;

            spv_start_block(ctx, lbl_mrg);
            break;
        }

        case X3D_STMT_SWITCH: {
            uint32_t sel_id = spv_emit_expr(ctx, s->u.switch_s.selector);
            X3dIrTypeKind sk = spv_scalar_kind(m, s->u.switch_s.selector->type);
            if (sk != X3D_TYPE_I32 && sk != X3D_TYPE_U32) {
                sel_id = spv_convert_val(ctx, sel_id, s->u.switch_s.selector->type, m->t_i32);
            }

            uint32_t cc = s->u.switch_s.case_count;
            uint32_t lbl_mrg = spv_alloc_id(ctx);
            uint32_t *case_lbls = NULL;
            if (cc > 0u) {
                case_lbls = (uint32_t *)x3d_arena_alloc(&ctx->arena, (size_t)cc * sizeof(uint32_t), _Alignof(uint32_t));
            }
            uint32_t lbl_def = lbl_mrg;
            uint32_t non_def_count = 0u;
            for (uint32_t i = 0u; i < cc; ++i) {
                case_lbls[i] = spv_alloc_id(ctx);
                if (s->u.switch_s.cases[i].is_default) lbl_def = case_lbls[i];
                else non_def_count++;
            }

            spv_op2(ctx->fn_code_buf, SPV_OP_SELECTION_MERGE, lbl_mrg, 0u);
            x3d_u32buf_push(ctx->fn_code_buf, ((3u + 2u * non_def_count) << 16) | SPV_OP_SWITCH);
            x3d_u32buf_push(ctx->fn_code_buf, sel_id);
            x3d_u32buf_push(ctx->fn_code_buf, lbl_def);
            for (uint32_t i = 0u; i < cc; ++i) {
                if (!s->u.switch_s.cases[i].is_default) {
                    x3d_u32buf_push(ctx->fn_code_buf, (uint32_t)s->u.switch_s.cases[i].value);
                    x3d_u32buf_push(ctx->fn_code_buf, case_lbls[i]);
                }
            }
            ctx->cur_block_id = 0u;

            uint32_t enc_cont = 0u;
            for (uint32_t d = ctx->ctrl_depth; d > 0u; --d) {
                if (ctx->ctrl_stack[d - 1u].continue_label != 0u) {
                    enc_cont = ctx->ctrl_stack[d - 1u].continue_label;
                    break;
                }
            }
            if (ctx->ctrl_depth < 64u) {
                ctx->ctrl_stack[ctx->ctrl_depth].break_label = lbl_mrg;
                ctx->ctrl_stack[ctx->ctrl_depth].continue_label = enc_cont;
                ctx->ctrl_depth++;
            }

            for (uint32_t i = 0u; i < cc; ++i) {
                spv_start_block(ctx, case_lbls[i]);
                spv_emit_stmt(ctx, s->u.switch_s.cases[i].body);
                if (ctx->cur_block_id != 0u) {
                    uint32_t next_lbl = (i + 1u < cc) ? case_lbls[i + 1u] : lbl_mrg;
                    spv_op1(ctx->fn_code_buf, SPV_OP_BRANCH, next_lbl);
                    ctx->cur_block_id = 0u;
                }
            }

            if (ctx->ctrl_depth > 0u) ctx->ctrl_depth--;
            spv_start_block(ctx, lbl_mrg);
            break;
        }

        case X3D_STMT_BREAK:
            if (ctx->ctrl_depth > 0u) {
                spv_op1(ctx->fn_code_buf, SPV_OP_BRANCH, ctx->ctrl_stack[ctx->ctrl_depth - 1u].break_label);
                ctx->cur_block_id = 0u;
            }
            break;

        case X3D_STMT_CONTINUE:
            for (uint32_t d = ctx->ctrl_depth; d > 0u; --d) {
                if (ctx->ctrl_stack[d - 1u].continue_label != 0u) {
                    spv_op1(ctx->fn_code_buf, SPV_OP_BRANCH, ctx->ctrl_stack[d - 1u].continue_label);
                    ctx->cur_block_id = 0u;
                    break;
                }
            }
            break;

        case X3D_STMT_DISCARD:
            spv_emit_op(ctx->fn_code_buf, SPV_OP_KILL, NULL, 0u);
            ctx->cur_block_id = 0u;
            break;

        case X3D_STMT_RETURN: {
            const X3dIrFunc *fn = &m->funcs[ctx->cur_func_idx];
            if (s->u.ret.value && fn->return_type != m->t_void) {
                uint32_t rv = spv_emit_expr(ctx, s->u.ret.value);
                rv = spv_convert_val(ctx, rv, s->u.ret.value->type, fn->return_type);
                spv_op1(ctx->fn_code_buf, SPV_OP_RETURN_VALUE, rv);
            } else {
                spv_emit_vertex_position_epilogue(ctx);
                spv_emit_op(ctx->fn_code_buf, SPV_OP_RETURN, NULL, 0u);
            }
            ctx->cur_block_id = 0u;
            break;
        }

        case X3D_STMT_EXPR:
            if (s->u.expr_s.expr) {
                (void)spv_emit_expr(ctx, s->u.expr_s.expr);
            }
            break;
    }
}

static void spv_mark_reachable_func(SpvCtx *ctx, X3dFuncId fid);

static void spv_mark_reachable_expr(SpvCtx *ctx, const X3dIrExpr *e)
{
    if (!e) return;
    switch (e->kind) {
        case X3D_EXPR_SWIZZLE: spv_mark_reachable_expr(ctx, e->u.swizzle.base); break;
        case X3D_EXPR_MEMBER:  spv_mark_reachable_expr(ctx, e->u.member.base); break;
        case X3D_EXPR_INDEX:
            spv_mark_reachable_expr(ctx, e->u.index.base);
            spv_mark_reachable_expr(ctx, e->u.index.index);
            break;
        case X3D_EXPR_CONSTRUCT:
            for (uint32_t i = 0u; i < e->u.construct.arg_count; ++i) spv_mark_reachable_expr(ctx, e->u.construct.args[i]);
            break;
        case X3D_EXPR_CAST:   spv_mark_reachable_expr(ctx, e->u.cast.arg); break;
        case X3D_EXPR_UNARY:  spv_mark_reachable_expr(ctx, e->u.unary.arg); break;
        case X3D_EXPR_BINARY:
            spv_mark_reachable_expr(ctx, e->u.binary.lhs);
            spv_mark_reachable_expr(ctx, e->u.binary.rhs);
            break;
        case X3D_EXPR_SELECT:
            spv_mark_reachable_expr(ctx, e->u.select.cond);
            spv_mark_reachable_expr(ctx, e->u.select.then_e);
            spv_mark_reachable_expr(ctx, e->u.select.else_e);
            break;
        case X3D_EXPR_CALL_FUNC:
            spv_mark_reachable_func(ctx, e->u.call_func.func_id);
            for (uint32_t i = 0u; i < e->u.call_func.arg_count; ++i) spv_mark_reachable_expr(ctx, e->u.call_func.args[i]);
            break;
        case X3D_EXPR_CALL_BUILTIN:
            for (uint32_t i = 0u; i < e->u.call_builtin.arg_count; ++i) spv_mark_reachable_expr(ctx, e->u.call_builtin.args[i]);
            break;
        default:
            break;
    }
}

static void spv_mark_reachable_stmt(SpvCtx *ctx, const X3dIrStmt *s)
{
    if (!s) return;
    switch (s->kind) {
        case X3D_STMT_BLOCK:
            for (uint32_t i = 0u; i < s->u.block.count; ++i) spv_mark_reachable_stmt(ctx, s->u.block.stmts[i]);
            break;
        case X3D_STMT_VAR_DECL: spv_mark_reachable_expr(ctx, s->u.var_decl.init); break;
        case X3D_STMT_ASSIGN:
            spv_mark_reachable_expr(ctx, s->u.assign.lhs);
            spv_mark_reachable_expr(ctx, s->u.assign.rhs);
            break;
        case X3D_STMT_IF:
            spv_mark_reachable_expr(ctx, s->u.if_s.cond);
            spv_mark_reachable_stmt(ctx, s->u.if_s.then_s);
            spv_mark_reachable_stmt(ctx, s->u.if_s.else_s);
            break;
        case X3D_STMT_FOR:
            spv_mark_reachable_stmt(ctx, s->u.for_s.init);
            spv_mark_reachable_expr(ctx, s->u.for_s.cond);
            spv_mark_reachable_expr(ctx, s->u.for_s.step);
            spv_mark_reachable_stmt(ctx, s->u.for_s.body);
            break;
        case X3D_STMT_WHILE:
        case X3D_STMT_DO_WHILE:
            spv_mark_reachable_expr(ctx, s->u.loop_s.cond);
            spv_mark_reachable_stmt(ctx, s->u.loop_s.body);
            break;
        case X3D_STMT_SWITCH:
            spv_mark_reachable_expr(ctx, s->u.switch_s.selector);
            for (uint32_t i = 0u; i < s->u.switch_s.case_count; ++i) spv_mark_reachable_stmt(ctx, s->u.switch_s.cases[i].body);
            break;
        case X3D_STMT_RETURN: spv_mark_reachable_expr(ctx, s->u.ret.value); break;
        case X3D_STMT_EXPR:   spv_mark_reachable_expr(ctx, s->u.expr_s.expr); break;
        default: break;
    }
}

static void spv_mark_reachable_func(SpvCtx *ctx, X3dFuncId fid)
{
    if (fid >= ctx->m->func_count || ctx->func_reachable[fid]) return;
    ctx->func_reachable[fid] = 1u;
    spv_mark_reachable_stmt(ctx, ctx->m->funcs[fid].body);
}

static uint32_t spv_map_builtin(SpvCtx *ctx, X3dBuiltin b)
{
    switch (b) {
        case X3D_BUILTIN_POSITION:               return SPV_BI_POSITION;
        case X3D_BUILTIN_POINT_SIZE:             return SPV_BI_POINT_SIZE;
        case X3D_BUILTIN_VERTEX_INDEX:           return SPV_BI_VERTEX_INDEX;
        case X3D_BUILTIN_INSTANCE_INDEX:         return SPV_BI_INSTANCE_INDEX;
        case X3D_BUILTIN_FRAG_COORD:             return SPV_BI_FRAG_COORD;
        case X3D_BUILTIN_FRONT_FACING:           return SPV_BI_FRONT_FACING;
        case X3D_BUILTIN_POINT_COORD:            return SPV_BI_POINT_COORD;
        case X3D_BUILTIN_FRAG_DEPTH:             return SPV_BI_FRAG_DEPTH;
        case X3D_BUILTIN_SAMPLE_INDEX:           ctx->cap_sample_shading = true; return SPV_BI_SAMPLE_ID;
        case X3D_BUILTIN_SAMPLE_MASK:            return SPV_BI_SAMPLE_MASK;
        case X3D_BUILTIN_GLOBAL_INVOCATION_ID:   return SPV_BI_GLOBAL_INVOCATION_ID;
        case X3D_BUILTIN_LOCAL_INVOCATION_ID:    return SPV_BI_LOCAL_INVOCATION_ID;
        case X3D_BUILTIN_LOCAL_INVOCATION_INDEX: return SPV_BI_LOCAL_INVOCATION_INDEX;
        case X3D_BUILTIN_WORKGROUP_ID:           return SPV_BI_WORKGROUP_ID;
        case X3D_BUILTIN_NUM_WORKGROUPS:         return SPV_BI_NUM_WORKGROUPS;
        default:                                 return SPV_BI_POSITION;
    }
}

static bool spv_unwrapped_kind_is(const X3dIrModule *m, X3dTypeId tid, X3dIrTypeKind kind)
{
    while (tid < m->type_count && m->types[tid].kind == X3D_TYPE_ARRAY) {
        tid = m->types[tid].elem_type;
    }
    return tid < m->type_count && m->types[tid].kind == kind;
}

static void spv_setup_globals(SpvCtx *ctx)
{
    const X3dIrModule *m = ctx->m;

    /* 1. Default uniform block (set = 0, binding = 0) when refl->default_uniform_bytes > 0 */
    if (ctx->refl->default_uniform_bytes > 0u) {
        X3dVarId *def_vars = (X3dVarId *)x3d_arena_alloc(
            &ctx->arena, (size_t)(m->global_count + 1u) * sizeof(X3dVarId), _Alignof(X3dVarId));
        uint32_t def_cnt = 0u;
        for (uint32_t i = 0u; i < m->global_count; ++i) {
            X3dVarId gid = m->globals[i];
            if (gid >= m->var_count) continue;
            const X3dIrVar *v = &m->vars[gid];
            if (v->storage == X3D_STORAGE_UNIFORM_CONSTANT &&
                !spv_unwrapped_kind_is(m, v->type, X3D_TYPE_COMBINED_SAMPLER) &&
                !spv_unwrapped_kind_is(m, v->type, X3D_TYPE_TEXTURE) &&
                !spv_unwrapped_kind_is(m, v->type, X3D_TYPE_SAMPLER)) {
                def_vars[def_cnt++] = gid;
            }
        }
        if (def_cnt > 0u) {
            uint32_t *m_spv = (uint32_t *)x3d_arena_alloc(
                &ctx->arena, (size_t)def_cnt * sizeof(uint32_t), _Alignof(uint32_t));
            for (uint32_t k = 0u; k < def_cnt; ++k) {
                m_spv[k] = spv_get_type(ctx, m->vars[def_vars[k]].type, SPV_LAYOUT_STD140);
            }
            uint32_t st_id = spv_alloc_id(ctx);
            x3d_u32buf_push(&ctx->sec_types_globals, ((def_cnt + 2u) << 16) | SPV_OP_TYPE_STRUCT);
            x3d_u32buf_push(&ctx->sec_types_globals, st_id);
            x3d_u32buf_push_n(&ctx->sec_types_globals, m_spv, def_cnt);

            spv_emit_name(ctx, st_id, "X3dDefaultUniforms");
            spv_decorate0(ctx, st_id, SPV_DEC_BLOCK);
            for (uint32_t k = 0u; k < def_cnt; ++k) {
                const X3dIrVar *v = &m->vars[def_vars[k]];
                if (v->name) spv_emit_member_name(ctx, st_id, k, v->name);
                spv_decorate_struct_field_layout(ctx, st_id, k, v->type, v->byte_offset, false, SPV_LAYOUT_STD140);
                SpvVarInfo *vi = &ctx->var_info[def_vars[k]];
                vi->kind = SPV_VK_DEFAULT_UNIF;
                vi->aux_id = k;
                vi->spv_sc = SPV_SC_UNIFORM;
                vi->layout = SPV_LAYOUT_STD140;
                vi->pointee_spv = m_spv[k];
            }
            uint32_t ptr_ty = spv_type_ptr(ctx, SPV_SC_UNIFORM, st_id);
            uint32_t ubo_vid = spv_alloc_id(ctx);
            spv_op3(&ctx->sec_types_globals, SPV_OP_VARIABLE, ptr_ty, ubo_vid, SPV_SC_UNIFORM);
            spv_emit_name(ctx, ubo_vid, "x3d_default_ubo");
            spv_decorate1(ctx, ubo_vid, SPV_DEC_DESCRIPTOR_SET, 0u);
            spv_decorate1(ctx, ubo_vid, SPV_DEC_BINDING, 0u);
            ctx->def_ubo_var_id = ubo_vid;
            ctx->def_ubo_struct_spv = st_id;
        }
    }

    /* 2. All remaining module globals */
    for (uint32_t i = 0u; i < m->global_count; ++i) {
        X3dVarId gid = m->globals[i];
        if (gid >= m->var_count) continue;
        const X3dIrVar *v = &m->vars[gid];
        SpvVarInfo *vi = &ctx->var_info[gid];
        if (vi->kind != SPV_VK_NONE) continue;

        if (v->is_const && v->storage == X3D_STORAGE_PRIVATE && v->init_expr) {
            vi->kind = SPV_VK_CONST_EXPR;
            continue;
        }

        if (v->storage == X3D_STORAGE_UNIFORM_CONSTANT) {
            if (spv_unwrapped_kind_is(m, v->type, X3D_TYPE_COMBINED_SAMPLER)) {
                uint32_t tslot = (v->texture_slot >= 0) ? (uint32_t)v->texture_slot : 0u;
                uint32_t sslot = (v->sampler_slot >= 0) ? (uint32_t)v->sampler_slot : 0u;
                uint32_t img_spv = spv_get_image_res_type(ctx, v->type);
                uint32_t smp_spv = spv_get_sampler_res_type(ctx, v->type);
                uint32_t img_ptr = spv_type_ptr(ctx, SPV_SC_UNIFORM_CONSTANT, img_spv);
                uint32_t smp_ptr = spv_type_ptr(ctx, SPV_SC_UNIFORM_CONSTANT, smp_spv);
                uint32_t img_vid = spv_alloc_id(ctx);
                uint32_t smp_vid = spv_alloc_id(ctx);
                spv_op3(&ctx->sec_types_globals, SPV_OP_VARIABLE, img_ptr, img_vid, SPV_SC_UNIFORM_CONSTANT);
                spv_op3(&ctx->sec_types_globals, SPV_OP_VARIABLE, smp_ptr, smp_vid, SPV_SC_UNIFORM_CONSTANT);
                if (v->name) spv_emit_name(ctx, img_vid, v->name);
                spv_decorate1(ctx, img_vid, SPV_DEC_DESCRIPTOR_SET, 0u);
                spv_decorate1(ctx, img_vid, SPV_DEC_BINDING, 32u + tslot);
                spv_decorate1(ctx, smp_vid, SPV_DEC_DESCRIPTOR_SET, 0u);
                spv_decorate1(ctx, smp_vid, SPV_DEC_BINDING, 48u + sslot);
                vi->kind = SPV_VK_COMBINED_SAMP;
                vi->id = img_vid;
                vi->aux_id = smp_vid;
                vi->spv_sc = SPV_SC_UNIFORM_CONSTANT;
                vi->pointee_spv = img_spv;
                vi->samp_spv = smp_spv;
            } else if (spv_unwrapped_kind_is(m, v->type, X3D_TYPE_TEXTURE)) {
                uint32_t tslot = (v->texture_slot >= 0) ? (uint32_t)v->texture_slot : 0u;
                uint32_t img_spv = spv_get_image_res_type(ctx, v->type);
                uint32_t img_ptr = spv_type_ptr(ctx, SPV_SC_UNIFORM_CONSTANT, img_spv);
                uint32_t img_vid = spv_alloc_id(ctx);
                spv_op3(&ctx->sec_types_globals, SPV_OP_VARIABLE, img_ptr, img_vid, SPV_SC_UNIFORM_CONSTANT);
                if (v->name) spv_emit_name(ctx, img_vid, v->name);
                spv_decorate1(ctx, img_vid, SPV_DEC_DESCRIPTOR_SET, 0u);
                spv_decorate1(ctx, img_vid, SPV_DEC_BINDING, 32u + tslot);
                if (v->read_only && m->types[v->type].is_storage_tex) {
                    spv_decorate0(ctx, img_vid, SPV_DEC_NON_WRITABLE);
                }
                vi->kind = SPV_VK_PTR;
                vi->id = img_vid;
                vi->spv_sc = SPV_SC_UNIFORM_CONSTANT;
                vi->pointee_spv = img_spv;
            } else if (spv_unwrapped_kind_is(m, v->type, X3D_TYPE_SAMPLER)) {
                uint32_t sslot = (v->sampler_slot >= 0) ? (uint32_t)v->sampler_slot : 0u;
                uint32_t smp_spv = spv_get_sampler_res_type(ctx, v->type);
                uint32_t smp_ptr = spv_type_ptr(ctx, SPV_SC_UNIFORM_CONSTANT, smp_spv);
                uint32_t smp_vid = spv_alloc_id(ctx);
                spv_op3(&ctx->sec_types_globals, SPV_OP_VARIABLE, smp_ptr, smp_vid, SPV_SC_UNIFORM_CONSTANT);
                if (v->name) spv_emit_name(ctx, smp_vid, v->name);
                spv_decorate1(ctx, smp_vid, SPV_DEC_DESCRIPTOR_SET, 0u);
                spv_decorate1(ctx, smp_vid, SPV_DEC_BINDING, 48u + sslot);
                vi->kind = SPV_VK_PTR;
                vi->id = smp_vid;
                vi->spv_sc = SPV_SC_UNIFORM_CONSTANT;
                vi->pointee_spv = smp_spv;
            }
            continue;
        }

        if (v->storage == X3D_STORAGE_UNIFORM || v->storage == X3D_STORAGE_STORAGE) {
            bool is_ssbo = (v->storage == X3D_STORAGE_STORAGE);
            uint32_t sc = is_ssbo ? SPV_SC_STORAGE_BUFFER : SPV_SC_UNIFORM;
            SpvLayout lay = is_ssbo ? SPV_LAYOUT_STD430 : SPV_LAYOUT_STD140;
            uint32_t bind = 1u + v->group * 8u + v->binding;
            const X3dIrType *vty = &m->types[v->type];
            uint32_t blk_st = 0u;
            if (vty->kind == X3D_TYPE_STRUCT) {
                blk_st = spv_emit_struct_type(ctx, vty, lay, true, is_ssbo && v->read_only);
                vi->kind = SPV_VK_PTR;
            } else {
                uint32_t f_spv = spv_get_type(ctx, v->type, lay);
                blk_st = spv_alloc_id(ctx);
                spv_op2(&ctx->sec_types_globals, SPV_OP_TYPE_STRUCT, blk_st, f_spv);
                spv_decorate0(ctx, blk_st, SPV_DEC_BLOCK);
                spv_decorate_struct_field_layout(ctx, blk_st, 0u, v->type, 0u, false, lay);
                if (is_ssbo && v->read_only) spv_member_decorate0(ctx, blk_st, 0u, SPV_DEC_NON_WRITABLE);
                vi->kind = SPV_VK_WRAPPED_BLOCK;
            }
            uint32_t ptr_ty = spv_type_ptr(ctx, sc, blk_st);
            uint32_t vid = spv_alloc_id(ctx);
            spv_op3(&ctx->sec_types_globals, SPV_OP_VARIABLE, ptr_ty, vid, sc);
            if (v->name) spv_emit_name(ctx, vid, v->name);
            spv_decorate1(ctx, vid, SPV_DEC_DESCRIPTOR_SET, 0u);
            spv_decorate1(ctx, vid, SPV_DEC_BINDING, bind);
            if (is_ssbo && v->read_only) spv_decorate0(ctx, vid, SPV_DEC_NON_WRITABLE);
            vi->id = vid;
            vi->spv_sc = sc;
            vi->layout = lay;
            vi->pointee_spv = blk_st;
            continue;
        }

        if (v->storage == X3D_STORAGE_STAGE_IN || v->storage == X3D_STORAGE_STAGE_OUT) {
            uint32_t sc = (v->storage == X3D_STORAGE_STAGE_IN) ? SPV_SC_INPUT : SPV_SC_OUTPUT;
            bool wrap_smask = (v->builtin == X3D_BUILTIN_SAMPLE_MASK && m->types[v->type].kind != X3D_TYPE_ARRAY);
            uint32_t val_spv = wrap_smask
                ? spv_type_array_strided(ctx, spv_get_type(ctx, v->type, SPV_LAYOUT_NONE), 1u, 0u)
                : spv_get_type(ctx, v->type, SPV_LAYOUT_NONE);
            uint32_t ptr_ty = spv_type_ptr(ctx, sc, val_spv);
            uint32_t vid = spv_alloc_id(ctx);
            spv_op3(&ctx->sec_types_globals, SPV_OP_VARIABLE, ptr_ty, vid, sc);
            if (v->name) spv_emit_name(ctx, vid, v->name);

            if (v->builtin != X3D_BUILTIN_NONE) {
                spv_decorate1(ctx, vid, SPV_DEC_BUILTIN, spv_map_builtin(ctx, v->builtin));
            } else {
                uint32_t loc = (v->location >= 0) ? (uint32_t)v->location : 0u;
                spv_decorate1(ctx, vid, SPV_DEC_LOCATION, loc);
            }
            X3dIrTypeKind sk = spv_scalar_kind(m, v->type);
            if (v->interp == X3D_INTERP_FLAT ||
                (ctx->opts->stage == X3D_STAGE_FRAGMENT && sc == SPV_SC_INPUT &&
                 (sk == X3D_TYPE_I32 || sk == X3D_TYPE_U32))) {
                spv_decorate0(ctx, vid, SPV_DEC_FLAT);
            } else if (v->interp == X3D_INTERP_CENTROID) {
                spv_decorate0(ctx, vid, SPV_DEC_CENTROID);
            }
            if (v->invariant) {
                spv_decorate0(ctx, vid, SPV_DEC_INVARIANT);
            }

            if (ctx->opts->stage == X3D_STAGE_VERTEX && sc == SPV_SC_OUTPUT &&
                v->builtin == X3D_BUILTIN_POSITION &&
                (ctx->opts->flip_ndc_y || ctx->opts->remap_depth_zero_to_one)) {
                uint32_t sh_ptr = spv_type_ptr(ctx, SPV_SC_PRIVATE, val_spv);
                uint32_t sh_vid = spv_alloc_id(ctx);
                uint32_t sh_init = spv_const_null(ctx, val_spv);
                spv_op4(&ctx->sec_types_globals, SPV_OP_VARIABLE, sh_ptr, sh_vid, SPV_SC_PRIVATE, sh_init);
                spv_emit_name(ctx, sh_vid, "x3d_pos_shadow");
                ctx->use_pos_shadow = true;
                ctx->pos_ir_var = gid;
                ctx->pos_out_var_id = vid;
                ctx->pos_shadow_var_id = sh_vid;
                vi->kind = SPV_VK_PTR;
                vi->id = sh_vid;
                vi->aux_id = vid;
                vi->spv_sc = SPV_SC_PRIVATE;
                vi->pointee_spv = val_spv;
                vi->is_io_var = true;
            } else {
                vi->kind = wrap_smask ? SPV_VK_SAMPLE_MASK : SPV_VK_PTR;
                vi->id = vid;
                vi->aux_id = vid;
                vi->spv_sc = sc;
                vi->pointee_spv = val_spv;
                vi->is_io_var = true;
            }
            continue;
        }

        if (v->storage == X3D_STORAGE_PRIVATE || v->storage == X3D_STORAGE_WORKGROUP) {
            uint32_t sc = (v->storage == X3D_STORAGE_WORKGROUP) ? SPV_SC_WORKGROUP : SPV_SC_PRIVATE;
            uint32_t val_spv = spv_get_type(ctx, v->type, SPV_LAYOUT_NONE);
            uint32_t ptr_ty = spv_type_ptr(ctx, sc, val_spv);
            uint32_t vid = spv_alloc_id(ctx);
            if (sc == SPV_SC_PRIVATE && v->init_expr) {
                uint32_t cid = spv_try_emit_const_expr(ctx, v->init_expr);
                if (!cid) cid = spv_zero_const_for_ir_type(ctx, v->type);
                spv_op4(&ctx->sec_types_globals, SPV_OP_VARIABLE, ptr_ty, vid, sc, cid);
            } else {
                spv_op3(&ctx->sec_types_globals, SPV_OP_VARIABLE, ptr_ty, vid, sc);
            }
            if (v->name) spv_emit_name(ctx, vid, v->name);
            vi->kind = SPV_VK_PTR;
            vi->id = vid;
            vi->spv_sc = sc;
            vi->pointee_spv = val_spv;
        }
    }
}

static void spv_emit_function(SpvCtx *ctx, X3dFuncId fid)
{
    const X3dIrModule *m = ctx->m;
    const X3dIrFunc *fn = &m->funcs[fid];
    bool is_entry = (fid == m->entry_func);

    ctx->cur_func_idx = fid;
    ctx->in_entry_func = is_entry;
    ctx->ctrl_depth = 0u;

    X3dU32Buf fn_prolog, fn_vars, fn_code;
    x3d_u32buf_init(&fn_prolog, &ctx->alloc);
    x3d_u32buf_init(&fn_vars, &ctx->alloc);
    x3d_u32buf_init(&fn_code, &ctx->alloc);
    ctx->fn_vars_buf = &fn_vars;
    ctx->fn_code_buf = &fn_code;

    uint32_t ret_spv = is_entry ? spv_type_void(ctx) : spv_get_type(ctx, fn->return_type, SPV_LAYOUT_NONE);
    uint32_t pc = is_entry ? 0u : fn->param_count;
    uint32_t *p_spv = NULL;
    if (pc > 0u) {
        p_spv = (uint32_t *)x3d_arena_alloc(&ctx->arena, (size_t)pc * sizeof(uint32_t), _Alignof(uint32_t));
        for (uint32_t i = 0u; i < pc; ++i) {
            X3dTypeId ptid = m->vars[fn->params[i].var_id].type;
            uint32_t val_spv = spv_get_type(ctx, ptid, SPV_LAYOUT_NONE);
            p_spv[i] = (fn->params[i].dir == X3D_PARAM_IN) ? val_spv : spv_type_ptr(ctx, SPV_SC_FUNCTION, val_spv);
        }
    }

    uint32_t fn_ty = spv_type_func(ctx, ret_spv, p_spv, pc);
    uint32_t fn_id = ctx->func_ids[fid];
    spv_emit_name(ctx, fn_id, is_entry ? "main" : (fn->name ? fn->name : "fn"));
    spv_op4(&fn_prolog, SPV_OP_FUNCTION, ret_spv, fn_id, 0u, fn_ty);

    for (uint32_t i = 0u; i < pc; ++i) {
        X3dVarId pvid = fn->params[i].var_id;
        X3dTypeId ptid = m->vars[pvid].type;
        const X3dIrType *pty = &m->types[ptid];
        uint32_t param_id = spv_alloc_id(ctx);
        spv_op2(&fn_prolog, SPV_OP_FUNCTION_PARAMETER, p_spv[i], param_id);
        if (m->vars[pvid].name) spv_emit_name(ctx, param_id, m->vars[pvid].name);

        SpvVarInfo *vi = &ctx->var_info[pvid];
        bool is_opaque = (pty->kind == X3D_TYPE_TEXTURE ||
                          pty->kind == X3D_TYPE_SAMPLER ||
                          pty->kind == X3D_TYPE_COMBINED_SAMPLER);
        if (fn->params[i].dir != X3D_PARAM_IN) {
            vi->kind = SPV_VK_PTR;
            vi->id = param_id;
            vi->spv_sc = SPV_SC_FUNCTION;
            vi->pointee_spv = spv_get_type(ctx, ptid, SPV_LAYOUT_NONE);
        } else if (is_opaque) {
            vi->kind = SPV_VK_VALUE;
            vi->id = param_id;
        } else {
            uint32_t val_spv = p_spv[i];
            uint32_t loc_var = spv_alloc_local_var(ctx, val_spv);
            spv_op2(&fn_code, SPV_OP_STORE, loc_var, param_id);
            vi->kind = SPV_VK_PTR;
            vi->id = loc_var;
            vi->spv_sc = SPV_SC_FUNCTION;
            vi->pointee_spv = val_spv;
        }
    }

    uint32_t entry_lbl = spv_alloc_id(ctx);
    spv_op1(&fn_prolog, SPV_OP_LABEL, entry_lbl);
    ctx->cur_block_id = entry_lbl;

    /* Pre-declare all registered Function locals at top of entry block */
    for (uint32_t i = 0u; i < fn->local_count; ++i) {
        X3dVarId lvid = fn->locals[i];
        if (lvid >= m->var_count || ctx->var_info[lvid].kind != SPV_VK_NONE) continue;
        uint32_t lspv = spv_get_type(ctx, m->vars[lvid].type, SPV_LAYOUT_NONE);
        uint32_t loc_id = spv_alloc_local_var(ctx, lspv);
        if (m->vars[lvid].name) spv_emit_name(ctx, loc_id, m->vars[lvid].name);
        ctx->var_info[lvid].kind = SPV_VK_PTR;
        ctx->var_info[lvid].id = loc_id;
        ctx->var_info[lvid].spv_sc = SPV_SC_FUNCTION;
        ctx->var_info[lvid].pointee_spv = lspv;
    }

    /* Runtime initializers for non-const Private globals at start of main */
    if (is_entry) {
        for (uint32_t i = 0u; i < m->global_count; ++i) {
            X3dVarId gid = m->globals[i];
            if (gid >= m->var_count) continue;
            const X3dIrVar *gv = &m->vars[gid];
            if (gv->storage == X3D_STORAGE_PRIVATE && !gv->is_const && gv->init_expr &&
                spv_try_emit_const_expr(ctx, gv->init_expr) == 0u &&
                ctx->var_info[gid].kind == SPV_VK_PTR) {
                uint32_t iv = spv_emit_expr(ctx, gv->init_expr);
                iv = spv_convert_val(ctx, iv, gv->init_expr->type, gv->type);
                spv_op2(&fn_code, SPV_OP_STORE, ctx->var_info[gid].id, iv);
            }
        }
    }

    spv_emit_stmt(ctx, fn->body);

    if (ctx->cur_block_id != 0u) {
        if (is_entry || fn->return_type == m->t_void) {
            spv_emit_vertex_position_epilogue(ctx);
            spv_emit_op(&fn_code, SPV_OP_RETURN, NULL, 0u);
        } else {
            uint32_t z = spv_zero_const_for_ir_type(ctx, fn->return_type);
            spv_op1(&fn_code, SPV_OP_RETURN_VALUE, z);
        }
        ctx->cur_block_id = 0u;
    }

    spv_emit_op(&fn_code, SPV_OP_FUNCTION_END, NULL, 0u);

    if (fn_prolog.oom || fn_vars.oom || fn_code.oom) ctx->status = X3D_ERR_NOMEM;
    x3d_u32buf_push_n(&ctx->sec_funcs, fn_prolog.words, fn_prolog.count);
    x3d_u32buf_push_n(&ctx->sec_funcs, fn_vars.words, fn_vars.count);
    x3d_u32buf_push_n(&ctx->sec_funcs, fn_code.words, fn_code.count);

    x3d_u32buf_free(&fn_prolog);
    x3d_u32buf_free(&fn_vars);
    x3d_u32buf_free(&fn_code);
}

X3dStatus x3d_emit_spirv(const X3dIrModule *m, const X3dCompileOptions *opts,
                         const X3dShaderReflection *refl, const X3dAllocator *out_alloc,
                         X3dCompileResult *out_res)
{
    if (!m || !opts || !refl || !out_res) return X3D_ERR_INVALID_ARG;
    if (m->entry_func >= m->func_count) return X3D_ERR_COMPILE;

    X3dAllocator al = (out_alloc && out_alloc->alloc && out_alloc->free_fn)
                      ? *out_alloc : x3d_default_allocator();
    if (!out_res->alloc.alloc) out_res->alloc = al;
    out_res->target_lang = X3D_TARGET_SPIRV;
    out_res->stage = opts->stage;
    strcpy(out_res->entry_name, "main");

    SpvCtx ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.m = m;
    ctx.opts = opts;
    ctx.refl = refl;
    ctx.alloc = al;
    ctx.status = X3D_OK;
    ctx.next_id = 1u;
    ctx.ext_glsl_id = spv_alloc_id(&ctx);
    ctx.cap_deriv_ctrl = refl->uses_derivatives;
    ctx.pos_ir_var = X3D_INVALID_ID;

    x3d_arena_init(&ctx.arena, &al, 32768u);
    x3d_u32buf_init(&ctx.sec_debug, &al);
    x3d_u32buf_init(&ctx.sec_decor, &al);
    x3d_u32buf_init(&ctx.sec_types_globals, &al);
    x3d_u32buf_init(&ctx.sec_funcs, &al);

    for (uint32_t l = 0u; l < 3u; ++l) {
        ctx.ir_type_map[l] = (uint32_t *)x3d_arena_alloc(
            &ctx.arena, (size_t)(m->type_count + 1u) * sizeof(uint32_t), _Alignof(uint32_t));
    }
    ctx.var_info = (SpvVarInfo *)x3d_arena_alloc(
        &ctx.arena, (size_t)(m->var_count + 1u) * sizeof(SpvVarInfo), _Alignof(SpvVarInfo));
    ctx.func_ids = (uint32_t *)x3d_arena_alloc(
        &ctx.arena, (size_t)(m->func_count + 1u) * sizeof(uint32_t), _Alignof(uint32_t));
    ctx.func_reachable = (uint8_t *)x3d_arena_alloc(&ctx.arena, (size_t)(m->func_count + 1u), 1u);

    spv_mark_reachable_func(&ctx, m->entry_func);
    for (uint32_t fi = 0u; fi < m->func_count; ++fi) {
        ctx.func_ids[fi] = spv_alloc_id(&ctx);
    }

    spv_setup_globals(&ctx);

    /* Emit helper functions first, then entry function */
    for (uint32_t fi = 0u; fi < m->func_count; ++fi) {
        if (fi != m->entry_func && ctx.func_reachable[fi]) {
            spv_emit_function(&ctx, fi);
        }
    }
    spv_emit_function(&ctx, m->entry_func);

    /* Assemble final SPIR-V 1.3 binary stream in strict section order */
    X3dU32Buf out_buf;
    x3d_u32buf_init(&out_buf, &al);

    /* 1. 5-word SPIR-V 1.3 Header */
    uint32_t hdr[5] = {SPV_MAGIC_NUMBER, SPV_VERSION_1_3, SPV_GENERATOR_X3D, ctx.next_id, 0u};
    x3d_u32buf_push_n(&out_buf, hdr, 5u);

    /* 2. OpCapability */
    spv_op1(&out_buf, SPV_OP_CAPABILITY, SPV_CAP_SHADER);
    if (ctx.cap_image_query)    spv_op1(&out_buf, SPV_OP_CAPABILITY, SPV_CAP_IMAGE_QUERY);
    if (ctx.cap_deriv_ctrl)     spv_op1(&out_buf, SPV_OP_CAPABILITY, SPV_CAP_DERIVATIVE_CONTROL);
    if (ctx.cap_sample_shading) spv_op1(&out_buf, SPV_OP_CAPABILITY, SPV_CAP_SAMPLE_RATE_SHADING);

    /* 3. OpExtInstImport "GLSL.std.450" */
    const char *ext_name = "GLSL.std.450";
    x3d_u32buf_push(&out_buf, ((2u + spv_str_word_len(ext_name)) << 16) | SPV_OP_EXT_INST_IMPORT);
    x3d_u32buf_push(&out_buf, ctx.ext_glsl_id);
    x3d_u32buf_push_str(&out_buf, ext_name);

    /* 4. OpMemoryModel Logical GLSL450 */
    spv_op2(&out_buf, SPV_OP_MEMORY_MODEL, SPV_ADDR_LOGICAL, SPV_MEM_GLSL450);

    /* 5. OpEntryPoint listing all referenced Input/Output interface global variables */
    uint32_t *io_ids = (uint32_t *)x3d_arena_alloc(
        &ctx.arena, (size_t)(m->global_count + 1u) * sizeof(uint32_t), _Alignof(uint32_t));
    uint32_t io_cnt = 0u;
    for (uint32_t i = 0u; i < m->global_count; ++i) {
        X3dVarId gid = m->globals[i];
        if (gid >= m->var_count) continue;
        const SpvVarInfo *vi = &ctx.var_info[gid];
        if (vi->is_io_var && vi->io_used) {
            io_ids[io_cnt++] = vi->aux_id;
        }
    }
    uint32_t exec_model = SPV_EXEC_MODEL_VERTEX;
    if (opts->stage == X3D_STAGE_FRAGMENT) exec_model = SPV_EXEC_MODEL_FRAGMENT;
    else if (opts->stage == X3D_STAGE_COMPUTE) exec_model = SPV_EXEC_MODEL_GLCOMPUTE;

    uint32_t entry_fn_id = ctx.func_ids[m->entry_func];
    uint32_t ep_wc = 3u + spv_str_word_len("main") + io_cnt;
    x3d_u32buf_push(&out_buf, (ep_wc << 16) | SPV_OP_ENTRY_POINT);
    x3d_u32buf_push(&out_buf, exec_model);
    x3d_u32buf_push(&out_buf, entry_fn_id);
    x3d_u32buf_push_str(&out_buf, "main");
    if (io_cnt > 0u) x3d_u32buf_push_n(&out_buf, io_ids, io_cnt);

    /* 6. OpExecutionMode */
    if (opts->stage == X3D_STAGE_FRAGMENT) {
        spv_op2(&out_buf, SPV_OP_EXECUTION_MODE, entry_fn_id, SPV_EXEC_MODE_ORIGIN_UPPER_LEFT);
        if (refl->writes_frag_depth) {
            spv_op2(&out_buf, SPV_OP_EXECUTION_MODE, entry_fn_id, SPV_EXEC_MODE_DEPTH_REPLACING);
        }
    } else if (opts->stage == X3D_STAGE_COMPUTE) {
        const X3dIrFunc *ef = &m->funcs[m->entry_func];
        uint32_t wx = refl->workgroup_size[0] ? refl->workgroup_size[0] : (ef->workgroup_size[0] ? ef->workgroup_size[0] : 1u);
        uint32_t wy = refl->workgroup_size[1] ? refl->workgroup_size[1] : (ef->workgroup_size[1] ? ef->workgroup_size[1] : 1u);
        uint32_t wz = refl->workgroup_size[2] ? refl->workgroup_size[2] : (ef->workgroup_size[2] ? ef->workgroup_size[2] : 1u);
        spv_op5(&out_buf, SPV_OP_EXECUTION_MODE, entry_fn_id, SPV_EXEC_MODE_LOCAL_SIZE, wx, wy, wz);
    }

    /* 7..10. Debug Names, Decorations, Types/Constants/Globals, and Functions */
    x3d_u32buf_push_n(&out_buf, ctx.sec_debug.words, ctx.sec_debug.count);
    x3d_u32buf_push_n(&out_buf, ctx.sec_decor.words, ctx.sec_decor.count);
    x3d_u32buf_push_n(&out_buf, ctx.sec_types_globals.words, ctx.sec_types_globals.count);
    x3d_u32buf_push_n(&out_buf, ctx.sec_funcs.words, ctx.sec_funcs.count);

    bool any_oom = (ctx.status != X3D_OK) || out_buf.oom ||
                   ctx.sec_debug.oom || ctx.sec_decor.oom ||
                   ctx.sec_types_globals.oom || ctx.sec_funcs.oom;

    x3d_u32buf_free(&ctx.sec_debug);
    x3d_u32buf_free(&ctx.sec_decor);
    x3d_u32buf_free(&ctx.sec_types_globals);
    x3d_u32buf_free(&ctx.sec_funcs);
    x3d_arena_destroy(&ctx.arena);

    if (any_oom) {
        x3d_u32buf_free(&out_buf);
        return X3D_ERR_NOMEM;
    }

    /* Shrink buffer capacity to exact word count so custom size-tracking allocators observe 0 slack */
    if (out_buf.words && out_buf.cap > out_buf.count && out_buf.count > 0u) {
        uint32_t *shrunk = (uint32_t *)x3d_realloc(&out_buf.alloc, out_buf.words,
                                                   out_buf.cap * sizeof(uint32_t),
                                                   out_buf.count * sizeof(uint32_t));
        if (shrunk) {
            out_buf.words = shrunk;
            out_buf.cap = out_buf.count;
        }
    }

    out_res->spirv_words = x3d_u32buf_detach(&out_buf, &out_res->spirv_word_count);
    return out_res->spirv_words ? X3D_OK : X3D_ERR_NOMEM;
}
