/* Lumel 2.0 runtime core, part A: value kinds, objects, constructors.
 * This file is appended after runtime_core.h by the 2.0 compiler. Old
 * programs built by Lumel 1.4 never include it. */
#ifndef _WIN32
#include <pthread.h>
#else
#include <direct.h>
#include <io.h>
#endif
#include <setjmp.h>
#include <time.h>

enum {
    LM2_FN = 7, LM2_CELL = 8, LM2_SET = 9, LM2_TUPLE = 10, LM2_BYTES = 11,
    LM2_DEC = 12, LM2_BIG = 13, LM2_DT = 14, LM2_ERR = 15, LM2_OK = 16,
    LM2_STRUCT = 17, LM2_ENUM = 18, LM2_CHAN = 19, LM2_TASK = 20, LM2_MISSING = 21
};

typedef struct Lm2Fn Lm2Fn;
typedef struct Lm2Cell Lm2Cell;
typedef struct Lm2Set Lm2Set;
typedef struct Lm2Tuple Lm2Tuple;
typedef struct Lm2Bytes Lm2Bytes;
typedef struct Lm2Dec Lm2Dec;
typedef struct Lm2Big Lm2Big;
typedef struct Lm2Date Lm2Date;
typedef struct Lm2Err Lm2Err;
typedef struct Lm2Ok Lm2Ok;
typedef struct Lm2Struct Lm2Struct;
typedef struct Lm2Enum Lm2Enum;
typedef struct Lm2Chan Lm2Chan;
typedef struct Lm2Task Lm2Task;
typedef struct Lm2Try Lm2Try;
typedef struct Lm2Frame Lm2Frame;

typedef LmValue (*Lm2FnPtr)(int argc, LmValue* argv, LmValue env);

struct Lm2Fn { Lm2FnPtr fn; LmValue env; int arity; char* name; };
struct Lm2Cell { LmValue v; };
struct Lm2Set { int len; int cap; LmValue* items; };
struct Lm2Tuple { int len; LmValue* items; };
struct Lm2Bytes { size_t len; unsigned char* data; };
struct Lm2Dec { long long coeff; int scale; };
struct Lm2Big { int sign; int len; unsigned int* limbs; };
struct Lm2Date { long long epoch; };
struct Lm2Err { char* msg; char* code; LmValue data; char* file; int line; int col; char* trace; };
struct Lm2Ok { LmValue v; };
struct Lm2Struct { char* type; LmValue fields; };
struct Lm2Enum { char* type; char* variant; int argc; LmValue* args; };

#define LM2P(v) ((void*)(v).rec)
#define LM2_IS(v, k) ((v).kind == (k))

static char* lm2_dup(const char* s) {
    size_t n;
    char* p;
    if (!s) s = "";
    n = strlen(s);
    p = (char*)malloc(n + 1);
    if (!p) lm_die("lumel ran out of memory.");
    memcpy(p, s, n + 1);
    return p;
}

static LmValue lm2_val(int kind, void* p) {
    LmValue v = lm_null();
    v.kind = kind;
    v.rec = (LmRec*)p;
    return v;
}

static LmValue lm2_missing(void) { return lm2_val(LM2_MISSING, NULL); }
static int lm2_is_missing(LmValue v) { return v.kind == LM2_MISSING; }

/* ---------- functions and closures ---------- */
static LmValue lm2_fn_new(Lm2FnPtr fn, const char* name, int arity) {
    Lm2Fn* f = (Lm2Fn*)malloc(sizeof(Lm2Fn));
    if (!f) lm_die("lumel ran out of memory.");
    f->fn = fn;
    f->env = lm_null();
    f->arity = arity;
    f->name = (char*)(name ? name : "<task>");
    return lm2_val(LM2_FN, f);
}

static LmValue lm2_lambda_new(Lm2FnPtr fn, int arity, LmValue env) {
    Lm2Fn* f = (Lm2Fn*)malloc(sizeof(Lm2Fn));
    if (!f) lm_die("lumel ran out of memory.");
    f->fn = fn;
    f->env = env;
    f->arity = arity;
    f->name = (char*)"<task>";
    return lm2_val(LM2_FN, f);
}

static LmValue lm2_call(LmValue fv, int argc, LmValue* argv) {
    Lm2Fn* f;
    if (fv.kind != LM2_FN) lm_die("this value is not a task. Call it with (...) only after a task value.");
    f = (Lm2Fn*)LM2P(fv);
    return f->fn(argc, argv, f->env);
}

static LmValue lm2_fn_value_of(LmValue fv) {
    if (fv.kind != LM2_FN) lm_die("this value is not a task.");
    return fv;
}

/* ---------- cells (mutable local slots captured by closures) ---------- */
static LmValue lm2_cell(LmValue v) {
    Lm2Cell* c = (Lm2Cell*)malloc(sizeof(Lm2Cell));
    if (!c) lm_die("lumel ran out of memory.");
    c->v = v;
    return lm2_val(LM2_CELL, c);
}
static LmValue lm2_cell_get(LmValue c) {
    if (c.kind != LM2_CELL) lm_die("internal error: expected a cell.");
    return ((Lm2Cell*)LM2P(c))->v;
}
static void lm2_cell_set(LmValue c, LmValue v) {
    if (c.kind != LM2_CELL) lm_die("internal error: expected a cell.");
    ((Lm2Cell*)LM2P(c))->v = v;
}

/* Closure environments are records from name text to cell value. */
static LmValue lm2_env_new(int n, const char** names, LmValue* cells) {
    return lm_record_from(n, names, cells);
}
static LmValue lm2_env_get(LmValue env, const char* name) {
    LmValue key = lm_text(name);
    LmValue dflt = lm_null();
    if (env.kind != 6) lm_die("internal error: closure environment is missing.");
    return lm_bi_get(env, key, dflt);
}

/* ---------- set, tuple, bytes ---------- */
static int lm2_equal(LmValue a, LmValue b);

static LmValue lm2_set_new(void) {
    Lm2Set* s = (Lm2Set*)calloc(1, sizeof(Lm2Set));
    if (!s) lm_die("lumel ran out of memory.");
    s->cap = 4;
    s->items = (LmValue*)malloc(sizeof(LmValue) * (size_t)s->cap);
    if (!s->items) lm_die("lumel ran out of memory.");
    return lm2_val(LM2_SET, s);
}
static int lm2_set_has(LmValue sv, LmValue item) {
    Lm2Set* s;
    int i;
    if (sv.kind != LM2_SET) lm_die("set membership needs a set.");
    s = (Lm2Set*)LM2P(sv);
    for (i = 0; i < s->len; i++) if (lm2_equal(s->items[i], item)) return 1;
    return 0;
}
static LmValue lm2_set_add(LmValue sv, LmValue item) {
    Lm2Set* s;
    if (sv.kind != LM2_SET) lm_die("append needs a list or a set.");
    if (lm2_set_has(sv, item)) return sv;
    s = (Lm2Set*)LM2P(sv);
    if (s->len >= s->cap) {
        s->cap *= 2;
        s->items = (LmValue*)realloc(s->items, sizeof(LmValue) * (size_t)s->cap);
        if (!s->items) lm_die("lumel ran out of memory.");
    }
    s->items[s->len++] = item;
    return sv;
}
static LmValue lm2_set_from(int n, const LmValue* items) {
    LmValue s = lm2_set_new();
    int i;
    for (i = 0; i < n; i++) lm2_set_add(s, items[i]);
    return s;
}

static LmValue lm2_tuple_from(int n, const LmValue* items) {
    Lm2Tuple* t = (Lm2Tuple*)malloc(sizeof(Lm2Tuple));
    if (!t) lm_die("lumel ran out of memory.");
    t->len = n;
    t->items = n ? (LmValue*)malloc(sizeof(LmValue) * (size_t)n) : NULL;
    if (n && !t->items) lm_die("lumel ran out of memory.");
    if (n) memcpy(t->items, items, sizeof(LmValue) * (size_t)n);
    return lm2_val(LM2_TUPLE, t);
}

static LmValue lm2_bytes_new(const void* data, size_t len) {
    Lm2Bytes* b = (Lm2Bytes*)malloc(sizeof(Lm2Bytes));
    if (!b) lm_die("lumel ran out of memory.");
    b->len = len;
    b->data = (unsigned char*)malloc(len + 1);
    if (!b->data) lm_die("lumel ran out of memory.");
    if (len && data) memcpy(b->data, data, len);
    b->data[len] = 0;
    return lm2_val(LM2_BYTES, b);
}
static LmValue lm2_bytes_text(const char* s) { return lm2_bytes_new(s, s ? strlen(s) : 0); }

/* ---------- structs and enums ---------- */
/* Compact record builder for 2.0 literals and structs: the LmRec header, the
 * value slots, the key pointer slots and the key text all share one managed
 * block. Interior pointers are visible to the collector, and free() is a
 * no-op under it, so drop() stays safe. */
static LmValue lm2_record_from_ex(int n, const char** keys, const LmValue* vals, int roomy) {
    LmValue rec = lm_null();
    LmRec* r;
    int i, j, vcap, kcap;
    size_t bytes = 0, total;
    char* block;
    char* kp;
    rec.kind = 6;
    if (n <= 0) {
        r = (LmRec*)calloc(1, sizeof(LmRec));
        if (!r) lm_die("lumel ran out of memory.");
        rec.rec = r;
        return rec;
    }
    for (i = 0; i < n; i++) bytes += strlen(keys[i]) + 1;
    if (roomy && n == 1) { vcap = 2; kcap = 2; }
    else { vcap = n; kcap = n; }
    total = sizeof(LmRec) + sizeof(LmValue) * (size_t)vcap + sizeof(char*) * (size_t)kcap + bytes;
    block = (char*)malloc(total);
    if (!block) lm_die("lumel ran out of memory.");
    r = (LmRec*)block;
    r->vals = (LmValue*)(block + sizeof(LmRec));
    r->keys = (char**)(r->vals + vcap);
    kp = (char*)(r->keys + kcap);
    r->cap = vcap;
    r->kcap = kcap;
    r->inline_vals = 1;
    r->len = 0;
    for (i = 0; i < n; i++) {
        size_t kl = strlen(keys[i]) + 1;
        int found = -1;
        for (j = 0; j < r->len; j++) if (strcmp(r->keys[j], keys[i]) == 0) { found = j; break; }
        if (found >= 0) {
            r->vals[found] = vals[i];
        } else {
            memcpy(kp, keys[i], kl);
            r->keys[r->len] = kp;
            r->vals[r->len] = vals[i];
            r->len++;
            kp += kl;
        }
    }
    rec.rec = r;
    return rec;
}
static LmValue lm2_record_from(int n, const char** keys, const LmValue* vals) {
    return lm2_record_from_ex(n, keys, vals, 0);
}
static LmValue lm2_record_lit(int n, const char** keys, const LmValue* vals) {
    return lm2_record_from_ex(n, keys, vals, 1);
}

static LmValue lm2_struct_new(const char* type, int n, const char** keys, LmValue* vals) {
    Lm2Struct* s = (Lm2Struct*)malloc(sizeof(Lm2Struct));
    if (!s) lm_die("lumel ran out of memory.");
    s->type = (char*)type;
    s->fields = lm2_record_from_ex(n, keys, vals, 0);
    return lm2_val(LM2_STRUCT, s);
}

static LmValue lm2_enum_unit(const char* type, const char* variant) {
    Lm2Enum* e = (Lm2Enum*)malloc(sizeof(Lm2Enum));
    if (!e) lm_die("lumel ran out of memory.");
    e->type = (char*)type;
    e->variant = (char*)variant;
    e->argc = 0;
    e->args = NULL;
    return lm2_val(LM2_ENUM, e);
}
static LmValue lm2_enum_make(const char* type, const char* variant, int argc, LmValue* args) {
    Lm2Enum* e = (Lm2Enum*)malloc(sizeof(Lm2Enum));
    if (!e) lm_die("lumel ran out of memory.");
    e->type = (char*)type;
    e->variant = (char*)variant;
    e->argc = argc;
    e->args = argc ? (LmValue*)malloc(sizeof(LmValue) * (size_t)argc) : NULL;
    if (argc && !e->args) lm_die("lumel ran out of memory.");
    if (argc) memcpy(e->args, args, sizeof(LmValue) * (size_t)argc);
    return lm2_val(LM2_ENUM, e);
}

/* ---------- method table ---------- */
#define LM2_MAX_METHODS 512
static char* lm2_m_types[LM2_MAX_METHODS];
static char* lm2_m_names[LM2_MAX_METHODS];
static LmValue lm2_m_fns[LM2_MAX_METHODS];
static int lm2_nmethods = 0;

static void lm2_register_method(const char* type_name, const char* name, LmValue fnv) {
    if (lm2_nmethods >= LM2_MAX_METHODS) lm_die("too many methods registered.");
    lm2_m_types[lm2_nmethods] = lm2_dup(type_name);
    lm2_m_names[lm2_nmethods] = lm2_dup(name);
    lm2_m_fns[lm2_nmethods] = fnv;
    lm2_nmethods++;
}
static LmValue lm2_find_method(const char* type_name, const char* name) {
    int i;
    for (i = 0; i < lm2_nmethods; i++) {
        if (strcmp(lm2_m_types[i], type_name) == 0 && strcmp(lm2_m_names[i], name) == 0) return lm2_m_fns[i];
    }
    return lm_null();
}

/* ---------- errors and results ---------- */
static LmValue lm2_error_new(const char* msg, const char* code, LmValue data) {
    Lm2Err* e = (Lm2Err*)calloc(1, sizeof(Lm2Err));
    if (!e) lm_die("lumel ran out of memory.");
    e->msg = lm2_dup(msg ? msg : "error");
    e->code = lm2_dup(code && code[0] ? code : "error");
    e->data = data;
    return lm2_val(LM2_ERR, e);
}
static LmValue lm2_ok_new(LmValue v) {
    Lm2Ok* o = (Lm2Ok*)malloc(sizeof(Lm2Ok));
    if (!o) lm_die("lumel ran out of memory.");
    o->v = v;
    return lm2_val(LM2_OK, o);
}
