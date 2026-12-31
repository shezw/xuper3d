/* xuper3d | Shared Typed Structured IR Builder & Type Layout | 2026-12-31
 * @link: https://shezw.com | @author: shezw | @email: hello@shezw.com */
#include "xuper3d/x3d_ir.h"
#include <string.h>

static uint32_t align_up_u32(uint32_t val, uint32_t align)
{
    if (align <= 1u) return val;
    return (val + (align - 1u)) & ~(align - 1u);
}

static uint32_t next_pow2_at_least_8(uint32_t n)
{
    uint32_t cap = 8u;
    while (cap < n) cap *= 2u;
    return cap;
}

static X3dTypeId push_raw_type(X3dIrModule *m, const X3dIrType *t)
{
    if (m->type_count >= m->type_cap) {
        uint32_t ncap = m->type_cap ? m->type_cap * 2u : 64u;
        X3dIrType *nt = (X3dIrType *)x3d_arena_alloc(
            m->arena, (size_t)ncap * sizeof(X3dIrType), _Alignof(X3dIrType));
        if (!nt) return X3D_INVALID_ID;
        if (m->type_count && m->types) {
            memcpy(nt, m->types, (size_t)m->type_count * sizeof(X3dIrType));
        }
        m->types = nt;
        m->type_cap = ncap;
    }
    X3dTypeId id = m->type_count++;
    m->types[id] = *t;
    return id;
}

void x3d_ir_module_init(X3dIrModule *m, X3dArena *arena, const X3dAllocator *diag_alloc,
                        X3dShaderLang lang, X3dShaderStage stage)
{
    if (!m) return;
    memset(m, 0, sizeof(*m));
    m->arena = arena;
    m->source_lang = lang;
    m->stage = stage;
    m->entry_func = X3D_INVALID_ID;
    x3d_sb_init(&m->diagnostics, diag_alloc);

    m->type_cap = 64u;
    m->types = (X3dIrType *)x3d_arena_alloc(arena, (size_t)m->type_cap * sizeof(X3dIrType), _Alignof(X3dIrType));

    m->var_cap = 64u;
    m->vars = (X3dIrVar *)x3d_arena_alloc(arena, (size_t)m->var_cap * sizeof(X3dIrVar), _Alignof(X3dIrVar));

    m->global_cap = 32u;
    m->globals = (X3dVarId *)x3d_arena_alloc(arena, (size_t)m->global_cap * sizeof(X3dVarId), _Alignof(X3dVarId));

    m->func_cap = 16u;
    m->funcs = (X3dIrFunc *)x3d_arena_alloc(arena, (size_t)m->func_cap * sizeof(X3dIrFunc), _Alignof(X3dIrFunc));

    X3dIrType prim;
    memset(&prim, 0, sizeof(prim));
    prim.kind = X3D_TYPE_VOID; m->t_void = push_raw_type(m, &prim);
    prim.kind = X3D_TYPE_BOOL; m->t_bool = push_raw_type(m, &prim);
    prim.kind = X3D_TYPE_I32;  m->t_i32  = push_raw_type(m, &prim);
    prim.kind = X3D_TYPE_U32;  m->t_u32  = push_raw_type(m, &prim);
    prim.kind = X3D_TYPE_F32;  m->t_f32  = push_raw_type(m, &prim);
    prim.kind = X3D_TYPE_F16;  m->t_f16  = push_raw_type(m, &prim);
}

void x3d_ir_module_free_diag(X3dIrModule *m)
{
    if (!m) return;
    x3d_sb_free(&m->diagnostics);
}

static bool type_desc_equals(const X3dIrModule *m, const X3dIrType *ta, const X3dIrType *tb)
{
    if (ta->kind != tb->kind) return false;
    switch (ta->kind) {
        case X3D_TYPE_VOID:
        case X3D_TYPE_BOOL:
        case X3D_TYPE_I32:
        case X3D_TYPE_U32:
        case X3D_TYPE_F32:
        case X3D_TYPE_F16:
            return true;
        case X3D_TYPE_VEC:
            return ta->cols == tb->cols &&
                   x3d_ir_type_equals(m, ta->elem_type, tb->elem_type);
        case X3D_TYPE_MAT:
            return ta->cols == tb->cols &&
                   ta->rows == tb->rows &&
                   x3d_ir_type_equals(m, ta->elem_type, tb->elem_type);
        case X3D_TYPE_ARRAY:
            return ta->array_len == tb->array_len &&
                   ta->byte_stride == tb->byte_stride &&
                   x3d_ir_type_equals(m, ta->elem_type, tb->elem_type);
        case X3D_TYPE_RUNTIME_ARRAY:
            return ta->byte_stride == tb->byte_stride &&
                   x3d_ir_type_equals(m, ta->elem_type, tb->elem_type);
        case X3D_TYPE_ATOMIC:
            return x3d_ir_type_equals(m, ta->elem_type, tb->elem_type);
        case X3D_TYPE_PTR:
            return ta->ptr_storage == tb->ptr_storage &&
                   x3d_ir_type_equals(m, ta->elem_type, tb->elem_type);
        case X3D_TYPE_SAMPLER:
            return ta->is_comparison_sampler == tb->is_comparison_sampler;
        case X3D_TYPE_TEXTURE:
        case X3D_TYPE_COMBINED_SAMPLER:
            return ta->tex_dim == tb->tex_dim &&
                   ta->is_depth_tex == tb->is_depth_tex &&
                   ta->is_multisampled == tb->is_multisampled &&
                   ta->is_storage_tex == tb->is_storage_tex &&
                   ta->is_comparison_sampler == tb->is_comparison_sampler &&
                   x3d_ir_type_equals(m, ta->elem_type, tb->elem_type);
        case X3D_TYPE_STRUCT: {
            if (!ta->struct_name || !tb->struct_name) return false;
            if (strcmp(ta->struct_name, tb->struct_name) != 0) return false;
            if (ta->field_count != tb->field_count) return false;
            for (uint32_t i = 0u; i < ta->field_count; ++i) {
                const X3dIrField *fa = &ta->fields[i];
                const X3dIrField *fb = &tb->fields[i];
                const char *na = fa->name ? fa->name : "";
                const char *nb = fb->name ? fb->name : "";
                if (strcmp(na, nb) != 0) return false;
                if (!x3d_ir_type_equals(m, fa->type, fb->type)) return false;
                if (fa->location != fb->location || fa->builtin != fb->builtin ||
                    fa->interp != fb->interp || fa->is_row_major != fb->is_row_major) {
                    return false;
                }
            }
            return true;
        }
    }
    return false;
}

bool x3d_ir_type_equals(const X3dIrModule *m, X3dTypeId a, X3dTypeId b)
{
    if (a == b) return a != X3D_INVALID_ID && (!m || a < m->type_count);
    if (!m || a >= m->type_count || b >= m->type_count) return false;
    return type_desc_equals(m, &m->types[a], &m->types[b]);
}

X3dTypeId x3d_ir_add_type(X3dIrModule *m, const X3dIrType *t)
{
    if (!m || !t) return X3D_INVALID_ID;
    X3dIrType norm = *t;
    if ((norm.kind == X3D_TYPE_MAT ||
         norm.kind == X3D_TYPE_TEXTURE ||
         norm.kind == X3D_TYPE_COMBINED_SAMPLER) &&
        norm.elem_type == m->t_void) {
        norm.elem_type = m->t_f32;
    }

    for (uint32_t i = 0u; i < m->type_count; ++i) {
        if (type_desc_equals(m, &m->types[i], &norm)) {
            return i;
        }
    }

    if (norm.kind == X3D_TYPE_STRUCT) {
        if (norm.struct_name) {
            norm.struct_name = x3d_arena_strdup(m->arena, norm.struct_name);
        }
        if (norm.field_count > 0u && norm.fields) {
            X3dIrField *nf = (X3dIrField *)x3d_arena_alloc(
                m->arena, (size_t)norm.field_count * sizeof(X3dIrField), _Alignof(X3dIrField));
            if (!nf) return X3D_INVALID_ID;
            uint32_t cur_off = 0u;
            for (uint32_t i = 0u; i < norm.field_count; ++i) {
                nf[i] = norm.fields[i];
                if (nf[i].name) {
                    nf[i].name = x3d_arena_strdup(m->arena, nf[i].name);
                }
                if (nf[i].align == 0u) {
                    uint32_t fa = 4u;
                    uint32_t fsz = x3d_ir_type_std140_size(m, nf[i].type, &fa);
                    if (nf[i].is_row_major && nf[i].type < m->type_count &&
                        m->types[nf[i].type].kind == X3D_TYPE_MAT) {
                        fa = 16u;
                        fsz = (uint32_t)m->types[nf[i].type].rows * 16u;
                    }
                    cur_off = align_up_u32(cur_off, fa);
                    nf[i].offset = cur_off;
                    nf[i].align = fa;
                    cur_off += fsz;
                } else {
                    cur_off = nf[i].offset;
                    uint32_t fa = 4u;
                    uint32_t fsz = x3d_ir_type_std140_size(m, nf[i].type, &fa);
                    cur_off += fsz;
                }
            }
            norm.fields = nf;
        } else {
            norm.fields = NULL;
            norm.field_count = 0u;
        }
    }

    return push_raw_type(m, &norm);
}

X3dTypeId x3d_ir_type_vec(X3dIrModule *m, X3dTypeId scalar_elem, uint8_t cols)
{
    X3dIrType t;
    memset(&t, 0, sizeof(t));
    t.kind = X3D_TYPE_VEC;
    t.elem_type = scalar_elem;
    t.cols = cols;
    return x3d_ir_add_type(m, &t);
}

X3dTypeId x3d_ir_type_mat(X3dIrModule *m, uint8_t cols, uint8_t rows)
{
    X3dIrType t;
    memset(&t, 0, sizeof(t));
    t.kind = X3D_TYPE_MAT;
    t.elem_type = m ? m->t_f32 : 0u;
    t.cols = cols;
    t.rows = rows;
    return x3d_ir_add_type(m, &t);
}

X3dTypeId x3d_ir_type_array(X3dIrModule *m, X3dTypeId elem, uint32_t len)
{
    X3dIrType t;
    memset(&t, 0, sizeof(t));
    t.kind = X3D_TYPE_ARRAY;
    t.elem_type = elem;
    t.array_len = len;
    return x3d_ir_add_type(m, &t);
}

X3dTypeId x3d_ir_type_runtime_array(X3dIrModule *m, X3dTypeId elem)
{
    X3dIrType t;
    memset(&t, 0, sizeof(t));
    t.kind = X3D_TYPE_RUNTIME_ARRAY;
    t.elem_type = elem;
    return x3d_ir_add_type(m, &t);
}

X3dTypeId x3d_ir_type_ptr(X3dIrModule *m, X3dTypeId pointee, X3dStorageClass sc)
{
    X3dIrType t;
    memset(&t, 0, sizeof(t));
    t.kind = X3D_TYPE_PTR;
    t.elem_type = pointee;
    t.ptr_storage = sc;
    return x3d_ir_add_type(m, &t);
}

uint32_t x3d_ir_type_std140_size(const X3dIrModule *m, X3dTypeId t, uint32_t *out_align)
{
    if (!m || t >= m->type_count) {
        if (out_align) *out_align = 4u;
        return 0u;
    }
    const X3dIrType *ty = &m->types[t];
    uint32_t align = 4u;
    uint32_t size = 0u;

    switch (ty->kind) {
        case X3D_TYPE_VOID:
        case X3D_TYPE_TEXTURE:
        case X3D_TYPE_SAMPLER:
        case X3D_TYPE_COMBINED_SAMPLER:
        case X3D_TYPE_PTR:
            align = 4u;
            size = 0u;
            break;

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
            if (ty->cols <= 1u) {
                align = 4u;
                size = 4u;
            } else if (ty->cols == 2u) {
                align = 8u;
                size = 8u;
            } else if (ty->cols == 3u) {
                align = 16u;
                size = 12u;
            } else {
                align = 16u;
                size = 16u;
            }
            break;

        case X3D_TYPE_MAT:
            align = 16u;
            size = (uint32_t)ty->cols * 16u;
            break;

        case X3D_TYPE_ARRAY: {
            uint32_t ea = 4u;
            uint32_t esz = x3d_ir_type_std140_size(m, ty->elem_type, &ea);
            align = align_up_u32(ea, 16u);
            uint32_t stride = align_up_u32(esz, align);
            uint32_t len = ty->array_len ? ty->array_len : 1u;
            size = stride * len;
            break;
        }

        case X3D_TYPE_RUNTIME_ARRAY: {
            uint32_t ea = 4u;
            uint32_t esz = x3d_ir_type_std140_size(m, ty->elem_type, &ea);
            align = align_up_u32(ea, 16u);
            size = align_up_u32(esz, align);
            break;
        }

        case X3D_TYPE_STRUCT: {
            if (ty->field_count == 0u) {
                align = 16u;
                size = 0u;
                break;
            }
            uint32_t offset = 0u;
            uint32_t max_a = 16u;
            for (uint32_t i = 0u; i < ty->field_count; ++i) {
                const X3dIrField *f = &ty->fields[i];
                uint32_t fa = 4u;
                uint32_t fsz = x3d_ir_type_std140_size(m, f->type, &fa);
                if (f->is_row_major && f->type < m->type_count &&
                    m->types[f->type].kind == X3D_TYPE_MAT) {
                    fa = 16u;
                    fsz = (uint32_t)m->types[f->type].rows * 16u;
                }
                if (f->align > fa) fa = f->align;
                offset = align_up_u32(offset, fa);
                if (f->offset > offset) offset = f->offset;
                offset += fsz;
                if (fa > max_a) max_a = fa;
            }
            align = align_up_u32(max_a, 16u);
            size = align_up_u32(offset, align);
            break;
        }
    }

    if (out_align) *out_align = align;
    return size;
}

X3dVarId x3d_ir_add_var(X3dIrModule *m, const X3dIrVar *v, bool is_global)
{
    if (!m || !v) return X3D_INVALID_ID;
    if (m->var_count >= m->var_cap) {
        uint32_t ncap = m->var_cap ? m->var_cap * 2u : 64u;
        X3dIrVar *nv = (X3dIrVar *)x3d_arena_alloc(
            m->arena, (size_t)ncap * sizeof(X3dIrVar), _Alignof(X3dIrVar));
        if (!nv) return X3D_INVALID_ID;
        if (m->var_count && m->vars) {
            memcpy(nv, m->vars, (size_t)m->var_count * sizeof(X3dIrVar));
        }
        m->vars = nv;
        m->var_cap = ncap;
    }

    X3dVarId id = m->var_count++;
    m->vars[id] = *v;
    if (v->name) {
        m->vars[id].name = x3d_arena_strdup(m->arena, v->name);
    }

    if (is_global) {
        if (m->global_count >= m->global_cap) {
            uint32_t ncap = m->global_cap ? m->global_cap * 2u : 32u;
            X3dVarId *ng = (X3dVarId *)x3d_arena_alloc(
                m->arena, (size_t)ncap * sizeof(X3dVarId), _Alignof(X3dVarId));
            if (!ng) return id;
            if (m->global_count && m->globals) {
                memcpy(ng, m->globals, (size_t)m->global_count * sizeof(X3dVarId));
            }
            m->globals = ng;
            m->global_cap = ncap;
        }
        m->globals[m->global_count++] = id;
    }
    return id;
}

X3dFuncId x3d_ir_add_func(X3dIrModule *m, const X3dIrFunc *f)
{
    if (!m || !f) return X3D_INVALID_ID;
    if (m->func_count >= m->func_cap) {
        uint32_t ncap = m->func_cap ? m->func_cap * 2u : 16u;
        X3dIrFunc *nf = (X3dIrFunc *)x3d_arena_alloc(
            m->arena, (size_t)ncap * sizeof(X3dIrFunc), _Alignof(X3dIrFunc));
        if (!nf) return X3D_INVALID_ID;
        if (m->func_count && m->funcs) {
            memcpy(nf, m->funcs, (size_t)m->func_count * sizeof(X3dIrFunc));
        }
        m->funcs = nf;
        m->func_cap = ncap;
    }

    X3dFuncId id = m->func_count++;
    X3dIrFunc copy = *f;
    if (copy.name) {
        copy.name = x3d_arena_strdup(m->arena, copy.name);
    }
    if (copy.param_count > 0u && copy.params) {
        X3dIrParam *np = (X3dIrParam *)x3d_arena_alloc(
            m->arena, (size_t)copy.param_count * sizeof(X3dIrParam), _Alignof(X3dIrParam));
        if (np) {
            memcpy(np, copy.params, (size_t)copy.param_count * sizeof(X3dIrParam));
            copy.params = np;
        }
    } else {
        copy.params = NULL;
        copy.param_count = 0u;
    }
    if (copy.local_count > 0u && copy.locals) {
        uint32_t lcap = next_pow2_at_least_8(copy.local_count);
        X3dVarId *nl = (X3dVarId *)x3d_arena_alloc(
            m->arena, (size_t)lcap * sizeof(X3dVarId), _Alignof(X3dVarId));
        if (nl) {
            memcpy(nl, copy.locals, (size_t)copy.local_count * sizeof(X3dVarId));
            copy.locals = nl;
        }
    } else {
        copy.locals = NULL;
        copy.local_count = 0u;
    }
    m->funcs[id] = copy;
    return id;
}

void x3d_ir_func_add_local(X3dIrModule *m, X3dFuncId fn, X3dVarId local_var)
{
    if (!m || fn >= m->func_count || local_var == X3D_INVALID_ID) return;
    X3dIrFunc *f = &m->funcs[fn];
    for (uint32_t i = 0u; i < f->local_count; ++i) {
        if (f->locals[i] == local_var) return;
    }
    if (f->local_count == 0u || !f->locals) {
        f->locals = (X3dVarId *)x3d_arena_alloc(m->arena, 8u * sizeof(X3dVarId), _Alignof(X3dVarId));
        if (!f->locals) return;
        f->local_count = 0u;
    } else if (f->local_count >= 8u && (f->local_count & (f->local_count - 1u)) == 0u) {
        uint32_t ncap = f->local_count * 2u;
        X3dVarId *nl = (X3dVarId *)x3d_arena_alloc(m->arena, (size_t)ncap * sizeof(X3dVarId), _Alignof(X3dVarId));
        if (!nl) return;
        memcpy(nl, f->locals, (size_t)f->local_count * sizeof(X3dVarId));
        f->locals = nl;
    }
    f->locals[f->local_count++] = local_var;
}

X3dIrExpr *x3d_ir_expr_new(X3dIrModule *m, X3dIrExprKind kind, X3dTypeId type, uint32_t line)
{
    if (!m) return NULL;
    X3dIrExpr *e = (X3dIrExpr *)x3d_arena_alloc(m->arena, sizeof(X3dIrExpr), _Alignof(X3dIrExpr));
    if (!e) return NULL;
    e->kind = kind;
    e->type = type;
    e->line = line;
    return e;
}

X3dIrExpr *x3d_ir_zero_expr(X3dIrModule *m, X3dTypeId type, uint32_t line)
{
    if (!m || type >= m->type_count) return NULL;
    const X3dIrType *ty = &m->types[type];

    switch (ty->kind) {
        case X3D_TYPE_BOOL: {
            X3dIrExpr *e = x3d_ir_expr_new(m, X3D_EXPR_LIT_BOOL, type, line);
            if (e) e->u.bval = false;
            return e;
        }
        case X3D_TYPE_I32: {
            X3dIrExpr *e = x3d_ir_expr_new(m, X3D_EXPR_LIT_INT, type, line);
            if (e) e->u.ival = 0;
            return e;
        }
        case X3D_TYPE_U32: {
            X3dIrExpr *e = x3d_ir_expr_new(m, X3D_EXPR_LIT_UINT, type, line);
            if (e) e->u.uval = 0u;
            return e;
        }
        case X3D_TYPE_F32:
        case X3D_TYPE_F16: {
            X3dIrExpr *e = x3d_ir_expr_new(m, X3D_EXPR_LIT_FLOAT, type, line);
            if (e) e->u.fval = 0.0f;
            return e;
        }
        case X3D_TYPE_VEC: {
            uint32_t n = ty->cols;
            if (n == 0u) return NULL;
            X3dIrExpr **args = (X3dIrExpr **)x3d_arena_alloc(
                m->arena, (size_t)n * sizeof(X3dIrExpr *), _Alignof(X3dIrExpr *));
            if (!args) return NULL;
            for (uint32_t i = 0u; i < n; ++i) {
                args[i] = x3d_ir_zero_expr(m, ty->elem_type, line);
                if (!args[i]) return NULL;
            }
            X3dIrExpr *e = x3d_ir_expr_new(m, X3D_EXPR_CONSTRUCT, type, line);
            if (!e) return NULL;
            e->u.construct.args = args;
            e->u.construct.arg_count = n;
            return e;
        }
        case X3D_TYPE_MAT: {
            uint32_t cols = ty->cols;
            uint8_t rows = ty->rows;
            if (cols == 0u || rows == 0u) return NULL;
            X3dTypeId elem = (ty->elem_type != m->t_void) ? ty->elem_type : m->t_f32;
            /* Note: x3d_ir_type_vec may reallocate m->types, so do not use `ty` after calling it! */
            X3dTypeId col_vec_t = x3d_ir_type_vec(m, elem, rows);
            if (col_vec_t == X3D_INVALID_ID) return NULL;
            X3dIrExpr **args = (X3dIrExpr **)x3d_arena_alloc(
                m->arena, (size_t)cols * sizeof(X3dIrExpr *), _Alignof(X3dIrExpr *));
            if (!args) return NULL;
            for (uint32_t c = 0u; c < cols; ++c) {
                args[c] = x3d_ir_zero_expr(m, col_vec_t, line);
                if (!args[c]) return NULL;
            }
            X3dIrExpr *e = x3d_ir_expr_new(m, X3D_EXPR_CONSTRUCT, type, line);
            if (!e) return NULL;
            e->u.construct.args = args;
            e->u.construct.arg_count = cols;
            return e;
        }
        case X3D_TYPE_ARRAY: {
            uint32_t len = ty->array_len;
            if (len == 0u) return NULL;
            X3dTypeId elem_t = ty->elem_type;
            X3dIrExpr **args = (X3dIrExpr **)x3d_arena_alloc(
                m->arena, (size_t)len * sizeof(X3dIrExpr *), _Alignof(X3dIrExpr *));
            if (!args) return NULL;
            for (uint32_t i = 0u; i < len; ++i) {
                args[i] = x3d_ir_zero_expr(m, elem_t, line);
                if (!args[i]) return NULL;
            }
            X3dIrExpr *e = x3d_ir_expr_new(m, X3D_EXPR_CONSTRUCT, type, line);
            if (!e) return NULL;
            e->u.construct.args = args;
            e->u.construct.arg_count = len;
            return e;
        }
        case X3D_TYPE_STRUCT: {
            uint32_t fc = ty->field_count;
            if (fc == 0u) return NULL;
            X3dIrExpr **args = (X3dIrExpr **)x3d_arena_alloc(
                m->arena, (size_t)fc * sizeof(X3dIrExpr *), _Alignof(X3dIrExpr *));
            if (!args) return NULL;
            for (uint32_t i = 0u; i < fc; ++i) {
                /* Re-fetch field type via m->types[type] in case nested x3d_ir_zero_expr registered col_vec types */
                X3dTypeId ft = m->types[type].fields[i].type;
                args[i] = x3d_ir_zero_expr(m, ft, line);
                if (!args[i]) return NULL;
            }
            X3dIrExpr *e = x3d_ir_expr_new(m, X3D_EXPR_CONSTRUCT, type, line);
            if (!e) return NULL;
            e->u.construct.args = args;
            e->u.construct.arg_count = fc;
            return e;
        }
        case X3D_TYPE_VOID:
        case X3D_TYPE_RUNTIME_ARRAY:
        case X3D_TYPE_TEXTURE:
        case X3D_TYPE_SAMPLER:
        case X3D_TYPE_COMBINED_SAMPLER:
        case X3D_TYPE_ATOMIC:
        case X3D_TYPE_PTR:
            return NULL;
    }
    return NULL;
}

X3dIrStmt *x3d_ir_stmt_new(X3dIrModule *m, X3dIrStmtKind kind, uint32_t line)
{
    if (!m) return NULL;
    X3dIrStmt *s = (X3dIrStmt *)x3d_arena_alloc(m->arena, sizeof(X3dIrStmt), _Alignof(X3dIrStmt));
    if (!s) return NULL;
    s->kind = kind;
    s->line = line;
    return s;
}

void x3d_ir_block_push(X3dIrModule *m, X3dIrStmt *block, X3dIrStmt *child)
{
    if (!m || !block || !child || block->kind != X3D_STMT_BLOCK) return;
    if (block->u.block.count >= block->u.block.cap) {
        uint32_t ncap = block->u.block.cap ? block->u.block.cap * 2u : 8u;
        X3dIrStmt **ns = (X3dIrStmt **)x3d_arena_alloc(
            m->arena, (size_t)ncap * sizeof(X3dIrStmt *), _Alignof(X3dIrStmt *));
        if (!ns) return;
        if (block->u.block.count && block->u.block.stmts) {
            memcpy(ns, block->u.block.stmts, (size_t)block->u.block.count * sizeof(X3dIrStmt *));
        }
        block->u.block.stmts = ns;
        block->u.block.cap = ncap;
    }
    block->u.block.stmts[block->u.block.count++] = child;
}
