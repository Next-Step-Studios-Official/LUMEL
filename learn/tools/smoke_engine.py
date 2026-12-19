#!/usr/bin/env python3
"""Smoke test the Lumel Learn engine over the window protocol (no GUI needed).

Usage:
  python3 tools/smoke_engine.py --engine path/to/LumelLearnEngine \
      --assets-dir path/to/assets --data-dir temp/data
"""
import argparse
import base64
import shutil
import subprocess
import sys
from pathlib import Path


class Engine:
    def __init__(self, engine, data, assets):
        data = Path(data)
        shutil.rmtree(data, ignore_errors=True)
        data.mkdir(parents=True, exist_ok=True)
        self.data = data
        self.assets = Path(assets)
        self.p = subprocess.Popen(
            [str(engine), "--data-dir", str(data), "--assets-dir", str(assets)],
            stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
        )

    def read_msg(self):
        while True:
            line = self.p.stdout.readline()
            if not line:
                err = self.p.stderr.read().decode("utf-8", "replace")
                raise AssertionError("engine closed early: " + err[:500])
            s = line.decode("utf-8", "replace").strip()
            if s.startswith("TITLE "):
                continue
            if s.startswith("PAGE "):
                return ("PAGE", base64.b64decode(s[5:]).decode("utf-8", "replace"))
            return (s.split(" ", 1)[0], s.split(" ", 1)[1] if " " in s else "")

    def send_raw(self, msg):
        self.p.stdin.write((msg + "\n").encode("utf-8"))
        self.p.stdin.flush()

    def send(self, msg):
        raw = "EVT " + base64.b64encode(msg.encode("utf-8")).decode("ascii") + "\n"
        self.p.stdin.write(raw.encode("utf-8"))
        self.p.stdin.flush()

    def page(self, label, needle=None, absent=None):
        kind, body = self.read_msg()
        assert kind == "PAGE", f"{label}: expected PAGE, got {kind} {body[:200]}"
        if needle:
            assert needle in body, f"{label}: missing {needle!r} (page {len(body)} bytes)"
        if absent:
            assert absent not in body, f"{label}: found unwanted {absent!r}"
        return body

    def close(self):
        try:
            self.p.stdin.close()
        except Exception:
            pass
        try:
            self.p.wait(timeout=10)
        except Exception:
            self.p.kill()
        err = self.p.stderr.read().decode("utf-8", "replace")
        assert self.p.returncode == 0, f"engine exit {self.p.returncode}: {err[:500]}"
        assert err.strip() == "", "engine stderr was not empty: " + err[:500]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--engine", required=True)
    ap.add_argument("--assets-dir", required=True)
    ap.add_argument("--data-dir", required=True)
    args = ap.parse_args()
    e = Engine(args.engine, args.data_dir, args.assets_dir)
    try:
        body = e.page("home", "Lumel Learn")
        assert "Music Studio" in body and "Word Lab" in body
        assert "of 60 lessons" in body and "of 12 projects" in body, "course counts are not 60/12"
        e.send("NAV|/lesson/u1l1")
        e.page("lesson u1l1", "What is Lumel?")
        e.send("NAV|/lesson/u7l1")
        e.page("slide lesson", "anim-slide")
        e.send("POST|/quiz|lesson=u1l1&q1=1&q2=say&q3=1")
        e.page("quiz pass", "All answers are correct.")
        assert (e.data / "progress.txt").exists(), "progress file missing"
        e.send("NAV|/studio")
        b = e.page("studio", "First Beat")
        assert "id='songText'" in b, "studio editor missing"
        e.send("POST|/studio/save|name=smoke+song&song=tempo%3A+100%0Adrums%3A+bd+hh+sd+hh%0Awords%3A+hello+lumel")
        e.page("studio save", "Song saved in your songs folder.")
        assert (e.data / "songs" / "smoke_song.song").exists(), "song text file missing"
        e.send("NAV|/studio?song=smoke_song")
        e.page("studio open song", "hello lumel")
        e.send("NAV|/words")
        e.page("word lab", "Word Lab")
        e.send("POST|/words|kind=rap&topic=code&mood=calm&lines=4")
        e.page("word rap", "A calm rap about code.")
        e.send("POST|/studio/words|text=hello+world+from+word+lab")
        e.page("words to studio", "hello world from word lab")
        for path, needle in [("/review", "Review key points"), ("/glossary", "Glossary"),
                             ("/reference", "Code reference"), ("/certificate", "Certificate"),
                             ("/projects", "Mini projects"), ("/help", "Help and settings")]:
            e.send("NAV|" + path)
            e.page(path, needle)
        # Narration event: installed audio gives AUDIO, missing gives a TOAST.
        e.send("AUDIO|u1l1")
        kind, body = e.read_msg()
        wav = Path(args.assets_dir) / "audio" / "u1l1.wav"
        if wav.exists():
            assert kind == "AUDIO" and "audio/wav" in body and "u1l1.wav" in body, f"audio event bad: {kind} {body[:160]}"
        else:
            assert kind == "TOAST", f"missing audio expected TOAST, got {kind} {body[:100]}"
        e.send("STOPAUDIO|")
        kind, _ = e.read_msg()
        assert kind == "STOPAUDIO", f"stop audio expected STOPAUDIO, got {kind}"
        e.send("POST|/studio/delete|name=smoke_song")
        e.page("studio delete", "Song deleted.")
        assert not (e.data / "songs" / "smoke_song.song").exists()
        e.send("POST|/quit|")
    finally:
        e.close()
    print("engine smoke test passed")


if __name__ == "__main__":
    try:
        main()
    except AssertionError as exc:
        print("ENGINE SMOKE FAILED:", exc)
        sys.exit(1)
