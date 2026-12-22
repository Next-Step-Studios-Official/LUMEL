#include "lumel2.h"

static void st_add(Node* n, Node* item) {
    n->items = (Node**)xrealloc(n->items, sizeof(Node*) * (size_t)(n->n + 1));
    n->items[n->n++] = item;
}
static Node* var_node(Parser* p, const char* name, int line, int col) {
    Node* v = node_new(N_VAR, line, col, p->file, 0);
    v->s = xstrdup(name);
    return v;
}
static int line_of(Parser* p) { return p->tl.v[p->pos < p->tl.n ? p->pos : p->tl.n - 1].line; }

Node* parse_block(Parser* p) {
    Node* blk = node_new(N_BLOCK, line_of(p), p->tl.v[p->pos < p->tl.n ? p->pos : 0].col, p->file, 0);
    p_need(p, TK_OP, "{");
    while (!p_at(p, TK_OP, "}") && !p_at(p, TK_EOF, NULL)) {
        st_add(blk, parse_stmt(p));
    }
    p_need(p, TK_OP, "}");
    return blk;
}

static Node* parse_if_stmt(Parser* p) {
    Node* n = node_new(N_IF, line_of(p), p->tl.v[p->pos < p->tl.n ? p->pos : 0].col, p->file, 0);
    p_need(p, TK_ID, "if");
    n->a = parse_expr(p);
    n->b = parse_block(p);
    if (p_eat(p, TK_ID, "else")) {
        if (p_at(p, TK_ID, "if")) n->c = parse_if_stmt(p);
        else n->c = parse_block(p);
    }
    return n;
}

static Node* parse_match_stmt(Parser* p) {
    Node* m = node_new(N_MATCH, line_of(p), p->tl.v[p->pos < p->tl.n ? p->pos : 0].col, p->file, 0);
    p_need(p, TK_ID, "match");
    m->a = parse_expr(p);
    p_need(p, TK_OP, "{");
    while (!p_at(p, TK_OP, "}") && !p_at(p, TK_EOF, NULL)) {
        Node* arm = node_new(N_ARM, line_of(p), p->tl.v[p->pos < p->tl.n ? p->pos : 0].col, p->file, 0);
        if (p_eat(p, TK_ID, "else")) {
            arm->a = node_new(P_WILD, arm->line, arm->col, p->file, 0);
        } else {
            arm->a = parse_pattern(p);
        }
        if (p_eat(p, TK_ID, "if")) arm->b = parse_expr(p);
        arm->c = parse_block(p);
        st_add(m, arm);
    }
    p_need(p, TK_OP, "}");
    return m;
}

Node* parse_stmt(Parser* p) {
    int line = line_of(p);
    int col = p->tl.v[p->pos < p->tl.n ? p->pos : 0].col;
    if (p_at(p, TK_OP, "{")) return parse_block(p);
    if (p_at(p, TK_ID, "make")) {
        p->pos++;
        if (p_eat(p, TK_OP, "[")) {
            Node* d = node_new(N_DESTRUCT, line, col, p->file, 0);
            while (!p_at(p, TK_OP, "]") && !p_at(p, TK_EOF, NULL)) {
                char* nm = p_need_id(p);
                st_add(d, var_node(p, nm, line, col));
                if (!p_eat(p, TK_OP, ",")) break;
            }
            p_need(p, TK_OP, "]");
            p_need(p, TK_OP, "=");
            d->a = parse_expr(p);
            return d;
        }
        if (p_eat(p, TK_OP, "(")) {
            Node* d = node_new(N_DESTRUCT, line, col, p->file, 0);
            while (!p_at(p, TK_OP, ")") && !p_at(p, TK_EOF, NULL)) {
                char* nm = p_need_id(p);
                st_add(d, var_node(p, nm, line, col));
                if (!p_eat(p, TK_OP, ",")) break;
            }
            p_need(p, TK_OP, ")");
            p_need(p, TK_OP, "=");
            d->a = parse_expr(p);
            return d;
        }
        if (p_eat(p, TK_OP, "{")) {
            Node* d = node_new(N_DESTRUCT, line, col, p->file, 0);
            d->flag = 1;
            while (!p_at(p, TK_OP, "}") && !p_at(p, TK_EOF, NULL)) {
                char* nm = p_need_id(p);
                Node* v = var_node(p, nm, line, col);
                v->type = xstrdup(nm);
                st_add(d, v);
                if (!p_eat(p, TK_OP, ",")) break;
            }
            p_need(p, TK_OP, "}");
            p_need(p, TK_OP, "=");
            d->a = parse_expr(p);
            return d;
        }
        {
            Node* n = node_new(N_MAKE, line, col, p->file, 0);
            n->s = xstrdup(p_need_id(p));
            if (p_eat(p, TK_OP, ":")) n->type = p_skip_type(p);
            p_need(p, TK_OP, "=");
            n->a = parse_expr(p);
            return n;
        }
    }
    if (p_eat(p, TK_ID, "set")) {
        Node* n = node_new(N_SET, line, col, p->file, 0);
        n->a = parse_expr(p);
        p_need(p, TK_OP, "=");
        n->b = parse_expr(p);
        return n;
    }
    if (p_at(p, TK_ID, "if")) return parse_if_stmt(p);
    if (p_eat(p, TK_ID, "while")) {
        Node* n = node_new(N_WHILE, line, col, p->file, 0);
        n->a = parse_expr(p);
        n->b = parse_block(p);
        return n;
    }
    if (p_eat(p, TK_ID, "for")) {
        char* var;
        Node* first;
        Node* n;
        if (p_eat(p, TK_ID, "each")) {
            var = xstrdup(p_need_id(p));
            if (p_eat(p, TK_OP, ":")) p_skip_type(p);
            p_need(p, TK_ID, "in");
            first = parse_expr(p);
            n = node_new(N_FOREACH, line, col, p->file, 0);
            n->s = var;
            n->a = first;
            n->b = parse_block(p);
            return n;
        }
        var = xstrdup(p_need_id(p));
        if (p_eat(p, TK_OP, ":")) p_skip_type(p);
        p_need(p, TK_ID, "in");
        first = parse_expr(p);
        if (p_eat(p, TK_OP, "..")) {
            n = node_new(N_FORRANGE, line, col, p->file, 0);
            n->s = var;
            n->a = first;
            n->b = parse_expr(p);
            n->c = parse_block(p);
            return n;
        }
        n = node_new(N_FOREACH, line, col, p->file, 0);
        n->s = var;
        n->a = first;
        n->b = parse_block(p);
        return n;
    }
    if (p_at(p, TK_ID, "match")) return parse_match_stmt(p);
    if (p_eat(p, TK_ID, "try")) {
        Node* n = node_new(N_TRY, line, col, p->file, 0);
        n->a = parse_block(p);
        p_need(p, TK_ID, "catch");
        if (p_at(p, TK_ID, NULL)) n->s = xstrdup(p_need_id(p));
        n->b = parse_block(p);
        return n;
    }
    if (p_eat(p, TK_ID, "throw")) {
        Node* n = node_new(N_THROW, line, col, p->file, 0);
        n->a = parse_expr(p);
        return n;
    }
    if (p_eat(p, TK_ID, "defer")) {
        Node* n = node_new(N_DEFER, line, col, p->file, 0);
        if (p_at(p, TK_OP, "{")) n->a = parse_block(p);
        else n->a = parse_stmt(p);
        return n;
    }
    if (p_eat(p, TK_ID, "return")) {
        Node* n = node_new(N_RETURN, line, col, p->file, 0);
        if (!p_at(p, TK_OP, "}") && !p_at(p, TK_EOF, NULL) && line_of(p) == line) n->a = parse_expr(p);
        return n;
    }
    if (p_eat(p, TK_ID, "break")) return node_new(N_BREAK, line, col, p->file, 0);
    if (p_eat(p, TK_ID, "continue")) return node_new(N_CONTINUE, line, col, p->file, 0);
    {
        Node* n = node_new(N_EXPR, line, col, p->file, 0);
        n->a = parse_expr(p);
        return n;
    }
}
