/* xuper3d | Pure-C11 WGSL Lexer, Parser, Type Checker & Stage I/O Lowering | 2026-12-31
 * @link: https://shezw.com | @author: shezw | @email: hello@shezw.com */
#include "xuper3d/x3d_ir.h"
#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum {
    WTOK_EOF = 0,
    WTOK_IDENT,
    WTOK_INT_LIT,
    WTOK_FLOAT_LIT,
    WTOK_AT,          /* @ */
    WTOK_LPAREN,      /* ( */
    WTOK_RPAREN,      /* ) */
    WTOK_LBRACE,      /* { */
    WTOK_RBRACE,      /* } */
    WTOK_LBRACKET,    /* [ */
    WTOK_RBRACKET,    /* ] */
    WTOK_COMMA,       /* , */
    WTOK_SEMI,        /* ; */
    WTOK_COLON,       /* : */
    WTOK_DOT,         /* . */
    WTOK_ARROW,       /* -> */
    WTOK_PLUS,        /* + */
    WTOK_MINUS,       /* - */
    WTOK_STAR,        /* * */
    WTOK_SLASH,       /* / */
    WTOK_PERCENT,     /* % */
    WTOK_AMP,         /* & */
    WTOK_PIPE,        /* | */
    WTOK_CARET,       /* ^ */
    WTOK_TILDE,       /* ~ */
    WTOK_BANG,        /* ! */
    WTOK_EQ,          /* = */
    WTOK_LT,          /* < */
    WTOK_GT,          /* > */
    WTOK_LE,          /* <= */
    WTOK_GE,          /* >= */
    WTOK_EQEQ,        /* == */
    WTOK_NE,          /* != */
    WTOK_ANDAND,      /* && */
    WTOK_OROR,        /* || */
    WTOK_SHL,         /* << */
    WTOK_SHR,         /* >> */
    WTOK_PLUSPLUS,    /* ++ */
    WTOK_MINUSMINUS,  /* -- */
    WTOK_PLUS_EQ,     /* += */
    WTOK_MINUS_EQ,    /* -= */
    WTOK_STAR_EQ,     /* *= */
    WTOK_SLASH_EQ,    /* /= */
    WTOK_PERCENT_EQ,  /* %= */
    WTOK_AMP_EQ,      /* &= */
    WTOK_PIPE_EQ,     /* |= */
    WTOK_CARET_EQ,    /* ^= */
    WTOK_SHL_EQ,      /* <<= */
    WTOK_SHR_EQ       /* >>= */
} WgslTokKind;

typedef enum {
    WABS_NONE  = 0,
    WABS_INT   = 1,
    WABS_FLOAT = 2
} WgslAbsKind;

typedef struct {
    WgslTokKind kind;
    uint8_t     num_suffix; /* 0 = unsuffixed/abstract, 'i', 'u', 'f', 'h' */
    uint32_t    line;
    uint32_t    len;
    const char *text;
    union {
        uint64_t u64;
        double   f64;
    } val;
} WgslToken;

typedef struct {
    bool           has_group;
    bool           has_binding;
    bool           has_location;
    bool           has_builtin;
    bool           has_interp;
    bool           has_stage;
    bool           has_workgroup_size;
    bool           has_align;
    bool           has_size;
    bool           has_id;
    bool           invariant;
    uint32_t       group;
    uint32_t       binding;
    int32_t        location;
    X3dBuiltin     builtin;
    X3dIrInterp    interp;
    X3dShaderStage stage;
    uint32_t       workgroup_size[3];
    uint32_t       align;
    uint32_t       size;
    uint32_t       override_id;
} WgslAttrSet;

typedef struct {
    bool        valid;
    WgslAbsKind abs_kind;
    X3dTypeId   type;
    union {
        bool     b;
        int64_t  i64;
        uint64_t u64;
        double   f64;
    } u;
} WgslConstVal;

typedef struct {
    const char *name;
    X3dTypeId   type;
    WgslAttrSet attrs;
} WgslStructFieldMeta;

typedef struct {
    const char          *name;
    X3dTypeId            type_id;
    uint32_t             field_count;
    WgslStructFieldMeta *fields;
} WgslStructMeta;

typedef struct {
    const char *name;
    X3dTypeId   type_id;
} WgslTypeAlias;

typedef enum {
    WSYM_VAR = 0,         /* global or local X3dIrVar */
    WSYM_CONST_SCALAR,    /* compile-time scalar constant */
    WSYM_PTR_LET,         /* let p = &lvalue; */
    WSYM_INOUT_PTR_PARAM, /* helper param lowered from ptr<SC, T> to inout T */
    WSYM_ENTRY_IN_STRUCT  /* entry input struct param lowered to STAGE_IN globals */
} WgslSymKind;

typedef struct {
    const char     *name;
    WgslSymKind     kind;
    uint32_t        scope_depth;
    X3dTypeId       type;          /* For PTR_LET / INOUT_PTR_PARAM: ptr<SC, T> type */
    X3dTypeId       pointee_type;  /* Pointee T when pointer */
    X3dStorageClass storage;
    bool            read_only;
    X3dVarId        var_id;
    WgslConstVal    cval;
    X3dIrExpr      *alias_expr;    /* For WSYM_PTR_LET */
    uint32_t        field_count;   /* For WSYM_ENTRY_IN_STRUCT */
    X3dVarId       *field_vars;    /* Global STAGE_IN var per struct field */
} WgslSym;

typedef struct {
    const char     *name;
    X3dTypeId       orig_type;     /* Original WGSL parameter type (may be X3D_TYPE_PTR) */
    X3dTypeId       lowered_type;  /* Pointee type if pointer param, else orig_type */
    bool            is_ptr_param;
    bool            ptr_read_only;
    X3dStorageClass ptr_storage;
    WgslAttrSet     attrs;
} WgslParamDecl;

typedef struct {
    const char    *name;
    uint32_t       decl_line;
    WgslAttrSet    fn_attrs;
    WgslAttrSet    ret_attrs;
    X3dTypeId      orig_ret_type;
    uint32_t       param_count;
    WgslParamDecl *params;
    uint32_t       body_tok_start;
    uint32_t       body_tok_end;   /* Token index immediately after closing '}' */
    /* Lowered function artifacts during Pass 2 */
    uint32_t       ir_param_count;
    X3dIrParam    *ir_params;
    uint32_t       local_count;
    uint32_t       local_cap;
    X3dVarId      *locals;
    X3dIrStmt     *body;
    X3dTypeId      ir_ret_type;
    bool           parsed;
} WgslFuncDecl;

typedef struct {
    X3dIrExpr      *ir;
    X3dTypeId       type;
    WgslAbsKind     abs_kind;
    bool            is_lvalue;
    bool            is_ptr_ref;
    bool            read_only;
    X3dStorageClass addr_space;
} WgslExpr;

typedef struct {
    bool       active;
    bool       intercept_continue;
    X3dIrStmt *cont_prefix_block; /* Cloned before `continue;` inside loop/for */
} WgslLoopCtx;

typedef struct {
    X3dIrModule             *m;
    const X3dCompileOptions *opts;
    X3dStatus                status;

    WgslToken               *tokens;
    uint32_t                 tok_count;
    uint32_t                 tok_cap;
    uint32_t                 pos;

    WgslStructMeta          *structs;
    uint32_t                 struct_count;
    uint32_t                 struct_cap;

    WgslTypeAlias           *aliases;
    uint32_t                 alias_count;
    uint32_t                 alias_cap;

    WgslSym                 *syms;
    uint32_t                 sym_count;
    uint32_t                 sym_cap;
    uint32_t                 scope_depth;

    WgslFuncDecl            *funcs;
    uint32_t                 func_count;
    uint32_t                 func_cap;

    uint32_t                 selected_entry_idx;
    uint32_t                 cur_func_idx;
    bool                     in_selected_entry;
    bool                     dry_run_other_entry;

    /* Entry output lowering metadata */
    bool                     entry_ret_is_struct;
    X3dTypeId                entry_orig_ret_type;
    uint32_t                 entry_out_count;
    X3dVarId                *entry_out_vars;

    /* Active loop stack for `continue` interception (`for` step / `loop continuing`) */
    WgslLoopCtx              loop_stack[32];
    uint32_t                 loop_depth;
    uint32_t                 switch_depth;
    uint32_t                 tmp_counter;

    uint8_t                 *call_adj; /* func_count * func_count */
} WgslParser;

static void wgsl_err(WgslParser *P, uint32_t line, const char *fmt, ...)
{
    if (P->status == X3D_OK) {
        P->status = X3D_ERR_COMPILE;
    }
    x3d_sb_printf(&P->m->diagnostics, "WGSL:%u: error: ", line ? line : 1u);
    va_list ap;
    va_start(ap, fmt);
    char buf[512];
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    x3d_sb_append(&P->m->diagnostics, buf);
    x3d_sb_append_c(&P->m->diagnostics, '\n');
}

static void wgsl_oom(WgslParser *P)
{
    P->status = X3D_ERR_NOMEM;
}

static bool wgsl_push_tok(WgslParser *P, const WgslToken *t)
{
    if (P->tok_count >= P->tok_cap) {
        uint32_t ncap = P->tok_cap ? P->tok_cap * 2u : 256u;
        WgslToken *nt = (WgslToken *)x3d_arena_alloc(
            P->m->arena, (size_t)ncap * sizeof(WgslToken), _Alignof(WgslToken));
        if (!nt) { wgsl_oom(P); return false; }
        if (P->tok_count && P->tokens) {
            memcpy(nt, P->tokens, (size_t)P->tok_count * sizeof(WgslToken));
        }
        P->tokens = nt;
        P->tok_cap = ncap;
    }
    P->tokens[P->tok_count++] = *t;
    return true;
}

static inline bool is_ident_start(unsigned char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

static inline bool is_ident_cont(unsigned char c)
{
    return is_ident_start(c) || (c >= '0' && c <= '9');
}

static inline bool is_hex_digit(unsigned char c)
{
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

static bool wgsl_tokenize(WgslParser *P, const char *src, size_t len)
{
    size_t i = 0u;
    uint32_t line = 1u;

    while (i < len) {
        unsigned char c = (unsigned char)src[i];

        /* Whitespace */
        if (c == ' ' || c == '\t' || c == '\v' || c == '\f') {
            i++;
            continue;
        }
        if (c == '\r') {
            i++;
            if (i < len && src[i] == '\n') i++;
            line++;
            continue;
        }
        if (c == '\n') {
            i++;
            line++;
            continue;
        }

        /* Line comment // */
        if (c == '/' && i + 1u < len && src[i + 1u] == '/') {
            i += 2u;
            while (i < len && src[i] != '\n' && src[i] != '\r') i++;
            continue;
        }

        /* Nested block comment */
        if (c == '/' && i + 1u < len && src[i + 1u] == '*') {
            uint32_t start_line = line;
            uint32_t depth = 1u;
            i += 2u;
            while (i < len && depth > 0u) {
                if (src[i] == '/' && i + 1u < len && src[i + 1u] == '*') {
                    depth++;
                    i += 2u;
                } else if (src[i] == '*' && i + 1u < len && src[i + 1u] == '/') {
                    depth--;
                    i += 2u;
                } else if (src[i] == '\r') {
                    i++;
                    if (i < len && src[i] == '\n') i++;
                    line++;
                } else if (src[i] == '\n') {
                    i++;
                    line++;
                } else {
                    i++;
                }
            }
            if (depth > 0u) {
                wgsl_err(P, start_line, "unterminated block comment");
                return false;
            }
            continue;
        }

        /* Identifiers & keywords */
        if (is_ident_start(c)) {
            size_t start = i++;
            while (i < len && is_ident_cont((unsigned char)src[i])) i++;
            WgslToken tok;
            memset(&tok, 0, sizeof(tok));
            tok.kind = WTOK_IDENT;
            tok.line = line;
            tok.text = src + start;
            tok.len = (uint32_t)(i - start);
            if (!wgsl_push_tok(P, &tok)) return false;
            continue;
        }

        /* Numeric literals (decimal / hex int or float) */
        if ((c >= '0' && c <= '9') || (c == '.' && i + 1u < len && src[i + 1u] >= '0' && src[i + 1u] <= '9')) {
            size_t start = i;
            bool is_hex = false;
            bool is_float = false;

            if (c == '0' && i + 1u < len && (src[i + 1u] == 'x' || src[i + 1u] == 'X')) {
                is_hex = true;
                i += 2u;
                size_t hex_digits = 0u;
                while (i < len && is_hex_digit((unsigned char)src[i])) { i++; hex_digits++; }
                if (i < len && src[i] == '.') {
                    is_float = true;
                    i++;
                    while (i < len && is_hex_digit((unsigned char)src[i])) { i++; hex_digits++; }
                }
                if (hex_digits == 0u) {
                    wgsl_err(P, line, "invalid hexadecimal literal");
                    return false;
                }
                if (i < len && (src[i] == 'p' || src[i] == 'P')) {
                    is_float = true;
                    i++;
                    if (i < len && (src[i] == '+' || src[i] == '-')) i++;
                    size_t exp_d = 0u;
                    while (i < len && src[i] >= '0' && src[i] <= '9') { i++; exp_d++; }
                    if (exp_d == 0u) {
                        wgsl_err(P, line, "invalid hexadecimal float exponent");
                        return false;
                    }
                } else if (is_float) {
                    wgsl_err(P, line, "hexadecimal float literal requires 'p' exponent");
                    return false;
                }
            } else {
                while (i < len && src[i] >= '0' && src[i] <= '9') i++;
                if (i < len && src[i] == '.') {
                    is_float = true;
                    i++;
                    while (i < len && src[i] >= '0' && src[i] <= '9') i++;
                }
                if (i < len && (src[i] == 'e' || src[i] == 'E')) {
                    is_float = true;
                    i++;
                    if (i < len && (src[i] == '+' || src[i] == '-')) i++;
                    size_t exp_d = 0u;
                    while (i < len && src[i] >= '0' && src[i] <= '9') { i++; exp_d++; }
                    if (exp_d == 0u) {
                        wgsl_err(P, line, "invalid float exponent");
                        return false;
                    }
                }
            }

            uint8_t suffix = 0u;
            if (i < len) {
                char sc = src[i];
                if (!is_hex && (sc == 'f' || sc == 'h')) {
                    is_float = true;
                    suffix = (uint8_t)sc;
                    i++;
                } else if (is_hex && is_float && (sc == 'f' || sc == 'h')) {
                    suffix = (uint8_t)sc;
                    i++;
                } else if (!is_float && (sc == 'i' || sc == 'u')) {
                    suffix = (uint8_t)sc;
                    i++;
                }
            }
            if (i < len && is_ident_cont((unsigned char)src[i])) {
                wgsl_err(P, line, "invalid trailing characters on numeric literal");
                return false;
            }

            size_t raw_len = i - start - (suffix ? 1u : 0u);
            char num_buf[128];
            if (raw_len >= sizeof(num_buf)) {
                wgsl_err(P, line, "numeric literal too long");
                return false;
            }
            memcpy(num_buf, src + start, raw_len);
            num_buf[raw_len] = '\0';

            WgslToken tok;
            memset(&tok, 0, sizeof(tok));
            tok.line = line;
            tok.text = src + start;
            tok.len = (uint32_t)(i - start);
            tok.num_suffix = suffix;

            if (is_float) {
                tok.kind = WTOK_FLOAT_LIT;
                errno = 0;
                char *endp = NULL;
                tok.val.f64 = strtod(num_buf, &endp);
                if (endp != num_buf + raw_len) {
                    wgsl_err(P, line, "malformed floating-point literal");
                    return false;
                }
            } else {
                if (!is_hex && raw_len > 1u && num_buf[0] == '0') {
                    wgsl_err(P, line, "leading zeros are forbidden on decimal integer literals in WGSL");
                    return false;
                }
                tok.kind = WTOK_INT_LIT;
                errno = 0;
                char *endp = NULL;
                unsigned long long v = strtoull(num_buf, &endp, is_hex ? 16 : 10);
                if (errno == ERANGE || endp != num_buf + raw_len) {
                    wgsl_err(P, line, "integer literal out of range");
                    return false;
                }
                if (suffix == 'u' && v > 0xFFFFFFFFULL) {
                    wgsl_err(P, line, "u32 literal exceeds 32-bit unsigned range");
                    return false;
                }
                if (suffix == 'i' && v > 0x80000000ULL) {
                    wgsl_err(P, line, "i32 literal exceeds 32-bit signed range");
                    return false;
                }
                tok.val.u64 = (uint64_t)v;
            }
            if (!wgsl_push_tok(P, &tok)) return false;
            continue;
        }

        /* Punctuation & operators */
        WgslToken tok;
        memset(&tok, 0, sizeof(tok));
        tok.line = line;
        tok.text = src + i;
        tok.len = 1u;

        char c1 = (i + 1u < len) ? src[i + 1u] : '\0';
        char c2 = (i + 2u < len) ? src[i + 2u] : '\0';

        if (c == '<' && c1 == '<' && c2 == '=') { tok.kind = WTOK_SHL_EQ; tok.len = 3u; }
        else if (c == '>' && c1 == '>' && c2 == '=') { tok.kind = WTOK_SHR_EQ; tok.len = 3u; }
        else if (c == '-' && c1 == '>') { tok.kind = WTOK_ARROW; tok.len = 2u; }
        else if (c == '+' && c1 == '+') { tok.kind = WTOK_PLUSPLUS; tok.len = 2u; }
        else if (c == '-' && c1 == '-') { tok.kind = WTOK_MINUSMINUS; tok.len = 2u; }
        else if (c == '+' && c1 == '=') { tok.kind = WTOK_PLUS_EQ; tok.len = 2u; }
        else if (c == '-' && c1 == '=') { tok.kind = WTOK_MINUS_EQ; tok.len = 2u; }
        else if (c == '*' && c1 == '=') { tok.kind = WTOK_STAR_EQ; tok.len = 2u; }
        else if (c == '/' && c1 == '=') { tok.kind = WTOK_SLASH_EQ; tok.len = 2u; }
        else if (c == '%' && c1 == '=') { tok.kind = WTOK_PERCENT_EQ; tok.len = 2u; }
        else if (c == '&' && c1 == '=') { tok.kind = WTOK_AMP_EQ; tok.len = 2u; }
        else if (c == '|' && c1 == '=') { tok.kind = WTOK_PIPE_EQ; tok.len = 2u; }
        else if (c == '^' && c1 == '=') { tok.kind = WTOK_CARET_EQ; tok.len = 2u; }
        else if (c == '&' && c1 == '&') { tok.kind = WTOK_ANDAND; tok.len = 2u; }
        else if (c == '|' && c1 == '|') { tok.kind = WTOK_OROR; tok.len = 2u; }
        else if (c == '=' && c1 == '=') { tok.kind = WTOK_EQEQ; tok.len = 2u; }
        else if (c == '!' && c1 == '=') { tok.kind = WTOK_NE; tok.len = 2u; }
        else if (c == '<' && c1 == '=') { tok.kind = WTOK_LE; tok.len = 2u; }
        else if (c == '>' && c1 == '=') { tok.kind = WTOK_GE; tok.len = 2u; }
        else if (c == '<' && c1 == '<') { tok.kind = WTOK_SHL; tok.len = 2u; }
        else if (c == '>' && c1 == '>') { tok.kind = WTOK_SHR; tok.len = 2u; }
        else {
            switch (c) {
                case '@': tok.kind = WTOK_AT; break;
                case '(': tok.kind = WTOK_LPAREN; break;
                case ')': tok.kind = WTOK_RPAREN; break;
                case '{': tok.kind = WTOK_LBRACE; break;
                case '}': tok.kind = WTOK_RBRACE; break;
                case '[': tok.kind = WTOK_LBRACKET; break;
                case ']': tok.kind = WTOK_RBRACKET; break;
                case ',': tok.kind = WTOK_COMMA; break;
                case ';': tok.kind = WTOK_SEMI; break;
                case ':': tok.kind = WTOK_COLON; break;
                case '.': tok.kind = WTOK_DOT; break;
                case '+': tok.kind = WTOK_PLUS; break;
                case '-': tok.kind = WTOK_MINUS; break;
                case '*': tok.kind = WTOK_STAR; break;
                case '/': tok.kind = WTOK_SLASH; break;
                case '%': tok.kind = WTOK_PERCENT; break;
                case '&': tok.kind = WTOK_AMP; break;
                case '|': tok.kind = WTOK_PIPE; break;
                case '^': tok.kind = WTOK_CARET; break;
                case '~': tok.kind = WTOK_TILDE; break;
                case '!': tok.kind = WTOK_BANG; break;
                case '=': tok.kind = WTOK_EQ; break;
                case '<': tok.kind = WTOK_LT; break;
                case '>': tok.kind = WTOK_GT; break;
                default:
                    wgsl_err(P, line, "unexpected character '%c' (0x%02x)",
                             isprint(c) ? (char)c : '?', (unsigned)c);
                    return false;
            }
        }
        i += tok.len;
        if (!wgsl_push_tok(P, &tok)) return false;
    }

    WgslToken eof_tok;
    memset(&eof_tok, 0, sizeof(eof_tok));
    eof_tok.kind = WTOK_EOF;
    eof_tok.line = line;
    eof_tok.text = src + len;
    return wgsl_push_tok(P, &eof_tok);
}

/* ========================================================================== *
 * Token Cursor, Scope & Symbol Tables                                        *
 * ========================================================================== */

static inline WgslToken *cur_tok(WgslParser *P)
{
    return &P->tokens[P->pos < P->tok_count ? P->pos : (P->tok_count - 1u)];
}

static inline const WgslToken *peek_tok_at(const WgslParser *P, uint32_t offset)
{
    uint32_t idx = P->pos + offset;
    if (idx >= P->tok_count) idx = P->tok_count - 1u;
    return &P->tokens[idx];
}

static inline WgslToken *adv_tok(WgslParser *P)
{
    WgslToken *t = cur_tok(P);
    if (P->pos + 1u < P->tok_count) P->pos++;
    return t;
}

static inline bool tok_eq(const WgslToken *t, const char *s)
{
    if (t->kind != WTOK_IDENT) return false;
    size_t slen = strlen(s);
    return t->len == slen && memcmp(t->text, s, slen) == 0;
}

static inline bool match_kind(WgslParser *P, WgslTokKind k)
{
    if (cur_tok(P)->kind == k) {
        adv_tok(P);
        return true;
    }
    return false;
}

static inline bool match_ident(WgslParser *P, const char *kw)
{
    if (tok_eq(cur_tok(P), kw)) {
        adv_tok(P);
        return true;
    }
    return false;
}

static bool expect_kind(WgslParser *P, WgslTokKind k, const char *what)
{
    if (cur_tok(P)->kind == k) {
        adv_tok(P);
        return true;
    }
    wgsl_err(P, cur_tok(P)->line, "expected %s", what);
    return false;
}

/* Consumes a closing '>' of a WGSL template argument list, splitting '>>', '>=' or '>>=' in-place */
static bool expect_template_gt(WgslParser *P)
{
    WgslToken *t = cur_tok(P);
    if (t->kind == WTOK_GT) {
        adv_tok(P);
        return true;
    }
    if (t->kind == WTOK_SHR) {
        t->kind = WTOK_GT;
        t->text += 1;
        t->len = 1u;
        return true;
    }
    if (t->kind == WTOK_GE) {
        t->kind = WTOK_EQ;
        t->text += 1;
        t->len = 1u;
        return true;
    }
    if (t->kind == WTOK_SHR_EQ) {
        t->kind = WTOK_GE;
        t->text += 1;
        t->len = 2u;
        return true;
    }
    wgsl_err(P, t->line, "expected '>' to close template argument list");
    return false;
}

static char *dup_tok_ident(WgslParser *P, const WgslToken *t)
{
    char *s = x3d_arena_strndup(P->m->arena, t->text, t->len);
    if (!s) wgsl_oom(P);
    return s;
}

static char *expect_ident_dup(WgslParser *P, const char *what)
{
    WgslToken *t = cur_tok(P);
    if (t->kind != WTOK_IDENT) {
        wgsl_err(P, t->line, "expected %s", what);
        return NULL;
    }
    adv_tok(P);
    return dup_tok_ident(P, t);
}

static void wgsl_push_scope(WgslParser *P)
{
    P->scope_depth++;
}

static void wgsl_pop_scope(WgslParser *P)
{
    if (P->scope_depth == 0u) return;
    while (P->sym_count > 0u && P->syms[P->sym_count - 1u].scope_depth == P->scope_depth) {
        P->sym_count--;
    }
    P->scope_depth--;
}

static WgslSym *wgsl_find_sym(const WgslParser *P, const char *name, size_t len)
{
    for (uint32_t i = P->sym_count; i > 0u; --i) {
        WgslSym *s = &P->syms[i - 1u];
        if (s->name && strlen(s->name) == len && memcmp(s->name, name, len) == 0) {
            return s;
        }
    }
    return NULL;
}

static WgslSym *wgsl_add_sym(WgslParser *P, const WgslSym *sym, uint32_t line)
{
    for (uint32_t i = P->sym_count; i > 0u; --i) {
        const WgslSym *ex = &P->syms[i - 1u];
        if (ex->scope_depth < P->scope_depth) break;
        if (ex->scope_depth == P->scope_depth && ex->name && sym->name &&
            strcmp(ex->name, sym->name) == 0) {
            wgsl_err(P, line, "redefinition of '%s' in the same scope", sym->name);
            return NULL;
        }
    }
    if (P->sym_count >= P->sym_cap) {
        uint32_t ncap = P->sym_cap ? P->sym_cap * 2u : 64u;
        WgslSym *ns = (WgslSym *)x3d_arena_alloc(
            P->m->arena, (size_t)ncap * sizeof(WgslSym), _Alignof(WgslSym));
        if (!ns) { wgsl_oom(P); return NULL; }
        if (P->sym_count && P->syms) {
            memcpy(ns, P->syms, (size_t)P->sym_count * sizeof(WgslSym));
        }
        P->syms = ns;
        P->sym_cap = ncap;
    }
    WgslSym *dst = &P->syms[P->sym_count++];
    *dst = *sym;
    dst->scope_depth = P->scope_depth;
    return dst;
}

static const WgslStructMeta *wgsl_find_struct(const WgslParser *P, const char *name, size_t len)
{
    for (uint32_t i = 0u; i < P->struct_count; ++i) {
        const char *sn = P->structs[i].name;
        if (sn && strlen(sn) == len && memcmp(sn, name, len) == 0) {
            return &P->structs[i];
        }
    }
    return NULL;
}

static const WgslStructMeta *wgsl_find_struct_by_type(const WgslParser *P, X3dTypeId tid)
{
    for (uint32_t i = 0u; i < P->struct_count; ++i) {
        if (P->structs[i].type_id == tid) return &P->structs[i];
    }
    return NULL;
}

static X3dTypeId wgsl_find_alias(const WgslParser *P, const char *name, size_t len)
{
    for (uint32_t i = 0u; i < P->alias_count; ++i) {
        const char *an = P->aliases[i].name;
        if (an && strlen(an) == len && memcmp(an, name, len) == 0) {
            return P->aliases[i].type_id;
        }
    }
    return X3D_INVALID_ID;
}

static int32_t wgsl_find_func(const WgslParser *P, const char *name, size_t len)
{
    for (uint32_t i = 0u; i < P->func_count; ++i) {
        const char *fn = P->funcs[i].name;
        if (fn && strlen(fn) == len && memcmp(fn, name, len) == 0) {
            return (int32_t)i;
        }
    }
    return -1;
}

static void wgsl_func_push_local(WgslParser *P, uint32_t fn_idx, X3dVarId vid)
{
    if (fn_idx >= P->func_count || vid == X3D_INVALID_ID) return;
    WgslFuncDecl *f = &P->funcs[fn_idx];
    for (uint32_t i = 0u; i < f->local_count; ++i) {
        if (f->locals[i] == vid) return;
    }
    if (f->local_count >= f->local_cap) {
        uint32_t ncap = f->local_cap ? f->local_cap * 2u : 16u;
        X3dVarId *nl = (X3dVarId *)x3d_arena_alloc(
            P->m->arena, (size_t)ncap * sizeof(X3dVarId), _Alignof(X3dVarId));
        if (!nl) { wgsl_oom(P); return; }
        if (f->local_count && f->locals) {
            memcpy(nl, f->locals, (size_t)f->local_count * sizeof(X3dVarId));
        }
        f->locals = nl;
        f->local_cap = ncap;
    }
    f->locals[f->local_count++] = vid;
}

/* ========================================================================== *
 * Compile-Time Constant Expression Evaluator                                 *
 * ========================================================================== */

static WgslConstVal wgsl_eval_const_prec(WgslParser *P, int min_prec, bool stop_at_gt);

static double cval_as_f64(const X3dIrModule *m, const WgslConstVal *v)
{
    if (v->abs_kind == WABS_FLOAT || v->type == m->t_f32 || v->type == m->t_f16) return v->u.f64;
    if (v->type == m->t_u32) return (double)v->u.u64;
    if (v->type == m->t_bool) return v->u.b ? 1.0 : 0.0;
    return (double)v->u.i64;
}

static int64_t cval_as_i64(const X3dIrModule *m, const WgslConstVal *v)
{
    if (v->abs_kind == WABS_FLOAT || v->type == m->t_f32 || v->type == m->t_f16) return (int64_t)v->u.f64;
    if (v->type == m->t_u32) return (int64_t)v->u.u64;
    if (v->type == m->t_bool) return v->u.b ? 1 : 0;
    return v->u.i64;
}

static WgslConstVal wgsl_eval_const_primary(WgslParser *P, bool stop_at_gt)
{
    WgslConstVal r;
    memset(&r, 0, sizeof(r));
    X3dIrModule *m = P->m;
    WgslToken *t = cur_tok(P);
    (void)stop_at_gt;

    if (t->kind == WTOK_LPAREN) {
        adv_tok(P);
        r = wgsl_eval_const_prec(P, 1, false);
        if (!r.valid) return r;
        if (!expect_kind(P, WTOK_RPAREN, "')'")) { r.valid = false; }
        return r;
    }
    if (t->kind == WTOK_MINUS) {
        adv_tok(P);
        r = wgsl_eval_const_primary(P, stop_at_gt);
        if (!r.valid) return r;
        if (r.abs_kind == WABS_FLOAT || r.type == m->t_f32 || r.type == m->t_f16) {
            r.u.f64 = -r.u.f64;
        } else {
            r.u.i64 = -cval_as_i64(m, &r);
        }
        return r;
    }
    if (t->kind == WTOK_TILDE) {
        adv_tok(P);
        r = wgsl_eval_const_primary(P, stop_at_gt);
        if (!r.valid) return r;
        if (r.type == m->t_u32) r.u.u64 = (~(uint32_t)r.u.u64);
        else r.u.i64 = ~cval_as_i64(m, &r);
        return r;
    }
    if (t->kind == WTOK_BANG) {
        adv_tok(P);
        r = wgsl_eval_const_primary(P, stop_at_gt);
        if (!r.valid) return r;
        r.type = m->t_bool;
        r.abs_kind = WABS_NONE;
        r.u.b = !r.u.b;
        return r;
    }
    if (t->kind == WTOK_INT_LIT) {
        adv_tok(P);
        r.valid = true;
        if (t->num_suffix == 'u') {
            r.type = m->t_u32;
            r.abs_kind = WABS_NONE;
            r.u.u64 = (uint32_t)t->val.u64;
        } else if (t->num_suffix == 'i') {
            r.type = m->t_i32;
            r.abs_kind = WABS_NONE;
            r.u.i64 = (int32_t)t->val.u64;
        } else {
            r.type = m->t_i32;
            r.abs_kind = WABS_INT;
            r.u.i64 = (int64_t)t->val.u64;
        }
        return r;
    }
    if (t->kind == WTOK_FLOAT_LIT) {
        adv_tok(P);
        r.valid = true;
        r.u.f64 = t->val.f64;
        if (t->num_suffix == 'h') {
            r.type = m->t_f16;
            r.abs_kind = WABS_NONE;
        } else if (t->num_suffix == 'f') {
            r.type = m->t_f32;
            r.abs_kind = WABS_NONE;
        } else {
            r.type = m->t_f32;
            r.abs_kind = WABS_FLOAT;
        }
        return r;
    }
    if (t->kind == WTOK_IDENT) {
        if (tok_eq(t, "true") || tok_eq(t, "false")) {
            bool bv = tok_eq(t, "true");
            adv_tok(P);
            r.valid = true;
            r.type = m->t_bool;
            r.abs_kind = WABS_NONE;
            r.u.b = bv;
            return r;
        }
        if ((tok_eq(t, "i32") || tok_eq(t, "u32") || tok_eq(t, "f32") ||
             tok_eq(t, "f16") || tok_eq(t, "bool")) &&
            peek_tok_at(P, 1u)->kind == WTOK_LPAREN) {
            WgslToken *ct = adv_tok(P);
            adv_tok(P); /* ( */
            WgslConstVal inner;
            memset(&inner, 0, sizeof(inner));
            if (cur_tok(P)->kind == WTOK_RPAREN) {
                inner.valid = true;
                inner.type = m->t_i32;
                inner.u.i64 = 0;
            } else {
                inner = wgsl_eval_const_prec(P, 1, false);
                if (!inner.valid) return inner;
            }
            if (!expect_kind(P, WTOK_RPAREN, "')'")) { inner.valid = false; return inner; }
            r.valid = true;
            r.abs_kind = WABS_NONE;
            if (tok_eq(ct, "i32")) { r.type = m->t_i32; r.u.i64 = (int32_t)cval_as_i64(m, &inner); }
            else if (tok_eq(ct, "u32")) { r.type = m->t_u32; r.u.u64 = (uint32_t)cval_as_i64(m, &inner); }
            else if (tok_eq(ct, "bool")) { r.type = m->t_bool; r.u.b = cval_as_i64(m, &inner) != 0; }
            else if (tok_eq(ct, "f16")) { r.type = m->t_f16; r.u.f64 = cval_as_f64(m, &inner); }
            else { r.type = m->t_f32; r.u.f64 = cval_as_f64(m, &inner); }
            return r;
        }
        WgslSym *sym = wgsl_find_sym(P, t->text, t->len);
        if (sym && sym->cval.valid) {
            adv_tok(P);
            return sym->cval;
        }
    }

    wgsl_err(P, t->line, "expected compile-time constant expression");
    return r;
}

static int const_bin_prec(WgslTokKind k, bool stop_at_gt)
{
    if (stop_at_gt && (k == WTOK_GT || k == WTOK_GE || k == WTOK_SHR || k == WTOK_SHR_EQ)) {
        return 0;
    }
    switch (k) {
        case WTOK_OROR:    return 1;
        case WTOK_ANDAND:  return 2;
        case WTOK_PIPE:    return 3;
        case WTOK_CARET:   return 4;
        case WTOK_AMP:     return 5;
        case WTOK_EQEQ:
        case WTOK_NE:
        case WTOK_LT:
        case WTOK_LE:
        case WTOK_GT:
        case WTOK_GE:      return 6;
        case WTOK_SHL:
        case WTOK_SHR:     return 7;
        case WTOK_PLUS:
        case WTOK_MINUS:   return 8;
        case WTOK_STAR:
        case WTOK_SLASH:
        case WTOK_PERCENT: return 9;
        default:           return 0;
    }
}

static WgslConstVal wgsl_eval_const_prec(WgslParser *P, int min_prec, bool stop_at_gt)
{
    X3dIrModule *m = P->m;
    WgslConstVal lhs = wgsl_eval_const_primary(P, stop_at_gt);
    if (!lhs.valid) return lhs;

    for (;;) {
        WgslToken *op_tok = cur_tok(P);
        int prec = const_bin_prec(op_tok->kind, stop_at_gt);
        if (prec < min_prec) break;
        WgslTokKind op = op_tok->kind;
        uint32_t op_line = op_tok->line;
        adv_tok(P);

        WgslConstVal rhs = wgsl_eval_const_prec(P, prec + 1, stop_at_gt);
        if (!rhs.valid) return rhs;

        WgslConstVal out;
        memset(&out, 0, sizeof(out));
        out.valid = true;

        bool is_flt = (lhs.abs_kind == WABS_FLOAT || rhs.abs_kind == WABS_FLOAT ||
                       lhs.type == m->t_f32 || rhs.type == m->t_f32 ||
                       lhs.type == m->t_f16 || rhs.type == m->t_f16);
        bool is_u32 = (!is_flt && (lhs.type == m->t_u32 || rhs.type == m->t_u32));

        if (op == WTOK_OROR || op == WTOK_ANDAND) {
            out.type = m->t_bool;
            out.u.b = (op == WTOK_OROR) ? (lhs.u.b || rhs.u.b) : (lhs.u.b && rhs.u.b);
        } else if (op == WTOK_EQEQ || op == WTOK_NE || op == WTOK_LT ||
                   op == WTOK_LE || op == WTOK_GT || op == WTOK_GE) {
            out.type = m->t_bool;
            if (is_flt) {
                double a = cval_as_f64(m, &lhs), b = cval_as_f64(m, &rhs);
                if (op == WTOK_EQEQ) out.u.b = (a == b);
                else if (op == WTOK_NE) out.u.b = (a != b);
                else if (op == WTOK_LT) out.u.b = (a < b);
                else if (op == WTOK_LE) out.u.b = (a <= b);
                else if (op == WTOK_GT) out.u.b = (a > b);
                else out.u.b = (a >= b);
            } else if (is_u32) {
                uint64_t a = (uint32_t)cval_as_i64(m, &lhs), b = (uint32_t)cval_as_i64(m, &rhs);
                if (op == WTOK_EQEQ) out.u.b = (a == b);
                else if (op == WTOK_NE) out.u.b = (a != b);
                else if (op == WTOK_LT) out.u.b = (a < b);
                else if (op == WTOK_LE) out.u.b = (a <= b);
                else if (op == WTOK_GT) out.u.b = (a > b);
                else out.u.b = (a >= b);
            } else {
                int64_t a = cval_as_i64(m, &lhs), b = cval_as_i64(m, &rhs);
                if (op == WTOK_EQEQ) out.u.b = (a == b);
                else if (op == WTOK_NE) out.u.b = (a != b);
                else if (op == WTOK_LT) out.u.b = (a < b);
                else if (op == WTOK_LE) out.u.b = (a <= b);
                else if (op == WTOK_GT) out.u.b = (a > b);
                else out.u.b = (a >= b);
            }
        } else if (is_flt) {
            double a = cval_as_f64(m, &lhs), b = cval_as_f64(m, &rhs);
            out.type = (lhs.type == m->t_f16 || rhs.type == m->t_f16) ? m->t_f16 : m->t_f32;
            out.abs_kind = (lhs.abs_kind != WABS_NONE && rhs.abs_kind != WABS_NONE) ? WABS_FLOAT : WABS_NONE;
            if (op == WTOK_PLUS) out.u.f64 = a + b;
            else if (op == WTOK_MINUS) out.u.f64 = a - b;
            else if (op == WTOK_STAR) out.u.f64 = a * b;
            else if (op == WTOK_SLASH) {
                if (b == 0.0) { wgsl_err(P, op_line, "constant float division by zero"); out.valid = false; return out; }
                out.u.f64 = a / b;
            } else if (op == WTOK_PERCENT) {
                if (b == 0.0) { wgsl_err(P, op_line, "constant float modulo by zero"); out.valid = false; return out; }
                out.u.f64 = fmod(a, b);
            } else {
                wgsl_err(P, op_line, "invalid float operator in constant expression");
                out.valid = false;
                return out;
            }
        } else if (is_u32) {
            uint32_t a = (uint32_t)cval_as_i64(m, &lhs), b = (uint32_t)cval_as_i64(m, &rhs);
            out.type = m->t_u32;
            out.abs_kind = WABS_NONE;
            if (op == WTOK_PLUS) out.u.u64 = a + b;
            else if (op == WTOK_MINUS) out.u.u64 = a - b;
            else if (op == WTOK_STAR) out.u.u64 = a * b;
            else if (op == WTOK_SLASH) {
                if (b == 0u) { wgsl_err(P, op_line, "constant division by zero"); out.valid = false; return out; }
                out.u.u64 = a / b;
            } else if (op == WTOK_PERCENT) {
                if (b == 0u) { wgsl_err(P, op_line, "constant modulo by zero"); out.valid = false; return out; }
                out.u.u64 = a % b;
            } else if (op == WTOK_AMP) out.u.u64 = a & b;
            else if (op == WTOK_PIPE) out.u.u64 = a | b;
            else if (op == WTOK_CARET) out.u.u64 = a ^ b;
            else if (op == WTOK_SHL) out.u.u64 = a << (b & 31u);
            else if (op == WTOK_SHR) out.u.u64 = a >> (b & 31u);
        } else {
            int64_t a = cval_as_i64(m, &lhs), b = cval_as_i64(m, &rhs);
            out.type = m->t_i32;
            out.abs_kind = (lhs.abs_kind == WABS_INT && rhs.abs_kind == WABS_INT) ? WABS_INT : WABS_NONE;
            if (op == WTOK_PLUS) out.u.i64 = a + b;
            else if (op == WTOK_MINUS) out.u.i64 = a - b;
            else if (op == WTOK_STAR) out.u.i64 = a * b;
            else if (op == WTOK_SLASH) {
                if (b == 0 || (a == INT64_MIN && b == -1)) {
                    wgsl_err(P, op_line, "constant division overflow or by zero");
                    out.valid = false;
                    return out;
                }
                out.u.i64 = a / b;
            } else if (op == WTOK_PERCENT) {
                if (b == 0 || (a == INT64_MIN && b == -1)) {
                    wgsl_err(P, op_line, "constant modulo overflow or by zero");
                    out.valid = false;
                    return out;
                }
                out.u.i64 = a % b;
            } else if (op == WTOK_AMP) out.u.i64 = a & b;
            else if (op == WTOK_PIPE) out.u.i64 = a | b;
            else if (op == WTOK_CARET) out.u.i64 = a ^ b;
            else if (op == WTOK_SHL) out.u.i64 = (int64_t)((uint64_t)a << ((uint64_t)b & 31u));
            else if (op == WTOK_SHR) out.u.i64 = a >> ((uint64_t)b & 31u);
        }
        lhs = out;
    }
    return lhs;
}

static bool wgsl_parse_const_i64(WgslParser *P, bool stop_at_gt, int64_t *out_val)
{
    uint32_t ln = cur_tok(P)->line;
    WgslConstVal cv = wgsl_eval_const_prec(P, 1, stop_at_gt);
    if (!cv.valid) return false;
    if (cv.abs_kind == WABS_FLOAT || cv.type == P->m->t_f32 ||
        cv.type == P->m->t_f16 || cv.type == P->m->t_bool) {
        wgsl_err(P, ln, "expected integer constant expression");
        return false;
    }
    *out_val = (cv.type == P->m->t_u32) ? (int64_t)cv.u.u64 : cv.u.i64;
    return true;
}

static bool wgsl_parse_const_u32_nonneg(WgslParser *P, bool stop_at_gt, uint32_t *out_val, const char *ctx_name)
{
    uint32_t ln = cur_tok(P)->line;
    int64_t v = 0;
    if (!wgsl_parse_const_i64(P, stop_at_gt, &v)) return false;
    if (v < 0 || v > 0x7FFFFFFFLL) {
        wgsl_err(P, ln, "%s requires a non-negative 32-bit integer constant", ctx_name);
        return false;
    }
    *out_val = (uint32_t)v;
    return true;
}

/* ========================================================================== *
 * WGSL Attributes & Type System Parser                                       *
 * ========================================================================== */

static bool wgsl_parse_builtin_name(WgslParser *P, X3dBuiltin *out_b)
{
    WgslToken *t = cur_tok(P);
    if (t->kind != WTOK_IDENT) {
        wgsl_err(P, t->line, "expected builtin identifier inside @builtin(...)");
        return false;
    }
    if (tok_eq(t, "position"))                   *out_b = X3D_BUILTIN_POSITION;
    else if (tok_eq(t, "vertex_index"))          *out_b = X3D_BUILTIN_VERTEX_INDEX;
    else if (tok_eq(t, "instance_index"))        *out_b = X3D_BUILTIN_INSTANCE_INDEX;
    else if (tok_eq(t, "front_facing"))          *out_b = X3D_BUILTIN_FRONT_FACING;
    else if (tok_eq(t, "frag_depth"))            *out_b = X3D_BUILTIN_FRAG_DEPTH;
    else if (tok_eq(t, "sample_index"))          *out_b = X3D_BUILTIN_SAMPLE_INDEX;
    else if (tok_eq(t, "sample_mask"))           *out_b = X3D_BUILTIN_SAMPLE_MASK;
    else if (tok_eq(t, "global_invocation_id"))  *out_b = X3D_BUILTIN_GLOBAL_INVOCATION_ID;
    else if (tok_eq(t, "local_invocation_id"))   *out_b = X3D_BUILTIN_LOCAL_INVOCATION_ID;
    else if (tok_eq(t, "local_invocation_index"))*out_b = X3D_BUILTIN_LOCAL_INVOCATION_INDEX;
    else if (tok_eq(t, "workgroup_id"))          *out_b = X3D_BUILTIN_WORKGROUP_ID;
    else if (tok_eq(t, "num_workgroups"))        *out_b = X3D_BUILTIN_NUM_WORKGROUPS;
    else if (tok_eq(t, "point_size"))            *out_b = X3D_BUILTIN_POINT_SIZE;
    else if (tok_eq(t, "point_coord"))           *out_b = X3D_BUILTIN_POINT_COORD;
    else if (tok_eq(t, "frag_coord"))            *out_b = X3D_BUILTIN_FRAG_COORD;
    else {
        wgsl_err(P, t->line, "unknown @builtin('%.*s')", (int)t->len, t->text);
        return false;
    }
    adv_tok(P);
    return true;
}

static bool wgsl_parse_attrs(WgslParser *P, WgslAttrSet *out)
{
    memset(out, 0, sizeof(*out));
    out->location = -1;
    out->builtin = X3D_BUILTIN_NONE;
    out->interp = X3D_INTERP_SMOOTH;

    while (match_kind(P, WTOK_AT)) {
        WgslToken *at = cur_tok(P);
        if (at->kind != WTOK_IDENT) {
            wgsl_err(P, at->line, "expected attribute name after '@'");
            return false;
        }
        adv_tok(P);

        if (tok_eq(at, "vertex")) {
            if (out->has_stage) { wgsl_err(P, at->line, "duplicate shader stage attribute"); return false; }
            out->has_stage = true;
            out->stage = X3D_STAGE_VERTEX;
        } else if (tok_eq(at, "fragment")) {
            if (out->has_stage) { wgsl_err(P, at->line, "duplicate shader stage attribute"); return false; }
            out->has_stage = true;
            out->stage = X3D_STAGE_FRAGMENT;
        } else if (tok_eq(at, "compute")) {
            if (out->has_stage) { wgsl_err(P, at->line, "duplicate shader stage attribute"); return false; }
            out->has_stage = true;
            out->stage = X3D_STAGE_COMPUTE;
        } else if (tok_eq(at, "invariant")) {
            out->invariant = true;
        } else if (tok_eq(at, "must_use")) {
            /* Accepted on function declarations */
        } else if (tok_eq(at, "group")) {
            if (!expect_kind(P, WTOK_LPAREN, "'(' after @group")) return false;
            if (!wgsl_parse_const_u32_nonneg(P, false, &out->group, "@group")) return false;
            match_kind(P, WTOK_COMMA);
            if (!expect_kind(P, WTOK_RPAREN, "')' after @group")) return false;
            out->has_group = true;
        } else if (tok_eq(at, "binding")) {
            if (!expect_kind(P, WTOK_LPAREN, "'(' after @binding")) return false;
            if (!wgsl_parse_const_u32_nonneg(P, false, &out->binding, "@binding")) return false;
            match_kind(P, WTOK_COMMA);
            if (!expect_kind(P, WTOK_RPAREN, "')' after @binding")) return false;
            out->has_binding = true;
        } else if (tok_eq(at, "location")) {
            if (!expect_kind(P, WTOK_LPAREN, "'(' after @location")) return false;
            uint32_t loc = 0u;
            if (!wgsl_parse_const_u32_nonneg(P, false, &loc, "@location")) return false;
            match_kind(P, WTOK_COMMA);
            if (!expect_kind(P, WTOK_RPAREN, "')' after @location")) return false;
            out->has_location = true;
            out->location = (int32_t)loc;
        } else if (tok_eq(at, "align")) {
            if (!expect_kind(P, WTOK_LPAREN, "'(' after @align")) return false;
            if (!wgsl_parse_const_u32_nonneg(P, false, &out->align, "@align")) return false;
            match_kind(P, WTOK_COMMA);
            if (!expect_kind(P, WTOK_RPAREN, "')' after @align")) return false;
            if (out->align == 0u || (out->align & (out->align - 1u)) != 0u) {
                wgsl_err(P, at->line, "@align value must be a positive power of two");
                return false;
            }
            out->has_align = true;
        } else if (tok_eq(at, "size")) {
            if (!expect_kind(P, WTOK_LPAREN, "'(' after @size")) return false;
            if (!wgsl_parse_const_u32_nonneg(P, false, &out->size, "@size")) return false;
            match_kind(P, WTOK_COMMA);
            if (!expect_kind(P, WTOK_RPAREN, "')' after @size")) return false;
            if (out->size == 0u) {
                wgsl_err(P, at->line, "@size value must be positive");
                return false;
            }
            out->has_size = true;
        } else if (tok_eq(at, "id")) {
            if (!expect_kind(P, WTOK_LPAREN, "'(' after @id")) return false;
            if (!wgsl_parse_const_u32_nonneg(P, false, &out->override_id, "@id")) return false;
            match_kind(P, WTOK_COMMA);
            if (!expect_kind(P, WTOK_RPAREN, "')' after @id")) return false;
            out->has_id = true;
        } else if (tok_eq(at, "builtin")) {
            if (!expect_kind(P, WTOK_LPAREN, "'(' after @builtin")) return false;
            if (!wgsl_parse_builtin_name(P, &out->builtin)) return false;
            match_kind(P, WTOK_COMMA);
            if (!expect_kind(P, WTOK_RPAREN, "')' after @builtin")) return false;
            out->has_builtin = true;
        } else if (tok_eq(at, "interpolate")) {
            if (!expect_kind(P, WTOK_LPAREN, "'(' after @interpolate")) return false;
            WgslToken *it = cur_tok(P);
            if (tok_eq(it, "flat")) {
                out->interp = X3D_INTERP_FLAT;
            } else if (tok_eq(it, "perspective") || tok_eq(it, "linear")) {
                out->interp = X3D_INTERP_SMOOTH;
            } else {
                wgsl_err(P, it->line, "invalid @interpolate type '%.*s'", (int)it->len, it->text);
                return false;
            }
            adv_tok(P);
            if (match_kind(P, WTOK_COMMA) && cur_tok(P)->kind != WTOK_RPAREN) {
                WgslToken *st = cur_tok(P);
                if (tok_eq(st, "centroid") || tok_eq(st, "sample")) {
                    if (out->interp != X3D_INTERP_FLAT) out->interp = X3D_INTERP_CENTROID;
                } else if (!tok_eq(st, "center") && !tok_eq(st, "first") && !tok_eq(st, "either")) {
                    wgsl_err(P, st->line, "invalid @interpolate sampling '%.*s'", (int)st->len, st->text);
                    return false;
                }
                adv_tok(P);
                match_kind(P, WTOK_COMMA);
            }
            if (!expect_kind(P, WTOK_RPAREN, "')' after @interpolate")) return false;
            out->has_interp = true;
        } else if (tok_eq(at, "workgroup_size")) {
            if (!expect_kind(P, WTOK_LPAREN, "'(' after @workgroup_size")) return false;
            out->workgroup_size[0] = 1u;
            out->workgroup_size[1] = 1u;
            out->workgroup_size[2] = 1u;
            uint32_t dim = 0u;
            while (dim < 3u && cur_tok(P)->kind != WTOK_RPAREN) {
                int64_t wv = 0;
                if (!wgsl_parse_const_i64(P, false, &wv)) return false;
                if (wv <= 0 || wv > 65535) {
                    wgsl_err(P, at->line, "@workgroup_size dimension must be in [1, 65535]");
                    return false;
                }
                out->workgroup_size[dim++] = (uint32_t)wv;
                if (!match_kind(P, WTOK_COMMA)) break;
            }
            if (dim == 0u) {
                wgsl_err(P, at->line, "@workgroup_size requires 1 to 3 arguments");
                return false;
            }
            if (!expect_kind(P, WTOK_RPAREN, "')' after @workgroup_size")) return false;
            out->has_workgroup_size = true;
        } else if (tok_eq(at, "diagnostic")) {
            if (!expect_kind(P, WTOK_LPAREN, "'(' after @diagnostic")) return false;
            uint32_t pdepth = 1u;
            while (cur_tok(P)->kind != WTOK_EOF && pdepth > 0u) {
                if (cur_tok(P)->kind == WTOK_LPAREN) pdepth++;
                else if (cur_tok(P)->kind == WTOK_RPAREN) pdepth--;
                adv_tok(P);
            }
        } else {
            wgsl_err(P, at->line, "unknown WGSL attribute '@%.*s'", (int)at->len, at->text);
            return false;
        }
    }
    return true;
}

static bool wgsl_parse_address_space(WgslParser *P, X3dStorageClass *out_sc)
{
    WgslToken *t = cur_tok(P);
    if (tok_eq(t, "function"))       *out_sc = X3D_STORAGE_FUNCTION;
    else if (tok_eq(t, "private"))   *out_sc = X3D_STORAGE_PRIVATE;
    else if (tok_eq(t, "workgroup")) *out_sc = X3D_STORAGE_WORKGROUP;
    else if (tok_eq(t, "uniform"))   *out_sc = X3D_STORAGE_UNIFORM;
    else if (tok_eq(t, "storage"))   *out_sc = X3D_STORAGE_STORAGE;
    else {
        wgsl_err(P, t->line, "invalid WGSL address space '%.*s'", (int)t->len, t->text);
        return false;
    }
    adv_tok(P);
    return true;
}

static bool wgsl_parse_texel_format(WgslParser *P, X3dTypeId *out_elem)
{
    WgslToken *t = cur_tok(P);
    if (t->kind != WTOK_IDENT) {
        wgsl_err(P, t->line, "expected storage texture texel format");
        return false;
    }
    if (t->len >= 4u && memcmp(t->text + t->len - 4u, "uint", 4u) == 0) {
        *out_elem = P->m->t_u32;
    } else if (t->len >= 4u && memcmp(t->text + t->len - 4u, "sint", 4u) == 0) {
        *out_elem = P->m->t_i32;
    } else if ((t->len >= 5u && memcmp(t->text + t->len - 5u, "unorm", 5u) == 0) ||
               (t->len >= 5u && memcmp(t->text + t->len - 5u, "snorm", 5u) == 0) ||
               (t->len >= 5u && memcmp(t->text + t->len - 5u, "float", 5u) == 0)) {
        *out_elem = P->m->t_f32;
    } else {
        wgsl_err(P, t->line, "unknown storage texel format '%.*s'", (int)t->len, t->text);
        return false;
    }
    adv_tok(P);
    return true;
}

static X3dTypeId wgsl_try_predeclared_type_ident(X3dIrModule *m, const char *s, size_t n)
{
    if (n == 4u && memcmp(s, "bool", 4u) == 0) return m->t_bool;
    if (n == 3u && memcmp(s, "i32", 3u) == 0)  return m->t_i32;
    if (n == 3u && memcmp(s, "u32", 3u) == 0)  return m->t_u32;
    if (n == 3u && memcmp(s, "f32", 3u) == 0)  return m->t_f32;
    if (n == 3u && memcmp(s, "f16", 3u) == 0)  return m->t_f16;

    /* vec2f..vec4f, vec2i..vec4i, vec2u..vec4u, vec2h..vec4h, vec2b..vec4b */
    if (n == 5u && memcmp(s, "vec", 3u) == 0 && s[3] >= '2' && s[3] <= '4') {
        uint8_t cols = (uint8_t)(s[3] - '0');
        X3dTypeId et = X3D_INVALID_ID;
        if (s[4] == 'f') et = m->t_f32;
        else if (s[4] == 'i') et = m->t_i32;
        else if (s[4] == 'u') et = m->t_u32;
        else if (s[4] == 'h') et = m->t_f16;
        else if (s[4] == 'b') et = m->t_bool;
        if (et != X3D_INVALID_ID) return x3d_ir_type_vec(m, et, cols);
    }

    /* mat2x2f..mat4x4f, mat2x2h..mat4x4h */
    if (n == 7u && memcmp(s, "mat", 3u) == 0 &&
        s[3] >= '2' && s[3] <= '4' && s[4] == 'x' && s[5] >= '2' && s[5] <= '4' &&
        (s[6] == 'f' || s[6] == 'h')) {
        X3dIrType mt;
        memset(&mt, 0, sizeof(mt));
        mt.kind = X3D_TYPE_MAT;
        mt.elem_type = (s[6] == 'h') ? m->t_f16 : m->t_f32;
        mt.cols = (uint8_t)(s[3] - '0');
        mt.rows = (uint8_t)(s[5] - '0');
        return x3d_ir_add_type(m, &mt);
    }

    if (n == 7u && memcmp(s, "sampler", 7u) == 0) {
        X3dIrType st;
        memset(&st, 0, sizeof(st));
        st.kind = X3D_TYPE_SAMPLER;
        st.is_comparison_sampler = false;
        return x3d_ir_add_type(m, &st);
    }
    if (n == 18u && memcmp(s, "sampler_comparison", 18u) == 0) {
        X3dIrType st;
        memset(&st, 0, sizeof(st));
        st.kind = X3D_TYPE_SAMPLER;
        st.is_comparison_sampler = true;
        return x3d_ir_add_type(m, &st);
    }

    /* Depth textures (unparameterized) */
    if (n >= 16u && memcmp(s, "texture_depth_", 14u) == 0) {
        X3dIrType tt;
        memset(&tt, 0, sizeof(tt));
        tt.kind = X3D_TYPE_TEXTURE;
        tt.elem_type = m->t_f32;
        tt.is_depth_tex = true;
        if (n == 16u && memcmp(s, "texture_depth_2d", 16u) == 0) {
            tt.tex_dim = X3D_TEX_DIM_2D;
            return x3d_ir_add_type(m, &tt);
        }
        if (n == 18u && memcmp(s, "texture_depth_cube", 18u) == 0) {
            tt.tex_dim = X3D_TEX_DIM_CUBE;
            return x3d_ir_add_type(m, &tt);
        }
        if (n == 22u && memcmp(s, "texture_depth_2d_array", 22u) == 0) {
            tt.tex_dim = X3D_TEX_DIM_2D_ARRAY;
            return x3d_ir_add_type(m, &tt);
        }
        if (n == 29u && memcmp(s, "texture_depth_multisampled_2d", 29u) == 0) {
            tt.tex_dim = X3D_TEX_DIM_2D;
            tt.is_multisampled = true;
            return x3d_ir_add_type(m, &tt);
        }
    }

    return X3D_INVALID_ID;
}

static X3dTypeId wgsl_parse_type_ex(WgslParser *P, bool *out_read_only);

static X3dTypeId wgsl_parse_type(WgslParser *P)
{
    return wgsl_parse_type_ex(P, NULL);
}

static X3dTypeId wgsl_parse_type_ex(WgslParser *P, bool *out_read_only)
{
    if (out_read_only) *out_read_only = false;
    X3dIrModule *m = P->m;
    WgslToken *t = cur_tok(P);
    if (t->kind != WTOK_IDENT) {
        wgsl_err(P, t->line, "expected WGSL type name");
        return X3D_INVALID_ID;
    }

    /* Check user alias & struct definitions first */
    X3dTypeId alias_t = wgsl_find_alias(P, t->text, t->len);
    if (alias_t != X3D_INVALID_ID) {
        adv_tok(P);
        return alias_t;
    }
    const WgslStructMeta *sm = wgsl_find_struct(P, t->text, t->len);
    if (sm) {
        adv_tok(P);
        return sm->type_id;
    }

    /* Non-template predeclared types */
    X3dTypeId pre = wgsl_try_predeclared_type_ident(m, t->text, t->len);
    if (pre != X3D_INVALID_ID) {
        adv_tok(P);
        return pre;
    }

    /* Template types */
    adv_tok(P);

    /* vec2<T>, vec3<T>, vec4<T> */
    if (t->len == 4u && memcmp(t->text, "vec", 3u) == 0 && t->text[3] >= '2' && t->text[3] <= '4') {
        uint8_t cols = (uint8_t)(t->text[3] - '0');
        if (!expect_kind(P, WTOK_LT, "'<' after vector type")) return X3D_INVALID_ID;
        X3dTypeId et = wgsl_parse_type(P);
        if (et == X3D_INVALID_ID) return X3D_INVALID_ID;
        match_kind(P, WTOK_COMMA);
        if (!expect_template_gt(P)) return X3D_INVALID_ID;
        if (et != m->t_f32 && et != m->t_f16 && et != m->t_i32 && et != m->t_u32 && et != m->t_bool) {
            wgsl_err(P, t->line, "vector element type must be a scalar");
            return X3D_INVALID_ID;
        }
        return x3d_ir_type_vec(m, et, cols);
    }

    /* matCxR<f32|f16> */
    if (t->len == 6u && memcmp(t->text, "mat", 3u) == 0 &&
        t->text[3] >= '2' && t->text[3] <= '4' &&
        t->text[4] == 'x' && t->text[5] >= '2' && t->text[5] <= '4') {
        uint8_t cols = (uint8_t)(t->text[3] - '0');
        uint8_t rows = (uint8_t)(t->text[5] - '0');
        if (!expect_kind(P, WTOK_LT, "'<' after matrix type")) return X3D_INVALID_ID;
        X3dTypeId et = wgsl_parse_type(P);
        if (et == X3D_INVALID_ID) return X3D_INVALID_ID;
        match_kind(P, WTOK_COMMA);
        if (!expect_template_gt(P)) return X3D_INVALID_ID;
        if (et != m->t_f32 && et != m->t_f16) {
            wgsl_err(P, t->line, "matrix element type must be f32 or f16");
            return X3D_INVALID_ID;
        }
        X3dIrType mt;
        memset(&mt, 0, sizeof(mt));
        mt.kind = X3D_TYPE_MAT;
        mt.elem_type = et;
        mt.cols = cols;
        mt.rows = rows;
        return x3d_ir_add_type(m, &mt);
    }

    /* array<T> or array<T, N> */
    if (tok_eq(t, "array")) {
        if (!expect_kind(P, WTOK_LT, "'<' after 'array'")) return X3D_INVALID_ID;
        X3dTypeId et = wgsl_parse_type(P);
        if (et == X3D_INVALID_ID) return X3D_INVALID_ID;
        if (match_kind(P, WTOK_COMMA)) {
            if (cur_tok(P)->kind == WTOK_GT || cur_tok(P)->kind == WTOK_SHR ||
                cur_tok(P)->kind == WTOK_GE || cur_tok(P)->kind == WTOK_SHR_EQ) {
                if (!expect_template_gt(P)) return X3D_INVALID_ID;
                return x3d_ir_type_runtime_array(m, et);
            }
            int64_t arr_len = 0;
            if (!wgsl_parse_const_i64(P, true, &arr_len)) return X3D_INVALID_ID;
            if (arr_len <= 0 || arr_len > 0x3FFFFFFFLL) {
                wgsl_err(P, t->line, "array element count must be positive");
                return X3D_INVALID_ID;
            }
            match_kind(P, WTOK_COMMA);
            if (!expect_template_gt(P)) return X3D_INVALID_ID;
            return x3d_ir_type_array(m, et, (uint32_t)arr_len);
        }
        if (!expect_template_gt(P)) return X3D_INVALID_ID;
        return x3d_ir_type_runtime_array(m, et);
    }

    /* atomic<u32|i32> */
    if (tok_eq(t, "atomic")) {
        if (!expect_kind(P, WTOK_LT, "'<' after 'atomic'")) return X3D_INVALID_ID;
        X3dTypeId et = wgsl_parse_type(P);
        if (et == X3D_INVALID_ID) return X3D_INVALID_ID;
        match_kind(P, WTOK_COMMA);
        if (!expect_template_gt(P)) return X3D_INVALID_ID;
        if (et != m->t_u32 && et != m->t_i32) {
            wgsl_err(P, t->line, "atomic base type must be u32 or i32");
            return X3D_INVALID_ID;
        }
        X3dIrType at;
        memset(&at, 0, sizeof(at));
        at.kind = X3D_TYPE_ATOMIC;
        at.elem_type = et;
        return x3d_ir_add_type(m, &at);
    }

    /* ptr<address_space, T [, access_mode]> */
    if (tok_eq(t, "ptr")) {
        if (!expect_kind(P, WTOK_LT, "'<' after 'ptr'")) return X3D_INVALID_ID;
        X3dStorageClass sc = X3D_STORAGE_FUNCTION;
        if (!wgsl_parse_address_space(P, &sc)) return X3D_INVALID_ID;
        if (!expect_kind(P, WTOK_COMMA, "',' in ptr<...>")) return X3D_INVALID_ID;
        X3dTypeId pt = wgsl_parse_type(P);
        if (pt == X3D_INVALID_ID) return X3D_INVALID_ID;
        bool ro = (sc == X3D_STORAGE_UNIFORM || sc == X3D_STORAGE_STORAGE);
        if (match_kind(P, WTOK_COMMA) &&
            cur_tok(P)->kind != WTOK_GT && cur_tok(P)->kind != WTOK_SHR) {
            WgslToken *acc = cur_tok(P);
            if (tok_eq(acc, "read")) ro = true;
            else if (tok_eq(acc, "read_write")) ro = false;
            else {
                wgsl_err(P, acc->line, "invalid pointer access mode '%.*s'", (int)acc->len, acc->text);
                return X3D_INVALID_ID;
            }
            adv_tok(P);
            match_kind(P, WTOK_COMMA);
        }
        if (!expect_template_gt(P)) return X3D_INVALID_ID;
        if (out_read_only) *out_read_only = ro;
        return x3d_ir_type_ptr(m, pt, sc);
    }

    /* Sampled / multisampled / storage textures */
    bool is_sampled = false, is_ms = false, is_storage_tex = false;
    X3dIrTexDim tdim = X3D_TEX_DIM_2D;

    if (tok_eq(t, "texture_2d") || tok_eq(t, "texture_1d")) { is_sampled = true; tdim = X3D_TEX_DIM_2D; }
    else if (tok_eq(t, "texture_3d")) { is_sampled = true; tdim = X3D_TEX_DIM_3D; }
    else if (tok_eq(t, "texture_cube") || tok_eq(t, "texture_cube_array")) { is_sampled = true; tdim = X3D_TEX_DIM_CUBE; }
    else if (tok_eq(t, "texture_2d_array")) { is_sampled = true; tdim = X3D_TEX_DIM_2D_ARRAY; }
    else if (tok_eq(t, "texture_multisampled_2d")) { is_sampled = true; is_ms = true; tdim = X3D_TEX_DIM_2D; }
    else if (tok_eq(t, "texture_storage_2d") || tok_eq(t, "texture_storage_1d")) { is_storage_tex = true; tdim = X3D_TEX_DIM_2D; }
    else if (tok_eq(t, "texture_storage_2d_array")) { is_storage_tex = true; tdim = X3D_TEX_DIM_2D_ARRAY; }
    else if (tok_eq(t, "texture_storage_3d")) { is_storage_tex = true; tdim = X3D_TEX_DIM_3D; }

    if (is_sampled) {
        if (!expect_kind(P, WTOK_LT, "'<' after texture type")) return X3D_INVALID_ID;
        X3dTypeId et = wgsl_parse_type(P);
        if (et == X3D_INVALID_ID) return X3D_INVALID_ID;
        match_kind(P, WTOK_COMMA);
        if (!expect_template_gt(P)) return X3D_INVALID_ID;
        if (et != m->t_f32 && et != m->t_i32 && et != m->t_u32) {
            wgsl_err(P, t->line, "sampled texture component type must be f32, i32, or u32");
            return X3D_INVALID_ID;
        }
        X3dIrType tt;
        memset(&tt, 0, sizeof(tt));
        tt.kind = X3D_TYPE_TEXTURE;
        tt.elem_type = et;
        tt.tex_dim = tdim;
        tt.is_multisampled = is_ms;
        return x3d_ir_add_type(m, &tt);
    }

    if (is_storage_tex) {
        if (!expect_kind(P, WTOK_LT, "'<' after storage texture type")) return X3D_INVALID_ID;
        X3dTypeId et = m->t_f32;
        if (!wgsl_parse_texel_format(P, &et)) return X3D_INVALID_ID;
        if (!expect_kind(P, WTOK_COMMA, "',' before storage texture access mode")) return X3D_INVALID_ID;
        WgslToken *acc = cur_tok(P);
        bool ro = false;
        if (tok_eq(acc, "read")) ro = true;
        else if (tok_eq(acc, "write") || tok_eq(acc, "read_write")) ro = false;
        else {
            wgsl_err(P, acc->line, "invalid storage texture access mode '%.*s'", (int)acc->len, acc->text);
            return X3D_INVALID_ID;
        }
        adv_tok(P);
        match_kind(P, WTOK_COMMA);
        if (!expect_template_gt(P)) return X3D_INVALID_ID;
        if (out_read_only) *out_read_only = ro;
        X3dIrType tt;
        memset(&tt, 0, sizeof(tt));
        tt.kind = X3D_TYPE_TEXTURE;
        tt.elem_type = et;
        tt.tex_dim = tdim;
        tt.is_storage_tex = true;
        return x3d_ir_add_type(m, &tt);
    }

    wgsl_err(P, t->line, "unknown WGSL type '%.*s'", (int)t->len, t->text);
    return X3D_INVALID_ID;
}

/* ========================================================================== *
 * IR Expression/Statement Cloning, Type Coercion & Type Constructors         *
 * ========================================================================== */

static X3dIrExpr *wgsl_clone_expr(X3dIrModule *m, const X3dIrExpr *e)
{
    if (!e) return NULL;
    X3dIrExpr *c = x3d_ir_expr_new(m, e->kind, e->type, e->line);
    if (!c) return NULL;
    c->u = e->u;
    switch (e->kind) {
        case X3D_EXPR_LIT_BOOL:
        case X3D_EXPR_LIT_INT:
        case X3D_EXPR_LIT_UINT:
        case X3D_EXPR_LIT_FLOAT:
        case X3D_EXPR_VAR:
            break;
        case X3D_EXPR_SWIZZLE:
            c->u.swizzle.base = wgsl_clone_expr(m, e->u.swizzle.base);
            break;
        case X3D_EXPR_MEMBER:
            c->u.member.base = wgsl_clone_expr(m, e->u.member.base);
            break;
        case X3D_EXPR_INDEX:
            c->u.index.base = wgsl_clone_expr(m, e->u.index.base);
            c->u.index.index = wgsl_clone_expr(m, e->u.index.index);
            break;
        case X3D_EXPR_CONSTRUCT:
            if (e->u.construct.arg_count > 0u) {
                c->u.construct.args = (X3dIrExpr **)x3d_arena_alloc(
                    m->arena, (size_t)e->u.construct.arg_count * sizeof(X3dIrExpr *), _Alignof(X3dIrExpr *));
                if (!c->u.construct.args) return NULL;
                for (uint32_t i = 0u; i < e->u.construct.arg_count; ++i) {
                    c->u.construct.args[i] = wgsl_clone_expr(m, e->u.construct.args[i]);
                }
            }
            break;
        case X3D_EXPR_CAST:
            c->u.cast.arg = wgsl_clone_expr(m, e->u.cast.arg);
            break;
        case X3D_EXPR_UNARY:
            c->u.unary.arg = wgsl_clone_expr(m, e->u.unary.arg);
            break;
        case X3D_EXPR_BINARY:
            c->u.binary.lhs = wgsl_clone_expr(m, e->u.binary.lhs);
            c->u.binary.rhs = wgsl_clone_expr(m, e->u.binary.rhs);
            break;
        case X3D_EXPR_SELECT:
            c->u.select.cond = wgsl_clone_expr(m, e->u.select.cond);
            c->u.select.then_e = wgsl_clone_expr(m, e->u.select.then_e);
            c->u.select.else_e = wgsl_clone_expr(m, e->u.select.else_e);
            break;
        case X3D_EXPR_CALL_FUNC:
            if (e->u.call_func.arg_count > 0u) {
                c->u.call_func.args = (X3dIrExpr **)x3d_arena_alloc(
                    m->arena, (size_t)e->u.call_func.arg_count * sizeof(X3dIrExpr *), _Alignof(X3dIrExpr *));
                if (!c->u.call_func.args) return NULL;
                for (uint32_t i = 0u; i < e->u.call_func.arg_count; ++i) {
                    c->u.call_func.args[i] = wgsl_clone_expr(m, e->u.call_func.args[i]);
                }
            }
            break;
        case X3D_EXPR_CALL_BUILTIN:
            if (e->u.call_builtin.arg_count > 0u) {
                c->u.call_builtin.args = (X3dIrExpr **)x3d_arena_alloc(
                    m->arena, (size_t)e->u.call_builtin.arg_count * sizeof(X3dIrExpr *), _Alignof(X3dIrExpr *));
                if (!c->u.call_builtin.args) return NULL;
                for (uint32_t i = 0u; i < e->u.call_builtin.arg_count; ++i) {
                    c->u.call_builtin.args[i] = wgsl_clone_expr(m, e->u.call_builtin.args[i]);
                }
            }
            break;
    }
    return c;
}

static X3dIrStmt *wgsl_clone_stmt(X3dIrModule *m, const X3dIrStmt *s)
{
    if (!s) return NULL;
    X3dIrStmt *c = x3d_ir_stmt_new(m, s->kind, s->line);
    if (!c) return NULL;
    switch (s->kind) {
        case X3D_STMT_BLOCK:
            for (uint32_t i = 0u; i < s->u.block.count; ++i) {
                x3d_ir_block_push(m, c, wgsl_clone_stmt(m, s->u.block.stmts[i]));
            }
            break;
        case X3D_STMT_VAR_DECL:
            c->u.var_decl.var_id = s->u.var_decl.var_id;
            c->u.var_decl.init = wgsl_clone_expr(m, s->u.var_decl.init);
            break;
        case X3D_STMT_ASSIGN:
            c->u.assign.op = s->u.assign.op;
            c->u.assign.lhs = wgsl_clone_expr(m, s->u.assign.lhs);
            c->u.assign.rhs = wgsl_clone_expr(m, s->u.assign.rhs);
            break;
        case X3D_STMT_IF:
            c->u.if_s.cond = wgsl_clone_expr(m, s->u.if_s.cond);
            c->u.if_s.then_s = wgsl_clone_stmt(m, s->u.if_s.then_s);
            c->u.if_s.else_s = wgsl_clone_stmt(m, s->u.if_s.else_s);
            break;
        case X3D_STMT_FOR:
            c->u.for_s.init = wgsl_clone_stmt(m, s->u.for_s.init);
            c->u.for_s.cond = wgsl_clone_expr(m, s->u.for_s.cond);
            c->u.for_s.step = wgsl_clone_expr(m, s->u.for_s.step);
            c->u.for_s.body = wgsl_clone_stmt(m, s->u.for_s.body);
            break;
        case X3D_STMT_WHILE:
        case X3D_STMT_DO_WHILE:
            c->u.loop_s.cond = wgsl_clone_expr(m, s->u.loop_s.cond);
            c->u.loop_s.body = wgsl_clone_stmt(m, s->u.loop_s.body);
            break;
        case X3D_STMT_SWITCH:
            c->u.switch_s.selector = wgsl_clone_expr(m, s->u.switch_s.selector);
            c->u.switch_s.case_count = s->u.switch_s.case_count;
            if (s->u.switch_s.case_count > 0u) {
                c->u.switch_s.cases = (X3dIrSwitchCase *)x3d_arena_alloc(
                    m->arena, (size_t)s->u.switch_s.case_count * sizeof(X3dIrSwitchCase), _Alignof(X3dIrSwitchCase));
                if (c->u.switch_s.cases) {
                    for (uint32_t i = 0u; i < s->u.switch_s.case_count; ++i) {
                        c->u.switch_s.cases[i].is_default = s->u.switch_s.cases[i].is_default;
                        c->u.switch_s.cases[i].value = s->u.switch_s.cases[i].value;
                        c->u.switch_s.cases[i].body = wgsl_clone_stmt(m, s->u.switch_s.cases[i].body);
                    }
                }
            }
            break;
        case X3D_STMT_RETURN:
            c->u.ret.value = wgsl_clone_expr(m, s->u.ret.value);
            break;
        case X3D_STMT_EXPR:
            c->u.expr_s.expr = wgsl_clone_expr(m, s->u.expr_s.expr);
            break;
        case X3D_STMT_BREAK:
        case X3D_STMT_CONTINUE:
        case X3D_STMT_DISCARD:
            break;
    }
    return c;
}

static inline bool wgsl_is_scalar(const X3dIrModule *m, X3dTypeId t)
{
    return t == m->t_bool || t == m->t_i32 || t == m->t_u32 || t == m->t_f32 || t == m->t_f16;
}

static inline bool wgsl_is_float_scalar(const X3dIrModule *m, X3dTypeId t)
{
    return t == m->t_f32 || t == m->t_f16;
}

static inline bool wgsl_is_int_scalar(const X3dIrModule *m, X3dTypeId t)
{
    return t == m->t_i32 || t == m->t_u32;
}

static X3dTypeId wgsl_elem_scalar(const X3dIrModule *m, X3dTypeId t)
{
    if (wgsl_is_scalar(m, t)) return t;
    if (t < m->type_count && (m->types[t].kind == X3D_TYPE_VEC || m->types[t].kind == X3D_TYPE_MAT)) {
        return m->types[t].elem_type;
    }
    return X3D_INVALID_ID;
}

static inline bool wgsl_is_float_or_fvec(const X3dIrModule *m, X3dTypeId t)
{
    X3dTypeId s = wgsl_elem_scalar(m, t);
    return (t == s || (t < m->type_count && m->types[t].kind == X3D_TYPE_VEC)) &&
           wgsl_is_float_scalar(m, s);
}

static inline bool wgsl_is_int_or_ivec(const X3dIrModule *m, X3dTypeId t)
{
    X3dTypeId s = wgsl_elem_scalar(m, t);
    return (t == s || (t < m->type_count && m->types[t].kind == X3D_TYPE_VEC)) &&
           wgsl_is_int_scalar(m, s);
}

static inline bool wgsl_is_num_or_nvec(const X3dIrModule *m, X3dTypeId t)
{
    return wgsl_is_float_or_fvec(m, t) || wgsl_is_int_or_ivec(m, t);
}

static bool wgsl_retype_abs_ir(X3dIrModule *m, X3dIrExpr *e, X3dTypeId scalar_dst)
{
    if (!e) return false;
    if (e->kind == X3D_EXPR_LIT_INT) {
        int32_t v = e->u.ival;
        if (scalar_dst == m->t_i32) { e->type = m->t_i32; return true; }
        if (scalar_dst == m->t_u32) {
            if (v < 0) return false;
            e->kind = X3D_EXPR_LIT_UINT;
            e->type = m->t_u32;
            e->u.uval = (uint32_t)v;
            return true;
        }
        if (scalar_dst == m->t_f32 || scalar_dst == m->t_f16) {
            e->kind = X3D_EXPR_LIT_FLOAT;
            e->type = scalar_dst;
            e->u.fval = (float)v;
            return true;
        }
        return false;
    }
    if (e->kind == X3D_EXPR_LIT_FLOAT) {
        if (scalar_dst == m->t_f32 || scalar_dst == m->t_f16) {
            e->type = scalar_dst;
            return true;
        }
        return false;
    }
    if (e->kind == X3D_EXPR_UNARY && e->u.unary.op == X3D_UNARY_NEG) {
        if (scalar_dst == m->t_u32) return false;
        if (!wgsl_retype_abs_ir(m, e->u.unary.arg, scalar_dst)) return false;
        e->type = e->u.unary.arg->type;
        return true;
    }
    if (e->kind == X3D_EXPR_BINARY) {
        if (!wgsl_retype_abs_ir(m, e->u.binary.lhs, scalar_dst)) return false;
        if (!wgsl_retype_abs_ir(m, e->u.binary.rhs, scalar_dst)) return false;
        if (e->type != m->t_bool) {
            if (e->type < m->type_count && m->types[e->type].kind == X3D_TYPE_VEC) {
                e->type = x3d_ir_type_vec(m, scalar_dst, m->types[e->type].cols);
            } else {
                e->type = scalar_dst;
            }
        }
        return true;
    }
    if (e->kind == X3D_EXPR_CONSTRUCT && e->type < m->type_count) {
        uint8_t k = m->types[e->type].kind;
        if (k == X3D_TYPE_VEC) {
            uint8_t cols = m->types[e->type].cols;
            for (uint32_t i = 0u; i < e->u.construct.arg_count; ++i) {
                if (!wgsl_retype_abs_ir(m, e->u.construct.args[i], scalar_dst)) return false;
            }
            e->type = x3d_ir_type_vec(m, scalar_dst, cols);
            return true;
        }
        if (k == X3D_TYPE_ARRAY) {
            uint32_t alen = m->types[e->type].array_len;
            for (uint32_t i = 0u; i < e->u.construct.arg_count; ++i) {
                if (!wgsl_retype_abs_ir(m, e->u.construct.args[i], scalar_dst)) return false;
            }
            e->type = x3d_ir_type_array(m, scalar_dst, alen);
            return true;
        }
    }
    return false;
}

static bool wgsl_coerce_to(WgslParser *P, WgslExpr *we, X3dTypeId dst_t)
{
    if (!we || !we->ir || dst_t == X3D_INVALID_ID) return false;
    if (we->is_ptr_ref) return false;
    X3dIrModule *m = P->m;

    if (x3d_ir_type_equals(m, we->type, dst_t)) {
        we->abs_kind = WABS_NONE;
        return true;
    }
    if (we->abs_kind == WABS_NONE) return false;

    X3dTypeId dst_s = dst_t;
    if (dst_t < m->type_count && m->types[dst_t].kind == X3D_TYPE_VEC) {
        if (we->type >= m->type_count || m->types[we->type].kind != X3D_TYPE_VEC ||
            m->types[we->type].cols != m->types[dst_t].cols) {
            return false;
        }
        dst_s = m->types[dst_t].elem_type;
    } else if (dst_t < m->type_count && m->types[dst_t].kind == X3D_TYPE_ARRAY) {
        if (we->type >= m->type_count || m->types[we->type].kind != X3D_TYPE_ARRAY ||
            m->types[we->type].array_len != m->types[dst_t].array_len) {
            return false;
        }
        dst_s = m->types[dst_t].elem_type;
    }

    if (we->abs_kind == WABS_INT) {
        if (dst_s == m->t_i32 || dst_s == m->t_u32 || dst_s == m->t_f32 || dst_s == m->t_f16) {
            if (wgsl_retype_abs_ir(m, we->ir, dst_s)) {
                we->type = we->ir->type;
                we->abs_kind = WABS_NONE;
                return x3d_ir_type_equals(m, we->type, dst_t);
            }
        }
    } else if (we->abs_kind == WABS_FLOAT) {
        if (dst_s == m->t_f32 || dst_s == m->t_f16) {
            if (wgsl_retype_abs_ir(m, we->ir, dst_s)) {
                we->type = we->ir->type;
                we->abs_kind = WABS_NONE;
                return x3d_ir_type_equals(m, we->type, dst_t);
            }
        }
    }
    return false;
}

static void wgsl_materialize(WgslExpr *we)
{
    if (we) we->abs_kind = WABS_NONE;
}

static X3dIrExpr *wgsl_make_cast(X3dIrModule *m, X3dTypeId dst_t, X3dIrExpr *arg, uint32_t line)
{
    if (!arg || x3d_ir_type_equals(m, arg->type, dst_t)) return arg;
    X3dIrExpr *c = x3d_ir_expr_new(m, X3D_EXPR_CAST, dst_t, line);
    if (c) c->u.cast.arg = arg;
    return c;
}

static WgslExpr wgsl_make_val_expr(X3dIrExpr *ir, WgslAbsKind ak)
{
    WgslExpr r;
    memset(&r, 0, sizeof(r));
    r.ir = ir;
    r.type = ir ? ir->type : X3D_INVALID_ID;
    r.abs_kind = ak;
    return r;
}

static WgslExpr wgsl_build_type_construct(WgslParser *P, X3dTypeId dst_t,
                                          WgslExpr *args, uint32_t argc, uint32_t line)
{
    X3dIrModule *m = P->m;
    WgslExpr err_e = wgsl_make_val_expr(NULL, WABS_NONE);
    if (dst_t >= m->type_count) return err_e;

    for (uint32_t i = 0u; i < argc; ++i) {
        if (!args[i].ir || args[i].is_ptr_ref) {
            wgsl_err(P, line, "pointer cannot be passed directly to a value constructor");
            return err_e;
        }
    }

    if (argc == 0u) {
        X3dIrExpr *z = x3d_ir_zero_expr(m, dst_t, line);
        if (!z) {
            wgsl_err(P, line, "type is not zero-constructible");
            return err_e;
        }
        return wgsl_make_val_expr(z, WABS_NONE);
    }

    /* Scalar constructor / conversion: f32(x), i32(x), u32(x), f16(x), bool(x) */
    if (wgsl_is_scalar(m, dst_t)) {
        if (argc != 1u || !wgsl_is_scalar(m, args[0].type)) {
            wgsl_err(P, line, "scalar conversion expects a single scalar argument");
            return err_e;
        }
        if (wgsl_coerce_to(P, &args[0], dst_t)) {
            return args[0];
        }
        return wgsl_make_val_expr(wgsl_make_cast(m, dst_t, args[0].ir, line), WABS_NONE);
    }

    X3dIrTypeKind dk = m->types[dst_t].kind;

    /* Vector constructor / conversion */
    if (dk == X3D_TYPE_VEC) {
        uint8_t cols = m->types[dst_t].cols;
        X3dTypeId et = m->types[dst_t].elem_type;

        if (argc == 1u) {
            if (wgsl_is_scalar(m, args[0].type)) {
                if (!wgsl_coerce_to(P, &args[0], et)) {
                    args[0].ir = wgsl_make_cast(m, et, args[0].ir, line);
                    args[0].type = et;
                }
                X3dIrExpr **cargs = (X3dIrExpr **)x3d_arena_alloc(m->arena, sizeof(X3dIrExpr *), _Alignof(X3dIrExpr *));
                if (!cargs) { wgsl_oom(P); return err_e; }
                cargs[0] = args[0].ir;
                X3dIrExpr *ce = x3d_ir_expr_new(m, X3D_EXPR_CONSTRUCT, dst_t, line);
                if (!ce) { wgsl_oom(P); return err_e; }
                ce->u.construct.args = cargs;
                ce->u.construct.arg_count = 1u;
                return wgsl_make_val_expr(ce, WABS_NONE);
            }
            if (args[0].type < m->type_count && m->types[args[0].type].kind == X3D_TYPE_VEC &&
                m->types[args[0].type].cols == cols) {
                if (wgsl_coerce_to(P, &args[0], dst_t)) return args[0];
                return wgsl_make_val_expr(wgsl_make_cast(m, dst_t, args[0].ir, line), WABS_NONE);
            }
            wgsl_err(P, line, "invalid single argument to vec%u constructor", (unsigned)cols);
            return err_e;
        }

        uint32_t total_comps = 0u;
        X3dIrExpr **cargs = (X3dIrExpr **)x3d_arena_alloc(
            m->arena, (size_t)argc * sizeof(X3dIrExpr *), _Alignof(X3dIrExpr *));
        if (!cargs) { wgsl_oom(P); return err_e; }

        for (uint32_t i = 0u; i < argc; ++i) {
            if (wgsl_is_scalar(m, args[i].type)) {
                total_comps += 1u;
                if (!wgsl_coerce_to(P, &args[i], et)) {
                    args[i].ir = wgsl_make_cast(m, et, args[i].ir, line);
                }
                cargs[i] = args[i].ir;
            } else if (args[i].type < m->type_count && m->types[args[i].type].kind == X3D_TYPE_VEC) {
                uint8_t vc = m->types[args[i].type].cols;
                total_comps += vc;
                X3dTypeId sub_vt = x3d_ir_type_vec(m, et, vc);
                if (!wgsl_coerce_to(P, &args[i], sub_vt)) {
                    args[i].ir = wgsl_make_cast(m, sub_vt, args[i].ir, line);
                }
                cargs[i] = args[i].ir;
            } else {
                wgsl_err(P, line, "vector constructor arguments must be scalars or vectors");
                return err_e;
            }
        }
        if (total_comps != cols) {
            wgsl_err(P, line, "vec%u constructor received %u components", (unsigned)cols, total_comps);
            return err_e;
        }
        X3dIrExpr *ce = x3d_ir_expr_new(m, X3D_EXPR_CONSTRUCT, dst_t, line);
        if (!ce) { wgsl_oom(P); return err_e; }
        ce->u.construct.args = cargs;
        ce->u.construct.arg_count = argc;
        return wgsl_make_val_expr(ce, WABS_NONE);
    }

    /* Matrix constructor: C column vectors of vecR, OR C*R scalars grouped into C column vectors */
    if (dk == X3D_TYPE_MAT) {
        uint8_t cols = m->types[dst_t].cols;
        uint8_t rows = m->types[dst_t].rows;
        X3dTypeId et = m->types[dst_t].elem_type;
        X3dTypeId col_vt = x3d_ir_type_vec(m, et, rows);

        if (argc == 1u && args[0].type < m->type_count && m->types[args[0].type].kind == X3D_TYPE_MAT &&
            m->types[args[0].type].cols == cols && m->types[args[0].type].rows == rows) {
            if (x3d_ir_type_equals(m, args[0].type, dst_t)) return args[0];
            return wgsl_make_val_expr(wgsl_make_cast(m, dst_t, args[0].ir, line), WABS_NONE);
        }

        if (argc == cols) {
            X3dIrExpr **cargs = (X3dIrExpr **)x3d_arena_alloc(
                m->arena, (size_t)cols * sizeof(X3dIrExpr *), _Alignof(X3dIrExpr *));
            if (!cargs) { wgsl_oom(P); return err_e; }
            for (uint32_t c = 0u; c < cols; ++c) {
                if (!wgsl_coerce_to(P, &args[c], col_vt)) {
                    wgsl_err(P, line, "matrix column %u must have type vec%u", c, (unsigned)rows);
                    return err_e;
                }
                cargs[c] = args[c].ir;
            }
            X3dIrExpr *ce = x3d_ir_expr_new(m, X3D_EXPR_CONSTRUCT, dst_t, line);
            if (!ce) { wgsl_oom(P); return err_e; }
            ce->u.construct.args = cargs;
            ce->u.construct.arg_count = cols;
            return wgsl_make_val_expr(ce, WABS_NONE);
        }

        if (argc == (uint32_t)cols * (uint32_t)rows) {
            X3dIrExpr **cargs = (X3dIrExpr **)x3d_arena_alloc(
                m->arena, (size_t)cols * sizeof(X3dIrExpr *), _Alignof(X3dIrExpr *));
            if (!cargs) { wgsl_oom(P); return err_e; }
            for (uint32_t c = 0u; c < cols; ++c) {
                X3dIrExpr **vargs = (X3dIrExpr **)x3d_arena_alloc(
                    m->arena, (size_t)rows * sizeof(X3dIrExpr *), _Alignof(X3dIrExpr *));
                if (!vargs) { wgsl_oom(P); return err_e; }
                for (uint32_t r = 0u; r < rows; ++r) {
                    WgslExpr *se = &args[c * rows + r];
                    if (!wgsl_coerce_to(P, se, et)) {
                        wgsl_err(P, line, "matrix scalar constructor argument %u is not compatible with element type",
                                 c * rows + r);
                        return err_e;
                    }
                    vargs[r] = se->ir;
                }
                X3dIrExpr *col_e = x3d_ir_expr_new(m, X3D_EXPR_CONSTRUCT, col_vt, line);
                if (!col_e) { wgsl_oom(P); return err_e; }
                col_e->u.construct.args = vargs;
                col_e->u.construct.arg_count = rows;
                cargs[c] = col_e;
            }
            X3dIrExpr *ce = x3d_ir_expr_new(m, X3D_EXPR_CONSTRUCT, dst_t, line);
            if (!ce) { wgsl_oom(P); return err_e; }
            ce->u.construct.args = cargs;
            ce->u.construct.arg_count = cols;
            return wgsl_make_val_expr(ce, WABS_NONE);
        }

        wgsl_err(P, line, "mat%ux%u constructor expects 0, %u column vectors, or %u scalars",
                 (unsigned)cols, (unsigned)rows, (unsigned)cols, (unsigned)(cols * rows));
        return err_e;
    }

    /* Fixed-size array constructor */
    if (dk == X3D_TYPE_ARRAY) {
        uint32_t alen = m->types[dst_t].array_len;
        X3dTypeId et = m->types[dst_t].elem_type;
        if (argc != alen) {
            wgsl_err(P, line, "array constructor expects %u elements, got %u", alen, argc);
            return err_e;
        }
        X3dIrExpr **cargs = (X3dIrExpr **)x3d_arena_alloc(
            m->arena, (size_t)argc * sizeof(X3dIrExpr *), _Alignof(X3dIrExpr *));
        if (!cargs) { wgsl_oom(P); return err_e; }
        for (uint32_t i = 0u; i < argc; ++i) {
            if (!wgsl_coerce_to(P, &args[i], et)) {
                wgsl_err(P, line, "array element %u type mismatch in constructor", i);
                return err_e;
            }
            cargs[i] = args[i].ir;
        }
        X3dIrExpr *ce = x3d_ir_expr_new(m, X3D_EXPR_CONSTRUCT, dst_t, line);
        if (!ce) { wgsl_oom(P); return err_e; }
        ce->u.construct.args = cargs;
        ce->u.construct.arg_count = argc;
        return wgsl_make_val_expr(ce, WABS_NONE);
    }

    /* Struct constructor */
    if (dk == X3D_TYPE_STRUCT) {
        uint32_t fc = m->types[dst_t].field_count;
        if (argc != fc) {
            wgsl_err(P, line, "struct '%s' constructor expects %u fields, got %u",
                     m->types[dst_t].struct_name ? m->types[dst_t].struct_name : "", fc, argc);
            return err_e;
        }
        X3dIrExpr **cargs = (X3dIrExpr **)x3d_arena_alloc(
            m->arena, (size_t)fc * sizeof(X3dIrExpr *), _Alignof(X3dIrExpr *));
        if (!cargs) { wgsl_oom(P); return err_e; }
        for (uint32_t i = 0u; i < fc; ++i) {
            X3dTypeId ft = m->types[dst_t].fields[i].type;
            if (!wgsl_coerce_to(P, &args[i], ft)) {
                wgsl_err(P, line, "type mismatch for field %u in struct '%s' constructor",
                         i, m->types[dst_t].struct_name ? m->types[dst_t].struct_name : "");
                return err_e;
            }
            cargs[i] = args[i].ir;
        }
        X3dIrExpr *ce = x3d_ir_expr_new(m, X3D_EXPR_CONSTRUCT, dst_t, line);
        if (!ce) { wgsl_oom(P); return err_e; }
        ce->u.construct.args = cargs;
        ce->u.construct.arg_count = fc;
        return wgsl_make_val_expr(ce, WABS_NONE);
    }

    wgsl_err(P, line, "type cannot be constructed with value syntax");
    return err_e;
}

/* ========================================================================== *
 * WGSL Type-Inferred Constructors, Bitcast & Builtin Function Lowering       *
 * ========================================================================== */

static WgslExpr wgsl_make_builtin_call(WgslParser *P, X3dBuiltinFn fn, X3dTypeId ret_t,
                                       X3dIrExpr **args, uint32_t argc, uint32_t line)
{
    X3dIrExpr *e = x3d_ir_expr_new(P->m, X3D_EXPR_CALL_BUILTIN, ret_t, line);
    if (!e) { wgsl_oom(P); return wgsl_make_val_expr(NULL, WABS_NONE); }
    if (argc > 0u) {
        X3dIrExpr **arr = (X3dIrExpr **)x3d_arena_alloc(
            P->m->arena, (size_t)argc * sizeof(X3dIrExpr *), _Alignof(X3dIrExpr *));
        if (!arr) { wgsl_oom(P); return wgsl_make_val_expr(NULL, WABS_NONE); }
        memcpy(arr, args, (size_t)argc * sizeof(X3dIrExpr *));
        e->u.call_builtin.args = arr;
    }
    e->u.call_builtin.fn = fn;
    e->u.call_builtin.arg_count = argc;
    return wgsl_make_val_expr(e, WABS_NONE);
}

static bool wgsl_unify_pair(WgslParser *P, WgslExpr *a, WgslExpr *b)
{
    if (x3d_ir_type_equals(P->m, a->type, b->type)) {
        if (a->abs_kind == WABS_NONE || b->abs_kind == WABS_NONE) {
            a->abs_kind = WABS_NONE;
            b->abs_kind = WABS_NONE;
        }
        return true;
    }
    if (a->abs_kind != WABS_NONE && wgsl_coerce_to(P, a, b->type)) return true;
    if (b->abs_kind != WABS_NONE && wgsl_coerce_to(P, b, a->type)) return true;
    /* AbstractInt + AbstractFloat -> AbstractFloat (f32) */
    if (a->abs_kind == WABS_INT && b->abs_kind == WABS_FLOAT && wgsl_coerce_to(P, a, b->type)) {
        a->abs_kind = WABS_FLOAT;
        return true;
    }
    if (b->abs_kind == WABS_INT && a->abs_kind == WABS_FLOAT && wgsl_coerce_to(P, b, a->type)) {
        b->abs_kind = WABS_FLOAT;
        return true;
    }
    return false;
}

static WgslExpr wgsl_build_inferred_construct(WgslParser *P, const char *kw, size_t kw_len,
                                              WgslExpr *args, uint32_t argc, uint32_t line)
{
    X3dIrModule *m = P->m;
    WgslExpr err_e = wgsl_make_val_expr(NULL, WABS_NONE);

    if (kw_len == 4u && memcmp(kw, "vec", 3u) == 0 && kw[3] >= '2' && kw[3] <= '4') {
        uint8_t cols = (uint8_t)(kw[3] - '0');
        if (argc == 0u) {
            return wgsl_build_type_construct(P, x3d_ir_type_vec(m, m->t_i32, cols), NULL, 0u, line);
        }
        X3dTypeId et = X3D_INVALID_ID;
        bool any_concrete = false;
        bool any_float = false;
        for (uint32_t i = 0u; i < argc; ++i) {
            X3dTypeId s = wgsl_elem_scalar(m, args[i].type);
            if (s == X3D_INVALID_ID) {
                wgsl_err(P, line, "invalid argument in inferred vec%u(...) constructor", (unsigned)cols);
                return err_e;
            }
            if (args[i].abs_kind == WABS_NONE) { et = s; any_concrete = true; break; }
            if (args[i].abs_kind == WABS_FLOAT) any_float = true;
        }
        if (!any_concrete) et = any_float ? m->t_f32 : m->t_i32;
        WgslExpr res = wgsl_build_type_construct(P, x3d_ir_type_vec(m, et, cols), args, argc, line);
        if (!any_concrete && res.ir) res.abs_kind = any_float ? WABS_FLOAT : WABS_INT;
        return res;
    }

    if (kw_len == 6u && memcmp(kw, "mat", 3u) == 0 &&
        kw[3] >= '2' && kw[3] <= '4' && kw[4] == 'x' && kw[5] >= '2' && kw[5] <= '4') {
        uint8_t cols = (uint8_t)(kw[3] - '0');
        uint8_t rows = (uint8_t)(kw[5] - '0');
        X3dTypeId et = m->t_f32;
        for (uint32_t i = 0u; i < argc; ++i) {
            if (wgsl_elem_scalar(m, args[i].type) == m->t_f16) { et = m->t_f16; break; }
        }
        X3dIrType mt;
        memset(&mt, 0, sizeof(mt));
        mt.kind = X3D_TYPE_MAT;
        mt.elem_type = et;
        mt.cols = cols;
        mt.rows = rows;
        return wgsl_build_type_construct(P, x3d_ir_add_type(m, &mt), args, argc, line);
    }

    if (kw_len == 5u && memcmp(kw, "array", 5u) == 0) {
        if (argc == 0u) {
            wgsl_err(P, line, "type-inferred array(...) constructor requires at least 1 element");
            return err_e;
        }
        for (uint32_t i = 1u; i < argc; ++i) {
            if (!wgsl_unify_pair(P, &args[0], &args[i])) {
                wgsl_err(P, line, "inconsistent element types in array(...) constructor");
                return err_e;
            }
        }
        wgsl_materialize(&args[0]);
        X3dTypeId arr_t = x3d_ir_type_array(m, args[0].type, argc);
        return wgsl_build_type_construct(P, arr_t, args, argc, line);
    }

    return err_e;
}

static WgslExpr wgsl_build_bitcast(WgslParser *P, X3dTypeId dst_t, WgslExpr arg, uint32_t line)
{
    X3dIrModule *m = P->m;
    WgslExpr err_e = wgsl_make_val_expr(NULL, WABS_NONE);
    if (!arg.ir || arg.is_ptr_ref || dst_t >= m->type_count) {
        wgsl_err(P, line, "invalid bitcast operand");
        return err_e;
    }
    wgsl_materialize(&arg);
    if (x3d_ir_type_equals(m, arg.type, dst_t)) return arg;

    uint8_t src_cols = (m->types[arg.type].kind == X3D_TYPE_VEC) ? m->types[arg.type].cols : 1u;
    uint8_t dst_cols = (m->types[dst_t].kind == X3D_TYPE_VEC) ? m->types[dst_t].cols : 1u;
    X3dTypeId ss = wgsl_elem_scalar(m, arg.type);
    X3dTypeId ds = wgsl_elem_scalar(m, dst_t);

    if (src_cols != dst_cols || ss == X3D_INVALID_ID || ds == X3D_INVALID_ID ||
        ss == m->t_bool || ds == m->t_bool || ss == m->t_f16 || ds == m->t_f16) {
        wgsl_err(P, line, "unsupported bitcast type pair");
        return err_e;
    }

    if ((ss == m->t_i32 && ds == m->t_u32) || (ss == m->t_u32 && ds == m->t_i32)) {
        return wgsl_make_val_expr(wgsl_make_cast(m, dst_t, arg.ir, line), WABS_NONE);
    }

    X3dBuiltinFn fn = X3D_BFN_FLOAT_BITS_TO_UINT;
    if (ss == m->t_f32 && ds == m->t_i32)      fn = X3D_BFN_FLOAT_BITS_TO_INT;
    else if (ss == m->t_f32 && ds == m->t_u32) fn = X3D_BFN_FLOAT_BITS_TO_UINT;
    else if (ss == m->t_i32 && ds == m->t_f32) fn = X3D_BFN_INT_BITS_TO_FLOAT;
    else if (ss == m->t_u32 && ds == m->t_f32) fn = X3D_BFN_UINT_BITS_TO_FLOAT;
    else {
        wgsl_err(P, line, "invalid bitcast types");
        return err_e;
    }
    return wgsl_make_builtin_call(P, fn, dst_t, &arg.ir, 1u, line);
}

static bool wgsl_coerce_float_like(WgslParser *P, WgslExpr *e)
{
    X3dIrModule *m = P->m;
    if (e->abs_kind == WABS_INT) {
        if (e->type < m->type_count && m->types[e->type].kind == X3D_TYPE_VEC) {
            return wgsl_coerce_to(P, e, x3d_ir_type_vec(m, m->t_f32, m->types[e->type].cols));
        }
        return wgsl_coerce_to(P, e, m->t_f32);
    }
    wgsl_materialize(e);
    return wgsl_is_float_or_fvec(m, e->type);
}

static WgslExpr wgsl_build_builtin_call(WgslParser *P, const char *name, size_t nlen,
                                        WgslExpr *args, uint32_t argc, uint32_t line)
{
    X3dIrModule *m = P->m;
    WgslExpr err_e = wgsl_make_val_expr(NULL, WABS_NONE);

#define NAME_IS(lit) (nlen == (sizeof(lit) - 1u) && memcmp(name, (lit), sizeof(lit) - 1u) == 0)

    /* 0-argument synchronization barriers */
    if (NAME_IS("workgroupBarrier")) {
        if (argc != 0u) { wgsl_err(P, line, "workgroupBarrier() takes 0 arguments"); return err_e; }
        return wgsl_make_builtin_call(P, X3D_BFN_WORKGROUP_BARRIER, m->t_void, NULL, 0u, line);
    }
    if (NAME_IS("storageBarrier") || NAME_IS("textureBarrier")) {
        if (argc != 0u) { wgsl_err(P, line, "%.*s() takes 0 arguments", (int)nlen, name); return err_e; }
        return wgsl_make_builtin_call(P, X3D_BFN_STORAGE_BARRIER, m->t_void, NULL, 0u, line);
    }

    /* Pointer-taking builtins: arrayLength & atomics */
    if (NAME_IS("arrayLength")) {
        if (argc != 1u || !args[0].is_ptr_ref || !args[0].ir || args[0].type >= m->type_count) {
            wgsl_err(P, line, "arrayLength expects &runtime_array pointer");
            return err_e;
        }
        X3dIrTypeKind pk = m->types[args[0].type].kind;
        if (pk != X3D_TYPE_RUNTIME_ARRAY && pk != X3D_TYPE_ARRAY) {
            wgsl_err(P, line, "arrayLength argument must point to an array");
            return err_e;
        }
        return wgsl_make_builtin_call(P, X3D_BFN_ARRAY_LENGTH, m->t_u32, &args[0].ir, 1u, line);
    }

    if (nlen >= 8u && memcmp(name, "atomic", 6u) == 0) {
        X3dBuiltinFn afn = X3D_BFN_ATOMIC_ADD;
        uint32_t need_argc = 2u;
        bool ret_void = false;
        if (NAME_IS("atomicLoad"))          { afn = X3D_BFN_ATOMIC_LOAD; need_argc = 1u; }
        else if (NAME_IS("atomicStore"))    { afn = X3D_BFN_ATOMIC_STORE; ret_void = true; }
        else if (NAME_IS("atomicAdd"))      { afn = X3D_BFN_ATOMIC_ADD; }
        else if (NAME_IS("atomicSub"))      { afn = X3D_BFN_ATOMIC_SUB; }
        else if (NAME_IS("atomicMax"))      { afn = X3D_BFN_ATOMIC_MAX; }
        else if (NAME_IS("atomicMin"))      { afn = X3D_BFN_ATOMIC_MIN; }
        else if (NAME_IS("atomicAnd"))      { afn = X3D_BFN_ATOMIC_AND; }
        else if (NAME_IS("atomicOr"))       { afn = X3D_BFN_ATOMIC_OR; }
        else if (NAME_IS("atomicXor"))      { afn = X3D_BFN_ATOMIC_XOR; }
        else if (NAME_IS("atomicExchange")) { afn = X3D_BFN_ATOMIC_EXCHANGE; }
        else {
            wgsl_err(P, line, "unsupported atomic builtin '%.*s'", (int)nlen, name);
            return err_e;
        }
        if (argc != need_argc || !args[0].is_ptr_ref || !args[0].ir ||
            args[0].type >= m->type_count || m->types[args[0].type].kind != X3D_TYPE_ATOMIC) {
            wgsl_err(P, line, "%.*s expects pointer to atomic<u32|i32>", (int)nlen, name);
            return err_e;
        }
        if (afn != X3D_BFN_ATOMIC_LOAD && args[0].read_only) {
            wgsl_err(P, line, "cannot mutate read-only atomic storage");
            return err_e;
        }
        X3dTypeId elem_t = m->types[args[0].type].elem_type;
        X3dIrExpr *ir_args[2];
        ir_args[0] = args[0].ir;
        if (need_argc == 2u) {
            if (!wgsl_coerce_to(P, &args[1], elem_t)) {
                wgsl_err(P, line, "%.*s value type does not match atomic base type", (int)nlen, name);
                return err_e;
            }
            ir_args[1] = args[1].ir;
        }
        return wgsl_make_builtin_call(P, afn, ret_void ? m->t_void : elem_t, ir_args, need_argc, line);
    }

    /* Non-pointer builtins must not receive raw pointer refs */
    for (uint32_t i = 0u; i < argc; ++i) {
        if (!args[i].ir || args[i].is_ptr_ref) {
            wgsl_err(P, line, "unexpected pointer argument %u to '%.*s'", i, (int)nlen, name);
            return err_e;
        }
    }

    /* Texture builtins */
    if (nlen >= 11u && memcmp(name, "texture", 7u) == 0) {
        if (argc < 1u || args[0].type >= m->type_count || m->types[args[0].type].kind != X3D_TYPE_TEXTURE) {
            wgsl_err(P, line, "'%.*s' first argument must be a texture", (int)nlen, name);
            return err_e;
        }
        X3dIrType tex_ty = m->types[args[0].type];
        X3dIrExpr *targs[8];
        if (argc > 8u) { wgsl_err(P, line, "too many arguments to '%.*s'", (int)nlen, name); return err_e; }
        for (uint32_t i = 0u; i < argc; ++i) {
            wgsl_materialize(&args[i]);
            targs[i] = args[i].ir;
        }

        if (NAME_IS("textureDimensions")) {
            if (argc < 1u || argc > 2u) {
                wgsl_err(P, line, "textureDimensions expects 1 or 2 arguments");
                return err_e;
            }
            uint8_t dcols = (tex_ty.tex_dim == X3D_TEX_DIM_3D) ? 3u : 2u;
            return wgsl_make_builtin_call(P, X3D_BFN_TEX_SIZE, x3d_ir_type_vec(m, m->t_u32, dcols), targs, argc, line);
        }
        if (NAME_IS("textureStore")) {
            if (!tex_ty.is_storage_tex || argc < 3u || argc > 4u) {
                wgsl_err(P, line, "invalid textureStore call");
                return err_e;
            }
            X3dTypeId val_vt = x3d_ir_type_vec(m, tex_ty.elem_type, 4u);
            if (!wgsl_coerce_to(P, &args[argc - 1u], val_vt)) {
                wgsl_err(P, line, "textureStore texel value must be vec4 of storage scalar type");
                return err_e;
            }
            targs[argc - 1u] = args[argc - 1u].ir;
            return wgsl_make_builtin_call(P, X3D_BFN_TEX_STORE, m->t_void, targs, argc, line);
        }
        if (NAME_IS("textureLoad")) {
            if (argc < 2u || argc > 4u) {
                wgsl_err(P, line, "invalid textureLoad argument count");
                return err_e;
            }
            X3dTypeId ret_t = tex_ty.is_depth_tex ? m->t_f32 : x3d_ir_type_vec(m, tex_ty.elem_type, 4u);
            return wgsl_make_builtin_call(P, X3D_BFN_TEX_FETCH, ret_t, targs, argc, line);
        }

        /* Sampling operations require a sampler as argument 1 */
        if (argc < 3u || args[1].type >= m->type_count || m->types[args[1].type].kind != X3D_TYPE_SAMPLER) {
            wgsl_err(P, line, "'%.*s' expects a sampler as second argument", (int)nlen, name);
            return err_e;
        }
        X3dTypeId sample_ret = tex_ty.is_depth_tex ? m->t_f32 : x3d_ir_type_vec(m, tex_ty.elem_type, 4u);

        if (NAME_IS("textureSample")) {
            return wgsl_make_builtin_call(P, X3D_BFN_TEX_SAMPLE, sample_ret, targs, argc, line);
        }
        if (NAME_IS("textureSampleBias")) {
            if (argc < 4u) { wgsl_err(P, line, "textureSampleBias requires bias argument"); return err_e; }
            return wgsl_make_builtin_call(P, X3D_BFN_TEX_SAMPLE_BIAS, sample_ret, targs, argc, line);
        }
        if (NAME_IS("textureSampleLevel")) {
            if (argc < 4u) { wgsl_err(P, line, "textureSampleLevel requires level argument"); return err_e; }
            uint32_t lvl_idx = (tex_ty.tex_dim == X3D_TEX_DIM_2D_ARRAY) ? 4u : 3u;
            if (lvl_idx < argc && args[lvl_idx].type != m->t_f32) {
                targs[lvl_idx] = wgsl_make_cast(m, m->t_f32, targs[lvl_idx], line);
            }
            return wgsl_make_builtin_call(P, X3D_BFN_TEX_SAMPLE_LOD, sample_ret, targs, argc, line);
        }
        if (NAME_IS("textureSampleGrad")) {
            if (argc < 5u) { wgsl_err(P, line, "textureSampleGrad requires ddx and ddy arguments"); return err_e; }
            return wgsl_make_builtin_call(P, X3D_BFN_TEX_SAMPLE_GRAD, sample_ret, targs, argc, line);
        }
        if (NAME_IS("textureSampleCompare")) {
            if (argc < 4u) { wgsl_err(P, line, "textureSampleCompare requires depth_ref argument"); return err_e; }
            return wgsl_make_builtin_call(P, X3D_BFN_TEX_SAMPLE_CMP, m->t_f32, targs, argc, line);
        }
        if (NAME_IS("textureSampleCompareLevel")) {
            if (argc < 4u) { wgsl_err(P, line, "textureSampleCompareLevel requires depth_ref argument"); return err_e; }
            return wgsl_make_builtin_call(P, X3D_BFN_TEX_SAMPLE_CMP_LOD, m->t_f32, targs, argc, line);
        }
    }

    /* Unary float/vec builtins */
    X3dBuiltinFn u_ffn = (X3dBuiltinFn)UINT32_MAX;
    if (NAME_IS("sin"))              u_ffn = X3D_BFN_SIN;
    else if (NAME_IS("cos"))         u_ffn = X3D_BFN_COS;
    else if (NAME_IS("tan"))         u_ffn = X3D_BFN_TAN;
    else if (NAME_IS("asin"))        u_ffn = X3D_BFN_ASIN;
    else if (NAME_IS("acos"))        u_ffn = X3D_BFN_ACOS;
    else if (NAME_IS("atan"))        u_ffn = X3D_BFN_ATAN;
    else if (NAME_IS("sinh"))        u_ffn = X3D_BFN_SINH;
    else if (NAME_IS("cosh"))        u_ffn = X3D_BFN_COSH;
    else if (NAME_IS("tanh"))        u_ffn = X3D_BFN_TANH;
    else if (NAME_IS("asinh"))       u_ffn = X3D_BFN_ASINH;
    else if (NAME_IS("acosh"))       u_ffn = X3D_BFN_ACOSH;
    else if (NAME_IS("atanh"))       u_ffn = X3D_BFN_ATANH;
    else if (NAME_IS("radians"))     u_ffn = X3D_BFN_RADIANS;
    else if (NAME_IS("degrees"))     u_ffn = X3D_BFN_DEGREES;
    else if (NAME_IS("exp"))         u_ffn = X3D_BFN_EXP;
    else if (NAME_IS("log"))         u_ffn = X3D_BFN_LOG;
    else if (NAME_IS("exp2"))        u_ffn = X3D_BFN_EXP2;
    else if (NAME_IS("log2"))        u_ffn = X3D_BFN_LOG2;
    else if (NAME_IS("sqrt"))        u_ffn = X3D_BFN_SQRT;
    else if (NAME_IS("inverseSqrt")) u_ffn = X3D_BFN_INVERSE_SQRT;
    else if (NAME_IS("floor"))       u_ffn = X3D_BFN_FLOOR;
    else if (NAME_IS("trunc"))       u_ffn = X3D_BFN_TRUNC;
    else if (NAME_IS("round"))       u_ffn = X3D_BFN_ROUND;
    else if (NAME_IS("ceil"))        u_ffn = X3D_BFN_CEIL;
    else if (NAME_IS("fract"))       u_ffn = X3D_BFN_FRACT;
    else if (NAME_IS("dpdx") || NAME_IS("dpdxCoarse") || NAME_IS("dpdxFine")) u_ffn = X3D_BFN_DPDX;
    else if (NAME_IS("dpdy") || NAME_IS("dpdyCoarse") || NAME_IS("dpdyFine")) u_ffn = X3D_BFN_DPDY;
    else if (NAME_IS("fwidth") || NAME_IS("fwidthCoarse") || NAME_IS("fwidthFine")) u_ffn = X3D_BFN_FWIDTH;

    if (u_ffn != (X3dBuiltinFn)UINT32_MAX) {
        if (argc != 1u || !wgsl_coerce_float_like(P, &args[0])) {
            wgsl_err(P, line, "'%.*s' expects 1 floating-point scalar or vector argument", (int)nlen, name);
            return err_e;
        }
        return wgsl_make_builtin_call(P, u_ffn, args[0].type, &args[0].ir, 1u, line);
    }

    if (NAME_IS("saturate")) {
        if (argc != 1u || !wgsl_coerce_float_like(P, &args[0])) {
            wgsl_err(P, line, "'saturate' expects 1 floating-point scalar or vector argument");
            return err_e;
        }
        X3dTypeId t = args[0].type;
        X3dTypeId es = wgsl_elem_scalar(m, t);
        X3dIrExpr *zero_e = x3d_ir_zero_expr(m, t, line);
        X3dIrExpr *one_s = x3d_ir_expr_new(m, X3D_EXPR_LIT_FLOAT, es, line);
        if (!zero_e || !one_s) { wgsl_oom(P); return err_e; }
        one_s->u.fval = 1.0f;
        X3dIrExpr *one_e = one_s;
        if (t != es) {
            WgslExpr we_one = wgsl_make_val_expr(one_s, WABS_NONE);
            one_e = wgsl_build_type_construct(P, t, &we_one, 1u, line).ir;
        }
        X3dIrExpr *cargs[3] = { args[0].ir, zero_e, one_e };
        return wgsl_make_builtin_call(P, X3D_BFN_CLAMP, t, cargs, 3u, line);
    }

    if (NAME_IS("abs") || NAME_IS("sign")) {
        if (argc != 1u) { wgsl_err(P, line, "'%.*s' expects 1 argument", (int)nlen, name); return err_e; }
        wgsl_materialize(&args[0]);
        if (!wgsl_is_num_or_nvec(m, args[0].type) ||
            (NAME_IS("sign") && wgsl_elem_scalar(m, args[0].type) == m->t_u32)) {
            wgsl_err(P, line, "invalid argument type to '%.*s'", (int)nlen, name);
            return err_e;
        }
        return wgsl_make_builtin_call(P, NAME_IS("abs") ? X3D_BFN_ABS : X3D_BFN_SIGN,
                                      args[0].type, &args[0].ir, 1u, line);
    }

    /* Binary float/numeric builtins */
    if (NAME_IS("atan2") || NAME_IS("pow") || NAME_IS("step")) {
        if (argc != 2u || !wgsl_unify_pair(P, &args[0], &args[1]) ||
            !wgsl_coerce_float_like(P, &args[0]) || !wgsl_coerce_to(P, &args[1], args[0].type)) {
            wgsl_err(P, line, "'%.*s' expects 2 matching floating-point arguments", (int)nlen, name);
            return err_e;
        }
        X3dBuiltinFn fn = NAME_IS("atan2") ? X3D_BFN_ATAN2 : (NAME_IS("pow") ? X3D_BFN_POW : X3D_BFN_STEP);
        X3dIrExpr *bargs[2] = { args[0].ir, args[1].ir };
        return wgsl_make_builtin_call(P, fn, args[0].type, bargs, 2u, line);
    }

    if (NAME_IS("min") || NAME_IS("max")) {
        if (argc != 2u || !wgsl_unify_pair(P, &args[0], &args[1])) {
            wgsl_err(P, line, "'%.*s' expects 2 matching numeric arguments", (int)nlen, name);
            return err_e;
        }
        wgsl_materialize(&args[0]);
        wgsl_materialize(&args[1]);
        if (!wgsl_is_num_or_nvec(m, args[0].type)) {
            wgsl_err(P, line, "'%.*s' requires numeric arguments", (int)nlen, name);
            return err_e;
        }
        X3dIrExpr *bargs[2] = { args[0].ir, args[1].ir };
        return wgsl_make_builtin_call(P, NAME_IS("min") ? X3D_BFN_MIN : X3D_BFN_MAX, args[0].type, bargs, 2u, line);
    }

    if (NAME_IS("clamp") || NAME_IS("fma") || NAME_IS("smoothstep")) {
        if (argc != 3u || !wgsl_unify_pair(P, &args[0], &args[1]) ||
            !wgsl_unify_pair(P, &args[0], &args[2]) || !wgsl_unify_pair(P, &args[1], &args[2])) {
            wgsl_err(P, line, "'%.*s' expects 3 matching arguments", (int)nlen, name);
            return err_e;
        }
        if (!NAME_IS("clamp")) {
            if (!wgsl_coerce_float_like(P, &args[0]) ||
                !wgsl_coerce_to(P, &args[1], args[0].type) ||
                !wgsl_coerce_to(P, &args[2], args[0].type)) {
                wgsl_err(P, line, "'%.*s' requires floating-point arguments", (int)nlen, name);
                return err_e;
            }
        } else {
            wgsl_materialize(&args[0]);
            if (!wgsl_is_num_or_nvec(m, args[0].type)) {
                wgsl_err(P, line, "'clamp' requires numeric arguments");
                return err_e;
            }
        }
        X3dBuiltinFn fn = NAME_IS("clamp") ? X3D_BFN_CLAMP :
                          (NAME_IS("fma") ? X3D_BFN_FMA : X3D_BFN_SMOOTHSTEP);
        X3dIrExpr *targs[3] = { args[0].ir, args[1].ir, args[2].ir };
        return wgsl_make_builtin_call(P, fn, args[0].type, targs, 3u, line);
    }

    if (NAME_IS("mix")) {
        if (argc != 3u || !wgsl_unify_pair(P, &args[0], &args[1]) ||
            !wgsl_coerce_float_like(P, &args[0]) || !wgsl_coerce_to(P, &args[1], args[0].type)) {
            wgsl_err(P, line, "'mix' expects matching floating-point first two arguments");
            return err_e;
        }
        X3dTypeId es = wgsl_elem_scalar(m, args[0].type);
        if (!wgsl_coerce_to(P, &args[2], args[0].type) && !wgsl_coerce_to(P, &args[2], es)) {
            wgsl_err(P, line, "'mix' factor must match operand type or its scalar float element");
            return err_e;
        }
        X3dIrExpr *targs[3] = { args[0].ir, args[1].ir, args[2].ir };
        return wgsl_make_builtin_call(P, X3D_BFN_MIX, args[0].type, targs, 3u, line);
    }

    /* WGSL select(false_val, true_val, cond) -> IR select(cond, true_val, false_val) */
    if (NAME_IS("select")) {
        if (argc != 3u || !wgsl_unify_pair(P, &args[0], &args[1])) {
            wgsl_err(P, line, "'select' expects (false_val, true_val, cond) with matching value types");
            return err_e;
        }
        wgsl_materialize(&args[0]);
        X3dTypeId vt = args[0].type;
        bool cond_ok = (args[2].type == m->t_bool);
        if (!cond_ok && vt < m->type_count && m->types[vt].kind == X3D_TYPE_VEC &&
            args[2].type < m->type_count && m->types[args[2].type].kind == X3D_TYPE_VEC &&
            m->types[args[2].type].elem_type == m->t_bool &&
            m->types[args[2].type].cols == m->types[vt].cols) {
            cond_ok = true;
        }
        if (!cond_ok) {
            wgsl_err(P, line, "'select' condition must be bool or matching vecN<bool>");
            return err_e;
        }
        X3dIrExpr *se = x3d_ir_expr_new(m, X3D_EXPR_SELECT, vt, line);
        if (!se) { wgsl_oom(P); return err_e; }
        se->u.select.cond = args[2].ir;
        se->u.select.then_e = args[1].ir;
        se->u.select.else_e = args[0].ir;
        return wgsl_make_val_expr(se, WABS_NONE);
    }

    /* Geometric & matrix builtins */
    if (NAME_IS("length")) {
        if (argc != 1u || !wgsl_coerce_float_like(P, &args[0])) {
            wgsl_err(P, line, "'length' expects floating-point scalar or vector");
            return err_e;
        }
        return wgsl_make_builtin_call(P, X3D_BFN_LENGTH, wgsl_elem_scalar(m, args[0].type), &args[0].ir, 1u, line);
    }
    if (NAME_IS("distance")) {
        if (argc != 2u || !wgsl_unify_pair(P, &args[0], &args[1]) ||
            !wgsl_coerce_float_like(P, &args[0]) || !wgsl_coerce_to(P, &args[1], args[0].type)) {
            wgsl_err(P, line, "'distance' expects 2 matching floating-point arguments");
            return err_e;
        }
        X3dIrExpr *bargs[2] = { args[0].ir, args[1].ir };
        return wgsl_make_builtin_call(P, X3D_BFN_DISTANCE, wgsl_elem_scalar(m, args[0].type), bargs, 2u, line);
    }
    if (NAME_IS("dot")) {
        if (argc != 2u || !wgsl_unify_pair(P, &args[0], &args[1])) {
            wgsl_err(P, line, "'dot' expects 2 matching vector arguments");
            return err_e;
        }
        wgsl_materialize(&args[0]);
        if (args[0].type >= m->type_count || m->types[args[0].type].kind != X3D_TYPE_VEC ||
            !wgsl_is_num_or_nvec(m, args[0].type)) {
            wgsl_err(P, line, "'dot' requires numeric vector arguments");
            return err_e;
        }
        X3dTypeId es = m->types[args[0].type].elem_type;
        if (wgsl_is_int_scalar(m, es)) {
            uint8_t cols = m->types[args[0].type].cols;
            X3dIrExpr *acc = NULL;
            for (uint8_t c = 0u; c < cols; ++c) {
                X3dIrExpr *la = x3d_ir_expr_new(m, X3D_EXPR_SWIZZLE, es, line);
                X3dIrExpr *rb = x3d_ir_expr_new(m, X3D_EXPR_SWIZZLE, es, line);
                X3dIrExpr *pr = x3d_ir_expr_new(m, X3D_EXPR_BINARY, es, line);
                if (!la || !rb || !pr) { wgsl_oom(P); return err_e; }
                la->u.swizzle.base = (c == 0u) ? args[0].ir : wgsl_clone_expr(m, args[0].ir);
                la->u.swizzle.comps[0] = c; la->u.swizzle.len = 1u;
                rb->u.swizzle.base = (c == 0u) ? args[1].ir : wgsl_clone_expr(m, args[1].ir);
                rb->u.swizzle.comps[0] = c; rb->u.swizzle.len = 1u;
                pr->u.binary.op = X3D_BIN_MUL; pr->u.binary.lhs = la; pr->u.binary.rhs = rb;
                if (!acc) {
                    acc = pr;
                } else {
                    X3dIrExpr *sm = x3d_ir_expr_new(m, X3D_EXPR_BINARY, es, line);
                    if (!sm) { wgsl_oom(P); return err_e; }
                    sm->u.binary.op = X3D_BIN_ADD; sm->u.binary.lhs = acc; sm->u.binary.rhs = pr;
                    acc = sm;
                }
            }
            return wgsl_make_val_expr(acc, WABS_NONE);
        }
        X3dIrExpr *bargs[2] = { args[0].ir, args[1].ir };
        return wgsl_make_builtin_call(P, X3D_BFN_DOT, es, bargs, 2u, line);
    }
    if (NAME_IS("cross")) {
        if (argc != 2u || !wgsl_unify_pair(P, &args[0], &args[1]) ||
            !wgsl_coerce_float_like(P, &args[0]) || !wgsl_coerce_to(P, &args[1], args[0].type) ||
            m->types[args[0].type].kind != X3D_TYPE_VEC || m->types[args[0].type].cols != 3u) {
            wgsl_err(P, line, "'cross' expects two vec3 floating-point arguments");
            return err_e;
        }
        X3dIrExpr *bargs[2] = { args[0].ir, args[1].ir };
        return wgsl_make_builtin_call(P, X3D_BFN_CROSS, args[0].type, bargs, 2u, line);
    }
    if (NAME_IS("normalize")) {
        if (argc != 1u || !wgsl_coerce_float_like(P, &args[0]) ||
            m->types[args[0].type].kind != X3D_TYPE_VEC) {
            wgsl_err(P, line, "'normalize' expects a floating-point vector");
            return err_e;
        }
        return wgsl_make_builtin_call(P, X3D_BFN_NORMALIZE, args[0].type, &args[0].ir, 1u, line);
    }
    if (NAME_IS("reflect")) {
        if (argc != 2u || !wgsl_unify_pair(P, &args[0], &args[1]) ||
            !wgsl_coerce_float_like(P, &args[0]) || !wgsl_coerce_to(P, &args[1], args[0].type) ||
            m->types[args[0].type].kind != X3D_TYPE_VEC) {
            wgsl_err(P, line, "'reflect' expects 2 matching floating-point vectors");
            return err_e;
        }
        X3dIrExpr *bargs[2] = { args[0].ir, args[1].ir };
        return wgsl_make_builtin_call(P, X3D_BFN_REFLECT, args[0].type, bargs, 2u, line);
    }
    if (NAME_IS("faceForward")) {
        if (argc != 3u || !wgsl_unify_pair(P, &args[0], &args[1]) ||
            !wgsl_unify_pair(P, &args[0], &args[2]) || !wgsl_coerce_float_like(P, &args[0]) ||
            !wgsl_coerce_to(P, &args[1], args[0].type) || !wgsl_coerce_to(P, &args[2], args[0].type) ||
            m->types[args[0].type].kind != X3D_TYPE_VEC) {
            wgsl_err(P, line, "'faceForward' expects 3 matching floating-point vectors");
            return err_e;
        }
        X3dIrExpr *targs[3] = { args[0].ir, args[1].ir, args[2].ir };
        return wgsl_make_builtin_call(P, X3D_BFN_FACEFORWARD, args[0].type, targs, 3u, line);
    }
    if (NAME_IS("refract")) {
        if (argc != 3u || !wgsl_unify_pair(P, &args[0], &args[1]) ||
            !wgsl_coerce_float_like(P, &args[0]) || !wgsl_coerce_to(P, &args[1], args[0].type) ||
            m->types[args[0].type].kind != X3D_TYPE_VEC ||
            !wgsl_coerce_to(P, &args[2], m->types[args[0].type].elem_type)) {
            wgsl_err(P, line, "'refract' expects (vecN, vecN, scalar)");
            return err_e;
        }
        X3dIrExpr *targs[3] = { args[0].ir, args[1].ir, args[2].ir };
        return wgsl_make_builtin_call(P, X3D_BFN_REFRACT, args[0].type, targs, 3u, line);
    }
    if (NAME_IS("transpose")) {
        if (argc != 1u || args[0].type >= m->type_count || m->types[args[0].type].kind != X3D_TYPE_MAT) {
            wgsl_err(P, line, "'transpose' expects a matrix argument");
            return err_e;
        }
        X3dIrType mt = m->types[args[0].type];
        uint8_t tmp_c = mt.cols; mt.cols = mt.rows; mt.rows = tmp_c;
        X3dTypeId rt = x3d_ir_add_type(m, &mt);
        return wgsl_make_builtin_call(P, X3D_BFN_TRANSPOSE, rt, &args[0].ir, 1u, line);
    }
    if (NAME_IS("determinant")) {
        if (argc != 1u || args[0].type >= m->type_count || m->types[args[0].type].kind != X3D_TYPE_MAT ||
            m->types[args[0].type].cols != m->types[args[0].type].rows) {
            wgsl_err(P, line, "'determinant' expects a square matrix");
            return err_e;
        }
        return wgsl_make_builtin_call(P, X3D_BFN_DETERMINANT, m->types[args[0].type].elem_type, &args[0].ir, 1u, line);
    }

    /* Logical all/any */
    if (NAME_IS("all") || NAME_IS("any")) {
        if (argc != 1u) { wgsl_err(P, line, "'%.*s' expects 1 argument", (int)nlen, name); return err_e; }
        if (args[0].type == m->t_bool) return args[0];
        if (args[0].type < m->type_count && m->types[args[0].type].kind == X3D_TYPE_VEC &&
            m->types[args[0].type].elem_type == m->t_bool) {
            return wgsl_make_builtin_call(P, NAME_IS("all") ? X3D_BFN_ALL : X3D_BFN_ANY,
                                          m->t_bool, &args[0].ir, 1u, line);
        }
        wgsl_err(P, line, "'%.*s' requires bool or vecN<bool>", (int)nlen, name);
        return err_e;
    }

    /* Data packing & unpacking */
    if (NAME_IS("pack2x16float") && argc == 1u && wgsl_coerce_to(P, &args[0], x3d_ir_type_vec(m, m->t_f32, 2u))) {
        return wgsl_make_builtin_call(P, X3D_BFN_PACK_HALF_2X16, m->t_u32, &args[0].ir, 1u, line);
    }
    if (NAME_IS("unpack2x16float") && argc == 1u && wgsl_coerce_to(P, &args[0], m->t_u32)) {
        return wgsl_make_builtin_call(P, X3D_BFN_UNPACK_HALF_2X16, x3d_ir_type_vec(m, m->t_f32, 2u), &args[0].ir, 1u, line);
    }
    if (NAME_IS("pack4x8unorm") && argc == 1u && wgsl_coerce_to(P, &args[0], x3d_ir_type_vec(m, m->t_f32, 4u))) {
        return wgsl_make_builtin_call(P, X3D_BFN_PACK_UNORM_4X8, m->t_u32, &args[0].ir, 1u, line);
    }
    if (NAME_IS("unpack4x8unorm") && argc == 1u && wgsl_coerce_to(P, &args[0], m->t_u32)) {
        return wgsl_make_builtin_call(P, X3D_BFN_UNPACK_UNORM_4X8, x3d_ir_type_vec(m, m->t_f32, 4u), &args[0].ir, 1u, line);
    }
    if (NAME_IS("pack4x8snorm") && argc == 1u && wgsl_coerce_to(P, &args[0], x3d_ir_type_vec(m, m->t_f32, 4u))) {
        return wgsl_make_builtin_call(P, X3D_BFN_PACK_SNORM_4X8, m->t_u32, &args[0].ir, 1u, line);
    }
    if (NAME_IS("unpack4x8snorm") && argc == 1u && wgsl_coerce_to(P, &args[0], m->t_u32)) {
        return wgsl_make_builtin_call(P, X3D_BFN_UNPACK_SNORM_4X8, x3d_ir_type_vec(m, m->t_f32, 4u), &args[0].ir, 1u, line);
    }

#undef NAME_IS
    wgsl_err(P, line, "unknown function or invalid arguments for '%.*s'", (int)nlen, name);
    return err_e;
}

/* ========================================================================== *
 * User Function Calls & WGSL Expression Parser                               *
 * ========================================================================== */

static WgslExpr wgsl_parse_expr(WgslParser *P);

static bool wgsl_parse_call_args(WgslParser *P, WgslExpr **out_args, uint32_t *out_argc)
{
    *out_args = NULL;
    *out_argc = 0u;
    if (!expect_kind(P, WTOK_LPAREN, "'('")) return false;
    uint32_t cap = 0u, count = 0u;
    WgslExpr *arr = NULL;
    while (cur_tok(P)->kind != WTOK_RPAREN && cur_tok(P)->kind != WTOK_EOF) {
        WgslExpr a = wgsl_parse_expr(P);
        if (!a.ir) return false;
        if (count >= cap) {
            uint32_t ncap = cap ? cap * 2u : 8u;
            WgslExpr *na = (WgslExpr *)x3d_arena_alloc(
                P->m->arena, (size_t)ncap * sizeof(WgslExpr), _Alignof(WgslExpr));
            if (!na) { wgsl_oom(P); return false; }
            if (count && arr) memcpy(na, arr, (size_t)count * sizeof(WgslExpr));
            arr = na;
            cap = ncap;
        }
        arr[count++] = a;
        if (!match_kind(P, WTOK_COMMA)) break;
    }
    if (!expect_kind(P, WTOK_RPAREN, "')'")) return false;
    *out_args = arr;
    *out_argc = count;
    return true;
}

static WgslExpr wgsl_build_user_call(WgslParser *P, uint32_t fn_idx,
                                     WgslExpr *args, uint32_t argc, uint32_t line)
{
    WgslExpr err_e = wgsl_make_val_expr(NULL, WABS_NONE);
    WgslFuncDecl *fn = &P->funcs[fn_idx];
    if (fn->fn_attrs.has_stage) {
        wgsl_err(P, line, "entry point function '%s' cannot be called", fn->name ? fn->name : "");
        return err_e;
    }
    if (argc != fn->param_count) {
        wgsl_err(P, line, "function '%s' expects %u arguments, got %u",
                 fn->name ? fn->name : "", fn->param_count, argc);
        return err_e;
    }
    if (P->cur_func_idx < P->func_count && P->call_adj) {
        P->call_adj[(size_t)P->cur_func_idx * P->func_count + fn_idx] = 1u;
    }

    X3dIrExpr **ir_args = NULL;
    if (argc > 0u) {
        ir_args = (X3dIrExpr **)x3d_arena_alloc(
            P->m->arena, (size_t)argc * sizeof(X3dIrExpr *), _Alignof(X3dIrExpr *));
        if (!ir_args) { wgsl_oom(P); return err_e; }
    }

    for (uint32_t i = 0u; i < argc; ++i) {
        const WgslParamDecl *pd = &fn->params[i];
        if (pd->is_ptr_param) {
            if (!args[i].is_ptr_ref || !args[i].ir ||
                args[i].addr_space != pd->ptr_storage ||
                !x3d_ir_type_equals(P->m, args[i].type, pd->lowered_type)) {
                wgsl_err(P, line, "pointer argument %u to '%s' does not match parameter ptr type",
                         i, fn->name ? fn->name : "");
                return err_e;
            }
            if (!pd->ptr_read_only && args[i].read_only) {
                wgsl_err(P, line, "cannot pass read-only pointer to read_write parameter %u of '%s'",
                         i, fn->name ? fn->name : "");
                return err_e;
            }
            ir_args[i] = args[i].ir;
        } else {
            if (!wgsl_coerce_to(P, &args[i], pd->lowered_type)) {
                wgsl_err(P, line, "argument %u type mismatch in call to '%s'",
                         i, fn->name ? fn->name : "");
                return err_e;
            }
            ir_args[i] = args[i].ir;
        }
    }

    X3dIrExpr *ce = x3d_ir_expr_new(P->m, X3D_EXPR_CALL_FUNC, fn->orig_ret_type, line);
    if (!ce) { wgsl_oom(P); return err_e; }
    ce->u.call_func.func_id = (X3dFuncId)fn_idx; /* Remapped to final X3dFuncId at module commit */
    ce->u.call_func.args = ir_args;
    ce->u.call_func.arg_count = argc;
    return wgsl_make_val_expr(ce, WABS_NONE);
}

static bool wgsl_is_template_ctor_kw(const WgslToken *t)
{
    if (t->kind != WTOK_IDENT) return false;
    if (tok_eq(t, "array")) return true;
    if (t->len == 4u && memcmp(t->text, "vec", 3u) == 0 && t->text[3] >= '2' && t->text[3] <= '4') return true;
    if (t->len == 6u && memcmp(t->text, "mat", 3u) == 0 &&
        t->text[3] >= '2' && t->text[3] <= '4' && t->text[4] == 'x' &&
        t->text[5] >= '2' && t->text[5] <= '4') return true;
    return false;
}

static WgslExpr wgsl_parse_primary(WgslParser *P)
{
    X3dIrModule *m = P->m;
    WgslToken *t = cur_tok(P);
    WgslExpr err_e = wgsl_make_val_expr(NULL, WABS_NONE);

    if (t->kind == WTOK_LPAREN) {
        adv_tok(P);
        WgslExpr inner = wgsl_parse_expr(P);
        if (!inner.ir) return err_e;
        if (!expect_kind(P, WTOK_RPAREN, "')'")) return err_e;
        return inner;
    }

    if (t->kind == WTOK_INT_LIT) {
        adv_tok(P);
        if (t->num_suffix == 'u') {
            X3dIrExpr *e = x3d_ir_expr_new(m, X3D_EXPR_LIT_UINT, m->t_u32, t->line);
            if (!e) { wgsl_oom(P); return err_e; }
            e->u.uval = (uint32_t)t->val.u64;
            return wgsl_make_val_expr(e, WABS_NONE);
        }
        if (t->num_suffix == 'i') {
            X3dIrExpr *e = x3d_ir_expr_new(m, X3D_EXPR_LIT_INT, m->t_i32, t->line);
            if (!e) { wgsl_oom(P); return err_e; }
            e->u.ival = (int32_t)t->val.u64;
            return wgsl_make_val_expr(e, WABS_NONE);
        }
        X3dIrExpr *e = x3d_ir_expr_new(m, X3D_EXPR_LIT_INT, m->t_i32, t->line);
        if (!e) { wgsl_oom(P); return err_e; }
        e->u.ival = (int32_t)t->val.u64;
        return wgsl_make_val_expr(e, WABS_INT);
    }

    if (t->kind == WTOK_FLOAT_LIT) {
        adv_tok(P);
        X3dTypeId ft = (t->num_suffix == 'h') ? m->t_f16 : m->t_f32;
        WgslAbsKind ak = (t->num_suffix == 0u) ? WABS_FLOAT : WABS_NONE;
        X3dIrExpr *e = x3d_ir_expr_new(m, X3D_EXPR_LIT_FLOAT, ft, t->line);
        if (!e) { wgsl_oom(P); return err_e; }
        e->u.fval = (float)t->val.f64;
        return wgsl_make_val_expr(e, ak);
    }

    if (t->kind == WTOK_IDENT) {
        if (tok_eq(t, "true") || tok_eq(t, "false")) {
            bool bv = tok_eq(t, "true");
            adv_tok(P);
            X3dIrExpr *e = x3d_ir_expr_new(m, X3D_EXPR_LIT_BOOL, m->t_bool, t->line);
            if (!e) { wgsl_oom(P); return err_e; }
            e->u.bval = bv;
            return wgsl_make_val_expr(e, WABS_NONE);
        }

        /* bitcast<T>(expr) */
        if (tok_eq(t, "bitcast") && peek_tok_at(P, 1u)->kind == WTOK_LT) {
            uint32_t ln = t->line;
            adv_tok(P);
            adv_tok(P); /* < */
            X3dTypeId dst_t = wgsl_parse_type(P);
            if (dst_t == X3D_INVALID_ID || !expect_template_gt(P)) return err_e;
            WgslExpr *args = NULL;
            uint32_t argc = 0u;
            if (!wgsl_parse_call_args(P, &args, &argc)) return err_e;
            if (argc != 1u) {
                wgsl_err(P, ln, "bitcast<T> expects exactly 1 argument");
                return err_e;
            }
            return wgsl_build_bitcast(P, dst_t, args[0], ln);
        }

        /* Template type constructor: vecN<T>(...), matCxR<T>(...), array<T, N>(...) */
        if (wgsl_is_template_ctor_kw(t) && peek_tok_at(P, 1u)->kind == WTOK_LT) {
            uint32_t ln = t->line;
            X3dTypeId ct = wgsl_parse_type(P);
            if (ct == X3D_INVALID_ID) return err_e;
            WgslExpr *args = NULL;
            uint32_t argc = 0u;
            if (!wgsl_parse_call_args(P, &args, &argc)) return err_e;
            return wgsl_build_type_construct(P, ct, args, argc, ln);
        }

        /* Call or non-template constructor: ident(...) */
        if (peek_tok_at(P, 1u)->kind == WTOK_LPAREN) {
            WgslToken *id_tok = adv_tok(P);
            WgslExpr *args = NULL;
            uint32_t argc = 0u;
            if (!wgsl_parse_call_args(P, &args, &argc)) return err_e;

            X3dTypeId ct = wgsl_find_alias(P, id_tok->text, id_tok->len);
            if (ct == X3D_INVALID_ID) {
                const WgslStructMeta *sm = wgsl_find_struct(P, id_tok->text, id_tok->len);
                if (sm) ct = sm->type_id;
            }
            if (ct == X3D_INVALID_ID) {
                ct = wgsl_try_predeclared_type_ident(m, id_tok->text, id_tok->len);
            }
            if (ct != X3D_INVALID_ID) {
                return wgsl_build_type_construct(P, ct, args, argc, id_tok->line);
            }
            if (wgsl_is_template_ctor_kw(id_tok)) {
                return wgsl_build_inferred_construct(P, id_tok->text, id_tok->len, args, argc, id_tok->line);
            }
            int32_t fn_idx = wgsl_find_func(P, id_tok->text, id_tok->len);
            if (fn_idx >= 0) {
                return wgsl_build_user_call(P, (uint32_t)fn_idx, args, argc, id_tok->line);
            }
            return wgsl_build_builtin_call(P, id_tok->text, id_tok->len, args, argc, id_tok->line);
        }

        /* Variable / constant symbol lookup */
        WgslSym *sym = wgsl_find_sym(P, t->text, t->len);
        if (!sym) {
            wgsl_err(P, t->line, "undeclared identifier '%.*s'", (int)t->len, t->text);
            return err_e;
        }
        adv_tok(P);

        if (sym->kind == WSYM_CONST_SCALAR) {
            const WgslConstVal *cv = &sym->cval;
            X3dIrExpr *e = NULL;
            if (cv->type == m->t_bool) {
                e = x3d_ir_expr_new(m, X3D_EXPR_LIT_BOOL, m->t_bool, t->line);
                if (e) e->u.bval = cv->u.b;
            } else if (cv->type == m->t_u32) {
                e = x3d_ir_expr_new(m, X3D_EXPR_LIT_UINT, m->t_u32, t->line);
                if (e) e->u.uval = (uint32_t)cv->u.u64;
            } else if (cv->abs_kind == WABS_FLOAT || cv->type == m->t_f32 || cv->type == m->t_f16) {
                e = x3d_ir_expr_new(m, X3D_EXPR_LIT_FLOAT, cv->type, t->line);
                if (e) e->u.fval = (float)cv->u.f64;
            } else {
                e = x3d_ir_expr_new(m, X3D_EXPR_LIT_INT, m->t_i32, t->line);
                if (e) e->u.ival = (int32_t)cv->u.i64;
            }
            if (!e) { wgsl_oom(P); return err_e; }
            return wgsl_make_val_expr(e, cv->abs_kind);
        }

        if (sym->kind == WSYM_ENTRY_IN_STRUCT) {
            const X3dIrType *sty = &m->types[sym->type];
            if (cur_tok(P)->kind == WTOK_DOT && peek_tok_at(P, 1u)->kind == WTOK_IDENT) {
                adv_tok(P); /* . */
                WgslToken *ft = adv_tok(P);
                for (uint32_t fi = 0u; fi < sty->field_count; ++fi) {
                    const char *fn = sty->fields[fi].name;
                    if (fn && strlen(fn) == ft->len && memcmp(fn, ft->text, ft->len) == 0) {
                        X3dVarId gvid = sym->field_vars[fi];
                        X3dIrExpr *ve = x3d_ir_expr_new(m, X3D_EXPR_VAR, m->vars[gvid].type, ft->line);
                        if (!ve) { wgsl_oom(P); return err_e; }
                        ve->u.var_id = gvid;
                        WgslExpr re = wgsl_make_val_expr(ve, WABS_NONE);
                        re.read_only = true;
                        re.addr_space = X3D_STORAGE_STAGE_IN;
                        return re;
                    }
                }
                wgsl_err(P, ft->line, "struct '%s' has no member '%.*s'",
                         sty->struct_name ? sty->struct_name : "", (int)ft->len, ft->text);
                return err_e;
            }
            /* Whole-struct value read: reconstruct from lowered STAGE_IN globals */
            X3dIrExpr **fargs = (X3dIrExpr **)x3d_arena_alloc(
                m->arena, (size_t)sym->field_count * sizeof(X3dIrExpr *), _Alignof(X3dIrExpr *));
            if (!fargs) { wgsl_oom(P); return err_e; }
            for (uint32_t fi = 0u; fi < sym->field_count; ++fi) {
                X3dVarId gvid = sym->field_vars[fi];
                X3dIrExpr *ve = x3d_ir_expr_new(m, X3D_EXPR_VAR, m->vars[gvid].type, t->line);
                if (!ve) { wgsl_oom(P); return err_e; }
                ve->u.var_id = gvid;
                fargs[fi] = ve;
            }
            X3dIrExpr *ce = x3d_ir_expr_new(m, X3D_EXPR_CONSTRUCT, sym->type, t->line);
            if (!ce) { wgsl_oom(P); return err_e; }
            ce->u.construct.args = fargs;
            ce->u.construct.arg_count = sym->field_count;
            return wgsl_make_val_expr(ce, WABS_NONE);
        }

        if (sym->kind == WSYM_PTR_LET) {
            WgslExpr pe;
            memset(&pe, 0, sizeof(pe));
            pe.ir = wgsl_clone_expr(m, sym->alias_expr);
            pe.type = sym->pointee_type;
            pe.is_ptr_ref = true;
            pe.is_lvalue = true;
            pe.read_only = sym->read_only;
            pe.addr_space = sym->storage;
            return pe;
        }

        if (sym->kind == WSYM_INOUT_PTR_PARAM) {
            X3dIrExpr *ve = x3d_ir_expr_new(m, X3D_EXPR_VAR, sym->pointee_type, t->line);
            if (!ve) { wgsl_oom(P); return err_e; }
            ve->u.var_id = sym->var_id;
            WgslExpr pe;
            memset(&pe, 0, sizeof(pe));
            pe.ir = ve;
            pe.type = sym->pointee_type;
            pe.is_ptr_ref = true;
            pe.is_lvalue = true;
            pe.read_only = sym->read_only;
            pe.addr_space = sym->storage;
            return pe;
        }

        X3dIrExpr *ve = x3d_ir_expr_new(m, X3D_EXPR_VAR, sym->type, t->line);
        if (!ve) { wgsl_oom(P); return err_e; }
        ve->u.var_id = sym->var_id;
        WgslExpr re = wgsl_make_val_expr(ve, WABS_NONE);
        re.addr_space = sym->storage;
        re.read_only = sym->read_only;
        re.is_lvalue = (sym->storage != X3D_STORAGE_UNIFORM_CONSTANT &&
                        sym->storage != X3D_STORAGE_STAGE_IN &&
                        !m->vars[sym->var_id].is_const);
        return re;
    }

    wgsl_err(P, t->line, "unexpected token '%.*s' in expression", (int)t->len, t->text);
    return err_e;
}

static int swizzle_char_idx(char c, int *out_set)
{
    if (c == 'x') { *out_set = 1; return 0; }
    if (c == 'y') { *out_set = 1; return 1; }
    if (c == 'z') { *out_set = 1; return 2; }
    if (c == 'w') { *out_set = 1; return 3; }
    if (c == 'r') { *out_set = 2; return 0; }
    if (c == 'g') { *out_set = 2; return 1; }
    if (c == 'b') { *out_set = 2; return 2; }
    if (c == 'a') { *out_set = 2; return 3; }
    return -1;
}

static WgslExpr wgsl_parse_postfix(WgslParser *P)
{
    X3dIrModule *m = P->m;
    WgslExpr err_e = wgsl_make_val_expr(NULL, WABS_NONE);
    WgslExpr base = wgsl_parse_primary(P);
    if (!base.ir) return err_e;

    for (;;) {
        if (match_kind(P, WTOK_DOT)) {
            WgslToken *ft = cur_tok(P);
            if (ft->kind != WTOK_IDENT || base.type >= m->type_count) {
                wgsl_err(P, ft->line, "expected member or swizzle name after '.'");
                return err_e;
            }
            adv_tok(P);
            const X3dIrType *bt = &m->types[base.type];

            if (bt->kind == X3D_TYPE_VEC) {
                if (ft->len < 1u || ft->len > 4u) {
                    wgsl_err(P, ft->line, "vector swizzle '%.*s' must have 1..4 components", (int)ft->len, ft->text);
                    return err_e;
                }
                if (base.is_ptr_ref && ft->len > 1u) {
                    wgsl_err(P, ft->line, "cannot form pointer to multi-component vector swizzle");
                    return err_e;
                }
                uint8_t comps[4] = {0};
                int sw_set = 0;
                bool dup_comp = false;
                uint8_t seen_mask = 0u;
                for (uint32_t i = 0u; i < ft->len; ++i) {
                    int cs = 0;
                    int ci = swizzle_char_idx(ft->text[i], &cs);
                    if (ci < 0 || (uint8_t)ci >= bt->cols || (sw_set != 0 && cs != sw_set)) {
                        wgsl_err(P, ft->line, "invalid vector swizzle '%.*s'", (int)ft->len, ft->text);
                        return err_e;
                    }
                    sw_set = cs;
                    comps[i] = (uint8_t)ci;
                    if (seen_mask & (uint8_t)(1u << ci)) dup_comp = true;
                    seen_mask |= (uint8_t)(1u << ci);
                }
                X3dTypeId rt = (ft->len == 1u) ? bt->elem_type : x3d_ir_type_vec(m, bt->elem_type, (uint8_t)ft->len);
                X3dIrExpr *se = x3d_ir_expr_new(m, X3D_EXPR_SWIZZLE, rt, ft->line);
                if (!se) { wgsl_oom(P); return err_e; }
                se->u.swizzle.base = base.ir;
                memcpy(se->u.swizzle.comps, comps, 4u);
                se->u.swizzle.len = (uint8_t)ft->len;
                base.ir = se;
                base.type = rt;
                base.abs_kind = WABS_NONE;
                base.is_lvalue = base.is_lvalue && !dup_comp;
                continue;
            }

            if (bt->kind == X3D_TYPE_STRUCT) {
                int32_t fidx = -1;
                for (uint32_t i = 0u; i < bt->field_count; ++i) {
                    const char *fn = bt->fields[i].name;
                    if (fn && strlen(fn) == ft->len && memcmp(fn, ft->text, ft->len) == 0) {
                        fidx = (int32_t)i;
                        break;
                    }
                }
                if (fidx < 0) {
                    wgsl_err(P, ft->line, "struct '%s' has no field '%.*s'",
                             bt->struct_name ? bt->struct_name : "", (int)ft->len, ft->text);
                    return err_e;
                }
                X3dTypeId rt = bt->fields[fidx].type;
                X3dIrExpr *me = x3d_ir_expr_new(m, X3D_EXPR_MEMBER, rt, ft->line);
                if (!me) { wgsl_oom(P); return err_e; }
                me->u.member.base = base.ir;
                me->u.member.field_idx = (uint32_t)fidx;
                base.ir = me;
                base.type = rt;
                base.abs_kind = WABS_NONE;
                continue;
            }

            wgsl_err(P, ft->line, "member access '.' requires struct or vector");
            return err_e;
        }

        if (match_kind(P, WTOK_LBRACKET)) {
            uint32_t ln = cur_tok(P)->line;
            WgslExpr idx = wgsl_parse_expr(P);
            if (!idx.ir || !expect_kind(P, WTOK_RBRACKET, "']'")) return err_e;
            if (idx.is_ptr_ref || (!wgsl_coerce_to(P, &idx, m->t_i32) && idx.type != m->t_u32)) {
                wgsl_err(P, ln, "subscript index must be i32 or u32");
                return err_e;
            }
            if (base.type >= m->type_count) return err_e;
            const X3dIrType *bt = &m->types[base.type];
            X3dTypeId rt = X3D_INVALID_ID;
            if (bt->kind == X3D_TYPE_ARRAY || bt->kind == X3D_TYPE_RUNTIME_ARRAY || bt->kind == X3D_TYPE_VEC) {
                rt = bt->elem_type;
            } else if (bt->kind == X3D_TYPE_MAT) {
                rt = x3d_ir_type_vec(m, bt->elem_type, bt->rows);
            } else {
                wgsl_err(P, ln, "type cannot be indexed with '[]'");
                return err_e;
            }
            X3dIrExpr *ie = x3d_ir_expr_new(m, X3D_EXPR_INDEX, rt, ln);
            if (!ie) { wgsl_oom(P); return err_e; }
            ie->u.index.base = base.ir;
            ie->u.index.index = idx.ir;
            base.ir = ie;
            base.type = rt;
            base.abs_kind = WABS_NONE;
            continue;
        }
        break;
    }
    return base;
}

static WgslExpr wgsl_parse_unary(WgslParser *P)
{
    X3dIrModule *m = P->m;
    WgslExpr err_e = wgsl_make_val_expr(NULL, WABS_NONE);
    WgslToken *t = cur_tok(P);

    if (t->kind == WTOK_AMP) {
        adv_tok(P);
        WgslExpr sub = wgsl_parse_unary(P);
        if (!sub.ir) return err_e;
        if (sub.is_ptr_ref || !sub.is_lvalue) {
            wgsl_err(P, t->line, "address-of '&' requires an addressable variable reference");
            return err_e;
        }
        sub.is_ptr_ref = true;
        return sub;
    }
    if (t->kind == WTOK_STAR) {
        adv_tok(P);
        WgslExpr sub = wgsl_parse_unary(P);
        if (!sub.ir) return err_e;
        if (!sub.is_ptr_ref) {
            wgsl_err(P, t->line, "dereference '*' requires a pointer expression");
            return err_e;
        }
        sub.is_ptr_ref = false;
        sub.is_lvalue = true;
        return sub;
    }
    if (t->kind == WTOK_MINUS) {
        adv_tok(P);
        WgslExpr sub = wgsl_parse_unary(P);
        if (!sub.ir || sub.is_ptr_ref) return err_e;
        if (!wgsl_is_num_or_nvec(m, sub.type) || wgsl_elem_scalar(m, sub.type) == m->t_u32) {
            wgsl_err(P, t->line, "unary '-' requires signed integer or floating-point operand");
            return err_e;
        }
        X3dIrExpr *ue = x3d_ir_expr_new(m, X3D_EXPR_UNARY, sub.type, t->line);
        if (!ue) { wgsl_oom(P); return err_e; }
        ue->u.unary.op = X3D_UNARY_NEG;
        ue->u.unary.arg = sub.ir;
        return wgsl_make_val_expr(ue, sub.abs_kind);
    }
    if (t->kind == WTOK_BANG) {
        adv_tok(P);
        WgslExpr sub = wgsl_parse_unary(P);
        if (!sub.ir || sub.is_ptr_ref) return err_e;
        if (sub.type == m->t_bool) {
            X3dIrExpr *ue = x3d_ir_expr_new(m, X3D_EXPR_UNARY, m->t_bool, t->line);
            if (!ue) { wgsl_oom(P); return err_e; }
            ue->u.unary.op = X3D_UNARY_NOT;
            ue->u.unary.arg = sub.ir;
            return wgsl_make_val_expr(ue, WABS_NONE);
        }
        if (sub.type < m->type_count && m->types[sub.type].kind == X3D_TYPE_VEC &&
            m->types[sub.type].elem_type == m->t_bool) {
            return wgsl_make_builtin_call(P, X3D_BFN_NOT_VEC, sub.type, &sub.ir, 1u, t->line);
        }
        wgsl_err(P, t->line, "logical '!' requires bool or vecN<bool>");
        return err_e;
    }
    if (t->kind == WTOK_TILDE) {
        adv_tok(P);
        WgslExpr sub = wgsl_parse_unary(P);
        if (!sub.ir || sub.is_ptr_ref) return err_e;
        if (!wgsl_is_int_or_ivec(m, sub.type)) {
            wgsl_err(P, t->line, "bitwise '~' requires integer scalar or vector");
            return err_e;
        }
        X3dIrExpr *ue = x3d_ir_expr_new(m, X3D_EXPR_UNARY, sub.type, t->line);
        if (!ue) { wgsl_oom(P); return err_e; }
        ue->u.unary.op = X3D_UNARY_BIT_NOT;
        ue->u.unary.arg = sub.ir;
        return wgsl_make_val_expr(ue, sub.abs_kind);
    }

    return wgsl_parse_postfix(P);
}

/* ========================================================================== *
 * Binary Expressions & Complete WGSL Statement Parser                        *
 * ========================================================================== */

static int wgsl_bin_prec(WgslTokKind k)
{
    switch (k) {
        case WTOK_OROR:    return 1;
        case WTOK_ANDAND:  return 2;
        case WTOK_PIPE:    return 3;
        case WTOK_CARET:   return 4;
        case WTOK_AMP:     return 5;
        case WTOK_EQEQ:
        case WTOK_NE:
        case WTOK_LT:
        case WTOK_LE:
        case WTOK_GT:
        case WTOK_GE:      return 6;
        case WTOK_SHL:
        case WTOK_SHR:     return 7;
        case WTOK_PLUS:
        case WTOK_MINUS:   return 8;
        case WTOK_STAR:
        case WTOK_SLASH:
        case WTOK_PERCENT: return 9;
        default:           return 0;
    }
}

static WgslExpr wgsl_eval_binary_op(WgslParser *P, WgslTokKind op, WgslExpr lhs, WgslExpr rhs, uint32_t line)
{
    X3dIrModule *m = P->m;
    WgslExpr err_e = wgsl_make_val_expr(NULL, WABS_NONE);
    if (!lhs.ir || !rhs.ir || lhs.is_ptr_ref || rhs.is_ptr_ref) {
        wgsl_err(P, line, "invalid pointer operand in binary expression");
        return err_e;
    }

    if (op == WTOK_OROR || op == WTOK_ANDAND) {
        if (lhs.type != m->t_bool || rhs.type != m->t_bool) {
            wgsl_err(P, line, "logical '&&'/'||' requires bool operands");
            return err_e;
        }
        X3dIrExpr *be = x3d_ir_expr_new(m, X3D_EXPR_BINARY, m->t_bool, line);
        if (!be) { wgsl_oom(P); return err_e; }
        be->u.binary.op = (op == WTOK_OROR) ? X3D_BIN_LOGICAL_OR : X3D_BIN_LOGICAL_AND;
        be->u.binary.lhs = lhs.ir;
        be->u.binary.rhs = rhs.ir;
        return wgsl_make_val_expr(be, WABS_NONE);
    }

    if (op == WTOK_EQEQ || op == WTOK_NE || op == WTOK_LT ||
        op == WTOK_LE || op == WTOK_GT || op == WTOK_GE) {
        if (!wgsl_unify_pair(P, &lhs, &rhs)) {
            wgsl_err(P, line, "incompatible types in comparison");
            return err_e;
        }
        wgsl_materialize(&lhs);
        wgsl_materialize(&rhs);
        if (lhs.type < m->type_count && m->types[lhs.type].kind == X3D_TYPE_VEC) {
            uint8_t cols = m->types[lhs.type].cols;
            X3dTypeId bvt = x3d_ir_type_vec(m, m->t_bool, cols);
            X3dBuiltinFn bfn = X3D_BFN_EQUAL_VEC;
            if (op == WTOK_EQEQ) bfn = X3D_BFN_EQUAL_VEC;
            else if (op == WTOK_NE) bfn = X3D_BFN_NOT_EQUAL_VEC;
            else if (op == WTOK_LT) bfn = X3D_BFN_LESS_THAN;
            else if (op == WTOK_LE) bfn = X3D_BFN_LESS_THAN_EQUAL;
            else if (op == WTOK_GT) bfn = X3D_BFN_GREATER_THAN;
            else bfn = X3D_BFN_GREATER_THAN_EQUAL;
            X3dIrExpr *bargs[2] = { lhs.ir, rhs.ir };
            return wgsl_make_builtin_call(P, bfn, bvt, bargs, 2u, line);
        }
        X3dIrExpr *be = x3d_ir_expr_new(m, X3D_EXPR_BINARY, m->t_bool, line);
        if (!be) { wgsl_oom(P); return err_e; }
        if (op == WTOK_EQEQ) be->u.binary.op = X3D_BIN_EQ;
        else if (op == WTOK_NE) be->u.binary.op = X3D_BIN_NE;
        else if (op == WTOK_LT) be->u.binary.op = X3D_BIN_LT;
        else if (op == WTOK_LE) be->u.binary.op = X3D_BIN_LE;
        else if (op == WTOK_GT) be->u.binary.op = X3D_BIN_GT;
        else be->u.binary.op = X3D_BIN_GE;
        be->u.binary.lhs = lhs.ir;
        be->u.binary.rhs = rhs.ir;
        return wgsl_make_val_expr(be, WABS_NONE);
    }

    if (op == WTOK_SHL || op == WTOK_SHR) {
        wgsl_materialize(&lhs);
        if (!wgsl_is_int_or_ivec(m, lhs.type)) {
            wgsl_err(P, line, "bit-shift left operand must be integer or integer vector");
            return err_e;
        }
        X3dTypeId req_rhs = (m->types[lhs.type].kind == X3D_TYPE_VEC)
            ? x3d_ir_type_vec(m, m->t_u32, m->types[lhs.type].cols)
            : m->t_u32;
        if (!wgsl_coerce_to(P, &rhs, req_rhs)) {
            wgsl_err(P, line, "bit-shift count must be u32 (or matching vecN<u32>)");
            return err_e;
        }
        X3dIrExpr *be = x3d_ir_expr_new(m, X3D_EXPR_BINARY, lhs.type, line);
        if (!be) { wgsl_oom(P); return err_e; }
        be->u.binary.op = (op == WTOK_SHL) ? X3D_BIN_SHL : X3D_BIN_SHR;
        be->u.binary.lhs = lhs.ir;
        be->u.binary.rhs = rhs.ir;
        return wgsl_make_val_expr(be, WABS_NONE);
    }

    if (op == WTOK_AMP || op == WTOK_PIPE || op == WTOK_CARET) {
        if (!wgsl_unify_pair(P, &lhs, &rhs)) {
            wgsl_err(P, line, "incompatible types in bitwise operation");
            return err_e;
        }
        if (lhs.type == m->t_bool) {
            X3dIrExpr *be = x3d_ir_expr_new(m, X3D_EXPR_BINARY, m->t_bool, line);
            if (!be) { wgsl_oom(P); return err_e; }
            be->u.binary.op = (op == WTOK_AMP) ? X3D_BIN_LOGICAL_AND :
                              ((op == WTOK_PIPE) ? X3D_BIN_LOGICAL_OR : X3D_BIN_NE);
            be->u.binary.lhs = lhs.ir;
            be->u.binary.rhs = rhs.ir;
            return wgsl_make_val_expr(be, WABS_NONE);
        }
        if (!wgsl_is_int_or_ivec(m, lhs.type)) {
            wgsl_err(P, line, "bitwise operator requires integer or bool operands");
            return err_e;
        }
        WgslAbsKind ak = (lhs.abs_kind == WABS_INT && rhs.abs_kind == WABS_INT) ? WABS_INT : WABS_NONE;
        X3dIrExpr *be = x3d_ir_expr_new(m, X3D_EXPR_BINARY, lhs.type, line);
        if (!be) { wgsl_oom(P); return err_e; }
        be->u.binary.op = (op == WTOK_AMP) ? X3D_BIN_BIT_AND :
                          ((op == WTOK_PIPE) ? X3D_BIN_BIT_OR : X3D_BIN_BIT_XOR);
        be->u.binary.lhs = lhs.ir;
        be->u.binary.rhs = rhs.ir;
        return wgsl_make_val_expr(be, ak);
    }

    /* Arithmetic +, -, *, /, % */
    const X3dIrType *lt = (lhs.type < m->type_count) ? &m->types[lhs.type] : NULL;
    const X3dIrType *rt = (rhs.type < m->type_count) ? &m->types[rhs.type] : NULL;
    if (!lt || !rt) return err_e;

    /* Matrix linear algebra products for '*' */
    if (op == WTOK_STAR && (lt->kind == X3D_TYPE_MAT || rt->kind == X3D_TYPE_MAT)) {
        X3dTypeId res_t = X3D_INVALID_ID;
        if (lt->kind == X3D_TYPE_MAT && rt->kind == X3D_TYPE_VEC) {
            X3dTypeId req_vt = x3d_ir_type_vec(m, lt->elem_type, lt->cols);
            if (!wgsl_coerce_to(P, &rhs, req_vt)) {
                wgsl_err(P, line, "matrix * vector dimension or element type mismatch");
                return err_e;
            }
            res_t = x3d_ir_type_vec(m, m->types[lhs.type].elem_type, m->types[lhs.type].rows);
        } else if (lt->kind == X3D_TYPE_VEC && rt->kind == X3D_TYPE_MAT) {
            X3dTypeId req_vt = x3d_ir_type_vec(m, rt->elem_type, rt->rows);
            if (!wgsl_coerce_to(P, &lhs, req_vt)) {
                wgsl_err(P, line, "vector * matrix dimension or element type mismatch");
                return err_e;
            }
            res_t = x3d_ir_type_vec(m, m->types[rhs.type].elem_type, m->types[rhs.type].cols);
        } else if (lt->kind == X3D_TYPE_MAT && rt->kind == X3D_TYPE_MAT) {
            if (lt->cols != rt->rows || lt->elem_type != rt->elem_type) {
                wgsl_err(P, line, "matrix * matrix inner dimensions do not match");
                return err_e;
            }
            X3dIrType mt;
            memset(&mt, 0, sizeof(mt));
            mt.kind = X3D_TYPE_MAT;
            mt.elem_type = lt->elem_type;
            mt.cols = rt->cols;
            mt.rows = lt->rows;
            res_t = x3d_ir_add_type(m, &mt);
        } else if (lt->kind == X3D_TYPE_MAT && wgsl_coerce_to(P, &rhs, lt->elem_type)) {
            res_t = lhs.type;
        } else if (rt->kind == X3D_TYPE_MAT && wgsl_coerce_to(P, &lhs, rt->elem_type)) {
            res_t = rhs.type;
        } else {
            wgsl_err(P, line, "invalid matrix multiplication operands");
            return err_e;
        }
        X3dIrExpr *be = x3d_ir_expr_new(m, X3D_EXPR_BINARY, res_t, line);
        if (!be) { wgsl_oom(P); return err_e; }
        be->u.binary.op = X3D_BIN_MUL;
        be->u.binary.lhs = lhs.ir;
        be->u.binary.rhs = rhs.ir;
        return wgsl_make_val_expr(be, WABS_NONE);
    }

    /* Mixed vector-scalar or scalar-vector arithmetic */
    X3dTypeId res_t = X3D_INVALID_ID;
    WgslAbsKind res_abs = WABS_NONE;

    if (lt->kind == X3D_TYPE_VEC && wgsl_is_scalar(m, rhs.type)) {
        X3dTypeId ve = lt->elem_type;
        if (!wgsl_coerce_to(P, &rhs, ve)) {
            if (lhs.abs_kind != WABS_NONE && wgsl_is_num_or_nvec(m, rhs.type)) {
                WgslExpr tmp_s = rhs;
                X3dTypeId target_vt = x3d_ir_type_vec(m, tmp_s.type, lt->cols);
                if (!wgsl_coerce_to(P, &lhs, target_vt)) {
                    wgsl_err(P, line, "incompatible vector-scalar arithmetic types");
                    return err_e;
                }
                wgsl_materialize(&rhs);
            } else {
                wgsl_err(P, line, "incompatible vector-scalar arithmetic types");
                return err_e;
            }
        }
        wgsl_materialize(&lhs);
        res_t = lhs.type;
    } else if (wgsl_is_scalar(m, lhs.type) && rt->kind == X3D_TYPE_VEC) {
        X3dTypeId ve = rt->elem_type;
        if (!wgsl_coerce_to(P, &lhs, ve)) {
            if (rhs.abs_kind != WABS_NONE && wgsl_is_num_or_nvec(m, lhs.type)) {
                X3dTypeId target_vt = x3d_ir_type_vec(m, lhs.type, rt->cols);
                if (!wgsl_coerce_to(P, &rhs, target_vt)) {
                    wgsl_err(P, line, "incompatible scalar-vector arithmetic types");
                    return err_e;
                }
                wgsl_materialize(&lhs);
            } else {
                wgsl_err(P, line, "incompatible scalar-vector arithmetic types");
                return err_e;
            }
        }
        wgsl_materialize(&rhs);
        res_t = rhs.type;
    } else {
        if (!wgsl_unify_pair(P, &lhs, &rhs)) {
            wgsl_err(P, line, "incompatible operand types in arithmetic expression");
            return err_e;
        }
        bool ok_type = wgsl_is_num_or_nvec(m, lhs.type) ||
                       ((op == WTOK_PLUS || op == WTOK_MINUS) &&
                        lhs.type < m->type_count && m->types[lhs.type].kind == X3D_TYPE_MAT);
        if (!ok_type) {
            wgsl_err(P, line, "arithmetic operator requires numeric operands");
            return err_e;
        }
        res_t = lhs.type;
        if (lhs.abs_kind != WABS_NONE && rhs.abs_kind != WABS_NONE) {
            res_abs = (lhs.abs_kind == WABS_FLOAT || rhs.abs_kind == WABS_FLOAT) ? WABS_FLOAT : WABS_INT;
        }
    }

    if (op == WTOK_PERCENT && wgsl_is_float_or_fvec(m, res_t)) {
        if (lhs.type != res_t) lhs.ir = wgsl_build_type_construct(P, res_t, &lhs, 1u, line).ir;
        if (rhs.type != res_t) rhs.ir = wgsl_build_type_construct(P, res_t, &rhs, 1u, line).ir;
        X3dIrExpr *margs[2] = { lhs.ir, rhs.ir };
        return wgsl_make_builtin_call(P, X3D_BFN_MOD, res_t, margs, 2u, line);
    }

    X3dIrExpr *be = x3d_ir_expr_new(m, X3D_EXPR_BINARY, res_t, line);
    if (!be) { wgsl_oom(P); return err_e; }
    if (op == WTOK_PLUS) be->u.binary.op = X3D_BIN_ADD;
    else if (op == WTOK_MINUS) be->u.binary.op = X3D_BIN_SUB;
    else if (op == WTOK_STAR) be->u.binary.op = X3D_BIN_MUL;
    else if (op == WTOK_SLASH) be->u.binary.op = X3D_BIN_DIV;
    else be->u.binary.op = X3D_BIN_MOD;
    be->u.binary.lhs = lhs.ir;
    be->u.binary.rhs = rhs.ir;
    return wgsl_make_val_expr(be, res_abs);
}

static WgslExpr wgsl_parse_binary(WgslParser *P, int min_prec)
{
    WgslExpr lhs = wgsl_parse_unary(P);
    if (!lhs.ir) return lhs;

    for (;;) {
        WgslToken *ot = cur_tok(P);
        int prec = wgsl_bin_prec(ot->kind);
        if (prec < min_prec) break;
        WgslTokKind op = ot->kind;
        uint32_t ln = ot->line;
        adv_tok(P);

        WgslExpr rhs = wgsl_parse_binary(P, prec + 1);
        if (!rhs.ir) return wgsl_make_val_expr(NULL, WABS_NONE);
        lhs = wgsl_eval_binary_op(P, op, lhs, rhs, ln);
        if (!lhs.ir) return lhs;
    }
    return lhs;
}

static WgslExpr wgsl_parse_expr(WgslParser *P)
{
    return wgsl_parse_binary(P, 1);
}

/* Hoist non-literal index expressions in `let p = &lvalue;` so side-effecting indices evaluate once */
static void wgsl_hoist_ptr_indices(WgslParser *P, X3dIrExpr *e, X3dIrStmt *enclosing_blk)
{
    if (!e || !enclosing_blk) return;
    X3dIrModule *m = P->m;
    if (e->kind == X3D_EXPR_MEMBER) {
        wgsl_hoist_ptr_indices(P, e->u.member.base, enclosing_blk);
    } else if (e->kind == X3D_EXPR_SWIZZLE) {
        wgsl_hoist_ptr_indices(P, e->u.swizzle.base, enclosing_blk);
    } else if (e->kind == X3D_EXPR_INDEX) {
        wgsl_hoist_ptr_indices(P, e->u.index.base, enclosing_blk);
        X3dIrExpr *idx = e->u.index.index;
        if (idx && idx->kind != X3D_EXPR_LIT_INT && idx->kind != X3D_EXPR_LIT_UINT) {
            char tname[32];
            snprintf(tname, sizeof(tname), "_x3d_pidx%u", P->tmp_counter++);
            X3dIrVar tv;
            memset(&tv, 0, sizeof(tv));
            tv.name = tname;
            tv.type = idx->type;
            tv.storage = X3D_STORAGE_FUNCTION;
            tv.location = -1;
            tv.read_only = true;
            tv.init_expr = idx;
            X3dVarId tvid = x3d_ir_add_var(m, &tv, false);
            wgsl_func_push_local(P, P->cur_func_idx, tvid);

            X3dIrStmt *ds = x3d_ir_stmt_new(m, X3D_STMT_VAR_DECL, e->line);
            if (ds) {
                ds->u.var_decl.var_id = tvid;
                ds->u.var_decl.init = idx;
                x3d_ir_block_push(m, enclosing_blk, ds);
            }
            X3dIrExpr *ve = x3d_ir_expr_new(m, X3D_EXPR_VAR, idx->type, e->line);
            if (ve) {
                ve->u.var_id = tvid;
                e->u.index.index = ve;
            }
        }
    }
}

static bool wgsl_stmt_is_terminator(const X3dIrStmt *s)
{
    if (!s) return false;
    return s->kind == X3D_STMT_RETURN || s->kind == X3D_STMT_BREAK ||
           s->kind == X3D_STMT_CONTINUE || s->kind == X3D_STMT_DISCARD;
}

static X3dIrStmt *wgsl_rewrite_loop_continues(X3dIrModule *m, X3dIrStmt *s, const X3dIrStmt *cont_blk)
{
    if (!s) return NULL;
    switch (s->kind) {
        case X3D_STMT_CONTINUE: {
            X3dIrStmt *nb = wgsl_clone_stmt(m, cont_blk);
            if (nb) x3d_ir_block_push(m, nb, s);
            return nb ? nb : s;
        }
        case X3D_STMT_BLOCK:
            for (uint32_t i = 0u; i < s->u.block.count; ++i) {
                s->u.block.stmts[i] = wgsl_rewrite_loop_continues(m, s->u.block.stmts[i], cont_blk);
            }
            return s;
        case X3D_STMT_IF:
            s->u.if_s.then_s = wgsl_rewrite_loop_continues(m, s->u.if_s.then_s, cont_blk);
            s->u.if_s.else_s = wgsl_rewrite_loop_continues(m, s->u.if_s.else_s, cont_blk);
            return s;
        case X3D_STMT_SWITCH:
            for (uint32_t i = 0u; i < s->u.switch_s.case_count; ++i) {
                s->u.switch_s.cases[i].body = wgsl_rewrite_loop_continues(m, s->u.switch_s.cases[i].body, cont_blk);
            }
            return s;
        default:
            /* Nested FOR / WHILE / DO_WHILE own their own `continue` statements */
            return s;
    }
}

static bool wgsl_parse_stmt_into(WgslParser *P, X3dIrStmt *blk);

static X3dIrStmt *wgsl_parse_block(WgslParser *P, bool push_new_scope)
{
    uint32_t ln = cur_tok(P)->line;
    if (!expect_kind(P, WTOK_LBRACE, "'{'")) return NULL;
    X3dIrStmt *blk = x3d_ir_stmt_new(P->m, X3D_STMT_BLOCK, ln);
    if (!blk) { wgsl_oom(P); return NULL; }

    if (push_new_scope) wgsl_push_scope(P);
    while (cur_tok(P)->kind != WTOK_RBRACE && cur_tok(P)->kind != WTOK_EOF) {
        if (!wgsl_parse_stmt_into(P, blk)) {
            if (push_new_scope) wgsl_pop_scope(P);
            return NULL;
        }
    }
    if (push_new_scope) wgsl_pop_scope(P);
    if (!expect_kind(P, WTOK_RBRACE, "'}'")) return NULL;
    return blk;
}

/* Parses a simple non-semicolon statement (var/let/const/assign/inc/dec/call) for `for` init/update */
static bool wgsl_parse_simple_stmt(WgslParser *P, X3dIrStmt *enclosing_blk, X3dIrStmt **out_stmt)
{
    X3dIrModule *m = P->m;
    *out_stmt = NULL;
    WgslToken *t = cur_tok(P);

    /* Local var / let / const */
    if (tok_eq(t, "var") || tok_eq(t, "let") || tok_eq(t, "const")) {
        bool is_var = tok_eq(t, "var");
        bool is_let = tok_eq(t, "let");
        bool is_const = tok_eq(t, "const");
        uint32_t ln = t->line;
        adv_tok(P);

        if (is_var && match_kind(P, WTOK_LT)) {
            X3dStorageClass sc = X3D_STORAGE_FUNCTION;
            if (!wgsl_parse_address_space(P, &sc) || !expect_template_gt(P)) return false;
            if (sc != X3D_STORAGE_FUNCTION) {
                wgsl_err(P, ln, "function-local 'var' only supports 'function' address space");
                return false;
            }
        }

        char *vname = expect_ident_dup(P, "variable name");
        if (!vname) return false;

        X3dTypeId explicit_t = X3D_INVALID_ID;
        bool explicit_ptr_ro = false;
        if (match_kind(P, WTOK_COLON)) {
            explicit_t = wgsl_parse_type_ex(P, &explicit_ptr_ro);
            if (explicit_t == X3D_INVALID_ID) return false;
        }

        bool has_init = match_kind(P, WTOK_EQ);
        if (!is_var && !has_init) {
            wgsl_err(P, ln, "'%s' declaration requires an initializer", is_let ? "let" : "const");
            return false;
        }
        if (is_var && explicit_t == X3D_INVALID_ID && !has_init) {
            wgsl_err(P, ln, "'var' declaration requires an explicit type or initializer");
            return false;
        }

        /* Scalar compile-time `const` */
        if (is_const && (explicit_t == X3D_INVALID_ID || wgsl_is_scalar(m, explicit_t))) {
            uint32_t save_pos = P->pos;
            WgslConstVal cv = wgsl_eval_const_prec(P, 1, false);
            if (cv.valid) {
                if (explicit_t != X3D_INVALID_ID) {
                    if (explicit_t == m->t_i32) { cv.u.i64 = (int32_t)cval_as_i64(m, &cv); cv.type = m->t_i32; cv.abs_kind = WABS_NONE; }
                    else if (explicit_t == m->t_u32) { cv.u.u64 = (uint32_t)cval_as_i64(m, &cv); cv.type = m->t_u32; cv.abs_kind = WABS_NONE; }
                    else if (explicit_t == m->t_f32 || explicit_t == m->t_f16) { cv.u.f64 = cval_as_f64(m, &cv); cv.type = explicit_t; cv.abs_kind = WABS_NONE; }
                    else if (explicit_t == m->t_bool) { cv.type = m->t_bool; cv.abs_kind = WABS_NONE; }
                }
                WgslSym csym;
                memset(&csym, 0, sizeof(csym));
                csym.name = vname;
                csym.kind = WSYM_CONST_SCALAR;
                csym.type = cv.type;
                csym.read_only = true;
                csym.cval = cv;
                return wgsl_add_sym(P, &csym, ln) != NULL;
            }
            /* Not a scalar constant (e.g. const V = vec3f(...)); rewind & parse composite expr */
            P->status = X3D_OK;
            P->pos = save_pos;
        }

        WgslExpr init_e = wgsl_make_val_expr(NULL, WABS_NONE);
        if (has_init) {
            init_e = wgsl_parse_expr(P);
            if (!init_e.ir) return false;
        }

        /* Pointer `let p = &lvalue` */
        if (is_let && init_e.is_ptr_ref) {
            if (explicit_t != X3D_INVALID_ID) {
                if (explicit_t >= m->type_count || m->types[explicit_t].kind != X3D_TYPE_PTR ||
                    m->types[explicit_t].ptr_storage != init_e.addr_space ||
                    !x3d_ir_type_equals(m, m->types[explicit_t].elem_type, init_e.type) ||
                    (!explicit_ptr_ro && init_e.read_only)) {
                    wgsl_err(P, ln, "pointer 'let' type annotation does not match initializer");
                    return false;
                }
            }
            wgsl_hoist_ptr_indices(P, init_e.ir, enclosing_blk);
            WgslSym psym;
            memset(&psym, 0, sizeof(psym));
            psym.name = vname;
            psym.kind = WSYM_PTR_LET;
            psym.type = (explicit_t != X3D_INVALID_ID) ? explicit_t : x3d_ir_type_ptr(m, init_e.type, init_e.addr_space);
            psym.pointee_type = init_e.type;
            psym.storage = init_e.addr_space;
            psym.read_only = init_e.read_only || (explicit_t != X3D_INVALID_ID && explicit_ptr_ro);
            psym.alias_expr = init_e.ir;
            return wgsl_add_sym(P, &psym, ln) != NULL;
        }

        if (has_init && init_e.is_ptr_ref) {
            wgsl_err(P, ln, "pointers cannot be stored in 'var' or 'const'");
            return false;
        }

        X3dTypeId final_t = explicit_t;
        if (final_t != X3D_INVALID_ID) {
            if (final_t >= m->type_count || m->types[final_t].kind == X3D_TYPE_PTR) {
                wgsl_err(P, ln, "variables cannot have pointer type");
                return false;
            }
            if (has_init && !wgsl_coerce_to(P, &init_e, final_t)) {
                wgsl_err(P, ln, "initializer type mismatch for '%s'", vname);
                return false;
            }
        } else {
            wgsl_materialize(&init_e);
            final_t = init_e.type;
        }
        if (final_t == m->t_void) {
            wgsl_err(P, ln, "cannot declare variable '%s' of void type", vname);
            return false;
        }

        X3dIrVar lv;
        memset(&lv, 0, sizeof(lv));
        lv.name = vname;
        lv.type = final_t;
        lv.storage = X3D_STORAGE_FUNCTION;
        lv.location = -1;
        lv.is_const = is_const;
        lv.read_only = !is_var;
        lv.init_expr = init_e.ir;
        X3dVarId vid = x3d_ir_add_var(m, &lv, false);
        if (vid == X3D_INVALID_ID) { wgsl_oom(P); return false; }
        wgsl_func_push_local(P, P->cur_func_idx, vid);

        WgslSym vsym;
        memset(&vsym, 0, sizeof(vsym));
        vsym.name = vname;
        vsym.kind = WSYM_VAR;
        vsym.type = final_t;
        vsym.storage = X3D_STORAGE_FUNCTION;
        vsym.read_only = !is_var;
        vsym.var_id = vid;
        if (!wgsl_add_sym(P, &vsym, ln)) return false;

        X3dIrStmt *ds = x3d_ir_stmt_new(m, X3D_STMT_VAR_DECL, ln);
        if (!ds) { wgsl_oom(P); return false; }
        ds->u.var_decl.var_id = vid;
        ds->u.var_decl.init = init_e.ir;
        *out_stmt = ds;
        return true;
    }

    /* Phony assignment `_ = expr` */
    if (tok_eq(t, "_") && peek_tok_at(P, 1u)->kind == WTOK_EQ) {
        uint32_t ln = t->line;
        adv_tok(P);
        adv_tok(P);
        WgslExpr rhs = wgsl_parse_expr(P);
        if (!rhs.ir) return false;
        if (rhs.ir->kind == X3D_EXPR_CALL_FUNC || rhs.ir->kind == X3D_EXPR_CALL_BUILTIN) {
            X3dIrStmt *es = x3d_ir_stmt_new(m, X3D_STMT_EXPR, ln);
            if (!es) { wgsl_oom(P); return false; }
            es->u.expr_s.expr = rhs.ir;
            *out_stmt = es;
        }
        return true;
    }

    uint32_t ln = t->line;
    WgslExpr lhs = wgsl_parse_expr(P);
    if (!lhs.ir) return false;

    /* Postfix ++ / -- statements */
    if (cur_tok(P)->kind == WTOK_PLUSPLUS || cur_tok(P)->kind == WTOK_MINUSMINUS) {
        bool is_inc = (cur_tok(P)->kind == WTOK_PLUSPLUS);
        adv_tok(P);
        if (lhs.is_ptr_ref || !lhs.is_lvalue || lhs.read_only || !wgsl_is_scalar(m, lhs.type) || lhs.type == m->t_bool) {
            wgsl_err(P, ln, "increment/decrement requires mutable numeric scalar lvalue");
            return false;
        }
        X3dIrExpr *one = NULL;
        if (lhs.type == m->t_u32) {
            one = x3d_ir_expr_new(m, X3D_EXPR_LIT_UINT, m->t_u32, ln);
            if (one) one->u.uval = 1u;
        } else if (lhs.type == m->t_i32) {
            one = x3d_ir_expr_new(m, X3D_EXPR_LIT_INT, m->t_i32, ln);
            if (one) one->u.ival = 1;
        } else {
            one = x3d_ir_expr_new(m, X3D_EXPR_LIT_FLOAT, lhs.type, ln);
            if (one) one->u.fval = 1.0f;
        }
        X3dIrStmt *as = x3d_ir_stmt_new(m, X3D_STMT_ASSIGN, ln);
        if (!one || !as) { wgsl_oom(P); return false; }
        as->u.assign.op = is_inc ? X3D_ASSIGN_ADD : X3D_ASSIGN_SUB;
        as->u.assign.lhs = lhs.ir;
        as->u.assign.rhs = one;
        *out_stmt = as;
        return true;
    }

    /* Assignment statements (=, +=, -=, *=, /=, %=, &=, |=, ^=, <<=, >>=) */
    WgslTokKind ak = cur_tok(P)->kind;
    if (ak == WTOK_EQ || (ak >= WTOK_PLUS_EQ && ak <= WTOK_SHR_EQ)) {
        adv_tok(P);
        if (lhs.is_ptr_ref || !lhs.is_lvalue || lhs.read_only) {
            wgsl_err(P, ln, "assignment target is not a mutable variable reference");
            return false;
        }
        WgslExpr rhs = wgsl_parse_expr(P);
        if (!rhs.ir || rhs.is_ptr_ref) {
            wgsl_err(P, ln, "invalid right-hand side in assignment");
            return false;
        }
        X3dAssignOp aop = X3D_ASSIGN_EQ;
        if (ak == WTOK_EQ) {
            if (!wgsl_coerce_to(P, &rhs, lhs.type)) {
                wgsl_err(P, ln, "type mismatch in assignment");
                return false;
            }
        } else {
            WgslTokKind bin_equiv = WTOK_PLUS;
            if (ak == WTOK_PLUS_EQ)         { aop = X3D_ASSIGN_ADD; bin_equiv = WTOK_PLUS; }
            else if (ak == WTOK_MINUS_EQ)   { aop = X3D_ASSIGN_SUB; bin_equiv = WTOK_MINUS; }
            else if (ak == WTOK_STAR_EQ)    { aop = X3D_ASSIGN_MUL; bin_equiv = WTOK_STAR; }
            else if (ak == WTOK_SLASH_EQ)   { aop = X3D_ASSIGN_DIV; bin_equiv = WTOK_SLASH; }
            else if (ak == WTOK_PERCENT_EQ) { aop = X3D_ASSIGN_MOD; bin_equiv = WTOK_PERCENT; }
            else if (ak == WTOK_AMP_EQ)     { aop = X3D_ASSIGN_AND; bin_equiv = WTOK_AMP; }
            else if (ak == WTOK_PIPE_EQ)    { aop = X3D_ASSIGN_OR;  bin_equiv = WTOK_PIPE; }
            else if (ak == WTOK_CARET_EQ)   { aop = X3D_ASSIGN_XOR; bin_equiv = WTOK_CARET; }
            else if (ak == WTOK_SHL_EQ)     { aop = X3D_ASSIGN_SHL; bin_equiv = WTOK_SHL; }
            else                            { aop = X3D_ASSIGN_SHR; bin_equiv = WTOK_SHR; }

            WgslExpr lhs_copy = lhs;
            lhs_copy.ir = wgsl_clone_expr(m, lhs.ir);
            WgslExpr comb = wgsl_eval_binary_op(P, bin_equiv, lhs_copy, rhs, ln);
            if (!comb.ir || !x3d_ir_type_equals(m, comb.type, lhs.type)) {
                wgsl_err(P, ln, "incompatible types in compound assignment");
                return false;
            }
            if (ak == WTOK_PERCENT_EQ && wgsl_is_float_or_fvec(m, lhs.type)) {
                aop = X3D_ASSIGN_EQ;
                rhs.ir = comb.ir;
            } else if (comb.ir->kind == X3D_EXPR_BINARY) {
                rhs.ir = comb.ir->u.binary.rhs;
            }
        }
        X3dIrStmt *as = x3d_ir_stmt_new(m, X3D_STMT_ASSIGN, ln);
        if (!as) { wgsl_oom(P); return false; }
        as->u.assign.op = aop;
        as->u.assign.lhs = lhs.ir;
        as->u.assign.rhs = rhs.ir;
        *out_stmt = as;
        return true;
    }

    /* Call expression statement */
    if (lhs.ir->kind == X3D_EXPR_CALL_FUNC || lhs.ir->kind == X3D_EXPR_CALL_BUILTIN) {
        X3dIrStmt *es = x3d_ir_stmt_new(m, X3D_STMT_EXPR, ln);
        if (!es) { wgsl_oom(P); return false; }
        es->u.expr_s.expr = lhs.ir;
        *out_stmt = es;
        return true;
    }

    wgsl_err(P, ln, "expression statement has no effect (expected call or assignment)");
    return false;
}

static bool wgsl_is_lit_one(const X3dIrExpr *e)
{
    if (!e) return false;
    if (e->kind == X3D_EXPR_LIT_INT) return e->u.ival == 1;
    if (e->kind == X3D_EXPR_LIT_UINT) return e->u.uval == 1u;
    if (e->kind == X3D_EXPR_LIT_FLOAT) return e->u.fval == 1.0f;
    return false;
}

static X3dIrExpr *wgsl_try_stmt_as_for_step(X3dIrModule *m, const X3dIrStmt *s)
{
    if (!s) return NULL;
    if (s->kind == X3D_STMT_EXPR) return s->u.expr_s.expr;
    if (s->kind == X3D_STMT_ASSIGN && s->u.assign.lhs && wgsl_is_scalar(m, s->u.assign.lhs->type)) {
        if ((s->u.assign.op == X3D_ASSIGN_ADD || s->u.assign.op == X3D_ASSIGN_SUB) &&
            wgsl_is_lit_one(s->u.assign.rhs)) {
            X3dIrExpr *ue = x3d_ir_expr_new(m, X3D_EXPR_UNARY, s->u.assign.lhs->type, s->line);
            if (ue) {
                ue->u.unary.op = (s->u.assign.op == X3D_ASSIGN_ADD) ? X3D_UNARY_POST_INC : X3D_UNARY_POST_DEC;
                ue->u.unary.arg = s->u.assign.lhs;
            }
            return ue;
        }
        if (s->u.assign.op == X3D_ASSIGN_EQ &&
            s->u.assign.lhs->kind == X3D_EXPR_VAR &&
            s->u.assign.rhs && s->u.assign.rhs->kind == X3D_EXPR_BINARY &&
            (s->u.assign.rhs->u.binary.op == X3D_BIN_ADD || s->u.assign.rhs->u.binary.op == X3D_BIN_SUB) &&
            s->u.assign.rhs->u.binary.lhs &&
            s->u.assign.rhs->u.binary.lhs->kind == X3D_EXPR_VAR &&
            s->u.assign.rhs->u.binary.lhs->u.var_id == s->u.assign.lhs->u.var_id &&
            wgsl_is_lit_one(s->u.assign.rhs->u.binary.rhs)) {
            X3dIrExpr *ue = x3d_ir_expr_new(m, X3D_EXPR_UNARY, s->u.assign.lhs->type, s->line);
            if (ue) {
                ue->u.unary.op = (s->u.assign.rhs->u.binary.op == X3D_BIN_ADD) ? X3D_UNARY_POST_INC : X3D_UNARY_POST_DEC;
                ue->u.unary.arg = s->u.assign.lhs;
            }
            return ue;
        }
    }
    return NULL;
}

static X3dIrStmt *wgsl_parse_if_stmt(WgslParser *P)
{
    X3dIrModule *m = P->m;
    uint32_t ln = cur_tok(P)->line;
    adv_tok(P); /* 'if' */

    WgslExpr cond = wgsl_parse_expr(P);
    if (!cond.ir) return NULL;
    if (cond.is_ptr_ref || cond.type != m->t_bool) {
        wgsl_err(P, ln, "'if' condition must have type bool");
        return NULL;
    }

    X3dIrStmt *then_b = wgsl_parse_block(P, true);
    if (!then_b) return NULL;

    X3dIrStmt *else_s = NULL;
    if (match_ident(P, "else")) {
        if (tok_eq(cur_tok(P), "if")) {
            else_s = wgsl_parse_if_stmt(P);
        } else {
            else_s = wgsl_parse_block(P, true);
        }
        if (!else_s) return NULL;
    }

    X3dIrStmt *ifs = x3d_ir_stmt_new(m, X3D_STMT_IF, ln);
    if (!ifs) { wgsl_oom(P); return NULL; }
    ifs->u.if_s.cond = cond.ir;
    ifs->u.if_s.then_s = then_b;
    ifs->u.if_s.else_s = else_s;
    return ifs;
}

static bool wgsl_parse_stmt_into(WgslParser *P, X3dIrStmt *blk)
{
    X3dIrModule *m = P->m;
    (void)wgsl_parse_attrs(P, &(WgslAttrSet){0}); /* Optional @diagnostic on statements */
    WgslToken *t = cur_tok(P);
    uint32_t ln = t->line;

    if (match_kind(P, WTOK_SEMI)) {
        return true;
    }

    if (t->kind == WTOK_LBRACE) {
        X3dIrStmt *sub = wgsl_parse_block(P, true);
        if (!sub) return false;
        x3d_ir_block_push(m, blk, sub);
        return true;
    }

    if (tok_eq(t, "if")) {
        X3dIrStmt *ifs = wgsl_parse_if_stmt(P);
        if (!ifs) return false;
        x3d_ir_block_push(m, blk, ifs);
        return true;
    }

    if (tok_eq(t, "while")) {
        adv_tok(P);
        WgslExpr cond = wgsl_parse_expr(P);
        if (!cond.ir) return false;
        if (cond.is_ptr_ref || cond.type != m->t_bool) {
            wgsl_err(P, ln, "'while' condition must have type bool");
            return false;
        }
        if (P->loop_depth >= 32u) { wgsl_err(P, ln, "loop nesting depth exceeded"); return false; }
        P->loop_stack[P->loop_depth++] = (WgslLoopCtx){ true, false, NULL };
        X3dIrStmt *body = wgsl_parse_block(P, true);
        P->loop_depth--;
        if (!body) return false;

        X3dIrStmt *ws = x3d_ir_stmt_new(m, X3D_STMT_WHILE, ln);
        if (!ws) { wgsl_oom(P); return false; }
        ws->u.loop_s.cond = cond.ir;
        ws->u.loop_s.body = body;
        x3d_ir_block_push(m, blk, ws);
        return true;
    }

    if (tok_eq(t, "for")) {
        adv_tok(P);
        if (!expect_kind(P, WTOK_LPAREN, "'(' after 'for'")) return false;
        wgsl_push_scope(P);

        X3dIrStmt *init_s = NULL;
        if (cur_tok(P)->kind != WTOK_SEMI) {
            if (!wgsl_parse_simple_stmt(P, blk, &init_s)) {
                wgsl_pop_scope(P);
                return false;
            }
        }
        if (!expect_kind(P, WTOK_SEMI, "';' after 'for' initializer")) {
            wgsl_pop_scope(P);
            return false;
        }

        X3dIrExpr *cond_e = NULL;
        if (cur_tok(P)->kind != WTOK_SEMI) {
            WgslExpr ce = wgsl_parse_expr(P);
            if (!ce.ir || ce.is_ptr_ref || ce.type != m->t_bool) {
                wgsl_err(P, cur_tok(P)->line, "'for' condition must have type bool");
                wgsl_pop_scope(P);
                return false;
            }
            cond_e = ce.ir;
        } else {
            cond_e = x3d_ir_expr_new(m, X3D_EXPR_LIT_BOOL, m->t_bool, ln);
            if (cond_e) cond_e->u.bval = true;
        }
        if (!expect_kind(P, WTOK_SEMI, "';' after 'for' condition")) {
            wgsl_pop_scope(P);
            return false;
        }

        X3dIrStmt *update_s = NULL;
        if (cur_tok(P)->kind != WTOK_RPAREN) {
            if (!wgsl_parse_simple_stmt(P, blk, &update_s)) {
                wgsl_pop_scope(P);
                return false;
            }
        }
        if (!expect_kind(P, WTOK_RPAREN, "')' after 'for' header")) {
            wgsl_pop_scope(P);
            return false;
        }

        if (P->loop_depth >= 32u) { wgsl_pop_scope(P); wgsl_err(P, ln, "loop nesting depth exceeded"); return false; }
        P->loop_stack[P->loop_depth++] = (WgslLoopCtx){ true, false, NULL };
        X3dIrStmt *body = wgsl_parse_block(P, false);
        P->loop_depth--;
        wgsl_pop_scope(P);
        if (!body) return false;

        X3dIrExpr *step_e = wgsl_try_stmt_as_for_step(m, update_s);
        if (update_s && !step_e) {
            X3dIrStmt *wrap = x3d_ir_stmt_new(m, X3D_STMT_BLOCK, update_s->line);
            if (!wrap) { wgsl_oom(P); return false; }
            x3d_ir_block_push(m, wrap, update_s);
            body = wgsl_rewrite_loop_continues(m, body, wrap);
            x3d_ir_block_push(m, body, wgsl_clone_stmt(m, update_s));
        }

        X3dIrStmt *fs = x3d_ir_stmt_new(m, X3D_STMT_FOR, ln);
        if (!fs) { wgsl_oom(P); return false; }
        fs->u.for_s.init = init_s;
        fs->u.for_s.cond = cond_e;
        fs->u.for_s.step = step_e;
        fs->u.for_s.body = body;
        x3d_ir_block_push(m, blk, fs);
        return true;
    }

    if (tok_eq(t, "loop")) {
        adv_tok(P);
        if (!expect_kind(P, WTOK_LBRACE, "'{' after 'loop'")) return false;
        if (P->loop_depth >= 32u) { wgsl_err(P, ln, "loop nesting depth exceeded"); return false; }

        wgsl_push_scope(P);
        P->loop_stack[P->loop_depth++] = (WgslLoopCtx){ true, false, NULL };

        X3dIrStmt *body_blk = x3d_ir_stmt_new(m, X3D_STMT_BLOCK, ln);
        X3dIrStmt *cont_blk = NULL;
        if (!body_blk) { P->loop_depth--; wgsl_pop_scope(P); wgsl_oom(P); return false; }

        while (cur_tok(P)->kind != WTOK_RBRACE && cur_tok(P)->kind != WTOK_EOF) {
            if (tok_eq(cur_tok(P), "continuing")) {
                uint32_t cln = cur_tok(P)->line;
                adv_tok(P);
                if (!expect_kind(P, WTOK_LBRACE, "'{' after 'continuing'")) {
                    P->loop_depth--;
                    wgsl_pop_scope(P);
                    return false;
                }
                cont_blk = x3d_ir_stmt_new(m, X3D_STMT_BLOCK, cln);
                if (!cont_blk) { P->loop_depth--; wgsl_pop_scope(P); wgsl_oom(P); return false; }
                while (cur_tok(P)->kind != WTOK_RBRACE && cur_tok(P)->kind != WTOK_EOF) {
                    if (tok_eq(cur_tok(P), "break") && tok_eq(peek_tok_at(P, 1u), "if")) {
                        uint32_t bln = cur_tok(P)->line;
                        adv_tok(P); /* break */
                        adv_tok(P); /* if */
                        WgslExpr bcond = wgsl_parse_expr(P);
                        if (!bcond.ir || bcond.is_ptr_ref || bcond.type != m->t_bool ||
                            !expect_kind(P, WTOK_SEMI, "';' after 'break if'")) {
                            if (P->status == X3D_OK) wgsl_err(P, bln, "'break if' requires a bool condition");
                            P->loop_depth--;
                            wgsl_pop_scope(P);
                            return false;
                        }
                        if (cur_tok(P)->kind != WTOK_RBRACE) {
                            wgsl_err(P, cur_tok(P)->line, "'break if' must be the last statement in 'continuing'");
                            P->loop_depth--;
                            wgsl_pop_scope(P);
                            return false;
                        }
                        X3dIrStmt *ifs = x3d_ir_stmt_new(m, X3D_STMT_IF, bln);
                        X3dIrStmt *tb = x3d_ir_stmt_new(m, X3D_STMT_BLOCK, bln);
                        X3dIrStmt *bs = x3d_ir_stmt_new(m, X3D_STMT_BREAK, bln);
                        if (!ifs || !tb || !bs) { P->loop_depth--; wgsl_pop_scope(P); wgsl_oom(P); return false; }
                        x3d_ir_block_push(m, tb, bs);
                        ifs->u.if_s.cond = bcond.ir;
                        ifs->u.if_s.then_s = tb;
                        x3d_ir_block_push(m, cont_blk, ifs);
                        break;
                    }
                    if (!wgsl_parse_stmt_into(P, cont_blk)) {
                        P->loop_depth--;
                        wgsl_pop_scope(P);
                        return false;
                    }
                }
                if (!expect_kind(P, WTOK_RBRACE, "'}' after 'continuing' block")) {
                    P->loop_depth--;
                    wgsl_pop_scope(P);
                    return false;
                }
                if (cur_tok(P)->kind != WTOK_RBRACE) {
                    wgsl_err(P, cur_tok(P)->line, "'continuing' must be at the end of 'loop' block");
                    P->loop_depth--;
                    wgsl_pop_scope(P);
                    return false;
                }
                break;
            }
            if (!wgsl_parse_stmt_into(P, body_blk)) {
                P->loop_depth--;
                wgsl_pop_scope(P);
                return false;
            }
        }

        P->loop_depth--;
        wgsl_pop_scope(P);
        if (!expect_kind(P, WTOK_RBRACE, "'}' after 'loop'")) return false;

        if (cont_blk && cont_blk->u.block.count > 0u) {
            body_blk = wgsl_rewrite_loop_continues(m, body_blk, cont_blk);
            for (uint32_t i = 0u; i < cont_blk->u.block.count; ++i) {
                x3d_ir_block_push(m, body_blk, cont_blk->u.block.stmts[i]);
            }
        }

        X3dIrExpr *true_e = x3d_ir_expr_new(m, X3D_EXPR_LIT_BOOL, m->t_bool, ln);
        X3dIrStmt *ws = x3d_ir_stmt_new(m, X3D_STMT_WHILE, ln);
        if (!true_e || !ws) { wgsl_oom(P); return false; }
        true_e->u.bval = true;
        ws->u.loop_s.cond = true_e;
        ws->u.loop_s.body = body_blk;
        x3d_ir_block_push(m, blk, ws);
        return true;
    }

    if (tok_eq(t, "switch")) {
        adv_tok(P);
        WgslExpr sel = wgsl_parse_expr(P);
        if (!sel.ir || sel.is_ptr_ref) return false;
        wgsl_materialize(&sel);
        if (sel.type != m->t_i32 && sel.type != m->t_u32) {
            wgsl_err(P, ln, "'switch' selector must be i32 or u32");
            return false;
        }
        if (!expect_kind(P, WTOK_LBRACE, "'{' after 'switch' selector")) return false;

        uint32_t ccap = 8u, ccount = 0u;
        X3dIrSwitchCase *cases = (X3dIrSwitchCase *)x3d_arena_alloc(
            m->arena, (size_t)ccap * sizeof(X3dIrSwitchCase), _Alignof(X3dIrSwitchCase));
        if (!cases) { wgsl_oom(P); return false; }

        P->switch_depth++;
        while (cur_tok(P)->kind != WTOK_RBRACE && cur_tok(P)->kind != WTOK_EOF) {
            int32_t vals[32];
            bool is_defs[32];
            uint32_t scnt = 0u;

            if (match_ident(P, "default")) {
                is_defs[scnt] = true;
                vals[scnt] = 0;
                scnt++;
            } else if (match_ident(P, "case")) {
                while (cur_tok(P)->kind != WTOK_COLON && cur_tok(P)->kind != WTOK_LBRACE &&
                       cur_tok(P)->kind != WTOK_EOF) {
                    if (scnt >= 32u) { P->switch_depth--; wgsl_err(P, cur_tok(P)->line, "too many case selectors"); return false; }
                    if (match_ident(P, "default")) {
                        is_defs[scnt] = true;
                        vals[scnt] = 0;
                        scnt++;
                    } else {
                        int64_t cv = 0;
                        if (!wgsl_parse_const_i64(P, false, &cv)) { P->switch_depth--; return false; }
                        is_defs[scnt] = false;
                        vals[scnt] = (int32_t)cv;
                        scnt++;
                    }
                    if (!match_kind(P, WTOK_COMMA)) break;
                }
            } else {
                P->switch_depth--;
                wgsl_err(P, cur_tok(P)->line, "expected 'case' or 'default' inside 'switch'");
                return false;
            }
            match_kind(P, WTOK_COLON); /* Optional ':' in WGSL */

            X3dIrStmt *cbody = wgsl_parse_block(P, true);
            if (!cbody) { P->switch_depth--; return false; }
            if (cbody->u.block.count == 0u ||
                !wgsl_stmt_is_terminator(cbody->u.block.stmts[cbody->u.block.count - 1u])) {
                X3dIrStmt *bs = x3d_ir_stmt_new(m, X3D_STMT_BREAK, cbody->line);
                if (bs) x3d_ir_block_push(m, cbody, bs);
            }

            for (uint32_t si = 0u; si < scnt; ++si) {
                if (ccount >= ccap) {
                    uint32_t ncap = ccap * 2u;
                    X3dIrSwitchCase *nc = (X3dIrSwitchCase *)x3d_arena_alloc(
                        m->arena, (size_t)ncap * sizeof(X3dIrSwitchCase), _Alignof(X3dIrSwitchCase));
                    if (!nc) { P->switch_depth--; wgsl_oom(P); return false; }
                    memcpy(nc, cases, (size_t)ccount * sizeof(X3dIrSwitchCase));
                    cases = nc;
                    ccap = ncap;
                }
                cases[ccount].is_default = is_defs[si];
                cases[ccount].value = vals[si];
                cases[ccount].body = (si == 0u) ? cbody : wgsl_clone_stmt(m, cbody);
                ccount++;
            }
        }
        P->switch_depth--;
        if (!expect_kind(P, WTOK_RBRACE, "'}' after 'switch'")) return false;

        X3dIrStmt *ss = x3d_ir_stmt_new(m, X3D_STMT_SWITCH, ln);
        if (!ss) { wgsl_oom(P); return false; }
        ss->u.switch_s.selector = sel.ir;
        ss->u.switch_s.cases = cases;
        ss->u.switch_s.case_count = ccount;
        x3d_ir_block_push(m, blk, ss);
        return true;
    }

    if (tok_eq(t, "break")) {
        adv_tok(P);
        if (P->loop_depth == 0u && P->switch_depth == 0u) {
            wgsl_err(P, ln, "'break' used outside of loop or switch");
            return false;
        }
        if (!expect_kind(P, WTOK_SEMI, "';' after 'break'")) return false;
        X3dIrStmt *bs = x3d_ir_stmt_new(m, X3D_STMT_BREAK, ln);
        if (!bs) { wgsl_oom(P); return false; }
        x3d_ir_block_push(m, blk, bs);
        return true;
    }

    if (tok_eq(t, "continue")) {
        adv_tok(P);
        if (P->loop_depth == 0u) {
            wgsl_err(P, ln, "'continue' used outside of loop");
            return false;
        }
        if (!expect_kind(P, WTOK_SEMI, "';' after 'continue'")) return false;
        X3dIrStmt *cs = x3d_ir_stmt_new(m, X3D_STMT_CONTINUE, ln);
        if (!cs) { wgsl_oom(P); return false; }
        x3d_ir_block_push(m, blk, cs);
        return true;
    }

    if (tok_eq(t, "discard")) {
        adv_tok(P);
        if (!expect_kind(P, WTOK_SEMI, "';' after 'discard'")) return false;
        X3dIrStmt *ds = x3d_ir_stmt_new(m, X3D_STMT_DISCARD, ln);
        if (!ds) { wgsl_oom(P); return false; }
        x3d_ir_block_push(m, blk, ds);
        return true;
    }

    if (tok_eq(t, "return")) {
        adv_tok(P);
        WgslFuncDecl *fn = &P->funcs[P->cur_func_idx];
        X3dTypeId expected_rt = fn->orig_ret_type;

        if (expected_rt == m->t_void) {
            if (!expect_kind(P, WTOK_SEMI, "';' after void 'return'")) return false;
            X3dIrStmt *rs = x3d_ir_stmt_new(m, X3D_STMT_RETURN, ln);
            if (!rs) { wgsl_oom(P); return false; }
            x3d_ir_block_push(m, blk, rs);
            return true;
        }

        WgslExpr rv = wgsl_parse_expr(P);
        if (!rv.ir) return false;
        if (rv.is_ptr_ref || !wgsl_coerce_to(P, &rv, expected_rt)) {
            wgsl_err(P, ln, "return value type mismatch in function '%s'", fn->name ? fn->name : "");
            return false;
        }
        if (!expect_kind(P, WTOK_SEMI, "';' after 'return' value")) return false;

        /* Stage I/O Lowering: splice assignments to STAGE_OUT globals + void `return;` */
        if (P->in_selected_entry && P->entry_out_count > 0u) {
            if (!P->entry_ret_is_struct) {
                X3dVarId out_vid = P->entry_out_vars[0];
                X3dIrExpr *lhs = x3d_ir_expr_new(m, X3D_EXPR_VAR, m->vars[out_vid].type, ln);
                X3dIrStmt *as = x3d_ir_stmt_new(m, X3D_STMT_ASSIGN, ln);
                if (!lhs || !as) { wgsl_oom(P); return false; }
                lhs->u.var_id = out_vid;
                as->u.assign.op = X3D_ASSIGN_EQ;
                as->u.assign.lhs = lhs;
                as->u.assign.rhs = rv.ir;
                x3d_ir_block_push(m, blk, as);
            } else if (rv.ir->kind == X3D_EXPR_CONSTRUCT &&
                       rv.ir->u.construct.arg_count == P->entry_out_count) {
                for (uint32_t fi = 0u; fi < P->entry_out_count; ++fi) {
                    X3dVarId out_vid = P->entry_out_vars[fi];
                    X3dIrExpr *lhs = x3d_ir_expr_new(m, X3D_EXPR_VAR, m->vars[out_vid].type, ln);
                    X3dIrStmt *as = x3d_ir_stmt_new(m, X3D_STMT_ASSIGN, ln);
                    if (!lhs || !as) { wgsl_oom(P); return false; }
                    lhs->u.var_id = out_vid;
                    as->u.assign.op = X3D_ASSIGN_EQ;
                    as->u.assign.lhs = lhs;
                    as->u.assign.rhs = rv.ir->u.construct.args[fi];
                    x3d_ir_block_push(m, blk, as);
                }
            } else {
                X3dVarId src_vid = X3D_INVALID_ID;
                if (rv.ir->kind == X3D_EXPR_VAR) {
                    src_vid = rv.ir->u.var_id;
                } else {
                    char rname[32];
                    snprintf(rname, sizeof(rname), "_x3d_ret%u", P->tmp_counter++);
                    X3dIrVar tv;
                    memset(&tv, 0, sizeof(tv));
                    tv.name = rname;
                    tv.type = expected_rt;
                    tv.storage = X3D_STORAGE_FUNCTION;
                    tv.location = -1;
                    tv.read_only = true;
                    tv.init_expr = rv.ir;
                    src_vid = x3d_ir_add_var(m, &tv, false);
                    wgsl_func_push_local(P, P->cur_func_idx, src_vid);
                    X3dIrStmt *ds = x3d_ir_stmt_new(m, X3D_STMT_VAR_DECL, ln);
                    if (!ds) { wgsl_oom(P); return false; }
                    ds->u.var_decl.var_id = src_vid;
                    ds->u.var_decl.init = rv.ir;
                    x3d_ir_block_push(m, blk, ds);
                }
                for (uint32_t fi = 0u; fi < P->entry_out_count; ++fi) {
                    X3dVarId out_vid = P->entry_out_vars[fi];
                    X3dTypeId ft = m->vars[out_vid].type;
                    X3dIrExpr *lhs = x3d_ir_expr_new(m, X3D_EXPR_VAR, ft, ln);
                    X3dIrExpr *base_v = x3d_ir_expr_new(m, X3D_EXPR_VAR, expected_rt, ln);
                    X3dIrExpr *mem_e = x3d_ir_expr_new(m, X3D_EXPR_MEMBER, ft, ln);
                    X3dIrStmt *as = x3d_ir_stmt_new(m, X3D_STMT_ASSIGN, ln);
                    if (!lhs || !base_v || !mem_e || !as) { wgsl_oom(P); return false; }
                    lhs->u.var_id = out_vid;
                    base_v->u.var_id = src_vid;
                    mem_e->u.member.base = base_v;
                    mem_e->u.member.field_idx = fi;
                    as->u.assign.op = X3D_ASSIGN_EQ;
                    as->u.assign.lhs = lhs;
                    as->u.assign.rhs = mem_e;
                    x3d_ir_block_push(m, blk, as);
                }
            }
            X3dIrStmt *rs = x3d_ir_stmt_new(m, X3D_STMT_RETURN, ln);
            if (!rs) { wgsl_oom(P); return false; }
            x3d_ir_block_push(m, blk, rs);
            return true;
        }

        X3dIrStmt *rs = x3d_ir_stmt_new(m, X3D_STMT_RETURN, ln);
        if (!rs) { wgsl_oom(P); return false; }
        rs->u.ret.value = rv.ir;
        x3d_ir_block_push(m, blk, rs);
        return true;
    }

    X3dIrStmt *simple_s = NULL;
    if (!wgsl_parse_simple_stmt(P, blk, &simple_s)) return false;
    if (!expect_kind(P, WTOK_SEMI, "';' after statement")) return false;
    if (simple_s) x3d_ir_block_push(m, blk, simple_s);
    return true;
}

/* ========================================================================== *
 * Pass 1: Order-Independent Module Declarations (Consts, Types, Vars, Fns)   *
 * ========================================================================== */

typedef enum {
    WDECL_DIRECTIVE = 0,
    WDECL_ALIAS,
    WDECL_STRUCT,
    WDECL_CONST,
    WDECL_OVERRIDE,
    WDECL_VAR,
    WDECL_FN
} WgslDeclKind;

typedef struct {
    WgslDeclKind kind;
    uint32_t     start_tok;
    uint32_t     end_tok;
    bool         resolved;
} WgslTopItem;

static bool wgsl_skip_balanced(WgslParser *P, WgslTokKind open_k, WgslTokKind close_k)
{
    uint32_t start_ln = cur_tok(P)->line;
    if (!expect_kind(P, open_k, "opening delimiter")) return false;
    uint32_t depth = 1u;
    while (cur_tok(P)->kind != WTOK_EOF && depth > 0u) {
        if (cur_tok(P)->kind == open_k) depth++;
        else if (cur_tok(P)->kind == close_k) depth--;
        adv_tok(P);
    }
    if (depth > 0u) {
        wgsl_err(P, start_ln, "unclosed delimiter block");
        return false;
    }
    return true;
}

static bool wgsl_scan_top_items(WgslParser *P, WgslTopItem **out_items, uint32_t *out_count)
{
    *out_items = NULL;
    *out_count = 0u;
    uint32_t cap = 0u, count = 0u;
    WgslTopItem *items = NULL;
    P->pos = 0u;

    while (cur_tok(P)->kind != WTOK_EOF) {
        if (match_kind(P, WTOK_SEMI)) continue;

        uint32_t start = P->pos;
        /* Skip leading @attributes */
        while (match_kind(P, WTOK_AT)) {
            if (cur_tok(P)->kind != WTOK_IDENT) {
                wgsl_err(P, cur_tok(P)->line, "expected attribute identifier after '@'");
                return false;
            }
            adv_tok(P);
            if (cur_tok(P)->kind == WTOK_LPAREN) {
                if (!wgsl_skip_balanced(P, WTOK_LPAREN, WTOK_RPAREN)) return false;
            }
        }

        WgslToken *kw = cur_tok(P);
        WgslDeclKind dk = WDECL_DIRECTIVE;

        if (tok_eq(kw, "enable") || tok_eq(kw, "requires") || tok_eq(kw, "diagnostic")) {
            dk = WDECL_DIRECTIVE;
            while (cur_tok(P)->kind != WTOK_SEMI && cur_tok(P)->kind != WTOK_EOF) adv_tok(P);
            if (!expect_kind(P, WTOK_SEMI, "';' after directive")) return false;
        } else if (tok_eq(kw, "alias")) {
            dk = WDECL_ALIAS;
            while (cur_tok(P)->kind != WTOK_SEMI && cur_tok(P)->kind != WTOK_EOF) adv_tok(P);
            if (!expect_kind(P, WTOK_SEMI, "';' after 'alias'")) return false;
        } else if (tok_eq(kw, "struct")) {
            dk = WDECL_STRUCT;
            adv_tok(P);
            if (!expect_ident_dup(P, "struct name")) return false;
            if (!wgsl_skip_balanced(P, WTOK_LBRACE, WTOK_RBRACE)) return false;
            match_kind(P, WTOK_SEMI);
        } else if (tok_eq(kw, "const")) {
            dk = WDECL_CONST;
            while (cur_tok(P)->kind != WTOK_SEMI && cur_tok(P)->kind != WTOK_EOF) adv_tok(P);
            if (!expect_kind(P, WTOK_SEMI, "';' after 'const'")) return false;
        } else if (tok_eq(kw, "override")) {
            dk = WDECL_OVERRIDE;
            while (cur_tok(P)->kind != WTOK_SEMI && cur_tok(P)->kind != WTOK_EOF) adv_tok(P);
            if (!expect_kind(P, WTOK_SEMI, "';' after 'override'")) return false;
        } else if (tok_eq(kw, "var")) {
            dk = WDECL_VAR;
            while (cur_tok(P)->kind != WTOK_SEMI && cur_tok(P)->kind != WTOK_EOF) adv_tok(P);
            if (!expect_kind(P, WTOK_SEMI, "';' after module 'var'")) return false;
        } else if (tok_eq(kw, "fn")) {
            dk = WDECL_FN;
            adv_tok(P);
            while (cur_tok(P)->kind != WTOK_LBRACE && cur_tok(P)->kind != WTOK_EOF) adv_tok(P);
            if (!wgsl_skip_balanced(P, WTOK_LBRACE, WTOK_RBRACE)) return false;
        } else if (tok_eq(kw, "const_assert")) {
            dk = WDECL_DIRECTIVE;
            while (cur_tok(P)->kind != WTOK_SEMI && cur_tok(P)->kind != WTOK_EOF) adv_tok(P);
            if (!expect_kind(P, WTOK_SEMI, "';' after 'const_assert'")) return false;
        } else {
            wgsl_err(P, kw->line, "unexpected top-level token '%.*s'", (int)kw->len, kw->text);
            return false;
        }

        if (count >= cap) {
            uint32_t ncap = cap ? cap * 2u : 32u;
            WgslTopItem *ni = (WgslTopItem *)x3d_arena_alloc(
                P->m->arena, (size_t)ncap * sizeof(WgslTopItem), _Alignof(WgslTopItem));
            if (!ni) { wgsl_oom(P); return false; }
            if (count && items) memcpy(ni, items, (size_t)count * sizeof(WgslTopItem));
            items = ni;
            cap = ncap;
        }
        items[count].kind = dk;
        items[count].start_tok = start;
        items[count].end_tok = P->pos;
        items[count].resolved = (dk == WDECL_DIRECTIVE);
        count++;
    }

    *out_items = items;
    *out_count = count;
    return true;
}

static uint32_t align_up32(uint32_t v, uint32_t a)
{
    if (a <= 1u) return v;
    return (v + (a - 1u)) & ~(a - 1u);
}

static bool wgsl_parse_struct_decl(WgslParser *P)
{
    X3dIrModule *m = P->m;
    WgslAttrSet sattrs;
    if (!wgsl_parse_attrs(P, &sattrs)) return false;
    uint32_t sln = cur_tok(P)->line;
    if (!match_ident(P, "struct")) return false;
    char *sname = expect_ident_dup(P, "struct name");
    if (!sname) return false;
    if (wgsl_find_struct(P, sname, strlen(sname))) {
        wgsl_err(P, sln, "duplicate struct definition '%s'", sname);
        return false;
    }
    if (!expect_kind(P, WTOK_LBRACE, "'{' in struct declaration")) return false;

    uint32_t fcap = 8u, fcount = 0u;
    X3dIrField *ir_fields = (X3dIrField *)x3d_arena_alloc(
        m->arena, (size_t)fcap * sizeof(X3dIrField), _Alignof(X3dIrField));
    WgslStructFieldMeta *m_fields = (WgslStructFieldMeta *)x3d_arena_alloc(
        m->arena, (size_t)fcap * sizeof(WgslStructFieldMeta), _Alignof(WgslStructFieldMeta));
    if (!ir_fields || !m_fields) { wgsl_oom(P); return false; }

    bool any_custom_layout = false;
    while (cur_tok(P)->kind != WTOK_RBRACE && cur_tok(P)->kind != WTOK_EOF) {
        WgslAttrSet fattrs;
        if (!wgsl_parse_attrs(P, &fattrs)) return false;
        uint32_t fln = cur_tok(P)->line;
        char *fname = expect_ident_dup(P, "struct member name");
        if (!fname || !expect_kind(P, WTOK_COLON, "':' after struct member name")) return false;
        X3dTypeId ft = wgsl_parse_type(P);
        if (ft == X3D_INVALID_ID) return false;

        if (fcount >= fcap) {
            uint32_t ncap = fcap * 2u;
            X3dIrField *nif = (X3dIrField *)x3d_arena_alloc(
                m->arena, (size_t)ncap * sizeof(X3dIrField), _Alignof(X3dIrField));
            WgslStructFieldMeta *nmf = (WgslStructFieldMeta *)x3d_arena_alloc(
                m->arena, (size_t)ncap * sizeof(WgslStructFieldMeta), _Alignof(WgslStructFieldMeta));
            if (!nif || !nmf) { wgsl_oom(P); return false; }
            memcpy(nif, ir_fields, (size_t)fcount * sizeof(X3dIrField));
            memcpy(nmf, m_fields, (size_t)fcount * sizeof(WgslStructFieldMeta));
            ir_fields = nif;
            m_fields = nmf;
            fcap = ncap;
        }

        if (fattrs.has_align || fattrs.has_size) any_custom_layout = true;

        memset(&ir_fields[fcount], 0, sizeof(X3dIrField));
        ir_fields[fcount].name = fname;
        ir_fields[fcount].type = ft;
        ir_fields[fcount].location = -1;
        ir_fields[fcount].builtin = X3D_BUILTIN_NONE;
        ir_fields[fcount].interp = X3D_INTERP_SMOOTH;

        m_fields[fcount].name = fname;
        m_fields[fcount].type = ft;
        m_fields[fcount].attrs = fattrs;
        fcount++;

        if (ft < m->type_count && m->types[ft].kind == X3D_TYPE_RUNTIME_ARRAY &&
            cur_tok(P)->kind != WTOK_RBRACE) {
            if (match_kind(P, WTOK_COMMA) && cur_tok(P)->kind == WTOK_RBRACE) break;
            wgsl_err(P, fln, "runtime-sized array must be the last member of a struct");
            return false;
        }
        if (!match_kind(P, WTOK_COMMA)) break;
    }

    if (!expect_kind(P, WTOK_RBRACE, "'}' after struct fields")) return false;
    match_kind(P, WTOK_SEMI);
    if (fcount == 0u) {
        wgsl_err(P, sln, "WGSL struct '%s' must have at least one member", sname);
        return false;
    }

    if (any_custom_layout) {
        uint32_t off = 0u;
        for (uint32_t i = 0u; i < fcount; ++i) {
            uint32_t nat_a = 4u;
            uint32_t nat_sz = x3d_ir_type_std140_size(m, ir_fields[i].type, &nat_a);
            uint32_t fa = m_fields[i].attrs.has_align ? m_fields[i].attrs.align : nat_a;
            uint32_t fsz = m_fields[i].attrs.has_size ? m_fields[i].attrs.size : nat_sz;
            off = align_up32(off, fa);
            ir_fields[i].offset = off;
            ir_fields[i].align = fa;
            off += fsz;
        }
    }

    X3dIrType st;
    memset(&st, 0, sizeof(st));
    st.kind = X3D_TYPE_STRUCT;
    st.struct_name = sname;
    st.field_count = fcount;
    st.fields = ir_fields;
    X3dTypeId st_id = x3d_ir_add_type(m, &st);
    if (st_id == X3D_INVALID_ID) { wgsl_oom(P); return false; }

    if (P->struct_count >= P->struct_cap) {
        uint32_t ncap = P->struct_cap ? P->struct_cap * 2u : 16u;
        WgslStructMeta *ns = (WgslStructMeta *)x3d_arena_alloc(
            m->arena, (size_t)ncap * sizeof(WgslStructMeta), _Alignof(WgslStructMeta));
        if (!ns) { wgsl_oom(P); return false; }
        if (P->struct_count && P->structs) memcpy(ns, P->structs, (size_t)P->struct_count * sizeof(WgslStructMeta));
        P->structs = ns;
        P->struct_cap = ncap;
    }
    WgslStructMeta *dst = &P->structs[P->struct_count++];
    dst->name = sname;
    dst->type_id = st_id;
    dst->field_count = fcount;
    dst->fields = m_fields;
    return true;
}

static bool wgsl_parse_alias_decl(WgslParser *P)
{
    uint32_t ln = cur_tok(P)->line;
    if (!match_ident(P, "alias")) return false;
    char *aname = expect_ident_dup(P, "alias name");
    if (!aname || !expect_kind(P, WTOK_EQ, "'=' in alias declaration")) return false;
    X3dTypeId tid = wgsl_parse_type(P);
    if (tid == X3D_INVALID_ID || !expect_kind(P, WTOK_SEMI, "';' after alias")) return false;
    if (wgsl_find_alias(P, aname, strlen(aname)) != X3D_INVALID_ID) {
        wgsl_err(P, ln, "redefinition of type alias '%s'", aname);
        return false;
    }
    if (P->alias_count >= P->alias_cap) {
        uint32_t ncap = P->alias_cap ? P->alias_cap * 2u : 16u;
        WgslTypeAlias *na = (WgslTypeAlias *)x3d_arena_alloc(
            P->m->arena, (size_t)ncap * sizeof(WgslTypeAlias), _Alignof(WgslTypeAlias));
        if (!na) { wgsl_oom(P); return false; }
        if (P->alias_count && P->aliases) memcpy(na, P->aliases, (size_t)P->alias_count * sizeof(WgslTypeAlias));
        P->aliases = na;
        P->alias_cap = ncap;
    }
    P->aliases[P->alias_count++] = (WgslTypeAlias){ aname, tid };
    return true;
}

static bool wgsl_type_is_handle_or_arr(const X3dIrModule *m, X3dTypeId tid)
{
    while (tid < m->type_count && m->types[tid].kind == X3D_TYPE_ARRAY) {
        tid = m->types[tid].elem_type;
    }
    if (tid >= m->type_count) return false;
    X3dIrTypeKind k = m->types[tid].kind;
    return k == X3D_TYPE_TEXTURE || k == X3D_TYPE_SAMPLER || k == X3D_TYPE_COMBINED_SAMPLER;
}

static bool wgsl_parse_module_val_or_var(WgslParser *P, WgslDeclKind dk, bool scalar_const_pass)
{
    X3dIrModule *m = P->m;
    WgslAttrSet attrs;
    if (!wgsl_parse_attrs(P, &attrs)) return false;
    uint32_t ln = cur_tok(P)->line;
    adv_tok(P); /* const / override / var */

    bool has_sc = false;
    X3dStorageClass sc = X3D_STORAGE_PRIVATE;
    bool access_ro = true;
    bool has_access = false;

    if (dk == WDECL_VAR && match_kind(P, WTOK_LT)) {
        has_sc = true;
        if (!wgsl_parse_address_space(P, &sc)) return false;
        if (sc == X3D_STORAGE_FUNCTION) {
            wgsl_err(P, ln, "module-scope 'var' cannot use 'function' address space");
            return false;
        }
        access_ro = (sc == X3D_STORAGE_UNIFORM || sc == X3D_STORAGE_STORAGE);
        if (match_kind(P, WTOK_COMMA) && cur_tok(P)->kind != WTOK_GT && cur_tok(P)->kind != WTOK_SHR) {
            WgslToken *am = cur_tok(P);
            has_access = true;
            if (tok_eq(am, "read")) access_ro = true;
            else if (tok_eq(am, "read_write")) access_ro = false;
            else {
                wgsl_err(P, am->line, "invalid access mode '%.*s'", (int)am->len, am->text);
                return false;
            }
            adv_tok(P);
            match_kind(P, WTOK_COMMA);
        }
        if (has_access && sc != X3D_STORAGE_STORAGE) {
            wgsl_err(P, ln, "explicit access mode on 'var' is only valid for 'storage' address space");
            return false;
        }
        if (!expect_template_gt(P)) return false;
    }

    char *vname = expect_ident_dup(P, "declaration identifier");
    if (!vname) return false;

    X3dTypeId explicit_t = X3D_INVALID_ID;
    bool tex_ro = false;
    if (match_kind(P, WTOK_COLON)) {
        explicit_t = wgsl_parse_type_ex(P, &tex_ro);
        if (explicit_t == X3D_INVALID_ID) return false;
    }

    bool has_init = match_kind(P, WTOK_EQ);

    if (scalar_const_pass) {
        if (dk == WDECL_VAR || !has_init) return false;
        if (explicit_t != X3D_INVALID_ID && !wgsl_is_scalar(m, explicit_t)) return false;
        WgslConstVal cv = wgsl_eval_const_prec(P, 1, false);
        if (!cv.valid || !expect_kind(P, WTOK_SEMI, "';'")) return false;
        if (explicit_t != X3D_INVALID_ID) {
            if (explicit_t == m->t_i32) { cv.u.i64 = (int32_t)cval_as_i64(m, &cv); cv.type = m->t_i32; cv.abs_kind = WABS_NONE; }
            else if (explicit_t == m->t_u32) { cv.u.u64 = (uint32_t)cval_as_i64(m, &cv); cv.type = m->t_u32; cv.abs_kind = WABS_NONE; }
            else if (explicit_t == m->t_f32 || explicit_t == m->t_f16) { cv.u.f64 = cval_as_f64(m, &cv); cv.type = explicit_t; cv.abs_kind = WABS_NONE; }
            else if (explicit_t == m->t_bool) { cv.type = m->t_bool; cv.abs_kind = WABS_NONE; }
        }
        if (dk == WDECL_CONST) {
            WgslSym csym;
            memset(&csym, 0, sizeof(csym));
            csym.name = vname;
            csym.kind = WSYM_CONST_SCALAR;
            csym.type = cv.type;
            csym.read_only = true;
            csym.cval = cv;
            return wgsl_add_sym(P, &csym, ln) != NULL;
        }
        /* WDECL_OVERRIDE: also emit global const X3dIrVar + constant value */
        X3dTypeId ot = (explicit_t != X3D_INVALID_ID) ? explicit_t : cv.type;
        X3dIrExpr *ie = NULL;
        if (ot == m->t_bool) { ie = x3d_ir_expr_new(m, X3D_EXPR_LIT_BOOL, ot, ln); if (ie) ie->u.bval = cv.u.b; }
        else if (ot == m->t_u32) { ie = x3d_ir_expr_new(m, X3D_EXPR_LIT_UINT, ot, ln); if (ie) ie->u.uval = (uint32_t)cv.u.u64; }
        else if (ot == m->t_f32 || ot == m->t_f16) { ie = x3d_ir_expr_new(m, X3D_EXPR_LIT_FLOAT, ot, ln); if (ie) ie->u.fval = (float)cv.u.f64; }
        else { ie = x3d_ir_expr_new(m, X3D_EXPR_LIT_INT, m->t_i32, ln); if (ie) ie->u.ival = (int32_t)cv.u.i64; ot = m->t_i32; }

        X3dIrVar gv;
        memset(&gv, 0, sizeof(gv));
        gv.name = vname;
        gv.type = ot;
        gv.storage = X3D_STORAGE_PRIVATE;
        gv.location = -1;
        gv.is_const = true;
        gv.read_only = true;
        gv.init_expr = ie;
        X3dVarId gvid = x3d_ir_add_var(m, &gv, true);

        WgslSym osym;
        memset(&osym, 0, sizeof(osym));
        osym.name = vname;
        osym.kind = WSYM_VAR;
        osym.type = ot;
        osym.storage = X3D_STORAGE_PRIVATE;
        osym.read_only = true;
        osym.var_id = gvid;
        osym.cval = cv;
        osym.cval.abs_kind = WABS_NONE;
        return wgsl_add_sym(P, &osym, ln) != NULL;
    }

    /* Full module var / composite const / uninitialized override pass */
    WgslExpr init_e = wgsl_make_val_expr(NULL, WABS_NONE);
    if (has_init) {
        init_e = wgsl_parse_expr(P);
        if (!init_e.ir || init_e.is_ptr_ref) {
            wgsl_err(P, ln, "invalid module-scope initializer for '%s'", vname);
            return false;
        }
    }
    if (!expect_kind(P, WTOK_SEMI, "';' after module declaration")) return false;

    if (dk == WDECL_CONST && !has_init) {
        wgsl_err(P, ln, "module 'const' requires an initializer");
        return false;
    }
    if (explicit_t == X3D_INVALID_ID && !has_init) {
        wgsl_err(P, ln, "module declaration '%s' requires an explicit type or initializer", vname);
        return false;
    }

    X3dTypeId final_t = explicit_t;
    if (final_t != X3D_INVALID_ID) {
        if (has_init && !wgsl_coerce_to(P, &init_e, final_t)) {
            wgsl_err(P, ln, "initializer type mismatch on module declaration '%s'", vname);
            return false;
        }
    } else {
        wgsl_materialize(&init_e);
        final_t = init_e.type;
    }

    bool is_ro = true;
    if (dk == WDECL_VAR) {
        if (!has_sc) {
            if (!wgsl_type_is_handle_or_arr(m, final_t)) {
                wgsl_err(P, ln, "module 'var' '%s' of non-texture/sampler type requires an address space", vname);
                return false;
            }
            sc = X3D_STORAGE_UNIFORM_CONSTANT;
            is_ro = tex_ro;
        } else {
            is_ro = (sc == X3D_STORAGE_UNIFORM) ? true :
                    ((sc == X3D_STORAGE_STORAGE) ? access_ro : false);
        }
        if (has_init && sc != X3D_STORAGE_PRIVATE) {
            wgsl_err(P, ln, "only 'private' module-scope variables may have an initializer");
            return false;
        }
    } else {
        sc = X3D_STORAGE_PRIVATE;
        is_ro = true;
        if (dk == WDECL_OVERRIDE && !has_init) {
            init_e.ir = x3d_ir_zero_expr(m, final_t, ln);
        }
    }

    X3dIrVar gv;
    memset(&gv, 0, sizeof(gv));
    gv.name = vname;
    gv.type = final_t;
    gv.storage = sc;
    gv.location = -1;
    gv.group = attrs.has_group ? attrs.group : 0u;
    gv.binding = attrs.has_binding ? attrs.binding : 0u;
    gv.is_const = (dk != WDECL_VAR);
    gv.read_only = is_ro;
    gv.init_expr = init_e.ir;
    X3dVarId gvid = x3d_ir_add_var(m, &gv, true);
    if (gvid == X3D_INVALID_ID) { wgsl_oom(P); return false; }

    WgslSym vsym;
    memset(&vsym, 0, sizeof(vsym));
    vsym.name = vname;
    vsym.kind = WSYM_VAR;
    vsym.type = final_t;
    vsym.storage = sc;
    vsym.read_only = is_ro;
    vsym.var_id = gvid;
    return wgsl_add_sym(P, &vsym, ln) != NULL;
}

/* ========================================================================== *
 * Function Headers, Stage I/O Lowering, Call Graph & x3d_parse_wgsl          *
 * ========================================================================== */

static bool wgsl_parse_fn_header(WgslParser *P, uint32_t item_end_tok)
{
    X3dIrModule *m = P->m;
    WgslAttrSet fn_attrs;
    if (!wgsl_parse_attrs(P, &fn_attrs)) return false;
    uint32_t ln = cur_tok(P)->line;
    if (!expect_kind(P, WTOK_IDENT, "'fn'") && P->status != X3D_OK) return false;
    /* Note: expect_kind consumed 'fn' above */
    char *fname = expect_ident_dup(P, "function name");
    if (!fname) return false;
    if (wgsl_find_func(P, fname, strlen(fname)) >= 0) {
        wgsl_err(P, ln, "duplicate function declaration '%s'", fname);
        return false;
    }

    if (fn_attrs.has_stage && fn_attrs.stage == X3D_STAGE_COMPUTE && !fn_attrs.has_workgroup_size) {
        wgsl_err(P, ln, "@compute entry point '%s' requires @workgroup_size", fname);
        return false;
    }
    if (fn_attrs.has_workgroup_size && (!fn_attrs.has_stage || fn_attrs.stage != X3D_STAGE_COMPUTE)) {
        wgsl_err(P, ln, "@workgroup_size is only allowed on @compute functions");
        return false;
    }

    if (!expect_kind(P, WTOK_LPAREN, "'(' after function name")) return false;
    uint32_t pcap = 4u, pcount = 0u;
    WgslParamDecl *params = (WgslParamDecl *)x3d_arena_alloc(
        m->arena, (size_t)pcap * sizeof(WgslParamDecl), _Alignof(WgslParamDecl));
    if (!params) { wgsl_oom(P); return false; }

    while (cur_tok(P)->kind != WTOK_RPAREN && cur_tok(P)->kind != WTOK_EOF) {
        WgslAttrSet pattrs;
        if (!wgsl_parse_attrs(P, &pattrs)) return false;
        char *pname = expect_ident_dup(P, "parameter name");
        if (!pname || !expect_kind(P, WTOK_COLON, "':' after parameter name")) return false;
        bool ptr_ro = false;
        X3dTypeId pt = wgsl_parse_type_ex(P, &ptr_ro);
        if (pt == X3D_INVALID_ID) return false;

        if (pcount >= pcap) {
            uint32_t ncap = pcap * 2u;
            WgslParamDecl *np = (WgslParamDecl *)x3d_arena_alloc(
                m->arena, (size_t)ncap * sizeof(WgslParamDecl), _Alignof(WgslParamDecl));
            if (!np) { wgsl_oom(P); return false; }
            memcpy(np, params, (size_t)pcount * sizeof(WgslParamDecl));
            params = np;
            pcap = ncap;
        }
        WgslParamDecl *pd = &params[pcount++];
        memset(pd, 0, sizeof(*pd));
        pd->name = pname;
        pd->orig_type = pt;
        pd->lowered_type = pt;
        pd->attrs = pattrs;
        if (pt < m->type_count && m->types[pt].kind == X3D_TYPE_PTR) {
            if (fn_attrs.has_stage) {
                wgsl_err(P, ln, "entry point '%s' cannot take pointer parameter '%s'", fname, pname);
                return false;
            }
            pd->is_ptr_param = true;
            pd->ptr_read_only = ptr_ro;
            pd->ptr_storage = m->types[pt].ptr_storage;
            pd->lowered_type = m->types[pt].elem_type;
        }
        if (!match_kind(P, WTOK_COMMA)) break;
    }
    if (!expect_kind(P, WTOK_RPAREN, "')' after parameter list")) return false;

    WgslAttrSet ret_attrs;
    memset(&ret_attrs, 0, sizeof(ret_attrs));
    ret_attrs.location = -1;
    X3dTypeId ret_t = m->t_void;
    if (match_kind(P, WTOK_ARROW)) {
        if (!wgsl_parse_attrs(P, &ret_attrs)) return false;
        ret_t = wgsl_parse_type(P);
        if (ret_t == X3D_INVALID_ID) return false;
    }

    if (cur_tok(P)->kind != WTOK_LBRACE) {
        wgsl_err(P, cur_tok(P)->line, "expected '{' to start body of function '%s'", fname);
        return false;
    }

    if (P->func_count >= P->func_cap) {
        uint32_t ncap = P->func_cap ? P->func_cap * 2u : 16u;
        WgslFuncDecl *nf = (WgslFuncDecl *)x3d_arena_alloc(
            m->arena, (size_t)ncap * sizeof(WgslFuncDecl), _Alignof(WgslFuncDecl));
        if (!nf) { wgsl_oom(P); return false; }
        if (P->func_count && P->funcs) memcpy(nf, P->funcs, (size_t)P->func_count * sizeof(WgslFuncDecl));
        P->funcs = nf;
        P->func_cap = ncap;
    }

    WgslFuncDecl *fd = &P->funcs[P->func_count++];
    memset(fd, 0, sizeof(*fd));
    fd->name = fname;
    fd->decl_line = ln;
    fd->fn_attrs = fn_attrs;
    fd->ret_attrs = ret_attrs;
    fd->orig_ret_type = ret_t;
    fd->ir_ret_type = ret_t;
    fd->param_count = pcount;
    fd->params = params;
    fd->body_tok_start = P->pos;
    fd->body_tok_end = item_end_tok;
    return true;
}

static bool wgsl_select_entry_func(WgslParser *P)
{
    const char *req = (P->opts && P->opts->entry_point && P->opts->entry_point[0])
                      ? P->opts->entry_point : NULL;
    P->selected_entry_idx = X3D_INVALID_ID;

    if (req) {
        int32_t exact = wgsl_find_func(P, req, strlen(req));
        if (exact >= 0) {
            const WgslFuncDecl *fd = &P->funcs[exact];
            if (!fd->fn_attrs.has_stage || fd->fn_attrs.stage != P->opts->stage) {
                wgsl_err(P, fd->decl_line, "entry function '%s' does not match requested shader stage", req);
                return false;
            }
            P->selected_entry_idx = (uint32_t)exact;
            return true;
        }
        if (strcmp(req, "main") != 0) {
            wgsl_err(P, 1u, "requested entry point '%s' not found in WGSL module", req);
            return false;
        }
    }

    /* Fallback when entry_point is NULL/"" or default "main" and no "main" exists:
     * select uniquely matching @vertex/@fragment/@compute entry point if unambiguous. */
    uint32_t matches = 0u;
    uint32_t match_idx = X3D_INVALID_ID;
    for (uint32_t i = 0u; i < P->func_count; ++i) {
        if (P->funcs[i].fn_attrs.has_stage && P->funcs[i].fn_attrs.stage == P->opts->stage) {
            matches++;
            match_idx = i;
        }
    }
    if (matches == 1u) {
        P->selected_entry_idx = match_idx;
        return true;
    }
    if (matches > 1u) {
        wgsl_err(P, 1u, "multiple WGSL entry points for stage; specify opts->entry_point explicitly");
    } else {
        wgsl_err(P, 1u, "no WGSL entry point found matching requested shader stage");
    }
    return false;
}

static bool wgsl_global_name_exists(const X3dIrModule *m, const char *name)
{
    if (!name) return false;
    for (uint32_t i = 0u; i < m->global_count; ++i) {
        X3dVarId gid = m->globals[i];
        if (gid < m->var_count && m->vars[gid].name && strcmp(m->vars[gid].name, name) == 0) {
            return true;
        }
    }
    return false;
}

static X3dVarId wgsl_add_stage_global(WgslParser *P, const char *raw_name, X3dTypeId type,
                                      X3dStorageClass sc, const WgslAttrSet *attrs, uint32_t line)
{
    X3dIrModule *m = P->m;
    if (!attrs->has_location && !attrs->has_builtin) {
        wgsl_err(P, line, "entry point stage I/O '%s' requires @location or @builtin attribute",
                 raw_name ? raw_name : "<ret>");
        return X3D_INVALID_ID;
    }

    X3dBuiltin bi = attrs->has_builtin ? attrs->builtin : X3D_BUILTIN_NONE;
    if (P->opts->stage == X3D_STAGE_FRAGMENT && sc == X3D_STORAGE_STAGE_IN && bi == X3D_BUILTIN_POSITION) {
        bi = X3D_BUILTIN_FRAG_COORD;
    }

    X3dIrInterp interp = attrs->interp;
    if (!attrs->has_interp && bi == X3D_BUILTIN_NONE && wgsl_is_int_or_ivec(m, type)) {
        if ((P->opts->stage == X3D_STAGE_VERTEX && sc == X3D_STORAGE_STAGE_OUT) ||
            (P->opts->stage == X3D_STAGE_FRAGMENT && sc == X3D_STORAGE_STAGE_IN)) {
            interp = X3D_INTERP_FLAT;
        }
    }

    char name_buf[160];
    const char *base = (raw_name && raw_name[0]) ? raw_name : "out_color";
    if (bi != X3D_BUILTIN_NONE) {
        snprintf(name_buf, sizeof(name_buf), "_x3d_bi_%s", base);
    } else if (!wgsl_global_name_exists(m, base)) {
        snprintf(name_buf, sizeof(name_buf), "%s", base);
    } else {
        snprintf(name_buf, sizeof(name_buf), "x3d_%s_%s",
                 (sc == X3D_STORAGE_STAGE_OUT) ? "out" : "in", base);
    }
    if (wgsl_global_name_exists(m, name_buf)) {
        char uniq[176];
        snprintf(uniq, sizeof(uniq), "%s_%u", name_buf, P->tmp_counter++);
        memcpy(name_buf, uniq, sizeof(name_buf));
        name_buf[sizeof(name_buf) - 1u] = '\0';
    }

    X3dIrVar gv;
    memset(&gv, 0, sizeof(gv));
    gv.name = name_buf;
    gv.type = type;
    gv.storage = sc;
    gv.builtin = bi;
    gv.interp = interp;
    gv.location = (bi != X3D_BUILTIN_NONE) ? -1 : (attrs->has_location ? attrs->location : -1);
    gv.read_only = (sc == X3D_STORAGE_STAGE_IN);
    gv.invariant = attrs->invariant;
    return x3d_ir_add_var(m, &gv, true);
}

static bool wgsl_setup_selected_entry_outputs(WgslParser *P, WgslFuncDecl *ef)
{
    X3dIrModule *m = P->m;
    P->entry_orig_ret_type = ef->orig_ret_type;
    P->entry_ret_is_struct = false;
    P->entry_out_count = 0u;
    P->entry_out_vars = NULL;
    ef->ir_ret_type = m->t_void;

    if (ef->orig_ret_type == m->t_void) return true;

    const WgslStructMeta *sm = wgsl_find_struct_by_type(P, ef->orig_ret_type);
    if (sm) {
        P->entry_ret_is_struct = true;
        P->entry_out_count = sm->field_count;
        P->entry_out_vars = (X3dVarId *)x3d_arena_alloc(
            m->arena, (size_t)sm->field_count * sizeof(X3dVarId), _Alignof(X3dVarId));
        if (!P->entry_out_vars) { wgsl_oom(P); return false; }
        for (uint32_t fi = 0u; fi < sm->field_count; ++fi) {
            X3dVarId gvid = wgsl_add_stage_global(P, sm->fields[fi].name, sm->fields[fi].type,
                                                  X3D_STORAGE_STAGE_OUT, &sm->fields[fi].attrs, ef->decl_line);
            if (gvid == X3D_INVALID_ID) return false;
            P->entry_out_vars[fi] = gvid;
        }
        return true;
    }

    P->entry_ret_is_struct = false;
    P->entry_out_count = 1u;
    P->entry_out_vars = (X3dVarId *)x3d_arena_alloc(m->arena, sizeof(X3dVarId), _Alignof(X3dVarId));
    if (!P->entry_out_vars) { wgsl_oom(P); return false; }
    char def_name[32];
    if (ef->ret_attrs.has_location && ef->ret_attrs.location > 0) {
        snprintf(def_name, sizeof(def_name), "out_color%d", ef->ret_attrs.location);
    } else {
        snprintf(def_name, sizeof(def_name), "out_color");
    }
    X3dVarId gvid = wgsl_add_stage_global(P, def_name, ef->orig_ret_type,
                                          X3D_STORAGE_STAGE_OUT, &ef->ret_attrs, ef->decl_line);
    if (gvid == X3D_INVALID_ID) return false;
    P->entry_out_vars[0] = gvid;
    return true;
}

static bool wgsl_stmt_always_returns(const X3dIrStmt *s)
{
    if (!s) return false;
    switch (s->kind) {
        case X3D_STMT_RETURN:
        case X3D_STMT_DISCARD:
            return true;
        case X3D_STMT_BLOCK:
            for (uint32_t i = 0u; i < s->u.block.count; ++i) {
                if (wgsl_stmt_always_returns(s->u.block.stmts[i])) return true;
            }
            return false;
        case X3D_STMT_IF:
            return s->u.if_s.else_s &&
                   wgsl_stmt_always_returns(s->u.if_s.then_s) &&
                   wgsl_stmt_always_returns(s->u.if_s.else_s);
        case X3D_STMT_SWITCH: {
            bool has_def = false;
            for (uint32_t i = 0u; i < s->u.switch_s.case_count; ++i) {
                if (s->u.switch_s.cases[i].is_default) has_def = true;
                if (!wgsl_stmt_always_returns(s->u.switch_s.cases[i].body)) return false;
            }
            return has_def;
        }
        default:
            return false;
    }
}

static bool wgsl_parse_func_body(WgslParser *P, uint32_t fn_idx)
{
    X3dIrModule *m = P->m;
    WgslFuncDecl *fn = &P->funcs[fn_idx];
    P->cur_func_idx = fn_idx;
    P->in_selected_entry = (fn_idx == P->selected_entry_idx);
    P->dry_run_other_entry = (fn->fn_attrs.has_stage && !P->in_selected_entry);

    wgsl_push_scope(P);

    if (P->in_selected_entry) {
        fn->ir_param_count = 0u;
        fn->ir_params = NULL;
        for (uint32_t pi = 0u; pi < fn->param_count; ++pi) {
            const WgslParamDecl *pd = &fn->params[pi];
            const WgslStructMeta *sm = wgsl_find_struct_by_type(P, pd->orig_type);
            if (sm) {
                X3dVarId *fvars = (X3dVarId *)x3d_arena_alloc(
                    m->arena, (size_t)sm->field_count * sizeof(X3dVarId), _Alignof(X3dVarId));
                if (!fvars) { wgsl_pop_scope(P); wgsl_oom(P); return false; }
                for (uint32_t fi = 0u; fi < sm->field_count; ++fi) {
                    X3dVarId gvid = wgsl_add_stage_global(P, sm->fields[fi].name, sm->fields[fi].type,
                                                          X3D_STORAGE_STAGE_IN, &sm->fields[fi].attrs, fn->decl_line);
                    if (gvid == X3D_INVALID_ID) { wgsl_pop_scope(P); return false; }
                    fvars[fi] = gvid;
                }
                WgslSym psym;
                memset(&psym, 0, sizeof(psym));
                psym.name = pd->name;
                psym.kind = WSYM_ENTRY_IN_STRUCT;
                psym.type = pd->orig_type;
                psym.storage = X3D_STORAGE_STAGE_IN;
                psym.read_only = true;
                psym.field_count = sm->field_count;
                psym.field_vars = fvars;
                if (!wgsl_add_sym(P, &psym, fn->decl_line)) { wgsl_pop_scope(P); return false; }
            } else {
                X3dVarId gvid = wgsl_add_stage_global(P, pd->name, pd->orig_type,
                                                      X3D_STORAGE_STAGE_IN, &pd->attrs, fn->decl_line);
                if (gvid == X3D_INVALID_ID) { wgsl_pop_scope(P); return false; }
                WgslSym psym;
                memset(&psym, 0, sizeof(psym));
                psym.name = pd->name;
                psym.kind = WSYM_VAR;
                psym.type = pd->orig_type;
                psym.storage = X3D_STORAGE_STAGE_IN;
                psym.read_only = true;
                psym.var_id = gvid;
                if (!wgsl_add_sym(P, &psym, fn->decl_line)) { wgsl_pop_scope(P); return false; }
            }
        }
        if (!wgsl_setup_selected_entry_outputs(P, fn)) {
            wgsl_pop_scope(P);
            return false;
        }
    } else {
        fn->ir_param_count = fn->param_count;
        if (fn->param_count > 0u) {
            fn->ir_params = (X3dIrParam *)x3d_arena_alloc(
                m->arena, (size_t)fn->param_count * sizeof(X3dIrParam), _Alignof(X3dIrParam));
            if (!fn->ir_params) { wgsl_pop_scope(P); wgsl_oom(P); return false; }
        }
        for (uint32_t pi = 0u; pi < fn->param_count; ++pi) {
            const WgslParamDecl *pd = &fn->params[pi];
            X3dIrVar pv;
            memset(&pv, 0, sizeof(pv));
            pv.name = pd->name;
            pv.type = pd->lowered_type;
            pv.storage = X3D_STORAGE_FUNCTION;
            pv.location = -1;
            pv.read_only = pd->is_ptr_param ? pd->ptr_read_only : true;
            X3dVarId pvid = x3d_ir_add_var(m, &pv, false);
            fn->ir_params[pi].var_id = pvid;
            fn->ir_params[pi].dir = (pd->is_ptr_param && !pd->ptr_read_only) ? X3D_PARAM_INOUT : X3D_PARAM_IN;

            WgslSym psym;
            memset(&psym, 0, sizeof(psym));
            psym.name = pd->name;
            if (pd->is_ptr_param) {
                psym.kind = WSYM_INOUT_PTR_PARAM;
                psym.type = pd->orig_type;
                psym.pointee_type = pd->lowered_type;
                psym.storage = pd->ptr_storage;
                psym.read_only = pd->ptr_read_only;
                psym.var_id = pvid;
            } else {
                psym.kind = WSYM_VAR;
                psym.type = pd->lowered_type;
                psym.storage = X3D_STORAGE_STAGE_IN; /* Disallow assignment to value parameter */
                psym.read_only = true;
                psym.var_id = pvid;
            }
            if (!wgsl_add_sym(P, &psym, fn->decl_line)) { wgsl_pop_scope(P); return false; }
        }
    }

    P->pos = fn->body_tok_start;
    fn->body = wgsl_parse_block(P, false);
    wgsl_pop_scope(P);
    if (!fn->body) return false;

    if (fn->orig_ret_type != m->t_void && !wgsl_stmt_always_returns(fn->body)) {
        wgsl_err(P, fn->decl_line, "not all control paths return a value in function '%s'", fn->name ? fn->name : "");
        return false;
    }
    fn->parsed = true;
    return true;
}

static bool wgsl_detect_cycle_dfs(const WgslParser *P, uint8_t *color, uint32_t u, uint32_t *out_cyc)
{
    color[u] = 1u;
    for (uint32_t v = 0u; v < P->func_count; ++v) {
        if (!P->call_adj[(size_t)u * P->func_count + v]) continue;
        if (color[v] == 1u) { *out_cyc = v; return true; }
        if (color[v] == 0u && wgsl_detect_cycle_dfs(P, color, v, out_cyc)) return true;
    }
    color[u] = 2u;
    return false;
}

static void wgsl_collect_topo_dfs(const WgslParser *P, uint8_t *vis, uint32_t u,
                                  uint32_t *order, uint32_t *out_len)
{
    vis[u] = 1u;
    for (uint32_t v = 0u; v < P->func_count; ++v) {
        if (P->call_adj[(size_t)u * P->func_count + v] && !vis[v]) {
            wgsl_collect_topo_dfs(P, vis, v, order, out_len);
        }
    }
    order[(*out_len)++] = u;
}

static void wgsl_remap_calls_expr(X3dIrExpr *e, const X3dFuncId *id_map)
{
    if (!e) return;
    switch (e->kind) {
        case X3D_EXPR_SWIZZLE: wgsl_remap_calls_expr(e->u.swizzle.base, id_map); break;
        case X3D_EXPR_MEMBER:  wgsl_remap_calls_expr(e->u.member.base, id_map); break;
        case X3D_EXPR_INDEX:
            wgsl_remap_calls_expr(e->u.index.base, id_map);
            wgsl_remap_calls_expr(e->u.index.index, id_map);
            break;
        case X3D_EXPR_CONSTRUCT:
            for (uint32_t i = 0u; i < e->u.construct.arg_count; ++i) wgsl_remap_calls_expr(e->u.construct.args[i], id_map);
            break;
        case X3D_EXPR_CAST:  wgsl_remap_calls_expr(e->u.cast.arg, id_map); break;
        case X3D_EXPR_UNARY: wgsl_remap_calls_expr(e->u.unary.arg, id_map); break;
        case X3D_EXPR_BINARY:
            wgsl_remap_calls_expr(e->u.binary.lhs, id_map);
            wgsl_remap_calls_expr(e->u.binary.rhs, id_map);
            break;
        case X3D_EXPR_SELECT:
            wgsl_remap_calls_expr(e->u.select.cond, id_map);
            wgsl_remap_calls_expr(e->u.select.then_e, id_map);
            wgsl_remap_calls_expr(e->u.select.else_e, id_map);
            break;
        case X3D_EXPR_CALL_FUNC:
            e->u.call_func.func_id = id_map[e->u.call_func.func_id];
            for (uint32_t i = 0u; i < e->u.call_func.arg_count; ++i) wgsl_remap_calls_expr(e->u.call_func.args[i], id_map);
            break;
        case X3D_EXPR_CALL_BUILTIN:
            for (uint32_t i = 0u; i < e->u.call_builtin.arg_count; ++i) wgsl_remap_calls_expr(e->u.call_builtin.args[i], id_map);
            break;
        default:
            break;
    }
}

static void wgsl_remap_calls_stmt(X3dIrStmt *s, const X3dFuncId *id_map)
{
    if (!s) return;
    switch (s->kind) {
        case X3D_STMT_BLOCK:
            for (uint32_t i = 0u; i < s->u.block.count; ++i) wgsl_remap_calls_stmt(s->u.block.stmts[i], id_map);
            break;
        case X3D_STMT_VAR_DECL: wgsl_remap_calls_expr(s->u.var_decl.init, id_map); break;
        case X3D_STMT_ASSIGN:
            wgsl_remap_calls_expr(s->u.assign.lhs, id_map);
            wgsl_remap_calls_expr(s->u.assign.rhs, id_map);
            break;
        case X3D_STMT_IF:
            wgsl_remap_calls_expr(s->u.if_s.cond, id_map);
            wgsl_remap_calls_stmt(s->u.if_s.then_s, id_map);
            wgsl_remap_calls_stmt(s->u.if_s.else_s, id_map);
            break;
        case X3D_STMT_FOR:
            wgsl_remap_calls_stmt(s->u.for_s.init, id_map);
            wgsl_remap_calls_expr(s->u.for_s.cond, id_map);
            wgsl_remap_calls_expr(s->u.for_s.step, id_map);
            wgsl_remap_calls_stmt(s->u.for_s.body, id_map);
            break;
        case X3D_STMT_WHILE:
        case X3D_STMT_DO_WHILE:
            wgsl_remap_calls_expr(s->u.loop_s.cond, id_map);
            wgsl_remap_calls_stmt(s->u.loop_s.body, id_map);
            break;
        case X3D_STMT_SWITCH:
            wgsl_remap_calls_expr(s->u.switch_s.selector, id_map);
            for (uint32_t i = 0u; i < s->u.switch_s.case_count; ++i) wgsl_remap_calls_stmt(s->u.switch_s.cases[i].body, id_map);
            break;
        case X3D_STMT_RETURN: wgsl_remap_calls_expr(s->u.ret.value, id_map); break;
        case X3D_STMT_EXPR:   wgsl_remap_calls_expr(s->u.expr_s.expr, id_map); break;
        default: break;
    }
}

X3dStatus x3d_parse_wgsl(X3dIrModule *m, const char *src, size_t len, const X3dCompileOptions *opts)
{
    if (!m || !src || !opts) return X3D_ERR_INVALID_ARG;
    if (len == 0u) len = strlen(src);

    WgslParser P;
    memset(&P, 0, sizeof(P));
    P.m = m;
    P.opts = opts;
    P.status = X3D_OK;
    P.selected_entry_idx = X3D_INVALID_ID;
    P.cur_func_idx = X3D_INVALID_ID;

    if (!wgsl_tokenize(&P, src, len)) {
        return P.status != X3D_OK ? P.status : X3D_ERR_COMPILE;
    }

    WgslTopItem *items = NULL;
    uint32_t item_count = 0u;
    if (!wgsl_scan_top_items(&P, &items, &item_count)) {
        return P.status != X3D_OK ? P.status : X3D_ERR_COMPILE;
    }

    /* 1a. Resolve scalar module-scope `const` and `override` declarations (allowing forward refs) */
    for (uint32_t pass = 0u; pass < item_count; ++pass) {
        bool progress = false;
        for (uint32_t i = 0u; i < item_count; ++i) {
            if (items[i].resolved || (items[i].kind != WDECL_CONST && items[i].kind != WDECL_OVERRIDE)) continue;
            size_t saved_diag_len = m->diagnostics.len;
            P.pos = items[i].start_tok;
            if (wgsl_parse_module_val_or_var(&P, items[i].kind, true)) {
                items[i].resolved = true;
                progress = true;
            } else {
                if (P.status == X3D_ERR_NOMEM) return X3D_ERR_NOMEM;
                P.status = X3D_OK;
                m->diagnostics.len = saved_diag_len;
                if (m->diagnostics.data) m->diagnostics.data[saved_diag_len] = '\0';
            }
        }
        if (!progress) break;
    }

    /* 1b. Resolve `alias` and `struct` declarations (allowing out-of-order struct dependencies) */
    for (;;) {
        bool progress = false;
        bool any_left = false;
        for (uint32_t i = 0u; i < item_count; ++i) {
            if (items[i].resolved || (items[i].kind != WDECL_ALIAS && items[i].kind != WDECL_STRUCT)) continue;
            any_left = true;
            size_t saved_diag_len = m->diagnostics.len;
            P.pos = items[i].start_tok;
            bool ok = (items[i].kind == WDECL_ALIAS) ? wgsl_parse_alias_decl(&P) : wgsl_parse_struct_decl(&P);
            if (ok) {
                items[i].resolved = true;
                progress = true;
            } else {
                if (P.status == X3D_ERR_NOMEM) return X3D_ERR_NOMEM;
                P.status = X3D_OK;
                m->diagnostics.len = saved_diag_len;
                if (m->diagnostics.data) m->diagnostics.data[saved_diag_len] = '\0';
            }
        }
        if (!any_left) break;
        if (!progress) {
            /* Re-run first failing type decl to emit its diagnostic */
            for (uint32_t i = 0u; i < item_count; ++i) {
                if (!items[i].resolved && (items[i].kind == WDECL_ALIAS || items[i].kind == WDECL_STRUCT)) {
                    P.pos = items[i].start_tok;
                    if (items[i].kind == WDECL_ALIAS) (void)wgsl_parse_alias_decl(&P);
                    else (void)wgsl_parse_struct_decl(&P);
                    break;
                }
            }
            return P.status != X3D_OK ? P.status : X3D_ERR_COMPILE;
        }
    }

    /* 1c. Parse remaining module-scope `var`, composite `const`, and uninitialized `override` */
    for (uint32_t i = 0u; i < item_count; ++i) {
        if (items[i].resolved) continue;
        if (items[i].kind == WDECL_VAR || items[i].kind == WDECL_CONST || items[i].kind == WDECL_OVERRIDE) {
            P.pos = items[i].start_tok;
            if (!wgsl_parse_module_val_or_var(&P, items[i].kind, false)) {
                return P.status != X3D_OK ? P.status : X3D_ERR_COMPILE;
            }
            items[i].resolved = true;
        }
    }

    /* 1d. Parse all function signatures */
    for (uint32_t i = 0u; i < item_count; ++i) {
        if (!items[i].resolved && items[i].kind == WDECL_FN) {
            P.pos = items[i].start_tok;
            if (!wgsl_parse_fn_header(&P, items[i].end_tok)) {
                return P.status != X3D_OK ? P.status : X3D_ERR_COMPILE;
            }
            items[i].resolved = true;
        }
    }

    /* 2. Select requested stage entry point */
    if (!wgsl_select_entry_func(&P)) {
        return P.status != X3D_OK ? P.status : X3D_ERR_COMPILE;
    }

    if (P.func_count > 0u) {
        P.call_adj = (uint8_t *)x3d_arena_alloc(m->arena, (size_t)P.func_count * P.func_count, 1u);
        if (!P.call_adj) return X3D_ERR_NOMEM;
    }

    /* 3. Parse selected entry function first (registering STAGE_IN / STAGE_OUT globals in order),
     * then parse all remaining helper and non-selected functions for full semantic verification. */
    if (!wgsl_parse_func_body(&P, P.selected_entry_idx)) {
        return P.status != X3D_OK ? P.status : X3D_ERR_COMPILE;
    }
    for (uint32_t fi = 0u; fi < P.func_count; ++fi) {
        if (fi == P.selected_entry_idx) continue;
        if (!wgsl_parse_func_body(&P, fi)) {
            return P.status != X3D_OK ? P.status : X3D_ERR_COMPILE;
        }
    }

    /* 4. Reject direct or indirect recursion anywhere in the WGSL module */
    uint8_t *color = (uint8_t *)x3d_arena_alloc(m->arena, P.func_count, 1u);
    if (!color) return X3D_ERR_NOMEM;
    uint32_t cyc_fn = 0u;
    for (uint32_t fi = 0u; fi < P.func_count; ++fi) {
        if (color[fi] == 0u && wgsl_detect_cycle_dfs(&P, color, fi, &cyc_fn)) {
            wgsl_err(&P, P.funcs[cyc_fn].decl_line,
                     "recursion is forbidden in WGSL (function '%s')",
                     P.funcs[cyc_fn].name ? P.funcs[cyc_fn].name : "");
            return X3D_ERR_COMPILE;
        }
    }

    /* 5. Commit reachable helper functions in callee-first topological order + selected entry last */
    uint8_t *vis = (uint8_t *)x3d_arena_alloc(m->arena, P.func_count, 1u);
    uint32_t *topo = (uint32_t *)x3d_arena_alloc(m->arena, (size_t)P.func_count * sizeof(uint32_t), _Alignof(uint32_t));
    X3dFuncId *id_map = (X3dFuncId *)x3d_arena_alloc(m->arena, (size_t)P.func_count * sizeof(X3dFuncId), _Alignof(X3dFuncId));
    if (!vis || !topo || !id_map) return X3D_ERR_NOMEM;
    for (uint32_t i = 0u; i < P.func_count; ++i) id_map[i] = X3D_INVALID_ID;

    uint32_t topo_len = 0u;
    wgsl_collect_topo_dfs(&P, vis, P.selected_entry_idx, topo, &topo_len);

    for (uint32_t ti = 0u; ti < topo_len; ++ti) {
        uint32_t src_fi = topo[ti];
        const WgslFuncDecl *wf = &P.funcs[src_fi];
        X3dIrFunc irf;
        memset(&irf, 0, sizeof(irf));
        irf.name = wf->name;
        irf.return_type = wf->ir_ret_type;
        irf.param_count = wf->ir_param_count;
        irf.params = wf->ir_params;
        irf.local_count = wf->local_count;
        irf.locals = wf->locals;
        irf.body = wf->body;
        irf.is_entry = (src_fi == P.selected_entry_idx);
        irf.entry_stage = wf->fn_attrs.stage;
        if (irf.is_entry && wf->fn_attrs.has_workgroup_size) {
            irf.workgroup_size[0] = wf->fn_attrs.workgroup_size[0];
            irf.workgroup_size[1] = wf->fn_attrs.workgroup_size[1];
            irf.workgroup_size[2] = wf->fn_attrs.workgroup_size[2];
        }
        X3dFuncId new_id = x3d_ir_add_func(m, &irf);
        if (new_id == X3D_INVALID_ID) return X3D_ERR_NOMEM;
        id_map[src_fi] = new_id;
        if (irf.is_entry) m->entry_func = new_id;
    }

    for (uint32_t fi = 0u; fi < m->func_count; ++fi) {
        wgsl_remap_calls_stmt(m->funcs[fi].body, id_map);
    }

    return X3D_OK;
}
