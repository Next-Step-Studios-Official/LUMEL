#include "lumel2.h"
#include "cli.h"
#include <stdint.h>
#ifdef _WIN32
#include <direct.h>
#else
#include <sys/stat.h>
#endif
#include <errno.h>

/* ---------- SHA-256 (used by verify) ---------- */

static uint32_t sha_rotr(uint32_t x, int n) {
    return (x >> n) | (x << (32 - n));
}

static const uint32_t sha_k[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u,
    0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u,
    0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu,
    0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u,
    0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u,
    0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u,
    0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u,
    0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
    0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
};

static void sha256_transform(uint32_t h[8], const unsigned char block[64]) {
    uint32_t w[64];
    uint32_t a, b, c, d, e, f, g, hh;
    int i;
    for (i = 0; i < 16; i++) {
        w[i] = ((uint32_t)block[i * 4] << 24) |
               ((uint32_t)block[i * 4 + 1] << 16) |
               ((uint32_t)block[i * 4 + 2] << 8) |
               (uint32_t)block[i * 4 + 3];
    }
    for (i = 16; i < 64; i++) {
        uint32_t s0 = sha_rotr(w[i - 15], 7) ^ sha_rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
        uint32_t s1 = sha_rotr(w[i - 2], 17) ^ sha_rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    a = h[0]; b = h[1]; c = h[2]; d = h[3];
    e = h[4]; f = h[5]; g = h[6]; hh = h[7];
    for (i = 0; i < 64; i++) {
        uint32_t S1 = sha_rotr(e, 6) ^ sha_rotr(e, 11) ^ sha_rotr(e, 25);
        uint32_t ch = (e & f) ^ ((~e) & g);
        uint32_t t1 = hh + S1 + ch + sha_k[i] + w[i];
        uint32_t S0 = sha_rotr(a, 2) ^ sha_rotr(a, 13) ^ sha_rotr(a, 22);
        uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint32_t t2 = S0 + maj;
        hh = g; g = f; f = e; e = d + t1;
        d = c; c = b; b = a; a = t1 + t2;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d;
    h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
}

void cli_sha256_hex(const void* data, size_t len, char out[65]) {
    const unsigned char* p = (const unsigned char*)data;
    uint32_t h[8] = {
        0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
        0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u
    };
    unsigned char block[128];
    uint64_t bits = (uint64_t)len * 8u;
    size_t pad;
    int i, j;
    static const char hex[] = "0123456789abcdef";
    while (len >= 64) {
        sha256_transform(h, p);
        p += 64;
        len -= 64;
    }
    memset(block, 0, sizeof(block));
    if (len) memcpy(block, p, len);
    block[len] = 0x80;
    pad = (len + 9 <= 64) ? 64 : 128;
    for (i = 0; i < 8; i++) block[pad - 1 - i] = (unsigned char)(bits >> (8 * i));
    sha256_transform(h, block);
    if (pad == 128) sha256_transform(h, block + 64);
    for (i = 0; i < 8; i++) {
        for (j = 0; j < 8; j++) {
            out[i * 8 + j] = hex[(h[i] >> (28 - 4 * j)) & 15u];
        }
    }
    out[64] = 0;
}

/* ---------- small helpers ---------- */

static char* cli_read_all(const char* path) {
    FILE* f = fopen(path, "rb");
    long n;
    char* buf;
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    if (n < 0) { fclose(f); return NULL; }
    fseek(f, 0, SEEK_SET);
    buf = (char*)xmalloc((size_t)n + 1);
    if (n > 0) {
        size_t got = fread(buf, 1, (size_t)n, f);
        buf[got] = 0;
    } else {
        buf[0] = 0;
    }
    fclose(f);
    return buf;
}

static int cli_file_exists(const char* path) {
    FILE* f = fopen(path, "rb");
    if (f) { fclose(f); return 1; }
    return 0;
}

static char* cli_trim(const char* s) {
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

static char* cli_norm_newlines(const char* src) {
    Str b;
    const char* p;
    str_init(&b);
    for (p = src; *p; p++) {
        if (*p == '\r') {
            if (p[1] == '\n') continue;
            str_addc(&b, '\n');
        } else {
            str_addc(&b, *p);
        }
    }
    return b.d ? b.d : xstrdup("");
}

static char* cli_path_join(const char* dir, const char* name) {
#ifdef _WIN32
    const char sep = '\\';
#else
    const char sep = '/';
#endif
    size_t dl = strlen(dir), nl = strlen(name);
    char* out = (char*)xmalloc(dl + nl + 2);
    memcpy(out, dir, dl);
    if (dl > 0 && out[dl - 1] != '/' && out[dl - 1] != '\\') out[dl++] = sep;
    memcpy(out + dl, name, nl + 1);
    return out;
}

static int cli_make_dir(const char* path) {
    if (!path[0]) return 0;
#ifdef _WIN32
    if (_mkdir(path) == 0) return 0;
#else
    if (mkdir(path, 0755) == 0) return 0;
#endif
    if (errno == EEXIST) return 0;
    return -1;
}

static int cli_write_all(const char* path, const char* text) {
    FILE* f = fopen(path, "wb");
    if (!f) return -1;
    if (text[0] && fwrite(text, 1, strlen(text), f) != strlen(text)) {
        fclose(f);
        return -1;
    }
    fclose(f);
    return 0;
}

static int cli_ends_with_lml(const char* name) {
    size_t n = strlen(name);
    if (n < 4) return 0;
    return tolower((unsigned char)name[n - 4]) == '.' &&
           tolower((unsigned char)name[n - 3]) == 'l' &&
           tolower((unsigned char)name[n - 2]) == 'm' &&
           tolower((unsigned char)name[n - 1]) == 'l';
}

/* ---------- lint (same rules and messages as Lumel 1.4) ---------- */

static int cli_lint_has_eq(const char* s) {
    size_t n = strlen(s), i;
    int inside = 0, esc = 0;
    for (i = 0; i < n; i++) {
        char c = s[i];
        if (inside) {
            if (esc) esc = 0;
            else if (c == '\\') esc = 1;
            else if (c == '"') inside = 0;
        } else {
            if (c == '"') {
                inside = 1;
            } else if (c == '#') {
                break;
            } else if (c == '=') {
                char prev = i > 0 ? s[i - 1] : '\0';
                char next = i + 1 < n ? s[i + 1] : '\0';
                if (next != '=' && prev != '=' && prev != '!' && prev != '<' && prev != '>') {
                    return 1;
                }
            }
        }
    }
    return 0;
}

static void cli_fmt_scan(const char* s, int* in_str, int* in_esc, int* delta_out) {
    int inside = *in_str, esc = *in_esc, delta = 0;
    size_t i;
    for (i = 0; s[i]; i++) {
        char c = s[i];
        if (inside) {
            if (esc) esc = 0;
            else if (c == '\\') esc = 1;
            else if (c == '"') inside = 0;
        } else {
            if (c == '"') inside = 1;
            else if (c == '#') break;
            else if (c == '{') delta++;
            else if (c == '}') delta--;
        }
    }
    *in_str = inside;
    *in_esc = esc;
    *delta_out = delta;
}

int cli_cmd_lint(const char* path) {
    char* original;
    char* norm;
    const char* start;
    int in_str = 0, in_esc = 0, net = 0, warns = 0, line_no = 0;
    if (!path) {
        fprintf(stderr, "lumel: use: lumel lint file.lml\n");
        return 1;
    }
    original = cli_read_all(path);
    if (!original) {
        fprintf(stderr, "lumel: I could not find %s.\n", path);
        return 1;
    }
    norm = cli_norm_newlines(original);
    start = norm;
    for (;;) {
        const char* nl = strchr(start, '\n');
        size_t len = nl ? (size_t)(nl - start) : strlen(start);
        char* line = xstrndup(start, len);
        char* t;
        const char* msg = NULL;
        char msgbuf[160];
        int delta = 0;
        line_no++;
        cli_fmt_scan(line, &in_str, &in_esc, &delta);
        net += delta;
        t = cli_trim(line);
        if (strchr(line, '\t')) {
            msg = "tab character found. Use spaces.";
        } else if (len > 0 && line[len - 1] == ' ') {
            msg = "trailing spaces at the end of the line.";
        } else if (len > 120) {
            snprintf(msgbuf, sizeof(msgbuf),
                     "long line (%d characters). Keep lines under 120.", (int)len);
            msg = msgbuf;
        }
        if (!msg && (strstr(t, "TODO") || strstr(t, "FIXME"))) {
            msg = "unfinished note (TODO or FIXME).";
        }
        if (!msg && (strncmp(t, "if ", 3) == 0 || strncmp(t, "while ", 6) == 0) &&
            cli_lint_has_eq(t)) {
            msg = "single = in a condition. Use == to compare.";
        }
        if (msg) {
            printf("%s:%d: warning: %s\n", path, line_no, msg);
            warns++;
        }
        free(t);
        free(line);
        if (!nl) break;
        start = nl + 1;
    }
    if (net != 0) {
        printf("%s:%d: warning: braces are not balanced (%d).\n", path, line_no, net);
        warns++;
    }
    if (warns == 0) {
        printf("No problems found in %s.\n", path);
        free(norm);
        free(original);
        return 0;
    }
    printf("%d warning(s) in %s.\n", warns, path);
    free(norm);
    free(original);
    return 1;
}

/* ---------- project templates (same as Lumel 1.4) ---------- */

static const char* nt_hello(void) {
    return
        "# My first Lumel program. Run: lumel build main.lml -o hello.exe\n"
        "make name = trim(input(\"Your name: \"))\n"
        "if name == \"\" {\n"
        "    set name = \"friend\"\n"
        "}\n"
        "say(\"Hello, \" + name + \"!\")\n";
}

static const char* nt_cli(void) {
    return
        "# My command line app. Run: lumel build main.lml -o cli.exe\n"
        "task main() {\n"
        "    make running = true\n"
        "    make line = \"\"\n"
        "    make cmd = \"\"\n"
        "    make who = \"\"\n"
        "    say(\"Command line app. Type help, greet NAME, or quit.\")\n"
        "    while running {\n"
        "        set line = trim(input(\"> \"))\n"
        "        set cmd = lower(line)\n"
        "        if cmd == \"\" or cmd == \"quit\" {\n"
        "            set running = false\n"
        "        } else {\n"
        "            if cmd == \"help\" {\n"
        "                say(\"help - show this list\")\n"
        "                say(\"greet NAME - say hello\")\n"
        "                say(\"quit - leave the app\")\n"
        "            } else {\n"
        "                if starts_with(cmd, \"greet \") and count(line) > 6 {\n"
        "                    set who = trim(slice(line, 7, count(line) - 6))\n"
        "                    say(\"Hello, \" + who + \"!\")\n"
        "                } else {\n"
        "                    say(\"Unknown command. Type help.\")\n"
        "                }\n"
        "            }\n"
        "        }\n"
        "    }\n"
        "    say(\"Bye.\")\n"
        "}\n"
        "\n"
        "main()\n";
}

static const char* nt_app(void) {
    return
        "# My notes app. Run: lumel build main.lml -o app.exe\n"
        "task show_notes(notes) {\n"
        "    if count(notes) == 0 {\n"
        "        say(\"No notes yet.\")\n"
        "    } else {\n"
        "        say(\"Your notes:\")\n"
        "        make i = 1\n"
        "        for each n in notes {\n"
        "            say(text(i) + \". \" + n)\n"
        "            set i = i + 1\n"
        "        }\n"
        "    }\n"
        "}\n"
        "\n"
        "task main() {\n"
        "    make notes = []\n"
        "    make running = true\n"
        "    make line = \"\"\n"
        "    make cmd = \"\"\n"
        "    make item = \"\"\n"
        "    say(\"Notes app. Commands: add TEXT, list, clear, quit\")\n"
        "    while running {\n"
        "        set line = trim(input(\"> \"))\n"
        "        set cmd = lower(line)\n"
        "        if cmd == \"\" or cmd == \"quit\" {\n"
        "            set running = false\n"
        "        } else {\n"
        "            if cmd == \"list\" {\n"
        "                show_notes(notes)\n"
        "            } else {\n"
        "                if cmd == \"clear\" {\n"
        "                    set notes = []\n"
        "                    say(\"Cleared.\")\n"
        "                } else {\n"
        "                    if starts_with(cmd, \"add \") and count(line) > 4 {\n"
        "                        set item = trim(slice(line, 5, count(line) - 4))\n"
        "                        set notes = append(notes, item)\n"
        "                        say(\"Added: \" + item)\n"
        "                    } else {\n"
        "                        say(\"Try: add TEXT, list, clear, quit\")\n"
        "                    }\n"
        "                }\n"
        "            }\n"
        "        }\n"
        "    }\n"
        "    say(\"Bye.\")\n"
        "}\n"
        "\n"
        "main()\n";
}

static const char* nt_app_readme(void) {
    return
        "My Lumel app\n"
        "\n"
        "Build: lumel build main.lml -o app.exe\n"
        "Run: app.exe\n"
        "Check: lumel check main.lml\n"
        "Format: lumel fmt main.lml\n"
        "Lint: lumel lint main.lml\n";
}

static int ci_equal(const char* a, const char* b) {
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0;
        a++;
        b++;
    }
    return tolower((unsigned char)*a) == tolower((unsigned char)*b);
}

int cli_cmd_new(const char* kind_arg, const char* name) {
    const char* src;
    char* target;
    char* folder = NULL;
    int kind_app = 0;
    if (!kind_arg || !name) {
        fprintf(stderr, "lumel: use: lumel new hello|cli|app name\n");
        return 1;
    }
    if (ci_equal(kind_arg, "hello")) {
        src = nt_hello();
    } else if (ci_equal(kind_arg, "cli")) {
        src = nt_cli();
    } else if (ci_equal(kind_arg, "app")) {
        src = nt_app();
        kind_app = 1;
    } else {
        char* low = xstrdup(kind_arg);
        char* p;
        for (p = low; *p; p++) *p = (char)tolower((unsigned char)*p);
        fprintf(stderr, "lumel: unknown template '%s'. Pick hello, cli, or app.\n", low);
        free(low);
        return 1;
    }
    if (cli_ends_with_lml(name)) {
        target = xstrdup(name);
        if (cli_file_exists(name)) {
            fprintf(stderr, "lumel: %s already exists.\n", name);
            free(target);
            return 1;
        }
    } else {
        folder = xstrdup(name);
        target = cli_path_join(name, "main.lml");
        if (cli_file_exists(target)) {
            fprintf(stderr, "lumel: %s already exists.\n", target);
            free(folder);
            free(target);
            return 1;
        }
        if (!cli_file_exists(folder)) {
            if (cli_make_dir(folder) != 0) {
                fprintf(stderr, "lumel: I could not make the folder %s.\n", folder);
                free(folder);
                free(target);
                return 1;
            }
        }
    }
    if (cli_write_all(target, src) != 0) {
        fprintf(stderr, "lumel: I could not write %s.\n", target);
        free(folder);
        free(target);
        return 1;
    }
    if (kind_app && folder) {
        char* readme = cli_path_join(folder, "README.txt");
        cli_write_all(readme, nt_app_readme());
        free(readme);
    }
    printf("Created %s\n", target);
    printf("Next steps:\n");
    printf("  lumel check %s\n", target);
    printf("  lumel build %s -o app.exe\n", target);
    printf("  lumel fmt %s\n", target);
    printf("  lumel lint %s\n", target);
    free(folder);
    free(target);
    return 0;
}
