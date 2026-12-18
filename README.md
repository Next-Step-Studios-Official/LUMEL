# lumel

lumel is a scripting and programming language by Next Step Studios. It compiles `.lml` files to native Windows programs.

Everything needed to install and use lumel is in one lowercase file: `bin/lumel.exe`. The setup wizard, compiler, runtime, 15 standard library modules, terms of service and a Unicode 16 database are all inside that file.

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
```

`--dry-run` shows the steps without changing the computer. `--yes` prints the terms, accepts them and uses the default options. `--no-path` skips the PATH change. `--no-link` skips the `.lml` file link. `--dir path` or `--prefix path` sets a different install folder. `lumel terms` prints the full Terms of Service and Terms of Use. `lumel uninstall [--dir path]` removes the install, the PATH entry and the `.lml` link. It removes a folder only when it contains `settings.toml` or `bin\lumel.exe`, and it rejects drive roots, your user folder and relative paths.

## Use

```bat
bin\lumel.exe version
bin\lumel.exe modules
bin\lumel.exe build hello.lml -o hello.exe
hello.exe
```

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

The build uses MSVC. Set `LUMEL_VCVARS` to the full path of `vcvars64.bat` if Visual Studio is installed in a different place.

The build compiles a small C seed, embeds the runtime, library, terms and Unicode data, builds the compiler, and then builds the compiler again with itself. The final output is `bin/lumel.exe`. A temporary `build_tmp` folder is removed at the end.

The executable is over 16 MB because it carries real data and code. It has no padding.

Building a program with `lumel build` needs MSVC on the machine. `lumel version`, `lumel modules`, `lumel check`, `lumel terms` and `lumel unicode` work without it.

## Status

lumel is early and still growing. It is not yet as large as Rust or C++, and it cannot yet promise the memory efficiency of Rust or C++. See [START_HERE.md](START_HERE.md) for the full reference.
