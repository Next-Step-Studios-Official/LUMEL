#!/bin/sh
# Build lumel on Linux or macOS. Needs a C compiler (cc or clang/gcc).
set -eu
ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
TMP="$ROOT/build_tmp"
CC_BIN="${CC:-cc}"
rm -rf "$TMP"
mkdir -p "$TMP" "$ROOT/bin"
cp "$ROOT/runtime/runtime_core.h" "$TMP/runtime_core.h"
"$CC_BIN" -std=c11 -O2 -o "$TMP/seed" "$ROOT/seed.c" -lm
"$TMP/seed" "$ROOT/tools/embed.lml" -o "$TMP/embed"
"$TMP/embed" "$ROOT/runtime/runtime_core.h" "$ROOT/stdlib" "$ROOT/TERMS_OF_SERVICE.md" "$ROOT/data/unicode_db.txt" "$ROOT/compiler/embedded.lml"
cat "$ROOT/compiler/embedded.lml" "$ROOT/compiler/lumel.lml" > "$TMP/lumel_full.lml"
"$TMP/seed" "$TMP/lumel_full.lml" -o "$TMP/stage1"
(cd "$TMP" && CC="$CC_BIN" "$TMP/stage1" build "$TMP/lumel_full.lml" -o "$TMP/stage2")
rm -f "$ROOT/bin/lumel.exe"
cp "$TMP/stage2" "$ROOT/bin/lumel"
chmod +x "$ROOT/bin/lumel"
rm -rf "$TMP"
echo "built bin/lumel"
