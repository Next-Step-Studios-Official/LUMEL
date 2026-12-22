#include "lumel2.h"

void p_error(Parser* p, const char* fmt, ...) {
    va_list ap;
    Tok* t;
    if (p->quiet) longjmp(p->err_jb, 1);
    t = &p->tl.v[p->pos < p->tl.n ? p->pos : p->tl.n - 1];
    fprintf(stderr, "%s:%d:%d: error: ", p->file ? p->file : "?", t->line, t->col);
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fprintf(stderr, "\n");
    exit(1);
}
void p_need(Parser* p, int kind, const char* text) {
    if (!p_eat(p, kind, text)) {
        Tok* t = &p->tl.v[p->pos];
        p_error(p, "I expected '%s' but found '%s'.", text, t->kind == TK_EOF ? "end of file" : t->text);
    }
}
char* p_need_id(Parser* p) {
    if (!p_at(p, TK_ID, NULL)) p_error(p, "I expected a name.");
    return p->tl.v[p->pos++].text;
}
char* p_skip_type(Parser* p) {
    char* base = xstrdup("");
    if (p_eat(p, TK_ID, NULL)) {
        base = xstrdup(p->tl.v[p->pos - 1].text);
        if (p_eat(p, TK_OP, "<")) {
            int depth = 1;
            while (depth > 0 && !p_at(p, TK_EOF, NULL)) {
                if (p_at(p, TK_OP, "<")) depth++;
                else if (p_at(p, TK_OP, ">")) depth--;
                p->pos++;
            }
        }
    } else if (p_eat(p, TK_OP, "(")) {
        int depth = 1;
        while (depth > 0 && !p_at(p, TK_EOF, NULL)) {
            if (p_at(p, TK_OP, "(")) depth++;
            else if (p_at(p, TK_OP, ")")) depth--;
            p->pos++;
        }
        p_need(p, TK_OP, ")");
    } else {
        p_error(p, "I expected a type name.");
    }
    if (p_eat(p, TK_OP, "?")) {
        char* opt = (char*)xmalloc(strlen(base) + 2);
        strcpy(opt, base);
        strcat(opt, "?");
        base = opt;
    }
    return base;
}

int pg_find_struct(Program* prog, const char* name) {
    int i;
    for (i = 0; i < prog->nstructs; i++) if (strcmp(prog->structs[i].name, name) == 0) return i;
    return -1;
}
int pg_find_enum(Program* prog, const char* name) {
    int i;
    for (i = 0; i < prog->nenums; i++) if (strcmp(prog->enums[i].name, name) == 0) return i;
    return -1;
}
FuncDef* pg_find_func(Program* prog, const char* name) {
    int i;
    for (i = 0; i < prog->nfuncs; i++) if (strcmp(prog->funcs[i].name, name) == 0) return &prog->funcs[i];
    return NULL;
}
int pg_is_global(Program* prog, const char* name) {
    int i;
    for (i = 0; i < prog->nglobals; i++) if (strcmp(prog->globals[i], name) == 0) return 1;
    return 0;
}
void pg_add_global(Program* prog, const char* name) {
    if (pg_is_global(prog, name)) return;
    prog->globals = (char**)xrealloc(prog->globals, sizeof(char*) * (size_t)(prog->nglobals + 1));
    prog->globals[prog->nglobals++] = xstrdup(name);
}
void pg_add_stmt(Program* prog, Node* st) {
    if (prog->nstmts >= prog->capstmts) {
        prog->capstmts = prog->capstmts ? prog->capstmts * 2 : 32;
        prog->stmts = (Node**)xrealloc(prog->stmts, sizeof(Node*) * (size_t)prog->capstmts);
    }
    prog->stmts[prog->nstmts++] = st;
}
void pg_add_func(Program* prog, char* name, Node* node) {
    FuncDef* fd;
    int i;
    prog->funcs = (FuncDef*)xrealloc(prog->funcs, sizeof(FuncDef) * (size_t)(prog->nfuncs + 1));
    fd = &prog->funcs[prog->nfuncs++];
    fd->name = xstrdup(name);
    fd->cname = c_ident("fn_", name);
    fd->node = node;
    fd->arity = 0;
    fd->variadic = 0;
    for (i = 0; i < node->n; i++) {
        if (node->items[i]->flag) fd->variadic = 1;
        else fd->arity++;
    }
}
void pg_add_struct(Program* prog, StructDef* sd) {
    prog->structs = (StructDef*)xrealloc(prog->structs, sizeof(StructDef) * (size_t)(prog->nstructs + 1));
    prog->structs[prog->nstructs++] = *sd;
}
void pg_add_enum(Program* prog, EnumDef* ed) {
    prog->enums = (EnumDef*)xrealloc(prog->enums, sizeof(EnumDef) * (size_t)(prog->nenums + 1));
    prog->enums[prog->nenums++] = *ed;
}
void pg_add_alias(Program* prog, char* alias, char** exports, int n) {
    AliasDef* ad;
    int i;
    prog->aliases = (AliasDef*)xrealloc(prog->aliases, sizeof(AliasDef) * (size_t)(prog->naliases + 1));
    ad = &prog->aliases[prog->naliases++];
    ad->name = xstrdup(alias);
    ad->nexports = n;
    ad->exports = n ? (char**)xmalloc(sizeof(char*) * (size_t)n) : NULL;
    for (i = 0; i < n; i++) ad->exports[i] = xstrdup(exports[i]);
}

typedef struct LoadedMod { char* name; char** exports; int n; } LoadedMod;
static LoadedMod* g_mods = NULL;
static int g_nmods = 0;

static char* read_whole_file(const char* path) {
    FILE* f = fopen(path, "rb");
    long n;
    char* buf;
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    buf = (char*)xmalloc((size_t)n + 1);
    if (n > 0) { size_t got = fread(buf, 1, (size_t)n, f); buf[got] = 0; } else buf[0] = 0;
    fclose(f);
    return buf;
}
static char* path_dir_of(const char* path) {
    const char* a = strrchr(path, '/');
    const char* b = strrchr(path, '\\');
    const char* c = a > b ? a : b;
    if (!c) return xstrdup(".");
    if (c == path) return xstrndup(path, 1);
    return xstrndup(path, (size_t)(c - path));
}
static char* path_join2(const char* dir, const char* name) {
    size_t n = strlen(dir) + strlen(name) + 2;
    char* out = (char*)xmalloc(n);
    if (dir[0] == 0 || strcmp(dir, ".") == 0) snprintf(out, n, "%s", name);
    else if (dir[strlen(dir) - 1] == '/' || dir[strlen(dir) - 1] == '\\') snprintf(out, n, "%s%s", dir, name);
    else snprintf(out, n, "%s/%s", dir, name);
    return out;
}

static int file_readable(const char* path) {
    FILE* f = fopen(path, "rb");
    if (f) { fclose(f); return 1; }
    return 0;
}
static char* find_package_module(const char* base_dir, const char* mod) {
    char* dir = xstrdup(base_dir ? base_dir : ".");
    int depth, i;
    for (depth = 0; depth < 24; depth++) {
        char* pkgdir = path_join2(dir, "lumel_packages");
        char* flat = (char*)xmalloc(strlen(pkgdir) + strlen(mod) + 8);
        char* folder = path_join2(pkgdir, mod);
        char* mainf = path_join2(folder, "main.lml");
        char* named = (char*)xmalloc(strlen(folder) + strlen(mod) + 8);
        char* candidates[3];
        sprintf(flat, "%s/%s.lml", pkgdir, mod);
        sprintf(named, "%s/%s.lml", folder, mod);
        candidates[0] = flat;
        candidates[1] = mainf;
        candidates[2] = named;
        for (i = 0; i < 3; i++) {
            if (file_readable(candidates[i])) {
                char* hit = candidates[i];
                int k;
                for (k = 0; k < 3; k++) if (k != i) free(candidates[k]);
                free(pkgdir);
                free(folder);
                free(dir);
                return hit;
            }
        }
        free(flat); free(folder); free(mainf); free(named);
        free(pkgdir);
        {
            const char* a = strrchr(dir, '/');
            const char* b = strrchr(dir, '\\');
            const char* c = a > b ? a : b;
            if (!c) break;
            if (c == dir) {
                if (dir[1] == 0) break;
                dir[1] = 0;
            } else {
                *((char*)c) = 0;
            }
        }
    }
    free(dir);
    return NULL;
}

static void load_module(Parser* p, const char* mod, const char* alias) {
    Program* prog = p->prog;
    char** exports = NULL;
    int nexp = 0, i;
    for (i = 0; i < g_nmods; i++) {
        if (strcmp(g_mods[i].name, mod) == 0) {
            exports = g_mods[i].exports;
            nexp = g_mods[i].n;
            break;
        }
    }
    if (i >= g_nmods) {
        const char* src = embed_module(mod);
        char* file = NULL;
        char* base = NULL;
        int before = prog->nfuncs;
        int slot;
        if (src) {
            file = (char*)xmalloc(strlen(mod) + 16);
            sprintf(file, "stdlib/%s.lml", mod);
            base = xstrdup(".");
        } else {
            char* fname = (char*)xmalloc(strlen(mod) + 6);
            char* path;
            sprintf(fname, "%s.lml", mod);
            path = path_join2(p->base_dir ? p->base_dir : ".", fname);
            free(fname);
            src = read_whole_file(path);
            if (!src) {
                char* pkgpath = find_package_module(p->base_dir, mod);
                if (pkgpath) {
                    free(path);
                    path = pkgpath;
                    src = read_whole_file(path);
                }
            }
            if (!src) p_error(p, "I could not find the module '%s'. Looked beside the source file and in lumel_packages.", mod);
            file = path;
            base = path_dir_of(path);
        }
        g_mods = (LoadedMod*)xrealloc(g_mods, sizeof(LoadedMod) * (size_t)(g_nmods + 1));
        slot = g_nmods++;
        g_mods[slot].name = xstrdup(mod);
        g_mods[slot].exports = NULL;
        g_mods[slot].n = 0;
        prog->loaded = (char**)xrealloc(prog->loaded, sizeof(char*) * (size_t)(prog->nloaded + 1));
        prog->loaded[prog->nloaded++] = xstrdup(mod);
        parse_into(prog, src, file, base);
        nexp = prog->nfuncs - before;
        exports = (char**)xmalloc(sizeof(char*) * (size_t)(nexp ? nexp : 1));
        for (i = 0; i < nexp; i++) exports[i] = prog->funcs[before + i].name;
        g_mods[slot].exports = exports;
        g_mods[slot].n = nexp;
    }
    if (alias && alias[0]) pg_add_alias(prog, (char*)alias, exports, nexp);
}

Node* parse_expr_string(Program* prog, const char* src, const char* file, int line) {
    Node* e = pg_try_parse_expr(prog, src, file, line, NULL);
    if (!e) c_error(file, line, 1, "I could not read the value inside { }.");
    return e;
}

Node* pg_try_parse_expr(Program* prog, const char* src, const char* file, int line, int* ok) {
    Parser p;
    Node* e = NULL;
    memset(&p, 0, sizeof(p));
    p.prog = prog;
    p.file = file;
    p.base_dir = ".";
    p.is_expr_only = 1;
    p.quiet = 1;
    (void)line;
    if (ok) *ok = 0;
    lm2_lex_quiet = 1;
    if (setjmp(p.err_jb) == 0) {
        lex_source(src, &p.tl);
        if (p.tl.n == 0 || p.tl.v[p.tl.n - 1].kind != TK_EOF || p.tl.n == 1) {
            lm2_lex_quiet = 0;
            return NULL;
        }
        e = parse_expr(&p);
        if (!p_at(&p, TK_EOF, NULL)) longjmp(p.err_jb, 1);
    } else {
        e = NULL;
    }
    lm2_lex_quiet = 0;
    if (e && ok) *ok = 1;
    return e;
}

static void parse_struct_decl(Parser* p) {
    StructDef sd;
    p_need(p, TK_ID, "struct");
    memset(&sd, 0, sizeof(sd));
    sd.name = xstrdup(p_need_id(p));
    sd.line = p->tl.v[p->pos].line;
    if (p_eat(p, TK_OP, "<")) {
        int depth = 1;
        while (depth > 0 && !p_at(p, TK_EOF, NULL)) {
            if (p_at(p, TK_OP, "<")) depth++;
            else if (p_at(p, TK_OP, ">")) depth--;
            p->pos++;
        }
    }
    p_need(p, TK_OP, "{");
    while (!p_at(p, TK_OP, "}") && !p_at(p, TK_EOF, NULL)) {
        char* fname = p_need_id(p);
        char* ftype = xstrdup("");
        if (p_eat(p, TK_OP, ":")) ftype = p_skip_type(p);
        sd.fields = (FieldDef*)xrealloc(sd.fields, sizeof(FieldDef) * (size_t)(sd.nfields + 1));
        sd.fields[sd.nfields].name = xstrdup(fname);
        sd.fields[sd.nfields].type = ftype;
        sd.nfields++;
        p_eat(p, TK_OP, ",");
    }
    p_need(p, TK_OP, "}");
    pg_add_struct(p->prog, &sd);
}

static void parse_enum_decl(Parser* p) {
    EnumDef ed;
    p_need(p, TK_ID, "enum");
    memset(&ed, 0, sizeof(ed));
    ed.name = xstrdup(p_need_id(p));
    ed.line = p->tl.v[p->pos].line;
    if (p_eat(p, TK_OP, "<")) {
        int depth = 1;
        while (depth > 0 && !p_at(p, TK_EOF, NULL)) {
            if (p_at(p, TK_OP, "<")) depth++;
            else if (p_at(p, TK_OP, ">")) depth--;
            p->pos++;
        }
    }
    p_need(p, TK_OP, "{");
    while (!p_at(p, TK_OP, "}") && !p_at(p, TK_EOF, NULL)) {
        VariantDef vd;
        memset(&vd, 0, sizeof(vd));
        vd.name = xstrdup(p_need_id(p));
        if (p_eat(p, TK_OP, "(")) {
            while (!p_at(p, TK_OP, ")") && !p_at(p, TK_EOF, NULL)) {
                char* pn = p_need_id(p);
                if (p_eat(p, TK_OP, ":")) p_skip_type(p);
                vd.params = (char**)xrealloc(vd.params, sizeof(char*) * (size_t)(vd.nparams + 1));
                vd.params[vd.nparams++] = xstrdup(pn);
                if (!p_eat(p, TK_OP, ",")) break;
            }
            p_need(p, TK_OP, ")");
        }
        ed.variants = (VariantDef*)xrealloc(ed.variants, sizeof(VariantDef) * (size_t)(ed.nvariants + 1));
        ed.variants[ed.nvariants++] = vd;
        p_eat(p, TK_OP, ",");
    }
    p_need(p, TK_OP, "}");
    pg_add_enum(p->prog, &ed);
}

static void parse_task_decl(Parser* p) {
    Node* fn;
    char* name;
    int i;
    p_need(p, TK_ID, "task");
    name = xstrdup(p_need_id(p));
    if (p_eat(p, TK_OP, ".")) {
        char* m = p_need_id(p);
        char* full = (char*)xmalloc(strlen(name) + strlen(m) + 2);
        sprintf(full, "%s.%s", name, m);
        name = full;
    }
    if (p_eat(p, TK_OP, "<")) {
        int depth = 1;
        while (depth > 0 && !p_at(p, TK_EOF, NULL)) {
            if (p_at(p, TK_OP, "<")) depth++;
            else if (p_at(p, TK_OP, ">")) depth--;
            p->pos++;
        }
    }
    p_need(p, TK_OP, "(");
    {
        Node** params = NULL;
        int np = 0;
        while (!p_at(p, TK_OP, ")") && !p_at(p, TK_EOF, NULL)) {
            Node* pr = node_new(N_PARAM, p->tl.v[p->pos].line, p->tl.v[p->pos].col, p->file, 0);
            pr->s = xstrdup(p_need_id(p));
            if (p_eat(p, TK_OP, "...")) pr->flag = 1;
            if (p_eat(p, TK_OP, ":")) pr->type = p_skip_type(p);
            if (p_eat(p, TK_OP, "=")) pr->b = parse_expr(p);
            params = (Node**)xrealloc(params, sizeof(Node*) * (size_t)(np + 1));
            params[np++] = pr;
            if (!p_eat(p, TK_OP, ",")) break;
        }
        p_need(p, TK_OP, ")");
        if (p_eat(p, TK_OP, "->")) p_skip_type(p);
        fn = node_new(N_FUNC, p->tl.v[p->pos].line, p->tl.v[p->pos].col, p->file, np);
        fn->s = name;
        fn->items = params;
        fn->n = np;
    }
    fn->a = parse_block(p);
    (void)i;
    pg_add_func(p->prog, name, fn);
}

static void parse_import_decl(Parser* p) {
    if (p_eat(p, TK_ID, "import")) {
        char* mod;
        char* alias = NULL;
        if (p_at(p, TK_STR, NULL) || p_at(p, TK_ID, NULL)) mod = xstrdup(p->tl.v[p->pos++].text);
        else p_error(p, "import needs a module name, like: import \"math\"");
        if (p_eat(p, TK_ID, "as")) alias = xstrdup(p_need_id(p));
        load_module(p, mod, alias);
        return;
    }
    if (p_eat(p, TK_ID, "from")) {
        char* mod;
        if (p_at(p, TK_STR, NULL) || p_at(p, TK_ID, NULL)) mod = xstrdup(p->tl.v[p->pos++].text);
        else p_error(p, "from needs a module name, like: from math import sum");
        p_need(p, TK_ID, "import");
        while (p_at(p, TK_ID, NULL)) {
            p->pos++;
            if (!p_eat(p, TK_OP, ",")) break;
        }
        load_module(p, mod, NULL);
        return;
    }
    p_error(p, "I expected import or from.");
}

void parse_into(Program* prog, const char* src, const char* file, const char* base_dir) {
    Parser p;
    memset(&p, 0, sizeof(p));
    p.prog = prog;
    p.file = file;
    p.base_dir = base_dir;
    lex_source(src, &p.tl);
    while (!p_at(&p, TK_EOF, NULL)) {
        if (p_at(&p, TK_ID, "import") || p_at(&p, TK_ID, "from")) {
            parse_import_decl(&p);
        } else if (p_at(&p, TK_ID, "struct")) {
            parse_struct_decl(&p);
        } else if (p_at(&p, TK_ID, "enum")) {
            parse_enum_decl(&p);
        } else if (p_at(&p, TK_ID, "task") && p.pos + 1 < p.tl.n && p.tl.v[p.pos + 1].kind == TK_ID) {
            if (p.pos + 2 < p.tl.n && p.tl.v[p.pos + 2].text[0] == '.') {
                /* method declaration: task Type.name(...) */
                parse_task_decl(&p);
            } else {
                parse_task_decl(&p);
            }
        } else {
            pg_add_stmt(prog, parse_stmt(&p));
        }
    }
    {
        int i, j;
        for (i = 0; i < prog->nstmts; i++) {
            Node* st = prog->stmts[i];
            if (st->kind == N_MAKE && st->s) pg_add_global(prog, st->s);
            if (st->kind == N_DESTRUCT) {
                for (j = 0; j < st->n; j++) if (st->items[j]->kind == N_VAR) pg_add_global(prog, st->items[j]->s);
            }
        }
    }
}
