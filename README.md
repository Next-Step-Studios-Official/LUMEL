# LUMEL

LUMEL is the home of the Lumel programming language and **LUMEL Learn**, a
calm offline course for it. One repository holds the compiler, the standard
library, the editor extension, and the Learn app.

## What is in this repository

- `bin/lumel.exe`: the Lumel 1.4.0 compiler for Windows, one file, about
  816 KB.
- `compiler/`, `runtime/`, `stdlib/`, `tools/`: compiler source, runtime, 24
  standard modules, and build tools.
- `runtime/host/`: the native desktop window host for LUMEL Learn (Windows,
  Linux, macOS) with the system web view. It looks for the engine in
  `runtime/` and keeps the engine hidden from the user.
- `learn/`: LUMEL Learn 1.1.0, written in Lumel. It has 240 lessons in 24
  units, 24 projects, 97 slide lessons, practice and quizzes on every lesson,
  240 saved narration MP3 files (about 173 MB), Music Studio (mini notation,
  synth, new drums and sounds, presets, swing, volume, words voice, karaoke,
  MIDI, WAV export), Word Lab (poems, raps, stories, rhyme ideas, haiku,
  limericks, acrostics, rhyme banks, alliteration), four themes, high
  contrast, calm mode, read aloud, progress, and certificate.
- `examples/`: nine ready-to-run Lumel programs, copied into each install.
- `editors/vscode/lumel-1.4.0.vsix`: the Lumel extension for VS Code and RS
  Code (version 1.4.0). Runs keep the terminal open.
- `TERMS_OF_SERVICE.md`: the terms shown in every setup wizard.
- `.github/workflows/build.yml`: builds and tests the compiler, app, and
  installers on Windows, Linux, and macOS.

## Install

Download the files from the latest release on GitHub. One setup installs the
app, compiler, and extension into one folder named **LUMEL**. Each system
also has one portable file. There is no separate compiler-only setup.

| System | Setup (app + compiler + extension) | Portable |
| --- | --- | --- |
| Windows x64 | `LUMEL-Learn-1.1.0-windows-x64-Setup.exe` | `LUMEL-Learn-1.1.0-windows-x64-portable.zip` |
| Linux x64 | `LUMEL-Learn-1.1.0-linux-x64.AppImage` | `LUMEL-Learn-1.1.0-linux-x64-deb.zip` (contains `lumel-learn_1.1.0_amd64.deb`) |
| macOS Apple Silicon | `LUMEL-Learn-1.1.0-macOS-arm64.dmg` | `LUMEL-Learn-1.1.0-macOS-arm64.zip` |
| macOS Intel | `LUMEL-Learn-1.1.0-macOS-x64.dmg` | `LUMEL-Learn-1.1.0-macOS-x64.zip` |

Everything installs in one folder: Windows `%LOCALAPPDATA%\Programs\LUMEL`,
Linux `~/.local/share/LUMEL` (or `/usr/lib/LUMEL` for the `.deb`), and macOS
`~/Applications/LUMEL Learn.app`. The engine sits in `runtime/` and has no
window; start `LumelLearn.exe`, `LumelLearn`, or `LUMEL Learn.app` instead,
or use the shortcut. Old `LumelLearn`, `Lumel`, and `.lumel` folders are
cleaned up by setup. The compiler is in `bin/` (inside the app bundle on
macOS), the extension in `editors/`, and examples in `examples/`.

### Unsigned builds: how to open them

All builds are unsigned.

- **Windows Setup.exe:** if SmartScreen appears, choose **More info**, then
  **Run anyway**.
- **Windows portable zip:** right-click, choose **Extract All**, open the
  `LUMEL` folder, then run `LumelLearn.exe`. If the file looks blocked, use
  Properties on the zip, tick **Unblock**, click Apply, and extract again.
- **Linux AppImage:** run `chmod +x LUMEL-Learn-1.1.0-linux-x64.AppImage`
  first. For the `.deb` inside the zip, unzip and open it in your software
  center or run `sudo apt install ./lumel-learn_1.1.0_amd64.deb`.
- **macOS `.dmg`:** open it, right-click **LUMEL Learn Setup**, choose
  **Open**, then confirm. For the portable `.zip`, unzip it and right-click
  **LUMEL Learn.app**, then choose **Open**. You can also use **System
  Settings > Privacy & Security > Open Anyway**.

Full steps for every file type are in `learn/INSTALL.txt`, in the release
notes, and on the Help and settings page in the app.

The app and setup work fully offline. No accounts, no tracking, no online
calls. They need the system web view: WebView2 on Windows (included with
Windows 10 and 11), WKWebView on macOS, and WebKitGTK
(`libwebkit2gtk-4.1-0` or `webkit2gtk-4.1`) on Linux.

## Lumel 1.4.0

Lumel is a small language with clear words, tasks, lists, records, modules,
and built-in tools for music, words, data, web helpers, tests, packages, and
desktop windows. New in 1.4.0:

- `lumel fmt file.lml [--check]` formats trailing spaces, line endings, and
  brace indentation.
- `lumel lint file.lml` reports common problems with line numbers.
- `lumel new hello|cli|app name` starts a project from a template.
- `lumel repl` tries lines one at a time.
- New modules: `regex` (small patterns), `hash` (checksums), `ids` (short
  ids and slugs). There are 24 standard modules in total.
- The VS Code / RS Code extension is version 1.4.0.

Staged for later releases: ZIP and SQLite modules, a full JSON decoder, a
package manager command, runtime error line tracking, and faster builds.
There are no placeholder stubs for these.

Full details are in `learn/RELEASE_NOTES.md` and the release page.

## Build from source

Compiler:

```sh
# Linux or macOS
sh tools/build_unix.sh

# Windows (MSVC Developer prompt)
rebuild.bat
```

Learn app and installers are described in `learn/README.md`:

```sh
# Linux (from learn/)
LUMEL_ROOT="$PWD/.." LUMEL_BIN="$PWD/../bin/lumel" sh tools/build_linux.sh
# macOS (from learn/)
ARCH_LABEL=arm64 LUMEL_ROOT="$PWD/.." LUMEL_BIN="$PWD/../bin/lumel" sh tools/build_macos.sh
# Windows (PowerShell)
.\learn\tools\build_windows.ps1 -Root "$PWD\learn" -LumelRoot "$PWD"
```

Checks:

```sh
LUMEL_BIN="$PWD/bin/lumel" python3 learn/tools/check_content.py
python3 learn/tools/smoke_engine.py --engine <engine> --assets-dir <assets> --data-dir <temp>
python3 learn/tools/test_setup.py --engine <engine> --payload <payload> --install-dir <temp>
```

## License

MIT. See `LICENSE` in the repository root and in `learn/`.
