#!/usr/bin/env python3
"""Check Lumel Learn content, lesson samples, quiz keys, and project files.

Run from the repo root or anywhere:
    LUMEL_BIN=/path/to/lumel python3 tools/check_content.py

The script builds all 240 lesson samples and all 24 projects with the real
Lumel compiler, runs sample programs and projects, and checks that the
standalone project files match the code shown in the lessons.
"""

import concurrent.futures
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
UNIT_COUNT = 24
LESSONS_PER_UNIT = 10
LESSON_COUNT = UNIT_COUNT * LESSONS_PER_UNIT
PROJECT_COUNT = UNIT_COUNT


def find_lumel():
    env = os.environ.get("LUMEL_BIN")
    if env:
        p = Path(env)
        if not p.exists():
            raise AssertionError("LUMEL_BIN does not exist: " + env)
        exe = p.resolve()
    else:
        candidates = [
            ROOT.parent / "build" / "v2" / "lumel2.exe",
            ROOT.parent / "build" / "v2" / "lumel2",
            ROOT.parent / "build" / "v2" / "lumel2-x86.exe",
            ROOT.parent / "build" / "v2" / "lumel2-arm64.exe",
        ]
        exe = None
        for p in candidates:
            if p.exists():
                exe = p.resolve()
                break
        if exe is None:
            raise AssertionError(
                "Lumel 2.0.0 compiler not found in build/v2. Build it first with "
                "tools/build_v2.bat or tools/build_v2.sh, or set LUMEL_BIN."
            )
    r = subprocess.run(
        [str(exe), "version"], stdout=subprocess.PIPE, stderr=subprocess.PIPE,
        text=True, encoding="utf-8", errors="replace", timeout=30,
    )
    if r.returncode != 0 or "2.0.0" not in (r.stdout or ""):
        raise AssertionError(
            "The compiler at %s is not Lumel 2.0.0 (version output: %r). "
            "Set LUMEL_BIN to the 2.0.0 compiler." % (exe, (r.stdout or "").strip())
        )
    return exe


def load_rows():
    rows = []
    for i in range(1, UNIT_COUNT + 1):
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


def run_cmd(cmd, cwd=None, input_text=None, timeout=60, env=None):
    try:
        return subprocess.run(
            cmd, cwd=str(cwd) if cwd else None, input=input_text,
            text=True, encoding="utf-8", errors="replace",
            capture_output=True, timeout=timeout, env=env,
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
        if not any(r["ctx"] == lid and r["kind"] == "PR" for r in records):
            raise AssertionError("Lesson %s has no practice task" % lid)
        if not any(r["ctx"] == lid and r["kind"] == "PS" for r in records):
            raise AssertionError("Lesson %s has no practice solution" % lid)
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


def build_lesson(lumel, tmp, records, l):
    lid = l["a"]
    d = tmp / lid
    tdir = d / "tmp"
    tdir.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ)
    env["TMP"] = str(tdir)
    env["TEMP"] = str(tdir)
    env["TMPDIR"] = str(tdir)
    crows = [r["a"].replace("`", "\"") for r in records if r["ctx"] == lid and r["kind"] == "C"]
    if not crows:
        raise AssertionError("Lesson %s has no code sample" % lid)
    if lid == "u5l5":
        try:
            hstart = crows.index("# helpers.lml")
            mstart = crows.index("# main.lml")
        except ValueError:
            raise AssertionError("u5l5 sample needs # helpers.lml and # main.lml markers")
        write_text(d / "helpers.lml", "\n".join(crows[hstart + 1:mstart]) + "\n")
        write_text(d / "main.lml", "\n".join(crows[mstart + 1:]) + "\n")
        r = run_cmd([str(lumel), "build", "main.lml", "-o", "main.exe"], cwd=d, env=env)
        exe = d / "main.exe"
    else:
        write_text(d / "lesson.lml", "\n".join(crows) + "\n")
        r = run_cmd([str(lumel), "build", str(d / "lesson.lml"), "-o", str(d / "lesson.exe")], env=env)
        exe = d / "lesson.exe"
    if r.returncode != 0 or not exe.exists():
        raise AssertionError("Lesson %s (%s) did not build.\n%s\n%s" % (lid, l["c"], r.stdout, r.stderr))
    return lid


def main():
    records = load_rows()
    units = [r for r in records if r["kind"] == "U"]
    lessons = [r for r in records if r["kind"] == "L"]
    projects = [r for r in records if r["kind"] == "PRJ"]
    if len(units) != UNIT_COUNT:
        raise AssertionError("Expected %d units, found %d" % (UNIT_COUNT, len(units)))
    if len(lessons) != LESSON_COUNT:
        raise AssertionError("Expected %d lessons, found %d" % (LESSON_COUNT, len(lessons)))
    if len(projects) != PROJECT_COUNT:
        raise AssertionError("Expected %d projects, found %d" % (PROJECT_COUNT, len(projects)))
    lesson_ids = [l["a"] for l in lessons]
    if len(set(lesson_ids)) != len(lesson_ids):
        raise AssertionError("Duplicate lesson ids")
    for u in units:
        n = sum(1 for l in lessons if l["b"] == u["a"])
        if n != LESSONS_PER_UNIT:
            raise AssertionError("Unit %s has %d lessons, expected %d" % (u["a"], n, LESSONS_PER_UNIT))
    quiz_types = check_quizzes(records, lessons)
    check_projects_match(records, projects)
    slide_lessons = set()
    for l in lessons:
        if any(r["ctx"] == l["a"] and r["kind"] == "SLIDE" for r in records):
            slide_lessons.add(l["a"])

    lumel = find_lumel()
    tmp = Path(tempfile.mkdtemp(prefix="lumel_learn_check_"))
    runs = 0
    workers = max(1, min(4, os.cpu_count() or 1))
    try:
        with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as pool:
            futs = [pool.submit(build_lesson, lumel, tmp, records, l) for l in lessons]
            for f in futs:
                f.result()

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
        runs += 11

        # Build and run all projects from the standalone files.
        project_tests = {
            "tip_splitter.lml": [("80\n4\n15\n", ["Tip: 12", "Total: 92", "Each person pays: 23"])],
            "word_counter.lml": [("Lumel is fun to learn\n", ["Words: 5", "Characters: 21"])],
            "guess_game.lml": [("\n".join(str(i) for i in range(1, 21)) + "\n", ["Correct! You took"])],
            "todo_list.lml": [("1\nBuy milk\n2\n3\n", ["Added.", "1. Buy milk", "Goodbye."])],
            "score_keeper.lml": [("Ada\n42\n", ["Saved.", "Ada scored 42"])],
            "quiz_game.lml": [("Ada\nsay\nfor each\n.lml\n", ["You scored 3 of 3."])],
            "music_pattern_player.lml": [("bd hh c4 ~\n", ["Step count: 4", "Sound hits: 3", "262 Hz", "rest", "Pattern ready."])],
            "lyrics_karaoke_player.lml": [("hello lumel world\n", ["[hello] lumel world", "hello lumel [world]", "Karaoke finished."])],
            "desktop_notes_app.lml": [("add\nBuy milk\nlist\nquit\n", ["Saved note.", "1. Buy milk", "Goodbye."])],
            "data_tracker.lml": [("", ["tea: 4", "Total: 19", "Rows: 3"])],
            "mini_game.lml": [("3\n9\n7\n", ["Too low.", "Too high.", "You win! It took 3 tries."])],
            "study_planner.lml": [("\n", ["Your study plan:", "1. Read lesson (15 min)", "Total time: 70 minutes"])],
            "caesar_cipher.lml": [
                ("\n\n", ["Caesar Cipher", "Message: hello lumel", "Shift: 3", "Encoded: khoor oxpho", "Decoded: hello lumel"]),
                ("Hello, Lumel!\n3\n", ["Encoded: Khoor, Oxpho!", "Decoded: Hello, Lumel!"]),
                ("Attack at dawn\n13\n", ["Encoded: Nggnpx ng qnja", "Decoded: Attack at dawn"]),
            ],
            "prime_finder.lml": [
                ("\n", ["Prime Finder", "Primes up to 30:", "2 3 5 7 11 13 17 19 23 29", "Count: 10"]),
                ("10\n", ["Primes up to 10:", "2 3 5 7", "Count: 4"]),
                ("abc\n", ["Primes up to 30:", "Count: 10"]),
            ],
            "contact_book.lml": [
                ("Zoe\nAda\nMilo\n\nAda\n", ["Contacts:", "1. Ada", "2. Milo", "3. Zoe", "Found: Ada at number 1"]),
                ("Zoe\nAda\nZoe\n\nLiam\n", ["Already on the list: Zoe", "1. Ada", "2. Zoe", "Not found: Liam"]),
            ],
            "grade_book.lml": [
                ("Mia,70\nLeo,95\nIvy,80\n\n", ["Students: 3", "Average: 81.7", "Highest: Leo (95)", "Lowest: Mia (70)", "Leo: 95", "Ivy: 80", "Mia: 70"]),
                ("", ["No rows typed. Using sample grades.", "Average: 84.3", "Highest: Ana (90)", "Lowest: Ben (78)", "Ana: 90", "Cleo: 85", "Ben: 78"]),
            ],
            "weather_report.lml": [
                ("\n", ["City: Lisbon", "Temperature: 21 C", "Conditions: sunny", "Advice: A calm day for a short walk."]),
                ("Paris\n", ["City: Paris", "Temperature: 21 C", "Conditions: sunny"]),
            ],
            "countdown_planner.lml": [
                ("\n", ["Today: Read lesson", "Tomorrow: Call family", "In 3 days: Music night", "In 5 days: Submit form", "Soonest: Read lesson (Today)"]),
                ("Dentist\n5\n", ["In 5 days: Submit form", "In 5 days: Dentist", "Soonest: Read lesson (Today)"]),
            ],
            "file_organizer.lml": [
                ("\n", ["File Organizer", "No names given. Using a sample list.", "images/photo.jpg", "docs/notes.pdf", "music/song.mp3", "other/script.lml", "Total files: 6"]),
                ("draft.txt\nbeat.wav\nclip.mp4\n\n", ["docs/draft.txt", "music/beat.wav", "other/clip.mp4", "Total files: 3"]),
            ],
            "mini_test_suite.lml": [
                ("\n", ["Mini Test Suite", "ok add small", "ok seven is even", "passed: 6", "failed: 0", "All checks passed."]),
                ("y\n", ["FAIL double three is seven: got 6, wanted 7", "passed: 6", "failed: 1", "Some checks failed."]),
            ],
            "dice_simulator.lml": [
                ("\n\n", ["Rolls: 20", "Sides: 6", "Tally:", "Total: ", "Average: "]),
                ("8\n4\n", ["Rolls: 8", "Sides: 4", "Tally:", "Total: ", "Average: "]),
            ],
            "anagram_finder.lml": [
                ("\n", ["eilnst: listen silent enlist", "eggloo: google"]),
                ("cat act dog tac\n", ["act: cat act tac", "dgo: dog"]),
            ],
            "flashcard_app.lml": [
                ("", ["Card 1 of 5", "A: An ordered group of values.", "Reviewed 5 cards.", "Flashcard deck finished."]),
                ("my answer\n\n\n\n\n", ["Card 5 of 5", "Reviewed 5 cards."]),
            ],
            "habit_tracker.lml": [
                ("", ["Using sample habits: Drink water, Read 10 pages, Walk 20 minutes", "5/7 done", "4/7 done", "Total done: 14 of 21"]),
                ("Stretch\nWalk\n\n", ["Stretch", "Walk", "Total done: 10 of 14"]),
            ],
        }

        def build_project(pj):
            name = pj["d"]
            if name not in project_tests:
                raise AssertionError("No test case for project " + name)
            d = tmp / ("proj_" + name.replace(".lml", ""))
            d.mkdir()
            tdir = d / "tmp"
            tdir.mkdir()
            env = dict(os.environ)
            env["TMP"] = str(tdir)
            env["TEMP"] = str(tdir)
            env["TMPDIR"] = str(tdir)
            src = d / name
            src.write_bytes((ROOT / "projects" / name).read_bytes())
            r = run_cmd([str(lumel), "build", str(src), "-o", str(d / "project.exe")], env=env)
            exe = d / "project.exe"
            if r.returncode != 0 or not exe.exists():
                raise AssertionError("Project %s did not build.\n%s\n%s" % (name, r.stdout, r.stderr))
            return name, d, exe

        with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as pool:
            built = list(pool.map(build_project, projects))
        for name, d, exe in built:
            for idx, (inp, expected) in enumerate(project_tests[name], 1):
                run_exe(exe, d, inp, expected, "%s case %d" % (name, idx))
                runs += 1
    finally:
        shutil.rmtree(tmp, ignore_errors=True)

    print("ok: %d units, %d lessons, %d projects, %d slide lessons, quiz types: %s" % (
        len(units), len(lessons), len(projects), len(slide_lessons), ", ".join(sorted(quiz_types))))
    print("ok: all %d lesson samples built; %d sample and project runs passed; all %d projects built and ran" % (
        len(lessons), runs, len(projects)))
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except AssertionError as e:
        print("CONTENT CHECK FAILED:", e)
        sys.exit(1)
