#!/bin/sh
# Build Linux release files for LUMEL Learn 2.0.0 + Lumel 2.0.0 for one chip.
# Set ARCH_LABEL to x86, x64, arm32, or arm64 (default: detect this machine).
# Writes two 2.0.0 files to dist/ and keeps other files there (such as old 1.1.0 downloads):
#   LUMEL-Learn-2.0.0-linux-<arch>.AppImage       (combined setup wizard)
#   LUMEL-Learn-2.0.0-linux-<arch>-portable.tar.gz (one folder named LUMEL)
# Everything installs into one folder: ~/.local/share/LUMEL.
set -eu
ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
cd "$ROOT"
LUMEL_ROOT="${LUMEL_ROOT:-$(CDPATH= cd -- "$ROOT/.." && pwd)}"
if [ -z "${ARCH_LABEL:-}" ]; then
  case "$(uname -m)" in
    x86_64|amd64) ARCH_LABEL=x64 ;;
    i386|i486|i586|i686) ARCH_LABEL=x86 ;;
    aarch64|arm64) ARCH_LABEL=arm64 ;;
    armv7*|armv6*|armhf) ARCH_LABEL=arm32 ;;
    *) echo "Cannot guess ARCH_LABEL for $(uname -m). Set ARCH_LABEL=x86, x64, arm32, or arm64." >&2; exit 2 ;;
  esac
fi
case "$ARCH_LABEL" in
  x64) APPIMAGE_TOOL_ARCH=x86_64; APPIMAGE_TARGET_ARCH=x86_64 ;;
  x86) APPIMAGE_TOOL_ARCH=i686; APPIMAGE_TARGET_ARCH=i686 ;;
  arm32) APPIMAGE_TOOL_ARCH=armhf; APPIMAGE_TARGET_ARCH=armhf ;;
  arm64) APPIMAGE_TOOL_ARCH=aarch64; APPIMAGE_TARGET_ARCH=aarch64 ;;
  *) echo "ARCH_LABEL must be x86, x64, arm32, or arm64." >&2; exit 2 ;;
esac
LUMEL="${LUMEL_BIN:-}"
if [ -z "$LUMEL" ]; then
  for cand in "$LUMEL_ROOT/build/v2/lumel2-$ARCH_LABEL" "$LUMEL_ROOT/build/v2/lumel2" "$LUMEL_ROOT/bin/lumel2"; do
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
HOST_SRC="${HOST_BIN:-$ROOT/build/linux/LumelLearn-host-$ARCH_LABEL}"
ENGINE="$ROOT/build/linux/LumelLearnEngine"
HOST="$ROOT/build/linux/LumelLearn"
COMPILER="${LUMEL_COMPILER_BIN:-$ROOT/build/linux/lumel-$ARCH_LABEL}"
VSIX="${VSIX_PATH:-$LUMEL_ROOT/editors/vscode/lumel-$LVER.vsix}"
for f in README.md LICENSE NOTICE.txt TERMS_OF_SERVICE.md RELEASE_NOTES.md INSTALL.txt; do
  if [ ! -f "$LUMEL_ROOT/$f" ]; then echo "Shared doc missing: $LUMEL_ROOT/$f" >&2; exit 1; fi
done
for f in assets/audio/u1l1.mp3 assets/icon-256.png; do
  if [ ! -f "$LUMEL_ROOT/$f" ]; then echo "Shared asset missing: $LUMEL_ROOT/$f" >&2; exit 1; fi
done
mkdir -p dist build/linux
rm -f "dist/LUMEL-Learn-${VER}-linux-${ARCH_LABEL}.AppImage" "dist/LUMEL-Learn-${VER}-linux-${ARCH_LABEL}-portable.tar.gz"
if [ ! -x "$HOST_SRC" ]; then
  sh "$LUMEL_ROOT/runtime/host/build_unix.sh" "$HOST_SRC"
fi
# The Learn engine is a protocol engine launched by LumelLearn. Do not pass
# --gui: in Lumel 2.0.0 that builds a self-hosted desktop window app.
"$LUMEL" build src/main.lml -o "$ENGINE"
chmod +x "$ENGINE" "$HOST_SRC"
strip "$ENGINE" 2>/dev/null || true
cp "$HOST_SRC" "$HOST"
chmod +x "$HOST"
if [ ! -f "$COMPILER" ]; then
  cp "$LUMEL" "$COMPILER"
fi
chmod +x "$COMPILER"
strip "$COMPILER" 2>/dev/null || true
if [ ! -f "$VSIX" ]; then echo "Missing VSIX: $VSIX" >&2; exit 1; fi

stage_docs() {
  D="$1"
  mkdir -p "$D"
  for f in README.md LICENSE NOTICE.txt TERMS_OF_SERVICE.md RELEASE_NOTES.md INSTALL.txt; do
    cp "$LUMEL_ROOT/$f" "$D/$f"
  done
  cp "$LUMEL_ROOT/INSTALL.txt" "$D/UNSIGNED.txt"
}

# ---------- Portable folder (one folder named LUMEL) in a .tar.gz ----------
PORTBASE="build/linux/portable-$ARCH_LABEL"
PORT="$PORTBASE/LUMEL"
rm -rf "$PORTBASE"
mkdir -p "$PORT/runtime" "$PORT/audio" "$PORT/bin" "$PORT/editors" "$PORT/examples" "$PORT/docs"
cp "$HOST" "$PORT/LumelLearn"
cp "$ENGINE" "$PORT/runtime/LumelLearnEngine"
cp "$LUMEL_ROOT"/assets/audio/*.mp3 "$PORT/audio/"
cp "$COMPILER" "$PORT/bin/lumel"
cp "$VSIX" "$PORT/editors/lumel-$LVER.vsix"
cp "$LUMEL_ROOT"/examples/*.lml "$PORT/examples/"
stage_docs "$PORT/docs"
cp "$LUMEL_ROOT/INSTALL.txt" "$PORT/INSTALL.txt"
chmod +x "$PORT/LumelLearn" "$PORT/runtime/LumelLearnEngine" "$PORT/bin/lumel"
cat > "$PORT/README-PORTABLE.txt" <<EOF
LUMEL Learn ${VER} for Linux ${ARCH_LABEL} (portable)
====================================================
This build is not signed with a paid certificate. Only run files that you trust.

This folder is named LUMEL. Start the app with ./LumelLearn. Do not start the
engine in the runtime folder directly; it has no window. This is the Linux
${ARCH_LABEL} build. It needs WebKitGTK (libwebkit2gtk-4.1-0 on Debian/Ubuntu,
or webkit2gtk-4.1 on Fedora). It works offline and saves progress in
~/.local/share/LumelLearn.

Narration audio (MP3) is in the audio folder.
The Lumel ${LVER} compiler is in bin/lumel.
The VS Code / RS Code extension is in editors/lumel-${LVER}.vsix.
Examples are in the examples folder.

Read INSTALL.txt for unsigned build steps for every chip and system.
For guided setup, use the AppImage file from the release page.
EOF
OUT_PORTABLE="dist/LUMEL-Learn-${VER}-linux-${ARCH_LABEL}-portable.tar.gz"
tar -C "$PORTBASE" -czf "$OUT_PORTABLE" LUMEL

# ---------- Combined setup AppImage ----------
APPDIR="build/linux/AppDir-$ARCH_LABEL"
rm -rf "$APPDIR"
mkdir -p "$APPDIR/usr/bin/runtime" "$APPDIR/usr/share/lumel-setup/app/audio" \
  "$APPDIR/usr/share/lumel-setup/app/runtime"   "$APPDIR/usr/share/lumel-setup/docs" \
  "$APPDIR/usr/share/lumel-setup/icon" \
  "$APPDIR/usr/share/lumel-setup/bin" "$APPDIR/usr/share/lumel-setup/editors" \
  "$APPDIR/usr/share/lumel-setup/examples"
cp "$HOST" "$APPDIR/usr/bin/LumelLearn"
cp "$ENGINE" "$APPDIR/usr/bin/runtime/LumelLearnEngine"
chmod +x "$APPDIR/usr/bin/LumelLearn" "$APPDIR/usr/bin/runtime/LumelLearnEngine"
cp "$HOST" "$APPDIR/usr/share/lumel-setup/app/LumelLearn"
cp "$ENGINE" "$APPDIR/usr/share/lumel-setup/app/runtime/LumelLearnEngine"
chmod +x "$APPDIR/usr/share/lumel-setup/app/LumelLearn" "$APPDIR/usr/share/lumel-setup/app/runtime/LumelLearnEngine"
cp "$LUMEL_ROOT"/assets/audio/*.mp3 "$APPDIR/usr/share/lumel-setup/app/audio/"
stage_docs "$APPDIR/usr/share/lumel-setup/docs"
cp "$LUMEL_ROOT"/examples/*.lml "$APPDIR/usr/share/lumel-setup/examples/"
cp "$LUMEL_ROOT/assets/icon-256.png" "$APPDIR/usr/share/lumel-setup/icon/lumel-learn.png"
cp "$COMPILER" "$APPDIR/usr/share/lumel-setup/bin/lumel"
cp "$VSIX" "$APPDIR/usr/share/lumel-setup/editors/lumel-$LVER.vsix"
cp "$LUMEL_ROOT/assets/icon-256.png" "$APPDIR/lumel-learn.png"
cat > "$APPDIR/lumel-learn.desktop" <<'EOF'
[Desktop Entry]
Type=Application
Name=LUMEL Learn Setup
Comment=Install LUMEL Learn, the Lumel compiler, and the editor extension
Exec=LumelLearn --setup
Icon=lumel-learn
Terminal=false
Categories=Education;Development;
StartupNotify=true
StartupWMClass=LumelLearn
EOF
cat > "$APPDIR/AppRun" <<'EOF'
#!/bin/sh
HERE="$(dirname "$(readlink -f "$0")")"
exec "$HERE/usr/bin/LumelLearn" --setup "$@"
EOF
chmod +x "$APPDIR/AppRun"
OUT_APPIMAGE="dist/LUMEL-Learn-${VER}-linux-${ARCH_LABEL}.AppImage"
if [ "${SKIP_APPIMAGE:-0}" != "1" ]; then
  TOOL="build/linux/appimagetool-$APPIMAGE_TOOL_ARCH.AppImage"
  if [ ! -s "$TOOL" ]; then
    rm -f "$TOOL.part"
    URL="https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-$APPIMAGE_TOOL_ARCH.AppImage"
    if ! curl -fsSL --retry 3 --retry-delay 2 -o "$TOOL.part" "$URL" || [ ! -s "$TOOL.part" ]; then
      rm -f "$TOOL.part"
      echo "Could not download appimagetool for $APPIMAGE_TOOL_ARCH." >&2
      exit 1
    fi
    mv "$TOOL.part" "$TOOL"
    chmod +x "$TOOL"
    if [ "$APPIMAGE_TOOL_ARCH" = "armhf" ]; then
      # The armhf AppImage runtime puts its type marker ("AI\002") in the ELF
      # header padding. binfmt_misc does not match that magic, so QEMU cannot
      # start the tool in an arm/v7 container on an x64 host. Clear the marker
      # in this build copy only; appimagetool does not need it.
      printf '\000\000\000' | dd of="$TOOL" bs=1 seek=8 conv=notrunc 2>/dev/null
    fi
  fi
  if ! ARCH="$APPIMAGE_TARGET_ARCH" APPIMAGE_EXTRACT_AND_RUN=1 "$TOOL" "$APPDIR" "$OUT_APPIMAGE"; then
    echo "AppImage build failed." >&2
    exit 1
  fi
fi
rm -rf "$ROOT/build"
ls -lh dist
