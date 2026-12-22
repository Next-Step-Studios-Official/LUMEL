#include "lumel2.h"

int lm2_lex_quiet = 0;

static void tl_add(TokList* tl, int kind, char* text, int line, int col) {
    if (tl->n >= tl->cap) {
        tl->cap = tl->cap ? tl->cap * 2 : 128;
        tl->v = (Tok*)xrealloc(tl->v, sizeof(Tok) * (size_t)tl->cap);
    }
    tl->v[tl->n].kind = kind;
    tl->v[tl->n].text = text;
    tl->v[tl->n].line = line;
    tl->v[tl->n].col = col;
    tl->n++;
}

long long lm2_interp_close(const char* s, size_t open) {
    size_t j;
    int depth = 1, ins = 0, esc = 0;
    for (j = open + 1; s[j]; j++) {
        char ch = s[j];
        if (ins) {
            if (esc) esc = 0;
            else if (ch == '\\') esc = 1;
            else if (ch == '"') ins = 0;
        } else {
            if (ch == '"') ins = 1;
            else if (ch == '{') depth++;
            else if (ch == '}') {
                depth--;
                if (depth == 0) return (long long)j;
            }
        }
    }
    return -1;
}

int lm2_brace_expr_start_ok(const char* s, size_t i, size_t j) {
    size_t k = i + 1;
    unsigned char c;
    while (k < j && (s[k] == ' ' || s[k] == '\t' || s[k] == '\n' || s[k] == '\r')) k++;
    if (k >= j) return 0;
    c = (unsigned char)s[k];
    if (isalnum(c) || c == '_') return 1;
    if (c == '"' || c == '(' || c == '[') return 1;
    if (c == '-' && k + 1 < j && isdigit((unsigned char)s[k + 1])) return 1;
    return 0;
}

static int is_stmt_word(const char* w, size_t n) {
    static const char* words[] = {
        "return", "break", "continue", "function", "var", "let", "const",
        "new", "class", "typeof", "delete", "void", "switch", "case",
        "default", "try", "catch", "finally", "while", "for", "throw",
        "defer", "struct", "enum", "import", "export", "yield", "async",
        NULL
    };
    int i;
    for (i = 0; words[i]; i++) {
        if (strlen(words[i]) == n && strncmp(words[i], w, n) == 0) return 1;
    }
    return 0;
}

/* Decide from text shape alone whether { ... } can be an interpolation.
 * A full parser check follows in parse_expr.c. Keeping this check strict
 * protects legacy 1.4 multiline text that holds CSS or JavaScript blocks. */
int lm2_brace_looks_like_expr(const char* s, size_t i, size_t j) {
    size_t k;
    int depth = 0, ins = 0, esc = 0;
    if (j <= i + 1) return 0;
    k = i + 1;
    while (k < j && (s[k] == ' ' || s[k] == '\t')) k++;
    if (k >= j) return 0;
    {
        unsigned char c = (unsigned char)s[k];
        if (c == '\n' || c == '\r') return 0;
        if (!(isalnum(c) || c == '_' || c == '(' || c == '[' ||
              (c == '-' && k + 1 < j && isdigit((unsigned char)s[k + 1])))) return 0;
    }
    for (k = i + 1; k < j; k++) {
        char ch = s[k];
        if (ins) {
            if (esc) esc = 0;
            else if (ch == '\\') esc = 1;
            else if (ch == '"') ins = 0;
            continue;
        }
        if (ch == '\n' || ch == '\r') return 0;
        if (ch == '"') { ins = 1; continue; }
        if (ch == '(' || ch == '[' || ch == '{') { depth++; continue; }
        if (ch == ')' || ch == ']' || ch == '}') { if (depth > 0) depth--; continue; }
        if (depth == 0) {
            if (ch == ';' || ch == ':') return 0;
            if (ch == '=') {
                char prev = k > i + 1 ? s[k - 1] : 0;
                char next = k + 1 < j ? s[k + 1] : 0;
                if (next != '=' && prev != '=' && prev != '!' && prev != '<' && prev != '>') return 0;
            }
            if (isalpha((unsigned char)ch) || ch == '_') {
                size_t a = k;
                while (k + 1 < j && (isalnum((unsigned char)s[k + 1]) || s[k + 1] == '_')) k++;
                if (is_stmt_word(s + a, k - a + 1)) return 0;
            }
        }
    }
    return depth == 0;
}

static int is_id0(int c) { return isalpha((unsigned char)c) || c == '_'; }
static int is_idc(int c) { return isalnum((unsigned char)c) || c == '_'; }

static void add_str_tok(TokList* out, const char* content, size_t len, int raw, int line, int col) {
    char* t = xstrndup(content, len);
    { size_t a, b = 0; for (a = 0; t[a]; a++) if (t[a] != 13) t[b++] = t[a]; t[b] = 0; }
    tl_add(out, raw ? TK_RAW : TK_STR, t, line, col);
}

void lex_source(const char* src, TokList* out) {
    size_t i = 0, n = strlen(src);
    int line = 1, col = 1;
    out->v = NULL; out->n = 0; out->cap = 0;
    while (i < n) {
        unsigned char c = (unsigned char)src[i];
        int sl = line, sc = col;
        if (c == '\n') { line++; col = 1; i++; continue; }
        if (c == ' ' || c == '\t' || c == '\r' || c == ';') { col++; i++; continue; }
        if (c == '#') { while (i < n && src[i] != '\n') i++; continue; }
        /* raw string: r"..." or r"""...""" */
        if (c == 'r' && i + 1 < n && src[i + 1] == '"') {
            int triple = (i + 3 < n && src[i + 2] == '"' && src[i + 3] == '"');
            size_t start;
            i += triple ? 4 : 2;
            col += triple ? 4 : 2;
            start = i;
            if (triple) {
                while (i + 2 < n && !(src[i] == '"' && src[i + 1] == '"' && src[i + 2] == '"')) {
                    if (src[i] == '\n') { line++; col = 1; } else col++;
                    i++;
                }
                if (i + 2 >= n) {
                    if (lm2_lex_quiet) { tl_add(out, TK_EOF, xstrdup(""), line, col); return; }
                    c_error("?", sl, sc, "raw text is not closed.");
                }
                add_str_tok(out, src + start, i - start, 1, sl, sc);
                i += 3; col += 3;
            } else {
                while (i < n && src[i] != '"' && src[i] != '\n') { i++; col++; }
                if (i >= n || src[i] != '"') {
                    if (lm2_lex_quiet) { tl_add(out, TK_EOF, xstrdup(""), line, col); return; }
                    c_error("?", sl, sc, "raw text is not closed.");
                }
                add_str_tok(out, src + start, i - start, 1, sl, sc);
                i++; col++;
            }
            continue;
        }
        if (c == '"') {
            int triple = (i + 2 < n && src[i + 1] == '"' && src[i + 2] == '"');
            size_t start;
            i += triple ? 3 : 1;
            col += triple ? 3 : 1;
            start = i;
            if (triple) {
                while (i + 2 < n) {
                    if (src[i] == '\\' && i + 1 < n) {
                        if (src[i + 1] == '\n') { line++; col = 1; } else col += 2;
                        i += 2; continue;
                    }
                    if (src[i] == '"' && src[i + 1] == '"' && src[i + 2] == '"') break;
                    if (src[i] == '\n') { line++; col = 1; } else col++;
                    i++;
                }
                if (i + 2 >= n) {
                    if (lm2_lex_quiet) { tl_add(out, TK_EOF, xstrdup(""), line, col); return; }
                    c_error("?", sl, sc, "text is not closed.");
                }
                add_str_tok(out, src + start, i - start, 0, sl, sc);
                i += 3; col += 3;
            } else {
                Str buf;
                str_init(&buf);
                while (i < n && src[i] != '"') {
                    if (src[i] == '\\' && i + 1 < n) {
                        str_addc(&buf, src[i]); str_addc(&buf, src[i + 1]);
                        if (src[i + 1] == '\n') { line++; col = 1; } else col += 2;
                        i += 2; continue;
                    }
                    if (src[i] == '{' && !(i + 1 < n && (src[i + 1] == '{' || src[i + 1] == '"' || src[i + 1] == '\n'))) {
                        size_t j = i + 1;
                        int depth = 1, ins = 0, esc = 0, got = 0;
                        while (j < n && src[j] != '\n') {
                            char ch = src[j];
                            if (ins) {
                                if (esc) esc = 0;
                                else if (ch == '\\') esc = 1;
                                else if (ch == '"') ins = 0;
                            } else {
                                if (ch == '"') ins = 1;
                                else if (ch == '{') depth++;
                                else if (ch == '}') { depth--; if (depth == 0) { got = 1; break; } }
                            }
                            j++;
                        }
                        if (got && lm2_brace_looks_like_expr(src, i, j)) {
                            size_t k;
                            for (k = i; k <= j; k++) str_addc(&buf, src[k]);
                            col += (int)(j + 1 - i);
                            i = j + 1;
                            continue;
                        }
                    }
                    if (src[i] == '\n') { str_addc(&buf, '\n'); line++; col = 1; i++; continue; }
                    str_addc(&buf, src[i]);
                    i++; col++;
                }
                if (i >= n) {
                    if (lm2_lex_quiet) { tl_add(out, TK_EOF, xstrdup(""), line, col); return; }
                    c_error("?", sl, sc, "text is not closed.");
                }
                add_str_tok(out, buf.d ? buf.d : "", buf.len, 0, sl, sc);
                if (buf.d) free(buf.d);
                i++; col++;
            }
            continue;
        }
        if (isdigit(c)) {
            size_t start = i;
            while (i < n && isdigit((unsigned char)src[i])) { i++; col++; }
            if (i + 1 < n && src[i] == '.' && isdigit((unsigned char)src[i + 1])) {
                i++; col++;
                while (i < n && isdigit((unsigned char)src[i])) { i++; col++; }
            }
            if (i + 1 < n && (src[i] == 'e' || src[i] == 'E')) {
                size_t j = i + 1;
                if (j < n && (src[j] == '+' || src[j] == '-')) j++;
                if (j < n && isdigit((unsigned char)src[j])) {
                    col += (int)(j - i);
                    i = j;
                    while (i < n && isdigit((unsigned char)src[i])) { i++; col++; }
                }
            }
            if (i < n && (src[i] == 'd' || src[i] == 'n') && !(i + 1 < n && is_idc((unsigned char)src[i + 1]))) {
                i++; col++;
            }
            tl_add(out, TK_NUM, xstrndup(src + start, i - start), sl, sc);
            continue;
        }
        if (is_id0(c)) {
            size_t start = i;
            while (i < n && is_idc((unsigned char)src[i])) { i++; col++; }
            tl_add(out, TK_ID, xstrndup(src + start, i - start), sl, sc);
            continue;
        }
        if (i + 2 < n && src[i] == '.' && src[i + 1] == '.' && src[i + 2] == '.') {
            tl_add(out, TK_OP, xstrdup("..."), sl, sc); i += 3; col += 3; continue;
        }
        if (i + 1 < n) {
            char two = 0;
            if ((src[i] == '=' && src[i + 1] == '=') || (src[i] == '!' && src[i + 1] == '=') ||
                (src[i] == '<' && src[i + 1] == '=') || (src[i] == '>' && src[i + 1] == '=') ||
                (src[i] == '-' && src[i + 1] == '>') || (src[i] == '.' && src[i + 1] == '.')) {
                char buf[3]; buf[0] = src[i]; buf[1] = src[i + 1]; buf[2] = 0;
                tl_add(out, TK_OP, xstrdup(buf), sl, sc); i += 2; col += 2; two = 1;
            }
            if (two) continue;
        }
        {
            char buf[2]; buf[0] = (char)c; buf[1] = 0;
            tl_add(out, TK_OP, xstrdup(buf), sl, sc); i++; col++;
        }
    }
    tl_add(out, TK_EOF, xstrdup(""), line, col);
}
