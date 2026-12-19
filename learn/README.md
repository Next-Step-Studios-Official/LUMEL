# LUMEL Learn 1.1.0

LUMEL Learn is a calm, offline course for the Lumel programming language. It
is for older teens and adults who are new to coding, including people who
learn best with short steps, clear words, and no time pressure. It is built
with Lumel 1.4.0.

The whole app is written in Lumel. A small native window host opens a real
desktop window with the system web view (WebView2 on Windows, WKWebView on
macOS, WebKitGTK on Linux). Pages go straight from the Lumel engine to the
window. There is no local server, no port, no browser tab, and no internet
call.

## What is inside

- **240 short lessons in 24 units** (10 lessons per unit):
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
  13. Text craft and patterns
  14. Numbers, math, and big ideas
  15. Sets, sorting, and searching
  16. Tables, CSV, and statistics
  17. JSON and web data
  18. Dates, times, and schedules
  19. Files, folders, and paths
  20. Testing, debugging, and clean code
  21. Randomness, seeds, and simulations
  22. Algorithms you can use
  23. Bigger apps: structure and care
  24. Capstone: build and share
- **Practice and quizzes on every lesson.** Each lesson has a practice task
  with a solution and at least 3 quiz questions. Units use all 4 quiz types:
  multiple choice, true or false, fill in the blank, and put lines in order.
- **24 mini projects**: Tip Splitter, Word Counter, Guess Game, To-Do List,
  Score Keeper, Quiz Game, Music Pattern Player, Lyrics Karaoke Player,
  Desktop Notes App, Data Tracker, Mini Game, Study Planner, Caesar Cipher,
  Prime Finder, Contact Book, Grade Book, Weather Report, Countdown Planner,
  File Organizer, Mini Test Suite, Dice Simulator, Anagram Finder, Flashcard
  App, and Habit Tracker. Each has a standalone file in `projects/` that is
  built and run by tests.
- **97 slide lessons** with calm captions, an animated slide player, and
  optional spoken captions.
- **Saved narration for all 240 lessons.** 240 MP3 files (about 251 minutes,
  173 MB) made with the Windows SAPI voice. Each lesson has a **Play saved
  narration** button and caption text. Read aloud, karaoke, and slides use
  your computer voice offline.
- **Music Studio**: mini notation (`bd sd [hh hh]`, `note(c e g)`, rests,
  repeats, chords, words), built-in synth and drums, new drums and synth
  sounds, swing and accent, six presets, master volume and mute, live pads
  and keys, sample file import, USB MIDI input when the system offers it, a
  words track spoken by your computer voice with karaoke highlight, WAV
  export, and saved songs.
- **Word Lab**: offline poems, raps, stories, rhyme ideas, haiku, limericks,
  acrostics, rhyme banks, and alliteration lines from word lists. Send the
  words to Music Studio. No AI or online service.
- **Study tools**: review key points, glossary, code reference, practice,
  retries, progress with resume, and a printable certificate.
- **Accessibility**: Read aloud, calm mode, reduced motion, Light, Dark,
  Sepia, and Ocean themes, high contrast, four text sizes, skip link, and
  keyboard-friendly controls.
- **Nine examples** in `examples/`.
- **Privacy**: fully offline, no account, no tracking, no ads.

## Install

Everything installs into **one folder named LUMEL** (Windows
`%LOCALAPPDATA%\Programs\LUMEL`, Linux `~/.local/share/LUMEL`; macOS uses the
single app bundle `~/Applications/LUMEL Learn.app`). The engine is hidden in
`runtime/` and has no window. Start `LumelLearn.exe` (Windows), `LumelLearn`
(Linux), or `LUMEL Learn.app` (macOS), or use the shortcut. Inside the folder
are `audio/` (MP3 narration), `bin/lumel` (Lumel 1.4.0 compiler),
`editors/lumel-1.4.0.vsix`, `examples/`, and `docs/` with `INSTALL.txt`.

| System | Setup (app + compiler + extension) | Portable |
| --- | --- | --- |
| Windows x64 | `LUMEL-Learn-1.1.0-windows-x64-Setup.exe` | `LUMEL-Learn-1.1.0-windows-x64-portable.zip` |
| Linux x64 | `LUMEL-Learn-1.1.0-linux-x64.AppImage` | `LUMEL-Learn-1.1.0-linux-x64-deb.zip` (contains `lumel-learn_1.1.0_amd64.deb`) |
| macOS arm64 | `LUMEL-Learn-1.1.0-macOS-arm64.dmg` | `LUMEL-Learn-1.1.0-macOS-arm64.zip` |
| macOS x64 | `LUMEL-Learn-1.1.0-macOS-x64.dmg` | `LUMEL-Learn-1.1.0-macOS-x64.zip` |

The setup window shows the Terms of Service (you must accept), the install
folder, components, PATH and shortcut options (Windows also has a `.lml`
file association option), a progress page, and a Finish page. Setup cleans
old `LumelLearn`, `Lumel`, and `.lumel` folders from earlier versions. The
`.deb` uses `/usr/lib/LUMEL` with `/usr/bin/lumel-learn` and `/usr/bin/lumel`.

The setup needs the system web view. Windows 10 and 11 include WebView2. On
Linux install `libwebkit2gtk-4.1-0` (Debian/Ubuntu) or `webkit2gtk-4.1`
(Fedora). If the web view is missing, the host shows clear steps.

## Unsigned builds: how to open them

None of the installers are signed with a paid code signing certificate.

- **Windows Setup.exe:** SmartScreen may say "Windows protected your PC".
  Choose **More info**, then **Run anyway**.
- **Windows portable zip:** right-click, choose **Extract All**, open the
  `LUMEL` folder, and run `LumelLearn.exe`. If files look blocked, open the
  zip Properties, tick **Unblock**, click Apply, and extract again.
- **Linux AppImage:** run `chmod +x LUMEL-Learn-1.1.0-linux-x64.AppImage`
  then run it. For the `.deb` inside the zip, unzip and use your software
  center or `sudo apt install ./lumel-learn_1.1.0_amd64.deb`.
- **macOS `.dmg`:** open it, right-click **LUMEL Learn Setup**, choose
  **Open**, then confirm. For the portable `.zip`, unzip it and right-click
  **LUMEL Learn.app**, then choose **Open**. You can also allow the app in
  **System Settings > Privacy & Security**.
- **`.lml` files and the `.vsix` extension:** Windows setup registers `.lml`
  files, and Linux setup and the `.deb` register the `text/x-lumel` MIME type,
  so files open in LUMEL Learn and show the code. On macOS, start LUMEL Learn
  directly; Finder Open With is not connected in this build. In VS Code or RS
  Code use **Extensions > ... > Install from VSIX** and pick `lumel-1.4.0.vsix`.

If you do not trust the download, do not run it. The full source is here.
`INSTALL.txt` has the complete per-system, per-file guide.

## Data folders

- Windows: `%APPDATA%\LumelLearn\` (`progress.txt`, `settings.txt`, `songs\`)
- Linux: `~/.local/share/LumelLearn/`
- macOS: `~/Library/Application Support/LumelLearn/`

WAV exports save in your Downloads folder under `Lumel Learn`. Reset progress
from **Help and settings**.

## Build from source

The compiler and Learn live in one repository. From the repository root:

```sh
# Linux / macOS: build the Lumel 1.4.0 compiler
sh tools/build_unix.sh

# Linux: build setup AppImage and .deb zip
cd learn
LUMEL_ROOT="$PWD/.." LUMEL_BIN="$PWD/../bin/lumel" sh tools/build_linux.sh
```

Windows (Developer PowerShell with MSVC, or let the script find Visual Studio):

```powershell
.\learn\tools\build_windows.ps1 -Root "$PWD\learn" -LumelRoot "$PWD"
```

macOS (on a Mac):

```sh
cd learn
ARCH_LABEL=arm64 LUMEL_ROOT="$PWD/.." LUMEL_BIN="$PWD/../bin/lumel" sh tools/build_macos.sh
```

Checks:

```sh
LUMEL_BIN="$PWD/bin/lumel" python3 learn/tools/check_content.py
python3 learn/tools/make_narration.py   # Windows: scripts, SAPI WAVs, MP3 via ffmpeg
python3 learn/tools/check_unit.py learn/src/course_u13.lml
```

`.github/workflows/build.yml` builds and tests every platform on GitHub
Actions.

## Source layout

- `learn/src/main.lml`: engine loop, routes, lesson parser, progress,
  certificate, Music Studio and Word Lab routes, open-file view, setup
  wizard, window protocol.
- `learn/src/ui.lml`: look, CSS themes, and window bridge helpers.
- `learn/src/studio_js.lml`: Music Studio synth, drums, presets, mini
  notation, words voice, karaoke, MIDI, WAV export, slide player.
- `learn/src/words_gen.lml`: offline word, poem, rap, story, rhyme, haiku,
  limerick, acrostic, and alliteration generators.
- `learn/src/course.lml`, `learn/src/course_u1.lml` to `course_u24.lml`:
  240 lessons, quizzes, and projects.
- `learn/src/reference.lml`: glossary and code reference.
- `learn/assets/audio/`: 240 saved narration MP3 files.
  `learn/assets/narration_text/`: scripts.
- `learn/projects/`: 24 standalone project programs.
- `learn/INSTALL.txt`: install and unsigned build guide.
- `learn/tools/check_unit.py`: check one unit while writing content.
- `learn/packaging/`: Windows, Linux, and macOS packaging files.
- `runtime/host/`: native window host. It looks for the engine in `runtime/`
  first, then next to itself.
- `runtime/`, `compiler/`, `stdlib/`, `tools/`, `editors/`: compiler source,
  standard library (24 modules), and editor extension.

## License

MIT. See `LICENSE`.
