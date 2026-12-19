#!/bin/sh
# Build Linux release files for LUMEL Learn on an x64 Linux machine.
# Outputs: tar.gz (portable app + compiler + VSIX), .deb, and the combined
# setup AppImage that installs the app, narration, compiler, and extension.
set -eu
ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
cd "$ROOT"
LUMEL_ROOT="${LUMEL_ROOT:-$(CDPATH= cd -- "$ROOT/.." && pwd)}"
LUMEL="${LUMEL_BIN:-$LUMEL_ROOT/bin/lumel}"
VER="${VERSION:-1.0.0}"
LVER="1.3.0"
HOST_SRC="${HOST_BIN:-$ROOT/build/linux/LumelLearn-host}"
HOST="$ROOT/dist/LumelLearn"
ENGINE="$ROOT/dist/LumelLearnEngine"
COMPILER="${LUMEL_COMPILER_BIN:-$ROOT/dist/lumel}"
VSIX="${VSIX_PATH:-$LUMEL_ROOT/editors/vscode/lumel-1.3.0.vsix}"
mkdir -p dist build/linux
if [ ! -x "$HOST_SRC" ]; then
  sh "$LUMEL_ROOT/runtime/host/build_unix.sh" "$HOST_SRC"
fi
"$LUMEL" build src/main.lml -o "$ENGINE"
chmod +x "$ENGINE" "$HOST_SRC"
strip "$ENGINE" 2>/dev/null || true
cp "$HOST_SRC" "$HOST"
chmod +x "$HOST"
if [ ! -f "$COMPILER" ]; then
  if [ -f "$LUMEL_ROOT/bin/lumel" ]; then cp "$LUMEL_ROOT/bin/lumel" "$COMPILER"; else cp "$LUMEL" "$COMPILER"; fi
fi
chmod +x "$COMPILER"
strip "$COMPILER" 2>/dev/null || true

stage_docs() {
  D="$1"
  mkdir -p "$D"
  cp README.md LICENSE NOTICE.txt TERMS_OF_SERVICE.md RELEASE_NOTES.md "$D/"
}

# ---------- Portable tar.gz ----------
STAGE="build/linux/LumelLearn-Linux-x64"
rm -rf "$STAGE"
mkdir -p "$STAGE/audio" "$STAGE/bin" "$STAGE/editors" "$STAGE/docs"
cp "$HOST" "$STAGE/LumelLearn"
cp "$ENGINE" "$STAGE/LumelLearnEngine"
cp assets/audio/*.wav "$STAGE/audio/"
cp "$COMPILER" "$STAGE/bin/lumel"
cp "$VSIX" "$STAGE/editors/lumel-1.3.0.vsix"
stage_docs "$STAGE/docs"
cp packaging/linux/lumel-learn.desktop "$STAGE/lumel-learn.desktop"
cp assets/icon-256.png "$STAGE/lumel-learn.png"
cat > "$STAGE/README-LINUX.txt" <<EOF
LUMEL Learn for Linux x64
=========================
This build is not signed. Your system may ask you to trust it.

Run the app from this folder:
  chmod +x LumelLearn LumelLearnEngine bin/lumel
  ./LumelLearn

The app opens a real desktop window with your system WebKitGTK web view.
It works offline. Progress is saved in ~/.local/share/LumelLearn.
Narration audio is in the audio folder next to the app.

The Lumel compiler is in bin/lumel.
The editor extension is in editors/lumel-1.3.0.vsix.

For the guided setup, use the AppImage:
  chmod +x LumelLearn-${VER}-linux-x64.AppImage
  ./LumelLearn-${VER}-linux-x64.AppImage
It walks you through the terms, folder, shortcuts, compiler, and extension.

For the .deb package:
  sudo apt install ./lumel-learn_${VER}_amd64.deb
Then start LUMEL Learn from your app menu, and run lumel in a terminal.
EOF
tar -C build/linux -czf "dist/LumelLearn-${VER}-linux-x64.tar.gz" LumelLearn-Linux-x64

# ---------- Debian package ----------
DB="build/linux/deb"
rm -rf "$DB"
mkdir -p "$DB/DEBIAN" "$DB/usr/lib/lumel-learn/audio" "$DB/usr/bin" \
  "$DB/usr/share/applications" "$DB/usr/share/icons/hicolor/256x256/apps" \
  "$DB/usr/share/doc/lumel-learn" "$DB/usr/share/lumel-learn"
cp "$HOST" "$DB/usr/lib/lumel-learn/LumelLearn"
cp "$ENGINE" "$DB/usr/lib/lumel-learn/LumelLearnEngine"
cp assets/audio/*.wav "$DB/usr/lib/lumel-learn/audio/"
chmod +x "$DB/usr/lib/lumel-learn/LumelLearn" "$DB/usr/lib/lumel-learn/LumelLearnEngine"
ln -s /usr/lib/lumel-learn/LumelLearn "$DB/usr/bin/lumel-learn"
cp "$COMPILER" "$DB/usr/bin/lumel"
chmod +x "$DB/usr/bin/lumel"
cp "$VSIX" "$DB/usr/share/lumel-learn/lumel-1.3.0.vsix"
cp packaging/linux/lumel-learn.desktop "$DB/usr/share/applications/lumel-learn.desktop"
cp assets/icon-256.png "$DB/usr/share/icons/hicolor/256x256/apps/lumel-learn.png"
stage_docs "$DB/usr/share/doc/lumel-learn"
cat > "$DB/DEBIAN/control" <<EOF
Package: lumel-learn
Version: ${VER}
Section: education
Priority: optional
Architecture: amd64
Maintainer: Next Step Studios <next-step-studios-official@users.noreply.github.com>
Depends: libgtk-3-0, libwebkit2gtk-4.1-0
Description: Calm offline course for the Lumel language.
 LUMEL Learn has 60 short lessons, quizzes, 12 mini projects, Music Studio,
 Word Lab, animated slide lessons, offline narration, and a certificate.
 It runs in a real desktop window, works offline, and saves progress on
 this computer. The package also includes the Lumel compiler and editor
 extension.
EOF
dpkg-deb --build --root-owner-group "$DB" "dist/lumel-learn_${VER}_amd64.deb"

# ---------- Combined setup AppImage ----------
APPDIR="build/linux/AppDir"
rm -rf "$APPDIR"
mkdir -p "$APPDIR/usr/bin" "$APPDIR/usr/share/lumel-setup/app/audio" \
  "$APPDIR/usr/share/lumel-setup/docs" "$APPDIR/usr/share/lumel-setup/icon" \
  "$APPDIR/usr/share/lumel-setup/desktop" "$APPDIR/usr/share/lumel-setup/bin" \
  "$APPDIR/usr/share/lumel-setup/editors"
cp "$HOST" "$APPDIR/usr/bin/LumelLearn"
cp "$ENGINE" "$APPDIR/usr/bin/LumelLearnEngine"
chmod +x "$APPDIR/usr/bin/LumelLearn" "$APPDIR/usr/bin/LumelLearnEngine"
cp "$HOST" "$APPDIR/usr/share/lumel-setup/app/LumelLearn"
cp "$ENGINE" "$APPDIR/usr/share/lumel-setup/app/LumelLearnEngine"
cp assets/audio/*.wav "$APPDIR/usr/share/lumel-setup/app/audio/"
stage_docs "$APPDIR/usr/share/lumel-setup/docs"
cp assets/icon-256.png "$APPDIR/usr/share/lumel-setup/icon/lumel-learn.png"
cp packaging/linux/lumel-learn.desktop "$APPDIR/usr/share/lumel-setup/desktop/lumel-learn.desktop"
cp "$COMPILER" "$APPDIR/usr/share/lumel-setup/bin/lumel"
cp "$VSIX" "$APPDIR/usr/share/lumel-setup/editors/lumel-1.3.0.vsix"
cp assets/icon-256.png "$APPDIR/lumel-learn.png"
cat > "$APPDIR/lumel-learn.desktop" <<'EOF'
[Desktop Entry]
Type=Application
Name=LUMEL Learn Setup
Comment=Install LUMEL Learn, the Lumel compiler, and the editor extension
Exec=LumelLearn --setup
Icon=lumel-learn
Terminal=false
Categories=Education;
EOF
cat > "$APPDIR/AppRun" <<'EOF'
#!/bin/sh
HERE="$(dirname "$(readlink -f "$0")")"
exec "$HERE/usr/bin/LumelLearn" --setup "$@"
EOF
chmod +x "$APPDIR/AppRun"
if [ "${SKIP_APPIMAGE:-0}" != "1" ]; then
  TOOL="build/linux/appimagetool-x86_64.AppImage"
  if [ ! -x "$TOOL" ]; then
    curl -fsSL -o "$TOOL" "https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage" || true
    chmod +x "$TOOL" 2>/dev/null || true
  fi
  if [ -x "$TOOL" ]; then
    if ! ARCH=x86_64 APPIMAGE_EXTRACT_AND_RUN=1 "$TOOL" "$APPDIR" "dist/LumelLearn-${VER}-linux-x64.AppImage"; then
      echo "WARNING: AppImage build failed. deb and tar.gz are still built."
      rm -f "dist/LumelLearn-${VER}-linux-x64.AppImage"
    fi
  else
    echo "WARNING: could not download appimagetool. Skipping AppImage."
  fi
fi
ls -lh dist
