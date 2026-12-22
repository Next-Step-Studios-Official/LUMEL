# LUMEL Learn 2.0.0 + Lumel 2.0.0

LUMEL Learn is a calm, offline course for the Lumel language. This release
brings one version line for the app, compiler, runtime, standard library,
setup files, and editor extension, plus the new 2.0.0 language and tools.

The old **LUMEL Learn 1.1.0 + Lumel 1.4.0** GitHub release and its downloads
stay unchanged. The source file `bin/lumel.exe` stays the old 1.4.0 Windows
compiler; the 2.0.0 compiler is built from `compiler/v2/` and installed as
`bin/lumel.exe` or `bin/lumel` in the 2.0.0 packages.

## Highlights

- **Everything is 2.0.0.** LUMEL Learn, the Lumel compiler, runtime, standard
  library, setup windows, installers, release file names, and the VS Code /
  RS Code extension all use version 2.0.0.
- **Nine build targets, one release set.** Windows x86, x64, and ARM64;
  Linux x86, x64, ARM32 (ARMv7), and ARM64; macOS Intel x64 and Apple
  Silicon arm64. Android is not included.
- **One setup and one portable package per target.** Setup installs the app,
  compiler, 27 modules, examples, docs, and extension in one folder named
  LUMEL. The portable file holds the same folder. No separate compiler-only
  download.
- **Windows Setup.exe for each chip.** There is one per-user Setup.exe for
  x86, x64, and ARM64, plus a portable zip for each chip. All are unsigned.
- **Windows chip choice in the compiler.** `lumel build file.lml -o app.exe
  --target x86`, `--target x64`, or `--target arm64` picks the Windows chip.
  The 32-bit compiler works on 64-bit Windows too.
- **Official C compiler core.** The new compiler in `compiler/v2/` is the
  official 2.0.0 compiler. It keeps all Lumel 1.4 syntax and programs working
  and adds the full 1.4 command set: `version`, `help`, `check`, `build`,
  `fmt`, `lint`, `new`, `repl`, `verify`, `modules`, and `contents`, plus the
  package manager.
- **Automatic memory.** A documented conservative mark-sweep garbage
  collector reclaims garbage and reference cycles. Programs can inspect it
  with `memory_used`, `memory_peak`, and the new `memory` module. This is a
  tracing collector, not reference counting.
- **Language and runtime.** Optional type notes and generics with dynamic
  runtime values, structs, enums, `match`, tasks and closures, `error`/`ok`
  results, `try`/`catch`/`throw` and `?`, `defer`, `for` ranges,
  destructuring, text interpolation, multiline and raw text, bytes, sets,
  tuples, exact decimals, bigints, datetimes, `spawn`/`await`, and channels.
  All 24 older standard modules still work.
- **New and fuller standard library.** 27 modules in total: new `zip`,
  `sqlite`, and `memory` modules, and a full JSON decoder in `json`. The
  `sqlite` module uses a bundled SQLite library. The `zip` module reads and
  writes real ZIP archives.
- **Package manager.** `lumel pkg` commands use a `lumel.json` project file
  and a local `lumel_packages/` folder to add, install, list, and remove
  project packages.
- **Real desktop GUI builds.** `lumel build file.lml -o app.exe --gui` builds
  a real desktop window app that uses the system web view. Console builds
  keep working without `--gui`.
- **One folder named LUMEL.** Setup installs everything together: the app,
  the hidden engine in `runtime`, narration, examples, the 2.0.0 compiler in
  `bin`, and the 2.0.0 editor extension in `editors`. Old `LumelLearn`,
  `Lumel`, and `.lumel` folders and old shortcuts are cleaned up. Start the
  app with `LumelLearn.exe` (Windows), `LumelLearn` (Linux), or
  `LUMEL Learn.app` (macOS). The engine in `runtime` has no window and should
  not be started directly.
- **One shared copy of shared files.** All icons, narration audio, examples,
  and shared docs live once at the repository root (`assets/` and the root
  `.md`/`.txt` files) and are copied into each package. `learn/` now holds
  only app source, projects, packaging, tools, and release output.
- **240 lessons and 24 projects stay.** Every unit still has 10 lessons,
  practice, solutions, and quizzes. All 24 projects remain and are built and
  run by tests. The course content is kept; the app frame and help text show
  2.0.0.
- **Everything else stays too.** 240 saved narration MP3 files, 97 slide
  lessons, Music Studio, Word Lab, four themes, high contrast, calm mode, read
  aloud, progress, and certificate.
- **Open `.lml` files with LUMEL Learn.** Windows setup adds a `.lml` file
  association (optional checkbox), Linux setup adds a `text/x-lumel` MIME
  entry, and the macOS app bundle declares `.lml` for Finder Open With.
  Opening a file shows the code and the build command.
- **Setup options on every system.** Windows Setup.exe has "Add lumel to
  PATH" (checked by default), shortcut, and `.lml` options. Linux setup adds
  `lumel` in `~/.local/bin`, PATH lines in `~/.profile`, `~/.bashrc`, and
  `~/.zshrc`, an app menu entry for `.lml` files, and an optional desktop
  shortcut in the XDG Desktop folder. macOS setup adds the app in
  `~/Applications`, an exact PATH line in `~/.zshrc`, `~/.bash_profile`, and
  `~/.profile`, and opens `.lml` files from Finder Open With.
- **Ready for GitHub Linguist, not yet submitted.** The grammar, samples,
  language entry, heuristic, and local checks are complete and pass. No pull
  request is open: Lumel is still below Linguist's usage rule. See
  `docs/LINGUIST.md`.
- **Website updated.** The Lumel page on the Next Step Studios website now
  describes 2.0.0, LUMEL Learn, 27 modules, and all nine targets.

## Lumel 2.0.0 language and tools

- `lumel fmt file.lml [--check]` formats trailing spaces, line endings, and
  brace indentation.
- `lumel lint file.lml` reports common problems with line numbers.
- `lumel new hello|cli|app name` starts a project from a template.
- `lumel repl` tries lines one at a time.
- `lumel verify` and `lumel contents` check and list all embedded runtime,
  module, and terms parts. `lumel modules` lists the 27 standard modules.
- `lumel pkg` manages local project packages with `lumel.json`.
- Real GUI builds with `lumel build --gui` use the native window host and
  system web view. The GUI executable runs its own engine process and shows
  a real window.
- The editor extension (`editors/vscode/lumel-2.0.0.vsix`) has updated
  syntax colors, snippets for 2.0 forms, error checks, and cross-platform
  compiler detection.

The 2.0 benchmarks are recorded in `docs/BENCHMARKS.md`. Lumel is close to
C++ and Goose on the simple loop, slower on strings, records, churn, and
cycles, and uses less cycle memory than the Rust and C++ examples. Lumel
does not claim to be faster than Rust or any other language. Anthropic's
Rattle was not run, so there is no measured comparison with it.

## Downloads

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
| Checksums | `SHA256SUMS-2.0.0.txt` | |

## Unsigned builds: how to open them

Nothing here is signed with a paid certificate. Only run files you trust.

- **Windows Setup.exe:** if SmartScreen says Windows protected your PC,
  choose **More info**, then **Run anyway**. Setup is per-user and needs no
  admin rights. Use the Setup.exe for your chip: x86, x64, or ARM64.
- **Windows portable zip:** right-click the zip, choose **Extract All**,
  open the `LUMEL` folder, then open `LumelLearn.exe`. If the file is blocked,
  open the zip file's Properties, tick **Unblock**, click Apply, then extract
  again. For `.vsix` files, use **Install from VSIX** in your editor.
- **Linux setup AppImage:** run `chmod +x` on the AppImage first, then run
  it. On Debian or Ubuntu install `libwebkit2gtk-4.1-0`; on Fedora install
  `webkit2gtk4.1`. Use the AppImage for your chip: x86, x64, arm32, or arm64.
- **Linux portable tar.gz:** unpack it with `tar -xzf`, then run
  `./LumelLearn` inside the `LUMEL` folder. It needs WebKitGTK.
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
- Final release downloads are in `learn/dist/` only. Build scripts delete
  their temporary `learn/build/` files after a successful build.
- Windows install folder: `%LOCALAPPDATA%\Programs\LUMEL`.
- Linux setup folder: `~/.local/share/LUMEL`; the portable tar.gz unpacks to
  a `LUMEL` folder anywhere.
- macOS: `~/Applications/LUMEL Learn.app`, with the compiler at
  `Contents/MacOS/bin/lumel` and the extension at
  `Contents/MacOS/editors/lumel-2.0.0.vsix`.
- Progress, songs, and settings stay on your computer in the existing user
  data folder (`%APPDATA%\LumelLearn`, `~/.local/share/LumelLearn`, or
  `~/Library/Application Support/LumelLearn`), so old progress is kept.
- The build workflow in `.github/workflows/build.yml` is set up to build and
  test all nine targets with the 2.0.0 compiler. The Windows x64 and x86 checks
  were run locally on a Windows PC. Linux, macOS, Windows ARM64, Linux ARM32,
  and Linux x86 builds must be confirmed by CI or on real hardware before
  release.
- The build scripts build the 2.0.0 compiler with
  `tools/build_v2.bat x64|x86|arm64` or `sh tools/build_v2.sh`. The old release
  compiler source and `bin/lumel.exe` 1.4.0 stay in the repository untouched.

## Earlier releases

- **LUMEL Learn 1.1.0 + Lumel 1.4.0:** one folder for everything, 240 lessons,
  24 projects, offline MP3 narration, `fmt`/`lint`/`new`/`repl`, and the
  `regex`, `hash`, and `ids` modules. This release stays available unchanged.
- **LUMEL Learn 1.0.0 + Lumel 1.3.0:** the real desktop window, combined
  setup, 60 lessons, 12 projects, 19 slide lessons, and WAV narration.
