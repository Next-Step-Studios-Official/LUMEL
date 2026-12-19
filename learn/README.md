# LUMEL Learn 1.0.0

LUMEL Learn is a calm, offline course for the Lumel programming language. It is for older teens and adults who are new to coding, including people who learn best with short steps, clear words, and no time pressure.

The whole app is written in Lumel. A small native window host opens a real desktop window with the system web view (WebView2 on Windows, WKWebView on macOS, WebKitGTK on Linux). Pages go straight from the Lumel engine to the window. There is no local server, no port, no browser tab, and no internet call.

## What is inside

- **60 short lessons** in 12 units:
  1. First words
  2. Values and text
  3. Choices and loops
  4. Lists and tasks
  5. Records, files, and modules
  6. Real projects
  7. Music patterns
  8. Words, lyrics, and voices
  9. Desktop apps and windows
  10. Files, data, and web APIs
  11. Games and graphics
  12. Everyday tools and bigger projects
- **4 quiz types**: multiple choice, true or false, fill in the blank, and put code lines in order.
- **12 mini projects**: Tip Splitter, Word Counter, Guess Game, To-Do List, Score Keeper, Quiz Game, Music Pattern Player, Lyrics Karaoke Player, Desktop Notes App, Data Tracker, Mini Game, and Study Planner. Each has a full sample that runs with `lumel`.
- **Saved narration**: 60 offline WAV files (about 58 minutes, 148 MB) made with the Windows SAPI voice. Every lesson has a **Play saved narration** button and captions/script text. Read aloud, karaoke, and animated slides use your computer voice offline.
- **Animated slide lessons**: 18 lessons include slide-by-slide captions and a calm animated player with Play/Pause, Back/Next, and optional spoken captions.
- **Music Studio**: Strudel-style mini notation in Lumel (`bd sd [hh hh]`, `note(c e g)`, `~` rests, `*2` repeats, chords, words). It has a built-in synth and drum kit, sample file import, live pads and keys, USB MIDI input when the system offers it, a words track spoken by your computer voice with karaoke highlight, WAV export, and saved songs as text files in `songs/`.
- **Word Lab**: offline poem, rap, story, and rhyme generator from word lists. Send the words to Music Studio. No AI or online service.
- **Study tools**: review key points, expanded glossary, expanded code reference, practice, and repeat.
- **Accessibility**: read aloud, calm mode, reduced motion, light and dark themes, high contrast, larger text, and keyboard-friendly controls.
- **Progress**: progress with resume, and a printable certificate after all lessons and projects.
- **Privacy**: fully offline, no account, no tracking, no ads.

## Install

The combined setup installs the Learn app, the Lumel compiler, and the VS Code / RS Code extension from one window.

- **Windows**: run `LumelLearn-1.0.0-windows-x64-Setup.exe`. It installs for your user only and needs no admin rights. The wizard shows the Terms of Service (you must accept), the install folder, components, PATH and shortcut checkboxes, a progress page, and a Finish page with **Open LUMEL Learn now**. The compiler installs in `%LOCALAPPDATA%\Programs\LumelLearn\bin`. The Lumel-only setup is `lumel-1.3.0-windows-x64-Setup.exe`.
- **Linux**: run `LumelLearn-1.0.0-linux-x64.AppImage`. It starts a setup wizard with the same steps and installs the app in `~/.local/share/lumel-learn`, the compiler in `~/.local/bin/lumel` (with PATH option), shortcuts, and the editor extension. You can also use `lumel-learn_1.0.0_amd64.deb` or the portable `.tar.gz`.
- **macOS**: open `LumelLearn-1.0.0-macOS-arm64.dmg` or `LumelLearn-1.0.0-macOS-x64.dmg` and open **LUMEL Learn Setup**. It installs `LUMEL Learn.app` in `~/Applications`, the compiler in `~/.lumel/bin/lumel`, and the editor extension if VS Code or RS Code is found. The `.zip` holds a portable app you can open directly.

The setup needs the system web view. Windows 10 and 11 include WebView2. On Linux install `libwebkit2gtk-4.1-0` (Debian/Ubuntu) or `webkit2gtk-4.1` (Fedora). If the web view is missing, the host shows clear steps and a download link.

## Unsigned app warning

None of the installers are signed with a paid code signing certificate.

- **Windows** may show "Windows protected your PC" (SmartScreen). Choose **More info**, then **Run anyway**.
- **macOS** may say the app cannot be opened because it is from an unidentified developer. Open **System Settings > Privacy & Security**, or right-click the app and choose **Open**.
- **Linux** AppImage: you may need `chmod +x LumelLearn-1.0.0-linux-x64.AppImage` first.

If you do not trust the download, do not run it. The full source is in this repository.

## Data folders

- Windows: `%APPDATA%\LumelLearn\` (`progress.txt`, `songs\*.song`)
- Linux: `~/.local/share/LumelLearn/`
- macOS: `~/Library/Application Support/LumelLearn/`

WAV exports save in your Downloads folder under `Lumel Learn`. Reset progress inside the app from **Help and settings**.

## Build from source

The compiler and Learn live in one repository. From the repository root:

```sh
# Linux / macOS: build the Lumel compiler for this system
sh tools/build_unix.sh

# Linux: build compiler, host, engine, tar.gz, .deb, and setup AppImage
cd learn
LUMEL_ROOT="$PWD/.." LUMEL_BIN="$PWD/../bin/lumel" sh tools/build_linux.sh
```

Windows (Developer PowerShell with MSVC, or let the script find Visual Studio):

```powershell
.\learn\tools\build_windows.ps1 -Root "$PWD\learn" -LumelRoot "$PWD"
```

The script builds the native host (`runtime/host/host.cpp`), the engine (`learn/src/main.lml`), the portable zip, the combined Learn setup, and the Lumel compiler setup. It needs NSIS 3 (`makensis.exe`) or downloads a portable copy into `learn\build\tools`.

macOS (on a Mac):

```sh
cd learn
ARCH_LABEL=arm64 LUMEL_ROOT="$PWD/.." LUMEL_BIN="$PWD/../bin/lumel" sh tools/build_macos.sh
```

Checks:

```sh
LUMEL_BIN="$PWD/bin/lumel" python3 learn/tools/check_content.py
python3 learn/tools/make_narration.py   # Windows only: rebuild the 60 SAPI WAV files
```

`.github/workflows/build.yml` builds and tests every platform on GitHub Actions.

## Source layout

- `learn/src/main.lml`: engine loop, routes, lesson parser, progress, certificate, Music Studio and Word Lab routes, setup wizard, window protocol.
- `learn/src/ui.lml`: HTML look, CSS, and window bridge helpers (read aloud, theme, text size, contrast, calm mode).
- `learn/src/studio_js.lml`: Music Studio mini notation, synth, words voice, karaoke, MIDI, WAV export, slide player.
- `learn/src/words_gen.lml`: offline word/poem/story generator.
- `learn/src/course.lml`, `learn/src/course_u1.lml` to `course_u12.lml`: lessons, quizzes, and projects.
- `learn/src/reference.lml`: glossary and code reference.
- `learn/assets/audio/`: 60 saved narration WAV files. `learn/assets/narration_text/`: scripts.
- `learn/projects/`: the 12 standalone project programs.
- `learn/packaging/`: Windows, Linux, and macOS packaging files.
- `runtime/host/`: native window host for Windows, Linux, and macOS.
- `runtime/`, `compiler/`, `stdlib/`, `tools/`, `editors/`: the Lumel compiler source, standard library, and editor extension.

## License

MIT. See `LICENSE`.
