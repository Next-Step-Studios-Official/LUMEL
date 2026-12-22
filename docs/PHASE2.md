# Lumel 2.0.0 - Phase 2 status (runtime and compiler core)

Date: 2026-12-20. This phase adds a separate 2.0 core beside the 1.4 release.
No published release or tag, `bin/lumel.exe`, `compiler/lumel.lml`,
`tools/embed.lml` or old build script was changed.

## What was added

- `compiler/v2/` - C compiler for the 2.0 core:
  - `lexer.c`, `parse_expr.c`, `parse_stmt.c`, `parse_util.c`, `codegen.c`,
    `gen_expr.c`, `util.c`, `main.c`, `lumel2.h`.
  - CLI: `version` (prints `lumel 2.0.0`), `help`, `check <file>`,
    `build <file> -o <out> [--gui] [--wait]`.
  - The compiler embeds the runtime and stdlib modules, writes C source to the
    temp folder, then calls the C compiler (MSVC through `vcvars64.bat`, or
    `LUMEL_CC` when set to a gcc-style compiler).
- `runtime/v2_a.h` .. `v2_e.h` - 2.0 runtime core, appended after
  `runtime/runtime_core.h` only in programs built by the 2.0 compiler.
- `runtime/runtime_core.h` - additive hooks only (12 lines): seven NULL-default
  function pointers used when a value kind is >= 7 (the new 2.0 kinds). Old
  1.4 programs never set them and keep the old runtime behavior.
- `tools/embed_v2.py` - builds `build/v2/embed_v2.h` from the runtime parts and
  `stdlib/*.lml`.
- `tools/build_v2.bat`, `tools/build_v2.sh` - build `build/v2/lumel2.exe`.
- `tools/test_v2.py` - builds and runs `tests2/*.lml`, the old `tests/*.lml`
  with the 2.0 core, and a program that imports all bundled stdlib modules.
- `tests2/` - 15 cases: 14 run tests and one expected compile failure
  (exhaustiveness); see Verification.

## Language and runtime work in this phase

- Old 1.4 syntax stays supported: `task`, `make`, `set`, `say`, `if`, `while`,
  `for each`, records, lists, imports and all old stdlib modules. All 24
  stdlib modules parse and compile together (including `hash`/`ids`, whose
  literal strings like `"{|}"` stay literal because a brace group is treated
  as interpolation only when its content starts like an expression).
- Values: number, boolean, nothing, text, list, record plus new task, cell,
  set, tuple, bytes, decimal, bigint, datetime, error, result, struct, enum,
  channel, task handle.
- Types and generics:
  - Annotations are parsed (lowercase names, optional `text?`, generic
    parameters like `task f<T>(x: T)` and `struct Box<T>`), including
    call-site forms `identity<number>(5)` and `Box<number> { value: 9 }`.
  - Generic parameters are erased: values work dynamically.
  - Struct and enum types are inferred from constructors when no annotation is
    present; enum types are checked for exhaustive `match` arms (missing
    variants are a compile error, including through `or` patterns).
  - Full static type checking is not implemented (values remain dynamic).
- Structs: declarations with field types, struct literals, positional and
  named construction, field mutation, equality, display, and methods declared
  as `task Type.method(...)` with `self`. Method calls accept default and
  named arguments (for example `p.move(dx: 2, dy: 3)`).
- Enums / tagged unions: variants with or without payload, constructors
  `Enum.variant(...)`, display, equality, type name.
- `match`: number/text/boolean/nothing literals, enum variant payload patterns,
  list and tuple patterns, name binding, `or` patterns (bounds names must match
  in every part), guards (`if`), `else` wildcard, and exhaustiveness checking
  for enum subjects.
- Tasks, lambdas and closures: first-class task values, `task(x) { ... }`
  lambdas (including directly recursive lambdas bound with `make f = task...`),
  mutable captured cells (including nested closures and per-call captures),
  default arguments, named arguments, variadic `name...` parameters,
  method-call syntax on text/list/record/set/decimal/etc and on user tasks
  registered by type.
- Strings: `"Hello, {name}!"` interpolation with arbitrary expressions inside
  `{}` (including nested calls with text arguments such as
  `"{trim("  x  ")}"`), `{{` / `}}` for literal braces, legacy single braces
  whose group does not look like an expression stay literal, triple-quoted
  multiline text, raw `r"..."` / `r"""..."""`, escapes. `d` and `n` number
  suffixes make decimal and bigint literals.
- Numbers: `number`, exact-scale `decimal` (+ - * /, comparisons, equality),
  arbitrary-limb `bigint` (+, -, *, /, %, comparisons; general long division),
  `datetime` (parts, UTC parse, fields, comparisons, display), `bytes`
  (from text/list/number, length, indexing, contains, concat), `set`
  (literal, `set_of`, add, contains, union, equality), `tuple`.
- Control: `for i in a..b` (inclusive), `for x in xs`, `while`, `break`,
  `continue`, `if` expressions with `else if`, destructuring `make [a, b]`,
  `make (a, b)`, `make {x, y}`, and function-scope `defer` (last-in first-out
  on return, normal end and exception unwinding, including top-level main).
- Errors: `error(message[, code[, data]])`, `ok(value)`, `is_error`, `is_ok`,
  `result.value`, `error.message/.code/.data/.file/.line`, `throw` with errors
  or other values, `try { } catch e { }` catching thrown errors and runtime
  errors from old builtins, `?` unwrapping results and rethrowing errors,
  uncaught error output with file:line:col and a task trace.
- Line tracking: every statement sets runtime location; errors capture
  file/line/column on throw; task frames record call-site locations.
- Concurrency: `spawn task(args)` / `async task(args)` start a thread and
  return a task handle, `await handle` joins and rethrows task errors,
  `channel([capacity])`, `send`, `receive`, `close_channel` for buffered and
  unbuffered channels. Runtime state is thread-local.
- `say` prints and continues; `show(value)` prints and waits for Enter.
- Imports: `import "math" as m` builds an alias record of the module tasks;
  `from math import sum, clamp` imports names; embedded stdlib modules and
  local modules beside the source file are supported; duplicate imports are
  safe.
- Shared runtime: the 2.0 dispatcher exposes the old builtins (text, file,
  math, http, window, crypto, etc.) through `lm2_builtin`, so old programs and
  stdlib keep working.

## Later update (2026-12-20)

Phase 3, feasible parts of Phases 4-5, automatic memory and benchmarks were
added after this Phase 2 record. See `docs/PHASE3.md`, `docs/MEMORY.md` and
`docs/BENCHMARKS.md`. The stdlib now has 27 modules, including `memory`,
`zip`, `sqlite`, and `json`. ZIP, SQLite, JSON decode, `lumel pkg`, and real
`--gui` desktop builds are implemented. `tools/test_v2.py` covers those
features, and `benchmarks/` compares Lumel with Rust, C++ and Goose.

Full local checks on 2026-12-20: `tools/build_v2.bat` exit 0 with all 43
embedded parts verified; `python tools/test_v2.py` new tests 21 passed, 0
failed, legacy tests 12 passed, 0 failed, stdlib imports ok (27 modules), CLI
checks ok (including `pkg` and `--gui` engine mode); Learn `check_content.py`
passed (240 lessons, 24 projects, 49 sample/project runs); Learn
`smoke_engine.py` and `test_setup.py` passed; Linguist asset validation
passed (156 checks). Linux and macOS builds were not run on this Windows PC.

## Verification at the end of Phase 2 (historical; see the later update above
for current 2.0.0 checks)

- `python tools/test_v2.py`: new tests 15 passed, 0 failed; legacy tests 12
  passed, 0 failed (using `build/v2/lumel2.exe`); stdlib imports ok (all
  bundled modules imported into one program, built and run).
- Old release check: `bin/lumel.exe version` prints `lumel 1.4.0`;
  `bin/lumel.exe verify` reports all 26 embedded parts match the manifest; all
  12 old tests pass when built and run with the unchanged `bin/lumel.exe`.
- Tested on Windows 11 x64 only. `tools/build_v2.sh` was added but not run on
  Linux or macOS hardware.

## Not done in this phase (known gaps)

- At the end of Phase 2, automatic memory management was not yet implemented.
  It is now implemented as a conservative tracing collector (mark-sweep with
  cycle reclamation) in `runtime/v2_gc.h`; see `docs/MEMORY.md`. Reference
  counting and copy-on-write containers are still not implemented. `defer` is
  implemented.
- Generators are not implemented.
- Full static type checking, optional value checks, numeric type promotion
  rules and compile-time conversion checks are not implemented; annotations
  are parsed and used for enum exhaustiveness and method resolution, values
  remain dynamic.
- No traits; no generic constraints; generics are erased at runtime.
- `--gui` now builds a real desktop window app through the embedded host
  (WebView2 on Windows, WebKit on macOS and Linux). The Learn engine is built
  without `--gui` and uses the window protocol.
- The 2.0.0 core is the official compiler for the 2.0.0 release line and its
  installers. The old 1.4.0 compiler, old build files, and the old v1.1.0
  release stay unchanged.
