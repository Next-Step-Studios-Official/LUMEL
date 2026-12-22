#!/bin/sh
# Build the Lumel 2.0.0 compiler for the current system.
# Set CC to pick a C compiler, for example CC=aarch64-linux-gnu-gcc.
# Set OUT to pick the output path (default: build/v2/lumel2).
set -e
cd "$(dirname "$0")/.."
mkdir -p build/v2
if command -v python3 >/dev/null 2>&1; then python3 tools/embed_v2.py; else python tools/embed_v2.py; fi
OUT="${OUT:-build/v2/lumel2}"
mkdir -p "$(dirname "$OUT")"
LIBS="-pthread -lm"
if [ "$(uname -s)" = "Linux" ]; then LIBS="$LIBS -ldl"; fi
# shellcheck disable=SC2086
${CC:-cc} -std=c11 -O2 -Wall ${CFLAGS_EXTRA:-} -Ibuild/v2 -o "$OUT" \
  compiler/v2/util.c compiler/v2/inflate.c compiler/v2/lexer.c compiler/v2/parse_util.c \
  compiler/v2/parse_expr.c compiler/v2/parse_stmt.c compiler/v2/codegen.c \
  compiler/v2/gen_expr.c compiler/v2/cli.c compiler/v2/pkg.c compiler/v2/main.c $LIBS
