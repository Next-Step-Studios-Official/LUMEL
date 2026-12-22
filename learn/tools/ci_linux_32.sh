#!/bin/sh
# CI helper: build and test Lumel 2.0.0 + LUMEL Learn for Linux x86 or arm32.
# Run as root inside a Debian trixie Docker container on an x64 host with QEMU.
# Set ARCH_LABEL=x86 or ARCH_LABEL=arm32.
set -eu
ARCH_LABEL="${ARCH_LABEL:?set ARCH_LABEL to x86 or arm32}"
case "$ARCH_LABEL" in
  x86|arm32) ;;
  *) echo "ARCH_LABEL must be x86 or arm32 for this container job." >&2; exit 2 ;;
esac
cd "$(dirname "$0")/../.."
export DEBIAN_FRONTEND=noninteractive
apt-get update
apt-get install -y --no-install-recommends \
  build-essential ca-certificates curl python3 desktop-file-utils \
  shared-mime-info squashfs-tools pkg-config libgtk-3-dev \
  libwebkit2gtk-4.1-dev xvfb file tar
sh tools/build_v2.sh
./build/v2/lumel2 version | grep -q '2\.0\.0'
./build/v2/lumel2 verify > build/v2/verify.log
tail -n 2 build/v2/verify.log
python3 tools/test_v2.py
LUMEL_BIN="$PWD/build/v2/lumel2" python3 learn/tools/check_content.py
cd learn
LUMEL_ROOT="$(cd .. && pwd)" LUMEL_BIN="$(cd .. && pwd)/build/v2/lumel2" ARCH_LABEL="$ARCH_LABEL" sh tools/build_linux.sh
SKIP_HOST_RUN=1 sh tools/test_linux_package.sh "$ARCH_LABEL"
cd ..
if [ -n "${HOST_UID:-}" ] && [ -n "${HOST_GID:-}" ]; then
  chown -R "$HOST_UID:$HOST_GID" .
fi
