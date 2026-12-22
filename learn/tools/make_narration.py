#!/usr/bin/env python3
"""Create the offline narration scripts and audio for all Lumel Learn lessons.

Lesson scripts are saved in the shared repo folder assets/narration_text/. On
Windows, the built-in SAPI voices make WAV files in build/narration_wav/, and
ffmpeg converts them to small MP3 files in assets/audio/ that play in the app
window with no network. The WAV files are removed after a full run.

Run from the repo root or anywhere:
    python learn/tools/make_narration.py [--only u1l1] [--encode-only] [--speech-only]
"""
import argparse
import json
import re
import shutil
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
  if ($done % 10 -eq 0) { Write-Host ("made " + $done + " of " + $items.Count) }
}
$synth.Dispose()
Write-Host ("done " + $done + " files")
'''


def find_ffmpeg():
    cands = []
    if shutil.which("ffmpeg"):
        cands.append(shutil.which("ffmpeg"))
    cands += [str(ROOT / "build" / "tools" / "ffmpeg.exe"),
              str(ROOT / "build" / "tools" / "ffmpeg"),
              r"C:\Users\Panda\AppData\Local\Temp\ffmpeg_portable\ffmpeg.exe"]
    for c in cands:
        if c and Path(c).exists():
            return c
    raise AssertionError("ffmpeg not found. Install ffmpeg, set FFMPEG, or put ffmpeg.exe on PATH.")


def encode_all(items, wav_dir, out_dir, ffmpeg):
    done = 0
    for it in items:
        wav = wav_dir / (it["id"] + ".wav")
        mp3 = out_dir / (it["id"] + ".mp3")
        if not wav.exists():
            raise AssertionError("Missing WAV: " + str(wav))
        if mp3.exists() and mp3.stat().st_mtime >= wav.stat().st_mtime and mp3.stat().st_size > 1000:
            done += 1
            continue
        r = subprocess.run([ffmpeg, "-y", "-hide_banner", "-loglevel", "error", "-i", str(wav),
                            "-ac", "1", "-ar", "22050", "-codec:a", "libmp3lame", "-b:a", "96k", str(mp3)],
                           capture_output=True, text=True)
        if r.returncode != 0 or not mp3.exists():
            raise AssertionError("ffmpeg failed for %s: %s" % (it["id"], (r.stderr or "")[-400:]))
        done += 1
        if done % 20 == 0:
            print("encoded", done, "of", len(items), flush=True)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--only", default="")
    ap.add_argument("--words", type=int, default=185)
    ap.add_argument("--encode-only", action="store_true")
    ap.add_argument("--speech-only", action="store_true")
    ap.add_argument("--keep-wav", action="store_true")
    args = ap.parse_args()
    records = check_content.load_rows()
    lessons = [r for r in records if r["kind"] == "L"]
    repo_root = ROOT.parent
    out_dir = repo_root / "assets" / "audio"
    text_dir = repo_root / "assets" / "narration_text"
    wav_dir = repo_root / "build" / "narration_wav"
    out_dir.mkdir(parents=True, exist_ok=True)
    text_dir.mkdir(parents=True, exist_ok=True)
    wav_dir.mkdir(parents=True, exist_ok=True)
    items = []
    for l in lessons:
        if args.only and l["a"] != args.only:
            continue
        script = limit_words(lesson_sentences(records, l), args.words)
        (text_dir / (l["a"] + ".txt")).write_text(script + "\n", encoding="utf-8")
        wav = wav_dir / (l["a"] + ".wav")
        items.append({"id": l["a"], "text": script, "skip": wav.exists() and wav.stat().st_size > 1000})
    build = repo_root / "build"
    build.mkdir(parents=True, exist_ok=True)
    list_path = build / "narration_list.json"
    list_path.write_text(json.dumps(items, ensure_ascii=False), encoding="utf-8")
    ps_path = build / "make_narration.ps1"
    ps_path.write_text(PS_SCRIPT, encoding="utf-8")
    print("scripts for", len(items), "lessons; wavs to make:", sum(1 for i in items if not i["skip"]), flush=True)
    if not args.encode_only:
        r = subprocess.run(
            ["powershell.exe", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", str(ps_path),
             "-ListPath", str(list_path), "-OutDir", str(wav_dir)],
            text=True, capture_output=True,
        )
        print(r.stdout[-1500:], flush=True)
        if r.returncode != 0:
            print(r.stderr[-1500:], flush=True)
            return r.returncode
    if args.speech_only:
        return 0
    ffmpeg = find_ffmpeg()
    encode_all(items, wav_dir, out_dir, ffmpeg)
    if args.only:
        return 0
    total = 0
    seconds = 0.0
    made = 0
    for l in lessons:
        p = out_dir / (l["a"] + ".mp3")
        if p.exists():
            made += 1
            total += p.stat().st_size
    for p in wav_dir.glob("*.wav"):
        try:
            with wave.open(str(p), "rb") as w:
                seconds += w.getnframes() / float(w.getframerate())
        except Exception:
            pass
    print("mp3 files:", made, "total MB:", round(total / 1048576.0, 2), "minutes:", round(seconds / 60.0, 1), flush=True)
    if not args.keep_wav and not args.only:
        shutil.rmtree(wav_dir, ignore_errors=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
