#!/usr/bin/env python3
"""Build and run the Lumel 2.0 core tests."""
import base64
import os
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WIN = os.name == "nt"
EXE_SUFFIX = ".exe" if WIN else ""
LUMEL = os.environ.get(
    "LUMEL2_EXE",
    os.path.join(ROOT, "build", "v2", "lumel2" + EXE_SUFFIX),
)
OUT = os.path.join(ROOT, "build", "v2", "tests2")


def run(cmd, stdin=None, cwd=ROOT):
    p = subprocess.run(cmd, input=stdin, stdout=subprocess.PIPE, stderr=subprocess.PIPE, cwd=cwd)
    return p.returncode, p.stdout, p.stderr


def norm(b):
    return b.replace(b"\r\n", b"\n").replace(b"\r", b"\n")


def run_suite(folder, prefix):
    os.makedirs(OUT, exist_ok=True)
    passed = failed = 0
    names = sorted(f[:-4] for f in os.listdir(folder) if f.endswith(".lml") and f != "usermod.lml")
    for name in names:
        src = os.path.join(folder, name + ".lml")
        exp_path = os.path.join(folder, name + ".expect")
        if not os.path.exists(exp_path):
            continue
        exe = os.path.join(OUT, prefix + name + EXE_SUFFIX)
        rc, so, se = run([LUMEL, "build", src, "-o", exe])
        if name.startswith("fail_"):
            with open(exp_path, "rb") as f:
                needle = f.read().decode("utf-8", "replace").strip()
            if rc != 0 and needle in se.decode("utf-8", "replace"):
                passed += 1
            else:
                print("FAILTEST %s%s: rc=%d, expected error with %r\n%s" % (prefix, name, rc, needle, se.decode("utf-8", "replace")[-500:]))
                failed += 1
            continue
        if rc != 0:
            print("BUILDFAIL %s%s\n%s" % (prefix, name, (so + se).decode("utf-8", "replace")[-1200:]))
            failed += 1
            continue
        stdin_data = None
        in_path = os.path.join(folder, name + ".in")
        if os.path.exists(in_path):
            with open(in_path, "rb") as f:
                stdin_data = f.read()
        rc, so, se = run([exe], stdin=stdin_data)
        if rc != 0:
            print("RUNFAIL %s%s (exit %d)\n%s" % (prefix, name, rc, se.decode("utf-8", "replace")[-800:]))
            failed += 1
            continue
        with open(exp_path, "rb") as f:
            want = norm(f.read())
        if norm(so) != want:
            print("DIFF %s%s" % (prefix, name))
            got_lines = norm(so).decode("utf-8", "replace").splitlines()
            want_lines = want.decode("utf-8", "replace").splitlines()
            for i in range(max(len(got_lines), len(want_lines))):
                g = got_lines[i] if i < len(got_lines) else "<missing>"
                w = want_lines[i] if i < len(want_lines) else "<missing>"
                if g != w:
                    print("  line %d: got %r want %r" % (i + 1, g, w))
                    break
            failed += 1
            continue
        passed += 1
    return passed, failed


def embedded_modules():
    """Ask the compiler which modules it embeds (sorted by name)."""
    rc, so, se = run([LUMEL, "modules"])
    if rc != 0:
        raise RuntimeError("lumel modules failed: " + (so + se).decode("utf-8", "replace"))
    names = []
    for line in norm(so).decode("utf-8", "replace").splitlines():
        line = line.strip()
        if not line or line.startswith("Total:"):
            continue
        names.append(line)
    return names


def run_stdlib_imports():
    """All bundled stdlib modules must at least parse and compile together."""
    os.makedirs(OUT, exist_ok=True)
    mods = embedded_modules()
    src = os.path.join(OUT, "stdlib_all.lml")
    exe = os.path.join(OUT, "stdlib_all" + EXE_SUFFIX)
    with open(src, "w", encoding="utf-8", newline="\n") as f:
        for m in mods:
            f.write('import "%s"\n' % m)
        f.write('say("stdlib ok")\n')
    rc, so, se = run([LUMEL, "build", src, "-o", exe])
    if rc != 0:
        print("STDLIB BUILDFAIL (%d modules)\n%s" % (len(mods), (so + se).decode("utf-8", "replace")[-1200:]))
        return 1
    rc, so, se = run([exe])
    if rc != 0 or norm(so) != b"stdlib ok\n":
        print("STDLIB RUNFAIL rc=%d out=%r err=%r" % (rc, so, se[-400:]))
        return 1
    return 0


def check_fail(label, cond, detail=""):
    if cond:
        print("CLI FAIL: %s%s" % (label, (": " + detail) if detail else ""))
        return 1
    return 0


def run_cli_checks():
    """Check the 2.0 CLI commands: version, help, fmt, lint, new, check, verify."""
    os.makedirs(OUT, exist_ok=True)
    fails = 0

    rc, so, se = run([LUMEL, "version"])
    fails += check_fail("version output", rc != 0 or norm(so) != b"lumel 2.0.0\n",
                        "rc=%d out=%r err=%r" % (rc, so, se))

    rc, so, se = run([LUMEL, "help"])
    help_text = norm(so).decode("utf-8", "replace")
    fails += check_fail("help title", rc != 0 or not help_text.startswith("Lumel 2.0.0\n"), help_text[:120])
    for cmd in ("build", "check", "fmt", "lint", "new", "repl", "pkg", "contents", "verify", "modules", "version"):
        fails += check_fail("help lists " + cmd, cmd not in help_text)

    mods = embedded_modules()
    rc, so, se = run([LUMEL, "modules"])
    lines = norm(so).decode("utf-8", "replace").splitlines()
    want_lines = mods + ["Total: %d modules" % len(mods)]
    fails += check_fail("modules output", rc != 0 or lines != want_lines,
                        "got %r want %r" % (lines, want_lines))

    rc, so, se = run([LUMEL, "contents"])
    ctext = norm(so).decode("utf-8", "replace")
    fails += check_fail("contents rc", rc != 0, ctext[-300:])
    fails += check_fail("contents table", "Part" not in ctext or "SHA-256" not in ctext or "Parts:" not in ctext)
    rc, so, se = run([LUMEL, "verify"])
    vtext = norm(so).decode("utf-8", "replace")
    fails += check_fail("verify rc", rc != 0, vtext[-300:] + se.decode("utf-8", "replace")[-300:])
    fails += check_fail("verify summary", "All " not in vtext or "embedded parts match the manifest." not in vtext)

    # fmt --check and fmt (same behavior as 1.4)
    src = os.path.join(OUT, "fmt_case.lml")
    with open(src, "w", encoding="utf-8", newline="\n") as f:
        f.write('make x=1\nif x>0 {\nsay("hi")\n}\n')
    rc, so, se = run([LUMEL, "fmt", src, "--check"])
    fails += check_fail("fmt --check accepted an unformatted file", rc == 0)
    rc, so, se = run([LUMEL, "fmt", src])
    fails += check_fail("fmt failed", rc != 0, (so + se).decode("utf-8", "replace")[-500:])
    with open(src, "rb") as f:
        got = norm(f.read())
    want = b'make x=1\nif x>0 {\n    say("hi")\n}\n'
    fails += check_fail("fmt output", got != want, "got %r want %r" % (got, want))
    rc, so, se = run([LUMEL, "fmt", src, "--check"])
    fails += check_fail("fmt --check rejected formatted output", rc != 0)

    # check: valid program prints ok; parser/codegen error goes to stderr with file:line:col
    good = os.path.join(OUT, "check_good.lml")
    with open(good, "w", encoding="utf-8", newline="\n") as f:
        f.write('make x = 1\nsay(x)\n')
    rc, so, se = run([LUMEL, "check", good])
    fails += check_fail("check valid", rc != 0 or norm(so) != b"ok\n", "rc=%d out=%r err=%r" % (rc, so, se))
    bad = os.path.join(OUT, "check_bad.lml")
    with open(bad, "w", encoding="utf-8", newline="\n") as f:
        f.write('task main( {\n')
    rc, so, se = run([LUMEL, "check", bad])
    errtext = norm(se).decode("utf-8", "replace")
    fails += check_fail("check invalid accepted", rc == 0, errtext[-300:])
    fails += check_fail("check error location", (bad.replace("\\", "/") not in errtext.replace("\\", "/")) or ":1:" not in errtext, errtext[-300:])
    rc, so, se = run([LUMEL, "check"])
    fails += check_fail("check without file", rc == 0)

    # lint
    clean = os.path.join(OUT, "lint_clean.lml")
    with open(clean, "w", encoding="utf-8", newline="\n") as f:
        f.write('task main() {\n    say("hi")\n}\n\nmain()\n')
    rc, so, se = run([LUMEL, "lint", clean])
    out = norm(so).decode("utf-8", "replace")
    fails += check_fail("lint clean", rc != 0 or "No problems found" not in out, out + se.decode("utf-8", "replace"))

    dirty = os.path.join(OUT, "lint_dirty.lml")
    long_text = "x" * 125
    with open(dirty, "w", encoding="utf-8", newline="\n") as f:
        f.write('make a = 1\t\n')
        f.write('say("trail")   \n')
        f.write('say("%s")\n' % long_text)
        f.write('# TODO finish\n')
        f.write('if a = 1 {\n')
        f.write('    say("open")\n')
    rc, so, se = run([LUMEL, "lint", dirty])
    lout = norm(so).decode("utf-8", "replace")
    fails += check_fail("lint dirty rc", rc == 0, lout)
    for needle in (
        "tab character found. Use spaces.",
        "trailing spaces at the end of the line.",
        "long line (",
        "unfinished note (TODO or FIXME).",
        "single = in a condition. Use == to compare.",
        "braces are not balanced (1).",
        "warning(s) in",
    ):
        fails += check_fail("lint message " + needle, needle not in lout, lout)
    rc, so, se = run([LUMEL, "lint"])
    fails += check_fail("lint without file", rc == 0)

    # new templates
    work = os.path.join(OUT, "newcase")
    shutil.rmtree(work, ignore_errors=True)
    os.makedirs(work, exist_ok=True)
    rc, so, se = run([LUMEL, "new", "hello", "hello_proj"], cwd=work)
    out = norm(so).decode("utf-8", "replace")
    hello_main = os.path.join(work, "hello_proj", "main.lml")
    fails += check_fail("new hello", rc != 0 or not os.path.isfile(hello_main) or "Created" not in out,
                        out + se.decode("utf-8", "replace"))
    if os.path.isfile(hello_main):
        rc, so, se = run([LUMEL, "check", hello_main])
        fails += check_fail("new hello compiles", rc != 0, (so + se).decode("utf-8", "replace"))
        hello_exe = os.path.join(OUT, "new_hello" + EXE_SUFFIX)
        rc, so, se = run([LUMEL, "build", hello_main, "-o", hello_exe])
        fails += check_fail("new hello builds", rc != 0, (so + se).decode("utf-8", "replace")[-600:])
    rc, so, se = run([LUMEL, "new", "hello", "hello_proj"], cwd=work)
    fails += check_fail("new refuses overwrite", rc == 0)
    rc, so, se = run([LUMEL, "new", "cli", "cli_proj"], cwd=work)
    fails += check_fail("new cli", rc != 0 or not os.path.isfile(os.path.join(work, "cli_proj", "main.lml")),
                        se.decode("utf-8", "replace"))
    if os.path.isfile(os.path.join(work, "cli_proj", "main.lml")):
        rc, so, se = run([LUMEL, "check", os.path.join(work, "cli_proj", "main.lml")])
        fails += check_fail("new cli compiles", rc != 0, (so + se).decode("utf-8", "replace"))
    rc, so, se = run([LUMEL, "new", "app", "app_proj"], cwd=work)
    fails += check_fail("new app", rc != 0 or not os.path.isfile(os.path.join(work, "app_proj", "main.lml")) or
                        not os.path.isfile(os.path.join(work, "app_proj", "README.txt")),
                        se.decode("utf-8", "replace"))
    if os.path.isfile(os.path.join(work, "app_proj", "main.lml")):
        rc, so, se = run([LUMEL, "check", os.path.join(work, "app_proj", "main.lml")])
        fails += check_fail("new app compiles", rc != 0, (so + se).decode("utf-8", "replace"))
    rc, so, se = run([LUMEL, "new", "hello", "file.lml"], cwd=work)
    fails += check_fail("new .lml target", rc != 0 or not os.path.isfile(os.path.join(work, "file.lml")),
                        se.decode("utf-8", "replace"))
    rc, so, se = run([LUMEL, "new", "bogus", "bad"], cwd=work)
    fails += check_fail("new unknown template", rc == 0)

    # package manager: add, list, missing, install, import, remove
    pkgwork = os.path.join(OUT, "pkgcase")
    shutil.rmtree(pkgwork, ignore_errors=True)
    pkg_src = os.path.join(pkgwork, "pkg_src")
    os.makedirs(pkg_src, exist_ok=True)
    with open(os.path.join(pkg_src, "main.lml"), "w", encoding="utf-8", newline="\n") as f:
        f.write('task pkg_hello() {\n    return "Hello from package"\n}\n')
    rc, so, se = run([LUMEL, "pkg", "add", "demo", "pkg_src"], cwd=pkgwork)
    out = norm(so).decode("utf-8", "replace")
    manifest = os.path.join(pkgwork, "lumel.json")
    pkg_main = os.path.join(pkgwork, "lumel_packages", "demo", "main.lml")
    fails += check_fail("pkg add", rc != 0 or "Added demo" not in out or not os.path.isfile(manifest) or not os.path.isfile(pkg_main),
                        out + se.decode("utf-8", "replace")[-500:])
    rc, so, se = run([LUMEL, "pkg", "list"], cwd=pkgwork)
    out = norm(so).decode("utf-8", "replace")
    fails += check_fail("pkg list installed", rc != 0 or "demo" not in out or "installed" not in out,
                        out + se.decode("utf-8", "replace")[-300:])
    shutil.rmtree(os.path.join(pkgwork, "lumel_packages", "demo"), ignore_errors=True)
    rc, so, se = run([LUMEL, "pkg", "list"], cwd=pkgwork)
    out = norm(so).decode("utf-8", "replace")
    fails += check_fail("pkg list missing", rc != 0 or "demo" not in out or "missing" not in out,
                        out + se.decode("utf-8", "replace")[-300:])
    rc, so, se = run([LUMEL, "pkg", "install"], cwd=pkgwork)
    out = norm(so).decode("utf-8", "replace")
    fails += check_fail("pkg install", rc != 0 or "Installed 1 package(s)." not in out or not os.path.isfile(pkg_main),
                        out + se.decode("utf-8", "replace")[-500:])
    pkg_app = os.path.join(pkgwork, "main.lml")
    with open(pkg_app, "w", encoding="utf-8", newline="\n") as f:
        f.write('import "demo"\nsay(pkg_hello())\n')
    pkg_exe = os.path.join(OUT, "pkg_app" + EXE_SUFFIX)
    rc, so, se = run([LUMEL, "build", pkg_app, "-o", pkg_exe], cwd=pkgwork)
    fails += check_fail("pkg app build", rc != 0, (so + se).decode("utf-8", "replace")[-600:])
    if rc == 0 and os.path.isfile(pkg_exe):
        rc, so, se = run([pkg_exe])
        fails += check_fail("pkg app run", rc != 0 or norm(so) != b"Hello from package\n",
                            "rc=%d out=%r err=%r" % (rc, so, se[-300:]))
    rc, so, se = run([LUMEL, "pkg", "remove", "demo"], cwd=pkgwork)
    out = norm(so).decode("utf-8", "replace")
    fails += check_fail("pkg remove", rc != 0 or "Removed demo." not in out or os.path.exists(os.path.join(pkgwork, "lumel_packages", "demo")),
                        out + se.decode("utf-8", "replace")[-300:])
    rc, so, se = run([LUMEL, "pkg", "list"], cwd=pkgwork)
    out = norm(so).decode("utf-8", "replace")
    fails += check_fail("pkg list empty", rc != 0 or "No packages." not in out, out + se.decode("utf-8", "replace")[-300:])

    # GUI build: the engine mode prints the page protocol
    gui_src = os.path.join(OUT, "gui_case.lml")
    gui_exe = os.path.join(OUT, "gui_case" + EXE_SUFFIX)
    with open(gui_src, "w", encoding="utf-8", newline="\n") as f:
        f.write('window_title("Test window")\nwindow_show("<h1>Hello GUI</h1>")\n')
    rc, so, se = run([LUMEL, "build", gui_src, "-o", gui_exe, "--gui"])
    fails += check_fail("gui build", rc != 0 or not os.path.isfile(gui_exe),
                        (so + se).decode("utf-8", "replace")[-600:])
    if rc == 0 and os.path.isfile(gui_exe):
        rc, so, se = run([gui_exe, "--lumel-gui-engine"])
        lines = norm(so).decode("utf-8", "replace").splitlines()
        page_html = ""
        for line in lines:
            if line.startswith("PAGE "):
                try:
                    page_html = base64.b64decode(line[5:]).decode("utf-8", "replace")
                except Exception:
                    page_html = ""
        fails += check_fail("gui engine output", rc != 0 or "TITLE Test window" not in lines or page_html != "<h1>Hello GUI</h1>",
                            "rc=%d out=%r err=%r" % (rc, so, se[-300:]))

    # repl
    rc, so, se = run([LUMEL, "repl"], stdin=b'1 + 2\nsay("repl works")\n')
    out = norm(so + se).decode("utf-8", "replace")
    fails += check_fail("repl", rc != 0 or "3" not in out or "repl works" not in out or "Lumel 2.0.0" not in out,
                        out[-500:])
    return 1 if fails else 0


def main():
    if not os.path.exists(LUMEL):
        print("missing %s - build it first" % LUMEL)
        return 1
    p1, f1 = run_suite(os.path.join(ROOT, "tests2"), "")
    p2, f2 = run_suite(os.path.join(ROOT, "tests"), "legacy_")
    fs = run_stdlib_imports()
    fc = run_cli_checks()
    print("new tests: %d passed, %d failed" % (p1, f1))
    print("legacy tests: %d passed, %d failed" % (p2, f2))
    print("stdlib imports: %s" % ("ok" if fs == 0 else "FAILED"))
    print("cli checks: %s" % ("ok" if fc == 0 else "FAILED"))
    return 0 if f1 + f2 + fs + fc == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
