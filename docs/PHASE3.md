# Lumel 2.0.0 - Phase 3 and later work

Date: 2026-12-20. This continues `docs/PHASE2.md` on the separate 2.0 core.
The old 1.4 release (`bin/lumel.exe`, tag/commit `65a437e`) was not changed.
No commit, push, or pull request was made.

## Automatic memory (plan Phase 3)

Implemented as a conservative mark-sweep tracing collector in
`runtime/v2_gc.h`, placed first in the embedded runtime by
`tools/embed_v2.py`. See `docs/MEMORY.md` for the full description, API and
limits.

- Reclaims acyclic garbage and reference cycles (records, lists, closures).
- Roots: C stack, saved registers, registered globals, and marked objects.
- Doubly linked block list, O(1) unlink on `realloc`, 32-byte header,
  constant-time size accounting, peak/used/allocation/collection counters.
- Automatic threshold starts at 1 MiB, grows with live data (`live * 2`), and
  jumps to at least 8 MiB when at least half the heap survives, so programs
  with a large live working set collect rarely while allocation-heavy
  programs keep a small peak.
- Task threads: automatic collection pauses while spawned task threads run and
  resumes at join (`await`) or explicit collection.
- New builtins `memory_used`, `memory_peak`, `memory_allocations`,
  `memory_collections`, `memory_os_peak_kb`, `memory_collect`; new standard
  module `stdlib/memory.lml` (25 modules total); tests in
  `tests2/15_memory.lml`.
- Debug controls `LUMEL_GC_STRESS=1`, `LUMEL_GC_THRESHOLD_KB`, and
  `LUMEL_GC_REPORT=1`.

The language plan suggested reference counting with cycle collection and said
not to hide a tracing collector. This build uses a tracing collector instead
of reference counting. It is documented, measurable, and exposed to programs.
Deterministic reference counting and copy-on-write containers are not
implemented.

## Compiler and runtime work (plan Phases 2, 4, 5 where feasible)

- Unboxed locals: local variables that are not captured by a lambda live in a
  direct C `LmValue` instead of a heap cell. Lambdas trigger capture analysis
  (`scan_lambda_refs`), and only captured variables stay in cells.
- Typed `number` locals, parameters and loop variables compile to raw C
  `double` (`ScopeVar.numtype`), with raw arithmetic helpers
  `lm2_num_div` / `lm2_num_mod` for the zero checks.
- Numeric literals are emitted as C double constants instead of
  `strtod("...")` at run time.
- Pure statements and pure loop bodies skip `lm2_set_loc` when they cannot
  raise an error; line tracking stays for statements that can fail.
- Interpolated text (`"a {x} b"`) is flattened into one `lm2_concat` call that
  builds the result once, instead of a chain of `+` allocations. Integer
  display uses a small integer formatter instead of `snprintf`.
- Immutable text literals point at the C string constant
  (`lm2_text_const`) instead of allocating a copy each time.
- 2.0 records and struct fields use one compact managed block for the record
  header, value slots, key pointer slots and key text; single-field record
  literals reserve room for a few fields. Field names from generated code and
  literal keys in `put(rec, "key", value)` are used directly instead of being
  copied per call.
- CLI tools added in `compiler/v2/main.c`: `lumel fmt <file> [--check]` and
  `lumel repl` (line-by-line compile and run). Both are covered by
  `tools/test_v2.py` CLI checks.

## Benchmarks (plan Phase 5)

`benchmarks/` holds the same workloads in Lumel, Rust, C++, and Goose
(v2026.6). `benchmarks/run_benchmarks.py` builds all four, checks that each
prints the same checksum, measures whole-process wall time (best of N after a
warm-up) and peak working set from the OS, and writes
`build/benchmarks/results.md` and `results.json`. Results and an honest
analysis are in `docs/BENCHMARKS.md`.

## Verification in this phase

See the final section of `docs/BENCHMARKS.md` for the benchmark run and the
test log summary. The checks are:

- `python tools/test_v2.py` (new tests, old tests with the 2.0 core, all
  stdlib imports, `fmt`/`repl` CLI checks).
- `LUMEL_GC_STRESS=1 python tools/test_v2.py` (full suite, collection before
  every allocation).
- `python benchmarks/run_benchmarks.py` (all five benchmark tasks).
- Old release checks: `bin/lumel.exe version`, `bin/lumel.exe verify`, and the
  12 old tests with the unchanged old binary.

Latest checks on 2026-12-20:

- `tools/build_v2.bat`: exit 0; `build/v2/lumel2.exe verify` reports all 43
  embedded parts match the manifest.
- `python tools/test_v2.py`: new tests 21 passed, 0 failed; legacy tests 12
  passed, 0 failed; stdlib imports ok (27 modules); CLI checks ok, including
  the package manager and `--gui` engine mode.
- Earlier `LUMEL_GC_STRESS=1 python tools/test_v2.py`: new tests 18 passed,
  0 failed; legacy tests 12 passed, 0 failed; stdlib imports ok; CLI checks
  ok (before tests 18 to 20 and the package/GUI checks were added).
- `bin/lumel.exe version` prints `lumel 1.4.0`; `bin/lumel.exe verify`
  reports all 26 embedded parts match the manifest.
- Learn checks: `check_content.py` passed (240 lessons, 24 projects, 49
  sample/project runs); engine `smoke_engine.py` and `test_setup.py` passed.
- Linguist assets: `sync_samples.py` and `validate_assets.py` passed (156
  checks).

Only Windows 11 x64 with MSVC was run here. `tools/build_v2.sh` and the POSIX
GC stack code were not run on Linux or macOS hardware. Anthropic's Rattle was
not run: see the Rattle section in `docs/BENCHMARKS.md`.

## Updates after the first audit

- Fixed a truncation bug in interpolated text with more than about 127
  parts: `compiler/v2/gen_expr.c` now uses dynamic stacks. Added
  `tests2/16_wide_interp.lml` (220-part and 180-part interpolations).
- The GC mark worklist now exits with an out-of-memory error instead of
  skipping a child if the worklist cannot grow (`runtime/v2_gc.h`).
- Strengthened `tests2/15_memory.lml`: closure cycle with root dropped by a
  helper task return, live cycle kept across a collection, self-containing
  list cycle, and `memory_collect()` returning `false` while a spawned task
  runs.
- Added `tests2/17_checks.lml` with 318 focused regression checks.
- Removed dead formatter code and the unused GC report flag; the benchmark
  harness now reads checksums from `benchmarks/expected-checksums.txt`.

## Not done

- Deterministic reference counting and copy-on-write lists/records.
- Full static type checking, optional type checking, traits, generic
  constraints, generators, or numeric promotion checks; annotations are
  parsed and used for enums, structs and methods, but runtime values remain
  dynamic.
- Compiler arenas; the compiler uses heap nodes until process exit.
- Android APK and Wi-Fi sync are not implemented. Real `--gui` desktop
  builds, the package manager, installers, and the 2.0.0 release pipeline are
  implemented. The 240-lesson course text and narration are kept; the in-app
  code reference updates one command example for 2.0.0.
- The old 1.4.0 compiler, old build files, and the old v1.1.0 release stay
  unchanged. The 2.0.0 core builds `build/v2/lumel2` and is staged as
  `bin/lumel` by the 2.0.0 packages.
