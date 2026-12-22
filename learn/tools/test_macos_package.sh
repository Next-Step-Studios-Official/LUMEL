#!/bin/sh
# Test the macOS release files for one chip. Run from learn/.
# Usage: sh tools/test_macos_package.sh x64|arm64
set -eu
ARCH_LABEL="${1:-${ARCH_LABEL:-arm64}}"
case "$ARCH_LABEL" in
  x64) MAC_ARCH="x86_64" ;;
  arm64) MAC_ARCH="arm64" ;;
  *) echo "unknown arch label: $ARCH_LABEL" >&2; exit 2 ;;
esac
ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
cd "$ROOT"
VER="2.0.0"
ZIP="dist/LUMEL-Learn-${VER}-macOS-${ARCH_LABEL}.zip"
DMG="dist/LUMEL-Learn-${VER}-macOS-${ARCH_LABEL}.dmg"
test -f "$ZIP" || { echo "missing $ZIP" >&2; exit 1; }
test -f "$DMG" || { echo "missing $DMG" >&2; exit 1; }
export WEBKIT_DISABLE_COMPOSITING_MODE=1
rm -rf build/ci
mkdir -p build/ci/zip build/ci/dmg

check_arch() {
  F="$1"
  WHAT="$2"
  GOT="$(lipo -archs "$F" 2>/dev/null | tr -d ' ')"
  if [ "$GOT" != "$MAC_ARCH" ]; then
    echo "wrong chip for $WHAT: got '$GOT', wanted '$MAC_ARCH'" >&2
    exit 1
  fi
}

echo "Checking macOS $ARCH_LABEL portable zip..."
ditto -x -k "$ZIP" build/ci/zip
A="build/ci/zip/LUMEL Learn.app"
test -x "$A/Contents/MacOS/LumelLearn"
test -x "$A/Contents/MacOS/runtime/LumelLearnEngine"
test -x "$A/Contents/MacOS/bin/lumel"
check_arch "$A/Contents/MacOS/LumelLearn" "portable host"
check_arch "$A/Contents/MacOS/runtime/LumelLearnEngine" "portable engine"
check_arch "$A/Contents/MacOS/bin/lumel" "portable compiler"
test "$(ls "$A/Contents/MacOS/audio"/*.mp3 | wc -l | tr -d ' ')" = "240"
test "$(ls "$A/Contents/Resources/examples"/*.lml | wc -l | tr -d ' ')" -ge 9
"$A/Contents/MacOS/bin/lumel" version | grep -q '2\.0\.0'
test -f "$A/Contents/MacOS/editors/lumel-2.0.0.vsix"
for f in README.md LICENSE NOTICE.txt TERMS_OF_SERVICE.md RELEASE_NOTES.md INSTALL.txt UNSIGNED.txt; do
  test -f "$A/Contents/Resources/$f" || { echo "portable doc missing: $f" >&2; exit 1; }
done
SIZE="$(du -sm "$A" | cut -f1 | tr -d ' ')"
echo "app size MB: $SIZE"
test "$SIZE" -ge 80
python3 tools/smoke_engine.py --engine "$A/Contents/MacOS/runtime/LumelLearnEngine" --assets-dir "$A/Contents/MacOS" --data-dir "$PWD/build/ci/data"
"$A/Contents/MacOS/LumelLearn" > build/ci/host.log 2>&1 &
HP=$!
sleep 6
if ! kill -0 "$HP" 2>/dev/null; then
  echo "portable host exited early:" >&2
  cat build/ci/host.log >&2
  exit 1
fi
pkill -f 'LumelLearnEngine' 2>/dev/null || true
kill "$HP" 2>/dev/null || true
wait "$HP" 2>/dev/null || true
echo "portable host started on macOS."

echo "Checking macOS $ARCH_LABEL setup DMG..."
hdiutil attach "$DMG" -nobrowse -mountpoint "$PWD/build/ci/dmg" >/dev/null
cleanup_dmg() { hdiutil detach "$PWD/build/ci/dmg" >/dev/null 2>&1 || true; }
trap cleanup_dmg EXIT
S="$PWD/build/ci/dmg/LUMEL Learn Setup.app"
test -x "$S/Contents/MacOS/LUMEL Learn Setup"
test -x "$S/Contents/MacOS/runtime/LumelLearnEngine"
test -f "$S/Contents/Info.plist"
check_arch "$S/Contents/MacOS/LUMEL Learn Setup" "setup host"
check_arch "$S/Contents/MacOS/runtime/LumelLearnEngine" "setup engine"
PAY="$S/Contents/Resources/payload"
test "$(ls "$PAY/app/audio"/*.mp3 | wc -l | tr -d ' ')" = "240"
test "$(ls "$PAY/examples"/*.lml | wc -l | tr -d ' ')" -ge 9
test -f "$PAY/editors/lumel-2.0.0.vsix"
test -x "$PAY/bin/lumel"
check_arch "$PAY/bin/lumel" "setup compiler"
"$PAY/bin/lumel" version | grep -q '2\.0\.0'
for f in README.md LICENSE NOTICE.txt TERMS_OF_SERVICE.md RELEASE_NOTES.md INSTALL.txt UNSIGNED.txt; do
  test -f "$PAY/docs/$f" || { echo "payload doc missing: $f" >&2; exit 1; }
done
python3 tools/test_setup.py --engine "$S/Contents/MacOS/runtime/LumelLearnEngine" --install-dir "$PWD/build/ci/setup-install" --platform macos
python3 tools/smoke_engine.py --engine "$PWD/build/ci/setup-install/Contents/MacOS/runtime/LumelLearnEngine" --assets-dir "$PWD/build/ci/setup-install/Contents/MacOS" --data-dir "$PWD/build/ci/smoke-setup"
python3 tools/test_finalize_mac.py --engine "$S/Contents/MacOS/runtime/LumelLearnEngine" --install-dir "$PWD/build/ci/setup-mac"
cleanup_dmg
trap - EXIT
echo "macOS $ARCH_LABEL checks passed."
