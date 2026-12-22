#!/usr/bin/env python3
"""Test the real Linux setup finalize steps with a temporary HOME.

The engine must be in its AppImage layout (usr/bin/runtime/LumelLearnEngine)
so it finds the setup payload on its own. Nothing outside the temporary
folder is changed.
"""
import argparse
import os
import shutil
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import test_setup


def run_setup(engine, install, home, options):
    shutil.rmtree(install, ignore_errors=True)
    e = test_setup.SetupEngine(engine, None, install, home, test_mode=False)
    try:
        h = e.nav("/setup/terms")
        assert "Terms of Service" in h, "terms page missing"
        e.post("/setup/terms", {"accept": "yes"})
        e.post("/setup/options", {"dir": str(install), **options})
        h = ""
        for step in range(6):
            h = e.post("/setup/step", {"step": str(step)})
        assert "LUMEL Learn is ready" in h, "finish page missing: " + h[:300]
        assert "file copies failed" not in h, "setup reported copy errors"
        e.quit()
        return h
    except Exception:
        e.kill()
        raise


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--engine", required=True)
    ap.add_argument("--install-dir", required=True)
    args = ap.parse_args()
    engine = Path(args.engine).resolve()
    install = Path(args.install_dir).resolve()
    home = install.parent / "real_home"
    shutil.rmtree(home, ignore_errors=True)
    share = home / ".local" / "share"
    (share / "lumel-learn").mkdir(parents=True)
    (share / "lumel-learn" / "old.txt").write_text("old", encoding="utf-8")
    (home / ".lumel" / "bin").mkdir(parents=True)
    (home / ".lumel" / "bin" / "old.txt").write_text("old", encoding="utf-8")
    (home / "Desktop").mkdir(parents=True)
    custom_desk = home / "My Desk"
    custom_desk.mkdir(parents=True)
    (home / ".config").mkdir(parents=True)
    (home / ".config" / "user-dirs.dirs").write_text(
        'XDG_DESKTOP_DIR="$HOME/My Desk"\n', encoding="utf-8"
    )
    (home / ".bashrc").write_text("# existing\n", encoding="utf-8")

    run_setup(engine, install, home, {"opt_path": "yes", "opt_shortcut": "yes"})
    assert not (share / "lumel-learn").exists(), "old lumel-learn folder was not removed"
    assert not (home / ".lumel").exists(), "old ~/.lumel folder was not removed"
    menu = share / "applications" / "lumel-learn.desktop"
    assert menu.exists(), "app menu shortcut missing"
    assert os.access(menu, os.X_OK), "app menu shortcut is not executable"
    entry = menu.read_text(encoding="utf-8")
    exec_path = str(install / "LumelLearn")
    for old, new in [("\\", "\\\\"), ('"', '\\"'), ("`", "\\`"), ("$", "\\$")]:
        exec_path = exec_path.replace(old, new)
    for token in [
        "Categories=Education;Development;",
        "StartupNotify=true",
        "StartupWMClass=LumelLearn",
        "MimeType=text/x-lumel;",
        'Exec="' + exec_path + '" %f',
    ]:
        assert token in entry, "desktop entry missing " + token
    assert (share / "mime" / "packages" / "lumel.xml").exists(), "MIME entry file missing"
    desk = custom_desk / "LUMEL Learn.desktop"
    assert desk.exists(), "desktop shortcut missing from XDG desktop folder"
    assert os.access(desk, os.X_OK), "desktop shortcut is not executable"
    assert not (home / "Desktop" / "LUMEL Learn.desktop").exists(), "desktop shortcut used hard-coded ~/Desktop"
    lumel = home / ".local" / "bin" / "lumel"
    assert lumel.exists() and os.access(lumel, os.X_OK), "lumel is not linked in ~/.local/bin"
    for rc in [".profile", ".bashrc", ".zshrc"]:
        assert ".local/bin" in (home / rc).read_text(encoding="utf-8"), rc + " missing PATH line"

    # No shortcuts and no PATH: MIME entry and app menu entry must still work,
    # and a desktop folder set to $HOME/ must not get a stray shortcut.
    home2 = install.parent / "real_home2"
    install2 = install.parent / "install2"
    shutil.rmtree(home2, ignore_errors=True)
    shutil.rmtree(install2, ignore_errors=True)
    (home2 / ".config").mkdir(parents=True)
    (home2 / ".config" / "user-dirs.dirs").write_text(
        'XDG_DESKTOP_DIR="$HOME/"\n', encoding="utf-8"
    )
    run_setup(engine, install2, home2, {})
    menu2 = home2 / ".local" / "share" / "applications" / "lumel-learn.desktop"
    assert menu2.exists(), "app menu entry depends on shortcut option"
    assert (home2 / ".local" / "share" / "mime" / "packages" / "lumel.xml").exists(), "MIME entry depends on shortcut option"
    assert not (home2 / "LUMEL Learn.desktop").exists(), "shortcut written to home folder"
    assert not (home2 / ".local" / "bin" / "lumel").exists(), "PATH option was not honored"
    assert not (home2 / ".profile").exists(), "PATH line was written without option"
    print("ok Linux finalize: old folders removed, XDG desktop shortcut, MIME entry, PATH lines, no-shortcut case")


if __name__ == "__main__":
    try:
        main()
    except AssertionError as exc:
        print("LINUX FINALIZE TEST FAILED:", exc, file=sys.stderr)
        sys.exit(1)
