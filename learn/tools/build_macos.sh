#!/bin/sh
# Build unsigned macOS release files for LUMEL Learn 2.0.0 + Lumel 2.0.0.
# Writes two 2.0.0 files to dist/ and keeps other files there (such as old 1.1.0 downloads):
#   LUMEL-Learn-2.0.0-macOS-<arch>.dmg   (combined setup)
#   LUMEL-Learn-2.0.0-macOS-<arch>.zip   (portable app bundle)
# Setup installs LUMEL Learn.app in ~/Applications with the engine in
# Contents/MacOS/runtime and the compiler inside the app bundle too.
set -eu
ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
cd "$ROOT"
LUMEL_ROOT="${LUMEL_ROOT:-$(CDPATH= cd -- "$ROOT/.." && pwd)}"
LUMEL="${LUMEL_BIN:-}"
if [ -z "$LUMEL" ]; then
  for cand in "$LUMEL_ROOT/build/v2/lumel2" "$LUMEL_ROOT/bin/lumel2"; do
    if [ -x "$cand" ]; then LUMEL="$cand"; break; fi
  done
fi
if [ -z "$LUMEL" ] || [ ! -x "$LUMEL" ]; then
  echo "Lumel 2.0.0 compiler not found. Build it with 'sh tools/build_v2.sh' or set LUMEL_BIN." >&2
  exit 1
fi
if ! "$LUMEL" version 2>/dev/null | grep -q '2\.0\.0'; then
  echo "The compiler at $LUMEL does not report Lumel 2.0.0." >&2
  exit 1
fi
VER="${VERSION:-2.0.0}"
LVER="2.0.0"
if [ -z "${ARCH_LABEL:-}" ]; then
  case "$(uname -m)" in
    x86_64|amd64) ARCH_LABEL=x64 ;;
    arm64|aarch64) ARCH_LABEL=arm64 ;;
    *) echo "Cannot guess ARCH_LABEL for $(uname -m). Set ARCH_LABEL=x64 or arm64." >&2; exit 2 ;;
  esac
fi
case "$ARCH_LABEL" in
  x64|arm64) ;;
  *) echo "ARCH_LABEL must be x64 or arm64." >&2; exit 2 ;;
esac
for f in README.md LICENSE NOTICE.txt TERMS_OF_SERVICE.md RELEASE_NOTES.md INSTALL.txt; do
  if [ ! -f "$LUMEL_ROOT/$f" ]; then echo "Shared doc missing: $LUMEL_ROOT/$f" >&2; exit 1; fi
done
for f in assets/audio/u1l1.mp3 assets/icon-256.png; do
  if [ ! -f "$LUMEL_ROOT/$f" ]; then echo "Shared asset missing: $LUMEL_ROOT/$f" >&2; exit 1; fi
done
HOST_SRC="${HOST_BIN:-$ROOT/build/macos/LumelLearn-host}"
ENGINE="$ROOT/build/macos/LumelLearnEngine"
COMPILER="${LUMEL_COMPILER_BIN:-$ROOT/build/macos/lumel}"
VSIX="${VSIX_PATH:-$LUMEL_ROOT/editors/vscode/lumel-$LVER.vsix}"
mkdir -p dist build/macos
rm -f "dist/LUMEL-Learn-${VER}-macOS-${ARCH_LABEL}.dmg" "dist/LUMEL-Learn-${VER}-macOS-${ARCH_LABEL}.zip"
if [ ! -x "$HOST_SRC" ]; then
  sh "$LUMEL_ROOT/runtime/host/build_unix.sh" "$HOST_SRC"
fi
# The Learn engine is a protocol engine launched by LumelLearn. Do not pass
# --gui: in Lumel 2.0.0 that builds a self-hosted desktop window app.
"$LUMEL" build src/main.lml -o "$ENGINE"
chmod +x "$ENGINE" "$HOST_SRC"
if [ ! -f "$COMPILER" ]; then
  cp "$LUMEL" "$COMPILER"
fi
chmod +x "$COMPILER"
strip "$ENGINE" 2>/dev/null || true
strip "$COMPILER" 2>/dev/null || true
if [ ! -f "$VSIX" ]; then echo "Missing VSIX: $VSIX" >&2; exit 1; fi
ICNS="build/macos/AppIcon.icns"
iconutil -c icns packaging/macos/icon.iconset -o "$ICNS"

stage_res() {
  D="$1"
  mkdir -p "$D/examples"
  for f in README.md LICENSE NOTICE.txt TERMS_OF_SERVICE.md RELEASE_NOTES.md INSTALL.txt; do
    cp "$LUMEL_ROOT/$f" "$D/$f"
  done
  cp "$LUMEL_ROOT/INSTALL.txt" "$D/UNSIGNED.txt"
  cp "$LUMEL_ROOT"/examples/*.lml "$D/examples/"
}

# ---------- Portable app bundle (zip) ----------
APP="build/macos/LUMEL Learn.app"
rm -rf "$APP"
mkdir -p "$APP/Contents/MacOS/runtime" "$APP/Contents/MacOS/audio" \
  "$APP/Contents/MacOS/bin" "$APP/Contents/MacOS/editors" "$APP/Contents/Resources"
cp "$HOST_SRC" "$APP/Contents/MacOS/LumelLearn"
cp "$ENGINE" "$APP/Contents/MacOS/runtime/LumelLearnEngine"
cp "$LUMEL_ROOT"/assets/audio/*.mp3 "$APP/Contents/MacOS/audio/"
cp "$COMPILER" "$APP/Contents/MacOS/bin/lumel"
cp "$VSIX" "$APP/Contents/MacOS/editors/lumel-$LVER.vsix"
cp "$ICNS" "$APP/Contents/Resources/AppIcon.icns"
cp packaging/macos/Info.plist "$APP/Contents/Info.plist"
stage_res "$APP/Contents/Resources"
chmod +x "$APP/Contents/MacOS/LumelLearn" "$APP/Contents/MacOS/runtime/LumelLearnEngine" "$APP/Contents/MacOS/bin/lumel"
codesign --force --deep --sign - "$APP" >/dev/null 2>&1 || true
OUT_ZIP="dist/LUMEL-Learn-${VER}-macOS-${ARCH_LABEL}.zip"
rm -f "$OUT_ZIP"
ditto -c -k --keepParent "$APP" "$OUT_ZIP"

# ---------- Combined setup app ----------
SAPP="build/macos/LUMEL Learn Setup.app"
rm -rf "$SAPP"
PAYLOAD="$SAPP/Contents/Resources/payload"
mkdir -p "$SAPP/Contents/MacOS/runtime" "$PAYLOAD/app/runtime" "$PAYLOAD/app/audio" \
  "$PAYLOAD/docs" "$PAYLOAD/bin" "$PAYLOAD/editors" "$PAYLOAD/examples"
cp "$HOST_SRC" "$SAPP/Contents/MacOS/LUMEL Learn Setup"
cp "$ENGINE" "$SAPP/Contents/MacOS/runtime/LumelLearnEngine"
chmod +x "$SAPP/Contents/MacOS/LUMEL Learn Setup" "$SAPP/Contents/MacOS/runtime/LumelLearnEngine"
cp "$HOST_SRC" "$PAYLOAD/app/LumelLearn"
cp "$ENGINE" "$PAYLOAD/app/runtime/LumelLearnEngine"
chmod +x "$PAYLOAD/app/LumelLearn" "$PAYLOAD/app/runtime/LumelLearnEngine"
cp "$LUMEL_ROOT"/assets/audio/*.mp3 "$PAYLOAD/app/audio/"
cp packaging/macos/Info.plist "$PAYLOAD/app/Info.plist"
cp "$ICNS" "$PAYLOAD/app/AppIcon.icns"
stage_res "$PAYLOAD/docs"
cp "$LUMEL_ROOT"/examples/*.lml "$PAYLOAD/examples/"
cp "$COMPILER" "$PAYLOAD/bin/lumel"
cp "$VSIX" "$PAYLOAD/editors/lumel-$LVER.vsix"
chmod +x "$PAYLOAD/bin/lumel"
cp "$ICNS" "$SAPP/Contents/Resources/AppIcon.icns"
cp packaging/macos/Info.plist.setup "$SAPP/Contents/Info.plist"
codesign --force --deep --sign - "$SAPP" >/dev/null 2>&1 || true

# ---------- Setup DMG ----------
DMG="build/macos/dmg"
rm -rf "$DMG"
mkdir -p "$DMG"
cp -R "$SAPP" "$DMG/"
cat > "build/macos/OPEN-SETUP.txt" <<EOF
LUMEL Learn Setup ${VER} for macOS ${ARCH_LABEL}
===============================================
This build is not signed with a paid Apple Developer certificate. If macOS
blocks it, right-click LUMEL Learn Setup.app and choose Open, then confirm Open.

1. Open LUMEL Learn Setup.app from this disk image.
2. Read and accept the Terms of Service.
3. Pick options: PATH for lumel, the ~/Applications shortcut, and the editor extension.
4. Click Install. Setup puts everything in one app folder:
   ~/Applications/LUMEL Learn.app
   The engine is hidden in Contents/MacOS/runtime. The Lumel ${LVER} compiler
   is inside the app at Contents/MacOS/bin/lumel, and the extension is in
   Contents/MacOS/editors/lumel-${LVER}.vsix. Old ~/.lumel folders are removed.
5. Start the app from ~/Applications or Spotlight. Open a new terminal and
   run lumel version after setup. Finder Open With opens .lml files in
   LUMEL Learn.

The app works fully offline. Progress stays on this Mac.
The portable app is also in the .zip file: open LUMEL Learn.app directly.
Read INSTALL.txt for unsigned steps for every system and file type.
EOF
cp "build/macos/OPEN-SETUP.txt" "$DMG/Read Me First.txt"
OUT_DMG="dist/LUMEL-Learn-${VER}-macOS-${ARCH_LABEL}.dmg"
rm -f "$OUT_DMG"
created=0
for attempt in 1 2 3 4 5; do
  if hdiutil create -volname "LUMEL Learn Setup ${ARCH_LABEL}" -srcfolder "$DMG" -ov -format UDZO "$OUT_DMG"; then
    created=1
    break
  fi
  echo "hdiutil create failed (attempt $attempt). Cleaning up and retrying..."
  for mp in /Volumes/LUMEL*; do
    if [ -d "$mp" ]; then hdiutil detach "$mp" -force >/dev/null 2>&1 || true; fi
  done
  rm -f "$OUT_DMG"
  sleep 5
done
if [ "$created" != "1" ]; then
  echo "hdiutil create failed after retries" >&2
  exit 1
fi
rm -rf "$ROOT/build"
ls -lh dist
