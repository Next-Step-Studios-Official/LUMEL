#include "lumel2.h"
#include "cli.h"
#include "pkg.h"
#ifdef _WIN32
#include <process.h>
#include <direct.h>
#else
#include <unistd.h>
#include <sys/stat.h>
#endif

static char* read_file_all(const char* path) {
    FILE* f = fopen(path, "rb");
    long n;
    char* buf;
    if (!f) { fprintf(stderr, "lumel: I cannot open '%s'.\n", path); exit(1); }
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    buf = (char*)xmalloc((size_t)n + 1);
    if (n > 0) { size_t got = fread(buf, 1, (size_t)n, f); buf[got] = 0; } else buf[0] = 0;
    fclose(f);
    return buf;
}
static int file_exists_path(const char* path) {
    FILE* f = fopen(path, "rb");
    if (f) { fclose(f); return 1; }
    return 0;
}
static char* trim_copy(const char* s) {
    size_t a = 0, b;
    char* out;
    while (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n') a++;
    b = strlen(s);
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) b--;
    out = xmalloc(b - a + 1);
    memcpy(out, s + a, b - a);
    out[b - a] = 0;
    return out;
}
static int starts_with_s(const char* s, const char* p) { return strncmp(s, p, strlen(p)) == 0; }

/* ---------- formatter (same rules as the 1.4 formatter) ---------- */
static void fmt_scan(const char* s, int* in_str, int* in_esc, int* delta_out) {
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
static char* fmt_format_text(const char* src) {
    Str raw, out;
    const char* p;
    int depth = 0, in_str = 0, in_esc = 0;
    str_init(&raw);
    for (p = src; *p; p++) {
        if (*p == '\r') {
            if (p[1] == '\n') continue;
            str_addc(&raw, '\n');
        } else str_addc(&raw, *p);
    }
    p = raw.d ? raw.d : "";
    str_init(&out);
    for (;;) {
        const char* nl = strchr(p, '\n');
        size_t len = nl ? (size_t)(nl - p) : strlen(p);
        char* line = xstrndup(p, len);
        int was_str = in_str, delta = 0;
        fmt_scan(line, &in_str, &in_esc, &delta);
        if (was_str) {
            str_add(&out, line);
        } else {
            char* body = trim_copy(line);
            if (!body[0]) {
                /* keep the line empty */
            } else {
                int lead = body[0] == '}' ? 1 : 0;
                int use_depth = depth - lead;
                int k;
                if (use_depth < 0) use_depth = 0;
                for (k = 0; k < use_depth * 4; k++) str_addc(&out, ' ');
                str_add(&out, body);
            }
            free(body);
        }
        free(line);
        depth += delta;
        if (depth < 0) depth = 0;
        if (!nl) break;
        str_addc(&out, '\n');
        p = nl + 1;
    }
    free(raw.d);
    return out.d ? out.d : xstrdup("");
}
static int cmd_fmt(const char* path, int check_only) {
    char* original;
    char* formatted;
    char* tmp;
    if (!file_exists_path(path)) {
        fprintf(stderr, "lumel: I could not find %s.\n", path);
        return 1;
    }
    original = read_file_all(path);
    formatted = fmt_format_text(original);
    {
        /* Compare against the source with only line endings normalized, so
         * --check reports any change the formatter would make. */
        Str b;
        const char* p;
        str_init(&b);
        for (p = original; *p; p++) {
            if (*p == '\r') { if (p[1] == '\n') continue; str_addc(&b, '\n'); }
            else str_addc(&b, *p);
        }
        tmp = b.d ? b.d : xstrdup("");
    }
    if (check_only) {
        if (strcmp(tmp, formatted) == 0) {
            printf("formatted: %s\n", path);
            free(original); free(formatted); free(tmp);
            return 0;
        }
        printf("%s needs formatting. Run: lumel fmt %s\n", path, path);
        free(original); free(formatted); free(tmp);
        return 1;
    }
    if (strcmp(tmp, formatted) == 0) {
        printf("unchanged %s\n", path);
        free(original); free(formatted); free(tmp);
        return 0;
    }
    {
        FILE* f = fopen(path, "wb");
        if (!f) {
            fprintf(stderr, "lumel: I cannot write %s.\n", path);
            free(original); free(formatted); free(tmp);
            return 1;
        }
        fwrite(formatted, 1, strlen(formatted), f);
        fclose(f);
    }
    printf("formatted %s\n", path);
    free(original); free(formatted); free(tmp);
    return 0;
}
static char* dir_of(const char* path) {
    const char* a = strrchr(path, '/');
    const char* b = strrchr(path, '\\');
    const char* c = a > b ? a : b;
    if (!c) return xstrdup(".");
    if (c == path) return xstrndup(path, 1);
    return xstrndup(path, (size_t)(c - path));
}
static int file_ok(const char* path) {
    FILE* f = fopen(path, "rb");
    if (f) { fclose(f); return 1; }
    return 0;
}
static void parse_file(const char* path, Program* prog) {
    char* src = read_file_all(path);
    char* base = dir_of(path);
    memset(prog, 0, sizeof(*prog));
    parse_into(prog, src, path, base);
}
static int build_c_source(const char* path, int wait_flag, int gui_flag, Str* out) {
    Program prog;
    Codegen cg;
    Str gen;
    int i, needs_sqlite = 0;
    parse_file(path, &prog);
    for (i = 0; i < prog.nloaded; i++) {
        if (strcmp(prog.loaded[i], "sqlite") == 0) needs_sqlite = 1;
    }
    str_init(out);
    if (gui_flag) str_add(out, "#define LM2_ENGINE_ENTRY lumel_engine_main\n");
    if (wait_flag && !gui_flag) str_add(out, "#define LM_PAUSE_ON_EXIT 1\n");
    if (needs_sqlite) str_add(out, "#define LM2_WITH_SQLITE 1\n");
    str_add(out, embed_runtime_src());
    str_add(out, "\n/* ---- end runtime, start program ---- */\n");
    memset(&cg, 0, sizeof(cg));
    cg.prog = &prog;
    str_init(&gen);
    gen_program(&cg, &gen);
    if (gen.d) str_addn(out, gen.d, gen.len);
    return needs_sqlite;
}

static void shell_quote(Str* b, const char* s) {
    str_addc(b, '\'');
    for (; *s; s++) {
        if (*s == '\'') str_add(b, "'\\''");
        else str_addc(b, *s);
    }
    str_addc(b, '\'');
}

#ifdef _WIN32
enum { LM2_ARCH_X86 = 1, LM2_ARCH_X64 = 2, LM2_ARCH_ARM64 = 3 };
static int g_target_arch = 0;

static int host_arch(void) {
#if defined(_M_ARM64)
    return LM2_ARCH_ARM64;
#elif defined(_M_X64)
    return LM2_ARCH_X64;
#else
    return LM2_ARCH_X86;
#endif
}

static int os_arch(void) {
    const char* a = getenv("PROCESSOR_ARCHITEW6432");
    if (!a || !a[0]) a = getenv("PROCESSOR_ARCHITECTURE");
    if (a && (_stricmp(a, "ARM64") == 0 || _stricmp(a, "AARCH64") == 0)) return LM2_ARCH_ARM64;
    if (a && (_stricmp(a, "AMD64") == 0 || _stricmp(a, "X64") == 0)) return LM2_ARCH_X64;
    return LM2_ARCH_X86;
}

static int file_ok_ext(const char* path) {
    char ext[4200];
    FILE* f;
    if (file_ok(path)) return 1;
    snprintf(ext, sizeof(ext), "\\\\?\\%s", path);
    f = fopen(ext, "rb");
    if (f) { fclose(f); return 1; }
    return 0;
}

static int arch_from_name(const char* name) {
    if (!name) return 0;
    if (strcmp(name, "x86") == 0 || strcmp(name, "i386") == 0 || strcmp(name, "i686") == 0) return LM2_ARCH_X86;
    if (strcmp(name, "x64") == 0 || strcmp(name, "x86_64") == 0 || strcmp(name, "amd64") == 0) return LM2_ARCH_X64;
    if (strcmp(name, "arm64") == 0 || strcmp(name, "aarch64") == 0) return LM2_ARCH_ARM64;
    return 0;
}

static const char* vcvars_file_for(int host, int target) {
    if (host == LM2_ARCH_X64) {
        if (target == LM2_ARCH_ARM64) return "vcvarsamd64_arm64.bat";
        if (target == LM2_ARCH_X86) return "vcvarsamd64_x86.bat";
        return "vcvars64.bat";
    }
    if (host == LM2_ARCH_ARM64) {
        if (target == LM2_ARCH_X64) return "vcvarsarm64_amd64.bat";
        if (target == LM2_ARCH_X86) return "vcvarsarm64_x86.bat";
        return "vcvarsarm64.bat";
    }
    if (target == LM2_ARCH_X64) return "vcvarsx86_amd64.bat";
    if (target == LM2_ARCH_ARM64) return "vcvarsx86_arm64.bat";
    return "vcvars32.bat";
}

static int find_vcvars(char* out, size_t n, int target) {
    const char* env = getenv("LUMEL_VCVARS");
    const char* roots[3];
    const char* editions[] = {"Community", "Professional", "Enterprise", "BuildTools"};
    const char* versions[] = {"18", "2022", "2019"};
    int host = os_arch();
    const char* file = vcvars_file_for(host, target ? target : host);
    char path[4096];
    int r, v, e;
    if (env && env[0] && file_ok_ext(env)) { snprintf(out, n, "%s", env); return 1; }
    roots[0] = getenv("ProgramW6432");
    roots[1] = getenv("ProgramFiles");
    roots[2] = getenv("ProgramFiles(x86)");
    for (r = 0; r < 3; r++) {
        if (!roots[r] || !roots[r][0]) continue;
        for (v = 0; v < 3; v++) {
            for (e = 0; e < 4; e++) {
                snprintf(path, sizeof(path), "%s\\Microsoft Visual Studio\\%s\\%s\\VC\\Auxiliary\\Build\\%s",
                         roots[r], versions[v], editions[e], file);
                if (file_ok_ext(path)) { snprintf(out, n, "%s", path); return 1; }
            }
        }
    }
    return 0;
}

static int run_bat(const char* bat) {
    const char* prog;
    const char* comspec = getenv("ComSpec");
    char* args[4];
#if !defined(_WIN64)
    {
        char syscmd[4096];
        const char* arch = getenv("PROCESSOR_ARCHITEW6432");
        const char* sysroot = getenv("SystemRoot");
        if (arch && arch[0] && sysroot && sysroot[0]) {
            snprintf(syscmd, sizeof(syscmd), "%s\\Sysnative\\cmd.exe", sysroot);
            prog = syscmd;
        } else {
            prog = (comspec && comspec[0]) ? comspec : "cmd.exe";
        }
    }
#else
    prog = (comspec && comspec[0]) ? comspec : "cmd.exe";
#endif
    args[0] = (char*)prog;
    args[1] = (char*)"/c";
    args[2] = (char*)bat;
    args[3] = NULL;
    return (int)_spawnv(_P_WAIT, prog, args);
}
#endif

static int compile_c(const char* cfile, const char* out, int *kept_cfile, const char* sqlite_c, const char* sqlite_dir) {
    char logbuf[8192];
    int rc = 1;
    *kept_cfile = 0;
    logbuf[0] = 0;
#ifdef _WIN32
    {
        const char* ccenv = getenv("LUMEL_CC");
        if (ccenv && ccenv[0]) {
            Str cmd;
            char logp[1024];
            const char* tmp = getenv("TEMP");
            if (!tmp || !tmp[0]) tmp = ".";
            snprintf(logp, sizeof(logp), "%s\\lumel2_cc_%d.log", tmp, (int)_getpid());
            str_init(&cmd);
            str_add(&cmd, ccenv);
            str_add(&cmd, " -std=c11 -O2 -o ");
            shell_quote(&cmd, out);
            str_add(&cmd, " ");
            shell_quote(&cmd, cfile);
            if (sqlite_c && sqlite_dir) {
                str_add(&cmd, " -I");
                shell_quote(&cmd, sqlite_dir);
                str_add(&cmd, " ");
                shell_quote(&cmd, sqlite_c);
            }
            str_add(&cmd, " -pthread -lm -lws2_32 -lshell32 > ");
            shell_quote(&cmd, logp);
            str_add(&cmd, " 2>&1");
            rc = system(cmd.d);
            if (rc != 0) {
                FILE* f = fopen(logp, "rb");
                if (f) { size_t got = fread(logbuf, 1, sizeof(logbuf) - 1, f); logbuf[got] = 0; fclose(f); }
                *kept_cfile = 1;
            } else {
                remove(cfile);
            }
            remove(logp);
            return rc;
        }
    }
    {
        char vcvars[4096], cabs[4096], outabs[4096], bat[4096], logp[4096], obj[4096];
        char sqlobj[4096], sqlabs[4096], sqldirabs[4096];
        const char* t = getenv("TEMP");
        FILE* f;
        int pid = (int)_getpid();
        int have_sql = (sqlite_c && sqlite_dir);
        if (!find_vcvars(vcvars, sizeof(vcvars), g_target_arch)) {
            fprintf(stderr, "lumel: I could not find a C compiler for this chip. Install Visual Studio Build Tools with that chip, or set LUMEL_VCVARS or LUMEL_CC.\n");
            *kept_cfile = 1;
            return 1;
        }
        if (!_fullpath(cabs, cfile, sizeof(cabs))) snprintf(cabs, sizeof(cabs), "%s", cfile);
        if (!_fullpath(outabs, out, sizeof(outabs))) snprintf(outabs, sizeof(outabs), "%s", out);
        snprintf(bat, sizeof(bat), "%s\\lumel2_build_%d.bat", (t && t[0]) ? t : ".", pid);
        snprintf(logp, sizeof(logp), "%s\\lumel2_build_%d.log", (t && t[0]) ? t : ".", pid);
        snprintf(obj, sizeof(obj), "%s\\lumel2_build_%d.obj", (t && t[0]) ? t : ".", pid);
        if (have_sql) {
            if (!_fullpath(sqlabs, sqlite_c, sizeof(sqlabs))) snprintf(sqlabs, sizeof(sqlabs), "%s", sqlite_c);
            if (!_fullpath(sqldirabs, sqlite_dir, sizeof(sqldirabs))) snprintf(sqldirabs, sizeof(sqldirabs), "%s", sqlite_dir);
            snprintf(sqlobj, sizeof(sqlobj), "%s\\sqlite3.obj", sqldirabs);
        } else {
            sqlabs[0] = 0; sqldirabs[0] = 0; sqlobj[0] = 0;
        }
        f = fopen(bat, "wb");
        if (!f) { fprintf(stderr, "lumel: I cannot write a build script in %s.\n", (t && t[0]) ? t : "."); *kept_cfile = 1; return 1; }
        fprintf(f, "@echo off\r\ncall \"%s\" >nul 2>nul\r\nif errorlevel 1 exit /b 3\r\n", vcvars);
        if (have_sql) {
            fprintf(f, "cl /nologo /TC /std:c11 /O2 /D_CRT_SECURE_NO_WARNINGS /I\"%s\" /c /Fo:\"%s\" \"%s\" >\"%s\" 2>&1\r\n", sqldirabs, sqlobj, sqlabs, logp);
            fprintf(f, "if errorlevel 1 exit /b 4\r\n");
            fprintf(f, "cl /nologo /std:c11 /O2 /D_CRT_SECURE_NO_WARNINGS /I\"%s\" /Fe:\"%s\" /Fo:\"%s\" \"%s\" \"%s\" >>\"%s\" 2>&1\r\n", sqldirabs, outabs, obj, cabs, sqlobj, logp);
        } else {
            fprintf(f, "cl /nologo /TC /std:c11 /O2 /Fe:\"%s\" /Fo:\"%s\" \"%s\" >\"%s\" 2>&1\r\n", outabs, obj, cabs, logp);
        }
        fprintf(f, "exit /b %%errorlevel%%\r\n");
        fclose(f);
        rc = run_bat(bat);
        {
            FILE* lf = fopen(logp, "rb");
            if (lf) { size_t got = fread(logbuf, 1, sizeof(logbuf) - 1, lf); logbuf[got] = 0; fclose(lf); }
        }
        remove(bat);
        remove(logp);
        remove(obj);
        if (rc == 0) remove(cfile);
        else *kept_cfile = 1;
    }
#else
    {
        Str cmd;
        char logp[1024];
        const char* cc = getenv("LUMEL_CC");
        const char* tmp = getenv("TMPDIR");
        if (!cc || !cc[0]) cc = getenv("CC");
        if (!cc || !cc[0]) cc = "cc";
        if (!tmp || !tmp[0]) tmp = "/tmp";
        snprintf(logp, sizeof(logp), "%s/lumel2_cc_%d.log", tmp, (int)getpid());
        str_init(&cmd);
        str_add(&cmd, cc);
        str_add(&cmd, " -std=c11 -O2 -o ");
        shell_quote(&cmd, out);
        str_add(&cmd, " ");
        shell_quote(&cmd, cfile);
        if (sqlite_c && sqlite_dir) {
            str_add(&cmd, " -I");
            shell_quote(&cmd, sqlite_dir);
            str_add(&cmd, " ");
            shell_quote(&cmd, sqlite_c);
#ifndef __APPLE__
            str_add(&cmd, " -ldl");
#endif
        }
        str_add(&cmd, " -pthread -lm > ");
        shell_quote(&cmd, logp);
        str_add(&cmd, " 2>&1");
        rc = system(cmd.d);
        if (rc != 0) {
            FILE* f = fopen(logp, "rb");
            if (f) { size_t got = fread(logbuf, 1, sizeof(logbuf) - 1, f); logbuf[got] = 0; fclose(f); }
            *kept_cfile = 1;
        } else {
            remove(cfile);
        }
        remove(logp);
    }
#endif
    if (rc != 0) {
        if (logbuf[0]) fprintf(stderr, "%s\n", logbuf);
        fprintf(stderr, "lumel: the C compiler could not build this program.\n");
    }
    return rc;
}

static const char* gui_launcher_src(void) {
    return
        "#include <cstring>\n"
        "#include <vector>\n"
        "extern \"C\" int lumel_engine_main(int argc, char** argv);\n"
        "int lumel_host_main(int argc, char** argv);\n"
        "int main(int argc, char** argv) {\n"
        "    bool engine = false;\n"
        "    for (int i = 1; i < argc; i++) if (std::strcmp(argv[i], \"--lumel-gui-engine\") == 0) engine = true;\n"
        "    if (engine) {\n"
        "        std::vector<char*> out;\n"
        "        out.push_back(argv[0]);\n"
        "        for (int i = 1; i < argc; i++) {\n"
        "            if (std::strcmp(argv[i], \"--lumel-gui-engine\") == 0 || std::strcmp(argv[i], \"--engine-self\") == 0) continue;\n"
        "            out.push_back(argv[i]);\n"
        "        }\n"
        "        out.push_back(nullptr);\n"
        "        return lumel_engine_main(static_cast<int>(out.size()) - 1, out.data());\n"
        "    }\n"
        "    std::vector<char*> args;\n"
        "    for (int i = 0; i < argc; i++) args.push_back(argv[i]);\n"
        "    args.push_back(const_cast<char*>(\"--engine-self\"));\n"
        "    args.push_back(nullptr);\n"
        "    return lumel_host_main(argc + 1, args.data());\n"
        "}\n";
}

static void read_log_into(const char* logp, char* logbuf, size_t cap) {
    FILE* f = fopen(logp, "rb");
    logbuf[0] = 0;
    if (f) {
        size_t got = fread(logbuf, 1, cap - 1, f);
        logbuf[got] = 0;
        fclose(f);
    }
}

static int compile_gui(const char* engine_cfile, const char* out, int* kept_cfile,
                       const char* guidir, const char* sqlite_c, const char* sqlite_dir,
                       int have_sql) {
    char logbuf[8192];
    char logp[2048];
    int rc = 1;
    *kept_cfile = 0;
    logbuf[0] = 0;
#ifdef _WIN32
    {
        char vcvars[4096], outabs[4096], cabs[4096], habs[4096], labsa[4096], gcdir[4096];
        char bat[2048];
        char sqlabs[4096], sqldir[4096], sqlobj[4096];
        const char* tmp = getenv("TEMP");
        FILE* f;
        int pid = (int)_getpid();
        if (!find_vcvars(vcvars, sizeof(vcvars), g_target_arch)) {
            fprintf(stderr, "lumel: I could not find a C compiler for this chip. Install Visual Studio Build Tools with that chip, or set LUMEL_VCVARS or LUMEL_CC.\n");
            return 1;
        }
        if (!tmp || !tmp[0]) tmp = ".";
        snprintf(logp, sizeof(logp), "%s\\lumel2_guibuild_%d.log", tmp, pid);
        snprintf(bat, sizeof(bat), "%s\\lumel2_guibuild_%d.bat", tmp, pid);
        if (!_fullpath(cabs, engine_cfile, sizeof(cabs))) snprintf(cabs, sizeof(cabs), "%s", engine_cfile);
        if (!_fullpath(habs, guidir, sizeof(habs))) snprintf(habs, sizeof(habs), "%s", guidir);
        if (!_fullpath(outabs, out, sizeof(outabs))) snprintf(outabs, sizeof(outabs), "%s", out);
        snprintf(labsa, sizeof(labsa), "%s\\launcher.cpp", habs);
        snprintf(gcdir, sizeof(gcdir), "%s", habs);
        if (have_sql) {
            if (!_fullpath(sqlabs, sqlite_c, sizeof(sqlabs))) snprintf(sqlabs, sizeof(sqlabs), "%s", sqlite_c);
            if (!_fullpath(sqldir, sqlite_dir, sizeof(sqldir))) snprintf(sqldir, sizeof(sqldir), "%s", sqlite_dir);
            snprintf(sqlobj, sizeof(sqlobj), "%s\\sqlite3.obj", sqldir);
        } else {
            sqlabs[0] = 0; sqldir[0] = 0; sqlobj[0] = 0;
        }
        f = fopen(bat, "wb");
        if (!f) { fprintf(stderr, "lumel: I cannot write a build script in %s.\n", tmp); return 1; }
        fprintf(f, "@echo off\r\ncall \"%s\" >nul 2>nul\r\nif errorlevel 1 exit /b 3\r\n", vcvars);
        if (have_sql) {
            fprintf(f, "cl /nologo /TC /std:c11 /O2 /D_CRT_SECURE_NO_WARNINGS /I\"%s\" /c /Fo:\"%s\" \"%s\" >\"%s\" 2>&1\r\n", sqldir, sqlobj, sqlabs, logp);
            fprintf(f, "if errorlevel 1 exit /b 4\r\n");
            fprintf(f, "cl /nologo /TC /std:c11 /O2 /D_CRT_SECURE_NO_WARNINGS /I\"%s\" /c /Fo:\"%s\\engine.obj\" \"%s\" >>\"%s\" 2>&1\r\n", sqldir, habs, cabs, logp);
        } else {
            fprintf(f, "cl /nologo /TC /std:c11 /O2 /D_CRT_SECURE_NO_WARNINGS /c /Fo:\"%s\\engine.obj\" \"%s\" >\"%s\" 2>&1\r\n", habs, cabs, logp);
        }
        fprintf(f, "if errorlevel 1 exit /b 5\r\n");
        fprintf(f, "cl /nologo /std:c++17 /EHsc /O2 /DUNICODE /D_UNICODE /I\"%s\" /Dmain=lumel_host_main /c /Fo:\"%s\\host.obj\" \"%s\\host.cpp\" >>\"%s\" 2>&1\r\n", habs, habs, habs, logp);
        fprintf(f, "if errorlevel 1 exit /b 6\r\n");
        fprintf(f, "cl /nologo /std:c++17 /EHsc /O2 /I\"%s\" /c /Fo:\"%s\\launcher.obj\" \"%s\" >>\"%s\" 2>&1\r\n", habs, habs, labsa, logp);
        fprintf(f, "if errorlevel 1 exit /b 7\r\n");
        fprintf(f, "cl /nologo /Fe:\"%s\" \"%s\\launcher.obj\" \"%s\\host.obj\" \"%s\\engine.obj\"", outabs, habs, habs, habs);
        if (have_sql) fprintf(f, " \"%s\"", sqlobj);
        fprintf(f, " /link /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup >>\"%s\" 2>&1\r\n", logp);
        fprintf(f, "exit /b %%errorlevel%%\r\n");
        fclose(f);
        rc = run_bat(bat);
        read_log_into(logp, logbuf, sizeof(logbuf));
        remove(bat);
        remove(logp);
        (void)gcdir;
    }
#else
    {
        Str cmd;
        const char* cc = getenv("LUMEL_CC");
        const char* cxx = getenv("CXX");
        const char* tmp = getenv("TMPDIR");
        char engobj[2048], hostobj[2048], launchobj[2048], sqlobj[2048];
        if (!cc || !cc[0]) cc = getenv("CC");
        if (!cc || !cc[0]) cc = "cc";
        if (!cxx || !cxx[0]) cxx = "c++";
        if (!tmp || !tmp[0]) tmp = "/tmp";
        snprintf(logp, sizeof(logp), "%s/lumel2_guibuild_%d.log", tmp, (int)getpid());
        snprintf(engobj, sizeof(engobj), "%s/engine.o", guidir);
        snprintf(hostobj, sizeof(hostobj), "%s/host.o", guidir);
        snprintf(launchobj, sizeof(launchobj), "%s/launcher.o", guidir);
        snprintf(sqlobj, sizeof(sqlobj), "%s/sqlite3.o", sqlite_dir ? sqlite_dir : guidir);
        str_init(&cmd);
        str_add(&cmd, "( ");
        str_add(&cmd, cc);
        str_add(&cmd, " -std=c11 -O2 -c ");
        shell_quote(&cmd, engine_cfile);
        str_add(&cmd, " -o ");
        shell_quote(&cmd, engobj);
        if (have_sql && sqlite_c && sqlite_dir) {
            str_add(&cmd, " -I");
            shell_quote(&cmd, sqlite_dir);
        }
        str_add(&cmd, " && ");
        if (have_sql && sqlite_c && sqlite_dir) {
            str_add(&cmd, cc);
            str_add(&cmd, " -std=c11 -O2 -c -I");
            shell_quote(&cmd, sqlite_dir);
            str_add(&cmd, " ");
            shell_quote(&cmd, sqlite_c);
            str_add(&cmd, " -o ");
            shell_quote(&cmd, sqlobj);
            str_add(&cmd, " && ");
        }
        str_add(&cmd, cxx);
        str_add(&cmd, " -std=c++17 -O2 -Dmain=lumel_host_main -I");
        shell_quote(&cmd, guidir);
#ifdef __APPLE__
        str_add(&cmd, " -c ");
#else
        str_add(&cmd, " $(pkg-config --cflags gtk+-3.0 webkit2gtk-4.1) -c ");
#endif
        {
            char* hostc = (char*)xmalloc(strlen(guidir) + 16);
            char* launchc = (char*)xmalloc(strlen(guidir) + 20);
            sprintf(hostc, "%s/host.cpp", guidir);
            sprintf(launchc, "%s/launcher.cpp", guidir);
            shell_quote(&cmd, hostc);
            str_add(&cmd, " -o ");
            shell_quote(&cmd, hostobj);
            str_add(&cmd, " && ");
            str_add(&cmd, cxx);
            str_add(&cmd, " -std=c++17 -O2 -I");
            shell_quote(&cmd, guidir);
            str_add(&cmd, " -c ");
            shell_quote(&cmd, launchc);
            str_add(&cmd, " -o ");
            shell_quote(&cmd, launchobj);
            str_add(&cmd, " && ");
            str_add(&cmd, cxx);
            str_add(&cmd, " ");
            shell_quote(&cmd, launchobj);
            str_add(&cmd, " ");
            shell_quote(&cmd, hostobj);
            str_add(&cmd, " ");
            shell_quote(&cmd, engobj);
            if (have_sql) { str_add(&cmd, " "); shell_quote(&cmd, sqlobj); }
            str_add(&cmd, " -o ");
            shell_quote(&cmd, out);
#ifdef __APPLE__
            str_add(&cmd, " -framework WebKit -framework Cocoa -framework Foundation -framework UniformTypeIdentifiers -framework Carbon -lpthread -lm");
#else
            str_add(&cmd, " $(pkg-config --libs gtk+-3.0 webkit2gtk-4.1) -ldl -lpthread -lm");
#endif
            free(hostc);
            free(launchc);
        }
        str_add(&cmd, " ) > ");
        shell_quote(&cmd, logp);
        str_add(&cmd, " 2>&1");
        rc = system(cmd.d);
        read_log_into(logp, logbuf, sizeof(logbuf));
        remove(logp);
    }
#endif
    if (rc != 0) {
        if (logbuf[0]) fprintf(stderr, "%s\n", logbuf);
        fprintf(stderr, "lumel: the C compiler could not build this window program.\n");
        *kept_cfile = 1;
    }
    return rc;
}

static int write_bin_file(const char* path, const unsigned char* data, size_t n) {
    FILE* f = fopen(path, "wb");
    if (!f) return -1;
    if (n && fwrite(data, 1, n, f) != n) { fclose(f); return -1; }
    fclose(f);
    return 0;
}

static void cleanup_sqlite_tmp(const char* dir) {
#ifdef _WIN32
    char p[2048];
    snprintf(p, sizeof(p), "%s\\sqlite3.c", dir); remove(p);
    snprintf(p, sizeof(p), "%s\\sqlite3.h", dir); remove(p);
    snprintf(p, sizeof(p), "%s\\sqlite3.obj", dir); remove(p);
    _rmdir(dir);
#else
    char p[2048];
    snprintf(p, sizeof(p), "%s/sqlite3.c", dir); remove(p);
    snprintf(p, sizeof(p), "%s/sqlite3.h", dir); remove(p);
    snprintf(p, sizeof(p), "%s/sqlite3.o", dir); remove(p);
    rmdir(dir);
#endif
}

static void cleanup_gui_tmp(const char* dir) {
#ifdef _WIN32
    const char* names[] = {"engine.c", "engine.obj", "host.cpp", "webview.h", "WebView2.h", "host.obj", "launcher.cpp", "launcher.obj"};
    char p[2048];
    int i;
    for (i = 0; i < 8; i++) { snprintf(p, sizeof(p), "%s\\%s", dir, names[i]); remove(p); }
    _rmdir(dir);
#else
    const char* names[] = {"engine.c", "engine.o", "host.cpp", "webview.h", "WebView2.h", "host.o", "launcher.cpp", "launcher.o"};
    char p[2048];
    int i;
    for (i = 0; i < 8; i++) { snprintf(p, sizeof(p), "%s/%s", dir, names[i]); remove(p); }
    rmdir(dir);
#endif
}

static int cmd_build(const char* src, const char* outpath, int wait_flag, int gui_flag) {
    Str csrc;
    char cfile[2048];
    char sqldir[2048], sqlc[2048], sqlh[2048];
    char guidir[2048];
    const char* t = getenv("TEMP");
    int kept = 0, rc, needs_sqlite;
    if (!t || !t[0]) t = getenv("TMPDIR");
    if (!t || !t[0]) t = "/tmp";
#ifdef _WIN32
    if (!t || !t[0]) t = ".";
    snprintf(guidir, sizeof(guidir), "%s\\lumel2_gui_%d", t, (int)_getpid());
    snprintf(cfile, sizeof(cfile), "%s\\lumel2_prog_%d.c", t, (int)_getpid());
    snprintf(sqldir, sizeof(sqldir), "%s\\lumel2_sql_%d", t, (int)_getpid());
    snprintf(sqlc, sizeof(sqlc), "%s\\sqlite3.c", sqldir);
    snprintf(sqlh, sizeof(sqlh), "%s\\sqlite3.h", sqldir);
#else
    snprintf(guidir, sizeof(guidir), "%s/lumel2_gui_%d", t, (int)getpid());
    snprintf(cfile, sizeof(cfile), "%s/lumel2_prog_%d.c", t, (int)getpid());
    snprintf(sqldir, sizeof(sqldir), "%s/lumel2_sql_%d", t, (int)getpid());
    snprintf(sqlc, sizeof(sqlc), "%s/sqlite3.c", sqldir);
    snprintf(sqlh, sizeof(sqlh), "%s/sqlite3.h", sqldir);
#endif
    needs_sqlite = build_c_source(src, wait_flag, gui_flag, &csrc);
    if (gui_flag) {
        char hostc[2048], webh[2048], wv2h[2048], launchc[2048];
        size_t n = 0;
        const unsigned char* raw;
#ifdef _WIN32
        int mk = _mkdir(guidir);
#else
        int mk = mkdir(guidir, 0700);
#endif
        if (mk != 0) { fprintf(stderr, "lumel: I cannot make a temporary folder for the window build.\n"); return 1; }
#ifdef _WIN32
        snprintf(cfile, sizeof(cfile), "%s\\engine.c", guidir);
        snprintf(hostc, sizeof(hostc), "%s\\host.cpp", guidir);
        snprintf(webh, sizeof(webh), "%s\\webview.h", guidir);
        snprintf(wv2h, sizeof(wv2h), "%s\\WebView2.h", guidir);
        snprintf(launchc, sizeof(launchc), "%s\\launcher.cpp", guidir);
#else
        snprintf(cfile, sizeof(cfile), "%s/engine.c", guidir);
        snprintf(hostc, sizeof(hostc), "%s/host.cpp", guidir);
        snprintf(webh, sizeof(webh), "%s/webview.h", guidir);
        snprintf(wv2h, sizeof(wv2h), "%s/WebView2.h", guidir);
        snprintf(launchc, sizeof(launchc), "%s/launcher.cpp", guidir);
#endif
        raw = embed_vendor("host.cpp", &n);
        if (!raw || write_bin_file(hostc, raw, n) != 0) { fprintf(stderr, "lumel: I cannot write host.cpp.\n"); return 1; }
        raw = embed_vendor("webview.h", &n);
        if (!raw || write_bin_file(webh, raw, n) != 0) { fprintf(stderr, "lumel: I cannot write webview.h.\n"); return 1; }
        raw = embed_vendor("WebView2.h", &n);
        if (!raw || write_bin_file(wv2h, raw, n) != 0) { fprintf(stderr, "lumel: I cannot write WebView2.h.\n"); return 1; }
        if (write_bin_file(launchc, (const unsigned char*)gui_launcher_src(), strlen(gui_launcher_src())) != 0) {
            fprintf(stderr, "lumel: I cannot write launcher.cpp.\n"); return 1;
        }
    }
    {
        FILE* f = fopen(cfile, "wb");
        if (!f) { fprintf(stderr, "lumel: I cannot write '%s'.\n", cfile); return 1; }
        if (csrc.d) fwrite(csrc.d, 1, csrc.len, f);
        fclose(f);
    }
    if (needs_sqlite) {
        size_t n = 0;
        const unsigned char* raw;
#ifdef _WIN32
        int mk = _mkdir(sqldir);
#else
        int mk = mkdir(sqldir, 0700);
#endif
        if (mk != 0) { fprintf(stderr, "lumel: I cannot make a temporary folder for SQLite.\n"); if (!gui_flag) remove(cfile); return 1; }
        raw = embed_vendor("sqlite3.c", &n);
        if (!raw || write_bin_file(sqlc, raw, n) != 0) { fprintf(stderr, "lumel: I cannot write sqlite3.c.\n"); cleanup_sqlite_tmp(sqldir); if (!gui_flag) remove(cfile); return 1; }
        raw = embed_vendor("sqlite3.h", &n);
        if (!raw || write_bin_file(sqlh, raw, n) != 0) { fprintf(stderr, "lumel: I cannot write sqlite3.h.\n"); cleanup_sqlite_tmp(sqldir); if (!gui_flag) remove(cfile); return 1; }
    }
    if (gui_flag) {
        rc = compile_gui(cfile, outpath, &kept, guidir, needs_sqlite ? sqlc : NULL, needs_sqlite ? sqldir : NULL, needs_sqlite);
    } else {
        rc = compile_c(cfile, outpath, &kept, needs_sqlite ? sqlc : NULL, needs_sqlite ? sqldir : NULL);
    }
    if (needs_sqlite) cleanup_sqlite_tmp(sqldir);
    if (gui_flag) {
        if (rc == 0) cleanup_gui_tmp(guidir);
        else fprintf(stderr, "lumel: the window build files are kept at %s\n", guidir);
    } else if (rc != 0 && kept) {
        fprintf(stderr, "lumel: the C file is kept at %s\n", cfile);
    }
    return rc;
}

static void print_help(void) {
    printf("Lumel 2.0.0\n\n");
    printf("Use: lumel                        show this help\n");
    printf("     lumel build file.lml -o out.exe [--gui] [--wait] [--target arch]\n");
    printf("       --target x86, x64, or arm64 picks a Windows build chip (default: this PC).\n");
    printf("     lumel check file.lml\n");
    printf("     lumel fmt file.lml [--check]\n");
    printf("     lumel lint file.lml\n");
    printf("     lumel new hello|cli|app name\n");
    printf("     lumel repl\n");
    printf("     lumel pkg add <name> <path> | install [name] | list | remove <name>\n");
    printf("     lumel contents\n");
    printf("     lumel verify\n");
    printf("     lumel modules\n");
    printf("     lumel version\n");
}
static int repl_is_stmt(const char* t) {
    return starts_with_s(t, "make ") || starts_with_s(t, "set ") || starts_with_s(t, "say(") ||
           starts_with_s(t, "err(") || starts_with_s(t, "exit(") || starts_with_s(t, "import ") ||
           starts_with_s(t, "from ") || starts_with_s(t, "if ") || starts_with_s(t, "while ") ||
           starts_with_s(t, "for ") || starts_with_s(t, "task ") || starts_with_s(t, "struct ") ||
           starts_with_s(t, "enum ") || starts_with_s(t, "match ") || starts_with_s(t, "try") ||
           starts_with_s(t, "throw ") || starts_with_s(t, "defer ") || starts_with_s(t, "spawn ") ||
           starts_with_s(t, "async ") || starts_with_s(t, "return ") ||
           strcmp(t, "break") == 0 || strcmp(t, "continue") == 0;
}

/* ---------- embedded contents, verification, and module list ---------- */

static void pad_col(const char* s, int width) {
    int n = (int)strlen(s), i;
    fputs(s, stdout);
    for (i = n; i < width; i++) putchar(' ');
}

static int cmd_contents(int verify_only) {
    int i, bad = 0;
    size_t total = 0;
    int count = embed_part_count();
    if (!verify_only) {
        printf("Embedded contents of Lumel 2.0.0\n\n");
        pad_col("Part", 34);
        pad_col("Kind", 10);
        printf("%12s  %s\n", "Bytes", "SHA-256");
        for (i = 0; i < count; i++) {
            size_t nbytes = embed_part_bytes(i);
            pad_col(embed_part_name(i), 34);
            pad_col(embed_part_kind(i), 10);
            printf("%12lu  %s\n", (unsigned long)nbytes, embed_part_sha256(i));
            total += nbytes;
        }
        printf("\nParts: %d\n", count);
        printf("Total embedded text bytes: %lu\n", (unsigned long)total);
        return 0;
    }
    for (i = 0; i < count; i++) {
        const char* name = embed_part_name(i);
        size_t declared = embed_part_bytes(i);
        size_t actual_len = 0;
        const char* text = embed_part_data(i, &actual_len);
        char got[65];
        if (!text) {
            printf("FAIL %s: embedded part is missing\n", name);
            bad++;
            continue;
        }
        cli_sha256_hex(text, actual_len, got);
        if (actual_len != declared || strcmp(got, embed_part_sha256(i)) != 0) {
            printf("FAIL %s: expected %lu bytes and sha256 %s\n",
                   name, (unsigned long)declared, embed_part_sha256(i));
            printf("     got      %lu bytes and sha256 %s\n",
                   (unsigned long)actual_len, got);
            bad++;
        } else {
            printf("ok   %s (%lu bytes, sha256 %s)\n",
                   name, (unsigned long)actual_len, got);
        }
    }
    if (bad == 0) {
        printf("\nAll %d embedded parts match the manifest.\n", count);
        return 0;
    }
    fprintf(stderr, "lumel verify: %d embedded parts do not match the manifest.\n", bad);
    return 1;
}

static int cmd_modules(void) {
    int i, count = embed_module_count();
    for (i = 0; i < count; i++) printf("%s\n", embed_module_at(i));
    printf("Total: %d modules\n", count);
    return 0;
}

static int cmd_check(const char* path) {
    Program prog;
    Codegen cg;
    Str gen;
    parse_file(path, &prog);
    memset(&cg, 0, sizeof(cg));
    cg.prog = &prog;
    str_init(&gen);
    gen_program(&cg, &gen);
    printf("ok\n");
    return 0;
}
static int cmd_repl(void) {
    char line[4096];
    char srcp[1024], exe[1024], cmd[2300];
    const char* tmp = getenv("TEMP");
    if (!tmp || !tmp[0]) tmp = getenv("TMPDIR");
    if (!tmp || !tmp[0]) tmp = ".";
#ifdef _WIN32
    snprintf(srcp, sizeof(srcp), "%s\\lumel2_repl.lml", tmp);
    snprintf(exe, sizeof(exe), "%s\\lumel2_repl.exe", tmp);
#else
    snprintf(srcp, sizeof(srcp), "%s/lumel2_repl.lml", tmp);
    snprintf(exe, sizeof(exe), "%s/lumel2_repl", tmp);
#endif
    printf("Lumel 2.0.0 try-it loop\n");
    printf("Type a line of Lumel and press Enter. Each line runs on its own.\n");
    printf("Type :help for tips. Type :quit or a blank line to leave.\n");
    for (;;) {
        char* t;
        int rc;
        printf("lumel> ");
        fflush(stdout);
        if (!fgets(line, sizeof(line), stdin)) break;
        t = trim_copy(line);
        if (!t[0] || strcmp(t, ":quit") == 0 || strcmp(t, ":q") == 0 || strcmp(t, "quit") == 0 ||
            strcmp(t, "exit") == 0 || strcmp(t, ":exit") == 0) { free(t); break; }
        if (strcmp(t, ":help") == 0) {
            printf("Examples: say(\"hi\")   1 + 2   \"hello\" + \"!\"\n");
            printf("Each line runs as its own small program.\n");
            free(t);
            continue;
        }
        {
            FILE* f = fopen(srcp, "wb");
            if (!f) { fprintf(stderr, "lumel: I cannot write %s.\n", srcp); free(t); break; }
            if (repl_is_stmt(t)) fprintf(f, "%s\n", line);
            else fprintf(f, "say(%s)\n", line);
            fclose(f);
        }
        free(t);
        rc = cmd_build(srcp, exe, 0, 0);
        if (rc != 0) {
            printf("Build error.\n");
            continue;
        }
        snprintf(cmd, sizeof(cmd), "\"%s\"", exe);
        (void)system(cmd);
        remove(exe);
    }
    remove(srcp);
    return 0;
}

int main(int argc, char** argv) {
#ifdef _WIN32
    g_target_arch = host_arch();
#endif
    if (argc < 2) { print_help(); return 1; }
    if (strcmp(argv[1], "version") == 0 || strcmp(argv[1], "--version") == 0) {
        printf("lumel 2.0.0\n");
        return 0;
    }
    if (strcmp(argv[1], "help") == 0 || strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0) {
        print_help();
        return 0;
    }
    if (strcmp(argv[1], "check") == 0) {
        if (argc < 3) { fprintf(stderr, "lumel: give me a .lml file to check.\n"); return 1; }
        return cmd_check(argv[2]);
    }
    if (strcmp(argv[1], "contents") == 0) return cmd_contents(0);
    if (strcmp(argv[1], "verify") == 0) return cmd_contents(1);
    if (strcmp(argv[1], "modules") == 0) return cmd_modules();
    if (strcmp(argv[1], "pkg") == 0) return cli_cmd_pkg(argc - 2, argv + 2);
    if (strcmp(argv[1], "lint") == 0) return cli_cmd_lint(argc >= 3 ? argv[2] : NULL);
    if (strcmp(argv[1], "new") == 0) return cli_cmd_new(argc >= 3 ? argv[2] : NULL, argc >= 4 ? argv[3] : NULL);
    if (strcmp(argv[1], "fmt") == 0) {
        const char* path = NULL;
        int check_only = 0, i;
        for (i = 2; i < argc; i++) {
            if (strcmp(argv[i], "--check") == 0) check_only = 1;
            else if (!path) path = argv[i];
            else { fprintf(stderr, "lumel: use: lumel fmt file.lml [--check]\n"); return 1; }
        }
        if (!path) { fprintf(stderr, "lumel: use: lumel fmt file.lml [--check]\n"); return 1; }
        return cmd_fmt(path, check_only);
    }
    if (strcmp(argv[1], "repl") == 0) return cmd_repl();
    if (strcmp(argv[1], "build") == 0) {
        const char* src = NULL;
        const char* out = NULL;
        char outbuf[1024];
        int wait_flag = 0, gui_flag = 0, i;
        const char* target = NULL;
        for (i = 2; i < argc; i++) {
            if (strcmp(argv[i], "-o") == 0 && i + 1 < argc) { out = argv[++i]; }
            else if (strcmp(argv[i], "--wait") == 0) wait_flag = 1;
            else if (strcmp(argv[i], "--gui") == 0) { gui_flag = 1; }
            else if (strcmp(argv[i], "--target") == 0 && i + 1 < argc) { target = argv[++i]; }
            else if (!src) src = argv[i];
            else { fprintf(stderr, "lumel: I do not understand '%s'.\n", argv[i]); return 1; }
        }
        if (!src) { fprintf(stderr, "lumel: build needs a file.\n"); return 1; }
#ifdef _WIN32
        if (target) {
            int a = arch_from_name(target);
            if (!a) { fprintf(stderr, "lumel: --target must be x86, x64, or arm64.\n"); return 1; }
            g_target_arch = a;
        }
#else
        if (target) {
            fprintf(stderr, "lumel: --target is for Windows builds. Set LUMEL_CC to a C compiler for your system.\n");
            return 1;
        }
#endif
        if (!out) {
            const char* slash = strrchr(src, '/');
            const char* bslash = strrchr(src, '\\');
            const char* base = slash > bslash ? slash + 1 : (bslash ? bslash + 1 : src);
            const char* dot = strrchr(base, '.');
            size_t len = dot ? (size_t)(dot - base) : strlen(base);
            if (len > 900) len = 900;
            memcpy(outbuf, base, len);
#ifdef _WIN32
            strcpy(outbuf + len, ".exe");
#else
            outbuf[len] = 0;
#endif
            out = outbuf;
        }
        return cmd_build(src, out, wait_flag, gui_flag) == 0 ? 0 : 1;
    }
    fprintf(stderr, "lumel: I do not know the command '%s'. Try: lumel help\n", argv[1]);
    return 1;
}
