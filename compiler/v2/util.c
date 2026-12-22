#include "lumel2.h"
#include <stdarg.h>
#include "embed_v2.h"

void str_init(Str* s) { s->d = NULL; s->len = 0; s->cap = 0; }
void str_addn(Str* s, const char* t, size_t n) {
    if (s->len + n + 1 > s->cap) {
        size_t nc = s->cap ? s->cap * 2 : 64;
        while (nc < s->len + n + 1) nc *= 2;
        s->d = (char*)xrealloc(s->d, nc);
        s->cap = nc;
    }
    if (n) memcpy(s->d + s->len, t, n);
    s->len += n;
    s->d[s->len] = 0;
}
void str_add(Str* s, const char* t) { str_addn(s, t, strlen(t)); }
void str_addc(Str* s, char c) { str_addn(s, &c, 1); }
void str_addf(Str* s, const char* fmt, ...) {
    va_list ap, cp;
    int n;
    va_start(ap, fmt);
    va_copy(cp, ap);
    n = vsnprintf(NULL, 0, fmt, cp);
    va_end(cp);
    if (n > 0) {
        char* tmp = (char*)xmalloc((size_t)n + 1);
        vsnprintf(tmp, (size_t)n + 1, fmt, ap);
        str_addn(s, tmp, (size_t)n);
        free(tmp);
    }
    va_end(ap);
}
void* xmalloc(size_t n) {
    void* p = malloc(n ? n : 1);
    if (!p) { fprintf(stderr, "lumel: out of memory\n"); exit(1); }
    return p;
}
void* xrealloc(void* p, size_t n) {
    void* q = realloc(p, n ? n : 1);
    if (!q) { fprintf(stderr, "lumel: out of memory\n"); exit(1); }
    return q;
}
char* xstrdup(const char* s) {
    size_t n;
    char* p;
    if (!s) s = "";
    n = strlen(s);
    p = (char*)xmalloc(n + 1);
    memcpy(p, s, n + 1);
    return p;
}
char* xstrndup(const char* s, size_t n) {
    char* p = (char*)xmalloc(n + 1);
    memcpy(p, s, n);
    p[n] = 0;
    return p;
}
void c_error(const char* file, int line, int col, const char* fmt, ...) {
    va_list ap;
    fprintf(stderr, "%s:%d:%d: error: ", file && file[0] ? file : "?", line, col);
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fprintf(stderr, "\n");
    exit(1);
}
char* c_ident(const char* prefix, const char* name) {
    size_t n = strlen(prefix) + strlen(name) + 4;
    char* out = (char*)xmalloc(n);
    size_t i = 0, j = 0;
    while (prefix[i]) { out[i] = prefix[i]; i++; }
    for (j = 0; name[j]; j++) {
        char c = name[j];
        out[i++] = (isalnum((unsigned char)c) || c == '_') ? c : '_';
    }
    out[i] = 0;
    return out;
}
char* c_quote(const char* s) {
    Str b;
    const unsigned char* p = (const unsigned char*)s;
    str_init(&b);
    str_addc(&b, '"');
    for (; *p; p++) {
        unsigned char c = *p;
        if (c == '\\') str_add(&b, "\\\\");
        else if (c == '"') str_add(&b, "\\\"");
        else if (c == '\n') str_add(&b, "\\n");
        else if (c == '\r') str_add(&b, "\\r");
        else if (c == '\t') str_add(&b, "\\t");
        else if (c < 32 || c == 127) str_addf(&b, "\\x%02x", (unsigned)c);
        else str_addc(&b, (char)c);
    }
    str_addc(&b, '"');
    return b.d;
}

Node* node_new(int kind, int line, int col, const char* file, int n_items) {
    Node* n = (Node*)calloc(1, sizeof(Node));
    if (!n) { fprintf(stderr, "lumel: out of memory\n"); exit(1); }
    n->kind = kind;
    n->line = line;
    n->col = col;
    n->file = (char*)file;
    if (n_items > 0) {
        n->items = (Node**)calloc((size_t)n_items, sizeof(Node*));
        n->names = (char**)calloc((size_t)n_items, sizeof(char*));
    }
    return n;
}

const char* embed_runtime_src(void) { return lm2_runtime_src; }
const char* embed_module(const char* name) {
    int i;
    for (i = 0; i < lm2_nmodules; i++) {
        if (strcmp(lm2_modules[i].name, name) == 0) return lm2_modules[i].src;
    }
    return NULL;
}
int embed_module_count(void) { return lm2_nmodules; }
const char* embed_module_at(int i) { return lm2_modules[i].name; }
int embed_part_count(void) { return lm2_nmanifest; }
const char* embed_part_kind(int i) { return lm2_manifest[i].kind; }
const char* embed_part_key(int i) { return lm2_manifest[i].key; }
const char* embed_part_name(int i) { return lm2_manifest[i].name; }
size_t embed_part_bytes(int i) { return lm2_manifest[i].bytes; }
const char* embed_part_sha256(int i) { return lm2_manifest[i].sha256; }
const char* embed_part_data(int i, size_t* actual_len) {
    const Lm2Part* p = &lm2_manifest[i];
    if (strcmp(p->kind, "runtime") == 0) {
        size_t rlen = strlen(lm2_runtime_src);
        *actual_len = p->bytes;
        if (p->offset <= rlen && p->bytes <= rlen - p->offset) return lm2_runtime_src + p->offset;
        return NULL;
    }
    if (strcmp(p->kind, "module") == 0) {
        int j;
        for (j = 0; j < lm2_nmodules; j++) {
            if (strcmp(lm2_modules[j].name, p->key) == 0) {
                *actual_len = strlen(lm2_modules[j].src);
                return lm2_modules[j].src;
            }
        }
        return NULL;
    }
    if (strcmp(p->kind, "terms") == 0) {
        *actual_len = strlen(lm2_terms_src);
        return lm2_terms_src;
    }
    if (strcmp(p->kind, "vendor") == 0) {
        size_t n = 0;
        const unsigned char* raw = embed_vendor(p->key, &n);
        if (!raw) return NULL;
        *actual_len = n;
        return (const char*)raw;
    }
    return NULL;
}
const unsigned char* embed_vendor(const char* key, size_t* len_out) {
    static unsigned char* cache[8];
    static size_t cache_len[8];
    int i;
    for (i = 0; i < lm2_nvendors && i < 8; i++) {
        if (strcmp(lm2_vendors[i].key, key) == 0) {
            if (!cache[i]) {
                size_t plen = 0, olen = 0;
                unsigned char* packed = lm2_b64_decode(lm2_vendors[i].b64, &plen);
                if (plen != lm2_vendors[i].packed) {
                    fprintf(stderr, "lumel: embedded vendor data has a bad packed length.\n");
                    exit(1);
                }
                cache[i] = lm2_inflate_raw(packed, plen, lm2_vendors[i].bytes, &olen);
                free(packed);
                cache_len[i] = olen;
            }
            if (len_out) *len_out = cache_len[i];
            return cache[i];
        }
    }
    return NULL;
}

static const char* builtins[] = {
    "say","err","exit","text","sha256","number","count","text_at","text_find","text_part",
    "append","remove","find","split","join","trim","lower","upper","read_path","write_path",
    "file_exists","remove_file","make_dir","list_dir","path_join","file_name","dir_name",
    "temp_dir","temp_path","args","exe_path","c_compile","env","run_tool","type","put","get",
    "has","drop","keys","sort","abs","sqrt","power","ceil","sin","cos","tan","log","exp",
    "starts_with","ends_with","contains","replace","reverse","slice","input","clock_ms",
    "sleep_ms","random","copy_file","file_size","read_lines","write_lines","min","max","floor",
    "round","index","http_listen","http_accept","http_respond","http_redirect","open_url",
    "url_decode","url_encode","base64_encode","base64_decode","http_get","seed_random",
    "window_show","window_title","window_audio","window_stop_audio","window_save","window_toast",
    "window_exit","window_next","chmod_exec","show","fixed","error","ok","is_error","is_ok",
    "decimal","bigint","set_of","bytes","datetime","channel","send","receive","close_channel",
    "memory_used","memory_peak","memory_allocations","memory_collections","memory_os_peak_kb",
    "memory_collect","zip_create","zip_list","zip_read_text","zip_read_bytes","zip_extract",
    "json_decode_native","sqlite_exec","sqlite_query",
    NULL
};
int is_builtin_name(const char* name) {
    int i;
    for (i = 0; builtins[i]; i++) if (strcmp(builtins[i], name) == 0) return 1;
    return 0;
}
