/* xuper3d | OpenGL ES 3.00/3.10 & Desktop OpenGL 3.3/4.3 Core Code Generator | 2026-12-31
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
    bool                       is_es;
    bool                       needs_modern; /* 310 es or 430 core (compute / SSBO / atomics / image) */

    /* Helper preamble flags */
    bool                       needs_pack_half;
    bool                       needs_unpack_half;
    bool                       needs_pack_unorm4x8;
    bool                       needs_unpack_unorm4x8;
    bool                       needs_pack_snorm4x8;
    bool                       needs_unpack_snorm4x8;
    bool                       needs_wg_barrier;
    bool                       needs_storage_barrier;

    /* Per-type & per-var tables */
    uint8_t                   *type_state;      /* 0=unvisited, 1=visiting, 2=emitted */
    bool                      *type_used_val;   /* struct used as value type */
    bool                      *var_has_decl;    /* local var has X3D_STMT_VAR_DECL */
    bool                      *var_emitted;     /* local var already emitted */
    bool                      *tex_is_shadow;   /* separate WGSL texture used with shadow compare */
} GlslCtx;

static void glsl_indent(GlslCtx *c)
{
    for (uint32_t i = 0u; i < c->indent; ++i) {
        x3d_sb_append(&c->sb, "    ");
    }
}

static bool glsl_is_reserved(const char *s)
{
    static const char *const kw[] = {
        "attribute", "const", "uniform", "varying", "buffer", "shared",
        "coherent", "volatile", "restrict", "readonly", "writeonly",
        "atomic_uint", "layout", "centroid", "flat", "smooth", "noperspective",
        "patch", "sample", "break", "continue", "do", "for", "while", "switch",
        "case", "default", "if", "else", "subroutine", "in", "out", "inout",
        "float", "double", "int", "void", "bool", "true", "false", "invariant",
        "precise", "discard", "return", "mat2", "mat3", "mat4",
        "mat2x2", "mat2x3", "mat2x4", "mat3x2", "mat3x3", "mat3x4",
        "mat4x2", "mat4x3", "mat4x4", "vec2", "vec3", "vec4",
        "ivec2", "ivec3", "ivec4", "bvec2", "bvec3", "bvec4",
        "uint", "uvec2", "uvec3", "uvec4", "lowp", "mediump", "highp", "precision",
        "sampler1D", "sampler2D", "sampler3D", "samplerCube",
        "sampler2DShadow", "samplerCubeShadow", "sampler2DArray", "sampler2DArrayShadow",
        "isampler2D", "isampler3D", "isamplerCube", "isampler2DArray",
        "usampler2D", "usampler3D", "usamplerCube", "usampler2DArray",
        "image2D", "iimage2D", "uimage2D", "image3D", "image2DArray",
        "struct", "common", "partition", "active", "asm", "class", "union",
        "enum", "typedef", "template", "this", "resource", "goto", "inline",
        "noinline", "public", "static", "extern", "external", "interface",
        "long", "short", "half", "fixed", "unsigned", "superp", "input",
        "output", "hvec2", "hvec3", "hvec4", "fvec2", "fvec3", "fvec4",
        "filter", "sizeof", "cast", "namespace", "using", "main"
    };
    if (!s || !s[0]) return true;
    if (strncmp(s, "gl_", 3) == 0 || strncmp(s, "_x3d_", 5) == 0 || strncmp(s, "X3d", 3) == 0) {
        return true;
    }
    /* GLSL forbids two consecutive underscores `__` in user identifiers */
    if (strstr(s, "__") != NULL) return true;
    for (size_t i = 0u; i < sizeof(kw) / sizeof(kw[0]); ++i) {
        if (strcmp(s, kw[i]) == 0) return true;
    }
    return false;
}

static void glsl_emit_clean_chars(X3dStrBuf *sb, const char *name)
{
    bool prev_us = false;
    for (const char *p = name; *p; ++p) {
        char ch = *p;
        bool ok = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
                  (ch >= '0' && ch <= '9' && p != name) || ch == '_';
        char out = ok ? ch : '_';
        if (out == '_' && prev_us) {
            out = 'x';
        }
        prev_us = (out == '_');
        x3d_sb_append_c(sb, out);
    }
}

static void glsl_emit_ident(X3dStrBuf *sb, const char *name, const char *fallback, uint32_t id)
{
    if (!name || !name[0]) {
        x3d_sb_printf(sb, "%s_%u", fallback, id);
        return;
    }
    if (glsl_is_reserved(name)) {
        x3d_sb_append(sb, "_g_");
        glsl_emit_clean_chars(sb, name);
        return;
    }
    glsl_emit_clean_chars(sb, name);
}

static void glsl_emit_local_name(X3dStrBuf *sb, const X3dIrModule *m, X3dVarId vid)
{
    const char *nm = (vid < m->var_count && m->vars[vid].name && m->vars[vid].name[0])
                         ? m->vars[vid].name : "v";
    x3d_sb_printf(sb, "_v%u_", vid);
    glsl_emit_clean_chars(sb, nm);
}

static void glsl_emit_stage_var_name(GlslCtx *c, X3dVarId gid, const X3dIrVar *v)
{
    /* Keep exact GLSL varying/attribute names when valid so link-by-name and XFB match 100%;
     * for WGSL inter-stage varyings, normalize by location so VS/FS link across renamed symbols. */
    bool is_inter_stage = (c->opts->stage == X3D_STAGE_VERTEX && v->storage == X3D_STORAGE_STAGE_OUT) ||
                          (c->opts->stage == X3D_STAGE_FRAGMENT && v->storage == X3D_STORAGE_STAGE_IN);
    if (is_inter_stage && c->m->source_lang == X3D_SHADER_LANG_WGSL && v->location >= 0) {
        x3d_sb_printf(&c->sb, "_x3d_vary_loc%d", v->location);
        return;
    }
    if (v->name && v->name[0] && strncmp(v->name, "gl_", 3) != 0 && strstr(v->name, "__") == NULL &&
        strcmp(v->name, "main") != 0) {
        x3d_sb_append(&c->sb, v->name);
        return;
    }
    x3d_sb_printf(&c->sb, "_x3d_io_%u", gid);
}

static void glsl_emit_float_lit(X3dStrBuf *sb, float f)
{
    if (isnan(f) || isinf(f)) {
        x3d_sb_append(sb, "0.0");
        return;
    }
    if (f == 0.0f) {
        x3d_sb_append(sb, signbit(f) ? "-0.0" : "0.0");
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
        x3d_sb_append(sb, buf);
    } else {
        x3d_sb_printf(sb, "%s.0", buf);
    }
}

static bool glsl_unwrapped_is_opaque(const X3dIrModule *m, X3dTypeId tid)
{
    while (tid < m->type_count && m->types[tid].kind == X3D_TYPE_ARRAY) {
        tid = m->types[tid].elem_type;
    }
    if (tid >= m->type_count) return false;
    X3dIrTypeKind k = m->types[tid].kind;
    return k == X3D_TYPE_COMBINED_SAMPLER || k == X3D_TYPE_TEXTURE || k == X3D_TYPE_SAMPLER;
}

static bool glsl_type_needs_flat(const X3dIrModule *m, X3dTypeId tid)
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

static bool glsl_type_is_float_or_fvec(const X3dIrModule *m, X3dTypeId tid)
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

static void glsl_emit_sampler_type(GlslCtx *c, const X3dIrType *ty, bool force_shadow)
{
    const X3dIrModule *m = c->m;
    if (ty->is_storage_tex) {
        X3dIrTypeKind ek = (ty->elem_type < m->type_count) ? m->types[ty->elem_type].kind : X3D_TYPE_F32;
        const char *px = (ek == X3D_TYPE_I32) ? "i" : ((ek == X3D_TYPE_U32) ? "u" : "");
        if (ty->tex_dim == X3D_TEX_DIM_3D) x3d_sb_printf(&c->sb, "%simage3D", px);
        else if (ty->tex_dim == X3D_TEX_DIM_2D_ARRAY) x3d_sb_printf(&c->sb, "%simage2DArray", px);
        else x3d_sb_printf(&c->sb, "%simage2D", px);
        return;
    }
    if (force_shadow || ty->is_comparison_sampler ||
        (ty->kind == X3D_TYPE_COMBINED_SAMPLER && ty->is_depth_tex)) {
        if (ty->tex_dim == X3D_TEX_DIM_CUBE) x3d_sb_append(&c->sb, "samplerCubeShadow");
        else if (ty->tex_dim == X3D_TEX_DIM_2D_ARRAY) x3d_sb_append(&c->sb, "sampler2DArrayShadow");
        else x3d_sb_append(&c->sb, "sampler2DShadow");
        return;
    }
    X3dIrTypeKind ek = (ty->elem_type < m->type_count) ? m->types[ty->elem_type].kind : X3D_TYPE_F32;
    const char *px = (ek == X3D_TYPE_I32) ? "i" : ((ek == X3D_TYPE_U32) ? "u" : "");
    if (ty->is_multisampled) {
        x3d_sb_printf(&c->sb, "%ssampler2DMS", px);
    } else if (ty->tex_dim == X3D_TEX_DIM_3D) {
        x3d_sb_printf(&c->sb, "%ssampler3D", px);
    } else if (ty->tex_dim == X3D_TEX_DIM_CUBE) {
        x3d_sb_printf(&c->sb, "%ssamplerCube", px);
    } else if (ty->tex_dim == X3D_TEX_DIM_2D_ARRAY) {
        x3d_sb_printf(&c->sb, "%ssampler2DArray", px);
    } else {
        x3d_sb_printf(&c->sb, "%ssampler2D", px);
    }
}

/* Emit GLSL base type (unwrapping outer arrays) or full array type specifier `T[N]` */
static void glsl_emit_base_type(GlslCtx *c, X3dTypeId tid, bool force_shadow)
{
    const X3dIrModule *m = c->m;
    if (tid >= m->type_count) { x3d_sb_append(&c->sb, "float"); return; }
    const X3dIrType *ty = &m->types[tid];
    switch (ty->kind) {
        case X3D_TYPE_VOID: x3d_sb_append(&c->sb, "void"); break;
        case X3D_TYPE_BOOL: x3d_sb_append(&c->sb, "bool"); break;
        case X3D_TYPE_I32:  x3d_sb_append(&c->sb, "int"); break;
        case X3D_TYPE_U32:  x3d_sb_append(&c->sb, "uint"); break;
        case X3D_TYPE_F32:
        case X3D_TYPE_F16:  x3d_sb_append(&c->sb, "float"); break;
        case X3D_TYPE_ATOMIC:
            x3d_sb_append(&c->sb, (ty->elem_type == m->t_i32) ? "int" : "uint");
            break;
        case X3D_TYPE_VEC: {
            X3dIrTypeKind ek = (ty->elem_type < m->type_count) ? m->types[ty->elem_type].kind : X3D_TYPE_F32;
            const char *px = (ek == X3D_TYPE_I32) ? "i" :
                             ((ek == X3D_TYPE_U32) ? "u" :
                              ((ek == X3D_TYPE_BOOL) ? "b" : ""));
            x3d_sb_printf(&c->sb, "%svec%u", px, (unsigned)ty->cols);
            break;
        }
        case X3D_TYPE_MAT:
            if (ty->cols == ty->rows) {
                x3d_sb_printf(&c->sb, "mat%u", (unsigned)ty->cols);
            } else {
                x3d_sb_printf(&c->sb, "mat%ux%u", (unsigned)ty->cols, (unsigned)ty->rows);
            }
            break;
        case X3D_TYPE_STRUCT:
            x3d_sb_printf(&c->sb, "_X3dSt_%u_", tid);
            if (ty->struct_name && ty->struct_name[0]) {
                glsl_emit_clean_chars(&c->sb, ty->struct_name);
            } else {
                x3d_sb_append_c(&c->sb, 'S');
            }
            break;
        case X3D_TYPE_COMBINED_SAMPLER:
        case X3D_TYPE_TEXTURE:
            glsl_emit_sampler_type(c, ty, force_shadow);
            break;
        case X3D_TYPE_ARRAY:
        case X3D_TYPE_RUNTIME_ARRAY:
        case X3D_TYPE_PTR:
            glsl_emit_base_type(c, ty->elem_type, force_shadow);
            break;
        case X3D_TYPE_SAMPLER:
            x3d_sb_append(&c->sb, "int");
            break;
    }
}

/* Emit full GLSL type specifier including array dimensions (e.g. `vec4[4]`) for constructors & returns */
static void glsl_emit_type_spec(GlslCtx *c, X3dTypeId tid)
{
    const X3dIrModule *m = c->m;
    if (tid >= m->type_count) { x3d_sb_append(&c->sb, "float"); return; }
    uint32_t dims[8];
    uint32_t nd = 0u;
    X3dTypeId cur = tid;
    while (cur < m->type_count && m->types[cur].kind == X3D_TYPE_ARRAY && nd < 8u) {
        dims[nd++] = m->types[cur].array_len ? m->types[cur].array_len : 1u;
        cur = m->types[cur].elem_type;
    }
    glsl_emit_base_type(c, cur, false);
    for (uint32_t i = 0u; i < nd; ++i) {
        x3d_sb_printf(&c->sb, "[%uu]", dims[i]);
    }
}

static void glsl_emit_array_suffix(GlslCtx *c, X3dTypeId tid)
{
    const X3dIrModule *m = c->m;
    X3dTypeId cur = tid;
    while (cur < m->type_count) {
        const X3dIrType *ty = &m->types[cur];
        if (ty->kind == X3D_TYPE_ARRAY) {
            x3d_sb_printf(&c->sb, "[%uu]", ty->array_len ? ty->array_len : 1u);
            cur = ty->elem_type;
        } else if (ty->kind == X3D_TYPE_RUNTIME_ARRAY) {
            x3d_sb_append(&c->sb, "[]");
            break;
        } else {
            break;
        }
    }
}

static void glsl_mark_val_type(GlslCtx *c, X3dTypeId tid)
{
    const X3dIrModule *m = c->m;
    if (tid >= m->type_count) return;
    const X3dIrType *ty = &m->types[tid];
    if (ty->kind == X3D_TYPE_ARRAY || ty->kind == X3D_TYPE_RUNTIME_ARRAY || ty->kind == X3D_TYPE_PTR) {
        glsl_mark_val_type(c, ty->elem_type);
        return;
    }
    if (ty->kind == X3D_TYPE_STRUCT && !c->type_used_val[tid]) {
        c->type_used_val[tid] = true;
        for (uint32_t i = 0u; i < ty->field_count; ++i) {
            glsl_mark_val_type(c, ty->fields[i].type);
        }
    }
}

static void glsl_scan_expr(GlslCtx *c, const X3dIrExpr *e)
{
    if (!e) return;
    const X3dIrModule *m = c->m;

    /* If a struct UBO/SSBO variable is referenced directly as a whole value (not via `.field`), mark struct */
    if (e->kind == X3D_EXPR_VAR && e->u.var_id < m->var_count) {
        const X3dIrVar *v = &m->vars[e->u.var_id];
        if ((v->storage == X3D_STORAGE_UNIFORM || v->storage == X3D_STORAGE_STORAGE) &&
            v->type < m->type_count && m->types[v->type].kind == X3D_TYPE_STRUCT) {
            glsl_mark_val_type(c, v->type);
        }
    }

    switch (e->kind) {
        case X3D_EXPR_SWIZZLE:
            glsl_scan_expr(c, e->u.swizzle.base);
            break;
        case X3D_EXPR_MEMBER:
            /* If base is a direct UBO/SSBO block var, we emit `_x3d_blk_N.field` without needing struct value type */
            if (e->u.member.base && e->u.member.base->kind == X3D_EXPR_VAR &&
                e->u.member.base->u.var_id < m->var_count) {
                const X3dIrVar *bv = &m->vars[e->u.member.base->u.var_id];
                if (bv->storage == X3D_STORAGE_UNIFORM || bv->storage == X3D_STORAGE_STORAGE) {
                    glsl_mark_val_type(c, e->type);
                    break;
                }
            }
            glsl_scan_expr(c, e->u.member.base);
            break;
        case X3D_EXPR_INDEX:
            glsl_scan_expr(c, e->u.index.base);
            glsl_scan_expr(c, e->u.index.index);
            break;
        case X3D_EXPR_CONSTRUCT:
            glsl_mark_val_type(c, e->type);
            for (uint32_t i = 0u; i < e->u.construct.arg_count; ++i) {
                glsl_scan_expr(c, e->u.construct.args[i]);
            }
            break;
        case X3D_EXPR_CAST:
            glsl_scan_expr(c, e->u.cast.arg);
            break;
        case X3D_EXPR_UNARY:
            glsl_scan_expr(c, e->u.unary.arg);
            break;
        case X3D_EXPR_BINARY:
            glsl_scan_expr(c, e->u.binary.lhs);
            glsl_scan_expr(c, e->u.binary.rhs);
            break;
        case X3D_EXPR_SELECT:
            glsl_scan_expr(c, e->u.select.cond);
            glsl_scan_expr(c, e->u.select.then_e);
            glsl_scan_expr(c, e->u.select.else_e);
            break;
        case X3D_EXPR_CALL_FUNC:
            for (uint32_t i = 0u; i < e->u.call_func.arg_count; ++i) {
                glsl_scan_expr(c, e->u.call_func.args[i]);
            }
            break;
        case X3D_EXPR_CALL_BUILTIN: {
            X3dBuiltinFn fn = e->u.call_builtin.fn;
            if (fn == X3D_BFN_TEX_STORE || fn == X3D_BFN_ARRAY_LENGTH ||
                (fn >= X3D_BFN_WORKGROUP_BARRIER && fn <= X3D_BFN_ATOMIC_EXCHANGE)) {
                c->needs_modern = true;
            }
            if (fn == X3D_BFN_WORKGROUP_BARRIER) c->needs_wg_barrier = true;
            if (fn == X3D_BFN_STORAGE_BARRIER) c->needs_storage_barrier = true;
            if (fn == X3D_BFN_PACK_HALF_2X16 && !c->is_es && !c->needs_modern) c->needs_pack_half = true;
            if (fn == X3D_BFN_UNPACK_HALF_2X16 && !c->is_es && !c->needs_modern) c->needs_unpack_half = true;
            if (fn == X3D_BFN_PACK_UNORM_4X8) c->needs_pack_unorm4x8 = true;
            if (fn == X3D_BFN_UNPACK_UNORM_4X8) c->needs_unpack_unorm4x8 = true;
            if (fn == X3D_BFN_PACK_SNORM_4X8) c->needs_pack_snorm4x8 = true;
            if (fn == X3D_BFN_UNPACK_SNORM_4X8) c->needs_unpack_snorm4x8 = true;

            if ((fn == X3D_BFN_TEX_SAMPLE_CMP || fn == X3D_BFN_TEX_SAMPLE_CMP_LOD) &&
                e->u.call_builtin.arg_count >= 1u && e->u.call_builtin.args[0] &&
                e->u.call_builtin.args[0]->kind == X3D_EXPR_VAR &&
                e->u.call_builtin.args[0]->u.var_id < m->var_count) {
                c->tex_is_shadow[e->u.call_builtin.args[0]->u.var_id] = true;
            }
            for (uint32_t i = 0u; i < e->u.call_builtin.arg_count; ++i) {
                glsl_scan_expr(c, e->u.call_builtin.args[i]);
            }
            break;
        }
        default:
            break;
    }
}

static void glsl_scan_stmt(GlslCtx *c, const X3dIrStmt *s)
{
    if (!s) return;
    switch (s->kind) {
        case X3D_STMT_BLOCK:
            for (uint32_t i = 0u; i < s->u.block.count; ++i) {
                glsl_scan_stmt(c, s->u.block.stmts[i]);
            }
            break;
        case X3D_STMT_VAR_DECL:
            if (s->u.var_decl.var_id < c->m->var_count) {
                c->var_has_decl[s->u.var_decl.var_id] = true;
                glsl_mark_val_type(c, c->m->vars[s->u.var_decl.var_id].type);
            }
            glsl_scan_expr(c, s->u.var_decl.init);
            break;
        case X3D_STMT_ASSIGN:
            glsl_scan_expr(c, s->u.assign.lhs);
            glsl_scan_expr(c, s->u.assign.rhs);
            break;
        case X3D_STMT_IF:
            glsl_scan_expr(c, s->u.if_s.cond);
            glsl_scan_stmt(c, s->u.if_s.then_s);
            glsl_scan_stmt(c, s->u.if_s.else_s);
            break;
        case X3D_STMT_FOR:
            glsl_scan_stmt(c, s->u.for_s.init);
            glsl_scan_expr(c, s->u.for_s.cond);
            glsl_scan_expr(c, s->u.for_s.step);
            glsl_scan_stmt(c, s->u.for_s.body);
            break;
        case X3D_STMT_WHILE:
        case X3D_STMT_DO_WHILE:
            glsl_scan_expr(c, s->u.loop_s.cond);
            glsl_scan_stmt(c, s->u.loop_s.body);
            break;
        case X3D_STMT_SWITCH:
            glsl_scan_expr(c, s->u.switch_s.selector);
            for (uint32_t i = 0u; i < s->u.switch_s.case_count; ++i) {
                glsl_scan_stmt(c, s->u.switch_s.cases[i].body);
            }
            break;
        case X3D_STMT_RETURN:
            glsl_scan_expr(c, s->u.ret.value);
            break;
        case X3D_STMT_EXPR:
            glsl_scan_expr(c, s->u.expr_s.expr);
            break;
        default:
            break;
    }
}

static void glsl_emit_preamble_helpers(GlslCtx *c)
{
    if (c->needs_wg_barrier) {
        x3d_sb_append(&c->sb, "void _x3d_wg_barrier() { memoryBarrierShared(); barrier(); }\n");
    }
    if (c->needs_storage_barrier) {
        x3d_sb_append(&c->sb, "void _x3d_storage_barrier() { memoryBarrierBuffer(); barrier(); }\n");
    }
    if (c->needs_pack_unorm4x8) {
        x3d_sb_append(&c->sb,
            "uint _x3d_pack_unorm4x8(vec4 v) {\n"
            "    uvec4 u = uvec4(round(clamp(v, 0.0, 1.0) * 255.0));\n"
            "    return u.x | (u.y << 8u) | (u.z << 16u) | (u.w << 24u);\n"
            "}\n");
    }
    if (c->needs_unpack_unorm4x8) {
        x3d_sb_append(&c->sb,
            "vec4 _x3d_unpack_unorm4x8(uint p) {\n"
            "    return vec4(float(p & 255u), float((p >> 8u) & 255u),\n"
            "                float((p >> 16u) & 255u), float((p >> 24u) & 255u)) / 255.0;\n"
            "}\n");
    }
    if (c->needs_pack_snorm4x8) {
        x3d_sb_append(&c->sb,
            "uint _x3d_pack_snorm4x8(vec4 v) {\n"
            "    ivec4 s = ivec4(round(clamp(v, -1.0, 1.0) * 127.0));\n"
            "    return (uint(s.x) & 255u) | ((uint(s.y) & 255u) << 8u) |\n"
            "           ((uint(s.z) & 255u) << 16u) | ((uint(s.w) & 255u) << 24u);\n"
            "}\n");
    }
    if (c->needs_unpack_snorm4x8) {
        x3d_sb_append(&c->sb,
            "vec4 _x3d_unpack_snorm4x8(uint p) {\n"
            "    ivec4 b = ivec4(int(p << 24u) >> 24, int(p << 16u) >> 24,\n"
            "                    int(p << 8u) >> 24, int(p) >> 24);\n"
            "    return clamp(vec4(b) / 127.0, -1.0, 1.0);\n"
            "}\n");
    }
    if (c->needs_pack_half && !c->is_es && !c->needs_modern) {
        x3d_sb_append(&c->sb,
            "uint _x3d_f32_to_f16_1(float f) {\n"
            "    uint x = floatBitsToUint(f);\n"
            "    uint sign = (x >> 16u) & 0x8000u;\n"
            "    int exp = int((x >> 23u) & 0xFFu) - 127 + 15;\n"
            "    uint mant = x & 0x7FFFFFu;\n"
            "    if (exp <= 0) return sign;\n"
            "    if (exp >= 31) return sign | 0x7C00u;\n"
            "    return sign | (uint(exp) << 10u) | (mant >> 13u);\n"
            "}\n"
            "uint _x3d_pack_half2x16(vec2 v) {\n"
            "    return _x3d_f32_to_f16_1(v.x) | (_x3d_f32_to_f16_1(v.y) << 16u);\n"
            "}\n");
    }
    if (c->needs_unpack_half && !c->is_es && !c->needs_modern) {
        x3d_sb_append(&c->sb,
            "float _x3d_f16_to_f32_1(uint h) {\n"
            "    uint sign = (h & 0x8000u) << 16u;\n"
            "    uint exp = (h >> 10u) & 0x1Fu;\n"
            "    uint mant = h & 0x03FFu;\n"
            "    if (exp == 0u) return uintBitsToFloat(sign);\n"
            "    if (exp == 31u) return uintBitsToFloat(sign | 0x7F800000u | (mant << 13u));\n"
            "    return uintBitsToFloat(sign | ((exp + 112u) << 23u) | (mant << 13u));\n"
            "}\n"
            "vec2 _x3d_unpack_half2x16(uint p) {\n"
            "    return vec2(_x3d_f16_to_f32_1(p & 0xFFFFu), _x3d_f16_to_f32_1(p >> 16u));\n"
            "}\n");
    }
}

static void glsl_emit_struct_def(GlslCtx *c, X3dTypeId tid)
{
    const X3dIrModule *m = c->m;
    if (tid >= m->type_count || c->type_state[tid] != 0u) return;
    const X3dIrType *ty = &m->types[tid];
    if (ty->kind == X3D_TYPE_ARRAY || ty->kind == X3D_TYPE_RUNTIME_ARRAY) {
        glsl_emit_struct_def(c, ty->elem_type);
        return;
    }
    if (ty->kind != X3D_TYPE_STRUCT || !c->type_used_val[tid]) return;

    c->type_state[tid] = 1u;
    for (uint32_t i = 0u; i < ty->field_count; ++i) {
        glsl_emit_struct_def(c, ty->fields[i].type);
    }
    c->type_state[tid] = 2u;

    x3d_sb_append(&c->sb, "struct ");
    glsl_emit_base_type(c, tid, false);
    x3d_sb_append(&c->sb, " {\n");
    if (ty->field_count == 0u) {
        x3d_sb_append(&c->sb, "    int _empty;\n");
    } else {
        for (uint32_t i = 0u; i < ty->field_count; ++i) {
            const X3dIrField *f = &ty->fields[i];
            x3d_sb_append(&c->sb, "    ");
            glsl_emit_base_type(c, f->type, false);
            x3d_sb_append_c(&c->sb, ' ');
            glsl_emit_ident(&c->sb, f->name, "_f", i);
            glsl_emit_array_suffix(c, f->type);
            x3d_sb_append(&c->sb, ";\n");
        }
    }
    x3d_sb_append(&c->sb, "};\n");
}

static void glsl_emit_expr(GlslCtx *c, const X3dIrExpr *e);

static void glsl_emit_globals(GlslCtx *c)
{
    const X3dIrModule *m = c->m;
    const char *hp = c->is_es ? "highp " : "";

    /* 1. Default uniform block */
    if (c->refl->default_uniform_bytes > 0u) {
        x3d_sb_printf(&c->sb, "layout(std140) uniform %s {\n",
                      c->opts->stage == X3D_STAGE_VERTEX ? "X3dDefaultUniformsVS" :
                      (c->opts->stage == X3D_STAGE_FRAGMENT ? "X3dDefaultUniformsFS" : "X3dDefaultUniforms"));
        for (uint32_t i = 0u; i < m->global_count; ++i) {
            X3dVarId gid = m->globals[i];
            if (gid >= m->var_count) continue;
            const X3dIrVar *v = &m->vars[gid];
            if (v->storage != X3D_STORAGE_UNIFORM_CONSTANT || glsl_unwrapped_is_opaque(m, v->type)) {
                continue;
            }
            x3d_sb_append(&c->sb, "    ");
            glsl_emit_base_type(c, v->type, false);
            x3d_sb_printf(&c->sb, " _u%u_", gid);
            if (v->name && v->name[0]) glsl_emit_clean_chars(&c->sb, v->name);
            glsl_emit_array_suffix(c, v->type);
            x3d_sb_append(&c->sb, ";\n");
        }
        x3d_sb_append(&c->sb, "} _x3d_u;\n");
    }

    /* 2. Explicit UBO and SSBO blocks */
    for (uint32_t i = 0u; i < m->global_count; ++i) {
        X3dVarId gid = m->globals[i];
        if (gid >= m->var_count) continue;
        const X3dIrVar *v = &m->vars[gid];
        if (v->storage != X3D_STORAGE_UNIFORM && v->storage != X3D_STORAGE_STORAGE) continue;

        bool is_ssbo = (v->storage == X3D_STORAGE_STORAGE);
        const X3dIrType *bty = (v->type < m->type_count) ? &m->types[v->type] : NULL;
        const char *bname = v->name;
        if (m->source_lang != X3D_SHADER_LANG_WGSL && bty &&
            bty->kind == X3D_TYPE_STRUCT && bty->struct_name && bty->struct_name[0]) {
            bname = bty->struct_name;
        } else if ((!bname || !bname[0]) && bty && bty->struct_name) {
            bname = bty->struct_name;
        }

        if (is_ssbo) {
            uint32_t bslot = v->group * 8u + v->binding;
            x3d_sb_printf(&c->sb, "layout(std430, binding = %uu) %sbuffer ",
                          bslot, v->read_only ? "readonly " : "");
        } else {
            x3d_sb_append(&c->sb, "layout(std140) uniform ");
        }
        if (bname && bname[0] && strncmp(bname, "gl_", 3) != 0 && strstr(bname, "__") == NULL) {
            x3d_sb_append(&c->sb, bname);
        } else {
            x3d_sb_printf(&c->sb, "_X3dBlk_%u", gid);
        }
        x3d_sb_append(&c->sb, " {\n");

        if (bty && bty->kind == X3D_TYPE_STRUCT && bty->field_count > 0u) {
            for (uint32_t fi = 0u; fi < bty->field_count; ++fi) {
                const X3dIrField *f = &bty->fields[fi];
                x3d_sb_append(&c->sb, "    ");
                if (f->is_row_major && f->type < m->type_count && m->types[f->type].kind == X3D_TYPE_MAT) {
                    x3d_sb_append(&c->sb, "layout(row_major) ");
                }
                glsl_emit_base_type(c, f->type, false);
                x3d_sb_append_c(&c->sb, ' ');
                glsl_emit_ident(&c->sb, f->name, "_f", fi);
                glsl_emit_array_suffix(c, f->type);
                x3d_sb_append(&c->sb, ";\n");
            }
        } else {
            x3d_sb_append(&c->sb, "    ");
            glsl_emit_base_type(c, v->type, false);
            x3d_sb_append(&c->sb, " _data");
            glsl_emit_array_suffix(c, v->type);
            x3d_sb_append(&c->sb, ";\n");
        }
        x3d_sb_printf(&c->sb, "} _x3d_blk_%u;\n", gid);
    }

    /* 3. Sampler & storage image uniforms */
    for (uint32_t i = 0u; i < m->global_count; ++i) {
        X3dVarId gid = m->globals[i];
        if (gid >= m->var_count) continue;
        const X3dIrVar *v = &m->vars[gid];
        if (v->storage != X3D_STORAGE_UNIFORM_CONSTANT || !glsl_unwrapped_is_opaque(m, v->type)) {
            continue;
        }
        const X3dIrType *ty = &m->types[v->type];
        const X3dIrType *leaf = (ty->kind == X3D_TYPE_ARRAY && ty->elem_type < m->type_count)
                                    ? &m->types[ty->elem_type] : ty;
        if (leaf->kind == X3D_TYPE_SAMPLER || v->texture_slot < 0) continue;

        if (leaf->is_storage_tex) {
            X3dIrTypeKind ek = (leaf->elem_type < m->type_count) ? m->types[leaf->elem_type].kind : X3D_TYPE_F32;
            const char *ifmt = (ek == X3D_TYPE_I32) ? "rgba32i" : ((ek == X3D_TYPE_U32) ? "rgba32ui" : "rgba8");
            x3d_sb_printf(&c->sb, "layout(%s, binding = %d) %s uniform %s",
                          ifmt, v->texture_slot, v->read_only ? "readonly" : "writeonly", hp);
            glsl_emit_sampler_type(c, leaf, false);
            x3d_sb_printf(&c->sb, " _x3d_tex_%d", v->texture_slot);
            glsl_emit_array_suffix(c, v->type);
            x3d_sb_append(&c->sb, ";\n");
        } else {
            x3d_sb_printf(&c->sb, "uniform %s", hp);
            glsl_emit_sampler_type(c, leaf, c->tex_is_shadow[gid]);
            x3d_sb_printf(&c->sb, " _x3d_tex_%d", v->texture_slot);
            glsl_emit_array_suffix(c, v->type);
            x3d_sb_append(&c->sb, ";\n");
        }
    }

    /* 4. Stage inputs, outputs, shared workgroup vars, and private globals */
    for (uint32_t i = 0u; i < m->global_count; ++i) {
        X3dVarId gid = m->globals[i];
        if (gid >= m->var_count) continue;
        const X3dIrVar *v = &m->vars[gid];

        if (v->storage == X3D_STORAGE_STAGE_IN && v->builtin == X3D_BUILTIN_NONE && v->location >= 0) {
            if (c->opts->stage == X3D_STAGE_VERTEX) {
                x3d_sb_printf(&c->sb, "layout(location = %d) in ", v->location);
            } else {
                if (v->interp == X3D_INTERP_FLAT || glsl_type_needs_flat(m, v->type)) {
                    x3d_sb_append(&c->sb, "flat ");
                } else if (v->interp == X3D_INTERP_CENTROID) {
                    x3d_sb_append(&c->sb, "centroid ");
                }
                x3d_sb_append(&c->sb, "in ");
            }
            glsl_emit_base_type(c, v->type, false);
            x3d_sb_append_c(&c->sb, ' ');
            glsl_emit_stage_var_name(c, gid, v);
            glsl_emit_array_suffix(c, v->type);
            x3d_sb_append(&c->sb, ";\n");
        } else if (v->storage == X3D_STORAGE_STAGE_OUT && v->builtin == X3D_BUILTIN_NONE && v->location >= 0) {
            if (v->invariant) x3d_sb_append(&c->sb, "invariant ");
            if (c->opts->stage == X3D_STAGE_FRAGMENT) {
                x3d_sb_printf(&c->sb, "layout(location = %d) out ", v->location);
            } else {
                if (v->interp == X3D_INTERP_FLAT || glsl_type_needs_flat(m, v->type)) {
                    x3d_sb_append(&c->sb, "flat ");
                } else if (v->interp == X3D_INTERP_CENTROID) {
                    x3d_sb_append(&c->sb, "centroid ");
                }
                x3d_sb_append(&c->sb, "out ");
            }
            glsl_emit_base_type(c, v->type, false);
            x3d_sb_append_c(&c->sb, ' ');
            glsl_emit_stage_var_name(c, gid, v);
            glsl_emit_array_suffix(c, v->type);
            x3d_sb_append(&c->sb, ";\n");
        } else if (v->storage == X3D_STORAGE_WORKGROUP) {
            x3d_sb_append(&c->sb, "shared ");
            glsl_emit_base_type(c, v->type, false);
            x3d_sb_printf(&c->sb, " _wg%u_", gid);
            if (v->name && v->name[0]) glsl_emit_clean_chars(&c->sb, v->name);
            glsl_emit_array_suffix(c, v->type);
            x3d_sb_append(&c->sb, ";\n");
        } else if (v->storage == X3D_STORAGE_PRIVATE) {
            if (v->is_const && v->init_expr) x3d_sb_append(&c->sb, "const ");
            glsl_emit_base_type(c, v->type, false);
            x3d_sb_printf(&c->sb, " _p%u_", gid);
            if (v->name && v->name[0]) glsl_emit_clean_chars(&c->sb, v->name);
            glsl_emit_array_suffix(c, v->type);
            if (v->init_expr) {
                x3d_sb_append(&c->sb, " = ");
                glsl_emit_expr(c, v->init_expr);
            }
            x3d_sb_append(&c->sb, ";\n");
        }
    }
}

static void glsl_emit_var_ref(GlslCtx *c, X3dVarId vid, bool is_lhs)
{
    const X3dIrModule *m = c->m;
    if (vid >= m->var_count) { x3d_sb_append(&c->sb, "0"); return; }
    const X3dIrVar *v = &m->vars[vid];

    if (v->builtin != X3D_BUILTIN_NONE) {
        switch (v->builtin) {
            case X3D_BUILTIN_POSITION:   x3d_sb_append(&c->sb, "gl_Position"); return;
            case X3D_BUILTIN_POINT_SIZE: x3d_sb_append(&c->sb, "gl_PointSize"); return;
            case X3D_BUILTIN_VERTEX_INDEX:
                x3d_sb_append(&c->sb, (!is_lhs && v->type == m->t_u32) ? "uint(gl_VertexID)" : "gl_VertexID");
                return;
            case X3D_BUILTIN_INSTANCE_INDEX:
                x3d_sb_append(&c->sb, (!is_lhs && v->type == m->t_u32) ? "uint(gl_InstanceID)" : "gl_InstanceID");
                return;
            case X3D_BUILTIN_FRAG_COORD:   x3d_sb_append(&c->sb, "gl_FragCoord"); return;
            case X3D_BUILTIN_FRONT_FACING: x3d_sb_append(&c->sb, "gl_FrontFacing"); return;
            case X3D_BUILTIN_POINT_COORD:  x3d_sb_append(&c->sb, "gl_PointCoord"); return;
            case X3D_BUILTIN_FRAG_DEPTH:   x3d_sb_append(&c->sb, "gl_FragDepth"); return;
            case X3D_BUILTIN_SAMPLE_INDEX:
                x3d_sb_append(&c->sb, (!is_lhs && v->type == m->t_u32) ? "uint(gl_SampleID)" : "gl_SampleID");
                return;
            case X3D_BUILTIN_SAMPLE_MASK:
                if (v->storage == X3D_STORAGE_STAGE_IN) {
                    x3d_sb_append(&c->sb, (v->type == m->t_u32) ? "uint(gl_SampleMaskIn[0])" : "gl_SampleMaskIn[0]");
                } else {
                    x3d_sb_append(&c->sb, "gl_SampleMask[0]");
                }
                return;
            case X3D_BUILTIN_GLOBAL_INVOCATION_ID:   x3d_sb_append(&c->sb, "gl_GlobalInvocationID"); return;
            case X3D_BUILTIN_LOCAL_INVOCATION_ID:    x3d_sb_append(&c->sb, "gl_LocalInvocationID"); return;
            case X3D_BUILTIN_LOCAL_INVOCATION_INDEX: x3d_sb_append(&c->sb, "gl_LocalInvocationIndex"); return;
            case X3D_BUILTIN_WORKGROUP_ID:           x3d_sb_append(&c->sb, "gl_WorkGroupID"); return;
            case X3D_BUILTIN_NUM_WORKGROUPS:         x3d_sb_append(&c->sb, "gl_NumWorkGroups"); return;
            default: break;
        }
    }

    if (v->storage == X3D_STORAGE_FUNCTION) {
        glsl_emit_local_name(&c->sb, m, vid);
    } else if (v->storage == X3D_STORAGE_STAGE_IN || v->storage == X3D_STORAGE_STAGE_OUT) {
        glsl_emit_stage_var_name(c, vid, v);
    } else if (v->storage == X3D_STORAGE_WORKGROUP) {
        x3d_sb_printf(&c->sb, "_wg%u_", vid);
        if (v->name && v->name[0]) glsl_emit_clean_chars(&c->sb, v->name);
    } else if (v->storage == X3D_STORAGE_PRIVATE) {
        x3d_sb_printf(&c->sb, "_p%u_", vid);
        if (v->name && v->name[0]) glsl_emit_clean_chars(&c->sb, v->name);
    } else if (v->storage == X3D_STORAGE_UNIFORM_CONSTANT) {
        if (glsl_unwrapped_is_opaque(m, v->type)) {
            x3d_sb_printf(&c->sb, "_x3d_tex_%d", v->texture_slot >= 0 ? v->texture_slot : 0);
        } else {
            x3d_sb_printf(&c->sb, "_x3d_u._u%u_", vid);
            if (v->name && v->name[0]) glsl_emit_clean_chars(&c->sb, v->name);
        }
    } else if (v->storage == X3D_STORAGE_UNIFORM || v->storage == X3D_STORAGE_STORAGE) {
        const X3dIrType *ty = (v->type < m->type_count) ? &m->types[v->type] : NULL;
        if (ty && ty->kind == X3D_TYPE_STRUCT) {
            /* Whole-struct value read from interface block `_x3d_blk_N` */
            glsl_emit_base_type(c, v->type, false);
            x3d_sb_append_c(&c->sb, '(');
            for (uint32_t fi = 0u; fi < ty->field_count; ++fi) {
                if (fi > 0u) x3d_sb_append(&c->sb, ", ");
                x3d_sb_printf(&c->sb, "_x3d_blk_%u.", vid);
                glsl_emit_ident(&c->sb, ty->fields[fi].name, "_f", fi);
            }
            x3d_sb_append_c(&c->sb, ')');
        } else {
            x3d_sb_printf(&c->sb, "_x3d_blk_%u._data", vid);
        }
    } else {
        glsl_emit_local_name(&c->sb, m, vid);
    }
}

static void glsl_emit_clamped_index(GlslCtx *c, const X3dIrExpr *idx, uint32_t clamp_len)
{
    if (!idx) { x3d_sb_append(&c->sb, "0"); return; }
    if (clamp_len > 0u) {
        if (idx->type == c->m->t_u32) {
            x3d_sb_append(&c->sb, "min(uint(");
            glsl_emit_expr(c, idx);
            x3d_sb_printf(&c->sb, "), %uu)", clamp_len - 1u);
        } else {
            x3d_sb_append(&c->sb, "clamp(int(");
            glsl_emit_expr(c, idx);
            x3d_sb_printf(&c->sb, "), 0, %d)", (int)(clamp_len - 1u));
        }
    } else {
        glsl_emit_expr(c, idx);
    }
}

static bool glsl_expr_is_shadow_tex(const GlslCtx *c, const X3dIrExpr *tex_e)
{
    const X3dIrModule *m = c->m;
    if (!tex_e || tex_e->type >= m->type_count) return false;
    const X3dIrType *t = &m->types[tex_e->type];
    if (t->is_comparison_sampler) return true;
    if (t->kind == X3D_TYPE_COMBINED_SAMPLER && t->is_depth_tex) return true;
    if (tex_e->kind == X3D_EXPR_VAR && tex_e->u.var_id < m->var_count &&
        c->tex_is_shadow[tex_e->u.var_id]) {
        return true;
    }
    return false;
}

static void glsl_emit_tex_builtin(GlslCtx *c, const X3dIrExpr *e)
{
    const X3dIrModule *m = c->m;
    X3dBuiltinFn fn = e->u.call_builtin.fn;
    uint32_t ac = e->u.call_builtin.arg_count;
    X3dIrExpr **args = e->u.call_builtin.args;
    if (ac == 0u || !args[0] || args[0]->type >= m->type_count) {
        x3d_sb_append(&c->sb, "vec4(0.0)");
        return;
    }

    const X3dIrType *t0 = &m->types[args[0]->type];
    bool is_comb = (t0->kind == X3D_TYPE_COMBINED_SAMPLER);
    bool is_2d_arr = (t0->tex_dim == X3D_TEX_DIM_2D_ARRAY);
    bool is_3d = (t0->tex_dim == X3D_TEX_DIM_3D);
    bool is_cube = (t0->tex_dim == X3D_TEX_DIM_CUBE);
    bool is_shadow_u = glsl_expr_is_shadow_tex(c, args[0]);

    if (fn == X3D_BFN_TEX_SIZE) {
        bool ret_uvec = (e->type < m->type_count && m->types[e->type].kind == X3D_TYPE_VEC &&
                         m->types[e->type].elem_type == m->t_u32);
        uint8_t rcols = (e->type < m->type_count && m->types[e->type].kind == X3D_TYPE_VEC)
                            ? m->types[e->type].cols : 2u;
        bool need_xy_trunc = (is_2d_arr && rcols == 2u);
        if (ret_uvec) { glsl_emit_type_spec(c, e->type); x3d_sb_append_c(&c->sb, '('); }
        if (need_xy_trunc) x3d_sb_append_c(&c->sb, '(');
        if (t0->is_storage_tex) {
            x3d_sb_append(&c->sb, "imageSize(");
            glsl_emit_expr(c, args[0]);
            x3d_sb_append_c(&c->sb, ')');
        } else if (t0->is_multisampled) {
            x3d_sb_append(&c->sb, "textureSize(");
            glsl_emit_expr(c, args[0]);
            x3d_sb_append_c(&c->sb, ')');
        } else {
            x3d_sb_append(&c->sb, "textureSize(");
            glsl_emit_expr(c, args[0]);
            x3d_sb_append(&c->sb, ", int(");
            if (ac >= 2u) glsl_emit_expr(c, args[1]); else x3d_sb_append(&c->sb, "0");
            x3d_sb_append(&c->sb, "))");
        }
        if (need_xy_trunc) x3d_sb_append(&c->sb, ").xy");
        if (ret_uvec) x3d_sb_append_c(&c->sb, ')');
        return;
    }

    if (fn == X3D_BFN_TEX_FETCH) {
        bool want_f32 = (e->type == m->t_f32);
        if (want_f32) x3d_sb_append_c(&c->sb, '(');
        if (t0->is_storage_tex) {
            x3d_sb_append(&c->sb, "imageLoad(");
            glsl_emit_expr(c, args[0]);
            x3d_sb_printf(&c->sb, ", %s(", is_3d ? "ivec3" : "ivec2");
            if (ac >= 2u) glsl_emit_expr(c, args[1]);
            x3d_sb_append(&c->sb, "))");
        } else {
            x3d_sb_append(&c->sb, "texelFetch(");
            glsl_emit_expr(c, args[0]);
            if (is_2d_arr && ac >= 4u) {
                x3d_sb_append(&c->sb, ", ivec3(ivec2(");
                glsl_emit_expr(c, args[1]);
                x3d_sb_append(&c->sb, "), int(");
                glsl_emit_expr(c, args[2]);
                x3d_sb_append(&c->sb, ")), int(");
                glsl_emit_expr(c, args[3]);
                x3d_sb_append(&c->sb, "))");
            } else {
                x3d_sb_printf(&c->sb, ", %s(", (is_3d || is_2d_arr) ? "ivec3" : "ivec2");
                if (ac >= 2u) glsl_emit_expr(c, args[1]);
                x3d_sb_append(&c->sb, "), int(");
                if (ac >= 3u) glsl_emit_expr(c, args[2]); else x3d_sb_append(&c->sb, "0");
                x3d_sb_append(&c->sb, "))");
            }
        }
        if (want_f32) x3d_sb_append(&c->sb, ").x");
        return;
    }

    if (fn == X3D_BFN_TEX_STORE) {
        x3d_sb_append(&c->sb, "imageStore(");
        glsl_emit_expr(c, args[0]);
        if (is_2d_arr && ac >= 4u) {
            x3d_sb_append(&c->sb, ", ivec3(ivec2(");
            glsl_emit_expr(c, args[1]);
            x3d_sb_append(&c->sb, "), int(");
            glsl_emit_expr(c, args[2]);
            x3d_sb_append(&c->sb, ")), ");
            glsl_emit_expr(c, args[3]);
        } else if (ac >= 3u) {
            x3d_sb_printf(&c->sb, ", %s(", is_3d ? "ivec3" : "ivec2");
            glsl_emit_expr(c, args[1]);
            x3d_sb_append(&c->sb, "), ");
            glsl_emit_expr(c, args[2]);
        }
        x3d_sb_append_c(&c->sb, ')');
        return;
    }

    uint32_t cb = is_comb ? 1u : 2u;
    const X3dIrExpr *coord_e = (ac > cb) ? args[cb] : NULL;
    uint8_t coord_cols = (coord_e && coord_e->type < m->type_count &&
                          m->types[coord_e->type].kind == X3D_TYPE_VEC)
                             ? m->types[coord_e->type].cols : 2u;

    /* Shadow comparison sampling */
    if (fn == X3D_BFN_TEX_SAMPLE_CMP || fn == X3D_BFN_TEX_SAMPLE_CMP_LOD ||
        (is_shadow_u && e->type == m->t_f32)) {
        bool use_lod = (fn == X3D_BFN_TEX_SAMPLE_CMP_LOD && !is_cube && !is_2d_arr);
        x3d_sb_printf(&c->sb, "%s(", use_lod ? "textureLod" : "texture");
        glsl_emit_expr(c, args[0]);
        x3d_sb_append(&c->sb, ", ");
        if (is_comb && ac == cb + 1u) {
            glsl_emit_expr(c, coord_e);
        } else if (is_2d_arr && !is_comb && ac >= cb + 3u) {
            x3d_sb_append(&c->sb, "vec4(");
            glsl_emit_expr(c, coord_e);
            x3d_sb_append(&c->sb, ", float(");
            glsl_emit_expr(c, args[cb + 1u]);
            x3d_sb_append(&c->sb, "), float(");
            glsl_emit_expr(c, args[cb + 2u]);
            x3d_sb_append(&c->sb, "))");
        } else if (is_cube || is_2d_arr) {
            if (coord_cols == 4u) {
                glsl_emit_expr(c, coord_e);
            } else {
                x3d_sb_append(&c->sb, "vec4(");
                if (coord_e) glsl_emit_expr(c, coord_e);
                x3d_sb_append(&c->sb, ", float(");
                if (ac > cb + 1u) glsl_emit_expr(c, args[cb + 1u]); else x3d_sb_append(&c->sb, "0.0");
                x3d_sb_append(&c->sb, "))");
            }
        } else {
            if (coord_cols >= 3u && ac == cb + 1u) {
                glsl_emit_expr(c, coord_e);
            } else {
                x3d_sb_append(&c->sb, "vec3(");
                if (coord_e) glsl_emit_expr(c, coord_e);
                x3d_sb_append(&c->sb, ", float(");
                if (ac > cb + 1u) glsl_emit_expr(c, args[cb + 1u]); else x3d_sb_append(&c->sb, "0.0");
                x3d_sb_append(&c->sb, "))");
            }
            if (use_lod) {
                x3d_sb_append(&c->sb, ", float(");
                if (ac > cb + 2u) glsl_emit_expr(c, args[cb + 2u]);
                else if (is_comb && ac == cb + 2u && coord_cols >= 3u) glsl_emit_expr(c, args[cb + 1u]);
                else x3d_sb_append(&c->sb, "0.0");
                x3d_sb_append_c(&c->sb, ')');
            }
        }
        x3d_sb_append_c(&c->sb, ')');
        return;
    }

    bool extract_x = (!is_shadow_u && e->type == m->t_f32);
    if (extract_x) x3d_sb_append_c(&c->sb, '(');

    const char *gfn = "texture";
    if (fn == X3D_BFN_TEX_SAMPLE_LOD) gfn = "textureLod";
    else if (fn == X3D_BFN_TEX_SAMPLE_GRAD) gfn = "textureGrad";
    else if (fn == X3D_BFN_TEX_SAMPLE_PROJ) gfn = "textureProj";
    else if (fn == X3D_BFN_TEX_SAMPLE_PROJ_LOD) gfn = "textureProjLod";

    x3d_sb_printf(&c->sb, "%s(", gfn);
    glsl_emit_expr(c, args[0]);
    x3d_sb_append(&c->sb, ", ");

    uint32_t next_arg = cb + 1u;
    if (is_2d_arr && coord_cols == 2u) {
        x3d_sb_append(&c->sb, "vec3(");
        if (coord_e) glsl_emit_expr(c, coord_e);
        x3d_sb_append(&c->sb, ", float(");
        if (next_arg < ac) glsl_emit_expr(c, args[next_arg++]); else x3d_sb_append(&c->sb, "0.0");
        x3d_sb_append(&c->sb, "))");
    } else {
        if (coord_e) glsl_emit_expr(c, coord_e);
    }

    if (fn == X3D_BFN_TEX_SAMPLE_LOD || fn == X3D_BFN_TEX_SAMPLE_PROJ_LOD) {
        x3d_sb_append(&c->sb, ", float(");
        if (next_arg < ac) glsl_emit_expr(c, args[next_arg]); else x3d_sb_append(&c->sb, "0.0");
        x3d_sb_append_c(&c->sb, ')');
    } else if (fn == X3D_BFN_TEX_SAMPLE_GRAD) {
        x3d_sb_append(&c->sb, ", ");
        if (next_arg < ac) glsl_emit_expr(c, args[next_arg]); else x3d_sb_append(&c->sb, "vec2(0.0)");
        x3d_sb_append(&c->sb, ", ");
        if (next_arg + 1u < ac) glsl_emit_expr(c, args[next_arg + 1u]); else x3d_sb_append(&c->sb, "vec2(0.0)");
    } else if ((fn == X3D_BFN_TEX_SAMPLE_BIAS || (fn == X3D_BFN_TEX_SAMPLE && next_arg < ac)) &&
               c->opts->stage == X3D_STAGE_FRAGMENT) {
        x3d_sb_append(&c->sb, ", float(");
        if (next_arg < ac) glsl_emit_expr(c, args[next_arg]); else x3d_sb_append(&c->sb, "0.0");
        x3d_sb_append_c(&c->sb, ')');
    }
    x3d_sb_append_c(&c->sb, ')');
    if (extract_x) x3d_sb_append(&c->sb, ").x");
}

static void glsl_emit_builtin(GlslCtx *c, const X3dIrExpr *e)
{
    const X3dIrModule *m = c->m;
    X3dBuiltinFn fn = e->u.call_builtin.fn;
    uint32_t ac = e->u.call_builtin.arg_count;
    X3dIrExpr **a = e->u.call_builtin.args;

    if (fn >= X3D_BFN_TEX_SAMPLE && fn <= X3D_BFN_TEX_STORE) {
        glsl_emit_tex_builtin(c, e);
        return;
    }

    const char *direct = NULL;
    switch (fn) {
        case X3D_BFN_SIN: direct = "sin"; break;
        case X3D_BFN_COS: direct = "cos"; break;
        case X3D_BFN_TAN: direct = "tan"; break;
        case X3D_BFN_ASIN: direct = "asin"; break;
        case X3D_BFN_ACOS: direct = "acos"; break;
        case X3D_BFN_ATAN:
        case X3D_BFN_ATAN2: direct = "atan"; break;
        case X3D_BFN_SINH: direct = "sinh"; break;
        case X3D_BFN_COSH: direct = "cosh"; break;
        case X3D_BFN_TANH: direct = "tanh"; break;
        case X3D_BFN_ASINH: direct = "asinh"; break;
        case X3D_BFN_ACOSH: direct = "acosh"; break;
        case X3D_BFN_ATANH: direct = "atanh"; break;
        case X3D_BFN_RADIANS: direct = "radians"; break;
        case X3D_BFN_DEGREES: direct = "degrees"; break;
        case X3D_BFN_POW: direct = "pow"; break;
        case X3D_BFN_EXP: direct = "exp"; break;
        case X3D_BFN_LOG: direct = "log"; break;
        case X3D_BFN_EXP2: direct = "exp2"; break;
        case X3D_BFN_LOG2: direct = "log2"; break;
        case X3D_BFN_SQRT: direct = "sqrt"; break;
        case X3D_BFN_INVERSE_SQRT: direct = "inversesqrt"; break;
        case X3D_BFN_ABS: direct = "abs"; break;
        case X3D_BFN_SIGN: direct = "sign"; break;
        case X3D_BFN_FLOOR: direct = "floor"; break;
        case X3D_BFN_TRUNC: direct = "trunc"; break;
        case X3D_BFN_ROUND: direct = "roundEven"; break;
        case X3D_BFN_CEIL: direct = "ceil"; break;
        case X3D_BFN_FRACT: direct = "fract"; break;
        case X3D_BFN_MOD: direct = "mod"; break;
        case X3D_BFN_MIN: direct = "min"; break;
        case X3D_BFN_MAX: direct = "max"; break;
        case X3D_BFN_CLAMP: direct = "clamp"; break;
        case X3D_BFN_MIX: direct = "mix"; break;
        case X3D_BFN_STEP: direct = "step"; break;
        case X3D_BFN_SMOOTHSTEP: direct = "smoothstep"; break;
        case X3D_BFN_ISNAN: direct = "isnan"; break;
        case X3D_BFN_ISINF: direct = "isinf"; break;
        case X3D_BFN_LENGTH: direct = "length"; break;
        case X3D_BFN_DISTANCE: direct = "distance"; break;
        case X3D_BFN_DOT: direct = "dot"; break;
        case X3D_BFN_CROSS: direct = "cross"; break;
        case X3D_BFN_NORMALIZE: direct = "normalize"; break;
        case X3D_BFN_FACEFORWARD: direct = "faceforward"; break;
        case X3D_BFN_REFLECT: direct = "reflect"; break;
        case X3D_BFN_REFRACT: direct = "refract"; break;
        case X3D_BFN_MATRIX_COMP_MULT: direct = "matrixCompMult"; break;
        case X3D_BFN_OUTER_PRODUCT: direct = "outerProduct"; break;
        case X3D_BFN_TRANSPOSE: direct = "transpose"; break;
        case X3D_BFN_DETERMINANT: direct = "determinant"; break;
        case X3D_BFN_INVERSE: direct = "inverse"; break;
        case X3D_BFN_LESS_THAN: direct = "lessThan"; break;
        case X3D_BFN_LESS_THAN_EQUAL: direct = "lessThanEqual"; break;
        case X3D_BFN_GREATER_THAN: direct = "greaterThan"; break;
        case X3D_BFN_GREATER_THAN_EQUAL: direct = "greaterThanEqual"; break;
        case X3D_BFN_EQUAL_VEC: direct = "equal"; break;
        case X3D_BFN_NOT_EQUAL_VEC: direct = "notEqual"; break;
        case X3D_BFN_ANY: direct = "any"; break;
        case X3D_BFN_ALL: direct = "all"; break;
        case X3D_BFN_NOT_VEC: direct = "not"; break;
        case X3D_BFN_DPDX: direct = "dFdx"; break;
        case X3D_BFN_DPDY: direct = "dFdy"; break;
        case X3D_BFN_FWIDTH: direct = "fwidth"; break;
        case X3D_BFN_FLOAT_BITS_TO_INT: direct = "floatBitsToInt"; break;
        case X3D_BFN_FLOAT_BITS_TO_UINT: direct = "floatBitsToUint"; break;
        case X3D_BFN_INT_BITS_TO_FLOAT: direct = "intBitsToFloat"; break;
        case X3D_BFN_UINT_BITS_TO_FLOAT: direct = "uintBitsToFloat"; break;
        case X3D_BFN_PACK_HALF_2X16:
            direct = (c->is_es || c->needs_modern) ? "packHalf2x16" : "_x3d_pack_half2x16";
            break;
        case X3D_BFN_UNPACK_HALF_2X16:
            direct = (c->is_es || c->needs_modern) ? "unpackHalf2x16" : "_x3d_unpack_half2x16";
            break;
        case X3D_BFN_PACK_UNORM_4X8:   direct = "_x3d_pack_unorm4x8"; break;
        case X3D_BFN_UNPACK_UNORM_4X8: direct = "_x3d_unpack_unorm4x8"; break;
        case X3D_BFN_PACK_SNORM_4X8:   direct = "_x3d_pack_snorm4x8"; break;
        case X3D_BFN_UNPACK_SNORM_4X8: direct = "_x3d_unpack_snorm4x8"; break;
        case X3D_BFN_ATOMIC_ADD: direct = "atomicAdd"; break;
        case X3D_BFN_ATOMIC_MAX: direct = "atomicMax"; break;
        case X3D_BFN_ATOMIC_MIN: direct = "atomicMin"; break;
        case X3D_BFN_ATOMIC_AND: direct = "atomicAnd"; break;
        case X3D_BFN_ATOMIC_OR:  direct = "atomicOr"; break;
        case X3D_BFN_ATOMIC_XOR: direct = "atomicXor"; break;
        case X3D_BFN_ATOMIC_EXCHANGE:
        case X3D_BFN_ATOMIC_STORE: direct = "atomicExchange"; break;
        default: break;
    }

    if (direct) {
        x3d_sb_printf(&c->sb, "%s(", direct);
        for (uint32_t i = 0u; i < ac; ++i) {
            if (i > 0u) x3d_sb_append(&c->sb, ", ");
            glsl_emit_expr(c, a[i]);
        }
        x3d_sb_append_c(&c->sb, ')');
        return;
    }

    switch (fn) {
        case X3D_BFN_FMA:
            x3d_sb_append(&c->sb, "(((");
            if (ac >= 1u) glsl_emit_expr(c, a[0]);
            x3d_sb_append(&c->sb, ") * (");
            if (ac >= 2u) glsl_emit_expr(c, a[1]);
            x3d_sb_append(&c->sb, ")) + (");
            if (ac >= 3u) glsl_emit_expr(c, a[2]);
            x3d_sb_append(&c->sb, "))");
            break;
        case X3D_BFN_ARRAY_LENGTH:
            x3d_sb_append(&c->sb, "uint((");
            if (ac >= 1u) glsl_emit_expr(c, a[0]);
            x3d_sb_append(&c->sb, ").length())");
            break;
        case X3D_BFN_WORKGROUP_BARRIER:
            x3d_sb_append(&c->sb, "_x3d_wg_barrier()");
            break;
        case X3D_BFN_STORAGE_BARRIER:
            x3d_sb_append(&c->sb, "_x3d_storage_barrier()");
            break;
        case X3D_BFN_ATOMIC_LOAD:
            x3d_sb_append(&c->sb, "atomicAdd(");
            if (ac >= 1u) glsl_emit_expr(c, a[0]);
            x3d_sb_printf(&c->sb, ", %s)", (e->type == m->t_i32) ? "0" : "0u");
            break;
        case X3D_BFN_ATOMIC_SUB:
            x3d_sb_append(&c->sb, "atomicAdd(");
            if (ac >= 1u) glsl_emit_expr(c, a[0]);
            if (e->type == m->t_i32) {
                x3d_sb_append(&c->sb, ", -(");
                if (ac >= 2u) glsl_emit_expr(c, a[1]);
                x3d_sb_append(&c->sb, "))");
            } else {
                x3d_sb_append(&c->sb, ", (0u - (");
                if (ac >= 2u) glsl_emit_expr(c, a[1]);
                x3d_sb_append(&c->sb, ")))");
            }
            break;
        default:
            x3d_sb_append(&c->sb, "0");
            break;
    }
}

static void glsl_emit_lvalue(GlslCtx *c, const X3dIrExpr *e)
{
    if (!e) return;
    const X3dIrModule *m = c->m;

    if (e->kind == X3D_EXPR_VAR) {
        glsl_emit_var_ref(c, e->u.var_id, true);
        return;
    }
    if (e->kind == X3D_EXPR_MEMBER && e->u.member.base) {
        const X3dIrExpr *base = e->u.member.base;
        X3dTypeId stid = base->type;
        if (base->kind == X3D_EXPR_VAR && base->u.var_id < m->var_count) {
            const X3dIrVar *bv = &m->vars[base->u.var_id];
            if ((bv->storage == X3D_STORAGE_UNIFORM || bv->storage == X3D_STORAGE_STORAGE) &&
                stid < m->type_count && m->types[stid].kind == X3D_TYPE_STRUCT) {
                x3d_sb_printf(&c->sb, "_x3d_blk_%u.", base->u.var_id);
                if (e->u.member.field_idx < m->types[stid].field_count) {
                    glsl_emit_ident(&c->sb, m->types[stid].fields[e->u.member.field_idx].name,
                                    "_f", e->u.member.field_idx);
                } else {
                    x3d_sb_printf(&c->sb, "_f_%u", e->u.member.field_idx);
                }
                return;
            }
        }
        glsl_emit_lvalue(c, base);
        x3d_sb_append_c(&c->sb, '.');
        if (stid < m->type_count && m->types[stid].kind == X3D_TYPE_STRUCT &&
            e->u.member.field_idx < m->types[stid].field_count) {
            glsl_emit_ident(&c->sb, m->types[stid].fields[e->u.member.field_idx].name,
                            "_f", e->u.member.field_idx);
        } else {
            x3d_sb_printf(&c->sb, "_f_%u", e->u.member.field_idx);
        }
        return;
    }
    if (e->kind == X3D_EXPR_INDEX && e->u.index.base) {
        glsl_emit_lvalue(c, e->u.index.base);
        x3d_sb_append_c(&c->sb, '[');
        glsl_emit_clamped_index(c, e->u.index.index, e->u.index.clamp_len);
        x3d_sb_append_c(&c->sb, ']');
        return;
    }
    if (e->kind == X3D_EXPR_SWIZZLE && e->u.swizzle.base) {
        static const char swz[4] = {'x', 'y', 'z', 'w'};
        glsl_emit_lvalue(c, e->u.swizzle.base);
        x3d_sb_append_c(&c->sb, '.');
        for (uint8_t i = 0u; i < e->u.swizzle.len && i < 4u; ++i) {
            x3d_sb_append_c(&c->sb, swz[e->u.swizzle.comps[i] & 3u]);
        }
        return;
    }
    glsl_emit_expr(c, e);
}

static void glsl_emit_expr(GlslCtx *c, const X3dIrExpr *e)
{
    if (!e) { x3d_sb_append(&c->sb, "0"); return; }
    const X3dIrModule *m = c->m;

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
            glsl_emit_float_lit(&c->sb, e->u.fval);
            break;
        case X3D_EXPR_VAR:
            glsl_emit_var_ref(c, e->u.var_id, false);
            break;
        case X3D_EXPR_MEMBER:
            glsl_emit_lvalue(c, e);
            break;
        case X3D_EXPR_INDEX:
            glsl_emit_expr(c, e->u.index.base);
            x3d_sb_append_c(&c->sb, '[');
            glsl_emit_clamped_index(c, e->u.index.index, e->u.index.clamp_len);
            x3d_sb_append_c(&c->sb, ']');
            break;
        case X3D_EXPR_SWIZZLE: {
            static const char swz[4] = {'x', 'y', 'z', 'w'};
            x3d_sb_append_c(&c->sb, '(');
            glsl_emit_expr(c, e->u.swizzle.base);
            x3d_sb_append(&c->sb, ").");
            for (uint8_t i = 0u; i < e->u.swizzle.len && i < 4u; ++i) {
                x3d_sb_append_c(&c->sb, swz[e->u.swizzle.comps[i] & 3u]);
            }
            break;
        }
        case X3D_EXPR_CONSTRUCT:
            glsl_emit_type_spec(c, e->type);
            x3d_sb_append_c(&c->sb, '(');
            for (uint32_t i = 0u; i < e->u.construct.arg_count; ++i) {
                if (i > 0u) x3d_sb_append(&c->sb, ", ");
                glsl_emit_expr(c, e->u.construct.args[i]);
            }
            x3d_sb_append_c(&c->sb, ')');
            break;
        case X3D_EXPR_CAST:
            glsl_emit_type_spec(c, e->type);
            x3d_sb_append_c(&c->sb, '(');
            glsl_emit_expr(c, e->u.cast.arg);
            x3d_sb_append_c(&c->sb, ')');
            break;
        case X3D_EXPR_UNARY: {
            X3dUnaryOp op = e->u.unary.op;
            if (op == X3D_UNARY_NOT && e->type < m->type_count &&
                m->types[e->type].kind == X3D_TYPE_VEC) {
                x3d_sb_append(&c->sb, "not(");
                glsl_emit_expr(c, e->u.unary.arg);
                x3d_sb_append_c(&c->sb, ')');
                break;
            }
            if (op == X3D_UNARY_NEG) {
                x3d_sb_append(&c->sb, "(-("); glsl_emit_expr(c, e->u.unary.arg); x3d_sb_append(&c->sb, "))");
            } else if (op == X3D_UNARY_NOT) {
                x3d_sb_append(&c->sb, "(!("); glsl_emit_expr(c, e->u.unary.arg); x3d_sb_append(&c->sb, "))");
            } else if (op == X3D_UNARY_BIT_NOT) {
                x3d_sb_append(&c->sb, "(~("); glsl_emit_expr(c, e->u.unary.arg); x3d_sb_append(&c->sb, "))");
            } else if (op == X3D_UNARY_PRE_INC) {
                x3d_sb_append(&c->sb, "(++"); glsl_emit_lvalue(c, e->u.unary.arg); x3d_sb_append_c(&c->sb, ')');
            } else if (op == X3D_UNARY_PRE_DEC) {
                x3d_sb_append(&c->sb, "(--"); glsl_emit_lvalue(c, e->u.unary.arg); x3d_sb_append_c(&c->sb, ')');
            } else if (op == X3D_UNARY_POST_INC) {
                x3d_sb_append_c(&c->sb, '('); glsl_emit_lvalue(c, e->u.unary.arg); x3d_sb_append(&c->sb, "++)");
            } else if (op == X3D_UNARY_POST_DEC) {
                x3d_sb_append_c(&c->sb, '('); glsl_emit_lvalue(c, e->u.unary.arg); x3d_sb_append(&c->sb, "--)");
            }
            break;
        }
        case X3D_EXPR_BINARY: {
            X3dBinaryOp op = e->u.binary.op;
            const X3dIrExpr *lhs = e->u.binary.lhs;
            const X3dIrExpr *rhs = e->u.binary.rhs;
            if (op == X3D_BIN_MOD && lhs && glsl_type_is_float_or_fvec(m, lhs->type)) {
                x3d_sb_append(&c->sb, "(("); glsl_emit_expr(c, lhs);
                x3d_sb_append(&c->sb, ") - ("); glsl_emit_expr(c, rhs);
                x3d_sb_append(&c->sb, ") * trunc(("); glsl_emit_expr(c, lhs);
                x3d_sb_append(&c->sb, ") / ("); glsl_emit_expr(c, rhs);
                x3d_sb_append(&c->sb, ")))");
                break;
            }
            /* WGSL component-wise vector relational operators produce bvecN */
            if (e->type < m->type_count && m->types[e->type].kind == X3D_TYPE_VEC &&
                m->types[e->type].elem_type == m->t_bool) {
                const char *vfn = NULL;
                if (op == X3D_BIN_EQ) vfn = "equal";
                else if (op == X3D_BIN_NE) vfn = "notEqual";
                else if (op == X3D_BIN_LT) vfn = "lessThan";
                else if (op == X3D_BIN_LE) vfn = "lessThanEqual";
                else if (op == X3D_BIN_GT) vfn = "greaterThan";
                else if (op == X3D_BIN_GE) vfn = "greaterThanEqual";
                if (vfn) {
                    x3d_sb_printf(&c->sb, "%s(", vfn);
                    glsl_emit_expr(c, lhs); x3d_sb_append(&c->sb, ", ");
                    glsl_emit_expr(c, rhs); x3d_sb_append_c(&c->sb, ')');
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
                case X3D_BIN_LOGICAL_XOR: op_s = "^^"; break;
                case X3D_BIN_SEQ: op_s = ","; break;
            }
            x3d_sb_append(&c->sb, "((");
            glsl_emit_expr(c, lhs);
            x3d_sb_printf(&c->sb, ") %s (", op_s);
            glsl_emit_expr(c, rhs);
            x3d_sb_append(&c->sb, "))");
            break;
        }
        case X3D_EXPR_SELECT:
            if (e->u.select.cond && e->u.select.cond->type < m->type_count &&
                m->types[e->u.select.cond->type].kind == X3D_TYPE_VEC) {
                if (glsl_type_is_float_or_fvec(m, e->type)) {
                    x3d_sb_append(&c->sb, "mix(");
                    glsl_emit_expr(c, e->u.select.else_e); x3d_sb_append(&c->sb, ", ");
                    glsl_emit_expr(c, e->u.select.then_e); x3d_sb_append(&c->sb, ", ");
                    glsl_emit_expr(c, e->u.select.cond); x3d_sb_append_c(&c->sb, ')');
                } else {
                    static const char swz[4] = {'x', 'y', 'z', 'w'};
                    uint8_t cols = m->types[e->u.select.cond->type].cols;
                    glsl_emit_type_spec(c, e->type);
                    x3d_sb_append_c(&c->sb, '(');
                    for (uint8_t k = 0u; k < cols && k < 4u; ++k) {
                        if (k > 0u) x3d_sb_append(&c->sb, ", ");
                        x3d_sb_append(&c->sb, "(("); glsl_emit_expr(c, e->u.select.cond);
                        x3d_sb_printf(&c->sb, ").%c ? (", swz[k]);
                        glsl_emit_expr(c, e->u.select.then_e);
                        x3d_sb_printf(&c->sb, ").%c : (", swz[k]);
                        glsl_emit_expr(c, e->u.select.else_e);
                        x3d_sb_printf(&c->sb, ").%c)", swz[k]);
                    }
                    x3d_sb_append_c(&c->sb, ')');
                }
            } else {
                x3d_sb_append(&c->sb, "((");
                glsl_emit_expr(c, e->u.select.cond);
                x3d_sb_append(&c->sb, ") ? (");
                glsl_emit_expr(c, e->u.select.then_e);
                x3d_sb_append(&c->sb, ") : (");
                glsl_emit_expr(c, e->u.select.else_e);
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
                X3dTypeId pt = (i < fn->param_count && fn->params[i].var_id < m->var_count)
                                   ? m->vars[fn->params[i].var_id].type : (arg ? arg->type : m->t_f32);
                if (pt < m->type_count && m->types[pt].kind == X3D_TYPE_SAMPLER) {
                    continue;
                }
                if (any_arg) x3d_sb_append(&c->sb, ", ");
                any_arg = true;
                if (i < fn->param_count && fn->params[i].dir != X3D_PARAM_IN) {
                    glsl_emit_lvalue(c, arg);
                } else {
                    glsl_emit_expr(c, arg);
                }
            }
            x3d_sb_append_c(&c->sb, ')');
            break;
        }
        case X3D_EXPR_CALL_BUILTIN:
            glsl_emit_builtin(c, e);
            break;
        default:
            x3d_sb_append(&c->sb, "0");
            break;
    }
}

static const char *glsl_assign_op_str(X3dAssignOp op)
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

static void glsl_emit_assign_inline(GlslCtx *c, X3dAssignOp op, const X3dIrExpr *lhs, const X3dIrExpr *rhs)
{
    const X3dIrModule *m = c->m;
    if (!lhs || !rhs) return;

    if (op == X3D_ASSIGN_MOD && glsl_type_is_float_or_fvec(m, lhs->type)) {
        glsl_emit_lvalue(c, lhs);
        x3d_sb_append(&c->sb, " = ((");
        glsl_emit_expr(c, lhs);
        x3d_sb_append(&c->sb, ") - (");
        glsl_emit_expr(c, rhs);
        x3d_sb_append(&c->sb, ") * trunc((");
        glsl_emit_expr(c, lhs);
        x3d_sb_append(&c->sb, ") / (");
        glsl_emit_expr(c, rhs);
        x3d_sb_append(&c->sb, ")))");
        return;
    }

    if (lhs->kind == X3D_EXPR_VAR && lhs->u.var_id < m->var_count &&
        m->vars[lhs->u.var_id].builtin == X3D_BUILTIN_SAMPLE_MASK &&
        rhs->type == m->t_u32) {
        x3d_sb_append(&c->sb, "gl_SampleMask[0] = int(");
        glsl_emit_expr(c, rhs);
        x3d_sb_append_c(&c->sb, ')');
        return;
    }

    glsl_emit_lvalue(c, lhs);
    x3d_sb_printf(&c->sb, " %s ", glsl_assign_op_str(op));
    glsl_emit_expr(c, rhs);
}

static void glsl_emit_stmt(GlslCtx *c, const X3dIrStmt *s, bool is_entry_void)
{
    if (!s) return;
    const X3dIrModule *m = c->m;

    switch (s->kind) {
        case X3D_STMT_BLOCK:
            glsl_indent(c);
            x3d_sb_append(&c->sb, "{\n");
            c->indent++;
            for (uint32_t i = 0u; i < s->u.block.count; ++i) {
                glsl_emit_stmt(c, s->u.block.stmts[i], is_entry_void);
            }
            c->indent--;
            glsl_indent(c);
            x3d_sb_append(&c->sb, "}\n");
            break;

        case X3D_STMT_VAR_DECL: {
            X3dVarId vid = s->u.var_decl.var_id;
            if (vid >= m->var_count) break;
            const X3dIrVar *v = &m->vars[vid];
            glsl_indent(c);
            if (!c->var_emitted[vid]) {
                c->var_emitted[vid] = true;
                if (v->is_const && s->u.var_decl.init) x3d_sb_append(&c->sb, "const ");
                glsl_emit_base_type(c, v->type, false);
                x3d_sb_append_c(&c->sb, ' ');
                glsl_emit_local_name(&c->sb, m, vid);
                glsl_emit_array_suffix(c, v->type);
                if (s->u.var_decl.init) {
                    x3d_sb_append(&c->sb, " = ");
                    glsl_emit_expr(c, s->u.var_decl.init);
                }
            } else if (s->u.var_decl.init) {
                glsl_emit_local_name(&c->sb, m, vid);
                x3d_sb_append(&c->sb, " = ");
                glsl_emit_expr(c, s->u.var_decl.init);
            }
            x3d_sb_append(&c->sb, ";\n");
            break;
        }

        case X3D_STMT_ASSIGN:
            glsl_indent(c);
            glsl_emit_assign_inline(c, s->u.assign.op, s->u.assign.lhs, s->u.assign.rhs);
            x3d_sb_append(&c->sb, ";\n");
            break;

        case X3D_STMT_IF:
            glsl_indent(c);
            x3d_sb_append(&c->sb, "if (");
            glsl_emit_expr(c, s->u.if_s.cond);
            x3d_sb_append(&c->sb, ")\n");
            if (s->u.if_s.then_s && s->u.if_s.then_s->kind == X3D_STMT_BLOCK) {
                glsl_emit_stmt(c, s->u.if_s.then_s, is_entry_void);
            } else {
                c->indent++;
                glsl_emit_stmt(c, s->u.if_s.then_s, is_entry_void);
                c->indent--;
            }
            if (s->u.if_s.else_s) {
                glsl_indent(c);
                x3d_sb_append(&c->sb, "else\n");
                if (s->u.if_s.else_s->kind == X3D_STMT_BLOCK || s->u.if_s.else_s->kind == X3D_STMT_IF) {
                    glsl_emit_stmt(c, s->u.if_s.else_s, is_entry_void);
                } else {
                    c->indent++;
                    glsl_emit_stmt(c, s->u.if_s.else_s, is_entry_void);
                    c->indent--;
                }
            }
            break;

        case X3D_STMT_FOR: {
            const X3dIrStmt *init = s->u.for_s.init;
            bool wrap_block = (init && init->kind == X3D_STMT_BLOCK);
            if (wrap_block) {
                glsl_indent(c);
                x3d_sb_append(&c->sb, "{\n");
                c->indent++;
                glsl_emit_stmt(c, init, is_entry_void);
            }
            glsl_indent(c);
            x3d_sb_append(&c->sb, "for (");
            if (init && !wrap_block) {
                if (init->kind == X3D_STMT_VAR_DECL && init->u.var_decl.var_id < m->var_count) {
                    X3dVarId vid = init->u.var_decl.var_id;
                    c->var_emitted[vid] = true;
                    glsl_emit_base_type(c, m->vars[vid].type, false);
                    x3d_sb_append_c(&c->sb, ' ');
                    glsl_emit_local_name(&c->sb, m, vid);
                    glsl_emit_array_suffix(c, m->vars[vid].type);
                    if (init->u.var_decl.init) {
                        x3d_sb_append(&c->sb, " = ");
                        glsl_emit_expr(c, init->u.var_decl.init);
                    }
                } else if (init->kind == X3D_STMT_ASSIGN) {
                    glsl_emit_assign_inline(c, init->u.assign.op, init->u.assign.lhs, init->u.assign.rhs);
                } else if (init->kind == X3D_STMT_EXPR) {
                    glsl_emit_expr(c, init->u.expr_s.expr);
                }
            }
            x3d_sb_append(&c->sb, "; ");
            if (s->u.for_s.cond) glsl_emit_expr(c, s->u.for_s.cond);
            x3d_sb_append(&c->sb, "; ");
            if (s->u.for_s.step) glsl_emit_expr(c, s->u.for_s.step);
            x3d_sb_append(&c->sb, ")\n");
            if (s->u.for_s.body && s->u.for_s.body->kind == X3D_STMT_BLOCK) {
                glsl_emit_stmt(c, s->u.for_s.body, is_entry_void);
            } else {
                c->indent++;
                glsl_emit_stmt(c, s->u.for_s.body, is_entry_void);
                c->indent--;
            }
            if (wrap_block) {
                c->indent--;
                glsl_indent(c);
                x3d_sb_append(&c->sb, "}\n");
            }
            break;
        }

        case X3D_STMT_WHILE:
            glsl_indent(c);
            x3d_sb_append(&c->sb, "while (");
            glsl_emit_expr(c, s->u.loop_s.cond);
            x3d_sb_append(&c->sb, ")\n");
            if (s->u.loop_s.body && s->u.loop_s.body->kind == X3D_STMT_BLOCK) {
                glsl_emit_stmt(c, s->u.loop_s.body, is_entry_void);
            } else {
                c->indent++;
                glsl_emit_stmt(c, s->u.loop_s.body, is_entry_void);
                c->indent--;
            }
            break;

        case X3D_STMT_DO_WHILE:
            glsl_indent(c);
            x3d_sb_append(&c->sb, "do\n");
            if (s->u.loop_s.body && s->u.loop_s.body->kind == X3D_STMT_BLOCK) {
                glsl_emit_stmt(c, s->u.loop_s.body, is_entry_void);
            } else {
                c->indent++;
                glsl_emit_stmt(c, s->u.loop_s.body, is_entry_void);
                c->indent--;
            }
            glsl_indent(c);
            x3d_sb_append(&c->sb, "while (");
            glsl_emit_expr(c, s->u.loop_s.cond);
            x3d_sb_append(&c->sb, ");\n");
            break;

        case X3D_STMT_SWITCH: {
            bool is_u32 = (s->u.switch_s.selector && s->u.switch_s.selector->type == m->t_u32);
            glsl_indent(c);
            x3d_sb_append(&c->sb, "switch (");
            glsl_emit_expr(c, s->u.switch_s.selector);
            x3d_sb_append(&c->sb, ") {\n");
            c->indent++;
            for (uint32_t i = 0u; i < s->u.switch_s.case_count; ++i) {
                const X3dIrSwitchCase *sc = &s->u.switch_s.cases[i];
                glsl_indent(c);
                if (sc->is_default) {
                    x3d_sb_append(&c->sb, "default:\n");
                } else if (is_u32) {
                    x3d_sb_printf(&c->sb, "case %uu:\n", (unsigned)(uint32_t)sc->value);
                } else {
                    x3d_sb_printf(&c->sb, "case %d:\n", (int)sc->value);
                }
                if (sc->body && sc->body->kind == X3D_STMT_BLOCK && sc->body->u.block.count > 0u) {
                    glsl_emit_stmt(c, sc->body, is_entry_void);
                }
            }
            c->indent--;
            glsl_indent(c);
            x3d_sb_append(&c->sb, "}\n");
            break;
        }

        case X3D_STMT_BREAK:
            glsl_indent(c);
            x3d_sb_append(&c->sb, "break;\n");
            break;
        case X3D_STMT_CONTINUE:
            glsl_indent(c);
            x3d_sb_append(&c->sb, "continue;\n");
            break;
        case X3D_STMT_DISCARD:
            glsl_indent(c);
            x3d_sb_append(&c->sb, "discard;\n");
            break;
        case X3D_STMT_RETURN:
            glsl_indent(c);
            if (s->u.ret.value && !is_entry_void) {
                x3d_sb_append(&c->sb, "return ");
                glsl_emit_expr(c, s->u.ret.value);
                x3d_sb_append(&c->sb, ";\n");
            } else {
                x3d_sb_append(&c->sb, "return;\n");
            }
            break;
        case X3D_STMT_EXPR:
            if (s->u.expr_s.expr) {
                glsl_indent(c);
                glsl_emit_expr(c, s->u.expr_s.expr);
                x3d_sb_append(&c->sb, ";\n");
            }
            break;
    }
}

static void glsl_emit_func_sig(GlslCtx *c, X3dFuncId fid, const X3dIrFunc *fn, bool is_entry_impl)
{
    const X3dIrModule *m = c->m;
    glsl_emit_type_spec(c, fn->return_type);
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
        if (pv->type < m->type_count && m->types[pv->type].kind == X3D_TYPE_SAMPLER) {
            continue;
        }
        if (any_p) x3d_sb_append(&c->sb, ", ");
        any_p = true;
        if (fn->params[i].dir == X3D_PARAM_OUT) x3d_sb_append(&c->sb, "out ");
        else if (fn->params[i].dir == X3D_PARAM_INOUT) x3d_sb_append(&c->sb, "inout ");
        if (c->is_es && glsl_unwrapped_is_opaque(m, pv->type)) {
            x3d_sb_append(&c->sb, "highp ");
        }
        glsl_emit_base_type(c, pv->type, false);
        x3d_sb_append_c(&c->sb, ' ');
        glsl_emit_local_name(&c->sb, m, pid);
        glsl_emit_array_suffix(c, pv->type);
    }
    x3d_sb_append_c(&c->sb, ')');
}

static void glsl_emit_func_def(GlslCtx *c, X3dFuncId fid, const X3dIrFunc *fn, bool is_entry_impl)
{
    const X3dIrModule *m = c->m;
    glsl_emit_func_sig(c, fid, fn, is_entry_impl);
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
            glsl_indent(c);
            glsl_emit_base_type(c, lv->type, false);
            x3d_sb_append_c(&c->sb, ' ');
            glsl_emit_local_name(&c->sb, m, lid);
            glsl_emit_array_suffix(c, lv->type);
            if (lv->init_expr) {
                x3d_sb_append(&c->sb, " = ");
                glsl_emit_expr(c, lv->init_expr);
            }
            x3d_sb_append(&c->sb, ";\n");
        }
    }

    bool entry_void = is_entry_impl && (fn->return_type == m->t_void);
    if (fn->body && fn->body->kind == X3D_STMT_BLOCK) {
        for (uint32_t i = 0u; i < fn->body->u.block.count; ++i) {
            glsl_emit_stmt(c, fn->body->u.block.stmts[i], entry_void);
        }
    } else if (fn->body) {
        glsl_emit_stmt(c, fn->body, entry_void);
    }

    c->indent = 0u;
    x3d_sb_append(&c->sb, "}\n");
}

X3dStatus x3d_emit_glsl(const X3dIrModule *m, const X3dCompileOptions *opts,
                        const X3dShaderReflection *refl, const X3dAllocator *out_alloc,
                        X3dCompileResult *out_res)
{
    if (!m || !opts || !refl || !out_res) return X3D_ERR_INVALID_ARG;
    if (m->entry_func >= m->func_count) return X3D_ERR_COMPILE;

    X3dAllocator al = (out_alloc && out_alloc->alloc) ? *out_alloc : x3d_default_allocator();
    X3dArena scratch;
    x3d_arena_init(&scratch, &al, 8192u);

    GlslCtx c;
    memset(&c, 0, sizeof(c));
    c.m = m;
    c.opts = opts;
    c.refl = refl;
    c.is_es = (opts->target_lang == X3D_TARGET_GLSL_ES3);
    c.needs_modern = (opts->stage == X3D_STAGE_COMPUTE);
    x3d_sb_init(&c.sb, &al);

    c.type_state    = (uint8_t *)x3d_arena_alloc(&scratch, m->type_count ? m->type_count : 1u, 1u);
    c.type_used_val = (bool *)x3d_arena_alloc(&scratch, (m->type_count ? m->type_count : 1u) * sizeof(bool), 1u);
    c.var_has_decl  = (bool *)x3d_arena_alloc(&scratch, (m->var_count ? m->var_count : 1u) * sizeof(bool), 1u);
    c.var_emitted   = (bool *)x3d_arena_alloc(&scratch, (m->var_count ? m->var_count : 1u) * sizeof(bool), 1u);
    c.tex_is_shadow = (bool *)x3d_arena_alloc(&scratch, (m->var_count ? m->var_count : 1u) * sizeof(bool), 1u);
    if (!c.type_state || !c.type_used_val || !c.var_has_decl || !c.var_emitted || !c.tex_is_shadow) {
        x3d_sb_free(&c.sb);
        x3d_arena_destroy(&scratch);
        return X3D_ERR_NOMEM;
    }

    memcpy(out_res->entry_name, "main", 5u);

    /* Pre-scan types, globals, and functions */
    for (uint32_t ti = 0u; ti < m->type_count; ++ti) {
        if (m->types[ti].kind == X3D_TYPE_ATOMIC || m->types[ti].is_storage_tex) {
            c.needs_modern = true;
        }
    }
    for (uint32_t i = 0u; i < m->global_count; ++i) {
        X3dVarId gid = m->globals[i];
        if (gid >= m->var_count) continue;
        const X3dIrVar *v = &m->vars[gid];
        if (v->storage == X3D_STORAGE_STORAGE || v->storage == X3D_STORAGE_WORKGROUP) {
            c.needs_modern = true;
        }
        if (v->storage == X3D_STORAGE_UNIFORM || v->storage == X3D_STORAGE_STORAGE) {
            const X3dIrType *bty = (v->type < m->type_count) ? &m->types[v->type] : NULL;
            if (bty && bty->kind == X3D_TYPE_STRUCT) {
                for (uint32_t fi = 0u; fi < bty->field_count; ++fi) {
                    glsl_mark_val_type(&c, bty->fields[fi].type);
                }
            } else {
                glsl_mark_val_type(&c, v->type);
            }
        } else if (!glsl_unwrapped_is_opaque(m, v->type)) {
            glsl_mark_val_type(&c, v->type);
        }
        if (v->init_expr) glsl_scan_expr(&c, v->init_expr);
    }
    for (uint32_t fi = 0u; fi < m->func_count; ++fi) {
        const X3dIrFunc *fn = &m->funcs[fi];
        glsl_mark_val_type(&c, fn->return_type);
        for (uint32_t pi = 0u; pi < fn->param_count; ++pi) {
            if (fn->params[pi].var_id < m->var_count) {
                glsl_mark_val_type(&c, m->vars[fn->params[pi].var_id].type);
            }
        }
        for (uint32_t li = 0u; li < fn->local_count; ++li) {
            if (fn->locals[li] < m->var_count) {
                glsl_mark_val_type(&c, m->vars[fn->locals[li]].type);
            }
        }
        glsl_scan_stmt(&c, fn->body);
    }

    /* Emit GLSL version & precision header */
    if (c.is_es) {
        x3d_sb_printf(&c.sb, "#version %s\n", c.needs_modern ? "310 es" : "300 es");
        x3d_sb_append(&c.sb, "precision highp float;\nprecision highp int;\n\n");
    } else {
        x3d_sb_printf(&c.sb, "#version %s\n\n", c.needs_modern ? "430 core" : "330 core");
    }

    if (opts->stage == X3D_STAGE_COMPUTE) {
        uint32_t wx = refl->workgroup_size[0] ? refl->workgroup_size[0] : 1u;
        uint32_t wy = refl->workgroup_size[1] ? refl->workgroup_size[1] : 1u;
        uint32_t wz = refl->workgroup_size[2] ? refl->workgroup_size[2] : 1u;
        x3d_sb_printf(&c.sb, "layout(local_size_x = %uu, local_size_y = %uu, local_size_z = %uu) in;\n\n",
                      wx, wy, wz);
    }

    glsl_emit_preamble_helpers(&c);

    for (uint32_t ti = 0u; ti < m->type_count; ++ti) {
        if (m->types[ti].kind == X3D_TYPE_STRUCT) {
            glsl_emit_struct_def(&c, ti);
        }
    }
    glsl_emit_globals(&c);
    x3d_sb_append_c(&c.sb, '\n');

    /* Helper function prototypes & definitions */
    for (uint32_t fi = 0u; fi < m->func_count; ++fi) {
        if (fi == m->entry_func) continue;
        glsl_emit_func_sig(&c, fi, &m->funcs[fi], false);
        x3d_sb_append(&c.sb, ";\n");
    }
    for (uint32_t fi = 0u; fi < m->func_count; ++fi) {
        if (fi == m->entry_func) continue;
        glsl_emit_func_def(&c, fi, &m->funcs[fi], false);
    }
    const X3dIrFunc *ef = &m->funcs[m->entry_func];
    glsl_emit_func_def(&c, m->entry_func, ef, true);
    x3d_sb_append_c(&c.sb, '\n');

    /* Emit GLSL `void main()` wrapper */
    x3d_sb_append(&c.sb, "void main()\n{\n    ");
    if (ef->return_type != m->t_void) {
        glsl_emit_type_spec(&c, ef->return_type);
        x3d_sb_append(&c.sb, " _eret = ");
    }
    x3d_sb_append(&c.sb, "_x3d_entry_impl(");
    bool any_ep_arg = false;
    for (uint32_t p = 0u; p < ef->param_count; ++p) {
        X3dVarId pid = ef->params[p].var_id;
        if (pid < m->var_count && pid < m->var_count &&
            m->vars[pid].type < m->type_count && m->types[m->vars[pid].type].kind == X3D_TYPE_SAMPLER) {
            continue;
        }
        if (any_ep_arg) x3d_sb_append(&c.sb, ", ");
        any_ep_arg = true;
        glsl_emit_var_ref(&c, pid, false);
    }
    x3d_sb_append(&c.sb, ");\n");

    if (ef->return_type != m->t_void && m->types[ef->return_type].kind == X3D_TYPE_VEC) {
        if (opts->stage == X3D_STAGE_VERTEX) {
            x3d_sb_append(&c.sb, "    gl_Position = _eret;\n");
        } else if (opts->stage == X3D_STAGE_FRAGMENT) {
            for (uint32_t i = 0u; i < m->global_count; ++i) {
                X3dVarId gid = m->globals[i];
                if (m->vars[gid].storage == X3D_STORAGE_STAGE_OUT && m->vars[gid].location == 0) {
                    x3d_sb_append(&c.sb, "    ");
                    glsl_emit_stage_var_name(&c, gid, &m->vars[gid]);
                    x3d_sb_append(&c.sb, " = _eret;\n");
                    break;
                }
            }
        }
    }

    if (opts->stage == X3D_STAGE_VERTEX) {
        if (opts->flip_ndc_y) {
            x3d_sb_append(&c.sb, "    gl_Position.y = -gl_Position.y;\n");
        }
        if (opts->remap_depth_zero_to_one) {
            x3d_sb_append(&c.sb, "    gl_Position.z = 0.5 * (gl_Position.z + gl_Position.w);\n");
        }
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
