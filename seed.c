// seed.c - tiny plain-C seed compiler for lumel.
// It compiles the .lml subset used by compiler/lumel.lml into C, then calls MSVC.
// Build: see build_seed.bat or START_HERE.md.
#include "runtime/runtime_core.h"
#include <stdarg.h>

typedef struct SdBuf { char* d; size_t len, cap; } SdBuf;
static void sd_init(SdBuf* b) { b->d = NULL; b->len = b->cap = 0; }
static void sd_add(SdBuf* b, const char* s, size_t n) {
    if (b->len + n + 1 > b->cap) {
        size_t nc = b->cap ? b->cap * 2 : 256;
        while (nc < b->len + n + 1) nc *= 2;
        b->d = (char*)realloc(b->d, nc);
        if (!b->d) lm_die("seed ran out of memory.");
        b->cap = nc;
    }
    if (n) memcpy(b->d + b->len, s, n);
    b->len += n; b->d[b->len] = '\0';
}
static void sd_adds(SdBuf* b, const char* s) { sd_add(b, s, strlen(s)); }
static char* sd_vfmt(const char* fmt, va_list ap) {
    va_list cp; int n; char* out;
    va_copy(cp, ap); n = vsnprintf(NULL, 0, fmt, cp); va_end(cp);
    if (n < 0) n = 0;
    out = (char*)malloc((size_t)n + 1);
    if (!out) lm_die("seed ran out of memory.");
    vsnprintf(out, (size_t)n + 1, fmt, ap);
    return out;
}
static void sd_addf(SdBuf* b, const char* fmt, ...) {
    va_list ap; char* tmp; va_start(ap, fmt); tmp = sd_vfmt(fmt, ap); va_end(ap);
    sd_adds(b, tmp); free(tmp);
}
static char* sd_strf(const char* fmt, ...) {
    va_list ap; char* out; va_start(ap, fmt); out = sd_vfmt(fmt, ap); va_end(ap); return out;
}

enum { SD_ID = 0, SD_NUM = 1, SD_STR = 2, SD_SYM = 3, SD_EOF = 4 };
typedef struct { int kind; char* text; int line; } SdTok;
static SdTok* sd_toks = NULL; static int sd_ntok = 0, sd_pos = 0;
static char** sd_globals = NULL; static int sd_ng = 0;
static char** sd_locals = NULL; static int sd_nl = 0;
static int sd_in_task = 0, sd_loop = 0;
static SdBuf sd_protos, sd_funcs, sd_main, sd_gen;
static SdBuf* sd_out = NULL;

static void sd_tokpush(int kind, const char* s, int line) {
    SdTok* nt = (SdTok*)realloc(sd_toks, sizeof(SdTok) * (size_t)(sd_ntok + 1));
    if (!nt) lm_die("seed ran out of memory.");
    sd_toks = nt;
    sd_toks[sd_ntok].kind = kind;
    sd_toks[sd_ntok].text = sd_strf("%s", s);
    sd_toks[sd_ntok].line = line;
    sd_ntok++;
}
static int sd_isid0(int c) { return isalpha((unsigned char)c) || c == '_'; }
static int sd_isid(int c) { return isalnum((unsigned char)c) || c == '_'; }

static void sd_lex(const char* src) {
    size_t i = 0; int line = 1;
    sd_ntok = 0;
    while (src[i]) {
        unsigned char c = (unsigned char)src[i];
        if (c == '\n') { line++; i++; continue; }
        if (isspace(c) || c == ';') { i++; continue; }
        if (c == '#') { while (src[i] && src[i] != '\n') i++; continue; }
        if (sd_isid0(c)) {
            size_t s = i;
            while (sd_isid((unsigned char)src[i])) i++;
            { char* t = (char*)malloc(i - s + 1); memcpy(t, src + s, i - s); t[i - s] = '\0'; sd_tokpush(SD_ID, t, line); free(t); }
            continue;
        }
        if (isdigit(c)) {
            size_t s = i;
            while (isdigit((unsigned char)src[i]) || src[i] == '.') i++;
            { char* t = (char*)malloc(i - s + 1); memcpy(t, src + s, i - s); t[i - s] = '\0'; sd_tokpush(SD_NUM, t, line); free(t); }
            continue;
        }
        if (c == '"') {
            SdBuf b; sd_init(&b); i++;
            while (src[i] && src[i] != '"') {
                if (src[i] == '\\' && src[i + 1]) {
                    i++;
                    if (src[i] == 'n') sd_adds(&b, "\n");
                    else if (src[i] == 't') sd_adds(&b, "\t");
                    else if (src[i] == 'r') sd_adds(&b, "\r");
                    else { char x[2]; x[0] = src[i]; x[1] = '\0'; sd_adds(&b, x); }
                    i++;
                } else if (src[i] == '\n') { line++; sd_adds(&b, "\n"); i++; }
                else { char x[2]; x[0] = src[i]; x[1] = '\0'; sd_adds(&b, x); i++; }
            }
            if (src[i] != '"') lm_die("seed: text is not closed.");
            i++;
            sd_tokpush(SD_STR, b.d ? b.d : "", line);
            free(b.d);
            continue;
        }
        {
            char two[3] = { (char)c, src[i + 1], '\0' };
            if (strcmp(two, "==") == 0 || strcmp(two, "!=") == 0 || strcmp(two, "<=") == 0 || strcmp(two, ">=") == 0) {
                sd_tokpush(SD_SYM, two, line); i += 2; continue;
            }
            two[1] = '\0';
            sd_tokpush(SD_SYM, two, line); i++; continue;
        }
    }
    sd_tokpush(SD_EOF, "", line);
}

static SdTok* sd_cur(void) { return &sd_toks[sd_pos]; }
static int sd_at(int kind, const char* s) { return sd_cur()->kind == kind && strcmp(sd_cur()->text, s) == 0; }
static int sd_eat(int kind, const char* s) { if (sd_at(kind, s)) { sd_pos++; return 1; } return 0; }
static void sd_need(int kind, const char* s) {
    if (!sd_eat(kind, s)) { fprintf(stderr, "seed: expected '%s' at line %d\n", s, sd_cur()->line); exit(1); }
}
static int sd_eatkw(const char* s) { return sd_eat(SD_ID, s); }
static void sd_needkw(const char* s) { if (!sd_eatkw(s)) { fprintf(stderr, "seed: expected '%s' at line %d\n", s, sd_cur()->line); exit(1); } }
static char* sd_needid(void) {
    char* r;
    if (sd_cur()->kind != SD_ID) { fprintf(stderr, "seed: expected a name at line %d\n", sd_cur()->line); exit(1); }
    r = sd_strf("%s", sd_cur()->text); sd_pos++; return r;
}
static int sd_in(char** arr, int n, const char* s) { int i; for (i = 0; i < n; i++) if (strcmp(arr[i], s) == 0) return 1; return 0; }
static void sd_adduniq(char*** arr, int* n, const char* s) {
    if (sd_in(*arr, *n, s)) return;
    *arr = (char**)realloc(*arr, sizeof(char*) * (size_t)(*n + 1));
    (*arr)[*n] = sd_strf("%s", s); (*n)++;
}
static int sd_builtin(const char* n) {
    const char* bs[] = { "say","err","exit","text","sha256","number","count","text_at","text_find","text_part","append","remove","find","split","join","trim","lower","upper","index","read_path","write_path","file_exists","remove_file","make_dir","list_dir","path_join","file_name","dir_name","temp_dir","temp_path","args","exe_path","c_compile","env","run_tool","type","put","get","has","drop","keys","sort","abs","sqrt","power","ceil","sin","cos","tan","log","exp","starts_with","ends_with","contains","replace","reverse","slice","input","clock_ms","sleep_ms","random","copy_file","file_size","read_lines","write_lines","min","max","floor","round","http_listen","http_accept","http_respond","http_redirect","open_url","url_decode","url_encode","base64_encode","base64_decode","http_get","seed_random","window_show","window_title","window_audio","window_stop_audio","window_save","window_toast","window_exit","window_next","chmod_exec", NULL };
    int i;
    for (i = 0; bs[i]; i++) if (strcmp(bs[i], n) == 0) return 1;
    return 0;
}
static char* sd_ref(const char* n) {
    if (sd_in(sd_locals, sd_nl, n)) return sd_strf("v_%s", n);
    if (sd_in(sd_globals, sd_ng, n)) return sd_strf("g_%s", n);
    if (sd_in_task) return sd_strf("v_%s", n);
    return sd_strf("g_%s", n);
}
static char* sd_cquote(const char* s) {
    SdBuf b; size_t i; char* out;
    sd_init(&b); sd_adds(&b, "\"");
    for (i = 0; s[i]; i++) {
        char c = s[i];
        if (c == '\\') sd_adds(&b, "\\\\");
        else if (c == '"') sd_adds(&b, "\\\"");
        else if (c == '\n') sd_adds(&b, "\\n");
        else if (c == '\r') sd_adds(&b, "\\r");
        else if (c == '\t') sd_adds(&b, "\\t");
        else { char x[2]; x[0] = c; x[1] = '\0'; sd_adds(&b, x); }
    }
    sd_adds(&b, "\"");
    out = sd_strf("%s", b.d ? b.d : "\"\""); free(b.d); return out;
}

static char* sd_expr(void);
static char* sd_primary(void) {
    SdTok* t = sd_cur();
    if (t->kind == SD_NUM) { char* r = sd_strf("lm_num(%s)", t->text); sd_pos++; return r; }
    if (t->kind == SD_STR) { char* q = sd_cquote(t->text); char* r = sd_strf("lm_text(%s)", q); free(q); sd_pos++; return r; }
    if (sd_eat(SD_SYM, "(")) { char* e = sd_expr(); sd_need(SD_SYM, ")"); return sd_strf("(%s)", e); }
    if (sd_eat(SD_SYM, "[")) {
        SdBuf items; int n = 0; char* out;
        sd_init(&items);
        if (!sd_at(SD_SYM, "]")) {
            for (;;) {
                char* e = sd_expr();
                if (n) sd_adds(&items, ", ");
                sd_adds(&items, e); n++;
                if (!sd_eat(SD_SYM, ",")) break;
            }
        }
        sd_need(SD_SYM, "]");
        if (n == 0) out = sd_strf("lm_list_from(0, NULL)");
        else out = sd_strf("lm_list_from(%d, (LmValue[]){ %s })", n, items.d);
        free(items.d); return out;
    }
    if (sd_eat(SD_SYM, "{")) {
        SdBuf keys, vals; int n = 0; char* out;
        sd_init(&keys); sd_init(&vals);
        while (!sd_at(SD_SYM, "}") && sd_cur()->kind != SD_EOF) {
            char* key; char* val;
            if (sd_cur()->kind == SD_STR) { key = sd_strf("%s", sd_cur()->text); sd_pos++; }
            else key = sd_needid();
            sd_need(SD_SYM, ":"); val = sd_expr();
            if (n) { sd_adds(&keys, ", "); sd_adds(&vals, ", "); }
            sd_addf(&keys, "\"%s\"", key); sd_adds(&vals, val); n++;
            if (!sd_eat(SD_SYM, ",")) break;
        }
        sd_need(SD_SYM, "}");
        if (n == 0) out = sd_strf("lm_record_new()");
        else out = sd_strf("lm_record_from(%d, (const char*[]){ %s }, (LmValue[]){ %s })", n, keys.d, vals.d);
        free(keys.d); free(vals.d); return out;
    }
    if (t->kind == SD_ID) {
        char* name = sd_strf("%s", t->text); sd_pos++;
        if (strcmp(name, "true") == 0 && !sd_at(SD_SYM, "(")) return sd_strf("lm_bool(1)");
        if (strcmp(name, "false") == 0 && !sd_at(SD_SYM, "(")) return sd_strf("lm_bool(0)");
        if (strcmp(name, "nothing") == 0 && !sd_at(SD_SYM, "(")) return sd_strf("lm_null()");
        if (sd_eat(SD_SYM, "(")) {
            SdBuf argsb; int n = 0; char* out;
            sd_init(&argsb);
            if (!sd_at(SD_SYM, ")")) {
                for (;;) {
                    char* e = sd_expr();
                    if (n) sd_adds(&argsb, ", ");
                    sd_adds(&argsb, e); n++;
                    if (!sd_eat(SD_SYM, ",")) break;
                }
            }
            sd_need(SD_SYM, ")");
            if (sd_builtin(name)) out = sd_strf("lm_bi_%s(%s)", name, argsb.d ? argsb.d : "");
            else out = sd_strf("fn_%s(%s)", name, argsb.d ? argsb.d : "");
            free(argsb.d); free(name); return out;
        }
        if (sd_eat(SD_SYM, "[")) {
            char* idx = sd_expr(); char* ref = sd_ref(name); char* out;
            sd_need(SD_SYM, "]");
            out = sd_strf("lm_index(%s, %s)", ref, idx); free(idx); free(ref); free(name); return out;
        }
        { char* r = sd_ref(name); free(name); return r; }
    }
    fprintf(stderr, "seed: unexpected token '%s' at line %d\n", t->text, t->line); exit(1);
    return sd_strf("lm_null()");
}
static char* sd_postfix(void) {
    char* e = sd_primary();
    for (;;) {
        if (sd_eat(SD_SYM, "[")) { char* idx = sd_expr(); sd_need(SD_SYM, "]"); e = sd_strf("lm_index(%s, %s)", e, idx); }
        else if (sd_eat(SD_SYM, ".")) { char* fld = sd_needid(); e = sd_strf("lm_field(%s, \"%s\")", e, fld); free(fld); }
        else break;
    }
    return e;
}
static char* sd_unary(void) {
    if (sd_eat(SD_SYM, "-")) { char* e = sd_unary(); return sd_strf("lm_neg(%s)", e); }
    if (sd_eatkw("not")) { char* e = sd_unary(); return sd_strf("lm_not(%s)", e); }
    return sd_postfix();
}
static char* sd_mul(void) {
    char* e = sd_unary();
    while (sd_at(SD_SYM, "*") || sd_at(SD_SYM, "/") || sd_at(SD_SYM, "%")) {
        char op = sd_cur()->text[0]; char* r; sd_pos++;
        r = sd_unary();
        if (op == '*') e = sd_strf("lm_mul(%s, %s)", e, r);
        else if (op == '/') e = sd_strf("lm_div(%s, %s)", e, r);
        else e = sd_strf("lm_mod(%s, %s)", e, r);
    }
    return e;
}
static char* sd_sum(void) {
    char* e = sd_mul();
    while (sd_at(SD_SYM, "+") || sd_at(SD_SYM, "-")) {
        char op = sd_cur()->text[0]; char* r; sd_pos++;
        r = sd_mul();
        if (op == '+') e = sd_strf("lm_add(%s, %s)", e, r);
        else e = sd_strf("lm_sub(%s, %s)", e, r);
    }
    return e;
}
static char* sd_cmp(void) {
    char* e = sd_sum();
    while (sd_at(SD_SYM, "==") || sd_at(SD_SYM, "!=") || sd_at(SD_SYM, "<") || sd_at(SD_SYM, "<=") || sd_at(SD_SYM, ">") || sd_at(SD_SYM, ">=")) {
        char* op = sd_cur()->text; char* r; sd_pos++; r = sd_sum();
        if (strcmp(op, "==") == 0) e = sd_strf("lm_eq(%s, %s)", e, r);
        else if (strcmp(op, "!=") == 0) e = sd_strf("lm_ne(%s, %s)", e, r);
        else if (strcmp(op, "<") == 0) e = sd_strf("lm_lt(%s, %s)", e, r);
        else if (strcmp(op, "<=") == 0) e = sd_strf("lm_le(%s, %s)", e, r);
        else if (strcmp(op, ">") == 0) e = sd_strf("lm_gt(%s, %s)", e, r);
        else e = sd_strf("lm_ge(%s, %s)", e, r);
    }
    return e;
}
static char* sd_and(void) {
    char* e = sd_cmp();
    while (sd_eatkw("and")) { char* r = sd_cmp(); e = sd_strf("lm_and(%s, %s)", e, r); }
    return e;
}
static char* sd_or(void) {
    char* e = sd_and();
    while (sd_eatkw("or")) { char* r = sd_and(); e = sd_strf("lm_or(%s, %s)", e, r); }
    return e;
}
static char* sd_expr(void) { return sd_or(); }

static void sd_emit(const char* s) { sd_adds(sd_out, s); sd_adds(sd_out, "\n"); }
static void sd_emitf(const char* fmt, ...) {
    va_list ap; char* tmp; va_start(ap, fmt); tmp = sd_vfmt(fmt, ap); va_end(ap); sd_emit(tmp); free(tmp);
}
static void sd_stmt(void);
static void sd_block(void) {
    sd_need(SD_SYM, "{");
    while (!sd_at(SD_SYM, "}") && sd_cur()->kind != SD_EOF) sd_stmt();
    sd_need(SD_SYM, "}");
}
static void sd_stmt(void) {
    if (sd_eatkw("make")) {
        char* name = sd_needid(); char* e;
        sd_need(SD_SYM, "="); e = sd_expr();
        if (sd_in_task) { sd_adduniq(&sd_locals, &sd_nl, name); sd_emitf("LmValue v_%s = %s;", name, e); }
        else sd_emitf("g_%s = %s;", name, e);
        free(name); free(e); return;
    }
    if (sd_eatkw("set")) {
        char* name = sd_needid(); char* e; char* ref;
        if (sd_eat(SD_SYM, ".")) {
            char* fld = sd_needid();
            sd_need(SD_SYM, "="); e = sd_expr(); ref = sd_ref(name);
            sd_emitf("lm_set_field(%s, \"%s\", %s);", ref, fld, e);
            free(fld); free(name); free(e); free(ref); return;
        }
        sd_need(SD_SYM, "="); e = sd_expr(); ref = sd_ref(name);
        sd_emitf("%s = %s;", ref, e);
        free(name); free(e); free(ref); return;
    }
    if (sd_eatkw("return")) {
        if (sd_at(SD_SYM, "}") || sd_cur()->kind == SD_EOF) sd_emit("return lm_null();");
        else { char* e = sd_expr(); sd_emitf("return %s;", e); free(e); }
        return;
    }
    if (sd_eatkw("if")) {
        char* c = sd_expr(); sd_emitf("if (lm_truth(%s)) {", c); free(c);
        sd_block(); sd_emit("}");
        if (sd_eatkw("else")) {
            if (sd_at(SD_ID, "if")) { sd_adds(sd_out, "else "); sd_stmt(); }
            else { sd_emit("else {"); sd_block(); sd_emit("}"); }
        }
        return;
    }
    if (sd_eatkw("while")) {
        char* c = sd_expr(); sd_emitf("while (lm_truth(%s)) {", c); free(c);
        sd_block(); sd_emit("}");
        return;
    }
    if (sd_eatkw("for")) {
        char* var; char* src; int id;
        sd_needkw("each"); var = sd_needid(); sd_needkw("in"); src = sd_expr();
        id = sd_loop++;
        sd_emitf("{ LmValue v_it_%d = %s; int v_ix_%d = 1; while (v_ix_%d <= lm_count_val(v_it_%d)) { LmValue v_%s = lm_index(v_it_%d, lm_num((double)v_ix_%d));", id, src, id, id, id, var, id, id);
        sd_adduniq(&sd_locals, &sd_nl, var);
        sd_block();
        sd_emitf("v_ix_%d = v_ix_%d + 1; } }", id, id);
        free(var); free(src); return;
    }
    if (sd_eat(SD_SYM, "{")) {
        sd_emit("{");
        while (!sd_at(SD_SYM, "}") && sd_cur()->kind != SD_EOF) sd_stmt();
        sd_need(SD_SYM, "}"); sd_emit("}");
        return;
    }
    { char* e = sd_expr(); sd_emitf("(void)(%s);", e); free(e); }
}

static void sd_prescan(void) {
    int i = 0, depth = 0;
    while (i < sd_ntok) {
        const char* t = sd_toks[i].text;
        if (sd_toks[i].kind == SD_SYM && strcmp(t, "{") == 0) { depth++; i++; continue; }
        if (sd_toks[i].kind == SD_SYM && strcmp(t, "}") == 0) { if (depth > 0) depth--; i++; continue; }
        if (depth == 0 && sd_toks[i].kind == SD_ID && strcmp(t, "make") == 0 && i + 1 < sd_ntok && sd_toks[i + 1].kind == SD_ID) {
            sd_adduniq(&sd_globals, &sd_ng, sd_toks[i + 1].text); i += 2; continue;
        }
        if (depth == 0 && sd_toks[i].kind == SD_ID && strcmp(t, "task") == 0 && i + 2 < sd_ntok && sd_toks[i + 1].kind == SD_ID && strcmp(sd_toks[i + 2].text, "(") == 0) {
            char* name = sd_toks[i + 1].text;
            int j = i + 3, np = 0;
            SdBuf ps; sd_init(&ps);
            while (j < sd_ntok && strcmp(sd_toks[j].text, ")") != 0) {
                if (sd_toks[j].kind == SD_ID) {
                    if (np) sd_adds(&ps, ", ");
                    sd_addf(&ps, "LmValue v_%s", sd_toks[j].text); np++;
                }
                j++;
            }
            sd_addf(&sd_protos, "static LmValue fn_%s(%s);\n", name, np ? ps.d : "void");
            free(ps.d); i = j + 1; continue;
        }
        i++;
    }
}

static void sd_task(void) {
    char* name; char** params = NULL; int np = 0;
    SdBuf hdr, body; SdBuf* oldout; int oldtask, oldnl; char** oldloc;
    int i, save;
    sd_needkw("task"); name = sd_needid(); sd_need(SD_SYM, "(");
    while (!sd_at(SD_SYM, ")")) {
        char* p = sd_needid();
        params = (char**)realloc(params, sizeof(char*) * (size_t)(np + 1)); params[np++] = p;
        if (!sd_eat(SD_SYM, ",")) break;
    }
    sd_need(SD_SYM, ")");
    oldout = sd_out; oldtask = sd_in_task; oldnl = sd_nl; oldloc = sd_locals;
    sd_locals = NULL; sd_nl = 0;
    for (i = 0; i < np; i++) sd_adduniq(&sd_locals, &sd_nl, params[i]);
    sd_init(&hdr); sd_init(&body);
    sd_addf(&hdr, "static LmValue fn_%s(", name);
    if (np == 0) sd_adds(&hdr, "void");
    else for (i = 0; i < np; i++) { if (i) sd_adds(&hdr, ", "); sd_addf(&hdr, "LmValue v_%s", params[i]); }
    sd_adds(&hdr, ") {\n");
    sd_out = &body; sd_in_task = 1;
    sd_need(SD_SYM, "{");
    while (!sd_at(SD_SYM, "}") && sd_cur()->kind != SD_EOF) sd_stmt();
    sd_need(SD_SYM, "}");
    sd_emit("return lm_null();");
    sd_in_task = oldtask; sd_out = oldout; sd_locals = oldloc; sd_nl = oldnl;
    save = sd_pos; (void)save;
    sd_adds(&sd_funcs, hdr.d); sd_adds(&sd_funcs, body.d); sd_adds(&sd_funcs, "}\n\n");
    free(hdr.d); free(body.d); free(name);
    for (i = 0; i < np; i++) free(params[i]); free(params);
}

static void sd_program(void) {
    sd_prescan();
    sd_out = &sd_main; sd_in_task = 0; sd_pos = 0;
    while (sd_cur()->kind != SD_EOF) {
        if (sd_at(SD_ID, "task")) sd_task();
        else sd_stmt();
    }
    { int i;
        for (i = 0; i < sd_ng; i++) sd_addf(&sd_gen, "static LmValue g_%s;\n", sd_globals[i]);
        if (sd_protos.d) sd_adds(&sd_gen, sd_protos.d);
        if (sd_funcs.d) sd_adds(&sd_gen, sd_funcs.d);
        sd_adds(&sd_gen, "\nint main(int argc, char **argv) {\n    lm_set_args(argc, argv);\n");
        if (sd_main.d) sd_adds(&sd_gen, sd_main.d);
        sd_adds(&sd_gen, "    return 0;\n}\n");
    }
}

int main(int argc, char** argv) {
    const char* inpath = NULL; const char* outpath = "a.exe";
    int i;
    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-o") == 0 && i + 1 < argc) outpath = argv[++i];
        else if (!inpath) inpath = argv[i];
    }
    if (!inpath) { fprintf(stderr, "usage: seed <file.lml> -o <out.exe>\n"); return 1; }
    {
        LmValue srcv = lm_bi_read_path(lm_text(inpath));
        LmValue exedir = lm_bi_dir_name(lm_bi_exe_path());
        LmValue rtfile = lm_bi_path_join(exedir, lm_text("runtime_core.h"));
        if (!lm_file_exists_c(rtfile.s)) {
            LmValue rtpath = lm_bi_path_join(exedir, lm_text("runtime"));
            rtfile = lm_bi_path_join(rtpath, lm_text("runtime_core.h"));
        }
        LmValue rtv = lm_bi_read_path(rtfile);
        LmValue tmppath = lm_bi_temp_path(lm_text("lumel_seed.c"));
        LmValue comp;
        SdBuf full;
        char* outabs = sd_strf("%s", outpath);
        sd_init(&sd_protos); sd_init(&sd_funcs); sd_init(&sd_main); sd_init(&sd_gen);
        sd_lex(srcv.s);
        sd_program();
        sd_init(&full);
        sd_adds(&full, rtv.s); sd_adds(&full, "\n"); sd_adds(&full, sd_gen.d ? sd_gen.d : "");
        lm_bi_write_path(tmppath, lm_text(full.d));
        comp = lm_bi_c_compile(tmppath, lm_text(outabs));
        lm_bi_remove_file(tmppath);
        if (!lm_truth(lm_index(comp, lm_num(1)))) {
            fprintf(stderr, "seed: the C build failed.\n%s\n", lm_index(comp, lm_num(2)).s);
            return 1;
        }
        return 0;
    }
}
