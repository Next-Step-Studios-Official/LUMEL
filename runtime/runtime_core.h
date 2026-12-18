// lumel runtime: tiny plain C core for Windows.
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <math.h>
#include <ctype.h>
#include <process.h>

typedef struct LmList LmList;
typedef struct LmRec LmRec;
typedef struct LmValue {
    int kind; // 1 number, 2 bool, 3 null, 4 text, 5 list, 6 record
    double num;
    int b;
    char* s;
    LmList* list;
    LmRec* rec;
} LmValue;

struct LmList { int len; int cap; LmValue* items; };
struct LmRec { int len; int cap; char** keys; LmValue* vals; };
static double lm_as_num(LmValue v);

static int lm_argc = 0;
static char** lm_argv = NULL;
static void lm_set_args(int argc, char** argv) { lm_argc = argc; lm_argv = argv; }

static void lm_die(const char* msg) {
    fprintf(stderr, "%s\n", msg);
    exit(1);
}

static char* lm_copy_str(const char* s) {
    size_t n;
    char* p;
    if (!s) s = "";
    n = strlen(s);
    p = (char*)malloc(n + 1);
    if (!p) lm_die("lumel ran out of memory.");
    memcpy(p, s, n + 1);
    return p;
}

static LmValue lm_null(void) { LmValue v; memset(&v, 0, sizeof(v)); v.kind = 3; return v; }
static LmValue lm_num(double x) { LmValue v = lm_null(); v.kind = 1; v.num = x; return v; }
static LmValue lm_bool(int b) { LmValue v = lm_null(); v.kind = 2; v.b = b ? 1 : 0; return v; }
static LmValue lm_text(const char* s) { LmValue v = lm_null(); v.kind = 4; v.s = lm_copy_str(s); return v; }

static LmValue lm_list_new(void) {
    LmValue v = lm_null();
    v.kind = 5;
    v.list = (LmList*)calloc(1, sizeof(LmList));
    if (!v.list) lm_die("lumel ran out of memory.");
    return v;
}

static LmValue lm_list_from(int n, const LmValue* items) {
    LmValue v = lm_list_new();
    int i;
    if (n > 0) {
        v.list->items = (LmValue*)malloc(sizeof(LmValue) * (size_t)n);
        if (!v.list->items) lm_die("lumel ran out of memory.");
        v.list->cap = n;
        for (i = 0; i < n; i++) v.list->items[i] = items[i];
        v.list->len = n;
    }
    return v;
}

static LmValue lm_append(LmValue list, LmValue item) {
    if (list.kind != 5) lm_die("append needs a list, like: append(xs, 4)");
    if (list.list->len >= list.list->cap) {
        int ncap = list.list->cap ? list.list->cap * 2 : 8;
        LmValue* ni = (LmValue*)realloc(list.list->items, sizeof(LmValue) * (size_t)ncap);
        if (!ni) lm_die("lumel ran out of memory.");
        list.list->items = ni;
        list.list->cap = ncap;
    }
    list.list->items[list.list->len++] = item;
    return list;
}

static LmValue lm_remove(LmValue list, LmValue posv) {
    int pos, i;
    if (list.kind != 5) lm_die("remove needs a list, like: remove(xs, 1)");
    pos = (int)lm_as_num(posv);
    if (pos < 1 || pos > list.list->len) lm_die("remove position is outside the list.");
    for (i = pos - 1; i + 1 < list.list->len; i++) list.list->items[i] = list.list->items[i + 1];
    list.list->len--;
    return list;
}

static double lm_as_num(LmValue v) {
    if (v.kind != 1) lm_die("this needs a number.");
    return v.num;
}

static int lm_truth(LmValue v) {
    if (v.kind == 2) return v.b;
    if (v.kind == 1) return v.num != 0.0;
    if (v.kind == 4) return v.s && v.s[0] != '\0';
    if (v.kind == 5) return v.list->len > 0;
    return 0;
}

static LmValue lm_record_new(void) {
    LmValue v = lm_null();
    v.kind = 6;
    v.rec = (LmRec*)calloc(1, sizeof(LmRec));
    if (!v.rec) lm_die("lumel ran out of memory.");
    return v;
}
static int lm_rec_find(LmRec* r, const char* key) {
    int i;
    for (i = 0; i < r->len; i++) if (strcmp(r->keys[i], key) == 0) return i;
    return -1;
}
static LmValue lm_bi_put(LmValue rec, LmValue key, LmValue val) {
    int i;
    if (rec.kind != 6 || key.kind != 4) lm_die("put needs a record, a key text, and a value.");
    i = lm_rec_find(rec.rec, key.s);
    if (i >= 0) { rec.rec->vals[i] = val; return rec; }
    if (rec.rec->len >= rec.rec->cap) {
        int nc = rec.rec->cap ? rec.rec->cap * 2 : 4;
        rec.rec->keys = (char**)realloc(rec.rec->keys, sizeof(char*) * (size_t)nc);
        rec.rec->vals = (LmValue*)realloc(rec.rec->vals, sizeof(LmValue) * (size_t)nc);
        if (!rec.rec->keys || !rec.rec->vals) lm_die("lumel ran out of memory.");
        rec.rec->cap = nc;
    }
    rec.rec->keys[rec.rec->len] = lm_copy_str(key.s);
    rec.rec->vals[rec.rec->len] = val;
    rec.rec->len++;
    return rec;
}
static LmValue lm_bi_get(LmValue rec, LmValue key, LmValue dflt) {
    int i;
    if (rec.kind != 6 || key.kind != 4) lm_die("get needs a record, a key text, and a default value.");
    i = lm_rec_find(rec.rec, key.s);
    return i >= 0 ? rec.rec->vals[i] : dflt;
}
static LmValue lm_bi_has(LmValue rec, LmValue key) {
    if (rec.kind != 6 || key.kind != 4) lm_die("has needs a record and a key text.");
    return lm_bool(lm_rec_find(rec.rec, key.s) >= 0);
}
static LmValue lm_bi_drop(LmValue rec, LmValue key) {
    int i, j;
    if (rec.kind != 6 || key.kind != 4) lm_die("drop needs a record and a key text.");
    i = lm_rec_find(rec.rec, key.s);
    if (i < 0) return rec;
    free(rec.rec->keys[i]);
    for (j = i; j + 1 < rec.rec->len; j++) { rec.rec->keys[j] = rec.rec->keys[j + 1]; rec.rec->vals[j] = rec.rec->vals[j + 1]; }
    rec.rec->len--;
    return rec;
}
static LmValue lm_bi_keys(LmValue rec) {
    LmValue out = lm_list_new();
    int i;
    if (rec.kind != 6) lm_die("keys needs a record.");
    for (i = 0; i < rec.rec->len; i++) lm_append(out, lm_text(rec.rec->keys[i]));
    return out;
}
static LmValue lm_record_from(int n, const char** keys, const LmValue* vals) {
    LmValue rec = lm_record_new();
    int i;
    for (i = 0; i < n; i++) lm_bi_put(rec, lm_text(keys[i]), vals[i]);
    return rec;
}
static LmValue lm_field(LmValue rec, const char* key) {
    int i;
    if (rec.kind != 6) lm_die("field access needs a record.");
    i = lm_rec_find(rec.rec, key);
    if (i < 0) lm_die("the record has no such field.");
    return rec.rec->vals[i];
}
static LmValue lm_set_field(LmValue rec, const char* key, LmValue val) {
    return lm_bi_put(rec, lm_text(key), val);
}
static LmValue lm_bi_type(LmValue v) {
    if (v.kind == 1) return lm_text("number");
    if (v.kind == 2) return lm_text("bool");
    if (v.kind == 3) return lm_text("nothing");
    if (v.kind == 4) return lm_text("text");
    if (v.kind == 5) return lm_text("list");
    if (v.kind == 6) return lm_text("record");
    return lm_text("nothing");
}
static LmValue lm_bi_sort(LmValue list) {
    LmValue out;
    int i, j;
    if (list.kind != 5) lm_die("sort needs a list.");
    out = lm_list_from(list.list->len, list.list->items);
    for (i = 1; i < out.list->len; i++) {
        LmValue x = out.list->items[i];
        j = i;
        while (j > 0) {
            int cmp;
            if (x.kind == 1 && out.list->items[j - 1].kind == 1) cmp = (x.num > out.list->items[j - 1].num) - (x.num < out.list->items[j - 1].num);
            else if (x.kind == 4 && out.list->items[j - 1].kind == 4) cmp = strcmp(x.s, out.list->items[j - 1].s);
            else lm_die("sort needs all numbers or all text.");
            if (cmp >= 0) break;
            out.list->items[j] = out.list->items[j - 1];
            j--;
        }
        out.list->items[j] = x;
    }
    return out;
}

static LmValue lm_index(LmValue base, LmValue idxv) {
    int idx;
    if (base.kind != 5) lm_die("index with [...] needs a list.");
    idx = (int)lm_as_num(idxv);
    if (idx < 1 || idx > base.list->len) lm_die("list position is outside the list.");
    return base.list->items[idx - 1];
}

static int lm_count_val(LmValue v) {
    if (v.kind == 5) return v.list->len;
    if (v.kind == 6) return v.rec->len;
    if (v.kind == 4) return (int)strlen(v.s);
    lm_die("count needs a list or text.");
    return 0;
}

typedef struct LmBuf { char* d; size_t len; size_t cap; } LmBuf;
static void lm_buf_init(LmBuf* b) { b->d = NULL; b->len = 0; b->cap = 0; }
static void lm_buf_add(LmBuf* b, const char* s, size_t n) {
    if (b->len + n + 1 > b->cap) {
        size_t nc = b->cap ? b->cap * 2 : 64;
        while (nc < b->len + n + 1) nc *= 2;
        b->d = (char*)realloc(b->d, nc);
        if (!b->d) lm_die("lumel ran out of memory.");
        b->cap = nc;
    }
    if (n) memcpy(b->d + b->len, s, n);
    b->len += n;
    b->d[b->len] = '\0';
}
static void lm_buf_adds(LmBuf* b, const char* s) { lm_buf_add(b, s, strlen(s)); }
static void lm_buf_free(LmBuf* b) { free(b->d); b->d = NULL; b->len = b->cap = 0; }

static void lm_display(LmBuf* b, LmValue v) {
    int i;
    if (v.kind == 1) {
        char nb[64];
        if (v.num == (double)(long long)v.num && fabs(v.num) < 1e15) snprintf(nb, sizeof(nb), "%lld", (long long)v.num);
        else snprintf(nb, sizeof(nb), "%.15g", v.num);
        lm_buf_adds(b, nb);
    } else if (v.kind == 2) lm_buf_adds(b, v.b ? "true" : "false");
    else if (v.kind == 3) lm_buf_adds(b, "nothing");
    else if (v.kind == 4) lm_buf_adds(b, v.s ? v.s : "");
    else if (v.kind == 5) {
        lm_buf_adds(b, "[");
        for (i = 0; i < v.list->len; i++) {
            if (i) lm_buf_adds(b, ", ");
            lm_display(b, v.list->items[i]);
        }
        lm_buf_adds(b, "]");
    } else if (v.kind == 6) {
        lm_buf_adds(b, "{");
        for (i = 0; i < v.rec->len; i++) {
            if (i) lm_buf_adds(b, ", ");
            lm_buf_adds(b, v.rec->keys[i]);
            lm_buf_adds(b, ": ");
            lm_display(b, v.rec->vals[i]);
        }
        lm_buf_adds(b, "}");
    }
}

static char* lm_to_text_buf(LmValue v) {
    LmBuf b;
    char* out;
    lm_buf_init(&b);
    lm_display(&b, v);
    out = lm_copy_str(b.d ? b.d : "");
    lm_buf_free(&b);
    return out;
}

static LmValue lm_bi_text(LmValue v) { return lm_text(lm_to_text_buf(v)); }
static unsigned int lm_rotr32(unsigned int x, int n) { return (x >> n) | (x << (32 - n)); }
static LmValue lm_bi_sha256(LmValue v) {
    static const unsigned int k[64] = {
        0x428a2f98u,0x71374491u,0xb5c0fbcfu,0xe9b5dba5u,0x3956c25bu,0x59f111f1u,0x923f82a4u,0xab1c5ed5u,
        0xd807aa98u,0x12835b01u,0x243185beu,0x550c7dc3u,0x72be5d74u,0x80deb1feu,0x9bdc06a7u,0xc19bf174u,
        0xe49b69c1u,0xefbe4786u,0x0fc19dc6u,0x240ca1ccu,0x2de92c6fu,0x4a7484aau,0x5cb0a9dcu,0x76f988dau,
        0x983e5152u,0xa831c66du,0xb00327c8u,0xbf597fc7u,0xc6e00bf3u,0xd5a79147u,0x06ca6351u,0x14292967u,
        0x27b70a85u,0x2e1b2138u,0x4d2c6dfcu,0x53380d13u,0x650a7354u,0x766a0abbu,0x81c2c92eu,0x92722c85u,
        0xa2bfe8a1u,0xa81a664bu,0xc24b8b70u,0xc76c51a3u,0xd192e819u,0xd6990624u,0xf40e3585u,0x106aa070u,
        0x19a4c116u,0x1e376c08u,0x2748774cu,0x34b0bcb5u,0x391c0cb3u,0x4ed8aa4au,0x5b9cca4fu,0x682e6ff3u,
        0x748f82eeu,0x78a5636fu,0x84c87814u,0x8cc70208u,0x90befffau,0xa4506cebu,0xbef9a3f7u,0xc67178f2u
    };
    unsigned int h[8] = { 0x6a09e667u,0xbb67ae85u,0x3c6ef372u,0xa54ff53au,0x510e527fu,0x9b05688cu,0x1f83d9abu,0x5be0cd19u };
    const char* src;
    size_t len, total, off;
    unsigned char* msg;
    char hex[65];
    const char* hx = "0123456789abcdef";
    int i;
    if (v.kind == 4) src = v.s; else src = lm_to_text_buf(v);
    len = strlen(src);
    total = ((len + 9 + 63) / 64) * 64;
    msg = (unsigned char*)calloc(1, total);
    if (!msg) lm_die("lumel ran out of memory.");
    if (len) memcpy(msg, src, len);
    if (v.kind != 4) free((void*)src);
    msg[len] = 0x80;
    {
        unsigned long long bits = (unsigned long long)len * 8ULL;
        for (i = 0; i < 8; i++) msg[total - 1 - i] = (unsigned char)(bits >> (8 * i));
    }
    for (off = 0; off < total; off += 64) {
        unsigned int w[64], a, b, c, d, e, f, g, hh, s0, s1, ch, maj, t1, t2;
        for (i = 0; i < 16; i++) w[i] = ((unsigned int)msg[off + 4 * i] << 24) | ((unsigned int)msg[off + 4 * i + 1] << 16) | ((unsigned int)msg[off + 4 * i + 2] << 8) | (unsigned int)msg[off + 4 * i + 3];
        for (i = 16; i < 64; i++) {
            s0 = lm_rotr32(w[i - 15], 7) ^ lm_rotr32(w[i - 15], 18) ^ (w[i - 15] >> 3);
            s1 = lm_rotr32(w[i - 2], 17) ^ lm_rotr32(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        a = h[0]; b = h[1]; c = h[2]; d = h[3]; e = h[4]; f = h[5]; g = h[6]; hh = h[7];
        for (i = 0; i < 64; i++) {
            s1 = lm_rotr32(e, 6) ^ lm_rotr32(e, 11) ^ lm_rotr32(e, 25);
            ch = (e & f) ^ ((~e) & g);
            t1 = hh + s1 + ch + k[i] + w[i];
            s0 = lm_rotr32(a, 2) ^ lm_rotr32(a, 13) ^ lm_rotr32(a, 22);
            maj = (a & b) ^ (a & c) ^ (b & c);
            t2 = s0 + maj;
            hh = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
    }
    free(msg);
    for (i = 0; i < 8; i++) {
        unsigned int val = h[i];
        int j;
        for (j = 7; j >= 0; j--) {
            hex[i * 8 + j] = hx[val & 15u];
            val >>= 4;
        }
    }
    hex[64] = '\0';
    return lm_text(hex);
}
static LmValue lm_bi_say(LmValue v) { char* s = lm_to_text_buf(v); printf("%s\n", s); free(s); return lm_null(); }
static LmValue lm_bi_err(LmValue v) { char* s = lm_to_text_buf(v); fprintf(stderr, "%s\n", s); free(s); return lm_null(); }
static LmValue lm_bi_exit(LmValue v) { exit((int)lm_as_num(v)); return lm_null(); }

static LmValue lm_add(LmValue a, LmValue b) {
    if (a.kind == 1 && b.kind == 1) return lm_num(a.num + b.num);
    if (a.kind == 4 && b.kind == 4) {
        size_t n = strlen(a.s) + strlen(b.s);
        char* s = (char*)malloc(n + 1);
        if (!s) lm_die("lumel ran out of memory.");
        strcpy(s, a.s); strcat(s, b.s);
        { LmValue v = lm_null(); v.kind = 4; v.s = s; return v; }
    }
    lm_die("+ needs two numbers or two texts.");
    return lm_null();
}
static LmValue lm_sub(LmValue a, LmValue b) { return lm_num(lm_as_num(a) - lm_as_num(b)); }
static LmValue lm_mul(LmValue a, LmValue b) { return lm_num(lm_as_num(a) * lm_as_num(b)); }
static LmValue lm_div(LmValue a, LmValue b) { double y = lm_as_num(b); if (y == 0.0) lm_die("you divided by zero."); return lm_num(lm_as_num(a) / y); }
static LmValue lm_mod(LmValue a, LmValue b) { double y = lm_as_num(b); if (y == 0.0) lm_die("you used % with zero."); return lm_num(fmod(lm_as_num(a), y)); }
static LmValue lm_neg(LmValue a) { return lm_num(-lm_as_num(a)); }
static LmValue lm_not(LmValue a) { return lm_bool(!lm_truth(a)); }
static LmValue lm_and(LmValue a, LmValue b) { return lm_bool(lm_truth(a) && lm_truth(b)); }
static LmValue lm_or(LmValue a, LmValue b) { return lm_bool(lm_truth(a) || lm_truth(b)); }

static int lm_equal(LmValue a, LmValue b) {
    if (a.kind != b.kind) return 0;
    if (a.kind == 1) return a.num == b.num;
    if (a.kind == 2) return a.b == b.b;
    if (a.kind == 3) return 1;
    if (a.kind == 4) return strcmp(a.s, b.s) == 0;
    if (a.kind == 5) return a.list == b.list;
    return 0;
}
static LmValue lm_eq(LmValue a, LmValue b) { return lm_bool(lm_equal(a, b)); }
static LmValue lm_ne(LmValue a, LmValue b) { return lm_bool(!lm_equal(a, b)); }
static int lm_cmp(LmValue a, LmValue b) {
    if (a.kind == 1 && b.kind == 1) return (a.num > b.num) - (a.num < b.num);
    if (a.kind == 4 && b.kind == 4) return strcmp(a.s, b.s);
    lm_die("comparison needs two numbers or two texts.");
    return 0;
}
static LmValue lm_lt(LmValue a, LmValue b) { return lm_bool(lm_cmp(a, b) < 0); }
static LmValue lm_le(LmValue a, LmValue b) { return lm_bool(lm_cmp(a, b) <= 0); }
static LmValue lm_gt(LmValue a, LmValue b) { return lm_bool(lm_cmp(a, b) > 0); }
static LmValue lm_ge(LmValue a, LmValue b) { return lm_bool(lm_cmp(a, b) >= 0); }

static LmValue lm_bi_number(LmValue v) {
    if (v.kind == 1) return v;
    if (v.kind != 4) lm_die("number needs text or a number.");
    { char* end = NULL; double d = strtod(v.s, &end); if (end == v.s || *end != '\0') lm_die("that text is not a number."); return lm_num(d); }
}
static LmValue lm_bi_count(LmValue v) { return lm_num((double)lm_count_val(v)); }
static LmValue lm_bi_text_at(LmValue s, LmValue idxv) {
    static const char* last_s = NULL;
    static size_t last_len = 0;
    size_t len, pos; char buf[2];
    if (s.kind != 4) lm_die("text_at needs text and a position.");
    if (s.s == last_s) len = last_len;
    else { len = strlen(s.s); last_s = s.s; last_len = len; }
    pos = (size_t)lm_as_num(idxv);
    if (pos < 1 || pos > len) return lm_text("");
    buf[0] = s.s[pos - 1]; buf[1] = '\0';
    return lm_text(buf);
}
static LmValue lm_bi_text_find(LmValue s, LmValue needle, LmValue startv) {
    size_t start, len;
    const char* p;
    if (s.kind != 4 || needle.kind != 4) lm_die("text_find needs three values.");
    start = (size_t)lm_as_num(startv); len = strlen(s.s);
    if (start < 1) start = 1;
    if (start > len) return lm_num(0);
    p = strstr(s.s + start - 1, needle.s);
    return lm_num(p ? (double)(p - s.s + 1) : 0);
}
static LmValue lm_bi_text_part(LmValue s, LmValue startv, LmValue lenv) {
    size_t start, len, slen; char* out; LmValue v;
    if (s.kind != 4) lm_die("text_part needs text, a start and a length.");
    slen = strlen(s.s); start = (size_t)lm_as_num(startv); len = (size_t)lm_as_num(lenv);
    if (start < 1) start = 1;
    if (start > slen + 1) start = slen + 1;
    if (len > slen - (start - 1)) len = slen - (start - 1);
    out = (char*)malloc(len + 1);
    if (!out) lm_die("lumel ran out of memory.");
    memcpy(out, s.s + start - 1, len); out[len] = '\0';
    v = lm_text(out); free(out); return v;
}
static LmValue lm_bi_append(LmValue list, LmValue item) { return lm_append(list, item); }
static LmValue lm_bi_remove(LmValue list, LmValue pos) { return lm_remove(list, pos); }
static LmValue lm_bi_index(LmValue base, LmValue idx) { return lm_index(base, idx); }

static LmValue lm_bi_find(LmValue list, LmValue item) {
    int i;
    if (list.kind == 5) {
        for (i = 0; i < list.list->len; i++) if (lm_equal(list.list->items[i], item)) return lm_num((double)(i + 1));
        return lm_num(0);
    }
    if (list.kind == 4 && item.kind == 4) {
        char* p = strstr(list.s, item.s);
        return lm_num(p ? (double)(p - list.s + 1) : 0);
    }
    lm_die("find needs a list or text.");
    return lm_num(0);
}

static LmValue lm_bi_split(LmValue tv, LmValue sepv) {
    LmValue out = lm_list_new();
    if (tv.kind != 4 || sepv.kind != 4) lm_die("split needs two texts.");
    if (sepv.s[0] == '\0') {
        size_t i;
        for (i = 0; i < strlen(tv.s); i++) {
            char c[2]; c[0] = tv.s[i]; c[1] = '\0';
            lm_append(out, lm_text(c));
        }
        return out;
    }
    {
        const char* p = tv.s;
        size_t sl = strlen(sepv.s);
        for (;;) {
            const char* q = strstr(p, sepv.s);
            if (!q) { lm_append(out, lm_text(p)); break; }
            {
                size_t n = (size_t)(q - p);
                char* part = (char*)malloc(n + 1);
                memcpy(part, p, n); part[n] = '\0';
                lm_append(out, lm_text(part));
                free(part);
            }
            p = q + sl;
        }
    }
    return out;
}

static LmValue lm_bi_join(LmValue list, LmValue sepv) {
    LmBuf b;
    int i;
    if (list.kind != 5 || sepv.kind != 4) lm_die("join needs a list and text.");
    lm_buf_init(&b);
    for (i = 0; i < list.list->len; i++) {
        char* s;
        if (i) lm_buf_adds(&b, sepv.s);
        s = lm_to_text_buf(list.list->items[i]);
        lm_buf_adds(&b, s);
        free(s);
    }
    { LmValue v = lm_text(b.d ? b.d : ""); lm_buf_free(&b); return v; }
}

static LmValue lm_bi_trim(LmValue v) {
    size_t a, b;
    if (v.kind != 4) lm_die("trim needs text.");
    a = 0; b = strlen(v.s);
    while (a < b && isspace((unsigned char)v.s[a])) a++;
    while (b > a && isspace((unsigned char)v.s[b - 1])) b--;
    { size_t n = b - a; char* s = (char*)malloc(n + 1); memcpy(s, v.s + a, n); s[n] = '\0'; { LmValue r = lm_null(); r.kind = 4; r.s = s; return r; } }
}
static LmValue lm_bi_lower(LmValue v) {
    size_t i, n; char* s;
    if (v.kind != 4) lm_die("lower needs text.");
    n = strlen(v.s); s = (char*)malloc(n + 1);
    for (i = 0; i < n; i++) s[i] = (char)tolower((unsigned char)v.s[i]);
    s[n] = '\0'; { LmValue r = lm_null(); r.kind = 4; r.s = s; return r; }
}
static LmValue lm_bi_upper(LmValue v) {
    size_t i, n; char* s;
    if (v.kind != 4) lm_die("upper needs text.");
    n = strlen(v.s); s = (char*)malloc(n + 1);
    for (i = 0; i < n; i++) s[i] = (char)toupper((unsigned char)v.s[i]);
    s[n] = '\0'; { LmValue r = lm_null(); r.kind = 4; r.s = s; return r; }
}

static LmValue lm_bi_read_path(LmValue p) {
    FILE* f; LmBuf b; char buf[8192]; size_t n;
    if (p.kind != 4) lm_die("read_path needs a text path.");
    f = fopen(p.s, "rb");
    if (!f) lm_die("could not read the file.");
    lm_buf_init(&b);
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) lm_buf_add(&b, buf, n);
    fclose(f);
    { LmValue v = lm_text(b.d ? b.d : ""); lm_buf_free(&b); return v; }
}
static LmValue lm_bi_write_path(LmValue p, LmValue tx) {
    FILE* f;
    if (p.kind != 4 || tx.kind != 4) lm_die("write_path needs a path text and a text value.");
    f = fopen(p.s, "wb");
    if (!f) lm_die("could not write the file.");
    fwrite(tx.s, 1, strlen(tx.s), f);
    fclose(f);
    return lm_null();
}
static LmValue lm_bi_file_exists(LmValue p) {
    DWORD a;
    if (p.kind != 4) lm_die("file_exists needs a text path.");
    a = GetFileAttributesA(p.s);
    return lm_bool(a != INVALID_FILE_ATTRIBUTES);
}
static LmValue lm_bi_remove_file(LmValue p) {
    if (p.kind != 4) lm_die("remove_file needs a text path.");
    DeleteFileA(p.s);
    return lm_null();
}
static LmValue lm_bi_make_dir(LmValue p) {
    if (p.kind != 4) lm_die("make_dir needs a text path.");
    CreateDirectoryA(p.s, NULL);
    return lm_null();
}
static LmValue lm_bi_list_dir(LmValue p) {
    LmValue out = lm_list_new();
    WIN32_FIND_DATAA fd;
    HANDLE h;
    char pat[4096];
    if (p.kind != 4) lm_die("list_dir needs a text path.");
    snprintf(pat, sizeof(pat), "%s\\*", p.s);
    h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) lm_die("could not list the folder.");
    do {
        if (strcmp(fd.cFileName, ".") != 0 && strcmp(fd.cFileName, "..") != 0) lm_append(out, lm_text(fd.cFileName));
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    return out;
}
static LmValue lm_bi_path_join(LmValue a, LmValue b) {
    char* s; size_t n;
    if (a.kind != 4 || b.kind != 4) lm_die("path_join needs two texts.");
    n = strlen(a.s) + strlen(b.s) + 2;
    s = (char*)malloc(n);
    if (a.s[0] && (a.s[strlen(a.s) - 1] == '\\' || a.s[strlen(a.s) - 1] == '/')) snprintf(s, n, "%s%s", a.s, b.s);
    else snprintf(s, n, "%s\\%s", a.s, b.s);
    { LmValue v = lm_null(); v.kind = 4; v.s = s; return v; }
}
static LmValue lm_bi_file_name(LmValue p) {
    char* a; char* b; char* r;
    if (p.kind != 4) lm_die("file_name needs a text path.");
    a = strrchr(p.s, '\\'); b = strrchr(p.s, '/');
    if (b && (!a || b > a)) a = b;
    r = a ? a + 1 : p.s;
    return lm_text(r);
}
static LmValue lm_bi_dir_name(LmValue p) {
    char* s; char* a; char* b;
    if (p.kind != 4) lm_die("dir_name needs a text path.");
    s = lm_copy_str(p.s);
    a = strrchr(s, '\\'); b = strrchr(s, '/');
    if (b && (!a || b > a)) a = b;
    if (a) *a = '\0';
    { LmValue v = lm_null(); v.kind = 4; v.s = s; return v; }
}
static LmValue lm_bi_temp_dir(void) {
    char buf[4096];
    DWORD n = GetTempPathA(4096, buf);
    if (n == 0 || n >= 4096) return lm_text(".");
    while (n > 1 && (buf[n - 1] == '\\' || buf[n - 1] == '/')) buf[--n] = '\0';
    return lm_text(buf);
}
static LmValue lm_bi_temp_path(LmValue nm) {
    if (nm.kind != 4) lm_die("temp_path needs a file name text.");
    return lm_bi_path_join(lm_bi_temp_dir(), nm);
}
static LmValue lm_bi_args(void) {
    LmValue out = lm_list_new();
    int i;
    for (i = 1; i < lm_argc; i++) lm_append(out, lm_text(lm_argv[i]));
    return out;
}
static LmValue lm_bi_exe_path(void) {
    char buf[4096];
    DWORD n = GetModuleFileNameA(NULL, buf, 4096);
    if (n == 0 || n >= 4096) return lm_text("");
    buf[n] = '\0';
    { LmValue v = lm_null(); v.kind = 4; v.s = lm_copy_str(buf); return v; }
}

static int lm_file_exists_c(const char* p) { return GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES; }

static LmValue lm_bi_c_compile(LmValue cpathv, LmValue outv) {
    char cpath[4096], outpath[4096], vcvars[4096], bat[4096], logp[4096], codep[4096], tdir[4096], respath[4096], objp[4096];
    char cmd[8192];
    int id;
    FILE* f;
    char* logtext;
    int code = 1;
    if (cpathv.kind != 4 || outv.kind != 4) lm_die("c_compile needs two paths.");
    _fullpath(cpath, cpathv.s, 4096);
    _fullpath(outpath, outv.s, 4096);
    vcvars[0] = '\0';
    if (lm_file_exists_c("tools\\w64devkit\\bin\\gcc.exe")) {
        snprintf(cmd, sizeof(cmd), "\"tools\\w64devkit\\bin\\gcc.exe\" -O2 -std=c11 \"%s\" -o \"%s\" >\"%s\" 2>&1", cpath, outpath, "");
        /* GCC path is intentionally simple; use MSVC on this machine. */
    }
    if (getenv("LUMEL_VCVARS")) snprintf(vcvars, sizeof(vcvars), "%s", getenv("LUMEL_VCVARS"));
    if (!vcvars[0]) {
        const char* tries[] = {
            "C:\\Program Files\\Microsoft Visual Studio\\18\\Community\\VC\\Auxiliary\\Build\\vcvars64.bat",
            "C:\\Program Files\\Microsoft Visual Studio\\2022\\Community\\VC\\Auxiliary\\Build\\vcvars64.bat",
            "C:\\Program Files\\Microsoft Visual Studio\\2022\\Professional\\VC\\Auxiliary\\Build\\vcvars64.bat",
            "C:\\Program Files\\Microsoft Visual Studio\\2022\\BuildTools\\VC\\Auxiliary\\Build\\vcvars64.bat",
            "C:\\Program Files (x86)\\Microsoft Visual Studio\\2022\\BuildTools\\VC\\Auxiliary\\Build\\vcvars64.bat"
        };
        int i;
        for (i = 0; i < (int)(sizeof(tries) / sizeof(tries[0])); i++) {
            if (lm_file_exists_c(tries[i])) { snprintf(vcvars, sizeof(vcvars), "%s", tries[i]); break; }
        }
    }
    if (!vcvars[0]) return lm_list_from(2, (LmValue[]){ lm_bool(0), lm_text("I could not find a C compiler. Set LUMEL_VCVARS to vcvars64.bat, or put GCC in tools/w64devkit.") });
    id = (int)_getpid();
    snprintf(tdir, sizeof(tdir), "%s", lm_bi_temp_dir().s);
    snprintf(bat, sizeof(bat), "%s\\lumel_build_%d.bat", lm_bi_temp_dir().s, id);
    snprintf(logp, sizeof(logp), "%s\\lumel_build_%d.log", lm_bi_temp_dir().s, id);
    snprintf(codep, sizeof(codep), "%s\\lumel_build_%d.code", lm_bi_temp_dir().s, id);
    respath[0] = '\0';
    if (getenv("LUMEL_RESOURCE") && getenv("LUMEL_RESOURCE")[0]) {
        _fullpath(respath, getenv("LUMEL_RESOURCE"), 4096);
        if (!lm_file_exists_c(respath)) respath[0] = '\0';
    }
    f = fopen(bat, "wb");
    if (!f) return lm_list_from(2, (LmValue[]){ lm_bool(0), lm_text("I could not write the build script.") });
    if (respath[0]) {
        snprintf(objp, sizeof(objp), "%s\\lumel_build_%d.obj", lm_bi_temp_dir().s, id);
        fprintf(f, "@echo off\r\ncall \"%s\" >nul 2>nul\r\nif errorlevel 1 exit /b 3\r\ncd /d \"%s\"\r\ncl /nologo /TC /std:c11 /O2 /c /Fo:\"%s\" \"%s\" >\"%s\" 2>&1\r\nif errorlevel 1 goto fail\r\nlink /nologo /OUT:\"%s\" \"%s\" \"%s\" >>\"%s\" 2>&1\r\nif errorlevel 1 goto fail\r\necho 0 > \"%s\"\r\nexit /b 0\r\n:fail\r\necho 1 > \"%s\"\r\nexit /b 1\r\n", vcvars, tdir, objp, cpath, logp, outpath, objp, respath, logp, codep, codep);
    } else {
        fprintf(f, "@echo off\r\ncall \"%s\" >nul 2>nul\r\nif errorlevel 1 exit /b 3\r\ncd /d \"%s\"\r\ncl /nologo /TC /std:c11 /O2 /Fe:\"%s\" \"%s\" >\"%s\" 2>&1\r\necho %%errorlevel%% > \"%s\"\r\nexit /b %%errorlevel%%\r\n", vcvars, tdir, outpath, cpath, logp, codep);
    }
    fclose(f);
    snprintf(cmd, sizeof(cmd), "\"%s\"", bat);
    system(cmd);
    f = fopen(codep, "rb");
    if (f) { if (fscanf(f, "%d", &code) != 1) code = 1; fclose(f); }
    logtext = "";
    f = fopen(logp, "rb");
    if (f) {
        long n; char* buf;
        fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET);
        buf = (char*)malloc((size_t)n + 1);
        if (buf) { fread(buf, 1, (size_t)n, f); buf[n] = '\0'; logtext = buf; }
        fclose(f);
    }
    DeleteFileA(bat); DeleteFileA(logp); DeleteFileA(codep);
    if (respath[0]) DeleteFileA(objp);
    { LmValue res = lm_list_from(2, (LmValue[]){ lm_bool(code == 0), lm_text(logtext) }); if (logtext[0]) free(logtext); return res; }
}

static LmValue lm_bi_env(LmValue namev) {
    char buf[4096];
    DWORD n;
    if (namev.kind != 4) lm_die("env needs a name text.");
    n = GetEnvironmentVariableA(namev.s, buf, 4096);
    if (n == 0 || n >= 4096) return lm_text("");
    buf[n] = '\0';
    return lm_text(buf);
}

static void lm_cmd_arg(LmBuf* b, const char* s) {
    lm_buf_adds(b, " \"");
    lm_buf_adds(b, s);
    lm_buf_adds(b, "\"");
}

static LmValue lm_bi_run_tool(LmValue pv, LmValue av, LmValue inv) {
    char tdir[4096], bat[4096], outp[4096], errp[4096], codep[4096], inp[4096], cmd[8192];
    int id = (int)_getpid();
    FILE* f;
    LmBuf line;
    int i, code = 1;
    char* outtext = "";
    char* errtext = "";
    LmValue r;
    if (pv.kind != 4 || av.kind != 5 || inv.kind != 4) lm_die("run_tool needs a path, an args list, and input text.");
    snprintf(tdir, sizeof(tdir), "%s", lm_bi_temp_dir().s);
    snprintf(bat, sizeof(bat), "%s\\lumel_run_%d.bat", tdir, id);
    snprintf(outp, sizeof(outp), "%s\\lumel_run_%d.out", tdir, id);
    snprintf(errp, sizeof(errp), "%s\\lumel_run_%d.err", tdir, id);
    snprintf(codep, sizeof(codep), "%s\\lumel_run_%d.code", tdir, id);
    snprintf(inp, sizeof(inp), "%s\\lumel_run_%d.in", tdir, id);
    f = fopen(bat, "wb");
    if (!f) return lm_list_from(4, (LmValue[]){ lm_bool(0), lm_num(-1), lm_text(""), lm_text("I could not write the run script.") });
    fprintf(f, "@echo off\r\ncd /d \"%s\"\r\n", tdir);
    lm_buf_init(&line);
    lm_buf_adds(&line, "\""); lm_buf_adds(&line, pv.s); lm_buf_adds(&line, "\"");
    for (i = 0; i < av.list->len; i++) {
        if (av.list->items[i].kind != 4) { fclose(f); lm_die("run_tool args must be text items."); }
        lm_cmd_arg(&line, av.list->items[i].s);
    }
    fprintf(f, "%s >\"%s\" 2>\"%s\"", line.d ? line.d : "", outp, errp);
    if (inv.kind == 4 && inv.s[0]) {
        FILE* fi = fopen(inp, "wb");
        if (fi) { fwrite(inv.s, 1, strlen(inv.s), fi); fclose(fi); }
        fprintf(f, " <\"%s\"", inp);
    } else {
        fprintf(f, " <NUL");
    }
    fprintf(f, "\r\necho %%errorlevel%% > \"%s\"\r\nexit /b %%errorlevel%%\r\n", codep);
    fclose(f);
    lm_buf_free(&line);
    snprintf(cmd, sizeof(cmd), "\"%s\"", bat);
    system(cmd);
    f = fopen(codep, "rb");
    if (f) { if (fscanf(f, "%d", &code) != 1) code = 1; fclose(f); }
    f = fopen(outp, "rb");
    if (f) { long n; char* b; fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET); b = (char*)malloc((size_t)n + 1); if (b) { fread(b, 1, (size_t)n, f); b[n] = '\0'; outtext = b; } fclose(f); }
    f = fopen(errp, "rb");
    if (f) { long n; char* b; fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET); b = (char*)malloc((size_t)n + 1); if (b) { fread(b, 1, (size_t)n, f); b[n] = '\0'; errtext = b; } fclose(f); }
    DeleteFileA(bat); DeleteFileA(outp); DeleteFileA(errp); DeleteFileA(codep); DeleteFileA(inp);
    r = lm_list_from(4, (LmValue[]){ lm_bool(code == 0), lm_num((double)code), lm_text(outtext), lm_text(errtext) });
    if (outtext[0]) free(outtext);
    if (errtext[0]) free(errtext);
    return r;
}

static LmValue lm_bi_abs(LmValue a) { return lm_num(fabs(lm_as_num(a))); }
static LmValue lm_bi_sqrt(LmValue a) { return lm_num(sqrt(lm_as_num(a))); }
static LmValue lm_bi_power(LmValue a, LmValue b) { return lm_num(pow(lm_as_num(a), lm_as_num(b))); }
static LmValue lm_bi_ceil(LmValue a) { return lm_num(ceil(lm_as_num(a))); }
static LmValue lm_bi_sin(LmValue a) { return lm_num(sin(lm_as_num(a))); }
static LmValue lm_bi_cos(LmValue a) { return lm_num(cos(lm_as_num(a))); }
static LmValue lm_bi_tan(LmValue a) { return lm_num(tan(lm_as_num(a))); }
static LmValue lm_bi_log(LmValue a) { return lm_num(log(lm_as_num(a))); }
static LmValue lm_bi_exp(LmValue a) { return lm_num(exp(lm_as_num(a))); }
static LmValue lm_bi_starts_with(LmValue s, LmValue p) {
    if (s.kind != 4 || p.kind != 4) lm_die("starts_with needs two texts.");
    return lm_bool(strncmp(s.s, p.s, strlen(p.s)) == 0);
}
static LmValue lm_bi_ends_with(LmValue s, LmValue p) {
    size_t ls, lp;
    if (s.kind != 4 || p.kind != 4) lm_die("ends_with needs two texts.");
    ls = strlen(s.s); lp = strlen(p.s);
    if (lp > ls) return lm_bool(0);
    return lm_bool(strcmp(s.s + ls - lp, p.s) == 0);
}
static LmValue lm_bi_contains(LmValue s, LmValue p) {
    if (s.kind == 4 && p.kind == 4) return lm_bool(strstr(s.s, p.s) != NULL);
    if (s.kind == 5) return lm_bi_find(s, p);
    lm_die("contains needs text or a list.");
    return lm_bool(0);
}
static LmValue lm_bi_replace(LmValue s, LmValue oldv, LmValue newv) {
    LmBuf b; const char* p; size_t ol;
    if (s.kind != 4 || oldv.kind != 4 || newv.kind != 4) lm_die("replace needs three texts.");
    ol = strlen(oldv.s);
    if (ol == 0) return s;
    lm_buf_init(&b); p = s.s;
    for (;;) {
        const char* q = strstr(p, oldv.s);
        if (!q) { lm_buf_adds(&b, p); break; }
        lm_buf_add(&b, p, (size_t)(q - p));
        lm_buf_adds(&b, newv.s);
        p = q + ol;
    }
    { LmValue r = lm_text(b.d ? b.d : ""); lm_buf_free(&b); return r; }
}
static LmValue lm_bi_reverse(LmValue v) {
    if (v.kind == 4) {
        size_t n = strlen(v.s), i; char* s = (char*)malloc(n + 1);
        for (i = 0; i < n; i++) s[i] = v.s[n - 1 - i];
        s[n] = '\0';
        { LmValue r = lm_null(); r.kind = 4; r.s = s; return r; }
    }
    if (v.kind == 5) {
        LmValue out = lm_list_from(v.list->len, v.list->items);
        int i;
        for (i = 0; i < out.list->len / 2; i++) { LmValue t = out.list->items[i]; out.list->items[i] = out.list->items[out.list->len - 1 - i]; out.list->items[out.list->len - 1 - i] = t; }
        return out;
    }
    lm_die("reverse needs text or a list.");
    return lm_null();
}
static LmValue lm_bi_slice(LmValue v, LmValue startv, LmValue lenv) {
    int st = (int)lm_as_num(startv), ln = (int)lm_as_num(lenv), i;
    if (v.kind == 5) {
        LmValue out;
        if (st < 1 || ln < 0 || st - 1 + ln > v.list->len) lm_die("slice position is outside the list.");
        out = lm_list_new();
        for (i = 0; i < ln; i++) lm_append(out, v.list->items[st - 1 + i]);
        return out;
    }
    if (v.kind == 4) {
        int n = (int)strlen(v.s); char* s;
        if (st < 1 || ln < 0 || st - 1 + ln > n) lm_die("slice position is outside the text.");
        s = (char*)malloc((size_t)ln + 1); memcpy(s, v.s + st - 1, (size_t)ln); s[ln] = '\0';
        { LmValue r = lm_null(); r.kind = 4; r.s = s; return r; }
    }
    lm_die("slice needs text or a list.");
    return lm_null();
}
static LmValue lm_bi_input(LmValue prompt) {
    char buf[4096];
    if (prompt.kind == 4 && prompt.s[0]) { printf("%s", prompt.s); fflush(stdout); }
    if (!fgets(buf, sizeof(buf), stdin)) return lm_text("");
    { size_t n = strlen(buf); while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r')) buf[--n] = '\0'; return lm_text(buf); }
}
static LmValue lm_bi_clock_ms(void) { return lm_num((double)GetTickCount64()); }
static LmValue lm_bi_sleep_ms(LmValue msv) { Sleep((DWORD)lm_as_num(msv)); return lm_null(); }
static LmValue lm_bi_random(void) { return lm_num((double)rand() / (double)RAND_MAX); }
static LmValue lm_bi_copy_file(LmValue a, LmValue b) {
    if (a.kind != 4 || b.kind != 4) lm_die("copy_file needs two paths.");
    return lm_bool(CopyFileA(a.s, b.s, FALSE) != 0);
}
static LmValue lm_bi_file_size(LmValue p) {
    FILE* f; long n;
    if (p.kind != 4) lm_die("file_size needs a path.");
    f = fopen(p.s, "rb"); if (!f) return lm_num(-1);
    fseek(f, 0, SEEK_END); n = ftell(f); fclose(f); return lm_num((double)n);
}
static LmValue lm_bi_read_lines(LmValue p) {
    LmValue all = lm_bi_read_path(p);
    return lm_bi_split(all, lm_text("\n"));
}
static LmValue lm_bi_write_lines(LmValue p, LmValue list) {
    return lm_bi_write_path(p, lm_bi_join(list, lm_text("\n")));
}

static LmValue lm_bi_min(LmValue a, LmValue b) { double x = lm_as_num(a), y = lm_as_num(b); return lm_num(x < y ? x : y); }
static LmValue lm_bi_max(LmValue a, LmValue b) { double x = lm_as_num(a), y = lm_as_num(b); return lm_num(x > y ? x : y); }
static LmValue lm_bi_floor(LmValue a) { return lm_num(floor(lm_as_num(a))); }
static LmValue lm_bi_round(LmValue a) { return lm_num(floor(lm_as_num(a) + 0.5)); }
