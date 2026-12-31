/* xuper3d | IR Validation, Recursion Detection & WebGL/WebGPU Safety Lowering | 2026-12-31
 * @link: https://shezw.com | @author: shezw | @email: hello@shezw.com */
#include "xuper3d/x3d_ir.h"
#include <inttypes.h>
#include <string.h>

/* Note on clip-space transforms (`opts->remap_depth_zero_to_one` and `opts->flip_ndc_y`):
 * `X3D_BUILTIN_POSITION` stays canonical in the IR so backend emitters (`emit_msl`,
 * `emit_spirv`, `emit_glsl`) apply clip-space Y/Z adjustments once at the entry epilogue
 * without double-application. */

typedef struct {
    X3dIrModule             *m;
    const X3dCompileOptions *opts;
    X3dStatus                status;
    uint8_t                 *call_adj; /* func_count * func_count adjacency matrix */
    X3dFuncId                cur_func;
} ValCtx;

static void val_error(ValCtx *ctx, X3dStatus code, uint32_t line, const char *msg)
{
    if (ctx->status == X3D_OK) ctx->status = code;
    if (line > 0u) {
        x3d_sb_printf(&ctx->m->diagnostics, "IR validation:%u: error: %s\n", line, msg);
    } else {
        x3d_sb_printf(&ctx->m->diagnostics, "IR validation: error: %s\n", msg);
    }
}

static bool eval_const_int64(const X3dIrModule *m, const X3dIrExpr *e, int64_t *out_val, int depth)
{
    if (!e || depth > 16) return false;
    switch (e->kind) {
        case X3D_EXPR_LIT_INT:
            *out_val = (int64_t)e->u.ival;
            return true;
        case X3D_EXPR_LIT_UINT:
            *out_val = (int64_t)e->u.uval;
            return true;
        case X3D_EXPR_UNARY:
            if (e->u.unary.op == X3D_UNARY_NEG) {
                int64_t v = 0;
                if (eval_const_int64(m, e->u.unary.arg, &v, depth + 1)) {
                    *out_val = -v;
                    return true;
                }
            }
            return false;
        case X3D_EXPR_CAST:
            if (e->type == m->t_i32 || e->type == m->t_u32) {
                return eval_const_int64(m, e->u.cast.arg, out_val, depth + 1);
            }
            return false;
        case X3D_EXPR_VAR:
            if (e->u.var_id < m->var_count) {
                const X3dIrVar *v = &m->vars[e->u.var_id];
                if (v->is_const && v->init_expr) {
                    return eval_const_int64(m, v->init_expr, out_val, depth + 1);
                }
            }
            return false;
        default:
            return false;
    }
}

static void walk_expr(ValCtx *ctx, X3dIrExpr *e)
{
    if (!e || ctx->status != X3D_OK) return;
    X3dIrModule *m = ctx->m;

    switch (e->kind) {
        case X3D_EXPR_LIT_BOOL:
        case X3D_EXPR_LIT_INT:
        case X3D_EXPR_LIT_UINT:
        case X3D_EXPR_LIT_FLOAT:
        case X3D_EXPR_VAR:
            break;

        case X3D_EXPR_SWIZZLE:
            walk_expr(ctx, e->u.swizzle.base);
            if (e->u.swizzle.base && e->u.swizzle.base->type < m->type_count) {
                const X3dIrType *bt = &m->types[e->u.swizzle.base->type];
                if (bt->kind == X3D_TYPE_VEC) {
                    for (uint8_t i = 0u; i < e->u.swizzle.len; ++i) {
                        if (e->u.swizzle.comps[i] >= bt->cols) {
                            val_error(ctx, X3D_ERR_COMPILE, e->line, "vector swizzle component out of range");
                            return;
                        }
                    }
                }
            }
            break;

        case X3D_EXPR_MEMBER:
            walk_expr(ctx, e->u.member.base);
            break;

        case X3D_EXPR_INDEX: {
            walk_expr(ctx, e->u.index.base);
            walk_expr(ctx, e->u.index.index);
            if (ctx->status != X3D_OK || !e->u.index.base || e->u.index.base->type >= m->type_count) break;

            const X3dIrType *bt = &m->types[e->u.index.base->type];
            uint32_t bound_len = 0u;
            bool is_runtime_arr = false;
            if (bt->kind == X3D_TYPE_ARRAY) {
                bound_len = bt->array_len;
            } else if (bt->kind == X3D_TYPE_VEC || bt->kind == X3D_TYPE_MAT) {
                bound_len = bt->cols;
            } else if (bt->kind == X3D_TYPE_RUNTIME_ARRAY) {
                is_runtime_arr = true;
            }

            int64_t const_idx = 0;
            bool is_const = eval_const_int64(m, e->u.index.index, &const_idx, 0);
            if (is_const) {
                if (const_idx < 0 || (!is_runtime_arr && bound_len > 0u && const_idx >= (int64_t)bound_len)) {
                    if (ctx->status == X3D_OK) ctx->status = X3D_ERR_COMPILE;
                    x3d_sb_printf(&m->diagnostics,
                                  "IR validation:%u: error: static index %" PRId64 " out of bounds [0, %u)\n",
                                  e->line, const_idx, bound_len);
                    return;
                }
                e->u.index.clamp_len = 0u;
            } else if (ctx->opts->clamp_array_indices && bound_len > 0u) {
                e->u.index.clamp_len = bound_len;
            }
            break;
        }

        case X3D_EXPR_CONSTRUCT:
            for (uint32_t i = 0u; i < e->u.construct.arg_count; ++i) {
                walk_expr(ctx, e->u.construct.args[i]);
            }
            break;

        case X3D_EXPR_CAST:
            walk_expr(ctx, e->u.cast.arg);
            break;

        case X3D_EXPR_UNARY:
            walk_expr(ctx, e->u.unary.arg);
            break;

        case X3D_EXPR_BINARY:
            walk_expr(ctx, e->u.binary.lhs);
            walk_expr(ctx, e->u.binary.rhs);
            break;

        case X3D_EXPR_SELECT:
            walk_expr(ctx, e->u.select.cond);
            walk_expr(ctx, e->u.select.then_e);
            walk_expr(ctx, e->u.select.else_e);
            break;

        case X3D_EXPR_CALL_FUNC: {
            X3dFuncId callee = e->u.call_func.func_id;
            if (callee >= m->func_count) {
                val_error(ctx, X3D_ERR_COMPILE, e->line, "call to invalid function ID");
                return;
            }
            if (ctx->cur_func < m->func_count && ctx->call_adj) {
                ctx->call_adj[(size_t)ctx->cur_func * m->func_count + callee] = 1u;
            }
            for (uint32_t i = 0u; i < e->u.call_func.arg_count; ++i) {
                walk_expr(ctx, e->u.call_func.args[i]);
            }
            break;
        }

        case X3D_EXPR_CALL_BUILTIN:
            for (uint32_t i = 0u; i < e->u.call_builtin.arg_count; ++i) {
                walk_expr(ctx, e->u.call_builtin.args[i]);
            }
            break;
    }
}

static void walk_stmt(ValCtx *ctx, X3dIrStmt *s)
{
    if (!s || ctx->status != X3D_OK) return;
    X3dIrModule *m = ctx->m;

    switch (s->kind) {
        case X3D_STMT_BLOCK:
            for (uint32_t i = 0u; i < s->u.block.count; ++i) {
                walk_stmt(ctx, s->u.block.stmts[i]);
            }
            break;

        case X3D_STMT_VAR_DECL: {
            if (s->u.var_decl.var_id >= m->var_count) {
                val_error(ctx, X3D_ERR_COMPILE, s->line, "local declaration references invalid var ID");
                return;
            }
            X3dIrVar *v = &m->vars[s->u.var_decl.var_id];
            if (s->u.var_decl.init) {
                walk_expr(ctx, s->u.var_decl.init);
            } else if (v->init_expr) {
                s->u.var_decl.init = v->init_expr;
                walk_expr(ctx, s->u.var_decl.init);
            } else if (ctx->opts->zero_init_locals) {
                X3dIrExpr *zero = x3d_ir_zero_expr(m, v->type, s->line);
                if (zero) {
                    s->u.var_decl.init = zero;
                    v->init_expr = zero;
                }
            }
            break;
        }

        case X3D_STMT_ASSIGN:
            walk_expr(ctx, s->u.assign.lhs);
            walk_expr(ctx, s->u.assign.rhs);
            break;

        case X3D_STMT_IF:
            walk_expr(ctx, s->u.if_s.cond);
            walk_stmt(ctx, s->u.if_s.then_s);
            walk_stmt(ctx, s->u.if_s.else_s);
            break;

        case X3D_STMT_FOR:
            walk_stmt(ctx, s->u.for_s.init);
            walk_expr(ctx, s->u.for_s.cond);
            walk_expr(ctx, s->u.for_s.step);
            walk_stmt(ctx, s->u.for_s.body);
            break;

        case X3D_STMT_WHILE:
        case X3D_STMT_DO_WHILE:
            walk_expr(ctx, s->u.loop_s.cond);
            walk_stmt(ctx, s->u.loop_s.body);
            break;

        case X3D_STMT_SWITCH:
            walk_expr(ctx, s->u.switch_s.selector);
            for (uint32_t i = 0u; i < s->u.switch_s.case_count; ++i) {
                walk_stmt(ctx, s->u.switch_s.cases[i].body);
            }
            break;

        case X3D_STMT_DISCARD:
            if (ctx->opts->stage != X3D_STAGE_FRAGMENT) {
                val_error(ctx, X3D_ERR_COMPILE, s->line, "'discard' is only allowed in fragment shaders");
            }
            break;

        case X3D_STMT_RETURN:
            walk_expr(ctx, s->u.ret.value);
            break;

        case X3D_STMT_EXPR:
            walk_expr(ctx, s->u.expr_s.expr);
            break;

        case X3D_STMT_BREAK:
        case X3D_STMT_CONTINUE:
            break;
    }
}

static bool detect_cycle_dfs(const X3dIrModule *m, const uint8_t *adj, uint8_t *color, uint32_t u, X3dFuncId *out_cycle_fn)
{
    color[u] = 1u; /* visiting */
    uint32_t n = m->func_count;
    for (uint32_t v = 0u; v < n; ++v) {
        if (!adj[(size_t)u * n + v]) continue;
        if (color[v] == 1u) {
            *out_cycle_fn = v;
            return true;
        }
        if (color[v] == 0u && detect_cycle_dfs(m, adj, color, v, out_cycle_fn)) {
            return true;
        }
    }
    color[u] = 2u; /* visited */
    return false;
}

static uint32_t type_location_slots(const X3dIrModule *m, X3dTypeId tid)
{
    if (tid >= m->type_count) return 1u;
    const X3dIrType *ty = &m->types[tid];
    if (ty->kind == X3D_TYPE_MAT) {
        return ty->cols ? (uint32_t)ty->cols : 1u;
    }
    if (ty->kind == X3D_TYPE_ARRAY) {
        uint32_t len = ty->array_len ? ty->array_len : 1u;
        return len * type_location_slots(m, ty->elem_type);
    }
    return 1u;
}

X3dStatus x3d_validate_and_lower_ir(X3dIrModule *m, const X3dCompileOptions *opts)
{
    if (!m || !opts) return X3D_ERR_INVALID_ARG;

    if (m->entry_func == X3D_INVALID_ID || m->entry_func >= m->func_count) {
        x3d_sb_printf(&m->diagnostics, "IR validation: error: missing shader entry function\n");
        return X3D_ERR_COMPILE;
    }

    const X3dIrFunc *entry = &m->funcs[m->entry_func];
    if (!entry->is_entry || entry->entry_stage != opts->stage) {
        x3d_sb_printf(&m->diagnostics, "IR validation: error: entry function '%s' does not match requested shader stage\n",
                      entry->name ? entry->name : "<unnamed>");
        return X3D_ERR_COMPILE;
    }
    if (!entry->body) {
        x3d_sb_printf(&m->diagnostics, "IR validation: error: entry function '%s' has no body\n",
                      entry->name ? entry->name : "<unnamed>");
        return X3D_ERR_COMPILE;
    }
    if (opts->stage == X3D_STAGE_COMPUTE) {
        if (entry->workgroup_size[0] == 0u ||
            entry->workgroup_size[1] == 0u ||
            entry->workgroup_size[2] == 0u) {
            x3d_sb_printf(&m->diagnostics, "IR validation: error: compute shader requires positive workgroup_size\n");
            return X3D_ERR_COMPILE;
        }
    }

    ValCtx ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.m = m;
    ctx.opts = opts;
    ctx.status = X3D_OK;
    ctx.cur_func = X3D_INVALID_ID;

    uint32_t fn_count = m->func_count;
    if (fn_count > 0u) {
        ctx.call_adj = (uint8_t *)x3d_arena_alloc(m->arena, (size_t)fn_count * fn_count, 1u);
    }

    /* Validate global variable initializers & zero-init uninitialized module-private vars if requested */
    for (uint32_t i = 0u; i < m->global_count; ++i) {
        X3dVarId gid = m->globals[i];
        if (gid >= m->var_count) continue;
        X3dIrVar *gv = &m->vars[gid];
        if (gv->init_expr) {
            walk_expr(&ctx, gv->init_expr);
            if (ctx.status != X3D_OK) return ctx.status;
        } else if (opts->zero_init_locals && gv->storage == X3D_STORAGE_PRIVATE && !gv->is_const) {
            gv->init_expr = x3d_ir_zero_expr(m, gv->type, 0u);
        }
    }

    /* Walk every function body for OOB index checks/clamping, local zero-init, and call graph */
    for (uint32_t fi = 0u; fi < fn_count; ++fi) {
        ctx.cur_func = fi;
        walk_stmt(&ctx, m->funcs[fi].body);
        if (ctx.status != X3D_OK) return ctx.status;
    }

    /* Detect direct or indirect recursion across the call graph */
    if (fn_count > 0u && ctx.call_adj) {
        uint8_t *color = (uint8_t *)x3d_arena_alloc(m->arena, fn_count, 1u);
        X3dFuncId cyc = X3D_INVALID_ID;
        for (uint32_t fi = 0u; fi < fn_count; ++fi) {
            if (color[fi] == 0u && detect_cycle_dfs(m, ctx.call_adj, color, fi, &cyc)) {
                const char *cname = (cyc < fn_count && m->funcs[cyc].name) ? m->funcs[cyc].name : "<func>";
                x3d_sb_printf(&m->diagnostics,
                              "IR validation: error: direct or indirect recursion is forbidden (function '%s')\n",
                              cname);
                return X3D_ERR_COMPILE;
            }
        }
    }

    /* Check stage resource limits (max_vertex_attribs, max_draw_buffers) */
    uint32_t max_attribs = opts->max_vertex_attribs ? opts->max_vertex_attribs : 16u;
    uint32_t max_draw_bufs = opts->max_draw_buffers ? opts->max_draw_buffers : 8u;
    uint32_t vs_attrib_slots = 0u;
    uint32_t fs_color_outputs = 0u;

    for (uint32_t i = 0u; i < m->global_count; ++i) {
        X3dVarId gid = m->globals[i];
        if (gid >= m->var_count) continue;
        const X3dIrVar *gv = &m->vars[gid];
        if (gv->builtin != X3D_BUILTIN_NONE) continue;

        uint32_t slots = type_location_slots(m, gv->type);
        if (opts->stage == X3D_STAGE_VERTEX && gv->storage == X3D_STORAGE_STAGE_IN) {
            vs_attrib_slots += slots;
            if (gv->location >= 0 && (uint32_t)gv->location + slots > max_attribs) {
                x3d_sb_printf(&m->diagnostics,
                              "IR validation: error: vertex attribute '%s' location %d exceeds max_vertex_attribs (%u)\n",
                              gv->name ? gv->name : "", gv->location, max_attribs);
                return X3D_ERR_LIMIT;
            }
        }
        if (opts->stage == X3D_STAGE_FRAGMENT && gv->storage == X3D_STORAGE_STAGE_OUT) {
            fs_color_outputs += slots;
            if (gv->location >= 0 && (uint32_t)gv->location + slots > max_draw_bufs) {
                x3d_sb_printf(&m->diagnostics,
                              "IR validation: error: fragment output '%s' location %d exceeds max_draw_buffers (%u)\n",
                              gv->name ? gv->name : "", gv->location, max_draw_bufs);
                return X3D_ERR_LIMIT;
            }
        }
    }

    if (opts->stage == X3D_STAGE_VERTEX && vs_attrib_slots > max_attribs) {
        x3d_sb_printf(&m->diagnostics,
                      "IR validation: error: total vertex attribute slots (%u) exceed max_vertex_attribs (%u)\n",
                      vs_attrib_slots, max_attribs);
        return X3D_ERR_LIMIT;
    }
    if (opts->stage == X3D_STAGE_FRAGMENT && fs_color_outputs > max_draw_bufs) {
        x3d_sb_printf(&m->diagnostics,
                      "IR validation: error: total fragment draw buffers (%u) exceed max_draw_buffers (%u)\n",
                      fs_color_outputs, max_draw_bufs);
        return X3D_ERR_LIMIT;
    }

    return X3D_OK;
}
