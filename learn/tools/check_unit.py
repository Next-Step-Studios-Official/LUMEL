#!/usr/bin/env python3
"""Check one Lumel Learn unit file (course_uN.lml) on its own.

Usage:
    LUMEL_BIN=/path/to/lumel python tools/check_unit.py src/course_u13.lml
    python tools/check_unit.py src/course_u7.lml --lessons 5

Checks the data format, lesson ids, practice rows, quiz shapes, slide count,
project file match, Lumel syntax of the unit file, and builds every lesson
code sample with the real compiler. Prints "ok <file>: ..." on success.
"""
import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def find_lumel():
    env = os.environ.get("LUMEL_BIN")
    if env:
        p = Path(env)
        if p.exists():
            return p.resolve()
        raise AssertionError("LUMEL_BIN does not exist: " + env)
    for p in [ROOT.parent / "build" / "v2" / "lumel2.exe", ROOT.parent / "build" / "v2" / "lumel2",
              ROOT.parent / "bin" / "lumel2.exe", ROOT.parent / "bin" / "lumel2",
              ROOT.parent / "bin" / "lumel.exe", ROOT.parent / "bin" / "lumel",
              ROOT / "bin" / "lumel.exe", ROOT / "bin" / "lumel"]:
        if p.exists():
            return p.resolve()
    raise AssertionError("Lumel compiler not found. Set LUMEL_BIN.")


def parse_rows(path):
    text = path.read_text(encoding="utf-8")
    m = re.search(r'return "(.*)"\s*\n\}', text, re.S)
    if not m:
        raise AssertionError("Could not read course data in " + str(path))
    rows = []
    for raw in m.group(1).split("\n"):
        line = raw.strip()
        if line:
            if '"' in line:
                raise AssertionError("Row has a double quote (use backticks for code text): " + line[:80])
            if "\\" in line:
                raise AssertionError("Row has a backslash (avoid backslashes): " + line[:80])
            rows.append(line.split("||"))
    return rows


def check_rows(rows, unit, expect_lessons, lumel, build_dir, do_build=True):
    records = []
    ctx = ""
    cur_unit = ""
    for p in rows:
        kind = p[0]
        if kind == "U":
            cur_unit = p[1] if len(p) > 1 else ""
            ctx = "unit:" + cur_unit
        elif kind == "L":
            ctx = p[1] if len(p) > 1 else ""
        elif kind == "PRJ":
            ctx = "prj:" + (p[1] if len(p) > 1 else "")
        records.append({"kind": kind, "p": p, "ctx": ctx, "unit": cur_unit})

    units = [r for r in records if r["kind"] == "U"]
    if len(units) != 1:
        raise AssertionError("Expected 1 U row, found %d" % len(units))
    if units[0]["p"][1] != str(unit):
        raise AssertionError("Unit id is %r, expected %r" % (units[0]["p"][1], str(unit)))
    lessons = [r for r in records if r["kind"] == "L"]
    if len(lessons) != expect_lessons:
        raise AssertionError("Expected %d lessons, found %d" % (expect_lessons, len(lessons)))
    seen = set()
    quizzes = {}
    slides_in = 0
    for idx, lr in enumerate(lessons, 1):
        l = lr["p"]
        lid = l[1] if len(l) > 1 else ""
        if lid != "u%dl%d" % (unit, idx):
            raise AssertionError("Lesson %d id is %r, expected %r" % (idx, lid, "u%dl%d" % (unit, idx)))
        if lid in seen:
            raise AssertionError("Duplicate lesson id " + lid)
        seen.add(lid)
        if len(l) < 5 or not l[2] or not l[3] or not l[4]:
            raise AssertionError("Lesson row needs: L||id||unit||title||minutes (" + lid + ")")
        if l[2] != str(unit):
            raise AssertionError("Lesson %s unit field is %r, expected %r" % (lid, l[2], str(unit)))
        body = [r for r in records if r["ctx"] == lid]
        crows = [r["p"][1].replace("`", '"') for r in body if r["kind"] == "C" and len(r["p"]) > 1]
        if not crows:
            raise AssertionError("Lesson %s has no C code sample rows" % lid)
        if not any(r["kind"] in ("I", "K") for r in body):
            raise AssertionError("Lesson %s has no I or K row" % lid)
        if not any(r["kind"] == "PR" for r in body):
            raise AssertionError("Lesson %s has no PR practice row" % lid)
        if not any(r["kind"] == "PS" for r in body):
            raise AssertionError("Lesson %s has no PS practice solution row" % lid)
        qrows = [r["p"] for r in body if r["kind"] == "Q"]
        if len(qrows) < 3:
            raise AssertionError("Lesson %s has %d quiz questions, expected at least 3" % (lid, len(qrows)))
        for q in qrows:
            if len(q) < 6:
                raise AssertionError("Bad quiz row in %s (need 6 fields): %s" % (lid, "||".join(q)))
            t, b, c, d, e = q[1], q[2], q[3], q[4], q[5]
            if not b.strip():
                raise AssertionError("Quiz with empty question in " + lid)
            if not e.strip():
                raise AssertionError("Quiz with empty explanation in " + lid)
            quizzes[t] = quizzes.get(t, 0) + 1
            opts = c.split("~~")
            if t == "choice":
                if len(opts) < 3 or not d.isdigit() or not (1 <= int(d) <= len(opts)):
                    raise AssertionError("Bad choice quiz in %s: %s" % (lid, b))
            elif t == "tf":
                if opts != ["True", "False"] or d not in ("1", "2"):
                    raise AssertionError("Bad true/false quiz in %s: %s" % (lid, b))
            elif t == "blank":
                if not c.strip() or c.strip() == "_":
                    raise AssertionError("Blank quiz with no answer in %s: %s" % (lid, b))
            elif t == "order":
                nums = [int(x) for x in re.split(r"[,\s]+", d.strip()) if x]
                if len(opts) < 2 or sorted(nums) != list(range(1, len(opts) + 1)):
                    raise AssertionError("Bad order quiz in %s: %s" % (lid, b))
            else:
                raise AssertionError("Unknown quiz type %r in %s" % (t, lid))
        if any(r["kind"] == "SLIDE" for r in body):
            slides_in += 1
        if do_build:
            d = build_dir / lid
            d.mkdir(parents=True, exist_ok=True)
            src = d / "lesson.lml"
            src.write_text("\n".join(crows) + "\n", encoding="utf-8")
            r = subprocess.run([str(lumel), "build", str(src), "-o", str(d / "lesson.exe")],
                               capture_output=True, text=True, errors="replace", timeout=60)
            if r.returncode != 0 or not (d / "lesson.exe").exists():
                raise AssertionError("Lesson %s sample did not build.\n%s\n%s" % (lid, (r.stdout or "")[-800:], (r.stderr or "")[-800:]))
    for t in ("choice", "tf", "blank", "order"):
        if quizzes.get(t, 0) < 1:
            raise AssertionError("Unit has no %s quiz" % t)

    projects = [r for r in records if r["kind"] == "PRJ"]
    if len(projects) != 1:
        raise AssertionError("Expected 1 PRJ row, found %d" % len(projects))
    pj = projects[0]["p"]
    if len(pj) < 5:
        raise AssertionError("Bad PRJ row: " + "||".join(pj))
    pid, pname, pdesc, pfile = pj[1], pj[2], pj[3], pj[4]
    if not pname or not pdesc or not pfile.endswith(".lml"):
        raise AssertionError("PRJ row needs: PRJ||id||Name||Description||file.lml")
    ctx = "prj:" + pid
    embedded = [r["p"][1] for r in records if r["ctx"] == ctx and r["kind"] == "C" and len(r["p"]) > 1]
    if not embedded:
        raise AssertionError("Project %s has no C code rows after its PRJ row" % pid)
    emb = "\n".join(embedded).replace("`", '"').replace("\r\n", "\n").rstrip("\n")
    disk_path = ROOT / "projects" / pfile
    if not disk_path.exists():
        raise AssertionError("Missing project file " + str(disk_path))
    disk = disk_path.read_text(encoding="utf-8").replace("\r\n", "\n").rstrip("\n")
    if disk != emb:
        raise AssertionError("Project file differs from lesson code: " + pfile)
    if do_build:
        d = build_dir / ("proj_" + pfile.replace(".lml", ""))
        d.mkdir(parents=True, exist_ok=True)
        src = d / pfile
        src.write_bytes(disk_path.read_bytes())
        r = subprocess.run([str(lumel), "build", str(src), "-o", str(d / "project.exe")],
                           capture_output=True, text=True, errors="replace", timeout=60)
        if r.returncode != 0 or not (d / "project.exe").exists():
            raise AssertionError("Project %s did not build (check disk file and embedded rows match and block after project rows is valid).\n%s\n%s" % (pfile, (r.stdout or "")[-800:], (r.stderr or "")[-800:]))
    return {"lessons": len(lessons), "slides": slides_in, "quizzes": sum(quizzes.values()), "project": pfile}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("file")
    ap.add_argument("--lessons", type=int, default=10)
    ap.add_argument("--no-build", action="store_true")
    args = ap.parse_args()
    path = Path(args.file)
    if not path.is_absolute():
        path = (Path.cwd() / path).resolve()
    m = re.search(r"course_u(\d+)\.lml$", path.name)
    if not m:
        raise AssertionError("File name must look like course_uN.lml")
    unit = int(m.group(1))
    lumel = find_lumel()
    ck = subprocess.run([str(lumel), "check", str(path)], capture_output=True, text=True, errors="replace", timeout=60)
    if ck.returncode != 0:
        raise AssertionError("Unit file has a Lumel syntax error.\n%s\n%s" % ((ck.stdout or "")[-900:], (ck.stderr or "")[-900:]))
    rows = parse_rows(path)
    tmp = Path(tempfile.mkdtemp(prefix="lumel_unit_check_"))
    try:
        info = check_rows(rows, unit, args.lessons, lumel, tmp, not args.no_build)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    print("ok %s: %d lessons, %d slide lessons, %d quiz questions, project %s" % (
        path.name, info["lessons"], info["slides"], info["quizzes"], info["project"]))
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except AssertionError as e:
        print("UNIT CHECK FAILED:", e)
        sys.exit(1)
