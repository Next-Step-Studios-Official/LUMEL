#!/usr/bin/env python3
"""Validate the prepared GitHub Linguist assets for Lumel.

Run from anywhere:
    python tools/linguist/validate_assets.py

This checks the grammar copies, TextMate JSON, language entry, language ID,
heuristic format and behavior on real and negative fixtures, sample copies,
license files, and required docs. It does not claim to replace Linguist's
Ruby test suite, which needs Ruby, Bundler, and Docker.
"""
from __future__ import annotations

import hashlib
import json
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
FAILURES: list[str] = []
CHECKS = 0


def check(ok: bool, message: str) -> None:
    global CHECKS
    CHECKS += 1
    if not ok:
        FAILURES.append(message)


def read(rel: str) -> str:
    return (ROOT / rel).read_text(encoding="utf-8")


def parse_language_entry(text: str) -> dict:
    lines = [ln for ln in text.splitlines() if ln.strip() and not ln.lstrip().startswith("#")]
    if not lines or lines[0] != "Lumel:":
        raise ValueError("language entry must start with 'Lumel:'")
    fields: dict[str, object] = {}
    extensions: list[str] = []
    current_list: str | None = None
    for line in lines[1:]:
        if line.startswith("  - "):
            if current_list != "extensions":
                raise ValueError("unexpected list item outside extensions")
            value = line[4:].strip()
            if len(value) >= 2 and value[0] == value[-1] == '"':
                value = value[1:-1]
            extensions.append(value)
        elif line.startswith("  ") and not line.startswith("    "):
            if ":" not in line:
                raise ValueError("bad field line: " + line)
            key, value = line.strip().split(":", 1)
            value = value.strip()
            if current_list == "extensions" and extensions:
                fields["extensions"] = extensions
            if value == "":
                current_list = key
            else:
                current_list = None
                if len(value) >= 2 and value[0] == value[-1] == '"':
                    value = value[1:-1]
                if key == "language_id":
                    value = int(value)
                fields[key] = value
        else:
            raise ValueError("unexpected indentation in language entry: " + line)
    if extensions and "extensions" not in fields:
        fields["extensions"] = extensions
    return fields


def parse_heuristic_entry(text: str) -> list[str]:
    lines = [ln for ln in text.splitlines() if ln.strip() and not ln.lstrip().startswith("#")]
    if not lines or lines[0].strip() != "- extensions: ['.lml']":
        raise ValueError("heuristic entry must start with - extensions: ['.lml']")
    if len(lines) < 4 or lines[1].strip() != "rules:":
        raise ValueError("heuristic entry needs rules:")
    if lines[2].strip() != "- language: Lumel":
        raise ValueError("first heuristic rule must be language: Lumel")
    if lines[3].strip() != "pattern:":
        raise ValueError("Lumel heuristic rule needs pattern:")
    patterns = []
    for line in lines[4:]:
        if not line.startswith("    - '"):
            raise ValueError("heuristic patterns must be four-space YAML single-quoted strings: " + line)
        raw = line[7:]
        if not raw.endswith("'"):
            raise ValueError("unterminated heuristic YAML string: " + line)
        patterns.append(raw[:-1].replace("''", "'"))
    if not patterns:
        raise ValueError("no heuristic patterns found")
    # No fallback rule without a pattern, and no second language rule.
    for line in lines[4:]:
        if "language:" in line:
            raise ValueError("heuristic must not add a second language or fallback rule")
    return patterns


def main() -> int:
    # 1. Grammar copies, metadata, references, and regexes.
    g_editor_path = ROOT / "editors" / "vscode" / "syntaxes" / "lumel.tmLanguage.json"
    g_repo_path = ROOT / "lumel-grammar" / "lumel.tmLanguage.json"
    check(g_editor_path.is_file(), "missing editor grammar")
    check(g_repo_path.is_file(), "missing lumel-grammar grammar copy")
    if g_editor_path.is_file() and g_repo_path.is_file():
        eb = g_editor_path.read_bytes()
        rb = g_repo_path.read_bytes()
        check(eb == rb, "grammar copies are not byte-identical")
        check(b"\r\n" not in eb, "grammar uses CRLF; use LF")
        try:
            grammar = json.loads(eb.decode("utf-8"))
        except Exception as exc:
            check(False, f"grammar JSON does not parse: {exc}")
            grammar = {}
        check(isinstance(grammar, dict) and grammar.get("name") == "Lumel", "grammar name must be Lumel")
        check(grammar.get("scopeName") == "source.lumel", "grammar scopeName must be source.lumel")
        check(grammar.get("fileTypes") == ["lml"], "grammar fileTypes must be ['lml']")
        repo = grammar.get("repository") if isinstance(grammar, dict) else None
        check(isinstance(repo, dict) and len(repo) >= 10, "grammar repository is missing rules")
        includes: list[str] = []
        regexes: list[tuple[str, str]] = []

        def walk(node: object, where: str = "grammar") -> None:
            if isinstance(node, dict):
                for key, value in node.items():
                    if key == "include" and isinstance(value, str):
                        includes.append(value)
                    if key in ("match", "begin", "end") and isinstance(value, str):
                        regexes.append((where, value))
                    walk(value, where + "." + str(key))
            elif isinstance(node, list):
                for item in node:
                    walk(item, where)

        walk(grammar)
        if isinstance(repo, dict):
            for inc in includes:
                if inc.startswith("#"):
                    check(inc[1:] in repo, f"grammar include points to missing rule: {inc}")
            for where, pattern in regexes:
                try:
                    re.compile(pattern)
                except re.error as exc:
                    check(False, f"grammar regex does not compile at {where}: {pattern!r}: {exc}")
        raw_grammar = eb.decode("utf-8", "replace")
        for needle in [
            "task", "make", "set", "if", "while", "for", "each", "in", "return",
            "break", "continue", "import", "from", "as", "defer", "try", "catch",
            "throw", "match", "struct", "enum", "spawn", "await", "async", "channel",
            "and", "or", "not", "true", "false", "nothing", "self",
            "string.quoted.triple", "string.quoted.double.raw", "meta.interpolation",
            "constant.character.escape", "constant.numeric", "(?:d|n)?",
            "memory_collect", "zip_create", "sqlite_exec",
        ]:
            check(needle in raw_grammar, f"grammar is missing expected text: {needle}")

    # 2. lumel-grammar folder.
    grammar_dir = ROOT / "lumel-grammar"
    if grammar_dir.is_dir():
        names = sorted(p.name for p in grammar_dir.iterdir())
        check(names == ["LICENSE", "README.md", "lumel.tmLanguage.json"], f"unexpected files in lumel-grammar: {names}")
        lic_root = (ROOT / "LICENSE").read_bytes() if (ROOT / "LICENSE").is_file() else b""
        lic_g = (grammar_dir / "LICENSE").read_bytes() if (grammar_dir / "LICENSE").is_file() else b""
        check(lic_g == lic_root and b"MIT License" in lic_g, "lumel-grammar/LICENSE must match root MIT license")
        readme = read("lumel-grammar/README.md") if (grammar_dir / "README.md").is_file() else ""
        for needle in ["source.lumel", ".lml", "MIT", "script/add-grammar"]:
            check(needle in readme, f"lumel-grammar/README missing: {needle}")
    else:
        check(False, "missing lumel-grammar folder")

    # 3. Language entry and ID formula.
    try:
        entry = parse_language_entry(read("docs/linguist/languages-entry.yml"))
    except Exception as exc:
        check(False, str(exc))
        entry = {}
    expected_id = int(hashlib.sha256(b"Lumel").hexdigest(), 16) % (2**30 - 1)
    check(expected_id == 636836013, "Lumel language_id formula changed")
    check(entry.get("type") == "programming", "language type must be programming")
    check(entry.get("color") == "#0D5284", "language color must be #0D5284")
    check(entry.get("extensions") == [".lml"], "language extensions must be ['.lml']")
    check(entry.get("tm_scope") == "source.lumel", "language tm_scope must be source.lumel")
    check(entry.get("ace_mode") == "text", "language ace_mode must be text")
    check(entry.get("language_id") == expected_id == 636836013, "language_id must equal 636836013")
    check("Luau" < "Lumel" < "Lumerical Script", "Lumel is not alphabetically between Luau and Lumerical Script")

    # 4. Heuristic entry, format, and behavior.
    try:
        patterns = parse_heuristic_entry(read("docs/linguist/heuristics-entry.yml"))
    except Exception as exc:
        check(False, str(exc))
        patterns = []
    compiled: list[re.Pattern[str]] = []
    for pat in patterns:
        for bad, label in [
            (r"\(\?[=!<]", "lookaround"),
            (r"\(\?P[<=]", "lookaround"),
            (r"\\[1-9]", "backreference"),
            (r"\(\?>", "atomic group"),
            (r"[*+?]\+|\{\d+,\d*\}\+", "possessive quantifier"),
            (r"\(\?[imsx-]*[imsx]\)", "inline flag (use a plain pattern)"),
        ]:
            if re.search(bad, pat):
                check(False, f"heuristic pattern uses non-RE2-safe or Ruby-specific syntax ({label}): {pat}")
        try:
            compiled.append(re.compile(pat, re.MULTILINE))
        except re.error as exc:
            check(False, f"heuristic pattern does not compile: {pat!r}: {exc}")
    sample_dir = ROOT / "docs" / "linguist" / "samples" / "Lumel"
    sample_files = sorted(sample_dir.glob("*.lml")) if sample_dir.is_dir() else []
    check(len(sample_files) >= 3, "need at least three real Lumel samples")
    for sf in sample_files:
        text = sf.read_text(encoding="utf-8", errors="replace")
        check(any(c.search(text) for c in compiled), f"heuristic does not match Lumel sample {sf.name}")
        check(len(text.splitlines()) >= 10, f"sample too small or tutorial-like: {sf.name}")
        check(len(sf.read_bytes()) < 20_000, f"sample too large for a Linguist diff: {sf.name}")
        check("Hello, world!" not in text and 'say("Hello, world!")' not in text, f"sample looks like Hello World: {sf.name}")
        check(sf.name not in ("01_hello.lml", "02_name_greeter.lml"), f"tutorial sample used: {sf.name}")
        check(not any(line.startswith(("module ", "  let ", "  val ")) for line in text.splitlines()), f"sample has LinearML-looking lines: {sf.name}")
    lin = ROOT / "docs" / "linguist" / "tests" / "linearml_style.lml"
    check(lin.is_file(), "missing LinearML-style negative fixture")
    if lin.is_file():
        ltext = lin.read_text(encoding="utf-8")
        check(not any(c.search(ltext) for c in compiled), "heuristic wrongly matches LinearML-style fixture")
        check("module " in ltext and "let " in ltext, "LinearML fixture is not representative")
    positive = ROOT / "docs" / "linguist" / "tests" / "lumel_minimal.lml"
    check(positive.is_file(), "missing minimal Lumel positive fixture")
    if positive.is_file():
        ptext = positive.read_text(encoding="utf-8")
        check(any(c.search(ptext) for c in compiled), "heuristic does not match positive Lumel fixture")
    for negative in ["", "# only a comment\n", "module M = struct\n  let x = 1\nend\n"]:
        check(not any(c.search(negative) for c in compiled), "heuristic wrongly matches a negative fixture")

    # 5. Samples, license, sync state.
    check(sample_dir.is_dir(), "missing samples/Lumel folder")
    if sample_dir.is_dir():
        bad_files = [p.name for p in sample_dir.iterdir() if p.is_file() and p.suffix.lower() != ".lml"]
        check(not bad_files, "samples/Lumel must contain only .lml files: " + ", ".join(bad_files))
    lic_s = ROOT / "docs" / "linguist" / "samples" / "LICENSE"
    if lic_s.is_file():
        st = lic_s.read_text(encoding="utf-8")
        check("MIT License" in st and "Copyright (c) 2026 Next Step Studios" in st, "sample LICENSE must be MIT, copyright 2026 Next Step Studios")
    else:
        check(False, "missing docs/linguist/samples/LICENSE")
    sreadme = read("docs/linguist/samples/README.md") if (ROOT / "docs" / "linguist" / "samples" / "README.md").is_file() else ""
    for needle in ["MIT", "tools/embed.lml", "stdlib/json.lml", "stdlib/memory.lml", "samples/Lumel/"]:
        check(needle in sreadme, f"samples README missing: {needle}")
    sync_script = ROOT / "tools" / "linguist" / "sync_samples.py"
    if sync_script.is_file():
        proc = subprocess.run([sys.executable, str(sync_script), "--check"], capture_output=True, text=True)
        check(proc.returncode == 0, "sample sync check failed: " + (proc.stdout + proc.stderr).strip())
    else:
        check(False, "missing tools/linguist/sync_samples.py")

    # 6. Kit docs and optional helper.
    kit = read("docs/linguist/README.md") if (ROOT / "docs" / "linguist" / "README.md").is_file() else ""
    for needle in [
        "2,000", "Do not open", "script/add-grammar", "script/update-ids",
        "bundle exec rake test", "AI disclosure", "heuristics.yml", "languages.yml",
        "LinearML", "636836013", "samples/Lumel/",
    ]:
        check(needle in kit, f"docs/linguist/README.md missing: {needle}")
    for rel in ["docs/LINGUIST.md", "docs/LINGUIST_PR_DRAFT.md"]:
        text = read(rel) if (ROOT / rel).is_file() else ""
        check("2.0.0" in text, f"{rel} must describe Lumel 2.0.0")
        check("AI" in text, f"{rel} must include AI disclosure")
        check("not" in text.lower(), f"{rel} must state the PR is not ready/open")
    apply_sh = ROOT / "tools" / "linguist" / "apply_to_fork.sh"
    apply_py = ROOT / "tools" / "linguist" / "apply_to_fork.py"
    check(apply_sh.is_file() and apply_py.is_file(), "missing apply_to_fork helper")
    if apply_py.is_file():
        src = apply_py.read_text(encoding="utf-8")
        check("script/add-grammar" in src and "bundle exec rake test" in src, "apply_to_fork.py missing core Linguist steps")
        check("Rub" in src or "ruby" in src.lower(), "apply_to_fork.py must check for Ruby/Docker")

    # 7. LF line endings in owned text assets.
    for rel in [
        "docs/linguist/README.md", "docs/linguist/languages-entry.yml",
        "docs/linguist/heuristics-entry.yml", "docs/LINGUIST.md",
        "docs/LINGUIST_PR_DRAFT.md", "lumel-grammar/README.md",
        "tools/linguist/sync_samples.py", "tools/linguist/validate_assets.py",
    ]:
        p = ROOT / rel
        if p.is_file():
            check(b"\r\n" not in p.read_bytes(), f"CRLF line endings in {rel}")

    if FAILURES:
        for msg in FAILURES:
            print("FAIL:", msg)
        print(f"{len(FAILURES)} checks failed; {CHECKS} total checks")
        return 1
    print(f"ok: all {CHECKS} Linguist asset checks passed")
    print("note: real Linguist Ruby tests and script/add-grammar were not run here (Ruby/Docker absent).")
    return 0


if __name__ == "__main__":
    sys.exit(main())
