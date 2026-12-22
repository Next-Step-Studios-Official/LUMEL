#!/usr/bin/env python3
"""Write SHA256SUMS-2.0.0.txt for the Lumel 2.0.0 release files.

The 18 release files are fixed: one setup and one portable package for each
of the 9 targets. Old files in learn/dist (1.1.0 downloads, README.txt, and
SHA256SUMS.txt) are never included and are never changed.

Usage:
  python3 tools/make_checksums.py                  write hashes for files built so far
  python3 tools/make_checksums.py --require-all    fail if any of the 18 files is missing
"""
import argparse
import hashlib
import sys
from pathlib import Path

VERSION = "2.0.0"
CHECKSUM_NAME = "SHA256SUMS-%s.txt" % VERSION

EXPECTED = [
    "LUMEL-Learn-2.0.0-windows-x86-Setup.exe",
    "LUMEL-Learn-2.0.0-windows-x86-portable.zip",
    "LUMEL-Learn-2.0.0-windows-x64-Setup.exe",
    "LUMEL-Learn-2.0.0-windows-x64-portable.zip",
    "LUMEL-Learn-2.0.0-windows-arm64-Setup.exe",
    "LUMEL-Learn-2.0.0-windows-arm64-portable.zip",
    "LUMEL-Learn-2.0.0-linux-x86.AppImage",
    "LUMEL-Learn-2.0.0-linux-x86-portable.tar.gz",
    "LUMEL-Learn-2.0.0-linux-x64.AppImage",
    "LUMEL-Learn-2.0.0-linux-x64-portable.tar.gz",
    "LUMEL-Learn-2.0.0-linux-arm32.AppImage",
    "LUMEL-Learn-2.0.0-linux-arm32-portable.tar.gz",
    "LUMEL-Learn-2.0.0-linux-arm64.AppImage",
    "LUMEL-Learn-2.0.0-linux-arm64-portable.tar.gz",
    "LUMEL-Learn-2.0.0-macOS-x64.dmg",
    "LUMEL-Learn-2.0.0-macOS-x64.zip",
    "LUMEL-Learn-2.0.0-macOS-arm64.dmg",
    "LUMEL-Learn-2.0.0-macOS-arm64.zip",
]


def sha256_file(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()


def main():
    root = Path(__file__).resolve().parent.parent
    ap = argparse.ArgumentParser()
    ap.add_argument("--dist", default=str(root / "learn" / "dist"))
    ap.add_argument("--require-all", action="store_true")
    args = ap.parse_args()
    dist = Path(args.dist).resolve()
    if not dist.is_dir():
        print("dist folder not found:", dist, file=sys.stderr)
        return 1
    if len(EXPECTED) != 18 or len(set(EXPECTED)) != 18:
        print("internal error: expected list must have 18 unique names", file=sys.stderr)
        return 1
    missing = [name for name in EXPECTED if not (dist / name).is_file()]
    if args.require_all and missing:
        print("missing release files (%d of 18):" % len(missing), file=sys.stderr)
        for name in missing:
            print("  " + name, file=sys.stderr)
        return 1
    present = [name for name in EXPECTED if (dist / name).is_file()]
    if not present:
        print("no Lumel 2.0.0 release files found in", dist, file=sys.stderr)
        return 1
    lines = []
    for name in present:
        lines.append("%s  %s" % (sha256_file(dist / name), name))
    out = dist / CHECKSUM_NAME
    out.write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")
    print("wrote %s with %d of 18 file(s)" % (out, len(present)))
    if missing:
        print("not built yet (partial checksum file):")
        for name in missing:
            print("  " + name)
    return 0


if __name__ == "__main__":
    sys.exit(main())
