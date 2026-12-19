# lumel 1.3.0

lumel is a scripting and programming language. It compiles `.lml` files to native programs on Windows, Linux and macOS.
The compiler, standard library, setup wizard and terms are written in `.lml` or plain text.
The seed compiler and runtime are small plain C files.

## One file: `bin/lumel.exe`

The `bin` folder holds one file: lowercase `lumel.exe`.
Inside it are the setup wizard, compiler, runtime, 15 standard library modules, the Terms of Service and a Unicode 16 database with 294,579 records.
The file is over 16 MB. It has no padding.
The exe has the Lumel icon and Windows file properties: product name Lumel, version 1.3.0.0, company Next Step Studios.
Run `lumel contents` to see every embedded part with its size and SHA-256 hash, and run `lumel verify` to check those hashes against the build manifest.
There is no `dist` folder, no `payload` folder and no separate installer file.

## Setup wizard

Run `lumel.exe` with no arguments, or run `lumel.exe install`, to start the setup wizard.
It works like the Rust setup tool:

1. Shows the Terms of Service and Terms of Use and asks you to type `yes` to accept them.
2. Asks for the install folder (default is `%USERPROFILE%\.lumel`).
3. Asks whether to add the install folder to the user PATH.
4. Asks whether to set the `.lml` file link.
5. Shows a review and asks you to proceed.
6. Creates the Rust-style layout, copies `lumel.exe`, writes `settings.toml`, verifies it, adds the chosen options and reports success.

The default layout follows the Rust setup tool:

```
%USERPROFILE%\.lumel\
  settings.toml
  bin\lumel.exe
  toolchains\1.3.0-x86_64-pc-windows-msvc\bin\lumel.exe
  cache\
  downloads\
  tmp\
```

Options:

```
lumel.exe install --dry-run
lumel.exe install --yes
lumel.exe install --yes --no-path --no-link --dir C:\path\to\folder
lumel.exe terms
lumel.exe settings
lumel.exe uninstall [--yes] [--dir path]
```

`--dry-run` shows the steps without changing the computer.
`--yes` prints the terms, accepts them and uses the default options.
`--no-path` skips the PATH change. `--no-link` skips the `.lml` file link.
`--dir path` or `--prefix path` sets a different install folder.
`lumel terms` prints the full Terms of Service and Terms of Use.
`lumel settings` prints `settings.toml`.
`lumel uninstall` removes the install folder, the PATH entry and the `.lml` link. It removes a folder only when it contains `settings.toml` or `bin\lumel.exe`. It rejects drive roots, your user folder and relative paths.

## Other commands

```
lumel version
lumel help
lumel modules
lumel check file.lml
lumel build file.lml -o out.exe
lumel build file.lml -o out.exe --gui
lumel contents
lumel verify
lumel unicode info U+1F600
lumel unicode search snowflake
```

`lumel unicode info` finds one record in the built-in Unicode 16 database.
`lumel unicode search` finds records by text, up to 50 matches.
The Unicode database is only in `lumel.exe`, not in programs that you compile.

## What is inside the exe

`lumel contents` lists the 18 embedded parts: the runtime, 15 standard library modules, the terms and the Unicode database.
It shows the live size, line or record count and SHA-256 hash of each part.
`lumel verify` recomputes each hash and compares it with the manifest stored in the exe. It prints `ok` for every part, or `FAIL` if a part does not match.
The manifest is generated at build time by `tools/embed.lml`, so a part cannot change without `lumel verify` reporting it.

The embedded audit found no unused library modules, no unused runtime functions, and no unused compiler tasks or globals.
All 75 built-in calls match across the compiler, the C seed and the runtime.
`lumel verify` proves that the embedded parts match the manifest inside this file; it does not prove who built the file, because a rebuild makes both again. Rebuild from source or compare the exe SHA-256 with a trusted copy to check provenance.
The Unicode database is 15,438,447 bytes; it powers `lumel unicode` and is not copied into compiled programs.

## Use in VS Code and RS Code

The extension is in `editors/vscode/`. The ready-to-install package is `editors/vscode/lumel-1.3.0.vsix`.

1. Open the Extensions view (`Ctrl+Shift+X`).
2. Select the `...` menu and select **Install from VSIX...**.
3. Choose `editors/vscode/lumel-1.3.0.vsix` and reload the window if asked.

Terminal install for VS Code:

```bat
code --install-extension editors\vscode\lumel-1.3.0.vsix
```

Terminal install for RS Code:

```bat
"%LOCALAPPDATA%\Programs\RSCode\bin\rscode.cmd" --install-extension editors\vscode\lumel-1.3.0.vsix
```

Reload VS Code or RS Code if it was open (**Developer: Reload Window**). Then open any `.lml` file. The extension gives syntax colors, the Lumel file icon, snippets, error squiggles on save, and a play button on the tab bar.
**Lumel: Build and Run File** builds the file and runs it in a terminal so `input(...)` works.
**Lumel: Check File** checks without running. The setting `lumel.checkOnSave` controls the check on save (default: on).

Set `lumel.compilerPath` in Settings, or run **Lumel: Choose lumel.exe**, to point the extension at `lumel.exe`.
If the setting is empty, the extension looks for `bin\lumel.exe` in the open folder, `%USERPROFILE%\.lumel\bin\lumel.exe` and `lumel.exe` on PATH.
`editors/vscode/syntaxes/lumel.tmLanguage.json` and `editors/vscode/snippets/lumel.json` can also be used by other editors.

## Rebuild from zero

From `D:\lumel` in Git Bash:

```
MSYS_NO_PATHCONV=1 cmd.exe /c "D:\lumel\rebuild.bat" < /dev/null
```

Or from `cmd.exe`:

```
rebuild.bat
```

On Linux or macOS, build the compiler with `sh tools/build_unix.sh` (needs `cc`, `gcc` or `clang`). The result is `bin/lumel`.

The Windows build uses a temporary `build_tmp` folder and removes it at the end. It does this:

1. `build_seed.bat` builds the plain-C seed in `build_tmp`, then compiles `windows/lumel.rc` with `rc.exe` to embed the icon and version details.
2. `tools/embed.lml` turns `runtime/runtime_core.h`, `stdlib/*.lml`, `TERMS_OF_SERVICE.md` and `data/unicode_db.txt` into `compiler/embedded.lml`, with SHA-256 hashes in `g_manifest`.
3. The seed builds stage 1 from the embedded data plus `compiler/lumel.lml`.
4. Stage 1 builds stage 2 from the same source.
5. The result is copied to `bin/lumel.exe`, and `bin` is cleared of all other files first.

Set `LUMEL_VCVARS` to the full path of `vcvars64.bat` if Visual Studio is in a different place.

`compiler/embedded.lml` is generated by the build and is not stored in git.

## Standard library

All modules are written in lumel and are stored inside `lumel.exe`.
Use them with `import "name"`:

```
import "math"
import "sorting"
import "json"

say(is_prime(29))
say(join(merge_sort([5, 1, 4, 2, 3]), ","))
say(json_encode({ name: "Ada", nums: [1, 2] }))
```

Modules in this version:

- `math` - clamp, sum, average, gcd, lcm, is_even, is_prime, factorial, fibonacci, sign, square, cube, hypotenuse, deg_to_rad, rad_to_deg.
- `list` - sum_list, min_list, max_list, range_list, unique_list, flatten_list, take_list, drop_list, rotate_list, chunk_list.
- `text` - repeat_text, count_char, words, text_lines, unwords, pad_left, pad_right, capitalize, title_case, is_digits, is_alpha.
- `record` - merge_records, pick_record, omit_record, record_pairs, has_all.
- `stats` - mean, median, spread, variance, std_dev.
- `sorting` - insertion_sort, merge_lists, merge_sort, binary_search, is_sorted.
- `set` - set_add, set_union, set_intersection, set_difference, set_is_subset.
- `matrix` - make_matrix, matrix_add, matrix_transpose, matrix_multiply.
- `datetime` - leap_year, days_in_month, day_of_year, days_in_year.
- `geometry` - circle_area, circle_circumference, rectangle_area, triangle_area, distance.
- `paths` - path_extension, path_stem, path_without_ext, path_is_absolute.
- `json` - json_text, json_encode.
- `file` - append_line, ensure_dir, write_text, read_text, has_ext.
- `time` - now_ms, wait_ms, ms_to_seconds, elapsed_ms.
- `random` - random_int, random_bool, choice.

Repeated imports are loaded once. A module may import other modules.
`import "name"` checks the built-in library inside `lumel.exe` first.
If there is no built-in module with that name, it loads `name.lml` from the folder that holds the source file.
A user module can import built-in modules and other user modules from its own folder.

## Built-in calls

Core: `say`, `err`, `exit`, `text`, `sha256`, `number`, `type`, `count`, `text_at`, `text_find`, `text_part`, `args`, `exe_path`, `env`, `run_tool`, `input`.

Math: `abs`, `sqrt`, `power`, `ceil`, `floor`, `round`, `min`, `max`, `sin`, `cos`, `tan`, `log`, `exp`, `random`.

Text: `split`, `join`, `trim`, `lower`, `upper`, `starts_with`, `ends_with`, `contains`, `replace`, `reverse`, `slice`, `find`.

List and record: `append`, `remove`, `find`, `sort`, `index`, `put`, `get`, `has`, `drop`, `keys`.
Read a record field with a dot (`player.name`) or a text key (`player[key]` or `player["name"]`). `put` adds or changes a field and `drop` removes a field; both return the record. `get` reads a field with a default when it is missing.

File and path: `read_path`, `write_path`, `file_exists`, `remove_file`, `make_dir`, `list_dir`, `path_join`, `file_name`, `dir_name`, `temp_dir`, `temp_path`, `copy_file`, `file_size`, `read_lines`, `write_lines`.

Time and system: `clock_ms`, `sleep_ms`, `env`, `run_tool`, `c_compile`.

Screen: `http_listen`, `http_accept`, `http_respond`, `http_redirect`, `open_url`, `url_decode`.
Use these to serve a small app on `127.0.0.1` and open it in the browser. `http_accept` returns `[client, method, path, query, body]`; `http_respond` sends status, type and body; `http_redirect` sends a redirect; `open_url` opens a link in the default browser; `url_decode` decodes form text.

## Language features

- Values: numbers, text, true/false, nothing, lists, records.
- Statements: `make`, `set`, `if`/`else`, `while`, `for each`, `task`, `return`.
- Expressions: arithmetic, comparisons, `and`, `or`, `not`, list and record literals, field access, indexing.
- Tasks: named tasks with arguments and `return`.
- Modules: built-in modules and user `.lml` modules.
- Output: native programs for Windows x64 through MSVC, and for Linux and macOS through a POSIX C compiler. On Windows, `--gui` builds an app without a console window. The one-file lowercase `bin/lumel.exe` layout is kept for Windows; POSIX builds use `bin/lumel`.

## Tests

`tests/01_hello.lml` to `tests/12_sha256.lml` cover the core language, built-in calls, records,
sorting, imports, duplicate imports, transitive imports, user modules, all 15 modules and SHA-256.

## Limits

- Windows x64, Linux x64 and macOS (Intel and Apple Silicon) are supported. Compiled programs run on the system that built them.
- On Windows, `lumel build` needs MSVC. It finds `vcvars64.bat` through the Visual Studio path or `LUMEL_VCVARS`. On Linux and macOS, `lumel build` needs `cc`, `gcc` or `clang`.
- `lumel version`, `lumel modules`, `lumel check`, `lumel terms`, `lumel unicode` and the setup wizard work without MSVC.
- lumel is still growing. It does not yet match every feature of Rust or C++.
- The binary is over 16 MB because it contains real code and the Unicode 16 database. It is not padded.
- Memory efficiency is not yet at the level of Rust or C++. The runtime uses simple manual memory handling and does not yet have a borrow checker or a full garbage collector. See [LANGUAGE_PLAN.md](LANGUAGE_PLAN.md) for the researched plan.
