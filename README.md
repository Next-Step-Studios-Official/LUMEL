# lumel

lumel is a scripting and programming language by Next Step Studios. It compiles `.lml` files to native Windows programs.

Everything needed to use lumel is in one lowercase file: `bin/lumel.exe`. The compiler, runtime, 15 standard library modules and install commands are all inside that file.

Docs page: https://next-step-studios-official.github.io/lumel

## Use

```bat
bin\lumel.exe version
bin\lumel.exe modules
bin\lumel.exe build hello.lml -o hello.exe
hello.exe
```

Install for the current user:

```bat
bin\lumel.exe install
```

This copies `lumel.exe` to `%USERPROFILE%\.lumel\bin\lumel.exe`, adds that folder to the user PATH and sets the `.lml` file link. Remove it with `lumel.exe uninstall`.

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

Building a program needs MSVC on the machine. Set `LUMEL_VCVARS` to the full path of `vcvars64.bat` if Visual Studio is installed in a different place. `lumel version`, `lumel modules` and `lumel check` work without MSVC.

## Build from source

```bat
rebuild.bat
```

The build uses MSVC. Set `LUMEL_VCVARS` to the full path of `vcvars64.bat` if Visual Studio is in a different place.

The build compiles a small C seed, embeds the runtime and library, builds the compiler, and then builds the compiler again with itself. The final output is `bin/lumel.exe`. A temporary `build_tmp` folder is removed at the end.

## Status

lumel is early and still growing. It is not yet as large as Rust or C++. The executable has no padding: its size comes from real compiler, runtime and library code.

See [START_HERE.md](START_HERE.md) for the full reference.
