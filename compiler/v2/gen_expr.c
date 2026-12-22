#include "lumel2.h"

static int alias_index(Program* prog, const char* name) {
    int i;
    for (i = 0; i < prog->naliases; i++) if (strcmp(prog->aliases[i].name, name) == 0) return i;
    return -1;
}
static int has_var_like(FuncGen* fg, const char* name) {
    char* c = resolve_cell(fg, name);
    if (c) { free(c); return 1; }
    if (pg_is_global(fg->cg->prog, name)) return 1;
    if (alias_index(fg->cg->prog, name) >= 0) return 1;
    return 0;
}
static char* new_temp(FuncGen* fg) { return fg_temp(fg); }
static char** eval_args_ordered(FuncGen* fg, Node* call) {
    char** vals = (char**)xmalloc(sizeof(char*) * (size_t)(call->n ? call->n : 1));
    int i;
    for (i = 0; i < call->n; i++) vals[i] = gen_val(fg, call->items[i]);
    return vals;
}
static char* array_from(FuncGen* fg, char** vals, int n) {
    char* arr = fg_temp_array(fg, "LmValue", "a", n);
    int i;
    for (i = 0; i < n; i++) str_addf(&fg->body, "    %s[%d] = %s;\n", arr, i, vals[i]);
    return arr;
}
static int find_param_index(char** names, int n, const char* name) {
    int i;
    for (i = 0; i < n; i++) if (names[i] && strcmp(names[i], name) == 0) return i;
    return -1;
}
/* Maps call arguments to parameter slots. Returns number of slots needed. */
static int map_args(FuncGen* fg, Node* call, char** pnames, int nparams, int variadic, int require_all, int** slots_out) {
    int* slots = (int*)xmalloc(sizeof(int) * (size_t)(call->n ? call->n : 1));
    int* used = (int*)calloc((size_t)(nparams + 1), sizeof(int));
    int nslots = 0, posnext = 0, extra = 0, i;
    for (i = 0; i < call->n; i++) {
        int slot = -1;
        if (call->names[i]) {
            int j = find_param_index(pnames, nparams, call->names[i]);
            if (j < 0) c_error(call->file, call->line, call->col, "there is no value named '%s' here.", call->names[i]);
            if (used[j]) c_error(call->file, call->line, call->col, "the value '%s' is given twice.", call->names[i]);
            slot = j;
            used[j] = 1;
        } else if (posnext < nparams) {
            while (posnext < nparams && used[posnext]) posnext++;
            if (posnext >= nparams) {
                if (variadic) { slot = nparams + extra++; }
                else c_error(call->file, call->line, call->col, "too many values for this call.");
            } else {
                slot = posnext;
                used[slot] = 1;
                posnext++;
            }
        } else if (variadic) {
            slot = nparams + extra++;
        } else {
            c_error(call->file, call->line, call->col, "too many values for this call.");
        }
        slots[i] = slot;
        if (slot + 1 > nslots) nslots = slot + 1;
    }
    if (require_all) {
        for (i = 0; i < nparams; i++) if (!used[i]) c_error(call->file, call->line, call->col, "a value is still needed here.");
    }
    *slots_out = slots;
    return nslots;
}

static void build_user_args(FuncGen* fg, Node* call, FuncDef* fd, char** arrOut, int* argcOut) {
    Program* prog = fg->cg->prog;
    int nparams = fd->node->n;
    int fixed = fd->arity;
    char** pnames = (char**)xmalloc(sizeof(char*) * (size_t)(nparams ? nparams : 1));
    int* slots;
    int nslots, i;
    char** vals;
    char* arr = NULL;
    for (i = 0; i < nparams; i++) pnames[i] = fd->node->items[i]->s;
    nslots = map_args(fg, call, pnames, fixed, fd->variadic, 0, &slots);
    vals = eval_args_ordered(fg, call);
    if (nslots > 0) {
        arr = fg_temp_array(fg, "LmValue", "a", nslots);
        for (i = 0; i < nslots; i++) str_addf(&fg->body, "    %s[%d] = lm2_missing();\n", arr, i);
        for (i = 0; i < call->n; i++) str_addf(&fg->body, "    %s[%d] = %s;\n", arr, slots[i], vals[i]);
    }
    (void)prog;
    *arrOut = arr;
    *argcOut = nslots;
}

static char* enum_variant_value(FuncGen* fg, const char* type, const char* variant) {
    Program* prog = fg->cg->prog;
    int ei = pg_find_enum(prog, type);
    int vi, i;
    EnumDef* ed;
    if (ei < 0) c_error("?", 0, 0, "unknown enum %s.", type);
    ed = &prog->enums[ei];
    vi = -1;
    for (i = 0; i < ed->nvariants; i++) if (strcmp(ed->variants[i].name, variant) == 0) vi = i;
    if (vi < 0) c_error("?", 0, 0, "enum %s has no variant %s.", type, variant);
    if (ed->variants[vi].nparams != 0) c_error("?", 0, 0, "%s.%s needs %d value(s).", type, variant, ed->variants[vi].nparams);
    {
        char* t = new_temp(fg);
        str_addf(&fg->body, "    %s = lm2_enum_unit(%s, %s);\n", t, c_quote(type), c_quote(variant));
        return t;
    }
}
static char* emit_enum_call(FuncGen* fg, const char* type, const char* variant, Node* call) {
    Program* prog = fg->cg->prog;
    int ei = pg_find_enum(prog, type);
    int vi = -1, i, nslots;
    EnumDef* ed;
    VariantDef* vd;
    int* slots;
    char** vals;
    char* t = new_temp(fg);
    if (ei < 0) c_error(call->file, call->line, call->col, "unknown enum %s.", type);
    ed = &prog->enums[ei];
    for (i = 0; i < ed->nvariants; i++) if (strcmp(ed->variants[i].name, variant) == 0) vi = i;
    if (vi < 0) c_error(call->file, call->line, call->col, "enum %s has no variant %s.", type, variant);
    vd = &ed->variants[vi];
    if (vd->nparams == 0) {
        if (call->n != 0) c_error(call->file, call->line, call->col, "%s.%s takes no values.", type, variant);
        str_addf(&fg->body, "    %s = lm2_enum_unit(%s, %s);\n", t, c_quote(type), c_quote(variant));
        return t;
    }
    nslots = map_args(fg, call, vd->params, vd->nparams, 0, 1, &slots);
    vals = eval_args_ordered(fg, call);
    {
        char* arr = fg_temp_array(fg, "LmValue", "a", nslots);
        for (i = 0; i < call->n; i++) str_addf(&fg->body, "    %s[%d] = %s;\n", arr, slots[i], vals[i]);
        str_addf(&fg->body, "    %s = lm2_enum_make(%s, %s, %d, %s);\n", t, c_quote(type), c_quote(variant), nslots, arr);
    }
    return t;
}
static char* emit_struct_make(FuncGen* fg, StructDef* sd, Node* call, int literal) {
    int nf = sd->nfields, i;
    int* slots = (int*)xmalloc(sizeof(int) * (size_t)(call->n ? call->n : 1));
    int* used = (int*)calloc((size_t)(nf + 1), sizeof(int));
    char** vals;
    char* keys;
    char* varr;
    char* t = new_temp(fg);
    for (i = 0; i < call->n; i++) {
        const char* nm = literal ? call->names[i] : (call->names[i] ? call->names[i] : NULL);
        int j;
        if (!nm) {
            j = i;
            if (j >= nf) c_error(call->file, call->line, call->col, "%s has only %d field(s).", sd->name, nf);
        } else {
            j = -1;
            {
                int k;
                for (k = 0; k < nf; k++) if (strcmp(sd->fields[k].name, nm) == 0) j = k;
            }
            if (j < 0) c_error(call->file, call->line, call->col, "%s has no field named '%s'.", sd->name, nm);
        }
        if (used[j]) c_error(call->file, call->line, call->col, "field '%s' is given twice.", sd->fields[j].name);
        used[j] = 1;
        slots[i] = j;
    }
    for (i = 0; i < nf; i++) if (!used[i]) c_error(call->file, call->line, call->col, "%s needs a value for field '%s'.", sd->name, sd->fields[i].name);
    vals = eval_args_ordered(fg, call);
    keys = fg_temp_array(fg, "const char*", "k", nf);
    varr = fg_temp_array(fg, "LmValue", "a", nf);
    for (i = 0; i < call->n; i++) str_addf(&fg->body, "    %s[%d] = %s;\n", varr, slots[i], vals[i]);
    for (i = 0; i < nf; i++) str_addf(&fg->body, "    %s[%d] = %s;\n", keys, i, c_quote(sd->fields[i].name));
    str_addf(&fg->body, "    %s = lm2_struct_new(%s, %d, %s, %s);\n", t, c_quote(sd->name), nf, keys, varr);
    return t;
}

static FuncDef* find_named_method(FuncGen* fg, Node* e) {
    Program* prog = fg->cg->prog;
    FuncDef* single = NULL;
    FuncDef* typed = NULL;
    int count = 0, i;
    char* want = NULL;
    if (e->a->kind == N_VAR) {
        const char* ty = fg_var_type(fg, e->a->s);
        if (ty && ty[0]) {
            size_t l = strlen(ty);
            want = xstrdup(ty);
            if (l && want[l - 1] == '?') want[l - 1] = 0;
        }
    }
    for (i = 0; i < prog->nfuncs; i++) {
        FuncDef* fd = &prog->funcs[i];
        const char* dot = strchr(fd->name, '.');
        size_t wl = want ? strlen(want) : 0;
        if (!dot) continue;
        if (strcmp(dot + 1, e->s) != 0) continue;
        count++;
        if (want && (size_t)(dot - fd->name) == wl && strncmp(fd->name, want, wl) == 0) typed = fd;
        else single = fd;
    }
    if (want && typed) return typed;
    if (count == 1) return single ? single : typed;
    if (count == 0) c_error(e->file, e->line, e->col, "I cannot find a method named '%s' that takes named values.", e->s);
    c_error(e->file, e->line, e->col, "the method '%s' is not unique. Add a type annotation to the value.", e->s);
    return NULL;
}

static char* gen_spawn(FuncGen* fg, Node* e) {
    Node* inner = e->a;
    char* t = new_temp(fg);
    char* fnv = NULL;
    char* arr = NULL;
    int argc = 0, i;
    if (inner->kind == N_CALL) {
        Node* callee = inner->a;
        if (callee->kind == N_VAR) {
            const char* name = callee->s;
            FuncDef* fd;
            if (!has_var_like(fg, name) && pg_find_struct(fg->cg->prog, name) < 0 && (fd = pg_find_func(fg->cg->prog, name)) != NULL) {
                build_user_args(fg, inner, fd, &arr, &argc);
                fnv = (char*)xmalloc(strlen(fd->cname) + 80);
                sprintf(fnv, "lm2_fn_new(%s, %s, %d)", fd->cname, c_quote(fd->name), fd->arity);
            } else if (!has_var_like(fg, name)) {
                c_error(inner->file, inner->line, inner->col, "spawn needs one of your tasks or a task value.");
            } else {
                char** vals;
                fnv = gen_val(fg, callee);
                vals = eval_args_ordered(fg, inner);
                arr = array_from(fg, vals, inner->n);
                argc = inner->n;
            }
        } else {
            char** vals;
            fnv = gen_val(fg, callee);
            vals = eval_args_ordered(fg, inner);
            arr = array_from(fg, vals, inner->n);
            argc = inner->n;
        }
        (void)i;
        str_addf(&fg->body, "    %s = lm2_spawn(%s, %d, %s);\n", t, fnv, argc, argc ? arr : "NULL");
        return t;
    }
    fnv = gen_val(fg, inner);
    str_addf(&fg->body, "    %s = lm2_spawn(%s, 0, NULL);\n", t, fnv);
    return t;
}

static char* gen_call(FuncGen* fg, Node* e) {
    Program* prog = fg->cg->prog;
    Node* callee = e->a;
    if (callee->kind == N_VAR) {
        const char* name = callee->s;
        if (has_var_like(fg, name)) {
            char* fv = gen_val(fg, callee);
            char** vals = eval_args_ordered(fg, e);
            char* arr = array_from(fg, vals, e->n);
            char* t = new_temp(fg);
            str_addf(&fg->body, "    %s = lm2_call(%s, %d, %s);\n", t, fv, e->n, e->n ? arr : "NULL");
            return t;
        }
        {
            int si = pg_find_struct(prog, name);
            if (si >= 0) return emit_struct_make(fg, &prog->structs[si], e, 0);
        }
        {
            FuncDef* fd = pg_find_func(prog, name);
            if (fd) {
                char* arr;
                int argc;
                char* t = new_temp(fg);
                build_user_args(fg, e, fd, &arr, &argc);
                str_addf(&fg->body, "    %s = %s(%d, %s, lm_null());\n", t, fd->cname, argc, argc ? arr : "NULL");
                return t;
            }
        }
        if (is_builtin_name(name)) {
            char** vals;
            char* arr;
            char* t = new_temp(fg);
            for (int k = 0; k < e->n; k++) {
                if (e->names[k]) c_error(e->file, e->line, e->col, "named values do not work with built-in tasks.");
            }
            if (!strcmp(name, "put") && e->n == 3 && e->items[1]->kind == N_STR) {
                char* rec = gen_val(fg, e->items[0]);
                char* val = gen_val(fg, e->items[2]);
                char* q = c_quote(e->items[1]->s);
                str_addf(&fg->body, "    %s = lm2_builtin_put_c(%s, %s, %s);\n", t, rec, q, val);
                free(q);
                return t;
            }
            vals = eval_args_ordered(fg, e);
            arr = array_from(fg, vals, e->n);
            {
                char* qn = c_quote(name);
                str_addf(&fg->body, "    %s = lm2_builtin(%s, %d, %s);\n", t, qn, e->n, e->n ? arr : "NULL");
                free(qn);
            }
            return t;
        }
        c_error(e->file, e->line, e->col, "I do not know a task called '%s'.", name);
    }
    {
        char* fv = gen_val(fg, callee);
        char** vals;
        char* arr;
        char* t = new_temp(fg);
        for (int k = 0; k < e->n; k++) {
            if (e->names[k]) c_error(e->file, e->line, e->col, "named values only work on tasks that are known by name.");
        }
        vals = eval_args_ordered(fg, e);
        arr = array_from(fg, vals, e->n);
        str_addf(&fg->body, "    %s = lm2_call(%s, %d, %s);\n", t, fv, e->n, e->n ? arr : "NULL");
        return t;
    }
}

/* Statically numeric expressions: returns a C double expression, or NULL.
 * Only inline, side-effect-free code is emitted here; numeric `number`
 * locals and `for` range counters stay as raw C doubles. */
char* gen_num(FuncGen* fg, Node* e) {
    if (!e) return NULL;
    switch (e->kind) {
    case N_NUM: {
        if (e->flag != 0) return NULL;
        {
            char* out = (char*)xmalloc(strlen(e->s) + 16);
            sprintf(out, "((double)(%s))", e->s);
            return out;
        }
    }
    case N_VAR: {
        ScopeVar* own = scope_find_own(fg, e->s);
        if (own && own->cvar && own->direct && own->numtype) return xstrdup(own->cvar);
        return NULL;
    }
    case N_UNARY: {
        if (strcmp(e->s, "-") == 0) {
            char* a = gen_num(fg, e->a);
            if (a) {
                char* out = (char*)xmalloc(strlen(a) + 12);
                sprintf(out, "(-(%s))", a);
                return out;
            }
        }
        return NULL;
    }
    case N_BINARY: {
        const char* op = e->s;
        char* a;
        char* b;
        if (strcmp(op, "+") && strcmp(op, "-") && strcmp(op, "*") && strcmp(op, "/") && strcmp(op, "%")) return NULL;
        a = gen_num(fg, e->a);
        if (!a) return NULL;
        b = gen_num(fg, e->b);
        if (!b) return NULL;
        {
            char* out = (char*)xmalloc(strlen(a) + strlen(b) + 40);
            if (strcmp(op, "/") == 0) sprintf(out, "lm2_num_div(%s, %s)", a, b);
            else if (strcmp(op, "%") == 0) sprintf(out, "lm2_num_mod(%s, %s)", a, b);
            else sprintf(out, "((%s) %s (%s))", a, op, b);
            return out;
        }
    }
    default:
        return NULL;
    }
}

/* Inline C truth test for simple numeric/comparison conditions; NULL if the
 * general path is needed (which preserves short-circuit evaluation). */
char* gen_cond_c(FuncGen* fg, Node* e) {
    if (!e) return NULL;
    if (e->kind == N_BOOL) return xstrdup(e->num != 0 ? "1" : "0");
    if (e->kind == N_UNARY && strcmp(e->s, "not") == 0) {
        char* a = gen_cond_c(fg, e->a);
        if (!a) return NULL;
        {
            char* out = (char*)xmalloc(strlen(a) + 8);
            sprintf(out, "(!(%s))", a);
            return out;
        }
    }
    if (e->kind == N_BINARY) {
        const char* op = e->s;
        if (strcmp(op, "and") == 0 || strcmp(op, "or") == 0) {
            char* a = gen_cond_c(fg, e->a);
            char* b;
            if (!a) return NULL;
            b = gen_cond_c(fg, e->b);
            if (!b) return NULL;
            {
                char* out = (char*)xmalloc(strlen(a) + strlen(b) + 12);
                sprintf(out, "((%s) %s (%s))", a, strcmp(op, "and") == 0 ? "&&" : "||", b);
                return out;
            }
        }
        if (strcmp(op, "==") == 0 || strcmp(op, "!=") == 0 || strcmp(op, "<") == 0 || strcmp(op, "<=") == 0 || strcmp(op, ">") == 0 || strcmp(op, ">=") == 0) {
            char* a = gen_num(fg, e->a);
            char* b;
            if (!a) return NULL;
            b = gen_num(fg, e->b);
            if (!b) return NULL;
            {
                char* out = (char*)xmalloc(strlen(a) + strlen(b) + 12);
                sprintf(out, "((%s) %s (%s))", a, op, b);
                return out;
            }
        }
    }
    {
        char* n = gen_num(fg, e);
        if (n) {
            char* out = (char*)xmalloc(strlen(n) + 12);
            sprintf(out, "((%s) != 0.0)", n);
            return out;
        }
    }
    return NULL;
}

char* gen_expr(FuncGen* fg, Node* e) {
    Program* prog = fg->cg->prog;
    if (!e) return xstrdup("lm_null()");
    switch (e->kind) {
    case N_NUM: {
        char* s;
        if (e->flag == 1) { s = (char*)xmalloc(strlen(e->s) + 40); sprintf(s, "lm2_dec_parse_text(%s)", c_quote(e->s)); return s; }
        if (e->flag == 2) { s = (char*)xmalloc(strlen(e->s) + 40); sprintf(s, "lm2_big_parse_text(%s)", c_quote(e->s)); return s; }
        s = (char*)xmalloc(strlen(e->s) + 40);
        sprintf(s, "lm_num((double)(%s))", e->s);
        return s;
    }
    case N_STR: {
        char* q = c_quote(e->s);
        char* s = (char*)xmalloc(strlen(q) + 32);
        /* Text values are immutable, so a literal can point at the C string
         * constant instead of allocating a copy every time it is evaluated. */
        sprintf(s, "lm2_text_const(%s)", q);
        free(q);
        return s;
    }
    case N_BOOL: return xstrdup(e->num != 0 ? "lm_bool(1)" : "lm_bool(0)");
    case N_NULL: return xstrdup("lm_null()");
    case N_VAR: {
        ScopeVar* own = scope_find_own(fg, e->s);
        if (own && own->cvar && own->direct) {
            if (own->numtype) {
                Str nb;
                str_init(&nb);
                str_addf(&nb, "lm_num(%s)", own->cvar);
                return nb.d;
            }
            return xstrdup(own->cvar);
        }
        {
        char* cell = resolve_cell(fg, e->s);
        if (cell) {
            Str b;
            str_init(&b);
            str_addf(&b, "lm2_cell_get(%s)", cell);
            return b.d;
        }
        }
        if (pg_is_global(prog, e->s)) return c_ident("g_", e->s);
        if (alias_index(prog, e->s) >= 0) return c_ident("g_alias_", e->s);
        {
            FuncDef* fd = pg_find_func(prog, e->s);
            if (fd) {
                Str b;
                str_init(&b);
                str_addf(&b, "lm2_fn_new(%s, %s, %d)", fd->cname, c_quote(fd->name), fd->arity);
                return b.d;
            }
        }
        if (is_builtin_name(e->s)) c_error(e->file, e->line, e->col, "'%s' is a built-in task. Call it with (...).", e->s);
        if (pg_find_struct(prog, e->s) >= 0 || pg_find_enum(prog, e->s) >= 0) c_error(e->file, e->line, e->col, "'%s' is a type. Use it to make a value.", e->s);
        c_error(e->file, e->line, e->col, "I cannot find the value '%s'.", e->s);
        return NULL;
    }
    case N_LIST: {
        char* t = new_temp(fg);
        int i;
        str_addf(&fg->body, "    %s = lm_list_new();\n", t);
        for (i = 0; i < e->n; i++) {
            char* v = gen_val(fg, e->items[i]);
            str_addf(&fg->body, "    %s = lm_append(%s, %s);\n", t, t, v);
        }
        return t;
    }
    case N_SETLIT: {
        char* t = new_temp(fg);
        int i;
        str_addf(&fg->body, "    %s = lm2_set_new();\n", t);
        for (i = 0; i < e->n; i++) {
            char* v = gen_val(fg, e->items[i]);
            str_addf(&fg->body, "    %s = lm2_set_add(%s, %s);\n", t, t, v);
        }
        return t;
    }
    case N_TUPLE: {
        char** vals = (char**)xmalloc(sizeof(char*) * (size_t)(e->n ? e->n : 1));
        char* arr;
        char* t = new_temp(fg);
        char** none = eval_args_ordered(fg, e);
        int i;
        for (i = 0; i < e->n; i++) vals[i] = none[i];
        if (e->n == 0) {
            str_addf(&fg->body, "    %s = lm2_tuple_from(0, NULL);\n", t);
            return t;
        }
        arr = array_from(fg, vals, e->n);
        str_addf(&fg->body, "    %s = lm2_tuple_from(%d, %s);\n", t, e->n, arr);
        return t;
    }
    case N_RECORD: {
        char** vals = eval_args_ordered(fg, e);
        char* keys;
        char* arr;
        char* t = new_temp(fg);
        int i;
        if (e->n == 0) {
            str_addf(&fg->body, "    %s = lm2_record_lit(0, NULL, NULL);\n", t);
            return t;
        }
        keys = fg_temp_array(fg, "const char*", "k", e->n);
        arr = array_from(fg, vals, e->n);
        for (i = 0; i < e->n; i++) str_addf(&fg->body, "    %s[%d] = %s;\n", keys, i, c_quote(e->names[i]));
        str_addf(&fg->body, "    %s = lm2_record_lit(%d, %s, %s);\n", t, e->n, keys, arr);
        return t;
    }
    case N_STRUCTLIT: {
        int si = pg_find_struct(prog, e->s);
        if (si < 0) c_error(e->file, e->line, e->col, "I do not know a struct called '%s'.", e->s);
        return emit_struct_make(fg, &prog->structs[si], e, 1);
    }
    case N_UNARY: {
        if (strcmp(e->s, "-") == 0) {
            char* n = gen_num(fg, e->a);
            if (n) {
                Str b;
                str_init(&b);
                str_addf(&b, "lm_num((-((%s))))", n);
                return b.d;
            }
        }
        {
            char* a = gen_val(fg, e->a);
            char* t = new_temp(fg);
            if (strcmp(e->s, "-") == 0) str_addf(&fg->body, "    %s = lm2_neg(%s);\n", t, a);
            else str_addf(&fg->body, "    %s = lm2_not(%s);\n", t, a);
            return t;
        }
    }
    case N_BINARY: {
        const char* op = e->s;
        if (e->flag == 1 && strcmp(op, "+") == 0) {
            Node** leaves = NULL;
            Node** stack = NULL;
            int nl = 0, cap = 0, sp = 0, scap = 0, i;
            char* arr;
            char* t;
            /* Flatten the left-deep interpolation tree into one text build.
             * Both arrays grow as needed, so long interpolations never lose
             * parts. */
            scap = 16;
            stack = (Node**)xmalloc(sizeof(Node*) * (size_t)scap);
            stack[sp++] = e;
            while (sp > 0) {
                Node* cur = stack[--sp];
                if (cur->kind == N_BINARY && cur->flag == 1 && strcmp(cur->s, "+") == 0) {
                    if (sp + 2 > scap) {
                        while (scap < sp + 2) scap *= 2;
                        stack = (Node**)xrealloc(stack, sizeof(Node*) * (size_t)scap);
                    }
                    stack[sp++] = cur->b;
                    stack[sp++] = cur->a;
                } else {
                    if (nl >= cap) {
                        cap = cap ? cap * 2 : 8;
                        leaves = (Node**)xrealloc(leaves, sizeof(Node*) * (size_t)cap);
                    }
                    leaves[nl++] = cur;
                }
            }
            free(stack);
            arr = fg_temp_array(fg, "LmValue", "a", nl);
            for (i = 0; i < nl; i++) {
                Node* leaf = leaves[i];
                if (leaf->kind == N_STR) {
                    char* q = c_quote(leaf->s);
                    str_addf(&fg->body, "    %s[%d] = lm2_text_const(%s);\n", arr, i, q);
                    free(q);
                } else if (leaf->kind == N_TOSTR) {
                    char* v = gen_val(fg, leaf->a);
                    str_addf(&fg->body, "    %s[%d] = %s;\n", arr, i, v);
                } else {
                    char* v = gen_val(fg, leaf);
                    str_addf(&fg->body, "    %s[%d] = %s;\n", arr, i, v);
                }
            }
            free(leaves);
            t = new_temp(fg);
            str_addf(&fg->body, "    %s = lm2_concat(%d, %s);\n", t, nl, arr);
            return t;
        }
        if (strcmp(op, "and") == 0 || strcmp(op, "or") == 0) {
            char* av = gen_val(fg, e->a);
            char* t = new_temp(fg);
            if (strcmp(op, "and") == 0) {
                str_addf(&fg->body, "    %s = lm_bool(0);\n    if (lm_truth(%s)) {\n", t, av);
                {
                    char* bv = gen_val(fg, e->b);
                    str_addf(&fg->body, "        %s = lm_bool(lm_truth(%s));\n    }\n", t, bv);
                }
            } else {
                str_addf(&fg->body, "    %s = lm_bool(lm_truth(%s));\n    if (!lm_truth(%s)) {\n", t, av, t);
                {
                    char* bv = gen_val(fg, e->b);
                    str_addf(&fg->body, "        %s = lm_bool(lm_truth(%s));\n    }\n", t, bv);
                }
            }
            return t;
        }
        {
            char* na = gen_num(fg, e->a);
            char* nb = NULL;
            if (na) nb = gen_num(fg, e->b);
            if (na && nb) {
                Str b;
                str_init(&b);
                if (strcmp(op, "+") == 0 || strcmp(op, "-") == 0 || strcmp(op, "*") == 0) str_addf(&b, "lm_num(((%s) %s (%s)))", na, op, nb);
                else if (strcmp(op, "/") == 0) str_addf(&b, "lm_num(lm2_num_div(%s, %s))", na, nb);
                else if (strcmp(op, "%") == 0) str_addf(&b, "lm_num(lm2_num_mod(%s, %s))", na, nb);
                else if (strcmp(op, "==") == 0 || strcmp(op, "!=") == 0 || strcmp(op, "<") == 0 || strcmp(op, "<=") == 0 || strcmp(op, ">") == 0 || strcmp(op, ">=") == 0) str_addf(&b, "lm_bool((%s) %s (%s))", na, op, nb);
                else { na = NULL; }
                if (na) return b.d;
            }
            char* av = gen_val(fg, e->a);
            char* bv = gen_val(fg, e->b);
            char* t = new_temp(fg);
            if (strcmp(op, "+") == 0) str_addf(&fg->body, "    %s = lm2_add(%s, %s);\n", t, av, bv);
            else if (strcmp(op, "-") == 0) str_addf(&fg->body, "    %s = lm2_sub(%s, %s);\n", t, av, bv);
            else if (strcmp(op, "*") == 0) str_addf(&fg->body, "    %s = lm2_mul(%s, %s);\n", t, av, bv);
            else if (strcmp(op, "/") == 0) str_addf(&fg->body, "    %s = lm2_div(%s, %s);\n", t, av, bv);
            else if (strcmp(op, "%") == 0) str_addf(&fg->body, "    %s = lm2_mod(%s, %s);\n", t, av, bv);
            else if (strcmp(op, "==") == 0) str_addf(&fg->body, "    %s = lm_bool(lm2_equal(%s, %s));\n", t, av, bv);
            else if (strcmp(op, "!=") == 0) str_addf(&fg->body, "    %s = lm_bool(!lm2_equal(%s, %s));\n", t, av, bv);
            else if (strcmp(op, "<") == 0) str_addf(&fg->body, "    %s = lm_bool(lm_cmp(%s, %s) < 0);\n", t, av, bv);
            else if (strcmp(op, "<=") == 0) str_addf(&fg->body, "    %s = lm_bool(lm_cmp(%s, %s) <= 0);\n", t, av, bv);
            else if (strcmp(op, ">") == 0) str_addf(&fg->body, "    %s = lm_bool(lm_cmp(%s, %s) > 0);\n", t, av, bv);
            else if (strcmp(op, ">=") == 0) str_addf(&fg->body, "    %s = lm_bool(lm_cmp(%s, %s) >= 0);\n", t, av, bv);
            else c_error(e->file, e->line, e->col, "unknown operator %s.", op);
            return t;
        }
    }
    case N_INDEX: {
        char* b = gen_val(fg, e->a);
        char* i = gen_val(fg, e->b);
        char* t = new_temp(fg);
        str_addf(&fg->body, "    %s = lm2_index(%s, %s);\n", t, b, i);
        return t;
    }
    case N_FIELD: {
        if (e->a->kind == N_VAR && !has_var_like(fg, e->a->s) && pg_find_enum(prog, e->a->s) >= 0) {
            return enum_variant_value(fg, e->a->s, e->s);
        }
        {
            char* b = gen_val(fg, e->a);
            char* t = new_temp(fg);
            str_addf(&fg->body, "    %s = lm2_field(%s, %s);\n", t, b, c_quote(e->s));
            return t;
        }
    }
    case N_CALL: return gen_call(fg, e);
    case N_METHOD: {
        if (e->a->kind == N_VAR && !has_var_like(fg, e->a->s) && pg_find_enum(prog, e->a->s) >= 0) {
            return emit_enum_call(fg, e->a->s, e->s, e);
        }
        {
            char* obj = gen_val(fg, e->a);
            char** vals;
            char* arr;
            char* t = new_temp(fg);
            int i, any_named = 0;
            for (i = 0; i < e->n; i++) if (e->names[i]) any_named = 1;
            if (any_named) {
                FuncDef* fd = find_named_method(fg, e);
                int nparams = fd->node->n;
                char** pnames = (char**)xmalloc(sizeof(char*) * (size_t)(nparams ? nparams : 1));
                int* slots;
                int nslots;
                for (i = 0; i < nparams; i++) pnames[i] = fd->node->items[i]->s;
                nslots = map_args(fg, e, pnames, fd->arity, fd->variadic, 0, &slots);
                vals = eval_args_ordered(fg, e);
                arr = fg_temp_array(fg, "LmValue", "a", nslots);
                for (i = 0; i < nslots; i++) str_addf(&fg->body, "    %s[%d] = lm2_missing();\n", arr, i);
                for (i = 0; i < e->n; i++) str_addf(&fg->body, "    %s[%d] = %s;\n", arr, slots[i], vals[i]);
                str_addf(&fg->body, "    %s = lm2_call_method(%s, %s, %d, %s);\n", t, obj, c_quote(e->s), nslots, nslots ? arr : "NULL");
                return t;
            }
            vals = eval_args_ordered(fg, e);
            arr = array_from(fg, vals, e->n);
            str_addf(&fg->body, "    %s = lm2_call_method(%s, %s, %d, %s);\n", t, obj, c_quote(e->s), e->n, e->n ? arr : "NULL");
            return t;
        }
    }
    case N_LAMBDA: return compile_lambda_expr(fg, e);
    case N_IFEXPR: {
        char* c = gen_val(fg, e->a);
        char* t = new_temp(fg);
        char* bv;
        char* ev;
        str_addf(&fg->body, "    if (lm_truth(%s)) {\n", c);
        bv = gen_val(fg, e->b);
        str_addf(&fg->body, "        %s = %s;\n    } else {\n", t, bv);
        ev = gen_val(fg, e->c);
        str_addf(&fg->body, "        %s = %s;\n    }\n", t, ev);
        return t;
    }
    case N_TOSTR: {
        char* a = gen_val(fg, e->a);
        char* s = (char*)xmalloc(strlen(a) + 32);
        sprintf(s, "lm_bi_text(%s)", a);
        return s;
    }
    case N_QUESTION: {
        char* a = gen_val(fg, e->a);
        char* t = new_temp(fg);
        str_addf(&fg->body, "    %s = lm2_try_unwrap(%s);\n", t, a);
        return t;
    }
    case N_SPAWN: return gen_spawn(fg, e);
    case N_AWAIT: {
        char* a = gen_val(fg, e->a);
        char* t = new_temp(fg);
        str_addf(&fg->body, "    %s = lm2_await(%s);\n", t, a);
        return t;
    }
    default:
        c_error(e->file, e->line, e->col, "internal error: unknown expression (%d).", e->kind);
        return NULL;
    }
}
