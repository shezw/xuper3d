/* xuper3d | Top-level Shader Compiler Driver | 2026-12-31
 * @link: https://shezw.com | @author: shezw | @email: hello@shezw.com */
#include "xuper3d/x3d_ir.h"
#include <string.h>

void x3d_compile_options_init(X3dCompileOptions *opts, X3dShaderLang src, X3dShaderStage stage, X3dTargetLang dst)
{
    if (!opts) return;
    memset(opts, 0, sizeof(*opts));
    opts->source_lang = src;
    opts->stage = stage;
    opts->target_lang = dst;
    opts->entry_point = "main";
    opts->clamp_array_indices = true;
    opts->zero_init_locals = true;
    opts->remap_depth_zero_to_one = (src != X3D_SHADER_LANG_WGSL) &&
                                    (dst == X3D_TARGET_MSL || dst == X3D_TARGET_SPIRV);
    opts->flip_ndc_y = false;
    opts->default_ubo_msl_slot = 0u;
    opts->vbo_base_msl_slot = 16u;
    opts->xfb_buffer_msl_slot = 28u;
    opts->max_vertex_attribs = 16u;
    opts->max_draw_buffers = 8u;
}

static void free_reflection(const X3dAllocator *a, X3dShaderReflection *r)
{
    if (r->inputs) x3d_free(a, r->inputs, r->input_count * sizeof(X3dReflStageVar));
    if (r->outputs) x3d_free(a, r->outputs, r->output_count * sizeof(X3dReflStageVar));
    if (r->uniforms) x3d_free(a, r->uniforms, r->uniform_count * sizeof(X3dReflUniform));
    if (r->blocks) x3d_free(a, r->blocks, r->block_count * sizeof(X3dReflBlock));
    memset(r, 0, sizeof(*r));
}

void x3d_compile_result_free(X3dCompileResult *res)
{
    if (!res) return;
    X3dAllocator a = res->alloc.alloc ? res->alloc : x3d_default_allocator();
    if (res->text_code) x3d_free(&a, res->text_code, res->text_len + 1u);
    if (res->spirv_words) x3d_free(&a, res->spirv_words, res->spirv_word_count * sizeof(uint32_t));
    if (res->info_log) x3d_free(&a, res->info_log, strlen(res->info_log) + 1u);
    free_reflection(&a, &res->reflection);
    memset(res, 0, sizeof(*res));
}

X3dStatus x3d_compile_shader(const X3dAllocator *alloc,
                             const char *source_utf8,
                             size_t source_len,
                             const X3dCompileOptions *opts,
                             X3dCompileResult *out_result)
{
    if (!source_utf8 || !opts || !out_result) return X3D_ERR_INVALID_ARG;
    X3dAllocator a = (alloc && alloc->alloc) ? *alloc : x3d_default_allocator();
    memset(out_result, 0, sizeof(*out_result));
    out_result->alloc = a;
    out_result->target_lang = opts->target_lang;
    out_result->stage = opts->stage;

    X3dArena arena;
    x3d_arena_init(&arena, &a, 32768u);

    X3dIrModule mod;
    x3d_ir_module_init(&mod, &arena, &a, opts->source_lang, opts->stage);

    X3dStatus st;
    if (opts->source_lang == X3D_SHADER_LANG_WGSL) {
        st = x3d_parse_wgsl(&mod, source_utf8, source_len, opts);
    } else {
        st = x3d_parse_glsl(&mod, source_utf8, source_len, opts);
    }

    if (st == X3D_OK) {
        st = x3d_validate_and_lower_ir(&mod, opts);
    }
    if (st == X3D_OK) {
        st = x3d_build_reflection(&mod, opts, &a, &out_result->reflection);
    }
    if (st == X3D_OK) {
        switch (opts->target_lang) {
            case X3D_TARGET_MSL:
                st = x3d_emit_msl(&mod, opts, &out_result->reflection, &a, out_result);
                break;
            case X3D_TARGET_SPIRV:
                st = x3d_emit_spirv(&mod, opts, &out_result->reflection, &a, out_result);
                if (st == X3D_OK) {
                    char verr[256] = {0};
                    st = x3d_spirv_verify(out_result->spirv_words, out_result->spirv_word_count, verr, sizeof(verr));
                    if (st != X3D_OK) {
                        x3d_sb_printf(&mod.diagnostics, "SPIR-V verification failed: %s\n", verr);
                    }
                }
                break;
            case X3D_TARGET_GLSL_ES3:
            case X3D_TARGET_GLSL_330:
                st = x3d_emit_glsl(&mod, opts, &out_result->reflection, &a, out_result);
                break;
            default:
                st = X3D_ERR_INVALID_ARG;
                break;
        }
    }

    size_t log_len = 0u;
    out_result->info_log = x3d_sb_detach(&mod.diagnostics, &log_len);
    x3d_arena_destroy(&arena);
    return st;
}
