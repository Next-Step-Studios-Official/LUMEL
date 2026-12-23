#!/bin/sh
# Test the Linux release files for one chip. Run from learn/ or pass its path.
# Usage: sh tools/test_linux_package.sh x86|x64|arm32|arm64
# Set SKIP_HOST_RUN=1 to skip the real window launch (for QEMU Docker CI jobs).
set -eu
ARCH_LABEL="${1:-${ARCH_LABEL:-x64}}"
case "$ARCH_LABEL" in
  x86) BIN_ARCH_RE='ELF 32-bit.*(Intel 80386|i386|i686)' ;;
  x64) BIN_ARCH_RE='ELF 64-bit.*(x86-64|x86_64)' ;;
  arm32) BIN_ARCH_RE='ELF 32-bit.*ARM' ;;
  arm64) BIN_ARCH_RE='ELF 64-bit.*(aarch64|ARM aarch64)' ;;
  *) echo "unknown arch label: $ARCH_LABEL" >&2; exit 2 ;;
esac
ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
cd "$ROOT"
LUMEL_ROOT="$(CDPATH= cd -- "$ROOT/.." && pwd)"
VER="2.0.0"
APPIMG="$ROOT/dist/LUMEL-Learn-${VER}-linux-${ARCH_LABEL}.AppImage"
PORTABLE="$ROOT/dist/LUMEL-Learn-${VER}-linux-${ARCH_LABEL}-portable.tar.gz"
test -f "$APPIMG" || { echo "missing $APPIMG" >&2; exit 1; }
test -f "$PORTABLE" || { echo "missing $PORTABLE" >&2; exit 1; }
CI="$ROOT/build/ci"
rm -rf "$CI"
mkdir -p "$CI/appimage" "$CI/portable"

check_arch() {
  F="$1"
  WHAT="$2"
  file "$F" > "$CI/file-check.txt"
  if ! grep -Eq "$BIN_ARCH_RE" "$CI/file-check.txt"; then
    echo "wrong chip for $WHAT ($ARCH_LABEL):" >&2
    cat "$CI/file-check.txt" >&2
    exit 1
  fi
}

echo "Checking AppImage for $ARCH_LABEL..."
chmod +x "$APPIMG"
check_arch "$APPIMG" "AppImage"
RUN_APPIMG="$APPIMG"
if [ "$ARCH_LABEL" = "arm32" ]; then
  # The armhf AppImage runtime puts its type marker ("AI\002") in the ELF
  # header padding. binfmt_misc does not match that magic, so the file cannot
  # start inside an arm/v7 container on an x64 host. Clear the marker in a
  # test copy only; the release file stays unchanged.
  RUN_APPIMG="$CI/LUMEL-Learn-2.0.0-linux-arm32-test.AppImage"
  cp "$APPIMG" "$RUN_APPIMG"
  chmod +x "$RUN_APPIMG"
  printf '\000\000\000' | dd of="$RUN_APPIMG" bs=1 seek=8 conv=notrunc 2>/dev/null
fi
(cd "$CI/appimage" && "$RUN_APPIMG" --appimage-extract >/dev/null)
SQ="$CI/appimage/squashfs-root"
test -x "$SQ/AppRun"
test -x "$SQ/usr/bin/LumelLearn"
test -x "$SQ/usr/bin/runtime/LumelLearnEngine"
check_arch "$SQ/usr/bin/LumelLearn" "host"
check_arch "$SQ/usr/bin/runtime/LumelLearnEngine" "engine"
PAY="$SQ/usr/share/lumel-setup"
test "$(ls "$PAY/app/audio"/*.mp3 | wc -l)" = "240"
test "$(ls "$PAY/examples"/*.lml | wc -l)" -ge 9
test -f "$PAY/editors/lumel-2.0.0.vsix"
for f in README.md LICENSE NOTICE.txt TERMS_OF_SERVICE.md RELEASE_NOTES.md INSTALL.txt UNSIGNED.txt; do
  test -f "$PAY/docs/$f" || { echo "payload doc missing: $f" >&2; exit 1; }
done
test -x "$PAY/bin/lumel"
check_arch "$PAY/bin/lumel" "compiler"
"$PAY/bin/lumel" version | grep -q '2\.0\.0'

python3 tools/test_setup.py --engine "$SQ/usr/bin/runtime/LumelLearnEngine" --install-dir "$CI/setup-install" --platform linux
python3 tools/test_finalize_linux.py --engine "$SQ/usr/bin/runtime/LumelLearnEngine" --install-dir "$CI/setup-real"
python3 tools/test_finalize_mac.py --engine "$SQ/usr/bin/runtime/LumelLearnEngine" --install-dir "$CI/setup-mac"
python3 tools/smoke_engine.py --engine "$CI/setup-install/runtime/LumelLearnEngine" --assets-dir "$CI/setup-install" --data-dir "$CI/smoke-setup"
test -x "$CI/setup-install/bin/lumel"
"$CI/setup-install/bin/lumel" version | grep -q '2\.0\.0'

echo "Checking portable tar.gz for $ARCH_LABEL..."
tar -xzf "$PORTABLE" -C "$CI/portable"
P="$CI/portable/LUMEL"
test -d "$P"
test -x "$P/LumelLearn"
test -x "$P/runtime/LumelLearnEngine"
test -x "$P/bin/lumel"
test ! -e "$P/LumelLearnEngine"
check_arch "$P/LumelLearn" "portable host"
check_arch "$P/runtime/LumelLearnEngine" "portable engine"
check_arch "$P/bin/lumel" "portable compiler"
test "$(ls "$P/audio"/*.mp3 | wc -l)" = "240"
test "$(ls "$P/examples"/*.lml | wc -l)" -ge 9
test -f "$P/editors/lumel-2.0.0.vsix"
for f in README.md LICENSE NOTICE.txt TERMS_OF_SERVICE.md RELEASE_NOTES.md INSTALL.txt UNSIGNED.txt; do
  test -f "$P/docs/$f" || { echo "portable doc missing: $f" >&2; exit 1; }
done
test -f "$P/INSTALL.txt"
test -f "$P/README-PORTABLE.txt"
"$P/bin/lumel" version | grep -q '2\.0\.0'
python3 tools/smoke_engine.py --engine "$P/runtime/LumelLearnEngine" --assets-dir "$P" --data-dir "$CI/smoke-portable"

if [ "${SKIP_HOST_RUN:-0}" != "1" ]; then
  echo "Checking that the AppImage setup window and portable host start..."
  export WEBKIT_DISABLE_COMPOSITING_MODE=1
  export WEBKIT_DISABLE_DMABUF_RENDERER=1
  export APPIMAGE_EXTRACT_AND_RUN=1
  timeout 20 xvfb-run -a "$APPIMG" > "$CI/appimage.log" 2>&1 &
  AP=$!
  sleep 8
  if ! kill -0 "$AP" 2>/dev/null; then
    echo "AppImage setup exited early:" >&2
    cat "$CI/appimage.log" >&2
    exit 1
  fi
  pkill -f 'LumelLearn --setup' 2>/dev/null || true
  pkill -f 'LumelLearnEngine' 2>/dev/null || true
  wait "$AP" 2>/dev/null || true
  echo "AppImage setup window started under Xvfb."

  (cd "$P" && timeout 15 xvfb-run -a ./LumelLearn > "$CI/portable-host.log" 2>&1) &
  HP=$!
  sleep 6
  if ! kill -0 "$HP" 2>/dev/null; then
    echo "Portable host exited early:" >&2
    cat "$CI/portable-host.log" >&2
    exit 1
  fi
  pkill -f 'LumelLearnEngine' 2>/dev/null || true
  kill "$HP" 2>/dev/null || true
  wait "$HP" 2>/dev/null || true
  echo "Portable host started under Xvfb."
fi

echo "Linux $ARCH_LABEL checks passed."
