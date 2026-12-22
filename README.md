# LUMEL 2.0.0

LUMEL is the home of the Lumel programming language and **LUMEL Learn 2.0.0**,
a calm offline course for it. One repository holds the compiler, the standard
library, the editor extension, the Learn app, and the release tools.

The current release line is **2.0.0** for the compiler, runtime, standard
library, LUMEL Learn, setup files, and editor extension. The old
**v1.1.0 / 1.4.0 GitHub release** and its files stay untouched.

Most of LUMEL Learn is written in Lumel itself: the engine, 240 lessons,
24 projects, Music Studio, Word Lab, setup windows, and tests. Only the small
window host and the C compiler core are native code.

## What is in this repository

| Path | What it holds |
| --- | --- |
| `assets/` | All shared images and audio: Learn app icons (`app.ico`, `icon-*.png`, `icon.svg`), the old 1.4 Lumel icon files kept for the old release (`lumel.ico`, `lumel-256.png`, `lumel.svg`), 240 narration MP3 files (`audio/`), and narration scripts (`narration_text/`). |
| `compiler/v2/`, `runtime/`, `stdlib/` | The official Lumel 2.0.0 compiler (written in C), the shared runtime, and 27 standard modules. |
| `learn/` | LUMEL Learn 2.0.0 source: `src/`, `projects/`, `packaging/`, and `tools/`. `learn/dist/` is the only release-output folder; it is ignored by Git and keeps old 1.1.0 downloads untouched. |
| `bin/` | The old 1.4.0 Windows compiler, kept safe for the old release. Do not replace it with the 2.0.0 build. |
| `compiler/lumel.lml`, `tools/embed.lml` | The old 1.4.0 compiler source, kept for the old release. |
| `build_seed.bat`, `rebuild.bat`, `seed.c`, `windows/` | Old 1.4 seed compiler files and Windows resources, kept for the old release. Do not use them for 2.0.0. |
| `editors/vscode/` | The Lumel 2.0.0 VS Code / RS Code extension (`lumel-2.0.0.vsix`) and the old `lumel-1.4.0.vsix`. |
| `examples/` | Nine ready-to-run Lumel programs, copied into every package. |
| `tests/`, `tests2/`, `benchmarks/` | Old and new test suites, plus the 2.0 benchmark programs. |
| `docs/` | Plans, benchmark and memory notes, and the GitHub Linguist guide (`docs/LINGUIST.md`). |
| `tools/` | Compiler build scripts, the test runner, and the Linguist kit. |

Shared files live in one place at the repository root: `README.md`,
`START_HERE.md`, `INSTALL.txt`, `RELEASE_NOTES.md`, `NOTICE.txt`, `LICENSE`,
and `TERMS_OF_SERVICE.md`. Every package copies them into its `docs/` folder.
There are no second copies inside `learn/`.

## New in Lumel 2.0.0

- **One 2.0.0 line for everything:** compiler, runtime, standard library,
  LUMEL Learn, setup files, release file names, and editor extension.
- **Official C compiler core:** `compiler/v2/` replaces the old compiler for
  new work and keeps all Lumel 1.4 syntax and programs working. Commands:
  `version`, `help`, `check`, `build`, `fmt`, `lint`, `new`, `repl`, `verify`,
  `modules`, `contents`, and `pkg`.
- **Windows chip choice:** `lumel build file.lml -o app.exe --target x86`,
  `--target x64`, or `--target arm64` picks the Windows chip. On other
  systems set `LUMEL_CC` to a C compiler for that system.
- **Automatic memory:** a documented tracing mark-sweep garbage collector
  reclaims garbage and reference cycles. Programs can inspect it with
  `memory_used`, `memory_peak`, and the `memory` module.
- **Language features:** optional type notes and generics with dynamic
  runtime values, structs, enums, `match`, tasks and closures, `error`/`ok`
  results, `try`/`catch`/`throw` and `?`, `defer`, `for` ranges,
  destructuring, text interpolation, multiline and raw text, bytes, sets,
  tuples, exact decimals, bigints, datetimes, `spawn`/`await`, and channels.
- **Standard library:** 27 modules. New in 2.0.0 are `zip` (real ZIP
  archives), `sqlite` (real SQLite databases with bundled SQLite), and
  `memory`. The `json` module now has a full JSON decoder.
- **Package manager:** `lumel pkg` commands use a `lumel.json` project file
  and a local `lumel_packages/` folder to add, install, list, and remove
  packages.
- **Real desktop GUI builds:** `lumel build app.lml -o app.exe --gui` builds
  a real window app that uses the system web view. One executable runs its
  own engine process. Console apps keep working without `--gui`.
- **VS Code / RS Code extension 2.0.0:** updated colors, snippets, error
  checks, and cross-platform compiler detection.
- **Nine build targets:** Windows x86, x64, and ARM64; Linux x86, x64,
  ARM32, and ARM64; macOS Intel x64 and Apple Silicon arm64.

The 2.0 benchmarks are in `docs/BENCHMARKS.md`. Lumel is close to C++ and
Goose on the simple loop, slower on strings, records, churn, and cycles, and
uses less cycle memory than the Rust and C++ examples. Lumel does not claim
to be faster than Rust or any other language, and no claim is made against
Anthropic's Rattle, which was not run here.

## Install

Each target gets **one combined setup** and **one portable package**. The
setup installs the app, 2.0.0 compiler, 27 modules, examples, docs, and
extension in one folder named **LUMEL**. The portable package holds the same
folder. There is no separate compiler-only download.

| System and chip | Setup (app + compiler + extension) | Portable |
| --- | --- | --- |
| Windows x86 (32-bit) | `LUMEL-Learn-2.0.0-windows-x86-Setup.exe` | `LUMEL-Learn-2.0.0-windows-x86-portable.zip` |
| Windows x64 | `LUMEL-Learn-2.0.0-windows-x64-Setup.exe` | `LUMEL-Learn-2.0.0-windows-x64-portable.zip` |
| Windows ARM64 | `LUMEL-Learn-2.0.0-windows-arm64-Setup.exe` | `LUMEL-Learn-2.0.0-windows-arm64-portable.zip` |
| Linux x86 (32-bit) | `LUMEL-Learn-2.0.0-linux-x86.AppImage` | `LUMEL-Learn-2.0.0-linux-x86-portable.tar.gz` |
| Linux x64 | `LUMEL-Learn-2.0.0-linux-x64.AppImage` | `LUMEL-Learn-2.0.0-linux-x64-portable.tar.gz` |
| Linux ARM32 (ARMv7) | `LUMEL-Learn-2.0.0-linux-arm32.AppImage` | `LUMEL-Learn-2.0.0-linux-arm32-portable.tar.gz` |
| Linux ARM64 | `LUMEL-Learn-2.0.0-linux-arm64.AppImage` | `LUMEL-Learn-2.0.0-linux-arm64-portable.tar.gz` |
| macOS Intel (x64) | `LUMEL-Learn-2.0.0-macOS-x64.dmg` | `LUMEL-Learn-2.0.0-macOS-x64.zip` |
| macOS Apple Silicon (arm64) | `LUMEL-Learn-2.0.0-macOS-arm64.dmg` | `LUMEL-Learn-2.0.0-macOS-arm64.zip` |

Checksums are in `SHA256SUMS-2.0.0.txt`. The old v1.1.0 release files keep
their 1.1.0 / 1.4.0 names and stay unchanged.

Everything installs in one folder:

- Windows: `%LOCALAPPDATA%\Programs\LUMEL`. Start `LumelLearn.exe`.
- Linux setup: `~/.local/share/LUMEL`. Start `LumelLearn`. The portable
  tar.gz unpacks to a `LUMEL` folder with `./LumelLearn` inside.
- macOS: `~/Applications/LUMEL Learn.app`.

Inside the folder are `runtime/` (the hidden engine), `audio/` (MP3
narration), `bin/` (the 2.0.0 compiler), `editors/` (the 2.0.0 extension),
`examples/`, and `docs/`. Setup has an **Add lumel to PATH** option on every
system. It also adds shortcuts and opens `.lml` files with LUMEL Learn when
you choose those options. Old `LumelLearn`, `Lumel`, and `.lumel` folders are
cleaned up by setup. Full steps for every system and file type are in
[`INSTALL.txt`](INSTALL.txt).

The app works fully offline. No accounts, no tracking, no online calls. It
needs the system web view: WebView2 on Windows (included with Windows 10 and
11), WKWebView on macOS, and WebKitGTK (`libwebkit2gtk-4.1-0` or
`webkit2gtk-4.1`) on Linux.

### Unsigned builds

All builds are unsigned. `INSTALL.txt` has the exact steps for each system
and file type. In short:

- **Windows Setup.exe:** if SmartScreen appears, choose **More info**, then
  **Run anyway**.
- **Windows portable zip:** right-click, choose **Extract All**, open the
  `LUMEL` folder, then run `LumelLearn.exe`.
- **Linux AppImage:** run `chmod +x` on the file first, then run it.
- **Linux portable tar.gz:** unpack it, then run `./LumelLearn` inside the
  `LUMEL` folder.
- **macOS `.dmg`:** open it, right-click **LUMEL Learn Setup**, choose
  **Open**, then confirm. For the portable `.zip`, unzip it and right-click
  **LUMEL Learn.app**, then choose **Open**.

## Build from source

Build the 2.0.0 compiler first:

```sh
# Linux or macOS (target native chip)
sh tools/build_v2.sh

# Windows (default x64; you can also use x86 or arm64)
tools\build_v2.bat x64
tools\build_v2.bat x86
tools\build_v2.bat arm64
```

The output is `build/v2/lumel2` on Linux and macOS. On Windows it is
`build/v2/lumel2.exe` for x64, `build/v2/lumel2-x86.exe` for x86, and
`build/v2/lumel2-arm64.exe` for arm64. Set `CC` and `OUT` on Linux or macOS
to use a cross compiler, for example
`CC=aarch64-linux-gnu-gcc OUT=build/v2/lumel2-arm64 sh tools/build_v2.sh`.
The 2.0.0 compiler embeds the runtime, terms, and every module in `stdlib/`,
so one file is enough to build Lumel programs. Building a program needs a C
compiler: MSVC on Windows, or `cc` on Linux and macOS. Building a `--gui`
program also needs the host build tools for that system (MSVC on Windows,
GTK/WebKitGTK development files on Linux, and Xcode Command Line Tools on
macOS).

Build LUMEL Learn and the release files with that compiler. Each script
writes two files for one chip into `learn/dist/`, keeps other files there
(such as old 1.1.0 downloads) untouched, and deletes temporary files in
`learn/build/` after a successful build:

```sh
# Linux (from learn/); ARCH_LABEL is x86, x64, arm32, or arm64
cd learn
ARCH_LABEL=x64 LUMEL_ROOT="$PWD/.." LUMEL_BIN="$PWD/../build/v2/lumel2" sh tools/build_linux.sh
# macOS (from learn/); ARCH_LABEL is x64 or arm64
ARCH_LABEL=arm64 LUMEL_ROOT="$PWD/.." LUMEL_BIN="$PWD/../build/v2/lumel2" sh tools/build_macos.sh
# Windows (PowerShell); Arch is x86, x64, or arm64
.\learn\tools\build_windows.ps1 -Root "$PWD\learn" -LumelRoot "$PWD" -Arch x64
```

Checks:

```sh
python tools/test_v2.py
LUMEL_BIN="$PWD/build/v2/lumel2" python3 learn/tools/check_content.py
python3 learn/tools/smoke_engine.py --engine <engine> --assets-dir <assets> --data-dir <temp>
python3 learn/tools/test_setup.py --engine <engine> --payload <payload> --install-dir <temp>
# Linux and macOS package checks (run from learn/ after building for one chip)
sh tools/test_linux_package.sh x64
sh tools/test_macos_package.sh arm64
# Windows package checks (no PATH, registry, or shortcut changes without -RealInstall)
powershell -File learn\tools\test_windows_package.ps1 -Arch x64
python3 tools/linguist/validate_assets.py
python3 tools/linguist/sync_samples.py --check
python3 tools/make_checksums.py
```

`make_checksums.py` writes `learn/dist/SHA256SUMS-2.0.0.txt` for the release
files built so far. The CI release job adds `--require-all` to require all 18
files before it writes the checksum file.

`.github/workflows/build.yml` is set up to build and test all nine targets in
GitHub Actions. A Windows PC can build and test the Windows x64 and x86
builds locally. Linux, macOS, Windows ARM64, Linux ARM32, and Linux x86
builds must be confirmed by CI or on real hardware before release. The
Linguist kit is ready, but no pull request is open; see `docs/LINGUIST.md`.

## Links

- Source and releases: <https://github.com/Next-Step-Studios-Official/Lumel>
- Website: <https://next-step-studios-official.github.io/lumel>
- Install guide: [`INSTALL.txt`](INSTALL.txt)
- Release notes: [`RELEASE_NOTES.md`](RELEASE_NOTES.md)
- Start page: [`START_HERE.md`](START_HERE.md)

## License

MIT. See `LICENSE`.
