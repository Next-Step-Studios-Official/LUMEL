#!/usr/bin/env python3
"""Test the --setup wizard engine protocol against a payload directory.

The test uses LUMEL_SETUP_TEST=1 so the engine skips real shortcuts, PATH
changes, and editor extension installs. It still copies the app, narration,
compiler, VSIX, examples, and docs into a temporary install folder.

Usage:
  python3 tools/test_setup.py --engine path/to/LumelLearnEngine --payload path/to/payload --install-dir temp/install
On macOS pass --platform macos so the app bundle layout is checked.
"""
import argparse
import base64
import os
import shutil
import subprocess
import sys
import urllib.parse
from pathlib import Path


def find_payload(engine):
    """Find the setup payload from the engine path, like the app does."""
    base = Path(engine).resolve().parent
    candidates = [
        base / "payload",
        base / "share" / "lumel-setup",
        base / "Resources" / "payload",
        base.parent / "share" / "lumel-setup",
        base.parent / "Resources" / "payload",
        base.parent.parent / "share" / "lumel-setup",
        base.parent.parent / "Resources" / "payload",
    ]
    for c in candidates:
        if (c / "app").exists():
            return c
    return None


class SetupEngine:
    def __init__(self, engine, payload, install, home, test_mode=True):
        env = dict(os.environ)
        if test_mode:
            env["LUMEL_SETUP_TEST"] = "1"
        else:
            env.pop("LUMEL_SETUP_TEST", None)
        env["HOME"] = str(home)
        cmd = [str(engine), "--setup", "--install-dir", str(install)]
        if payload is not None:
            cmd[2:2] = ["--payload-dir", str(payload)]
        self.p = subprocess.Popen(
            cmd,
            stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE, env=env,
        )
        self.html = self.read_page()

    def read_page(self):
        while True:
            line = self.p.stdout.readline()
            if not line:
                err = self.p.stderr.read().decode("utf-8", "replace")
                raise AssertionError("setup engine closed early: " + err[:500])
            s = line.decode("utf-8", "replace").strip()
            if s.startswith("PAGE "):
                return base64.b64decode(s[5:]).decode("utf-8", "replace")

    def nav(self, path):
        self.p.stdin.write(("NAV|" + path + "\n").encode("utf-8"))
        self.p.stdin.flush()
        self.html = self.read_page()
        return self.html

    def post(self, path, data):
        body = urllib.parse.urlencode(data)
        self.p.stdin.write(("POST|" + path + "|" + body + "\n").encode("utf-8"))
        self.p.stdin.flush()
        self.html = self.read_page()
        return self.html

    def quit(self):
        self.p.stdin.write(b"POST|/setup/quit|\n")
        self.p.stdin.flush()
        self.p.wait(timeout=10)
        err = self.p.stderr.read().decode("utf-8", "replace")
        assert self.p.returncode == 0, f"setup exit {self.p.returncode}: {err[:400]}"

    def kill(self):
        try:
            self.p.kill()
        except Exception:
            pass


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--engine", required=True)
    ap.add_argument("--payload", default="")
    ap.add_argument("--install-dir", required=True)
    ap.add_argument("--platform", default="")
    args = ap.parse_args()
    engine = Path(args.engine).resolve()
    install = Path(args.install_dir).resolve()
    home = install.parent / "setup_home"
    shutil.rmtree(install, ignore_errors=True)
    shutil.rmtree(home, ignore_errors=True)
    home.mkdir(parents=True, exist_ok=True)
    payload = None
    if args.payload:
        payload = Path(args.payload).resolve()
        if not (payload / "app").exists():
            raise AssertionError("payload app folder not found under " + str(payload))
    else:
        found = find_payload(engine)
        if found is None:
            raise AssertionError("payload app folder not found near engine " + str(engine))

    is_mac = args.platform == "macos" or ".app/contents/macos" in str(engine).lower()
    e = SetupEngine(engine, payload, install, home)
    try:
        assert "Welcome to LUMEL Learn" in e.html and "2.0.0" in e.html, "welcome page missing or version not 2.0.0"
        assert "action='/setup/step'" not in e.html
        h = e.nav("/setup/terms")
        assert "Terms of Service" in h and "name='accept'" in h and "terms-box" in h
        h = e.post("/setup/terms", {})
        assert "must accept the terms" in h, "terms were accepted without a check"
        h = e.post("/setup/terms", {"accept": "yes"})
        assert "Folder and options" in h and "Add lumel to PATH" in h
        h = e.post("/setup/options", {"dir": str(install), "opt_path": "yes", "opt_shortcut": "yes", "opt_ext": "yes"})
        assert "Installing LUMEL Learn" in h and "Step 1 of 6" in h
        for step in range(6):
            h = e.post("/setup/step", {"step": str(step)})
            if step < 5:
                assert f"Step {step + 2} of 6" in h, f"progress step {step} bad"
            else:
                assert "LUMEL Learn is ready" in h, "finish page missing"
        assert "Test mode" in h, "test mode log line missing"
        if is_mac:
            macos = install / "Contents" / "MacOS"
            host = macos / "LumelLearn"
            engine_dest = macos / "runtime" / "LumelLearnEngine"
            assert (install / "Contents" / "Info.plist").exists(), "Info.plist missing"
            compiler = macos / "bin" / "lumel"
            vsix = macos / "editors" / "lumel-2.0.0.vsix"
            docs = install / "Contents" / "Resources"
            examples = docs / "examples"
            audio = macos / "audio"
            assert (docs / "AppIcon.icns").exists(), "macOS app icon missing"
        else:
            exe = ".exe" if os.name == "nt" else ""
            host = install / ("LumelLearn" + exe)
            engine_dest = install / "runtime" / ("LumelLearnEngine" + exe)
            compiler = install / "bin" / ("lumel" + exe)
            vsix = install / "editors" / "lumel-2.0.0.vsix"
            docs = install / "docs"
            examples = install / "examples"
            audio = install / "audio"
            assert not (install / "app").exists(), "old app subfolder should not be created"
            assert (install / "icon" / "lumel-learn.png").exists(), "app icon missing"
        assert host.exists(), "host binary not installed: " + str(host)
        assert engine_dest.exists(), "engine binary not installed in runtime: " + str(engine_dest)
        mp3s = list(audio.glob("*.mp3"))
        assert len(mp3s) == 240, f"expected 240 mp3 audio files, got {len(mp3s)}"
        assert not list(audio.glob("*.wav")), "old WAV audio files should not be installed"
        assert compiler.exists(), "compiler not installed: " + str(compiler)
        assert vsix.exists(), "vsix not installed: " + str(vsix)
        assert (docs / "README.md").exists() and (docs / "TERMS_OF_SERVICE.md").exists(), "docs not installed"
        assert (docs / "INSTALL.txt").exists() and (docs / "UNSIGNED.txt").exists(), "install and unsigned guide missing"
        assert len(list(examples.glob("*.lml"))) >= 9, "example programs missing"
        print("ok setup wizard: welcome, terms, options, 6 progress steps, finish, one LUMEL folder, 240 mp3, runtime engine, examples, compiler, vsix")
        e.quit()
    except Exception:
        e.kill()
        raise

    # Decline path must not change files.
    e2 = SetupEngine(engine, payload, install, home)
    try:
        h = e2.nav("/setup/decline")
        assert "Setup stopped" in h and "No files were changed" in h
        e2.quit()
        print("ok setup decline stops with no changes")
    except Exception:
        e2.kill()
        raise
    print("setup protocol test passed")


if __name__ == "__main__":
    try:
        main()
    except AssertionError as exc:
        print("SETUP TEST FAILED:", exc)
        sys.exit(1)
