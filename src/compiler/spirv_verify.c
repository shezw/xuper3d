/* xuper3d | Structural, Section, CFG & SSA Dominance Binary SPIR-V Validator | 2026-12-31
 * @link: https://shezw.com | @author: shezw | @email: hello@shezw.com */
#include "xuper3d/x3d_compiler.h"
#include <stdio.h>
#include <string.h>

enum {
    SPV_MAGIC = 0x07230203u,
    SPV_MAX_BOUND = (1u << 20)
};

enum {
    SEC_CAPABILITY    = 0,
    SEC_EXTENSION     = 1,
    SEC_EXT_IMPORT    = 2,
    SEC_MEMORY_MODEL  = 3,
    SEC_ENTRY_POINT   = 4,
    SEC_EXEC_MODE     = 5,
    SEC_DEBUG_SOURCE  = 6,
    SEC_DEBUG_NAME    = 7,
    SEC_ANNOTATION    = 8,
    SEC_TYPES_GLOBALS = 9,
    SEC_FUNCTIONS     = 10
};

enum {
    IDK_NONE       = 0,
    IDK_TYPE       = 1,
    IDK_CONST      = 2,
    IDK_GLOBAL_VAR = 3,
    IDK_LOCAL_VAR  = 4,
    IDK_FUNC       = 5,
    IDK_LABEL      = 6,
    IDK_EXT_SET    = 7,
    IDK_VALUE      = 8
};

typedef struct {
    uint32_t label_id;
    uint32_t start_pc;
    uint32_t end_pc; /* inclusive pc of terminator */
    uint32_t merge_op;
    uint32_t merge_target;
    uint32_t continue_target;
} SpvBlockInfo;

typedef struct {
    uint32_t value_id;
    uint32_t block_idx;
    uint32_t use_order;
    uint32_t pc;
} SpvSsaUse;

static X3dStatus spv_fail(char *err_buf, size_t err_buf_cap, const char *fmt, uint32_t a, uint32_t b)
{
    if (err_buf && err_buf_cap > 0u) {
        snprintf(err_buf, err_buf_cap, fmt, (unsigned)a, (unsigned)b);
    }
    return X3D_ERR_VALIDATION;
}

/* Measure literal UTF-8 string encoded in SPIR-V words starting at words[idx..end).
 * Returns number of words consumed, or 0 if unterminated before end. */
static uint32_t spv_str_words(const uint32_t *words, uint32_t idx, uint32_t end)
{
    for (uint32_t p = idx; p < end; ++p) {
        uint32_t w = words[p];
        if ((w & 0x000000FFu) == 0u ||
            (w & 0x0000FF00u) == 0u ||
            (w & 0x00FF0000u) == 0u ||
            (w & 0xFF000000u) == 0u) {
            return (p - idx) + 1u;
        }
    }
    return 0u;
}

static bool spv_is_terminator(uint32_t op)
{
    return op >= 249u && op <= 255u;
}

static bool spv_is_type_op(uint32_t op)
{
    return (op >= 19u && op <= 39u) || op == 322u || op == 327u;
}

static bool spv_is_const_op(uint32_t op)
{
    return (op >= 41u && op <= 46u) || (op >= 48u && op <= 52u);
}

/* Classify whether an instruction inside/outside functions has (has_res_type, has_res_id)
 * and extract non-type/non-result operand IDs for bounds & SSA dominance verification. */
static bool spv_classify_inst(const uint32_t *w, uint32_t wc, uint32_t op,
                              bool *out_has_type, bool *out_has_id,
                              uint32_t *id_ops, uint32_t *out_id_op_count, uint32_t max_ops)
{
    *out_has_type = false;
    *out_has_id = false;
    *out_id_op_count = 0u;

#define PUSH_ID(val) do { if (*out_id_op_count < max_ops) id_ops[(*out_id_op_count)++] = (val); } while (0)

    switch (op) {
        case 0u: /* OpNop */
            return wc == 1u;
        case 1u: /* OpUndef */
            if (wc != 3u) return false;
            *out_has_type = true; *out_has_id = true;
            return true;
        case 2u: case 3u: case 4u: case 330u: /* OpSource* / OpModuleProcessed */
            return wc >= 1u;
        case 5u: /* OpName */
            if (wc < 3u || spv_str_words(w, 2u, wc) == 0u) return false;
            PUSH_ID(w[1]);
            return true;
        case 6u: /* OpMemberName */
            if (wc < 4u || spv_str_words(w, 3u, wc) == 0u) return false;
            PUSH_ID(w[1]);
            return true;
        case 7u: /* OpString */
            if (wc < 3u || spv_str_words(w, 2u, wc) == 0u) return false;
            *out_has_id = true;
            return true;
        case 8u: /* OpLine */
            if (wc != 4u) return false;
            PUSH_ID(w[1]);
            return true;
        case 317u: /* OpNoLine */
            return wc == 1u;
        case 10u: /* OpExtension */
            return wc >= 2u && spv_str_words(w, 1u, wc) == (wc - 1u);
        case 11u: /* OpExtInstImport */
            if (wc < 3u || spv_str_words(w, 2u, wc) != (wc - 2u)) return false;
            *out_has_id = true;
            return true;
        case 12u: /* OpExtInst */
            if (wc < 5u) return false;
            *out_has_type = true; *out_has_id = true;
            PUSH_ID(w[3]); /* set id */
            for (uint32_t i = 5u; i < wc; ++i) PUSH_ID(w[i]);
            return true;
        case 14u: /* OpMemoryModel */
            return wc == 3u && w[1] <= 2u && w[2] <= 3u;
        case 15u: { /* OpEntryPoint */
            if (wc < 4u) return false;
            uint32_t sw = spv_str_words(w, 3u, wc);
            if (sw == 0u) return false;
            PUSH_ID(w[2]); /* entry function id */
            for (uint32_t i = 3u + sw; i < wc; ++i) PUSH_ID(w[i]);
            return true;
        }
        case 16u: /* OpExecutionMode */
            if (wc < 3u) return false;
            PUSH_ID(w[1]);
            return true;
        case 331u: /* OpExecutionModeId */
            if (wc < 3u) return false;
            for (uint32_t i = 1u; i < wc; ++i) PUSH_ID(w[i]);
            return true;
        case 17u: /* OpCapability */
            return wc == 2u;
        /* Type declarations */
        case 19u: /* OpTypeVoid */
        case 20u: /* OpTypeBool */
        case 26u: /* OpTypeSampler */
            if (wc != 2u) return false;
            *out_has_id = true;
            return true;
        case 21u: /* OpTypeInt */
            if (wc != 4u) return false;
            *out_has_id = true;
            return true;
        case 22u: /* OpTypeFloat */
            if (wc != 3u) return false;
            *out_has_id = true;
            return true;
        case 23u: /* OpTypeVector */
        case 24u: /* OpTypeMatrix */
            if (wc != 4u) return false;
            *out_has_id = true;
            PUSH_ID(w[2]);
            return true;
        case 25u: /* OpTypeImage */
            if (wc < 9u) return false;
            *out_has_id = true;
            PUSH_ID(w[2]);
            return true;
        case 27u: /* OpTypeSampledImage */
        case 29u: /* OpTypeRuntimeArray */
            if (wc != 3u) return false;
            *out_has_id = true;
            PUSH_ID(w[2]);
            return true;
        case 28u: /* OpTypeArray */
            if (wc != 4u) return false;
            *out_has_id = true;
            PUSH_ID(w[2]);
            PUSH_ID(w[3]);
            return true;
        case 30u: /* OpTypeStruct */
            if (wc < 2u) return false;
            *out_has_id = true;
            for (uint32_t i = 2u; i < wc; ++i) PUSH_ID(w[i]);
            return true;
        case 32u: /* OpTypePointer */
            if (wc != 4u) return false;
            *out_has_id = true;
            PUSH_ID(w[3]);
            return true;
        case 33u: /* OpTypeFunction */
            if (wc < 3u) return false;
            *out_has_id = true;
            for (uint32_t i = 2u; i < wc; ++i) PUSH_ID(w[i]);
            return true;
        case 39u: /* OpTypeForwardPointer */
            if (wc != 3u) return false;
            return true;
        /* Constants */
        case 41u: /* OpConstantTrue */
        case 42u: /* OpConstantFalse */
        case 46u: /* OpConstantNull */
        case 48u: /* OpSpecConstantTrue */
        case 49u: /* OpSpecConstantFalse */
            if (wc != 3u) return false;
            *out_has_type = true; *out_has_id = true;
            return true;
        case 43u: /* OpConstant */
        case 50u: /* OpSpecConstant */
            if (wc < 4u) return false;
            *out_has_type = true; *out_has_id = true;
            return true;
        case 44u: /* OpConstantComposite */
        case 51u: /* OpSpecConstantComposite */
            if (wc < 3u) return false;
            *out_has_type = true; *out_has_id = true;
            for (uint32_t i = 3u; i < wc; ++i) PUSH_ID(w[i]);
            return true;
        /* Annotations */
        case 71u: /* OpDecorate */
            if (wc < 3u) return false;
            PUSH_ID(w[1]);
            return true;
        case 72u: /* OpMemberDecorate */
            if (wc < 4u) return false;
            PUSH_ID(w[1]);
            return true;
        case 332u: /* OpDecorateId */
            if (wc < 4u) return false;
            PUSH_ID(w[1]);
            for (uint32_t i = 3u; i < wc; ++i) PUSH_ID(w[i]);
            return true;
        /* Variables & Functions */
        case 54u: /* OpFunction */
            if (wc != 5u) return false;
            *out_has_type = true; *out_has_id = true;
            PUSH_ID(w[4]); /* function type */
            return true;
        case 55u: /* OpFunctionParameter */
            if (wc != 3u) return false;
            *out_has_type = true; *out_has_id = true;
            return true;
        case 56u: /* OpFunctionEnd */
            return wc == 1u;
        case 57u: /* OpFunctionCall */
            if (wc < 4u) return false;
            *out_has_type = true; *out_has_id = true;
            for (uint32_t i = 3u; i < wc; ++i) PUSH_ID(w[i]);
            return true;
        case 59u: /* OpVariable */
            if (wc != 4u && wc != 5u) return false;
            *out_has_type = true; *out_has_id = true;
            if (wc == 5u) PUSH_ID(w[4]);
            return true;
        case 61u: /* OpLoad */
            if (wc < 4u) return false;
            *out_has_type = true; *out_has_id = true;
            PUSH_ID(w[3]);
            return true;
        case 62u: /* OpStore */
            if (wc < 3u) return false;
            PUSH_ID(w[1]);
            PUSH_ID(w[2]);
            return true;
        case 63u: /* OpCopyMemory */
            if (wc < 3u) return false;
            PUSH_ID(w[1]);
            PUSH_ID(w[2]);
            return true;
        case 65u: /* OpAccessChain */
        case 66u: /* OpInBoundsAccessChain */
            if (wc < 4u) return false;
            *out_has_type = true; *out_has_id = true;
            for (uint32_t i = 3u; i < wc; ++i) PUSH_ID(w[i]);
            return true;
        case 68u: /* OpArrayLength */
            if (wc != 5u) return false;
            *out_has_type = true; *out_has_id = true;
            PUSH_ID(w[3]); /* struct pointer */
            return true;
        /* Vector / Composite */
        case 77u: /* OpVectorExtractDynamic */
            if (wc != 5u) return false;
            *out_has_type = true; *out_has_id = true;
            PUSH_ID(w[3]); PUSH_ID(w[4]);
            return true;
        case 78u: /* OpVectorInsertDynamic */
            if (wc != 6u) return false;
            *out_has_type = true; *out_has_id = true;
            PUSH_ID(w[3]); PUSH_ID(w[4]); PUSH_ID(w[5]);
            return true;
        case 79u: /* OpVectorShuffle */
            if (wc < 5u) return false;
            *out_has_type = true; *out_has_id = true;
            PUSH_ID(w[3]); PUSH_ID(w[4]);
            return true;
        case 80u: /* OpCompositeConstruct */
            if (wc < 3u) return false;
            *out_has_type = true; *out_has_id = true;
            for (uint32_t i = 3u; i < wc; ++i) PUSH_ID(w[i]);
            return true;
        case 81u: /* OpCompositeExtract */
            if (wc < 4u) return false;
            *out_has_type = true; *out_has_id = true;
            PUSH_ID(w[3]);
            return true;
        case 82u: /* OpCompositeInsert */
            if (wc < 5u) return false;
            *out_has_type = true; *out_has_id = true;
            PUSH_ID(w[3]); PUSH_ID(w[4]);
            return true;
        case 83u: /* OpCopyObject */
        case 84u: /* OpTranspose */
            if (wc != 4u) return false;
            *out_has_type = true; *out_has_id = true;
            PUSH_ID(w[3]);
            return true;
        /* Image ops */
        case 86u: /* OpSampledImage */
            if (wc != 5u) return false;
            *out_has_type = true; *out_has_id = true;
            PUSH_ID(w[3]); PUSH_ID(w[4]);
            return true;
        case 87u: /* OpImageSampleImplicitLod */
        case 91u: /* OpImageSampleProjImplicitLod */
        case 95u: /* OpImageFetch */
        case 98u: /* OpImageRead */
            if (wc < 5u) return false;
            *out_has_type = true; *out_has_id = true;
            PUSH_ID(w[3]); PUSH_ID(w[4]);
            /* Optional ImageOperands mask at w[5], followed by ID operands */
            for (uint32_t i = 6u; i < wc; ++i) PUSH_ID(w[i]);
            return true;
        case 88u: /* OpImageSampleExplicitLod */
        case 92u: /* OpImageSampleProjExplicitLod */
            if (wc < 7u) return false;
            *out_has_type = true; *out_has_id = true;
            PUSH_ID(w[3]); PUSH_ID(w[4]);
            for (uint32_t i = 6u; i < wc; ++i) PUSH_ID(w[i]);
            return true;
        case 89u: /* OpImageSampleDrefImplicitLod */
        case 93u: /* OpImageSampleProjDrefImplicitLod */
            if (wc < 6u) return false;
            *out_has_type = true; *out_has_id = true;
            PUSH_ID(w[3]); PUSH_ID(w[4]); PUSH_ID(w[5]);
            for (uint32_t i = 7u; i < wc; ++i) PUSH_ID(w[i]);
            return true;
        case 90u: /* OpImageSampleDrefExplicitLod */
        case 94u: /* OpImageSampleProjDrefExplicitLod */
            if (wc < 8u) return false;
            *out_has_type = true; *out_has_id = true;
            PUSH_ID(w[3]); PUSH_ID(w[4]); PUSH_ID(w[5]);
            for (uint32_t i = 7u; i < wc; ++i) PUSH_ID(w[i]);
            return true;
        case 99u: /* OpImageWrite */
            if (wc < 4u) return false;
            PUSH_ID(w[1]); PUSH_ID(w[2]); PUSH_ID(w[3]);
            for (uint32_t i = 5u; i < wc; ++i) PUSH_ID(w[i]);
            return true;
        case 100u: /* OpImage */
        case 104u: /* OpImageQuerySize */
        case 106u: /* OpImageQueryLevels */
        case 107u: /* OpImageQuerySamples */
            if (wc != 4u) return false;
            *out_has_type = true; *out_has_id = true;
            PUSH_ID(w[3]);
            return true;
        case 103u: /* OpImageQuerySizeLod */
            if (wc != 5u) return false;
            *out_has_type = true; *out_has_id = true;
            PUSH_ID(w[3]); PUSH_ID(w[4]);
            return true;
        /* Conversions, Unary, Binary, Relational, Logical, Derivatives */
        case 109u: case 110u: case 111u: case 112u:
        case 113u: case 114u: case 115u: case 124u:
        case 126u: case 127u:
        case 154u: case 155u: case 156u: case 157u:
        case 168u: case 200u: case 204u: case 205u:
        case 207u: case 208u: case 209u:
            if (wc != 4u) return false;
            *out_has_type = true; *out_has_id = true;
            PUSH_ID(w[3]);
            return true;
        case 128u: case 129u: case 130u: case 131u: case 132u: case 133u:
        case 134u: case 135u: case 136u: case 137u: case 138u: case 139u:
        case 140u: case 141u: case 142u: case 143u: case 144u: case 145u:
        case 146u: case 147u: case 148u:
        case 164u: case 165u: case 166u: case 167u:
        case 170u: case 171u: case 172u: case 173u: case 174u: case 175u:
        case 176u: case 177u: case 178u: case 179u:
        case 180u: case 181u: case 182u: case 183u: case 184u: case 185u:
        case 186u: case 187u: case 188u: case 189u: case 190u: case 191u:
        case 194u: case 195u: case 196u: case 197u: case 198u: case 199u:
            if (wc != 5u) return false;
            *out_has_type = true; *out_has_id = true;
            PUSH_ID(w[3]); PUSH_ID(w[4]);
            return true;
        case 169u: /* OpSelect */
        case 202u: /* OpBitFieldSExtract */
        case 203u: /* OpBitFieldUExtract */
            if (wc != 6u) return false;
            *out_has_type = true; *out_has_id = true;
            PUSH_ID(w[3]); PUSH_ID(w[4]); PUSH_ID(w[5]);
            return true;
        case 201u: /* OpBitFieldInsert */
            if (wc != 7u) return false;
            *out_has_type = true; *out_has_id = true;
            PUSH_ID(w[3]); PUSH_ID(w[4]); PUSH_ID(w[5]); PUSH_ID(w[6]);
            return true;
        /* Barriers & Atomics */
        case 224u: /* OpControlBarrier */
            if (wc != 4u) return false;
            PUSH_ID(w[1]); PUSH_ID(w[2]); PUSH_ID(w[3]);
            return true;
        case 225u: /* OpMemoryBarrier */
            if (wc != 3u) return false;
            PUSH_ID(w[1]); PUSH_ID(w[2]);
            return true;
        case 227u: /* OpAtomicLoad */
        case 232u: /* OpAtomicIIncrement */
        case 233u: /* OpAtomicIDecrement */
            if (wc != 6u) return false;
            *out_has_type = true; *out_has_id = true;
            PUSH_ID(w[3]); PUSH_ID(w[4]); PUSH_ID(w[5]);
            return true;
        case 228u: /* OpAtomicStore */
            if (wc != 5u) return false;
            PUSH_ID(w[1]); PUSH_ID(w[2]); PUSH_ID(w[3]); PUSH_ID(w[4]);
            return true;
        case 229u: /* OpAtomicExchange */
        case 234u: case 235u: case 236u: case 237u:
        case 238u: case 239u: case 240u: case 241u: case 242u:
            if (wc != 7u) return false;
            *out_has_type = true; *out_has_id = true;
            PUSH_ID(w[3]); PUSH_ID(w[4]); PUSH_ID(w[5]); PUSH_ID(w[6]);
            return true;
        case 230u: /* OpAtomicCompareExchange */
            if (wc != 9u) return false;
            *out_has_type = true; *out_has_id = true;
            for (uint32_t i = 3u; i < 9u; ++i) PUSH_ID(w[i]);
            return true;
        /* Control Flow */
        case 245u: /* OpPhi */
            if (wc < 3u || ((wc - 3u) & 1u) != 0u) return false;
            *out_has_type = true; *out_has_id = true;
            /* Handled specifically in CFG/dominance verification */
            return true;
        case 246u: /* OpLoopMerge */
            if (wc < 4u) return false;
            PUSH_ID(w[1]); PUSH_ID(w[2]);
            return true;
        case 247u: /* OpSelectionMerge */
            if (wc != 3u) return false;
            PUSH_ID(w[1]);
            return true;
        case 248u: /* OpLabel */
            if (wc != 2u) return false;
            *out_has_id = true;
            return true;
        case 249u: /* OpBranch */
            if (wc != 2u) return false;
            PUSH_ID(w[1]);
            return true;
        case 250u: /* OpBranchConditional */
            if (wc != 4u && wc != 6u) return false;
            PUSH_ID(w[1]); PUSH_ID(w[2]); PUSH_ID(w[3]);
            return true;
        case 251u: /* OpSwitch */
            if (wc < 3u || ((wc - 3u) & 1u) != 0u) return false;
            PUSH_ID(w[1]); /* selector */
            PUSH_ID(w[2]); /* default label */
            for (uint32_t i = 4u; i < wc; i += 2u) PUSH_ID(w[i]);
            return true;
        case 252u: /* OpKill */
        case 253u: /* OpReturn */
        case 255u: /* OpUnreachable */
            return wc == 1u;
        case 254u: /* OpReturnValue */
            if (wc != 2u) return false;
            PUSH_ID(w[1]);
            return true;
        default:
            return false;
    }
#undef PUSH_ID
}

static int32_t find_block_by_label(const SpvBlockInfo *blocks, uint32_t count, uint32_t label_id)
{
    for (uint32_t i = 0u; i < count; ++i) {
        if (blocks[i].label_id == label_id) return (int32_t)i;
    }
    return -1;
}

static X3dStatus verify_function_cfg_and_dominance(
    const uint32_t *words,
    uint32_t func_idx,
    const SpvBlockInfo *blocks, uint32_t block_count,
    const SpvSsaUse *uses, uint32_t use_count,
    const uint8_t *id_kind,
    const uint32_t *def_func,
    const uint32_t *def_block,
    const uint32_t *def_order,
    const X3dAllocator *al,
    char *err_buf, size_t err_buf_cap)
{
    if (block_count == 0u) {
        return spv_fail(err_buf, err_buf_cap, "Function #%u has zero basic blocks%s", func_idx, 0u);
    }

    /* Verify all merge targets and terminator branch targets resolve to labels in this function */
    for (uint32_t b = 0u; b < block_count; ++b) {
        const SpvBlockInfo *bi = &blocks[b];
        if (bi->merge_op == 247u) { /* OpSelectionMerge */
            int32_t m = find_block_by_label(blocks, block_count, bi->merge_target);
            if (m < 0 || (uint32_t)m == b) {
                return spv_fail(err_buf, err_buf_cap,
                                "Invalid OpSelectionMerge target %%%u in block %%%u",
                                bi->merge_target, bi->label_id);
            }
        } else if (bi->merge_op == 246u) { /* OpLoopMerge */
            int32_t m = find_block_by_label(blocks, block_count, bi->merge_target);
            int32_t c = find_block_by_label(blocks, block_count, bi->continue_target);
            if (m < 0 || c < 0 || m == c || (uint32_t)m == b) {
                return spv_fail(err_buf, err_buf_cap,
                                "Invalid OpLoopMerge targets (merge=%%%u, cont=%%%u)",
                                bi->merge_target, bi->continue_target);
            }
        }

        uint32_t term_pc = bi->end_pc;
        uint32_t term_w0 = words[term_pc];
        uint32_t term_wc = term_w0 >> 16;
        uint32_t term_op = term_w0 & 0xFFFFu;
        if (term_op == 249u) {
            if (find_block_by_label(blocks, block_count, words[term_pc + 1u]) < 0) {
                return spv_fail(err_buf, err_buf_cap,
                                "OpBranch target %%%u is not a label in function #%u",
                                words[term_pc + 1u], func_idx);
            }
        } else if (term_op == 250u) {
            if (find_block_by_label(blocks, block_count, words[term_pc + 2u]) < 0 ||
                find_block_by_label(blocks, block_count, words[term_pc + 3u]) < 0) {
                return spv_fail(err_buf, err_buf_cap,
                                "OpBranchConditional target is not a label in function #%u (block %%%u)",
                                func_idx, bi->label_id);
            }
        } else if (term_op == 251u) {
            if (find_block_by_label(blocks, block_count, words[term_pc + 2u]) < 0) {
                return spv_fail(err_buf, err_buf_cap,
                                "OpSwitch default target %%%u is not a label in function #%u",
                                words[term_pc + 2u], func_idx);
            }
            for (uint32_t k = 4u; k < term_wc; k += 2u) {
                if (find_block_by_label(blocks, block_count, words[term_pc + k]) < 0) {
                    return spv_fail(err_buf, err_buf_cap,
                                    "OpSwitch case target %%%u is not a label in function #%u",
                                    words[term_pc + k], func_idx);
                }
            }
        }
    }

    /* Compute iterative CFG dominator bitsets: dom[b * words_per_row + w] */
    size_t row_words = (block_count + 63u) / 64u;
    size_t dom_bytes = (size_t)block_count * row_words * sizeof(uint64_t);
    size_t edge_bytes = (size_t)block_count * row_words * sizeof(uint64_t);
    size_t tmp_bytes = row_words * sizeof(uint64_t);
    uint8_t *scratch = (uint8_t *)x3d_calloc(al, 1u, dom_bytes + edge_bytes + tmp_bytes);
    if (!scratch) return X3D_ERR_NOMEM;

    uint64_t *dom = (uint64_t *)(void *)scratch;
    uint64_t *preds = (uint64_t *)(void *)(scratch + dom_bytes);
    uint64_t *tmp = (uint64_t *)(void *)(scratch + dom_bytes + edge_bytes);

    /* Populate predecessor bitsets preds[dst] |= (1 << src) */
    for (uint32_t b = 0u; b < block_count; ++b) {
        uint32_t term_pc = blocks[b].end_pc;
        uint32_t term_wc = words[term_pc] >> 16;
        uint32_t term_op = words[term_pc] & 0xFFFFu;
        if (term_op == 249u) {
            int32_t t = find_block_by_label(blocks, block_count, words[term_pc + 1u]);
            if (t >= 0) preds[(size_t)t * row_words + (b / 64u)] |= (1ULL << (b % 64u));
        } else if (term_op == 250u) {
            int32_t t1 = find_block_by_label(blocks, block_count, words[term_pc + 2u]);
            int32_t t2 = find_block_by_label(blocks, block_count, words[term_pc + 3u]);
            if (t1 >= 0) preds[(size_t)t1 * row_words + (b / 64u)] |= (1ULL << (b % 64u));
            if (t2 >= 0) preds[(size_t)t2 * row_words + (b / 64u)] |= (1ULL << (b % 64u));
        } else if (term_op == 251u) {
            int32_t td = find_block_by_label(blocks, block_count, words[term_pc + 2u]);
            if (td >= 0) preds[(size_t)td * row_words + (b / 64u)] |= (1ULL << (b % 64u));
            for (uint32_t k = 4u; k < term_wc; k += 2u) {
                int32_t tc = find_block_by_label(blocks, block_count, words[term_pc + k]);
                if (tc >= 0) preds[(size_t)tc * row_words + (b / 64u)] |= (1ULL << (b % 64u));
            }
        }
    }

    /* Entry block 0: dom[0] = {0}; all other reachable blocks initially all-1s */
    dom[0] = 1ULL;
    uint64_t last_mask = (block_count % 64u) ? ((1ULL << (block_count % 64u)) - 1ULL) : ~0ULL;
    for (uint32_t b = 1u; b < block_count; ++b) {
        for (size_t w = 0u; w < row_words; ++w) {
            dom[(size_t)b * row_words + w] = (w + 1u == row_words) ? last_mask : ~0ULL;
        }
    }

    bool changed = true;
    while (changed) {
        changed = false;
        for (uint32_t b = 1u; b < block_count; ++b) {
            bool any_pred = false;
            for (size_t w = 0u; w < row_words; ++w) {
                tmp[w] = (w + 1u == row_words) ? last_mask : ~0ULL;
            }
            for (uint32_t p = 0u; p < block_count; ++p) {
                if ((preds[(size_t)b * row_words + (p / 64u)] & (1ULL << (p % 64u))) != 0ULL) {
                    /* Ignore unreachable predecessors whose dom row hasn't anchored to entry 0 */
                    if ((dom[(size_t)p * row_words] & 1ULL) == 0ULL) continue;
                    any_pred = true;
                    for (size_t w = 0u; w < row_words; ++w) {
                        tmp[w] &= dom[(size_t)p * row_words + w];
                    }
                }
            }
            if (!any_pred) {
                memset(tmp, 0, row_words * sizeof(uint64_t));
            }
            tmp[b / 64u] |= (1ULL << (b % 64u));
            for (size_t w = 0u; w < row_words; ++w) {
                if (dom[(size_t)b * row_words + w] != tmp[w]) {
                    dom[(size_t)b * row_words + w] = tmp[w];
                    changed = true;
                }
            }
        }
    }

    X3dStatus st = X3D_OK;

    /* Verify SSA dominance on all recorded value uses in this function */
    for (uint32_t u = 0u; u < use_count; ++u) {
        uint32_t vid = uses[u].value_id;
        uint8_t k = id_kind[vid];
        if (k == IDK_NONE) {
            st = spv_fail(err_buf, err_buf_cap, "Use of undefined ID %%%u at word %u", vid, uses[u].pc);
            goto done;
        }
        if (k == IDK_LABEL || k == IDK_TYPE) {
            st = spv_fail(err_buf, err_buf_cap, "Invalid use of label/type ID %%%u as value at word %u", vid, uses[u].pc);
            goto done;
        }
        if (def_func[vid] == 0u) {
            continue; /* Global constant / variable / function / ext-set */
        }
        if (def_func[vid] != func_idx) {
            st = spv_fail(err_buf, err_buf_cap, "Cross-function SSA ID %%%u used in function #%u", vid, func_idx);
            goto done;
        }
        uint32_t db = def_block[vid];
        uint32_t ub = uses[u].block_idx;
        if (db == ub) {
            if (def_order[vid] >= uses[u].use_order) {
                st = spv_fail(err_buf, err_buf_cap, "SSA ID %%%u used before definition in block %%%u",
                              vid, blocks[ub].label_id);
                goto done;
            }
        } else {
            bool reachable = (dom[(size_t)ub * row_words] & 1ULL) != 0ULL;
            if (reachable && (dom[(size_t)ub * row_words + (db / 64u)] & (1ULL << (db % 64u))) == 0ULL) {
                st = spv_fail(err_buf, err_buf_cap,
                              "SSA dominance violation: %%%u (defined in %%%u) does not dominate use",
                              vid, blocks[db].label_id);
                goto done;
            }
        }
    }

    /* Verify OpPhi instructions in each block */
    for (uint32_t b = 0u; b < block_count; ++b) {
        uint32_t pc = blocks[b].start_pc;
        pc += (words[pc] >> 16); /* skip OpLabel */
        bool past_phi = false;
        while (pc <= blocks[b].end_pc) {
            uint32_t wc = words[pc] >> 16;
            uint32_t op = words[pc] & 0xFFFFu;
            if (op == 245u) { /* OpPhi */
                if (past_phi) {
                    st = spv_fail(err_buf, err_buf_cap,
                                  "OpPhi at word %u must appear before non-Phi instructions in block %%%u",
                                  pc, blocks[b].label_id);
                    goto done;
                }
                for (uint32_t i = 3u; i < wc; i += 2u) {
                    uint32_t val_id = words[pc + i];
                    uint32_t pred_lbl = words[pc + i + 1u];
                    int32_t pb = find_block_by_label(blocks, block_count, pred_lbl);
                    if (pb < 0 || (preds[(size_t)b * row_words + ((uint32_t)pb / 64u)] & (1ULL << ((uint32_t)pb % 64u))) == 0ULL) {
                        st = spv_fail(err_buf, err_buf_cap,
                                      "OpPhi incoming label %%%u is not a predecessor of block %%%u",
                                      pred_lbl, blocks[b].label_id);
                        goto done;
                    }
                    if (id_kind[val_id] == IDK_NONE || (def_func[val_id] != 0u && def_func[val_id] != func_idx)) {
                        st = spv_fail(err_buf, err_buf_cap,
                                      "OpPhi incoming value %%%u is undefined in function #%u",
                                      val_id, func_idx);
                        goto done;
                    }
                }
            } else if (op != 8u && op != 317u && op != 59u) {
                past_phi = true;
            }
            pc += wc;
        }
    }

done:
    x3d_free(al, scratch, dom_bytes + edge_bytes + tmp_bytes);
    return st;
}

X3dStatus x3d_spirv_verify(const uint32_t *words, size_t word_count, char *err_buf, size_t err_buf_cap)
{
    if (err_buf && err_buf_cap > 0u) err_buf[0] = '\0';
    if (!words || word_count < 5u) {
        return spv_fail(err_buf, err_buf_cap, "SPIR-V module too short (%u words, minimum 5)%s",
                        (uint32_t)word_count, 0u);
    }
    if (words[0] != SPV_MAGIC) {
        return spv_fail(err_buf, err_buf_cap, "Invalid SPIR-V magic 0x%08x (expected 0x%08x)",
                        words[0], SPV_MAGIC);
    }
    uint32_t ver = words[1];
    uint32_t ver_major = (ver >> 16) & 0xFFu;
    uint32_t ver_minor = (ver >> 8) & 0xFFu;
    if ((ver & 0xFF0000FFu) != 0u || ver_major != 1u || ver_minor > 6u) {
        return spv_fail(err_buf, err_buf_cap, "Unsupported SPIR-V version word 0x%08x (v%u)",
                        ver, ver_major);
    }
    uint32_t bound = words[3];
    if (bound < 2u || bound > SPV_MAX_BOUND) {
        return spv_fail(err_buf, err_buf_cap, "Invalid SPIR-V ID bound %u (max %u)",
                        bound, SPV_MAX_BOUND);
    }
    if (words[4] != 0u) {
        return spv_fail(err_buf, err_buf_cap, "Non-zero SPIR-V reserved schema word %u%s",
                        words[4], 0u);
    }
    if (word_count > UINT32_MAX) {
        return spv_fail(err_buf, err_buf_cap, "SPIR-V module exceeds word limit (%u)%s",
                        UINT32_MAX, 0u);
    }

    X3dAllocator al = x3d_default_allocator();
    size_t max_insts = word_count - 5u;
    size_t per_id_bytes = (size_t)bound * (sizeof(uint8_t) + 3u * sizeof(uint32_t));
    size_t blk_cap = (max_insts < 16u ? 16u : max_insts);
    size_t use_cap = (word_count < 32u ? 32u : word_count);
    size_t total_alloc = per_id_bytes +
                         blk_cap * sizeof(SpvBlockInfo) +
                         use_cap * sizeof(SpvSsaUse) +
                         64u * sizeof(uint32_t);

    uint8_t *mem = (uint8_t *)x3d_calloc(&al, 1u, total_alloc);
    if (!mem) {
        return spv_fail(err_buf, err_buf_cap, "Out of memory allocating SPIR-V verifier tables (%u)%s",
                        bound, 0u);
    }

    uint32_t *def_func  = (uint32_t *)(void *)mem;
    uint32_t *def_block = def_func + bound;
    uint32_t *def_order = def_block + bound;
    uint32_t *entry_pcs = def_order + bound;
    SpvBlockInfo *blocks = (SpvBlockInfo *)(void *)(entry_pcs + 64u);
    SpvSsaUse    *uses   = (SpvSsaUse *)(void *)(blocks + blk_cap);
    uint8_t      *id_kind = (uint8_t *)(void *)(uses + use_cap);

    X3dStatus st = X3D_OK;
    uint32_t cur_sec = SEC_CAPABILITY;
    uint32_t mem_model_count = 0u;
    uint32_t entry_count = 0u;

    bool in_func = false;
    bool in_block = false;
    bool saw_first_block = false;
    uint32_t pending_merge_op = 0u;
    uint32_t pending_merge_target = 0u;
    uint32_t pending_cont_target = 0u;

    uint32_t func_count = 0u;
    uint32_t block_count = 0u;
    uint32_t use_count = 0u;
    uint32_t inst_order = 1u;

    uint32_t pc = 5u;
    uint32_t wcount = (uint32_t)word_count;
    uint32_t op_ids[128];

    while (pc < wcount) {
        uint32_t first = words[pc];
        uint32_t wc = first >> 16;
        uint32_t op = first & 0xFFFFu;
        if (wc == 0u) {
            st = spv_fail(err_buf, err_buf_cap, "Zero word-count instruction at word %u (op %u)", pc, op);
            goto cleanup;
        }
        if (wc > wcount - pc) {
            st = spv_fail(err_buf, err_buf_cap,
                          "Truncated instruction at word %u (needs %u words, exceeds module end)", pc, wc);
            goto cleanup;
        }

        const uint32_t *inst = words + pc;

        /* Determine logical section when outside functions */
        if (!in_func) {
            uint32_t sec = cur_sec;
            if (op == 17u) sec = SEC_CAPABILITY;
            else if (op == 10u) sec = SEC_EXTENSION;
            else if (op == 11u) sec = SEC_EXT_IMPORT;
            else if (op == 14u) { sec = SEC_MEMORY_MODEL; mem_model_count++; }
            else if (op == 15u) {
                sec = SEC_ENTRY_POINT;
                if (entry_count < 64u) entry_pcs[entry_count] = pc;
                entry_count++;
            }
            else if (op == 16u || op == 331u) sec = SEC_EXEC_MODE;
            else if (op == 2u || op == 3u || op == 4u || op == 7u) sec = SEC_DEBUG_SOURCE;
            else if (op == 5u || op == 6u || op == 330u) sec = SEC_DEBUG_NAME;
            else if ((op >= 71u && op <= 75u) || op == 332u) sec = SEC_ANNOTATION;
            else if (spv_is_type_op(op) || spv_is_const_op(op) || op == 59u || op == 1u) sec = SEC_TYPES_GLOBALS;
            else if (op == 54u) sec = SEC_FUNCTIONS;
            else if (op == 0u || op == 8u || op == 317u) sec = cur_sec;
            else {
                st = spv_fail(err_buf, err_buf_cap,
                              "Instruction op %u at word %u is illegal outside OpFunction", op, pc);
                goto cleanup;
            }

            if (sec < cur_sec) {
                st = spv_fail(err_buf, err_buf_cap,
                              "SPIR-V section ordering violation at word %u (op %u appeared too late)", pc, op);
                goto cleanup;
            }
            cur_sec = sec;

            if (op == 59u && wc >= 4u && inst[3] == 7u) {
                st = spv_fail(err_buf, err_buf_cap,
                              "Global OpVariable at word %u cannot use Function storage class (%u)", pc, inst[3]);
                goto cleanup;
            }
        }

        /* Validate instruction layout and extract operand IDs */
        bool has_type = false, has_id = false;
        uint32_t num_ops = 0u;
        if (!spv_classify_inst(inst, wc, op, &has_type, &has_id, op_ids, &num_ops, 128u)) {
            st = spv_fail(err_buf, err_buf_cap,
                          "Malformed or unsupported SPIR-V instruction op %u (wc=%u)", op, wc);
            goto cleanup;
        }
        /* Handle extra variadic operands beyond 128 */
        if (wc > 128u) {
            for (uint32_t extra = 3u; extra < wc; ++extra) {
                if ((op == 80u || op == 44u || op == 30u || op == 33u || op == 65u || op == 57u) &&
                    (inst[extra] == 0u || inst[extra] >= bound)) {
                    st = spv_fail(err_buf, err_buf_cap,
                                  "Out-of-bounds operand ID %%%u (bound %u)", inst[extra], bound);
                    goto cleanup;
                }
            }
        }

        uint32_t res_type_id = 0u;
        uint32_t res_id = 0u;
        if (has_type && has_id) {
            res_type_id = inst[1];
            res_id = inst[2];
        } else if (has_id) {
            res_id = inst[1];
        }

        if (has_type) {
            if (res_type_id == 0u || res_type_id >= bound) {
                st = spv_fail(err_buf, err_buf_cap,
                              "Out-of-bounds Result Type ID %%%u at word %u", res_type_id, pc);
                goto cleanup;
            }
            if (id_kind[res_type_id] != IDK_TYPE) {
                st = spv_fail(err_buf, err_buf_cap,
                              "Result Type %%%u at word %u is not a defined OpType", res_type_id, pc);
                goto cleanup;
            }
        }

        for (uint32_t i = 0u; i < num_ops; ++i) {
            if (op_ids[i] == 0u || op_ids[i] >= bound) {
                st = spv_fail(err_buf, err_buf_cap,
                              "Out-of-bounds operand ID %%%u at word %u", op_ids[i], pc);
                goto cleanup;
            }
            /* Global type/const/var operands must already be defined */
            if (!in_func && cur_sec == SEC_TYPES_GLOBALS && id_kind[op_ids[i]] == IDK_NONE) {
                st = spv_fail(err_buf, err_buf_cap,
                              "Undefined forward reference to %%%u in global declaration at word %u",
                              op_ids[i], pc);
                goto cleanup;
            }
        }
        if (op == 245u) { /* OpPhi operand bounds check */
            for (uint32_t i = 3u; i < wc; ++i) {
                if (inst[i] == 0u || inst[i] >= bound) {
                    st = spv_fail(err_buf, err_buf_cap,
                                  "Out-of-bounds OpPhi operand %%%u at word %u", inst[i], pc);
                    goto cleanup;
                }
            }
        }

        /* Function & Basic Block state machine */
        if (op == 54u) { /* OpFunction */
            if (in_func) {
                st = spv_fail(err_buf, err_buf_cap, "Nested OpFunction at word %u without OpFunctionEnd (%u)",
                              pc, func_count);
                goto cleanup;
            }
            if (id_kind[inst[4]] != IDK_TYPE) {
                st = spv_fail(err_buf, err_buf_cap, "OpFunction %%%u references non-type %%%u", res_id, inst[4]);
                goto cleanup;
            }
            in_func = true;
            in_block = false;
            saw_first_block = false;
            pending_merge_op = 0u;
            func_count++;
            block_count = 0u;
            use_count = 0u;
        } else if (in_func) {
            if (pending_merge_op != 0u) {
                bool ok_next = false;
                if (pending_merge_op == 247u) ok_next = (op == 250u || op == 251u);
                else if (pending_merge_op == 246u) ok_next = (op == 249u || op == 250u);
                if (!ok_next) {
                    st = spv_fail(err_buf, err_buf_cap,
                                  "Merge instruction (%u) at word %u not immediately followed by valid branch",
                                  pending_merge_op, pc);
                    goto cleanup;
                }
                blocks[block_count - 1u].merge_op = pending_merge_op;
                blocks[block_count - 1u].merge_target = pending_merge_target;
                blocks[block_count - 1u].continue_target = pending_cont_target;
                pending_merge_op = 0u;
            }

            if (op == 55u) { /* OpFunctionParameter */
                if (saw_first_block || in_block) {
                    st = spv_fail(err_buf, err_buf_cap,
                                  "OpFunctionParameter at word %u must precede first OpLabel (%u)", pc, func_count);
                    goto cleanup;
                }
            } else if (op == 248u) { /* OpLabel */
                if (in_block) {
                    st = spv_fail(err_buf, err_buf_cap,
                                  "OpLabel %%%u at word %u encountered before previous block was terminated",
                                  res_id, pc);
                    goto cleanup;
                }
                in_block = true;
                saw_first_block = true;
                blocks[block_count].label_id = res_id;
                blocks[block_count].start_pc = pc;
                blocks[block_count].end_pc = pc;
                blocks[block_count].merge_op = 0u;
                blocks[block_count].merge_target = 0u;
                blocks[block_count].continue_target = 0u;
                block_count++;
            } else if (op == 56u) { /* OpFunctionEnd */
                if (in_block) {
                    st = spv_fail(err_buf, err_buf_cap,
                                  "OpFunctionEnd at word %u encountered while basic block %%%u is unterminated",
                                  pc, block_count ? blocks[block_count - 1u].label_id : 0u);
                    goto cleanup;
                }
                if (!saw_first_block) {
                    st = spv_fail(err_buf, err_buf_cap,
                                  "OpFunction #%u closed by OpFunctionEnd at word %u with no basic blocks",
                                  func_count, pc);
                    goto cleanup;
                }
                st = verify_function_cfg_and_dominance(words, func_count, blocks, block_count,
                                                       uses, use_count, id_kind, def_func,
                                                       def_block, def_order, &al,
                                                       err_buf, err_buf_cap);
                if (st != X3D_OK) goto cleanup;
                in_func = false;
            } else {
                if (!in_block) {
                    st = spv_fail(err_buf, err_buf_cap,
                                  "Instruction op %u at word %u lies outside any basic block (after terminator or before OpLabel)",
                                  op, pc);
                    goto cleanup;
                }
                if (spv_is_type_op(op) || spv_is_const_op(op) || op == 17u || op == 14u || op == 15u || op == 71u || op == 72u) {
                    st = spv_fail(err_buf, err_buf_cap,
                                  "Module-level instruction op %u illegal inside function at word %u", op, pc);
                    goto cleanup;
                }
                if (op == 59u) { /* Local OpVariable */
                    if (block_count != 1u) {
                        st = spv_fail(err_buf, err_buf_cap,
                                      "Function OpVariable %%%u at word %u must be in entry basic block", res_id, pc);
                        goto cleanup;
                    }
                    if (inst[3] != 7u) {
                        st = spv_fail(err_buf, err_buf_cap,
                                      "Local OpVariable %%%u must have Function storage class (got %u)",
                                      res_id, inst[3]);
                        goto cleanup;
                    }
                } else if (op == 247u) { /* OpSelectionMerge */
                    pending_merge_op = 247u;
                    pending_merge_target = inst[1];
                    pending_cont_target = 0u;
                } else if (op == 246u) { /* OpLoopMerge */
                    pending_merge_op = 246u;
                    pending_merge_target = inst[1];
                    pending_cont_target = inst[2];
                }

                /* Record non-label SSA value operand uses for dominance checking */
                if (op != 249u && op != 246u && op != 247u && op != 245u) {
                    for (uint32_t i = 0u; i < num_ops; ++i) {
                        /* Skip branch target label positions in OpBranchConditional and OpSwitch */
                        if (op == 250u && i >= 1u) continue;
                        if (op == 251u && i >= 1u) continue;
                        if (use_count < use_cap) {
                            uses[use_count].value_id = op_ids[i];
                            uses[use_count].block_idx = block_count - 1u;
                            uses[use_count].use_order = inst_order;
                            uses[use_count].pc = pc;
                            use_count++;
                        }
                    }
                }

                if (spv_is_terminator(op)) {
                    blocks[block_count - 1u].end_pc = pc;
                    in_block = false;
                }
            }
        }

        /* Register Result ID unique SSA definition */
        if (has_id) {
            if (res_id == 0u || res_id >= bound) {
                st = spv_fail(err_buf, err_buf_cap,
                              "Out-of-bounds Result ID %%%u (bound %u)", res_id, bound);
                goto cleanup;
            }
            if (id_kind[res_id] != IDK_NONE) {
                st = spv_fail(err_buf, err_buf_cap,
                              "Duplicate SSA Result ID definition %%%u at word %u", res_id, pc);
                goto cleanup;
            }
            uint8_t kind = IDK_VALUE;
            if (spv_is_type_op(op)) kind = IDK_TYPE;
            else if (spv_is_const_op(op)) kind = IDK_CONST;
            else if (op == 59u) kind = in_func ? IDK_LOCAL_VAR : IDK_GLOBAL_VAR;
            else if (op == 54u) kind = IDK_FUNC;
            else if (op == 248u) kind = IDK_LABEL;
            else if (op == 11u) kind = IDK_EXT_SET;

            id_kind[res_id] = kind;
            def_func[res_id] = (in_func && op != 54u) ? func_count : 0u;
            def_block[res_id] = (in_func && block_count > 0u) ? (block_count - 1u) : 0u;
            def_order[res_id] = inst_order;
        }

        inst_order++;
        pc += wc;
    }

    if (in_func) {
        st = spv_fail(err_buf, err_buf_cap,
                      "Unclosed OpFunction #%u at end of module (missing OpFunctionEnd)%s",
                      func_count, 0u);
        goto cleanup;
    }
    if (mem_model_count != 1u) {
        st = spv_fail(err_buf, err_buf_cap,
                      "SPIR-V module must have exactly 1 OpMemoryModel (found %u)%s",
                      mem_model_count, 0u);
        goto cleanup;
    }
    if (entry_count == 0u || func_count == 0u) {
        st = spv_fail(err_buf, err_buf_cap,
                      "SPIR-V module missing OpEntryPoint (%u) or OpFunction (%u)",
                      entry_count, func_count);
        goto cleanup;
    }

    /* Verify OpEntryPoint function & interface variable references */
    uint32_t check_entries = entry_count < 64u ? entry_count : 64u;
    for (uint32_t e = 0u; e < check_entries; ++e) {
        uint32_t epc = entry_pcs[e];
        uint32_t ewc = words[epc] >> 16;
        uint32_t fn_id = words[epc + 2u];
        if (id_kind[fn_id] != IDK_FUNC) {
            st = spv_fail(err_buf, err_buf_cap,
                          "OpEntryPoint target %%%u is not a defined OpFunction (kind %u)",
                          fn_id, id_kind[fn_id]);
            goto cleanup;
        }
        uint32_t sw = spv_str_words(words, epc + 3u, epc + ewc);
        for (uint32_t k = 3u + sw; k < ewc; ++k) {
            uint32_t iv = words[epc + k];
            if (id_kind[iv] != IDK_GLOBAL_VAR) {
                st = spv_fail(err_buf, err_buf_cap,
                              "OpEntryPoint interface ID %%%u is not a global OpVariable (kind %u)",
                              iv, id_kind[iv]);
                goto cleanup;
            }
        }
    }

cleanup:
    x3d_free(&al, mem, total_alloc);
    return st;
}
