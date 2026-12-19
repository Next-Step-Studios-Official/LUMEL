#!/bin/sh
# Build Linux release files for LUMEL Learn 1.1.0 + Lumel 1.4.0 on x64 Linux.
# Outputs only two files in dist/:
#   LUMEL-Learn-1.1.0-linux-x64.AppImage   (combined setup wizard)
#   LUMEL-Learn-1.1.0-linux-x64-deb.zip    (lumel-learn_1.1.0_amd64.deb + INSTALL.txt)
# Everything installs into one folder: ~/.local/share/LUMEL (setup) or /usr/lib/LUMEL (deb).
set -eu
ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
cd "$ROOT"
LUMEL_ROOT="${LUMEL_ROOT:-$(CDPATH= cd -- "$ROOT/.." && pwd)}"
LUMEL="${LUMEL_BIN:-$LUMEL_ROOT/bin/lumel}"
VER="${VERSION:-1.1.0}"
LVER="1.4.0"
HOST_SRC="${HOST_BIN:-$ROOT/build/linux/LumelLearn-host}"
ENGINE="$ROOT/build/linux/LumelLearnEngine"
HOST="$ROOT/build/linux/LumelLearn"
COMPILER="${LUMEL_COMPILER_BIN:-$ROOT/build/linux/lumel}"
VSIX="${VSIX_PATH:-$LUMEL_ROOT/editors/vscode/lumel-$LVER.vsix}"
rm -rf dist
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
if [ ! -f "$VSIX" ]; then echo "Missing VSIX: $VSIX" >&2; exit 1; fi

stage_docs() {
  D="$1"
  mkdir -p "$D"
  cp README.md LICENSE NOTICE.txt TERMS_OF_SERVICE.md RELEASE_NOTES.md INSTALL.txt "$D/"
  cp INSTALL.txt "$D/UNSIGNED.txt"
}

# ---------- Debian package (portable/install option, shipped in a zip) ----------
DB="build/linux/deb"
rm -rf "$DB"
mkdir -p "$DB/DEBIAN" "$DB/usr/lib/LUMEL/audio" "$DB/usr/lib/LUMEL/runtime" \
  "$DB/usr/lib/LUMEL/bin" "$DB/usr/lib/LUMEL/editors" "$DB/usr/lib/LUMEL/examples" \
  "$DB/usr/lib/LUMEL/docs" "$DB/usr/bin" "$DB/usr/share/applications" \
  "$DB/usr/share/icons/hicolor/256x256/apps" "$DB/usr/share/doc/lumel-learn" \
  "$DB/usr/share/mime/packages"
cp "$HOST" "$DB/usr/lib/LUMEL/LumelLearn"
cp "$ENGINE" "$DB/usr/lib/LUMEL/runtime/LumelLearnEngine"
cp assets/audio/*.mp3 "$DB/usr/lib/LUMEL/audio/"
cp "$COMPILER" "$DB/usr/lib/LUMEL/bin/lumel"
cp "$VSIX" "$DB/usr/lib/LUMEL/editors/lumel-$LVER.vsix"
cp "$LUMEL_ROOT"/examples/*.lml "$DB/usr/lib/LUMEL/examples/"
chmod +x "$DB/usr/lib/LUMEL/LumelLearn" "$DB/usr/lib/LUMEL/runtime/LumelLearnEngine" "$DB/usr/lib/LUMEL/bin/lumel"
ln -s /usr/lib/LUMEL/LumelLearn "$DB/usr/bin/lumel-learn"
ln -s /usr/lib/LUMEL/bin/lumel "$DB/usr/bin/lumel"
cp packaging/linux/lumel-learn.desktop "$DB/usr/share/applications/lumel-learn.desktop"
cp assets/icon-256.png "$DB/usr/share/icons/hicolor/256x256/apps/lumel-learn.png"
stage_docs "$DB/usr/lib/LUMEL/docs"
stage_docs "$DB/usr/share/doc/lumel-learn"
cat > "$DB/usr/share/mime/packages/lumel.xml" <<'EOF'
<?xml version="1.0" encoding="UTF-8"?>
<mime-info xmlns="http://www.freedesktop.org/standards/shared-mime-info">
  <mime-type type="text/x-lumel">
    <comment>Lumel source file</comment>
    <glob pattern="*.lml"/>
  </mime-type>
</mime-info>
EOF
cat > "$DB/DEBIAN/control" <<EOF
Package: lumel-learn
Version: ${VER}
Section: education
Priority: optional
Architecture: amd64
Maintainer: Next Step Studios <next-step-studios-official@users.noreply.github.com>
Depends: libgtk-3-0, libwebkit2gtk-4.1-0
Description: Calm offline course for the Lumel language.
 LUMEL Learn has 240 short lessons in 24 units, practice and quizzes,
 24 mini projects, Music Studio, Word Lab, slide lessons, offline MP3
 narration, and a certificate. Everything is in one folder: /usr/lib/LUMEL.
 It runs in a real desktop window, works offline, and saves progress on
 this computer. The package also includes the Lumel 1.4.0 compiler and
 the editor extension.
EOF
cat > "$DB/DEBIAN/postinst" <<'EOF'
#!/bin/sh
if command -v update-mime-database >/dev/null 2>&1; then update-mime-database /usr/share/mime >/dev/null 2>&1 || true; fi
if command -v update-desktop-database >/dev/null 2>&1; then update-desktop-database -q /usr/share/applications >/dev/null 2>&1 || true; fi
exit 0
EOF
cat > "$DB/DEBIAN/postrm" <<'EOF'
#!/bin/sh
if command -v update-mime-database >/dev/null 2>&1; then update-mime-database /usr/share/mime >/dev/null 2>&1 || true; fi
if command -v update-desktop-database >/dev/null 2>&1; then update-desktop-database -q /usr/share/applications >/dev/null 2>&1 || true; fi
exit 0
EOF
chmod 0755 "$DB/DEBIAN/postinst" "$DB/DEBIAN/postrm"
DEB="build/linux/lumel-learn_${VER}_amd64.deb"
dpkg-deb --build --root-owner-group "$DB" "$DEB"
python3 - "$ROOT/dist/LUMEL-Learn-${VER}-linux-x64-deb.zip" "$DEB" "$ROOT/INSTALL.txt" <<'PY'
import sys, zipfile
with zipfile.ZipFile(sys.argv[1], "w", zipfile.ZIP_DEFLATED) as z:
    z.write(sys.argv[2], sys.argv[2].split("/")[-1])
    z.write(sys.argv[3], "INSTALL.txt")
PY

# ---------- Combined setup AppImage ----------
APPDIR="build/linux/AppDir"
rm -rf "$APPDIR"
mkdir -p "$APPDIR/usr/bin/runtime" "$APPDIR/usr/share/lumel-setup/app/audio" \
  "$APPDIR/usr/share/lumel-setup/app/runtime" "$APPDIR/usr/share/lumel-setup/docs" \
  "$APPDIR/usr/share/lumel-setup/icon" "$APPDIR/usr/share/lumel-setup/desktop" \
  "$APPDIR/usr/share/lumel-setup/bin" "$APPDIR/usr/share/lumel-setup/editors" \
  "$APPDIR/usr/share/lumel-setup/examples"
cp "$HOST" "$APPDIR/usr/bin/LumelLearn"
cp "$ENGINE" "$APPDIR/usr/bin/runtime/LumelLearnEngine"
chmod +x "$APPDIR/usr/bin/LumelLearn" "$APPDIR/usr/bin/runtime/LumelLearnEngine"
cp "$HOST" "$APPDIR/usr/share/lumel-setup/app/LumelLearn"
cp "$ENGINE" "$APPDIR/usr/share/lumel-setup/app/runtime/LumelLearnEngine"
chmod +x "$APPDIR/usr/share/lumel-setup/app/LumelLearn" "$APPDIR/usr/share/lumel-setup/app/runtime/LumelLearnEngine"
cp assets/audio/*.mp3 "$APPDIR/usr/share/lumel-setup/app/audio/"
stage_docs "$APPDIR/usr/share/lumel-setup/docs"
cp "$LUMEL_ROOT"/examples/*.lml "$APPDIR/usr/share/lumel-setup/examples/"
cp assets/icon-256.png "$APPDIR/usr/share/lumel-setup/icon/lumel-learn.png"
cp packaging/linux/lumel-learn.desktop "$APPDIR/usr/share/lumel-setup/desktop/lumel-learn.desktop"
cp "$COMPILER" "$APPDIR/usr/share/lumel-setup/bin/lumel"
cp "$VSIX" "$APPDIR/usr/share/lumel-setup/editors/lumel-$LVER.vsix"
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
OUT_APPIMAGE="dist/LUMEL-Learn-${VER}-linux-x64.AppImage"
if [ "${SKIP_APPIMAGE:-0}" != "1" ]; then
  TOOL="build/linux/appimagetool-x86_64.AppImage"
  if [ ! -x "$TOOL" ]; then
    curl -fsSL -o "$TOOL" "https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage" || true
    chmod +x "$TOOL" 2>/dev/null || true
  fi
  if [ -x "$TOOL" ]; then
    if ! ARCH=x86_64 APPIMAGE_EXTRACT_AND_RUN=1 "$TOOL" "$APPDIR" "$OUT_APPIMAGE"; then
      echo "AppImage build failed." >&2
      exit 1
    fi
  else
    echo "Could not download appimagetool." >&2
    exit 1
  fi
fi
ls -lh dist
