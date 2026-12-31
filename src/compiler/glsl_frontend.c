/* xuper3d | Pure-C11 GLSL ES 1.00 & 3.00 Lexer, Parser, Type Checker & IR Lowering | 2026-12-31
 * @link: https://shezw.com | @author: shezw | @email: hello@shezw.com */
#include "xuper3d/x3d_ir.h"
#include "compiler/glsl_pp.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ==========================================================================
 * 1. Token & Lexer Definitions
 * ========================================================================== */

typedef enum {
    TOK_EOF = 0,
    TOK_ERR,
    TOK_IDENT,
    TOK_INT_LIT,
    TOK_UINT_LIT,
    TOK_FLOAT_LIT,
    TOK_BOOL_LIT,

    TOK_LPAREN,      /* ( */
    TOK_RPAREN,      /* ) */
    TOK_LBRACKET,    /* [ */
    TOK_RBRACKET,    /* ] */
    TOK_LBRACE,      /* { */
    TOK_RBRACE,      /* } */
    TOK_DOT,         /* . */
    TOK_COMMA,       /* , */
    TOK_SEMI,        /* ; */
    TOK_COLON,       /* : */
    TOK_QUESTION,    /* ? */
    TOK_TILDE,       /* ~ */
    TOK_BANG,        /* ! */
    TOK_PLUS,        /* + */
    TOK_MINUS,       /* - */
    TOK_STAR,        /* * */
    TOK_SLASH,       /* / */
    TOK_PERCENT,     /* % */
    TOK_LT,          /* < */
    TOK_GT,          /* > */
    TOK_AMP,         /* & */
    TOK_PIPE,        /* | */
    TOK_CARET,       /* ^ */
    TOK_EQ,          /* = */

    TOK_INC,         /* ++ */
    TOK_DEC,         /* -- */
    TOK_LE,          /* <= */
    TOK_GE,          /* >= */
    TOK_EQEQ,        /* == */
    TOK_BANGEQ,      /* != */
    TOK_ANDAND,      /* && */
    TOK_OROR,        /* || */
    TOK_XORXOR,      /* ^^ */
    TOK_SHL,         /* << */
    TOK_SHR,         /* >> */

    TOK_PLUSEQ,      /* += */
    TOK_MINUSEQ,     /* -= */
    TOK_STAREQ,      /* *= */
    TOK_SLASHEQ,     /* /= */
    TOK_PERCENTEQ,   /* %= */
    TOK_AMPEQ,       /* &= */
    TOK_PIPEEQ,      /* |= */
    TOK_CARETEQ,     /* ^= */
    TOK_SHLEQ,       /* <<= */
    TOK_SHREQ        /* >>= */
} GlslTokKind;

typedef struct {
    GlslTokKind kind;
    uint32_t    line;
    const char *text;
    size_t      len;
    int32_t     ival;
    uint32_t    uval;
    float       fval;
    bool        bval;
} GlslToken;

typedef struct {
    const char *src;
    size_t      len;
    size_t      pos;
    uint32_t    line;
    bool        at_line_start;
} GlslLexer;

typedef struct {
    GlslLexer lex;
    GlslToken cur;
} GlslLexSnap;

static inline bool gl_is_alpha(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

static inline bool gl_is_digit(char c)
{
    return c >= '0' && c <= '9';
}

static inline bool gl_is_alnum(char c)
{
    return gl_is_alpha(c) || gl_is_digit(c);
}

static inline bool gl_is_hex(char c)
{
    return gl_is_digit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

static void lex_skip_ws_and_directives(GlslLexer *lx)
{
    while (lx->pos < lx->len) {
        char c = lx->src[lx->pos];
        if (c == ' ' || c == '\t' || c == '\r' || c == '\v' || c == '\f') {
            lx->pos++;
            continue;
        }
        if (c == '\n') {
            lx->pos++;
            lx->line++;
            lx->at_line_start = true;
            continue;
        }
        if (c == '/' && lx->pos + 1u < lx->len && lx->src[lx->pos + 1u] == '/') {
            lx->pos += 2u;
            while (lx->pos < lx->len && lx->src[lx->pos] != '\n') lx->pos++;
            continue;
        }
        if (c == '/' && lx->pos + 1u < lx->len && lx->src[lx->pos + 1u] == '*') {
            lx->pos += 2u;
            while (lx->pos + 1u < lx->len) {
                if (lx->src[lx->pos] == '*' && lx->src[lx->pos + 1u] == '/') {
                    lx->pos += 2u;
                    break;
                }
                if (lx->src[lx->pos] == '\n') lx->line++;
                lx->pos++;
            }
            continue;
        }
        if (c == '#' && lx->at_line_start) {
            /* Handle '#line N' emitted by x3d_glsl_preprocess */
            lx->pos++;
            while (lx->pos < lx->len && (lx->src[lx->pos] == ' ' || lx->src[lx->pos] == '\t')) lx->pos++;
            if (lx->pos + 4u <= lx->len && memcmp(lx->src + lx->pos, "line", 4u) == 0 &&
                (lx->pos + 4u == lx->len || !gl_is_alnum(lx->src[lx->pos + 4u]))) {
                lx->pos += 4u;
                while (lx->pos < lx->len && (lx->src[lx->pos] == ' ' || lx->src[lx->pos] == '\t')) lx->pos++;
                if (lx->pos < lx->len && gl_is_digit(lx->src[lx->pos])) {
                    uint32_t nl = 0u;
                    while (lx->pos < lx->len && gl_is_digit(lx->src[lx->pos])) {
                        nl = nl * 10u + (uint32_t)(lx->src[lx->pos++] - '0');
                    }
                    while (lx->pos < lx->len && lx->src[lx->pos] != '\n') lx->pos++;
                    if (lx->pos < lx->len && lx->src[lx->pos] == '\n') lx->pos++;
                    lx->line = nl;
                    lx->at_line_start = true;
                    continue;
                }
            }
            while (lx->pos < lx->len && lx->src[lx->pos] != '\n') lx->pos++;
            continue;
        }
        break;
    }
}

static GlslToken lex_next(GlslLexer *lx)
{
    lex_skip_ws_and_directives(lx);
    GlslToken t;
    memset(&t, 0, sizeof(t));
    t.line = lx->line;
    t.text = lx->src + lx->pos;

    if (lx->pos >= lx->len) {
        t.kind = TOK_EOF;
        t.len = 0u;
        return t;
    }

    lx->at_line_start = false;
    size_t start = lx->pos;
    char c = lx->src[start];

    /* Identifiers & boolean literals */
    if (gl_is_alpha(c)) {
        lx->pos++;
        while (lx->pos < lx->len && gl_is_alnum(lx->src[lx->pos])) lx->pos++;
        t.len = lx->pos - start;
        if (t.len == 4u && memcmp(t.text, "true", 4u) == 0) {
            t.kind = TOK_BOOL_LIT;
            t.bval = true;
        } else if (t.len == 5u && memcmp(t.text, "false", 5u) == 0) {
            t.kind = TOK_BOOL_LIT;
            t.bval = false;
        } else {
            t.kind = TOK_IDENT;
        }
        return t;
    }

    /* Numeric literals: float vs hex/octal/decimal integer */
    if (gl_is_digit(c) || (c == '.' && start + 1u < lx->len && gl_is_digit(lx->src[start + 1u]))) {
        bool is_hex = (c == '0' && start + 1u < lx->len &&
                       (lx->src[start + 1u] == 'x' || lx->src[start + 1u] == 'X'));
        if (is_hex) {
            lx->pos += 2u;
            if (lx->pos >= lx->len || !gl_is_hex(lx->src[lx->pos])) {
                t.kind = TOK_ERR;
                t.len = lx->pos - start;
                return t;
            }
            uint64_t val = 0u;
            while (lx->pos < lx->len && gl_is_hex(lx->src[lx->pos])) {
                char hc = lx->src[lx->pos++];
                uint64_t d = (hc >= '0' && hc <= '9') ? (uint64_t)(hc - '0')
                           : (hc >= 'a' && hc <= 'f') ? (uint64_t)(hc - 'a' + 10)
                                                      : (uint64_t)(hc - 'A' + 10);
                val = (val << 4u) | (d & 0xFu);
            }
            bool is_u = false;
            if (lx->pos < lx->len && (lx->src[lx->pos] == 'u' || lx->src[lx->pos] == 'U')) {
                is_u = true;
                lx->pos++;
            }
            if (lx->pos < lx->len && gl_is_alpha(lx->src[lx->pos])) {
                t.kind = TOK_ERR;
                t.len = lx->pos - start;
                return t;
            }
            t.len = lx->pos - start;
            if (is_u) {
                t.kind = TOK_UINT_LIT;
                t.uval = (uint32_t)val;
            } else {
                t.kind = TOK_INT_LIT;
                t.ival = (int32_t)(uint32_t)val;
            }
            return t;
        }

        /* Scan leading digits to see if this is a float literal */
        size_t p = start;
        bool is_float = false;
        while (p < lx->len && gl_is_digit(lx->src[p])) p++;
        if (p < lx->len && lx->src[p] == '.') {
            is_float = true;
            p++;
            while (p < lx->len && gl_is_digit(lx->src[p])) p++;
        }
        if (p < lx->len && (lx->src[p] == 'e' || lx->src[p] == 'E')) {
            is_float = true;
            p++;
            if (p < lx->len && (lx->src[p] == '+' || lx->src[p] == '-')) p++;
            if (p >= lx->len || !gl_is_digit(lx->src[p])) {
                lx->pos = p;
                t.kind = TOK_ERR;
                t.len = p - start;
                return t;
            }
            while (p < lx->len && gl_is_digit(lx->src[p])) p++;
        }

        if (is_float) {
            size_t num_end = p;
            if (p < lx->len && (lx->src[p] == 'f' || lx->src[p] == 'F')) {
                p++;
            }
            if (p < lx->len && gl_is_alnum(lx->src[p])) {
                lx->pos = p + 1u;
                t.kind = TOK_ERR;
                t.len = lx->pos - start;
                return t;
            }
            char buf[128];
            size_t n = num_end - start;
            if (n >= sizeof(buf)) n = sizeof(buf) - 1u;
            memcpy(buf, lx->src + start, n);
            buf[n] = '\0';
            t.fval = strtof(buf, NULL);
            t.kind = TOK_FLOAT_LIT;
            t.len = p - start;
            lx->pos = p;
            return t;
        }

        /* Octal or decimal integer */
        uint64_t val = 0u;
        if (c == '0' && p > start + 1u) {
            for (size_t k = start + 1u; k < p; ++k) {
                char oc = lx->src[k];
                if (oc < '0' || oc > '7') {
                    lx->pos = p;
                    t.kind = TOK_ERR;
                    t.len = p - start;
                    return t;
                }
                val = (val << 3u) + (uint64_t)(oc - '0');
            }
        } else {
            for (size_t k = start; k < p; ++k) {
                val = val * 10u + (uint64_t)(lx->src[k] - '0');
            }
        }
        bool is_u = false;
        if (p < lx->len && (lx->src[p] == 'u' || lx->src[p] == 'U')) {
            is_u = true;
            p++;
        }
        if (p < lx->len && gl_is_alpha(lx->src[p])) {
            lx->pos = p + 1u;
            t.kind = TOK_ERR;
            t.len = lx->pos - start;
            return t;
        }
        lx->pos = p;
        t.len = p - start;
        if (is_u) {
            t.kind = TOK_UINT_LIT;
            t.uval = (uint32_t)val;
        } else {
            t.kind = TOK_INT_LIT;
            t.ival = (int32_t)(uint32_t)val;
        }
        return t;
    }

    /* 3-char, 2-char, and 1-char punctuators / operators */
    char c1 = (start + 1u < lx->len) ? lx->src[start + 1u] : '\0';
    char c2 = (start + 2u < lx->len) ? lx->src[start + 2u] : '\0';

    if (c == '<' && c1 == '<' && c2 == '=') { lx->pos += 3u; t.kind = TOK_SHLEQ; t.len = 3u; return t; }
    if (c == '>' && c1 == '>' && c2 == '=') { lx->pos += 3u; t.kind = TOK_SHREQ; t.len = 3u; return t; }

    lx->pos += 2u;
    t.len = 2u;
    if (c == '+' && c1 == '+') { t.kind = TOK_INC; return t; }
    if (c == '-' && c1 == '-') { t.kind = TOK_DEC; return t; }
    if (c == '<' && c1 == '=') { t.kind = TOK_LE; return t; }
    if (c == '>' && c1 == '=') { t.kind = TOK_GE; return t; }
    if (c == '=' && c1 == '=') { t.kind = TOK_EQEQ; return t; }
    if (c == '!' && c1 == '=') { t.kind = TOK_BANGEQ; return t; }
    if (c == '&' && c1 == '&') { t.kind = TOK_ANDAND; return t; }
    if (c == '|' && c1 == '|') { t.kind = TOK_OROR; return t; }
    if (c == '^' && c1 == '^') { t.kind = TOK_XORXOR; return t; }
    if (c == '<' && c1 == '<') { t.kind = TOK_SHL; return t; }
    if (c == '>' && c1 == '>') { t.kind = TOK_SHR; return t; }
    if (c == '+' && c1 == '=') { t.kind = TOK_PLUSEQ; return t; }
    if (c == '-' && c1 == '=') { t.kind = TOK_MINUSEQ; return t; }
    if (c == '*' && c1 == '=') { t.kind = TOK_STAREQ; return t; }
    if (c == '/' && c1 == '=') { t.kind = TOK_SLASHEQ; return t; }
    if (c == '%' && c1 == '=') { t.kind = TOK_PERCENTEQ; return t; }
    if (c == '&' && c1 == '=') { t.kind = TOK_AMPEQ; return t; }
    if (c == '|' && c1 == '=') { t.kind = TOK_PIPEEQ; return t; }
    if (c == '^' && c1 == '=') { t.kind = TOK_CARETEQ; return t; }

    lx->pos = start + 1u;
    t.len = 1u;
    switch (c) {
        case '(': t.kind = TOK_LPAREN; break;
        case ')': t.kind = TOK_RPAREN; break;
        case '[': t.kind = TOK_LBRACKET; break;
        case ']': t.kind = TOK_RBRACKET; break;
        case '{': t.kind = TOK_LBRACE; break;
        case '}': t.kind = TOK_RBRACE; break;
        case '.': t.kind = TOK_DOT; break;
        case ',': t.kind = TOK_COMMA; break;
        case ';': t.kind = TOK_SEMI; break;
        case ':': t.kind = TOK_COLON; break;
        case '?': t.kind = TOK_QUESTION; break;
        case '~': t.kind = TOK_TILDE; break;
        case '!': t.kind = TOK_BANG; break;
        case '+': t.kind = TOK_PLUS; break;
        case '-': t.kind = TOK_MINUS; break;
        case '*': t.kind = TOK_STAR; break;
        case '/': t.kind = TOK_SLASH; break;
        case '%': t.kind = TOK_PERCENT; break;
        case '<': t.kind = TOK_LT; break;
        case '>': t.kind = TOK_GT; break;
        case '&': t.kind = TOK_AMP; break;
        case '|': t.kind = TOK_PIPE; break;
        case '^': t.kind = TOK_CARET; break;
        case '=': t.kind = TOK_EQ; break;
        default:  t.kind = TOK_ERR; break;
    }
    return t;
}

/* ==========================================================================
 * 2. Parser Symbol Tables & Context
 * ========================================================================== */

#define GLSL_MAX_SCOPES      64u
#define GLSL_MAX_LOOP_DEPTH  32u
#define GLSL_MAX_FRAG_DATA   16u

typedef enum {
    SYM_VAR = 0,
    SYM_UBO_FIELD,
    SYM_STRUCT_TYPE,
    SYM_CONST_INT
} GlslSymKind;

typedef struct {
    const char *name;
    size_t      name_len;
    GlslSymKind kind;
    uint32_t    scope_depth;
    X3dVarId    var_id;
    uint32_t    ubo_field_idx;
    X3dTypeId   type_id;
    int32_t     const_ival;
} GlslSym;

typedef struct {
    const char  *name;
    X3dTypeId    return_type;
    uint32_t     param_count;
    X3dTypeId   *param_types;
    X3dParamDir *param_dirs;
    bool        *param_const;
    const char **param_names;
    X3dFuncId    ir_func_id;
    bool         has_body;
    uint32_t     decl_line;
} GlslFnSym;

typedef struct {
    X3dVarId   var_id;
    X3dIrExpr *init_expr;
    uint32_t   line;
} GlslGlobalInit;

typedef struct {
    X3dIrModule             *m;
    const X3dCompileOptions *opts;
    X3dGlslPpMeta            pp_meta;
    int32_t                  glsl_ver;
    GlslLexer                lex;
    GlslToken                cur;
    X3dStatus                status;

    GlslSym                 *syms;
    uint32_t                 sym_count;
    uint32_t                 sym_cap;
    uint32_t                 scope_marks[GLSL_MAX_SCOPES];
    uint32_t                 scope_depth;

    GlslFnSym               *fns;
    uint32_t                 fn_count;
    uint32_t                 fn_cap;

    GlslGlobalInit          *dyn_global_inits;
    uint32_t                 dyn_global_init_count;
    uint32_t                 dyn_global_init_cap;

    X3dFuncId                cur_func;
    X3dTypeId                cur_ret_type;
    X3dIrStmt               *cur_block;
    const char             **cur_fn_local_names;
    uint32_t                 cur_fn_local_name_count;
    uint32_t                 cur_fn_local_name_cap;

    uint32_t                 loop_depth;
    uint32_t                 switch_depth;
    X3dIrStmt               *loop_cont_steps[GLSL_MAX_LOOP_DEPTH];

    uint32_t                 temp_counter;
    uint32_t                 anon_struct_counter;
    uint32_t                 next_ubo_binding;
    bool                     default_ubo_row_major;

    X3dVarId                 bi_position;
    X3dVarId                 bi_point_size;
    X3dVarId                 bi_vertex_id;
    X3dVarId                 bi_instance_id;
    X3dVarId                 bi_frag_coord;
    X3dVarId                 bi_front_facing;
    X3dVarId                 bi_point_coord;
    X3dVarId                 bi_frag_depth;
    X3dVarId                 bi_frag_color;
    X3dVarId                 bi_frag_data[GLSL_MAX_FRAG_DATA];
    bool                     used_frag_color;
    bool                     used_frag_data;
} GlslParser;

/* ==========================================================================
 * 3. Diagnostics, Token Helpers, Scope & Type Utilities
 * ========================================================================== */

static void p_error(GlslParser *p, uint32_t line, const char *fmt, ...)
{
    if (p->status == X3D_OK) {
        p->status = X3D_ERR_COMPILE;
    }
    x3d_sb_printf(&p->m->diagnostics, "ERROR: 0:%u: ", line);
    va_list ap;
    va_start(ap, fmt);
    char buf[512];
    int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (n > 0) {
        size_t len = (size_t)n < sizeof(buf) ? (size_t)n : sizeof(buf) - 1u;
        x3d_sb_append_n(&p->m->diagnostics, buf, len);
    }
    x3d_sb_append_c(&p->m->diagnostics, '\n');
}

static void p_oom(GlslParser *p)
{
    p->status = X3D_ERR_NOMEM;
}

static inline bool tok_eq(const GlslToken *t, const char *kw)
{
    if (t->kind != TOK_IDENT) return false;
    size_t klen = strlen(kw);
    return t->len == klen && memcmp(t->text, kw, klen) == 0;
}

static inline bool str_eq_n(const char *a, size_t alen, const char *b)
{
    size_t blen = strlen(b);
    return alen == blen && memcmp(a, b, blen) == 0;
}

static void p_advance(GlslParser *p)
{
    p->cur = lex_next(&p->lex);
    if (p->cur.kind == TOK_ERR && p->status == X3D_OK) {
        p_error(p, p->cur.line, "malformed token '%.*s'", (int)p->cur.len, p->cur.text);
    }
}

static bool p_match(GlslParser *p, GlslTokKind k)
{
    if (p->cur.kind == k) {
        p_advance(p);
        return true;
    }
    return false;
}

static bool p_expect(GlslParser *p, GlslTokKind k, const char *what)
{
    if (p->cur.kind == k) {
        p_advance(p);
        return true;
    }
    p_error(p, p->cur.line, "expected %s, got '%.*s'", what,
            (int)(p->cur.len ? p->cur.len : 3u),
            p->cur.len ? p->cur.text : "EOF");
    return false;
}

static GlslLexSnap p_save_snap(const GlslParser *p)
{
    GlslLexSnap s;
    s.lex = p->lex;
    s.cur = p->cur;
    return s;
}

static void p_restore_snap(GlslParser *p, const GlslLexSnap *s)
{
    p->lex = s->lex;
    p->cur = s->cur;
}

static void scope_push(GlslParser *p)
{
    if (p->scope_depth + 1u >= GLSL_MAX_SCOPES) {
        p_error(p, p->cur.line, "lexical scope nesting limit exceeded");
        return;
    }
    p->scope_depth++;
    p->scope_marks[p->scope_depth] = p->sym_count;
}

static void scope_pop(GlslParser *p)
{
    if (p->scope_depth > 0u) {
        p->sym_count = p->scope_marks[p->scope_depth];
        p->scope_depth--;
    }
}

static const GlslSym *sym_find(const GlslParser *p, const char *name, size_t len)
{
    for (uint32_t i = p->sym_count; i > 0u; --i) {
        const GlslSym *s = &p->syms[i - 1u];
        if (s->name_len == len && memcmp(s->name, name, len) == 0) {
            return s;
        }
    }
    return NULL;
}

static const GlslSym *sym_find_cur_scope(const GlslParser *p, const char *name, size_t len)
{
    uint32_t mark = p->scope_marks[p->scope_depth];
    for (uint32_t i = p->sym_count; i > mark; --i) {
        const GlslSym *s = &p->syms[i - 1u];
        if (s->name_len == len && memcmp(s->name, name, len) == 0) {
            return s;
        }
    }
    return NULL;
}

static GlslSym *sym_push(GlslParser *p, const char *name, size_t len, GlslSymKind kind)
{
    if (p->sym_count >= p->sym_cap) {
        uint32_t ncap = p->sym_cap ? p->sym_cap * 2u : 128u;
        GlslSym *ns = (GlslSym *)x3d_arena_alloc(
            p->m->arena, (size_t)ncap * sizeof(GlslSym), _Alignof(GlslSym));
        if (!ns) { p_oom(p); return NULL; }
        if (p->sym_count && p->syms) {
            memcpy(ns, p->syms, (size_t)p->sym_count * sizeof(GlslSym));
        }
        p->syms = ns;
        p->sym_cap = ncap;
    }
    char *ncopy = x3d_arena_strndup(p->m->arena, name, len);
    if (!ncopy) { p_oom(p); return NULL; }
    GlslSym *s = &p->syms[p->sym_count++];
    memset(s, 0, sizeof(*s));
    s->name = ncopy;
    s->name_len = len;
    s->kind = kind;
    s->scope_depth = p->scope_depth;
    s->var_id = X3D_INVALID_ID;
    s->type_id = X3D_INVALID_ID;
    return s;
}

static const char *make_unique_local_name(GlslParser *p, const char *base_name)
{
    if (!base_name || !base_name[0]) base_name = "_param";
    char cand[160];
    uint32_t suffix = 0u;
    const char *chosen = base_name;

    for (;;) {
        bool clash = false;
        for (uint32_t i = 0u; i < p->cur_fn_local_name_count; ++i) {
            if (strcmp(p->cur_fn_local_names[i], chosen) == 0) {
                clash = true;
                break;
            }
        }
        if (!clash) break;
        suffix++;
        snprintf(cand, sizeof(cand), "%s_%u", base_name, suffix);
        chosen = cand;
    }

    char *stored = x3d_arena_strdup(p->m->arena, chosen);
    if (!stored) { p_oom(p); return base_name; }
    if (p->cur_fn_local_name_count >= p->cur_fn_local_name_cap) {
        uint32_t ncap = p->cur_fn_local_name_cap ? p->cur_fn_local_name_cap * 2u : 32u;
        const char **nn = (const char **)x3d_arena_alloc(
            p->m->arena, (size_t)ncap * sizeof(const char *), _Alignof(const char *));
        if (!nn) { p_oom(p); return stored; }
        if (p->cur_fn_local_name_count && p->cur_fn_local_names) {
            memcpy(nn, p->cur_fn_local_names, (size_t)p->cur_fn_local_name_count * sizeof(const char *));
        }
        p->cur_fn_local_names = nn;
        p->cur_fn_local_name_cap = ncap;
    }
    p->cur_fn_local_names[p->cur_fn_local_name_count++] = stored;
    return stored;
}

static void record_dyn_global_init(GlslParser *p, X3dVarId vid, X3dIrExpr *init, uint32_t line)
{
    if (p->dyn_global_init_count >= p->dyn_global_init_cap) {
        uint32_t ncap = p->dyn_global_init_cap ? p->dyn_global_init_cap * 2u : 16u;
        GlslGlobalInit *ni = (GlslGlobalInit *)x3d_arena_alloc(
            p->m->arena, (size_t)ncap * sizeof(GlslGlobalInit), _Alignof(GlslGlobalInit));
        if (!ni) { p_oom(p); return; }
        if (p->dyn_global_init_count && p->dyn_global_inits) {
            memcpy(ni, p->dyn_global_inits, (size_t)p->dyn_global_init_count * sizeof(GlslGlobalInit));
        }
        p->dyn_global_inits = ni;
        p->dyn_global_init_cap = ncap;
    }
    GlslGlobalInit *gi = &p->dyn_global_inits[p->dyn_global_init_count++];
    gi->var_id = vid;
    gi->init_expr = init;
    gi->line = line;
}

static inline const X3dIrType *ty_ptr(const GlslParser *p, X3dTypeId t)
{
    return (t < p->m->type_count) ? &p->m->types[t] : NULL;
}

static inline X3dIrTypeKind ty_kind(const GlslParser *p, X3dTypeId t)
{
    return (t < p->m->type_count) ? p->m->types[t].kind : X3D_TYPE_VOID;
}

static X3dTypeId ty_scalar(const GlslParser *p, X3dTypeId t)
{
    const X3dIrType *ty = ty_ptr(p, t);
    if (!ty) return p->m->t_void;
    if (ty->kind == X3D_TYPE_BOOL || ty->kind == X3D_TYPE_I32 ||
        ty->kind == X3D_TYPE_U32 || ty->kind == X3D_TYPE_F32 || ty->kind == X3D_TYPE_F16) {
        return t;
    }
    if (ty->kind == X3D_TYPE_VEC || ty->kind == X3D_TYPE_MAT) {
        return ty->elem_type;
    }
    return p->m->t_void;
}

static uint8_t ty_vec_cols(const GlslParser *p, X3dTypeId t)
{
    const X3dIrType *ty = ty_ptr(p, t);
    if (!ty) return 0u;
    if (ty->kind == X3D_TYPE_VEC) return ty->cols;
    if (ty->kind == X3D_TYPE_BOOL || ty->kind == X3D_TYPE_I32 ||
        ty->kind == X3D_TYPE_U32 || ty->kind == X3D_TYPE_F32) {
        return 1u;
    }
    return 0u;
}

static bool ty_is_float_sv(const GlslParser *p, X3dTypeId t)
{
    X3dIrTypeKind k = ty_kind(p, t);
    return (k == X3D_TYPE_F32) || (k == X3D_TYPE_VEC && ty_scalar(p, t) == p->m->t_f32);
}

static bool ty_is_int_sv(const GlslParser *p, X3dTypeId t)
{
    X3dIrTypeKind k = ty_kind(p, t);
    return (k == X3D_TYPE_I32) || (k == X3D_TYPE_VEC && ty_scalar(p, t) == p->m->t_i32);
}

static bool ty_is_uint_sv(const GlslParser *p, X3dTypeId t)
{
    X3dIrTypeKind k = ty_kind(p, t);
    return (k == X3D_TYPE_U32) || (k == X3D_TYPE_VEC && ty_scalar(p, t) == p->m->t_u32);
}

static bool ty_is_bool_sv(const GlslParser *p, X3dTypeId t)
{
    X3dIrTypeKind k = ty_kind(p, t);
    return (k == X3D_TYPE_BOOL) || (k == X3D_TYPE_VEC && ty_scalar(p, t) == p->m->t_bool);
}

static bool ty_is_numeric(const GlslParser *p, X3dTypeId t)
{
    X3dIrTypeKind k = ty_kind(p, t);
    if (k == X3D_TYPE_F32 || k == X3D_TYPE_I32 || k == X3D_TYPE_U32 || k == X3D_TYPE_MAT) return true;
    if (k == X3D_TYPE_VEC) {
        X3dTypeId s = ty_scalar(p, t);
        return s == p->m->t_f32 || s == p->m->t_i32 || s == p->m->t_u32;
    }
    return false;
}

static bool ty_has_opaque(const GlslParser *p, X3dTypeId t)
{
    const X3dIrType *ty = ty_ptr(p, t);
    if (!ty) return false;
    if (ty->kind == X3D_TYPE_COMBINED_SAMPLER || ty->kind == X3D_TYPE_TEXTURE ||
        ty->kind == X3D_TYPE_SAMPLER) {
        return true;
    }
    if (ty->kind == X3D_TYPE_ARRAY || ty->kind == X3D_TYPE_RUNTIME_ARRAY) {
        return ty_has_opaque(p, ty->elem_type);
    }
    if (ty->kind == X3D_TYPE_STRUCT) {
        for (uint32_t i = 0u; i < ty->field_count; ++i) {
            if (ty_has_opaque(p, ty->fields[i].type)) return true;
        }
    }
    return false;
}

static X3dTypeId ty_to_bvec_or_bool(GlslParser *p, X3dTypeId t)
{
    const X3dIrType *ty = ty_ptr(p, t);
    if (ty && ty->kind == X3D_TYPE_VEC) {
        return x3d_ir_type_vec(p->m, p->m->t_bool, ty->cols);
    }
    return p->m->t_bool;
}

static X3dTypeId make_combined_sampler(GlslParser *p, X3dTypeId elem, X3dIrTexDim dim, bool shadow)
{
    X3dIrType t;
    memset(&t, 0, sizeof(t));
    t.kind = X3D_TYPE_COMBINED_SAMPLER;
    t.elem_type = elem;
    t.tex_dim = dim;
    t.is_depth_tex = shadow;
    t.is_comparison_sampler = shadow;
    return x3d_ir_add_type(p->m, &t);
}

static X3dTypeId resolve_builtin_type(GlslParser *p, const char *s, size_t n)
{
    X3dIrModule *m = p->m;
    if (str_eq_n(s, n, "void"))  return m->t_void;
    if (str_eq_n(s, n, "bool"))  return m->t_bool;
    if (str_eq_n(s, n, "int"))   return m->t_i32;
    if (str_eq_n(s, n, "uint"))  return m->t_u32;
    if (str_eq_n(s, n, "float")) return m->t_f32;

    if (n == 4u && memcmp(s, "vec", 3u) == 0 && s[3] >= '2' && s[3] <= '4') {
        return x3d_ir_type_vec(m, m->t_f32, (uint8_t)(s[3] - '0'));
    }
    if (n == 5u && memcmp(s, "ivec", 4u) == 0 && s[4] >= '2' && s[4] <= '4') {
        return x3d_ir_type_vec(m, m->t_i32, (uint8_t)(s[4] - '0'));
    }
    if (n == 5u && memcmp(s, "uvec", 4u) == 0 && s[4] >= '2' && s[4] <= '4') {
        return x3d_ir_type_vec(m, m->t_u32, (uint8_t)(s[4] - '0'));
    }
    if (n == 5u && memcmp(s, "bvec", 4u) == 0 && s[4] >= '2' && s[4] <= '4') {
        return x3d_ir_type_vec(m, m->t_bool, (uint8_t)(s[4] - '0'));
    }

    if (n == 4u && memcmp(s, "mat", 3u) == 0 && s[3] >= '2' && s[3] <= '4') {
        uint8_t d = (uint8_t)(s[3] - '0');
        return x3d_ir_type_mat(m, d, d);
    }
    if (n == 6u && memcmp(s, "mat", 3u) == 0 && s[4] == 'x' &&
        s[3] >= '2' && s[3] <= '4' && s[5] >= '2' && s[5] <= '4') {
        return x3d_ir_type_mat(m, (uint8_t)(s[3] - '0'), (uint8_t)(s[5] - '0'));
    }

    if (str_eq_n(s, n, "sampler2D"))            return make_combined_sampler(p, m->t_f32, X3D_TEX_DIM_2D, false);
    if (str_eq_n(s, n, "sampler3D"))            return make_combined_sampler(p, m->t_f32, X3D_TEX_DIM_3D, false);
    if (str_eq_n(s, n, "samplerCube"))          return make_combined_sampler(p, m->t_f32, X3D_TEX_DIM_CUBE, false);
    if (str_eq_n(s, n, "sampler2DArray"))       return make_combined_sampler(p, m->t_f32, X3D_TEX_DIM_2D_ARRAY, false);
    if (str_eq_n(s, n, "sampler2DShadow"))      return make_combined_sampler(p, m->t_f32, X3D_TEX_DIM_2D, true);
    if (str_eq_n(s, n, "samplerCubeShadow"))    return make_combined_sampler(p, m->t_f32, X3D_TEX_DIM_CUBE, true);
    if (str_eq_n(s, n, "sampler2DArrayShadow")) return make_combined_sampler(p, m->t_f32, X3D_TEX_DIM_2D_ARRAY, true);

    if (str_eq_n(s, n, "isampler2D"))           return make_combined_sampler(p, m->t_i32, X3D_TEX_DIM_2D, false);
    if (str_eq_n(s, n, "isampler3D"))           return make_combined_sampler(p, m->t_i32, X3D_TEX_DIM_3D, false);
    if (str_eq_n(s, n, "isamplerCube"))         return make_combined_sampler(p, m->t_i32, X3D_TEX_DIM_CUBE, false);
    if (str_eq_n(s, n, "isampler2DArray"))      return make_combined_sampler(p, m->t_i32, X3D_TEX_DIM_2D_ARRAY, false);

    if (str_eq_n(s, n, "usampler2D"))           return make_combined_sampler(p, m->t_u32, X3D_TEX_DIM_2D, false);
    if (str_eq_n(s, n, "usampler3D"))           return make_combined_sampler(p, m->t_u32, X3D_TEX_DIM_3D, false);
    if (str_eq_n(s, n, "usamplerCube"))         return make_combined_sampler(p, m->t_u32, X3D_TEX_DIM_CUBE, false);
    if (str_eq_n(s, n, "usampler2DArray"))      return make_combined_sampler(p, m->t_u32, X3D_TEX_DIM_2D_ARRAY, false);

    return X3D_INVALID_ID;
}

static X3dTypeId lookup_any_type(GlslParser *p, const char *s, size_t n)
{
    X3dTypeId bt = resolve_builtin_type(p, s, n);
    if (bt != X3D_INVALID_ID) return bt;
    const GlslSym *sym = sym_find(p, s, n);
    if (sym && sym->kind == SYM_STRUCT_TYPE) return sym->type_id;
    return X3D_INVALID_ID;
}

/* ==========================================================================
 * 4. Stage Builtins & Constant Expression Folding
 * ========================================================================== */

static X3dVarId create_global_builtin(GlslParser *p, const char *name, X3dTypeId type,
                                      X3dStorageClass sc, X3dBuiltin bi, int32_t loc, bool ro)
{
    X3dIrVar v;
    memset(&v, 0, sizeof(v));
    v.name = name;
    v.type = type;
    v.storage = sc;
    v.precision = X3D_PRECISION_HIGHP;
    v.builtin = bi;
    v.interp = X3D_INTERP_SMOOTH;
    v.location = loc;
    v.texture_slot = -1;
    v.sampler_slot = -1;
    v.read_only = ro;
    return x3d_ir_add_var(p->m, &v, true);
}

static X3dVarId resolve_stage_builtin_var(GlslParser *p, const char *s, size_t n, uint32_t line)
{
    X3dIrModule *m = p->m;
    X3dShaderStage st = p->opts->stage;

    if (str_eq_n(s, n, "gl_Position")) {
        if (st != X3D_STAGE_VERTEX) {
            p_error(p, line, "'gl_Position' is only available in vertex shaders");
            return X3D_INVALID_ID;
        }
        if (p->bi_position == X3D_INVALID_ID) {
            X3dTypeId v4 = x3d_ir_type_vec(m, m->t_f32, 4u);
            p->bi_position = create_global_builtin(p, "gl_Position", v4, X3D_STORAGE_STAGE_OUT, X3D_BUILTIN_POSITION, -1, false);
        }
        return p->bi_position;
    }
    if (str_eq_n(s, n, "gl_PointSize")) {
        if (st != X3D_STAGE_VERTEX) {
            p_error(p, line, "'gl_PointSize' is only available in vertex shaders");
            return X3D_INVALID_ID;
        }
        if (p->bi_point_size == X3D_INVALID_ID) {
            p->bi_point_size = create_global_builtin(p, "gl_PointSize", m->t_f32, X3D_STORAGE_STAGE_OUT, X3D_BUILTIN_POINT_SIZE, -1, false);
        }
        return p->bi_point_size;
    }
    if (str_eq_n(s, n, "gl_VertexID")) {
        if (st != X3D_STAGE_VERTEX || p->glsl_ver < 300) {
            p_error(p, line, "'gl_VertexID' requires GLSL ES 3.00 vertex shader");
            return X3D_INVALID_ID;
        }
        if (p->bi_vertex_id == X3D_INVALID_ID) {
            p->bi_vertex_id = create_global_builtin(p, "gl_VertexID", m->t_i32, X3D_STORAGE_STAGE_IN, X3D_BUILTIN_VERTEX_INDEX, -1, true);
        }
        return p->bi_vertex_id;
    }
    if (str_eq_n(s, n, "gl_InstanceID")) {
        if (st != X3D_STAGE_VERTEX || p->glsl_ver < 300) {
            p_error(p, line, "'gl_InstanceID' requires GLSL ES 3.00 vertex shader");
            return X3D_INVALID_ID;
        }
        if (p->bi_instance_id == X3D_INVALID_ID) {
            p->bi_instance_id = create_global_builtin(p, "gl_InstanceID", m->t_i32, X3D_STORAGE_STAGE_IN, X3D_BUILTIN_INSTANCE_INDEX, -1, true);
        }
        return p->bi_instance_id;
    }
    if (str_eq_n(s, n, "gl_FragCoord")) {
        if (st != X3D_STAGE_FRAGMENT) {
            p_error(p, line, "'gl_FragCoord' is only available in fragment shaders");
            return X3D_INVALID_ID;
        }
        if (p->bi_frag_coord == X3D_INVALID_ID) {
            X3dTypeId v4 = x3d_ir_type_vec(m, m->t_f32, 4u);
            p->bi_frag_coord = create_global_builtin(p, "gl_FragCoord", v4, X3D_STORAGE_STAGE_IN, X3D_BUILTIN_FRAG_COORD, -1, true);
        }
        return p->bi_frag_coord;
    }
    if (str_eq_n(s, n, "gl_FrontFacing")) {
        if (st != X3D_STAGE_FRAGMENT) {
            p_error(p, line, "'gl_FrontFacing' is only available in fragment shaders");
            return X3D_INVALID_ID;
        }
        if (p->bi_front_facing == X3D_INVALID_ID) {
            p->bi_front_facing = create_global_builtin(p, "gl_FrontFacing", m->t_bool, X3D_STORAGE_STAGE_IN, X3D_BUILTIN_FRONT_FACING, -1, true);
        }
        return p->bi_front_facing;
    }
    if (str_eq_n(s, n, "gl_PointCoord")) {
        if (st != X3D_STAGE_FRAGMENT) {
            p_error(p, line, "'gl_PointCoord' is only available in fragment shaders");
            return X3D_INVALID_ID;
        }
        if (p->bi_point_coord == X3D_INVALID_ID) {
            X3dTypeId v2 = x3d_ir_type_vec(m, m->t_f32, 2u);
            p->bi_point_coord = create_global_builtin(p, "gl_PointCoord", v2, X3D_STORAGE_STAGE_IN, X3D_BUILTIN_POINT_COORD, -1, true);
        }
        return p->bi_point_coord;
    }
    if (str_eq_n(s, n, "gl_FragDepth") || str_eq_n(s, n, "gl_FragDepthEXT")) {
        if (st != X3D_STAGE_FRAGMENT) {
            p_error(p, line, "'%.*s' is only available in fragment shaders", (int)n, s);
            return X3D_INVALID_ID;
        }
        if (str_eq_n(s, n, "gl_FragDepth") && p->glsl_ver < 300) {
            p_error(p, line, "'gl_FragDepth' requires GLSL ES 3.00 (use gl_FragDepthEXT in ES 1.00)");
            return X3D_INVALID_ID;
        }
        if (p->bi_frag_depth == X3D_INVALID_ID) {
            p->bi_frag_depth = create_global_builtin(p, "gl_FragDepth", m->t_f32, X3D_STORAGE_STAGE_OUT, X3D_BUILTIN_FRAG_DEPTH, -1, false);
        }
        return p->bi_frag_depth;
    }
    if (str_eq_n(s, n, "gl_FragColor")) {
        if (st != X3D_STAGE_FRAGMENT) {
            p_error(p, line, "'gl_FragColor' is only available in fragment shaders");
            return X3D_INVALID_ID;
        }
        if (p->glsl_ver >= 300) {
            p_error(p, line, "'gl_FragColor' is removed in GLSL ES 3.00; declare an 'out vec4' variable");
            return X3D_INVALID_ID;
        }
        if (p->used_frag_data) {
            p_error(p, line, "cannot mix 'gl_FragColor' and 'gl_FragData' in the same fragment shader");
            return X3D_INVALID_ID;
        }
        p->used_frag_color = true;
        if (p->bi_frag_color == X3D_INVALID_ID) {
            X3dTypeId v4 = x3d_ir_type_vec(m, m->t_f32, 4u);
            p->bi_frag_color = create_global_builtin(p, "x3d_FragColor", v4, X3D_STORAGE_STAGE_OUT, X3D_BUILTIN_NONE, 0, false);
        }
        return p->bi_frag_color;
    }
    return X3D_INVALID_ID;
}

static X3dVarId resolve_frag_data_var(GlslParser *p, int32_t idx, uint32_t line)
{
    if (p->opts->stage != X3D_STAGE_FRAGMENT) {
        p_error(p, line, "'gl_FragData' is only available in fragment shaders");
        return X3D_INVALID_ID;
    }
    if (p->glsl_ver >= 300) {
        p_error(p, line, "'gl_FragData' is removed in GLSL ES 3.00; declare 'layout(location=N) out vec4'");
        return X3D_INVALID_ID;
    }
    if (p->used_frag_color) {
        p_error(p, line, "cannot mix 'gl_FragColor' and 'gl_FragData' in the same fragment shader");
        return X3D_INVALID_ID;
    }
    uint32_t max_db = p->opts->max_draw_buffers ? p->opts->max_draw_buffers : 8u;
    if (max_db > GLSL_MAX_FRAG_DATA) max_db = GLSL_MAX_FRAG_DATA;
    if (idx < 0 || (uint32_t)idx >= max_db) {
        p_error(p, line, "'gl_FragData[%d]' index out of bounds [0, %u)", (int)idx, max_db);
        return X3D_INVALID_ID;
    }
    p->used_frag_data = true;
    if (p->bi_frag_data[idx] == X3D_INVALID_ID) {
        char nm[32];
        snprintf(nm, sizeof(nm), "x3d_FragData%d", (int)idx);
        X3dTypeId v4 = x3d_ir_type_vec(p->m, p->m->t_f32, 4u);
        p->bi_frag_data[idx] = create_global_builtin(p, nm, v4, X3D_STORAGE_STAGE_OUT, X3D_BUILTIN_NONE, idx, false);
    }
    return p->bi_frag_data[idx];
}

typedef struct {
    X3dIrTypeKind kind;
    union {
        bool     b;
        int32_t  i;
        uint32_t u;
        float    f;
    } v;
} ConstVal;

static X3dIrExpr *make_lit_bool(X3dIrModule *m, bool b, uint32_t line)
{
    X3dIrExpr *e = x3d_ir_expr_new(m, X3D_EXPR_LIT_BOOL, m->t_bool, line);
    if (e) e->u.bval = b;
    return e;
}

static X3dIrExpr *make_lit_int(X3dIrModule *m, int32_t v, uint32_t line)
{
    X3dIrExpr *e = x3d_ir_expr_new(m, X3D_EXPR_LIT_INT, m->t_i32, line);
    if (e) e->u.ival = v;
    return e;
}

static X3dIrExpr *make_lit_uint(X3dIrModule *m, uint32_t v, uint32_t line)
{
    X3dIrExpr *e = x3d_ir_expr_new(m, X3D_EXPR_LIT_UINT, m->t_u32, line);
    if (e) e->u.uval = v;
    return e;
}

static X3dIrExpr *make_lit_float(X3dIrModule *m, float v, uint32_t line)
{
    X3dIrExpr *e = x3d_ir_expr_new(m, X3D_EXPR_LIT_FLOAT, m->t_f32, line);
    if (e) e->u.fval = v;
    return e;
}

static X3dIrExpr *make_var_expr(GlslParser *p, X3dVarId vid, uint32_t line)
{
    if (vid >= p->m->var_count) return NULL;
    X3dIrExpr *e = x3d_ir_expr_new(p->m, X3D_EXPR_VAR, p->m->vars[vid].type, line);
    if (e) e->u.var_id = vid;
    return e;
}

static bool is_scalar_lit_expr(const X3dIrExpr *e)
{
    return e && (e->kind == X3D_EXPR_LIT_BOOL || e->kind == X3D_EXPR_LIT_INT ||
                 e->kind == X3D_EXPR_LIT_UINT || e->kind == X3D_EXPR_LIT_FLOAT);
}

static X3dIrExpr *make_const_scalar_lit(X3dIrModule *m, ConstVal cv, X3dIrTypeKind tk, uint32_t line)
{
    if (tk == X3D_TYPE_BOOL) {
        bool b = (cv.kind == X3D_TYPE_BOOL) ? cv.v.b
               : (cv.kind == X3D_TYPE_I32)  ? (cv.v.i != 0)
               : (cv.kind == X3D_TYPE_U32)  ? (cv.v.u != 0u)
                                            : (cv.v.f != 0.0f);
        return make_lit_bool(m, b, line);
    }
    if (tk == X3D_TYPE_I32) {
        int32_t i = (cv.kind == X3D_TYPE_BOOL) ? (cv.v.b ? 1 : 0)
                  : (cv.kind == X3D_TYPE_I32)  ? cv.v.i
                  : (cv.kind == X3D_TYPE_U32)  ? (int32_t)cv.v.u
                                               : (int32_t)cv.v.f;
        return make_lit_int(m, i, line);
    }
    if (tk == X3D_TYPE_U32) {
        uint32_t u = (cv.kind == X3D_TYPE_BOOL) ? (cv.v.b ? 1u : 0u)
                   : (cv.kind == X3D_TYPE_I32)  ? (uint32_t)cv.v.i
                   : (cv.kind == X3D_TYPE_U32)  ? cv.v.u
                                                : (cv.v.f >= 0.0f ? (uint32_t)cv.v.f : (uint32_t)(int32_t)cv.v.f);
        return make_lit_uint(m, u, line);
    }
    float f = (cv.kind == X3D_TYPE_BOOL) ? (cv.v.b ? 1.0f : 0.0f)
            : (cv.kind == X3D_TYPE_I32)  ? (float)cv.v.i
            : (cv.kind == X3D_TYPE_U32)  ? (float)cv.v.u
                                         : cv.v.f;
    return make_lit_float(m, f, line);
}

static bool eval_const_scalar(const GlslParser *p, const X3dIrExpr *e, ConstVal *out, int depth);

static bool eval_const_builtin_scalar(const GlslParser *p, X3dBuiltinFn fn,
                                      X3dIrExpr *const *args, uint32_t argc,
                                      ConstVal *out, int depth)
{
    ConstVal a0 = {0}, a1 = {0}, a2 = {0};
    if (argc >= 1u && !eval_const_scalar(p, args[0], &a0, depth + 1)) return false;
    if (argc >= 2u && !eval_const_scalar(p, args[1], &a1, depth + 1)) return false;
    if (argc >= 3u && !eval_const_scalar(p, args[2], &a2, depth + 1)) return false;

    if (argc == 1u && a0.kind == X3D_TYPE_F32) {
        float x = a0.v.f;
        out->kind = X3D_TYPE_F32;
        switch (fn) {
            case X3D_BFN_SIN:          out->v.f = sinf(x); return true;
            case X3D_BFN_COS:          out->v.f = cosf(x); return true;
            case X3D_BFN_TAN:          out->v.f = tanf(x); return true;
            case X3D_BFN_ASIN:         out->v.f = asinf(x); return true;
            case X3D_BFN_ACOS:         out->v.f = acosf(x); return true;
            case X3D_BFN_ATAN:         out->v.f = atanf(x); return true;
            case X3D_BFN_SINH:         out->v.f = sinhf(x); return true;
            case X3D_BFN_COSH:         out->v.f = coshf(x); return true;
            case X3D_BFN_TANH:         out->v.f = tanhf(x); return true;
            case X3D_BFN_RADIANS:      out->v.f = x * (3.14159265358979323846f / 180.0f); return true;
            case X3D_BFN_DEGREES:      out->v.f = x * (180.0f / 3.14159265358979323846f); return true;
            case X3D_BFN_EXP:          out->v.f = expf(x); return true;
            case X3D_BFN_LOG:          if (x <= 0.0f) return false; out->v.f = logf(x); return true;
            case X3D_BFN_EXP2:         out->v.f = exp2f(x); return true;
            case X3D_BFN_LOG2:         if (x <= 0.0f) return false; out->v.f = log2f(x); return true;
            case X3D_BFN_SQRT:         if (x < 0.0f) return false; out->v.f = sqrtf(x); return true;
            case X3D_BFN_INVERSE_SQRT: if (x <= 0.0f) return false; out->v.f = 1.0f / sqrtf(x); return true;
            case X3D_BFN_ABS:          out->v.f = fabsf(x); return true;
            case X3D_BFN_SIGN:         out->v.f = (x > 0.0f) ? 1.0f : ((x < 0.0f) ? -1.0f : 0.0f); return true;
            case X3D_BFN_FLOOR:        out->v.f = floorf(x); return true;
            case X3D_BFN_TRUNC:        out->v.f = truncf(x); return true;
            case X3D_BFN_ROUND:        out->v.f = roundf(x); return true;
            case X3D_BFN_CEIL:         out->v.f = ceilf(x); return true;
            case X3D_BFN_FRACT:        out->v.f = x - floorf(x); return true;
            case X3D_BFN_LENGTH:       out->v.f = fabsf(x); return true;
            case X3D_BFN_NORMALIZE:    out->v.f = (x >= 0.0f) ? 1.0f : -1.0f; return true;
            default: break;
        }
    } else if (argc == 1u && a0.kind == X3D_TYPE_I32) {
        out->kind = X3D_TYPE_I32;
        if (fn == X3D_BFN_ABS)  { out->v.i = a0.v.i < 0 ? -a0.v.i : a0.v.i; return true; }
        if (fn == X3D_BFN_SIGN) { out->v.i = (a0.v.i > 0) ? 1 : ((a0.v.i < 0) ? -1 : 0); return true; }
    } else if (argc == 2u && a0.kind == X3D_TYPE_F32 && a1.kind == X3D_TYPE_F32) {
        float x = a0.v.f, y = a1.v.f;
        out->kind = X3D_TYPE_F32;
        switch (fn) {
            case X3D_BFN_ATAN:
            case X3D_BFN_ATAN2:    out->v.f = atan2f(x, y); return true;
            case X3D_BFN_POW:      if (x < 0.0f || (x == 0.0f && y <= 0.0f)) return false; out->v.f = powf(x, y); return true;
            case X3D_BFN_MOD:      if (y == 0.0f) return false; out->v.f = x - y * floorf(x / y); return true;
            case X3D_BFN_MIN:      out->v.f = x < y ? x : y; return true;
            case X3D_BFN_MAX:      out->v.f = x > y ? x : y; return true;
            case X3D_BFN_STEP:     out->v.f = (y < x) ? 0.0f : 1.0f; return true;
            case X3D_BFN_DISTANCE: out->v.f = fabsf(x - y); return true;
            case X3D_BFN_DOT:      out->v.f = x * y; return true;
            default: break;
        }
    } else if (argc == 2u && a0.kind == X3D_TYPE_I32 && a1.kind == X3D_TYPE_I32) {
        out->kind = X3D_TYPE_I32;
        if (fn == X3D_BFN_MIN) { out->v.i = a0.v.i < a1.v.i ? a0.v.i : a1.v.i; return true; }
        if (fn == X3D_BFN_MAX) { out->v.i = a0.v.i > a1.v.i ? a0.v.i : a1.v.i; return true; }
    } else if (argc == 2u && a0.kind == X3D_TYPE_U32 && a1.kind == X3D_TYPE_U32) {
        out->kind = X3D_TYPE_U32;
        if (fn == X3D_BFN_MIN) { out->v.u = a0.v.u < a1.v.u ? a0.v.u : a1.v.u; return true; }
        if (fn == X3D_BFN_MAX) { out->v.u = a0.v.u > a1.v.u ? a0.v.u : a1.v.u; return true; }
    } else if (argc == 3u && a0.kind == X3D_TYPE_F32 && a1.kind == X3D_TYPE_F32) {
        float x = a0.v.f, y = a1.v.f;
        out->kind = X3D_TYPE_F32;
        if (fn == X3D_BFN_CLAMP && a2.kind == X3D_TYPE_F32) {
            float lo = y, hi = a2.v.f;
            out->v.f = x < lo ? lo : (x > hi ? hi : x);
            return true;
        }
        if (fn == X3D_BFN_MIX && a2.kind == X3D_TYPE_F32) {
            out->v.f = x * (1.0f - a2.v.f) + y * a2.v.f;
            return true;
        }
        if (fn == X3D_BFN_MIX && a2.kind == X3D_TYPE_BOOL) {
            out->v.f = a2.v.b ? y : x;
            return true;
        }
        if (fn == X3D_BFN_SMOOTHSTEP && a2.kind == X3D_TYPE_F32) {
            if (x == y) return false;
            float t = (a2.v.f - x) / (y - x);
            if (t < 0.0f) t = 0.0f;
            else if (t > 1.0f) t = 1.0f;
            out->v.f = t * t * (3.0f - 2.0f * t);
            return true;
        }
    }
    return false;
}

static bool eval_const_scalar(const GlslParser *p, const X3dIrExpr *e, ConstVal *out, int depth)
{
    if (!e || depth > 24) return false;
    const X3dIrModule *m = p->m;

    switch (e->kind) {
        case X3D_EXPR_LIT_BOOL:
            out->kind = X3D_TYPE_BOOL; out->v.b = e->u.bval; return true;
        case X3D_EXPR_LIT_INT:
            out->kind = X3D_TYPE_I32; out->v.i = e->u.ival; return true;
        case X3D_EXPR_LIT_UINT:
            out->kind = X3D_TYPE_U32; out->v.u = e->u.uval; return true;
        case X3D_EXPR_LIT_FLOAT:
            out->kind = X3D_TYPE_F32; out->v.f = e->u.fval; return true;

        case X3D_EXPR_VAR:
            if (e->u.var_id < m->var_count) {
                const X3dIrVar *v = &m->vars[e->u.var_id];
                if (v->is_const && v->init_expr) {
                    return eval_const_scalar(p, v->init_expr, out, depth + 1);
                }
            }
            return false;

        case X3D_EXPR_SWIZZLE:
            if (e->u.swizzle.len == 1u && e->u.swizzle.base) {
                const X3dIrExpr *b = e->u.swizzle.base;
                while (b && b->kind == X3D_EXPR_VAR && b->u.var_id < m->var_count &&
                       m->vars[b->u.var_id].is_const && m->vars[b->u.var_id].init_expr) {
                    b = m->vars[b->u.var_id].init_expr;
                }
                if (b && b->kind == X3D_EXPR_CONSTRUCT) {
                    if (b->u.construct.arg_count == 1u) {
                        return eval_const_scalar(p, b->u.construct.args[0], out, depth + 1);
                    }
                    if (e->u.swizzle.comps[0] < b->u.construct.arg_count) {
                        return eval_const_scalar(p, b->u.construct.args[e->u.swizzle.comps[0]], out, depth + 1);
                    }
                }
            }
            return false;

        case X3D_EXPR_INDEX:
            if (e->u.index.base && e->u.index.index) {
                ConstVal idx_cv;
                if (!eval_const_scalar(p, e->u.index.index, &idx_cv, depth + 1)) return false;
                int32_t idx = -1;
                if (idx_cv.kind == X3D_TYPE_I32) idx = idx_cv.v.i;
                else if (idx_cv.kind == X3D_TYPE_U32) idx = (int32_t)idx_cv.v.u;
                if (idx < 0) return false;
                const X3dIrExpr *b = e->u.index.base;
                while (b && b->kind == X3D_EXPR_VAR && b->u.var_id < m->var_count &&
                       m->vars[b->u.var_id].is_const && m->vars[b->u.var_id].init_expr) {
                    b = m->vars[b->u.var_id].init_expr;
                }
                if (b && b->kind == X3D_EXPR_CONSTRUCT && (uint32_t)idx < b->u.construct.arg_count) {
                    return eval_const_scalar(p, b->u.construct.args[idx], out, depth + 1);
                }
            }
            return false;

        case X3D_EXPR_CALL_BUILTIN:
            return eval_const_builtin_scalar(p, e->u.call_builtin.fn,
                                             e->u.call_builtin.args, e->u.call_builtin.arg_count,
                                             out, depth);

        case X3D_EXPR_CAST: {
            ConstVal cv;
            if (!eval_const_scalar(p, e->u.cast.arg, &cv, depth + 1)) return false;
            X3dIrTypeKind tk = ty_kind(p, e->type);
            out->kind = tk;
            if (tk == X3D_TYPE_BOOL) {
                out->v.b = (cv.kind == X3D_TYPE_BOOL) ? cv.v.b
                         : (cv.kind == X3D_TYPE_I32)  ? (cv.v.i != 0)
                         : (cv.kind == X3D_TYPE_U32)  ? (cv.v.u != 0u)
                                                      : (cv.v.f != 0.0f);
                return true;
            }
            if (tk == X3D_TYPE_I32) {
                out->v.i = (cv.kind == X3D_TYPE_BOOL) ? (cv.v.b ? 1 : 0)
                         : (cv.kind == X3D_TYPE_I32)  ? cv.v.i
                         : (cv.kind == X3D_TYPE_U32)  ? (int32_t)cv.v.u
                                                      : (int32_t)cv.v.f;
                return true;
            }
            if (tk == X3D_TYPE_U32) {
                out->v.u = (cv.kind == X3D_TYPE_BOOL) ? (cv.v.b ? 1u : 0u)
                         : (cv.kind == X3D_TYPE_I32)  ? (uint32_t)cv.v.i
                         : (cv.kind == X3D_TYPE_U32)  ? cv.v.u
                                                      : (cv.v.f >= 0.0f ? (uint32_t)cv.v.f : (uint32_t)(int32_t)cv.v.f);
                return true;
            }
            if (tk == X3D_TYPE_F32) {
                out->v.f = (cv.kind == X3D_TYPE_BOOL) ? (cv.v.b ? 1.0f : 0.0f)
                         : (cv.kind == X3D_TYPE_I32)  ? (float)cv.v.i
                         : (cv.kind == X3D_TYPE_U32)  ? (float)cv.v.u
                                                      : cv.v.f;
                return true;
            }
            return false;
        }

        case X3D_EXPR_UNARY: {
            ConstVal cv;
            if (!eval_const_scalar(p, e->u.unary.arg, &cv, depth + 1)) return false;
            out->kind = cv.kind;
            if (e->u.unary.op == X3D_UNARY_NEG) {
                if (cv.kind == X3D_TYPE_I32) { out->v.i = (int32_t)(0u - (uint32_t)cv.v.i); return true; }
                if (cv.kind == X3D_TYPE_U32) { out->v.u = 0u - cv.v.u; return true; }
                if (cv.kind == X3D_TYPE_F32) { out->v.f = -cv.v.f; return true; }
            } else if (e->u.unary.op == X3D_UNARY_NOT && cv.kind == X3D_TYPE_BOOL) {
                out->v.b = !cv.v.b; return true;
            } else if (e->u.unary.op == X3D_UNARY_BIT_NOT) {
                if (cv.kind == X3D_TYPE_I32) { out->v.i = ~cv.v.i; return true; }
                if (cv.kind == X3D_TYPE_U32) { out->v.u = ~cv.v.u; return true; }
            }
            return false;
        }

        case X3D_EXPR_BINARY: {
            ConstVal a, b;
            if (!eval_const_scalar(p, e->u.binary.lhs, &a, depth + 1)) return false;
            if (!eval_const_scalar(p, e->u.binary.rhs, &b, depth + 1)) return false;
            X3dBinaryOp op = e->u.binary.op;
            if (a.kind == X3D_TYPE_I32 && (b.kind == X3D_TYPE_I32 || b.kind == X3D_TYPE_U32)) {
                int32_t lv = a.v.i;
                int32_t rv = (b.kind == X3D_TYPE_U32) ? (int32_t)b.v.u : b.v.i;
                out->kind = X3D_TYPE_I32;
                switch (op) {
                    case X3D_BIN_ADD: out->v.i = (int32_t)((uint32_t)lv + (uint32_t)rv); return true;
                    case X3D_BIN_SUB: out->v.i = (int32_t)((uint32_t)lv - (uint32_t)rv); return true;
                    case X3D_BIN_MUL: out->v.i = (int32_t)((uint32_t)lv * (uint32_t)rv); return true;
                    case X3D_BIN_DIV: if (rv == 0) return false; out->v.i = lv / rv; return true;
                    case X3D_BIN_MOD: if (rv == 0) return false; out->v.i = lv % rv; return true;
                    case X3D_BIN_BIT_AND: out->v.i = lv & rv; return true;
                    case X3D_BIN_BIT_OR:  out->v.i = lv | rv; return true;
                    case X3D_BIN_BIT_XOR: out->v.i = lv ^ rv; return true;
                    case X3D_BIN_SHL: out->v.i = (int32_t)((uint32_t)lv << ((uint32_t)rv & 31u)); return true;
                    case X3D_BIN_SHR: out->v.i = lv >> ((uint32_t)rv & 31u); return true;
                    case X3D_BIN_EQ: out->kind = X3D_TYPE_BOOL; out->v.b = (lv == rv); return true;
                    case X3D_BIN_NE: out->kind = X3D_TYPE_BOOL; out->v.b = (lv != rv); return true;
                    case X3D_BIN_LT: out->kind = X3D_TYPE_BOOL; out->v.b = (lv < rv);  return true;
                    case X3D_BIN_LE: out->kind = X3D_TYPE_BOOL; out->v.b = (lv <= rv); return true;
                    case X3D_BIN_GT: out->kind = X3D_TYPE_BOOL; out->v.b = (lv > rv);  return true;
                    case X3D_BIN_GE: out->kind = X3D_TYPE_BOOL; out->v.b = (lv >= rv); return true;
                    default: break;
                }
            } else if (a.kind == X3D_TYPE_U32 && (b.kind == X3D_TYPE_U32 || b.kind == X3D_TYPE_I32)) {
                uint32_t lv = a.v.u;
                uint32_t rv = (b.kind == X3D_TYPE_I32) ? (uint32_t)b.v.i : b.v.u;
                out->kind = X3D_TYPE_U32;
                switch (op) {
                    case X3D_BIN_ADD: out->v.u = lv + rv; return true;
                    case X3D_BIN_SUB: out->v.u = lv - rv; return true;
                    case X3D_BIN_MUL: out->v.u = lv * rv; return true;
                    case X3D_BIN_DIV: if (rv == 0u) return false; out->v.u = lv / rv; return true;
                    case X3D_BIN_MOD: if (rv == 0u) return false; out->v.u = lv % rv; return true;
                    case X3D_BIN_BIT_AND: out->v.u = lv & rv; return true;
                    case X3D_BIN_BIT_OR:  out->v.u = lv | rv; return true;
                    case X3D_BIN_BIT_XOR: out->v.u = lv ^ rv; return true;
                    case X3D_BIN_SHL: out->v.u = lv << (rv & 31u); return true;
                    case X3D_BIN_SHR: out->v.u = lv >> (rv & 31u); return true;
                    case X3D_BIN_EQ: out->kind = X3D_TYPE_BOOL; out->v.b = (lv == rv); return true;
                    case X3D_BIN_NE: out->kind = X3D_TYPE_BOOL; out->v.b = (lv != rv); return true;
                    case X3D_BIN_LT: out->kind = X3D_TYPE_BOOL; out->v.b = (lv < rv);  return true;
                    case X3D_BIN_LE: out->kind = X3D_TYPE_BOOL; out->v.b = (lv <= rv); return true;
                    case X3D_BIN_GT: out->kind = X3D_TYPE_BOOL; out->v.b = (lv > rv);  return true;
                    case X3D_BIN_GE: out->kind = X3D_TYPE_BOOL; out->v.b = (lv >= rv); return true;
                    default: break;
                }
            } else if (a.kind == X3D_TYPE_F32 && b.kind == X3D_TYPE_F32) {
                out->kind = X3D_TYPE_F32;
                switch (op) {
                    case X3D_BIN_ADD: out->v.f = a.v.f + b.v.f; return true;
                    case X3D_BIN_SUB: out->v.f = a.v.f - b.v.f; return true;
                    case X3D_BIN_MUL: out->v.f = a.v.f * b.v.f; return true;
                    case X3D_BIN_DIV: if (b.v.f == 0.0f) return false; out->v.f = a.v.f / b.v.f; return true;
                    case X3D_BIN_EQ: out->kind = X3D_TYPE_BOOL; out->v.b = (a.v.f == b.v.f); return true;
                    case X3D_BIN_NE: out->kind = X3D_TYPE_BOOL; out->v.b = (a.v.f != b.v.f); return true;
                    case X3D_BIN_LT: out->kind = X3D_TYPE_BOOL; out->v.b = (a.v.f < b.v.f);  return true;
                    case X3D_BIN_LE: out->kind = X3D_TYPE_BOOL; out->v.b = (a.v.f <= b.v.f); return true;
                    case X3D_BIN_GT: out->kind = X3D_TYPE_BOOL; out->v.b = (a.v.f > b.v.f);  return true;
                    case X3D_BIN_GE: out->kind = X3D_TYPE_BOOL; out->v.b = (a.v.f >= b.v.f); return true;
                    default: break;
                }
            } else if (a.kind == X3D_TYPE_BOOL && b.kind == X3D_TYPE_BOOL) {
                out->kind = X3D_TYPE_BOOL;
                switch (op) {
                    case X3D_BIN_LOGICAL_AND: out->v.b = a.v.b && b.v.b; return true;
                    case X3D_BIN_LOGICAL_OR:  out->v.b = a.v.b || b.v.b; return true;
                    case X3D_BIN_LOGICAL_XOR: out->v.b = (a.v.b != b.v.b); return true;
                    case X3D_BIN_EQ:          out->v.b = (a.v.b == b.v.b); return true;
                    case X3D_BIN_NE:          out->v.b = (a.v.b != b.v.b); return true;
                    default: break;
                }
            }
            return false;
        }

        case X3D_EXPR_SELECT: {
            ConstVal c;
            if (!eval_const_scalar(p, e->u.select.cond, &c, depth + 1) || c.kind != X3D_TYPE_BOOL) return false;
            return eval_const_scalar(p, c.v.b ? e->u.select.then_e : e->u.select.else_e, out, depth + 1);
        }

        default:
            return false;
    }
}

static bool eval_const_int32(const GlslParser *p, const X3dIrExpr *e, int32_t *out_i)
{
    ConstVal cv;
    if (!eval_const_scalar(p, e, &cv, 0)) return false;
    if (cv.kind == X3D_TYPE_I32) { *out_i = cv.v.i; return true; }
    if (cv.kind == X3D_TYPE_U32) { *out_i = (int32_t)cv.v.u; return true; }
    return false;
}

static X3dIrExpr *fold_const_expr(GlslParser *p, X3dIrExpr *e, int depth)
{
    if (!e || depth > 24) return e;
    X3dIrModule *m = p->m;
    if (e->kind == X3D_EXPR_LIT_BOOL || e->kind == X3D_EXPR_LIT_INT ||
        e->kind == X3D_EXPR_LIT_UINT || e->kind == X3D_EXPR_LIT_FLOAT) {
        return e;
    }

    ConstVal cv;
    if (eval_const_scalar(p, e, &cv, 0)) {
        switch (cv.kind) {
            case X3D_TYPE_BOOL: return make_lit_bool(m, cv.v.b, e->line);
            case X3D_TYPE_I32:  return make_lit_int(m, cv.v.i, e->line);
            case X3D_TYPE_U32:  return make_lit_uint(m, cv.v.u, e->line);
            case X3D_TYPE_F32:  return make_lit_float(m, cv.v.f, e->line);
            default: break;
        }
    }

    if (e->kind == X3D_EXPR_VAR && e->u.var_id < m->var_count) {
        const X3dIrVar *v = &m->vars[e->u.var_id];
        if (v->is_const && v->init_expr) {
            return fold_const_expr(p, v->init_expr, depth + 1);
        }
    }

    if (e->kind == X3D_EXPR_CONSTRUCT) {
        uint32_t n = e->u.construct.arg_count;
        X3dIrExpr **nargs = (X3dIrExpr **)x3d_arena_alloc(
            m->arena, (size_t)(n ? n : 1u) * sizeof(X3dIrExpr *), _Alignof(X3dIrExpr *));
        if (!nargs) { p_oom(p); return e; }
        for (uint32_t i = 0u; i < n; ++i) {
            nargs[i] = fold_const_expr(p, e->u.construct.args[i], depth + 1);
        }

        /* Normalize constant vector constructors (splats, mixed sub-vectors, casts) to N scalar literals */
        if (ty_kind(p, e->type) == X3D_TYPE_VEC && e->type < m->type_count) {
            uint32_t cols = m->types[e->type].cols;
            X3dIrTypeKind ek = ty_kind(p, m->types[e->type].elem_type);
            ConstVal comps[4];
            uint32_t got = 0u;
            bool all_const = (cols >= 2u && cols <= 4u);

            if (all_const && n == 1u && eval_const_scalar(p, nargs[0], &comps[0], 0)) {
                for (uint32_t c = 1u; c < cols; ++c) comps[c] = comps[0];
                got = cols;
            } else if (all_const) {
                for (uint32_t i = 0u; i < n && got < cols; ++i) {
                    ConstVal sc;
                    if (eval_const_scalar(p, nargs[i], &sc, 0)) {
                        comps[got++] = sc;
                    } else if (nargs[i] && nargs[i]->kind == X3D_EXPR_CONSTRUCT) {
                        for (uint32_t j = 0u; j < nargs[i]->u.construct.arg_count && got < cols; ++j) {
                            if (!eval_const_scalar(p, nargs[i]->u.construct.args[j], &sc, 0)) {
                                all_const = false;
                                break;
                            }
                            comps[got++] = sc;
                        }
                        if (!all_const) break;
                    } else {
                        all_const = false;
                        break;
                    }
                }
            }
            if (all_const && got == cols) {
                X3dIrExpr **flat_args = (X3dIrExpr **)x3d_arena_alloc(
                    m->arena, (size_t)cols * sizeof(X3dIrExpr *), _Alignof(X3dIrExpr *));
                if (flat_args) {
                    for (uint32_t c = 0u; c < cols; ++c) {
                        flat_args[c] = make_const_scalar_lit(m, comps[c], ek, e->line);
                    }
                    X3dIrExpr *ne = x3d_ir_expr_new(m, X3D_EXPR_CONSTRUCT, e->type, e->line);
                    if (ne) {
                        ne->u.construct.args = flat_args;
                        ne->u.construct.arg_count = cols;
                        return ne;
                    }
                }
            }
        }

        X3dIrExpr *ne = x3d_ir_expr_new(m, X3D_EXPR_CONSTRUCT, e->type, e->line);
        if (!ne) { p_oom(p); return e; }
        ne->u.construct.args = nargs;
        ne->u.construct.arg_count = n;
        return ne;
    }

    if (e->kind == X3D_EXPR_SWIZZLE && e->u.swizzle.len >= 1u) {
        X3dIrExpr *fb = fold_const_expr(p, e->u.swizzle.base, depth + 1);
        if (fb && fb->kind == X3D_EXPR_CONSTRUCT) {
            if (e->u.swizzle.len == 1u) {
                uint32_t idx = (fb->u.construct.arg_count == 1u) ? 0u : e->u.swizzle.comps[0];
                if (idx < fb->u.construct.arg_count) {
                    return fold_const_expr(p, fb->u.construct.args[idx], depth + 1);
                }
            } else {
                uint32_t n = e->u.swizzle.len;
                X3dIrExpr **nargs = (X3dIrExpr **)x3d_arena_alloc(
                    m->arena, (size_t)n * sizeof(X3dIrExpr *), _Alignof(X3dIrExpr *));
                if (nargs) {
                    bool ok = true;
                    for (uint32_t i = 0u; i < n; ++i) {
                        uint32_t idx = (fb->u.construct.arg_count == 1u) ? 0u : e->u.swizzle.comps[i];
                        if (idx >= fb->u.construct.arg_count) { ok = false; break; }
                        nargs[i] = fb->u.construct.args[idx];
                    }
                    if (ok) {
                        X3dIrExpr *ne = x3d_ir_expr_new(m, X3D_EXPR_CONSTRUCT, e->type, e->line);
                        if (ne) {
                            ne->u.construct.args = nargs;
                            ne->u.construct.arg_count = n;
                            return ne;
                        }
                    }
                }
            }
        }
    }

    if (e->kind == X3D_EXPR_INDEX && e->u.index.base && e->u.index.index) {
        X3dIrExpr *fb = fold_const_expr(p, e->u.index.base, depth + 1);
        int32_t idx = -1;
        if (fb && fb->kind == X3D_EXPR_CONSTRUCT &&
            eval_const_int32(p, e->u.index.index, &idx) &&
            idx >= 0 && (uint32_t)idx < fb->u.construct.arg_count) {
            return fold_const_expr(p, fb->u.construct.args[idx], depth + 1);
        }
    }

    if (e->kind == X3D_EXPR_UNARY && ty_kind(p, e->type) == X3D_TYPE_VEC) {
        X3dIrExpr *fa = fold_const_expr(p, e->u.unary.arg, depth + 1);
        if (fa && fa->kind == X3D_EXPR_CONSTRUCT) {
            uint32_t n = fa->u.construct.arg_count;
            X3dIrExpr **nargs = (X3dIrExpr **)x3d_arena_alloc(
                m->arena, (size_t)n * sizeof(X3dIrExpr *), _Alignof(X3dIrExpr *));
            if (nargs) {
                for (uint32_t i = 0u; i < n; ++i) {
                    X3dIrExpr *u = x3d_ir_expr_new(m, X3D_EXPR_UNARY, fa->u.construct.args[i]->type, e->line);
                    if (u) {
                        u->u.unary.op = e->u.unary.op;
                        u->u.unary.arg = fa->u.construct.args[i];
                        nargs[i] = fold_const_expr(p, u, depth + 1);
                    }
                }
                X3dIrExpr *ne = x3d_ir_expr_new(m, X3D_EXPR_CONSTRUCT, e->type, e->line);
                if (ne) {
                    ne->u.construct.args = nargs;
                    ne->u.construct.arg_count = n;
                    return ne;
                }
            }
        }
    }

    if (e->kind == X3D_EXPR_BINARY && ty_kind(p, e->type) == X3D_TYPE_VEC && e->type < m->type_count) {
        X3dIrExpr *fl = fold_const_expr(p, e->u.binary.lhs, depth + 1);
        X3dIrExpr *fr = fold_const_expr(p, e->u.binary.rhs, depth + 1);
        uint32_t cols = m->types[e->type].cols;
        X3dTypeId elem_tid = m->types[e->type].elem_type;
        bool l_vec = (fl && fl->kind == X3D_EXPR_CONSTRUCT && fl->u.construct.arg_count == cols);
        bool r_vec = (fr && fr->kind == X3D_EXPR_CONSTRUCT && fr->u.construct.arg_count == cols);
        bool l_sc  = is_scalar_lit_expr(fl);
        bool r_sc  = is_scalar_lit_expr(fr);
        if ((l_vec && r_vec) || (l_vec && r_sc) || (l_sc && r_vec)) {
            X3dIrExpr **nargs = (X3dIrExpr **)x3d_arena_alloc(
                m->arena, (size_t)cols * sizeof(X3dIrExpr *), _Alignof(X3dIrExpr *));
            if (nargs) {
                for (uint32_t i = 0u; i < cols; ++i) {
                    X3dIrExpr *b = x3d_ir_expr_new(m, X3D_EXPR_BINARY, elem_tid, e->line);
                    if (b) {
                        b->u.binary.op = e->u.binary.op;
                        b->u.binary.lhs = l_vec ? fl->u.construct.args[i] : fl;
                        b->u.binary.rhs = r_vec ? fr->u.construct.args[i] : fr;
                        nargs[i] = fold_const_expr(p, b, depth + 1);
                    }
                }
                X3dIrExpr *ne = x3d_ir_expr_new(m, X3D_EXPR_CONSTRUCT, e->type, e->line);
                if (ne) {
                    ne->u.construct.args = nargs;
                    ne->u.construct.arg_count = cols;
                    return ne;
                }
            }
        }
    }
    return e;
}

static bool is_pure_const_tree(const X3dIrExpr *e)
{
    if (!e) return false;
    if (e->kind == X3D_EXPR_LIT_BOOL || e->kind == X3D_EXPR_LIT_INT ||
        e->kind == X3D_EXPR_LIT_UINT || e->kind == X3D_EXPR_LIT_FLOAT) {
        return true;
    }
    if (e->kind == X3D_EXPR_CONSTRUCT) {
        for (uint32_t i = 0u; i < e->u.construct.arg_count; ++i) {
            if (!is_pure_const_tree(e->u.construct.args[i])) return false;
        }
        return true;
    }
    return false;
}

/* ==========================================================================
 * 5. Lvalue Checking, Temporaries, Casts, Constructors & Equality
 * ========================================================================== */

static bool check_mutable_lvalue(GlslParser *p, const X3dIrExpr *e, uint32_t line, const char *ctx_msg)
{
    if (!e) return false;
    if (ty_has_opaque(p, e->type)) {
        p_error(p, line, "cannot modify opaque sampler/texture in %s", ctx_msg);
        return false;
    }

    const X3dIrExpr *cur = e;
    while (cur) {
        if (cur->kind == X3D_EXPR_VAR) {
            if (cur->u.var_id >= p->m->var_count) return false;
            const X3dIrVar *v = &p->m->vars[cur->u.var_id];
            if (v->is_const || v->read_only) {
                p_error(p, line, "cannot modify const/read-only variable '%s' in %s",
                        v->name ? v->name : "", ctx_msg);
                return false;
            }
            if (v->storage == X3D_STORAGE_UNIFORM_CONSTANT ||
                v->storage == X3D_STORAGE_UNIFORM ||
                v->storage == X3D_STORAGE_STAGE_IN) {
                p_error(p, line, "cannot modify input/uniform variable '%s' in %s",
                        v->name ? v->name : "", ctx_msg);
                return false;
            }
            return true;
        }
        if (cur->kind == X3D_EXPR_SWIZZLE) {
            /* Duplicate components in lvalue swizzle (e.g. v.xx = ...) are illegal in GLSL */
            for (uint8_t i = 0u; i < cur->u.swizzle.len; ++i) {
                for (uint8_t j = i + 1u; j < cur->u.swizzle.len; ++j) {
                    if (cur->u.swizzle.comps[i] == cur->u.swizzle.comps[j]) {
                        p_error(p, line, "swizzle with duplicate components is not a valid lvalue in %s", ctx_msg);
                        return false;
                    }
                }
            }
            cur = cur->u.swizzle.base;
            continue;
        }
        if (cur->kind == X3D_EXPR_MEMBER) {
            cur = cur->u.member.base;
            continue;
        }
        if (cur->kind == X3D_EXPR_INDEX) {
            cur = cur->u.index.base;
            continue;
        }
        break;
    }

    p_error(p, line, "expression is not an assignable lvalue in %s", ctx_msg);
    return false;
}

static bool expr_is_pure_cheap(const X3dIrExpr *e)
{
    if (!e) return true;
    switch (e->kind) {
        case X3D_EXPR_LIT_BOOL:
        case X3D_EXPR_LIT_INT:
        case X3D_EXPR_LIT_UINT:
        case X3D_EXPR_LIT_FLOAT:
        case X3D_EXPR_VAR:
            return true;
        case X3D_EXPR_SWIZZLE:
            return expr_is_pure_cheap(e->u.swizzle.base);
        case X3D_EXPR_MEMBER:
            return expr_is_pure_cheap(e->u.member.base);
        case X3D_EXPR_INDEX:
            return expr_is_pure_cheap(e->u.index.base) && expr_is_pure_cheap(e->u.index.index);
        default:
            return false;
    }
}

static X3dIrExpr *bind_temp(GlslParser *p, X3dIrExpr *e, uint32_t line)
{
    if (!e || expr_is_pure_cheap(e) || !p->cur_block || p->cur_func == X3D_INVALID_ID) {
        return e;
    }
    char tname[48];
    snprintf(tname, sizeof(tname), "_x3d_t%u", p->temp_counter++);
    X3dIrVar tv;
    memset(&tv, 0, sizeof(tv));
    tv.name = make_unique_local_name(p, tname);
    tv.type = e->type;
    tv.storage = X3D_STORAGE_FUNCTION;
    tv.precision = X3D_PRECISION_HIGHP;
    tv.location = -1;
    tv.texture_slot = -1;
    tv.sampler_slot = -1;
    tv.init_expr = e;

    X3dVarId tid = x3d_ir_add_var(p->m, &tv, false);
    if (tid == X3D_INVALID_ID) { p_oom(p); return e; }
    x3d_ir_func_add_local(p->m, p->cur_func, tid);

    X3dIrStmt *ds = x3d_ir_stmt_new(p->m, X3D_STMT_VAR_DECL, line);
    if (!ds) { p_oom(p); return e; }
    ds->u.var_decl.var_id = tid;
    ds->u.var_decl.init = e;
    x3d_ir_block_push(p->m, p->cur_block, ds);

    return make_var_expr(p, tid, line);
}

static X3dIrExpr *make_swizzle1(GlslParser *p, X3dIrExpr *vec_expr, uint8_t comp, uint32_t line)
{
    if (!vec_expr) return NULL;
    X3dTypeId sc = ty_scalar(p, vec_expr->type);
    X3dIrExpr *sw = x3d_ir_expr_new(p->m, X3D_EXPR_SWIZZLE, sc, line);
    if (!sw) { p_oom(p); return NULL; }
    sw->u.swizzle.base = vec_expr;
    sw->u.swizzle.comps[0] = comp;
    sw->u.swizzle.len = 1u;
    return sw;
}

static X3dIrExpr *make_index_const(GlslParser *p, X3dIrExpr *base, X3dTypeId elem_type, uint32_t idx, uint32_t line)
{
    X3dIrExpr *ie = x3d_ir_expr_new(p->m, X3D_EXPR_INDEX, elem_type, line);
    if (!ie) { p_oom(p); return NULL; }
    ie->u.index.base = base;
    ie->u.index.index = make_lit_int(p->m, (int32_t)idx, line);
    ie->u.index.clamp_len = 0u;
    return ie;
}

static X3dIrExpr *splat_scalar_to_vec(GlslParser *p, X3dIrExpr *sc_expr, X3dTypeId vec_type, uint32_t line)
{
    const X3dIrType *vt = ty_ptr(p, vec_type);
    if (!sc_expr || !vt || vt->kind != X3D_TYPE_VEC) return sc_expr;
    uint32_t cols = vt->cols;
    X3dIrExpr *base = bind_temp(p, sc_expr, line);
    X3dIrExpr **args = (X3dIrExpr **)x3d_arena_alloc(
        p->m->arena, (size_t)cols * sizeof(X3dIrExpr *), _Alignof(X3dIrExpr *));
    if (!args) { p_oom(p); return NULL; }
    for (uint32_t i = 0u; i < cols; ++i) args[i] = base;
    X3dIrExpr *ce = x3d_ir_expr_new(p->m, X3D_EXPR_CONSTRUCT, vec_type, line);
    if (!ce) { p_oom(p); return NULL; }
    ce->u.construct.args = args;
    ce->u.construct.arg_count = cols;
    return ce;
}

static X3dIrExpr *build_scalar_cast(GlslParser *p, X3dTypeId dst_scalar, X3dIrExpr *arg, uint32_t line)
{
    if (!arg) return NULL;
    if (arg->type == dst_scalar) return arg;
    X3dIrTypeKind ak = ty_kind(p, arg->type);
    if (ak != X3D_TYPE_BOOL && ak != X3D_TYPE_I32 && ak != X3D_TYPE_U32 && ak != X3D_TYPE_F32) {
        p_error(p, line, "cannot convert non-scalar value in scalar conversion");
        return NULL;
    }
    X3dIrExpr *ce = x3d_ir_expr_new(p->m, X3D_EXPR_CAST, dst_scalar, line);
    if (!ce) { p_oom(p); return NULL; }
    ce->u.cast.arg = arg;
    return ce;
}

static bool flatten_ctor_scalars(GlslParser *p, X3dIrExpr *arg, X3dTypeId dst_scalar,
                                 X3dIrExpr **out, uint32_t *io_filled, uint32_t max_need, uint32_t line)
{
    if (!arg) return false;
    X3dIrTypeKind k = ty_kind(p, arg->type);
    if (k == X3D_TYPE_BOOL || k == X3D_TYPE_I32 || k == X3D_TYPE_U32 || k == X3D_TYPE_F32) {
        X3dIrExpr *c = build_scalar_cast(p, dst_scalar, arg, line);
        if (!c) return false;
        out[(*io_filled)++] = c;
        return true;
    }
    if (k == X3D_TYPE_VEC) {
        uint8_t cols = ty_ptr(p, arg->type)->cols;
        uint32_t take = cols;
        if (*io_filled + take > max_need) take = max_need - *io_filled;
        X3dIrExpr *base = (take > 1u) ? bind_temp(p, arg, line) : arg;
        for (uint32_t i = 0u; i < take; ++i) {
            X3dIrExpr *comp = make_swizzle1(p, base, (uint8_t)i, line);
            X3dIrExpr *c = build_scalar_cast(p, dst_scalar, comp, line);
            if (!c) return false;
            out[(*io_filled)++] = c;
        }
        return true;
    }
    if (k == X3D_TYPE_MAT) {
        uint8_t cols = ty_ptr(p, arg->type)->cols;
        uint8_t rows = ty_ptr(p, arg->type)->rows;
        X3dTypeId elem = ty_ptr(p, arg->type)->elem_type;
        X3dTypeId col_vt = x3d_ir_type_vec(p->m, elem, rows);
        X3dIrExpr *base = bind_temp(p, arg, line);
        for (uint32_t c = 0u; c < cols && *io_filled < max_need; ++c) {
            X3dIrExpr *col_e = make_index_const(p, base, col_vt, c, line);
            for (uint32_t r = 0u; r < rows && *io_filled < max_need; ++r) {
                X3dIrExpr *comp = make_swizzle1(p, col_e, (uint8_t)r, line);
                X3dIrExpr *cast_e = build_scalar_cast(p, dst_scalar, comp, line);
                if (!cast_e) return false;
                out[(*io_filled)++] = cast_e;
            }
        }
        return true;
    }
    p_error(p, line, "invalid argument type in composite constructor");
    return false;
}

static X3dIrExpr *build_type_constructor(GlslParser *p, X3dTypeId dst_type,
                                         X3dIrExpr **args, uint32_t arg_count, uint32_t line)
{
    X3dIrModule *m = p->m;
    const X3dIrType *dt = ty_ptr(p, dst_type);
    if (!dt) return NULL;
    if (arg_count == 0u) {
        p_error(p, line, "type constructor requires at least one argument");
        return NULL;
    }

    /* 1. Scalar constructor: bool(x), int(x), uint(x), float(x) */
    if (dt->kind == X3D_TYPE_BOOL || dt->kind == X3D_TYPE_I32 ||
        dt->kind == X3D_TYPE_U32 || dt->kind == X3D_TYPE_F32) {
        if (arg_count != 1u) {
            p_error(p, line, "scalar constructor expects exactly 1 argument, got %u", arg_count);
            return NULL;
        }
        X3dIrExpr *a = args[0];
        if (!a) return NULL;
        X3dIrTypeKind ak = ty_kind(p, a->type);
        if (ak == X3D_TYPE_VEC) {
            a = make_swizzle1(p, a, 0u, line);
        } else if (ak == X3D_TYPE_MAT) {
            X3dTypeId col_t = x3d_ir_type_vec(m, ty_ptr(p, a->type)->elem_type, ty_ptr(p, a->type)->rows);
            a = make_swizzle1(p, make_index_const(p, a, col_t, 0u, line), 0u, line);
        }
        return build_scalar_cast(p, dst_type, a, line);
    }

    /* 2. Vector constructor: vecN, ivecN, uvecN, bvecN */
    if (dt->kind == X3D_TYPE_VEC) {
        uint8_t cols = dt->cols;
        X3dTypeId dst_sc = dt->elem_type;

        if (arg_count == 1u && args[0]) {
            X3dIrTypeKind ak = ty_kind(p, args[0]->type);
            if (ak == X3D_TYPE_BOOL || ak == X3D_TYPE_I32 || ak == X3D_TYPE_U32 || ak == X3D_TYPE_F32) {
                X3dIrExpr *sc = build_scalar_cast(p, dst_sc, args[0], line);
                return splat_scalar_to_vec(p, sc, dst_type, line);
            }
            if (ak == X3D_TYPE_VEC) {
                uint8_t acols = ty_ptr(p, args[0]->type)->cols;
                if (acols < cols) {
                    p_error(p, line, "not enough components in vector constructor (got %u, need %u)", acols, cols);
                    return NULL;
                }
                if (args[0]->type == dst_type) return args[0];
                if (ty_scalar(p, args[0]->type) == dst_sc && acols > cols) {
                    X3dIrExpr *sw = x3d_ir_expr_new(m, X3D_EXPR_SWIZZLE, dst_type, line);
                    if (!sw) { p_oom(p); return NULL; }
                    sw->u.swizzle.base = args[0];
                    for (uint8_t i = 0u; i < cols; ++i) sw->u.swizzle.comps[i] = i;
                    sw->u.swizzle.len = cols;
                    return sw;
                }
            }
        }

        X3dIrExpr **cargs = (X3dIrExpr **)x3d_arena_alloc(
            m->arena, (size_t)cols * sizeof(X3dIrExpr *), _Alignof(X3dIrExpr *));
        if (!cargs) { p_oom(p); return NULL; }
        uint32_t filled = 0u;
        for (uint32_t i = 0u; i < arg_count; ++i) {
            if (filled >= cols) {
                p_error(p, line, "too many arguments in vector constructor");
                return NULL;
            }
            if (!flatten_ctor_scalars(p, args[i], dst_sc, cargs, &filled, cols, line)) return NULL;
        }
        if (filled < cols) {
            p_error(p, line, "not enough components in vector constructor (got %u, need %u)", filled, cols);
            return NULL;
        }
        X3dIrExpr *ce = x3d_ir_expr_new(m, X3D_EXPR_CONSTRUCT, dst_type, line);
        if (!ce) { p_oom(p); return NULL; }
        ce->u.construct.args = cargs;
        ce->u.construct.arg_count = cols;
        return ce;
    }

    /* 3. Matrix constructor: matCxR (canonicalized to C column-vector arguments of vec<R>) */
    if (dt->kind == X3D_TYPE_MAT) {
        uint8_t cols = dt->cols;
        uint8_t rows = dt->rows;
        X3dTypeId col_vt = x3d_ir_type_vec(m, m->t_f32, rows);
        X3dIrExpr **col_args = (X3dIrExpr **)x3d_arena_alloc(
            m->arena, (size_t)cols * sizeof(X3dIrExpr *), _Alignof(X3dIrExpr *));
        if (!col_args) { p_oom(p); return NULL; }

        if (arg_count == 1u && args[0]) {
            X3dIrTypeKind ak = ty_kind(p, args[0]->type);
            /* Single scalar -> diagonal matrix */
            if (ak == X3D_TYPE_BOOL || ak == X3D_TYPE_I32 || ak == X3D_TYPE_U32 || ak == X3D_TYPE_F32) {
                X3dIrExpr *diag = bind_temp(p, build_scalar_cast(p, m->t_f32, args[0], line), line);
                if (!diag) return NULL;
                for (uint8_t c = 0u; c < cols; ++c) {
                    X3dIrExpr **rargs = (X3dIrExpr **)x3d_arena_alloc(
                        m->arena, (size_t)rows * sizeof(X3dIrExpr *), _Alignof(X3dIrExpr *));
                    if (!rargs) { p_oom(p); return NULL; }
                    for (uint8_t r = 0u; r < rows; ++r) {
                        rargs[r] = (c == r) ? diag : make_lit_float(m, 0.0f, line);
                    }
                    X3dIrExpr *cv = x3d_ir_expr_new(m, X3D_EXPR_CONSTRUCT, col_vt, line);
                    if (!cv) { p_oom(p); return NULL; }
                    cv->u.construct.args = rargs;
                    cv->u.construct.arg_count = rows;
                    col_args[c] = cv;
                }
                X3dIrExpr *me = x3d_ir_expr_new(m, X3D_EXPR_CONSTRUCT, dst_type, line);
                if (!me) { p_oom(p); return NULL; }
                me->u.construct.args = col_args;
                me->u.construct.arg_count = cols;
                return me;
            }
            /* Single matrix -> matrix resize (e.g. mat3(mat4) or mat4(mat3)) */
            if (ak == X3D_TYPE_MAT) {
                if (args[0]->type == dst_type) return args[0];
                uint8_t scols = ty_ptr(p, args[0]->type)->cols;
                uint8_t srows = ty_ptr(p, args[0]->type)->rows;
                X3dTypeId scol_vt = x3d_ir_type_vec(m, m->t_f32, srows);
                X3dIrExpr *src_m = bind_temp(p, args[0], line);
                for (uint8_t c = 0u; c < cols; ++c) {
                    if (c < scols && srows >= rows) {
                        X3dIrExpr *scol = make_index_const(p, src_m, scol_vt, c, line);
                        if (srows == rows) {
                            col_args[c] = scol;
                        } else {
                            X3dIrExpr *sw = x3d_ir_expr_new(m, X3D_EXPR_SWIZZLE, col_vt, line);
                            if (!sw) { p_oom(p); return NULL; }
                            sw->u.swizzle.base = scol;
                            for (uint8_t r = 0u; r < rows; ++r) sw->u.swizzle.comps[r] = r;
                            sw->u.swizzle.len = rows;
                            col_args[c] = sw;
                        }
                    } else {
                        X3dIrExpr **rargs = (X3dIrExpr **)x3d_arena_alloc(
                            m->arena, (size_t)rows * sizeof(X3dIrExpr *), _Alignof(X3dIrExpr *));
                        if (!rargs) { p_oom(p); return NULL; }
                        X3dIrExpr *scol = (c < scols) ? bind_temp(p, make_index_const(p, src_m, scol_vt, c, line), line) : NULL;
                        for (uint8_t r = 0u; r < rows; ++r) {
                            if (c < scols && r < srows) {
                                rargs[r] = make_swizzle1(p, scol, r, line);
                            } else {
                                rargs[r] = make_lit_float(m, (c == r) ? 1.0f : 0.0f, line);
                            }
                        }
                        X3dIrExpr *cv = x3d_ir_expr_new(m, X3D_EXPR_CONSTRUCT, col_vt, line);
                        if (!cv) { p_oom(p); return NULL; }
                        cv->u.construct.args = rargs;
                        cv->u.construct.arg_count = rows;
                        col_args[c] = cv;
                    }
                }
                X3dIrExpr *me = x3d_ir_expr_new(m, X3D_EXPR_CONSTRUCT, dst_type, line);
                if (!me) { p_oom(p); return NULL; }
                me->u.construct.args = col_args;
                me->u.construct.arg_count = cols;
                return me;
            }
        }

        /* Fast path: exact C column vectors of type vec<R> */
        if (arg_count == cols) {
            bool exact_cols = true;
            for (uint8_t c = 0u; c < cols; ++c) {
                if (!args[c] || args[c]->type != col_vt) { exact_cols = false; break; }
            }
            if (exact_cols) {
                memcpy(col_args, args, (size_t)cols * sizeof(X3dIrExpr *));
                X3dIrExpr *me = x3d_ir_expr_new(m, X3D_EXPR_CONSTRUCT, dst_type, line);
                if (!me) { p_oom(p); return NULL; }
                me->u.construct.args = col_args;
                me->u.construct.arg_count = cols;
                return me;
            }
        }

        /* General multi-arg scalar/vector component list (must supply exact cols * rows components) */
        uint32_t total = (uint32_t)cols * (uint32_t)rows;
        X3dIrExpr *flat[16];
        uint32_t filled = 0u;
        for (uint32_t i = 0u; i < arg_count; ++i) {
            if (!args[i]) return NULL;
            if (ty_kind(p, args[i]->type) == X3D_TYPE_MAT) {
                p_error(p, line, "matrix argument cannot be combined with other arguments in matrix constructor");
                return NULL;
            }
            uint32_t ac = ty_vec_cols(p, args[i]->type);
            if (ac == 0u || filled + ac > total) {
                p_error(p, line, "too many components in matrix constructor (expected %u)", total);
                return NULL;
            }
            if (!flatten_ctor_scalars(p, args[i], m->t_f32, flat, &filled, total, line)) return NULL;
        }
        if (filled != total) {
            p_error(p, line, "not enough components in matrix constructor (got %u, need %u)", filled, total);
            return NULL;
        }
        for (uint8_t c = 0u; c < cols; ++c) {
            X3dIrExpr **rargs = (X3dIrExpr **)x3d_arena_alloc(
                m->arena, (size_t)rows * sizeof(X3dIrExpr *), _Alignof(X3dIrExpr *));
            if (!rargs) { p_oom(p); return NULL; }
            for (uint8_t r = 0u; r < rows; ++r) {
                rargs[r] = flat[(uint32_t)c * rows + r];
            }
            X3dIrExpr *cv = x3d_ir_expr_new(m, X3D_EXPR_CONSTRUCT, col_vt, line);
            if (!cv) { p_oom(p); return NULL; }
            cv->u.construct.args = rargs;
            cv->u.construct.arg_count = rows;
            col_args[c] = cv;
        }
        X3dIrExpr *me = x3d_ir_expr_new(m, X3D_EXPR_CONSTRUCT, dst_type, line);
        if (!me) { p_oom(p); return NULL; }
        me->u.construct.args = col_args;
        me->u.construct.arg_count = cols;
        return me;
    }

    /* 4. Struct constructor */
    if (dt->kind == X3D_TYPE_STRUCT) {
        if (arg_count != dt->field_count) {
            p_error(p, line, "struct '%s' constructor expects %u arguments, got %u",
                    dt->struct_name ? dt->struct_name : "", dt->field_count, arg_count);
            return NULL;
        }
        X3dIrExpr **sargs = (X3dIrExpr **)x3d_arena_alloc(
            m->arena, (size_t)arg_count * sizeof(X3dIrExpr *), _Alignof(X3dIrExpr *));
        if (!sargs) { p_oom(p); return NULL; }
        for (uint32_t i = 0u; i < arg_count; ++i) {
            if (!args[i] || !x3d_ir_type_equals(m, args[i]->type, dt->fields[i].type)) {
                p_error(p, line, "type mismatch for field %u in struct '%s' constructor",
                        i, dt->struct_name ? dt->struct_name : "");
                return NULL;
            }
            sargs[i] = args[i];
        }
        X3dIrExpr *se = x3d_ir_expr_new(m, X3D_EXPR_CONSTRUCT, dst_type, line);
        if (!se) { p_oom(p); return NULL; }
        se->u.construct.args = sargs;
        se->u.construct.arg_count = arg_count;
        return se;
    }

    /* 5. Fixed-size array constructor */
    if (dt->kind == X3D_TYPE_ARRAY) {
        if (arg_count != dt->array_len) {
            p_error(p, line, "array constructor expects %u elements, got %u", dt->array_len, arg_count);
            return NULL;
        }
        X3dIrExpr **aargs = (X3dIrExpr **)x3d_arena_alloc(
            m->arena, (size_t)arg_count * sizeof(X3dIrExpr *), _Alignof(X3dIrExpr *));
        if (!aargs) { p_oom(p); return NULL; }
        for (uint32_t i = 0u; i < arg_count; ++i) {
            if (!args[i] || !x3d_ir_type_equals(m, args[i]->type, dt->elem_type)) {
                p_error(p, line, "type mismatch for element %u in array constructor", i);
                return NULL;
            }
            aargs[i] = args[i];
        }
        X3dIrExpr *ae = x3d_ir_expr_new(m, X3D_EXPR_CONSTRUCT, dst_type, line);
        if (!ae) { p_oom(p); return NULL; }
        ae->u.construct.args = aargs;
        ae->u.construct.arg_count = arg_count;
        return ae;
    }

    p_error(p, line, "cannot construct value of this type");
    return NULL;
}

static X3dIrExpr *make_bfn(GlslParser *p, X3dBuiltinFn fn, X3dTypeId ret_t,
                           X3dIrExpr **args, uint32_t argc, uint32_t line)
{
    X3dIrExpr **a = NULL;
    if (argc > 0u) {
        a = (X3dIrExpr **)x3d_arena_alloc(
            p->m->arena, (size_t)argc * sizeof(X3dIrExpr *), _Alignof(X3dIrExpr *));
        if (!a) { p_oom(p); return NULL; }
        memcpy(a, args, (size_t)argc * sizeof(X3dIrExpr *));
    }
    X3dIrExpr *e = x3d_ir_expr_new(p->m, X3D_EXPR_CALL_BUILTIN, ret_t, line);
    if (!e) { p_oom(p); return NULL; }
    e->u.call_builtin.fn = fn;
    e->u.call_builtin.args = a;
    e->u.call_builtin.arg_count = argc;
    return e;
}

static X3dIrExpr *make_bin(GlslParser *p, X3dBinaryOp op, X3dTypeId ret_t,
                           X3dIrExpr *lhs, X3dIrExpr *rhs, uint32_t line)
{
    X3dIrExpr *e = x3d_ir_expr_new(p->m, X3D_EXPR_BINARY, ret_t, line);
    if (!e) { p_oom(p); return NULL; }
    e->u.binary.op = op;
    e->u.binary.lhs = lhs;
    e->u.binary.rhs = rhs;
    return e;
}

static X3dIrExpr *build_equality_expr(GlslParser *p, bool is_ne, X3dIrExpr *lhs, X3dIrExpr *rhs, uint32_t line)
{
    if (!lhs || !rhs) return NULL;
    X3dIrModule *m = p->m;
    if (!x3d_ir_type_equals(m, lhs->type, rhs->type) ||
        lhs->type == m->t_void || ty_has_opaque(p, lhs->type)) {
        p_error(p, line, "incompatible or opaque operand types for '%s'", is_ne ? "!=" : "==");
        return NULL;
    }

    const X3dIrType *ty = ty_ptr(p, lhs->type);
    if (!ty) return NULL;

    if (ty->kind == X3D_TYPE_BOOL || ty->kind == X3D_TYPE_I32 ||
        ty->kind == X3D_TYPE_U32 || ty->kind == X3D_TYPE_F32) {
        return make_bin(p, is_ne ? X3D_BIN_NE : X3D_BIN_EQ, m->t_bool, lhs, rhs, line);
    }

    if (ty->kind == X3D_TYPE_VEC) {
        X3dTypeId bvt = x3d_ir_type_vec(m, m->t_bool, ty->cols);
        X3dIrExpr *pair[2] = {lhs, rhs};
        X3dIrExpr *cmp = make_bfn(p, is_ne ? X3D_BFN_NOT_EQUAL_VEC : X3D_BFN_EQUAL_VEC, bvt, pair, 2u, line);
        return make_bfn(p, is_ne ? X3D_BFN_ANY : X3D_BFN_ALL, m->t_bool, &cmp, 1u, line);
    }

    X3dBinaryOp join_op = is_ne ? X3D_BIN_LOGICAL_OR : X3D_BIN_LOGICAL_AND;
    X3dIrExpr *bl = bind_temp(p, lhs, line);
    X3dIrExpr *br = bind_temp(p, rhs, line);
    X3dIrExpr *acc = NULL;

    if (ty->kind == X3D_TYPE_MAT) {
        uint8_t cols = ty->cols;
        X3dTypeId col_vt = x3d_ir_type_vec(m, ty->elem_type, ty->rows);
        for (uint8_t c = 0u; c < cols; ++c) {
            X3dIrExpr *cl = make_index_const(p, bl, col_vt, c, line);
            X3dIrExpr *cr = make_index_const(p, br, col_vt, c, line);
            X3dIrExpr *sub = build_equality_expr(p, is_ne, cl, cr, line);
            acc = acc ? make_bin(p, join_op, m->t_bool, acc, sub, line) : sub;
        }
        return acc ? acc : make_lit_bool(m, !is_ne, line);
    }

    if (ty->kind == X3D_TYPE_ARRAY) {
        if (p->glsl_ver < 300) {
            p_error(p, line, "array equality comparison requires GLSL ES 3.00");
            return NULL;
        }
        uint32_t len = ty->array_len;
        X3dTypeId et = ty->elem_type;
        for (uint32_t i = 0u; i < len; ++i) {
            X3dIrExpr *el = make_index_const(p, bl, et, i, line);
            X3dIrExpr *er = make_index_const(p, br, et, i, line);
            X3dIrExpr *sub = build_equality_expr(p, is_ne, el, er, line);
            acc = acc ? make_bin(p, join_op, m->t_bool, acc, sub, line) : sub;
        }
        return acc ? acc : make_lit_bool(m, !is_ne, line);
    }

    if (ty->kind == X3D_TYPE_STRUCT) {
        uint32_t fc = ty->field_count;
        for (uint32_t i = 0u; i < fc; ++i) {
            X3dTypeId ft = p->m->types[lhs->type].fields[i].type;
            X3dIrExpr *fl = x3d_ir_expr_new(m, X3D_EXPR_MEMBER, ft, line);
            X3dIrExpr *fr = x3d_ir_expr_new(m, X3D_EXPR_MEMBER, ft, line);
            if (!fl || !fr) { p_oom(p); return NULL; }
            fl->u.member.base = bl; fl->u.member.field_idx = i;
            fr->u.member.base = br; fr->u.member.field_idx = i;
            X3dIrExpr *sub = build_equality_expr(p, is_ne, fl, fr, line);
            acc = acc ? make_bin(p, join_op, m->t_bool, acc, sub, line) : sub;
        }
        return acc ? acc : make_lit_bool(m, !is_ne, line);
    }

    p_error(p, line, "unsupported operand type for '%s'", is_ne ? "!=" : "==");
    return NULL;
}

/* ==========================================================================
 * 6. Standard GLSL ES 1.00 & 3.00 Builtin Function Resolution
 * ========================================================================== */

static X3dIrExpr *lower_pack_2x16(GlslParser *p, X3dIrExpr *v2, bool snorm, uint32_t line)
{
    X3dIrModule *m = p->m;
    X3dTypeId vt = x3d_ir_type_vec(m, m->t_f32, 2u);
    X3dIrExpr *lo = splat_scalar_to_vec(p, make_lit_float(m, snorm ? -1.0f : 0.0f, line), vt, line);
    X3dIrExpr *hi = splat_scalar_to_vec(p, make_lit_float(m, 1.0f, line), vt, line);
    X3dIrExpr *cargs[3] = {v2, lo, hi};
    X3dIrExpr *cl = make_bfn(p, X3D_BFN_CLAMP, vt, cargs, 3u, line);
    X3dIrExpr *sc = splat_scalar_to_vec(p, make_lit_float(m, snorm ? 32767.0f : 65535.0f, line), vt, line);
    X3dIrExpr *scaled = make_bin(p, X3D_BIN_MUL, vt, cl, sc, line);
    X3dIrExpr *rnd = bind_temp(p, make_bfn(p, X3D_BFN_ROUND, vt, &scaled, 1u, line), line);

    X3dIrExpr *rx = make_swizzle1(p, rnd, 0u, line);
    X3dIrExpr *ry = make_swizzle1(p, rnd, 1u, line);
    X3dIrExpr *ux, *uy;
    if (snorm) {
        ux = make_bin(p, X3D_BIN_BIT_AND, m->t_u32,
                      build_scalar_cast(p, m->t_u32, build_scalar_cast(p, m->t_i32, rx, line), line),
                      make_lit_uint(m, 0xFFFFu, line), line);
        uy = make_bin(p, X3D_BIN_BIT_AND, m->t_u32,
                      build_scalar_cast(p, m->t_u32, build_scalar_cast(p, m->t_i32, ry, line), line),
                      make_lit_uint(m, 0xFFFFu, line), line);
    } else {
        ux = make_bin(p, X3D_BIN_BIT_AND, m->t_u32, build_scalar_cast(p, m->t_u32, rx, line),
                      make_lit_uint(m, 0xFFFFu, line), line);
        uy = build_scalar_cast(p, m->t_u32, ry, line);
    }
    X3dIrExpr *hi_shift = make_bin(p, X3D_BIN_SHL, m->t_u32, uy, make_lit_uint(m, 16u, line), line);
    return make_bin(p, X3D_BIN_BIT_OR, m->t_u32, ux, hi_shift, line);
}

static X3dIrExpr *lower_unpack_2x16(GlslParser *p, X3dIrExpr *u, bool snorm, uint32_t line)
{
    X3dIrModule *m = p->m;
    X3dTypeId vt = x3d_ir_type_vec(m, m->t_f32, 2u);
    X3dIrExpr *bu = bind_temp(p, u, line);
    X3dIrExpr *lo_u = make_bin(p, X3D_BIN_BIT_AND, m->t_u32, bu, make_lit_uint(m, 0xFFFFu, line), line);
    X3dIrExpr *hi_u = make_bin(p, X3D_BIN_SHR, m->t_u32, bu, make_lit_uint(m, 16u, line), line);

    X3dIrExpr *fx, *fy;
    if (snorm) {
        /* Sign-extend 16-bit signed integers via (int(val << 16) >> 16) */
        X3dIrExpr *sx = make_bin(p, X3D_BIN_SHR, m->t_i32,
                                 build_scalar_cast(p, m->t_i32,
                                     make_bin(p, X3D_BIN_SHL, m->t_u32, lo_u, make_lit_uint(m, 16u, line), line), line),
                                 make_lit_int(m, 16, line), line);
        X3dIrExpr *sy = make_bin(p, X3D_BIN_SHR, m->t_i32,
                                 build_scalar_cast(p, m->t_i32,
                                     make_bin(p, X3D_BIN_SHL, m->t_u32, hi_u, make_lit_uint(m, 16u, line), line), line),
                                 make_lit_int(m, 16, line), line);
        fx = build_scalar_cast(p, m->t_f32, sx, line);
        fy = build_scalar_cast(p, m->t_f32, sy, line);
        X3dIrExpr *v_pair[2] = {fx, fy};
        X3dIrExpr *raw = build_type_constructor(p, vt, v_pair, 2u, line);
        X3dIrExpr *scaled = make_bin(p, X3D_BIN_DIV, vt, raw,
                                     splat_scalar_to_vec(p, make_lit_float(m, 32767.0f, line), vt, line), line);
        X3dIrExpr *cargs[3] = {
            scaled,
            splat_scalar_to_vec(p, make_lit_float(m, -1.0f, line), vt, line),
            splat_scalar_to_vec(p, make_lit_float(m, 1.0f, line), vt, line)
        };
        return make_bfn(p, X3D_BFN_CLAMP, vt, cargs, 3u, line);
    }

    fx = build_scalar_cast(p, m->t_f32, lo_u, line);
    fy = build_scalar_cast(p, m->t_f32, hi_u, line);
    X3dIrExpr *v_pair[2] = {fx, fy};
    X3dIrExpr *raw = build_type_constructor(p, vt, v_pair, 2u, line);
    return make_bin(p, X3D_BIN_DIV, vt, raw,
                    splat_scalar_to_vec(p, make_lit_float(m, 65535.0f, line), vt, line), line);
}

static X3dIrExpr *resolve_core_builtin(GlslParser *p, const char *s, size_t n,
                                       X3dIrExpr **args, uint32_t argc, uint32_t line, bool *out_matched)
{
    *out_matched = true;
    X3dIrModule *m = p->m;

    /* 1-arg genFType -> genFType math/trig/exp/common */
    struct { const char *name; X3dBuiltinFn fn; bool frag_only; } f1_table[] = {
        {"radians",     X3D_BFN_RADIANS,      false},
        {"degrees",     X3D_BFN_DEGREES,      false},
        {"sin",         X3D_BFN_SIN,          false},
        {"cos",         X3D_BFN_COS,          false},
        {"tan",         X3D_BFN_TAN,          false},
        {"asin",        X3D_BFN_ASIN,         false},
        {"acos",        X3D_BFN_ACOS,         false},
        {"sinh",        X3D_BFN_SINH,         false},
        {"cosh",        X3D_BFN_COSH,         false},
        {"tanh",        X3D_BFN_TANH,         false},
        {"asinh",       X3D_BFN_ASINH,        false},
        {"acosh",       X3D_BFN_ACOSH,        false},
        {"atanh",       X3D_BFN_ATANH,        false},
        {"exp",         X3D_BFN_EXP,          false},
        {"log",         X3D_BFN_LOG,          false},
        {"exp2",        X3D_BFN_EXP2,         false},
        {"log2",        X3D_BFN_LOG2,         false},
        {"sqrt",        X3D_BFN_SQRT,         false},
        {"inversesqrt", X3D_BFN_INVERSE_SQRT, false},
        {"floor",       X3D_BFN_FLOOR,        false},
        {"trunc",       X3D_BFN_TRUNC,        false},
        {"round",       X3D_BFN_ROUND,        false},
        {"roundEven",   X3D_BFN_ROUND,        false},
        {"ceil",        X3D_BFN_CEIL,         false},
        {"fract",       X3D_BFN_FRACT,        false},
        {"normalize",   X3D_BFN_NORMALIZE,    false},
        {"dFdx",        X3D_BFN_DPDX,         true},
        {"dFdy",        X3D_BFN_DPDY,         true},
        {"fwidth",      X3D_BFN_FWIDTH,       true}
    };
    for (size_t i = 0u; i < sizeof(f1_table) / sizeof(f1_table[0]); ++i) {
        if (str_eq_n(s, n, f1_table[i].name)) {
            if (f1_table[i].frag_only && p->opts->stage != X3D_STAGE_FRAGMENT) {
                p_error(p, line, "'%s' is only allowed in fragment shaders", f1_table[i].name);
                return NULL;
            }
            if (argc != 1u || !args[0] || !ty_is_float_sv(p, args[0]->type)) {
                p_error(p, line, "invalid arguments to '%s'", f1_table[i].name);
                return NULL;
            }
            return make_bfn(p, f1_table[i].fn, args[0]->type, args, 1u, line);
        }
    }

    if (str_eq_n(s, n, "atan")) {
        if (argc == 1u && args[0] && ty_is_float_sv(p, args[0]->type)) {
            return make_bfn(p, X3D_BFN_ATAN, args[0]->type, args, 1u, line);
        }
        if (argc == 2u && args[0] && args[1] && ty_is_float_sv(p, args[0]->type) &&
            args[0]->type == args[1]->type) {
            return make_bfn(p, X3D_BFN_ATAN2, args[0]->type, args, 2u, line);
        }
        p_error(p, line, "invalid arguments to 'atan'");
        return NULL;
    }

    if (str_eq_n(s, n, "pow") || str_eq_n(s, n, "reflect")) {
        X3dBuiltinFn fn = str_eq_n(s, n, "pow") ? X3D_BFN_POW : X3D_BFN_REFLECT;
        if (argc != 2u || !args[0] || !args[1] || !ty_is_float_sv(p, args[0]->type) ||
            args[0]->type != args[1]->type) {
            p_error(p, line, "invalid arguments to '%.*s'", (int)n, s);
            return NULL;
        }
        return make_bfn(p, fn, args[0]->type, args, 2u, line);
    }

    if (str_eq_n(s, n, "abs") || str_eq_n(s, n, "sign")) {
        X3dBuiltinFn fn = str_eq_n(s, n, "abs") ? X3D_BFN_ABS : X3D_BFN_SIGN;
        if (argc != 1u || !args[0] || (!ty_is_float_sv(p, args[0]->type) && !ty_is_int_sv(p, args[0]->type))) {
            p_error(p, line, "invalid arguments to '%.*s'", (int)n, s);
            return NULL;
        }
        return make_bfn(p, fn, args[0]->type, args, 1u, line);
    }

    if (str_eq_n(s, n, "mod")) {
        if (argc != 2u || !args[0] || !args[1] || !ty_is_float_sv(p, args[0]->type)) {
            p_error(p, line, "invalid arguments to 'mod'");
            return NULL;
        }
        X3dIrExpr *ma[2] = {args[0], args[1]};
        if (args[1]->type == m->t_f32 && ty_kind(p, args[0]->type) == X3D_TYPE_VEC) {
            ma[1] = splat_scalar_to_vec(p, args[1], args[0]->type, line);
        } else if (args[0]->type != args[1]->type) {
            p_error(p, line, "type mismatch in 'mod'");
            return NULL;
        }
        return make_bfn(p, X3D_BFN_MOD, args[0]->type, ma, 2u, line);
    }

    if (str_eq_n(s, n, "modf")) {
        if (argc != 2u || !args[0] || !args[1] || !ty_is_float_sv(p, args[0]->type) ||
            args[0]->type != args[1]->type || !p->cur_block) {
            p_error(p, line, "invalid arguments to 'modf'");
            return NULL;
        }
        if (!check_mutable_lvalue(p, args[1], line, "'modf' out parameter")) return NULL;
        X3dIrExpr *bx = bind_temp(p, args[0], line);
        X3dIrExpr *tr = bind_temp(p, make_bfn(p, X3D_BFN_TRUNC, bx->type, &bx, 1u, line), line);
        X3dIrStmt *as = x3d_ir_stmt_new(m, X3D_STMT_ASSIGN, line);
        if (!as) { p_oom(p); return NULL; }
        as->u.assign.op = X3D_ASSIGN_EQ;
        as->u.assign.lhs = args[1];
        as->u.assign.rhs = tr;
        x3d_ir_block_push(m, p->cur_block, as);
        return make_bin(p, X3D_BIN_SUB, bx->type, bx, tr, line);
    }

    if (str_eq_n(s, n, "min") || str_eq_n(s, n, "max")) {
        X3dBuiltinFn fn = str_eq_n(s, n, "min") ? X3D_BFN_MIN : X3D_BFN_MAX;
        if (argc != 2u || !args[0] || !args[1] ||
            (!ty_is_float_sv(p, args[0]->type) && !ty_is_int_sv(p, args[0]->type) && !ty_is_uint_sv(p, args[0]->type))) {
            p_error(p, line, "invalid arguments to '%.*s'", (int)n, s);
            return NULL;
        }
        X3dIrExpr *ma[2] = {args[0], args[1]};
        X3dTypeId sc0 = ty_scalar(p, args[0]->type);
        if (args[1]->type == sc0 && ty_kind(p, args[0]->type) == X3D_TYPE_VEC) {
            ma[1] = splat_scalar_to_vec(p, args[1], args[0]->type, line);
        } else if (args[0]->type != args[1]->type) {
            p_error(p, line, "type mismatch in '%.*s'", (int)n, s);
            return NULL;
        }
        return make_bfn(p, fn, args[0]->type, ma, 2u, line);
    }

    if (str_eq_n(s, n, "clamp")) {
        if (argc != 3u || !args[0] || !args[1] || !args[2] ||
            (!ty_is_float_sv(p, args[0]->type) && !ty_is_int_sv(p, args[0]->type) && !ty_is_uint_sv(p, args[0]->type))) {
            p_error(p, line, "invalid arguments to 'clamp'");
            return NULL;
        }
        X3dIrExpr *ca[3] = {args[0], args[1], args[2]};
        X3dTypeId sc0 = ty_scalar(p, args[0]->type);
        if (args[1]->type == sc0 && args[2]->type == sc0 && ty_kind(p, args[0]->type) == X3D_TYPE_VEC) {
            ca[1] = splat_scalar_to_vec(p, args[1], args[0]->type, line);
            ca[2] = splat_scalar_to_vec(p, args[2], args[0]->type, line);
        } else if (args[0]->type != args[1]->type || args[0]->type != args[2]->type) {
            p_error(p, line, "type mismatch in 'clamp'");
            return NULL;
        }
        return make_bfn(p, X3D_BFN_CLAMP, args[0]->type, ca, 3u, line);
    }

    if (str_eq_n(s, n, "mix")) {
        if (argc != 3u || !args[0] || !args[1] || !args[2] || args[0]->type != args[1]->type) {
            p_error(p, line, "invalid arguments to 'mix'");
            return NULL;
        }
        X3dTypeId t0 = args[0]->type;
        if (ty_is_float_sv(p, t0) && (args[2]->type == t0 || args[2]->type == m->t_f32)) {
            X3dIrExpr *ma[3] = {args[0], args[1], args[2]};
            if (args[2]->type == m->t_f32 && ty_kind(p, t0) == X3D_TYPE_VEC) {
                ma[2] = splat_scalar_to_vec(p, args[2], t0, line);
            }
            return make_bfn(p, X3D_BFN_MIX, t0, ma, 3u, line);
        }
        /* Boolean component-select overload: mix(genType, genType, genBType) */
        if ((ty_is_float_sv(p, t0) || ty_is_int_sv(p, t0) || ty_is_uint_sv(p, t0) || ty_is_bool_sv(p, t0)) &&
            args[2]->type == ty_to_bvec_or_bool(p, t0)) {
            if (ty_kind(p, t0) != X3D_TYPE_VEC) {
                X3dIrExpr *se = x3d_ir_expr_new(m, X3D_EXPR_SELECT, t0, line);
                if (!se) { p_oom(p); return NULL; }
                se->u.select.cond = args[2];
                se->u.select.then_e = args[1];
                se->u.select.else_e = args[0];
                return se;
            }
            uint8_t cols = ty_ptr(p, t0)->cols;
            X3dIrExpr *bx = bind_temp(p, args[0], line);
            X3dIrExpr *by = bind_temp(p, args[1], line);
            X3dIrExpr *bb = bind_temp(p, args[2], line);
            X3dIrExpr *comps[4];
            X3dTypeId sc = ty_scalar(p, t0);
            for (uint8_t c = 0u; c < cols; ++c) {
                X3dIrExpr *se = x3d_ir_expr_new(m, X3D_EXPR_SELECT, sc, line);
                if (!se) { p_oom(p); return NULL; }
                se->u.select.cond = make_swizzle1(p, bb, c, line);
                se->u.select.then_e = make_swizzle1(p, by, c, line);
                se->u.select.else_e = make_swizzle1(p, bx, c, line);
                comps[c] = se;
            }
            return build_type_constructor(p, t0, comps, cols, line);
        }
        p_error(p, line, "type mismatch in 'mix'");
        return NULL;
    }

    if (str_eq_n(s, n, "step")) {
        if (argc != 2u || !args[0] || !args[1] || !ty_is_float_sv(p, args[1]->type)) {
            p_error(p, line, "invalid arguments to 'step'");
            return NULL;
        }
        X3dIrExpr *sa[2] = {args[0], args[1]};
        if (args[0]->type == m->t_f32 && ty_kind(p, args[1]->type) == X3D_TYPE_VEC) {
            sa[0] = splat_scalar_to_vec(p, args[0], args[1]->type, line);
        } else if (args[0]->type != args[1]->type) {
            p_error(p, line, "type mismatch in 'step'");
            return NULL;
        }
        return make_bfn(p, X3D_BFN_STEP, args[1]->type, sa, 2u, line);
    }

    if (str_eq_n(s, n, "smoothstep")) {
        if (argc != 3u || !args[0] || !args[1] || !args[2] || !ty_is_float_sv(p, args[2]->type)) {
            p_error(p, line, "invalid arguments to 'smoothstep'");
            return NULL;
        }
        X3dIrExpr *sa[3] = {args[0], args[1], args[2]};
        if (args[0]->type == m->t_f32 && args[1]->type == m->t_f32 && ty_kind(p, args[2]->type) == X3D_TYPE_VEC) {
            sa[0] = splat_scalar_to_vec(p, args[0], args[2]->type, line);
            sa[1] = splat_scalar_to_vec(p, args[1], args[2]->type, line);
        } else if (args[0]->type != args[2]->type || args[1]->type != args[2]->type) {
            p_error(p, line, "type mismatch in 'smoothstep'");
            return NULL;
        }
        return make_bfn(p, X3D_BFN_SMOOTHSTEP, args[2]->type, sa, 3u, line);
    }

    if (str_eq_n(s, n, "isnan") || str_eq_n(s, n, "isinf")) {
        X3dBuiltinFn fn = str_eq_n(s, n, "isnan") ? X3D_BFN_ISNAN : X3D_BFN_ISINF;
        if (argc != 1u || !args[0] || !ty_is_float_sv(p, args[0]->type)) {
            p_error(p, line, "invalid arguments to '%.*s'", (int)n, s);
            return NULL;
        }
        return make_bfn(p, fn, ty_to_bvec_or_bool(p, args[0]->type), args, 1u, line);
    }

    if (str_eq_n(s, n, "fma") || str_eq_n(s, n, "faceforward")) {
        X3dBuiltinFn fn = str_eq_n(s, n, "fma") ? X3D_BFN_FMA : X3D_BFN_FACEFORWARD;
        if (argc != 3u || !args[0] || !args[1] || !args[2] || !ty_is_float_sv(p, args[0]->type) ||
            args[0]->type != args[1]->type || args[0]->type != args[2]->type) {
            p_error(p, line, "invalid arguments to '%.*s'", (int)n, s);
            return NULL;
        }
        return make_bfn(p, fn, args[0]->type, args, 3u, line);
    }

    if (str_eq_n(s, n, "floatBitsToInt") || str_eq_n(s, n, "floatBitsToUint")) {
        bool to_u = str_eq_n(s, n, "floatBitsToUint");
        if (argc != 1u || !args[0] || !ty_is_float_sv(p, args[0]->type)) {
            p_error(p, line, "invalid arguments to '%.*s'", (int)n, s);
            return NULL;
        }
        X3dTypeId sc = to_u ? m->t_u32 : m->t_i32;
        X3dTypeId rt = (ty_kind(p, args[0]->type) == X3D_TYPE_VEC)
                     ? x3d_ir_type_vec(m, sc, ty_ptr(p, args[0]->type)->cols) : sc;
        return make_bfn(p, to_u ? X3D_BFN_FLOAT_BITS_TO_UINT : X3D_BFN_FLOAT_BITS_TO_INT, rt, args, 1u, line);
    }

    if (str_eq_n(s, n, "intBitsToFloat") || str_eq_n(s, n, "uintBitsToFloat")) {
        bool from_u = str_eq_n(s, n, "uintBitsToFloat");
        if (argc != 1u || !args[0] ||
            (from_u ? !ty_is_uint_sv(p, args[0]->type) : !ty_is_int_sv(p, args[0]->type))) {
            p_error(p, line, "invalid arguments to '%.*s'", (int)n, s);
            return NULL;
        }
        X3dTypeId rt = (ty_kind(p, args[0]->type) == X3D_TYPE_VEC)
                     ? x3d_ir_type_vec(m, m->t_f32, ty_ptr(p, args[0]->type)->cols) : m->t_f32;
        return make_bfn(p, from_u ? X3D_BFN_UINT_BITS_TO_FLOAT : X3D_BFN_INT_BITS_TO_FLOAT, rt, args, 1u, line);
    }

    /* Pack / Unpack */
    if (str_eq_n(s, n, "packHalf2x16")) {
        if (argc != 1u || !args[0] || args[0]->type != x3d_ir_type_vec(m, m->t_f32, 2u)) {
            p_error(p, line, "'packHalf2x16' expects (vec2)");
            return NULL;
        }
        return make_bfn(p, X3D_BFN_PACK_HALF_2X16, m->t_u32, args, 1u, line);
    }
    if (str_eq_n(s, n, "unpackHalf2x16")) {
        if (argc != 1u || !args[0] || args[0]->type != m->t_u32) {
            p_error(p, line, "'unpackHalf2x16' expects (uint)");
            return NULL;
        }
        return make_bfn(p, X3D_BFN_UNPACK_HALF_2X16, x3d_ir_type_vec(m, m->t_f32, 2u), args, 1u, line);
    }
    if (str_eq_n(s, n, "packUnorm4x8") || str_eq_n(s, n, "packSnorm4x8")) {
        bool sn = str_eq_n(s, n, "packSnorm4x8");
        if (argc != 1u || !args[0] || args[0]->type != x3d_ir_type_vec(m, m->t_f32, 4u)) {
            p_error(p, line, "'%.*s' expects (vec4)", (int)n, s);
            return NULL;
        }
        return make_bfn(p, sn ? X3D_BFN_PACK_SNORM_4X8 : X3D_BFN_PACK_UNORM_4X8, m->t_u32, args, 1u, line);
    }
    if (str_eq_n(s, n, "unpackUnorm4x8") || str_eq_n(s, n, "unpackSnorm4x8")) {
        bool sn = str_eq_n(s, n, "unpackSnorm4x8");
        if (argc != 1u || !args[0] || args[0]->type != m->t_u32) {
            p_error(p, line, "'%.*s' expects (uint)", (int)n, s);
            return NULL;
        }
        return make_bfn(p, sn ? X3D_BFN_UNPACK_SNORM_4X8 : X3D_BFN_UNPACK_UNORM_4X8,
                        x3d_ir_type_vec(m, m->t_f32, 4u), args, 1u, line);
    }
    if (str_eq_n(s, n, "packUnorm2x16") || str_eq_n(s, n, "packSnorm2x16")) {
        if (argc != 1u || !args[0] || args[0]->type != x3d_ir_type_vec(m, m->t_f32, 2u)) {
            p_error(p, line, "'%.*s' expects (vec2)", (int)n, s);
            return NULL;
        }
        return lower_pack_2x16(p, args[0], str_eq_n(s, n, "packSnorm2x16"), line);
    }
    if (str_eq_n(s, n, "unpackUnorm2x16") || str_eq_n(s, n, "unpackSnorm2x16")) {
        if (argc != 1u || !args[0] || args[0]->type != m->t_u32) {
            p_error(p, line, "'%.*s' expects (uint)", (int)n, s);
            return NULL;
        }
        return lower_unpack_2x16(p, args[0], str_eq_n(s, n, "unpackSnorm2x16"), line);
    }

    /* Geometric */
    if (str_eq_n(s, n, "length")) {
        if (argc != 1u || !args[0] || !ty_is_float_sv(p, args[0]->type)) {
            p_error(p, line, "invalid arguments to 'length'");
            return NULL;
        }
        return make_bfn(p, X3D_BFN_LENGTH, m->t_f32, args, 1u, line);
    }
    if (str_eq_n(s, n, "distance") || str_eq_n(s, n, "dot")) {
        X3dBuiltinFn fn = str_eq_n(s, n, "distance") ? X3D_BFN_DISTANCE : X3D_BFN_DOT;
        if (argc != 2u || !args[0] || !args[1] || !ty_is_float_sv(p, args[0]->type) ||
            args[0]->type != args[1]->type) {
            p_error(p, line, "invalid arguments to '%.*s'", (int)n, s);
            return NULL;
        }
        return make_bfn(p, fn, m->t_f32, args, 2u, line);
    }
    if (str_eq_n(s, n, "cross")) {
        X3dTypeId v3 = x3d_ir_type_vec(m, m->t_f32, 3u);
        if (argc != 2u || !args[0] || !args[1] || args[0]->type != v3 || args[1]->type != v3) {
            p_error(p, line, "'cross' requires (vec3, vec3)");
            return NULL;
        }
        return make_bfn(p, X3D_BFN_CROSS, v3, args, 2u, line);
    }
    if (str_eq_n(s, n, "refract")) {
        if (argc != 3u || !args[0] || !args[1] || !args[2] || !ty_is_float_sv(p, args[0]->type) ||
            args[0]->type != args[1]->type || args[2]->type != m->t_f32) {
            p_error(p, line, "'refract' requires (genFType, genFType, float)");
            return NULL;
        }
        return make_bfn(p, X3D_BFN_REFRACT, args[0]->type, args, 3u, line);
    }

    /* Matrix builtins */
    if (str_eq_n(s, n, "matrixCompMult")) {
        if (argc != 2u || !args[0] || !args[1] || ty_kind(p, args[0]->type) != X3D_TYPE_MAT ||
            args[0]->type != args[1]->type) {
            p_error(p, line, "'matrixCompMult' requires two identical matrix types");
            return NULL;
        }
        return make_bfn(p, X3D_BFN_MATRIX_COMP_MULT, args[0]->type, args, 2u, line);
    }
    if (str_eq_n(s, n, "outerProduct")) {
        if (argc != 2u || !args[0] || !args[1] ||
            ty_kind(p, args[0]->type) != X3D_TYPE_VEC || ty_scalar(p, args[0]->type) != m->t_f32 ||
            ty_kind(p, args[1]->type) != X3D_TYPE_VEC || ty_scalar(p, args[1]->type) != m->t_f32) {
            p_error(p, line, "'outerProduct' requires two float vectors");
            return NULL;
        }
        uint8_t rows = ty_ptr(p, args[0]->type)->cols;
        uint8_t cols = ty_ptr(p, args[1]->type)->cols;
        return make_bfn(p, X3D_BFN_OUTER_PRODUCT, x3d_ir_type_mat(m, cols, rows), args, 2u, line);
    }
    if (str_eq_n(s, n, "transpose")) {
        if (argc != 1u || !args[0] || ty_kind(p, args[0]->type) != X3D_TYPE_MAT) {
            p_error(p, line, "'transpose' requires a matrix");
            return NULL;
        }
        uint8_t c = ty_ptr(p, args[0]->type)->cols;
        uint8_t r = ty_ptr(p, args[0]->type)->rows;
        return make_bfn(p, X3D_BFN_TRANSPOSE, x3d_ir_type_mat(m, r, c), args, 1u, line);
    }
    if (str_eq_n(s, n, "determinant") || str_eq_n(s, n, "inverse")) {
        bool is_det = str_eq_n(s, n, "determinant");
        if (argc != 1u || !args[0] || ty_kind(p, args[0]->type) != X3D_TYPE_MAT ||
            ty_ptr(p, args[0]->type)->cols != ty_ptr(p, args[0]->type)->rows) {
            p_error(p, line, "'%.*s' requires a square matrix", (int)n, s);
            return NULL;
        }
        return make_bfn(p, is_det ? X3D_BFN_DETERMINANT : X3D_BFN_INVERSE,
                        is_det ? m->t_f32 : args[0]->type, args, 1u, line);
    }

    /* Vector relational */
    struct { const char *name; X3dBuiltinFn fn; bool allow_bool; } vrel[] = {
        {"lessThan",         X3D_BFN_LESS_THAN,          false},
        {"lessThanEqual",    X3D_BFN_LESS_THAN_EQUAL,    false},
        {"greaterThan",      X3D_BFN_GREATER_THAN,       false},
        {"greaterThanEqual", X3D_BFN_GREATER_THAN_EQUAL, false},
        {"equal",            X3D_BFN_EQUAL_VEC,          true},
        {"notEqual",         X3D_BFN_NOT_EQUAL_VEC,      true}
    };
    for (size_t i = 0u; i < sizeof(vrel) / sizeof(vrel[0]); ++i) {
        if (str_eq_n(s, n, vrel[i].name)) {
            if (argc != 2u || !args[0] || !args[1] || ty_kind(p, args[0]->type) != X3D_TYPE_VEC ||
                args[0]->type != args[1]->type) {
                p_error(p, line, "'%s' requires two matching vector operands", vrel[i].name);
                return NULL;
            }
            if (!vrel[i].allow_bool && ty_scalar(p, args[0]->type) == m->t_bool) {
                p_error(p, line, "'%s' does not accept boolean vectors", vrel[i].name);
                return NULL;
            }
            X3dTypeId bvt = x3d_ir_type_vec(m, m->t_bool, ty_ptr(p, args[0]->type)->cols);
            return make_bfn(p, vrel[i].fn, bvt, args, 2u, line);
        }
    }

    if (str_eq_n(s, n, "any") || str_eq_n(s, n, "all") || str_eq_n(s, n, "not")) {
        if (argc != 1u || !args[0] || ty_kind(p, args[0]->type) != X3D_TYPE_VEC ||
            ty_scalar(p, args[0]->type) != m->t_bool) {
            p_error(p, line, "'%.*s' requires a boolean vector (bvec2..4)", (int)n, s);
            return NULL;
        }
        if (str_eq_n(s, n, "not")) return make_bfn(p, X3D_BFN_NOT_VEC, args[0]->type, args, 1u, line);
        return make_bfn(p, str_eq_n(s, n, "any") ? X3D_BFN_ANY : X3D_BFN_ALL, m->t_bool, args, 1u, line);
    }

    *out_matched = false;
    return NULL;
}

static X3dIrExpr *split_shadow_sample(GlslParser *p, X3dIrExpr *samp, X3dIrExpr *packed_p,
                                      uint8_t coord_cols, X3dIrExpr *lod_opt, uint32_t line)
{
    X3dIrModule *m = p->m;
    X3dIrExpr *bp = bind_temp(p, packed_p, line);
    X3dTypeId uv_t = x3d_ir_type_vec(m, m->t_f32, coord_cols);
    X3dIrExpr *uv = x3d_ir_expr_new(m, X3D_EXPR_SWIZZLE, uv_t, line);
    if (!uv) { p_oom(p); return NULL; }
    uv->u.swizzle.base = bp;
    for (uint8_t i = 0u; i < coord_cols; ++i) uv->u.swizzle.comps[i] = i;
    uv->u.swizzle.len = coord_cols;
    X3dIrExpr *dref = make_swizzle1(p, bp, coord_cols, line);

    if (lod_opt) {
        X3dIrExpr *ca[4] = {samp, uv, dref, lod_opt};
        return make_bfn(p, X3D_BFN_TEX_SAMPLE_CMP_LOD, m->t_f32, ca, 4u, line);
    }
    X3dIrExpr *ca[3] = {samp, uv, dref};
    return make_bfn(p, X3D_BFN_TEX_SAMPLE_CMP, m->t_f32, ca, 3u, line);
}

static X3dIrExpr *apply_tex_coord_offset(GlslParser *p, X3dIrExpr *samp, X3dIrExpr *uv,
                                         X3dIrExpr *off_ivec2, X3dIrTexDim dim, uint32_t line)
{
    X3dIrModule *m = p->m;
    X3dTypeId iv_sz_t = (dim == X3D_TEX_DIM_3D || dim == X3D_TEX_DIM_2D_ARRAY)
                      ? x3d_ir_type_vec(m, m->t_i32, 3u) : x3d_ir_type_vec(m, m->t_i32, 2u);
    X3dIrExpr *sz_args[2] = {samp, make_lit_int(m, 0, line)};
    X3dIrExpr *tsz = make_bfn(p, X3D_BFN_TEX_SIZE, iv_sz_t, sz_args, 2u, line);

    if (dim == X3D_TEX_DIM_2D) {
        X3dTypeId v2 = x3d_ir_type_vec(m, m->t_f32, 2u);
        X3dIrExpr *foff = build_type_constructor(p, v2, &off_ivec2, 1u, line);
        X3dIrExpr *fsz = build_type_constructor(p, v2, &tsz, 1u, line);
        return make_bin(p, X3D_BIN_ADD, v2, uv, make_bin(p, X3D_BIN_DIV, v2, foff, fsz, line), line);
    }
    if (dim == X3D_TEX_DIM_3D) {
        X3dTypeId v3 = x3d_ir_type_vec(m, m->t_f32, 3u);
        X3dIrExpr *foff = build_type_constructor(p, v3, &off_ivec2, 1u, line);
        X3dIrExpr *fsz = build_type_constructor(p, v3, &tsz, 1u, line);
        return make_bin(p, X3D_BIN_ADD, v3, uv, make_bin(p, X3D_BIN_DIV, v3, foff, fsz, line), line);
    }
    /* 2DArray: offset applies to .xy, .z is layer */
    X3dTypeId v2 = x3d_ir_type_vec(m, m->t_f32, 2u);
    X3dTypeId v3 = x3d_ir_type_vec(m, m->t_f32, 3u);
    X3dIrExpr *buv = bind_temp(p, uv, line);
    X3dIrExpr *uv_xy = build_type_constructor(p, v2, &buv, 1u, line);
    X3dIrExpr *sz_xy = build_type_constructor(p, v2, &tsz, 1u, line);
    X3dIrExpr *foff = build_type_constructor(p, v2, &off_ivec2, 1u, line);
    X3dIrExpr *nxy = make_bin(p, X3D_BIN_ADD, v2, uv_xy, make_bin(p, X3D_BIN_DIV, v2, foff, sz_xy, line), line);
    X3dIrExpr *va[2] = {nxy, make_swizzle1(p, buv, 2u, line)};
    return build_type_constructor(p, v3, va, 2u, line);
}

static X3dIrExpr *resolve_texture_builtin(GlslParser *p, const char *s, size_t n,
                                          X3dIrExpr **args, uint32_t argc, uint32_t line, bool *out_matched)
{
    *out_matched = true;
    X3dIrModule *m = p->m;
    X3dTypeId v2 = x3d_ir_type_vec(m, m->t_f32, 2u);
    X3dTypeId v3 = x3d_ir_type_vec(m, m->t_f32, 3u);
    X3dTypeId v4 = x3d_ir_type_vec(m, m->t_f32, 4u);
    bool is_vs = (p->opts->stage == X3D_STAGE_VERTEX);

    /* ES 1.00 texture2D / textureCube family */
    if (str_eq_n(s, n, "texture2D") || str_eq_n(s, n, "textureCube")) {
        bool cube = str_eq_n(s, n, "textureCube");
        if ((argc != 2u && argc != 3u) || !args[0] || !args[1]) {
            p_error(p, line, "invalid argument count to '%.*s'", (int)n, s);
            return NULL;
        }
        const X3dIrType *st = ty_ptr(p, args[0]->type);
        if (!st || st->kind != X3D_TYPE_COMBINED_SAMPLER || st->is_depth_tex ||
            st->tex_dim != (cube ? X3D_TEX_DIM_CUBE : X3D_TEX_DIM_2D) || st->elem_type != m->t_f32) {
            p_error(p, line, "invalid sampler type for '%.*s'", (int)n, s);
            return NULL;
        }
        if (args[1]->type != (cube ? v3 : v2) || (argc == 3u && (!args[2] || args[2]->type != m->t_f32))) {
            p_error(p, line, "invalid coordinate/bias type for '%.*s'", (int)n, s);
            return NULL;
        }
        if (argc == 3u) {
            if (is_vs) return make_bfn(p, X3D_BFN_TEX_SAMPLE_LOD, v4, args, 3u, line);
            return make_bfn(p, X3D_BFN_TEX_SAMPLE_BIAS, v4, args, 3u, line);
        }
        if (is_vs) {
            X3dIrExpr *la[3] = {args[0], args[1], make_lit_float(m, 0.0f, line)};
            return make_bfn(p, X3D_BFN_TEX_SAMPLE_LOD, v4, la, 3u, line);
        }
        return make_bfn(p, X3D_BFN_TEX_SAMPLE, v4, args, 2u, line);
    }

    if (str_eq_n(s, n, "texture2DLod") || str_eq_n(s, n, "texture2DLodEXT") ||
        str_eq_n(s, n, "textureCubeLod") || str_eq_n(s, n, "textureCubeLodEXT")) {
        bool cube = (n >= 11u && memcmp(s, "textureCube", 11u) == 0);
        if (argc != 3u || !args[0] || !args[1] || !args[2]) {
            p_error(p, line, "'%.*s' expects 3 arguments", (int)n, s);
            return NULL;
        }
        const X3dIrType *st = ty_ptr(p, args[0]->type);
        if (!st || st->kind != X3D_TYPE_COMBINED_SAMPLER || st->is_depth_tex ||
            st->tex_dim != (cube ? X3D_TEX_DIM_CUBE : X3D_TEX_DIM_2D) ||
            args[1]->type != (cube ? v3 : v2) || args[2]->type != m->t_f32) {
            p_error(p, line, "invalid argument types for '%.*s'", (int)n, s);
            return NULL;
        }
        return make_bfn(p, X3D_BFN_TEX_SAMPLE_LOD, v4, args, 3u, line);
    }

    if (str_eq_n(s, n, "texture2DProj") || str_eq_n(s, n, "texture2DProjLod") ||
        str_eq_n(s, n, "texture2DProjLodEXT")) {
        bool explicit_lod = !str_eq_n(s, n, "texture2DProj");
        if ((explicit_lod && argc != 3u) || (!explicit_lod && argc != 2u && argc != 3u) ||
            !args[0] || !args[1] || (argc == 3u && !args[2])) {
            p_error(p, line, "invalid argument count for '%.*s'", (int)n, s);
            return NULL;
        }
        const X3dIrType *st = ty_ptr(p, args[0]->type);
        if (!st || st->kind != X3D_TYPE_COMBINED_SAMPLER || st->is_depth_tex || st->tex_dim != X3D_TEX_DIM_2D ||
            (args[1]->type != v3 && args[1]->type != v4) ||
            (argc == 3u && args[2]->type != m->t_f32)) {
            p_error(p, line, "invalid argument types for '%.*s'", (int)n, s);
            return NULL;
        }
        if (explicit_lod) {
            return make_bfn(p, X3D_BFN_TEX_SAMPLE_PROJ_LOD, v4, args, 3u, line);
        }
        if (argc == 3u) {
            /* Projective with bias: divide xy by last component (.z or .w) */
            uint8_t qcomp = (args[1]->type == v3) ? 2u : 3u;
            X3dIrExpr *bp = bind_temp(p, args[1], line);
            X3dIrExpr *xy = build_type_constructor(p, v2, &bp, 1u, line);
            X3dIrExpr *q = splat_scalar_to_vec(p, make_swizzle1(p, bp, qcomp, line), v2, line);
            X3dIrExpr *ba[3] = {args[0], make_bin(p, X3D_BIN_DIV, v2, xy, q, line), args[2]};
            return make_bfn(p, is_vs ? X3D_BFN_TEX_SAMPLE_LOD : X3D_BFN_TEX_SAMPLE_BIAS, v4, ba, 3u, line);
        }
        if (is_vs) {
            X3dIrExpr *la[3] = {args[0], args[1], make_lit_float(m, 0.0f, line)};
            return make_bfn(p, X3D_BFN_TEX_SAMPLE_PROJ_LOD, v4, la, 3u, line);
        }
        return make_bfn(p, X3D_BFN_TEX_SAMPLE_PROJ, v4, args, 2u, line);
    }

    if (str_eq_n(s, n, "texture2DGradEXT") || str_eq_n(s, n, "textureCubeGradEXT")) {
        bool cube = str_eq_n(s, n, "textureCubeGradEXT");
        X3dTypeId ct = cube ? v3 : v2;
        if (argc != 4u || !args[0] || !args[1] || !args[2] || !args[3]) {
            p_error(p, line, "'%.*s' expects 4 arguments", (int)n, s);
            return NULL;
        }
        const X3dIrType *st = ty_ptr(p, args[0]->type);
        if (!st || st->kind != X3D_TYPE_COMBINED_SAMPLER || st->is_depth_tex ||
            st->tex_dim != (cube ? X3D_TEX_DIM_CUBE : X3D_TEX_DIM_2D) ||
            args[1]->type != ct || args[2]->type != ct || args[3]->type != ct) {
            p_error(p, line, "invalid arguments to '%.*s'", (int)n, s);
            return NULL;
        }
        return make_bfn(p, X3D_BFN_TEX_SAMPLE_GRAD, v4, args, 4u, line);
    }

    if (str_eq_n(s, n, "texture2DProjGradEXT")) {
        if (argc != 4u || !args[0] || !args[1] || !args[2] || !args[3]) {
            p_error(p, line, "'texture2DProjGradEXT' expects 4 arguments");
            return NULL;
        }
        const X3dIrType *st = ty_ptr(p, args[0]->type);
        if (!st || st->kind != X3D_TYPE_COMBINED_SAMPLER || st->is_depth_tex || st->tex_dim != X3D_TEX_DIM_2D ||
            (args[1]->type != v3 && args[1]->type != v4) || args[2]->type != v2 || args[3]->type != v2) {
            p_error(p, line, "invalid arguments to 'texture2DProjGradEXT'");
            return NULL;
        }
        uint8_t qcomp = (args[1]->type == v3) ? 2u : 3u;
        X3dIrExpr *bp = bind_temp(p, args[1], line);
        X3dIrExpr *xy = build_type_constructor(p, v2, &bp, 1u, line);
        X3dIrExpr *q = splat_scalar_to_vec(p, make_swizzle1(p, bp, qcomp, line), v2, line);
        X3dIrExpr *ga[4] = {args[0], make_bin(p, X3D_BIN_DIV, v2, xy, q, line), args[2], args[3]};
        return make_bfn(p, X3D_BFN_TEX_SAMPLE_GRAD, v4, ga, 4u, line);
    }

    /* ES 3.00 generic texture / textureOffset */
    if (str_eq_n(s, n, "texture") || str_eq_n(s, n, "textureOffset")) {
        bool has_off = str_eq_n(s, n, "textureOffset");
        uint32_t min_a = has_off ? 3u : 2u;
        uint32_t max_a = has_off ? 4u : 3u;
        if (argc < min_a || argc > max_a || !args[0] || !args[1]) {
            p_error(p, line, "invalid argument count for '%.*s'", (int)n, s);
            return NULL;
        }
        const X3dIrType *st = ty_ptr(p, args[0]->type);
        if (!st || st->kind != X3D_TYPE_COMBINED_SAMPLER) {
            p_error(p, line, "first argument to '%.*s' must be a sampler", (int)n, s);
            return NULL;
        }
        X3dIrExpr *bias_e = (argc == max_a) ? args[max_a - 1u] : NULL;
        if (bias_e && bias_e->type != m->t_f32) {
            p_error(p, line, "bias argument to '%.*s' must be float", (int)n, s);
            return NULL;
        }
        if (st->is_depth_tex) {
            uint8_t ccols = (st->tex_dim == X3D_TEX_DIM_2D) ? 2u : 3u;
            X3dTypeId need_p = (ccols == 2u) ? v3 : v4;
            if (args[1]->type != need_p || (st->tex_dim == X3D_TEX_DIM_2D_ARRAY && bias_e != NULL)) {
                p_error(p, line, "invalid shadow coordinate/arguments for '%.*s'", (int)n, s);
                return NULL;
            }
            X3dIrExpr *coord_p = args[1];
            if (has_off) {
                X3dTypeId off_t = x3d_ir_type_vec(m, m->t_i32, 2u);
                if (!args[2] || args[2]->type != off_t || st->tex_dim == X3D_TEX_DIM_CUBE) {
                    p_error(p, line, "invalid offset in 'textureOffset' on shadow sampler");
                    return NULL;
                }
                X3dIrExpr *bp = bind_temp(p, coord_p, line);
                X3dIrExpr *uv = build_type_constructor(p, (ccols == 2u) ? v2 : v3, &bp, 1u, line);
                uv = apply_tex_coord_offset(p, args[0], uv, args[2], st->tex_dim, line);
                X3dIrExpr *pa[2] = {uv, make_swizzle1(p, bp, ccols, line)};
                coord_p = build_type_constructor(p, need_p, pa, 2u, line);
            }
            X3dIrExpr *vs_lod = (is_vs && st->tex_dim == X3D_TEX_DIM_2D) ? make_lit_float(m, 0.0f, line) : NULL;
            return split_shadow_sample(p, args[0], coord_p, ccols, vs_lod, line);
        }

        X3dTypeId need_uv = (st->tex_dim == X3D_TEX_DIM_2D) ? v2 : v3;
        if (args[1]->type != need_uv) {
            p_error(p, line, "invalid texture coordinate type for '%.*s'", (int)n, s);
            return NULL;
        }
        X3dIrExpr *uv = args[1];
        if (has_off) {
            X3dTypeId need_off = x3d_ir_type_vec(m, m->t_i32, (st->tex_dim == X3D_TEX_DIM_3D) ? 3u : 2u);
            if (st->tex_dim == X3D_TEX_DIM_CUBE || !args[2] || args[2]->type != need_off) {
                p_error(p, line, "invalid offset argument to 'textureOffset'");
                return NULL;
            }
            uv = apply_tex_coord_offset(p, args[0], uv, args[2], st->tex_dim, line);
        }
        X3dTypeId ret_t = x3d_ir_type_vec(m, st->elem_type, 4u);
        if (bias_e) {
            X3dIrExpr *ba[3] = {args[0], uv, bias_e};
            return make_bfn(p, is_vs ? X3D_BFN_TEX_SAMPLE_LOD : X3D_BFN_TEX_SAMPLE_BIAS, ret_t, ba, 3u, line);
        }
        if (is_vs) {
            X3dIrExpr *la[3] = {args[0], uv, make_lit_float(m, 0.0f, line)};
            return make_bfn(p, X3D_BFN_TEX_SAMPLE_LOD, ret_t, la, 3u, line);
        }
        X3dIrExpr *sa[2] = {args[0], uv};
        return make_bfn(p, X3D_BFN_TEX_SAMPLE, ret_t, sa, 2u, line);
    }

    /* ES 3.00 textureLod / textureLodOffset */
    if (str_eq_n(s, n, "textureLod") || str_eq_n(s, n, "textureLodOffset")) {
        bool has_off = str_eq_n(s, n, "textureLodOffset");
        if (argc != (has_off ? 4u : 3u) || !args[0] || !args[1] || !args[2] || args[2]->type != m->t_f32) {
            p_error(p, line, "invalid arguments to '%.*s'", (int)n, s);
            return NULL;
        }
        const X3dIrType *st = ty_ptr(p, args[0]->type);
        if (!st || st->kind != X3D_TYPE_COMBINED_SAMPLER) {
            p_error(p, line, "first argument to '%.*s' must be a sampler", (int)n, s);
            return NULL;
        }
        if (st->is_depth_tex) {
            if (st->tex_dim != X3D_TEX_DIM_2D || args[1]->type != v3) {
                p_error(p, line, "'%.*s' on shadow sampler requires sampler2DShadow and vec3 coord", (int)n, s);
                return NULL;
            }
            X3dIrExpr *cp = args[1];
            if (has_off) {
                if (!args[3] || args[3]->type != x3d_ir_type_vec(m, m->t_i32, 2u)) {
                    p_error(p, line, "invalid offset in 'textureLodOffset'");
                    return NULL;
                }
                X3dIrExpr *bp = bind_temp(p, cp, line);
                X3dIrExpr *uv = apply_tex_coord_offset(p, args[0], build_type_constructor(p, v2, &bp, 1u, line),
                                                       args[3], X3D_TEX_DIM_2D, line);
                X3dIrExpr *pa[2] = {uv, make_swizzle1(p, bp, 2u, line)};
                cp = build_type_constructor(p, v3, pa, 2u, line);
            }
            return split_shadow_sample(p, args[0], cp, 2u, args[2], line);
        }
        X3dTypeId need_uv = (st->tex_dim == X3D_TEX_DIM_2D) ? v2 : v3;
        if (args[1]->type != need_uv) {
            p_error(p, line, "invalid coordinate type for '%.*s'", (int)n, s);
            return NULL;
        }
        X3dIrExpr *uv = args[1];
        if (has_off) {
            X3dTypeId need_off = x3d_ir_type_vec(m, m->t_i32, (st->tex_dim == X3D_TEX_DIM_3D) ? 3u : 2u);
            if (st->tex_dim == X3D_TEX_DIM_CUBE || !args[3] || args[3]->type != need_off) {
                p_error(p, line, "invalid offset in 'textureLodOffset'");
                return NULL;
            }
            uv = apply_tex_coord_offset(p, args[0], uv, args[3], st->tex_dim, line);
        }
        X3dIrExpr *la[3] = {args[0], uv, args[2]};
        return make_bfn(p, X3D_BFN_TEX_SAMPLE_LOD, x3d_ir_type_vec(m, st->elem_type, 4u), la, 3u, line);
    }

    /* ES 3.00 textureGrad / textureGradOffset */
    if (str_eq_n(s, n, "textureGrad") || str_eq_n(s, n, "textureGradOffset")) {
        bool has_off = str_eq_n(s, n, "textureGradOffset");
        if (argc != (has_off ? 5u : 4u) || !args[0] || !args[1] || !args[2] || !args[3]) {
            p_error(p, line, "invalid arguments to '%.*s'", (int)n, s);
            return NULL;
        }
        const X3dIrType *st = ty_ptr(p, args[0]->type);
        if (!st || st->kind != X3D_TYPE_COMBINED_SAMPLER) {
            p_error(p, line, "first argument to '%.*s' must be a sampler", (int)n, s);
            return NULL;
        }
        X3dTypeId grad_t = (st->tex_dim == X3D_TEX_DIM_2D || st->tex_dim == X3D_TEX_DIM_2D_ARRAY) ? v2 : v3;
        if (args[2]->type != grad_t || args[3]->type != grad_t) {
            p_error(p, line, "invalid derivative argument types in '%.*s'", (int)n, s);
            return NULL;
        }
        if (st->is_depth_tex) {
            uint8_t ccols = (st->tex_dim == X3D_TEX_DIM_2D) ? 2u : 3u;
            if (args[1]->type != (ccols == 2u ? v3 : v4)) {
                p_error(p, line, "invalid shadow coordinate in '%.*s'", (int)n, s);
                return NULL;
            }
            X3dIrExpr *vs_lod = (is_vs && st->tex_dim == X3D_TEX_DIM_2D) ? make_lit_float(m, 0.0f, line) : NULL;
            return split_shadow_sample(p, args[0], args[1], ccols, vs_lod, line);
        }
        X3dTypeId need_uv = (st->tex_dim == X3D_TEX_DIM_2D) ? v2 : v3;
        if (args[1]->type != need_uv) {
            p_error(p, line, "invalid coordinate type in '%.*s'", (int)n, s);
            return NULL;
        }
        X3dIrExpr *uv = args[1];
        if (has_off) {
            X3dTypeId need_off = x3d_ir_type_vec(m, m->t_i32, (st->tex_dim == X3D_TEX_DIM_3D) ? 3u : 2u);
            if (st->tex_dim == X3D_TEX_DIM_CUBE || !args[4] || args[4]->type != need_off) {
                p_error(p, line, "invalid offset in 'textureGradOffset'");
                return NULL;
            }
            uv = apply_tex_coord_offset(p, args[0], uv, args[4], st->tex_dim, line);
        }
        X3dIrExpr *ga[4] = {args[0], uv, args[2], args[3]};
        return make_bfn(p, X3D_BFN_TEX_SAMPLE_GRAD, x3d_ir_type_vec(m, st->elem_type, 4u), ga, 4u, line);
    }

    /* ES 3.00 textureProj / textureProjLod / textureProjGrad */
    if (str_eq_n(s, n, "textureProj") || str_eq_n(s, n, "textureProjLod") || str_eq_n(s, n, "textureProjGrad")) {
        bool is_lod = str_eq_n(s, n, "textureProjLod");
        bool is_grad = str_eq_n(s, n, "textureProjGrad");
        if (!args[0] || !args[1] ||
            (is_lod && (argc != 3u || !args[2] || args[2]->type != m->t_f32)) ||
            (is_grad && (argc != 4u || !args[2] || !args[3])) ||
            (!is_lod && !is_grad && argc != 2u && argc != 3u)) {
            p_error(p, line, "invalid arguments to '%.*s'", (int)n, s);
            return NULL;
        }
        const X3dIrType *st = ty_ptr(p, args[0]->type);
        if (!st || st->kind != X3D_TYPE_COMBINED_SAMPLER) {
            p_error(p, line, "first argument to '%.*s' must be a sampler", (int)n, s);
            return NULL;
        }
        if (st->is_depth_tex) {
            if (st->tex_dim != X3D_TEX_DIM_2D || args[1]->type != v4) {
                p_error(p, line, "'%.*s' on shadow sampler requires sampler2DShadow and vec4", (int)n, s);
                return NULL;
            }
            X3dIrExpr *bp = bind_temp(p, args[1], line);
            X3dIrExpr *xyz = build_type_constructor(p, v3, &bp, 1u, line);
            X3dIrExpr *qw = splat_scalar_to_vec(p, make_swizzle1(p, bp, 3u, line), v3, line);
            X3dIrExpr *div_p = make_bin(p, X3D_BIN_DIV, v3, xyz, qw, line);
            X3dIrExpr *lod_e = is_lod ? args[2] : (is_vs ? make_lit_float(m, 0.0f, line) : NULL);
            return split_shadow_sample(p, args[0], div_p, 2u, lod_e, line);
        }
        bool ok_dim = (st->tex_dim == X3D_TEX_DIM_2D && (args[1]->type == v3 || args[1]->type == v4)) ||
                      (st->tex_dim == X3D_TEX_DIM_3D && args[1]->type == v4);
        if (!ok_dim) {
            p_error(p, line, "invalid coordinate/sampler dimension for '%.*s'", (int)n, s);
            return NULL;
        }
        X3dTypeId ret_t = x3d_ir_type_vec(m, st->elem_type, 4u);
        if (is_grad) {
            X3dTypeId gt = (st->tex_dim == X3D_TEX_DIM_2D) ? v2 : v3;
            if (args[2]->type != gt || args[3]->type != gt) {
                p_error(p, line, "invalid derivative types in 'textureProjGrad'");
                return NULL;
            }
            uint8_t qc = (args[1]->type == v3) ? 2u : 3u;
            X3dIrExpr *bp = bind_temp(p, args[1], line);
            X3dIrExpr *uv = build_type_constructor(p, gt, &bp, 1u, line);
            X3dIrExpr *qv = splat_scalar_to_vec(p, make_swizzle1(p, bp, qc, line), gt, line);
            X3dIrExpr *ga[4] = {args[0], make_bin(p, X3D_BIN_DIV, gt, uv, qv, line), args[2], args[3]};
            return make_bfn(p, X3D_BFN_TEX_SAMPLE_GRAD, ret_t, ga, 4u, line);
        }
        if (is_lod) {
            return make_bfn(p, X3D_BFN_TEX_SAMPLE_PROJ_LOD, ret_t, args, 3u, line);
        }
        if (argc == 3u) {
            if (!args[2] || args[2]->type != m->t_f32) {
                p_error(p, line, "bias argument to 'textureProj' must be float");
                return NULL;
            }
            X3dTypeId gt = (st->tex_dim == X3D_TEX_DIM_2D) ? v2 : v3;
            uint8_t qc = (args[1]->type == v3) ? 2u : 3u;
            X3dIrExpr *bp = bind_temp(p, args[1], line);
            X3dIrExpr *uv = build_type_constructor(p, gt, &bp, 1u, line);
            X3dIrExpr *qv = splat_scalar_to_vec(p, make_swizzle1(p, bp, qc, line), gt, line);
            X3dIrExpr *ba[3] = {args[0], make_bin(p, X3D_BIN_DIV, gt, uv, qv, line), args[2]};
            return make_bfn(p, is_vs ? X3D_BFN_TEX_SAMPLE_LOD : X3D_BFN_TEX_SAMPLE_BIAS, ret_t, ba, 3u, line);
        }
        if (is_vs) {
            X3dIrExpr *la[3] = {args[0], args[1], make_lit_float(m, 0.0f, line)};
            return make_bfn(p, X3D_BFN_TEX_SAMPLE_PROJ_LOD, ret_t, la, 3u, line);
        }
        return make_bfn(p, X3D_BFN_TEX_SAMPLE_PROJ, ret_t, args, 2u, line);
    }

    /* ES 3.00 texelFetch / texelFetchOffset */
    if (str_eq_n(s, n, "texelFetch") || str_eq_n(s, n, "texelFetchOffset")) {
        bool has_off = str_eq_n(s, n, "texelFetchOffset");
        if (argc != (has_off ? 4u : 3u) || !args[0] || !args[1] || !args[2] || args[2]->type != m->t_i32) {
            p_error(p, line, "invalid arguments to '%.*s'", (int)n, s);
            return NULL;
        }
        const X3dIrType *st = ty_ptr(p, args[0]->type);
        if (!st || st->kind != X3D_TYPE_COMBINED_SAMPLER || st->is_depth_tex || st->tex_dim == X3D_TEX_DIM_CUBE) {
            p_error(p, line, "invalid sampler type for '%.*s'", (int)n, s);
            return NULL;
        }
        X3dTypeId iv2 = x3d_ir_type_vec(m, m->t_i32, 2u);
        X3dTypeId iv3 = x3d_ir_type_vec(m, m->t_i32, 3u);
        X3dTypeId need_p = (st->tex_dim == X3D_TEX_DIM_2D) ? iv2 : iv3;
        if (args[1]->type != need_p) {
            p_error(p, line, "invalid texel coordinate type for '%.*s'", (int)n, s);
            return NULL;
        }
        X3dIrExpr *coord = args[1];
        if (has_off) {
            X3dTypeId need_off = (st->tex_dim == X3D_TEX_DIM_3D) ? iv3 : iv2;
            if (!args[3] || args[3]->type != need_off) {
                p_error(p, line, "invalid offset type for 'texelFetchOffset'");
                return NULL;
            }
            if (st->tex_dim == X3D_TEX_DIM_2D_ARRAY) {
                X3dIrExpr *bp = bind_temp(p, coord, line);
                X3dIrExpr *xy = make_bin(p, X3D_BIN_ADD, iv2, build_type_constructor(p, iv2, &bp, 1u, line), args[3], line);
                X3dIrExpr *ca[2] = {xy, make_swizzle1(p, bp, 2u, line)};
                coord = build_type_constructor(p, iv3, ca, 2u, line);
            } else {
                coord = make_bin(p, X3D_BIN_ADD, need_p, coord, args[3], line);
            }
        }
        X3dIrExpr *fa[3] = {args[0], coord, args[2]};
        return make_bfn(p, X3D_BFN_TEX_FETCH, x3d_ir_type_vec(m, st->elem_type, 4u), fa, 3u, line);
    }

    /* ES 3.00 textureSize */
    if (str_eq_n(s, n, "textureSize")) {
        if (argc != 2u || !args[0] || !args[1] || args[1]->type != m->t_i32) {
            p_error(p, line, "'textureSize' expects (sampler, int lod)");
            return NULL;
        }
        const X3dIrType *st = ty_ptr(p, args[0]->type);
        if (!st || st->kind != X3D_TYPE_COMBINED_SAMPLER) {
            p_error(p, line, "first argument to 'textureSize' must be a sampler");
            return NULL;
        }
        uint8_t rcols = (st->tex_dim == X3D_TEX_DIM_3D || st->tex_dim == X3D_TEX_DIM_2D_ARRAY) ? 3u : 2u;
        return make_bfn(p, X3D_BFN_TEX_SIZE, x3d_ir_type_vec(m, m->t_i32, rcols), args, 2u, line);
    }

    *out_matched = false;
    return NULL;
}

/* ==========================================================================
 * 7. User Function Call Resolution & Expression Parser (Primary..Unary)
 * ========================================================================== */

static X3dFuncId ensure_ir_func_for_sym(GlslParser *p, GlslFnSym *fs)
{
    if (fs->ir_func_id != X3D_INVALID_ID) return fs->ir_func_id;

    X3dIrParam *ir_params = NULL;
    if (fs->param_count > 0u) {
        ir_params = (X3dIrParam *)x3d_arena_alloc(
            p->m->arena, (size_t)fs->param_count * sizeof(X3dIrParam), _Alignof(X3dIrParam));
        if (!ir_params) { p_oom(p); return X3D_INVALID_ID; }
        for (uint32_t i = 0u; i < fs->param_count; ++i) {
            X3dIrVar pv;
            memset(&pv, 0, sizeof(pv));
            pv.name = (fs->param_names && fs->param_names[i]) ? fs->param_names[i] : "_p";
            pv.type = fs->param_types[i];
            pv.storage = X3D_STORAGE_FUNCTION;
            pv.precision = X3D_PRECISION_HIGHP;
            pv.location = -1;
            pv.texture_slot = -1;
            pv.sampler_slot = -1;
            pv.is_const = fs->param_const ? fs->param_const[i] : false;
            pv.read_only = pv.is_const;
            X3dVarId pvid = x3d_ir_add_var(p->m, &pv, false);
            if (pvid == X3D_INVALID_ID) { p_oom(p); return X3D_INVALID_ID; }
            ir_params[i].var_id = pvid;
            ir_params[i].dir = fs->param_dirs[i];
        }
    }

    const char *ep_name = (p->opts->entry_point && p->opts->entry_point[0]) ? p->opts->entry_point : "main";
    bool is_ep = (strcmp(fs->name, ep_name) == 0);

    X3dIrFunc fn;
    memset(&fn, 0, sizeof(fn));
    fn.name = fs->name;
    fn.return_type = fs->return_type;
    fn.param_count = fs->param_count;
    fn.params = ir_params;
    fn.is_entry = is_ep;
    fn.entry_stage = p->opts->stage;

    fs->ir_func_id = x3d_ir_add_func(p->m, &fn);
    if (fs->ir_func_id == X3D_INVALID_ID) p_oom(p);
    return fs->ir_func_id;
}

static X3dIrExpr *resolve_function_call(GlslParser *p, const char *name, size_t nlen,
                                        X3dIrExpr **args, uint32_t argc, uint32_t line)
{
    for (uint32_t i = 0u; i < argc; ++i) {
        if (!args[i]) return NULL;
    }

    /* 1. Search user-declared functions (exact parameter type overload matching) */
    bool any_user_name = false;
    for (uint32_t i = 0u; i < p->fn_count; ++i) {
        GlslFnSym *fs = &p->fns[i];
        if (!str_eq_n(name, nlen, fs->name)) continue;
        any_user_name = true;
        if (fs->param_count != argc) continue;
        bool match = true;
        for (uint32_t k = 0u; k < argc; ++k) {
            if (!x3d_ir_type_equals(p->m, args[k]->type, fs->param_types[k])) {
                match = false;
                break;
            }
        }
        if (!match) continue;

        for (uint32_t k = 0u; k < argc; ++k) {
            if (fs->param_dirs[k] == X3D_PARAM_OUT || fs->param_dirs[k] == X3D_PARAM_INOUT) {
                if (!check_mutable_lvalue(p, args[k], line, "out/inout function argument")) {
                    return NULL;
                }
            }
        }

        X3dFuncId fid = ensure_ir_func_for_sym(p, fs);
        if (fid == X3D_INVALID_ID) return NULL;

        X3dIrExpr **cargs = NULL;
        if (argc > 0u) {
            cargs = (X3dIrExpr **)x3d_arena_alloc(
                p->m->arena, (size_t)argc * sizeof(X3dIrExpr *), _Alignof(X3dIrExpr *));
            if (!cargs) { p_oom(p); return NULL; }
            memcpy(cargs, args, (size_t)argc * sizeof(X3dIrExpr *));
        }
        X3dIrExpr *ce = x3d_ir_expr_new(p->m, X3D_EXPR_CALL_FUNC, fs->return_type, line);
        if (!ce) { p_oom(p); return NULL; }
        ce->u.call_func.func_id = fid;
        ce->u.call_func.args = cargs;
        ce->u.call_func.arg_count = argc;
        return ce;
    }

    /* 2. Standard GLSL ES 1.00 & 3.00 core & texture builtins */
    bool matched = false;
    X3dIrExpr *be = resolve_core_builtin(p, name, nlen, args, argc, line, &matched);
    if (matched) return be;

    be = resolve_texture_builtin(p, name, nlen, args, argc, line, &matched);
    if (matched) return be;

    if (any_user_name) {
        p_error(p, line, "no matching overload for function '%.*s' with %u argument(s)",
                (int)nlen, name, argc);
    } else {
        p_error(p, line, "undeclared function '%.*s'", (int)nlen, name);
    }
    return NULL;
}

static X3dIrExpr *parse_expr(GlslParser *p);
static X3dIrExpr *parse_assign_expr(GlslParser *p, X3dIrStmt **out_top_assign);

static bool parse_arg_list(GlslParser *p, X3dIrExpr ***out_args, uint32_t *out_count)
{
    *out_args = NULL;
    *out_count = 0u;
    if (p_match(p, TOK_RPAREN)) {
        return true;
    }
    uint32_t cap = 8u;
    X3dIrExpr **arr = (X3dIrExpr **)x3d_arena_alloc(
        p->m->arena, (size_t)cap * sizeof(X3dIrExpr *), _Alignof(X3dIrExpr *));
    if (!arr) { p_oom(p); return false; }
    uint32_t cnt = 0u;

    for (;;) {
        X3dIrExpr *a = parse_assign_expr(p, NULL);
        if (!a || p->status != X3D_OK) return false;
        if (cnt >= cap) {
            uint32_t ncap = cap * 2u;
            X3dIrExpr **na = (X3dIrExpr **)x3d_arena_alloc(
                p->m->arena, (size_t)ncap * sizeof(X3dIrExpr *), _Alignof(X3dIrExpr *));
            if (!na) { p_oom(p); return false; }
            memcpy(na, arr, (size_t)cnt * sizeof(X3dIrExpr *));
            arr = na;
            cap = ncap;
        }
        arr[cnt++] = a;
        if (p_match(p, TOK_COMMA)) continue;
        break;
    }
    if (!p_expect(p, TOK_RPAREN, "')'")) return false;
    *out_args = arr;
    *out_count = cnt;
    return true;
}

static X3dIrExpr *parse_primary_expr(GlslParser *p)
{
    if (p->status != X3D_OK) return NULL;
    GlslToken t = p->cur;

    if (t.kind == TOK_BOOL_LIT) {
        p_advance(p);
        return make_lit_bool(p->m, t.bval, t.line);
    }
    if (t.kind == TOK_INT_LIT) {
        p_advance(p);
        return make_lit_int(p->m, t.ival, t.line);
    }
    if (t.kind == TOK_UINT_LIT) {
        p_advance(p);
        if (p->glsl_ver < 300) {
            p_error(p, t.line, "unsigned integer literals require GLSL ES 3.00");
            return NULL;
        }
        return make_lit_uint(p->m, t.uval, t.line);
    }
    if (t.kind == TOK_FLOAT_LIT) {
        p_advance(p);
        return make_lit_float(p->m, t.fval, t.line);
    }
    if (p_match(p, TOK_LPAREN)) {
        X3dIrExpr *inner = parse_expr(p);
        if (!inner) return NULL;
        if (!p_expect(p, TOK_RPAREN, "')'")) return NULL;
        return inner;
    }

    if (t.kind == TOK_IDENT) {
        p_advance(p);

        /* Check if identifier names a builtin type or an unshadowed struct type constructor */
        X3dTypeId bt = resolve_builtin_type(p, t.text, t.len);
        const GlslSym *sym = sym_find(p, t.text, t.len);
        X3dTypeId ctor_type = bt;
        if (ctor_type == X3D_INVALID_ID && sym && sym->kind == SYM_STRUCT_TYPE) {
            ctor_type = sym->type_id;
        }

        if (ctor_type != X3D_INVALID_ID) {
            if (ctor_type == p->m->t_void) {
                p_error(p, t.line, "cannot construct 'void' value");
                return NULL;
            }
            /* ES 3.00 array constructor: Type[N](...) or Type[](...) */
            if (p_match(p, TOK_LBRACKET)) {
                int32_t explicit_len = -1;
                if (!p_match(p, TOK_RBRACKET)) {
                    X3dIrExpr *le = parse_assign_expr(p, NULL);
                    if (!le || !p_expect(p, TOK_RBRACKET, "']'")) return NULL;
                    if (!eval_const_int32(p, le, &explicit_len) || explicit_len <= 0) {
                        p_error(p, t.line, "array constructor size must be a positive constant integer");
                        return NULL;
                    }
                }
                if (!p_expect(p, TOK_LPAREN, "'(' after array type constructor")) return NULL;
                X3dIrExpr **args = NULL;
                uint32_t argc = 0u;
                if (!parse_arg_list(p, &args, &argc)) return NULL;
                if (argc == 0u) {
                    p_error(p, t.line, "array constructor cannot be empty");
                    return NULL;
                }
                uint32_t alen = (explicit_len > 0) ? (uint32_t)explicit_len : argc;
                X3dTypeId arr_t = x3d_ir_type_array(p->m, ctor_type, alen);
                return build_type_constructor(p, arr_t, args, argc, t.line);
            }

            if (!p_expect(p, TOK_LPAREN, "'(' after type name")) return NULL;
            X3dIrExpr **args = NULL;
            uint32_t argc = 0u;
            if (!parse_arg_list(p, &args, &argc)) return NULL;
            return build_type_constructor(p, ctor_type, args, argc, t.line);
        }

        /* Function call: ident(...) */
        if (p_match(p, TOK_LPAREN)) {
            X3dIrExpr **args = NULL;
            uint32_t argc = 0u;
            if (!parse_arg_list(p, &args, &argc)) return NULL;
            return resolve_function_call(p, t.text, t.len, args, argc, t.line);
        }

        /* Special ES 1.00 gl_FragData[const_idx] */
        if (str_eq_n(t.text, t.len, "gl_FragData")) {
            if (!p_expect(p, TOK_LBRACKET, "'[' after 'gl_FragData'")) return NULL;
            X3dIrExpr *idx_e = parse_expr(p);
            if (!idx_e || !p_expect(p, TOK_RBRACKET, "']'")) return NULL;
            int32_t idx = -1;
            if (!eval_const_int32(p, idx_e, &idx)) {
                p_error(p, t.line, "'gl_FragData' requires a constant integer index");
                return NULL;
            }
            X3dVarId fvid = resolve_frag_data_var(p, idx, t.line);
            return (fvid != X3D_INVALID_ID) ? make_var_expr(p, fvid, t.line) : NULL;
        }

        /* Scoped variable / unnamed UBO member / builtin integer constant */
        if (sym) {
            if (sym->kind == SYM_VAR) {
                return make_var_expr(p, sym->var_id, t.line);
            }
            if (sym->kind == SYM_UBO_FIELD) {
                X3dIrExpr *ubo_e = make_var_expr(p, sym->var_id, t.line);
                if (!ubo_e) return NULL;
                const X3dIrType *ut = ty_ptr(p, ubo_e->type);
                if (!ut || ut->kind != X3D_TYPE_STRUCT || sym->ubo_field_idx >= ut->field_count) {
                    p_error(p, t.line, "internal UBO field lookup error");
                    return NULL;
                }
                X3dIrExpr *me = x3d_ir_expr_new(p->m, X3D_EXPR_MEMBER, ut->fields[sym->ubo_field_idx].type, t.line);
                if (!me) { p_oom(p); return NULL; }
                me->u.member.base = ubo_e;
                me->u.member.field_idx = sym->ubo_field_idx;
                return me;
            }
            if (sym->kind == SYM_CONST_INT) {
                return make_lit_int(p->m, sym->const_ival, t.line);
            }
        }

        /* Stage builtin variable (gl_Position, gl_FragCoord, gl_FragColor, etc.) */
        X3dVarId bvid = resolve_stage_builtin_var(p, t.text, t.len, t.line);
        if (bvid != X3D_INVALID_ID) {
            return make_var_expr(p, bvid, t.line);
        }
        if (p->status != X3D_OK) return NULL;

        p_error(p, t.line, "undeclared identifier '%.*s'", (int)t.len, t.text);
        return NULL;
    }

    p_error(p, t.line, "expected expression, got '%.*s'",
            (int)(t.len ? t.len : 3u), t.len ? t.text : "EOF");
    return NULL;
}

static bool parse_swizzle_mask(GlslParser *p, const char *s, size_t len, uint8_t vec_cols,
                               uint8_t out_comps[4], uint32_t line)
{
    if (len < 1u || len > 4u) {
        p_error(p, line, "invalid vector swizzle '%.*s' (length must be 1..4)", (int)len, s);
        return false;
    }
    int set_id = -1; /* 0 = xyzw, 1 = rgba, 2 = stpq */
    for (size_t i = 0u; i < len; ++i) {
        char c = s[i];
        int cur_set = -1;
        uint8_t comp = 0u;
        if      (c == 'x') { cur_set = 0; comp = 0u; }
        else if (c == 'y') { cur_set = 0; comp = 1u; }
        else if (c == 'z') { cur_set = 0; comp = 2u; }
        else if (c == 'w') { cur_set = 0; comp = 3u; }
        else if (c == 'r') { cur_set = 1; comp = 0u; }
        else if (c == 'g') { cur_set = 1; comp = 1u; }
        else if (c == 'b') { cur_set = 1; comp = 2u; }
        else if (c == 'a') { cur_set = 1; comp = 3u; }
        else if (c == 's') { cur_set = 2; comp = 0u; }
        else if (c == 't') { cur_set = 2; comp = 1u; }
        else if (c == 'p') { cur_set = 2; comp = 2u; }
        else if (c == 'q') { cur_set = 2; comp = 3u; }
        else {
            p_error(p, line, "invalid swizzle component '%c' in '.%.*s'", c, (int)len, s);
            return false;
        }
        if (set_id < 0) set_id = cur_set;
        else if (set_id != cur_set) {
            p_error(p, line, "cannot mix swizzle component sets in '.%.*s'", (int)len, s);
            return false;
        }
        if (comp >= vec_cols) {
            p_error(p, line, "swizzle component '%c' out of range for vec%u", c, (unsigned)vec_cols);
            return false;
        }
        out_comps[i] = comp;
    }
    return true;
}

static X3dIrExpr *parse_postfix_expr(GlslParser *p)
{
    X3dIrExpr *base = parse_primary_expr(p);
    if (!base) return NULL;

    for (;;) {
        uint32_t op_line = p->cur.line;
        if (p_match(p, TOK_LBRACKET)) {
            X3dIrExpr *idx = parse_expr(p);
            if (!idx || !p_expect(p, TOK_RBRACKET, "']'")) return NULL;
            if (idx->type != p->m->t_i32 && idx->type != p->m->t_u32) {
                p_error(p, op_line, "subscript index must be integer (int or uint)");
                return NULL;
            }
            const X3dIrType *bt = ty_ptr(p, base->type);
            X3dTypeId elem_t = X3D_INVALID_ID;
            if (bt && (bt->kind == X3D_TYPE_ARRAY || bt->kind == X3D_TYPE_RUNTIME_ARRAY || bt->kind == X3D_TYPE_VEC)) {
                elem_t = bt->elem_type;
            } else if (bt && bt->kind == X3D_TYPE_MAT) {
                elem_t = x3d_ir_type_vec(p->m, bt->elem_type, bt->rows);
            } else {
                p_error(p, op_line, "subscripted value is not an array, matrix, or vector");
                return NULL;
            }
            X3dIrExpr *ie = x3d_ir_expr_new(p->m, X3D_EXPR_INDEX, elem_t, op_line);
            if (!ie) { p_oom(p); return NULL; }
            ie->u.index.base = base;
            ie->u.index.index = idx;
            ie->u.index.clamp_len = 0u;
            base = ie;
            continue;
        }

        if (p_match(p, TOK_DOT)) {
            GlslToken fld = p->cur;
            if (!p_expect(p, TOK_IDENT, "field or swizzle identifier after '.'")) return NULL;

            /* Array .length() method */
            if (str_eq_n(fld.text, fld.len, "length") && p_match(p, TOK_LPAREN)) {
                if (!p_expect(p, TOK_RPAREN, "')' after '.length('")) return NULL;
                const X3dIrType *bt = ty_ptr(p, base->type);
                if (!bt || bt->kind != X3D_TYPE_ARRAY) {
                    p_error(p, fld.line, "'.length()' is only valid on fixed-size arrays");
                    return NULL;
                }
                base = make_lit_int(p->m, (int32_t)bt->array_len, fld.line);
                continue;
            }

            const X3dIrType *bt = ty_ptr(p, base->type);
            if (bt && bt->kind == X3D_TYPE_VEC) {
                uint8_t comps[4] = {0};
                if (!parse_swizzle_mask(p, fld.text, fld.len, bt->cols, comps, fld.line)) return NULL;
                X3dTypeId rt = (fld.len == 1u) ? bt->elem_type
                                               : x3d_ir_type_vec(p->m, bt->elem_type, (uint8_t)fld.len);
                X3dIrExpr *sw = x3d_ir_expr_new(p->m, X3D_EXPR_SWIZZLE, rt, fld.line);
                if (!sw) { p_oom(p); return NULL; }
                sw->u.swizzle.base = base;
                memcpy(sw->u.swizzle.comps, comps, 4u);
                sw->u.swizzle.len = (uint8_t)fld.len;
                base = sw;
                continue;
            }

            if (bt && bt->kind == X3D_TYPE_STRUCT) {
                int32_t fidx = -1;
                for (uint32_t i = 0u; i < bt->field_count; ++i) {
                    if (bt->fields[i].name && str_eq_n(fld.text, fld.len, bt->fields[i].name)) {
                        fidx = (int32_t)i;
                        break;
                    }
                }
                if (fidx < 0) {
                    p_error(p, fld.line, "struct '%s' has no member '%.*s'",
                            bt->struct_name ? bt->struct_name : "", (int)fld.len, fld.text);
                    return NULL;
                }
                X3dIrExpr *me = x3d_ir_expr_new(p->m, X3D_EXPR_MEMBER, bt->fields[fidx].type, fld.line);
                if (!me) { p_oom(p); return NULL; }
                me->u.member.base = base;
                me->u.member.field_idx = (uint32_t)fidx;
                base = me;
                continue;
            }

            p_error(p, fld.line, "member/swizzle '.%.*s' requested on non-struct/non-vector value",
                    (int)fld.len, fld.text);
            return NULL;
        }

        if (p->cur.kind == TOK_INC || p->cur.kind == TOK_DEC) {
            bool is_inc = (p->cur.kind == TOK_INC);
            p_advance(p);
            if (!ty_is_numeric(p, base->type)) {
                p_error(p, op_line, "postfix '%s' requires numeric operand", is_inc ? "++" : "--");
                return NULL;
            }
            if (!check_mutable_lvalue(p, base, op_line, is_inc ? "postfix '++'" : "postfix '--'")) return NULL;
            X3dIrExpr *ue = x3d_ir_expr_new(p->m, X3D_EXPR_UNARY, base->type, op_line);
            if (!ue) { p_oom(p); return NULL; }
            ue->u.unary.op = is_inc ? X3D_UNARY_POST_INC : X3D_UNARY_POST_DEC;
            ue->u.unary.arg = base;
            base = ue;
            continue;
        }
        break;
    }
    return base;
}

/* ==========================================================================
 * 8. Unary, Binary, Ternary, Assignment & Sequence Expressions
 * ========================================================================== */

static X3dIrExpr *parse_unary_expr(GlslParser *p)
{
    if (p->status != X3D_OK) return NULL;
    GlslToken t = p->cur;

    if (p_match(p, TOK_PLUS)) {
        X3dIrExpr *a = parse_unary_expr(p);
        if (!a) return NULL;
        if (!ty_is_numeric(p, a->type)) {
            p_error(p, t.line, "unary '+' requires numeric operand");
            return NULL;
        }
        return a;
    }
    if (p_match(p, TOK_MINUS)) {
        X3dIrExpr *a = parse_unary_expr(p);
        if (!a) return NULL;
        if (!ty_is_numeric(p, a->type)) {
            p_error(p, t.line, "unary '-' requires numeric operand");
            return NULL;
        }
        if (ty_kind(p, a->type) == X3D_TYPE_MAT) {
            return make_bin(p, X3D_BIN_MUL, a->type, a, make_lit_float(p->m, -1.0f, t.line), t.line);
        }
        X3dIrExpr *ue = x3d_ir_expr_new(p->m, X3D_EXPR_UNARY, a->type, t.line);
        if (!ue) { p_oom(p); return NULL; }
        ue->u.unary.op = X3D_UNARY_NEG;
        ue->u.unary.arg = a;
        return ue;
    }
    if (p_match(p, TOK_BANG)) {
        X3dIrExpr *a = parse_unary_expr(p);
        if (!a) return NULL;
        if (a->type != p->m->t_bool) {
            p_error(p, t.line, "logical '!' requires scalar bool operand");
            return NULL;
        }
        X3dIrExpr *ue = x3d_ir_expr_new(p->m, X3D_EXPR_UNARY, p->m->t_bool, t.line);
        if (!ue) { p_oom(p); return NULL; }
        ue->u.unary.op = X3D_UNARY_NOT;
        ue->u.unary.arg = a;
        return ue;
    }
    if (p_match(p, TOK_TILDE)) {
        X3dIrExpr *a = parse_unary_expr(p);
        if (!a) return NULL;
        if (p->glsl_ver < 300 || (!ty_is_int_sv(p, a->type) && !ty_is_uint_sv(p, a->type))) {
            p_error(p, t.line, "bitwise '~' requires GLSL ES 3.00 integer/uint operand");
            return NULL;
        }
        X3dIrExpr *ue = x3d_ir_expr_new(p->m, X3D_EXPR_UNARY, a->type, t.line);
        if (!ue) { p_oom(p); return NULL; }
        ue->u.unary.op = X3D_UNARY_BIT_NOT;
        ue->u.unary.arg = a;
        return ue;
    }
    if (t.kind == TOK_INC || t.kind == TOK_DEC) {
        bool is_inc = (t.kind == TOK_INC);
        p_advance(p);
        X3dIrExpr *a = parse_unary_expr(p);
        if (!a) return NULL;
        if (!ty_is_numeric(p, a->type)) {
            p_error(p, t.line, "prefix '%s' requires numeric operand", is_inc ? "++" : "--");
            return NULL;
        }
        if (!check_mutable_lvalue(p, a, t.line, is_inc ? "prefix '++'" : "prefix '--'")) return NULL;
        X3dIrExpr *ue = x3d_ir_expr_new(p->m, X3D_EXPR_UNARY, a->type, t.line);
        if (!ue) { p_oom(p); return NULL; }
        ue->u.unary.op = is_inc ? X3D_UNARY_PRE_INC : X3D_UNARY_PRE_DEC;
        ue->u.unary.arg = a;
        return ue;
    }

    return parse_postfix_expr(p);
}

static X3dIrExpr *build_mat_comp_scalar_op(GlslParser *p, X3dBinaryOp op, X3dIrExpr *mat_e,
                                           X3dIrExpr *sc_e, bool scalar_on_left, uint32_t line)
{
    X3dIrModule *m = p->m;
    const X3dIrType *mt = ty_ptr(p, mat_e->type);
    uint8_t cols = mt->cols;
    uint8_t rows = mt->rows;
    X3dTypeId col_vt = x3d_ir_type_vec(m, m->t_f32, rows);

    X3dIrExpr *bm = scalar_on_left ? NULL : bind_temp(p, mat_e, line);
    X3dIrExpr *bs = bind_temp(p, sc_e, line);
    if (scalar_on_left) bm = bind_temp(p, mat_e, line);
    X3dIrExpr *vsc = splat_scalar_to_vec(p, bs, col_vt, line);

    X3dIrExpr *cargs[4];
    for (uint8_t c = 0u; c < cols; ++c) {
        X3dIrExpr *mc = make_index_const(p, bm, col_vt, c, line);
        cargs[c] = scalar_on_left ? make_bin(p, op, col_vt, vsc, mc, line)
                                  : make_bin(p, op, col_vt, mc, vsc, line);
    }
    return build_type_constructor(p, mat_e->type, cargs, cols, line);
}

static X3dIrExpr *build_arith_or_bit_binary(GlslParser *p, X3dBinaryOp op,
                                            X3dIrExpr *lhs, X3dIrExpr *rhs, uint32_t line)
{
    if (!lhs || !rhs) return NULL;
    X3dIrModule *m = p->m;
    X3dTypeId lt = lhs->type;
    X3dTypeId rt = rhs->type;
    X3dIrTypeKind lk = ty_kind(p, lt);
    X3dIrTypeKind rk = ty_kind(p, rt);

    /* Bitwise shifts << and >>: ES 3.00 integer/uint scalar or vector */
    if (op == X3D_BIN_SHL || op == X3D_BIN_SHR) {
        if (p->glsl_ver < 300 || (!ty_is_int_sv(p, lt) && !ty_is_uint_sv(p, lt)) ||
            (!ty_is_int_sv(p, rt) && !ty_is_uint_sv(p, rt))) {
            p_error(p, line, "shift operator requires GLSL ES 3.00 integer/uint operands");
            return NULL;
        }
        if (lk == X3D_TYPE_VEC && (rk == X3D_TYPE_I32 || rk == X3D_TYPE_U32)) {
            X3dTypeId rvec_t = x3d_ir_type_vec(m, rt, ty_ptr(p, lt)->cols);
            rhs = splat_scalar_to_vec(p, rhs, rvec_t, line);
            return make_bin(p, op, lt, lhs, rhs, line);
        }
        if (ty_vec_cols(p, lt) != ty_vec_cols(p, rt) || (lk != X3D_TYPE_VEC && rk == X3D_TYPE_VEC)) {
            p_error(p, line, "mismatched vector dimensions in shift expression");
            return NULL;
        }
        return make_bin(p, op, lt, lhs, rhs, line);
    }

    /* Modulo % & bitwise &, |, ^: ES 3.00 matching signedness integer/uint scalar or vector */
    if (op == X3D_BIN_MOD || op == X3D_BIN_BIT_AND || op == X3D_BIN_BIT_OR || op == X3D_BIN_BIT_XOR) {
        if (p->glsl_ver < 300 ||
            !((ty_is_int_sv(p, lt) && ty_is_int_sv(p, rt)) || (ty_is_uint_sv(p, lt) && ty_is_uint_sv(p, rt)))) {
            p_error(p, line, "integer bitwise/modulo operator requires GLSL ES 3.00 matching int/uint operands");
            return NULL;
        }
        if (lt == rt) return make_bin(p, op, lt, lhs, rhs, line);
        if (lk == X3D_TYPE_VEC && rt == ty_scalar(p, lt)) {
            return make_bin(p, op, lt, lhs, splat_scalar_to_vec(p, rhs, lt, line), line);
        }
        if (rk == X3D_TYPE_VEC && lt == ty_scalar(p, rt)) {
            X3dIrExpr *bl = bind_temp(p, lhs, line);
            return make_bin(p, op, rt, splat_scalar_to_vec(p, bl, rt, line), rhs, line);
        }
        p_error(p, line, "mismatched vector sizes in integer operator");
        return NULL;
    }

    /* Matrix linear algebra & component-wise arithmetic (+, -, *, /) */
    if (lk == X3D_TYPE_MAT || rk == X3D_TYPE_MAT) {
        if (op == X3D_BIN_MUL) {
            if (lk == X3D_TYPE_MAT && rk == X3D_TYPE_VEC && ty_scalar(p, rt) == m->t_f32) {
                uint8_t mc = ty_ptr(p, lt)->cols;
                uint8_t mr = ty_ptr(p, lt)->rows;
                if (ty_ptr(p, rt)->cols != mc) {
                    p_error(p, line, "matrix*vector dimension mismatch (mat cols %u != vec%u)", mc, ty_ptr(p, rt)->cols);
                    return NULL;
                }
                return make_bin(p, X3D_BIN_MUL, x3d_ir_type_vec(m, m->t_f32, mr), lhs, rhs, line);
            }
            if (lk == X3D_TYPE_VEC && ty_scalar(p, lt) == m->t_f32 && rk == X3D_TYPE_MAT) {
                uint8_t mc = ty_ptr(p, rt)->cols;
                uint8_t mr = ty_ptr(p, rt)->rows;
                if (ty_ptr(p, lt)->cols != mr) {
                    p_error(p, line, "vector*matrix dimension mismatch (vec%u != mat rows %u)", ty_ptr(p, lt)->cols, mr);
                    return NULL;
                }
                return make_bin(p, X3D_BIN_MUL, x3d_ir_type_vec(m, m->t_f32, mc), lhs, rhs, line);
            }
            if (lk == X3D_TYPE_MAT && rk == X3D_TYPE_MAT) {
                uint8_t ca = ty_ptr(p, lt)->cols;
                uint8_t ra = ty_ptr(p, lt)->rows;
                uint8_t cb = ty_ptr(p, rt)->cols;
                uint8_t rb = ty_ptr(p, rt)->rows;
                if (ca != rb) {
                    p_error(p, line, "matrix*matrix dimension mismatch (lhs cols %u != rhs rows %u)", ca, rb);
                    return NULL;
                }
                return make_bin(p, X3D_BIN_MUL, x3d_ir_type_mat(m, cb, ra), lhs, rhs, line);
            }
            if (lk == X3D_TYPE_MAT && rt == m->t_f32) return make_bin(p, X3D_BIN_MUL, lt, lhs, rhs, line);
            if (lt == m->t_f32 && rk == X3D_TYPE_MAT) return make_bin(p, X3D_BIN_MUL, rt, lhs, rhs, line);
            p_error(p, line, "invalid operand types for matrix '*'");
            return NULL;
        }
        if ((op == X3D_BIN_ADD || op == X3D_BIN_SUB) && lt == rt) {
            return make_bin(p, op, lt, lhs, rhs, line);
        }
        if (op == X3D_BIN_DIV && lt == rt) {
            uint8_t cols = ty_ptr(p, lt)->cols;
            X3dTypeId col_vt = x3d_ir_type_vec(m, m->t_f32, ty_ptr(p, lt)->rows);
            X3dIrExpr *bl = bind_temp(p, lhs, line);
            X3dIrExpr *br = bind_temp(p, rhs, line);
            X3dIrExpr *cargs[4];
            for (uint8_t c = 0u; c < cols; ++c) {
                cargs[c] = make_bin(p, X3D_BIN_DIV, col_vt,
                                    make_index_const(p, bl, col_vt, c, line),
                                    make_index_const(p, br, col_vt, c, line), line);
            }
            return build_type_constructor(p, lt, cargs, cols, line);
        }
        if (lk == X3D_TYPE_MAT && rt == m->t_f32) {
            return build_mat_comp_scalar_op(p, op, lhs, rhs, false, line);
        }
        if (lt == m->t_f32 && rk == X3D_TYPE_MAT) {
            return build_mat_comp_scalar_op(p, op, rhs, lhs, true, line);
        }
        p_error(p, line, "invalid matrix arithmetic operands");
        return NULL;
    }

    /* Numeric scalar & vector +, -, *, / */
    if (!ty_is_numeric(p, lt) || !ty_is_numeric(p, rt) || ty_scalar(p, lt) != ty_scalar(p, rt)) {
        p_error(p, line, "incompatible numeric operand types in binary expression");
        return NULL;
    }
    if (lt == rt) {
        return make_bin(p, op, lt, lhs, rhs, line);
    }
    if (lk == X3D_TYPE_VEC && rt == ty_scalar(p, lt)) {
        return make_bin(p, op, lt, lhs, splat_scalar_to_vec(p, rhs, lt, line), line);
    }
    if (rk == X3D_TYPE_VEC && lt == ty_scalar(p, rt)) {
        X3dIrExpr *bl = bind_temp(p, lhs, line);
        return make_bin(p, op, rt, splat_scalar_to_vec(p, bl, rt, line), rhs, line);
    }

    p_error(p, line, "mismatched vector dimensions in arithmetic expression");
    return NULL;
}

static int bin_tok_prec(GlslTokKind k, X3dBinaryOp *out_op)
{
    switch (k) {
        case TOK_STAR:    *out_op = X3D_BIN_MUL;         return 11;
        case TOK_SLASH:   *out_op = X3D_BIN_DIV;         return 11;
        case TOK_PERCENT: *out_op = X3D_BIN_MOD;         return 11;
        case TOK_PLUS:    *out_op = X3D_BIN_ADD;         return 10;
        case TOK_MINUS:   *out_op = X3D_BIN_SUB;         return 10;
        case TOK_SHL:     *out_op = X3D_BIN_SHL;         return 9;
        case TOK_SHR:     *out_op = X3D_BIN_SHR;         return 9;
        case TOK_LT:      *out_op = X3D_BIN_LT;          return 8;
        case TOK_LE:      *out_op = X3D_BIN_LE;          return 8;
        case TOK_GT:      *out_op = X3D_BIN_GT;          return 8;
        case TOK_GE:      *out_op = X3D_BIN_GE;          return 8;
        case TOK_EQEQ:    *out_op = X3D_BIN_EQ;          return 7;
        case TOK_BANGEQ:  *out_op = X3D_BIN_NE;          return 7;
        case TOK_AMP:     *out_op = X3D_BIN_BIT_AND;     return 6;
        case TOK_CARET:   *out_op = X3D_BIN_BIT_XOR;     return 5;
        case TOK_PIPE:    *out_op = X3D_BIN_BIT_OR;      return 4;
        case TOK_ANDAND:  *out_op = X3D_BIN_LOGICAL_AND; return 3;
        case TOK_XORXOR:  *out_op = X3D_BIN_LOGICAL_XOR; return 2;
        case TOK_OROR:    *out_op = X3D_BIN_LOGICAL_OR;  return 1;
        default:          return 0;
    }
}

static X3dIrExpr *parse_binary_prec(GlslParser *p, int min_prec)
{
    X3dIrExpr *lhs = parse_unary_expr(p);
    if (!lhs) return NULL;

    for (;;) {
        X3dBinaryOp op = X3D_BIN_ADD;
        int prec = bin_tok_prec(p->cur.kind, &op);
        if (prec < min_prec) break;

        uint32_t op_line = p->cur.line;
        p_advance(p);
        X3dIrExpr *rhs = parse_binary_prec(p, prec + 1);
        if (!rhs) return NULL;

        if (op == X3D_BIN_EQ || op == X3D_BIN_NE) {
            lhs = build_equality_expr(p, op == X3D_BIN_NE, lhs, rhs, op_line);
        } else if (op == X3D_BIN_LT || op == X3D_BIN_LE || op == X3D_BIN_GT || op == X3D_BIN_GE) {
            if (lhs->type != rhs->type ||
                (lhs->type != p->m->t_f32 && lhs->type != p->m->t_i32 && lhs->type != p->m->t_u32)) {
                p_error(p, op_line, "relational operator requires matching scalar float, int, or uint operands");
                return NULL;
            }
            lhs = make_bin(p, op, p->m->t_bool, lhs, rhs, op_line);
        } else if (op == X3D_BIN_LOGICAL_AND || op == X3D_BIN_LOGICAL_OR || op == X3D_BIN_LOGICAL_XOR) {
            if (lhs->type != p->m->t_bool || rhs->type != p->m->t_bool) {
                p_error(p, op_line, "logical operator requires scalar bool operands");
                return NULL;
            }
            lhs = make_bin(p, op, p->m->t_bool, lhs, rhs, op_line);
        } else {
            lhs = build_arith_or_bit_binary(p, op, lhs, rhs, op_line);
        }
        if (!lhs) return NULL;
    }
    return lhs;
}

static X3dIrExpr *parse_cond_expr(GlslParser *p)
{
    X3dIrExpr *cond = parse_binary_prec(p, 1);
    if (!cond) return NULL;

    if (p_match(p, TOK_QUESTION)) {
        uint32_t qline = p->cur.line;
        if (cond->type != p->m->t_bool) {
            p_error(p, qline, "ternary '?:' condition must be scalar bool");
            return NULL;
        }
        X3dIrExpr *then_e = parse_expr(p);
        if (!then_e || !p_expect(p, TOK_COLON, "':' in ternary expression")) return NULL;
        X3dIrExpr *else_e = parse_assign_expr(p, NULL);
        if (!else_e) return NULL;

        if (!x3d_ir_type_equals(p->m, then_e->type, else_e->type) ||
            then_e->type == p->m->t_void || ty_has_opaque(p, then_e->type)) {
            p_error(p, qline, "incompatible or invalid branch types in ternary '?:'");
            return NULL;
        }
        if (p->glsl_ver < 300 && ty_kind(p, then_e->type) == X3D_TYPE_ARRAY) {
            p_error(p, qline, "array operands in ternary '?:' require GLSL ES 3.00");
            return NULL;
        }
        X3dIrExpr *se = x3d_ir_expr_new(p->m, X3D_EXPR_SELECT, then_e->type, qline);
        if (!se) { p_oom(p); return NULL; }
        se->u.select.cond = cond;
        se->u.select.then_e = then_e;
        se->u.select.else_e = else_e;
        return se;
    }
    return cond;
}

static bool match_assign_tok(GlslParser *p, X3dAssignOp *out_aop, X3dBinaryOp *out_bop)
{
    switch (p->cur.kind) {
        case TOK_EQ:        *out_aop = X3D_ASSIGN_EQ;  *out_bop = X3D_BIN_ADD;     p_advance(p); return true;
        case TOK_PLUSEQ:    *out_aop = X3D_ASSIGN_ADD; *out_bop = X3D_BIN_ADD;     p_advance(p); return true;
        case TOK_MINUSEQ:   *out_aop = X3D_ASSIGN_SUB; *out_bop = X3D_BIN_SUB;     p_advance(p); return true;
        case TOK_STAREQ:    *out_aop = X3D_ASSIGN_MUL; *out_bop = X3D_BIN_MUL;     p_advance(p); return true;
        case TOK_SLASHEQ:   *out_aop = X3D_ASSIGN_DIV; *out_bop = X3D_BIN_DIV;     p_advance(p); return true;
        case TOK_PERCENTEQ: *out_aop = X3D_ASSIGN_MOD; *out_bop = X3D_BIN_MOD;     p_advance(p); return true;
        case TOK_AMPEQ:     *out_aop = X3D_ASSIGN_AND; *out_bop = X3D_BIN_BIT_AND; p_advance(p); return true;
        case TOK_PIPEEQ:    *out_aop = X3D_ASSIGN_OR;  *out_bop = X3D_BIN_BIT_OR;  p_advance(p); return true;
        case TOK_CARETEQ:   *out_aop = X3D_ASSIGN_XOR; *out_bop = X3D_BIN_BIT_XOR; p_advance(p); return true;
        case TOK_SHLEQ:     *out_aop = X3D_ASSIGN_SHL; *out_bop = X3D_BIN_SHL;     p_advance(p); return true;
        case TOK_SHREQ:     *out_aop = X3D_ASSIGN_SHR; *out_bop = X3D_BIN_SHR;     p_advance(p); return true;
        default:            return false;
    }
}

static X3dIrExpr *parse_assign_expr(GlslParser *p, X3dIrStmt **out_top_assign)
{
    if (out_top_assign) *out_top_assign = NULL;
    X3dIrExpr *lhs = parse_cond_expr(p);
    if (!lhs) return NULL;

    uint32_t aline = p->cur.line;
    X3dAssignOp aop = X3D_ASSIGN_EQ;
    X3dBinaryOp bop = X3D_BIN_ADD;
    if (!match_assign_tok(p, &aop, &bop)) {
        return lhs;
    }

    if (!check_mutable_lvalue(p, lhs, aline, "assignment")) return NULL;
    if (p->glsl_ver < 300 && ty_kind(p, lhs->type) == X3D_TYPE_ARRAY) {
        p_error(p, aline, "whole-array assignment requires GLSL ES 3.00");
        return NULL;
    }

    X3dIrExpr *rhs = parse_assign_expr(p, NULL);
    if (!rhs) return NULL;

    X3dAssignOp final_op = aop;
    X3dIrExpr *final_rhs = rhs;

    if (aop == X3D_ASSIGN_EQ) {
        if (!x3d_ir_type_equals(p->m, lhs->type, rhs->type) || lhs->type == p->m->t_void) {
            p_error(p, aline, "type mismatch in assignment");
            return NULL;
        }
    } else {
        X3dIrExpr *combined = build_arith_or_bit_binary(p, bop, lhs, rhs, aline);
        if (!combined) return NULL;
        if (!x3d_ir_type_equals(p->m, combined->type, lhs->type)) {
            p_error(p, aline, "compound assignment result type does not match lvalue type");
            return NULL;
        }
        if (ty_kind(p, lhs->type) == X3D_TYPE_MAT || !x3d_ir_type_equals(p->m, lhs->type, rhs->type)) {
            if (aop != X3D_ASSIGN_MUL && ty_kind(p, lhs->type) == X3D_TYPE_VEC &&
                rhs->type == ty_scalar(p, lhs->type)) {
                final_rhs = splat_scalar_to_vec(p, rhs, lhs->type, aline);
            } else if (aop == X3D_ASSIGN_MUL && ty_kind(p, lhs->type) == X3D_TYPE_VEC &&
                       rhs->type == ty_scalar(p, lhs->type)) {
                final_rhs = splat_scalar_to_vec(p, rhs, lhs->type, aline);
            } else if (expr_is_pure_cheap(lhs)) {
                final_op = X3D_ASSIGN_EQ;
                final_rhs = combined;
            }
        }
    }

    X3dIrStmt *as = x3d_ir_stmt_new(p->m, X3D_STMT_ASSIGN, aline);
    if (!as) { p_oom(p); return NULL; }
    as->u.assign.op = final_op;
    as->u.assign.lhs = lhs;
    as->u.assign.rhs = final_rhs;

    if (out_top_assign) {
        *out_top_assign = as;
    } else {
        if (!p->cur_block) {
            p_error(p, aline, "assignment expression is not allowed at global scope");
            return NULL;
        }
        x3d_ir_block_push(p->m, p->cur_block, as);
    }
    return lhs;
}

static X3dIrExpr *parse_expr(GlslParser *p)
{
    X3dIrExpr *e = parse_assign_expr(p, NULL);
    if (!e) return NULL;
    while (p_match(p, TOK_COMMA)) {
        uint32_t cline = p->cur.line;
        X3dIrExpr *rhs = parse_assign_expr(p, NULL);
        if (!rhs) return NULL;
        e = make_bin(p, X3D_BIN_SEQ, rhs->type, e, rhs, cline);
        if (!e) return NULL;
    }
    return e;
}

/* ==========================================================================
 * 9. Qualifiers, Layout, Precision, Structs & Type Specifiers
 * ========================================================================== */

typedef struct {
    bool           has_layout;
    bool           has_location;
    int32_t        location;
    bool           has_binding;
    uint32_t       binding;
    bool           has_set;
    uint32_t       set_group;
    bool           is_std140;
    bool           is_row_major;
    bool           is_col_major;
    bool           invariant;
    bool           has_interp;
    X3dIrInterp    interp;
    bool           is_const;
    bool           is_attribute;
    bool           is_varying;
    bool           is_uniform;
    bool           is_in;
    bool           is_out;
    bool           is_inout;
    X3dIrPrecision precision;
} GlslQuals;

static bool is_qualifier_tok(const GlslToken *t)
{
    if (t->kind != TOK_IDENT) return false;
    return tok_eq(t, "layout") || tok_eq(t, "invariant") ||
           tok_eq(t, "smooth") || tok_eq(t, "flat") || tok_eq(t, "centroid") ||
           tok_eq(t, "const") || tok_eq(t, "attribute") || tok_eq(t, "varying") ||
           tok_eq(t, "uniform") || tok_eq(t, "in") || tok_eq(t, "out") || tok_eq(t, "inout") ||
           tok_eq(t, "lowp") || tok_eq(t, "mediump") || tok_eq(t, "highp");
}

static bool parse_layout_clause(GlslParser *p, GlslQuals *q)
{
    uint32_t lline = p->cur.line;
    if (p->glsl_ver < 300) {
        p_error(p, lline, "'layout' qualifier requires GLSL ES 3.00");
        return false;
    }
    q->has_layout = true;
    if (!p_expect(p, TOK_LPAREN, "'(' after 'layout'")) return false;

    for (;;) {
        GlslToken id = p->cur;
        if (!p_expect(p, TOK_IDENT, "layout qualifier identifier")) return false;

        if (str_eq_n(id.text, id.len, "std140")) {
            q->is_std140 = true;
        } else if (str_eq_n(id.text, id.len, "shared") || str_eq_n(id.text, id.len, "packed")) {
            /* Accepted UBO packing modes; std140 layout used internally */
        } else if (str_eq_n(id.text, id.len, "row_major")) {
            q->is_row_major = true;
            q->is_col_major = false;
        } else if (str_eq_n(id.text, id.len, "column_major")) {
            q->is_col_major = true;
            q->is_row_major = false;
        } else if (str_eq_n(id.text, id.len, "location") ||
                   str_eq_n(id.text, id.len, "binding") ||
                   str_eq_n(id.text, id.len, "set") ||
                   str_eq_n(id.text, id.len, "offset")) {
            if (!p_expect(p, TOK_EQ, "'=' after layout key")) return false;
            X3dIrExpr *ve = parse_binary_prec(p, 1);
            int32_t val = -1;
            if (!ve || !eval_const_int32(p, ve, &val) || val < 0) {
                p_error(p, id.line, "layout '%.*s' requires non-negative integer constant",
                        (int)id.len, id.text);
                return false;
            }
            if (str_eq_n(id.text, id.len, "location")) {
                q->has_location = true;
                q->location = val;
            } else if (str_eq_n(id.text, id.len, "binding")) {
                q->has_binding = true;
                q->binding = (uint32_t)val;
            } else if (str_eq_n(id.text, id.len, "set")) {
                q->has_set = true;
                q->set_group = (uint32_t)val;
            }
        } else {
            p_error(p, id.line, "unsupported layout qualifier '%.*s'", (int)id.len, id.text);
            return false;
        }

        if (p_match(p, TOK_COMMA)) continue;
        break;
    }
    return p_expect(p, TOK_RPAREN, "')' closing layout(...)");
}

static bool parse_qualifiers(GlslParser *p, GlslQuals *q)
{
    memset(q, 0, sizeof(*q));
    q->location = -1;
    q->interp = X3D_INTERP_SMOOTH;
    q->precision = X3D_PRECISION_NONE;

    while (is_qualifier_tok(&p->cur)) {
        GlslToken t = p->cur;
        p_advance(p);
        if (str_eq_n(t.text, t.len, "layout")) {
            if (!parse_layout_clause(p, q)) return false;
        } else if (str_eq_n(t.text, t.len, "invariant")) {
            q->invariant = true;
        } else if (str_eq_n(t.text, t.len, "smooth")) {
            if (p->glsl_ver < 300) { p_error(p, t.line, "'smooth' requires GLSL ES 3.00"); return false; }
            q->has_interp = true;
            if (q->interp != X3D_INTERP_CENTROID) q->interp = X3D_INTERP_SMOOTH;
        } else if (str_eq_n(t.text, t.len, "flat")) {
            if (p->glsl_ver < 300) { p_error(p, t.line, "'flat' requires GLSL ES 3.00"); return false; }
            q->has_interp = true;
            q->interp = X3D_INTERP_FLAT;
        } else if (str_eq_n(t.text, t.len, "centroid")) {
            if (p->glsl_ver < 300) { p_error(p, t.line, "'centroid' requires GLSL ES 3.00"); return false; }
            q->has_interp = true;
            if (q->interp != X3D_INTERP_FLAT) q->interp = X3D_INTERP_CENTROID;
        } else if (str_eq_n(t.text, t.len, "const")) {
            q->is_const = true;
        } else if (str_eq_n(t.text, t.len, "attribute")) {
            if (p->glsl_ver >= 300) { p_error(p, t.line, "'attribute' is removed in GLSL ES 3.00 (use 'in')"); return false; }
            q->is_attribute = true;
        } else if (str_eq_n(t.text, t.len, "varying")) {
            if (p->glsl_ver >= 300) { p_error(p, t.line, "'varying' is removed in GLSL ES 3.00 (use 'in'/'out')"); return false; }
            q->is_varying = true;
        } else if (str_eq_n(t.text, t.len, "uniform")) {
            q->is_uniform = true;
        } else if (str_eq_n(t.text, t.len, "in")) {
            if (q->is_out) { q->is_out = false; q->is_inout = true; }
            else q->is_in = true;
        } else if (str_eq_n(t.text, t.len, "out")) {
            if (q->is_in) { q->is_in = false; q->is_inout = true; }
            else q->is_out = true;
        } else if (str_eq_n(t.text, t.len, "inout")) {
            q->is_inout = true;
        } else if (str_eq_n(t.text, t.len, "lowp")) {
            q->precision = X3D_PRECISION_LOWP;
        } else if (str_eq_n(t.text, t.len, "mediump")) {
            q->precision = X3D_PRECISION_MEDIUMP;
        } else if (str_eq_n(t.text, t.len, "highp")) {
            q->precision = X3D_PRECISION_HIGHP;
        }
    }
    return true;
}

static bool parse_precision_stmt(GlslParser *p)
{
    uint32_t pline = p->cur.line;
    p_advance(p); /* consume 'precision' */
    if (!tok_eq(&p->cur, "lowp") && !tok_eq(&p->cur, "mediump") && !tok_eq(&p->cur, "highp")) {
        p_error(p, pline, "expected precision qualifier ('lowp', 'mediump', or 'highp') after 'precision'");
        return false;
    }
    p_advance(p);

    GlslToken tt = p->cur;
    if (tt.kind != TOK_IDENT) {
        p_error(p, tt.line, "expected type name in precision statement");
        return false;
    }
    X3dTypeId tid = resolve_builtin_type(p, tt.text, tt.len);
    if (tid == X3D_INVALID_ID ||
        (tid != p->m->t_f32 && tid != p->m->t_i32 && ty_kind(p, tid) != X3D_TYPE_COMBINED_SAMPLER)) {
        p_error(p, tt.line, "precision default is only allowed on 'float', 'int', or sampler types");
        return false;
    }
    p_advance(p);
    return p_expect(p, TOK_SEMI, "';' after precision statement");
}

static X3dTypeId parse_opt_array_suffix(GlslParser *p, X3dTypeId base_type)
{
    if (base_type == X3D_INVALID_ID) return X3D_INVALID_ID;
    if (!p_match(p, TOK_LBRACKET)) return base_type;

    uint32_t bline = p->cur.line;
    if (ty_kind(p, base_type) == X3D_TYPE_ARRAY) {
        p_error(p, bline, "multidimensional arrays are not supported in GLSL ES 1.00/3.00");
        return X3D_INVALID_ID;
    }
    if (base_type == p->m->t_void) {
        p_error(p, bline, "array of 'void' is illegal");
        return X3D_INVALID_ID;
    }
    X3dIrExpr *len_e = parse_assign_expr(p, NULL);
    if (!len_e || !p_expect(p, TOK_RBRACKET, "']'")) return X3D_INVALID_ID;

    int32_t alen = -1;
    if (!eval_const_int32(p, len_e, &alen) || alen <= 0) {
        p_error(p, bline, "array size must be a positive constant integer expression");
        return X3D_INVALID_ID;
    }
    if (p_match(p, TOK_LBRACKET)) {
        p_error(p, p->cur.line, "multidimensional arrays are not supported in GLSL ES 1.00/3.00");
        return X3D_INVALID_ID;
    }
    return x3d_ir_type_array(p->m, base_type, (uint32_t)alen);
}

static X3dTypeId parse_type_specifier(GlslParser *p, bool allow_struct_def);

static X3dTypeId parse_struct_specifier(GlslParser *p)
{
    uint32_t sline = p->cur.line;
    p_advance(p); /* consume 'struct' */

    char gen_name[48];
    const char *sname = NULL;
    size_t sname_len = 0u;
    if (p->cur.kind == TOK_IDENT) {
        sname = p->cur.text;
        sname_len = p->cur.len;
        p_advance(p);
        if (sym_find_cur_scope(p, sname, sname_len)) {
            p_error(p, sline, "redeclaration of identifier '%.*s' in the same scope", (int)sname_len, sname);
            return X3D_INVALID_ID;
        }
    } else {
        snprintf(gen_name, sizeof(gen_name), "_AnonStruct_%u", p->anon_struct_counter++);
        sname = gen_name;
        sname_len = strlen(gen_name);
    }

    if (!p_expect(p, TOK_LBRACE, "'{' in struct definition")) return X3D_INVALID_ID;

    uint32_t fcap = 8u;
    X3dIrField *fields = (X3dIrField *)x3d_arena_alloc(
        p->m->arena, (size_t)fcap * sizeof(X3dIrField), _Alignof(X3dIrField));
    if (!fields) { p_oom(p); return X3D_INVALID_ID; }
    uint32_t fcount = 0u;

    while (!p_match(p, TOK_RBRACE)) {
        if (p->cur.kind == TOK_EOF || p->status != X3D_OK) {
            p_error(p, sline, "unterminated struct definition");
            return X3D_INVALID_ID;
        }
        GlslQuals fq;
        if (!parse_qualifiers(p, &fq)) return X3D_INVALID_ID;
        if (fq.is_uniform || fq.is_attribute || fq.is_varying || fq.is_in || fq.is_out || fq.is_const) {
            p_error(p, p->cur.line, "storage/const qualifiers are not allowed on struct members");
            return X3D_INVALID_ID;
        }
        X3dTypeId base_ft = parse_type_specifier(p, true);
        if (base_ft == X3D_INVALID_ID) return X3D_INVALID_ID;
        if (base_ft == p->m->t_void) {
            p_error(p, p->cur.line, "struct member cannot have type 'void'");
            return X3D_INVALID_ID;
        }

        for (;;) {
            GlslToken fn_tok = p->cur;
            if (!p_expect(p, TOK_IDENT, "struct field name")) return X3D_INVALID_ID;
            X3dTypeId ft = parse_opt_array_suffix(p, base_ft);
            if (ft == X3D_INVALID_ID) return X3D_INVALID_ID;

            for (uint32_t k = 0u; k < fcount; ++k) {
                if (str_eq_n(fn_tok.text, fn_tok.len, fields[k].name)) {
                    p_error(p, fn_tok.line, "duplicate struct member '%.*s'", (int)fn_tok.len, fn_tok.text);
                    return X3D_INVALID_ID;
                }
            }
            if (fcount >= fcap) {
                uint32_t ncap = fcap * 2u;
                X3dIrField *nf = (X3dIrField *)x3d_arena_alloc(
                    p->m->arena, (size_t)ncap * sizeof(X3dIrField), _Alignof(X3dIrField));
                if (!nf) { p_oom(p); return X3D_INVALID_ID; }
                memcpy(nf, fields, (size_t)fcount * sizeof(X3dIrField));
                fields = nf;
                fcap = ncap;
            }
            X3dIrField *f = &fields[fcount++];
            memset(f, 0, sizeof(*f));
            f->name = x3d_arena_strndup(p->m->arena, fn_tok.text, fn_tok.len);
            f->type = ft;
            f->location = -1;
            f->builtin = X3D_BUILTIN_NONE;
            f->interp = X3D_INTERP_SMOOTH;
            f->is_row_major = fq.is_row_major;

            if (p_match(p, TOK_COMMA)) continue;
            break;
        }
        if (!p_expect(p, TOK_SEMI, "';' after struct member")) return X3D_INVALID_ID;
    }

    if (fcount == 0u) {
        p_error(p, sline, "struct '%.*s' must contain at least one member", (int)sname_len, sname);
        return X3D_INVALID_ID;
    }

    X3dIrType st;
    memset(&st, 0, sizeof(st));
    st.kind = X3D_TYPE_STRUCT;
    st.struct_name = x3d_arena_strndup(p->m->arena, sname, sname_len);
    st.field_count = fcount;
    st.fields = fields;
    X3dTypeId sid = x3d_ir_add_type(p->m, &st);
    if (sid == X3D_INVALID_ID) { p_oom(p); return X3D_INVALID_ID; }

    if (sname != gen_name) {
        GlslSym *sym = sym_push(p, sname, sname_len, SYM_STRUCT_TYPE);
        if (sym) sym->type_id = sid;
    }
    return sid;
}

static X3dTypeId parse_type_specifier(GlslParser *p, bool allow_struct_def)
{
    X3dTypeId base = X3D_INVALID_ID;
    if (tok_eq(&p->cur, "struct")) {
        if (!allow_struct_def) {
            p_error(p, p->cur.line, "'struct' definition is not permitted here");
            return X3D_INVALID_ID;
        }
        base = parse_struct_specifier(p);
    } else if (p->cur.kind == TOK_IDENT) {
        base = lookup_any_type(p, p->cur.text, p->cur.len);
        if (base == X3D_INVALID_ID) {
            p_error(p, p->cur.line, "unknown type name '%.*s'", (int)p->cur.len, p->cur.text);
            return X3D_INVALID_ID;
        }
        p_advance(p);
    } else {
        p_error(p, p->cur.line, "expected type specifier");
        return X3D_INVALID_ID;
    }

    if (base != X3D_INVALID_ID && p->cur.kind == TOK_LBRACKET) {
        if (p->glsl_ver < 300) {
            p_error(p, p->cur.line, "first-class array type syntax 'T[N]' requires GLSL ES 3.00");
            return X3D_INVALID_ID;
        }
        base = parse_opt_array_suffix(p, base);
    }
    return base;
}

static bool can_start_local_decl(GlslParser *p)
{
    if (p->cur.kind != TOK_IDENT) return false;
    if (tok_eq(&p->cur, "const") || tok_eq(&p->cur, "lowp") ||
        tok_eq(&p->cur, "mediump") || tok_eq(&p->cur, "highp") ||
        tok_eq(&p->cur, "struct")) {
        return true;
    }
    X3dTypeId bt = resolve_builtin_type(p, p->cur.text, p->cur.len);
    const GlslSym *sym = sym_find(p, p->cur.text, p->cur.len);
    if (bt == X3D_INVALID_ID && (!sym || sym->kind != SYM_STRUCT_TYPE)) {
        return false;
    }

    GlslLexSnap snap = p_save_snap(p);
    p_advance(p);
    bool is_decl = false;
    if (p->cur.kind == TOK_IDENT) {
        is_decl = true;
    } else if (p->cur.kind == TOK_LBRACKET) {
        int depth = 1;
        p_advance(p);
        while (p->cur.kind != TOK_EOF && depth > 0) {
            if (p->cur.kind == TOK_LBRACKET) depth++;
            else if (p->cur.kind == TOK_RBRACKET) depth--;
            p_advance(p);
        }
        is_decl = (p->cur.kind == TOK_IDENT);
    }
    p_restore_snap(p, &snap);
    return is_decl;
}

static bool parse_local_decl_into_block(GlslParser *p, X3dIrStmt *dst_block, bool expect_semi)
{
    uint32_t dline = p->cur.line;
    GlslQuals q;
    if (!parse_qualifiers(p, &q)) return false;
    if (q.is_uniform || q.is_attribute || q.is_varying || q.is_in || q.is_out || q.is_inout || q.has_layout) {
        p_error(p, dline, "invalid storage or layout qualifier on local variable declaration");
        return false;
    }

    X3dTypeId base_t = parse_type_specifier(p, true);
    if (base_t == X3D_INVALID_ID) return false;

    /* Standalone local struct declaration: struct S { ... }; */
    if (p->cur.kind == TOK_SEMI) {
        if (expect_semi) p_advance(p);
        return true;
    }

    if (base_t == p->m->t_void || ty_has_opaque(p, base_t)) {
        p_error(p, dline, "local variable cannot have 'void' or sampler type");
        return false;
    }

    for (;;) {
        GlslToken vtok = p->cur;
        if (!p_expect(p, TOK_IDENT, "local variable name")) return false;
        if (sym_find_cur_scope(p, vtok.text, vtok.len)) {
            p_error(p, vtok.line, "redeclaration of '%.*s' in the same scope", (int)vtok.len, vtok.text);
            return false;
        }
        X3dTypeId vt = parse_opt_array_suffix(p, base_t);
        if (vt == X3D_INVALID_ID) return false;

        X3dIrExpr *init = NULL;
        if (p_match(p, TOK_EQ)) {
            init = parse_assign_expr(p, NULL);
            if (!init) return false;
            if (!x3d_ir_type_equals(p->m, vt, init->type)) {
                p_error(p, vtok.line, "initializer type mismatch for '%.*s'", (int)vtok.len, vtok.text);
                return false;
            }
            if (p->glsl_ver < 300 && ty_kind(p, vt) == X3D_TYPE_ARRAY) {
                p_error(p, vtok.line, "array initialization requires GLSL ES 3.00");
                return false;
            }
            if (q.is_const) {
                init = fold_const_expr(p, init, 0);
                if (!is_pure_const_tree(init)) {
                    p_error(p, vtok.line, "'const' variable '%.*s' requires a constant initializer",
                            (int)vtok.len, vtok.text);
                    return false;
                }
            }
        } else if (q.is_const) {
            p_error(p, vtok.line, "'const' variable '%.*s' must be initialized", (int)vtok.len, vtok.text);
            return false;
        }

        char raw_name[128];
        size_t clen = vtok.len < sizeof(raw_name) - 1u ? vtok.len : sizeof(raw_name) - 1u;
        memcpy(raw_name, vtok.text, clen);
        raw_name[clen] = '\0';

        X3dIrVar lv;
        memset(&lv, 0, sizeof(lv));
        lv.name = make_unique_local_name(p, raw_name);
        lv.type = vt;
        lv.storage = X3D_STORAGE_FUNCTION;
        lv.precision = q.precision;
        lv.location = -1;
        lv.texture_slot = -1;
        lv.sampler_slot = -1;
        lv.is_const = q.is_const;
        lv.read_only = q.is_const;
        lv.init_expr = init;

        X3dVarId vid = x3d_ir_add_var(p->m, &lv, false);
        if (vid == X3D_INVALID_ID) { p_oom(p); return false; }
        x3d_ir_func_add_local(p->m, p->cur_func, vid);

        GlslSym *sym = sym_push(p, vtok.text, vtok.len, SYM_VAR);
        if (!sym) return false;
        sym->var_id = vid;
        sym->type_id = vt;

        X3dIrStmt *ds = x3d_ir_stmt_new(p->m, X3D_STMT_VAR_DECL, vtok.line);
        if (!ds) { p_oom(p); return false; }
        ds->u.var_decl.var_id = vid;
        ds->u.var_decl.init = init;
        x3d_ir_block_push(p->m, dst_block, ds);

        if (p_match(p, TOK_COMMA)) continue;
        break;
    }

    if (expect_semi && !p_expect(p, TOK_SEMI, "';' after variable declaration")) return false;
    return true;
}

/* ==========================================================================
 * 10. Statement Cloning & Statement Parser
 * ========================================================================== */

typedef struct {
    X3dVarId old_vid;
    X3dVarId new_vid;
} VarRemap;

static X3dIrExpr *clone_expr_remap(GlslParser *p, const X3dIrExpr *e,
                                   const VarRemap *rm, uint32_t rm_count)
{
    if (!e) return NULL;
    X3dIrModule *m = p->m;
    X3dIrExpr *ne = x3d_ir_expr_new(m, e->kind, e->type, e->line);
    if (!ne) { p_oom(p); return NULL; }
    *ne = *e;

    switch (e->kind) {
        case X3D_EXPR_LIT_BOOL:
        case X3D_EXPR_LIT_INT:
        case X3D_EXPR_LIT_UINT:
        case X3D_EXPR_LIT_FLOAT:
            break;
        case X3D_EXPR_VAR:
            for (uint32_t i = 0u; i < rm_count; ++i) {
                if (rm[i].old_vid == e->u.var_id) {
                    ne->u.var_id = rm[i].new_vid;
                    break;
                }
            }
            break;
        case X3D_EXPR_SWIZZLE:
            ne->u.swizzle.base = clone_expr_remap(p, e->u.swizzle.base, rm, rm_count);
            break;
        case X3D_EXPR_MEMBER:
            ne->u.member.base = clone_expr_remap(p, e->u.member.base, rm, rm_count);
            break;
        case X3D_EXPR_INDEX:
            ne->u.index.base = clone_expr_remap(p, e->u.index.base, rm, rm_count);
            ne->u.index.index = clone_expr_remap(p, e->u.index.index, rm, rm_count);
            break;
        case X3D_EXPR_CONSTRUCT:
            if (e->u.construct.arg_count > 0u) {
                ne->u.construct.args = (X3dIrExpr **)x3d_arena_alloc(
                    m->arena, (size_t)e->u.construct.arg_count * sizeof(X3dIrExpr *), _Alignof(X3dIrExpr *));
                if (!ne->u.construct.args) { p_oom(p); return NULL; }
                for (uint32_t i = 0u; i < e->u.construct.arg_count; ++i) {
                    ne->u.construct.args[i] = clone_expr_remap(p, e->u.construct.args[i], rm, rm_count);
                }
            }
            break;
        case X3D_EXPR_CAST:
            ne->u.cast.arg = clone_expr_remap(p, e->u.cast.arg, rm, rm_count);
            break;
        case X3D_EXPR_UNARY:
            ne->u.unary.arg = clone_expr_remap(p, e->u.unary.arg, rm, rm_count);
            break;
        case X3D_EXPR_BINARY:
            ne->u.binary.lhs = clone_expr_remap(p, e->u.binary.lhs, rm, rm_count);
            ne->u.binary.rhs = clone_expr_remap(p, e->u.binary.rhs, rm, rm_count);
            break;
        case X3D_EXPR_SELECT:
            ne->u.select.cond = clone_expr_remap(p, e->u.select.cond, rm, rm_count);
            ne->u.select.then_e = clone_expr_remap(p, e->u.select.then_e, rm, rm_count);
            ne->u.select.else_e = clone_expr_remap(p, e->u.select.else_e, rm, rm_count);
            break;
        case X3D_EXPR_CALL_FUNC:
            if (e->u.call_func.arg_count > 0u) {
                ne->u.call_func.args = (X3dIrExpr **)x3d_arena_alloc(
                    m->arena, (size_t)e->u.call_func.arg_count * sizeof(X3dIrExpr *), _Alignof(X3dIrExpr *));
                if (!ne->u.call_func.args) { p_oom(p); return NULL; }
                for (uint32_t i = 0u; i < e->u.call_func.arg_count; ++i) {
                    ne->u.call_func.args[i] = clone_expr_remap(p, e->u.call_func.args[i], rm, rm_count);
                }
            }
            break;
        case X3D_EXPR_CALL_BUILTIN:
            if (e->u.call_builtin.arg_count > 0u) {
                ne->u.call_builtin.args = (X3dIrExpr **)x3d_arena_alloc(
                    m->arena, (size_t)e->u.call_builtin.arg_count * sizeof(X3dIrExpr *), _Alignof(X3dIrExpr *));
                if (!ne->u.call_builtin.args) { p_oom(p); return NULL; }
                for (uint32_t i = 0u; i < e->u.call_builtin.arg_count; ++i) {
                    ne->u.call_builtin.args[i] = clone_expr_remap(p, e->u.call_builtin.args[i], rm, rm_count);
                }
            }
            break;
    }
    return ne;
}

static X3dIrStmt *clone_stmt_remap(GlslParser *p, const X3dIrStmt *s,
                                   VarRemap *rm, uint32_t *io_rm_count, uint32_t rm_cap)
{
    if (!s) return NULL;
    X3dIrModule *m = p->m;
    X3dIrStmt *ns = x3d_ir_stmt_new(m, s->kind, s->line);
    if (!ns) { p_oom(p); return NULL; }

    switch (s->kind) {
        case X3D_STMT_BLOCK:
            for (uint32_t i = 0u; i < s->u.block.count; ++i) {
                X3dIrStmt *ch = clone_stmt_remap(p, s->u.block.stmts[i], rm, io_rm_count, rm_cap);
                if (ch) x3d_ir_block_push(m, ns, ch);
            }
            break;
        case X3D_STMT_VAR_DECL: {
            X3dVarId ov = s->u.var_decl.var_id;
            X3dIrVar nv = m->vars[ov];
            nv.name = make_unique_local_name(p, nv.name ? nv.name : "_cl");
            nv.init_expr = clone_expr_remap(p, s->u.var_decl.init, rm, *io_rm_count);
            X3dVarId nvid = x3d_ir_add_var(m, &nv, false);
            if (nvid != X3D_INVALID_ID && p->cur_func != X3D_INVALID_ID) {
                x3d_ir_func_add_local(m, p->cur_func, nvid);
                if (*io_rm_count < rm_cap) {
                    rm[*io_rm_count].old_vid = ov;
                    rm[*io_rm_count].new_vid = nvid;
                    (*io_rm_count)++;
                }
            }
            ns->u.var_decl.var_id = nvid;
            ns->u.var_decl.init = nv.init_expr;
            break;
        }
        case X3D_STMT_ASSIGN:
            ns->u.assign.op = s->u.assign.op;
            ns->u.assign.lhs = clone_expr_remap(p, s->u.assign.lhs, rm, *io_rm_count);
            ns->u.assign.rhs = clone_expr_remap(p, s->u.assign.rhs, rm, *io_rm_count);
            break;
        case X3D_STMT_IF:
            ns->u.if_s.cond = clone_expr_remap(p, s->u.if_s.cond, rm, *io_rm_count);
            ns->u.if_s.then_s = clone_stmt_remap(p, s->u.if_s.then_s, rm, io_rm_count, rm_cap);
            ns->u.if_s.else_s = clone_stmt_remap(p, s->u.if_s.else_s, rm, io_rm_count, rm_cap);
            break;
        case X3D_STMT_FOR:
            ns->u.for_s.init = clone_stmt_remap(p, s->u.for_s.init, rm, io_rm_count, rm_cap);
            ns->u.for_s.cond = clone_expr_remap(p, s->u.for_s.cond, rm, *io_rm_count);
            ns->u.for_s.step = clone_expr_remap(p, s->u.for_s.step, rm, *io_rm_count);
            ns->u.for_s.body = clone_stmt_remap(p, s->u.for_s.body, rm, io_rm_count, rm_cap);
            break;
        case X3D_STMT_WHILE:
        case X3D_STMT_DO_WHILE:
            ns->u.loop_s.cond = clone_expr_remap(p, s->u.loop_s.cond, rm, *io_rm_count);
            ns->u.loop_s.body = clone_stmt_remap(p, s->u.loop_s.body, rm, io_rm_count, rm_cap);
            break;
        case X3D_STMT_SWITCH:
            ns->u.switch_s.selector = clone_expr_remap(p, s->u.switch_s.selector, rm, *io_rm_count);
            ns->u.switch_s.case_count = s->u.switch_s.case_count;
            if (s->u.switch_s.case_count > 0u) {
                ns->u.switch_s.cases = (X3dIrSwitchCase *)x3d_arena_alloc(
                    m->arena, (size_t)s->u.switch_s.case_count * sizeof(X3dIrSwitchCase), _Alignof(X3dIrSwitchCase));
                if (ns->u.switch_s.cases) {
                    for (uint32_t i = 0u; i < s->u.switch_s.case_count; ++i) {
                        ns->u.switch_s.cases[i] = s->u.switch_s.cases[i];
                        ns->u.switch_s.cases[i].body = clone_stmt_remap(p, s->u.switch_s.cases[i].body, rm, io_rm_count, rm_cap);
                    }
                }
            }
            break;
        case X3D_STMT_RETURN:
            ns->u.ret.value = clone_expr_remap(p, s->u.ret.value, rm, *io_rm_count);
            break;
        case X3D_STMT_EXPR:
            ns->u.expr_s.expr = clone_expr_remap(p, s->u.expr_s.expr, rm, *io_rm_count);
            break;
        case X3D_STMT_BREAK:
        case X3D_STMT_CONTINUE:
        case X3D_STMT_DISCARD:
            break;
    }
    return ns;
}

static void append_cloned_block_stmts(GlslParser *p, X3dIrStmt *dst_blk, const X3dIrStmt *src_blk)
{
    if (!dst_blk || !src_blk || src_blk->kind != X3D_STMT_BLOCK) return;
    VarRemap rm[32];
    uint32_t rmc = 0u;
    for (uint32_t i = 0u; i < src_blk->u.block.count; ++i) {
        X3dIrStmt *cs = clone_stmt_remap(p, src_blk->u.block.stmts[i], rm, &rmc, 32u);
        if (cs) x3d_ir_block_push(p->m, dst_blk, cs);
    }
}

static bool parse_stmt_into(GlslParser *p, X3dIrStmt *blk);

static X3dIrStmt *parse_compound_block(GlslParser *p, bool push_new_scope)
{
    uint32_t bline = p->cur.line;
    if (!p_expect(p, TOK_LBRACE, "'{'")) return NULL;
    X3dIrStmt *blk = x3d_ir_stmt_new(p->m, X3D_STMT_BLOCK, bline);
    if (!blk) { p_oom(p); return NULL; }

    if (push_new_scope) scope_push(p);
    X3dIrStmt *saved_blk = p->cur_block;
    p->cur_block = blk;

    while (p->cur.kind != TOK_RBRACE && p->cur.kind != TOK_EOF && p->status == X3D_OK) {
        if (!parse_stmt_into(p, blk)) break;
    }

    p->cur_block = saved_blk;
    if (push_new_scope) scope_pop(p);
    if (p->status != X3D_OK) return NULL;
    if (!p_expect(p, TOK_RBRACE, "'}'")) return NULL;
    return blk;
}

static X3dIrStmt *parse_sub_stmt_as_block(GlslParser *p)
{
    if (p->cur.kind == TOK_LBRACE) {
        return parse_compound_block(p, true);
    }
    X3dIrStmt *blk = x3d_ir_stmt_new(p->m, X3D_STMT_BLOCK, p->cur.line);
    if (!blk) { p_oom(p); return NULL; }
    scope_push(p);
    X3dIrStmt *saved_blk = p->cur_block;
    p->cur_block = blk;
    bool ok = parse_stmt_into(p, blk);
    p->cur_block = saved_blk;
    scope_pop(p);
    return ok ? blk : NULL;
}

static bool parse_for_stmt(GlslParser *p, X3dIrStmt *parent_blk)
{
    uint32_t fline = p->cur.line;
    p_advance(p); /* consume 'for' */
    if (!p_expect(p, TOK_LPAREN, "'(' after 'for'")) return false;

    scope_push(p);
    X3dIrStmt *init_blk = x3d_ir_stmt_new(p->m, X3D_STMT_BLOCK, fline);
    if (!init_blk) { scope_pop(p); p_oom(p); return false; }

    X3dIrStmt *saved_blk = p->cur_block;
    p->cur_block = init_blk;

    if (!p_match(p, TOK_SEMI)) {
        if (can_start_local_decl(p)) {
            if (!parse_local_decl_into_block(p, init_blk, true)) {
                p->cur_block = saved_blk; scope_pop(p); return false;
            }
        } else {
            X3dIrStmt *top_as = NULL;
            X3dIrExpr *ie = parse_assign_expr(p, &top_as);
            if (!ie) { p->cur_block = saved_blk; scope_pop(p); return false; }
            if (top_as) {
                x3d_ir_block_push(p->m, init_blk, top_as);
            } else {
                X3dIrStmt *es = x3d_ir_stmt_new(p->m, X3D_STMT_EXPR, fline);
                if (es) { es->u.expr_s.expr = ie; x3d_ir_block_push(p->m, init_blk, es); }
            }
            while (p_match(p, TOK_COMMA)) {
                X3dIrStmt *sub_as = NULL;
                X3dIrExpr *se = parse_assign_expr(p, &sub_as);
                if (!se) { p->cur_block = saved_blk; scope_pop(p); return false; }
                if (sub_as) x3d_ir_block_push(p->m, init_blk, sub_as);
                else {
                    X3dIrStmt *es = x3d_ir_stmt_new(p->m, X3D_STMT_EXPR, fline);
                    if (es) { es->u.expr_s.expr = se; x3d_ir_block_push(p->m, init_blk, es); }
                }
            }
            if (!p_expect(p, TOK_SEMI, "';' after for-init")) {
                p->cur_block = saved_blk; scope_pop(p); return false;
            }
        }
    }

    p->cur_block = parent_blk;
    X3dIrExpr *cond = NULL;
    if (!p_match(p, TOK_SEMI)) {
        /* Note: GLSL allows 'bool c = expr' condition in for/while; handle standard boolean expr */
        cond = parse_expr(p);
        if (!cond || !p_expect(p, TOK_SEMI, "';' after for-condition")) {
            p->cur_block = saved_blk; scope_pop(p); return false;
        }
        if (cond->type != p->m->t_bool) {
            p_error(p, fline, "'for' condition must be scalar bool");
            p->cur_block = saved_blk; scope_pop(p); return false;
        }
    } else {
        cond = make_lit_bool(p->m, true, fline);
    }

    X3dIrStmt *step_blk = x3d_ir_stmt_new(p->m, X3D_STMT_BLOCK, fline);
    X3dIrExpr *step_expr = NULL;
    if (!p_match(p, TOK_RPAREN)) {
        p->cur_block = step_blk;
        for (;;) {
            X3dIrStmt *top_as = NULL;
            X3dIrExpr *se = parse_assign_expr(p, &top_as);
            if (!se) { p->cur_block = saved_blk; scope_pop(p); return false; }
            if (top_as) {
                x3d_ir_block_push(p->m, step_blk, top_as);
            } else if (step_blk->u.block.count > 0u || p->cur.kind == TOK_COMMA) {
                /* Wait: if no assignments at all and comma, keep X3D_BIN_SEQ unless step_blk gets assignments */
                step_expr = step_expr ? make_bin(p, X3D_BIN_SEQ, se->type, step_expr, se, fline) : se;
            } else {
                step_expr = se;
            }
            if (p_match(p, TOK_COMMA)) continue;
            break;
        }
        if (step_blk->u.block.count > 0u && step_expr && !expr_is_pure_cheap(step_expr)) {
            X3dIrStmt *es = x3d_ir_stmt_new(p->m, X3D_STMT_EXPR, fline);
            if (es) { es->u.expr_s.expr = step_expr; x3d_ir_block_push(p->m, step_blk, es); }
            step_expr = NULL;
        } else if (step_blk->u.block.count > 0u) {
            step_expr = NULL;
        }
        if (!p_expect(p, TOK_RPAREN, "')' after for-step")) {
            p->cur_block = saved_blk; scope_pop(p); return false;
        }
    }

    p->cur_block = saved_blk;
    if (p->loop_depth >= GLSL_MAX_LOOP_DEPTH) {
        p_error(p, fline, "loop nesting depth exceeded");
        scope_pop(p);
        return false;
    }
    bool lowered_step = (step_blk->u.block.count > 0u);
    p->loop_cont_steps[p->loop_depth] = lowered_step ? step_blk : NULL;
    p->loop_depth++;

    X3dIrStmt *body = parse_sub_stmt_as_block(p);
    p->loop_depth--;
    p->loop_cont_steps[p->loop_depth] = NULL;
    scope_pop(p);
    if (!body) return false;

    if (lowered_step) {
        append_cloned_block_stmts(p, body, step_blk);
    }

    X3dIrStmt *fs = x3d_ir_stmt_new(p->m, X3D_STMT_FOR, fline);
    if (!fs) { p_oom(p); return false; }
    fs->u.for_s.cond = cond;
    fs->u.for_s.step = step_expr;
    fs->u.for_s.body = body;

    if (init_blk->u.block.count == 0u) {
        fs->u.for_s.init = NULL;
        x3d_ir_block_push(p->m, parent_blk, fs);
    } else if (init_blk->u.block.count == 1u) {
        fs->u.for_s.init = init_blk->u.block.stmts[0];
        x3d_ir_block_push(p->m, parent_blk, fs);
    } else {
        /* Multiple init declarations/statements: wrap in outer block with last stmt in for_s.init */
        X3dIrStmt *wrap = x3d_ir_stmt_new(p->m, X3D_STMT_BLOCK, fline);
        if (!wrap) { p_oom(p); return false; }
        for (uint32_t i = 0u; i + 1u < init_blk->u.block.count; ++i) {
            x3d_ir_block_push(p->m, wrap, init_blk->u.block.stmts[i]);
        }
        fs->u.for_s.init = init_blk->u.block.stmts[init_blk->u.block.count - 1u];
        x3d_ir_block_push(p->m, wrap, fs);
        x3d_ir_block_push(p->m, parent_blk, wrap);
    }
    return true;
}

static bool stmt_is_branch_exit(const X3dIrStmt *s)
{
    if (!s) return false;
    return s->kind == X3D_STMT_BREAK || s->kind == X3D_STMT_CONTINUE ||
           s->kind == X3D_STMT_RETURN || s->kind == X3D_STMT_DISCARD;
}

static bool parse_switch_stmt(GlslParser *p, X3dIrStmt *parent_blk)
{
    uint32_t sline = p->cur.line;
    if (p->glsl_ver < 300) {
        p_error(p, sline, "'switch' statement requires GLSL ES 3.00");
        return false;
    }
    p_advance(p); /* consume 'switch' */
    if (!p_expect(p, TOK_LPAREN, "'(' after 'switch'")) return false;
    X3dIrExpr *sel = parse_expr(p);
    if (!sel || !p_expect(p, TOK_RPAREN, "')' after switch selector")) return false;
    if (sel->type != p->m->t_i32 && sel->type != p->m->t_u32) {
        p_error(p, sline, "'switch' selector must be scalar int or uint");
        return false;
    }
    if (!p_expect(p, TOK_LBRACE, "'{' starting switch body")) return false;

    uint32_t ccap = 8u;
    X3dIrSwitchCase *cases = (X3dIrSwitchCase *)x3d_arena_alloc(
        p->m->arena, (size_t)ccap * sizeof(X3dIrSwitchCase), _Alignof(X3dIrSwitchCase));
    if (!cases) { p_oom(p); return false; }
    uint32_t ccount = 0u;
    bool seen_default = false;

    scope_push(p);
    p->switch_depth++;

    while (p->cur.kind != TOK_RBRACE && p->cur.kind != TOK_EOF && p->status == X3D_OK) {
        if (!tok_eq(&p->cur, "case") && !tok_eq(&p->cur, "default")) {
            p_error(p, p->cur.line, "expected 'case' or 'default' label inside 'switch'");
            break;
        }

        /* Collect one or more stacked labels (e.g. case 1: case 2: ...) sharing the following body */
        uint32_t group_start = ccount;
        while (tok_eq(&p->cur, "case") || tok_eq(&p->cur, "default")) {
            uint32_t lline = p->cur.line;
            bool is_def = tok_eq(&p->cur, "default");
            p_advance(p);
            int32_t cval = 0;
            if (is_def) {
                if (seen_default) {
                    p_error(p, lline, "multiple 'default' labels in 'switch'");
                    break;
                }
                seen_default = true;
            } else {
                X3dIrExpr *ce = parse_cond_expr(p);
                if (!ce || !eval_const_int32(p, ce, &cval)) {
                    p_error(p, lline, "'case' label requires an integer constant expression");
                    break;
                }
                for (uint32_t k = 0u; k < ccount; ++k) {
                    if (!cases[k].is_default && cases[k].value == cval) {
                        p_error(p, lline, "duplicate 'case %d' label in 'switch'", (int)cval);
                        break;
                    }
                }
            }
            if (p->status != X3D_OK || !p_expect(p, TOK_COLON, "':' after case/default label")) break;

            if (ccount >= ccap) {
                uint32_t ncap = ccap * 2u;
                X3dIrSwitchCase *nc = (X3dIrSwitchCase *)x3d_arena_alloc(
                    p->m->arena, (size_t)ncap * sizeof(X3dIrSwitchCase), _Alignof(X3dIrSwitchCase));
                if (!nc) { p_oom(p); break; }
                memcpy(nc, cases, (size_t)ccount * sizeof(X3dIrSwitchCase));
                cases = nc;
                ccap = ncap;
            }
            cases[ccount].is_default = is_def;
            cases[ccount].value = cval;
            cases[ccount].body = NULL;
            ccount++;
        }
        if (p->status != X3D_OK) break;

        X3dIrStmt *cbody = x3d_ir_stmt_new(p->m, X3D_STMT_BLOCK, p->cur.line);
        if (!cbody) { p_oom(p); break; }
        X3dIrStmt *saved_blk = p->cur_block;
        p->cur_block = cbody;

        while (p->cur.kind != TOK_RBRACE && p->cur.kind != TOK_EOF &&
               !tok_eq(&p->cur, "case") && !tok_eq(&p->cur, "default") && p->status == X3D_OK) {
            if (!parse_stmt_into(p, cbody)) break;
        }
        p->cur_block = saved_blk;
        if (p->status != X3D_OK) break;

        /* Ensure trailing break if case body doesn't already terminate with break/return/continue/discard */
        if (cbody->u.block.count == 0u ||
            !stmt_is_branch_exit(cbody->u.block.stmts[cbody->u.block.count - 1u])) {
            X3dIrStmt * brk = x3d_ir_stmt_new(p->m, X3D_STMT_BREAK, p->cur.line);
            if (brk) x3d_ir_block_push(p->m, cbody, brk);
        }

        cases[group_start].body = cbody;
        for (uint32_t g = group_start + 1u; g < ccount; ++g) {
            X3dIrStmt *dup = x3d_ir_stmt_new(p->m, X3D_STMT_BLOCK, cbody->line);
            if (!dup) { p_oom(p); break; }
            append_cloned_block_stmts(p, dup, cbody);
            cases[g].body = dup;
        }
    }

    p->switch_depth--;
    scope_pop(p);
    if (p->status != X3D_OK) return false;
    if (!p_expect(p, TOK_RBRACE, "'}' closing switch")) return false;

    X3dIrStmt *sw = x3d_ir_stmt_new(p->m, X3D_STMT_SWITCH, sline);
    if (!sw) { p_oom(p); return false; }
    sw->u.switch_s.selector = sel;
    sw->u.switch_s.cases = cases;
    sw->u.switch_s.case_count = ccount;
    x3d_ir_block_push(p->m, parent_blk, sw);
    return true;
}

static bool parse_stmt_into(GlslParser *p, X3dIrStmt *blk)
{
    if (p->status != X3D_OK) return false;
    uint32_t line = p->cur.line;

    if (p_match(p, TOK_SEMI)) {
        return true;
    }
    if (p->cur.kind == TOK_LBRACE) {
        X3dIrStmt *sub = parse_compound_block(p, true);
        if (!sub) return false;
        x3d_ir_block_push(p->m, blk, sub);
        return true;
    }
    if (tok_eq(&p->cur, "precision")) {
        return parse_precision_stmt(p);
    }
    if (tok_eq(&p->cur, "if")) {
        p_advance(p);
        if (!p_expect(p, TOK_LPAREN, "'(' after 'if'")) return false;
        X3dIrExpr *cond = parse_expr(p);
        if (!cond || !p_expect(p, TOK_RPAREN, "')' after 'if' condition")) return false;
        if (cond->type != p->m->t_bool) {
            p_error(p, line, "'if' condition must be scalar bool");
            return false;
        }
        X3dIrStmt *then_s = parse_sub_stmt_as_block(p);
        if (!then_s) return false;
        X3dIrStmt *else_s = NULL;
        if (tok_eq(&p->cur, "else")) {
            p_advance(p);
            else_s = parse_sub_stmt_as_block(p);
            if (!else_s) return false;
        }
        X3dIrStmt *ifs = x3d_ir_stmt_new(p->m, X3D_STMT_IF, line);
        if (!ifs) { p_oom(p); return false; }
        ifs->u.if_s.cond = cond;
        ifs->u.if_s.then_s = then_s;
        ifs->u.if_s.else_s = else_s;
        x3d_ir_block_push(p->m, blk, ifs);
        return true;
    }
    if (tok_eq(&p->cur, "while")) {
        p_advance(p);
        if (!p_expect(p, TOK_LPAREN, "'(' after 'while'")) return false;
        X3dIrStmt *cond_pre = x3d_ir_stmt_new(p->m, X3D_STMT_BLOCK, line);
        if (!cond_pre) { p_oom(p); return false; }
        X3dIrStmt *saved_blk = p->cur_block;
        p->cur_block = cond_pre;
        X3dIrExpr *cond = parse_expr(p);
        p->cur_block = saved_blk;
        if (!cond || !p_expect(p, TOK_RPAREN, "')' after 'while' condition")) return false;
        if (cond->type != p->m->t_bool) {
            p_error(p, line, "'while' condition must be scalar bool");
            return false;
        }
        if (p->loop_depth >= GLSL_MAX_LOOP_DEPTH) { p_error(p, line, "loop nesting depth exceeded"); return false; }
        p->loop_cont_steps[p->loop_depth++] = NULL;
        X3dIrStmt *body = parse_sub_stmt_as_block(p);
        p->loop_depth--;
        if (!body) return false;

        if (cond_pre->u.block.count > 0u) {
            /* Lower while-with-side-effects-in-cond to while(true) { pre; if (!cond) break; body; } */
            X3dIrExpr *nc = x3d_ir_expr_new(p->m, X3D_EXPR_UNARY, p->m->t_bool, line);
            if (!nc) { p_oom(p); return false; }
            nc->u.unary.op = X3D_UNARY_NOT;
            nc->u.unary.arg = cond;
            X3dIrStmt *bblk = x3d_ir_stmt_new(p->m, X3D_STMT_BLOCK, line);
            X3dIrStmt *bs = x3d_ir_stmt_new(p->m, X3D_STMT_BREAK, line);
            X3dIrStmt *ifs = x3d_ir_stmt_new(p->m, X3D_STMT_IF, line);
            if (!bblk || !bs || !ifs) { p_oom(p); return false; }
            x3d_ir_block_push(p->m, bblk, bs);
            ifs->u.if_s.cond = nc;
            ifs->u.if_s.then_s = bblk;
            x3d_ir_block_push(p->m, cond_pre, ifs);
            for (uint32_t i = 0u; i < body->u.block.count; ++i) {
                x3d_ir_block_push(p->m, cond_pre, body->u.block.stmts[i]);
            }
            body = cond_pre;
            cond = make_lit_bool(p->m, true, line);
        }

        X3dIrStmt *ws = x3d_ir_stmt_new(p->m, X3D_STMT_WHILE, line);
        if (!ws) { p_oom(p); return false; }
        ws->u.loop_s.cond = cond;
        ws->u.loop_s.body = body;
        x3d_ir_block_push(p->m, blk, ws);
        return true;
    }
    if (tok_eq(&p->cur, "do")) {
        p_advance(p);
        if (p->loop_depth >= GLSL_MAX_LOOP_DEPTH) { p_error(p, line, "loop nesting depth exceeded"); return false; }
        p->loop_cont_steps[p->loop_depth++] = NULL;
        X3dIrStmt *body = parse_sub_stmt_as_block(p);
        p->loop_depth--;
        if (!body) return false;
        if (!tok_eq(&p->cur, "while")) {
            p_error(p, p->cur.line, "expected 'while' after 'do' body");
            return false;
        }
        p_advance(p);
        if (!p_expect(p, TOK_LPAREN, "'(' after 'do ... while'")) return false;
        X3dIrStmt *saved_blk = p->cur_block;
        p->cur_block = body;
        X3dIrExpr *cond = parse_expr(p);
        p->cur_block = saved_blk;
        if (!cond || !p_expect(p, TOK_RPAREN, "')'") || !p_expect(p, TOK_SEMI, "';'")) return false;
        if (cond->type != p->m->t_bool) {
            p_error(p, line, "'do-while' condition must be scalar bool");
            return false;
        }
        X3dIrStmt *dws = x3d_ir_stmt_new(p->m, X3D_STMT_DO_WHILE, line);
        if (!dws) { p_oom(p); return false; }
        dws->u.loop_s.cond = cond;
        dws->u.loop_s.body = body;
        x3d_ir_block_push(p->m, blk, dws);
        return true;
    }
    if (tok_eq(&p->cur, "for")) {
        return parse_for_stmt(p, blk);
    }
    if (tok_eq(&p->cur, "switch")) {
        return parse_switch_stmt(p, blk);
    }
    if (tok_eq(&p->cur, "break")) {
        p_advance(p);
        if (p->loop_depth == 0u && p->switch_depth == 0u) {
            p_error(p, line, "'break' is only allowed inside a loop or switch statement");
            return false;
        }
        if (!p_expect(p, TOK_SEMI, "';' after 'break'")) return false;
        X3dIrStmt *s = x3d_ir_stmt_new(p->m, X3D_STMT_BREAK, line);
        if (!s) { p_oom(p); return false; }
        x3d_ir_block_push(p->m, blk, s);
        return true;
    }
    if (tok_eq(&p->cur, "continue")) {
        p_advance(p);
        if (p->loop_depth == 0u) {
            p_error(p, line, "'continue' is only allowed inside a loop");
            return false;
        }
        if (!p_expect(p, TOK_SEMI, "';' after 'continue'")) return false;
        X3dIrStmt *step_pre = p->loop_cont_steps[p->loop_depth - 1u];
        if (step_pre) {
            append_cloned_block_stmts(p, blk, step_pre);
        }
        X3dIrStmt *s = x3d_ir_stmt_new(p->m, X3D_STMT_CONTINUE, line);
        if (!s) { p_oom(p); return false; }
        x3d_ir_block_push(p->m, blk, s);
        return true;
    }
    if (tok_eq(&p->cur, "discard")) {
        p_advance(p);
        if (p->opts->stage != X3D_STAGE_FRAGMENT) {
            p_error(p, line, "'discard' is only allowed in fragment shaders");
            return false;
        }
        if (!p_expect(p, TOK_SEMI, "';' after 'discard'")) return false;
        X3dIrStmt *s = x3d_ir_stmt_new(p->m, X3D_STMT_DISCARD, line);
        if (!s) { p_oom(p); return false; }
        x3d_ir_block_push(p->m, blk, s);
        return true;
    }
    if (tok_eq(&p->cur, "return")) {
        p_advance(p);
        X3dIrExpr *rv = NULL;
        if (!p_match(p, TOK_SEMI)) {
            if (p->cur_ret_type == p->m->t_void) {
                p_error(p, line, "'void' function cannot return a value");
                return false;
            }
            rv = parse_expr(p);
            if (!rv || !p_expect(p, TOK_SEMI, "';' after return expression")) return false;
            if (!x3d_ir_type_equals(p->m, rv->type, p->cur_ret_type)) {
                p_error(p, line, "return value type does not match function return type");
                return false;
            }
        } else if (p->cur_ret_type != p->m->t_void) {
            p_error(p, line, "non-void function must return a value");
            return false;
        }
        X3dIrStmt *s = x3d_ir_stmt_new(p->m, X3D_STMT_RETURN, line);
        if (!s) { p_oom(p); return false; }
        s->u.ret.value = rv;
        x3d_ir_block_push(p->m, blk, s);
        return true;
    }

    /* Local variable or struct declaration */
    if (can_start_local_decl(p)) {
        return parse_local_decl_into_block(p, blk, true);
    }

    /* Assignment statement or general expression statement */
    X3dIrStmt *top_as = NULL;
    X3dIrExpr *e = parse_assign_expr(p, &top_as);
    if (!e) return false;
    if (top_as && p->cur.kind != TOK_COMMA) {
        if (!p_expect(p, TOK_SEMI, "';' after assignment")) return false;
        x3d_ir_block_push(p->m, blk, top_as);
        return true;
    }
    if (top_as) {
        x3d_ir_block_push(p->m, blk, top_as);
    }
    while (p_match(p, TOK_COMMA)) {
        X3dIrStmt *sub_as = NULL;
        X3dIrExpr *rhs = parse_assign_expr(p, &sub_as);
        if (!rhs) return false;
        if (sub_as) {
            if (!expr_is_pure_cheap(e)) {
                X3dIrStmt *es = x3d_ir_stmt_new(p->m, X3D_STMT_EXPR, line);
                if (es) { es->u.expr_s.expr = e; x3d_ir_block_push(p->m, blk, es); }
            }
            x3d_ir_block_push(p->m, blk, sub_as);
            e = rhs;
        } else {
            e = expr_is_pure_cheap(e) ? rhs : make_bin(p, X3D_BIN_SEQ, rhs->type, e, rhs, line);
        }
    }
    if (!p_expect(p, TOK_SEMI, "';' after expression")) return false;
    if (!top_as || !expr_is_pure_cheap(e)) {
        X3dIrStmt *es = x3d_ir_stmt_new(p->m, X3D_STMT_EXPR, line);
        if (!es) { p_oom(p); return false; }
        es->u.expr_s.expr = e;
        x3d_ir_block_push(p->m, blk, es);
    }
    return true;
}

/* ==========================================================================
 * 11. Top-Level UBOs, Functions, Globals & Entry Driver
 * ========================================================================== */

static bool parse_ubo_interface_block(GlslParser *p, const GlslQuals *bq, GlslToken bname)
{
    if (p->glsl_ver < 300) {
        p_error(p, bname.line, "uniform interface blocks (UBOs) require GLSL ES 3.00");
        return false;
    }
    if (!p_expect(p, TOK_LBRACE, "'{' in uniform block")) return false;

    bool block_row_major = bq->is_row_major ? true : (bq->is_col_major ? false : p->default_ubo_row_major);

    uint32_t fcap = 8u;
    X3dIrField *fields = (X3dIrField *)x3d_arena_alloc(
        p->m->arena, (size_t)fcap * sizeof(X3dIrField), _Alignof(X3dIrField));
    if (!fields) { p_oom(p); return false; }
    uint32_t fcount = 0u;

    while (!p_match(p, TOK_RBRACE)) {
        if (p->cur.kind == TOK_EOF || p->status != X3D_OK) {
            p_error(p, bname.line, "unterminated uniform block '%.*s'", (int)bname.len, bname.text);
            return false;
        }
        GlslQuals mq;
        if (!parse_qualifiers(p, &mq)) return false;
        if (mq.is_attribute || mq.is_varying || mq.is_in || mq.is_out || mq.is_const) {
            p_error(p, p->cur.line, "invalid qualifier on uniform block member");
            return false;
        }
        X3dTypeId base_mt = parse_type_specifier(p, false);
        if (base_mt == X3D_INVALID_ID) return false;
        if (base_mt == p->m->t_void || ty_has_opaque(p, base_mt)) {
            p_error(p, p->cur.line, "uniform block member cannot have 'void' or sampler type");
            return false;
        }

        bool mem_rm = mq.is_row_major ? true : (mq.is_col_major ? false : block_row_major);
        for (;;) {
            GlslToken mtok = p->cur;
            if (!p_expect(p, TOK_IDENT, "uniform block member name")) return false;
            X3dTypeId mt = parse_opt_array_suffix(p, base_mt);
            if (mt == X3D_INVALID_ID) return false;

            for (uint32_t k = 0u; k < fcount; ++k) {
                if (str_eq_n(mtok.text, mtok.len, fields[k].name)) {
                    p_error(p, mtok.line, "duplicate member '%.*s' in uniform block '%.*s'",
                            (int)mtok.len, mtok.text, (int)bname.len, bname.text);
                    return false;
                }
            }
            if (fcount >= fcap) {
                uint32_t ncap = fcap * 2u;
                X3dIrField *nf = (X3dIrField *)x3d_arena_alloc(
                    p->m->arena, (size_t)ncap * sizeof(X3dIrField), _Alignof(X3dIrField));
                if (!nf) { p_oom(p); return false; }
                memcpy(nf, fields, (size_t)fcount * sizeof(X3dIrField));
                fields = nf;
                fcap = ncap;
            }
            X3dIrField *f = &fields[fcount++];
            memset(f, 0, sizeof(*f));
            f->name = x3d_arena_strndup(p->m->arena, mtok.text, mtok.len);
            f->type = mt;
            f->location = -1;
            f->builtin = X3D_BUILTIN_NONE;
            f->interp = X3D_INTERP_SMOOTH;
            f->is_row_major = mem_rm;

            if (p_match(p, TOK_COMMA)) continue;
            break;
        }
        if (!p_expect(p, TOK_SEMI, "';' after uniform block member")) return false;
    }

    if (fcount == 0u) {
        p_error(p, bname.line, "uniform block '%.*s' cannot be empty", (int)bname.len, bname.text);
        return false;
    }

    X3dIrType blk_st;
    memset(&blk_st, 0, sizeof(blk_st));
    blk_st.kind = X3D_TYPE_STRUCT;
    blk_st.struct_name = x3d_arena_strndup(p->m->arena, bname.text, bname.len);
    blk_st.field_count = fcount;
    blk_st.fields = fields;
    X3dTypeId blk_tid = x3d_ir_add_type(p->m, &blk_st);
    if (blk_tid == X3D_INVALID_ID) { p_oom(p); return false; }

    bool has_inst = false;
    GlslToken inst_tok;
    memset(&inst_tok, 0, sizeof(inst_tok));
    X3dTypeId var_tid = blk_tid;

    if (p->cur.kind == TOK_IDENT) {
        has_inst = true;
        inst_tok = p->cur;
        p_advance(p);
        var_tid = parse_opt_array_suffix(p, blk_tid);
        if (var_tid == X3D_INVALID_ID) return false;
    }
    if (!p_expect(p, TOK_SEMI, "';' after uniform block declaration")) return false;

    uint32_t bind_idx = bq->has_binding ? bq->binding : p->next_ubo_binding;
    if (bind_idx >= p->next_ubo_binding) p->next_ubo_binding = bind_idx + 1u;

    char synth_name[160];
    const char *ir_vname = NULL;
    if (has_inst) {
        if (sym_find_cur_scope(p, inst_tok.text, inst_tok.len)) {
            p_error(p, inst_tok.line, "redeclaration of '%.*s'", (int)inst_tok.len, inst_tok.text);
            return false;
        }
        ir_vname = x3d_arena_strndup(p->m->arena, inst_tok.text, inst_tok.len);
    } else {
        snprintf(synth_name, sizeof(synth_name), "_x3d_ubo_%.*s", (int)bname.len, bname.text);
        ir_vname = synth_name;
    }

    X3dIrVar uv;
    memset(&uv, 0, sizeof(uv));
    uv.name = ir_vname;
    uv.type = var_tid;
    uv.storage = X3D_STORAGE_UNIFORM;
    uv.precision = X3D_PRECISION_HIGHP;
    uv.location = -1;
    uv.group = bq->has_set ? bq->set_group : 0u;
    uv.binding = bind_idx;
    uv.texture_slot = -1;
    uv.sampler_slot = -1;
    uv.read_only = true;
    X3dVarId uvid = x3d_ir_add_var(p->m, &uv, true);
    if (uvid == X3D_INVALID_ID) { p_oom(p); return false; }

    if (has_inst) {
        GlslSym *sym = sym_push(p, inst_tok.text, inst_tok.len, SYM_VAR);
        if (!sym) return false;
        sym->var_id = uvid;
        sym->type_id = var_tid;
    } else {
        /* Unnamed UBO: expose every block member directly in global scope */
        const X3dIrType *ut = ty_ptr(p, blk_tid);
        for (uint32_t i = 0u; i < ut->field_count; ++i) {
            const char *fn = ut->fields[i].name;
            size_t fn_len = strlen(fn);
            if (sym_find_cur_scope(p, fn, fn_len)) {
                p_error(p, bname.line, "unnamed uniform block member '%s' conflicts with existing declaration", fn);
                return false;
            }
            GlslSym *sym = sym_push(p, fn, fn_len, SYM_UBO_FIELD);
            if (!sym) return false;
            sym->var_id = uvid;
            sym->ubo_field_idx = i;
            sym->type_id = ut->fields[i].type;
        }
    }
    return true;
}

static bool parse_func_decl_or_def(GlslParser *p, const GlslQuals *rq, X3dTypeId ret_type, GlslToken fname)
{
    if (rq->is_uniform || rq->is_attribute || rq->is_varying || rq->is_in ||
        rq->is_out || rq->is_inout || rq->has_layout || rq->is_const) {
        p_error(p, fname.line, "storage/layout/const qualifiers are not allowed on function return type");
        return false;
    }
    if (ty_has_opaque(p, ret_type)) {
        p_error(p, fname.line, "function cannot return opaque sampler type");
        return false;
    }
    if (p->glsl_ver < 300 && ty_kind(p, ret_type) == X3D_TYPE_ARRAY) {
        p_error(p, fname.line, "array return types require GLSL ES 3.00");
        return false;
    }

    if (!p_expect(p, TOK_LPAREN, "'(' in function declaration")) return false;

    uint32_t pcap = 8u;
    X3dTypeId   *ptypes = (X3dTypeId *)x3d_arena_alloc(p->m->arena, pcap * sizeof(X3dTypeId), _Alignof(X3dTypeId));
    X3dParamDir *pdirs  = (X3dParamDir *)x3d_arena_alloc(p->m->arena, pcap * sizeof(X3dParamDir), _Alignof(X3dParamDir));
    bool        *pconst = (bool *)x3d_arena_alloc(p->m->arena, pcap * sizeof(bool), _Alignof(bool));
    const char **pnames = (const char **)x3d_arena_alloc(p->m->arena, pcap * sizeof(const char *), _Alignof(const char *));
    if (!ptypes || !pdirs || !pconst || !pnames) { p_oom(p); return false; }
    uint32_t pcount = 0u;

    if (!p_match(p, TOK_RPAREN)) {
        /* Check for explicit '(void)' */
        GlslLexSnap snap = p_save_snap(p);
        if (tok_eq(&p->cur, "void")) {
            p_advance(p);
            if (p_match(p, TOK_RPAREN)) {
                goto params_done;
            }
            p_restore_snap(p, &snap);
        }

        for (;;) {
            uint32_t pline = p->cur.line;
            GlslQuals pq;
            if (!parse_qualifiers(p, &pq)) return false;
            if (pq.is_uniform || pq.is_attribute || pq.is_varying || pq.has_layout || pq.has_interp) {
                p_error(p, pline, "invalid qualifier on function parameter");
                return false;
            }
            if (pq.is_const && (pq.is_out || pq.is_inout)) {
                p_error(p, pline, "'const' cannot be combined with 'out' or 'inout' parameter");
                return false;
            }
            X3dParamDir dir = pq.is_inout ? X3D_PARAM_INOUT : (pq.is_out ? X3D_PARAM_OUT : X3D_PARAM_IN);

            X3dTypeId pt = parse_type_specifier(p, false);
            if (pt == X3D_INVALID_ID) return false;
            if (pt == p->m->t_void) {
                p_error(p, pline, "'void' parameter must stand alone as '(void)'");
                return false;
            }

            const char *pname = NULL;
            if (p->cur.kind == TOK_IDENT) {
                GlslToken ptok = p->cur;
                p_advance(p);
                pname = x3d_arena_strndup(p->m->arena, ptok.text, ptok.len);
                if (!pname) { p_oom(p); return false; }
            }
            pt = parse_opt_array_suffix(p, pt);
            if (pt == X3D_INVALID_ID) return false;

            if (ty_has_opaque(p, pt) && dir != X3D_PARAM_IN) {
                p_error(p, pline, "sampler parameters cannot be 'out' or 'inout'");
                return false;
            }

            if (pcount >= pcap) {
                uint32_t ncap = pcap * 2u;
                X3dTypeId   *nt = (X3dTypeId *)x3d_arena_alloc(p->m->arena, ncap * sizeof(X3dTypeId), _Alignof(X3dTypeId));
                X3dParamDir *nd = (X3dParamDir *)x3d_arena_alloc(p->m->arena, ncap * sizeof(X3dParamDir), _Alignof(X3dParamDir));
                bool        *nc = (bool *)x3d_arena_alloc(p->m->arena, ncap * sizeof(bool), _Alignof(bool));
                const char **nn = (const char **)x3d_arena_alloc(p->m->arena, ncap * sizeof(const char *), _Alignof(const char *));
                if (!nt || !nd || !nc || !nn) { p_oom(p); return false; }
                memcpy(nt, ptypes, pcount * sizeof(X3dTypeId));
                memcpy(nd, pdirs,  pcount * sizeof(X3dParamDir));
                memcpy(nc, pconst, pcount * sizeof(bool));
                memcpy(nn, pnames, pcount * sizeof(const char *));
                ptypes = nt; pdirs = nd; pconst = nc; pnames = nn; pcap = ncap;
            }
            ptypes[pcount] = pt;
            pdirs[pcount]  = dir;
            pconst[pcount] = pq.is_const;
            pnames[pcount] = pname;
            pcount++;

            if (p_match(p, TOK_COMMA)) continue;
            break;
        }
        if (!p_expect(p, TOK_RPAREN, "')' closing parameter list")) return false;
    }

params_done:;
    bool is_def = (p->cur.kind == TOK_LBRACE);
    if (!is_def && !p_expect(p, TOK_SEMI, "';' or '{' after function signature")) {
        return false;
    }

    const char *ep_name = (p->opts->entry_point && p->opts->entry_point[0]) ? p->opts->entry_point : "main";
    bool is_ep = str_eq_n(fname.text, fname.len, ep_name);
    if (is_ep && (ret_type != p->m->t_void || pcount != 0u)) {
        p_error(p, fname.line, "shader entry function '%s' must have signature 'void %s(void)'", ep_name, ep_name);
        return false;
    }

    /* Find matching overload in p->fns */
    GlslFnSym *fs = NULL;
    for (uint32_t i = 0u; i < p->fn_count; ++i) {
        GlslFnSym *cand = &p->fns[i];
        if (!str_eq_n(fname.text, fname.len, cand->name) || cand->param_count != pcount) continue;
        bool same_params = true;
        for (uint32_t k = 0u; k < pcount; ++k) {
            if (!x3d_ir_type_equals(p->m, cand->param_types[k], ptypes[k])) {
                same_params = false;
                break;
            }
        }
        if (same_params) {
            fs = cand;
            break;
        }
    }

    if (fs) {
        if (!x3d_ir_type_equals(p->m, fs->return_type, ret_type)) {
            p_error(p, fname.line, "conflicting return type for function '%.*s'", (int)fname.len, fname.text);
            return false;
        }
        for (uint32_t k = 0u; k < pcount; ++k) {
            if (fs->param_dirs[k] != pdirs[k]) {
                p_error(p, fname.line, "conflicting parameter qualifier for parameter %u of '%.*s'",
                        k, (int)fname.len, fname.text);
                return false;
            }
        }
        if (is_def && fs->has_body) {
            p_error(p, fname.line, "redefinition of function '%.*s'", (int)fname.len, fname.text);
            return false;
        }
        if (is_def) {
            fs->param_names = pnames;
            fs->param_const = pconst;
        }
    } else {
        if (p->fn_count >= p->fn_cap) {
            uint32_t ncap = p->fn_cap ? p->fn_cap * 2u : 16u;
            GlslFnSym *nf = (GlslFnSym *)x3d_arena_alloc(
                p->m->arena, (size_t)ncap * sizeof(GlslFnSym), _Alignof(GlslFnSym));
            if (!nf) { p_oom(p); return false; }
            if (p->fn_count && p->fns) {
                memcpy(nf, p->fns, (size_t)p->fn_count * sizeof(GlslFnSym));
            }
            p->fns = nf;
            p->fn_cap = ncap;
        }
        fs = &p->fns[p->fn_count++];
        memset(fs, 0, sizeof(*fs));
        fs->name = x3d_arena_strndup(p->m->arena, fname.text, fname.len);
        fs->return_type = ret_type;
        fs->param_count = pcount;
        fs->param_types = ptypes;
        fs->param_dirs = pdirs;
        fs->param_const = pconst;
        fs->param_names = pnames;
        fs->ir_func_id = X3D_INVALID_ID;
        fs->has_body = false;
        fs->decl_line = fname.line;
    }

    if (!is_def) {
        return true;
    }

    p->cur_fn_local_name_count = 0u;
    X3dFuncId fid = ensure_ir_func_for_sym(p, fs);
    if (fid == X3D_INVALID_ID) return false;
    fs->has_body = true;
    if (is_ep) {
        p->m->entry_func = fid;
    }

    /* Refresh IR parameter names & const flags from definition and bind into parameter scope */
    scope_push(p);
    for (uint32_t i = 0u; i < pcount; ++i) {
        X3dVarId pvid = p->m->funcs[fid].params[i].var_id;
        const char *raw_pn = pnames[i] ? pnames[i] : "_param";
        p->m->vars[pvid].name = make_unique_local_name(p, raw_pn);
        p->m->vars[pvid].is_const = pconst[i];
        p->m->vars[pvid].read_only = pconst[i];

        if (pnames[i]) {
            size_t pnl = strlen(pnames[i]);
            if (sym_find_cur_scope(p, pnames[i], pnl)) {
                p_error(p, fname.line, "duplicate parameter name '%s' in '%s'", pnames[i], fs->name);
                scope_pop(p);
                return false;
            }
            GlslSym *psym = sym_push(p, pnames[i], pnl, SYM_VAR);
            if (!psym) { scope_pop(p); return false; }
            psym->var_id = pvid;
            psym->type_id = ptypes[i];
        }
    }

    p->cur_func = fid;
    p->cur_ret_type = ret_type;
    X3dIrStmt *body = parse_compound_block(p, false);
    p->cur_func = X3D_INVALID_ID;
    p->cur_ret_type = p->m->t_void;
    scope_pop(p);
    if (!body) return false;

    if (is_ep && p->dyn_global_init_count > 0u) {
        X3dIrStmt *merged = x3d_ir_stmt_new(p->m, X3D_STMT_BLOCK, fname.line);
        if (!merged) { p_oom(p); return false; }
        for (uint32_t i = 0u; i < p->dyn_global_init_count; ++i) {
            X3dIrStmt *as = x3d_ir_stmt_new(p->m, X3D_STMT_ASSIGN, p->dyn_global_inits[i].line);
            if (!as) { p_oom(p); return false; }
            as->u.assign.op = X3D_ASSIGN_EQ;
            as->u.assign.lhs = make_var_expr(p, p->dyn_global_inits[i].var_id, p->dyn_global_inits[i].line);
            as->u.assign.rhs = p->dyn_global_inits[i].init_expr;
            x3d_ir_block_push(p->m, merged, as);
        }
        for (uint32_t i = 0u; i < body->u.block.count; ++i) {
            x3d_ir_block_push(p->m, merged, body->u.block.stmts[i]);
        }
        body = merged;
    }

    p->m->funcs[fid].body = body;
    return true;
}

static bool parse_external_decl(GlslParser *p)
{
    if (p_match(p, TOK_SEMI)) return true;
    if (tok_eq(&p->cur, "precision")) return parse_precision_stmt(p);

    /* Standalone 'invariant <ident> [, <ident>];' */
    if (tok_eq(&p->cur, "invariant")) {
        GlslLexSnap snap = p_save_snap(p);
        p_advance(p);
        if (p->cur.kind == TOK_IDENT && !is_qualifier_tok(&p->cur) &&
            lookup_any_type(p, p->cur.text, p->cur.len) == X3D_INVALID_ID &&
            !tok_eq(&p->cur, "struct")) {
            for (;;) {
                GlslToken id = p->cur;
                if (!p_expect(p, TOK_IDENT, "variable name after 'invariant'")) return false;
                const GlslSym *sym = sym_find(p, id.text, id.len);
                X3dVarId vid = (sym && sym->kind == SYM_VAR) ? sym->var_id
                             : resolve_stage_builtin_var(p, id.text, id.len, id.line);
                if (vid == X3D_INVALID_ID) {
                    if (p->status == X3D_OK) {
                        p_error(p, id.line, "undeclared variable '%.*s' in 'invariant' declaration",
                                (int)id.len, id.text);
                    }
                    return false;
                }
                p->m->vars[vid].invariant = true;
                if (p_match(p, TOK_COMMA)) continue;
                break;
            }
            return p_expect(p, TOK_SEMI, "';' after invariant declaration");
        }
        p_restore_snap(p, &snap);
    }

    uint32_t dline = p->cur.line;
    GlslQuals q;
    if (!parse_qualifiers(p, &q)) return false;

    /* Standalone default layout qualifier: e.g. 'layout(std140, row_major) uniform;' */
    if (p_match(p, TOK_SEMI)) {
        if (q.is_uniform && q.has_layout) {
            if (q.is_row_major) p->default_ubo_row_major = true;
            if (q.is_col_major) p->default_ubo_row_major = false;
            return true;
        }
        p_error(p, dline, "empty declaration with qualifiers");
        return false;
    }

    /* Uniform Interface Block (UBO): '[layout(...)] uniform BlockName { ... } [inst];' */
    if (q.is_uniform && !q.is_const && !q.is_in && !q.is_out && !q.is_attribute && !q.is_varying &&
        p->cur.kind == TOK_IDENT && !tok_eq(&p->cur, "struct") &&
        resolve_builtin_type(p, p->cur.text, p->cur.len) == X3D_INVALID_ID) {
        GlslLexSnap snap = p_save_snap(p);
        GlslToken bname = p->cur;
        p_advance(p);
        if (p->cur.kind == TOK_LBRACE) {
            return parse_ubo_interface_block(p, &q, bname);
        }
        p_restore_snap(p, &snap);
    }

    X3dTypeId base_t = parse_type_specifier(p, true);
    if (base_t == X3D_INVALID_ID) return false;

    /* Standalone struct declaration: 'struct Foo { ... };' */
    if (p_match(p, TOK_SEMI)) {
        return true;
    }

    GlslToken first_id = p->cur;
    if (!p_expect(p, TOK_IDENT, "identifier in declaration")) return false;

    /* Function prototype or function definition */
    if (p->cur.kind == TOK_LPAREN) {
        return parse_func_decl_or_def(p, &q, base_t, first_id);
    }

    /* Global variable declaration(s) */
    if (q.is_inout) {
        p_error(p, dline, "'inout' is not allowed at global scope");
        return false;
    }
    int sc_flags = (q.is_attribute ? 1 : 0) + (q.is_varying ? 1 : 0) +
                   (q.is_uniform ? 1 : 0) + (q.is_in ? 1 : 0) + (q.is_out ? 1 : 0);
    if (sc_flags > 1 || (q.is_const && sc_flags > 0)) {
        p_error(p, dline, "conflicting storage qualifiers on global variable");
        return false;
    }
    if ((q.is_in || q.is_out) && p->glsl_ver < 300) {
        p_error(p, dline, "global 'in'/'out' qualifiers require GLSL ES 3.00");
        return false;
    }
    if (q.is_attribute && p->opts->stage != X3D_STAGE_VERTEX) {
        p_error(p, dline, "'attribute' is only allowed in vertex shaders");
        return false;
    }

    X3dStorageClass sc = X3D_STORAGE_PRIVATE;
    if (q.is_uniform) {
        sc = X3D_STORAGE_UNIFORM_CONSTANT;
    } else if (q.is_attribute || q.is_in) {
        sc = X3D_STORAGE_STAGE_IN;
    } else if (q.is_out) {
        sc = X3D_STORAGE_STAGE_OUT;
    } else if (q.is_varying) {
        sc = (p->opts->stage == X3D_STAGE_VERTEX) ? X3D_STORAGE_STAGE_OUT : X3D_STORAGE_STAGE_IN;
    }

    if (q.has_location && sc != X3D_STORAGE_STAGE_IN && sc != X3D_STORAGE_STAGE_OUT) {
        p_error(p, dline, "'layout(location=...)' is only valid on stage 'in'/'out' variables");
        return false;
    }

    GlslToken vtok = first_id;
    for (;;) {
        if (sym_find_cur_scope(p, vtok.text, vtok.len)) {
            p_error(p, vtok.line, "redeclaration of global '%.*s'", (int)vtok.len, vtok.text);
            return false;
        }
        X3dTypeId vt = parse_opt_array_suffix(p, base_t);
        if (vt == X3D_INVALID_ID) return false;
        if (vt == p->m->t_void) {
            p_error(p, vtok.line, "variable '%.*s' cannot have type 'void'", (int)vtok.len, vtok.text);
            return false;
        }
        if (ty_has_opaque(p, vt) && sc != X3D_STORAGE_UNIFORM_CONSTANT) {
            p_error(p, vtok.line, "sampler variable '%.*s' must be declared 'uniform'", (int)vtok.len, vtok.text);
            return false;
        }
        if ((sc == X3D_STORAGE_STAGE_IN || sc == X3D_STORAGE_STAGE_OUT) &&
            p->opts->stage == X3D_STAGE_VERTEX && sc == X3D_STORAGE_STAGE_IN &&
            (ty_kind(p, vt) == X3D_TYPE_ARRAY || ty_kind(p, vt) == X3D_TYPE_STRUCT || ty_is_bool_sv(p, vt))) {
            p_error(p, vtok.line, "vertex input '%.*s' cannot be bool, struct, or array", (int)vtok.len, vtok.text);
            return false;
        }

        X3dIrExpr *init = NULL;
        bool defer_dyn_init = false;
        if (p_match(p, TOK_EQ)) {
            if (sc != X3D_STORAGE_PRIVATE) {
                p_error(p, vtok.line, "global stage/uniform variable '%.*s' cannot have an initializer",
                        (int)vtok.len, vtok.text);
                return false;
            }
            init = parse_assign_expr(p, NULL);
            if (!init) return false;
            if (!x3d_ir_type_equals(p->m, vt, init->type)) {
                p_error(p, vtok.line, "initializer type mismatch for '%.*s'", (int)vtok.len, vtok.text);
                return false;
            }
            X3dIrExpr *folded = fold_const_expr(p, init, 0);
            if (is_pure_const_tree(folded)) {
                init = folded;
            } else if (q.is_const) {
                p_error(p, vtok.line, "'const' global '%.*s' requires a constant expression initializer",
                        (int)vtok.len, vtok.text);
                return false;
            } else {
                defer_dyn_init = true;
            }
        } else if (q.is_const) {
            p_error(p, vtok.line, "'const' global '%.*s' must be initialized", (int)vtok.len, vtok.text);
            return false;
        }

        char *vname = x3d_arena_strndup(p->m->arena, vtok.text, vtok.len);
        if (!vname) { p_oom(p); return false; }

        int32_t loc = q.has_location ? q.location : -1;
        if (loc < 0 && p->opts->stage == X3D_STAGE_VERTEX && sc == X3D_STORAGE_STAGE_IN &&
            p->opts->explicit_attrs) {
            for (uint32_t a = 0u; a < p->opts->explicit_attr_count; ++a) {
                if (p->opts->explicit_attrs[a].attr_name &&
                    strcmp(p->opts->explicit_attrs[a].attr_name, vname) == 0) {
                    loc = (int32_t)p->opts->explicit_attrs[a].location;
                    break;
                }
            }
        }

        X3dIrVar gv;
        memset(&gv, 0, sizeof(gv));
        gv.name = vname;
        gv.type = vt;
        gv.storage = sc;
        gv.precision = q.precision;
        gv.builtin = X3D_BUILTIN_NONE;
        gv.interp = q.interp;
        gv.location = loc;
        gv.group = q.has_set ? q.set_group : 0u;
        gv.binding = q.has_binding ? q.binding : 0u;
        gv.texture_slot = -1;
        gv.sampler_slot = -1;
        gv.is_const = q.is_const;
        gv.read_only = (q.is_const || sc == X3D_STORAGE_UNIFORM_CONSTANT || sc == X3D_STORAGE_STAGE_IN);
        gv.invariant = q.invariant;
        gv.init_expr = defer_dyn_init ? x3d_ir_zero_expr(p->m, vt, vtok.line) : init;

        X3dVarId gvid = x3d_ir_add_var(p->m, &gv, true);
        if (gvid == X3D_INVALID_ID) { p_oom(p); return false; }
        if (defer_dyn_init) {
            record_dyn_global_init(p, gvid, init, vtok.line);
        }

        GlslSym *sym = sym_push(p, vtok.text, vtok.len, SYM_VAR);
        if (!sym) return false;
        sym->var_id = gvid;
        sym->type_id = vt;

        if (!p_match(p, TOK_COMMA)) break;
        vtok = p->cur;
        if (!p_expect(p, TOK_IDENT, "variable name after ','")) return false;
    }

    return p_expect(p, TOK_SEMI, "';' after global variable declaration");
}

static void seed_builtin_constants(GlslParser *p)
{
    struct { const char *name; int32_t val; } ctable[] = {
        {"gl_MaxVertexAttribs",             16},
        {"gl_MaxVertexUniformVectors",      256},
        {"gl_MaxVaryingVectors",            15},
        {"gl_MaxVertexTextureImageUnits",   16},
        {"gl_MaxCombinedTextureImageUnits", 32},
        {"gl_MaxTextureImageUnits",         16},
        {"gl_MaxFragmentUniformVectors",    224},
        {"gl_MaxDrawBuffers",               8},
        {"gl_MaxVertexOutputVectors",       16},
        {"gl_MaxFragmentInputVectors",      15},
        {"gl_MinProgramTexelOffset",        -8},
        {"gl_MaxProgramTexelOffset",        7}
    };
    for (size_t i = 0u; i < sizeof(ctable) / sizeof(ctable[0]); ++i) {
        GlslSym *s = sym_push(p, ctable[i].name, strlen(ctable[i].name), SYM_CONST_INT);
        if (s) s->const_ival = ctable[i].val;
    }
}

X3dStatus x3d_parse_glsl(X3dIrModule *m, const char *src, size_t len, const X3dCompileOptions *opts)
{
    if (!m || (!src && len > 0u) || !opts || !m->arena) {
        return X3D_ERR_INVALID_ARG;
    }
    if (opts->stage != X3D_STAGE_VERTEX && opts->stage != X3D_STAGE_FRAGMENT) {
        x3d_sb_printf(&m->diagnostics, "ERROR: 0:1: GLSL ES 1.00/3.00 supports only vertex and fragment stages\n");
        return X3D_ERR_UNSUPPORTED;
    }

    char *expanded = NULL;
    size_t expanded_len = 0u;
    X3dGlslPpMeta pp_meta;
    X3dStatus pp_st = x3d_glsl_preprocess(&m->arena->alloc,
                                          src ? src : "",
                                          len,
                                          opts->source_lang,
                                          opts->stage,
                                          &expanded,
                                          &expanded_len,
                                          &pp_meta,
                                          &m->diagnostics);
    if (pp_st != X3D_OK) {
        if (expanded) x3d_free(&m->arena->alloc, expanded, expanded_len + 1u);
        return pp_st;
    }

    m->source_lang = (pp_meta.glsl_version >= 300) ? X3D_SHADER_LANG_GLSL_ES_300 : X3D_SHADER_LANG_GLSL_ES_100;

    GlslParser p;
    memset(&p, 0, sizeof(p));
    p.m = m;
    p.opts = opts;
    p.pp_meta = pp_meta;
    p.glsl_ver = pp_meta.glsl_version;
    p.lex.src = expanded ? expanded : "";
    p.lex.len = expanded_len;
    p.lex.pos = 0u;
    p.lex.line = 1u;
    p.lex.at_line_start = true;
    p.status = X3D_OK;
    p.cur_func = X3D_INVALID_ID;
    p.cur_ret_type = m->t_void;
    p.bi_position = X3D_INVALID_ID;
    p.bi_point_size = X3D_INVALID_ID;
    p.bi_vertex_id = X3D_INVALID_ID;
    p.bi_instance_id = X3D_INVALID_ID;
    p.bi_frag_coord = X3D_INVALID_ID;
    p.bi_front_facing = X3D_INVALID_ID;
    p.bi_point_coord = X3D_INVALID_ID;
    p.bi_frag_depth = X3D_INVALID_ID;
    p.bi_frag_color = X3D_INVALID_ID;
    for (uint32_t i = 0u; i < GLSL_MAX_FRAG_DATA; ++i) {
        p.bi_frag_data[i] = X3D_INVALID_ID;
    }

    seed_builtin_constants(&p);
    p_advance(&p);

    while (p.cur.kind != TOK_EOF && p.status == X3D_OK) {
        if (!parse_external_decl(&p)) break;
    }

    if (p.status == X3D_OK) {
        for (uint32_t i = 0u; i < p.fn_count; ++i) {
            if (p.fns[i].ir_func_id != X3D_INVALID_ID && !p.fns[i].has_body) {
                p_error(&p, p.fns[i].decl_line, "called function '%s' was declared but never defined",
                        p.fns[i].name ? p.fns[i].name : "");
                break;
            }
        }
    }
    if (p.status == X3D_OK && m->entry_func == X3D_INVALID_ID) {
        const char *ep_name = (opts->entry_point && opts->entry_point[0]) ? opts->entry_point : "main";
        p_error(&p, p.lex.line, "missing shader entry point function '%s'", ep_name);
    }

    if (expanded) {
        x3d_free(&m->arena->alloc, expanded, expanded_len + 1u);
    }
    return p.status;
}
