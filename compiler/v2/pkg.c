#include "lumel2.h"
#include "pkg.h"
#include <errno.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#else
#include <dirent.h>
#include <unistd.h>
#endif

/* Local project packages for Lumel 2.0.
 *
 * lumel.json holds {"name", "version", "dependencies": {"name": "path"}}.
 * `pkg add` copies a local file or folder into lumel_packages/<name>/ and
 * records the source path. `pkg install` copies each recorded source again,
 * which makes a fresh checkout with lumel.json usable offline. Imports find
 * lumel_packages/<name>.lml or lumel_packages/<name>/main.lml. */

typedef struct PkgDep { char* name; char* source; } PkgDep;
typedef struct PkgManifest {
    char* name;
    char* version;
    PkgDep* deps;
    int ndeps, cap;
} PkgManifest;

static char* pkg_strdup(const char* s) { return xstrdup(s ? s : ""); }
static char* pkg_trim(const char* s) {
    size_t a = 0, b;
    char* out;
    while (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n') a++;
    b = strlen(s);
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) b--;
    out = (char*)xmalloc(b - a + 1);
    memcpy(out, s + a, b - a);
    out[b - a] = 0;
    return out;
}

static char* pkg_join(const char* a, const char* b) {
    size_t n = strlen(a) + strlen(b) + 2;
    char* out = (char*)xmalloc(n);
    if (!a[0]) snprintf(out, n, "%s", b);
    else if (a[strlen(a) - 1] == '/' || a[strlen(a) - 1] == '\\') snprintf(out, n, "%s%s", a, b);
    else snprintf(out, n, "%s/%s", a, b);
    return out;
}

static int pkg_is_dir(const char* path) {
#ifdef _WIN32
    DWORD a = GetFileAttributesA(path);
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
#else
    struct stat st;
    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
#endif
}

static int pkg_exists(const char* path) {
#ifdef _WIN32
    return GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES;
#else
    struct stat st;
    return stat(path, &st) == 0;
#endif
}

static int pkg_mkdir(const char* path) {
#ifdef _WIN32
    if (_mkdir(path) == 0) return 0;
#else
    if (mkdir(path, 0755) == 0) return 0;
#endif
    return errno == EEXIST ? 0 : -1;
}

static int pkg_copy_file(const char* src, const char* dst) {
    FILE* in = fopen(src, "rb");
    FILE* out;
    char buf[16384];
    size_t n;
    if (!in) return -1;
    out = fopen(dst, "wb");
    if (!out) { fclose(in); return -1; }
    while ((n = fread(buf, 1, sizeof(buf), in)) > 0) {
        if (fwrite(buf, 1, n, out) != n) { fclose(in); fclose(out); return -1; }
    }
    fclose(in);
    if (fclose(out) != 0) return -1;
    return 0;
}

static void pkg_remove_tree(const char* path) {
    if (!pkg_exists(path)) return;
    if (pkg_is_dir(path)) {
        char* pattern = pkg_join(path, "*");
#ifdef _WIN32
        WIN32_FIND_DATAA fd;
        HANDLE h = FindFirstFileA(pattern, &fd);
        if (h != INVALID_HANDLE_VALUE) {
            do {
                char* child;
                if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0) continue;
                child = pkg_join(path, fd.cFileName);
                pkg_remove_tree(child);
                free(child);
            } while (FindNextFileA(h, &fd));
            FindClose(h);
        }
        RemoveDirectoryA(path);
#else
        DIR* d = opendir(path);
        if (d) {
            struct dirent* e;
            while ((e = readdir(d)) != NULL) {
                char* child;
                if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) continue;
                child = pkg_join(path, e->d_name);
                pkg_remove_tree(child);
                free(child);
            }
            closedir(d);
        }
        rmdir(path);
#endif
        free(pattern);
    } else {
#ifdef _WIN32
        DeleteFileA(path);
#else
        remove(path);
#endif
    }
}

static int pkg_copy_tree(const char* src, const char* dst) {
    if (pkg_is_dir(src)) {
        if (pkg_mkdir(dst) != 0) return -1;
        {
            char* pattern = pkg_join(src, "*");
#ifdef _WIN32
            WIN32_FIND_DATAA fd;
            HANDLE h = FindFirstFileA(pattern, &fd);
            if (h != INVALID_HANDLE_VALUE) {
                do {
                    char* s;
                    char* d;
                    if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0) continue;
                    s = pkg_join(src, fd.cFileName);
                    d = pkg_join(dst, fd.cFileName);
                    if (pkg_copy_tree(s, d) != 0) { free(s); free(d); FindClose(h); free(pattern); return -1; }
                    free(s); free(d);
                } while (FindNextFileA(h, &fd));
                FindClose(h);
            }
            free(pattern);
#else
            DIR* dir = opendir(src);
            if (!dir) { free(pattern); return -1; }
            {
                struct dirent* e;
                while ((e = readdir(dir)) != NULL) {
                    char* s;
                    char* d;
                    if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) continue;
                    s = pkg_join(src, e->d_name);
                    d = pkg_join(dst, e->d_name);
                    if (pkg_copy_tree(s, d) != 0) { free(s); free(d); closedir(dir); free(pattern); return -1; }
                    free(s); free(d);
                }
            }
            closedir(dir);
            free(pattern);
#endif
        }
        return 0;
    }
    return pkg_copy_file(src, dst);
}

/* ---------- small JSON reader for lumel.json ---------- */

typedef struct PkgJson {
    const char* s;
    size_t len, pos;
    int bad;
} PkgJson;

static void pj_ws(PkgJson* j) {
    while (j->pos < j->len) {
        char c = j->s[j->pos];
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') j->pos++;
        else break;
    }
}

static void pj_utf8(Str* b, unsigned long cp) {
    char out[4];
    if (cp <= 0x7FUL) { out[0] = (char)cp; str_addn(b, out, 1); }
    else if (cp <= 0x7FFUL) {
        out[0] = (char)(0xC0UL | (cp >> 6)); out[1] = (char)(0x80UL | (cp & 0x3FUL));
        str_addn(b, out, 2);
    } else {
        out[0] = (char)(0xE0UL | (cp >> 12)); out[1] = (char)(0x80UL | ((cp >> 6) & 0x3FUL));
        out[2] = (char)(0x80UL | (cp & 0x3FUL));
        str_addn(b, out, 3);
    }
}

static char* pj_string(PkgJson* j) {
    Str b;
    if (j->bad || j->pos >= j->len || j->s[j->pos] != '"') { j->bad = 1; return NULL; }
    j->pos++;
    str_init(&b);
    while (j->pos < j->len) {
        unsigned char c = (unsigned char)j->s[j->pos++];
        if (c == '"') return b.d ? b.d : xstrdup("");
        if (c < 0x20) { j->bad = 1; break; }
        if (c != '\\') { str_addc(&b, (char)c); continue; }
        if (j->pos >= j->len) { j->bad = 1; break; }
        c = (unsigned char)j->s[j->pos++];
        if (c == '"') str_addc(&b, '"');
        else if (c == '\\') str_addc(&b, '\\');
        else if (c == '/') str_addc(&b, '/');
        else if (c == 'b') str_addc(&b, '\b');
        else if (c == 'f') str_addc(&b, '\f');
        else if (c == 'n') str_addc(&b, '\n');
        else if (c == 'r') str_addc(&b, '\r');
        else if (c == 't') str_addc(&b, '\t');
        else if (c == 'u') {
            unsigned long cp = 0;
            int i;
            for (i = 0; i < 4; i++) {
                int d;
                char h;
                if (j->pos >= j->len) { j->bad = 1; break; }
                h = j->s[j->pos++];
                if (h >= '0' && h <= '9') d = h - '0';
                else if (h >= 'a' && h <= 'f') d = 10 + h - 'a';
                else if (h >= 'A' && h <= 'F') d = 10 + h - 'A';
                else { j->bad = 1; break; }
                cp = (cp << 4) | (unsigned long)d;
            }
            if (!j->bad) pj_utf8(&b, cp);
        } else { j->bad = 1; break; }
    }
    j->bad = 1;
    return b.d ? b.d : xstrdup("");
}

static void pj_skip(PkgJson* j) {
    pj_ws(j);
    if (j->bad || j->pos >= j->len) { j->bad = 1; return; }
    if (j->s[j->pos] == '"') { free(pj_string(j)); return; }
    if (j->s[j->pos] == '{') {
        j->pos++;
        pj_ws(j);
        if (j->pos < j->len && j->s[j->pos] == '}') { j->pos++; return; }
        for (;;) {
            free(pj_string(j));
            pj_ws(j);
            if (j->pos >= j->len || j->s[j->pos] != ':') { j->bad = 1; return; }
            j->pos++;
            pj_skip(j);
            pj_ws(j);
            if (j->pos < j->len && j->s[j->pos] == ',') { j->pos++; pj_ws(j); continue; }
            if (j->pos < j->len && j->s[j->pos] == '}') { j->pos++; return; }
            j->bad = 1; return;
        }
    }
    if (j->s[j->pos] == '[') {
        j->pos++;
        pj_ws(j);
        if (j->pos < j->len && j->s[j->pos] == ']') { j->pos++; return; }
        for (;;) {
            pj_skip(j);
            pj_ws(j);
            if (j->pos < j->len && j->s[j->pos] == ',') { j->pos++; continue; }
            if (j->pos < j->len && j->s[j->pos] == ']') { j->pos++; return; }
            j->bad = 1; return;
        }
    }
    while (j->pos < j->len) {
        char c = j->s[j->pos];
        if (c == ',' || c == '}' || c == ']' || c == ' ' || c == '\t' || c == '\r' || c == '\n') break;
        j->pos++;
    }
}

static void pkg_dep_set(PkgManifest* m, const char* name, const char* source) {
    int i;
    for (i = 0; i < m->ndeps; i++) {
        if (strcmp(m->deps[i].name, name) == 0) {
            free(m->deps[i].source);
            m->deps[i].source = pkg_strdup(source);
            return;
        }
    }
    if (m->ndeps >= m->cap) {
        m->cap = m->cap ? m->cap * 2 : 4;
        m->deps = (PkgDep*)xrealloc(m->deps, sizeof(PkgDep) * (size_t)m->cap);
    }
    m->deps[m->ndeps].name = pkg_strdup(name);
    m->deps[m->ndeps].source = pkg_strdup(source);
    m->ndeps++;
}

static int pkg_dep_remove(PkgManifest* m, const char* name) {
    int i;
    for (i = 0; i < m->ndeps; i++) {
        if (strcmp(m->deps[i].name, name) == 0) {
            free(m->deps[i].name);
            free(m->deps[i].source);
            for (; i + 1 < m->ndeps; i++) m->deps[i] = m->deps[i + 1];
            m->ndeps--;
            return 1;
        }
    }
    return 0;
}

static int pkg_load_manifest(PkgManifest* m) {
    FILE* f = fopen("lumel.json", "rb");
    long n;
    char* buf;
    PkgJson j;
    memset(m, 0, sizeof(*m));
    if (!f) return 1;
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n < 0) { fclose(f); return -1; }
    buf = (char*)xmalloc((size_t)n + 1);
    if (n > 0) { size_t got = fread(buf, 1, (size_t)n, f); buf[got] = 0; }
    else buf[0] = 0;
    fclose(f);
    j.s = buf; j.len = strlen(buf); j.pos = 0; j.bad = 0;
    pj_ws(&j);
    if (j.pos >= j.len || j.s[j.pos] != '{') { free(buf); return -1; }
    j.pos++;
    pj_ws(&j);
    if (j.pos < j.len && j.s[j.pos] == '}') { j.pos++; }
    else {
        for (;;) {
            char* key;
            pj_ws(&j);
            key = pj_string(&j);
            if (j.bad) break;
            pj_ws(&j);
            if (j.pos >= j.len || j.s[j.pos] != ':') { j.bad = 1; free(key); break; }
            j.pos++;
            pj_ws(&j);
            if (strcmp(key, "name") == 0 && j.pos < j.len && j.s[j.pos] == '"') {
                free(m->name);
                m->name = pj_string(&j);
            } else if (strcmp(key, "version") == 0 && j.pos < j.len && j.s[j.pos] == '"') {
                free(m->version);
                m->version = pj_string(&j);
            } else if (strcmp(key, "dependencies") == 0 && j.pos < j.len && j.s[j.pos] == '{') {
                j.pos++;
                pj_ws(&j);
                if (j.pos < j.len && j.s[j.pos] == '}') j.pos++;
                else {
                    for (;;) {
                        char* dn;
                        char* ds;
                        pj_ws(&j);
                        dn = pj_string(&j);
                        if (j.bad) break;
                        pj_ws(&j);
                        if (j.pos >= j.len || j.s[j.pos] != ':') { j.bad = 1; free(dn); break; }
                        j.pos++;
                        pj_ws(&j);
                        ds = pj_string(&j);
                        if (j.bad) { free(dn); break; }
                        pkg_dep_set(m, dn, ds);
                        free(dn); free(ds);
                        pj_ws(&j);
                        if (j.pos < j.len && j.s[j.pos] == ',') { j.pos++; continue; }
                        if (j.pos < j.len && j.s[j.pos] == '}') { j.pos++; break; }
                        j.bad = 1; break;
                    }
                }
            } else {
                pj_skip(&j);
            }
            free(key);
            if (j.bad) break;
            pj_ws(&j);
            if (j.pos < j.len && j.s[j.pos] == ',') { j.pos++; continue; }
            if (j.pos < j.len && j.s[j.pos] == '}') { j.pos++; break; }
            j.bad = 1; break;
        }
    }
    pj_ws(&j);
    if (!j.bad && j.pos != j.len) j.bad = 1;
    free(buf);
    if (j.bad) {
        fprintf(stderr, "lumel pkg: lumel.json is not valid JSON.\n");
        return -1;
    }
    if (!m->name) m->name = pkg_strdup("");
    if (!m->version) m->version = pkg_strdup("");
    return 0;
}

static void pkg_json_text(FILE* f, const char* s) {
    fputc('"', f);
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"') fputs("\\\"", f);
        else if (c == '\\') fputs("\\\\", f);
        else if (c == '\n') fputs("\\n", f);
        else if (c == '\r') fputs("\\r", f);
        else if (c == '\t') fputs("\\t", f);
        else if (c < 0x20) fprintf(f, "\\u%04x", c);
        else fputc(c, f);
    }
    fputc('"', f);
}

static int pkg_save_manifest(PkgManifest* m) {
    FILE* f = fopen("lumel.json", "wb");
    int i;
    if (!f) { fprintf(stderr, "lumel pkg: I cannot write lumel.json.\n"); return 1; }
    fprintf(f, "{\n  \"name\": ");
    pkg_json_text(f, m->name && m->name[0] ? m->name : "lumel-project");
    fprintf(f, ",\n  \"version\": ");
    pkg_json_text(f, m->version && m->version[0] ? m->version : "0.1.0");
    fprintf(f, ",\n  \"dependencies\": {");
    for (i = 0; i < m->ndeps; i++) {
        fprintf(f, "%s\n    ", i ? "," : "");
        pkg_json_text(f, m->deps[i].name);
        fprintf(f, ": ");
        pkg_json_text(f, m->deps[i].source);
    }
    if (m->ndeps) fprintf(f, "\n  ");
    fprintf(f, "}\n}\n");
    fclose(f);
    return 0;
}

static int pkg_name_ok(const char* name) {
    size_t i, n = strlen(name);
    if (n == 0 || n > 64) return 0;
    for (i = 0; i < n; i++) {
        unsigned char c = (unsigned char)name[i];
        if (!(isalnum(c) || c == '_' || c == '-')) return 0;
    }
    return 1;
}

static char* pkg_default_name(void) {
    char buf[1024];
    const char* base;
    const char* a;
    const char* b;
    size_t n;
    char* out;
#ifdef _WIN32
    if (!GetCurrentDirectoryA(sizeof(buf), buf)) strcpy(buf, "lumel-project");
#else
    if (!getcwd(buf, sizeof(buf))) strcpy(buf, "lumel-project");
#endif
    a = strrchr(buf, '/');
    b = strrchr(buf, '\\');
    base = a > b ? a + 1 : (b ? b + 1 : buf);
    n = strlen(base);
    if (n == 0) return pkg_strdup("lumel-project");
    if (n > 64) n = 64;
    out = (char*)xmalloc(n + 1);
    memcpy(out, base, n);
    out[n] = 0;
    return out;
}

static char* pkg_dest_dir(const char* name) {
    char* pkgdir = pkg_strdup("lumel_packages");
    char* out = pkg_join(pkgdir, name);
    free(pkgdir);
    return out;
}

static int pkg_install_source(const char* name, const char* source) {
    char* srct = pkg_trim(source);
    char* dest = pkg_dest_dir(name);
    char* target;
    int rc = 0;
    if (!pkg_exists(srct)) {
        fprintf(stderr, "lumel pkg: the package source '%s' was not found.\n", srct);
        free(srct); free(dest);
        return 1;
    }
    if (pkg_mkdir("lumel_packages") != 0) {
        fprintf(stderr, "lumel pkg: I cannot make the folder lumel_packages.\n");
        free(srct); free(dest);
        return 1;
    }
    pkg_remove_tree(dest);
    if (pkg_is_dir(srct)) {
        if (pkg_copy_tree(srct, dest) != 0) rc = 1;
    } else {
        if (pkg_mkdir(dest) != 0) rc = 1;
        else {
            target = pkg_join(dest, "main.lml");
            if (pkg_copy_file(srct, target) != 0) rc = 1;
            free(target);
        }
    }
    if (rc != 0) fprintf(stderr, "lumel pkg: I could not copy '%s' into lumel_packages/%s.\n", srct, name);
    free(srct);
    free(dest);
    return rc;
}

static int pkg_installed(const char* name) {
    char* dest = pkg_dest_dir(name);
    char* mainf = pkg_join(dest, "main.lml");
    int ok = pkg_exists(mainf);
    free(dest);
    free(mainf);
    return ok;
}

static void pkg_usage(void) {
    printf("Use: lumel pkg add <name> <path>\n");
    printf("     lumel pkg install [name]\n");
    printf("     lumel pkg list\n");
    printf("     lumel pkg remove <name>\n");
}

int cli_cmd_pkg(int argc, char** argv) {
    const char* sub = argc >= 1 ? argv[0] : NULL;
    if (!sub) { pkg_usage(); return 1; }
    if (strcmp(sub, "add") == 0) {
        PkgManifest m;
        const char* name;
        const char* source;
        int rc;
        if (argc < 3) { fprintf(stderr, "lumel: use: lumel pkg add <name> <path>\n"); return 1; }
        name = argv[1];
        source = argv[2];
        if (!pkg_name_ok(name)) {
            fprintf(stderr, "lumel pkg: package names use letters, digits, '_' and '-' only.\n");
            return 1;
        }
        rc = pkg_load_manifest(&m);
        if (rc < 0) return 1;
        if (rc == 1) {
            m.name = pkg_default_name();
            m.version = pkg_strdup("0.1.0");
        }
        if (!pkg_exists(source)) {
            fprintf(stderr, "lumel pkg: the package source '%s' was not found.\n", source);
            return 1;
        }
        if (pkg_install_source(name, source) != 0) return 1;
        pkg_dep_set(&m, name, source);
        if (pkg_save_manifest(&m) != 0) return 1;
        printf("Added %s from %s\n", name, source);
        printf("Installed at lumel_packages/%s\n", name);
        printf("Use it with: import \"%s\"\n", name);
        return 0;
    }
    if (strcmp(sub, "install") == 0) {
        PkgManifest m;
        int rc, i, count = 0;
        const char* only = argc >= 2 ? argv[1] : NULL;
        rc = pkg_load_manifest(&m);
        if (rc == 1) { fprintf(stderr, "lumel pkg: I could not find lumel.json. Run lumel pkg add first.\n"); return 1; }
        if (rc < 0) return 1;
        if (only) {
            for (i = 0; i < m.ndeps; i++) if (strcmp(m.deps[i].name, only) == 0) break;
            if (i >= m.ndeps) { fprintf(stderr, "lumel pkg: '%s' is not listed in lumel.json.\n", only); return 1; }
            if (pkg_install_source(m.deps[i].name, m.deps[i].source) != 0) return 1;
            printf("Installed %s from %s\n", m.deps[i].name, m.deps[i].source);
            return 0;
        }
        if (m.ndeps == 0) { printf("No packages to install.\n"); return 0; }
        for (i = 0; i < m.ndeps; i++) {
            if (pkg_install_source(m.deps[i].name, m.deps[i].source) != 0) return 1;
            printf("Installed %s from %s\n", m.deps[i].name, m.deps[i].source);
            count++;
        }
        printf("Installed %d package(s).\n", count);
        return 0;
    }
    if (strcmp(sub, "list") == 0) {
        PkgManifest m;
        int rc, i;
        rc = pkg_load_manifest(&m);
        if (rc == 1) { fprintf(stderr, "lumel pkg: I could not find lumel.json. Run lumel pkg add first.\n"); return 1; }
        if (rc < 0) return 1;
        if (m.ndeps == 0) { printf("No packages.\n"); return 0; }
        for (i = 0; i < m.ndeps; i++) {
            printf("%s  %s  %s\n", m.deps[i].name, m.deps[i].source,
                   pkg_installed(m.deps[i].name) ? "installed" : "missing");
        }
        return 0;
    }
    if (strcmp(sub, "remove") == 0) {
        PkgManifest m;
        const char* name;
        char* dest;
        char* file;
        int rc, had_dep = 0;
        if (argc < 2) { fprintf(stderr, "lumel: use: lumel pkg remove <name>\n"); return 1; }
        name = argv[1];
        if (!pkg_name_ok(name)) {
            fprintf(stderr, "lumel pkg: package names use letters, digits, '_' and '-' only.\n");
            return 1;
        }
        rc = pkg_load_manifest(&m);
        if (rc < 0) return 1;
        dest = pkg_dest_dir(name);
        file = (char*)xmalloc(strlen(name) + 20);
        sprintf(file, "lumel_packages/%s.lml", name);
        had_dep = rc == 0 ? pkg_dep_remove(&m, name) : 0;
        if (!pkg_exists(dest) && !pkg_exists(file) && !had_dep) {
            fprintf(stderr, "lumel pkg: '%s' is not installed.\n", name);
            free(dest); free(file);
            return 1;
        }
        pkg_remove_tree(dest);
        pkg_remove_tree(file);
        if (rc == 0 && had_dep) {
            if (pkg_save_manifest(&m) != 0) { free(dest); free(file); return 1; }
        }
        printf("Removed %s.\n", name);
        free(dest); free(file);
        return 0;
    }
    fprintf(stderr, "lumel pkg: I do not know the command '%s'.\n", sub);
    pkg_usage();
    return 1;
}
