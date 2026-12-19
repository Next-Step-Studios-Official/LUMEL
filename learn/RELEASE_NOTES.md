# LUMEL Learn 1.1.0 + Lumel 1.4.0

LUMEL Learn is a calm, offline course for the Lumel language. This release
brings one folder for everything, 240 lessons, 24 projects, offline MP3
narration for every lesson, and the Lumel 1.4.0 toolchain.

## Highlights

- **One folder named LUMEL.** Setup installs everything together: the app,
  the hidden engine in `runtime`, narration, examples, the compiler in `bin`,
  and the editor extension in `editors`. Old `LumelLearn`, `Lumel`, and
  `.lumel` folders and old shortcuts are cleaned up. Start the app with
  `LumelLearn.exe` (Windows), `LumelLearn` (Linux), or `LUMEL Learn.app`
  (macOS). The engine in `runtime` has no window and should not be started
  directly.
- **240 lessons in 24 units.** Every unit has 10 lessons. Each lesson has an
  intro, clear steps, a working sample, a key point, a practice task with a
  solution, and a quiz. New units cover text craft, numbers and math, sets
  and sorting, CSV tables and statistics, JSON and web data, dates and
  schedules, files and paths, testing and clean code, randomness and
  simulations, algorithms, bigger app structure, and a capstone unit.
- **24 tested mini projects.** New projects: Caesar Cipher, Prime Finder,
  Contact Book, Grade Book, Weather Report, Countdown Planner, File
  Organizer, Mini Test Suite, Dice Simulator, Anagram Finder, Flashcard App,
  and Habit Tracker. All 24 projects build and run in CI and in
  `tools/check_content.py`.
- **97 slide lessons** with captions and an animated slide player (the plan
  asked for 60; every new unit has 4 slide lessons, and the music, words,
  desktop, data, games, and tools units also have slide lessons).
- **Saved narration for all 240 lessons.** 240 MP3 files (about 251 minutes,
  173 MB) made with the Windows SAPI voice. Each file is much smaller than
  the old WAV files, and every lesson has a **Play saved narration** button.
- **Music Studio extras:** new drums (crash, ride, clave, conga, tri, sub,
  hihat), new synth sounds (flute, organ, brass, vibes, strings, chip,
  pluck), swing and accent settings, six presets, a master volume slider and
  mute, a beat display, a lead sound menu, and more pads.
- **Word Lab extras:** haiku, limerick, acrostic, rhyme bank, and
  alliteration line generators, plus the existing poem, rap, story, and
  rhyme ideas. All offline.
- **More themes and accessibility:** Light, Dark, Sepia, and Ocean themes,
  high contrast, four text sizes, calm mode, Read aloud, keyboard-friendly
  controls, skip link, captions, and reduced motion.
- **Nine ready-to-run examples** in `examples/` on every system, also copied
  into the install folder.
- **Open `.lml` files with LUMEL Learn.** Windows setup adds a `.lml` file
  association (optional checkbox), and Linux setup and the `.deb` add a
  `text/x-lumel` MIME entry. Opening a file shows the code and the build
  command. On macOS, start LUMEL Learn directly; Finder Open With for `.lml`
  files is not connected in this build.
- **One setup and one portable file per system.** No separate compiler-only
  Windows setup. Linux has a setup AppImage and a `.deb` inside a `.zip`.
  macOS has a setup `.dmg` and a portable app `.zip` for arm64 and x64.

## Lumel 1.4.0

New in the compiler and standard library (staged delivery; this is the first
stage of the larger Lumel plan):

- `lumel fmt file.lml [--check]` formats trailing spaces, line endings, and
  brace indentation.
- `lumel lint file.lml` reports tabs, trailing spaces, long lines, TODO/FIXME
  notes, single `=` in conditions, and unbalanced braces with line numbers.
- `lumel new hello|cli|app name` starts a project from a working template.
- `lumel repl` is a try-it loop: type a line, see the result, repeat. It
  keeps no state between lines and exits on a blank line, EOF, or `:quit`.
- New standard modules: `regex` (small patterns: literals, `.`, `*`, `+`,
  `?`, `^`, `$`, classes, `\d`, `\w`, `\s`), `hash` (checksums and hex
  helpers), and `ids` (short ids, slugs, prefixed ids).
- Version strings updated to 1.4.0 in the compiler and the VS Code / RS Code
  extension (`editors/vscode/lumel-1.4.0.vsix`).

Staged for later Lumel releases (not in 1.4.0): ZIP archive module, SQLite
module, full JSON decoder, package manager command, runtime error line
tracking, and faster native builds. There are no fake stubs for these.

## Downloads

| System | Setup (app + compiler + extension) | Portable |
| --- | --- | --- |
| Windows x64 | `LUMEL-Learn-1.1.0-windows-x64-Setup.exe` | `LUMEL-Learn-1.1.0-windows-x64-portable.zip` |
| Linux x64 | `LUMEL-Learn-1.1.0-linux-x64.AppImage` | `LUMEL-Learn-1.1.0-linux-x64-deb.zip` (contains `lumel-learn_1.1.0_amd64.deb`) |
| macOS Apple Silicon | `LUMEL-Learn-1.1.0-macOS-arm64.dmg` | `LUMEL-Learn-1.1.0-macOS-arm64.zip` |
| macOS Intel | `LUMEL-Learn-1.1.0-macOS-x64.dmg` | `LUMEL-Learn-1.1.0-macOS-x64.zip` |
| Checksums | `SHA256SUMS.txt` | |

## Unsigned builds: how to open them

Nothing here is signed with a paid certificate. Only run files you trust.

- **Windows Setup.exe:** if SmartScreen says Windows protected your PC,
  choose **More info**, then **Run anyway**. Setup is per-user and needs no
  admin rights.
- **Windows portable zip:** right-click the zip, choose **Extract All**,
  open the `LUMEL` folder, then open `LumelLearn.exe`. If the file is blocked,
  open the zip file's Properties, tick **Unblock**, click Apply, then extract
  again. For legacy `.vsix` files, use **Install from VSIX** in your editor.
- **Linux setup AppImage:** run `chmod +x LUMEL-Learn-1.1.0-linux-x64.AppImage`
  first, then run it. On Debian or Ubuntu install `libwebkit2gtk-4.1-0`; on
  Fedora install `webkit2gtk4.1`.
- **Linux `.deb` inside the zip:** unzip it, then open the `.deb` in your
  software center or run `sudo apt install ./lumel-learn_1.1.0_amd64.deb`.
  Only continue past an unsigned package warning if you trust the download.
- **macOS setup `.dmg`:** open the disk image, then right-click **LUMEL Learn
  Setup** and choose **Open**, then confirm **Open**. If needed, allow it in
  **System Settings > Privacy & Security > Open Anyway**.
- **macOS portable `.zip`:** unzip it, then right-click **LUMEL Learn.app**
  and choose **Open**. You can move the app anywhere.
- Full steps for every system and file type are in `INSTALL.txt` in each
  download and on the Help and settings page in the app.

## Notes

- Installed size is about 175 MB, mostly the 240 MP3 narration files.
- The app works fully offline. It has no accounts, ads, or tracking calls.
- Windows install folder: `%LOCALAPPDATA%\Programs\LUMEL`. Linux setup folder:
  `~/.local/share/LUMEL`; `.deb` folder: `/usr/lib/LUMEL`. macOS:
  `~/Applications/LUMEL Learn.app`, with the compiler at
  `Contents/MacOS/bin/lumel` and the extension at
  `Contents/MacOS/editors/lumel-1.4.0.vsix`.
- Progress, songs, and settings stay on your computer in the existing user
  data folder (`%APPDATA%\LumelLearn`, `~/.local/share/LumelLearn`, or
  `~/Library/Application Support/LumelLearn`), so old progress is kept.
- CI builds and tests Windows, Linux x64, macOS arm64, and macOS x64. It
  compiles all 240 lesson samples and all 24 projects, runs sample programs
  and projects, checks the installers, one-folder layout, old-folder cleanup,
  shortcuts, PATH entry, `.lml` association, compiler 1.4.0, extension file,
  engine protocol, setup wizard, and uninstaller.

## Earlier release

LUMEL Learn 1.0.0 + Lumel 1.3.0 added the real desktop window, the combined
setup, 60 lessons, 12 projects, 19 slide lessons, and WAV narration. All of
those lessons and projects are still here, with five new lessons added to
each original unit.
