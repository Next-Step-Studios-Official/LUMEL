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


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--engine", required=True)
    ap.add_argument("--install-dir", required=True)
    args = ap.parse_args()
    engine = Path(args.engine).resolve()
    install = Path(args.install_dir).resolve()
    home = install.parent / "real_home"
    shutil.rmtree(install, ignore_errors=True)
    shutil.rmtree(home, ignore_errors=True)
    share = home / ".local" / "share"
    (share / "lumel-learn").mkdir(parents=True)
    (share / "lumel-learn" / "old.txt").write_text("old", encoding="utf-8")
    (home / ".lumel" / "bin").mkdir(parents=True)
    (home / ".lumel" / "bin" / "old.txt").write_text("old", encoding="utf-8")
    (home / "Desktop").mkdir(parents=True)
    (home / ".bashrc").write_text("# existing\n", encoding="utf-8")

    e = test_setup.SetupEngine(engine, None, install, home, test_mode=False)
    try:
        h = e.nav("/setup/terms")
        assert "Terms of Service" in h, "terms page missing"
        e.post("/setup/terms", {"accept": "yes"})
        e.post("/setup/options", {"dir": str(install), "opt_path": "yes", "opt_shortcut": "yes"})
        h = ""
        for step in range(6):
            h = e.post("/setup/step", {"step": str(step)})
        assert "LUMEL Learn is ready" in h, "finish page missing: " + h[:300]
        assert "file copies failed" not in h, "setup reported copy errors"
        assert not (share / "lumel-learn").exists(), "old lumel-learn folder was not removed"
        assert not (home / ".lumel").exists(), "old ~/.lumel folder was not removed"
        menu = share / "applications" / "lumel-learn.desktop"
        assert menu.exists(), "app menu shortcut missing"
        assert os.access(menu, os.X_OK), "app menu shortcut is not executable"
        assert (share / "mime" / "packages" / "lumel.xml").exists(), "MIME entry file missing"
        desk = home / "Desktop" / "LUMEL Learn.desktop"
        assert desk.exists(), "desktop shortcut missing"
        assert os.access(desk, os.X_OK), "desktop shortcut is not executable"
        lumel = home / ".local" / "bin" / "lumel"
        assert lumel.exists() and os.access(lumel, os.X_OK), "lumel is not linked in ~/.local/bin"
        for rc in [".profile", ".bashrc", ".zshrc"]:
            assert ".local/bin" in (home / rc).read_text(encoding="utf-8"), rc + " missing PATH line"
        e.quit()
        print("ok Linux finalize: old folders removed, executable shortcuts, MIME entry, PATH lines")
    except Exception:
        e.kill()
        raise


if __name__ == "__main__":
    try:
        main()
    except AssertionError as exc:
        print("LINUX FINALIZE TEST FAILED:", exc, file=sys.stderr)
        sys.exit(1)
