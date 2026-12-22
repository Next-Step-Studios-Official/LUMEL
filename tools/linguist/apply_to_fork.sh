#!/bin/sh
# Optional helper to apply the Lumel Linguist kit to a local Linguist clone.
# Usage: sh tools/linguist/apply_to_fork.sh <path-to-linguist-fork> <grammar-repo-url>
# This edits files only. It does not commit, push, or open a pull request.
# It needs Ruby, Bundler, Docker, and the published grammar repository.
set -eu
HERE="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
if command -v python3 >/dev/null 2>&1; then
  PY=python3
else
  PY=python
fi
exec "$PY" "$HERE/apply_to_fork.py" "$@"
