#!/usr/bin/env python3
"""Create the offline narration scripts and audio for all Lumel Learn lessons.

The audio is generated on Windows with the built-in SAPI voices. The WAV files
are saved in assets/audio/ and play in the app window with no network.

Run from the repo root or anywhere:
    python tools/make_narration.py [--limit N] [--words 165]
"""
import argparse
import json
import re
import subprocess
import sys
import wave
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import check_content  # noqa: E402


def clean_text(s):
    s = s.replace("`", '"')
    s = s.replace("&", " and ")
    s = s.replace("||", " ")
    s = re.sub(r"[*_#<>{}|~^]+", " ", s)
    s = re.sub(r"\s+", " ", s)
    return s.strip()


def lesson_sentences(records, lesson):
    lid = lesson["a"]
    title = clean_text(lesson["c"])
    unit = lesson["b"]
    rows = [r for r in records if r["ctx"] == lid]
    title = re.sub(r"[.?!]+$", "", title)
    parts = ["Lesson: " + title + ".", "Unit " + unit + ". "]
    for r in rows:
        k = r["kind"]
        if k in ("H", "I", "P", "K"):
            text = clean_text(r["a"])
            if not text:
                continue
            if not text.endswith((".", "!", "?")):
                text += "."
            parts.append(text)
        elif k == "SLIDE":
            text = clean_text(r["a"] + ". " + r["b"])
            if text and not text.endswith((".", "!", "?")):
                text += "."
            parts.append(text)
        elif k == "PR":
            text = clean_text("Practice: " + r["a"])
            if not text.endswith((".", "!", "?")):
                text += "."
            parts.append(text)
    parts.append("Open the lesson in Lumel Learn to try the practice and the quiz.")
    return " ".join(parts)


def limit_words(sentences, budget):
    words = sentences.split()
    if len(words) <= budget:
        return sentences
    out = []
    count = 0
    for w in words:
        out.append(w)
        count += 1
        if count >= budget:
            break
    text = " ".join(out)
    if not text.endswith((".", "!", "?")):
        text = text.rstrip(",;:") + "."
    return text


PS_SCRIPT = r'''
param(
  [Parameter(Mandatory=$true)][string]$ListPath,
  [Parameter(Mandatory=$true)][string]$OutDir
)
Add-Type -AssemblyName System.Speech
$ErrorActionPreference = 'Stop'
if (-not (Test-Path $OutDir)) { New-Item -ItemType Directory -Force $OutDir | Out-Null }
$items = Get-Content -Raw -Encoding UTF8 $ListPath | ConvertFrom-Json
$synth = New-Object System.Speech.Synthesis.SpeechSynthesizer
$voices = $synth.GetInstalledVoices() | ForEach-Object { $_.VoiceInfo.Name }
Write-Host ("voices: " + ($voices -join ', '))
if ($voices -contains 'Microsoft Zira Desktop') {
  $synth.SelectVoice('Microsoft Zira Desktop')
} elseif ($voices -contains 'Microsoft David Desktop') {
  $synth.SelectVoice('Microsoft David Desktop')
}
$synth.Rate = 0
$synth.Volume = 100
$fmt = New-Object System.Speech.AudioFormat.SpeechAudioFormatInfo(22050, [System.Speech.AudioFormat.AudioBitsPerSample]::Sixteen, [System.Speech.AudioFormat.AudioChannel]::Mono)
$done = 0
foreach ($it in $items) {
  $path = Join-Path $OutDir ($it.id + '.wav')
  if ($it.skip -and (Test-Path $path)) { continue }
  $synth.SetOutputToWaveFile($path, $fmt)
  $synth.Speak($it.text)
  $synth.SetOutputToNull()
  $done++
  if ($done % 5 -eq 0) { Write-Host ("made " + $done + " of " + $items.Count) }
}
$synth.Dispose()
Write-Host ("done " + $done + " files")
'''


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--limit", type=int, default=0)
    ap.add_argument("--words", type=int, default=165)
    ap.add_argument("--only", default="")
    args = ap.parse_args()
    records = check_content.load_rows()
    lessons = [r for r in records if r["kind"] == "L"]
    out_dir = ROOT / "assets" / "audio"
    text_dir = ROOT / "assets" / "narration_text"
    out_dir.mkdir(parents=True, exist_ok=True)
    text_dir.mkdir(parents=True, exist_ok=True)
    items = []
    for l in lessons:
        if args.only and l["a"] != args.only:
            continue
        script = limit_words(lesson_sentences(records, l), args.words)
        (text_dir / (l["a"] + ".txt")).write_text(script + "\n", encoding="utf-8")
        items.append({"id": l["a"], "text": script, "skip": l["a"] == args.only and False})
        if args.limit and len(items) >= args.limit:
            break
    build = ROOT / "build_test"
    build.mkdir(parents=True, exist_ok=True)
    list_path = build / "narration_list.json"
    list_path.write_text(json.dumps(items, ensure_ascii=False), encoding="utf-8")
    ps_path = build / "make_narration.ps1"
    ps_path.write_text(PS_SCRIPT, encoding="utf-8")
    if args.only or args.limit:
        print("wrote scripts for", len(items), "lessons")
    r = subprocess.run(
        ["powershell.exe", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", str(ps_path),
         "-ListPath", str(list_path), "-OutDir", str(out_dir)],
        text=True, capture_output=True,
    )
    print(r.stdout[-2000:])
    if r.returncode != 0:
        print(r.stderr[-2000:])
        return r.returncode
    total = 0
    seconds = 0.0
    made = 0
    for l in lessons:
        p = out_dir / (l["a"] + ".wav")
        if p.exists():
            made += 1
            total += p.stat().st_size
            try:
                with wave.open(str(p), "rb") as w:
                    seconds += w.getnframes() / float(w.getframerate())
            except Exception:
                pass
    print("wav files:", made, "total MB:", round(total / 1048576.0, 2), "minutes:", round(seconds / 60.0, 1))
    return 0


if __name__ == "__main__":
    sys.exit(main())
