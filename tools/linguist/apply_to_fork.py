#!/usr/bin/env python3
"""Apply the prepared Lumel Linguist assets to a local Linguist fork.

Usage:
    python tools/linguist/apply_to_fork.py <path-to-linguist-fork> <grammar-repo-url>

Environment switches for dry/edit-only work:
    SKIP_ADD_GRAMMAR=1  do not run script/add-grammar (grammar repo must be public for the real run)
    SKIP_UPDATE_IDS=1   do not run script/update-ids
    SKIP_TESTS=1        do not run bundle exec rake test

This helper edits files only. It does not commit, push, fork, or open a pull
request. It requires Ruby, Bundler, Docker, and the published grammar
repository for a complete run. Ruby and Docker were absent on the preparation
PC, so this helper has not been run against a real Linguist clone.
"""
from __future__ import annotations

import os
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def die(msg: str) -> None:
    print("error:", msg, file=sys.stderr)
    raise SystemExit(1)


def run(cmd: list[str], cwd: Path, env: dict | None = None) -> None:
    print("+", " ".join(cmd))
    proc = subprocess.run(cmd, cwd=str(cwd), env=env)
    if proc.returncode != 0:
        die(f"command failed ({proc.returncode}): {' '.join(cmd)}")


def insert_once(path: Path, marker: str, anchor: str, addition: str, label: str) -> None:
    text = path.read_text(encoding="utf-8")
    if marker in text:
        print(f"skip: {label} already present in {path}")
        return
    if anchor not in text:
        die(f"anchor for {label} not found in {path}: {anchor!r}")
    text = text.replace(anchor, addition + anchor, 1)
    path.write_text(text, encoding="utf-8", newline="\n")
    print(f"updated {path} ({label})")


def main() -> int:
    if len(sys.argv) != 3:
        print(__doc__.strip())
        return 2
    fork = Path(sys.argv[1]).resolve()
    grammar_url = sys.argv[2]
    if not (fork / "lib" / "linguist" / "languages.yml").is_file():
        die(f"not a Linguist clone: {fork}")
    if not grammar_url.startswith("https://"):
        die("grammar repo URL must be an https:// URL required by script/add-grammar")
    for tool in ("git", "ruby", "bundle", "docker"):
        if shutil.which(tool) is None:
            die(f"required command '{tool}' not found; use the dev container or install Ruby, Bundler, and Docker")
    if shutil.which("docker") and subprocess.run(["docker", "ps"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL).returncode != 0:
        die("Docker is installed but not running")

    languages = fork / "lib" / "linguist" / "languages.yml"
    ltext = languages.read_text(encoding="utf-8")
    if '\nLumel:\n' in ltext or '- ".lml"' in ltext:
        die("languages.yml already has Lumel or .lml; resolve that before applying this kit")
    entry = (ROOT / "docs" / "linguist" / "languages-entry.yml").read_text(encoding="utf-8").rstrip("\n") + "\n"
    insert_once(languages, "\nLumel:\n", "Lumerical Script:\n", entry, "Lumel language entry")

    heuristics = fork / "lib" / "linguist" / "heuristics.yml"
    htext = heuristics.read_text(encoding="utf-8")
    if "- extensions: ['.lml']" in htext:
        print(f"skip: .lml heuristic already present in {heuristics}")
    else:
        entry_h = (ROOT / "docs" / "linguist" / "heuristics-entry.yml").read_text(encoding="utf-8").rstrip("\n") + "\n"
        insert_once(heuristics, "- extensions: ['.lml']", "- extensions: ['.lp']\n", entry_h, ".lml heuristic")

    sample_src = ROOT / "docs" / "linguist" / "samples" / "Lumel"
    sample_dst = fork / "samples" / "Lumel"
    sample_dst.mkdir(parents=True, exist_ok=True)
    copied = 0
    for f in sorted(sample_src.glob("*.lml")):
        shutil.copyfile(f, sample_dst / f.name)
        copied += 1
    print(f"copied {copied} samples to {sample_dst}")

    test_path = fork / "test" / "test_heuristics.rb"
    if test_path.is_file():
        ttext = test_path.read_text(encoding="utf-8")
        if "def test_lml_by_heuristics" not in ttext:
            anchor = "def test_lp_by_heuristics"
            idx = ttext.find(anchor)
            if idx < 0:
                print("note: could not find test_lp_by_heuristics anchor; add the .lml heuristic test manually")
            else:
                line_start = ttext.rfind("\n", 0, idx) + 1
                indent = ttext[line_start:idx]
                method = (
                    f"{indent}def test_lml_by_heuristics\n"
                    f"{indent}  assert_heuristics({{\n"
                    f"{indent}    \"Lumel\" => all_fixtures(\"Lumel\", \"*.lml\")\n"
                    f"{indent}  }}, \"test.lml\")\n"
                    f"{indent}end\n\n"
                )
                ttext = ttext[:line_start] + method + ttext[line_start:]
                test_path.write_text(ttext, encoding="utf-8", newline="\n")
                print(f"updated {test_path} (.lml heuristic test)")
        else:
            print(f"skip: .lml heuristic test already present in {test_path}")
    else:
        print(f"note: {test_path} not found; add the .lml heuristic test manually")

    if os.environ.get("SKIP_ADD_GRAMMAR") != "1":
        run(["script/add-grammar", grammar_url], fork)
    else:
        print("skip: script/add-grammar (SKIP_ADD_GRAMMAR=1)")

    if os.environ.get("SKIP_UPDATE_IDS") != "1":
        run(["script/update-ids"], fork)
    else:
        print("skip: script/update-ids (SKIP_UPDATE_IDS=1)")

    if os.environ.get("SKIP_TESTS") != "1":
        run(["bundle", "exec", "rake", "test"], fork)
        run(["bundle", "exec", "script/cross-validation", "--test"], fork)
    else:
        print("skip: Linguist tests (SKIP_TESTS=1)")

    print("Done. Review git diff, commit on your branch, and open the PR only when usage rules are met.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
