#!/bin/sh
# Build the native Lumel Learn window host on Linux or macOS.
# Usage: build_unix.sh <output-path>
set -eu
HERE="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
OUT="${1:-$HERE/host}"
CXX_BIN="${CXX:-c++}"
cd "$HERE"
case "$(uname -s)" in
  Darwin)
    "$CXX_BIN" -std=c++17 -O2 host.cpp -o "$OUT" \
      -framework WebKit -framework Cocoa -framework Foundation \
      -framework UniformTypeIdentifiers -framework Carbon -lpthread
    ;;
  *)
    PKG_CFLAGS="$(pkg-config --cflags gtk+-3.0 webkit2gtk-4.1)"
    PKG_LIBS="$(pkg-config --libs gtk+-3.0 webkit2gtk-4.1)"
    # shellcheck disable=SC2086
    "$CXX_BIN" -std=c++17 -O2 host.cpp -o "$OUT" $PKG_CFLAGS $PKG_LIBS -ldl -lpthread
    ;;
esac
chmod +x "$OUT"
echo "built $OUT"
