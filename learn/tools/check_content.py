#!/usr/bin/env python3
"""Check Lumel Learn content, lesson samples, quiz keys, and project files.

Run from the repo root or anywhere:
    LUMEL_BIN=/path/to/lumel python3 tools/check_content.py

The script builds all 60 lesson samples and all 12 projects with the real
Lumel compiler, runs sample programs and projects, and checks that the
standalone project files match the code shown in the lessons.
"""

import os
import re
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
    candidates = [
        ROOT.parent / "bin" / "lumel.exe",
        ROOT.parent / "bin" / "lumel",
        ROOT.parent / "lumel" / "bin" / "lumel.exe",
        ROOT.parent / "lumel" / "bin" / "lumel",
        ROOT / "lumel" / "bin" / "lumel.exe",
        ROOT / "lumel" / "bin" / "lumel",
    ]
    for p in candidates:
        if p.exists():
            return p.resolve()
    raise AssertionError("Lumel compiler not found. Set LUMEL_BIN.")


def load_rows():
    rows = []
    for i in range(1, 13):
        path = ROOT / "src" / ("course_u%d.lml" % i)
        text = path.read_text(encoding="utf-8")
        m = re.search(r'return "(.*)"\s*\n\}', text, re.S)
        if not m:
            raise AssertionError("Could not read course data in " + str(path))
        for raw in m.group(1).split("\n"):
            line = raw.strip()
            if line:
                rows.append(line.split("||"))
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
        elif kind == "R":
            ctx = "ref:" + (p[1] if len(p) > 1 else "")
        elif kind == "G":
            ctx = "glossary"
        records.append({
            "kind": kind,
            "a": p[1] if len(p) > 1 else "",
            "b": p[2] if len(p) > 2 else "",
            "c": p[3] if len(p) > 3 else "",
            "d": p[4] if len(p) > 4 else "",
            "e": p[5] if len(p) > 5 else "",
            "ctx": ctx,
            "unit": cur_unit,
        })
    return records


def write_text(path, text):
    path.parent.mkdir(parents=True, exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)


def run_cmd(cmd, cwd=None, input_text=None, timeout=30):
    try:
        return subprocess.run(
            cmd, cwd=str(cwd) if cwd else None, input=input_text,
            text=True, encoding="utf-8", errors="replace",
            capture_output=True, timeout=timeout,
        )
    except subprocess.TimeoutExpired:
        raise AssertionError("Command timed out: " + " ".join(str(c) for c in cmd))


def check_quizzes(records, lessons):
    quiz_types = set()
    for l in lessons:
        lid = l["a"]
        qs = [r for r in records if r["ctx"] == lid and r["kind"] == "Q"]
        if len(qs) < 2:
            raise AssertionError("Lesson %s has fewer than 2 quiz questions" % lid)
        for q in qs:
            t = q["a"]
            quiz_types.add(t)
            opts = q["c"].split("~~")
            if t == "choice":
                if len(opts) < 2 or not q["d"].isdigit() or not (1 <= int(q["d"]) <= len(opts)):
                    raise AssertionError("Bad choice quiz in %s: %s" % (lid, q["b"]))
            elif t == "tf":
                if opts != ["True", "False"] or q["d"] not in ("1", "2"):
                    raise AssertionError("Bad true/false quiz in %s: %s" % (lid, q["b"]))
            elif t == "blank":
                if not q["c"].strip() or q["c"].strip() == "_":
                    raise AssertionError("Blank quiz with no answer in %s: %s" % (lid, q["b"]))
            elif t == "order":
                nums = [int(x) for x in re.split(r"[,\s]+", q["d"].strip()) if x]
                if len(opts) < 2 or sorted(nums) != list(range(1, len(opts) + 1)):
                    raise AssertionError("Bad order quiz in %s: %s" % (lid, q["b"]))
            else:
                raise AssertionError("Unknown quiz type %r in %s" % (t, lid))
        has_notes = any(r["ctx"] == lid and r["kind"] in ("I", "K") for r in records)
        if not has_notes:
            raise AssertionError("Lesson %s has no intro or key point for review" % lid)
    if quiz_types != {"choice", "tf", "blank", "order"}:
        raise AssertionError("Quiz types missing: got %s" % sorted(quiz_types))
    return quiz_types


def check_projects_match(records, projects):
    for pj in projects:
        ctx = "prj:" + pj["a"]
        embedded = "\n".join(r["a"] for r in records if r["ctx"] == ctx and r["kind"] == "C")
        embedded = embedded.replace("`", "\"").replace("\r\n", "\n").rstrip("\n")
        disk_path = ROOT / "projects" / pj["d"]
        if not disk_path.exists():
            raise AssertionError("Missing project file " + str(disk_path))
        disk = disk_path.read_text(encoding="utf-8").replace("\r\n", "\n").rstrip("\n")
        if disk != embedded:
            raise AssertionError("Project file differs from lesson code: " + pj["d"])


def run_exe(exe, cwd, input_text, expected, label):
    r = run_cmd([str(exe)], cwd=cwd, input_text=input_text, timeout=20)
    out = (r.stdout or "").replace("\r\n", "\n")
    if r.returncode != 0:
        raise AssertionError("%s exited with %d.\nOutput:\n%s\nError:\n%s" % (label, r.returncode, out, r.stderr))
    for piece in expected:
        if piece not in out:
            raise AssertionError("%s output is missing %r.\nOutput:\n%s" % (label, piece, out))


def main():
    records = load_rows()
    units = [r for r in records if r["kind"] == "U"]
    lessons = [r for r in records if r["kind"] == "L"]
    projects = [r for r in records if r["kind"] == "PRJ"]
    if len(units) != 12:
        raise AssertionError("Expected 12 units, found %d" % len(units))
    if len(lessons) != 60:
        raise AssertionError("Expected 60 lessons, found %d" % len(lessons))
    if len(projects) != 12:
        raise AssertionError("Expected 12 projects, found %d" % len(projects))
    lesson_ids = [l["a"] for l in lessons]
    if len(set(lesson_ids)) != len(lesson_ids):
        raise AssertionError("Duplicate lesson ids")
    for u in units:
        n = sum(1 for l in lessons if l["b"] == u["a"])
        if n != 5:
            raise AssertionError("Unit %s has %d lessons, expected 5" % (u["a"], n))
    quiz_types = check_quizzes(records, lessons)
    check_projects_match(records, projects)

    lumel = find_lumel()
    tmp = Path(tempfile.mkdtemp(prefix="lumel_learn_check_"))
    runs = 0
    try:
        # Build all 60 lesson samples.
        for l in lessons:
            lid = l["a"]
            d = tmp / lid
            crows = [r["a"].replace("`", "\"") for r in records if r["ctx"] == lid and r["kind"] == "C"]
            if not crows:
                raise AssertionError("Lesson %s has no code sample" % lid)
            if lid == "u5l5":
                # This lesson shows two files: helpers.lml and main.lml.
                try:
                    hstart = crows.index("# helpers.lml")
                    mstart = crows.index("# main.lml")
                except ValueError:
                    raise AssertionError("u5l5 sample needs # helpers.lml and # main.lml markers")
                write_text(d / "helpers.lml", "\n".join(crows[hstart + 1:mstart]) + "\n")
                write_text(d / "main.lml", "\n".join(crows[mstart + 1:]) + "\n")
                r = run_cmd([str(lumel), "build", "main.lml", "-o", "main.exe"], cwd=d)
                exe = d / "main.exe"
            else:
                write_text(d / "lesson.lml", "\n".join(crows) + "\n")
                r = run_cmd([str(lumel), "build", str(d / "lesson.lml"), "-o", str(d / "lesson.exe")])
                exe = d / "lesson.exe"
            if r.returncode != 0 or not exe.exists():
                raise AssertionError("Lesson %s (%s) did not build.\n%s\n%s" % (lid, l["c"], r.stdout, r.stderr))

        # Run key lesson samples, including the fixed record and text lessons.
        run_exe(tmp / "u1l1" / "lesson.exe", tmp / "u1l1", "", ["Hello, Lumel!", "This is Lumel."], "u1l1")
        run_exe(tmp / "u5l2" / "lesson.exe", tmp / "u5l2", "", ["15", "2", "false", "50"], "u5l2")
        run_exe(tmp / "u5l5" / "main.exe", tmp / "u5l5", "", ["42", "Welcome, Ada!"], "u5l5")
        run_exe(tmp / "u6l4" / "lesson.exe", tmp / "u6l4", "12\nhello\nquit\n",
                ["Next year you will be 13.", "You typed: hello", "Goodbye."], "u6l4 good input")
        run_exe(tmp / "u6l4" / "lesson.exe", tmp / "u6l4", "abc\nquit\n",
                ["Please type a whole number, like 12.", "Goodbye."], "u6l4 bad input")
        run_exe(tmp / "u7l3" / "lesson.exe", tmp / "u7l3", "", ["440 Hz", "262 Hz"], "u7l3")
        run_exe(tmp / "u8l2" / "lesson.exe", tmp / "u8l2", "", ["7 words ready for karaoke"], "u8l2")
        run_exe(tmp / "u9l4" / "lesson.exe", tmp / "u9l4", "", ["hello"], "u9l4")
        run_exe(tmp / "u10l5" / "lesson.exe", tmp / "u10l5", "", ["Total: 19"], "u10l5")
        run_exe(tmp / "u12l4" / "lesson.exe", tmp / "u12l4", "", ["ok   empty list count", "My Tool 1.0.0 by Ada"], "u12l4")
        runs += 10

        # Build and run all 12 projects from the standalone files.
        project_tests = {
            "tip_splitter.lml": ("80\n4\n15\n", ["Tip: 12", "Total: 92", "Each person pays: 23"]),
            "word_counter.lml": ("Lumel is fun to learn\n", ["Words: 5", "Characters: 21"]),
            "guess_game.lml": ("\n".join(str(i) for i in range(1, 21)) + "\n", ["Correct! You took"]),
            "todo_list.lml": ("1\nBuy milk\n2\n3\n", ["Added.", "1. Buy milk", "Goodbye."]),
            "score_keeper.lml": ("Ada\n42\n", ["Saved.", "Ada scored 42"]),
            "quiz_game.lml": ("Ada\nsay\nfor each\n.lml\n", ["You scored 3 of 3."]),
            "music_pattern_player.lml": ("bd hh c4 ~\n", ["Step count: 4", "Sound hits: 3", "262 Hz", "rest", "Pattern ready."]),
            "lyrics_karaoke_player.lml": ("hello lumel world\n", ["[hello] lumel world", "hello lumel [world]", "Karaoke finished."]),
            "desktop_notes_app.lml": ("add\nBuy milk\nlist\nquit\n", ["Saved note.", "1. Buy milk", "Goodbye."]),
            "data_tracker.lml": ("", ["tea: 4", "Total: 19", "Rows: 3"]),
            "mini_game.lml": ("3\n9\n7\n", ["Too low.", "Too high.", "You win! It took 3 tries."]),
            "study_planner.lml": ("\n", ["Your study plan:", "1. Read lesson (15 min)", "Total time: 70 minutes"]),
        }
        for pj in projects:
            name = pj["d"]
            if name not in project_tests:
                raise AssertionError("No test case for project " + name)
            d = tmp / ("proj_" + name.replace(".lml", ""))
            d.mkdir()
            src = d / name
            src.write_bytes((ROOT / "projects" / name).read_bytes())
            r = run_cmd([str(lumel), "build", str(src), "-o", str(d / "project.exe")])
            exe = d / "project.exe"
            if r.returncode != 0 or not exe.exists():
                raise AssertionError("Project %s did not build.\n%s\n%s" % (name, r.stdout, r.stderr))
            inp, expected = project_tests[name]
            run_exe(exe, d, inp, expected, name)
            runs += 1
    finally:
        import shutil
        shutil.rmtree(tmp, ignore_errors=True)

    print("ok: %d units, %d lessons, %d projects, quiz types: %s" % (len(units), len(lessons), len(projects), ", ".join(sorted(quiz_types))))
    print("ok: all %d lesson samples built; %d sample runs passed; all %d projects built and ran" % (len(lessons), runs, len(projects)))
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except AssertionError as e:
        print("CONTENT CHECK FAILED:", e)
        sys.exit(1)
