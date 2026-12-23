#!/usr/bin/env python3
"""Test the macOS setup finalize steps with a fake .app path on POSIX.

The test uses a Linux/POSIX engine copied into a folder whose path contains
".app/Contents/MacOS" so the engine selects the macOS layout and finalize
steps. Nothing outside the temporary folder is changed. Run this on Linux CI
or another POSIX system with a system `ln` command.
"""
import argparse
import os
import shutil
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import test_setup

EXAMPLES = [
    "01_hello.lml", "02_name_greeter.lml", "03_fizzbuzz.lml",
    "04_times_table.lml", "05_word_stats.lml", "06_todo_list.lml",
    "07_temperature_table.lml", "08_dice_stats.lml", "09_savings_plan.lml",
]


def main():
    if os.name == "nt":
        print("skip macOS finalize test on Windows")
        return
    ap = argparse.ArgumentParser()
    ap.add_argument("--engine", required=True)
    ap.add_argument("--install-dir", required=True)
    args = ap.parse_args()
    base = Path(args.install_dir).resolve()
    shutil.rmtree(base, ignore_errors=True)
    engine_src = Path(args.engine).resolve()
    work = base / "fake"
    home = work / "home"
    install = work / "LUMEL Apps" / "LUMEL Learn.app"
    engine = work / "LUMEL Learn Setup.app" / "Contents" / "MacOS" / "runtime" / "LumelLearnEngine"
    engine.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(engine_src, engine)
    os.chmod(engine, 0o755)

    payload = work / "payload"
    for rel in [
        "app/LumelLearn", "app/runtime/LumelLearnEngine", "app/Info.plist",
        "app/AppIcon.icns", "bin/lumel", "editors/lumel-2.0.0.vsix",
        "docs/README.md", "docs/LICENSE", "docs/NOTICE.txt",
        "docs/TERMS_OF_SERVICE.md", "docs/RELEASE_NOTES.md",
        "docs/INSTALL.txt", "docs/UNSIGNED.txt",
    ]:
        p = payload / rel
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_text("test\n", encoding="utf-8")
    for fn in EXAMPLES:
        p = payload / "examples" / fn
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_text("say 1\n", encoding="utf-8")
    audio = payload / "app" / "audio"
    audio.mkdir(parents=True, exist_ok=True)
    for u in range(1, 25):
        for l in range(1, 11):
            (audio / ("u" + str(u) + "l" + str(l) + ".mp3")).write_bytes(b"")

    home.mkdir(parents=True)
    (home / ".lumel" / "old").mkdir(parents=True)
    (home / ".lumel" / "old" / "x").write_text("old", encoding="utf-8")
    (home / ".zshrc").write_text("# existing\n", encoding="utf-8")

    e = test_setup.SetupEngine(engine, payload, install, home, test_mode=False)
    try:
        h = e.nav("/setup/terms")
        assert "Terms of Service" in h, "terms page missing"
        h = e.post("/setup/terms", {"accept": "yes"})
        assert "Add LUMEL Learn to ~/Applications" in h, "macOS shortcut option label missing"
        h = e.post("/setup/options", {"dir": str(install), "opt_path": "yes", "opt_shortcut": "yes"})
        assert "Installing LUMEL Learn" in h, "progress page missing"
        h = ""
        for step in range(6):
            h = e.post("/setup/step", {"step": str(step)})
        assert "LUMEL Learn is ready" in h, "finish page missing: " + h[:400]
        assert "file copies failed" not in h, "setup reported copy errors"
        assert not (home / ".lumel").exists(), "old ~/.lumel folder was not removed"
        assert (install / "Contents" / "Info.plist").exists(), "Info.plist missing"
        assert (install / "Contents" / "MacOS" / "runtime" / "LumelLearnEngine").exists(), "engine missing"
        link = home / "Applications" / "LUMEL Learn.app"
        assert link.is_symlink() and link.resolve() == install.resolve(), "macOS Applications shortcut missing"
        bindir = install / "Contents" / "MacOS" / "bin"
        line = 'export PATH="' + str(bindir) + ':$PATH"'
        for rc in [".zshrc", ".bash_profile", ".profile"]:
            txt = (home / rc).read_text(encoding="utf-8")
            assert line in txt, (
                rc + " missing exact PATH line. Got " + repr(txt)
                + " entries " + repr(sorted(p.name for p in home.iterdir()))
            )
        assert "Finder Open With" in h, "Finder Open With note missing from finish log"
        e.quit()
        print("ok macOS finalize (simulated path layout): shortcut, PATH lines, old folder cleanup")
    except Exception:
        e.kill()
        raise


if __name__ == "__main__":
    try:
        main()
    except AssertionError as exc:
        print("MACOS FINALIZE TEST FAILED:", exc, file=sys.stderr)
        sys.exit(1)
