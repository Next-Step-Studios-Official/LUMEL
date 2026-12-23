from pathlib import Path

p = Path("runtime/v2_gc.h")
s = p.read_text()


def sub(old, new):
    global s
    assert s.count(old) == 1, "pattern not unique or missing: " + old[:70]
    s = s.replace(old, new, 1)


sub("static size_t lm2_gc_nroots = 0, lm2_gc_rootcap = 0;\n",
    "static size_t lm2_gc_nroots = 0, lm2_gc_rootcap = 0;\n"
    "static int lm2_gc_off = 0;\n"
    "static FILE* lm2_gc_trace_fp = NULL;\n"
    "static void lm2_gc_trace(const char* fmt, ...) {\n"
    "    va_list ap;\n"
    "    if (!lm2_gc_trace_fp) return;\n"
    "    va_start(ap, fmt);\n"
    "    vfprintf(lm2_gc_trace_fp, fmt, ap);\n"
    "    va_end(ap);\n"
    "    fflush(lm2_gc_trace_fp);\n"
    "}\n")

sub("#endif\n}\n\nstatic void lm2_gc_report(void) {",
    "#endif\n"
    "    lm2_gc_trace(\"capture here=%p lo=%p hi=%p span=%llu\\n\", (void*)here, (void*)lm2_gc_stack_lo, (void*)lm2_gc_stack_hi, (unsigned long long)(lm2_gc_stack_hi - lm2_gc_stack_lo));\n"
    "}\n\n"
    "static void lm2_gc_report(void) {")

sub("    lm2_gc_lock();\n    lm2_gc_capture_stack();\n",
    "    lm2_gc_lock();\n"
    "    {\n"
    "        const char* tf = getenv(\"LUMEL_GC_TRACE\");\n"
    "        if (tf && tf[0]) lm2_gc_trace_fp = fopen(tf, \"a\");\n"
    "        const char* off = getenv(\"LUMEL_GC_OFF\");\n"
    "        if (off && off[0] && off[0] != '0') lm2_gc_off = 1;\n"
    "    }\n"
    "    lm2_gc_capture_stack();\n")

sub("    if (!lm2_gc_ready || lm2_gc_running) return;\n    if (lm2_gc_active_tasks > 0) return;\n",
    "    if (!lm2_gc_ready || lm2_gc_running) return;\n    if (lm2_gc_off) return;\n    if (lm2_gc_active_tasks > 0) return;\n")

sub("    here = (uintptr_t)&marker;\n",
    "    here = (uintptr_t)&marker;\n"
    "    lm2_gc_trace(\"start here=%p hi=%p lo=%p regs=%p mod8=%u\\n\", (void*)here, (void*)lm2_gc_stack_hi, (void*)lm2_gc_stack_lo, (void*)&regs, (unsigned)(((uintptr_t)&regs) % 8));\n")

sub("    lm2_gc_scan_words(&ctx, &regs, sizeof(regs));\n",
    "    lm2_gc_scan_words(&ctx, &regs, sizeof(regs));\n    size_t nw_regs = ctx.nwork;\n")

sub("    /* Conservative stack scan: current frame up to the stack high address. */\n"
    "    if (lm2_gc_stack_hi > here) {\n"
    "        lm2_gc_scan_words(&ctx, (void*)here, (size_t)(lm2_gc_stack_hi - here));\n"
    "    } else if (lm2_gc_stack_lo && here > lm2_gc_stack_lo) {\n"
    "        lm2_gc_scan_words(&ctx, (void*)lm2_gc_stack_lo, (size_t)(here - lm2_gc_stack_lo));\n"
    "    }\n",
    "    size_t nw_roots = ctx.nwork;\n"
    "    int stack_mode = 0;\n"
    "    /* Conservative stack scan: current frame up to the stack high address. */\n"
    "    if (lm2_gc_stack_hi > here) {\n"
    "        lm2_gc_scan_words(&ctx, (void*)here, (size_t)(lm2_gc_stack_hi - here));\n"
    "        stack_mode = 1;\n"
    "    } else if (lm2_gc_stack_lo && here > lm2_gc_stack_lo) {\n"
    "        lm2_gc_scan_words(&ctx, (void*)lm2_gc_stack_lo, (size_t)(here - lm2_gc_stack_lo));\n"
    "        stack_mode = 2;\n"
    "    }\n"
    "    size_t nw_stack = ctx.nwork;\n")

sub("    free(ctx.work);\n    /* Sweep. */\n",
    "    lm2_gc_trace(\"marks ranges=%zu regs=%zu roots=%zu stack=%zu mode=%d\\n\", n, nw_regs, nw_roots - nw_regs, nw_stack - nw_roots, stack_mode);\n"
    "    free(ctx.work);\n"
    "    /* Sweep. */\n")

p.write_text(s)
print("gc trace patched")
