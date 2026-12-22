#!/usr/bin/env python3
"""Build build/v2/embed_v2.h for the Lumel 2.0 core compiler.

The generated header holds the runtime C source, every stdlib module, the
Terms of Service, compressed copies of vendored SQLite (used only when a
program imports sqlite), and a manifest (kind, key, name, byte length,
SHA-256) for the contents, verify, and modules commands.

Runtime order matters: v2_gc.h must come before runtime_core.h because it
installs the managed allocator, and the core parts v2_a.h .. v2_e.h follow.
Any other runtime/v2_*.h file is included automatically after those core
files in sorted order. Add future runtime parts simply by creating them in
runtime/; add stdlib modules simply by adding .lml files in stdlib/.
"""
import base64
import glob
import hashlib
import os
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "build", "v2", "embed_v2.h")

# Fixed order for the core runtime. Extra runtime/v2_*.h files are appended
# after these automatically so new 2.0 runtime parts are picked up on build.
CORE_RUNTIME = ["runtime/v2_gc.h", "runtime/runtime_core.h"] + [
    "runtime/v2_%s.h" % c for c in "abcde"
]

# Vendored source files stored compressed (raw DEFLATE, base64 in C).
# They are unpacked by compiler/v2/inflate.c only when needed.
VENDOR = [
    ("sqlite3.c", "vendor/sqlite/sqlite3.c"),
    ("sqlite3.h", "vendor/sqlite/sqlite3.h"),
    ("host.cpp", "runtime/host/host.cpp"),
    ("webview.h", "runtime/host/webview.h"),
    ("WebView2.h", "runtime/host/WebView2.h"),
]


def c_chunks(text, indent=""):
    out = []
    for line in text.splitlines(True):
        buf = []
        for ch in line:
            o = ord(ch)
            if ch == "\\":
                buf.append("\\\\")
            elif ch == '"':
                buf.append('\\"')
            elif ch == "\n":
                buf.append("\\n")
            elif ch == "\r":
                buf.append("\\r")
            elif ch == "\t":
                buf.append("\\t")
            elif 32 <= o < 127:
                buf.append(ch)
            else:
                for b in ch.encode("utf-8"):
                    buf.append("\\%03o" % b)
        out.append(indent + '"' + "".join(buf) + '"')
    if not out:
        out.append(indent + '""')
    return "\n".join(out)


def c_string(text):
    """One-line C string literal for manifest fields."""
    chunks = c_chunks(text)
    return " ".join(line.strip() for line in chunks.splitlines())


def read_text(path):
    # Universal newlines keep the generated C independent of Git CRLF
    # conversion. The manifest hashes the same text that is embedded.
    with open(path, "r", encoding="utf-8") as f:
        return f.read()


def sha256_text(text):
    return hashlib.sha256(text.encode("utf-8")).hexdigest()


def runtime_parts():
    relative = []
    seen = set()
    for rel in CORE_RUNTIME:
        path = os.path.join(ROOT, rel)
        if os.path.exists(path) and rel not in seen:
            relative.append(rel)
            seen.add(rel)
    extras = []
    for path in glob.glob(os.path.join(ROOT, "runtime", "v2_*.h")):
        rel = os.path.relpath(path, ROOT).replace(os.sep, "/")
        if rel not in seen:
            extras.append(rel)
            seen.add(rel)
    relative.extend(sorted(extras))
    return relative


def vendor_entries():
    entries = []
    for key, rel in VENDOR:
        path = os.path.join(ROOT, rel)
        with open(path, "rb") as f:
            raw = f.read()
        comp = zlib.compressobj(9, zlib.DEFLATED, -15)
        packed = comp.compress(raw) + comp.flush()
        b64 = base64.b64encode(packed).decode("ascii")
        entries.append({
            "key": key,
            "rel": rel,
            "raw": raw,
            "b64": b64,
            "packed": len(packed),
            "sha256": hashlib.sha256(raw).hexdigest(),
        })
    return entries


def main():
    parts = runtime_parts()
    runtime = ""
    runtime_entries = []
    offset = 0
    for rel in parts:
        text = read_text(os.path.join(ROOT, rel))
        chunk = text + "\n"  # embed_runtime_src appends one newline per part
        key = os.path.basename(rel)
        runtime_entries.append(
            ("runtime", key, rel, offset, len(chunk.encode("utf-8")), sha256_text(chunk))
        )
        runtime += chunk
        offset += len(chunk.encode("utf-8"))

    mods = []
    sdir = os.path.join(ROOT, "stdlib")
    for name in sorted(os.listdir(sdir)):
        if name.endswith(".lml"):
            mods.append((name[:-4], read_text(os.path.join(sdir, name))))

    terms_path = os.path.join(ROOT, "TERMS_OF_SERVICE.md")
    terms = read_text(terms_path) if os.path.exists(terms_path) else ""

    vendors = vendor_entries()

    manifest = list(runtime_entries)
    for name, src in mods:
        manifest.append(
            ("module", name, "stdlib/%s.lml" % name, 0, len(src.encode("utf-8")), sha256_text(src))
        )
    manifest.append(
        ("terms", "terms", "TERMS_OF_SERVICE.md", 0, len(terms.encode("utf-8")), sha256_text(terms))
    )
    for v in vendors:
        manifest.append(
            ("vendor", v["key"], v["rel"], 0, len(v["raw"]), v["sha256"])
        )

    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write("/* Generated by tools/embed_v2.py. Do not edit. */\n")
        f.write("static const char lm2_runtime_src[] =\n")
        f.write(c_chunks(runtime))
        f.write(";\n")
        f.write("static const char lm2_terms_src[] =\n")
        f.write(c_chunks(terms))
        f.write(";\n")
        f.write("typedef struct Lm2Module { const char* name; const char* src; } Lm2Module;\n")
        f.write("static const Lm2Module lm2_modules[] = {\n")
        for name, src in mods:
            f.write('{"%s",\n' % name)
            f.write(c_chunks(src))
            f.write("},\n")
        f.write("};\n")
        f.write("static const int lm2_nmodules = %d;\n" % len(mods))
        for idx, v in enumerate(vendors):
            f.write("static const char lm2_vendor_%d_b64[] =\n" % idx)
            f.write(c_chunks(v["b64"]))
            f.write(";\n")
        f.write("typedef struct Lm2Vendor {\n")
        f.write("    const char* key;\n")
        f.write("    const char* b64;\n")
        f.write("    size_t packed;\n")
        f.write("    size_t bytes;\n")
        f.write("} Lm2Vendor;\n")
        f.write("static const Lm2Vendor lm2_vendors[] = {\n")
        for idx, v in enumerate(vendors):
            f.write(
                '    {%s, lm2_vendor_%d_b64, (size_t)%d, (size_t)%d},\n'
                % (c_string(v["key"]), idx, v["packed"], len(v["raw"]))
            )
        f.write("};\n")
        f.write("static const int lm2_nvendors = %d;\n" % len(vendors))
        f.write("typedef struct Lm2Part {\n")
        f.write("    const char* kind;\n")
        f.write("    const char* key;\n")
        f.write("    const char* name;\n")
        f.write("    size_t offset;\n")
        f.write("    size_t bytes;\n")
        f.write("    const char* sha256;\n")
        f.write("} Lm2Part;\n")
        f.write("static const Lm2Part lm2_manifest[] = {\n")
        for kind, key, name, off, nbytes, digest in manifest:
            f.write(
                "    {%s, %s, %s, (size_t)%d, (size_t)%d, %s},\n"
                % (
                    c_string(kind),
                    c_string(key),
                    c_string(name),
                    off,
                    nbytes,
                    c_string(digest),
                )
            )
        f.write("};\n")
        f.write("static const int lm2_nmanifest = %d;\n" % len(manifest))
    print(
        "wrote %s (%d bytes, %d modules, runtime %d bytes, %d vendor files, %d parts)"
        % (
            OUT,
            os.path.getsize(OUT),
            len(mods),
            len(runtime.encode("utf-8")),
            len(vendors),
            len(manifest),
        )
    )


if __name__ == "__main__":
    main()
