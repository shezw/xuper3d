/* xuper3d | Shader Reflection, Location/Slot Binding & Default Uniform Layout | 2026-12-31
 * @link: https://shezw.com | @author: shezw | @email: hello@shezw.com */
#include "xuper3d/x3d_ir.h"
#include <stdio.h>
#include <string.h>

static uint32_t align_up_u32(uint32_t val, uint32_t align)
{
    if (align <= 1u) return val;
    return (val + (align - 1u)) & ~(align - 1u);
}

static void copy_name128(char dst[128], const char *src)
{
    if (!src) {
        dst[0] = '\0';
        return;
    }
    size_t n = strlen(src);
    if (n >= 127u) n = 127u;
    memcpy(dst, src, n);
    dst[n] = '\0';
}

static uint32_t refl_location_slots(const X3dIrModule *m, X3dTypeId tid)
{
    if (tid >= m->type_count) return 1u;
    const X3dIrType *ty = &m->types[tid];
    if (ty->kind == X3D_TYPE_MAT) {
        return ty->cols ? (uint32_t)ty->cols : 1u;
    }
    if (ty->kind == X3D_TYPE_ARRAY) {
        uint32_t len = ty->array_len ? ty->array_len : 1u;
        return len * refl_location_slots(m, ty->elem_type);
    }
    return 1u;
}

static X3dReflType map_refl_type(const X3dIrModule *m, X3dTypeId tid, uint32_t *out_array_size)
{
    uint32_t arr_sz = 1u;
    while (tid < m->type_count && m->types[tid].kind == X3D_TYPE_ARRAY) {
        uint32_t len = m->types[tid].array_len ? m->types[tid].array_len : 1u;
        arr_sz *= len;
        tid = m->types[tid].elem_type;
    }
    if (tid < m->type_count && m->types[tid].kind == X3D_TYPE_RUNTIME_ARRAY) {
        arr_sz = 0u;
        tid = m->types[tid].elem_type;
    }
    if (out_array_size) *out_array_size = arr_sz;
    if (tid >= m->type_count) return X3D_REFL_FLOAT;

    const X3dIrType *ty = &m->types[tid];
    switch (ty->kind) {
        case X3D_TYPE_F32:
        case X3D_TYPE_F16:
            return X3D_REFL_FLOAT;
        case X3D_TYPE_I32:
            return X3D_REFL_INT;
        case X3D_TYPE_U32:
            return X3D_REFL_UINT;
        case X3D_TYPE_BOOL:
            return X3D_REFL_BOOL;
        case X3D_TYPE_ATOMIC:
            if (ty->elem_type == m->t_i32) return X3D_REFL_INT;
            return X3D_REFL_UINT;
        case X3D_TYPE_VEC: {
            X3dIrTypeKind ek = (ty->elem_type < m->type_count) ? m->types[ty->elem_type].kind : X3D_TYPE_F32;
            if (ek == X3D_TYPE_I32) {
                if (ty->cols == 2u) return X3D_REFL_IVEC2;
                if (ty->cols == 3u) return X3D_REFL_IVEC3;
                return X3D_REFL_IVEC4;
            }
            if (ek == X3D_TYPE_U32) {
                if (ty->cols == 2u) return X3D_REFL_UVEC2;
                if (ty->cols == 3u) return X3D_REFL_UVEC3;
                return X3D_REFL_UVEC4;
            }
            if (ek == X3D_TYPE_BOOL) {
                if (ty->cols == 2u) return X3D_REFL_BVEC2;
                if (ty->cols == 3u) return X3D_REFL_BVEC3;
                return X3D_REFL_BVEC4;
            }
            if (ty->cols == 2u) return X3D_REFL_VEC2;
            if (ty->cols == 3u) return X3D_REFL_VEC3;
            return X3D_REFL_VEC4;
        }
        case X3D_TYPE_MAT:
            if (ty->cols == 2u && ty->rows == 2u) return X3D_REFL_MAT2;
            if (ty->cols == 3u && ty->rows == 3u) return X3D_REFL_MAT3;
            if (ty->cols == 4u && ty->rows == 4u) return X3D_REFL_MAT4;
            if (ty->cols == 2u && ty->rows == 3u) return X3D_REFL_MAT2X3;
            if (ty->cols == 2u && ty->rows == 4u) return X3D_REFL_MAT2X4;
            if (ty->cols == 3u && ty->rows == 2u) return X3D_REFL_MAT3X2;
            if (ty->cols == 3u && ty->rows == 4u) return X3D_REFL_MAT3X4;
            if (ty->cols == 4u && ty->rows == 2u) return X3D_REFL_MAT4X2;
            if (ty->cols == 4u && ty->rows == 3u) return X3D_REFL_MAT4X3;
            return X3D_REFL_MAT4;
        case X3D_TYPE_COMBINED_SAMPLER: {
            if (ty->is_depth_tex || ty->is_comparison_sampler) {
                if (ty->tex_dim == X3D_TEX_DIM_CUBE) return X3D_REFL_SAMPLER_CUBE_SHADOW;
                if (ty->tex_dim == X3D_TEX_DIM_2D_ARRAY) return X3D_REFL_SAMPLER_2D_ARRAY_SHADOW;
                return X3D_REFL_SAMPLER_2D_SHADOW;
            }
            X3dIrTypeKind ek = (ty->elem_type < m->type_count) ? m->types[ty->elem_type].kind : X3D_TYPE_F32;
            if (ek == X3D_TYPE_I32) {
                if (ty->tex_dim == X3D_TEX_DIM_3D) return X3D_REFL_ISAMPLER_3D;
                if (ty->tex_dim == X3D_TEX_DIM_CUBE) return X3D_REFL_ISAMPLER_CUBE;
                if (ty->tex_dim == X3D_TEX_DIM_2D_ARRAY) return X3D_REFL_ISAMPLER_2D_ARRAY;
                return X3D_REFL_ISAMPLER_2D;
            }
            if (ek == X3D_TYPE_U32) {
                if (ty->tex_dim == X3D_TEX_DIM_3D) return X3D_REFL_USAMPLER_3D;
                if (ty->tex_dim == X3D_TEX_DIM_CUBE) return X3D_REFL_USAMPLER_CUBE;
                if (ty->tex_dim == X3D_TEX_DIM_2D_ARRAY) return X3D_REFL_USAMPLER_2D_ARRAY;
                return X3D_REFL_USAMPLER_2D;
            }
            if (ty->tex_dim == X3D_TEX_DIM_3D) return X3D_REFL_SAMPLER_3D;
            if (ty->tex_dim == X3D_TEX_DIM_CUBE) return X3D_REFL_SAMPLER_CUBE;
            if (ty->tex_dim == X3D_TEX_DIM_2D_ARRAY) return X3D_REFL_SAMPLER_2D_ARRAY;
            return X3D_REFL_SAMPLER_2D;
        }
        case X3D_TYPE_TEXTURE:
            return X3D_REFL_TEXTURE_ONLY;
        case X3D_TYPE_SAMPLER:
            return X3D_REFL_SAMPLER_ONLY;
        default:
            return X3D_REFL_FLOAT;
    }
}

static uint32_t type_std430_size(const X3dIrModule *m, X3dTypeId t, uint32_t *out_align)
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
        case X3D_TYPE_ATOMIC:
            align = 4u;
            size = 4u;
            break;
        case X3D_TYPE_F16:
            align = 2u;
            size = 2u;
            break;
        case X3D_TYPE_VEC: {
            uint32_t esz = (ty->elem_type == m->t_f16) ? 2u : 4u;
            if (ty->cols <= 1u) { align = esz; size = esz; }
            else if (ty->cols == 2u) { align = 2u * esz; size = 2u * esz; }
            else if (ty->cols == 3u) { align = 4u * esz; size = 3u * esz; }
            else { align = 4u * esz; size = 4u * esz; }
            break;
        }
        case X3D_TYPE_MAT: {
            uint32_t col_stride = (ty->rows == 2u) ? 8u : 16u;
            align = col_stride;
            size = (uint32_t)ty->cols * col_stride;
            break;
        }
        case X3D_TYPE_ARRAY: {
            uint32_t ea = 4u;
            uint32_t esz = type_std430_size(m, ty->elem_type, &ea);
            align = ea;
            uint32_t stride = ty->byte_stride ? ty->byte_stride : align_up_u32(esz, ea);
            uint32_t len = ty->array_len ? ty->array_len : 1u;
            size = stride * len;
            break;
        }
        case X3D_TYPE_RUNTIME_ARRAY: {
            uint32_t ea = 4u;
            uint32_t esz = type_std430_size(m, ty->elem_type, &ea);
            align = ea;
            size = ty->byte_stride ? ty->byte_stride : align_up_u32(esz, ea);
            break;
        }
        case X3D_TYPE_STRUCT: {
            if (ty->field_count == 0u) {
                align = 4u;
                size = 0u;
                break;
            }
            uint32_t off = 0u;
            uint32_t max_a = 4u;
            for (uint32_t i = 0u; i < ty->field_count; ++i) {
                const X3dIrField *f = &ty->fields[i];
                uint32_t fa = 4u;
                uint32_t fsz = type_std430_size(m, f->type, &fa);
                off = align_up_u32(off, fa);
                off += fsz;
                if (fa > max_a) max_a = fa;
            }
            align = max_a;
            size = align_up_u32(off, max_a);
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

static void compute_strides(const X3dIrModule *m, X3dTypeId tid, bool is_row_major,
                            uint32_t *out_arr_stride, uint32_t *out_mat_stride)
{
    *out_arr_stride = 0u;
    *out_mat_stride = 0u;
    if (tid >= m->type_count) return;
    const X3dIrType *ty = &m->types[tid];
    if (ty->kind == X3D_TYPE_ARRAY) {
        uint32_t ea = 4u;
        uint32_t esz = x3d_ir_type_std140_size(m, ty->elem_type, &ea);
        *out_arr_stride = align_up_u32(esz, align_up_u32(ea, 16u));
        if (ty->elem_type < m->type_count && m->types[ty->elem_type].kind == X3D_TYPE_MAT) {
            *out_mat_stride = 16u;
        }
    } else if (ty->kind == X3D_TYPE_MAT) {
        (void)is_row_major;
        *out_mat_stride = 16u;
    }
}

typedef struct {
    X3dReflUniform *items;
    uint32_t        count;
    uint32_t        cap;
} UnifList;

static void unif_list_push(X3dArena *arena, UnifList *list, const X3dReflUniform *u)
{
    if (list->count >= list->cap) {
        uint32_t ncap = list->cap ? list->cap * 2u : 32u;
        X3dReflUniform *ni = (X3dReflUniform *)x3d_arena_alloc(
            arena, (size_t)ncap * sizeof(X3dReflUniform), _Alignof(X3dReflUniform));
        if (!ni) return;
        if (list->count && list->items) {
            memcpy(ni, list->items, (size_t)list->count * sizeof(X3dReflUniform));
        }
        list->items = ni;
        list->cap = ncap;
    }
    list->items[list->count++] = *u;
}

static uint32_t emit_refl_uniform_tree(const X3dIrModule *m, UnifList *list, const char *prefix,
                                       X3dTypeId tid, uint32_t base_offset, int32_t ubo_idx,
                                       uint32_t group, uint32_t binding, bool is_row_major)
{
    if (tid >= m->type_count) return 0u;
    const X3dIrType *ty = &m->types[tid];

    if (ty->kind == X3D_TYPE_STRUCT) {
        uint32_t off = 0u;
        uint32_t added = 0u;
        for (uint32_t i = 0u; i < ty->field_count; ++i) {
            const X3dIrField *f = &ty->fields[i];
            uint32_t fa = 4u;
            uint32_t fsz = x3d_ir_type_std140_size(m, f->type, &fa);
            if (f->is_row_major && f->type < m->type_count &&
                m->types[f->type].kind == X3D_TYPE_MAT) {
                fa = 16u;
                fsz = (uint32_t)m->types[f->type].rows * 16u;
            }
            off = align_up_u32(off, fa);
            char full_name[128];
            if (prefix && prefix[0]) {
                snprintf(full_name, sizeof(full_name), "%s.%s", prefix, f->name ? f->name : "");
            } else {
                copy_name128(full_name, f->name);
            }
            added += emit_refl_uniform_tree(m, list, full_name, f->type, base_offset + off,
                                            ubo_idx, group, binding, f->is_row_major);
            off += fsz;
        }
        return added;
    }

    if (ty->kind == X3D_TYPE_ARRAY && ty->elem_type < m->type_count &&
        m->types[ty->elem_type].kind == X3D_TYPE_STRUCT) {
        uint32_t ea = 4u;
        uint32_t esz = x3d_ir_type_std140_size(m, ty->elem_type, &ea);
        uint32_t stride = align_up_u32(esz, align_up_u32(ea, 16u));
        uint32_t len = ty->array_len ? ty->array_len : 1u;
        uint32_t added = 0u;
        for (uint32_t idx = 0u; idx < len; ++idx) {
            char elem_prefix[128];
            snprintf(elem_prefix, sizeof(elem_prefix), "%s[%u]", prefix ? prefix : "", idx);
            added += emit_refl_uniform_tree(m, list, elem_prefix, ty->elem_type,
                                            base_offset + idx * stride,
                                            ubo_idx, group, binding, is_row_major);
        }
        return added;
    }

    uint32_t align = 4u;
    uint32_t sz = x3d_ir_type_std140_size(m, tid, &align);
    if (is_row_major && ty->kind == X3D_TYPE_MAT) {
        sz = (uint32_t)ty->rows * 16u;
    }

    X3dReflUniform u;
    memset(&u, 0, sizeof(u));
    copy_name128(u.name, prefix);
    u.type = map_refl_type(m, tid, &u.array_size);
    u.byte_offset = base_offset;
    u.byte_size = sz;
    compute_strides(m, tid, is_row_major, &u.array_stride, &u.matrix_stride);
    u.is_array = (ty->kind == X3D_TYPE_ARRAY || ty->kind == X3D_TYPE_RUNTIME_ARRAY);
    u.is_row_major = is_row_major;
    u.ubo_index = ubo_idx;
    u.texture_slot = -1;
    u.sampler_slot = -1;
    u.group = group;
    u.binding = binding;
    unif_list_push(m->arena, list, &u);
    return 1u;
}

static void scan_expr_features(const X3dIrModule *m, const X3dIrExpr *e, X3dShaderReflection *refl)
{
    if (!e) return;
    switch (e->kind) {
        case X3D_EXPR_VAR:
            if (e->u.var_id < m->var_count) {
                X3dBuiltin b = m->vars[e->u.var_id].builtin;
                if (b == X3D_BUILTIN_POINT_COORD) refl->uses_point_coord = true;
                if (b == X3D_BUILTIN_FRAG_DEPTH) refl->writes_frag_depth = true;
            }
            break;
        case X3D_EXPR_SWIZZLE:
            scan_expr_features(m, e->u.swizzle.base, refl);
            break;
        case X3D_EXPR_MEMBER:
            scan_expr_features(m, e->u.member.base, refl);
            break;
        case X3D_EXPR_INDEX:
            scan_expr_features(m, e->u.index.base, refl);
            scan_expr_features(m, e->u.index.index, refl);
            break;
        case X3D_EXPR_CONSTRUCT:
            for (uint32_t i = 0u; i < e->u.construct.arg_count; ++i) {
                scan_expr_features(m, e->u.construct.args[i], refl);
            }
            break;
        case X3D_EXPR_CAST:
            scan_expr_features(m, e->u.cast.arg, refl);
            break;
        case X3D_EXPR_UNARY:
            scan_expr_features(m, e->u.unary.arg, refl);
            break;
        case X3D_EXPR_BINARY:
            scan_expr_features(m, e->u.binary.lhs, refl);
            scan_expr_features(m, e->u.binary.rhs, refl);
            break;
        case X3D_EXPR_SELECT:
            scan_expr_features(m, e->u.select.cond, refl);
            scan_expr_features(m, e->u.select.then_e, refl);
            scan_expr_features(m, e->u.select.else_e, refl);
            break;
        case X3D_EXPR_CALL_FUNC:
            for (uint32_t i = 0u; i < e->u.call_func.arg_count; ++i) {
                scan_expr_features(m, e->u.call_func.args[i], refl);
            }
            break;
        case X3D_EXPR_CALL_BUILTIN: {
            X3dBuiltinFn fn = e->u.call_builtin.fn;
            if (fn == X3D_BFN_DPDX || fn == X3D_BFN_DPDY || fn == X3D_BFN_FWIDTH) {
                refl->uses_derivatives = true;
            }
            for (uint32_t i = 0u; i < e->u.call_builtin.arg_count; ++i) {
                scan_expr_features(m, e->u.call_builtin.args[i], refl);
            }
            break;
        }
        default:
            break;
    }
}

static void scan_stmt_features(const X3dIrModule *m, const X3dIrStmt *s, X3dShaderReflection *refl)
{
    if (!s) return;
    switch (s->kind) {
        case X3D_STMT_BLOCK:
            for (uint32_t i = 0u; i < s->u.block.count; ++i) {
                scan_stmt_features(m, s->u.block.stmts[i], refl);
            }
            break;
        case X3D_STMT_VAR_DECL:
            scan_expr_features(m, s->u.var_decl.init, refl);
            break;
        case X3D_STMT_ASSIGN:
            scan_expr_features(m, s->u.assign.lhs, refl);
            scan_expr_features(m, s->u.assign.rhs, refl);
            break;
        case X3D_STMT_IF:
            scan_expr_features(m, s->u.if_s.cond, refl);
            scan_stmt_features(m, s->u.if_s.then_s, refl);
            scan_stmt_features(m, s->u.if_s.else_s, refl);
            break;
        case X3D_STMT_FOR:
            scan_stmt_features(m, s->u.for_s.init, refl);
            scan_expr_features(m, s->u.for_s.cond, refl);
            scan_expr_features(m, s->u.for_s.step, refl);
            scan_stmt_features(m, s->u.for_s.body, refl);
            break;
        case X3D_STMT_WHILE:
        case X3D_STMT_DO_WHILE:
            scan_expr_features(m, s->u.loop_s.cond, refl);
            scan_stmt_features(m, s->u.loop_s.body, refl);
            break;
        case X3D_STMT_SWITCH:
            scan_expr_features(m, s->u.switch_s.selector, refl);
            for (uint32_t i = 0u; i < s->u.switch_s.case_count; ++i) {
                scan_stmt_features(m, s->u.switch_s.cases[i].body, refl);
            }
            break;
        case X3D_STMT_DISCARD:
            refl->uses_discard = true;
            break;
        case X3D_STMT_RETURN:
            scan_expr_features(m, s->u.ret.value, refl);
            break;
        case X3D_STMT_EXPR:
            scan_expr_features(m, s->u.expr_s.expr, refl);
            break;
        case X3D_STMT_BREAK:
        case X3D_STMT_CONTINUE:
            break;
    }
}

static bool unwrapped_is_kind(const X3dIrModule *m, X3dTypeId tid, X3dIrTypeKind kind, uint32_t *out_count)
{
    uint32_t count = 1u;
    while (tid < m->type_count && m->types[tid].kind == X3D_TYPE_ARRAY) {
        count *= (m->types[tid].array_len ? m->types[tid].array_len : 1u);
        tid = m->types[tid].elem_type;
    }
    if (tid < m->type_count && m->types[tid].kind == kind) {
        if (out_count) *out_count = count;
        return true;
    }
    return false;
}

X3dStatus x3d_build_reflection(X3dIrModule *m, const X3dCompileOptions *opts,
                               const X3dAllocator *out_alloc, X3dShaderReflection *out_refl)
{
    if (!m || !opts || !out_refl) return X3D_ERR_INVALID_ARG;
    memset(out_refl, 0, sizeof(*out_refl));

    /* 1. Stage inputs & outputs: apply explicit_attrs, reserve explicit locations, assign sequential locations */
    enum { MAX_LOC_SLOTS = 256 };
    bool used_in_locs[MAX_LOC_SLOTS] = {false};
    bool used_out_locs[MAX_LOC_SLOTS] = {false};

    uint32_t input_count = 0u;
    uint32_t output_count = 0u;

    for (uint32_t i = 0u; i < m->global_count; ++i) {
        X3dVarId gid = m->globals[i];
        if (gid >= m->var_count) continue;
        X3dIrVar *v = &m->vars[gid];
        if (v->storage == X3D_STORAGE_STAGE_IN) {
            if (v->builtin != X3D_BUILTIN_NONE) {
                v->location = -1;
                continue;
            }
            if (opts->stage == X3D_STAGE_VERTEX && v->location < 0 && v->name && opts->explicit_attrs) {
                for (uint32_t a = 0u; a < opts->explicit_attr_count; ++a) {
                    if (opts->explicit_attrs[a].attr_name &&
                        strcmp(opts->explicit_attrs[a].attr_name, v->name) == 0) {
                        v->location = (int32_t)opts->explicit_attrs[a].location;
                        break;
                    }
                }
            }
            if (v->location >= 0) {
                uint32_t slots = refl_location_slots(m, v->type);
                for (uint32_t s = 0u; s < slots && (uint32_t)v->location + s < MAX_LOC_SLOTS; ++s) {
                    used_in_locs[(uint32_t)v->location + s] = true;
                }
            }
            input_count++;
        } else if (v->storage == X3D_STORAGE_STAGE_OUT) {
            if (v->builtin != X3D_BUILTIN_NONE) {
                v->location = -1;
                continue;
            }
            if (v->location >= 0) {
                uint32_t slots = refl_location_slots(m, v->type);
                for (uint32_t s = 0u; s < slots && (uint32_t)v->location + s < MAX_LOC_SLOTS; ++s) {
                    used_out_locs[(uint32_t)v->location + s] = true;
                }
            }
            output_count++;
        }
    }

    for (uint32_t i = 0u; i < m->global_count; ++i) {
        X3dVarId gid = m->globals[i];
        if (gid >= m->var_count) continue;
        X3dIrVar *v = &m->vars[gid];
        if (v->builtin != X3D_BUILTIN_NONE) continue;

        if (v->storage == X3D_STORAGE_STAGE_IN && v->location < 0) {
            uint32_t slots = refl_location_slots(m, v->type);
            for (uint32_t loc = 0u; loc + slots <= MAX_LOC_SLOTS; ++loc) {
                bool free_range = true;
                for (uint32_t s = 0u; s < slots; ++s) {
                    if (used_in_locs[loc + s]) { free_range = false; break; }
                }
                if (free_range) {
                    v->location = (int32_t)loc;
                    for (uint32_t s = 0u; s < slots; ++s) used_in_locs[loc + s] = true;
                    break;
                }
            }
        } else if (v->storage == X3D_STORAGE_STAGE_OUT && v->location < 0) {
            uint32_t slots = refl_location_slots(m, v->type);
            for (uint32_t loc = 0u; loc + slots <= MAX_LOC_SLOTS; ++loc) {
                bool free_range = true;
                for (uint32_t s = 0u; s < slots; ++s) {
                    if (used_out_locs[loc + s]) { free_range = false; break; }
                }
                if (free_range) {
                    v->location = (int32_t)loc;
                    for (uint32_t s = 0u; s < slots; ++s) used_out_locs[loc + s] = true;
                    break;
                }
            }
        }
    }

    if (input_count > 0u) {
        out_refl->inputs = (X3dReflStageVar *)x3d_calloc(out_alloc, input_count, sizeof(X3dReflStageVar));
        if (!out_refl->inputs) return X3D_ERR_NOMEM;
        out_refl->input_count = input_count;
        uint32_t idx = 0u;
        for (uint32_t i = 0u; i < m->global_count; ++i) {
            const X3dIrVar *v = &m->vars[m->globals[i]];
            if (v->storage == X3D_STORAGE_STAGE_IN && v->builtin == X3D_BUILTIN_NONE) {
                X3dReflStageVar *sv = &out_refl->inputs[idx++];
                copy_name128(sv->name, v->name);
                sv->type = map_refl_type(m, v->type, &sv->array_size);
                sv->location = v->location;
            }
        }
    }

    if (output_count > 0u) {
        out_refl->outputs = (X3dReflStageVar *)x3d_calloc(out_alloc, output_count, sizeof(X3dReflStageVar));
        if (!out_refl->outputs) return X3D_ERR_NOMEM;
        out_refl->output_count = output_count;
        uint32_t idx = 0u;
        for (uint32_t i = 0u; i < m->global_count; ++i) {
            const X3dIrVar *v = &m->vars[m->globals[i]];
            if (v->storage == X3D_STORAGE_STAGE_OUT && v->builtin == X3D_BUILTIN_NONE) {
                X3dReflStageVar *sv = &out_refl->outputs[idx++];
                copy_name128(sv->name, v->name);
                sv->type = map_refl_type(m, v->type, &sv->array_size);
                sv->location = v->location;
            }
        }
    }

    /* 2. Uniforms, texture/sampler slots, default uniform block layout, and UBO/SSBO blocks */
    UnifList unifs = {NULL, 0u, 0u};
    uint32_t block_count = 0u;
    for (uint32_t i = 0u; i < m->global_count; ++i) {
        const X3dIrVar *v = &m->vars[m->globals[i]];
        if (v->storage == X3D_STORAGE_UNIFORM || v->storage == X3D_STORAGE_STORAGE) {
            block_count++;
        }
    }

    if (block_count > 0u) {
        out_refl->blocks = (X3dReflBlock *)x3d_calloc(out_alloc, block_count, sizeof(X3dReflBlock));
        if (!out_refl->blocks) {
            if (out_refl->inputs) x3d_free(out_alloc, out_refl->inputs, out_refl->input_count * sizeof(X3dReflStageVar));
            if (out_refl->outputs) x3d_free(out_alloc, out_refl->outputs, out_refl->output_count * sizeof(X3dReflStageVar));
            memset(out_refl, 0, sizeof(*out_refl));
            return X3D_ERR_NOMEM;
        }
        out_refl->block_count = block_count;
    }

    int32_t next_tex_slot = 0;
    int32_t next_samp_slot = 0;
    uint32_t default_ubo_offset = 0u;
    uint32_t cur_block_idx = 0u;

    for (uint32_t i = 0u; i < m->global_count; ++i) {
        X3dVarId gid = m->globals[i];
        if (gid >= m->var_count) continue;
        X3dIrVar *v = &m->vars[gid];

        if (v->storage == X3D_STORAGE_UNIFORM_CONSTANT) {
            uint32_t res_count = 1u;
            if (unwrapped_is_kind(m, v->type, X3D_TYPE_COMBINED_SAMPLER, &res_count)) {
                int32_t slot = next_tex_slot > next_samp_slot ? next_tex_slot : next_samp_slot;
                v->texture_slot = slot;
                v->sampler_slot = slot;
                next_tex_slot = slot + (int32_t)res_count;
                next_samp_slot = slot + (int32_t)res_count;

                X3dReflUniform u;
                memset(&u, 0, sizeof(u));
                copy_name128(u.name, v->name);
                u.type = map_refl_type(m, v->type, &u.array_size);
                u.is_array = (v->type < m->type_count && m->types[v->type].kind == X3D_TYPE_ARRAY);
                u.ubo_index = -1;
                u.texture_slot = v->texture_slot;
                u.sampler_slot = v->sampler_slot;
                u.group = v->group;
                u.binding = v->binding;
                unif_list_push(m->arena, &unifs, &u);
            } else if (unwrapped_is_kind(m, v->type, X3D_TYPE_TEXTURE, &res_count)) {
                v->texture_slot = next_tex_slot;
                v->sampler_slot = -1;
                next_tex_slot += (int32_t)res_count;

                X3dReflUniform u;
                memset(&u, 0, sizeof(u));
                copy_name128(u.name, v->name);
                u.type = X3D_REFL_TEXTURE_ONLY;
                u.array_size = res_count;
                u.is_array = (v->type < m->type_count && m->types[v->type].kind == X3D_TYPE_ARRAY);
                u.ubo_index = -1;
                u.texture_slot = v->texture_slot;
                u.sampler_slot = -1;
                u.group = v->group;
                u.binding = v->binding;
                unif_list_push(m->arena, &unifs, &u);
            } else if (unwrapped_is_kind(m, v->type, X3D_TYPE_SAMPLER, &res_count)) {
                v->texture_slot = -1;
                v->sampler_slot = next_samp_slot;
                next_samp_slot += (int32_t)res_count;

                X3dReflUniform u;
                memset(&u, 0, sizeof(u));
                copy_name128(u.name, v->name);
                u.type = X3D_REFL_SAMPLER_ONLY;
                u.array_size = res_count;
                u.is_array = (v->type < m->type_count && m->types[v->type].kind == X3D_TYPE_ARRAY);
                u.ubo_index = -1;
                u.texture_slot = -1;
                u.sampler_slot = v->sampler_slot;
                u.group = v->group;
                u.binding = v->binding;
                unif_list_push(m->arena, &unifs, &u);
            } else {
                v->texture_slot = -1;
                v->sampler_slot = -1;
                uint32_t align = 4u;
                uint32_t sz = x3d_ir_type_std140_size(m, v->type, &align);
                default_ubo_offset = align_up_u32(default_ubo_offset, align);
                v->byte_offset = default_ubo_offset;
                emit_refl_uniform_tree(m, &unifs, v->name, v->type, v->byte_offset,
                                       -1, v->group, v->binding, false);
                default_ubo_offset += sz;
            }
        } else if (v->storage == X3D_STORAGE_UNIFORM || v->storage == X3D_STORAGE_STORAGE) {
            v->texture_slot = -1;
            v->sampler_slot = -1;
            bool is_ssbo = (v->storage == X3D_STORAGE_STORAGE);
            X3dReflBlock *blk = &out_refl->blocks[cur_block_idx];
            const X3dIrType *bty = (v->type < m->type_count) ? &m->types[v->type] : NULL;

            const char *bname = v->name;
            if (m->source_lang != X3D_SHADER_LANG_WGSL && bty &&
                bty->kind == X3D_TYPE_STRUCT && bty->struct_name && bty->struct_name[0]) {
                bname = bty->struct_name;
            } else if ((!bname || !bname[0]) && bty && bty->struct_name) {
                bname = bty->struct_name;
            }
            copy_name128(blk->name, bname);
            blk->group = v->group;
            blk->binding = v->binding;
            blk->is_storage = is_ssbo;
            blk->read_only = is_ssbo ? v->read_only : true;

            if (is_ssbo) {
                blk->byte_size = type_std430_size(m, v->type, NULL);
                blk->active_member_count = (bty && bty->kind == X3D_TYPE_STRUCT) ? bty->field_count : 1u;
            } else {
                blk->byte_size = x3d_ir_type_std140_size(m, v->type, NULL);
                uint32_t added = 0u;
                if (bty && bty->kind == X3D_TYPE_STRUCT) {
                    added = emit_refl_uniform_tree(m, &unifs, "", v->type, 0u,
                                                   (int32_t)cur_block_idx, v->group, v->binding, false);
                } else {
                    added = emit_refl_uniform_tree(m, &unifs, v->name, v->type, 0u,
                                                   (int32_t)cur_block_idx, v->group, v->binding, false);
                }
                blk->active_member_count = added;
            }
            cur_block_idx++;
        } else {
            v->texture_slot = -1;
            v->sampler_slot = -1;
        }
    }

    out_refl->default_uniform_bytes = default_ubo_offset > 0u ? align_up_u32(default_ubo_offset, 16u) : 0u;

    if (unifs.count > 0u) {
        out_refl->uniforms = (X3dReflUniform *)x3d_calloc(out_alloc, unifs.count, sizeof(X3dReflUniform));
        if (!out_refl->uniforms) {
            if (out_refl->inputs) x3d_free(out_alloc, out_refl->inputs, out_refl->input_count * sizeof(X3dReflStageVar));
            if (out_refl->outputs) x3d_free(out_alloc, out_refl->outputs, out_refl->output_count * sizeof(X3dReflStageVar));
            if (out_refl->blocks) x3d_free(out_alloc, out_refl->blocks, out_refl->block_count * sizeof(X3dReflBlock));
            memset(out_refl, 0, sizeof(*out_refl));
            return X3D_ERR_NOMEM;
        }
        memcpy(out_refl->uniforms, unifs.items, (size_t)unifs.count * sizeof(X3dReflUniform));
        out_refl->uniform_count = unifs.count;
    }

    /* 3. Compute workgroup_size & shader feature flags */
    if (opts->stage == X3D_STAGE_COMPUTE && m->entry_func < m->func_count) {
        const X3dIrFunc *ef = &m->funcs[m->entry_func];
        out_refl->workgroup_size[0] = ef->workgroup_size[0] ? ef->workgroup_size[0] : 1u;
        out_refl->workgroup_size[1] = ef->workgroup_size[1] ? ef->workgroup_size[1] : 1u;
        out_refl->workgroup_size[2] = ef->workgroup_size[2] ? ef->workgroup_size[2] : 1u;
    }

    for (uint32_t fi = 0u; fi < m->func_count; ++fi) {
        scan_stmt_features(m, m->funcs[fi].body, out_refl);
    }

    return X3D_OK;
}
