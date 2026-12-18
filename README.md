# lumel

lumel is a scripting and programming language by Next Step Studios. It compiles `.lml` files to native programs for Windows, Linux and macOS.

Lumel Learn is a full offline course app written in Lumel: https://github.com/Next-Step-Studios-Official/lumel/releases (release 1.0.0) and source at https://github.com/Next-Step-Studios-Official/lumel-learn.

Everything needed to install and use lumel is in one lowercase file: `bin/lumel.exe`. The setup wizard, compiler, runtime, 15 standard library modules, terms of service and a Unicode 16 database are all inside that file. The exe also has the Lumel icon and Windows file properties: product name, version 1.3.0.0, company and copyright.

Docs page: https://next-step-studios-official.github.io/lumel

## Setup wizard

Run `bin\lumel.exe` with no arguments, or run `bin\lumel.exe install`, to start the setup wizard. It works like the Rust setup tool:

1. Shows the Terms of Service and Terms of Use and asks you to type `yes` to accept them.
2. Asks for the install folder (default `%USERPROFILE%\.lumel`).
3. Asks whether to add the folder to your user PATH.
4. Asks whether to set the `.lml` file link.
5. Shows a review and asks you to proceed.
6. Installs, verifies the files and reports success.

The install layout follows the Rust setup tool:

```
%USERPROFILE%\.lumel\
  settings.toml
  bin\lumel.exe
  toolchains\1.3.0-x86_64-pc-windows-msvc\bin\lumel.exe
  cache\
  downloads\
  tmp\
```

`lumel settings` prints the settings file.

Useful options:

```bat
bin\lumel.exe install --dry-run
bin\lumel.exe install --yes
bin\lumel.exe install --yes --no-path --no-link --dir C:\path\to\folder
bin\lumel.exe terms
bin\lumel.exe uninstall
bin\lumel.exe contents
bin\lumel.exe verify
```

`--dry-run` shows the steps without changing the computer. `--yes` prints the terms, accepts them and uses the default options. `--no-path` skips the PATH change. `--no-link` skips the `.lml` file link. `--dir path` or `--prefix path` sets a different install folder. `lumel terms` prints the full Terms of Service and Terms of Use. `lumel uninstall [--dir path]` removes the install, the PATH entry and the `.lml` link. It removes a folder only when it contains `settings.toml` or `bin\lumel.exe`, and it rejects drive roots, your user folder and relative paths.

## Use

```bat
bin\lumel.exe version
bin\lumel.exe modules
bin\lumel.exe build hello.lml -o hello.exe
hello.exe
```

## What is inside lumel.exe

You do not have to trust a claim. Run these commands to see and check the embedded parts:

```bat
bin\lumel.exe contents
bin\lumel.exe verify
```

`lumel contents` lists all 18 embedded parts: the runtime, all 15 standard library modules, the terms and the Unicode database. For each part it computes and shows the live size, line or record count and SHA-256 hash. It also shows the exe size and the bytes used by embedded text.

`lumel verify` computes each hash again and compares it with the build-time manifest stored in the exe. It prints `ok` for each part and fails if any part does not match.

The embedded audit found no unused library modules, no unused runtime functions, no unused compiler tasks or globals, and no mismatch between the 75 built-in calls in the compiler, seed and runtime. The Unicode database is 15,438,447 bytes and 294,579 records; it powers `lumel unicode info` and `lumel unicode search`, and compiled programs do not include it.

`lumel verify` proves that the embedded parts match the manifest inside this file. A rebuild makes both again, so `lumel verify` does not prove who built the file. To check provenance, rebuild from source or compare the exe SHA-256 with a trusted copy.

## Use in VS Code and RS Code

The extension is in `editors/vscode/`. The ready-to-install package is `editors/vscode/lumel-1.3.0.vsix`.

1. Open the Extensions view (`Ctrl+Shift+X`) in VS Code or RS Code.
2. Select the `...` menu and select **Install from VSIX...**.
3. Choose `editors/vscode/lumel-1.3.0.vsix` and reload the window if asked.

You can also install from a terminal:

```bat
code --install-extension editors\vscode\lumel-1.3.0.vsix
```

For RS Code, use its CLI:

```bat
"%LOCALAPPDATA%\Programs\RSCode\bin\rscode.cmd" --install-extension editors\vscode\lumel-1.3.0.vsix
```

After install, reload VS Code or RS Code if it was open (**Developer: Reload Window**). Then open any `.lml` file. You get syntax colors, the Lumel file icon, snippets, red squiggles for errors, and a play button on the tab bar. **Lumel: Build and Run File** builds the file and runs it in a terminal, so `input(...)` works. **Lumel: Check File** checks it without running; saving also checks when `lumel.checkOnSave` is on.

Set `lumel.compilerPath` in Settings, or run **Lumel: Choose lumel.exe**, to point the extension at `lumel.exe`. If the setting is empty, the extension finds `bin\lumel.exe` in the open folder, `%USERPROFILE%\.lumel\bin\lumel.exe`, or `lumel.exe` on PATH. The extension has no npm dependencies. See [editors/vscode/README.md](editors/vscode/README.md) for full steps.

Other editors can use the TextMate grammar in `editors/vscode/syntaxes/lumel.tmLanguage.json` and the snippets in `editors/vscode/snippets/lumel.json`.

## Standard library

The standard library is written in lumel and stored inside `lumel.exe`.

```lumel
import "math"
import "sorting"
import "json"

say(is_prime(29))
say(join(merge_sort([5, 1, 4, 2, 3]), ","))
say(json_encode({ name: "Ada", nums: [1, 2] }))
```

Modules: `math`, `list`, `text`, `record`, `stats`, `sorting`, `set`, `matrix`, `datetime`, `geometry`, `paths`, `json`, `file`, `time`, `random`.

`import "name"` checks the built-in library first. If no built-in module has that name, it loads `name.lml` from the folder that holds the source file.

## Unicode lookup

`lumel.exe` carries a Unicode 16.0 database with 294,579 character records. It does not go into programs that you compile, so your programs stay small.

```bat
bin\lumel.exe unicode info U+1F600
bin\lumel.exe unicode search snowflake
```

## Build from source

```bat
rebuild.bat
```

On Linux or macOS, use the POSIX build path:

```sh
sh tools/build_unix.sh
```

This needs a C compiler (`cc`, `gcc` or `clang`) and produces `bin/lumel` for that system.
The Windows build uses MSVC. Set `LUMEL_VCVARS` to the full path of `vcvars64.bat` if Visual Studio is installed in a different place.

The build compiles a small C seed, compiles the Windows icon and version resource with `rc.exe`, embeds the runtime, library, terms, Unicode data and a SHA-256 manifest, builds the compiler, and then builds the compiler again with itself. The final output is `bin/lumel.exe`. A temporary `build_tmp` folder is removed at the end. `assets/lumel.ico`, `assets/lumel-256.png` and `assets/lumel.svg` hold the icon; `tools/make_icon.py` rebuilds them. `windows/lumel.rc` holds the icon and version resource.

The executable is over 16 MB because it carries real data and code. It has no padding. `lumel contents` shows where the bytes go, and `lumel verify` checks the embedded parts against their hashes.

Building a program with `lumel build` needs MSVC on Windows, or a C compiler on Linux and macOS. `lumel version`, `lumel modules`, `lumel check`, `lumel terms` and `lumel unicode` work without a C compiler. Use `lumel build file.lml -o app.exe --gui` on Windows to build an app without a console window.

## New in 1.3.0

- Screen tools: `http_listen`, `http_accept`, `http_respond`, `http_redirect`, `open_url`, `url_decode`. A Lumel program can now serve a local web app and open it in the browser.
- `--gui` build flag for Windows apps with no console window.
- Linux and macOS build support through `tools/build_unix.sh`.

## Status

lumel is early and still growing. It is not yet as large as Rust or C++, and it cannot yet promise the memory efficiency of Rust or C++. See [START_HERE.md](START_HERE.md) for the full reference and [LANGUAGE_PLAN.md](LANGUAGE_PLAN.md) for the research plan on authoring ease and memory efficiency.
