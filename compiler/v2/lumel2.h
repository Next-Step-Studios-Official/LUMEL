#ifndef LUMEL2_H
#define LUMEL2_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <ctype.h>
#include <setjmp.h>

typedef struct Str { char* d; size_t len, cap; } Str;
void str_init(Str* s);
void str_addn(Str* s, const char* t, size_t n);
void str_add(Str* s, const char* t);
void str_addc(Str* s, char c);
void str_addf(Str* s, const char* fmt, ...);
char* xstrdup(const char* s);
char* xstrndup(const char* s, size_t n);
void* xmalloc(size_t n);
void* xrealloc(void* p, size_t n);
char* c_quote(const char* s);
void c_error(const char* file, int line, int col, const char* fmt, ...);
char* c_ident(const char* prefix, const char* name);
int is_builtin_name(const char* name);

enum { TK_EOF = 0, TK_ID, TK_NUM, TK_STR, TK_INTERP, TK_RAW, TK_OP };
typedef struct Tok { int kind; char* text; int line, col; } Tok;
typedef struct TokList { Tok* v; int n, cap; } TokList;
void lex_source(const char* src, TokList* out);
long long lm2_interp_close(const char* s, size_t open);
int lm2_brace_expr_start_ok(const char* s, size_t i, size_t j);
int lm2_brace_looks_like_expr(const char* s, size_t i, size_t j);
extern int lm2_lex_quiet;

enum NodeKind {
    N_NUM, N_STR, N_BOOL, N_NULL, N_VAR, N_LIST, N_TUPLE, N_RECORD, N_SETLIT, N_STRUCTLIT,
    N_UNARY, N_BINARY, N_CALL, N_FIELD, N_INDEX, N_METHOD, N_LAMBDA, N_IFEXPR, N_TOSTR,
    N_QUESTION, N_SPAWN, N_AWAIT,
    N_BLOCK, N_MAKE, N_DESTRUCT, N_SET, N_IF, N_WHILE, N_FORRANGE, N_FOREACH,
    N_RETURN, N_BREAK, N_CONTINUE, N_EXPR, N_FUNC, N_STRUCTDECL, N_ENUMDECL, N_MATCH,
    N_ARM, N_TRY, N_THROW, N_DEFER, N_PARAM,
    P_WILD, P_VAR, P_VARIANT, P_LIST, P_TUPLE, P_OR
};
typedef struct Node Node;
struct Node {
    int kind, line, col, flag;
    char* file;
    char* s;
    char* type;
    double num;
    Node *a, *b, *c, *d;
    Node **items;
    int n;
    char **names;
};
Node* node_new(int kind, int line, int col, const char* file, int n_items);

typedef struct FieldDef { char* name; char* type; } FieldDef;
typedef struct VariantDef { char* name; char** params; int nparams; } VariantDef;
typedef struct StructDef { char* name; FieldDef* fields; int nfields; int line, col; } StructDef;
typedef struct EnumDef { char* name; VariantDef* variants; int nvariants; int line, col; } EnumDef;
typedef struct FuncDef { char* name; char* cname; Node* node; int arity; int variadic; } FuncDef;
typedef struct AliasDef { char* name; char** exports; int nexports; } AliasDef;
typedef struct Program {
    Node** stmts; int nstmts, capstmts;
    FuncDef* funcs; int nfuncs, capfuncs;
    StructDef* structs; int nstructs;
    EnumDef* enums; int nenums;
    AliasDef* aliases; int naliases;
    char** globals; int nglobals;
    char** loaded; int nloaded;
} Program;

typedef struct Parser {
    Program* prog;
    TokList tl;
    int pos;
    const char* file;
    const char* base_dir;
    int is_expr_only;
    int quiet;
    jmp_buf err_jb;
} Parser;

static int p_at(Parser* p, int kind, const char* text) {
    Tok* t;
    if (p->pos >= p->tl.n) return 0;
    t = &p->tl.v[p->pos];
    if (t->kind != kind) return 0;
    if (text && strcmp(t->text, text) != 0) return 0;
    return 1;
}
static int p_eat(Parser* p, int kind, const char* text) {
    if (p_at(p, kind, text)) { p->pos++; return 1; }
    return 0;
}
void p_error(Parser* p, const char* fmt, ...);
void p_need(Parser* p, int kind, const char* text);
char* p_need_id(Parser* p);
char* p_skip_type(Parser* p);
void parse_into(Program* prog, const char* src, const char* file, const char* base_dir);
Node* parse_expr_string(Program* prog, const char* src, const char* file, int line);
Node* pg_try_parse_expr(Program* prog, const char* src, const char* file, int line, int* ok);
Node* parse_expr(Parser* p);
Node* parse_pattern(Parser* p);
Node* parse_stmt(Parser* p);
Node* parse_block(Parser* p);
void pg_add_func(Program* prog, char* name, Node* node);
void pg_add_struct(Program* prog, StructDef* sd);
void pg_add_enum(Program* prog, EnumDef* ed);
void pg_add_alias(Program* prog, char* alias, char** exports, int n);
int pg_find_struct(Program* prog, const char* name);
int pg_find_enum(Program* prog, const char* name);
FuncDef* pg_find_func(Program* prog, const char* name);
int pg_is_global(Program* prog, const char* name);
void pg_add_global(Program* prog, const char* name);
void pg_add_stmt(Program* prog, Node* st);
const char* embed_runtime_src(void);
const char* embed_module(const char* name);
int embed_module_count(void);
const char* embed_module_at(int i);
int embed_part_count(void);
const char* embed_part_kind(int i);
const char* embed_part_key(int i);
const char* embed_part_name(int i);
size_t embed_part_bytes(int i);
const char* embed_part_sha256(int i);
const char* embed_part_data(int i, size_t* actual_len);
const unsigned char* embed_vendor(const char* key, size_t* len_out);
unsigned char* lm2_inflate_raw(const unsigned char* src, size_t srclen, size_t outcap, size_t* outlen);
unsigned char* lm2_b64_decode(const char* s, size_t* outlen);

typedef struct ScopeVar { char* name; char* cvar; char* ctype; int direct; int numtype; } ScopeVar;
typedef struct Scope { ScopeVar* vars; int n, cap; struct Scope* parent; } Scope;
typedef struct Codegen Codegen;
typedef struct FuncGen {
    Codegen* cg;
    char* cname;
    char* name;
    Str decls, body;
    Str* defers; int ndefers;
    Scope* scope;
    struct FuncGen* outer;
    int try_depth;
    int loop_try[64];
    int nloops;
    int compiling_defer;
    int is_main;
    int implicit_try;
    char** cap_names;
    char** cap_exprs;
    int ncaps, capcap;
    char** cell_names;
    int ncell_names, cellcap;
} FuncGen;
struct Codegen {
    Program* prog;
    Str funcs, protos;
    Str cdefs;
    int lambda_id, temp_id;
    FuncGen* current;
};
void gen_program(Codegen* cg, Str* out);
Scope* scope_push(FuncGen* fg);
void scope_pop(FuncGen* fg);
ScopeVar* scope_find_own(FuncGen* fg, const char* name);
ScopeVar* fg_declare_local(FuncGen* fg, const char* name, const char* type);
char* fg_temp(FuncGen* fg);
char* fg_decl_var(FuncGen* fg, const char* ctype);
char* fg_temp_array(FuncGen* fg, const char* ctype, const char* prefix, int n);
char* resolve_cell(FuncGen* fg, const char* name);
const char* fg_var_type(FuncGen* fg, const char* name);
char* compile_lambda_expr(FuncGen* outer, Node* lam);
char* gen_val(FuncGen* fg, Node* e);
char* gen_expr(FuncGen* fg, Node* e);
int type_is_number(const char* type);
char* gen_num(FuncGen* fg, Node* e);
char* gen_cond_c(FuncGen* fg, Node* e);
void gen_stmt(FuncGen* fg, Node* s);
void gen_block(FuncGen* fg, Node** items, int n);
#endif
