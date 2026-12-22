#include "lumel2.h"

Scope* scope_push(FuncGen* fg) {
    Scope* s = (Scope*)calloc(1, sizeof(Scope));
    if (!s) { fprintf(stderr, "lumel: out of memory\n"); exit(1); }
    s->parent = fg->scope;
    fg->scope = s;
    return s;
}
void scope_pop(FuncGen* fg) {
    if (fg->scope) fg->scope = fg->scope->parent;
}
ScopeVar* scope_find_own(FuncGen* fg, const char* name) {
    Scope* s;
    int i;
    for (s = fg->scope; s; s = s->parent) {
        for (i = s->n - 1; i >= 0; i--) {
            if (strcmp(s->vars[i].name, name) == 0) return &s->vars[i];
        }
    }
    return NULL;
}
static void scope_add_entry(Scope* s, const char* name, const char* cvar, const char* type) {
    if (s->n >= s->cap) {
        s->cap = s->cap ? s->cap * 2 : 8;
        s->vars = (ScopeVar*)xrealloc(s->vars, sizeof(ScopeVar) * (size_t)s->cap);
    }
    s->vars[s->n].name = xstrdup(name);
    s->vars[s->n].cvar = cvar ? xstrdup(cvar) : NULL;
    s->vars[s->n].ctype = xstrdup(type ? type : "");
    s->vars[s->n].direct = 0;
    s->vars[s->n].numtype = 0;
    s->n++;
}
int type_is_number(const char* type) {
    size_t n;
    if (!type) return 0;
    while (*type == ' ') type++;
    n = strlen(type);
    while (n > 0 && (type[n - 1] == ' ' || type[n - 1] == '?')) n--;
    return n == 6 && strncmp(type, "number", 6) == 0;
}
static int fg_cell_name(FuncGen* fg, const char* name) {
    int i;
    for (i = 0; i < fg->ncell_names; i++) if (strcmp(fg->cell_names[i], name) == 0) return 1;
    return 0;
}
/* Collect every variable name that appears inside a lambda. Names declared
 * in the same function that match are kept in heap cells so closures capture
 * them by reference; all other locals live directly on the C stack. */
static void scan_lambda_refs(FuncGen* fg, Node* n, int inside) {
    int i;
    if (!n) return;
    if (n->kind == N_LAMBDA) inside = 1;
    if (inside && n->kind == N_VAR && n->s) {
        if (!fg_cell_name(fg, n->s)) {
            if (fg->ncell_names >= fg->cellcap) {
                fg->cellcap = fg->cellcap ? fg->cellcap * 2 : 8;
                fg->cell_names = (char**)xrealloc(fg->cell_names, sizeof(char*) * (size_t)fg->cellcap);
            }
            fg->cell_names[fg->ncell_names++] = xstrdup(n->s);
        }
    }
    scan_lambda_refs(fg, n->a, inside);
    scan_lambda_refs(fg, n->b, inside);
    scan_lambda_refs(fg, n->c, inside);
    scan_lambda_refs(fg, n->d, inside);
    for (i = 0; i < n->n; i++) scan_lambda_refs(fg, n->items[i], inside);
}
static Scope* scope_root(FuncGen* fg) {
    Scope* s = fg->scope;
    while (s && s->parent) s = s->parent;
    if (!s) s = scope_push(fg);
    return s;
}
ScopeVar* fg_declare_local(FuncGen* fg, const char* name, const char* type) {
    int id = fg->cg->temp_id++;
    char cvar[32];
    Scope* s = fg->scope ? fg->scope : scope_push(fg);
    int captured = fg_cell_name(fg, name);
    int numeric = !captured && type_is_number(type);
    sprintf(cvar, "v%d", id);
    if (numeric) str_addf(&fg->decls, "    double %s = 0;\n", cvar);
    else str_addf(&fg->decls, "    LmValue %s = lm_null();\n", cvar);
    scope_add_entry(s, name, cvar, type ? type : "");
    s->vars[s->n - 1].direct = captured ? 0 : 1;
    s->vars[s->n - 1].numtype = numeric ? 1 : 0;
    return &s->vars[s->n - 1];
}
char* fg_decl_var(FuncGen* fg, const char* ctype) {
    int id = fg->cg->temp_id++;
    char* name = (char*)xmalloc(32);
    sprintf(name, "d%d", id);
    if (strcmp(ctype, "LmValue") == 0) str_addf(&fg->decls, "    LmValue %s = lm_null();\n", name);
    else str_addf(&fg->decls, "    %s %s = 0;\n", ctype, name);
    return name;
}
char* fg_temp(FuncGen* fg) {
    int id = fg->cg->temp_id++;
    char* name = (char*)xmalloc(32);
    sprintf(name, "t%d", id);
    str_addf(&fg->decls, "    LmValue %s = lm_null();\n", name);
    return name;
}
char* fg_temp_array(FuncGen* fg, const char* ctype, const char* prefix, int n) {
    int id = fg->cg->temp_id++;
    char* name = (char*)xmalloc(40);
    sprintf(name, "%s%d", prefix, id);
    str_addf(&fg->decls, "    %s %s[%d];\n", ctype, name, n > 0 ? n : 1);
    return name;
}
static void cap_add(FuncGen* fg, const char* name, const char* expr) {
    int i;
    for (i = 0; i < fg->ncaps; i++) {
        if (strcmp(fg->cap_names[i], name) == 0) return;
    }
    if (fg->ncaps >= fg->capcap) {
        fg->capcap = fg->capcap ? fg->capcap * 2 : 4;
        fg->cap_names = (char**)xrealloc(fg->cap_names, sizeof(char*) * (size_t)fg->capcap);
        fg->cap_exprs = (char**)xrealloc(fg->cap_exprs, sizeof(char*) * (size_t)fg->capcap);
    }
    fg->cap_names[fg->ncaps] = xstrdup(name);
    fg->cap_exprs[fg->ncaps] = xstrdup(expr);
    fg->ncaps++;
}
char* resolve_cell(FuncGen* fg, const char* name) {
    ScopeVar* sv = scope_find_own(fg, name);
    if (sv) {
        if (sv->cvar) return xstrdup(sv->cvar);
        {
            Str b;
            str_init(&b);
            str_addf(&b, "lm2_env_get(lm_env, %s)", c_quote(name));
            return b.d;
        }
    }
    if (fg->outer) {
        char* outer_expr = resolve_cell(fg->outer, name);
        if (outer_expr) {
            Str b;
            cap_add(fg, name, outer_expr);
            scope_add_entry(scope_root(fg), name, NULL, "");
            str_init(&b);
            str_addf(&b, "lm2_env_get(lm_env, %s)", c_quote(name));
            free(outer_expr);
            return b.d;
        }
    }
    return NULL;
}
const char* fg_var_type(FuncGen* fg, const char* name) {
    ScopeVar* sv = scope_find_own(fg, name);
    if (sv && sv->cvar && sv->ctype && sv->ctype[0]) return sv->ctype;
    return NULL;
}

char* gen_val(FuncGen* fg, Node* e) {
    char* v = gen_expr(fg, e);
    char* t = fg_temp(fg);
    str_addf(&fg->body, "    %s = %s;\n", t, v);
    return t;
}
static void emit_defers(FuncGen* fg) {
    int i;
    for (i = fg->ndefers - 1; i >= 0; i--) {
        str_add(&fg->body, "    {\n");
        if (fg->defers[i].d) str_addn(&fg->body, fg->defers[i].d, fg->defers[i].len);
        str_add(&fg->body, "    }\n");
    }
}
static int node_has_defer(Node* n) {
    int i;
    if (!n) return 0;
    if (n->kind == N_DEFER) return 1;
    if (n->kind == N_LAMBDA || n->kind == N_FUNC) return 0;
    if (node_has_defer(n->a) || node_has_defer(n->b) || node_has_defer(n->c) || node_has_defer(n->d)) return 1;
    for (i = 0; i < n->n; i++) if (node_has_defer(n->items[i])) return 1;
    return 0;
}

static void emit_var_set(FuncGen* fg, const char* name, const char* val, int line, int col, const char* file) {
    ScopeVar* own = scope_find_own(fg, name);
    if (own && own->cvar && own->direct) {
        if (own->numtype) str_addf(&fg->body, "    %s = lm_as_num(%s);\n", own->cvar, val);
        else str_addf(&fg->body, "    %s = %s;\n", own->cvar, val);
        return;
    }
    {
    char* cell = resolve_cell(fg, name);
    if (cell) {
        str_addf(&fg->body, "    lm2_cell_set(%s, %s);\n", cell, val);
        return;
    }
    if (pg_is_global(fg->cg->prog, name)) {
        str_addf(&fg->body, "    %s = %s;\n", c_ident("g_", name), val);
        return;
    }
    c_error(file, line, col, "I cannot find the variable '%s'.", name);
    }
}

static void gen_return(FuncGen* fg, Node* n) {
    char* val = NULL;
    char* tmp = NULL;
    int i;
    if (n->a) {
        val = gen_val(fg, n->a);
        if (fg->ndefers > 0) {
            tmp = fg_temp(fg);
            str_addf(&fg->body, "    %s = %s;\n", tmp, val);
        }
    }
    for (i = 0; i < fg->try_depth; i++) str_add(&fg->body, "    lm2_try_pop();\n");
    emit_defers(fg);
    str_add(&fg->body, "    lm2_frame_leave(&lm_fr);\n");
    if (n->a) str_addf(&fg->body, "    return %s;\n", tmp ? tmp : val);
    else str_add(&fg->body, "    return lm_null();\n");
}

static void gen_pattern_check(FuncGen* fg, Node* pat, const char* val, const char* ok);

static void pat_collect_cover(Node* p, const char* base, EnumDef* ed, char** seen, int* has_wild) {
    int i;
    if (!p) return;
    if (p->kind == P_WILD || p->kind == P_VAR) { *has_wild = 1; return; }
    if (p->kind == P_OR) {
        for (i = 0; i < p->n; i++) pat_collect_cover(p->items[i], base, ed, seen, has_wild);
        return;
    }
    if (p->kind == P_VARIANT) {
        const char* dot = strchr(p->s, '.');
        if (dot) {
            char* tt = xstrndup(p->s, (size_t)(dot - p->s));
            const char* vn = dot + 1;
            if (strcmp(tt, base) == 0) {
                for (i = 0; i < ed->nvariants; i++) if (strcmp(ed->variants[i].name, vn) == 0) seen[i] = (char*)"1";
            }
            free(tt);
        }
    }
}
static void pat_collect_vars(Node* p, char*** names, int* n) {
    int i, k;
    if (!p) return;
    if (p->kind == P_VAR) {
        for (k = 0; k < *n; k++) if (strcmp((*names)[k], p->s) == 0) return;
        *names = (char**)xrealloc(*names, sizeof(char*) * (size_t)(*n + 1));
        (*names)[(*n)++] = p->s;
        return;
    }
    for (i = 0; i < p->n; i++) pat_collect_vars(p->items[i], names, n);
}
static int pat_vars_match(Node* p, char** names, int n) {
    char** got = NULL;
    int ngot = 0, i, j, ok = 1;
    pat_collect_vars(p, &got, &ngot);
    if (ngot != n) ok = 0;
    for (i = 0; ok && i < n; i++) {
        int found = 0;
        for (j = 0; j < ngot; j++) if (strcmp(names[i], got[j]) == 0) found = 1;
        if (!found) ok = 0;
    }
    free(got);
    return ok;
}

static const char* infer_expr_type(Codegen* cg, Node* e);

static const char* match_subject_type(FuncGen* fg, const char* name) {
    const char* ty = fg_var_type(fg, name);
    Program* prog = fg->cg->prog;
    int i;
    if (ty) return ty;
    if (!pg_is_global(prog, name)) return NULL;
    for (i = 0; i < prog->nstmts; i++) {
        Node* st = prog->stmts[i];
        if (st->kind == N_MAKE && st->s && strcmp(st->s, name) == 0) {
            if (st->type) return st->type;
            return infer_expr_type(fg->cg, st->a);
        }
    }
    return NULL;
}

static void gen_match(FuncGen* fg, Node* n) {
    Program* prog = fg->cg->prog;
    char* subj = gen_val(fg, n->a);
    char* matched = fg_decl_var(fg, "int");
    int i;
    if (n->a->kind == N_VAR) {
        const char* ty = match_subject_type(fg, n->a->s);
        if (ty) {
            char* base = xstrdup(ty);
            size_t l = strlen(base);
            int ei;
            if (l && base[l - 1] == '?') base[l - 1] = 0;
            ei = pg_find_enum(prog, base);
            if (ei >= 0) {
                EnumDef* ed = &prog->enums[ei];
                int has_wild = 0, j, k;
                char** seen = (char**)calloc((size_t)(ed->nvariants ? ed->nvariants : 1), sizeof(char*));
                for (j = 0; j < n->n; j++) {
                    Node* arm = n->items[j];
                    if (arm->b) continue;
                    pat_collect_cover(arm->a, base, ed, seen, &has_wild);
                }
                if (!has_wild) {
                    for (k = 0; k < ed->nvariants; k++) {
                        if (!seen[k]) c_error(n->file, n->line, n->col, "this match on %s does not handle %s.%s and has no else arm.", base, base, ed->variants[k].name);
                    }
                }
            }
        }
    }
    for (i = 0; i < n->n; i++) {
        Node* arm = n->items[i];
        char* ok = fg_decl_var(fg, "int");
        scope_push(fg);
        str_addf(&fg->body, "    if (!%s) {\n        %s = 1;\n", matched, ok);
        gen_pattern_check(fg, arm->a, subj, ok);
        if (arm->b) {
            str_addf(&fg->body, "        if (%s) {\n", ok);
            {
                char* gv = gen_val(fg, arm->b);
                str_addf(&fg->body, "            if (lm_truth(%s)) {\n                %s = 1;\n", gv, matched);
                gen_block(fg, arm->c->items, arm->c->n);
                str_add(&fg->body, "            }\n        }\n");
            }
        } else {
            str_addf(&fg->body, "        if (%s) {\n            %s = 1;\n", ok, matched);
            gen_block(fg, arm->c->items, arm->c->n);
            str_add(&fg->body, "        }\n");
        }
        str_add(&fg->body, "    }\n");
        scope_pop(fg);
    }
}

static void gen_pattern_check(FuncGen* fg, Node* pat, const char* val, const char* ok) {
    switch (pat->kind) {
    case P_WILD:
        break;
    case P_VAR: {
        ScopeVar* sv = NULL;
        int q;
        if (fg->scope) {
            for (q = fg->scope->n - 1; q >= 0; q--) {
                if (strcmp(fg->scope->vars[q].name, pat->s) == 0) { sv = &fg->scope->vars[q]; break; }
            }
        }
        if (!sv) sv = fg_declare_local(fg, pat->s, NULL);
        if (sv->direct) str_addf(&fg->body, "        if (%s) %s = %s;\n", ok, sv->cvar, val);
        else str_addf(&fg->body, "        if (%s) %s = lm2_cell(%s);\n", ok, sv->cvar, val);
        break;
    }
    case N_NUM: case N_STR: case N_BOOL: case N_NULL: {
        char* lit = gen_expr(fg, pat);
        str_addf(&fg->body, "        if (%s && !lm2_equal(%s, %s)) %s = 0;\n", ok, val, lit, ok);
        break;
    }
    case P_VARIANT: {
        const char* dot = strchr(pat->s, '.');
        char* tt = dot ? xstrndup(pat->s, (size_t)(dot - pat->s)) : xstrdup(pat->s);
        const char* vn = dot ? dot + 1 : "";
        int i;
        char* q1 = c_quote(tt);
        char* q2 = c_quote(vn);
        str_addf(&fg->body, "        if (%s) {\n            if (!((%s).kind == LM2_ENUM && strcmp(((Lm2Enum*)LM2P(%s))->type, %s) == 0 && strcmp(((Lm2Enum*)LM2P(%s))->variant, %s) == 0 && ((Lm2Enum*)LM2P(%s))->argc == %d)) %s = 0;\n        }\n", ok, val, val, q1, val, q2, val, pat->n, ok);
        for (i = 0; i < pat->n; i++) {
            char* sub = fg_temp(fg);
            str_addf(&fg->body, "        if (%s) {\n            %s = ((Lm2Enum*)LM2P(%s))->args[%d];\n", ok, sub, val, i);
            gen_pattern_check(fg, pat->items[i], sub, ok);
            str_add(&fg->body, "        }\n");
        }
        break;
    }
    case P_LIST: case P_TUPLE: {
        char* lenv = fg_decl_var(fg, "int");
        int i;
        str_addf(&fg->body, "        if (%s) {\n", ok);
        if (pat->kind == P_LIST) str_addf(&fg->body, "            %s = ((%s).kind == 5) ? (%s).list->len : -1;\n", lenv, val, val);
        else str_addf(&fg->body, "            %s = ((%s).kind == LM2_TUPLE) ? ((Lm2Tuple*)LM2P(%s))->len : -1;\n", lenv, val, val);
        str_addf(&fg->body, "            if (%s != %d) %s = 0;\n        }\n", lenv, pat->n, ok);
        for (i = 0; i < pat->n; i++) {
            char* sub = fg_temp(fg);
            str_addf(&fg->body, "        if (%s) {\n            %s = lm2_index(%s, lm_num(%d.0));\n", ok, sub, val, i + 1);
            gen_pattern_check(fg, pat->items[i], sub, ok);
            str_add(&fg->body, "        }\n");
        }
        break;
    }
    case P_OR: {
        char* orok = fg_decl_var(fg, "int");
        char** names = NULL;
        int nn = 0, q, i;
        pat_collect_vars(pat->items[0], &names, &nn);
        for (i = 1; i < pat->n; i++) {
            if (!pat_vars_match(pat->items[i], names, nn)) c_error(pat->file, pat->line, pat->col, "or patterns must bind the same names in every part.");
        }
        for (q = 0; q < nn; q++) {
            int exists = 0, z;
            if (fg->scope) {
                for (z = 0; z < fg->scope->n; z++) if (strcmp(fg->scope->vars[z].name, names[q]) == 0) exists = 1;
            }
            if (!exists) fg_declare_local(fg, names[q], NULL);
        }
        str_addf(&fg->body, "        if (%s) {\n            %s = 0;\n", ok, orok);
        for (i = 0; i < pat->n; i++) {
            char* aok = fg_decl_var(fg, "int");
            str_addf(&fg->body, "            if (!%s) {\n                %s = 1;\n", orok, aok);
            gen_pattern_check(fg, pat->items[i], val, aok);
            str_addf(&fg->body, "                if (%s) %s = 1;\n            }\n", aok, orok);
        }
        str_addf(&fg->body, "            if (!%s) %s = 0;\n        }\n", orok, ok);
        break;
    }
    default:
        c_error(pat->file, pat->line, pat->col, "this pattern is not supported here.");
    }
}

/* True when a numeric expression cannot fail (no division/modulo, no calls,
 * no dynamic conversions) and is generated as raw C double arithmetic. */
static int num_no_throw(FuncGen* fg, Node* e) {
    if (!e) return 0;
    if (e->kind == N_NUM) return e->flag == 0;
    if (e->kind == N_VAR) {
        ScopeVar* sv = scope_find_own(fg, e->s);
        return sv && sv->cvar && sv->direct && sv->numtype;
    }
    if (e->kind == N_UNARY && strcmp(e->s, "-") == 0) return num_no_throw(fg, e->a);
    if (e->kind == N_BINARY) {
        if (strcmp(e->s, "+") == 0 || strcmp(e->s, "-") == 0 || strcmp(e->s, "*") == 0) {
            return num_no_throw(fg, e->a) && num_no_throw(fg, e->b);
        }
    }
    return 0;
}
static int expr_pure(FuncGen* fg, Node* e) {
    if (!e) return 1;
    if (e->kind == N_NUM || e->kind == N_BOOL || e->kind == N_NULL) return 1;
    if (e->kind == N_VAR) return 1;
    if (e->kind == N_UNARY) {
        if (strcmp(e->s, "-") == 0) return num_no_throw(fg, e->a);
        return expr_pure(fg, e->a);
    }
    if (e->kind == N_BINARY) {
        const char* op = e->s;
        if (strcmp(op, "+") == 0 || strcmp(op, "-") == 0 || strcmp(op, "*") == 0) {
            return num_no_throw(fg, e->a) && num_no_throw(fg, e->b);
        }
        if (strcmp(op, "==") == 0 || strcmp(op, "!=") == 0 || strcmp(op, "<") == 0 || strcmp(op, "<=") == 0 || strcmp(op, ">") == 0 || strcmp(op, ">=") == 0) {
            return num_no_throw(fg, e->a) && num_no_throw(fg, e->b);
        }
        if (strcmp(op, "and") == 0 || strcmp(op, "or") == 0) {
            return expr_pure(fg, e->a) && expr_pure(fg, e->b);
        }
        return 0;
    }
    return 0;
}
static int stmt_pure(FuncGen* fg, Node* s) {
    switch (s->kind) {
    case N_MAKE: {
        if (s->a && s->a->kind == N_LAMBDA) return 0;
        if (s->type && type_is_number(s->type) && !fg_cell_name(fg, s->s)) return num_no_throw(fg, s->a);
        if (s->a && s->a->kind == N_STRUCTLIT) return 0;
        return expr_pure(fg, s->a);
    }
    case N_SET:
        if (s->a && s->a->kind == N_VAR) {
            ScopeVar* sv = scope_find_own(fg, s->a->s);
            if (sv && sv->cvar && sv->direct) {
                if (sv->numtype) return num_no_throw(fg, s->b);
                return expr_pure(fg, s->b);
            }
            if (!sv && (pg_is_global(fg->cg->prog, s->a->s))) return expr_pure(fg, s->b);
            return 0;
        }
        return 0;
    case N_IF:
    case N_WHILE:
        return expr_pure(fg, s->a);
    case N_FORRANGE:
        return num_no_throw(fg, s->a) && num_no_throw(fg, s->b);
    case N_EXPR:
        return expr_pure(fg, s->a);
    case N_RETURN:
        return !s->a || expr_pure(fg, s->a);
    case N_BREAK:
    case N_CONTINUE:
        return 1;
    default:
        return 0;
    }
}

static const char* infer_expr_type(Codegen* cg, Node* e) {
    Program* p = cg->prog;
    if (!e) return NULL;
    if (e->kind == N_STRUCTLIT) return e->s;
    if (e->kind == N_CALL && e->a && e->a->kind == N_VAR && pg_find_struct(p, e->a->s) >= 0) return e->a->s;
    if ((e->kind == N_METHOD || e->kind == N_FIELD) && e->a && e->a->kind == N_VAR && pg_find_enum(p, e->a->s) >= 0) return e->a->s;
    return NULL;
}

void gen_stmt(FuncGen* fg, Node* s) {
    if (!s) return;
    if (s->file && !stmt_pure(fg, s)) str_addf(&fg->body, "    lm2_set_loc(%s, %d, %d);\n", c_quote(s->file), s->line, s->col);
    switch (s->kind) {
    case N_BLOCK:
        gen_block(fg, s->items, s->n);
        break;
    case N_MAKE: {
        if (fg->is_main && pg_is_global(fg->cg->prog, s->s)) {
            char* v = gen_val(fg, s->a);
            str_addf(&fg->body, "    %s = %s;\n", c_ident("g_", s->s), v);
        } else if (s->a && s->a->kind == N_LAMBDA) {
            ScopeVar* sv = fg_declare_local(fg, s->s, s->type ? s->type : infer_expr_type(fg->cg, s->a));
            char* v;
            if (sv->direct) {
                v = gen_val(fg, s->a);
                str_addf(&fg->body, "    %s = %s;\n", sv->cvar, v);
            } else {
                str_addf(&fg->body, "    %s = lm2_cell(lm_null());\n", sv->cvar);
                v = gen_val(fg, s->a);
                str_addf(&fg->body, "    lm2_cell_set(%s, %s);\n", sv->cvar, v);
            }
        } else {
            ScopeVar* sv = fg_declare_local(fg, s->s, s->type ? s->type : infer_expr_type(fg->cg, s->a));
            if (sv->numtype) {
                char* nv = gen_num(fg, s->a);
                if (nv) str_addf(&fg->body, "    %s = %s;\n", sv->cvar, nv);
                else {
                    char* v = gen_val(fg, s->a);
                    str_addf(&fg->body, "    %s = lm_as_num(%s);\n", sv->cvar, v);
                }
            } else {
                char* v = gen_val(fg, s->a);
                if (sv->direct) str_addf(&fg->body, "    %s = %s;\n", sv->cvar, v);
                else str_addf(&fg->body, "    %s = lm2_cell(%s);\n", sv->cvar, v);
            }
        }
        break;
    }
    case N_DESTRUCT: {
        char* val = gen_val(fg, s->a);
        int i;
        for (i = 0; i < s->n; i++) {
            Node* it = s->items[i];
            char* rhs = fg_temp(fg);
            if (s->flag == 1) {
                str_addf(&fg->body, "    %s = lm2_field(%s, %s);\n", rhs, val, c_quote(it->type ? it->type : it->s));
            } else {
                str_addf(&fg->body, "    %s = lm2_index(%s, lm_num(%d.0));\n", rhs, val, i + 1);
            }
            if (fg->is_main && pg_is_global(fg->cg->prog, it->s)) {
                str_addf(&fg->body, "    %s = %s;\n", c_ident("g_", it->s), rhs);
            } else {
                ScopeVar* sv = fg_declare_local(fg, it->s, NULL);
                if (sv->direct) str_addf(&fg->body, "    %s = %s;\n", sv->cvar, rhs);
                else str_addf(&fg->body, "    %s = lm2_cell(%s);\n", sv->cvar, rhs);
            }
        }
        break;
    }
    case N_SET: {
        Node* lhs = s->a;
        if (lhs->kind == N_VAR) {
            ScopeVar* lv = scope_find_own(fg, lhs->s);
            if (lv && lv->cvar && lv->direct && lv->numtype) {
                char* nv = gen_num(fg, s->b);
                if (nv) {
                    str_addf(&fg->body, "    %s = %s;\n", lv->cvar, nv);
                    break;
                }
            }
            {
                char* v = gen_val(fg, s->b);
                emit_var_set(fg, lhs->s, v, s->line, s->col, s->file);
            }
        } else if (lhs->kind == N_FIELD) {
            char* obj = gen_val(fg, lhs->a);
            char* v = gen_val(fg, s->b);
            str_addf(&fg->body, "    lm2_set_field(%s, %s, %s);\n", obj, c_quote(lhs->s), v);
        } else if (lhs->kind == N_INDEX) {
            char* obj = gen_val(fg, lhs->a);
            char* idx = gen_val(fg, lhs->b);
            char* v = gen_val(fg, s->b);
            char* upd = fg_temp(fg);
            str_addf(&fg->body, "    %s = lm2_set_index(%s, %s, %s);\n", upd, obj, idx, v);
            if (lhs->a->kind == N_VAR) emit_var_set(fg, lhs->a->s, upd, s->line, s->col, s->file);
        } else {
            c_error(s->file, s->line, s->col, "set needs a variable, field or item on the left.");
        }
        break;
    }
    case N_IF: {
        char* c = gen_cond_c(fg, s->a);
        if (!c) {
            char* v = gen_val(fg, s->a);
            Str b;
            str_init(&b);
            str_addf(&b, "lm_truth(%s)", v);
            c = b.d;
        }
        str_addf(&fg->body, "    if (%s) {\n", c);
        gen_block(fg, s->b->items, s->b->n);
        if (s->c) {
            str_add(&fg->body, "    } else {\n");
            gen_stmt(fg, s->c);
        }
        str_add(&fg->body, "    }\n");
        break;
    }
    case N_WHILE: {
        str_add(&fg->body, "    for (;;) {\n");
        {
            char* c = gen_cond_c(fg, s->a);
            if (!c) {
                char* v = gen_val(fg, s->a);
                Str b;
                str_init(&b);
                str_addf(&b, "lm_truth(%s)", v);
                c = b.d;
            }
            str_addf(&fg->body, "        if (!(%s)) break;\n", c);
        }
        fg->loop_try[fg->nloops++] = fg->try_depth;
        gen_block(fg, s->b->items, s->b->n);
        fg->nloops--;
        str_add(&fg->body, "    }\n");
        break;
    }
    case N_FORRANGE: {
        char* sv0 = gen_val(fg, s->a);
        char* ev0 = gen_val(fg, s->b);
        char* iv = fg_decl_var(fg, "double");
        char* ev = fg_decl_var(fg, "double");
        scope_push(fg);
        {
            ScopeVar* lv = fg_declare_local(fg, s->s, "number");
            str_addf(&fg->body, "    %s = lm_as_num(%s);\n    for (%s = lm_as_num(%s); %s <= %s; %s++) {\n", ev, ev0, iv, sv0, iv, ev, iv);
            if (lv->numtype) str_addf(&fg->body, "        %s = %s;\n", lv->cvar, iv);
            else if (lv->direct) str_addf(&fg->body, "        %s = lm_num(%s);\n", lv->cvar, iv);
            else str_addf(&fg->body, "        %s = lm2_cell(lm_num(%s));\n", lv->cvar, iv);
            fg->loop_try[fg->nloops++] = fg->try_depth;
            gen_block(fg, s->c->items, s->c->n);
            fg->nloops--;
            str_add(&fg->body, "    }\n");
        }
        scope_pop(fg);
        break;
    }
    case N_FOREACH: {
        char* it = gen_val(fg, s->a);
        char* iv = fg_decl_var(fg, "int");
        scope_push(fg);
        {
            ScopeVar* lv = fg_declare_local(fg, s->s, NULL);
            str_addf(&fg->body, "    for (%s = 1; %s <= lm_count_val(%s); %s++) {\n", iv, iv, it, iv);
            if (lv->direct) str_addf(&fg->body, "        %s = lm2_index(%s, lm_num((double)%s));\n", lv->cvar, it, iv);
            else str_addf(&fg->body, "        %s = lm2_cell(lm2_index(%s, lm_num((double)%s)));\n", lv->cvar, it, iv);
            fg->loop_try[fg->nloops++] = fg->try_depth;
            gen_block(fg, s->b->items, s->b->n);
            fg->nloops--;
            str_add(&fg->body, "    }\n");
        }
        scope_pop(fg);
        break;
    }
    case N_RETURN:
        gen_return(fg, s);
        break;
    case N_BREAK: case N_CONTINUE: {
        int pops = 0, i;
        if (fg->nloops <= 0) c_error(s->file, s->line, s->col, "%s is only allowed inside a loop.", s->kind == N_BREAK ? "break" : "continue");
        pops = fg->try_depth - fg->loop_try[fg->nloops - 1];
        for (i = 0; i < pops; i++) str_add(&fg->body, "    lm2_try_pop();\n");
        str_add(&fg->body, s->kind == N_BREAK ? "    break;\n" : "    continue;\n");
        break;
    }
    case N_EXPR: {
        char* v = gen_val(fg, s->a);
        str_addf(&fg->body, "    (void)%s;\n", v);
        break;
    }
    case N_THROW: {
        char* v = gen_val(fg, s->a);
        str_addf(&fg->body, "    lm2_throw_value(%s);\n", v);
        break;
    }
    case N_TRY: {
        int id = fg->cg->temp_id++;
        char tr[32], ex[32];
        sprintf(tr, "tr%d", id);
        sprintf(ex, "ex%d", id);
        str_addf(&fg->body, "    { Lm2Try %s; if (setjmp(%s.jb) == 0) { lm2_try_push(&%s);\n", tr, tr, tr);
        fg->try_depth++;
        gen_block(fg, s->a->items, s->a->n);
        fg->try_depth--;
        str_add(&fg->body, "        lm2_try_pop();\n    } else {\n");
        str_addf(&fg->body, "        LmValue %s = lm2_take_thrown();\n", ex);
        scope_push(fg);
        if (s->s) {
            ScopeVar* cv = fg_declare_local(fg, s->s, NULL);
            if (cv->direct) str_addf(&fg->body, "        %s = %s;\n", cv->cvar, ex);
            else str_addf(&fg->body, "        %s = lm2_cell(%s);\n", cv->cvar, ex);
        }
        gen_block(fg, s->b->items, s->b->n);
        scope_pop(fg);
        str_add(&fg->body, "    } }\n");
        break;
    }
    case N_MATCH:
        gen_match(fg, s);
        break;
    case N_DEFER: {
        if (fg->compiling_defer) break;
        fg->compiling_defer++;
        {
            Str saved = fg->body;
            Str code;
            str_init(&code);
            fg->body = code;
            gen_stmt(fg, s->a);
            code = fg->body;
            fg->body = saved;
            fg->defers = (Str*)xrealloc(fg->defers, sizeof(Str) * (size_t)(fg->ndefers + 1));
            fg->defers[fg->ndefers++] = code;
        }
        fg->compiling_defer--;
        break;
    }
    default:
        c_error(s->file, s->line, s->col, "internal error: unknown statement (%d).", s->kind);
    }
}

void gen_block(FuncGen* fg, Node** items, int n) {
    int i;
    scope_push(fg);
    for (i = 0; i < n; i++) gen_stmt(fg, items[i]);
    scope_pop(fg);
}

static void fill_funcgen(Codegen* cg, FuncGen* fg, Node* fnNode, const char* cname, const char* display, FuncGen* outer, int shift) {
    int i, idx, nparams;
    fg->cg = cg;
    fg->cname = xstrdup(cname);
    fg->name = xstrdup(display);
    fg->outer = outer;
    str_init(&fg->decls);
    str_init(&fg->body);
    fg->is_main = (strcmp(cname, "lm_main") == 0 && outer == NULL);
    scan_lambda_refs(fg, fnNode, 0);
    scope_push(fg);
    if (shift) {
        ScopeVar* sv = fg_declare_local(fg, "self", NULL);
        if (sv->direct) str_addf(&fg->body, "    %s = lm_argc > 0 ? lm_argv[0] : lm_null();\n", sv->cvar);
        else str_addf(&fg->body, "    %s = lm2_cell(lm_argc > 0 ? lm_argv[0] : lm_null());\n", sv->cvar);
    }
    idx = shift ? 1 : 0;
    nparams = fnNode->a ? fnNode->n : 0;
    for (i = 0; i < nparams; i++) {
        Node* pr = fnNode->items[i];
        if (pr->flag) {
            ScopeVar* sv = fg_declare_local(fg, pr->s, NULL);
            char* lst = fg_temp(fg);
            char* vi = fg_decl_var(fg, "int");
            str_addf(&fg->body, "    %s = lm_list_new();\n    for (%s = %d; %s < lm_argc; %s++) %s = lm_append(%s, lm_argv[%s]);\n", lst, vi, idx, vi, vi, lst, lst, vi);
            if (sv->direct) str_addf(&fg->body, "    %s = %s;\n", sv->cvar, lst);
            else str_addf(&fg->body, "    %s = lm2_cell(%s);\n", sv->cvar, lst);
            idx++;
        } else {
            ScopeVar* sv = fg_declare_local(fg, pr->s, pr->type);
            if (sv->numtype) {
                str_addf(&fg->body, "    if (lm_argc > %d && !lm2_is_missing(lm_argv[%d])) {\n        %s = lm_as_num(lm_argv[%d]);\n    } else {\n", idx, idx, sv->cvar, idx);
                if (pr->b) {
                    char* nv = gen_num(fg, pr->b);
                    if (nv) str_addf(&fg->body, "        %s = %s;\n", sv->cvar, nv);
                    else {
                        char* dv = gen_val(fg, pr->b);
                        str_addf(&fg->body, "        %s = lm_as_num(%s);\n", sv->cvar, dv);
                    }
                } else {
                    str_addf(&fg->body, "        %s = 0;\n", sv->cvar);
                }
                str_add(&fg->body, "    }\n");
            } else {
                str_addf(&fg->body, "    if (lm_argc > %d && !lm2_is_missing(lm_argv[%d])) {\n", idx, idx);
                if (sv->direct) str_addf(&fg->body, "        %s = lm_argv[%d];\n    } else {\n", sv->cvar, idx);
                else str_addf(&fg->body, "        %s = lm2_cell(lm_argv[%d]);\n    } else {\n", sv->cvar, idx);
                if (pr->b) {
                    char* dv = gen_val(fg, pr->b);
                    if (sv->direct) str_addf(&fg->body, "        %s = %s;\n", sv->cvar, dv);
                    else str_addf(&fg->body, "        %s = lm2_cell(%s);\n", sv->cvar, dv);
                } else {
                    if (sv->direct) str_addf(&fg->body, "        %s = lm_null();\n", sv->cvar);
                    else str_addf(&fg->body, "        %s = lm2_cell(lm_null());\n", sv->cvar);
                }
                str_add(&fg->body, "    }\n");
            }
            idx++;
        }
    }
    if (fg->is_main) {
        int g;
        for (g = 0; g < cg->prog->nglobals; g++) str_addf(&fg->body, "    %s = lm_null();\n", c_ident("g_", cg->prog->globals[g]));
    }
    {
        int hasdef = 0;
        int start_depth = fg->try_depth;
        if (fnNode->a) hasdef = node_has_defer(fnNode->a);
        else { int q; for (q = 0; q < fnNode->n; q++) if (node_has_defer(fnNode->items[q])) hasdef = 1; }
        fg->implicit_try = hasdef;
        if (hasdef) {
            fg->try_depth++;
            str_add(&fg->body, "    { Lm2Try lm_tr_r; if (setjmp(lm_tr_r.jb) == 0) { lm2_try_push(&lm_tr_r);\n");
        }
        if (!fnNode->a) gen_block(fg, fnNode->items, fnNode->n);
        else if (fnNode->a->kind == N_BLOCK) gen_block(fg, fnNode->a->items, fnNode->a->n);
        else gen_stmt(fg, fnNode->a);
        fg->try_depth = start_depth;
        if (hasdef) {
            str_add(&fg->body, "        lm2_try_pop();\n");
            emit_defers(fg);
            str_add(&fg->body, "        lm2_frame_leave(&lm_fr); return lm_null();\n    } else {\n        LmValue lm_ex = lm2_take_thrown();\n");
            emit_defers(fg);
            str_add(&fg->body, "        lm2_frame_leave(&lm_fr);\n        lm2_rethrow(lm_ex);\n        return lm_null();\n    } }\n");
        } else {
            emit_defers(fg);
            str_add(&fg->body, "    lm2_frame_leave(&lm_fr);\n    return lm_null();\n");
        }
    }
}

static void emit_function(Codegen* cg, FuncGen* fg) {
    Str def;
    str_init(&def);
    str_addf(&def, "static LmValue %s(int lm_argc, LmValue* lm_argv, LmValue lm_env) {\n", fg->cname);
    str_add(&def, "    (void)lm_env; (void)lm_argc; (void)lm_argv;\n");
    str_add(&def, "    Lm2Frame lm_fr; lm2_frame_enter(&lm_fr, ");
    str_add(&def, c_quote(fg->name));
    str_add(&def, ", \"\", 0);\n");
    if (fg->decls.d) str_add(&def, fg->decls.d);
    if (fg->body.d) str_add(&def, fg->body.d);
    str_add(&def, "}\n\n");
    str_addf(&cg->protos, "static LmValue %s(int lm_argc, LmValue* lm_argv, LmValue lm_env);\n", fg->cname);
    str_add(&cg->funcs, def.d);
}

char* compile_lambda_expr(FuncGen* outer, Node* lam) {
    Codegen* cg = outer->cg;
    int id = cg->lambda_id++;
    char cname[40];
    FuncGen lf;
    int arity = 0, i;
    char* env;
    char* t;
    memset(&lf, 0, sizeof(lf));
    sprintf(cname, "lm_lambda_%d", id);
    for (i = 0; i < lam->n; i++) if (!lam->items[i]->flag) arity++;
    fill_funcgen(cg, &lf, lam, cname, "<task>", outer, 0);
    emit_function(cg, &lf);
    env = fg_temp(outer);
    if (lf.ncaps > 0) {
        char* arr = fg_temp_array(outer, "LmValue", "c", lf.ncaps);
        char* kn = fg_temp_array(outer, "const char*", "k", lf.ncaps);
        for (i = 0; i < lf.ncaps; i++) {
            str_addf(&outer->body, "    %s[%d] = %s;\n", arr, i, lf.cap_exprs[i]);
            str_addf(&outer->body, "    %s[%d] = %s;\n", kn, i, c_quote(lf.cap_names[i]));
        }
        str_addf(&outer->body, "    %s = lm2_env_new(%d, %s, %s);\n", env, lf.ncaps, kn, arr);
    } else {
        str_addf(&outer->body, "    %s = lm2_env_new(0, NULL, NULL);\n", env);
    }
    t = fg_temp(outer);
    str_addf(&outer->body, "    %s = lm2_lambda_new(%s, %d, %s);\n", t, lf.cname, arity, env);
    return t;
}

void gen_program(Codegen* cg, Str* out) {
    Program* prog = cg->prog;
    int i;
    str_init(&cg->funcs);
    str_init(&cg->protos);
    str_init(&cg->cdefs);
    for (i = 0; i < prog->nglobals; i++) str_addf(&cg->cdefs, "static LmValue %s;\n", c_ident("g_", prog->globals[i]));
    for (i = 0; i < prog->naliases; i++) str_addf(&cg->cdefs, "static LmValue %s;\n", c_ident("g_alias_", prog->aliases[i].name));
    for (i = 0; i < prog->nfuncs; i++) {
        FuncDef* fd = &prog->funcs[i];
        FuncGen fg;
        memset(&fg, 0, sizeof(fg));
        fill_funcgen(cg, &fg, fd->node, fd->cname, fd->name, NULL, strchr(fd->name, '.') ? 1 : 0);
        emit_function(cg, &fg);
    }
    {
        Node mainfn;
        FuncGen mf;
        memset(&mainfn, 0, sizeof(mainfn));
        memset(&mf, 0, sizeof(mf));
        mainfn.kind = N_BLOCK;
        mainfn.file = (char*)"<main>";
        mainfn.items = prog->stmts;
        mainfn.n = prog->nstmts;
        fill_funcgen(cg, &mf, &mainfn, "lm_main", "<main>", NULL, 0);
        emit_function(cg, &mf);
    }
    str_add(out, "/* Generated by Lumel 2.0.0 */\n");
    if (cg->cdefs.d) str_add(out, cg->cdefs.d);
    if (cg->protos.d) str_add(out, cg->protos.d);
    if (cg->funcs.d) str_add(out, cg->funcs.d);
    str_add(out, "#ifndef LM2_ENGINE_ENTRY\n#define LM2_ENGINE_ENTRY main\n#endif\nint LM2_ENGINE_ENTRY(int argc, char** argv) {\n    lm_set_args(argc, argv);\n    lm2_gc_init();\n    lm2_setup();\n");
    for (i = 0; i < prog->nglobals; i++) str_addf(out, "    lm2_gc_add_root(&%s, sizeof(LmValue));\n", c_ident("g_", prog->globals[i]));
    for (i = 0; i < prog->naliases; i++) str_addf(out, "    lm2_gc_add_root(&%s, sizeof(LmValue));\n", c_ident("g_alias_", prog->aliases[i].name));
    for (i = 0; i < prog->nfuncs; i++) {
        FuncDef* fd = &prog->funcs[i];
        char* dot = strchr(fd->name, '.');
        if (dot) {
            char* ty = xstrndup(fd->name, (size_t)(dot - fd->name));
            str_addf(out, "    lm2_register_method(%s, %s, lm2_fn_new(%s, %s, %d));\n", c_quote(ty), c_quote(dot + 1), fd->cname, c_quote(fd->name), fd->arity);
        }
    }
    for (i = 0; i < prog->naliases; i++) {
        AliasDef* ad = &prog->aliases[i];
        int n = 0, j;
        char* aname = c_ident("g_alias_", ad->name);
        int* fids = (int*)xmalloc(sizeof(int) * (size_t)(ad->nexports ? ad->nexports : 1));
        for (j = 0; j < ad->nexports; j++) {
            FuncDef* fd = pg_find_func(prog, ad->exports[j]);
            if (fd) fids[n++] = (int)(fd - prog->funcs);
        }
        if (n == 0) {
            str_addf(out, "    %s = lm2_record_from(0, NULL, NULL);\n", aname);
        } else {
            char ak[32], av[32];
            int id = cg->temp_id++;
            sprintf(ak, "ak%d", id);
            sprintf(av, "av%d", id);
            str_addf(out, "    {\n        static const char* %s[%d] = {", ak, n);
            for (j = 0; j < n; j++) str_addf(out, "%s%s", j ? ", " : "", c_quote(prog->funcs[fids[j]].name));
            str_add(out, "};\n");
            str_addf(out, "        LmValue %s[%d];\n", av, n);
            for (j = 0; j < n; j++) {
                FuncDef* fd = &prog->funcs[fids[j]];
                str_addf(out, "        %s[%d] = lm2_fn_new(%s, %s, %d);\n", av, j, fd->cname, c_quote(fd->name), fd->arity);
            }
            str_addf(out, "        %s = lm2_record_from(%d, %s, %s);\n    }\n", aname, n, ak, av);
        }
    }
    str_add(out, "    (void)lm_main(0, NULL, lm_null());\n    return 0;\n}\n");
}
