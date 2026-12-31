/* xuper3d | Pure-C11 GLSL ES 1.00 & 3.00 Preprocessor | 2026-12-31
 * @link: https://shezw.com | @author: shezw | @email: hello@shezw.com */
#include "compiler/glsl_pp.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PP_BUCKET_COUNT 256u
#define PP_MAX_IF_DEPTH 64u
#define PP_MAX_MACRO_DEPTH 128u
#define PP_MAX_EXPANDED_BYTES (16u * 1024u * 1024u)

typedef struct PpMacro {
    const char     *name;
    size_t          name_len;
    bool            is_func;
    bool            is_builtin_line;
    bool            is_builtin_file;
    bool            expanding;
    uint32_t        param_count;
    const char    **params;
    size_t         *param_lens;
    const char     *body;
    size_t          body_len;
    struct PpMacro *next;
} PpMacro;

typedef struct {
    bool     parent_active;
    bool     branch_taken;
    bool     current_active;
    bool     seen_else;
    uint32_t line;
} PpIfFrame;

typedef struct {
    X3dAllocator   alloc;
    X3dArena       arena;
    X3dStrBuf     *diag;
    X3dGlslPpMeta *meta;
    X3dShaderStage stage;
    PpMacro       *buckets[PP_BUCKET_COUNT];
    PpIfFrame      if_stack[PP_MAX_IF_DEPTH];
    uint32_t       if_depth;
    uint32_t       cur_line;
    uint32_t       cur_file;
    bool           seen_any_token;
    bool           seen_version;
    bool           had_error;
    bool           had_oom;
} PpState;

static inline bool pp_is_hspace(char c)
{
    return c == ' ' || c == '\t' || c == '\v' || c == '\f';
}

static inline bool pp_is_space(char c)
{
    return pp_is_hspace(c) || c == '\n' || c == '\r';
}

static inline bool pp_is_alpha(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

static inline bool pp_is_digit(char c)
{
    return c >= '0' && c <= '9';
}

static inline bool pp_is_alnum(char c)
{
    return pp_is_alpha(c) || pp_is_digit(c);
}

static inline bool pp_is_hex(char c)
{
    return pp_is_digit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

static void pp_error(PpState *pp, uint32_t line, const char *fmt, ...)
{
    pp->had_error = true;
    if (!pp->diag) return;
    x3d_sb_printf(pp->diag, "ERROR: 0:%u: ", line);
    va_list ap;
    va_start(ap, fmt);
    char buf[512];
    int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (n > 0) {
        size_t len = (size_t)n < sizeof(buf) ? (size_t)n : sizeof(buf) - 1u;
        x3d_sb_append_n(pp->diag, buf, len);
    }
    x3d_sb_append_c(pp->diag, '\n');
}

static void pp_warn(PpState *pp, uint32_t line, const char *fmt, ...)
{
    if (!pp->diag) return;
    x3d_sb_printf(pp->diag, "WARNING: 0:%u: ", line);
    va_list ap;
    va_start(ap, fmt);
    char buf[512];
    int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (n > 0) {
        size_t len = (size_t)n < sizeof(buf) ? (size_t)n : sizeof(buf) - 1u;
        x3d_sb_append_n(pp->diag, buf, len);
    }
    x3d_sb_append_c(pp->diag, '\n');
}

static inline bool pp_is_active(const PpState *pp)
{
    return pp->if_depth == 0u ? true : pp->if_stack[pp->if_depth - 1u].current_active;
}

static uint32_t pp_bucket_idx(const char *name, size_t len)
{
    return (uint32_t)(x3d_hash64(name, len, 0u) & (PP_BUCKET_COUNT - 1u));
}

static PpMacro *pp_find_macro(const PpState *pp, const char *name, size_t len)
{
    uint32_t b = pp_bucket_idx(name, len);
    for (PpMacro *m = pp->buckets[b]; m; m = m->next) {
        if (m->name_len == len && memcmp(m->name, name, len) == 0) {
            return m;
        }
    }
    return NULL;
}

static bool pp_undef_macro(PpState *pp, const char *name, size_t len)
{
    uint32_t b = pp_bucket_idx(name, len);
    PpMacro **prev = &pp->buckets[b];
    while (*prev) {
        PpMacro *cur = *prev;
        if (cur->name_len == len && memcmp(cur->name, name, len) == 0) {
            if (cur->is_builtin_line || cur->is_builtin_file ||
                (len == 11u && memcmp(name, "__VERSION__", 11u) == 0)) {
                return false;
            }
            *prev = cur->next;
            return true;
        }
        prev = &cur->next;
    }
    return true;
}

static PpMacro *pp_put_macro(PpState *pp, const char *name, size_t name_len,
                             bool is_func, uint32_t param_count,
                             const char **params, size_t *param_lens,
                             const char *body, size_t body_len)
{
    /* Trim leading/trailing horizontal spaces from body */
    while (body_len > 0u && pp_is_hspace(body[0])) {
        body++;
        body_len--;
    }
    while (body_len > 0u && pp_is_hspace(body[body_len - 1u])) {
        body_len--;
    }

    PpMacro *m = pp_find_macro(pp, name, name_len);
    if (!m) {
        m = (PpMacro *)x3d_arena_alloc(&pp->arena, sizeof(PpMacro), sizeof(void *));
        char *ncopy = x3d_arena_strndup(&pp->arena, name, name_len);
        if (!m || !ncopy) {
            pp->had_oom = true;
            return NULL;
        }
        m->name = ncopy;
        m->name_len = name_len;
        uint32_t b = pp_bucket_idx(name, name_len);
        m->next = pp->buckets[b];
        pp->buckets[b] = m;
    }

    char *bcopy = x3d_arena_strndup(&pp->arena, body, body_len);
    if (!bcopy) {
        pp->had_oom = true;
        return NULL;
    }
    m->is_func = is_func;
    m->param_count = param_count;
    m->params = params;
    m->param_lens = param_lens;
    m->body = bcopy;
    m->body_len = body_len;
    m->expanding = false;
    return m;
}

static bool pp_define_cstr(PpState *pp, const char *name, const char *val)
{
    return pp_put_macro(pp, name, strlen(name), false, 0u, NULL, NULL, val, strlen(val)) != NULL;
}

/* Phase 1: Line splicing ('\' + newline) and line/block comment stripping while preserving line counts. */
static bool pp_clean_source(PpState *pp, const char *src, size_t src_len, char **out_clean, size_t *out_len)
{
    X3dStrBuf spliced;
    x3d_sb_init(&spliced, &pp->alloc);
    if (!x3d_sb_reserve(&spliced, src_len + 16u)) {
        x3d_sb_free(&spliced);
        pp->had_oom = true;
        return false;
    }

    uint32_t deferred_nl = 0u;
    size_t i = 0u;
    while (i < src_len) {
        if (src[i] == '\\') {
            if (i + 1u < src_len && src[i + 1u] == '\n') {
                deferred_nl++;
                i += 2u;
                continue;
            }
            if (i + 1u < src_len && src[i + 1u] == '\r') {
                deferred_nl++;
                i += (i + 2u < src_len && src[i + 2u] == '\n') ? 3u : 2u;
                continue;
            }
        }
        if (src[i] == '\r') {
            i += (i + 1u < src_len && src[i + 1u] == '\n') ? 2u : 1u;
            x3d_sb_append_c(&spliced, '\n');
            while (deferred_nl > 0u) {
                x3d_sb_append_c(&spliced, '\n');
                deferred_nl--;
            }
            continue;
        }
        if (src[i] == '\n') {
            i++;
            x3d_sb_append_c(&spliced, '\n');
            while (deferred_nl > 0u) {
                x3d_sb_append_c(&spliced, '\n');
                deferred_nl--;
            }
            continue;
        }
        x3d_sb_append_c(&spliced, src[i++]);
    }
    while (deferred_nl > 0u) {
        x3d_sb_append_c(&spliced, '\n');
        deferred_nl--;
    }
    if (spliced.oom) {
        x3d_sb_free(&spliced);
        pp->had_oom = true;
        return false;
    }

    /* Strip comments in-place on a new arena buffer, preserving '\n' characters. */
    size_t slen = spliced.len;
    const char *s = spliced.data ? spliced.data : "";
    char *clean = (char *)x3d_arena_alloc(&pp->arena, slen + 2u, 1u);
    if (!clean) {
        x3d_sb_free(&spliced);
        pp->had_oom = true;
        return false;
    }

    size_t out_i = 0u;
    uint32_t line = 1u;
    size_t k = 0u;
    while (k < slen) {
        if (s[k] == '\n') {
            clean[out_i++] = '\n';
            line++;
            k++;
            continue;
        }
        if (s[k] == '/' && k + 1u < slen && s[k + 1u] == '/') {
            clean[out_i++] = ' ';
            k += 2u;
            while (k < slen && s[k] != '\n') {
                k++;
            }
            continue;
        }
        if (s[k] == '/' && k + 1u < slen && s[k + 1u] == '*') {
            uint32_t start_line = line;
            clean[out_i++] = ' ';
            k += 2u;
            bool closed = false;
            while (k < slen) {
                if (s[k] == '*' && k + 1u < slen && s[k + 1u] == '/') {
                    k += 2u;
                    closed = true;
                    break;
                }
                if (s[k] == '\n') {
                    clean[out_i++] = '\n';
                    line++;
                }
                k++;
            }
            if (!closed) {
                x3d_sb_free(&spliced);
                pp_error(pp, start_line, "unterminated block comment");
                return false;
            }
            continue;
        }
        clean[out_i++] = s[k++];
    }
    clean[out_i] = '\0';
    x3d_sb_free(&spliced);
    *out_clean = clean;
    *out_len = out_i;
    return true;
}

static size_t pp_scan_pp_number(const char *s, size_t len, size_t pos)
{
    size_t i = pos;
    if (s[i] == '.') i++;
    while (i < len) {
        char c = s[i];
        if (pp_is_alnum(c) || c == '.') {
            if ((c == 'e' || c == 'E' || c == 'p' || c == 'P') &&
                i + 1u < len && (s[i + 1u] == '+' || s[i + 1u] == '-')) {
                i += 2u;
                continue;
            }
            i++;
        } else {
            break;
        }
    }
    return i;
}

static bool pp_expand_text(PpState *pp, const char *text, size_t len,
                           X3dStrBuf *out, bool in_if_cond, uint32_t depth);

static int32_t pp_find_param(const PpMacro *m, const char *name, size_t len)
{
    for (uint32_t i = 0u; i < m->param_count; ++i) {
        if (m->param_lens[i] == len && memcmp(m->params[i], name, len) == 0) {
            return (int32_t)i;
        }
    }
    return -1;
}

static bool pp_next_is_paste(const char *s, size_t len, size_t pos)
{
    while (pos < len && pp_is_hspace(s[pos])) pos++;
    return (pos + 1u < len && s[pos] == '#' && s[pos + 1u] == '#');
}

static bool pp_substitute_func_macro(PpState *pp, const PpMacro *m,
                                     const char **raw_args, const size_t *raw_lens,
                                     const char **exp_args, const size_t *exp_lens,
                                     X3dStrBuf *sub_out)
{
    const char *b = m->body;
    size_t blen = m->body_len;
    size_t i = 0u;
    bool prev_was_paste = false;

    while (i < blen) {
        if (pp_is_hspace(b[i])) {
            if (pp_next_is_paste(b, blen, i)) {
                while (i < blen && pp_is_hspace(b[i])) i++;
                continue;
            }
            if (!prev_was_paste) {
                x3d_sb_append_c(sub_out, ' ');
            }
            while (i < blen && pp_is_hspace(b[i])) i++;
            continue;
        }
        if (i + 1u < blen && b[i] == '#' && b[i + 1u] == '#') {
            i += 2u;
            while (i < blen && pp_is_hspace(b[i])) i++;
            prev_was_paste = true;
            continue;
        }
        if (pp_is_alpha(b[i])) {
            size_t start = i++;
            while (i < blen && pp_is_alnum(b[i])) i++;
            size_t id_len = i - start;
            bool next_paste = pp_next_is_paste(b, blen, i);
            int32_t pidx = pp_find_param(m, b + start, id_len);
            if (pidx >= 0) {
                if (prev_was_paste || next_paste) {
                    x3d_sb_append_n(sub_out, raw_args[pidx], raw_lens[pidx]);
                } else {
                    x3d_sb_append_c(sub_out, ' ');
                    x3d_sb_append_n(sub_out, exp_args[pidx], exp_lens[pidx]);
                    x3d_sb_append_c(sub_out, ' ');
                }
            } else {
                x3d_sb_append_n(sub_out, b + start, id_len);
            }
            prev_was_paste = false;
            continue;
        }
        if (pp_is_digit(b[i]) || (b[i] == '.' && i + 1u < blen && pp_is_digit(b[i + 1u]))) {
            size_t end = pp_scan_pp_number(b, blen, i);
            x3d_sb_append_n(sub_out, b + i, end - i);
            i = end;
            prev_was_paste = false;
            continue;
        }
        x3d_sb_append_c(sub_out, b[i++]);
        prev_was_paste = false;
    }
    if (sub_out->oom) {
        pp->had_oom = true;
        return false;
    }
    return true;
}

static bool pp_expand_text(PpState *pp, const char *text, size_t len,
                           X3dStrBuf *out, bool in_if_cond, uint32_t depth)
{
    if (depth > PP_MAX_MACRO_DEPTH) {
        pp_error(pp, pp->cur_line, "macro expansion nesting depth exceeded");
        return false;
    }
    if (out->len > PP_MAX_EXPANDED_BYTES) {
        pp_error(pp, pp->cur_line, "preprocessed shader size limit exceeded");
        return false;
    }

    size_t i = 0u;
    while (i < len) {
        char c = text[i];
        if (c == '\n') {
            x3d_sb_append_c(out, '\n');
            if (depth == 0u) pp->cur_line++;
            i++;
            continue;
        }
        if (pp_is_hspace(c)) {
            x3d_sb_append_c(out, ' ');
            while (i < len && pp_is_hspace(text[i])) i++;
            continue;
        }
        if (pp_is_digit(c) || (c == '.' && i + 1u < len && pp_is_digit(text[i + 1u]))) {
            size_t end = pp_scan_pp_number(text, len, i);
            x3d_sb_append_n(out, text + i, end - i);
            i = end;
            continue;
        }
        if (pp_is_alpha(c)) {
            size_t start = i++;
            while (i < len && pp_is_alnum(text[i])) i++;
            size_t id_len = i - start;
            const char *id = text + start;

            if (in_if_cond && id_len == 7u && memcmp(id, "defined", 7u) == 0) {
                while (i < len && pp_is_hspace(text[i])) i++;
                bool has_paren = false;
                if (i < len && text[i] == '(') {
                    has_paren = true;
                    i++;
                    while (i < len && pp_is_hspace(text[i])) i++;
                }
                if (i >= len || !pp_is_alpha(text[i])) {
                    pp_error(pp, pp->cur_line, "expected identifier after 'defined'");
                    return false;
                }
                size_t ms = i++;
                while (i < len && pp_is_alnum(text[i])) i++;
                size_t mlen = i - ms;
                if (has_paren) {
                    while (i < len && pp_is_hspace(text[i])) i++;
                    if (i >= len || text[i] != ')') {
                        pp_error(pp, pp->cur_line, "missing ')' in 'defined(...)'");
                        return false;
                    }
                    i++;
                }
                bool is_def = pp_find_macro(pp, text + ms, mlen) != NULL;
                x3d_sb_append(out, is_def ? " 1 " : " 0 ");
                continue;
            }

            PpMacro *m = pp_find_macro(pp, id, id_len);
            if (!m || m->expanding) {
                x3d_sb_append_n(out, id, id_len);
                continue;
            }

            if (!m->is_func) {
                if (m->is_builtin_line) {
                    x3d_sb_printf(out, " %u ", pp->cur_line);
                } else if (m->is_builtin_file) {
                    x3d_sb_printf(out, " %u ", pp->cur_file);
                } else {
                    x3d_sb_append_c(out, ' ');
                    m->expanding = true;
                    bool ok = pp_expand_text(pp, m->body, m->body_len, out, in_if_cond, depth + 1u);
                    m->expanding = false;
                    if (!ok) return false;
                    x3d_sb_append_c(out, ' ');
                }
                continue;
            }

            /* Function-like macro: peek ahead for '(' */
            size_t peek = i;
            uint32_t extra_nl = 0u;
            while (peek < len && (pp_is_hspace(text[peek]) || text[peek] == '\n')) {
                if (text[peek] == '\n') extra_nl++;
                peek++;
            }
            if (peek >= len || text[peek] != '(') {
                x3d_sb_append_n(out, id, id_len);
                continue;
            }

            /* Parse arguments inside '( ... )' */
            uint32_t call_line = pp->cur_line;
            i = peek + 1u;
            uint32_t arg_cap = m->param_count > 4u ? m->param_count + 2u : 6u;
            const char **raw_args = (const char **)x3d_arena_alloc(&pp->arena, arg_cap * sizeof(char *), sizeof(void *));
            size_t *raw_lens = (size_t *)x3d_arena_alloc(&pp->arena, arg_cap * sizeof(size_t), sizeof(size_t));
            if (!raw_args || !raw_lens) {
                pp->had_oom = true;
                return false;
            }

            uint32_t arg_count = 0u;
            uint32_t paren_depth = 1u;
            size_t arg_start = i;
            bool any_nonspace = false;

            while (i < len && paren_depth > 0u) {
                char ch = text[i];
                if (ch == '\n') {
                    extra_nl++;
                    i++;
                    continue;
                }
                if (ch == '(') {
                    paren_depth++;
                    any_nonspace = true;
                    i++;
                    continue;
                }
                if (ch == ')') {
                    paren_depth--;
                    if (paren_depth == 0u) {
                        size_t arg_end = i;
                        if (arg_count > 0u || any_nonspace || m->param_count == 1u) {
                            if (arg_count < arg_cap) {
                                size_t as = arg_start;
                                size_t ae = arg_end;
                                while (as < ae && pp_is_space(text[as])) as++;
                                while (ae > as && pp_is_space(text[ae - 1u])) ae--;
                                raw_args[arg_count] = text + as;
                                raw_lens[arg_count] = ae - as;
                            }
                            arg_count++;
                        }
                        i++;
                        break;
                    }
                    i++;
                    continue;
                }
                if (ch == ',' && paren_depth == 1u) {
                    size_t as = arg_start;
                    size_t ae = i;
                    while (as < ae && pp_is_space(text[as])) as++;
                    while (ae > as && pp_is_space(text[ae - 1u])) ae--;
                    if (arg_count < arg_cap) {
                        raw_args[arg_count] = text + as;
                        raw_lens[arg_count] = ae - as;
                    }
                    arg_count++;
                    i++;
                    arg_start = i;
                    continue;
                }
                if (!pp_is_space(ch)) any_nonspace = true;
                i++;
            }

            if (paren_depth != 0u) {
                pp_error(pp, call_line, "unterminated invocation of macro '%s'", m->name);
                return false;
            }
            if (arg_count != m->param_count) {
                pp_error(pp, call_line, "macro '%s' expects %u argument(s), got %u",
                         m->name, m->param_count, arg_count);
                return false;
            }

            const char **exp_args = NULL;
            size_t *exp_lens = NULL;
            if (arg_count > 0u) {
                exp_args = (const char **)x3d_arena_alloc(&pp->arena, arg_count * sizeof(char *), sizeof(void *));
                exp_lens = (size_t *)x3d_arena_alloc(&pp->arena, arg_count * sizeof(size_t), sizeof(size_t));
                if (!exp_args || !exp_lens) {
                    pp->had_oom = true;
                    return false;
                }
                for (uint32_t a = 0u; a < arg_count; ++a) {
                    X3dStrBuf asb;
                    x3d_sb_init(&asb, &pp->alloc);
                    if (!pp_expand_text(pp, raw_args[a], raw_lens[a], &asb, in_if_cond, depth + 1u)) {
                        x3d_sb_free(&asb);
                        return false;
                    }
                    size_t elen = asb.len;
                    const char *ed = asb.data ? asb.data : "";
                    while (elen > 0u && pp_is_space(ed[0])) { ed++; elen--; }
                    while (elen > 0u && pp_is_space(ed[elen - 1u])) { elen--; }
                    exp_args[a] = x3d_arena_strndup(&pp->arena, ed, elen);
                    exp_lens[a] = elen;
                    x3d_sb_free(&asb);
                    if (!exp_args[a]) {
                        pp->had_oom = true;
                        return false;
                    }
                }
            }

            X3dStrBuf sub_sb;
            x3d_sb_init(&sub_sb, &pp->alloc);
            if (!pp_substitute_func_macro(pp, m, raw_args, raw_lens, exp_args, exp_lens, &sub_sb)) {
                x3d_sb_free(&sub_sb);
                return false;
            }

            x3d_sb_append_c(out, ' ');
            m->expanding = true;
            bool ok = pp_expand_text(pp, sub_sb.data ? sub_sb.data : "", sub_sb.len, out, in_if_cond, depth + 1u);
            m->expanding = false;
            x3d_sb_free(&sub_sb);
            if (!ok) return false;
            x3d_sb_append_c(out, ' ');

            if (depth == 0u && extra_nl > 0u) {
                pp->cur_line += extra_nl;
                for (uint32_t nl = 0u; nl < extra_nl; ++nl) {
                    x3d_sb_append_c(out, '\n');
                }
            }
            continue;
        }

        x3d_sb_append_c(out, c);
        i++;
    }

    if (out->oom) {
        pp->had_oom = true;
        return false;
    }
    return true;
}

/* ==========================================================================
 * Preprocessor #if / #elif Integer Constant Expression Evaluator
 * ========================================================================== */

typedef struct {
    PpState    *pp;
    const char *s;
    size_t      len;
    size_t      pos;
    uint32_t    line;
    bool        err;
} PpExprParser;

static void pp_ep_skip_ws(PpExprParser *ep)
{
    while (ep->pos < ep->len && pp_is_space(ep->s[ep->pos])) ep->pos++;
}

static int64_t pp_eval_cond(PpExprParser *ep, bool eval);

static int64_t pp_eval_primary(PpExprParser *ep, bool eval)
{
    pp_ep_skip_ws(ep);
    if (ep->err || ep->pos >= ep->len) {
        if (!ep->err) {
            pp_error(ep->pp, ep->line, "unexpected end of #if/#elif expression");
            ep->err = true;
        }
        return 0;
    }

    char c = ep->s[ep->pos];
    if (c == '(') {
        ep->pos++;
        int64_t v = pp_eval_cond(ep, eval);
        pp_ep_skip_ws(ep);
        if (!ep->err && (ep->pos >= ep->len || ep->s[ep->pos] != ')')) {
            pp_error(ep->pp, ep->line, "missing ')' in #if/#elif expression");
            ep->err = true;
            return 0;
        }
        if (!ep->err) ep->pos++;
        return v;
    }

    if (pp_is_digit(c)) {
        size_t start = ep->pos;
        uint64_t val = 0u;
        int base = 10;
        if (c == '0' && ep->pos + 1u < ep->len &&
            (ep->s[ep->pos + 1u] == 'x' || ep->s[ep->pos + 1u] == 'X')) {
            base = 16;
            ep->pos += 2u;
            if (ep->pos >= ep->len || !pp_is_hex(ep->s[ep->pos])) {
                pp_error(ep->pp, ep->line, "invalid hex literal in #if/#elif expression");
                ep->err = true;
                return 0;
            }
            while (ep->pos < ep->len && pp_is_hex(ep->s[ep->pos])) {
                char hc = ep->s[ep->pos++];
                uint64_t d = (hc >= '0' && hc <= '9') ? (uint64_t)(hc - '0')
                           : (hc >= 'a' && hc <= 'f') ? (uint64_t)(hc - 'a' + 10)
                                                      : (uint64_t)(hc - 'A' + 10);
                val = (val << 4u) + d;
            }
        } else if (c == '0') {
            base = 8;
            ep->pos++;
            while (ep->pos < ep->len && ep->s[ep->pos] >= '0' && ep->s[ep->pos] <= '7') {
                val = (val << 3u) + (uint64_t)(ep->s[ep->pos++] - '0');
            }
            if (ep->pos < ep->len && (ep->s[ep->pos] == '8' || ep->s[ep->pos] == '9')) {
                pp_error(ep->pp, ep->line, "invalid octal digit in #if/#elif expression");
                ep->err = true;
                return 0;
            }
        } else {
            (void)base;
            while (ep->pos < ep->len && pp_is_digit(ep->s[ep->pos])) {
                val = val * 10u + (uint64_t)(ep->s[ep->pos++] - '0');
            }
        }
        (void)start;
        /* Consume optional integer suffixes (u, U, l, L) */
        while (ep->pos < ep->len &&
               (ep->s[ep->pos] == 'u' || ep->s[ep->pos] == 'U' ||
                ep->s[ep->pos] == 'l' || ep->s[ep->pos] == 'L')) {
            ep->pos++;
        }
        if (ep->pos < ep->len && (pp_is_alpha(ep->s[ep->pos]) || ep->s[ep->pos] == '.')) {
            pp_error(ep->pp, ep->line, "floating-point or malformed literal in #if/#elif expression");
            ep->err = true;
            return 0;
        }
        return (int64_t)val;
    }

    if (pp_is_alpha(c)) {
        size_t start = ep->pos++;
        while (ep->pos < ep->len && pp_is_alnum(ep->s[ep->pos])) ep->pos++;
        size_t id_len = ep->pos - start;
        const char *id = ep->s + start;

        if (id_len == 7u && memcmp(id, "defined", 7u) == 0) {
            pp_ep_skip_ws(ep);
            bool has_paren = false;
            if (ep->pos < ep->len && ep->s[ep->pos] == '(') {
                has_paren = true;
                ep->pos++;
                pp_ep_skip_ws(ep);
            }
            if (ep->pos >= ep->len || !pp_is_alpha(ep->s[ep->pos])) {
                pp_error(ep->pp, ep->line, "expected identifier in 'defined'");
                ep->err = true;
                return 0;
            }
            size_t ms = ep->pos++;
            while (ep->pos < ep->len && pp_is_alnum(ep->s[ep->pos])) ep->pos++;
            size_t mlen = ep->pos - ms;
            if (has_paren) {
                pp_ep_skip_ws(ep);
                if (ep->pos >= ep->len || ep->s[ep->pos] != ')') {
                    pp_error(ep->pp, ep->line, "missing ')' in 'defined(...)'");
                    ep->err = true;
                    return 0;
                }
                ep->pos++;
            }
            return pp_find_macro(ep->pp, ep->s + ms, mlen) != NULL ? 1 : 0;
        }
        if (id_len == 4u && memcmp(id, "true", 4u) == 0) return 1;
        /* Undefined identifiers in #if evaluate to 0 per C/GLSL specification */
        return 0;
    }

    pp_error(ep->pp, ep->line, "unexpected character '%c' in #if/#elif expression", c);
    ep->err = true;
    return 0;
}

static int64_t pp_eval_unary(PpExprParser *ep, bool eval)
{
    pp_ep_skip_ws(ep);
    if (ep->pos < ep->len) {
        char c = ep->s[ep->pos];
        if (c == '+' && (ep->pos + 1u >= ep->len || ep->s[ep->pos + 1u] != '+')) {
            ep->pos++;
            return pp_eval_unary(ep, eval);
        }
        if (c == '-' && (ep->pos + 1u >= ep->len || ep->s[ep->pos + 1u] != '-')) {
            ep->pos++;
            int64_t v = pp_eval_unary(ep, eval);
            return (int64_t)(0ULL - (uint64_t)v);
        }
        if (c == '!') {
            ep->pos++;
            return !pp_eval_unary(ep, eval) ? 1 : 0;
        }
        if (c == '~') {
            ep->pos++;
            return (int64_t)(~(uint64_t)pp_eval_unary(ep, eval));
        }
    }
    return pp_eval_primary(ep, eval);
}

static int64_t pp_eval_mul(PpExprParser *ep, bool eval)
{
    int64_t lhs = pp_eval_unary(ep, eval);
    while (!ep->err) {
        pp_ep_skip_ws(ep);
        if (ep->pos >= ep->len) break;
        char c = ep->s[ep->pos];
        if (c != '*' && c != '/' && c != '%') break;
        ep->pos++;
        int64_t rhs = pp_eval_unary(ep, eval);
        if (ep->err || !eval) continue;
        if (c == '*') {
            lhs = (int64_t)((uint64_t)lhs * (uint64_t)rhs);
        } else {
            if (rhs == 0) {
                pp_error(ep->pp, ep->line, "division or modulo by zero in #if/#elif expression");
                ep->err = true;
                return 0;
            }
            if (lhs == INT64_MIN && rhs == -1) {
                lhs = (c == '/') ? INT64_MIN : 0;
            } else {
                lhs = (c == '/') ? (lhs / rhs) : (lhs % rhs);
            }
        }
    }
    return lhs;
}

static int64_t pp_eval_add(PpExprParser *ep, bool eval)
{
    int64_t lhs = pp_eval_mul(ep, eval);
    while (!ep->err) {
        pp_ep_skip_ws(ep);
        if (ep->pos >= ep->len) break;
        char c = ep->s[ep->pos];
        if (c != '+' && c != '-') break;
        ep->pos++;
        int64_t rhs = pp_eval_mul(ep, eval);
        if (!eval) continue;
        lhs = (c == '+') ? (int64_t)((uint64_t)lhs + (uint64_t)rhs)
                         : (int64_t)((uint64_t)lhs - (uint64_t)rhs);
    }
    return lhs;
}

static int64_t pp_eval_shift(PpExprParser *ep, bool eval)
{
    int64_t lhs = pp_eval_add(ep, eval);
    while (!ep->err) {
        pp_ep_skip_ws(ep);
        if (ep->pos + 1u >= ep->len) break;
        bool is_shl = (ep->s[ep->pos] == '<' && ep->s[ep->pos + 1u] == '<');
        bool is_shr = (ep->s[ep->pos] == '>' && ep->s[ep->pos + 1u] == '>');
        if (!is_shl && !is_shr) break;
        ep->pos += 2u;
        int64_t rhs = pp_eval_add(ep, eval);
        if (!eval) continue;
        uint32_t sh = (rhs < 0) ? 0u : (rhs >= 63 ? 63u : (uint32_t)rhs);
        if (is_shl) {
            lhs = (int64_t)((uint64_t)lhs << sh);
        } else {
            lhs = (lhs < 0) ? (int64_t)(~((~(uint64_t)lhs) >> sh)) : (int64_t)((uint64_t)lhs >> sh);
        }
    }
    return lhs;
}

static int64_t pp_eval_rel(PpExprParser *ep, bool eval)
{
    int64_t lhs = pp_eval_shift(ep, eval);
    while (!ep->err) {
        pp_ep_skip_ws(ep);
        if (ep->pos >= ep->len) break;
        char c = ep->s[ep->pos];
        if (c == '<' && (ep->pos + 1u >= ep->len || ep->s[ep->pos + 1u] != '<')) {
            bool eq = (ep->pos + 1u < ep->len && ep->s[ep->pos + 1u] == '=');
            ep->pos += eq ? 2u : 1u;
            int64_t rhs = pp_eval_shift(ep, eval);
            if (eval) lhs = (eq ? (lhs <= rhs) : (lhs < rhs)) ? 1 : 0;
        } else if (c == '>' && (ep->pos + 1u >= ep->len || ep->s[ep->pos + 1u] != '>')) {
            bool eq = (ep->pos + 1u < ep->len && ep->s[ep->pos + 1u] == '=');
            ep->pos += eq ? 2u : 1u;
            int64_t rhs = pp_eval_shift(ep, eval);
            if (eval) lhs = (eq ? (lhs >= rhs) : (lhs > rhs)) ? 1 : 0;
        } else {
            break;
        }
    }
    return lhs;
}

static int64_t pp_eval_eq(PpExprParser *ep, bool eval)
{
    int64_t lhs = pp_eval_rel(ep, eval);
    while (!ep->err) {
        pp_ep_skip_ws(ep);
        if (ep->pos + 1u >= ep->len) break;
        bool is_eq = (ep->s[ep->pos] == '=' && ep->s[ep->pos + 1u] == '=');
        bool is_ne = (ep->s[ep->pos] == '!' && ep->s[ep->pos + 1u] == '=');
        if (!is_eq && !is_ne) break;
        ep->pos += 2u;
        int64_t rhs = pp_eval_rel(ep, eval);
        if (eval) lhs = (is_eq ? (lhs == rhs) : (lhs != rhs)) ? 1 : 0;
    }
    return lhs;
}

static int64_t pp_eval_bitand(PpExprParser *ep, bool eval)
{
    int64_t lhs = pp_eval_eq(ep, eval);
    while (!ep->err) {
        pp_ep_skip_ws(ep);
        if (ep->pos >= ep->len || ep->s[ep->pos] != '&') break;
        if (ep->pos + 1u < ep->len && ep->s[ep->pos + 1u] == '&') break;
        ep->pos++;
        int64_t rhs = pp_eval_eq(ep, eval);
        if (eval) lhs = lhs & rhs;
    }
    return lhs;
}

static int64_t pp_eval_bitxor(PpExprParser *ep, bool eval)
{
    int64_t lhs = pp_eval_bitand(ep, eval);
    while (!ep->err) {
        pp_ep_skip_ws(ep);
        if (ep->pos >= ep->len || ep->s[ep->pos] != '^') break;
        ep->pos++;
        int64_t rhs = pp_eval_bitand(ep, eval);
        if (eval) lhs = lhs ^ rhs;
    }
    return lhs;
}

static int64_t pp_eval_bitor(PpExprParser *ep, bool eval)
{
    int64_t lhs = pp_eval_bitxor(ep, eval);
    while (!ep->err) {
        pp_ep_skip_ws(ep);
        if (ep->pos >= ep->len || ep->s[ep->pos] != '|') break;
        if (ep->pos + 1u < ep->len && ep->s[ep->pos + 1u] == '|') break;
        ep->pos++;
        int64_t rhs = pp_eval_bitxor(ep, eval);
        if (eval) lhs = lhs | rhs;
    }
    return lhs;
}

static int64_t pp_eval_logand(PpExprParser *ep, bool eval)
{
    int64_t lhs = pp_eval_bitor(ep, eval);
    while (!ep->err) {
        pp_ep_skip_ws(ep);
        if (ep->pos + 1u >= ep->len || ep->s[ep->pos] != '&' || ep->s[ep->pos + 1u] != '&') break;
        ep->pos += 2u;
        bool rhs_eval = eval && (lhs != 0);
        int64_t rhs = pp_eval_bitor(ep, rhs_eval);
        if (eval) lhs = (lhs != 0 && rhs != 0) ? 1 : 0;
    }
    return lhs;
}

static int64_t pp_eval_logor(PpExprParser *ep, bool eval)
{
    int64_t lhs = pp_eval_logand(ep, eval);
    while (!ep->err) {
        pp_ep_skip_ws(ep);
        if (ep->pos + 1u >= ep->len || ep->s[ep->pos] != '|' || ep->s[ep->pos + 1u] != '|') break;
        ep->pos += 2u;
        bool rhs_eval = eval && (lhs == 0);
        int64_t rhs = pp_eval_logand(ep, rhs_eval);
        if (eval) lhs = (lhs != 0 || rhs != 0) ? 1 : 0;
    }
    return lhs;
}

static int64_t pp_eval_cond(PpExprParser *ep, bool eval)
{
    int64_t cond = pp_eval_logor(ep, eval);
    pp_ep_skip_ws(ep);
    if (!ep->err && ep->pos < ep->len && ep->s[ep->pos] == '?') {
        ep->pos++;
        int64_t tv = pp_eval_cond(ep, eval && (cond != 0));
        pp_ep_skip_ws(ep);
        if (!ep->err && (ep->pos >= ep->len || ep->s[ep->pos] != ':')) {
            pp_error(ep->pp, ep->line, "expected ':' in #if/#elif conditional expression");
            ep->err = true;
            return 0;
        }
        if (!ep->err) ep->pos++;
        int64_t fv = pp_eval_cond(ep, eval && (cond == 0));
        return (cond != 0) ? tv : fv;
    }
    return cond;
}

static bool pp_eval_if_expr(PpState *pp, const char *raw_expr, size_t raw_len, uint32_t line, bool *out_val)
{
    X3dStrBuf exp;
    x3d_sb_init(&exp, &pp->alloc);
    if (!pp_expand_text(pp, raw_expr, raw_len, &exp, true, 1u)) {
        x3d_sb_free(&exp);
        return false;
    }

    PpExprParser ep;
    memset(&ep, 0, sizeof(ep));
    ep.pp = pp;
    ep.s = exp.data ? exp.data : "";
    ep.len = exp.len;
    ep.pos = 0u;
    ep.line = line;

    int64_t v = pp_eval_cond(&ep, true);
    pp_ep_skip_ws(&ep);
    if (!ep.err && ep.pos < ep.len) {
        pp_error(pp, line, "unexpected trailing token in #if/#elif expression");
        ep.err = true;
    }
    x3d_sb_free(&exp);
    if (ep.err) return false;
    *out_val = (v != 0);
    return true;
}

/* ==========================================================================
 * Directive Handlers
 * ========================================================================== */

static bool pp_handle_extension(PpState *pp, const char *rest, size_t rest_len, uint32_t line)
{
    size_t i = 0u;
    while (i < rest_len && pp_is_hspace(rest[i])) i++;
    if (i >= rest_len || !pp_is_alpha(rest[i])) {
        pp_error(pp, line, "expected extension name after #extension");
        return false;
    }
    size_t ns = i++;
    while (i < rest_len && pp_is_alnum(rest[i])) i++;
    size_t nlen = i - ns;

    while (i < rest_len && pp_is_hspace(rest[i])) i++;
    if (i >= rest_len || rest[i] != ':') {
        pp_error(pp, line, "expected ':' in #extension directive");
        return false;
    }
    i++;
    while (i < rest_len && pp_is_hspace(rest[i])) i++;
    if (i >= rest_len || !pp_is_alpha(rest[i])) {
        pp_error(pp, line, "expected behavior after ':' in #extension directive");
        return false;
    }
    size_t bs = i++;
    while (i < rest_len && pp_is_alnum(rest[i])) i++;
    size_t blen = i - bs;
    while (i < rest_len && pp_is_hspace(rest[i])) i++;
    if (i < rest_len) {
        pp_error(pp, line, "unexpected extra tokens on #extension line");
        return false;
    }

    char ext_name[128];
    char beh_name[32];
    if (nlen >= sizeof(ext_name) || blen >= sizeof(beh_name)) {
        pp_error(pp, line, "invalid #extension token length");
        return false;
    }
    memcpy(ext_name, rest + ns, nlen);
    ext_name[nlen] = '\0';
    memcpy(beh_name, rest + bs, blen);
    beh_name[blen] = '\0';

    int beh = -1; /* 0=require, 1=enable, 2=warn, 3=disable */
    if (strcmp(beh_name, "require") == 0) beh = 0;
    else if (strcmp(beh_name, "enable") == 0) beh = 1;
    else if (strcmp(beh_name, "warn") == 0) beh = 2;
    else if (strcmp(beh_name, "disable") == 0) beh = 3;
    else {
        pp_error(pp, line, "unknown #extension behavior '%s'", beh_name);
        return false;
    }

    if (strcmp(ext_name, "all") == 0) {
        if (beh == 0 || beh == 1) {
            pp_error(pp, line, "'#extension all' only permits 'warn' or 'disable'");
            return false;
        }
        if (beh == 3) {
            pp->meta->ext_standard_derivatives = false;
            pp->meta->ext_shader_texture_lod = false;
            pp->meta->ext_draw_buffers = false;
            pp->meta->ext_frag_depth = false;
            pp->meta->ext_color_buffer_float = false;
        }
        return true;
    }

    bool *flag = NULL;
    if (strcmp(ext_name, "GL_OES_standard_derivatives") == 0) flag = &pp->meta->ext_standard_derivatives;
    else if (strcmp(ext_name, "GL_EXT_shader_texture_lod") == 0) flag = &pp->meta->ext_shader_texture_lod;
    else if (strcmp(ext_name, "GL_EXT_draw_buffers") == 0) flag = &pp->meta->ext_draw_buffers;
    else if (strcmp(ext_name, "GL_EXT_frag_depth") == 0) flag = &pp->meta->ext_frag_depth;
    else if (strcmp(ext_name, "GL_EXT_color_buffer_float") == 0) flag = &pp->meta->ext_color_buffer_float;

    if (flag) {
        *flag = (beh != 3);
        if (beh != 3) {
            if (!pp_define_cstr(pp, ext_name, "1")) return false;
        } else {
            pp_undef_macro(pp, ext_name, nlen);
        }
        if (beh == 2) {
            pp_warn(pp, line, "extension '%s' is enabled with warning mode", ext_name);
        }
        return true;
    }

    if (beh == 0) {
        pp_error(pp, line, "required extension '%s' is not supported", ext_name);
        return false;
    }
    if (beh == 1 || beh == 2) {
        pp_warn(pp, line, "extension '%s' is not supported; ignoring '%s'", ext_name, beh_name);
    }
    return true;
}

static bool pp_handle_define(PpState *pp, const char *rest, size_t rest_len, uint32_t line)
{
    size_t i = 0u;
    while (i < rest_len && pp_is_hspace(rest[i])) i++;
    if (i >= rest_len || !pp_is_alpha(rest[i])) {
        pp_error(pp, line, "expected macro name after #define");
        return false;
    }
    size_t ns = i++;
    while (i < rest_len && pp_is_alnum(rest[i])) i++;
    size_t nlen = i - ns;
    const char *mname = rest + ns;

    if ((nlen == 8u && memcmp(mname, "__LINE__", 8u) == 0) ||
        (nlen == 8u && memcmp(mname, "__FILE__", 8u) == 0) ||
        (nlen == 11u && memcmp(mname, "__VERSION__", 11u) == 0) ||
        (nlen >= 3u && memcmp(mname, "GL_", 3u) == 0 &&
         nlen == 5u && memcmp(mname, "GL_ES", 5u) == 0)) {
        pp_error(pp, line, "cannot redefine predefined macro '%.*s'", (int)nlen, mname);
        return false;
    }

    /* Function-like macro iff '(' immediately follows macro name with NO whitespace */
    if (i < rest_len && rest[i] == '(') {
        i++;
        uint32_t pcap = 8u;
        const char **params = (const char **)x3d_arena_alloc(&pp->arena, pcap * sizeof(char *), sizeof(void *));
        size_t *plens = (size_t *)x3d_arena_alloc(&pp->arena, pcap * sizeof(size_t), sizeof(size_t));
        if (!params || !plens) {
            pp->had_oom = true;
            return false;
        }
        uint32_t pcount = 0u;

        while (i < rest_len && pp_is_hspace(rest[i])) i++;
        if (i < rest_len && rest[i] == ')') {
            i++;
        } else {
            for (;;) {
                while (i < rest_len && pp_is_hspace(rest[i])) i++;
                if (i >= rest_len || !pp_is_alpha(rest[i])) {
                    pp_error(pp, line, "invalid parameter name in function-like #define");
                    return false;
                }
                size_t ps = i++;
                while (i < rest_len && pp_is_alnum(rest[i])) i++;
                size_t plen = i - ps;

                for (uint32_t k = 0u; k < pcount; ++k) {
                    if (plens[k] == plen && memcmp(params[k], rest + ps, plen) == 0) {
                        pp_error(pp, line, "duplicate macro parameter '%.*s'", (int)plen, rest + ps);
                        return false;
                    }
                }
                if (pcount >= pcap) {
                    uint32_t ncap = pcap * 2u;
                    const char **np = (const char **)x3d_arena_alloc(&pp->arena, ncap * sizeof(char *), sizeof(void *));
                    size_t *nl = (size_t *)x3d_arena_alloc(&pp->arena, ncap * sizeof(size_t), sizeof(size_t));
                    if (!np || !nl) {
                        pp->had_oom = true;
                        return false;
                    }
                    memcpy(np, params, pcount * sizeof(char *));
                    memcpy(nl, plens, pcount * sizeof(size_t));
                    params = np;
                    plens = nl;
                    pcap = ncap;
                }
                params[pcount] = x3d_arena_strndup(&pp->arena, rest + ps, plen);
                plens[pcount] = plen;
                if (!params[pcount]) {
                    pp->had_oom = true;
                    return false;
                }
                pcount++;

                while (i < rest_len && pp_is_hspace(rest[i])) i++;
                if (i < rest_len && rest[i] == ',') {
                    i++;
                    continue;
                }
                if (i < rest_len && rest[i] == ')') {
                    i++;
                    break;
                }
                pp_error(pp, line, "expected ',' or ')' in macro parameter list");
                return false;
            }
        }
        return pp_put_macro(pp, mname, nlen, true, pcount, params, plens,
                            rest + i, rest_len - i) != NULL;
    }

    if (i < rest_len && !pp_is_hspace(rest[i])) {
        pp_error(pp, line, "whitespace required after object-like macro name");
        return false;
    }
    return pp_put_macro(pp, mname, nlen, false, 0u, NULL, NULL,
                        rest + i, rest_len - i) != NULL;
}

static bool pp_handle_directive(PpState *pp, const char *line_str, size_t line_len,
                                uint32_t phys_line, X3dStrBuf *out)
{
    size_t i = 0u;
    while (i < line_len && pp_is_hspace(line_str[i])) i++;
    /* Skip '#' */
    i++;
    while (i < line_len && pp_is_hspace(line_str[i])) i++;

    /* Empty null directive '#' */
    if (i >= line_len) {
        return true;
    }

    if (!pp_is_alpha(line_str[i])) {
        if (pp_is_active(pp)) {
            pp_error(pp, phys_line, "invalid preprocessor directive");
            return false;
        }
        return true;
    }

    size_t ds = i++;
    while (i < line_len && pp_is_alnum(line_str[i])) i++;
    size_t dlen = i - ds;
    const char *dir = line_str + ds;
    const char *rest = line_str + i;
    size_t rest_len = line_len - i;

    /* Conditional compilation directives must be tracked even when inactive */
    if (dlen == 2u && memcmp(dir, "if", 2u) == 0) {
        pp->seen_any_token = true;
        if (pp->if_depth >= PP_MAX_IF_DEPTH) {
            pp_error(pp, phys_line, "#if nesting depth exceeded");
            return false;
        }
        bool parent_act = pp_is_active(pp);
        bool cond_val = false;
        if (parent_act) {
            if (!pp_eval_if_expr(pp, rest, rest_len, phys_line, &cond_val)) return false;
        }
        PpIfFrame *f = &pp->if_stack[pp->if_depth++];
        f->parent_active = parent_act;
        f->branch_taken = parent_act && cond_val;
        f->current_active = parent_act && cond_val;
        f->seen_else = false;
        f->line = phys_line;
        return true;
    }

    if ((dlen == 5u && memcmp(dir, "ifdef", 5u) == 0) ||
        (dlen == 6u && memcmp(dir, "ifndef", 6u) == 0)) {
        pp->seen_any_token = true;
        bool is_ndef = (dlen == 6u);
        if (pp->if_depth >= PP_MAX_IF_DEPTH) {
            pp_error(pp, phys_line, "#ifdef/#ifndef nesting depth exceeded");
            return false;
        }
        bool parent_act = pp_is_active(pp);
        bool cond_val = false;
        if (parent_act) {
            size_t k = 0u;
            while (k < rest_len && pp_is_hspace(rest[k])) k++;
            if (k >= rest_len || !pp_is_alpha(rest[k])) {
                pp_error(pp, phys_line, "expected identifier after #%.*s", (int)dlen, dir);
                return false;
            }
            size_t ms = k++;
            while (k < rest_len && pp_is_alnum(rest[k])) k++;
            size_t mlen = k - ms;
            while (k < rest_len && pp_is_hspace(rest[k])) k++;
            if (k < rest_len) {
                pp_error(pp, phys_line, "unexpected extra tokens after #%.*s", (int)dlen, dir);
                return false;
            }
            bool exists = pp_find_macro(pp, rest + ms, mlen) != NULL;
            cond_val = is_ndef ? !exists : exists;
        }
        PpIfFrame *f = &pp->if_stack[pp->if_depth++];
        f->parent_active = parent_act;
        f->branch_taken = parent_act && cond_val;
        f->current_active = parent_act && cond_val;
        f->seen_else = false;
        f->line = phys_line;
        return true;
    }

    if (dlen == 4u && memcmp(dir, "elif", 4u) == 0) {
        if (pp->if_depth == 0u) {
            pp_error(pp, phys_line, "#elif without matching #if");
            return false;
        }
        PpIfFrame *f = &pp->if_stack[pp->if_depth - 1u];
        if (f->seen_else) {
            pp_error(pp, phys_line, "#elif after #else");
            return false;
        }
        if (!f->parent_active || f->branch_taken) {
            f->current_active = false;
        } else {
            bool cond_val = false;
            if (!pp_eval_if_expr(pp, rest, rest_len, phys_line, &cond_val)) return false;
            f->current_active = cond_val;
            if (cond_val) f->branch_taken = true;
        }
        return true;
    }

    if (dlen == 4u && memcmp(dir, "else", 4u) == 0) {
        if (pp->if_depth == 0u) {
            pp_error(pp, phys_line, "#else without matching #if");
            return false;
        }
        PpIfFrame *f = &pp->if_stack[pp->if_depth - 1u];
        if (f->seen_else) {
            pp_error(pp, phys_line, "duplicate #else in #if block");
            return false;
        }
        size_t k = 0u;
        while (k < rest_len && pp_is_hspace(rest[k])) k++;
        if (k < rest_len && f->parent_active) {
            pp_error(pp, phys_line, "unexpected tokens after #else");
            return false;
        }
        f->seen_else = true;
        f->current_active = f->parent_active && !f->branch_taken;
        if (f->current_active) f->branch_taken = true;
        return true;
    }

    if (dlen == 5u && memcmp(dir, "endif", 5u) == 0) {
        if (pp->if_depth == 0u) {
            pp_error(pp, phys_line, "#endif without matching #if");
            return false;
        }
        bool was_parent_act = pp->if_stack[pp->if_depth - 1u].parent_active;
        pp->if_depth--;
        size_t k = 0u;
        while (k < rest_len && pp_is_hspace(rest[k])) k++;
        if (k < rest_len && was_parent_act) {
            pp_error(pp, phys_line, "unexpected tokens after #endif");
            return false;
        }
        return true;
    }

    /* Skip all other directives inside inactive conditional branches */
    if (!pp_is_active(pp)) {
        return true;
    }

    if (dlen == 7u && memcmp(dir, "version", 7u) == 0) {
        if (pp->seen_any_token || pp->seen_version) {
            pp_error(pp, phys_line, "#version must be the first non-comment statement in the shader");
            return false;
        }
        pp->seen_version = true;
        pp->seen_any_token = true;

        size_t k = 0u;
        while (k < rest_len && pp_is_hspace(rest[k])) k++;
        if (k >= rest_len || !pp_is_digit(rest[k])) {
            pp_error(pp, phys_line, "expected version number after #version");
            return false;
        }
        int32_t ver = 0;
        while (k < rest_len && pp_is_digit(rest[k])) {
            ver = ver * 10 + (int32_t)(rest[k++] - '0');
            if (ver > 10000) break;
        }
        while (k < rest_len && pp_is_hspace(rest[k])) k++;

        if (ver == 100) {
            if (k < rest_len) {
                pp_error(pp, phys_line, "unexpected profile token after '#version 100'");
                return false;
            }
            pp->meta->glsl_version = 100;
            pp->meta->is_es = true;
            return pp_define_cstr(pp, "__VERSION__", "100");
        }
        if (ver == 300) {
            size_t ps = k;
            while (k < rest_len && pp_is_alpha(rest[k])) k++;
            size_t plen = k - ps;
            while (k < rest_len && pp_is_hspace(rest[k])) k++;
            if (plen != 2u || memcmp(rest + ps, "es", 2u) != 0 || k < rest_len) {
                pp_error(pp, phys_line, "GLSL ES 3.00 requires exact '#version 300 es'");
                return false;
            }
            pp->meta->glsl_version = 300;
            pp->meta->is_es = true;
            return pp_define_cstr(pp, "__VERSION__", "300");
        }

        pp_error(pp, phys_line, "unsupported GLSL #version %d (only '100' and '300 es' are supported)", (int)ver);
        return false;
    }

    pp->seen_any_token = true;

    if (dlen == 6u && memcmp(dir, "define", 6u) == 0) {
        return pp_handle_define(pp, rest, rest_len, phys_line);
    }

    if (dlen == 5u && memcmp(dir, "undef", 5u) == 0) {
        size_t k = 0u;
        while (k < rest_len && pp_is_hspace(rest[k])) k++;
        if (k >= rest_len || !pp_is_alpha(rest[k])) {
            pp_error(pp, phys_line, "expected macro name after #undef");
            return false;
        }
        size_t ms = k++;
        while (k < rest_len && pp_is_alnum(rest[k])) k++;
        size_t mlen = k - ms;
        while (k < rest_len && pp_is_hspace(rest[k])) k++;
        if (k < rest_len) {
            pp_error(pp, phys_line, "unexpected extra tokens after #undef");
            return false;
        }
        if (!pp_undef_macro(pp, rest + ms, mlen)) {
            pp_error(pp, phys_line, "cannot undefine builtin macro '%.*s'", (int)mlen, rest + ms);
            return false;
        }
        return true;
    }

    if (dlen == 5u && memcmp(dir, "error", 5u) == 0) {
        size_t k = 0u;
        while (k < rest_len && pp_is_hspace(rest[k])) k++;
        pp_error(pp, phys_line, "#error %.*s", (int)(rest_len - k), rest + k);
        return false;
    }

    if (dlen == 6u && memcmp(dir, "pragma", 6u) == 0) {
        return true;
    }

    if (dlen == 9u && memcmp(dir, "extension", 9u) == 0) {
        return pp_handle_extension(pp, rest, rest_len, phys_line);
    }

    if (dlen == 4u && memcmp(dir, "line", 4u) == 0) {
        X3dStrBuf lexp;
        x3d_sb_init(&lexp, &pp->alloc);
        if (!pp_expand_text(pp, rest, rest_len, &lexp, false, 1u)) {
            x3d_sb_free(&lexp);
            return false;
        }
        const char *ls = lexp.data ? lexp.data : "";
        size_t llen = lexp.len;
        size_t k = 0u;
        while (k < llen && pp_is_space(ls[k])) k++;
        if (k >= llen || !pp_is_digit(ls[k])) {
            x3d_sb_free(&lexp);
            pp_error(pp, phys_line, "expected line number in #line directive");
            return false;
        }
        uint32_t new_line = 0u;
        while (k < llen && pp_is_digit(ls[k])) {
            new_line = new_line * 10u + (uint32_t)(ls[k++] - '0');
        }
        while (k < llen && pp_is_space(ls[k])) k++;
        if (k < llen) {
            if (!pp_is_digit(ls[k])) {
                x3d_sb_free(&lexp);
                pp_error(pp, phys_line, "invalid source-string number in #line directive");
                return false;
            }
            uint32_t new_file = 0u;
            while (k < llen && pp_is_digit(ls[k])) {
                new_file = new_file * 10u + (uint32_t)(ls[k++] - '0');
            }
            while (k < llen && pp_is_space(ls[k])) k++;
            if (k < llen) {
                x3d_sb_free(&lexp);
                pp_error(pp, phys_line, "unexpected trailing tokens in #line directive");
                return false;
            }
            pp->cur_file = new_file;
        }
        x3d_sb_free(&lexp);
        /* In GLSL ES 3.00 #line N sets the line number of the NEXT line to N.
         * Since the caller appends '\n' after this directive, set cur_line = new_line - 1
         * (clamped to >= 0) and emit '#line N' for the lexer. */
        x3d_sb_printf(out, "#line %u", new_line);
        pp->cur_line = (new_line > 0u) ? (new_line - 1u) : 0u;
        return true;
    }

    pp_error(pp, phys_line, "unknown preprocessor directive '#%.*s'", (int)dlen, dir);
    return false;
}

static bool pp_line_is_directive(const char *s, size_t len, size_t line_start)
{
    size_t i = line_start;
    while (i < len && pp_is_hspace(s[i])) i++;
    return (i < len && s[i] == '#');
}

static bool pp_line_is_blank(const char *s, size_t len, size_t line_start, size_t line_end)
{
    (void)len;
    for (size_t i = line_start; i < line_end; ++i) {
        if (!pp_is_hspace(s[i])) return false;
    }
    return true;
}

X3dStatus x3d_glsl_preprocess(const X3dAllocator *alloc,
                              const char *src,
                              size_t src_len,
                              X3dShaderLang default_lang,
                              X3dShaderStage stage,
                              char **out_expanded,
                              size_t *out_expanded_len,
                              X3dGlslPpMeta *out_meta,
                              X3dStrBuf *diag)
{
    if ((!src && src_len > 0u) || !out_expanded || !out_meta) {
        return X3D_ERR_INVALID_ARG;
    }
    *out_expanded = NULL;
    if (out_expanded_len) *out_expanded_len = 0u;

    if (src_len == 0u && src) {
        src_len = strlen(src);
    }

    memset(out_meta, 0, sizeof(*out_meta));
    out_meta->glsl_version = (default_lang == X3D_SHADER_LANG_GLSL_ES_300) ? 300 : 100;
    out_meta->is_es = true;

    X3dAllocator a = (alloc && alloc->alloc && alloc->free_fn) ? *alloc : x3d_default_allocator();

    PpState pp;
    memset(&pp, 0, sizeof(pp));
    pp.alloc = a;
    x3d_arena_init(&pp.arena, &a, 16384u);
    pp.diag = diag;
    pp.meta = out_meta;
    pp.stage = stage;
    pp.cur_line = 1u;
    pp.cur_file = 0u;

    /* Predefine standard GLSL ES / WebGL macros */
    bool init_ok = pp_define_cstr(&pp, "GL_ES", "1") &&
                   pp_define_cstr(&pp, "GL_FRAGMENT_PRECISION_HIGH", "1") &&
                   pp_define_cstr(&pp, "__VERSION__", out_meta->glsl_version == 300 ? "300" : "100");
    PpMacro *m_line = pp_put_macro(&pp, "__LINE__", 8u, false, 0u, NULL, NULL, "", 0u);
    PpMacro *m_file = pp_put_macro(&pp, "__FILE__", 8u, false, 0u, NULL, NULL, "", 0u);
    if (!init_ok || !m_line || !m_file) {
        x3d_arena_destroy(&pp.arena);
        return X3D_ERR_NOMEM;
    }
    m_line->is_builtin_line = true;
    m_file->is_builtin_file = true;

    char *clean = NULL;
    size_t clean_len = 0u;
    if (!pp_clean_source(&pp, src ? src : "", src_len, &clean, &clean_len)) {
        X3dStatus st = pp.had_oom ? X3D_ERR_NOMEM : X3D_ERR_COMPILE;
        x3d_arena_destroy(&pp.arena);
        return st;
    }

    X3dStrBuf out;
    x3d_sb_init(&out, &a);
    x3d_sb_reserve(&out, clean_len + 64u);

    size_t pos = 0u;
    while (pos < clean_len) {
        size_t line_end = pos;
        while (line_end < clean_len && clean[line_end] != '\n') line_end++;
        bool has_nl = (line_end < clean_len && clean[line_end] == '\n');

        if (pp_line_is_directive(clean, clean_len, pos)) {
            if (!pp_handle_directive(&pp, clean + pos, line_end - pos, pp.cur_line, &out)) {
                x3d_sb_free(&out);
                X3dStatus st = pp.had_oom ? X3D_ERR_NOMEM : X3D_ERR_COMPILE;
                x3d_arena_destroy(&pp.arena);
                return st;
            }
            if (has_nl) {
                x3d_sb_append_c(&out, '\n');
                pp.cur_line++;
            }
            pos = has_nl ? (line_end + 1u) : line_end;
            continue;
        }

        if (!pp_is_active(&pp)) {
            if (has_nl) {
                x3d_sb_append_c(&out, '\n');
                pp.cur_line++;
            }
            pos = has_nl ? (line_end + 1u) : line_end;
            continue;
        }

        if (pp_line_is_blank(clean, clean_len, pos, line_end)) {
            if (has_nl) {
                x3d_sb_append_c(&out, '\n');
                pp.cur_line++;
            }
            pos = has_nl ? (line_end + 1u) : line_end;
            continue;
        }

        /* Active non-directive code: gather contiguous non-directive lines so
         * multi-line function-like macro invocations expand seamlessly. */
        pp.seen_any_token = true;
        size_t chunk_start = pos;
        size_t scan = has_nl ? (line_end + 1u) : line_end;
        while (scan < clean_len && !pp_line_is_directive(clean, clean_len, scan)) {
            while (scan < clean_len && clean[scan] != '\n') scan++;
            if (scan < clean_len && clean[scan] == '\n') scan++;
        }

        if (!pp_expand_text(&pp, clean + chunk_start, scan - chunk_start, &out, false, 0u)) {
            x3d_sb_free(&out);
            X3dStatus st = pp.had_oom ? X3D_ERR_NOMEM : X3D_ERR_COMPILE;
            x3d_arena_destroy(&pp.arena);
            return st;
        }
        pos = scan;
    }

    if (pp.if_depth > 0u) {
        pp_error(&pp, pp.if_stack[pp.if_depth - 1u].line, "unterminated #if/#ifdef/#ifndef block");
        x3d_sb_free(&out);
        x3d_arena_destroy(&pp.arena);
        return X3D_ERR_COMPILE;
    }

    if (out.oom || pp.had_oom) {
        x3d_sb_free(&out);
        x3d_arena_destroy(&pp.arena);
        return X3D_ERR_NOMEM;
    }

    /* Allocate exact-sized output buffer (len + 1) so strict byte-tracking allocators match on x3d_free */
    size_t final_len = out.len;
    char *exact = (char *)x3d_alloc(&a, final_len + 1u);
    if (!exact) {
        x3d_sb_free(&out);
        x3d_arena_destroy(&pp.arena);
        return X3D_ERR_NOMEM;
    }
    if (final_len > 0u && out.data) {
        memcpy(exact, out.data, final_len);
    }
    exact[final_len] = '\0';

    x3d_sb_free(&out);
    x3d_arena_destroy(&pp.arena);
    *out_expanded = exact;
    if (out_expanded_len) *out_expanded_len = final_len;
    return X3D_OK;
}
