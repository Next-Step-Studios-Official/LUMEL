import sys
from pathlib import Path

mode = sys.argv[1]
p = Path("runtime/v2_gc.h")
s = p.read_text()


def sub(old, new):
    global s
    assert s.count(old) == 1, "pattern missing: " + old[:60]
    s = s.replace(old, new, 1)


if mode == "fullstack":
    sub(
        "    /* Conservative stack scan: current frame up to the stack high address. */\n"
        "    if (lm2_gc_stack_hi > here) {\n"
        "        lm2_gc_scan_words(&ctx, (void*)here, (size_t)(lm2_gc_stack_hi - here));\n"
        "    } else if (lm2_gc_stack_lo && here > lm2_gc_stack_lo) {\n"
        "        lm2_gc_scan_words(&ctx, (void*)lm2_gc_stack_lo, (size_t)(here - lm2_gc_stack_lo));\n"
        "    }\n",
        "    /* Conservative stack scan: full known stack range. */\n"
        "    if (lm2_gc_stack_lo && lm2_gc_stack_hi > lm2_gc_stack_lo) {\n"
        "        lm2_gc_scan_words(&ctx, (void*)lm2_gc_stack_lo, (size_t)(lm2_gc_stack_hi - lm2_gc_stack_lo));\n"
        "    } else if (lm2_gc_stack_hi > here) {\n"
        "        lm2_gc_scan_words(&ctx, (void*)here, (size_t)(lm2_gc_stack_hi - here));\n"
        "    }\n",
    )
elif mode == "log":
    sub(
        "            if (!cur->mark) {\n"
        "                if (prev) prev->next = nxt;\n",
        "            if (!cur->mark) {\n"
        "                {\n"
        "                    char* pp = (char*)cur + sizeof(Lm2GcHdr);\n"
        "                    size_t zz; int hit = 0;\n"
        "                    if (cur->size >= 11) {\n"
        "                        for (zz = 0; zz + 11 <= cur->size; zz++) {\n"
        "                            if (memcmp(pp + zz, \"export PATH\", 11) == 0) { hit = 1; break; }\n"
        "                        }\n"
        "                    }\n"
        "                    if (hit) {\n"
        "                        uintptr_t target = (uintptr_t)pp;\n"
        "                        uintptr_t q; uintptr_t in_scan = 0; uintptr_t in_low = 0; uintptr_t in_regs = 0;\n"
        "                        for (q = (uintptr_t)here; q + 8 <= lm2_gc_stack_hi; q += 8) {\n"
        "                            uintptr_t w; memcpy(&w, (void*)q, 8);\n"
        "                            if (w >= target && w < target + cur->size) { in_scan = q; break; }\n"
        "                        }\n"
        "                        {\n"
        "                            uintptr_t lowlim = here > 262144u ? here - 262144u : 0;\n"
        "                            if (lowlim < lm2_gc_stack_lo) lowlim = lm2_gc_stack_lo;\n"
        "                            for (q = (uintptr_t)lowlim; q + 8 <= here; q += 8) {\n"
        "                                uintptr_t w; memcpy(&w, (void*)q, 8);\n"
        "                                if (w >= target && w < target + cur->size) { in_low = q; break; }\n"
        "                            }\n"
        "                        }\n"
        "                        {\n"
        "                            size_t zr; for (zr = 0; zr + 8 <= sizeof(regs); zr++) {\n"
        "                                uintptr_t w; memcpy(&w, (char*)&regs + zr, 8);\n"
        "                                if (w >= target && w < target + cur->size) { in_regs = 1; break; }\n"
        "                            }\n"
        "                        }\n"
        "                        fprintf(stderr, \"GCLOG freed-export-PATH ptr=%p size=%zu here=%p in_scan=%p in_low=%p in_regs=%lu total=%zu\\n\", (void*)pp, cur->size, (void*)here, (void*)in_scan, (void*)in_low, (unsigned long)in_regs, n);\n"
        "                    }\n"
        "                }\n"
        "                if (prev) prev->next = nxt;\n",
    )
else:
    raise SystemExit("unknown mode")

p.write_text(s)
print("gcprobe patched", mode)
