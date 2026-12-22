#include "lumel2.h"
Node* parse_unary(Parser* p);

static int skip_generic_types(Parser* p, const char* after) {
    int q = p->pos, depth = 0;
    if (!p_at(p, TK_OP, "<")) return 0;
    for (; q < p->tl.n; q++) {
        Tok* t = &p->tl.v[q];
        if (t->kind == TK_OP && !strcmp(t->text, "<")) depth++;
        else if (t->kind == TK_OP && !strcmp(t->text, ">")) {
            depth--;
            if (depth == 0) { q++; break; }
        } else if (t->kind == TK_ID) continue;
        else if (t->kind == TK_OP && (!strcmp(t->text, ",") || !strcmp(t->text, "?"))) continue;
        else return 0;
    }
    if (depth != 0 || q >= p->tl.n) return 0;
    if (p->tl.v[q].kind == TK_OP && strcmp(p->tl.v[q].text, after) == 0) { p->pos = q; return 1; }
    return 0;
}

static int tok_line(Parser* p) { return p->tl.v[p->pos < p->tl.n ? p->pos : p->tl.n - 1].line; }
static int tok_col(Parser* p) { return p->tl.v[p->pos < p->tl.n ? p->pos : p->tl.n - 1].col; }

static void append_item(Node* n, Node* item) {
    n->items = (Node**)xrealloc(n->items, sizeof(Node*) * (size_t)(n->n + 1));
    n->items[n->n++] = item;
}
static char* decode_escapes(const char* raw, size_t len) {
    Str b;
    size_t i;
    str_init(&b);
    for (i = 0; i < len; i++) {
        if (raw[i] == '\\' && i + 1 < len) {
            char c = raw[++i];
            if (c == 'n') str_addc(&b, '\n');
            else if (c == 't') str_addc(&b, '\t');
            else if (c == 'r') str_addc(&b, '\r');
            else if (c == '0') str_addc(&b, '\0');
            else if (c == '{') str_addc(&b, '{');
            else if (c == '}') str_addc(&b, '}');
            else str_addc(&b, c);
        } else {
            str_addc(&b, raw[i]);
        }
    }
    return b.d ? b.d : xstrdup("");
}
static Node* n_bin(const char* op, Node* a, Node* b, int line, int col, const char* file) {
    Node* n = node_new(N_BINARY, line, col, file, 0);
    n->s = xstrdup(op);
    n->a = a;
    n->b = b;
    return n;
}
static Node* n_concat(Node* a, Node* b, int line, int col, const char* file) {
    Node* n;
    if (!a) return b;
    if (!b) return a;
    n = n_bin("+", a, b, line, col, file);
    n->flag = 1; /* interpolated text: build once with lm2_concat */
    return n;
}
static Node* str_node(const char* s, int line, int col, const char* file) {
    Node* n = node_new(N_STR, line, col, file, 0);
    n->s = xstrdup(s);
    return n;
}
static Node* parse_interp(Parser* p, Tok* t) {
    const char* raw = t->text;
    size_t len = strlen(raw), i = 0;
    Str lit;
    Node* acc = NULL;
    str_init(&lit);
    while (i < len) {
        char c = raw[i];
        if (c == '\\' && i + 1 < len) {
            if (raw[i + 1] == 'n') str_addc(&lit, '\n');
            else if (raw[i + 1] == 't') str_addc(&lit, '\t');
            else if (raw[i + 1] == 'r') str_addc(&lit, '\r');
            else if (raw[i + 1] == '0') str_addc(&lit, '\0');
            else str_addc(&lit, raw[i + 1]);
            i += 2;
            continue;
        }
        if (c == '{' && i + 1 < len && raw[i + 1] == '{') { str_addc(&lit, '{'); i += 2; continue; }
        if (c == '}' && i + 1 < len && raw[i + 1] == '}') { str_addc(&lit, '}'); i += 2; continue; }
        if (c == '{') {
            long long jj = lm2_interp_close(raw, i);
            Node* inner = NULL;
            if (jj < 0 || !lm2_brace_looks_like_expr(raw, i, (size_t)jj)) {
                if (jj > 0) {
                    size_t k;
                    for (k = i; k <= (size_t)jj; k++) str_addc(&lit, raw[k]);
                    i = (size_t)jj + 1;
                } else {
                    str_addc(&lit, '{');
                    i++;
                }
                continue;
            }
            {
                size_t j = (size_t)jj;
                char* expr_src = xstrndup(raw + i + 1, j - (i + 1));
                int ok = 0;
                inner = pg_try_parse_expr(p->prog, expr_src, p->file, t->line, &ok);
                free(expr_src);
                if (!ok || !inner) {
                    size_t k;
                    for (k = i; k <= j; k++) str_addc(&lit, raw[k]);
                    i = j + 1;
                    continue;
                }
                if (lit.len > 0) {
                    char* part = xstrndup(lit.d, lit.len);
                    acc = n_concat(acc, str_node(part, t->line, t->col, p->file), t->line, t->col, p->file);
                    str_init(&lit);
                }
                {
                    Node* tos = node_new(N_TOSTR, t->line, t->col, p->file, 0);
                    tos->a = inner;
                    acc = n_concat(acc, tos, t->line, t->col, p->file);
                }
                i = j + 1;
                continue;
            }
        }
        str_addc(&lit, c);
        i++;
    }
    if (lit.len > 0 || !acc) {
        char* part = xstrndup(lit.d ? lit.d : "", lit.len);
        acc = n_concat(acc, str_node(part, t->line, t->col, p->file), t->line, t->col, p->file);
    }
    return acc;
}
static Node* make_string(Parser* p, Tok* t) {
    if (t->kind == TK_RAW) return str_node(t->text, t->line, t->col, p->file);
    return parse_interp(p, t);
}

static Node* parse_if_expr(Parser* p, int line, int col);
static Node* parse_lambda(Parser* p, int line, int col);

static Node* parse_primary(Parser* p) {
    Tok* t = &p->tl.v[p->pos];
    int line = t->line, col = t->col;
    if (t->kind == TK_NUM) {
        size_t len = strlen(t->text);
        Node* n = node_new(N_NUM, line, col, p->file, 0);
        if (len > 1 && (t->text[len - 1] == 'd' || t->text[len - 1] == 'n')) {
            n->flag = t->text[len - 1] == 'd' ? 1 : 2;
            n->s = xstrndup(t->text, len - 1);
        } else {
            n->s = xstrdup(t->text);
        }
        n->num = atof(n->s);
        p->pos++;
        return n;
    }
    if (t->kind == TK_STR || t->kind == TK_INTERP || t->kind == TK_RAW) {
        p->pos++;
        return make_string(p, t);
    }
    if (t->kind == TK_OP && !strcmp(t->text, "(")) {
        Node* first;
        p->pos++;
        if (p_eat(p, TK_OP, ")")) p_error(p, "an empty ( ) is not a value.");
        first = parse_expr(p);
        if (p_eat(p, TK_OP, ",")) {
            Node* tup = node_new(N_TUPLE, line, col, p->file, 0);
            append_item(tup, first);
            if (!p_at(p, TK_OP, ")")) {
                for (;;) {
                    append_item(tup, parse_expr(p));
                    if (!p_eat(p, TK_OP, ",")) break;
                    if (p_at(p, TK_OP, ")")) break;
                }
            }
            p_need(p, TK_OP, ")");
            return tup;
        }
        p_need(p, TK_OP, ")");
        return first;
    }
    if (t->kind == TK_OP && !strcmp(t->text, "[")) {
        Node* lst = node_new(N_LIST, line, col, p->file, 0);
        p->pos++;
        while (!p_at(p, TK_OP, "]") && !p_at(p, TK_EOF, NULL)) {
            append_item(lst, parse_expr(p));
            if (!p_eat(p, TK_OP, ",")) break;
        }
        p_need(p, TK_OP, "]");
        return lst;
    }
    if (t->kind == TK_OP && !strcmp(t->text, "{")) {
        int is_rec = 0;
        p->pos++;
        if (p_eat(p, TK_OP, "}")) return node_new(N_RECORD, line, col, p->file, 0);
        if ((p_at(p, TK_ID, NULL) || p_at(p, TK_STR, NULL)) && p->pos + 1 < p->tl.n && !strcmp(p->tl.v[p->pos + 1].text, ":")) is_rec = 1;
        if (is_rec) {
            Node* rec = node_new(N_RECORD, line, col, p->file, 0);
            while (!p_at(p, TK_OP, "}") && !p_at(p, TK_EOF, NULL)) {
                char* key;
                Node* val;
                if (p_at(p, TK_STR, NULL)) { Tok* kt = &p->tl.v[p->pos++]; key = decode_escapes(kt->text, strlen(kt->text)); }
                else key = xstrdup(p_need_id(p));
                p_need(p, TK_OP, ":");
                val = parse_expr(p);
                append_item(rec, val);
                rec->names = (char**)xrealloc(rec->names, sizeof(char*) * (size_t)rec->n);
                rec->names[rec->n - 1] = key;
                if (!p_eat(p, TK_OP, ",")) break;
            }
            p_need(p, TK_OP, "}");
            return rec;
        }
        {
            Node* setn = node_new(N_SETLIT, line, col, p->file, 0);
            while (!p_at(p, TK_OP, "}") && !p_at(p, TK_EOF, NULL)) {
                append_item(setn, parse_expr(p));
                if (!p_eat(p, TK_OP, ",")) break;
            }
            p_need(p, TK_OP, "}");
            return setn;
        }
    }
    if (t->kind == TK_ID) {
        char* name = xstrdup(t->text);
        p->pos++;
        if (!strcmp(name, "true") || !strcmp(name, "false")) {
            Node* n = node_new(N_BOOL, line, col, p->file, 0);
            n->num = !strcmp(name, "true") ? 1 : 0;
            return n;
        }
        if (!strcmp(name, "nothing")) return node_new(N_NULL, line, col, p->file, 0);
        if (!strcmp(name, "if")) return parse_if_expr(p, line, col);
        if (!strcmp(name, "task") && p_at(p, TK_OP, "(")) return parse_lambda(p, line, col);
        if (!strcmp(name, "not")) {
            Node* n = node_new(N_UNARY, line, col, p->file, 0);
            n->s = xstrdup("not");
            n->a = parse_unary(p);
            return n;
        }
        if (!strcmp(name, "spawn") || !strcmp(name, "async")) {
            Node* n = node_new(N_SPAWN, line, col, p->file, 0);
            n->s = xstrdup(name);
            n->a = parse_unary(p);
            return n;
        }
        if (!strcmp(name, "await")) {
            Node* n = node_new(N_AWAIT, line, col, p->file, 0);
            n->a = parse_unary(p);
            return n;
        }
        if (pg_find_struct(p->prog, name) >= 0 && (p_at(p, TK_OP, "{") || (p_at(p, TK_OP, "<") && skip_generic_types(p, "{")))) {
            Node* sl = node_new(N_STRUCTLIT, line, col, p->file, 0);
            sl->s = name;
            p->pos++;
            while (!p_at(p, TK_OP, "}") && !p_at(p, TK_EOF, NULL)) {
                char* key = xstrdup(p_need_id(p));
                p_need(p, TK_OP, ":");
                append_item(sl, parse_expr(p));
                sl->names = (char**)xrealloc(sl->names, sizeof(char*) * (size_t)sl->n);
                sl->names[sl->n - 1] = key;
                if (!p_eat(p, TK_OP, ",")) break;
            }
            p_need(p, TK_OP, "}");
            return sl;
        }
        {
            Node* n = node_new(N_VAR, line, col, p->file, 0);
            n->s = name;
            return n;
        }
    }
    p_error(p, "unexpected token '%s'.", t->kind == TK_EOF ? "end of file" : t->text);
    return NULL;
}

static void parse_args(Parser* p, Node* call) {
    p_need(p, TK_OP, "(");
    while (!p_at(p, TK_OP, ")") && !p_at(p, TK_EOF, NULL)) {
        char* kw = NULL;
        Node* val;
        if (p_at(p, TK_ID, NULL) && p->pos + 1 < p->tl.n && !strcmp(p->tl.v[p->pos + 1].text, ":") && p->tl.v[p->pos + 1].kind == TK_OP) {
            kw = xstrdup(p->tl.v[p->pos].text);
            p->pos += 2;
        }
        val = parse_expr(p);
        append_item(call, val);
        call->names = (char**)xrealloc(call->names, sizeof(char*) * (size_t)call->n);
        call->names[call->n - 1] = kw;
        if (!p_eat(p, TK_OP, ",")) break;
    }
    p_need(p, TK_OP, ")");
}
Node* parse_unary(Parser* p);
static Node* parse_postfix(Parser* p) {
    Node* e = parse_primary(p);
    for (;;) {
        if (p_at(p, TK_OP, "<") && skip_generic_types(p, "(")) continue;
        if (p_eat(p, TK_OP, "(")) {
            Node* call = node_new(N_CALL, e->line, e->col, e->file, 0);
            call->a = e;
            p->pos--;
            parse_args(p, call);
            e = call;
        } else if (p_eat(p, TK_OP, "[")) {
            Node* ix = node_new(N_INDEX, e->line, e->col, e->file, 0);
            ix->a = e;
            ix->b = parse_expr(p);
            p_need(p, TK_OP, "]");
            e = ix;
        } else if (p_eat(p, TK_OP, ".")) {
            char* fld = xstrdup(p_need_id(p));
            if (p_at(p, TK_OP, "(") || (p_at(p, TK_OP, "<") && skip_generic_types(p, "("))) {
                Node* m = node_new(N_METHOD, e->line, e->col, e->file, 0);
                m->a = e;
                m->s = fld;
                parse_args(p, m);
                e = m;
            } else {
                Node* f = node_new(N_FIELD, e->line, e->col, e->file, 0);
                f->a = e;
                f->s = fld;
                e = f;
            }
        } else if (p_eat(p, TK_OP, "?")) {
            Node* q = node_new(N_QUESTION, e->line, e->col, e->file, 0);
            q->a = e;
            e = q;
        } else {
            break;
        }
    }
    return e;
}
static Node* parse_lambda(Parser* p, int line, int col) {
    Node* lam = node_new(N_LAMBDA, line, col, p->file, 0);
    p_need(p, TK_OP, "(");
    while (!p_at(p, TK_OP, ")") && !p_at(p, TK_EOF, NULL)) {
        Node* pr = node_new(N_PARAM, p->tl.v[p->pos].line, p->tl.v[p->pos].col, p->file, 0);
        pr->s = xstrdup(p_need_id(p));
        if (p_eat(p, TK_OP, "...")) pr->flag = 1;
        if (p_eat(p, TK_OP, ":")) pr->type = p_skip_type(p);
        if (p_eat(p, TK_OP, "=")) pr->b = parse_expr(p);
        append_item(lam, pr);
        if (!p_eat(p, TK_OP, ",")) break;
    }
    p_need(p, TK_OP, ")");
    if (p_eat(p, TK_OP, "->")) p_skip_type(p);
    lam->a = parse_block(p);
    return lam;
}
static Node* parse_if_expr(Parser* p, int line, int col) {
    Node* n = node_new(N_IFEXPR, line, col, p->file, 0);
    n->a = parse_expr(p);
    p_need(p, TK_OP, "{");
    n->b = parse_expr(p);
    p_need(p, TK_OP, "}");
    p_need(p, TK_ID, "else");
    if (p_at(p, TK_ID, "if")) {
        int l = p->tl.v[p->pos].line, c = p->tl.v[p->pos].col;
        p->pos++;
        n->c = parse_if_expr(p, l, c);
    } else {
        p_need(p, TK_OP, "{");
        n->c = parse_expr(p);
        p_need(p, TK_OP, "}");
    }
    return n;
}
Node* parse_unary(Parser* p) {
    if (p_eat(p, TK_OP, "-")) {
        int line = p->tl.v[p->pos - 1].line, col = p->tl.v[p->pos - 1].col;
        Node* n = node_new(N_UNARY, line, col, p->file, 0);
        n->s = xstrdup("-");
        n->a = parse_unary(p);
        return n;
    }
    if (p_at(p, TK_ID, "not")) {
        int line = p->tl.v[p->pos].line, col = p->tl.v[p->pos].col;
        p->pos++;
        {
            Node* n = node_new(N_UNARY, line, col, p->file, 0);
            n->s = xstrdup("not");
            n->a = parse_unary(p);
            return n;
        }
    }
    return parse_postfix(p);
}
static Node* parse_mul(Parser* p) {
    Node* e = parse_unary(p);
    while (p_at(p, TK_OP, "*") || p_at(p, TK_OP, "/") || p_at(p, TK_OP, "%")) {
        Tok* op = &p->tl.v[p->pos++];
        e = n_bin(xstrdup(op->text), e, parse_unary(p), op->line, op->col, p->file);
    }
    return e;
}
static Node* parse_sum(Parser* p) {
    Node* e = parse_mul(p);
    while (p_at(p, TK_OP, "+") || p_at(p, TK_OP, "-")) {
        Tok* op = &p->tl.v[p->pos++];
        e = n_bin(xstrdup(op->text), e, parse_mul(p), op->line, op->col, p->file);
    }
    return e;
}
static Node* parse_cmp(Parser* p) {
    Node* e = parse_sum(p);
    while (p_at(p, TK_OP, "==") || p_at(p, TK_OP, "!=") || p_at(p, TK_OP, "<") || p_at(p, TK_OP, "<=") || p_at(p, TK_OP, ">") || p_at(p, TK_OP, ">=")) {
        Tok* op = &p->tl.v[p->pos++];
        e = n_bin(xstrdup(op->text), e, parse_sum(p), op->line, op->col, p->file);
    }
    return e;
}
static Node* parse_and(Parser* p) {
    Node* e = parse_cmp(p);
    while (p_at(p, TK_ID, "and")) {
        p->pos++;
        e = n_bin("and", e, parse_cmp(p), e->line, e->col, p->file);
    }
    return e;
}
static Node* parse_or(Parser* p) {
    Node* e = parse_and(p);
    while (p_at(p, TK_ID, "or")) {
        p->pos++;
        e = n_bin("or", e, parse_and(p), e->line, e->col, p->file);
    }
    return e;
}
Node* parse_expr(Parser* p) { return parse_or(p); }

Node* parse_pattern(Parser* p) {
    Node* pat;
    Tok* t = &p->tl.v[p->pos];
    if (p_at(p, TK_ID, "_")) { p->pos++; pat = node_new(P_WILD, t->line, t->col, p->file, 0); }
    else if (p_at(p, TK_ID, "true") || p_at(p, TK_ID, "false")) {
        pat = node_new(N_BOOL, t->line, t->col, p->file, 0);
        pat->num = !strcmp(t->text, "true") ? 1 : 0;
        p->pos++;
    } else if (p_at(p, TK_ID, "nothing")) { p->pos++; pat = node_new(N_NULL, t->line, t->col, p->file, 0); }
    else if (p_at(p, TK_OP, "-") || p_at(p, TK_NUM, NULL)) {
        int neg = p_eat(p, TK_OP, "-");
        Tok* nt = &p->tl.v[p->pos];
        size_t len;
        if (nt->kind != TK_NUM) p_error(p, "I expected a number in this pattern.");
        p->pos++;
        pat = node_new(N_NUM, t->line, t->col, p->file, 0);
        len = strlen(nt->text);
        if (len > 1 && (nt->text[len - 1] == 'd' || nt->text[len - 1] == 'n')) {
            pat->flag = nt->text[len - 1] == 'd' ? 1 : 2;
            pat->s = xstrndup(nt->text, len - 1);
        } else pat->s = xstrdup(nt->text);
        pat->num = atof(pat->s) * (neg ? -1 : 1);
    } else if (p_at(p, TK_STR, NULL) || p_at(p, TK_RAW, NULL)) {
        Tok* st = &p->tl.v[p->pos++];
        pat = node_new(N_STR, st->line, st->col, p->file, 0);
        pat->s = st->kind == TK_RAW ? xstrdup(st->text) : decode_escapes(st->text, strlen(st->text));
        if (st->kind == TK_STR && strstr(pat->s, "{")) { /* literal braces are fine in patterns */ }
    } else if (p_at(p, TK_INTERP, NULL)) {
        p_error(p, "interpolated text cannot be used in a match pattern.");
    } else if (p_at(p, TK_OP, "[")) {
        pat = node_new(P_LIST, t->line, t->col, p->file, 0);
        p->pos++;
        while (!p_at(p, TK_OP, "]") && !p_at(p, TK_EOF, NULL)) {
            append_item(pat, parse_pattern(p));
            if (!p_eat(p, TK_OP, ",")) break;
        }
        p_need(p, TK_OP, "]");
    } else if (p_at(p, TK_OP, "(")) {
        Node* first;
        int line = t->line, col = t->col;
        p->pos++;
        first = parse_pattern(p);
        if (!p_eat(p, TK_OP, ",")) { p_need(p, TK_OP, ")"); return first; }
        pat = node_new(P_TUPLE, line, col, p->file, 0);
        append_item(pat, first);
        while (!p_at(p, TK_OP, ")") && !p_at(p, TK_EOF, NULL)) {
            append_item(pat, parse_pattern(p));
            if (!p_eat(p, TK_OP, ",")) break;
        }
        p_need(p, TK_OP, ")");
    } else if (p_at(p, TK_ID, NULL)) {
        char* name = xstrdup(p_need_id(p));
        if (p_eat(p, TK_OP, ".")) {
            char* var = xstrdup(p_need_id(p));
            char* full = (char*)xmalloc(strlen(name) + strlen(var) + 2);
            sprintf(full, "%s.%s", name, var);
            pat = node_new(P_VARIANT, t->line, t->col, p->file, 0);
            pat->s = full;
            if (p_eat(p, TK_OP, "(")) {
                while (!p_at(p, TK_OP, ")") && !p_at(p, TK_EOF, NULL)) {
                    append_item(pat, parse_pattern(p));
                    if (!p_eat(p, TK_OP, ",")) break;
                }
                p_need(p, TK_OP, ")");
            }
        } else {
            pat = node_new(P_VAR, t->line, t->col, p->file, 0);
            pat->s = name;
        }
    } else {
        p_error(p, "I expected a pattern.");
        return NULL;
    }
    while (p_at(p, TK_ID, "or")) {
        Node* alt = node_new(P_OR, pat->line, pat->col, p->file, 0);
        p->pos++;
        append_item(alt, pat);
        append_item(alt, parse_pattern(p));
        pat = alt;
    }
    return pat;
}
