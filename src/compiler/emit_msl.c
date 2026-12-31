/* xuper3d | Apple Metal Shading Language (MSL 2.1+) Code Generator | 2026-12-31
 * @link: https://shezw.com | @author: shezw | @email: hello@shezw.com */
#include "xuper3d/x3d_ir.h"
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    const X3dIrModule         *m;
    const X3dCompileOptions   *opts;
    const X3dShaderReflection *refl;
    X3dStrBuf                  sb;
    uint32_t                   indent;
    bool                       error;

    /* Per-module scanned metadata */
    bool                       needs_mod;
    bool                       needs_inv2;
    bool                       needs_inv3;
    bool                       needs_inv4;
    bool                       needs_mat_comp_mult;
    bool                       needs_outer_prod;
    bool                       needs_s140_mat[5]; /* indexed by cols 2..4 for rows==2 */
    bool                       needs_s140_arr_f32;
    bool                       needs_s140_arr_i32;
    bool                       needs_s140_arr_u32;
    bool                       needs_s140_arr_f2;
    bool                       needs_s140_arr_i2;
    bool                       needs_s140_arr_u2;
    bool                       needs_s140_arr_f3;
    bool                       needs_s140_arr_i3;
    bool                       needs_s140_arr_u3;

    /* Per-type & per-var flags (allocated from scratch arena) */
    uint8_t                   *type_state;    /* 0=unvisited, 1=visiting, 2=emitted */
    bool                      *type_is_s140;  /* struct used inside std140 UBO */
    bool                      *var_has_decl;  /* local var has X3D_STMT_VAR_DECL */
    bool                      *var_emitted;   /* local var already declared */

    /* Active stage I/O presence */
    bool                       has_vs_stage_in;
    bool                       has_vid;
    bool                       has_iid;
    bool                       has_point_size;
    bool                       has_frag_coord;
    bool                       has_front_facing;
    bool                       has_point_coord;
    bool                       has_frag_depth;
    bool                       has_sample_id;
    bool                       has_sample_mask_in;
    bool                       has_sample_mask_out;
    bool                       has_cs_gid;
    bool                       has_cs_lid;
    bool                       has_cs_lidx;
    bool                       has_cs_wgid;
    bool                       has_cs_numwg;
    bool                       has_xfb;
} MslCtx;

static void msl_indent(MslCtx *c)
{
    for (uint32_t i = 0u; i < c->indent; ++i) {
        x3d_sb_append(&c->sb, "    ");
    }
}

static uint32_t msl_align_up(uint32_t val, uint32_t align)
{
    if (align <= 1u) return val;
    return (val + (align - 1u)) & ~(align - 1u);
}

static bool msl_is_reserved(const char *s)
{
    static const char *const kw[] = {
        "metal", "device", "constant", "thread", "threadgroup",
        "threadgroup_imageblock", "ray_data", "object_data",
        "kernel", "vertex", "fragment", "mesh", "object",
        "half", "half2", "half3", "half4",
        "bfloat", "bfloat2", "bfloat3", "bfloat4",
        "uchar", "ushort", "ulong", "uint",
        "uchar2", "uchar3", "uchar4", "ushort2", "ushort3", "ushort4",
        "char2", "char3", "char4", "short2", "short3", "short4",
        "float2", "float3", "float4", "int2", "int3", "int4", "uint2", "uint3", "uint4",
        "bool2", "bool3", "bool4",
        "packed_float2", "packed_float3", "packed_float4",
        "packed_int2", "packed_int3", "packed_int4",
        "packed_uint2", "packed_uint3", "packed_uint4",
        "float2x2", "float2x3", "float2x4",
        "float3x2", "float3x3", "float3x4",
        "float4x2", "float4x3", "float4x4",
        "sampler", "texture1d", "texture2d", "texture3d", "texturecube",
        "texture2d_array", "texture2d_ms", "depth2d", "depthcube", "depth2d_array",
        "atomic_int", "atomic_uint", "access", "filter", "address", "coord",
        "main", "class", "namespace", "template", "typename", "operator",
        "private", "public", "protected", "virtual", "explicit", "constexpr",
        "nullptr", "alignas", "alignof", "decltype", "noexcept", "static_assert",
        "reinterpret_cast", "static_cast", "const_cast", "dynamic_cast",
        "char", "short", "long", "signed", "unsigned", "double", "auto",
        "register", "volatile", "extern", "mutable", "friend", "this",
        "new", "delete", "try", "catch", "throw", "using", "sizeof"
    };
    if (!s || !s[0]) return true;
    for (size_t i = 0u; i < sizeof(kw) / sizeof(kw[0]); ++i) {
        if (strcmp(s, kw[i]) == 0) return true;
    }
    if (strncmp(s, "_x3d_", 5) == 0 || strncmp(s, "X3d", 3) == 0) return true;
    return false;
}

static void msl_emit_clean_chars(X3dStrBuf *sb, const char *s, bool prev_us)
{
    for (const char *p = s; *p; ++p) {
        char ch = *p;
        bool ok = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
                  (ch >= '0' && ch <= '9' && (prev_us || p != s)) || ch == '_';
        char out = ok ? ch : '_';
        if (out == '_' && prev_us) out = 'x';
        prev_us = (out == '_');
        x3d_sb_append_c(sb, out);
    }
}

static void msl_emit_ident(X3dStrBuf *sb, const char *name, const char *fallback, uint32_t id)
{
    if (!name || !name[0]) {
        x3d_sb_printf(sb, "%s_%u", fallback, id);
        return;
    }
    if (msl_is_reserved(name) || strstr(name, "__") != NULL) {
        x3d_sb_append(sb, "_m_");
        msl_emit_clean_chars(sb, name, true);
        return;
    }
    msl_emit_clean_chars(sb, name, false);
}

static void msl_emit_local_name(X3dStrBuf *sb, const X3dIrModule *m, X3dVarId vid)
{
    const char *nm = (vid < m->var_count && m->vars[vid].name && m->vars[vid].name[0])
                         ? m->vars[vid].name : "v";
    x3d_sb_printf(sb, "_v%u_", vid);
    msl_emit_clean_chars(sb, nm, true);
}

static void msl_emit_float_lit(X3dStrBuf *sb, float f)
{
    if (isnan(f) || isinf(f)) {
        x3d_sb_append(sb, "0.0f");
        return;
    }
    if (f == 0.0f) {
        x3d_sb_append(sb, signbit(f) ? "-0.0f" : "0.0f");
        return;
    }
    char buf[64];
    snprintf(buf, sizeof(buf), "%.9g", (double)f);
    bool has_dot_or_exp = false;
    for (const char *p = buf; *p; ++p) {
        if (*p == '.' || *p == 'e' || *p == 'E') {
            has_dot_or_exp = true;
            break;
        }
    }
    if (has_dot_or_exp) {
        x3d_sb_printf(sb, "%sf", buf);
    } else {
        x3d_sb_printf(sb, "%s.0f", buf);
    }
}

static bool msl_type_is_bool_or_bvec(const X3dIrModule *m, X3dTypeId tid, uint8_t *out_cols)
{
    if (tid >= m->type_count) return false;
    const X3dIrType *ty = &m->types[tid];
    if (ty->kind == X3D_TYPE_BOOL) {
        if (out_cols) *out_cols = 1u;
        return true;
    }
    if (ty->kind == X3D_TYPE_VEC && ty->elem_type < m->type_count &&
        m->types[ty->elem_type].kind == X3D_TYPE_BOOL) {
        if (out_cols) *out_cols = ty->cols;
        return true;
    }
    return false;
}

static bool msl_type_is_float_or_fvec(const X3dIrModule *m, X3dTypeId tid)
{
    if (tid >= m->type_count) return false;
    const X3dIrType *ty = &m->types[tid];
    if (ty->kind == X3D_TYPE_F32 || ty->kind == X3D_TYPE_F16) return true;
    if (ty->kind == X3D_TYPE_VEC && ty->elem_type < m->type_count) {
        X3dIrTypeKind ek = m->types[ty->elem_type].kind;
        return ek == X3D_TYPE_F32 || ek == X3D_TYPE_F16;
    }
    return false;
}

static bool msl_type_is_int_or_ivec(const X3dIrModule *m, X3dTypeId tid)
{
    if (tid >= m->type_count) return false;
    const X3dIrType *ty = &m->types[tid];
    if (ty->kind == X3D_TYPE_I32) return true;
    if (ty->kind == X3D_TYPE_VEC && ty->elem_type < m->type_count) {
        return m->types[ty->elem_type].kind == X3D_TYPE_I32;
    }
    return false;
}

static const char *msl_scalar_name(X3dIrTypeKind k)
{
    switch (k) {
        case X3D_TYPE_VOID: return "void";
        case X3D_TYPE_BOOL: return "bool";
        case X3D_TYPE_I32:  return "int";
        case X3D_TYPE_U32:  return "uint";
        case X3D_TYPE_F16:  return "half";
        case X3D_TYPE_F32:
        default:            return "float";
    }
}

static const char *msl_addr_space(X3dStorageClass sc, bool read_only)
{
    switch (sc) {
        case X3D_STORAGE_UNIFORM:
        case X3D_STORAGE_UNIFORM_CONSTANT:
            return "constant";
        case X3D_STORAGE_STORAGE:
            return read_only ? "const device" : "device";
        case X3D_STORAGE_WORKGROUP:
            return "threadgroup";
        default:
            return "thread";
    }
}

static void msl_emit_tex_type(MslCtx *c, const X3dIrType *ty, bool read_only)
{
    const X3dIrModule *m = c->m;
    if (ty->is_depth_tex || (ty->is_comparison_sampler && ty->kind != X3D_TYPE_SAMPLER)) {
        switch (ty->tex_dim) {
            case X3D_TEX_DIM_CUBE:
                x3d_sb_append(&c->sb, "depthcube<float>");
                return;
            case X3D_TEX_DIM_2D_ARRAY:
                x3d_sb_append(&c->sb, "depth2d_array<float>");
                return;
            case X3D_TEX_DIM_2D:
            default:
                x3d_sb_append(&c->sb, ty->is_multisampled ? "depth2d_ms<float>" : "depth2d<float>");
                return;
        }
    }
    X3dIrTypeKind ek = (ty->elem_type < m->type_count) ? m->types[ty->elem_type].kind : X3D_TYPE_F32;
    const char *st = (ek == X3D_TYPE_I32) ? "int" : ((ek == X3D_TYPE_U32) ? "uint" : "float");
    const char *acc = "";
    if (ty->is_storage_tex) {
        acc = read_only ? ", access::read" : ", access::write";
    }
    switch (ty->tex_dim) {
        case X3D_TEX_DIM_3D:
            x3d_sb_printf(&c->sb, "texture3d<%s%s>", st, acc);
            break;
        case X3D_TEX_DIM_CUBE:
            x3d_sb_printf(&c->sb, "texturecube<%s%s>", st, acc);
            break;
        case X3D_TEX_DIM_2D_ARRAY:
            x3d_sb_printf(&c->sb, "texture2d_array<%s%s>", st, acc);
            break;
        case X3D_TEX_DIM_2D:
        default:
            if (ty->is_multisampled) {
                x3d_sb_printf(&c->sb, "texture2d_ms<%s>", st);
            } else {
                x3d_sb_printf(&c->sb, "texture2d<%s%s>", st, acc);
            }
            break;
    }
}

/* Emit canonical value/thread MSL type name for `tid`. */
static void msl_emit_type(MslCtx *c, X3dTypeId tid)
{
    const X3dIrModule *m = c->m;
    if (tid >= m->type_count) {
        x3d_sb_append(&c->sb, "float");
        return;
    }
    const X3dIrType *ty = &m->types[tid];
    switch (ty->kind) {
        case X3D_TYPE_VOID:
        case X3D_TYPE_BOOL:
        case X3D_TYPE_I32:
        case X3D_TYPE_U32:
        case X3D_TYPE_F32:
        case X3D_TYPE_F16:
            x3d_sb_append(&c->sb, msl_scalar_name(ty->kind));
            break;
        case X3D_TYPE_VEC: {
            X3dIrTypeKind ek = (ty->elem_type < m->type_count) ? m->types[ty->elem_type].kind : X3D_TYPE_F32;
            x3d_sb_printf(&c->sb, "%s%u", msl_scalar_name(ek), (unsigned)ty->cols);
            break;
        }
        case X3D_TYPE_MAT:
            x3d_sb_printf(&c->sb, "float%ux%u", (unsigned)ty->cols, (unsigned)ty->rows);
            break;
        case X3D_TYPE_ARRAY: {
            uint32_t len = ty->array_len ? ty->array_len : 1u;
            x3d_sb_append(&c->sb, "array<");
            msl_emit_type(c, ty->elem_type);
            x3d_sb_printf(&c->sb, ", %uu>", len);
            break;
        }
        case X3D_TYPE_RUNTIME_ARRAY:
            msl_emit_type(c, ty->elem_type);
            break;
        case X3D_TYPE_STRUCT:
            x3d_sb_printf(&c->sb, "_X3dSt_%u_", tid);
            if (ty->struct_name && ty->struct_name[0]) {
                msl_emit_ident(&c->sb, ty->struct_name, "S", tid);
            }
            break;
        case X3D_TYPE_ATOMIC:
            if (ty->elem_type == m->t_i32) {
                x3d_sb_append(&c->sb, "atomic_int");
            } else {
                x3d_sb_append(&c->sb, "atomic_uint");
            }
            break;
        case X3D_TYPE_PTR:
            x3d_sb_printf(&c->sb, "%s ", msl_addr_space(ty->ptr_storage, false));
            msl_emit_type(c, ty->elem_type);
            x3d_sb_append(&c->sb, " *");
            break;
        case X3D_TYPE_TEXTURE:
        case X3D_TYPE_COMBINED_SAMPLER:
            msl_emit_tex_type(c, ty, false);
            break;
        case X3D_TYPE_SAMPLER:
            x3d_sb_append(&c->sb, "sampler");
            break;
    }
}

typedef enum {
    MSL_LAY_THREAD = 0,
    MSL_LAY_STD140 = 1,
    MSL_LAY_STD430 = 2
} MslLayoutMode;

/* Return whether a buffer field of type `tid` in `mode` uses an alternate representation
 * that requires conversion on read:
 *  - bool / bvecN -> uint / uint2 / packed_uint3 / uint4
 *  - vec3 / ivec3 / uvec3 -> packed_float3 / packed_int3 / packed_uint3
 *  - matCx2 in STD140 -> array<float4, C>
 *  - array<small, N> in STD140 -> array<_X3dS140_*, N> */
static const char *msl_s140_arr_wrap_name(const X3dIrModule *m, X3dTypeId elem_tid)
{
    if (elem_tid >= m->type_count) return NULL;
    const X3dIrType *et = &m->types[elem_tid];
    if (et->kind == X3D_TYPE_F32 || et->kind == X3D_TYPE_F16) return "_X3dS140_f1";
    if (et->kind == X3D_TYPE_I32) return "_X3dS140_i1";
    if (et->kind == X3D_TYPE_U32 || et->kind == X3D_TYPE_BOOL) return "_X3dS140_u1";
    if (et->kind == X3D_TYPE_VEC) {
        X3dIrTypeKind ek = (et->elem_type < m->type_count) ? m->types[et->elem_type].kind : X3D_TYPE_F32;
        if (et->cols == 2u) {
            if (ek == X3D_TYPE_I32) return "_X3dS140_i2";
            if (ek == X3D_TYPE_U32 || ek == X3D_TYPE_BOOL) return "_X3dS140_u2";
            return "_X3dS140_f2";
        }
        if (et->cols == 3u) {
            if (ek == X3D_TYPE_I32) return "_X3dS140_i3";
            if (ek == X3D_TYPE_U32 || ek == X3D_TYPE_BOOL) return "_X3dS140_u3";
            return "_X3dS140_f3";
        }
    }
    return NULL;
}

static void msl_mark_s140_type(MslCtx *c, X3dTypeId tid)
{
    if (tid >= c->m->type_count) return;
    const X3dIrType *ty = &c->m->types[tid];
    if (ty->kind == X3D_TYPE_MAT && ty->rows == 2u && ty->cols >= 2u && ty->cols <= 4u) {
        c->needs_s140_mat[ty->cols] = true;
    } else if (ty->kind == X3D_TYPE_ARRAY) {
        const char *wn = msl_s140_arr_wrap_name(c->m, ty->elem_type);
        if (wn) {
            if (strcmp(wn, "_X3dS140_f1") == 0) c->needs_s140_arr_f32 = true;
            else if (strcmp(wn, "_X3dS140_i1") == 0) c->needs_s140_arr_i32 = true;
            else if (strcmp(wn, "_X3dS140_u1") == 0) c->needs_s140_arr_u32 = true;
            else if (strcmp(wn, "_X3dS140_f2") == 0) c->needs_s140_arr_f2 = true;
            else if (strcmp(wn, "_X3dS140_i2") == 0) c->needs_s140_arr_i2 = true;
            else if (strcmp(wn, "_X3dS140_u2") == 0) c->needs_s140_arr_u2 = true;
            else if (strcmp(wn, "_X3dS140_f3") == 0) c->needs_s140_arr_f3 = true;
            else if (strcmp(wn, "_X3dS140_i3") == 0) c->needs_s140_arr_i3 = true;
            else if (strcmp(wn, "_X3dS140_u3") == 0) c->needs_s140_arr_u3 = true;
        }
        msl_mark_s140_type(c, ty->elem_type);
    } else if (ty->kind == X3D_TYPE_STRUCT) {
        if (!c->type_is_s140[tid]) {
            c->type_is_s140[tid] = true;
            for (uint32_t i = 0u; i < ty->field_count; ++i) {
                msl_mark_s140_type(c, ty->fields[i].type);
            }
        }
    }
}

/* Compute actual MSL byte size & natural alignment of a field emitted under `mode`. */
static uint32_t msl_buf_type_layout(const MslCtx *c, X3dTypeId tid, MslLayoutMode mode,
                                    uint32_t *out_msl_align, uint32_t *out_target_align)
{
    const X3dIrModule *m = c->m;
    if (tid >= m->type_count) {
        if (out_msl_align) *out_msl_align = 4u;
        if (out_target_align) *out_target_align = 4u;
        return 4u;
    }
    const X3dIrType *ty = &m->types[tid];
    uint32_t ma = 4u, ta = 4u, sz = 4u;

    switch (ty->kind) {
        case X3D_TYPE_BOOL:
        case X3D_TYPE_I32:
        case X3D_TYPE_U32:
        case X3D_TYPE_F32:
        case X3D_TYPE_ATOMIC:
            ma = 4u; ta = 4u; sz = 4u;
            break;
        case X3D_TYPE_F16:
            if (mode == MSL_LAY_STD140) { ma = 4u; ta = 4u; sz = 4u; }
            else { ma = 2u; ta = 2u; sz = 2u; }
            break;
        case X3D_TYPE_VEC: {
            uint32_t esz = (mode != MSL_LAY_STD140 && ty->elem_type == m->t_f16) ? 2u : 4u;
            if (ty->cols == 2u) {
                ma = 2u * esz; ta = 2u * esz; sz = 2u * esz;
            } else if (ty->cols == 3u) {
                /* Emitted as packed_*3: natural MSL align is esz, size is 3*esz, target align is 4*esz */
                ma = esz; ta = 4u * esz; sz = 3u * esz;
            } else {
                ma = 4u * esz; ta = 4u * esz; sz = 4u * esz;
            }
            break;
        }
        case X3D_TYPE_MAT:
            if (mode == MSL_LAY_STD140) {
                ma = 16u; ta = 16u; sz = (uint32_t)ty->cols * 16u;
            } else {
                uint32_t cs = (ty->rows == 2u) ? 8u : 16u;
                ma = cs; ta = cs; sz = (uint32_t)ty->cols * cs;
            }
            break;
        case X3D_TYPE_ARRAY: {
            uint32_t len = ty->array_len ? ty->array_len : 1u;
            if (mode == MSL_LAY_STD140) {
                const char *wn = msl_s140_arr_wrap_name(m, ty->elem_type);
                if (wn) {
                    ma = 4u; ta = 16u; sz = 16u * len;
                } else {
                    uint32_t ema = 4u, eta = 16u;
                    uint32_t esz = msl_buf_type_layout(c, ty->elem_type, MSL_LAY_STD140, &ema, &eta);
                    ma = ema;
                    ta = msl_align_up(eta, 16u);
                    sz = msl_align_up(esz, ma) * len;
                }
            } else {
                /* In std430, array<vec3, N> uses non-packed float3/int3/uint3 (stride 16) */
                if (ty->elem_type < m->type_count && m->types[ty->elem_type].kind == X3D_TYPE_VEC &&
                    m->types[ty->elem_type].cols == 3u) {
                    uint32_t esz = (m->types[ty->elem_type].elem_type == m->t_f16) ? 2u : 4u;
                    ma = 4u * esz; ta = 4u * esz; sz = (4u * esz) * len;
                } else {
                    uint32_t ema = 4u, eta = 4u;
                    uint32_t esz = msl_buf_type_layout(c, ty->elem_type, MSL_LAY_STD430, &ema, &eta);
                    ma = ema; ta = eta;
                    sz = msl_align_up(esz, ma) * len;
                }
            }
            break;
        }
        case X3D_TYPE_RUNTIME_ARRAY: {
            if (ty->elem_type < m->type_count && m->types[ty->elem_type].kind == X3D_TYPE_VEC &&
                m->types[ty->elem_type].cols == 3u) {
                ma = 16u; ta = 16u; sz = 16u;
            } else {
                uint32_t ema = 4u, eta = 4u;
                sz = msl_buf_type_layout(c, ty->elem_type, MSL_LAY_STD430, &ema, &eta);
                ma = ema; ta = eta;
            }
            break;
        }
        case X3D_TYPE_STRUCT: {
            MslLayoutMode sm = c->type_is_s140[tid] ? MSL_LAY_STD140 : MSL_LAY_STD430;
            uint32_t max_ma = 1u;
            uint32_t max_ta = (sm == MSL_LAY_STD140) ? 16u : 4u;
            uint32_t off = 0u;
            for (uint32_t i = 0u; i < ty->field_count; ++i) {
                uint32_t fma = 4u, fta = 4u;
                uint32_t fsz = msl_buf_type_layout(c, ty->fields[i].type, sm, &fma, &fta);
                off = msl_align_up(off, fta);
                off += fsz;
                if (fma > max_ma) max_ma = fma;
                if (fta > max_ta) max_ta = fta;
            }
            ma = max_ma;
            ta = (mode == MSL_LAY_STD140) ? msl_align_up(max_ta, 16u) : max_ta;
            sz = msl_align_up(off, max_ta);
            if (sz == 0u) sz = 4u;
            break;
        }
        default:
            ma = 4u; ta = 4u; sz = 4u;
            break;
    }
    if (out_msl_align) *out_msl_align = ma;
    if (out_target_align) *out_target_align = ta;
    return sz;
}

static void msl_emit_buf_field_type(MslCtx *c, X3dTypeId tid, MslLayoutMode mode)
{
    const X3dIrModule *m = c->m;
    if (tid >= m->type_count) {
        x3d_sb_append(&c->sb, "float");
        return;
    }
    const X3dIrType *ty = &m->types[tid];
    switch (ty->kind) {
        case X3D_TYPE_BOOL:
            x3d_sb_append(&c->sb, "uint");
            break;
        case X3D_TYPE_F16:
            x3d_sb_append(&c->sb, (mode == MSL_LAY_STD140) ? "float" : "half");
            break;
        case X3D_TYPE_VEC: {
            X3dIrTypeKind ek = (ty->elem_type < m->type_count) ? m->types[ty->elem_type].kind : X3D_TYPE_F32;
            const char *base = (ek == X3D_TYPE_I32) ? "int" :
                               ((ek == X3D_TYPE_U32 || ek == X3D_TYPE_BOOL) ? "uint" :
                                ((ek == X3D_TYPE_F16 && mode != MSL_LAY_STD140) ? "half" : "float"));
            if (ty->cols == 3u) {
                x3d_sb_printf(&c->sb, "packed_%s3", base);
            } else {
                x3d_sb_printf(&c->sb, "%s%u", base, (unsigned)ty->cols);
            }
            break;
        }
        case X3D_TYPE_MAT:
            if (mode == MSL_LAY_STD140 && ty->rows == 2u) {
                x3d_sb_printf(&c->sb, "array<float4, %uu>", (unsigned)ty->cols);
            } else {
                x3d_sb_printf(&c->sb, "float%ux%u", (unsigned)ty->cols, (unsigned)ty->rows);
            }
            break;
        case X3D_TYPE_ARRAY: {
            uint32_t len = ty->array_len ? ty->array_len : 1u;
            if (mode == MSL_LAY_STD140) {
                const char *wn = msl_s140_arr_wrap_name(m, ty->elem_type);
                if (wn) {
                    x3d_sb_printf(&c->sb, "array<%s, %uu>", wn, len);
                    break;
                }
            } else if (ty->elem_type < m->type_count && m->types[ty->elem_type].kind == X3D_TYPE_VEC) {
                /* std430 arrays of vec2/vec3/vec4 use aligned vector types (uintN for bvecN) */
                const X3dIrType *et = &m->types[ty->elem_type];
                X3dIrTypeKind ek = (et->elem_type < m->type_count) ? m->types[et->elem_type].kind : X3D_TYPE_F32;
                const char *base = (ek == X3D_TYPE_I32) ? "int" :
                                   ((ek == X3D_TYPE_U32 || ek == X3D_TYPE_BOOL) ? "uint" :
                                    ((ek == X3D_TYPE_F16) ? "half" : "float"));
                x3d_sb_printf(&c->sb, "array<%s%u, %uu>", base, (unsigned)et->cols, len);
                break;
            } else if (ty->elem_type == m->t_bool) {
                x3d_sb_printf(&c->sb, "array<uint, %uu>", len);
                break;
            }
            x3d_sb_append(&c->sb, "array<");
            msl_emit_buf_field_type(c, ty->elem_type, mode);
            x3d_sb_printf(&c->sb, ", %uu>", len);
            break;
        }
        case X3D_TYPE_RUNTIME_ARRAY:
            if (ty->elem_type == m->t_bool) {
                x3d_sb_append(&c->sb, "uint");
            } else if (ty->elem_type < m->type_count && m->types[ty->elem_type].kind == X3D_TYPE_VEC) {
                const X3dIrType *et = &m->types[ty->elem_type];
                X3dIrTypeKind ek = (et->elem_type < m->type_count) ? m->types[et->elem_type].kind : X3D_TYPE_F32;
                const char *base = (ek == X3D_TYPE_I32) ? "int" :
                                   ((ek == X3D_TYPE_U32 || ek == X3D_TYPE_BOOL) ? "uint" : "float");
                x3d_sb_printf(&c->sb, "%s%u", base, (unsigned)et->cols);
            } else {
                msl_emit_buf_field_type(c, ty->elem_type, MSL_LAY_STD430);
            }
            break;
        default:
            msl_emit_type(c, tid);
            break;
    }
}

static void msl_scan_expr(MslCtx *c, const X3dIrExpr *e)
{
    if (!e) return;
    const X3dIrModule *m = c->m;
    switch (e->kind) {
        case X3D_EXPR_SWIZZLE:
            msl_scan_expr(c, e->u.swizzle.base);
            break;
        case X3D_EXPR_MEMBER:
            msl_scan_expr(c, e->u.member.base);
            break;
        case X3D_EXPR_INDEX:
            msl_scan_expr(c, e->u.index.base);
            msl_scan_expr(c, e->u.index.index);
            break;
        case X3D_EXPR_CONSTRUCT:
            for (uint32_t i = 0u; i < e->u.construct.arg_count; ++i) {
                msl_scan_expr(c, e->u.construct.args[i]);
            }
            break;
        case X3D_EXPR_CAST:
            msl_scan_expr(c, e->u.cast.arg);
            break;
        case X3D_EXPR_UNARY:
            msl_scan_expr(c, e->u.unary.arg);
            break;
        case X3D_EXPR_BINARY:
            msl_scan_expr(c, e->u.binary.lhs);
            msl_scan_expr(c, e->u.binary.rhs);
            break;
        case X3D_EXPR_SELECT:
            msl_scan_expr(c, e->u.select.cond);
            msl_scan_expr(c, e->u.select.then_e);
            msl_scan_expr(c, e->u.select.else_e);
            break;
        case X3D_EXPR_CALL_FUNC:
            for (uint32_t i = 0u; i < e->u.call_func.arg_count; ++i) {
                msl_scan_expr(c, e->u.call_func.args[i]);
            }
            break;
        case X3D_EXPR_CALL_BUILTIN: {
            X3dBuiltinFn fn = e->u.call_builtin.fn;
            if (fn == X3D_BFN_MOD) c->needs_mod = true;
            else if (fn == X3D_BFN_MATRIX_COMP_MULT) c->needs_mat_comp_mult = true;
            else if (fn == X3D_BFN_OUTER_PRODUCT) c->needs_outer_prod = true;
            else if (fn == X3D_BFN_INVERSE && e->u.call_builtin.arg_count >= 1u) {
                X3dTypeId mt = e->u.call_builtin.args[0]->type;
                if (mt < m->type_count && m->types[mt].kind == X3D_TYPE_MAT) {
                    if (m->types[mt].cols == 2u) c->needs_inv2 = true;
                    else if (m->types[mt].cols == 3u) c->needs_inv3 = true;
                    else if (m->types[mt].cols == 4u) c->needs_inv4 = true;
                }
            }
            for (uint32_t i = 0u; i < e->u.call_builtin.arg_count; ++i) {
                msl_scan_expr(c, e->u.call_builtin.args[i]);
            }
            break;
        }
        default:
            break;
    }
}

static void msl_scan_stmt(MslCtx *c, const X3dIrStmt *s)
{
    if (!s) return;
    switch (s->kind) {
        case X3D_STMT_BLOCK:
            for (uint32_t i = 0u; i < s->u.block.count; ++i) {
                msl_scan_stmt(c, s->u.block.stmts[i]);
            }
            break;
        case X3D_STMT_VAR_DECL:
            if (s->u.var_decl.var_id < c->m->var_count) {
                c->var_has_decl[s->u.var_decl.var_id] = true;
            }
            msl_scan_expr(c, s->u.var_decl.init);
            break;
        case X3D_STMT_ASSIGN:
            msl_scan_expr(c, s->u.assign.lhs);
            msl_scan_expr(c, s->u.assign.rhs);
            break;
        case X3D_STMT_IF:
            msl_scan_expr(c, s->u.if_s.cond);
            msl_scan_stmt(c, s->u.if_s.then_s);
            msl_scan_stmt(c, s->u.if_s.else_s);
            break;
        case X3D_STMT_FOR:
            msl_scan_stmt(c, s->u.for_s.init);
            msl_scan_expr(c, s->u.for_s.cond);
            msl_scan_expr(c, s->u.for_s.step);
            msl_scan_stmt(c, s->u.for_s.body);
            break;
        case X3D_STMT_WHILE:
        case X3D_STMT_DO_WHILE:
            msl_scan_expr(c, s->u.loop_s.cond);
            msl_scan_stmt(c, s->u.loop_s.body);
            break;
        case X3D_STMT_SWITCH:
            msl_scan_expr(c, s->u.switch_s.selector);
            for (uint32_t i = 0u; i < s->u.switch_s.case_count; ++i) {
                msl_scan_stmt(c, s->u.switch_s.cases[i].body);
            }
            break;
        case X3D_STMT_RETURN:
            msl_scan_expr(c, s->u.ret.value);
            break;
        case X3D_STMT_EXPR:
            msl_scan_expr(c, s->u.expr_s.expr);
            break;
        default:
            break;
    }
}

static bool msl_unwrapped_is_opaque(const X3dIrModule *m, X3dTypeId tid)
{
    while (tid < m->type_count && m->types[tid].kind == X3D_TYPE_ARRAY) {
        tid = m->types[tid].elem_type;
    }
    if (tid >= m->type_count) return false;
    X3dIrTypeKind k = m->types[tid].kind;
    return k == X3D_TYPE_COMBINED_SAMPLER || k == X3D_TYPE_TEXTURE || k == X3D_TYPE_SAMPLER;
}

static void msl_emit_preamble_helpers(MslCtx *c)
{
    if (c->needs_s140_arr_f32) x3d_sb_append(&c->sb, "struct _X3dS140_f1 { float v; uint _p0; uint _p1; uint _p2; };\n");
    if (c->needs_s140_arr_i32) x3d_sb_append(&c->sb, "struct _X3dS140_i1 { int v; uint _p0; uint _p1; uint _p2; };\n");
    if (c->needs_s140_arr_u32) x3d_sb_append(&c->sb, "struct _X3dS140_u1 { uint v; uint _p0; uint _p1; uint _p2; };\n");
    if (c->needs_s140_arr_f2)  x3d_sb_append(&c->sb, "struct _X3dS140_f2 { float2 v; uint2 _p; };\n");
    if (c->needs_s140_arr_i2)  x3d_sb_append(&c->sb, "struct _X3dS140_i2 { int2 v; uint2 _p; };\n");
    if (c->needs_s140_arr_u2)  x3d_sb_append(&c->sb, "struct _X3dS140_u2 { uint2 v; uint2 _p; };\n");
    if (c->needs_s140_arr_f3)  x3d_sb_append(&c->sb, "struct _X3dS140_f3 { packed_float3 v; uint _p; };\n");
    if (c->needs_s140_arr_i3)  x3d_sb_append(&c->sb, "struct _X3dS140_i3 { packed_int3 v; uint _p; };\n");
    if (c->needs_s140_arr_u3)  x3d_sb_append(&c->sb, "struct _X3dS140_u3 { packed_uint3 v; uint _p; };\n");

    if (c->needs_s140_mat[2]) {
        x3d_sb_append(&c->sb, "static inline float2x2 _x3d_s140_m2x2(array<float4, 2u> a) { return float2x2(a[0].xy, a[1].xy); }\n");
    }
    if (c->needs_s140_mat[3]) {
        x3d_sb_append(&c->sb, "static inline float3x2 _x3d_s140_m3x2(array<float4, 3u> a) { return float3x2(a[0].xy, a[1].xy, a[2].xy); }\n");
    }
    if (c->needs_s140_mat[4]) {
        x3d_sb_append(&c->sb, "static inline float4x2 _x3d_s140_m4x2(array<float4, 4u> a) { return float4x2(a[0].xy, a[1].xy, a[2].xy, a[3].xy); }\n");
    }
    if (c->needs_mod) {
        x3d_sb_append(&c->sb,
            "template<typename T, typename U>\n"
            "static inline T _x3d_mod(T x, U y) { return x - y * floor(x / y); }\n");
    }
    if (c->needs_mat_comp_mult) {
        x3d_sb_append(&c->sb,
            "template<typename M>\n"
            "static inline M _x3d_mat_comp_mult(M a, M b) {\n"
            "    M r; for (int i = 0; i < int(sizeof(M) / sizeof(a[0])); ++i) r[i] = a[i] * b[i]; return r;\n"
            "}\n");
    }
    if (c->needs_inv2) {
        x3d_sb_append(&c->sb,
            "static inline float2x2 _x3d_inv2(float2x2 m) {\n"
            "    float det = m[0][0] * m[1][1] - m[1][0] * m[0][1];\n"
            "    float inv = (det != 0.0f) ? (1.0f / det) : 0.0f;\n"
            "    return float2x2(float2(m[1][1], -m[0][1]) * inv, float2(-m[1][0], m[0][0]) * inv);\n"
            "}\n");
    }
    if (c->needs_inv3) {
        x3d_sb_append(&c->sb,
            "static inline float3x3 _x3d_inv3(float3x3 m) {\n"
            "    float3 c0 = cross(m[1], m[2]);\n"
            "    float3 c1 = cross(m[2], m[0]);\n"
            "    float3 c2 = cross(m[0], m[1]);\n"
            "    float det = dot(m[0], c0);\n"
            "    float inv = (det != 0.0f) ? (1.0f / det) : 0.0f;\n"
            "    return transpose(float3x3(c0 * inv, c1 * inv, c2 * inv));\n"
            "}\n");
    }
    if (c->needs_inv4) {
        x3d_sb_append(&c->sb,
            "static inline float4x4 _x3d_inv4(float4x4 m) {\n"
            "    float s0 = m[0][0]*m[1][1] - m[1][0]*m[0][1], s1 = m[0][0]*m[1][2] - m[1][0]*m[0][2];\n"
            "    float s2 = m[0][0]*m[1][3] - m[1][0]*m[0][3], s3 = m[0][1]*m[1][2] - m[1][1]*m[0][2];\n"
            "    float s4 = m[0][1]*m[1][3] - m[1][1]*m[0][3], s5 = m[0][2]*m[1][3] - m[1][2]*m[0][3];\n"
            "    float c5 = m[2][2]*m[3][3] - m[3][2]*m[2][3], c4 = m[2][1]*m[3][3] - m[3][1]*m[2][3];\n"
            "    float c3 = m[2][1]*m[3][2] - m[3][1]*m[2][2], c2 = m[2][0]*m[3][3] - m[3][0]*m[2][3];\n"
            "    float c1 = m[2][0]*m[3][2] - m[3][0]*m[2][2], c0 = m[2][0]*m[3][1] - m[3][0]*m[2][1];\n"
            "    float det = s0*c5 - s1*c4 + s2*c3 + s3*c2 - s4*c1 + s5*c0;\n"
            "    float inv = (det != 0.0f) ? (1.0f / det) : 0.0f;\n"
            "    return float4x4(\n"
            "        float4( m[1][1]*c5 - m[1][2]*c4 + m[1][3]*c3, -m[0][1]*c5 + m[0][2]*c4 - m[0][3]*c3,\n"
            "                m[3][1]*s5 - m[3][2]*s4 + m[3][3]*s3, -m[2][1]*s5 + m[2][2]*s4 - m[2][3]*s3) * inv,\n"
            "        float4(-m[1][0]*c5 + m[1][2]*c2 - m[1][3]*c1,  m[0][0]*c5 - m[0][2]*c2 + m[0][3]*c1,\n"
            "               -m[3][0]*s5 + m[3][2]*s2 - m[3][3]*s1,  m[2][0]*s5 - m[2][2]*s2 + m[2][3]*s1) * inv,\n"
            "        float4( m[1][0]*c4 - m[1][1]*c2 + m[1][3]*c0, -m[0][0]*c4 + m[0][1]*c2 - m[0][3]*c0,\n"
            "                m[3][0]*s4 - m[3][1]*s2 + m[3][3]*s0, -m[2][0]*s4 + m[2][1]*s2 - m[2][3]*s0) * inv,\n"
            "        float4(-m[1][0]*c3 + m[1][1]*c1 - m[1][2]*c0,  m[0][0]*c3 - m[0][1]*c1 + m[0][2]*c0,\n"
            "               -m[3][0]*s3 + m[3][1]*s1 - m[3][2]*s0,  m[2][0]*s3 - m[2][1]*s1 + m[2][2]*s0) * inv);\n"
            "}\n");
    }
}

/* Assign a canonical value expression string `val_expr` of type `ftid` into buffer-layout field `dst_expr`. */
static void msl_emit_pack_into_buf_field(MslCtx *c, const char *dst_expr, const char *val_expr,
                                         X3dTypeId ftid, MslLayoutMode mode)
{
    const X3dIrModule *m = c->m;
    const X3dIrType *ft = &m->types[ftid];
    uint8_t bcols = 0u;
    if (msl_type_is_bool_or_bvec(m, ftid, &bcols)) {
        if (bcols == 1u) {
            x3d_sb_printf(&c->sb, "    %s = uint(%s);\n", dst_expr, val_expr);
        } else if (bcols == 3u) {
            x3d_sb_printf(&c->sb, "    %s = packed_uint3(uint3(%s));\n", dst_expr, val_expr);
        } else {
            x3d_sb_printf(&c->sb, "    %s = uint%u(%s);\n", dst_expr, (unsigned)bcols, val_expr);
        }
        return;
    }
    if (mode == MSL_LAY_STD140 && ft->kind == X3D_TYPE_MAT && ft->rows == 2u) {
        for (uint8_t col = 0u; col < ft->cols; ++col) {
            x3d_sb_printf(&c->sb, "    %s[%u] = float4(%s[%u], 0.0f, 0.0f);\n",
                          dst_expr, (unsigned)col, val_expr, (unsigned)col);
        }
        return;
    }
    if (mode == MSL_LAY_STD140 && ft->kind == X3D_TYPE_ARRAY && msl_s140_arr_wrap_name(m, ft->elem_type)) {
        uint32_t len = ft->array_len ? ft->array_len : 1u;
        for (uint32_t i = 0u; i < len; ++i) {
            char sub_dst[128], sub_val[128];
            snprintf(sub_dst, sizeof(sub_dst), "%s[%uu].v", dst_expr, i);
            snprintf(sub_val, sizeof(sub_val), "%s[%uu]", val_expr, i);
            msl_emit_pack_into_buf_field(c, sub_dst, sub_val, ft->elem_type, mode);
        }
        return;
    }
    x3d_sb_printf(&c->sb, "    %s = %s;\n", dst_expr, val_expr);
}

static bool msl_type_contains_noncopyable(const X3dIrModule *m, X3dTypeId tid)
{
    if (tid >= m->type_count) return false;
    const X3dIrType *ty = &m->types[tid];
    if (ty->kind == X3D_TYPE_ATOMIC || ty->kind == X3D_TYPE_RUNTIME_ARRAY) return true;
    if (ty->kind == X3D_TYPE_ARRAY) return msl_type_contains_noncopyable(m, ty->elem_type);
    if (ty->kind == X3D_TYPE_STRUCT) {
        for (uint32_t i = 0u; i < ty->field_count; ++i) {
            if (msl_type_contains_noncopyable(m, ty->fields[i].type)) return true;
        }
    }
    return false;
}

static void msl_emit_struct_def(MslCtx *c, X3dTypeId tid)
{
    const X3dIrModule *m = c->m;
    if (tid >= m->type_count || c->type_state[tid] != 0u) return;
    const X3dIrType *ty = &m->types[tid];
    if (ty->kind == X3D_TYPE_ARRAY || ty->kind == X3D_TYPE_RUNTIME_ARRAY) {
        msl_emit_struct_def(c, ty->elem_type);
        return;
    }
    if (ty->kind != X3D_TYPE_STRUCT) return;

    c->type_state[tid] = 1u;
    for (uint32_t i = 0u; i < ty->field_count; ++i) {
        msl_emit_struct_def(c, ty->fields[i].type);
    }
    c->type_state[tid] = 2u;

    MslLayoutMode mode = c->type_is_s140[tid] ? MSL_LAY_STD140 : MSL_LAY_STD430;
    x3d_sb_append(&c->sb, "struct ");
    msl_emit_type(c, tid);
    x3d_sb_append(&c->sb, " {\n");

    uint32_t cur_off = 0u;
    uint32_t max_ta = (mode == MSL_LAY_STD140) ? 16u : 4u;
    bool has_runtime_arr = false;

    for (uint32_t i = 0u; i < ty->field_count; ++i) {
        const X3dIrField *f = &ty->fields[i];
        uint32_t fma = 4u, fta = 4u;
        uint32_t fsz = msl_buf_type_layout(c, f->type, mode, &fma, &fta);
        if (fta > max_ta) max_ta = fta;

        uint32_t target_off = msl_align_up(cur_off, fta);
        uint32_t natural_off = msl_align_up(cur_off, fma);
        if (target_off > natural_off) {
            x3d_sb_printf(&c->sb, "    uchar _pad_%u[%uu];\n", i, target_off - cur_off);
        }
        cur_off = target_off;

        x3d_sb_append(&c->sb, "    ");
        msl_emit_buf_field_type(c, f->type, mode);
        x3d_sb_append_c(&c->sb, ' ');
        msl_emit_ident(&c->sb, f->name, "_f", i);
        if (f->type < m->type_count && m->types[f->type].kind == X3D_TYPE_RUNTIME_ARRAY) {
            x3d_sb_append(&c->sb, "[1]");
            has_runtime_arr = true;
        }
        x3d_sb_append(&c->sb, ";\n");
        cur_off += fsz;
    }

    if (ty->field_count == 0u) {
        x3d_sb_append(&c->sb, "    uint _empty;\n");
    } else if (!has_runtime_arr) {
        uint32_t total_sz = msl_align_up(cur_off, max_ta);
        if (total_sz > cur_off) {
            x3d_sb_printf(&c->sb, "    uchar _pad_tail[%uu];\n", total_sz - cur_off);
        }
    }
    x3d_sb_append(&c->sb, "};\n");

    /* Emit constructor helper `_x3d_make_St_<tid>(...)` if constructible (no runtime array or atomic) */
    if (!has_runtime_arr && !msl_type_contains_noncopyable(m, tid) && ty->field_count > 0u) {
        x3d_sb_append(&c->sb, "static inline ");
        msl_emit_type(c, tid);
        x3d_sb_printf(&c->sb, " _x3d_make_st_%u(", tid);
        for (uint32_t i = 0u; i < ty->field_count; ++i) {
            if (i > 0u) x3d_sb_append(&c->sb, ", ");
            msl_emit_type(c, ty->fields[i].type);
            x3d_sb_printf(&c->sb, " _a%u", i);
        }
        x3d_sb_append(&c->sb, ") {\n    ");
        msl_emit_type(c, tid);
        x3d_sb_append(&c->sb, " _r = {};\n");
        for (uint32_t i = 0u; i < ty->field_count; ++i) {
            X3dStrBuf dsb;
            x3d_sb_init(&dsb, &c->sb.alloc);
            x3d_sb_append(&dsb, "_r.");
            msl_emit_ident(&dsb, ty->fields[i].name, "_f", i);
            char vbuf[32];
            snprintf(vbuf, sizeof(vbuf), "_a%u", i);
            msl_emit_pack_into_buf_field(c, dsb.data ? dsb.data : "_r._f0", vbuf, ty->fields[i].type, mode);
            x3d_sb_free(&dsb);
        }
        x3d_sb_append(&c->sb, "    return _r;\n}\n");
    }
}

static void msl_emit_default_uniform_struct(MslCtx *c)
{
    if (c->refl->default_uniform_bytes == 0u) return;
    const X3dIrModule *m = c->m;

    x3d_sb_append(&c->sb, "struct X3dDefaultUniforms {\n");
    uint32_t cur_off = 0u;
    uint32_t pad_idx = 0u;

    for (uint32_t i = 0u; i < m->global_count; ++i) {
        X3dVarId gid = m->globals[i];
        if (gid >= m->var_count) continue;
        const X3dIrVar *v = &m->vars[gid];
        if (v->storage != X3D_STORAGE_UNIFORM_CONSTANT) continue;
        if (msl_unwrapped_is_opaque(m, v->type)) continue;

        uint32_t fma = 4u, fta = 4u;
        uint32_t fsz = msl_buf_type_layout(c, v->type, MSL_LAY_STD140, &fma, &fta);
        uint32_t target_off = v->byte_offset;
        if (target_off > cur_off) {
            uint32_t natural_off = msl_align_up(cur_off, fma);
            if (target_off != natural_off) {
                x3d_sb_printf(&c->sb, "    uchar _pad_%u[%uu];\n", pad_idx++, target_off - cur_off);
            }
            cur_off = target_off;
        }
        x3d_sb_append(&c->sb, "    ");
        msl_emit_buf_field_type(c, v->type, MSL_LAY_STD140);
        x3d_sb_printf(&c->sb, " _u%u_", gid);
        if (v->name && v->name[0]) msl_emit_ident(&c->sb, v->name, "u", gid);
        x3d_sb_append(&c->sb, ";\n");
        cur_off += fsz;
    }

    if (c->refl->default_uniform_bytes > cur_off) {
        x3d_sb_printf(&c->sb, "    uchar _pad_end[%uu];\n", c->refl->default_uniform_bytes - cur_off);
    }
    x3d_sb_append(&c->sb, "};\n");
}

static bool msl_type_needs_flat_interp(const X3dIrModule *m, X3dTypeId tid)
{
    while (tid < m->type_count && m->types[tid].kind == X3D_TYPE_ARRAY) {
        tid = m->types[tid].elem_type;
    }
    if (tid >= m->type_count) return false;
    const X3dIrType *ty = &m->types[tid];
    if (ty->kind == X3D_TYPE_I32 || ty->kind == X3D_TYPE_U32 || ty->kind == X3D_TYPE_BOOL) return true;
    if (ty->kind == X3D_TYPE_VEC && ty->elem_type < m->type_count) {
        X3dIrTypeKind ek = m->types[ty->elem_type].kind;
        return ek == X3D_TYPE_I32 || ek == X3D_TYPE_U32 || ek == X3D_TYPE_BOOL;
    }
    return false;
}

static void msl_emit_stage_leaf_type(MslCtx *c, X3dTypeId tid)
{
    uint8_t bcols = 0u;
    if (msl_type_is_bool_or_bvec(c->m, tid, &bcols)) {
        if (bcols == 1u) x3d_sb_append(&c->sb, "uint");
        else x3d_sb_printf(&c->sb, "uint%u", (unsigned)bcols);
        return;
    }
    msl_emit_type(c, tid);
}

/* Emit flattened stage-IO struct fields for `v` (handles scalar, vector, matrix, array). */
static void msl_emit_stage_var_fields(MslCtx *c, X3dVarId gid, const X3dIrVar *v,
                                      const char *attr_kind, int32_t base_loc)
{
    const X3dIrModule *m = c->m;
    if (v->type >= m->type_count) return;
    const X3dIrType *ty = &m->types[v->type];

    const char *interp_suffix = "";
    if (strcmp(attr_kind, "user") == 0) {
        if (v->interp == X3D_INTERP_FLAT || msl_type_needs_flat_interp(m, v->type)) {
            interp_suffix = ", flat";
        } else if (v->interp == X3D_INTERP_CENTROID) {
            interp_suffix = ", centroid_perspective";
        }
    }

    if (ty->kind == X3D_TYPE_MAT) {
        for (uint8_t col = 0u; col < ty->cols; ++col) {
            int32_t loc = base_loc + (int32_t)col;
            x3d_sb_printf(&c->sb, "    float%u _io%u_c%u", (unsigned)ty->rows, gid, (unsigned)col);
            if (strcmp(attr_kind, "user") == 0) {
                x3d_sb_printf(&c->sb, " [[user(loc%d)%s]];\n", loc, interp_suffix);
            } else {
                x3d_sb_printf(&c->sb, " [[%s(%d)]];\n", attr_kind, loc);
            }
        }
        return;
    }
    if (ty->kind == X3D_TYPE_ARRAY) {
        uint32_t len = ty->array_len ? ty->array_len : 1u;
        const X3dIrType *et = (ty->elem_type < m->type_count) ? &m->types[ty->elem_type] : NULL;
        uint32_t elem_slots = (et && et->kind == X3D_TYPE_MAT && et->cols) ? et->cols : 1u;
        for (uint32_t idx = 0u; idx < len; ++idx) {
            int32_t loc = base_loc + (int32_t)(idx * elem_slots);
            if (et && et->kind == X3D_TYPE_MAT) {
                for (uint8_t col = 0u; col < et->cols; ++col) {
                    x3d_sb_printf(&c->sb, "    float%u _io%u_a%u_c%u",
                                  (unsigned)et->rows, gid, idx, (unsigned)col);
                    if (strcmp(attr_kind, "user") == 0) {
                        x3d_sb_printf(&c->sb, " [[user(loc%d)%s]];\n", loc + (int32_t)col, interp_suffix);
                    } else {
                        x3d_sb_printf(&c->sb, " [[%s(%d)]];\n", attr_kind, loc + (int32_t)col);
                    }
                }
            } else {
                x3d_sb_append(&c->sb, "    ");
                msl_emit_stage_leaf_type(c, ty->elem_type);
                x3d_sb_printf(&c->sb, " _io%u_a%u", gid, idx);
                if (strcmp(attr_kind, "user") == 0) {
                    x3d_sb_printf(&c->sb, " [[user(loc%d)%s]];\n", loc, interp_suffix);
                } else {
                    x3d_sb_printf(&c->sb, " [[%s(%d)]];\n", attr_kind, loc);
                }
            }
        }
        return;
    }

    x3d_sb_append(&c->sb, "    ");
    msl_emit_stage_leaf_type(c, v->type);
    x3d_sb_printf(&c->sb, " _io%u", gid);
    if (strcmp(attr_kind, "user") == 0) {
        x3d_sb_printf(&c->sb, " [[user(loc%d)%s]];\n", base_loc, interp_suffix);
    } else {
        x3d_sb_printf(&c->sb, " [[%s(%d)]];\n", attr_kind, base_loc);
    }
}

static void msl_emit_stage_io_and_ctx_structs(MslCtx *c)
{
    const X3dIrModule *m = c->m;
    X3dShaderStage stage = c->opts->stage;

    if (stage == X3D_STAGE_VERTEX) {
        if (c->has_vs_stage_in) {
            x3d_sb_append(&c->sb, "struct X3dVsIn {\n");
            for (uint32_t i = 0u; i < m->global_count; ++i) {
                X3dVarId gid = m->globals[i];
                const X3dIrVar *v = &m->vars[gid];
                if (v->storage == X3D_STORAGE_STAGE_IN && v->builtin == X3D_BUILTIN_NONE && v->location >= 0) {
                    msl_emit_stage_var_fields(c, gid, v, "attribute", v->location);
                }
            }
            x3d_sb_append(&c->sb, "};\n");
        }
        x3d_sb_append(&c->sb, "struct X3dVsOut {\n    float4 _pos [[position]];\n");
        if (c->has_point_size) {
            x3d_sb_append(&c->sb, "    float _ptsz [[point_size]];\n");
        }
        for (uint32_t i = 0u; i < m->global_count; ++i) {
            X3dVarId gid = m->globals[i];
            const X3dIrVar *v = &m->vars[gid];
            if (v->storage == X3D_STORAGE_STAGE_OUT && v->builtin == X3D_BUILTIN_NONE && v->location >= 0) {
                msl_emit_stage_var_fields(c, gid, v, "user", v->location);
            }
        }
        x3d_sb_append(&c->sb, "};\n");
    } else if (stage == X3D_STAGE_FRAGMENT) {
        bool has_fs_in = false;
        for (uint32_t i = 0u; i < m->global_count; ++i) {
            const X3dIrVar *v = &m->vars[m->globals[i]];
            if (v->storage == X3D_STORAGE_STAGE_IN && v->builtin == X3D_BUILTIN_NONE && v->location >= 0) {
                has_fs_in = true;
                break;
            }
        }
        if (has_fs_in) {
            x3d_sb_append(&c->sb, "struct X3dFsIn {\n");
            for (uint32_t i = 0u; i < m->global_count; ++i) {
                X3dVarId gid = m->globals[i];
                const X3dIrVar *v = &m->vars[gid];
                if (v->storage == X3D_STORAGE_STAGE_IN && v->builtin == X3D_BUILTIN_NONE && v->location >= 0) {
                    msl_emit_stage_var_fields(c, gid, v, "user", v->location);
                }
            }
            x3d_sb_append(&c->sb, "};\n");
        }
        bool any_fs_out = c->has_frag_depth || c->has_sample_mask_out;
        for (uint32_t i = 0u; !any_fs_out && i < m->global_count; ++i) {
            const X3dIrVar *v = &m->vars[m->globals[i]];
            if (v->storage == X3D_STORAGE_STAGE_OUT && v->builtin == X3D_BUILTIN_NONE && v->location >= 0) {
                any_fs_out = true;
            }
        }
        if (any_fs_out) {
            x3d_sb_append(&c->sb, "struct X3dFsOut {\n");
            for (uint32_t i = 0u; i < m->global_count; ++i) {
                X3dVarId gid = m->globals[i];
                const X3dIrVar *v = &m->vars[gid];
                if (v->storage == X3D_STORAGE_STAGE_OUT && v->builtin == X3D_BUILTIN_NONE && v->location >= 0) {
                    msl_emit_stage_var_fields(c, gid, v, "color", v->location);
                }
            }
            if (c->has_frag_depth) {
                x3d_sb_append(&c->sb, "    float _fdepth [[depth(any)]];\n");
            }
            if (c->has_sample_mask_out) {
                x3d_sb_append(&c->sb, "    uint _smask [[sample_mask]];\n");
            }
            x3d_sb_append(&c->sb, "};\n");
        }
    }

    /* Emit unified module state struct X3dCtx passed by `thread X3dCtx &` to functions */
    x3d_sb_append(&c->sb, "struct X3dCtx {\n");
    bool ctx_has_field = false;
    if (c->refl->default_uniform_bytes > 0u) {
        x3d_sb_append(&c->sb, "    constant X3dDefaultUniforms *_u;\n");
        ctx_has_field = true;
    }
    for (uint32_t i = 0u; i < m->global_count; ++i) {
        X3dVarId gid = m->globals[i];
        const X3dIrVar *v = &m->vars[gid];
        const X3dIrType *ty = (v->type < m->type_count) ? &m->types[v->type] : NULL;
        if (!ty) continue;

        if (v->storage == X3D_STORAGE_STAGE_IN || v->storage == X3D_STORAGE_STAGE_OUT ||
            v->storage == X3D_STORAGE_PRIVATE) {
            x3d_sb_append(&c->sb, "    ");
            msl_emit_type(c, v->type);
            x3d_sb_printf(&c->sb, " _g%u;\n", gid);
            ctx_has_field = true;
        } else if (v->storage == X3D_STORAGE_WORKGROUP) {
            x3d_sb_append(&c->sb, "    threadgroup ");
            msl_emit_type(c, v->type);
            x3d_sb_printf(&c->sb, " *_w%u;\n", gid);
            ctx_has_field = true;
        } else if (v->storage == X3D_STORAGE_UNIFORM) {
            x3d_sb_append(&c->sb, "    constant ");
            if (ty->kind == X3D_TYPE_STRUCT) msl_emit_type(c, v->type);
            else msl_emit_buf_field_type(c, v->type, MSL_LAY_STD140);
            x3d_sb_printf(&c->sb, " *_b%u;\n", gid);
            ctx_has_field = true;
        } else if (v->storage == X3D_STORAGE_STORAGE) {
            x3d_sb_printf(&c->sb, "    %s ", v->read_only ? "const device" : "device");
            if (ty->kind == X3D_TYPE_STRUCT) msl_emit_type(c, v->type);
            else msl_emit_buf_field_type(c, v->type, MSL_LAY_STD430);
            x3d_sb_printf(&c->sb, " *_b%u;\n", gid);
            ctx_has_field = true;
        } else if (v->storage == X3D_STORAGE_UNIFORM_CONSTANT && msl_unwrapped_is_opaque(m, v->type)) {
            uint32_t arr_len = 0u;
            const X3dIrType *leaf = ty;
            if (ty->kind == X3D_TYPE_ARRAY) {
                arr_len = ty->array_len ? ty->array_len : 1u;
                leaf = (ty->elem_type < m->type_count) ? &m->types[ty->elem_type] : ty;
            }
            if (leaf->kind == X3D_TYPE_COMBINED_SAMPLER || leaf->kind == X3D_TYPE_TEXTURE) {
                x3d_sb_append(&c->sb, "    ");
                if (arr_len > 0u) x3d_sb_append(&c->sb, "array<");
                msl_emit_tex_type(c, leaf, v->read_only);
                if (arr_len > 0u) x3d_sb_printf(&c->sb, ", %uu>", arr_len);
                x3d_sb_printf(&c->sb, " _tex%u;\n", gid);
                ctx_has_field = true;
            }
            if (leaf->kind == X3D_TYPE_COMBINED_SAMPLER || leaf->kind == X3D_TYPE_SAMPLER) {
                if (arr_len > 0u) {
                    x3d_sb_printf(&c->sb, "    array<sampler, %uu> _smp%u;\n", arr_len, gid);
                } else {
                    x3d_sb_printf(&c->sb, "    sampler _smp%u;\n", gid);
                }
                ctx_has_field = true;
            }
        }
    }
    if (!ctx_has_field) {
        x3d_sb_append(&c->sb, "    uint _unused;\n");
    }
    x3d_sb_append(&c->sb, "};\n");
}

static void msl_emit_expr(MslCtx *c, const X3dIrExpr *e);

static MslLayoutMode msl_raw_expr_mode(const MslCtx *c, const X3dIrExpr *e, bool *out_vec3_packed)
{
    if (out_vec3_packed) *out_vec3_packed = true;
    if (!e) return MSL_LAY_THREAD;
    const X3dIrModule *m = c->m;

    if (e->kind == X3D_EXPR_VAR) {
        if (e->u.var_id >= m->var_count) return MSL_LAY_THREAD;
        const X3dIrVar *v = &m->vars[e->u.var_id];
        const X3dIrType *ty = (v->type < m->type_count) ? &m->types[v->type] : NULL;
        if (!ty) return MSL_LAY_THREAD;
        if (v->storage == X3D_STORAGE_UNIFORM_CONSTANT && !msl_unwrapped_is_opaque(m, v->type)) {
            return (ty->kind == X3D_TYPE_STRUCT) ? MSL_LAY_THREAD : MSL_LAY_STD140;
        }
        if (v->storage == X3D_STORAGE_UNIFORM) {
            return (ty->kind == X3D_TYPE_STRUCT) ? MSL_LAY_THREAD : MSL_LAY_STD140;
        }
        if (v->storage == X3D_STORAGE_STORAGE) {
            if (ty->kind == X3D_TYPE_STRUCT) return MSL_LAY_THREAD;
            if (ty->kind == X3D_TYPE_RUNTIME_ARRAY) {
                if (out_vec3_packed) *out_vec3_packed = false;
                return MSL_LAY_STD430;
            }
            return MSL_LAY_STD430;
        }
        return MSL_LAY_THREAD;
    }

    if (e->kind == X3D_EXPR_MEMBER && e->u.member.base) {
        X3dTypeId stid = e->u.member.base->type;
        if (stid < m->type_count && m->types[stid].kind == X3D_TYPE_STRUCT) {
            if (e->type < m->type_count && m->types[e->type].kind == X3D_TYPE_STRUCT) {
                return MSL_LAY_THREAD;
            }
            return c->type_is_s140[stid] ? MSL_LAY_STD140 : MSL_LAY_STD430;
        }
        return MSL_LAY_THREAD;
    }

    if (e->kind == X3D_EXPR_INDEX && e->u.index.base) {
        X3dTypeId btid = e->u.index.base->type;
        if (btid >= m->type_count) return MSL_LAY_THREAD;
        const X3dIrType *bty = &m->types[btid];
        bool base_v3p = true;
        MslLayoutMode bm = msl_raw_expr_mode(c, e->u.index.base, &base_v3p);
        if (bm == MSL_LAY_STD140 && bty->kind == X3D_TYPE_ARRAY) {
            if (e->type < m->type_count && m->types[e->type].kind == X3D_TYPE_STRUCT) {
                return MSL_LAY_THREAD;
            }
            return MSL_LAY_STD140;
        }
        if (bm == MSL_LAY_STD430 && (bty->kind == X3D_TYPE_ARRAY || bty->kind == X3D_TYPE_RUNTIME_ARRAY)) {
            if (out_vec3_packed) *out_vec3_packed = false;
            if (e->type < m->type_count && m->types[e->type].kind == X3D_TYPE_STRUCT) {
                return MSL_LAY_THREAD;
            }
            return MSL_LAY_STD430;
        }
    }
    return MSL_LAY_THREAD;
}

static void msl_emit_clamped_index(MslCtx *c, const X3dIrExpr *idx, uint32_t clamp_len)
{
    if (!idx) {
        x3d_sb_append(&c->sb, "0");
        return;
    }
    if (clamp_len > 0u) {
        if (idx->type == c->m->t_u32) {
            x3d_sb_append(&c->sb, "min(uint(");
            msl_emit_expr(c, idx);
            x3d_sb_printf(&c->sb, "), %uu)", clamp_len - 1u);
        } else {
            x3d_sb_append(&c->sb, "clamp(int(");
            msl_emit_expr(c, idx);
            x3d_sb_printf(&c->sb, "), 0, %d)", (int)(clamp_len - 1u));
        }
    } else {
        msl_emit_expr(c, idx);
    }
}

static void msl_emit_raw_lvalue(MslCtx *c, const X3dIrExpr *e)
{
    if (!e) return;
    const X3dIrModule *m = c->m;

    switch (e->kind) {
        case X3D_EXPR_VAR: {
            X3dVarId vid = e->u.var_id;
            if (vid >= m->var_count) { x3d_sb_append(&c->sb, "0"); return; }
            const X3dIrVar *v = &m->vars[vid];
            if (v->storage == X3D_STORAGE_FUNCTION) {
                msl_emit_local_name(&c->sb, m, vid);
            } else if (v->storage == X3D_STORAGE_UNIFORM_CONSTANT && !msl_unwrapped_is_opaque(m, v->type)) {
                x3d_sb_printf(&c->sb, "(_ctx._u->_u%u_", vid);
                if (v->name && v->name[0]) msl_emit_ident(&c->sb, v->name, "u", vid);
                x3d_sb_append_c(&c->sb, ')');
            } else if (v->storage == X3D_STORAGE_UNIFORM || v->storage == X3D_STORAGE_STORAGE) {
                if (v->type < m->type_count && m->types[v->type].kind == X3D_TYPE_RUNTIME_ARRAY) {
                    x3d_sb_printf(&c->sb, "(_ctx._b%u)", vid);
                } else {
                    x3d_sb_printf(&c->sb, "(*_ctx._b%u)", vid);
                }
            } else if (v->storage == X3D_STORAGE_WORKGROUP) {
                x3d_sb_printf(&c->sb, "(*_ctx._w%u)", vid);
            } else {
                x3d_sb_printf(&c->sb, "(_ctx._g%u)", vid);
            }
            break;
        }
        case X3D_EXPR_MEMBER: {
            X3dTypeId stid = e->u.member.base ? e->u.member.base->type : X3D_INVALID_ID;
            msl_emit_raw_lvalue(c, e->u.member.base);
            x3d_sb_append_c(&c->sb, '.');
            if (stid < m->type_count && m->types[stid].kind == X3D_TYPE_STRUCT &&
                e->u.member.field_idx < m->types[stid].field_count) {
                const X3dIrField *f = &m->types[stid].fields[e->u.member.field_idx];
                msl_emit_ident(&c->sb, f->name, "_f", e->u.member.field_idx);
            } else {
                x3d_sb_printf(&c->sb, "_f_%u", e->u.member.field_idx);
            }
            break;
        }
        case X3D_EXPR_INDEX: {
            const X3dIrExpr *base = e->u.index.base;
            bool v3p = true;
            MslLayoutMode bm = msl_raw_expr_mode(c, base, &v3p);
            bool s140_wrapped = (bm == MSL_LAY_STD140 && base && base->type < m->type_count &&
                                 m->types[base->type].kind == X3D_TYPE_ARRAY &&
                                 msl_s140_arr_wrap_name(m, e->type) != NULL);
            if (bm != MSL_LAY_THREAD) {
                msl_emit_raw_lvalue(c, base);
            } else {
                msl_emit_expr(c, base);
            }
            x3d_sb_append_c(&c->sb, '[');
            msl_emit_clamped_index(c, e->u.index.index, e->u.index.clamp_len);
            x3d_sb_append_c(&c->sb, ']');
            if (s140_wrapped) {
                x3d_sb_append(&c->sb, ".v");
            }
            break;
        }
        case X3D_EXPR_SWIZZLE: {
            static const char swz[4] = {'x', 'y', 'z', 'w'};
            msl_emit_raw_lvalue(c, e->u.swizzle.base);
            x3d_sb_append_c(&c->sb, '.');
            for (uint8_t i = 0u; i < e->u.swizzle.len && i < 4u; ++i) {
                x3d_sb_append_c(&c->sb, swz[e->u.swizzle.comps[i] & 3u]);
            }
            break;
        }
        default:
            msl_emit_expr(c, e);
            break;
    }
}

static void msl_emit_tex_handle(MslCtx *c, const X3dIrExpr *e)
{
    const X3dIrModule *m = c->m;
    if (!e) return;
    if (e->kind == X3D_EXPR_VAR && e->u.var_id < m->var_count) {
        const X3dIrVar *v = &m->vars[e->u.var_id];
        if (v->storage == X3D_STORAGE_FUNCTION) {
            x3d_sb_printf(&c->sb, "_v%u_tex", e->u.var_id);
        } else {
            x3d_sb_printf(&c->sb, "_ctx._tex%u", e->u.var_id);
        }
        return;
    }
    if (e->kind == X3D_EXPR_INDEX && e->u.index.base) {
        msl_emit_tex_handle(c, e->u.index.base);
        x3d_sb_append_c(&c->sb, '[');
        msl_emit_clamped_index(c, e->u.index.index, e->u.index.clamp_len);
        x3d_sb_append_c(&c->sb, ']');
        return;
    }
    msl_emit_expr(c, e);
}

static void msl_emit_smp_handle(MslCtx *c, const X3dIrExpr *e)
{
    const X3dIrModule *m = c->m;
    if (!e) return;
    if (e->kind == X3D_EXPR_VAR && e->u.var_id < m->var_count) {
        const X3dIrVar *v = &m->vars[e->u.var_id];
        if (v->storage == X3D_STORAGE_FUNCTION) {
            x3d_sb_printf(&c->sb, "_v%u_smp", e->u.var_id);
        } else {
            x3d_sb_printf(&c->sb, "_ctx._smp%u", e->u.var_id);
        }
        return;
    }
    if (e->kind == X3D_EXPR_INDEX && e->u.index.base) {
        msl_emit_smp_handle(c, e->u.index.base);
        x3d_sb_append_c(&c->sb, '[');
        msl_emit_clamped_index(c, e->u.index.index, e->u.index.clamp_len);
        x3d_sb_append_c(&c->sb, ']');
        return;
    }
    msl_emit_expr(c, e);
}

static uint32_t msl_type_comp_count(const X3dIrModule *m, X3dTypeId tid)
{
    if (tid >= m->type_count) return 1u;
    const X3dIrType *ty = &m->types[tid];
    if (ty->kind == X3D_TYPE_VEC) return ty->cols;
    if (ty->kind == X3D_TYPE_MAT) return (uint32_t)ty->cols * ty->rows;
    return 1u;
}

/* Emit flattened k-th scalar component of `arg` (for general GLSL scalar/mixed matrix & vector constructors). */
static void msl_emit_nth_comp(MslCtx *c, const X3dIrExpr *arg, uint32_t k)
{
    const X3dIrModule *m = c->m;
    static const char swz[4] = {'x', 'y', 'z', 'w'};
    if (arg->type >= m->type_count) {
        msl_emit_expr(c, arg);
        return;
    }
    const X3dIrType *ty = &m->types[arg->type];
    if (ty->kind == X3D_TYPE_VEC) {
        x3d_sb_append_c(&c->sb, '(');
        msl_emit_expr(c, arg);
        x3d_sb_printf(&c->sb, ").%c", swz[k & 3u]);
    } else if (ty->kind == X3D_TYPE_MAT) {
        uint32_t col = k / ty->rows;
        uint32_t row = k % ty->rows;
        x3d_sb_append_c(&c->sb, '(');
        msl_emit_expr(c, arg);
        x3d_sb_printf(&c->sb, ")[%uu][%uu]", col, row);
    } else {
        msl_emit_expr(c, arg);
    }
}

static void msl_emit_construct(MslCtx *c, const X3dIrExpr *e)
{
    const X3dIrModule *m = c->m;
    if (e->type >= m->type_count) { x3d_sb_append(&c->sb, "0.0f"); return; }
    const X3dIrType *ty = &m->types[e->type];
    uint32_t ac = e->u.construct.arg_count;
    X3dIrExpr **args = e->u.construct.args;

    if (ty->kind == X3D_TYPE_ARRAY) {
        msl_emit_type(c, e->type);
        x3d_sb_append(&c->sb, "{");
        for (uint32_t i = 0u; i < ac; ++i) {
            if (i > 0u) x3d_sb_append(&c->sb, ", ");
            msl_emit_expr(c, args[i]);
        }
        x3d_sb_append(&c->sb, "}");
        return;
    }
    if (ty->kind == X3D_TYPE_STRUCT) {
        if (ac == 0u || ty->field_count == 0u) {
            msl_emit_type(c, e->type);
            x3d_sb_append(&c->sb, "{}");
        } else {
            x3d_sb_printf(&c->sb, "_x3d_make_st_%u(", e->type);
            for (uint32_t i = 0u; i < ac; ++i) {
                if (i > 0u) x3d_sb_append(&c->sb, ", ");
                msl_emit_expr(c, args[i]);
            }
            x3d_sb_append_c(&c->sb, ')');
        }
        return;
    }
    if (ty->kind == X3D_TYPE_VEC) {
        /* Handle GLSL truncating vector constructor e.g. vec3(v4) or ivec2(v4) */
        if (ac == 1u && args[0]->type < m->type_count &&
            m->types[args[0]->type].kind == X3D_TYPE_VEC &&
            m->types[args[0]->type].cols > ty->cols) {
            static const char *const trunc_swz[5] = {"", "x", "xy", "xyz", "xyzw"};
            msl_emit_type(c, e->type);
            x3d_sb_append(&c->sb, "((");
            msl_emit_expr(c, args[0]);
            x3d_sb_printf(&c->sb, ").%s)", trunc_swz[ty->cols <= 4u ? ty->cols : 4u]);
            return;
        }
        /* Handle GLSL over-supplied multi-arg constructor e.g. vec3(v2, v2) */
        uint32_t total_c = 0u;
        for (uint32_t i = 0u; i < ac; ++i) total_c += msl_type_comp_count(m, args[i]->type);
        if (ac > 1u && total_c > ty->cols) {
            msl_emit_type(c, e->type);
            x3d_sb_append_c(&c->sb, '(');
            uint32_t emitted = 0u;
            for (uint32_t i = 0u; i < ac && emitted < ty->cols; ++i) {
                uint32_t cc = msl_type_comp_count(m, args[i]->type);
                for (uint32_t k = 0u; k < cc && emitted < ty->cols; ++k, ++emitted) {
                    if (emitted > 0u) x3d_sb_append(&c->sb, ", ");
                    msl_emit_nth_comp(c, args[i], k);
                }
            }
            x3d_sb_append_c(&c->sb, ')');
            return;
        }
        msl_emit_type(c, e->type);
        x3d_sb_append_c(&c->sb, '(');
        for (uint32_t i = 0u; i < ac; ++i) {
            if (i > 0u) x3d_sb_append(&c->sb, ", ");
            msl_emit_expr(c, args[i]);
        }
        x3d_sb_append_c(&c->sb, ')');
        return;
    }
    if (ty->kind == X3D_TYPE_MAT) {
        /* 1. Diagonal scalar constructor: matCxR(s) -> floatCxR(float(s)) */
        if (ac == 1u && args[0]->type < m->type_count &&
            m->types[args[0]->type].kind != X3D_TYPE_MAT &&
            m->types[args[0]->type].kind != X3D_TYPE_VEC) {
            msl_emit_type(c, e->type);
            x3d_sb_append(&c->sb, "(float(");
            msl_emit_expr(c, args[0]);
            x3d_sb_append(&c->sb, "))");
            return;
        }
        /* 2. Matrix-from-matrix constructor: matCxR(otherMat) */
        if (ac == 1u && args[0]->type < m->type_count &&
            m->types[args[0]->type].kind == X3D_TYPE_MAT) {
            const X3dIrType *src_m = &m->types[args[0]->type];
            msl_emit_type(c, e->type);
            x3d_sb_append_c(&c->sb, '(');
            for (uint8_t col = 0u; col < ty->cols; ++col) {
                if (col > 0u) x3d_sb_append(&c->sb, ", ");
                x3d_sb_printf(&c->sb, "float%u(", (unsigned)ty->rows);
                for (uint8_t row = 0u; row < ty->rows; ++row) {
                    if (row > 0u) x3d_sb_append(&c->sb, ", ");
                    if (col < src_m->cols && row < src_m->rows) {
                        x3d_sb_append_c(&c->sb, '(');
                        msl_emit_expr(c, args[0]);
                        x3d_sb_printf(&c->sb, ")[%u][%u]", (unsigned)col, (unsigned)row);
                    } else {
                        x3d_sb_append(&c->sb, (col == row) ? "1.0f" : "0.0f");
                    }
                }
                x3d_sb_append_c(&c->sb, ')');
            }
            x3d_sb_append_c(&c->sb, ')');
            return;
        }
        /* 3. Exact column vectors: matCxR(col0, col1, ...) */
        bool exact_cols = (ac == ty->cols);
        for (uint32_t i = 0u; exact_cols && i < ac; ++i) {
            if (args[i]->type >= m->type_count ||
                m->types[args[i]->type].kind != X3D_TYPE_VEC ||
                m->types[args[i]->type].cols != ty->rows) {
                exact_cols = false;
            }
        }
        if (exact_cols) {
            msl_emit_type(c, e->type);
            x3d_sb_append_c(&c->sb, '(');
            for (uint32_t i = 0u; i < ac; ++i) {
                if (i > 0u) x3d_sb_append(&c->sb, ", ");
                msl_emit_expr(c, args[i]);
            }
            x3d_sb_append_c(&c->sb, ')');
            return;
        }
        /* 4. Flattened scalars / mixed vectors -> group into `cols` floatR(...) columns */
        msl_emit_type(c, e->type);
        x3d_sb_append_c(&c->sb, '(');
        uint32_t cur_arg = 0u, cur_sub = 0u;
        for (uint8_t col = 0u; col < ty->cols; ++col) {
            if (col > 0u) x3d_sb_append(&c->sb, ", ");
            x3d_sb_printf(&c->sb, "float%u(", (unsigned)ty->rows);
            for (uint8_t row = 0u; row < ty->rows; ++row) {
                if (row > 0u) x3d_sb_append(&c->sb, ", ");
                if (cur_arg < ac) {
                    x3d_sb_append(&c->sb, "float(");
                    msl_emit_nth_comp(c, args[cur_arg], cur_sub);
                    x3d_sb_append_c(&c->sb, ')');
                    cur_sub++;
                    if (cur_sub >= msl_type_comp_count(m, args[cur_arg]->type)) {
                        cur_arg++;
                        cur_sub = 0u;
                    }
                } else {
                    x3d_sb_append(&c->sb, "0.0f");
                }
            }
            x3d_sb_append_c(&c->sb, ')');
        }
        x3d_sb_append_c(&c->sb, ')');
        return;
    }

    /* Scalar constructor / cast: use static_cast<T>(...) to avoid C++ most-vexing-parse */
    x3d_sb_append(&c->sb, "static_cast<");
    msl_emit_type(c, e->type);
    x3d_sb_append(&c->sb, ">(");
    if (ac > 0u) msl_emit_expr(c, args[0]);
    else x3d_sb_append(&c->sb, "0");
    x3d_sb_append_c(&c->sb, ')');
}

static void msl_emit_tex_builtin(MslCtx *c, const X3dIrExpr *e)
{
    const X3dIrModule *m = c->m;
    X3dBuiltinFn fn = e->u.call_builtin.fn;
    uint32_t ac = e->u.call_builtin.arg_count;
    X3dIrExpr **args = e->u.call_builtin.args;
    if (ac == 0u || !args[0] || args[0]->type >= m->type_count) {
        x3d_sb_append(&c->sb, "float4(0.0f)");
        return;
    }

    const X3dIrType *t0 = &m->types[args[0]->type];
    bool is_comb = (t0->kind == X3D_TYPE_COMBINED_SAMPLER);
    bool is_2d_arr = (t0->tex_dim == X3D_TEX_DIM_2D_ARRAY);
    bool is_3d = (t0->tex_dim == X3D_TEX_DIM_3D);
    bool is_cube = (t0->tex_dim == X3D_TEX_DIM_CUBE);
    bool is_depth = t0->is_depth_tex || t0->is_comparison_sampler;
    bool need_explicit_lod0 = (c->opts->stage != X3D_STAGE_FRAGMENT);

    if (fn == X3D_BFN_TEX_SIZE) {
        bool no_lod = t0->is_multisampled || t0->is_storage_tex;
        uint8_t rcols = (e->type < m->type_count && m->types[e->type].kind == X3D_TYPE_VEC)
                            ? m->types[e->type].cols : 2u;
        msl_emit_type(c, e->type);
        x3d_sb_append_c(&c->sb, '(');
        msl_emit_tex_handle(c, args[0]);
        if (no_lod) {
            x3d_sb_append(&c->sb, ".get_width(), ");
            msl_emit_tex_handle(c, args[0]);
            x3d_sb_append(&c->sb, ".get_height()");
        } else {
            x3d_sb_append(&c->sb, ".get_width(uint(");
            if (ac >= 2u) msl_emit_expr(c, args[1]); else x3d_sb_append(&c->sb, "0u");
            x3d_sb_append(&c->sb, ")), ");
            msl_emit_tex_handle(c, args[0]);
            x3d_sb_append(&c->sb, ".get_height(uint(");
            if (ac >= 2u) msl_emit_expr(c, args[1]); else x3d_sb_append(&c->sb, "0u");
            x3d_sb_append(&c->sb, "))");
        }
        if (rcols >= 3u) {
            x3d_sb_append(&c->sb, ", ");
            msl_emit_tex_handle(c, args[0]);
            if (is_2d_arr) {
                x3d_sb_append(&c->sb, ".get_array_size()");
            } else if (no_lod) {
                x3d_sb_append(&c->sb, ".get_depth()");
            } else {
                x3d_sb_append(&c->sb, ".get_depth(uint(");
                if (ac >= 2u) msl_emit_expr(c, args[1]); else x3d_sb_append(&c->sb, "0u");
                x3d_sb_append(&c->sb, "))");
            }
        }
        x3d_sb_append_c(&c->sb, ')');
        return;
    }

    if (fn == X3D_BFN_TEX_FETCH) {
        msl_emit_tex_handle(c, args[0]);
        x3d_sb_append(&c->sb, ".read(");
        if (is_3d) {
            x3d_sb_append(&c->sb, "uint3(");
            if (ac >= 2u) msl_emit_expr(c, args[1]);
            x3d_sb_append_c(&c->sb, ')');
            if (!t0->is_storage_tex && ac >= 3u) {
                x3d_sb_append(&c->sb, ", uint(");
                msl_emit_expr(c, args[2]);
                x3d_sb_append_c(&c->sb, ')');
            }
        } else if (is_2d_arr) {
            if (ac >= 4u) {
                /* WGSL textureLoad(t, vec2_coord, layer, lod) */
                x3d_sb_append(&c->sb, "uint2(");
                msl_emit_expr(c, args[1]);
                x3d_sb_append(&c->sb, "), uint(");
                msl_emit_expr(c, args[2]);
                x3d_sb_append(&c->sb, "), uint(");
                msl_emit_expr(c, args[3]);
                x3d_sb_append_c(&c->sb, ')');
            } else {
                /* GLSL texelFetch(s, ivec3_coord_layer, lod) */
                x3d_sb_append(&c->sb, "uint2((");
                if (ac >= 2u) msl_emit_expr(c, args[1]);
                x3d_sb_append(&c->sb, ").xy), uint(max(0, int((");
                if (ac >= 2u) msl_emit_expr(c, args[1]);
                x3d_sb_append(&c->sb, ").z)))");
                if (!t0->is_storage_tex && ac >= 3u) {
                    x3d_sb_append(&c->sb, ", uint(");
                    msl_emit_expr(c, args[2]);
                    x3d_sb_append_c(&c->sb, ')');
                }
            }
        } else {
            x3d_sb_append(&c->sb, "uint2(");
            if (ac >= 2u) msl_emit_expr(c, args[1]);
            x3d_sb_append_c(&c->sb, ')');
            if (!t0->is_storage_tex && ac >= 3u) {
                x3d_sb_append(&c->sb, ", uint(");
                msl_emit_expr(c, args[2]);
                x3d_sb_append_c(&c->sb, ')');
            }
        }
        x3d_sb_append_c(&c->sb, ')');
        return;
    }

    if (fn == X3D_BFN_TEX_STORE) {
        msl_emit_tex_handle(c, args[0]);
        x3d_sb_append(&c->sb, ".write(");
        if (is_2d_arr && ac >= 4u) {
            msl_emit_expr(c, args[3]);
            x3d_sb_append(&c->sb, ", uint2(");
            msl_emit_expr(c, args[1]);
            x3d_sb_append(&c->sb, "), uint(");
            msl_emit_expr(c, args[2]);
            x3d_sb_append_c(&c->sb, ')');
        } else if (ac >= 3u) {
            msl_emit_expr(c, args[2]);
            x3d_sb_printf(&c->sb, ", %s(", is_3d ? "uint3" : "uint2");
            msl_emit_expr(c, args[1]);
            x3d_sb_append_c(&c->sb, ')');
        }
        x3d_sb_append_c(&c->sb, ')');
        return;
    }

    uint32_t cb = is_comb ? 1u : 2u;
    const X3dIrExpr *smp_e = is_comb ? args[0] : (ac >= 2u ? args[1] : args[0]);
    const X3dIrExpr *coord_e = (ac > cb) ? args[cb] : NULL;
    uint8_t coord_cols = (coord_e && coord_e->type < m->type_count &&
                          m->types[coord_e->type].kind == X3D_TYPE_VEC)
                             ? m->types[coord_e->type].cols : 2u;

    /* Shadow comparison sampling */
    bool is_cmp_call = (fn == X3D_BFN_TEX_SAMPLE_CMP || fn == X3D_BFN_TEX_SAMPLE_CMP_LOD ||
                        (is_comb && is_depth && e->type == m->t_f32));
    if (is_cmp_call) {
        msl_emit_tex_handle(c, args[0]);
        x3d_sb_append(&c->sb, ".sample_compare(");
        msl_emit_smp_handle(c, smp_e);
        x3d_sb_append(&c->sb, ", ");
        if (is_comb && ac == cb + 1u) {
            /* GLSL packed shadow coordinate: vec3(uv, dref) or vec4(xyz, dref) */
            if (is_2d_arr) {
                x3d_sb_append_c(&c->sb, '('); msl_emit_expr(c, coord_e);
                x3d_sb_append(&c->sb, ").xy, uint(max(0.0f, round((");
                msl_emit_expr(c, coord_e); x3d_sb_append(&c->sb, ").z))), (");
                msl_emit_expr(c, coord_e); x3d_sb_append(&c->sb, ").w");
            } else if (is_cube) {
                x3d_sb_append_c(&c->sb, '('); msl_emit_expr(c, coord_e);
                x3d_sb_append(&c->sb, ").xyz, (");
                msl_emit_expr(c, coord_e); x3d_sb_append(&c->sb, ").w");
            } else {
                x3d_sb_append_c(&c->sb, '('); msl_emit_expr(c, coord_e);
                x3d_sb_append(&c->sb, ").xy, (");
                msl_emit_expr(c, coord_e); x3d_sb_append(&c->sb, ").z");
            }
            if (need_explicit_lod0 && !is_cube) x3d_sb_append(&c->sb, ", level(0.0f)");
        } else if (is_2d_arr && !is_comb && ac >= cb + 3u) {
            /* WGSL textureSampleCompare(t_arr, s, uv, layer, dref [, lod]) */
            msl_emit_expr(c, coord_e);
            x3d_sb_append(&c->sb, ", uint(");
            msl_emit_expr(c, args[cb + 1u]);
            x3d_sb_append(&c->sb, "), ");
            msl_emit_expr(c, args[cb + 2u]);
            if (fn == X3D_BFN_TEX_SAMPLE_CMP_LOD && ac >= cb + 4u) {
                x3d_sb_append(&c->sb, ", level(float(");
                msl_emit_expr(c, args[cb + 3u]);
                x3d_sb_append(&c->sb, "))");
            } else if (need_explicit_lod0 || fn == X3D_BFN_TEX_SAMPLE_CMP_LOD) {
                x3d_sb_append(&c->sb, ", level(0.0f)");
            }
        } else {
            /* Separate (uv, dref [, lod]) */
            if (is_comb && is_2d_arr && (coord_cols == 4u || coord_cols == 3u)) {
                x3d_sb_append_c(&c->sb, '('); msl_emit_expr(c, coord_e);
                x3d_sb_append(&c->sb, ").xy, uint(max(0.0f, round((");
                msl_emit_expr(c, coord_e); x3d_sb_append(&c->sb, ").z))), ");
                if (coord_cols == 4u) {
                    x3d_sb_append_c(&c->sb, '('); msl_emit_expr(c, coord_e); x3d_sb_append(&c->sb, ").w");
                    if (fn == X3D_BFN_TEX_SAMPLE_CMP_LOD && ac >= cb + 2u) {
                        x3d_sb_append(&c->sb, ", level(float(");
                        msl_emit_expr(c, args[cb + 1u]);
                        x3d_sb_append(&c->sb, "))");
                    }
                } else {
                    if (ac > cb + 1u) msl_emit_expr(c, args[cb + 1u]); else x3d_sb_append(&c->sb, "0.0f");
                    if (fn == X3D_BFN_TEX_SAMPLE_CMP_LOD && ac > cb + 2u) {
                        x3d_sb_append(&c->sb, ", level(float(");
                        msl_emit_expr(c, args[cb + 2u]);
                        x3d_sb_append(&c->sb, "))");
                    }
                }
            } else {
                if (coord_e) msl_emit_expr(c, coord_e);
                x3d_sb_append(&c->sb, ", ");
                if (ac > cb + 1u) msl_emit_expr(c, args[cb + 1u]); else x3d_sb_append(&c->sb, "0.0f");
                if (fn == X3D_BFN_TEX_SAMPLE_CMP_LOD) {
                    if (!is_cube) {
                        x3d_sb_append(&c->sb, ", level(float(");
                        if (ac > cb + 2u) msl_emit_expr(c, args[cb + 2u]); else x3d_sb_append(&c->sb, "0.0f");
                        x3d_sb_append(&c->sb, "))");
                    }
                } else if (need_explicit_lod0 && !is_cube) {
                    x3d_sb_append(&c->sb, ", level(0.0f)");
                }
            }
        }
        x3d_sb_append_c(&c->sb, ')');
        return;
    }

    /* Standard / Bias / LOD / Grad / Proj texture sampling */
    bool wrap_depth_to_vec4 = (is_depth && e->type < m->type_count &&
                               m->types[e->type].kind == X3D_TYPE_VEC &&
                               m->types[e->type].cols == 4u);
    if (wrap_depth_to_vec4) x3d_sb_append(&c->sb, "float4(");

    msl_emit_tex_handle(c, args[0]);
    x3d_sb_append(&c->sb, ".sample(");
    msl_emit_smp_handle(c, smp_e);
    x3d_sb_append(&c->sb, ", ");

    uint32_t next_arg = cb + 1u;
    if (fn == X3D_BFN_TEX_SAMPLE_PROJ || fn == X3D_BFN_TEX_SAMPLE_PROJ_LOD) {
        if (is_3d) {
            x3d_sb_append(&c->sb, "(("); msl_emit_expr(c, coord_e);
            x3d_sb_append(&c->sb, ").xyz / ("); msl_emit_expr(c, coord_e); x3d_sb_append(&c->sb, ").w)");
        } else {
            const char *divc = (coord_cols >= 4u) ? "w" : "z";
            x3d_sb_append(&c->sb, "(("); msl_emit_expr(c, coord_e);
            x3d_sb_printf(&c->sb, ").xy / ("); msl_emit_expr(c, coord_e); x3d_sb_printf(&c->sb, ").%s)", divc);
        }
    } else if (is_2d_arr) {
        if (coord_cols >= 3u) {
            /* GLSL vec3(u, v, layer) */
            x3d_sb_append_c(&c->sb, '('); msl_emit_expr(c, coord_e);
            x3d_sb_append(&c->sb, ").xy, uint(max(0.0f, round((");
            msl_emit_expr(c, coord_e); x3d_sb_append(&c->sb, ").z)))");
        } else {
            /* WGSL (uv: vec2, layer: i32/u32) */
            msl_emit_expr(c, coord_e);
            x3d_sb_append(&c->sb, ", uint(");
            if (next_arg < ac) msl_emit_expr(c, args[next_arg++]); else x3d_sb_append(&c->sb, "0u");
            x3d_sb_append_c(&c->sb, ')');
        }
    } else {
        if (coord_e) msl_emit_expr(c, coord_e);
    }

    if (fn == X3D_BFN_TEX_SAMPLE_LOD || fn == X3D_BFN_TEX_SAMPLE_PROJ_LOD) {
        x3d_sb_append(&c->sb, ", level(float(");
        if (next_arg < ac) msl_emit_expr(c, args[next_arg]); else x3d_sb_append(&c->sb, "0.0f");
        x3d_sb_append(&c->sb, "))");
    } else if (fn == X3D_BFN_TEX_SAMPLE_GRAD) {
        const char *gfn = is_3d ? "gradient3d" : (is_cube ? "gradientcube" : "gradient2d");
        x3d_sb_printf(&c->sb, ", %s(", gfn);
        if (next_arg < ac) msl_emit_expr(c, args[next_arg]); else x3d_sb_append(&c->sb, "float2(0.0f)");
        x3d_sb_append(&c->sb, ", ");
        if (next_arg + 1u < ac) msl_emit_expr(c, args[next_arg + 1u]); else x3d_sb_append(&c->sb, "float2(0.0f)");
        x3d_sb_append_c(&c->sb, ')');
    } else if ((fn == X3D_BFN_TEX_SAMPLE_BIAS || (fn == X3D_BFN_TEX_SAMPLE && next_arg < ac)) &&
               !need_explicit_lod0) {
        x3d_sb_append(&c->sb, ", bias(float(");
        if (next_arg < ac) msl_emit_expr(c, args[next_arg]); else x3d_sb_append(&c->sb, "0.0f");
        x3d_sb_append(&c->sb, "))");
    } else if (need_explicit_lod0) {
        x3d_sb_append(&c->sb, ", level(0.0f)");
    }

    x3d_sb_append_c(&c->sb, ')');
    if (wrap_depth_to_vec4) x3d_sb_append(&c->sb, ", 0.0f, 0.0f, 1.0f)");
}

static void msl_emit_atomic_ptr_arg(MslCtx *c, const X3dIrExpr *arg)
{
    if (!arg) return;
    if (arg->type < c->m->type_count && c->m->types[arg->type].kind == X3D_TYPE_PTR) {
        msl_emit_raw_lvalue(c, arg);
    } else {
        x3d_sb_append(&c->sb, "&(");
        msl_emit_raw_lvalue(c, arg);
        x3d_sb_append_c(&c->sb, ')');
    }
}

static void msl_emit_builtin(MslCtx *c, const X3dIrExpr *e)
{
    const X3dIrModule *m = c->m;
    X3dBuiltinFn fn = e->u.call_builtin.fn;
    uint32_t ac = e->u.call_builtin.arg_count;
    X3dIrExpr **a = e->u.call_builtin.args;

    if (fn >= X3D_BFN_TEX_SAMPLE && fn <= X3D_BFN_TEX_STORE) {
        msl_emit_tex_builtin(c, e);
        return;
    }

    const char *direct = NULL;
    switch (fn) {
        case X3D_BFN_SIN: direct = "sin"; break;
        case X3D_BFN_COS: direct = "cos"; break;
        case X3D_BFN_TAN: direct = "tan"; break;
        case X3D_BFN_ASIN: direct = "asin"; break;
        case X3D_BFN_ACOS: direct = "acos"; break;
        case X3D_BFN_ATAN: direct = (ac == 2u) ? "atan2" : "atan"; break;
        case X3D_BFN_ATAN2: direct = "atan2"; break;
        case X3D_BFN_SINH: direct = "sinh"; break;
        case X3D_BFN_COSH: direct = "cosh"; break;
        case X3D_BFN_TANH: direct = "tanh"; break;
        case X3D_BFN_ASINH: direct = "asinh"; break;
        case X3D_BFN_ACOSH: direct = "acosh"; break;
        case X3D_BFN_ATANH: direct = "atanh"; break;
        case X3D_BFN_POW: direct = "pow"; break;
        case X3D_BFN_EXP: direct = "exp"; break;
        case X3D_BFN_LOG: direct = "log"; break;
        case X3D_BFN_EXP2: direct = "exp2"; break;
        case X3D_BFN_LOG2: direct = "log2"; break;
        case X3D_BFN_SQRT: direct = "sqrt"; break;
        case X3D_BFN_INVERSE_SQRT: direct = "rsqrt"; break;
        case X3D_BFN_ABS: direct = "abs"; break;
        case X3D_BFN_FLOOR: direct = "floor"; break;
        case X3D_BFN_TRUNC: direct = "trunc"; break;
        case X3D_BFN_ROUND: direct = "rint"; break;
        case X3D_BFN_CEIL: direct = "ceil"; break;
        case X3D_BFN_FRACT: direct = "fract"; break;
        case X3D_BFN_MOD: direct = "_x3d_mod"; break;
        case X3D_BFN_MIN: direct = "min"; break;
        case X3D_BFN_MAX: direct = "max"; break;
        case X3D_BFN_CLAMP: direct = "clamp"; break;
        case X3D_BFN_STEP: direct = "step"; break;
        case X3D_BFN_SMOOTHSTEP: direct = "smoothstep"; break;
        case X3D_BFN_ISNAN: direct = "isnan"; break;
        case X3D_BFN_ISINF: direct = "isinf"; break;
        case X3D_BFN_FMA: direct = "fma"; break;
        case X3D_BFN_CROSS: direct = "cross"; break;
        case X3D_BFN_FACEFORWARD: direct = "faceforward"; break;
        case X3D_BFN_REFLECT: direct = "reflect"; break;
        case X3D_BFN_REFRACT: direct = "refract"; break;
        case X3D_BFN_MATRIX_COMP_MULT: direct = "_x3d_mat_comp_mult"; break;
        case X3D_BFN_TRANSPOSE: direct = "transpose"; break;
        case X3D_BFN_DETERMINANT: direct = "determinant"; break;
        case X3D_BFN_ANY: direct = "any"; break;
        case X3D_BFN_ALL: direct = "all"; break;
        case X3D_BFN_DPDX: direct = "dfdx"; break;
        case X3D_BFN_DPDY: direct = "dfdy"; break;
        case X3D_BFN_FWIDTH: direct = "fwidth"; break;
        case X3D_BFN_PACK_UNORM_4X8: direct = "pack_float_to_unorm4x8"; break;
        case X3D_BFN_UNPACK_UNORM_4X8: direct = "unpack_unorm4x8_to_float"; break;
        case X3D_BFN_PACK_SNORM_4X8: direct = "pack_float_to_snorm4x8"; break;
        case X3D_BFN_UNPACK_SNORM_4X8: direct = "unpack_snorm4x8_to_float"; break;
        default: break;
    }

    if (direct) {
        x3d_sb_printf(&c->sb, "%s(", direct);
        for (uint32_t i = 0u; i < ac; ++i) {
            if (i > 0u) x3d_sb_append(&c->sb, ", ");
            msl_emit_expr(c, a[i]);
        }
        x3d_sb_append_c(&c->sb, ')');
        return;
    }

    switch (fn) {
        case X3D_BFN_RADIANS:
            x3d_sb_append(&c->sb, "((");
            if (ac >= 1u) msl_emit_expr(c, a[0]);
            x3d_sb_append(&c->sb, ") * 0.017453292519943295f)");
            break;
        case X3D_BFN_DEGREES:
            x3d_sb_append(&c->sb, "((");
            if (ac >= 1u) msl_emit_expr(c, a[0]);
            x3d_sb_append(&c->sb, ") * 57.29577951308232f)");
            break;
        case X3D_BFN_SIGN:
            if (ac >= 1u && msl_type_is_int_or_ivec(m, a[0]->type)) {
                x3d_sb_append(&c->sb, "clamp(");
                msl_emit_expr(c, a[0]);
                x3d_sb_append(&c->sb, ", ");
                msl_emit_type(c, e->type);
                x3d_sb_append(&c->sb, "(-1), ");
                msl_emit_type(c, e->type);
                x3d_sb_append(&c->sb, "(1))");
            } else {
                x3d_sb_append(&c->sb, "sign(");
                if (ac >= 1u) msl_emit_expr(c, a[0]);
                x3d_sb_append_c(&c->sb, ')');
            }
            break;
        case X3D_BFN_MIX:
            if (ac >= 3u && msl_type_is_bool_or_bvec(m, a[2]->type, NULL)) {
                x3d_sb_append(&c->sb, "select(");
                msl_emit_expr(c, a[0]); x3d_sb_append(&c->sb, ", ");
                msl_emit_expr(c, a[1]); x3d_sb_append(&c->sb, ", ");
                msl_emit_expr(c, a[2]); x3d_sb_append_c(&c->sb, ')');
            } else {
                x3d_sb_append(&c->sb, "mix(");
                for (uint32_t i = 0u; i < ac; ++i) {
                    if (i > 0u) x3d_sb_append(&c->sb, ", ");
                    msl_emit_expr(c, a[i]);
                }
                x3d_sb_append_c(&c->sb, ')');
            }
            break;
        case X3D_BFN_LENGTH:
            if (ac >= 1u && a[0]->type < m->type_count && m->types[a[0]->type].kind != X3D_TYPE_VEC) {
                x3d_sb_append(&c->sb, "abs("); msl_emit_expr(c, a[0]); x3d_sb_append_c(&c->sb, ')');
            } else {
                x3d_sb_append(&c->sb, "length("); if (ac >= 1u) msl_emit_expr(c, a[0]); x3d_sb_append_c(&c->sb, ')');
            }
            break;
        case X3D_BFN_DISTANCE:
            if (ac >= 2u && a[0]->type < m->type_count && m->types[a[0]->type].kind != X3D_TYPE_VEC) {
                x3d_sb_append(&c->sb, "abs(("); msl_emit_expr(c, a[0]);
                x3d_sb_append(&c->sb, ") - ("); msl_emit_expr(c, a[1]); x3d_sb_append(&c->sb, "))");
            } else {
                x3d_sb_append(&c->sb, "distance(");
                if (ac >= 1u) msl_emit_expr(c, a[0]); x3d_sb_append(&c->sb, ", ");
                if (ac >= 2u) msl_emit_expr(c, a[1]); x3d_sb_append_c(&c->sb, ')');
            }
            break;
        case X3D_BFN_DOT:
            if (ac >= 2u && a[0]->type < m->type_count && m->types[a[0]->type].kind != X3D_TYPE_VEC) {
                x3d_sb_append(&c->sb, "(("); msl_emit_expr(c, a[0]);
                x3d_sb_append(&c->sb, ") * ("); msl_emit_expr(c, a[1]); x3d_sb_append(&c->sb, "))");
            } else {
                x3d_sb_append(&c->sb, "dot(");
                if (ac >= 1u) msl_emit_expr(c, a[0]); x3d_sb_append(&c->sb, ", ");
                if (ac >= 2u) msl_emit_expr(c, a[1]); x3d_sb_append_c(&c->sb, ')');
            }
            break;
        case X3D_BFN_NORMALIZE:
            if (ac >= 1u && a[0]->type < m->type_count && m->types[a[0]->type].kind != X3D_TYPE_VEC) {
                x3d_sb_append(&c->sb, "sign("); msl_emit_expr(c, a[0]); x3d_sb_append_c(&c->sb, ')');
            } else {
                x3d_sb_append(&c->sb, "normalize("); if (ac >= 1u) msl_emit_expr(c, a[0]); x3d_sb_append_c(&c->sb, ')');
            }
            break;
        case X3D_BFN_OUTER_PRODUCT: {
            uint8_t cols = (e->type < m->type_count && m->types[e->type].kind == X3D_TYPE_MAT)
                               ? m->types[e->type].cols : 2u;
            msl_emit_type(c, e->type);
            x3d_sb_append_c(&c->sb, '(');
            for (uint8_t j = 0u; j < cols; ++j) {
                if (j > 0u) x3d_sb_append(&c->sb, ", ");
                x3d_sb_append_c(&c->sb, '(');
                if (ac >= 1u) msl_emit_expr(c, a[0]);
                x3d_sb_append(&c->sb, ") * (");
                if (ac >= 2u) msl_emit_expr(c, a[1]);
                x3d_sb_printf(&c->sb, ")[%u]", (unsigned)j);
            }
            x3d_sb_append_c(&c->sb, ')');
            break;
        }
        case X3D_BFN_INVERSE: {
            uint8_t cols = (ac >= 1u && a[0]->type < m->type_count) ? m->types[a[0]->type].cols : 4u;
            x3d_sb_printf(&c->sb, "_x3d_inv%u(", cols == 2u ? 2u : (cols == 3u ? 3u : 4u));
            if (ac >= 1u) msl_emit_expr(c, a[0]);
            x3d_sb_append_c(&c->sb, ')');
            break;
        }
        case X3D_BFN_LESS_THAN:
            x3d_sb_append(&c->sb, "(("); if (ac >= 1u) msl_emit_expr(c, a[0]);
            x3d_sb_append(&c->sb, ") < ("); if (ac >= 2u) msl_emit_expr(c, a[1]); x3d_sb_append(&c->sb, "))");
            break;
        case X3D_BFN_LESS_THAN_EQUAL:
            x3d_sb_append(&c->sb, "(("); if (ac >= 1u) msl_emit_expr(c, a[0]);
            x3d_sb_append(&c->sb, ") <= ("); if (ac >= 2u) msl_emit_expr(c, a[1]); x3d_sb_append(&c->sb, "))");
            break;
        case X3D_BFN_GREATER_THAN:
            x3d_sb_append(&c->sb, "(("); if (ac >= 1u) msl_emit_expr(c, a[0]);
            x3d_sb_append(&c->sb, ") > ("); if (ac >= 2u) msl_emit_expr(c, a[1]); x3d_sb_append(&c->sb, "))");
            break;
        case X3D_BFN_GREATER_THAN_EQUAL:
            x3d_sb_append(&c->sb, "(("); if (ac >= 1u) msl_emit_expr(c, a[0]);
            x3d_sb_append(&c->sb, ") >= ("); if (ac >= 2u) msl_emit_expr(c, a[1]); x3d_sb_append(&c->sb, "))");
            break;
        case X3D_BFN_EQUAL_VEC:
            x3d_sb_append(&c->sb, "(("); if (ac >= 1u) msl_emit_expr(c, a[0]);
            x3d_sb_append(&c->sb, ") == ("); if (ac >= 2u) msl_emit_expr(c, a[1]); x3d_sb_append(&c->sb, "))");
            break;
        case X3D_BFN_NOT_EQUAL_VEC:
            x3d_sb_append(&c->sb, "(("); if (ac >= 1u) msl_emit_expr(c, a[0]);
            x3d_sb_append(&c->sb, ") != ("); if (ac >= 2u) msl_emit_expr(c, a[1]); x3d_sb_append(&c->sb, "))");
            break;
        case X3D_BFN_NOT_VEC:
            x3d_sb_append(&c->sb, "(!("); if (ac >= 1u) msl_emit_expr(c, a[0]); x3d_sb_append(&c->sb, "))");
            break;
        case X3D_BFN_FLOAT_BITS_TO_INT:
        case X3D_BFN_FLOAT_BITS_TO_UINT:
        case X3D_BFN_INT_BITS_TO_FLOAT:
        case X3D_BFN_UINT_BITS_TO_FLOAT:
            x3d_sb_append(&c->sb, "as_type<");
            msl_emit_type(c, e->type);
            x3d_sb_append(&c->sb, ">(");
            if (ac >= 1u) msl_emit_expr(c, a[0]);
            x3d_sb_append_c(&c->sb, ')');
            break;
        case X3D_BFN_PACK_HALF_2X16:
            x3d_sb_append(&c->sb, "as_type<uint>(half2(");
            if (ac >= 1u) msl_emit_expr(c, a[0]);
            x3d_sb_append(&c->sb, "))");
            break;
        case X3D_BFN_UNPACK_HALF_2X16:
            x3d_sb_append(&c->sb, "float2(as_type<half2>(uint(");
            if (ac >= 1u) msl_emit_expr(c, a[0]);
            x3d_sb_append(&c->sb, ")))");
            break;
        case X3D_BFN_ARRAY_LENGTH: {
            uint32_t fixed_len = 1u;
            if (ac >= 1u && a[0] && a[0]->type < m->type_count) {
                X3dTypeId at = a[0]->type;
                if (m->types[at].kind == X3D_TYPE_PTR && m->types[at].elem_type < m->type_count) {
                    at = m->types[at].elem_type;
                }
                if (m->types[at].kind == X3D_TYPE_ARRAY && m->types[at].array_len > 0u) {
                    fixed_len = m->types[at].array_len;
                }
            }
            x3d_sb_printf(&c->sb, "%uu", fixed_len);
            break;
        }
        case X3D_BFN_WORKGROUP_BARRIER:
            x3d_sb_append(&c->sb, "threadgroup_barrier(mem_flags::mem_threadgroup)");
            break;
        case X3D_BFN_STORAGE_BARRIER:
            x3d_sb_append(&c->sb, "threadgroup_barrier(mem_flags::mem_device)");
            break;
        case X3D_BFN_ATOMIC_LOAD:
            x3d_sb_append(&c->sb, "atomic_load_explicit(");
            if (ac >= 1u) msl_emit_atomic_ptr_arg(c, a[0]);
            x3d_sb_append(&c->sb, ", memory_order_relaxed)");
            break;
        case X3D_BFN_ATOMIC_STORE:
            x3d_sb_append(&c->sb, "atomic_store_explicit(");
            if (ac >= 1u) msl_emit_atomic_ptr_arg(c, a[0]);
            x3d_sb_append(&c->sb, ", ");
            if (ac >= 2u) msl_emit_expr(c, a[1]);
            x3d_sb_append(&c->sb, ", memory_order_relaxed)");
            break;
        case X3D_BFN_ATOMIC_ADD:
        case X3D_BFN_ATOMIC_SUB:
        case X3D_BFN_ATOMIC_MAX:
        case X3D_BFN_ATOMIC_MIN:
        case X3D_BFN_ATOMIC_AND:
        case X3D_BFN_ATOMIC_OR:
        case X3D_BFN_ATOMIC_XOR:
        case X3D_BFN_ATOMIC_EXCHANGE: {
            const char *afn = "atomic_fetch_add_explicit";
            if (fn == X3D_BFN_ATOMIC_SUB) afn = "atomic_fetch_sub_explicit";
            else if (fn == X3D_BFN_ATOMIC_MAX) afn = "atomic_fetch_max_explicit";
            else if (fn == X3D_BFN_ATOMIC_MIN) afn = "atomic_fetch_min_explicit";
            else if (fn == X3D_BFN_ATOMIC_AND) afn = "atomic_fetch_and_explicit";
            else if (fn == X3D_BFN_ATOMIC_OR) afn = "atomic_fetch_or_explicit";
            else if (fn == X3D_BFN_ATOMIC_XOR) afn = "atomic_fetch_xor_explicit";
            else if (fn == X3D_BFN_ATOMIC_EXCHANGE) afn = "atomic_exchange_explicit";
            x3d_sb_printf(&c->sb, "%s(", afn);
            if (ac >= 1u) msl_emit_atomic_ptr_arg(c, a[0]);
            x3d_sb_append(&c->sb, ", ");
            if (ac >= 2u) msl_emit_expr(c, a[1]);
            x3d_sb_append(&c->sb, ", memory_order_relaxed)");
            break;
        }
        default:
            x3d_sb_append(&c->sb, "0");
            break;
    }
}

static void msl_emit_converted_raw(MslCtx *c, const X3dIrExpr *e, MslLayoutMode mode, bool vec3_packed)
{
    const X3dIrModule *m = c->m;
    if (e->type >= m->type_count) {
        msl_emit_raw_lvalue(c, e);
        return;
    }
    const X3dIrType *ty = &m->types[e->type];
    uint8_t bcols = 0u;

    if (msl_type_is_bool_or_bvec(m, e->type, &bcols)) {
        if (bcols == 1u) {
            x3d_sb_append(&c->sb, "((");
            msl_emit_raw_lvalue(c, e);
            x3d_sb_append(&c->sb, ") != 0u)");
        } else if (bcols == 3u && vec3_packed) {
            x3d_sb_append(&c->sb, "(uint3(");
            msl_emit_raw_lvalue(c, e);
            x3d_sb_append(&c->sb, ") != uint3(0u))");
        } else {
            x3d_sb_append(&c->sb, "((");
            msl_emit_raw_lvalue(c, e);
            x3d_sb_printf(&c->sb, ") != uint%u(0u))", (unsigned)bcols);
        }
        return;
    }
    if (e->type == m->t_f16 && mode == MSL_LAY_STD140) {
        x3d_sb_append(&c->sb, "half(");
        msl_emit_raw_lvalue(c, e);
        x3d_sb_append_c(&c->sb, ')');
        return;
    }
    if (ty->kind == X3D_TYPE_VEC && ty->cols == 3u && vec3_packed) {
        msl_emit_type(c, e->type);
        x3d_sb_append_c(&c->sb, '(');
        msl_emit_raw_lvalue(c, e);
        x3d_sb_append_c(&c->sb, ')');
        return;
    }
    if (ty->kind == X3D_TYPE_MAT && ty->rows == 2u && mode == MSL_LAY_STD140) {
        x3d_sb_printf(&c->sb, "_x3d_s140_m%ux2(", (unsigned)ty->cols);
        msl_emit_raw_lvalue(c, e);
        x3d_sb_append_c(&c->sb, ')');
        return;
    }
    if (ty->kind == X3D_TYPE_ARRAY && mode == MSL_LAY_STD140 &&
        msl_s140_arr_wrap_name(m, ty->elem_type) != NULL) {
        uint32_t len = ty->array_len ? ty->array_len : 1u;
        uint8_t ebcols = 0u;
        bool eb = msl_type_is_bool_or_bvec(m, ty->elem_type, &ebcols);
        bool ev3 = (ty->elem_type < m->type_count && m->types[ty->elem_type].kind == X3D_TYPE_VEC &&
                    m->types[ty->elem_type].cols == 3u);
        msl_emit_type(c, e->type);
        x3d_sb_append_c(&c->sb, '{');
        for (uint32_t i = 0u; i < len; ++i) {
            if (i > 0u) x3d_sb_append(&c->sb, ", ");
            if (eb) {
                if (ebcols == 1u) {
                    x3d_sb_append(&c->sb, "((");
                    msl_emit_raw_lvalue(c, e);
                    x3d_sb_printf(&c->sb, "[%uu].v) != 0u)", i);
                } else {
                    x3d_sb_printf(&c->sb, "(uint%u(", (unsigned)ebcols);
                    msl_emit_raw_lvalue(c, e);
                    x3d_sb_printf(&c->sb, "[%uu].v) != uint%u(0u))", i, (unsigned)ebcols);
                }
            } else if (ev3 || ty->elem_type == m->t_f16) {
                msl_emit_type(c, ty->elem_type);
                x3d_sb_append_c(&c->sb, '(');
                msl_emit_raw_lvalue(c, e);
                x3d_sb_printf(&c->sb, "[%uu].v)", i);
            } else {
                msl_emit_raw_lvalue(c, e);
                x3d_sb_printf(&c->sb, "[%uu].v", i);
            }
        }
        x3d_sb_append_c(&c->sb, '}');
        return;
    }

    msl_emit_raw_lvalue(c, e);
}

static void msl_emit_expr(MslCtx *c, const X3dIrExpr *e)
{
    if (!e) { x3d_sb_append(&c->sb, "0"); return; }
    const X3dIrModule *m = c->m;

    if (e->kind == X3D_EXPR_VAR || e->kind == X3D_EXPR_MEMBER || e->kind == X3D_EXPR_INDEX) {
        bool v3p = true;
        MslLayoutMode mode = msl_raw_expr_mode(c, e, &v3p);
        if (mode != MSL_LAY_THREAD) {
            msl_emit_converted_raw(c, e, mode, v3p);
            return;
        }
        if (e->kind == X3D_EXPR_INDEX) {
            msl_emit_expr(c, e->u.index.base);
            x3d_sb_append_c(&c->sb, '[');
            msl_emit_clamped_index(c, e->u.index.index, e->u.index.clamp_len);
            x3d_sb_append_c(&c->sb, ']');
            return;
        }
        msl_emit_raw_lvalue(c, e);
        return;
    }

    switch (e->kind) {
        case X3D_EXPR_LIT_BOOL:
            x3d_sb_append(&c->sb, e->u.bval ? "true" : "false");
            break;
        case X3D_EXPR_LIT_INT:
            if (e->u.ival == INT32_MIN) x3d_sb_append(&c->sb, "(-2147483647 - 1)");
            else x3d_sb_printf(&c->sb, "%d", (int)e->u.ival);
            break;
        case X3D_EXPR_LIT_UINT:
            x3d_sb_printf(&c->sb, "%uu", (unsigned)e->u.uval);
            break;
        case X3D_EXPR_LIT_FLOAT:
            msl_emit_float_lit(&c->sb, e->u.fval);
            break;
        case X3D_EXPR_SWIZZLE: {
            static const char swz[4] = {'x', 'y', 'z', 'w'};
            x3d_sb_append_c(&c->sb, '(');
            msl_emit_expr(c, e->u.swizzle.base);
            x3d_sb_append(&c->sb, ").");
            for (uint8_t i = 0u; i < e->u.swizzle.len && i < 4u; ++i) {
                x3d_sb_append_c(&c->sb, swz[e->u.swizzle.comps[i] & 3u]);
            }
            break;
        }
        case X3D_EXPR_CONSTRUCT:
            msl_emit_construct(c, e);
            break;
        case X3D_EXPR_CAST:
            if (e->type < m->type_count && m->types[e->type].kind != X3D_TYPE_VEC &&
                m->types[e->type].kind != X3D_TYPE_MAT) {
                x3d_sb_append(&c->sb, "static_cast<");
                msl_emit_type(c, e->type);
                x3d_sb_append(&c->sb, ">(");
                msl_emit_expr(c, e->u.cast.arg);
                x3d_sb_append_c(&c->sb, ')');
            } else {
                msl_emit_type(c, e->type);
                x3d_sb_append_c(&c->sb, '(');
                msl_emit_expr(c, e->u.cast.arg);
                x3d_sb_append_c(&c->sb, ')');
            }
            break;
        case X3D_EXPR_UNARY: {
            X3dUnaryOp op = e->u.unary.op;
            if (op == X3D_UNARY_NEG) {
                x3d_sb_append(&c->sb, "(-("); msl_emit_expr(c, e->u.unary.arg); x3d_sb_append(&c->sb, "))");
            } else if (op == X3D_UNARY_NOT) {
                x3d_sb_append(&c->sb, "(!("); msl_emit_expr(c, e->u.unary.arg); x3d_sb_append(&c->sb, "))");
            } else if (op == X3D_UNARY_BIT_NOT) {
                x3d_sb_append(&c->sb, "(~("); msl_emit_expr(c, e->u.unary.arg); x3d_sb_append(&c->sb, "))");
            } else if (op == X3D_UNARY_PRE_INC) {
                x3d_sb_append(&c->sb, "(++"); msl_emit_raw_lvalue(c, e->u.unary.arg); x3d_sb_append_c(&c->sb, ')');
            } else if (op == X3D_UNARY_PRE_DEC) {
                x3d_sb_append(&c->sb, "(--"); msl_emit_raw_lvalue(c, e->u.unary.arg); x3d_sb_append_c(&c->sb, ')');
            } else if (op == X3D_UNARY_POST_INC) {
                x3d_sb_append_c(&c->sb, '('); msl_emit_raw_lvalue(c, e->u.unary.arg); x3d_sb_append(&c->sb, "++)");
            } else if (op == X3D_UNARY_POST_DEC) {
                x3d_sb_append_c(&c->sb, '('); msl_emit_raw_lvalue(c, e->u.unary.arg); x3d_sb_append(&c->sb, "--)");
            }
            break;
        }
        case X3D_EXPR_BINARY: {
            X3dBinaryOp op = e->u.binary.op;
            const X3dIrExpr *lhs = e->u.binary.lhs;
            const X3dIrExpr *rhs = e->u.binary.rhs;
            if (op == X3D_BIN_MOD && lhs && msl_type_is_float_or_fvec(m, lhs->type)) {
                x3d_sb_append(&c->sb, "fmod(");
                msl_emit_expr(c, lhs); x3d_sb_append(&c->sb, ", ");
                msl_emit_expr(c, rhs); x3d_sb_append_c(&c->sb, ')');
                break;
            }
            if (op == X3D_BIN_LOGICAL_XOR) {
                x3d_sb_append(&c->sb, "(bool("); msl_emit_expr(c, lhs);
                x3d_sb_append(&c->sb, ") != bool("); msl_emit_expr(c, rhs); x3d_sb_append(&c->sb, "))");
                break;
            }
            if ((op == X3D_BIN_EQ || op == X3D_BIN_NE) && e->type == m->t_bool &&
                lhs && lhs->type < m->type_count) {
                const X3dIrType *lt = &m->types[lhs->type];
                if (lt->kind == X3D_TYPE_VEC) {
                    x3d_sb_printf(&c->sb, "%s((", (op == X3D_BIN_EQ) ? "all" : "any");
                    msl_emit_expr(c, lhs);
                    x3d_sb_printf(&c->sb, ") %s (", (op == X3D_BIN_EQ) ? "==" : "!=");
                    msl_emit_expr(c, rhs);
                    x3d_sb_append(&c->sb, "))");
                    break;
                }
                if (lt->kind == X3D_TYPE_MAT) {
                    x3d_sb_append_c(&c->sb, '(');
                    for (uint8_t col = 0u; col < lt->cols; ++col) {
                        if (col > 0u) x3d_sb_append(&c->sb, (op == X3D_BIN_EQ) ? " && " : " || ");
                        x3d_sb_printf(&c->sb, "%s((", (op == X3D_BIN_EQ) ? "all" : "any");
                        msl_emit_expr(c, lhs);
                        x3d_sb_printf(&c->sb, ")[%u] %s (", (unsigned)col, (op == X3D_BIN_EQ) ? "==" : "!=");
                        msl_emit_expr(c, rhs);
                        x3d_sb_printf(&c->sb, ")[%u])", (unsigned)col);
                    }
                    x3d_sb_append_c(&c->sb, ')');
                    break;
                }
            }
            const char *op_s = "+";
            switch (op) {
                case X3D_BIN_ADD: op_s = "+"; break;
                case X3D_BIN_SUB: op_s = "-"; break;
                case X3D_BIN_MUL: op_s = "*"; break;
                case X3D_BIN_DIV: op_s = "/"; break;
                case X3D_BIN_MOD: op_s = "%"; break;
                case X3D_BIN_BIT_AND: op_s = "&"; break;
                case X3D_BIN_BIT_OR: op_s = "|"; break;
                case X3D_BIN_BIT_XOR: op_s = "^"; break;
                case X3D_BIN_SHL: op_s = "<<"; break;
                case X3D_BIN_SHR: op_s = ">>"; break;
                case X3D_BIN_EQ: op_s = "=="; break;
                case X3D_BIN_NE: op_s = "!="; break;
                case X3D_BIN_LT: op_s = "<"; break;
                case X3D_BIN_LE: op_s = "<="; break;
                case X3D_BIN_GT: op_s = ">"; break;
                case X3D_BIN_GE: op_s = ">="; break;
                case X3D_BIN_LOGICAL_AND: op_s = "&&"; break;
                case X3D_BIN_LOGICAL_OR: op_s = "||"; break;
                case X3D_BIN_SEQ: op_s = ","; break;
                default: break;
            }
            x3d_sb_append(&c->sb, "((");
            msl_emit_expr(c, lhs);
            x3d_sb_printf(&c->sb, ") %s (", op_s);
            msl_emit_expr(c, rhs);
            x3d_sb_append(&c->sb, "))");
            break;
        }
        case X3D_EXPR_SELECT:
            if (e->u.select.cond && e->u.select.cond->type < m->type_count &&
                m->types[e->u.select.cond->type].kind == X3D_TYPE_VEC) {
                x3d_sb_append(&c->sb, "select(");
                msl_emit_expr(c, e->u.select.else_e); x3d_sb_append(&c->sb, ", ");
                msl_emit_expr(c, e->u.select.then_e); x3d_sb_append(&c->sb, ", ");
                msl_emit_expr(c, e->u.select.cond); x3d_sb_append_c(&c->sb, ')');
            } else {
                x3d_sb_append(&c->sb, "((");
                msl_emit_expr(c, e->u.select.cond);
                x3d_sb_append(&c->sb, ") ? (");
                msl_emit_expr(c, e->u.select.then_e);
                x3d_sb_append(&c->sb, ") : (");
                msl_emit_expr(c, e->u.select.else_e);
                x3d_sb_append(&c->sb, "))");
            }
            break;
        case X3D_EXPR_CALL_FUNC: {
            X3dFuncId fid = e->u.call_func.func_id;
            if (fid >= m->func_count) { x3d_sb_append(&c->sb, "0"); break; }
            const X3dIrFunc *fn = &m->funcs[fid];
            x3d_sb_printf(&c->sb, "_x3d_fn%u(", fid);
            bool any_arg = false;
            for (uint32_t i = 0u; i < e->u.call_func.arg_count; ++i) {
                const X3dIrExpr *arg = e->u.call_func.args[i];
                X3dParamDir dir = (i < fn->param_count) ? fn->params[i].dir : X3D_PARAM_IN;
                X3dTypeId pt = (i < fn->param_count && fn->params[i].var_id < m->var_count)
                                   ? m->vars[fn->params[i].var_id].type : (arg ? arg->type : m->t_f32);
                X3dIrTypeKind pk = (pt < m->type_count) ? m->types[pt].kind : X3D_TYPE_F32;

                if (any_arg) x3d_sb_append(&c->sb, ", ");
                any_arg = true;
                if (pk == X3D_TYPE_COMBINED_SAMPLER) {
                    msl_emit_tex_handle(c, arg);
                    x3d_sb_append(&c->sb, ", ");
                    msl_emit_smp_handle(c, arg);
                } else if (pk == X3D_TYPE_TEXTURE) {
                    msl_emit_tex_handle(c, arg);
                } else if (pk == X3D_TYPE_SAMPLER) {
                    msl_emit_smp_handle(c, arg);
                } else if (dir != X3D_PARAM_IN) {
                    msl_emit_raw_lvalue(c, arg);
                } else {
                    msl_emit_expr(c, arg);
                }
            }
            if (any_arg) x3d_sb_append(&c->sb, ", ");
            x3d_sb_append(&c->sb, "_ctx)");
            break;
        }
        case X3D_EXPR_CALL_BUILTIN:
            msl_emit_builtin(c, e);
            break;
        default:
            x3d_sb_append(&c->sb, "0");
            break;
    }
}

static const char *msl_assign_op_str(X3dAssignOp op)
{
    switch (op) {
        case X3D_ASSIGN_EQ:  return "=";
        case X3D_ASSIGN_ADD: return "+=";
        case X3D_ASSIGN_SUB: return "-=";
        case X3D_ASSIGN_MUL: return "*=";
        case X3D_ASSIGN_DIV: return "/=";
        case X3D_ASSIGN_MOD: return "%=";
        case X3D_ASSIGN_AND: return "&=";
        case X3D_ASSIGN_OR:  return "|=";
        case X3D_ASSIGN_XOR: return "^=";
        case X3D_ASSIGN_SHL: return "<<=";
        case X3D_ASSIGN_SHR: return ">>=";
    }
    return "=";
}

static void msl_emit_assign_inline(MslCtx *c, X3dAssignOp op, const X3dIrExpr *lhs, const X3dIrExpr *rhs)
{
    const X3dIrModule *m = c->m;
    if (!lhs || !rhs) return;

    if (op == X3D_ASSIGN_MOD && msl_type_is_float_or_fvec(m, lhs->type)) {
        msl_emit_raw_lvalue(c, lhs);
        x3d_sb_append(&c->sb, " = fmod(");
        msl_emit_expr(c, lhs);
        x3d_sb_append(&c->sb, ", ");
        msl_emit_expr(c, rhs);
        x3d_sb_append_c(&c->sb, ')');
        return;
    }

    bool v3p = true;
    MslLayoutMode lmode = msl_raw_expr_mode(c, lhs, &v3p);
    uint8_t bcols = 0u;
    if (lmode != MSL_LAY_THREAD && msl_type_is_bool_or_bvec(m, lhs->type, &bcols)) {
        msl_emit_raw_lvalue(c, lhs);
        if (bcols == 1u) {
            x3d_sb_append(&c->sb, " = uint(");
            msl_emit_expr(c, rhs);
            x3d_sb_append_c(&c->sb, ')');
        } else if (bcols == 3u && v3p) {
            x3d_sb_append(&c->sb, " = packed_uint3(uint3(");
            msl_emit_expr(c, rhs);
            x3d_sb_append(&c->sb, "))");
        } else {
            x3d_sb_printf(&c->sb, " = uint%u(", (unsigned)bcols);
            msl_emit_expr(c, rhs);
            x3d_sb_append_c(&c->sb, ')');
        }
        return;
    }

    msl_emit_raw_lvalue(c, lhs);
    x3d_sb_printf(&c->sb, " %s ", msl_assign_op_str(op));
    msl_emit_expr(c, rhs);
}

static void msl_emit_stmt(MslCtx *c, const X3dIrStmt *s, bool is_entry_void)
{
    if (!s) return;
    const X3dIrModule *m = c->m;

    switch (s->kind) {
        case X3D_STMT_BLOCK:
            msl_indent(c);
            x3d_sb_append(&c->sb, "{\n");
            c->indent++;
            for (uint32_t i = 0u; i < s->u.block.count; ++i) {
                msl_emit_stmt(c, s->u.block.stmts[i], is_entry_void);
            }
            c->indent--;
            msl_indent(c);
            x3d_sb_append(&c->sb, "}\n");
            break;

        case X3D_STMT_VAR_DECL: {
            X3dVarId vid = s->u.var_decl.var_id;
            if (vid >= m->var_count) break;
            const X3dIrVar *v = &m->vars[vid];
            msl_indent(c);
            if (!c->var_emitted[vid]) {
                c->var_emitted[vid] = true;
                if (v->is_const) x3d_sb_append(&c->sb, "const ");
                msl_emit_type(c, v->type);
                x3d_sb_append_c(&c->sb, ' ');
                msl_emit_local_name(&c->sb, m, vid);
                if (s->u.var_decl.init) {
                    x3d_sb_append(&c->sb, " = ");
                    msl_emit_expr(c, s->u.var_decl.init);
                } else {
                    x3d_sb_append(&c->sb, " = {}");
                }
            } else if (s->u.var_decl.init) {
                msl_emit_local_name(&c->sb, m, vid);
                x3d_sb_append(&c->sb, " = ");
                msl_emit_expr(c, s->u.var_decl.init);
            }
            x3d_sb_append(&c->sb, ";\n");
            break;
        }

        case X3D_STMT_ASSIGN: {
            const X3dIrExpr *lhs = s->u.assign.lhs;
            const X3dIrExpr *rhs = s->u.assign.rhs;
            /* Multi-component swizzle write onto a packed_*3 buffer field */
            if (lhs && lhs->kind == X3D_EXPR_SWIZZLE && lhs->u.swizzle.len > 1u && lhs->u.swizzle.base) {
                bool bv3p = true;
                MslLayoutMode bm = msl_raw_expr_mode(c, lhs->u.swizzle.base, &bv3p);
                X3dTypeId btid = lhs->u.swizzle.base->type;
                if (bm != MSL_LAY_THREAD && bv3p && btid < m->type_count &&
                    m->types[btid].kind == X3D_TYPE_VEC && m->types[btid].cols == 3u) {
                    static const char swz[4] = {'x', 'y', 'z', 'w'};
                    msl_indent(c);
                    x3d_sb_append(&c->sb, "{ ");
                    msl_emit_type(c, btid);
                    x3d_sb_append(&c->sb, " _swz = ");
                    msl_emit_expr(c, lhs->u.swizzle.base);
                    x3d_sb_append(&c->sb, "; _swz.");
                    for (uint8_t i = 0u; i < lhs->u.swizzle.len && i < 4u; ++i) {
                        x3d_sb_append_c(&c->sb, swz[lhs->u.swizzle.comps[i] & 3u]);
                    }
                    x3d_sb_printf(&c->sb, " %s ", msl_assign_op_str(s->u.assign.op));
                    msl_emit_expr(c, rhs);
                    x3d_sb_append(&c->sb, "; ");
                    msl_emit_raw_lvalue(c, lhs->u.swizzle.base);
                    x3d_sb_append(&c->sb, " = _swz; }\n");
                    break;
                }
            }
            msl_indent(c);
            msl_emit_assign_inline(c, s->u.assign.op, lhs, rhs);
            x3d_sb_append(&c->sb, ";\n");
            break;
        }

        case X3D_STMT_IF:
            msl_indent(c);
            x3d_sb_append(&c->sb, "if (");
            msl_emit_expr(c, s->u.if_s.cond);
            x3d_sb_append(&c->sb, ")\n");
            if (s->u.if_s.then_s && s->u.if_s.then_s->kind == X3D_STMT_BLOCK) {
                msl_emit_stmt(c, s->u.if_s.then_s, is_entry_void);
            } else {
                c->indent++;
                msl_emit_stmt(c, s->u.if_s.then_s, is_entry_void);
                c->indent--;
            }
            if (s->u.if_s.else_s) {
                msl_indent(c);
                x3d_sb_append(&c->sb, "else\n");
                if (s->u.if_s.else_s->kind == X3D_STMT_BLOCK || s->u.if_s.else_s->kind == X3D_STMT_IF) {
                    msl_emit_stmt(c, s->u.if_s.else_s, is_entry_void);
                } else {
                    c->indent++;
                    msl_emit_stmt(c, s->u.if_s.else_s, is_entry_void);
                    c->indent--;
                }
            }
            break;

        case X3D_STMT_FOR: {
            const X3dIrStmt *init = s->u.for_s.init;
            bool wrap_block = (init && init->kind == X3D_STMT_BLOCK);
            if (wrap_block) {
                msl_indent(c);
                x3d_sb_append(&c->sb, "{\n");
                c->indent++;
                msl_emit_stmt(c, init, is_entry_void);
            }
            msl_indent(c);
            x3d_sb_append(&c->sb, "for (");
            if (init && !wrap_block) {
                if (init->kind == X3D_STMT_VAR_DECL && init->u.var_decl.var_id < m->var_count) {
                    X3dVarId vid = init->u.var_decl.var_id;
                    c->var_emitted[vid] = true;
                    msl_emit_type(c, m->vars[vid].type);
                    x3d_sb_append_c(&c->sb, ' ');
                    msl_emit_local_name(&c->sb, m, vid);
                    x3d_sb_append(&c->sb, " = ");
                    if (init->u.var_decl.init) msl_emit_expr(c, init->u.var_decl.init);
                    else x3d_sb_append(&c->sb, "{}");
                } else if (init->kind == X3D_STMT_ASSIGN) {
                    msl_emit_assign_inline(c, init->u.assign.op, init->u.assign.lhs, init->u.assign.rhs);
                } else if (init->kind == X3D_STMT_EXPR) {
                    msl_emit_expr(c, init->u.expr_s.expr);
                }
            }
            x3d_sb_append(&c->sb, "; ");
            if (s->u.for_s.cond) msl_emit_expr(c, s->u.for_s.cond);
            x3d_sb_append(&c->sb, "; ");
            if (s->u.for_s.step) msl_emit_expr(c, s->u.for_s.step);
            x3d_sb_append(&c->sb, ")\n");
            if (s->u.for_s.body && s->u.for_s.body->kind == X3D_STMT_BLOCK) {
                msl_emit_stmt(c, s->u.for_s.body, is_entry_void);
            } else {
                c->indent++;
                msl_emit_stmt(c, s->u.for_s.body, is_entry_void);
                c->indent--;
            }
            if (wrap_block) {
                c->indent--;
                msl_indent(c);
                x3d_sb_append(&c->sb, "}\n");
            }
            break;
        }

        case X3D_STMT_WHILE:
            msl_indent(c);
            x3d_sb_append(&c->sb, "while (");
            msl_emit_expr(c, s->u.loop_s.cond);
            x3d_sb_append(&c->sb, ")\n");
            if (s->u.loop_s.body && s->u.loop_s.body->kind == X3D_STMT_BLOCK) {
                msl_emit_stmt(c, s->u.loop_s.body, is_entry_void);
            } else {
                c->indent++;
                msl_emit_stmt(c, s->u.loop_s.body, is_entry_void);
                c->indent--;
            }
            break;

        case X3D_STMT_DO_WHILE:
            msl_indent(c);
            x3d_sb_append(&c->sb, "do\n");
            if (s->u.loop_s.body && s->u.loop_s.body->kind == X3D_STMT_BLOCK) {
                msl_emit_stmt(c, s->u.loop_s.body, is_entry_void);
            } else {
                c->indent++;
                msl_emit_stmt(c, s->u.loop_s.body, is_entry_void);
                c->indent--;
            }
            msl_indent(c);
            x3d_sb_append(&c->sb, "while (");
            msl_emit_expr(c, s->u.loop_s.cond);
            x3d_sb_append(&c->sb, ");\n");
            break;

        case X3D_STMT_SWITCH: {
            bool is_u32 = (s->u.switch_s.selector && s->u.switch_s.selector->type == m->t_u32);
            msl_indent(c);
            x3d_sb_append(&c->sb, "switch (");
            msl_emit_expr(c, s->u.switch_s.selector);
            x3d_sb_append(&c->sb, ") {\n");
            c->indent++;
            for (uint32_t i = 0u; i < s->u.switch_s.case_count; ++i) {
                const X3dIrSwitchCase *sc = &s->u.switch_s.cases[i];
                msl_indent(c);
                if (sc->is_default) {
                    x3d_sb_append(&c->sb, "default:\n");
                } else if (is_u32) {
                    x3d_sb_printf(&c->sb, "case %uu:\n", (unsigned)(uint32_t)sc->value);
                } else {
                    x3d_sb_printf(&c->sb, "case %d:\n", (int)sc->value);
                }
                if (sc->body && sc->body->kind == X3D_STMT_BLOCK && sc->body->u.block.count > 0u) {
                    msl_emit_stmt(c, sc->body, is_entry_void);
                }
            }
            c->indent--;
            msl_indent(c);
            x3d_sb_append(&c->sb, "}\n");
            break;
        }

        case X3D_STMT_BREAK:
            msl_indent(c);
            x3d_sb_append(&c->sb, "break;\n");
            break;
        case X3D_STMT_CONTINUE:
            msl_indent(c);
            x3d_sb_append(&c->sb, "continue;\n");
            break;
        case X3D_STMT_DISCARD:
            msl_indent(c);
            x3d_sb_append(&c->sb, "discard_fragment();\n");
            break;
        case X3D_STMT_RETURN:
            msl_indent(c);
            if (s->u.ret.value && !is_entry_void) {
                x3d_sb_append(&c->sb, "return ");
                msl_emit_expr(c, s->u.ret.value);
                x3d_sb_append(&c->sb, ";\n");
            } else {
                x3d_sb_append(&c->sb, "return;\n");
            }
            break;
        case X3D_STMT_EXPR: {
            const X3dIrExpr *ex = s->u.expr_s.expr;
            if (!ex) break;
            /* Stage temporary copies if a helper call passes a swizzle or device field to `out`/`inout` */
            if (ex->kind == X3D_EXPR_CALL_FUNC && ex->u.call_func.func_id < m->func_count) {
                const X3dIrFunc *fn = &m->funcs[ex->u.call_func.func_id];
                bool needs_staging = false;
                for (uint32_t i = 0u; i < ex->u.call_func.arg_count && i < fn->param_count; ++i) {
                    if (fn->params[i].dir != X3D_PARAM_IN && ex->u.call_func.args[i]) {
                        const X3dIrExpr *a = ex->u.call_func.args[i];
                        if (a->kind == X3D_EXPR_SWIZZLE || msl_raw_expr_mode(c, a, NULL) != MSL_LAY_THREAD) {
                            needs_staging = true;
                            break;
                        }
                    }
                }
                if (needs_staging) {
                    msl_indent(c);
                    x3d_sb_append(&c->sb, "{\n");
                    c->indent++;
                    for (uint32_t i = 0u; i < ex->u.call_func.arg_count && i < fn->param_count; ++i) {
                        const X3dIrExpr *a = ex->u.call_func.args[i];
                        if (fn->params[i].dir != X3D_PARAM_IN && a &&
                            (a->kind == X3D_EXPR_SWIZZLE || msl_raw_expr_mode(c, a, NULL) != MSL_LAY_THREAD)) {
                            msl_indent(c);
                            msl_emit_type(c, a->type);
                            x3d_sb_printf(&c->sb, " _out_tmp%u = ", i);
                            if (fn->params[i].dir == X3D_PARAM_INOUT) msl_emit_expr(c, a);
                            else x3d_sb_append(&c->sb, "{}");
                            x3d_sb_append(&c->sb, ";\n");
                        }
                    }
                    msl_indent(c);
                    x3d_sb_printf(&c->sb, "_x3d_fn%u(", ex->u.call_func.func_id);
                    bool any_arg = false;
                    for (uint32_t i = 0u; i < ex->u.call_func.arg_count; ++i) {
                        const X3dIrExpr *a = ex->u.call_func.args[i];
                        X3dParamDir dir = (i < fn->param_count) ? fn->params[i].dir : X3D_PARAM_IN;
                        X3dTypeId pt = (i < fn->param_count && fn->params[i].var_id < m->var_count)
                                           ? m->vars[fn->params[i].var_id].type : (a ? a->type : m->t_f32);
                        X3dIrTypeKind pk = (pt < m->type_count) ? m->types[pt].kind : X3D_TYPE_F32;
                        if (any_arg) x3d_sb_append(&c->sb, ", ");
                        any_arg = true;
                        if (pk == X3D_TYPE_COMBINED_SAMPLER) {
                            msl_emit_tex_handle(c, a); x3d_sb_append(&c->sb, ", "); msl_emit_smp_handle(c, a);
                        } else if (pk == X3D_TYPE_TEXTURE) {
                            msl_emit_tex_handle(c, a);
                        } else if (pk == X3D_TYPE_SAMPLER) {
                            msl_emit_smp_handle(c, a);
                        } else if (dir != X3D_PARAM_IN && a &&
                                   (a->kind == X3D_EXPR_SWIZZLE || msl_raw_expr_mode(c, a, NULL) != MSL_LAY_THREAD)) {
                            x3d_sb_printf(&c->sb, "_out_tmp%u", i);
                        } else if (dir != X3D_PARAM_IN) {
                            msl_emit_raw_lvalue(c, a);
                        } else {
                            msl_emit_expr(c, a);
                        }
                    }
                    if (any_arg) x3d_sb_append(&c->sb, ", ");
                    x3d_sb_append(&c->sb, "_ctx);\n");
                    for (uint32_t i = 0u; i < ex->u.call_func.arg_count && i < fn->param_count; ++i) {
                        const X3dIrExpr *a = ex->u.call_func.args[i];
                        if (fn->params[i].dir != X3D_PARAM_IN && a &&
                            (a->kind == X3D_EXPR_SWIZZLE || msl_raw_expr_mode(c, a, NULL) != MSL_LAY_THREAD)) {
                            msl_indent(c);
                            msl_emit_raw_lvalue(c, a);
                            x3d_sb_printf(&c->sb, " = _out_tmp%u;\n", i);
                        }
                    }
                    c->indent--;
                    msl_indent(c);
                    x3d_sb_append(&c->sb, "}\n");
                    break;
                }
            }
            msl_indent(c);
            msl_emit_expr(c, ex);
            x3d_sb_append(&c->sb, ";\n");
            break;
        }
    }
}

static void msl_emit_func_sig(MslCtx *c, X3dFuncId fid, const X3dIrFunc *fn, bool is_entry_impl)
{
    const X3dIrModule *m = c->m;
    x3d_sb_append(&c->sb, "static inline ");
    msl_emit_type(c, fn->return_type);
    if (is_entry_impl) {
        x3d_sb_append(&c->sb, " _x3d_entry_impl(");
    } else {
        x3d_sb_printf(&c->sb, " _x3d_fn%u(", fid);
    }

    bool any_p = false;
    for (uint32_t i = 0u; i < fn->param_count; ++i) {
        X3dVarId pid = fn->params[i].var_id;
        if (pid >= m->var_count) continue;
        const X3dIrVar *pv = &m->vars[pid];
        const X3dIrType *pt = (pv->type < m->type_count) ? &m->types[pv->type] : NULL;
        if (!pt) continue;

        if (any_p) x3d_sb_append(&c->sb, ", ");
        any_p = true;
        if (pt->kind == X3D_TYPE_COMBINED_SAMPLER) {
            msl_emit_tex_type(c, pt, pv->read_only);
            x3d_sb_printf(&c->sb, " _v%u_tex, sampler _v%u_smp", pid, pid);
        } else if (pt->kind == X3D_TYPE_TEXTURE) {
            msl_emit_tex_type(c, pt, pv->read_only);
            x3d_sb_printf(&c->sb, " _v%u_tex", pid);
        } else if (pt->kind == X3D_TYPE_SAMPLER) {
            x3d_sb_printf(&c->sb, "sampler _v%u_smp", pid);
        } else {
            if (fn->params[i].dir != X3D_PARAM_IN) {
                x3d_sb_append(&c->sb, "thread ");
                msl_emit_type(c, pv->type);
                x3d_sb_append(&c->sb, " &");
            } else {
                msl_emit_type(c, pv->type);
                x3d_sb_append_c(&c->sb, ' ');
            }
            msl_emit_local_name(&c->sb, m, pid);
        }
    }
    if (any_p) x3d_sb_append(&c->sb, ", ");
    x3d_sb_append(&c->sb, "thread X3dCtx &_ctx)");
}

static void msl_emit_func_def(MslCtx *c, X3dFuncId fid, const X3dIrFunc *fn, bool is_entry_impl)
{
    const X3dIrModule *m = c->m;
    msl_emit_func_sig(c, fid, fn, is_entry_impl);
    x3d_sb_append(&c->sb, "\n{\n");
    c->indent = 1u;

    for (uint32_t i = 0u; i < fn->param_count; ++i) {
        if (fn->params[i].var_id < m->var_count) {
            c->var_emitted[fn->params[i].var_id] = true;
        }
    }
    for (uint32_t i = 0u; i < fn->local_count; ++i) {
        X3dVarId lid = fn->locals[i];
        if (lid < m->var_count && !c->var_has_decl[lid] && !c->var_emitted[lid]) {
            c->var_emitted[lid] = true;
            const X3dIrVar *lv = &m->vars[lid];
            msl_indent(c);
            msl_emit_type(c, lv->type);
            x3d_sb_append_c(&c->sb, ' ');
            msl_emit_local_name(&c->sb, m, lid);
            if (lv->init_expr) {
                x3d_sb_append(&c->sb, " = ");
                msl_emit_expr(c, lv->init_expr);
            } else {
                x3d_sb_append(&c->sb, " = {}");
            }
            x3d_sb_append(&c->sb, ";\n");
        }
    }

    bool entry_void = is_entry_impl && (fn->return_type == m->t_void);
    if (fn->body && fn->body->kind == X3D_STMT_BLOCK) {
        for (uint32_t i = 0u; i < fn->body->u.block.count; ++i) {
            msl_emit_stmt(c, fn->body->u.block.stmts[i], entry_void);
        }
    } else if (fn->body) {
        msl_emit_stmt(c, fn->body, entry_void);
    }

    c->indent = 0u;
    x3d_sb_append(&c->sb, "}\n");
}

static void msl_emit_unpack_stage_var(MslCtx *c, X3dVarId gid, const X3dIrVar *v)
{
    const X3dIrModule *m = c->m;
    if (v->type >= m->type_count) return;
    const X3dIrType *ty = &m->types[v->type];
    uint8_t bcols = 0u;

    if (ty->kind == X3D_TYPE_MAT) {
        x3d_sb_printf(&c->sb, "    _ctx._g%u = ", gid);
        msl_emit_type(c, v->type);
        x3d_sb_append_c(&c->sb, '(');
        for (uint8_t col = 0u; col < ty->cols; ++col) {
            if (col > 0u) x3d_sb_append(&c->sb, ", ");
            x3d_sb_printf(&c->sb, "_in._io%u_c%u", gid, (unsigned)col);
        }
        x3d_sb_append(&c->sb, ");\n");
        return;
    }
    if (ty->kind == X3D_TYPE_ARRAY) {
        uint32_t len = ty->array_len ? ty->array_len : 1u;
        const X3dIrType *et = (ty->elem_type < m->type_count) ? &m->types[ty->elem_type] : NULL;
        bool eb = msl_type_is_bool_or_bvec(m, ty->elem_type, &bcols);
        for (uint32_t idx = 0u; idx < len; ++idx) {
            if (et && et->kind == X3D_TYPE_MAT) {
                x3d_sb_printf(&c->sb, "    _ctx._g%u[%uu] = ", gid, idx);
                msl_emit_type(c, ty->elem_type);
                x3d_sb_append_c(&c->sb, '(');
                for (uint8_t col = 0u; col < et->cols; ++col) {
                    if (col > 0u) x3d_sb_append(&c->sb, ", ");
                    x3d_sb_printf(&c->sb, "_in._io%u_a%u_c%u", gid, idx, (unsigned)col);
                }
                x3d_sb_append(&c->sb, ");\n");
            } else if (eb) {
                if (bcols == 1u) x3d_sb_printf(&c->sb, "    _ctx._g%u[%uu] = (_in._io%u_a%u != 0u);\n", gid, idx, gid, idx);
                else x3d_sb_printf(&c->sb, "    _ctx._g%u[%uu] = (_in._io%u_a%u != uint%u(0u));\n", gid, idx, gid, idx, (unsigned)bcols);
            } else {
                x3d_sb_printf(&c->sb, "    _ctx._g%u[%uu] = _in._io%u_a%u;\n", gid, idx, gid, idx);
            }
        }
        return;
    }
    if (msl_type_is_bool_or_bvec(m, v->type, &bcols)) {
        if (bcols == 1u) x3d_sb_printf(&c->sb, "    _ctx._g%u = (_in._io%u != 0u);\n", gid, gid);
        else x3d_sb_printf(&c->sb, "    _ctx._g%u = (_in._io%u != uint%u(0u));\n", gid, gid, (unsigned)bcols);
        return;
    }
    x3d_sb_printf(&c->sb, "    _ctx._g%u = _in._io%u;\n", gid, gid);
}

static void msl_emit_pack_stage_var(MslCtx *c, X3dVarId gid, const X3dIrVar *v)
{
    const X3dIrModule *m = c->m;
    if (v->type >= m->type_count) return;
    const X3dIrType *ty = &m->types[v->type];
    uint8_t bcols = 0u;

    if (ty->kind == X3D_TYPE_MAT) {
        for (uint8_t col = 0u; col < ty->cols; ++col) {
            x3d_sb_printf(&c->sb, "    _out._io%u_c%u = _ctx._g%u[%u];\n", gid, (unsigned)col, gid, (unsigned)col);
        }
        return;
    }
    if (ty->kind == X3D_TYPE_ARRAY) {
        uint32_t len = ty->array_len ? ty->array_len : 1u;
        const X3dIrType *et = (ty->elem_type < m->type_count) ? &m->types[ty->elem_type] : NULL;
        bool eb = msl_type_is_bool_or_bvec(m, ty->elem_type, &bcols);
        for (uint32_t idx = 0u; idx < len; ++idx) {
            if (et && et->kind == X3D_TYPE_MAT) {
                for (uint8_t col = 0u; col < et->cols; ++col) {
                    x3d_sb_printf(&c->sb, "    _out._io%u_a%u_c%u = _ctx._g%u[%uu][%u];\n",
                                  gid, idx, (unsigned)col, gid, idx, (unsigned)col);
                }
            } else if (eb) {
                if (bcols == 1u) x3d_sb_printf(&c->sb, "    _out._io%u_a%u = uint(_ctx._g%u[%uu]);\n", gid, idx, gid, idx);
                else x3d_sb_printf(&c->sb, "    _out._io%u_a%u = uint%u(_ctx._g%u[%uu]);\n", gid, idx, (unsigned)bcols, gid, idx);
            } else {
                x3d_sb_printf(&c->sb, "    _out._io%u_a%u = _ctx._g%u[%uu];\n", gid, idx, gid, idx);
            }
        }
        return;
    }
    if (msl_type_is_bool_or_bvec(m, v->type, &bcols)) {
        if (bcols == 1u) x3d_sb_printf(&c->sb, "    _out._io%u = uint(_ctx._g%u);\n", gid, gid);
        else x3d_sb_printf(&c->sb, "    _out._io%u = uint%u(_ctx._g%u);\n", gid, (unsigned)bcols, gid);
        return;
    }
    x3d_sb_printf(&c->sb, "    _out._io%u = _ctx._g%u;\n", gid, gid);
}

static uint32_t msl_xfb_word_count(const X3dIrModule *m, X3dTypeId tid)
{
    if (tid >= m->type_count) return 0u;
    const X3dIrType *ty = &m->types[tid];
    switch (ty->kind) {
        case X3D_TYPE_BOOL: case X3D_TYPE_I32: case X3D_TYPE_U32:
        case X3D_TYPE_F32:  case X3D_TYPE_F16:
            return 1u;
        case X3D_TYPE_VEC:
            return ty->cols;
        case X3D_TYPE_MAT:
            return (uint32_t)ty->cols * ty->rows;
        case X3D_TYPE_ARRAY:
            return (ty->array_len ? ty->array_len : 1u) * msl_xfb_word_count(m, ty->elem_type);
        default:
            return 0u;
    }
}

static void msl_emit_xfb_store_expr(MslCtx *c, const char *src_expr, X3dTypeId tid, uint32_t *io_word_off)
{
    const X3dIrModule *m = c->m;
    if (tid >= m->type_count) return;
    const X3dIrType *ty = &m->types[tid];
    static const char swz[4] = {'x', 'y', 'z', 'w'};

    if (ty->kind == X3D_TYPE_ARRAY) {
        uint32_t len = ty->array_len ? ty->array_len : 1u;
        for (uint32_t i = 0u; i < len; ++i) {
            char sub[128];
            snprintf(sub, sizeof(sub), "%s[%uu]", src_expr, i);
            msl_emit_xfb_store_expr(c, sub, ty->elem_type, io_word_off);
        }
        return;
    }
    if (ty->kind == X3D_TYPE_MAT) {
        for (uint8_t col = 0u; col < ty->cols; ++col) {
            char sub[128];
            snprintf(sub, sizeof(sub), "%s[%u]", src_expr, (unsigned)col);
            X3dTypeId cvt = m->t_f32;
            for (uint32_t t = 0u; t < m->type_count; ++t) {
                if (m->types[t].kind == X3D_TYPE_VEC && m->types[t].elem_type == m->t_f32 &&
                    m->types[t].cols == ty->rows) { cvt = t; break; }
            }
            if (cvt != m->t_f32) {
                msl_emit_xfb_store_expr(c, sub, cvt, io_word_off);
            } else {
                for (uint8_t r = 0u; r < ty->rows; ++r) {
                    x3d_sb_printf(&c->sb, "        _x3d_xfb[_xfb_base + %uu] = as_type<uint>(float(%s.%c));\n",
                                  (*io_word_off)++, sub, swz[r & 3u]);
                }
            }
        }
        return;
    }
    if (ty->kind == X3D_TYPE_VEC) {
        X3dIrTypeKind ek = (ty->elem_type < m->type_count) ? m->types[ty->elem_type].kind : X3D_TYPE_F32;
        for (uint8_t k = 0u; k < ty->cols; ++k) {
            if (ek == X3D_TYPE_BOOL || ek == X3D_TYPE_U32) {
                x3d_sb_printf(&c->sb, "        _x3d_xfb[_xfb_base + %uu] = uint(%s.%c);\n",
                              (*io_word_off)++, src_expr, swz[k & 3u]);
            } else if (ek == X3D_TYPE_I32) {
                x3d_sb_printf(&c->sb, "        _x3d_xfb[_xfb_base + %uu] = as_type<uint>(int(%s.%c));\n",
                              (*io_word_off)++, src_expr, swz[k & 3u]);
            } else {
                x3d_sb_printf(&c->sb, "        _x3d_xfb[_xfb_base + %uu] = as_type<uint>(float(%s.%c));\n",
                              (*io_word_off)++, src_expr, swz[k & 3u]);
            }
        }
        return;
    }
    if (ty->kind == X3D_TYPE_BOOL || ty->kind == X3D_TYPE_U32) {
        x3d_sb_printf(&c->sb, "        _x3d_xfb[_xfb_base + %uu] = uint(%s);\n", (*io_word_off)++, src_expr);
    } else if (ty->kind == X3D_TYPE_I32) {
        x3d_sb_printf(&c->sb, "        _x3d_xfb[_xfb_base + %uu] = as_type<uint>(int(%s));\n", (*io_word_off)++, src_expr);
    } else {
        x3d_sb_printf(&c->sb, "        _x3d_xfb[_xfb_base + %uu] = as_type<uint>(float(%s));\n", (*io_word_off)++, src_expr);
    }
}

static X3dVarId msl_find_xfb_varying(const X3dIrModule *m, const char *name)
{
    if (!name || !name[0]) return X3D_INVALID_ID;
    for (uint32_t i = 0u; i < m->global_count; ++i) {
        X3dVarId gid = m->globals[i];
        const X3dIrVar *v = &m->vars[gid];
        if (v->storage != X3D_STORAGE_STAGE_OUT) continue;
        if (v->name && strcmp(v->name, name) == 0) return gid;
        if (strcmp(name, "gl_Position") == 0 && v->builtin == X3D_BUILTIN_POSITION) return gid;
        if (strcmp(name, "gl_PointSize") == 0 && v->builtin == X3D_BUILTIN_POINT_SIZE) return gid;
    }
    return X3D_INVALID_ID;
}

X3dStatus x3d_emit_msl(const X3dIrModule *m, const X3dCompileOptions *opts,
                       const X3dShaderReflection *refl, const X3dAllocator *out_alloc,
                       X3dCompileResult *out_res)
{
    if (!m || !opts || !refl || !out_res) return X3D_ERR_INVALID_ARG;
    if (m->entry_func >= m->func_count) return X3D_ERR_COMPILE;

    X3dAllocator al = (out_alloc && out_alloc->alloc) ? *out_alloc : x3d_default_allocator();
    X3dArena scratch;
    x3d_arena_init(&scratch, &al, 8192u);

    MslCtx c;
    memset(&c, 0, sizeof(c));
    c.m = m;
    c.opts = opts;
    c.refl = refl;
    x3d_sb_init(&c.sb, &al);

    c.type_state   = (uint8_t *)x3d_arena_alloc(&scratch, m->type_count ? m->type_count : 1u, 1u);
    c.type_is_s140 = (bool *)x3d_arena_alloc(&scratch, (m->type_count ? m->type_count : 1u) * sizeof(bool), 1u);
    c.var_has_decl = (bool *)x3d_arena_alloc(&scratch, (m->var_count ? m->var_count : 1u) * sizeof(bool), 1u);
    c.var_emitted  = (bool *)x3d_arena_alloc(&scratch, (m->var_count ? m->var_count : 1u) * sizeof(bool), 1u);
    if (!c.type_state || !c.type_is_s140 || !c.var_has_decl || !c.var_emitted) {
        x3d_sb_free(&c.sb);
        x3d_arena_destroy(&scratch);
        return X3D_ERR_NOMEM;
    }

    const char *ename = (opts->stage == X3D_STAGE_VERTEX) ? "x3d_vs_main" :
                        ((opts->stage == X3D_STAGE_FRAGMENT) ? "x3d_fs_main" : "x3d_cs_main");
    memcpy(out_res->entry_name, ename, strlen(ename) + 1u);

    bool has_fs_in = false;
    bool has_fs_out = false;
    for (uint32_t i = 0u; i < m->global_count; ++i) {
        X3dVarId gid = m->globals[i];
        if (gid >= m->var_count) continue;
        const X3dIrVar *v = &m->vars[gid];
        if (v->init_expr) msl_scan_expr(&c, v->init_expr);
        if ((v->storage == X3D_STORAGE_UNIFORM_CONSTANT && !msl_unwrapped_is_opaque(m, v->type)) ||
            v->storage == X3D_STORAGE_UNIFORM) {
            msl_mark_s140_type(&c, v->type);
        }
        if (v->storage == X3D_STORAGE_STAGE_IN) {
            if (v->builtin == X3D_BUILTIN_NONE && v->location >= 0) {
                if (opts->stage == X3D_STAGE_VERTEX) c.has_vs_stage_in = true;
                if (opts->stage == X3D_STAGE_FRAGMENT) has_fs_in = true;
            }
            if (v->builtin == X3D_BUILTIN_VERTEX_INDEX) c.has_vid = true;
            if (v->builtin == X3D_BUILTIN_INSTANCE_INDEX) c.has_iid = true;
            if (v->builtin == X3D_BUILTIN_FRAG_COORD) c.has_frag_coord = true;
            if (v->builtin == X3D_BUILTIN_FRONT_FACING) c.has_front_facing = true;
            if (v->builtin == X3D_BUILTIN_POINT_COORD) c.has_point_coord = true;
            if (v->builtin == X3D_BUILTIN_SAMPLE_INDEX) c.has_sample_id = true;
            if (v->builtin == X3D_BUILTIN_SAMPLE_MASK) c.has_sample_mask_in = true;
            if (v->builtin == X3D_BUILTIN_GLOBAL_INVOCATION_ID) c.has_cs_gid = true;
            if (v->builtin == X3D_BUILTIN_LOCAL_INVOCATION_ID) c.has_cs_lid = true;
            if (v->builtin == X3D_BUILTIN_LOCAL_INVOCATION_INDEX) c.has_cs_lidx = true;
            if (v->builtin == X3D_BUILTIN_WORKGROUP_ID) c.has_cs_wgid = true;
            if (v->builtin == X3D_BUILTIN_NUM_WORKGROUPS) c.has_cs_numwg = true;
        } else if (v->storage == X3D_STORAGE_STAGE_OUT) {
            if (v->builtin == X3D_BUILTIN_NONE && v->location >= 0 && opts->stage == X3D_STAGE_FRAGMENT) {
                has_fs_out = true;
            }
            if (v->builtin == X3D_BUILTIN_POINT_SIZE) c.has_point_size = true;
            if (v->builtin == X3D_BUILTIN_FRAG_DEPTH) { c.has_frag_depth = true; has_fs_out = true; }
            if (v->builtin == X3D_BUILTIN_SAMPLE_MASK) { c.has_sample_mask_out = true; has_fs_out = true; }
        }
    }
    if (opts->stage == X3D_STAGE_VERTEX && opts->xfb_varying_count > 0u && opts->xfb_varyings) {
        c.has_xfb = true;
    }
    for (uint32_t fi = 0u; fi < m->func_count; ++fi) {
        msl_scan_stmt(&c, m->funcs[fi].body);
    }

    x3d_sb_append(&c.sb, "#include <metal_stdlib>\nusing namespace metal;\n\n");
    msl_emit_preamble_helpers(&c);

    for (uint32_t ti = 0u; ti < m->type_count; ++ti) {
        if (m->types[ti].kind == X3D_TYPE_STRUCT) {
            msl_emit_struct_def(&c, ti);
        }
    }
    msl_emit_default_uniform_struct(&c);
    msl_emit_stage_io_and_ctx_structs(&c);
    x3d_sb_append_c(&c.sb, '\n');

    /* Forward declarations for non-entry helper functions */
    for (uint32_t fi = 0u; fi < m->func_count; ++fi) {
        if (fi == m->entry_func) continue;
        msl_emit_func_sig(&c, fi, &m->funcs[fi], false);
        x3d_sb_append(&c.sb, ";\n");
    }
    /* Helper function definitions + `_x3d_entry_impl` */
    for (uint32_t fi = 0u; fi < m->func_count; ++fi) {
        if (fi == m->entry_func) continue;
        msl_emit_func_def(&c, fi, &m->funcs[fi], false);
    }
    const X3dIrFunc *ef = &m->funcs[m->entry_func];
    msl_emit_func_def(&c, m->entry_func, ef, true);
    x3d_sb_append_c(&c.sb, '\n');

    /* Emit stage entry point signature */
    if (opts->stage == X3D_STAGE_VERTEX) {
        x3d_sb_append(&c.sb, "vertex X3dVsOut x3d_vs_main(");
    } else if (opts->stage == X3D_STAGE_FRAGMENT) {
        x3d_sb_printf(&c.sb, "fragment %s x3d_fs_main(", has_fs_out ? "X3dFsOut" : "void");
    } else {
        x3d_sb_append(&c.sb, "kernel void x3d_cs_main(");
    }

    bool any_ep = false;
#define EP_SEP() do { if (any_ep) x3d_sb_append(&c.sb, ",\n    "); else { x3d_sb_append(&c.sb, "\n    "); any_ep = true; } } while (0)

    if (opts->stage == X3D_STAGE_VERTEX) {
        if (c.has_vs_stage_in) { EP_SEP(); x3d_sb_append(&c.sb, "X3dVsIn _in [[stage_in]]"); }
        if (c.has_vid || c.has_xfb) { EP_SEP(); x3d_sb_append(&c.sb, "uint _x3d_vid [[vertex_id]]"); }
        if (c.has_xfb) { EP_SEP(); x3d_sb_append(&c.sb, "uint _x3d_bvid [[base_vertex]]"); }
        if (c.has_iid) { EP_SEP(); x3d_sb_append(&c.sb, "uint _x3d_iid [[instance_id]]"); }
    } else if (opts->stage == X3D_STAGE_FRAGMENT) {
        if (has_fs_in) { EP_SEP(); x3d_sb_append(&c.sb, "X3dFsIn _in [[stage_in]]"); }
        if (c.has_frag_coord) { EP_SEP(); x3d_sb_append(&c.sb, "float4 _x3d_fpos [[position]]"); }
        if (c.has_front_facing) { EP_SEP(); x3d_sb_append(&c.sb, "bool _x3d_ff [[front_facing]]"); }
        if (c.has_point_coord) { EP_SEP(); x3d_sb_append(&c.sb, "float2 _x3d_ptc [[point_coord]]"); }
        if (c.has_sample_id) { EP_SEP(); x3d_sb_append(&c.sb, "uint _x3d_sid [[sample_id]]"); }
        if (c.has_sample_mask_in) { EP_SEP(); x3d_sb_append(&c.sb, "uint _x3d_smask_in [[sample_mask]]"); }
    } else {
        if (c.has_cs_gid) { EP_SEP(); x3d_sb_append(&c.sb, "uint3 _x3d_gid [[thread_position_in_grid]]"); }
        if (c.has_cs_lid) { EP_SEP(); x3d_sb_append(&c.sb, "uint3 _x3d_lid [[thread_position_in_threadgroup]]"); }
        if (c.has_cs_lidx) { EP_SEP(); x3d_sb_append(&c.sb, "uint _x3d_lidx [[thread_index_in_threadgroup]]"); }
        if (c.has_cs_wgid) { EP_SEP(); x3d_sb_append(&c.sb, "uint3 _x3d_wgid [[threadgroup_position_in_grid]]"); }
        if (c.has_cs_numwg) { EP_SEP(); x3d_sb_append(&c.sb, "uint3 _x3d_numwg [[threadgroups_per_grid]]"); }
    }

    if (refl->default_uniform_bytes > 0u) {
        EP_SEP();
        x3d_sb_printf(&c.sb, "constant X3dDefaultUniforms &_u [[buffer(%u)]]", opts->default_ubo_msl_slot);
    }
    for (uint32_t i = 0u; i < m->global_count; ++i) {
        X3dVarId gid = m->globals[i];
        const X3dIrVar *v = &m->vars[gid];
        const X3dIrType *ty = (v->type < m->type_count) ? &m->types[v->type] : NULL;
        if (!ty) continue;

        if (v->storage == X3D_STORAGE_UNIFORM) {
            uint32_t bslot = 1u + v->group * 8u + v->binding;
            EP_SEP();
            x3d_sb_append(&c.sb, "constant ");
            if (ty->kind == X3D_TYPE_STRUCT) msl_emit_type(&c, v->type);
            else msl_emit_buf_field_type(&c, v->type, MSL_LAY_STD140);
            x3d_sb_printf(&c.sb, " &_b%u [[buffer(%u)]]", gid, bslot);
        } else if (v->storage == X3D_STORAGE_STORAGE) {
            uint32_t bslot = 1u + v->group * 8u + v->binding;
            EP_SEP();
            x3d_sb_printf(&c.sb, "%s ", v->read_only ? "const device" : "device");
            if (ty->kind == X3D_TYPE_STRUCT) msl_emit_type(&c, v->type);
            else msl_emit_buf_field_type(&c, v->type, MSL_LAY_STD430);
            if (ty->kind == X3D_TYPE_RUNTIME_ARRAY) {
                x3d_sb_printf(&c.sb, " *_b%u [[buffer(%u)]]", gid, bslot);
            } else {
                x3d_sb_printf(&c.sb, " &_b%u [[buffer(%u)]]", gid, bslot);
            }
        } else if (v->storage == X3D_STORAGE_UNIFORM_CONSTANT && msl_unwrapped_is_opaque(m, v->type)) {
            uint32_t arr_len = 0u;
            const X3dIrType *leaf = ty;
            if (ty->kind == X3D_TYPE_ARRAY) {
                arr_len = ty->array_len ? ty->array_len : 1u;
                leaf = (ty->elem_type < m->type_count) ? &m->types[ty->elem_type] : ty;
            }
            if ((leaf->kind == X3D_TYPE_COMBINED_SAMPLER || leaf->kind == X3D_TYPE_TEXTURE) && v->texture_slot >= 0) {
                EP_SEP();
                if (arr_len > 0u) x3d_sb_append(&c.sb, "array<");
                msl_emit_tex_type(&c, leaf, v->read_only);
                if (arr_len > 0u) x3d_sb_printf(&c.sb, ", %uu>", arr_len);
                x3d_sb_printf(&c.sb, " _tex%u [[texture(%d)]]", gid, v->texture_slot);
            }
            if ((leaf->kind == X3D_TYPE_COMBINED_SAMPLER || leaf->kind == X3D_TYPE_SAMPLER) && v->sampler_slot >= 0) {
                EP_SEP();
                if (arr_len > 0u) x3d_sb_printf(&c.sb, "array<sampler, %uu> _smp%u [[sampler(%d)]]", arr_len, gid, v->sampler_slot);
                else x3d_sb_printf(&c.sb, "sampler _smp%u [[sampler(%d)]]", gid, v->sampler_slot);
            }
        }
    }
    if (c.has_xfb) {
        EP_SEP();
        x3d_sb_printf(&c.sb, "device uint *_x3d_xfb [[buffer(%u)]]",
                      opts->xfb_buffer_msl_slot ? opts->xfb_buffer_msl_slot : 28u);
    }
#undef EP_SEP
    x3d_sb_append(&c.sb, ")\n{\n");

    /* Threadgroup shared memory & X3dCtx binding */
    for (uint32_t i = 0u; i < m->global_count; ++i) {
        X3dVarId gid = m->globals[i];
        const X3dIrVar *v = &m->vars[gid];
        if (v->storage == X3D_STORAGE_WORKGROUP) {
            x3d_sb_append(&c.sb, "    threadgroup ");
            msl_emit_type(&c, v->type);
            x3d_sb_printf(&c.sb, " _wg%u;\n", gid);
        }
    }
    x3d_sb_append(&c.sb, "    X3dCtx _ctx = {};\n");
    if (refl->default_uniform_bytes > 0u) {
        x3d_sb_append(&c.sb, "    _ctx._u = &_u;\n");
    }
    for (uint32_t i = 0u; i < m->global_count; ++i) {
        X3dVarId gid = m->globals[i];
        const X3dIrVar *v = &m->vars[gid];
        const X3dIrType *ty = (v->type < m->type_count) ? &m->types[v->type] : NULL;
        if (!ty) continue;

        if (v->storage == X3D_STORAGE_WORKGROUP) {
            x3d_sb_printf(&c.sb, "    _ctx._w%u = &_wg%u;\n", gid, gid);
        } else if (v->storage == X3D_STORAGE_UNIFORM) {
            x3d_sb_printf(&c.sb, "    _ctx._b%u = &_b%u;\n", gid, gid);
        } else if (v->storage == X3D_STORAGE_STORAGE) {
            if (ty->kind == X3D_TYPE_RUNTIME_ARRAY) x3d_sb_printf(&c.sb, "    _ctx._b%u = _b%u;\n", gid, gid);
            else x3d_sb_printf(&c.sb, "    _ctx._b%u = &_b%u;\n", gid, gid);
        } else if (v->storage == X3D_STORAGE_UNIFORM_CONSTANT && msl_unwrapped_is_opaque(m, v->type)) {
            const X3dIrType *leaf = (ty->kind == X3D_TYPE_ARRAY && ty->elem_type < m->type_count)
                                        ? &m->types[ty->elem_type] : ty;
            if ((leaf->kind == X3D_TYPE_COMBINED_SAMPLER || leaf->kind == X3D_TYPE_TEXTURE) && v->texture_slot >= 0) {
                x3d_sb_printf(&c.sb, "    _ctx._tex%u = _tex%u;\n", gid, gid);
            }
            if ((leaf->kind == X3D_TYPE_COMBINED_SAMPLER || leaf->kind == X3D_TYPE_SAMPLER) && v->sampler_slot >= 0) {
                x3d_sb_printf(&c.sb, "    _ctx._smp%u = _smp%u;\n", gid, gid);
            }
        } else if (v->storage == X3D_STORAGE_PRIVATE && v->init_expr) {
            x3d_sb_printf(&c.sb, "    _ctx._g%u = ", gid);
            msl_emit_expr(&c, v->init_expr);
            x3d_sb_append(&c.sb, ";\n");
        } else if (v->storage == X3D_STORAGE_STAGE_IN) {
            if (v->builtin == X3D_BUILTIN_NONE && v->location >= 0) {
                msl_emit_unpack_stage_var(&c, gid, v);
            } else if (v->builtin == X3D_BUILTIN_VERTEX_INDEX) {
                x3d_sb_printf(&c.sb, "    _ctx._g%u = ", gid); msl_emit_type(&c, v->type); x3d_sb_append(&c.sb, "(_x3d_vid);\n");
            } else if (v->builtin == X3D_BUILTIN_INSTANCE_INDEX) {
                x3d_sb_printf(&c.sb, "    _ctx._g%u = ", gid); msl_emit_type(&c, v->type); x3d_sb_append(&c.sb, "(_x3d_iid);\n");
            } else if (v->builtin == X3D_BUILTIN_FRAG_COORD) {
                x3d_sb_printf(&c.sb, "    _ctx._g%u = _x3d_fpos;\n", gid);
            } else if (v->builtin == X3D_BUILTIN_FRONT_FACING) {
                x3d_sb_printf(&c.sb, "    _ctx._g%u = _x3d_ff;\n", gid);
            } else if (v->builtin == X3D_BUILTIN_POINT_COORD) {
                x3d_sb_printf(&c.sb, "    _ctx._g%u = _x3d_ptc;\n", gid);
            } else if (v->builtin == X3D_BUILTIN_SAMPLE_INDEX) {
                x3d_sb_printf(&c.sb, "    _ctx._g%u = ", gid); msl_emit_type(&c, v->type); x3d_sb_append(&c.sb, "(_x3d_sid);\n");
            } else if (v->builtin == X3D_BUILTIN_SAMPLE_MASK) {
                x3d_sb_printf(&c.sb, "    _ctx._g%u = ", gid); msl_emit_type(&c, v->type); x3d_sb_append(&c.sb, "(_x3d_smask_in);\n");
            } else if (v->builtin == X3D_BUILTIN_GLOBAL_INVOCATION_ID) {
                x3d_sb_printf(&c.sb, "    _ctx._g%u = ", gid); msl_emit_type(&c, v->type); x3d_sb_append(&c.sb, "(_x3d_gid);\n");
            } else if (v->builtin == X3D_BUILTIN_LOCAL_INVOCATION_ID) {
                x3d_sb_printf(&c.sb, "    _ctx._g%u = ", gid); msl_emit_type(&c, v->type); x3d_sb_append(&c.sb, "(_x3d_lid);\n");
            } else if (v->builtin == X3D_BUILTIN_LOCAL_INVOCATION_INDEX) {
                x3d_sb_printf(&c.sb, "    _ctx._g%u = ", gid); msl_emit_type(&c, v->type); x3d_sb_append(&c.sb, "(_x3d_lidx);\n");
            } else if (v->builtin == X3D_BUILTIN_WORKGROUP_ID) {
                x3d_sb_printf(&c.sb, "    _ctx._g%u = ", gid); msl_emit_type(&c, v->type); x3d_sb_append(&c.sb, "(_x3d_wgid);\n");
            } else if (v->builtin == X3D_BUILTIN_NUM_WORKGROUPS) {
                x3d_sb_printf(&c.sb, "    _ctx._g%u = ", gid); msl_emit_type(&c, v->type); x3d_sb_append(&c.sb, "(_x3d_numwg);\n");
            }
        }
    }

    /* Call `_x3d_entry_impl` */
    x3d_sb_append(&c.sb, "    ");
    if (ef->return_type != m->t_void) {
        msl_emit_type(&c, ef->return_type);
        x3d_sb_append(&c.sb, " _eret = ");
    }
    x3d_sb_append(&c.sb, "_x3d_entry_impl(");
    for (uint32_t p = 0u; p < ef->param_count; ++p) {
        X3dVarId pid = ef->params[p].var_id;
        x3d_sb_printf(&c.sb, "_ctx._g%u, ", pid);
    }
    x3d_sb_append(&c.sb, "_ctx);\n");

    if (opts->stage == X3D_STAGE_VERTEX) {
        if (c.has_xfb) {
            uint32_t total_words = 0u;
            for (uint32_t k = 0u; k < opts->xfb_varying_count; ++k) {
                X3dVarId xgid = msl_find_xfb_varying(m, opts->xfb_varyings[k]);
                if (xgid != X3D_INVALID_ID) total_words += msl_xfb_word_count(m, m->vars[xgid].type);
            }
            if (total_words > 0u) {
                x3d_sb_printf(&c.sb,
                    "    if (_x3d_xfb != nullptr) {\n"
                    "        uint _xfb_v = (_x3d_vid >= _x3d_bvid) ? (_x3d_vid - _x3d_bvid) : _x3d_vid;\n"
                    "        uint _xfb_base = _xfb_v * %uu;\n", total_words);
                uint32_t woff = 0u;
                for (uint32_t k = 0u; k < opts->xfb_varying_count; ++k) {
                    X3dVarId xgid = msl_find_xfb_varying(m, opts->xfb_varyings[k]);
                    if (xgid != X3D_INVALID_ID) {
                        char gbuf[32];
                        snprintf(gbuf, sizeof(gbuf), "_ctx._g%u", xgid);
                        msl_emit_xfb_store_expr(&c, gbuf, m->vars[xgid].type, &woff);
                    }
                }
                x3d_sb_append(&c.sb, "    }\n");
            }
        }
        x3d_sb_append(&c.sb, "    X3dVsOut _out = {};\n");
        if (ef->return_type != m->t_void && m->types[ef->return_type].kind == X3D_TYPE_VEC) {
            x3d_sb_append(&c.sb, "    _out._pos = _eret;\n");
        }
        for (uint32_t i = 0u; i < m->global_count; ++i) {
            X3dVarId gid = m->globals[i];
            const X3dIrVar *v = &m->vars[gid];
            if (v->storage != X3D_STORAGE_STAGE_OUT) continue;
            if (v->builtin == X3D_BUILTIN_POSITION) x3d_sb_printf(&c.sb, "    _out._pos = _ctx._g%u;\n", gid);
            else if (v->builtin == X3D_BUILTIN_POINT_SIZE) x3d_sb_printf(&c.sb, "    _out._ptsz = _ctx._g%u;\n", gid);
            else if (v->location >= 0) msl_emit_pack_stage_var(&c, gid, v);
        }
        if (opts->flip_ndc_y) {
            x3d_sb_append(&c.sb, "    _out._pos.y = -_out._pos.y;\n");
        }
        if (opts->remap_depth_zero_to_one) {
            x3d_sb_append(&c.sb, "    _out._pos.z = 0.5f * (_out._pos.z + _out._pos.w);\n");
        }
        x3d_sb_append(&c.sb, "    return _out;\n");
    } else if (opts->stage == X3D_STAGE_FRAGMENT && has_fs_out) {
        x3d_sb_append(&c.sb, "    X3dFsOut _out = {};\n");
        if (ef->return_type != m->t_void && m->types[ef->return_type].kind == X3D_TYPE_VEC) {
            /* Direct vector return maps to first color attachment */
            for (uint32_t i = 0u; i < m->global_count; ++i) {
                X3dVarId gid = m->globals[i];
                if (m->vars[gid].storage == X3D_STORAGE_STAGE_OUT && m->vars[gid].location == 0) {
                    x3d_sb_printf(&c.sb, "    _ctx._g%u = _eret;\n", gid);
                    break;
                }
            }
        }
        for (uint32_t i = 0u; i < m->global_count; ++i) {
            X3dVarId gid = m->globals[i];
            const X3dIrVar *v = &m->vars[gid];
            if (v->storage != X3D_STORAGE_STAGE_OUT) continue;
            if (v->builtin == X3D_BUILTIN_FRAG_DEPTH) x3d_sb_printf(&c.sb, "    _out._fdepth = _ctx._g%u;\n", gid);
            else if (v->builtin == X3D_BUILTIN_SAMPLE_MASK) x3d_sb_printf(&c.sb, "    _out._smask = uint(_ctx._g%u);\n", gid);
            else if (v->location >= 0) msl_emit_pack_stage_var(&c, gid, v);
        }
        x3d_sb_append(&c.sb, "    return _out;\n");
    } else if (ef->return_type != m->t_void) {
        x3d_sb_append(&c.sb, "    (void)_eret;\n");
    }
    x3d_sb_append(&c.sb, "}\n");

    x3d_arena_destroy(&scratch);
    if (c.sb.oom) {
        x3d_sb_free(&c.sb);
        return X3D_ERR_NOMEM;
    }

    char *exact = (char *)x3d_alloc(&al, c.sb.len + 1u);
    if (!exact) {
        x3d_sb_free(&c.sb);
        return X3D_ERR_NOMEM;
    }
    if (c.sb.len > 0u && c.sb.data) {
        memcpy(exact, c.sb.data, c.sb.len);
    }
    exact[c.sb.len] = '\0';
    out_res->text_code = exact;
    out_res->text_len = c.sb.len;
    x3d_sb_free(&c.sb);
    return X3D_OK;
}
