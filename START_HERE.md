# lumel 1.1.0

lumel is a scripting and programming language. It compiles `.lml` files to Windows programs.
The compiler, standard library and installer are written in `.lml`.
The seed compiler and runtime are small plain C files.

## One file: `bin/lumel.exe`

The `bin` folder holds one file: lowercase `lumel.exe`.
Inside it are the compiler, the runtime, the 15 standard library modules and the installer commands.
There is no `dist` folder, no `payload` folder and no installer file.

Commands:

```
lumel version
lumel help
lumel modules
lumel check file.lml
lumel build file.lml -o out.exe
lumel install
lumel uninstall
```

`lumel install` copies `lumel.exe` to `%USERPROFILE%\.lumel\bin\lumel.exe`, adds that folder to the
user PATH and sets the `.lml` file link. `lumel uninstall` removes them.

## Rebuild from zero

From `D:\lumel` in Git Bash:

```
MSYS_NO_PATHCONV=1 cmd.exe /c "D:\lumel\rebuild.bat" < /dev/null
```

Or from `cmd.exe`:

```
rebuild.bat
```

The build uses a temporary `build_tmp` folder and removes it at the end. It does this:

1. `build_seed.bat` builds the plain-C seed in `build_tmp`.
2. `tools/embed.lml` turns `runtime/runtime_core.h` and `stdlib/*.lml` into `compiler/embedded.lml`.
3. The seed builds stage 1 from the embedded data plus `compiler/lumel.lml`.
4. Stage 1 builds stage 2 from the same source.
5. The result is copied to `bin/lumel.exe`, and `bin` is cleared of all other files first.

Set `LUMEL_VCVARS` to the full path of `vcvars64.bat` if Visual Studio is in a different place.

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
`import "name"` checks the library inside `lumel.exe` first. If there is no built-in module with that
name, it loads `name.lml` from the folder that holds the source file. A user module can import
built-in modules and other user modules from its own folder.

## Built-in calls

Core: `say`, `err`, `exit`, `text`, `number`, `type`, `count`, `args`, `exe_path`, `env`, `run_tool`, `input`.

Math: `abs`, `sqrt`, `power`, `ceil`, `floor`, `round`, `min`, `max`, `sin`, `cos`, `tan`, `log`, `exp`, `random`.

Text: `split`, `join`, `trim`, `lower`, `upper`, `starts_with`, `ends_with`, `contains`, `replace`, `reverse`, `slice`, `find`.

List and record: `append`, `remove`, `find`, `sort`, `index`, `put`, `get`, `has`, `drop`, `keys`.

File and path: `read_path`, `write_path`, `file_exists`, `remove_file`, `make_dir`, `list_dir`, `path_join`, `file_name`, `dir_name`, `temp_dir`, `temp_path`, `copy_file`, `file_size`, `read_lines`, `write_lines`.

Time and system: `clock_ms`, `sleep_ms`, `env`, `run_tool`, `c_compile`.

## Language features

- Values: numbers, text, true/false, nothing, lists, records.
- Statements: `make`, `set`, `if`/`else`, `while`, `for each`, `task`, `return`.
- Expressions: arithmetic, comparisons, `and`, `or`, `not`, list and record literals, field access, indexing.
- Tasks: named tasks with arguments and `return`.
- Modules: `import "name"` loads a module from inside `lumel.exe`.
- Output: native Windows x64 programs through MSVC.

## Tests

`tests/01_hello.lml` to `tests/11_user_module.lml` cover the core language, built-in calls, records,
sorting, imports, duplicate imports, transitive imports, user modules and all 15 modules.

## Limits

- Windows x64 only for now.
- `lumel build` needs MSVC on the machine. It finds `vcvars64.bat` through the Visual Studio path or `LUMEL_VCVARS`.
- `lumel version`, `lumel modules` and `lumel check` work without MSVC.
- lumel is still growing. It does not yet match every feature of Rust or C++.
- The binary is about 460 KB because it contains real code and library text. It is not padded.
