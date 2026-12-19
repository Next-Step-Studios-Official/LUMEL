#!/bin/sh
# Build unsigned macOS files for LUMEL Learn on a Mac build machine.
# Outputs: portable app .zip and the combined setup .dmg. The setup app installs
# the app in ~/Applications, the Lumel compiler in ~/.lumel/bin, and the editor
# extension if VS Code or RS Code is found.
set -eu
ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
cd "$ROOT"
LUMEL_ROOT="${LUMEL_ROOT:-$(CDPATH= cd -- "$ROOT/.." && pwd)}"
LUMEL="${LUMEL_BIN:-$LUMEL_ROOT/bin/lumel}"
VER="${VERSION:-1.0.0}"
LVER="1.3.0"
ARCH_LABEL="${ARCH_LABEL:-arm64}"
HOST_SRC="${HOST_BIN:-$ROOT/build/macos/LumelLearn-host}"
ENGINE="$ROOT/build/macos/LumelLearnEngine"
COMPILER="${LUMEL_COMPILER_BIN:-$ROOT/build/macos/lumel}"
VSIX="${VSIX_PATH:-$LUMEL_ROOT/editors/vscode/lumel-1.3.0.vsix}"
mkdir -p dist build/macos
if [ ! -x "$HOST_SRC" ]; then
  sh "$LUMEL_ROOT/runtime/host/build_unix.sh" "$HOST_SRC"
fi
"$LUMEL" build src/main.lml -o "$ENGINE"
chmod +x "$ENGINE" "$HOST_SRC"
if [ ! -f "$COMPILER" ]; then
  if [ -f "$LUMEL_ROOT/bin/lumel" ]; then cp "$LUMEL_ROOT/bin/lumel" "$COMPILER"; else cp "$LUMEL" "$COMPILER"; fi
fi
chmod +x "$COMPILER"
ICNS="build/macos/AppIcon.icns"
iconutil -c icns packaging/macos/icon.iconset -o "$ICNS"

# ---------- Portable app bundle (zip) ----------
APP="build/macos/LUMEL Learn.app"
rm -rf "$APP"
mkdir -p "$APP/Contents/MacOS/audio" "$APP/Contents/Resources"
cp "$HOST_SRC" "$APP/Contents/MacOS/LumelLearn"
cp "$ENGINE" "$APP/Contents/MacOS/LumelLearnEngine"
cp assets/audio/*.wav "$APP/Contents/MacOS/audio/"
cp "$ICNS" "$APP/Contents/Resources/AppIcon.icns"
cp packaging/macos/Info.plist "$APP/Contents/Info.plist"
cp LICENSE NOTICE.txt TERMS_OF_SERVICE.md README.md RELEASE_NOTES.md "$APP/Contents/Resources/"
chmod +x "$APP/Contents/MacOS/LumelLearn" "$APP/Contents/MacOS/LumelLearnEngine"
codesign --force --deep --sign - "$APP" >/dev/null 2>&1 || true
rm -f "dist/LumelLearn-${VER}-macOS-${ARCH_LABEL}.zip"
ditto -c -k --keepParent "$APP" "dist/LumelLearn-${VER}-macOS-${ARCH_LABEL}.zip"

# ---------- Combined setup app ----------
SAPP="build/macos/LUMEL Learn Setup.app"
rm -rf "$SAPP"
PAYLOAD="$SAPP/Contents/Resources/payload"
mkdir -p "$SAPP/Contents/MacOS" "$PAYLOAD/app/audio" "$PAYLOAD/docs" "$PAYLOAD/bin" "$PAYLOAD/editors"
cp "$HOST_SRC" "$SAPP/Contents/MacOS/LUMEL Learn Setup"
cp "$ENGINE" "$SAPP/Contents/MacOS/LumelLearnEngine"
cp "$HOST_SRC" "$PAYLOAD/app/LumelLearn"
cp "$ENGINE" "$PAYLOAD/app/LumelLearnEngine"
cp assets/audio/*.wav "$PAYLOAD/app/audio/"
cp packaging/macos/Info.plist "$PAYLOAD/app/Info.plist"
cp "$ICNS" "$PAYLOAD/app/AppIcon.icns"
cp LICENSE NOTICE.txt TERMS_OF_SERVICE.md README.md RELEASE_NOTES.md "$PAYLOAD/docs/"
cp "$COMPILER" "$PAYLOAD/bin/lumel"
cp "$VSIX" "$PAYLOAD/editors/lumel-1.3.0.vsix"
cp "$ICNS" "$SAPP/Contents/Resources/AppIcon.icns"
cp packaging/macos/Info.plist.setup "$SAPP/Contents/Info.plist"
chmod +x "$SAPP/Contents/MacOS/LUMEL Learn Setup" "$SAPP/Contents/MacOS/LumelLearnEngine" "$PAYLOAD/app/LumelLearn" "$PAYLOAD/app/LumelLearnEngine" "$PAYLOAD/bin/lumel"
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
blocks it, right-click LUMEL Learn Setup.app and choose Open.

1. Open LUMEL Learn Setup.app from this disk image.
2. Read and accept the Terms of Service.
3. Pick options: PATH for lumel, shortcuts, and the editor extension.
4. Click Install. Setup copies LUMEL Learn.app to ~/Applications, the
   compiler to ~/.lumel/bin, and installs the VS Code / RS Code extension
   if an editor is found.

The app works fully offline. Progress stays on this Mac.
The portable app is also in the .zip file: open LUMEL Learn.app directly.
EOF
cp "build/macos/OPEN-SETUP.txt" "$DMG/Read Me First.txt"
rm -f "dist/LumelLearn-${VER}-macOS-${ARCH_LABEL}.dmg"
created=0
for attempt in 1 2 3 4 5; do
  if hdiutil create -volname "LUMEL Learn Setup ${ARCH_LABEL}" -srcfolder "$DMG" -ov -format UDZO "dist/LumelLearn-${VER}-macOS-${ARCH_LABEL}.dmg"; then
    created=1
    break
  fi
  echo "hdiutil create failed (attempt $attempt). Cleaning up and retrying..."
  for mp in /Volumes/LUMEL*; do
    if [ -d "$mp" ]; then hdiutil detach "$mp" -force >/dev/null 2>&1 || true; fi
  done
  rm -f "dist/LumelLearn-${VER}-macOS-${ARCH_LABEL}.dmg"
  sleep 5
done
if [ "$created" != "1" ]; then
  echo "hdiutil create failed after retries" >&2
  exit 1
fi
ls -lh dist
