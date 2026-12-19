# LUMEL

LUMEL is the home of the Lumel programming language and **LUMEL Learn**, a calm offline course for it. One repository holds the compiler, the standard library, the editor extension, and the Learn app.

## What is in this repository

- `bin/lumel.exe`: the Lumel 1.3.0 compiler for Windows, one file, about 755 KB.
- `runtime/`, `compiler/`, `stdlib/`, `tools/`: compiler source, runtime, 21 standard modules, and build tools.
- `runtime/host/`: the native desktop window host for LUMEL Learn (Windows, Linux, macOS) with the system web view.
- `learn/`: LUMEL Learn 1.0.0, written in Lumel. It has 60 lessons in 12 units, 12 projects, 19 animated slide lessons, 60 saved narration WAV files, Music Studio (mini notation, synth, words voice, karaoke, MIDI, WAV export), Word Lab, expanded review, glossary, reference, progress, and certificate.
- `editors/vscode/`: the Lumel extension for VS Code and RS Code (version 1.3.0). Runs keep the terminal open and show "Press Enter to close".
- `TERMS_OF_SERVICE.md`: the terms shown in every setup wizard.
- `.github/workflows/build.yml`: builds and tests the compiler, app, and installers on Windows, Linux, and macOS.

## Install

Download the files from the latest release on GitHub.

| System | Setup (app + compiler + extension) | Other files |
| --- | --- | --- |
| Windows x64 | `LumelLearn-1.0.0-windows-x64-Setup.exe` (terms, folder, components, PATH and shortcuts, progress, Finish/launch) | `LumelLearn-1.0.0-windows-x64-portable.zip`, `lumel-1.3.0-windows-x64-Setup.exe` (compiler only) |
| Linux x64 | `LumelLearn-1.0.0-linux-x64.AppImage` (GUI setup wizard) | `lumel-learn_1.0.0_amd64.deb`, `LumelLearn-1.0.0-linux-x64.tar.gz` |
| macOS Apple Silicon | `LumelLearn-1.0.0-macOS-arm64.dmg` (open `LUMEL Learn Setup.app`) | `LumelLearn-1.0.0-macOS-arm64.zip` (portable app) |
| macOS Intel | `LumelLearn-1.0.0-macOS-x64.dmg` (open `LUMEL Learn Setup.app`) | `LumelLearn-1.0.0-macOS-x64.zip` (portable app) |

All builds are unsigned. Windows may show a SmartScreen warning (choose **More info**, then **Run anyway**). macOS may block an unidentified app (right-click and choose **Open**, or allow it in **System Settings > Privacy & Security**). Linux AppImages may need `chmod +x` first.

The app and setup work fully offline. No accounts, no tracking, no online calls. The apps need the system web view: WebView2 on Windows (included with Windows 10 and 11), WKWebView on macOS, and WebKitGTK (`libwebkit2gtk-4.1-0` or `webkit2gtk-4.1`) on Linux. If it is missing, the host shows clear steps and a download link.

## Lumel 1.3.0

Lumel is a small language with clear words, tasks, lists, records, modules, and built-in tools for music, words, data, web helpers, tests, packages, and desktop windows. New in this version:

- Window tools: `window_title`, `window_show`, `window_audio`, `window_stop_audio`, `window_save`, `window_toast`, `window_exit`, `window_next`.
- Music and words: `music` module (mini notation, notes, scales, chords), `words` module (split, syllables, rhymes, acrostic).
- Data and web: `json`, `csv`, `web` modules, `base64_encode`, `base64_decode`, `url_encode`, `http_get`.
- Testing and packaging: `test` and `package` modules, `seed_random`.
- Host and files: `chmod_exec`.
- Editor builds can pass `--wait`, and runtime errors pause with "Press Enter to close" when built for the editor.
- The 15.4 MB Unicode database was removed. `lumel unicode info` and `lumel unicode search` are gone. The compiler is about 755 KB.

Full details are in `learn/RELEASE_NOTES.md` and the release page.

## Build from source

Compiler:

```sh
# Linux or macOS
sh tools/build_unix.sh

# Windows (MSVC Developer prompt)
rebuild.bat
```

Learn app and installers (Linux/macOS/Windows) are described in `learn/README.md`. In short:

```sh
# Linux
LUMEL_ROOT="$PWD/.." LUMEL_BIN="$PWD/../bin/lumel" sh tools/build_linux.sh   # from learn/
# macOS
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
