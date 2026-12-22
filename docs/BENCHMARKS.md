# Lumel 2.0.0 benchmarks against Rust, C++ and Goose

Date: 2026-12-20. Harness: `benchmarks/run_benchmarks.py` (best of 5 runs
after 1 warm-up). Sources: `benchmarks/<task>/<task>.{lml,rs,cpp,goose}`.
Every program prints the same first-line checksum; the harness checks it.

## Machine and tools

- Windows 11 x64 PC, AMD64 Family 25 Model 68 Stepping 1 (16 logical CPUs)
- Python 3.14.10, Git Bash
- Lumel 2.0 core: `build/v2/lumel2.exe` (`lumel 2.0.0`), MSVC 14.52 (Visual
  Studio 18 Community)
- Rust: `rustc 1.100.1 (20ddd0171 2026-11-25)`, `rustc -O`
- C++: MSVC `cl /nologo /O2 /EHsc /std:c++17`
- Goose: `goose v2026.6 (runtime 7dae532b125a)`, `goose build`
  (Windows x64 release from https://github.com/aardappel/goose)

Times are whole-process wall time from Python `perf_counter`, including
process start-up and output. Peak memory is the OS peak working set for the
whole process, sampled from `GetProcessMemoryInfo` while it runs. Every
program has roughly a 10 MiB baseline working set on this machine, so compare
the columns, not the absolute floor. These are one machine and one point in
time; other desktop work can change wall times by a few percent, so use the
ratios and re-run the harness on a quiet machine for new numbers.

## Results

Best wall time in ms, peak working set in MB.

| Task                | Lumel 2.0 |       Rust |       C++ |     Goose |
| ------------------- | --------: | ---------: | --------: | --------: |
| `loop` time (ms)    |    189.25 | **147.55** |    193.27 |    184.31 |
| `loop` peak (MB)    |     10.38 |      10.23 |     10.18 |     10.18 |
| `strings` time (ms) |     37.76 |      28.47 |     27.56 | **24.80** |
| `strings` peak (MB) |     18.72 |      10.73 |     10.73 |     10.97 |
| `records` time (ms) |     43.16 |      25.49 | **24.74** |     26.73 |
| `records` peak (MB) |     17.76 |      10.54 |     10.48 |     10.49 |
| `churn` time (ms)   |     48.79 |      30.18 |     27.72 | **24.70** |
| `churn` peak (MB)   |     11.75 |      10.26 |     10.17 |     10.21 |
| `cycles` time (ms)  |    100.70 |      37.36 | **36.64** |   not run |
| `cycles` peak (MB)  | **10.91** |      19.53 |     19.41 |   not run |

Median times were: `loop` 190.85 / 147.77 / 196.20 / 185.25; `strings` 44.97
/ 32.06 / 28.35 / 27.97; `records` 45.76 / 28.07 / 26.34 / 27.95; `churn`
52.76 / 32.65 / 30.18 / 26.85; `cycles` 110.65 / 39.80 / 38.82 (Lumel / Rust /
C++ / Goose order). All checksums matched: `loop` 236119375000, `strings`
328893, `records` 400000000, `churn` 388894, `cycles` 10000000000.

### Build time, binary size and source size

| Task | Measure | Lumel 2.0 | Rust | C++ | Goose |
| --- | --- | ---: | ---: | ---: | ---: |
| `loop` | build ms | 7933 | 419 | 2579 | 524 |
| | binary KB | 327.0 | 128.0 | 137.0 | 155.0 |
| `strings` | build ms | 7921 | 549 | 3119 | 581 |
| | binary KB | 328.0 | 131.0 | 156.5 | 154.0 |
| `records` | build ms | 9032 | 506 | 2974 | 532 |
| | binary KB | 335.5 | 128.5 | 152.0 | 155.0 |
| `churn` | build ms | 8445 | 599 | 3894 | 923 |
| | binary KB | 335.0 | 129.5 | 154.5 | 154.0 |
| `cycles` | build ms | 9213 | 450 | 3383 | n/a |
| | binary KB | 335.0 | 129.5 | 151.5 | n/a |

Source sizes are close: Lumel 223-518 bytes, Rust 222-554, C++ 340-529,
Goose 218-473.

## What this shows

### Where Lumel is competitive or better

- **`loop`:** on this run Lumel is 2% faster than MSVC C++ and 3% slower than
  Goose (effectively the same), and 1.28x slower than Rust. Lumel's typed
  `number` loop compiles to a raw C `double` loop, so it reaches the same
  backend C++ uses. Rust's `rustc -O` (LLVM) is still faster on this scalar
  loop. Lumel does not claim a general win over Rust here.
- **`cycles` memory:** Lumel peaks at 10.91 MB, 44% below Rust `Rc<RefCell>`
  (19.53 MB) and C++ `std::shared_ptr` (19.41 MB). This is the automatic
  memory feature doing its job: 100,000 dropped two-node cycles are reclaimed
  by the collector. The Rust and C++ programs keep those cycles alive until
  exit unless the program uses `Weak` or breaks the links by hand. Lumel is
  slower here (2.7x Rust/C++), so this is a memory win, not a speed win.
- **`churn` memory:** 11.75 MB against 10.17-10.26 MB. The peak is within
  1.5 MB of Rust/C++/Goose even though every iteration creates garbage. The
  low 1 MiB threshold for allocation-heavy code keeps the peak small.
- **Strings/records/churn speed:** Lumel is 1.5-2.0x slower than the fastest
  language in this run depending on the task. See the gaps below.

### Where Lumel loses, honestly

- **String building (1.3-1.5x slower than Rust/C++/Goose on this run, 1.75x
  peak memory above baseline):** every dynamic text value is a separately allocated
  managed block with a 32-byte GC header and an oversized 64-byte buffer for
  short interpolations. The list of 20,000 strings also has its own slot
  array. Rust `String`, C++ `std::string` and Goose's byte arrays pack their
  data more tightly.
- **Records (1.7x slower, 70% more peak memory than Rust/C++/Goose):** Lumel
  records are dynamic key/value containers (a header, value slots, key
  pointer slots and key text in one block) stored in a generic list. Rust and
  C++ store `Point { f64, f64 }` as 16 contiguous bytes, and Goose has a typed
  struct array. Dynamic field lookup and larger objects cost time and memory.
  Lumel does not claim Rust or C++ memory parity for records; the plan
  guardrail says not to.
- **Cycles time (2.7x slower than Rust/C++):** the collector frees about
  200,000 small blocks in batches; object allocation and sweeping cost more
  than Rust/C++ direct ownership (with their leak). Lumel wins memory here
  only because Rust/C++ intentionally leak the cycles in this test.
- **Compile time:** Lumel builds take 7.9-9.2 s, about 2-3x slower than C++
  and 9-21x slower than Rust/Goose on this run. Each Lumel build compiles the
  full runtime C source with MSVC; Goose and Rust reuse prebuilt runtime
  artifacts. This is the largest gap in the table.
- **Binary size:** Lumel programs are 327-335 KB, about twice the size of
  Rust/C++/Goose programs (128-157 KB), because the whole runtime is
  embedded in each program.

### Automatic memory trade-off

The collector is documented in `docs/MEMORY.md`. It is a tracing mark-sweep
collector with cycle reclamation, not reference counting. Its cost shows up
in `churn` and `cycles` time. Its benefit shows up in `cycles` memory and in
not needing `Weak` or manual cycle breaking. `benchmarks/run_benchmarks.py`
measures both time and peak working set so neither side is hidden.

## Anthropic Rattle (not run here)

Rattle is Anthropic's Rust-like, dependently typed language with a verified
compiler to x86-64 Linux. It was published on GitHub on 2026-12-17 as an
unmaintained research preview (Apache 2.0):
https://github.com/anthropics/rattle .

It was not run on this machine, so this report makes no measured comparison
with Rattle and does not claim that Lumel is better than Rattle or Rust.
The reasons are facts from Rattle's README and this machine:

- Rattle supports only x86-64 Linux (no glibc) at present.
- There are no prebuilt Rattle binaries: the GitHub releases API returned an
  empty list on 2026-12-20.
- Rattle's README says bootstrapping the compiler needs x86-64 Linux with
  AVX2, Bazelisk, `rustup`, about 10 GB of disk, 16 GiB of memory for the
  build requirements, and 32 GiB of memory for the bootstrap, which takes
  four to six hours on 12 cores.
- This PC runs Windows 11 with about 15.7 GiB of total memory and has WSL
  version 2 but no installed Linux distribution, and Docker is not installed.
  Building Rattle here would need a new Linux install and more memory than the
  README asks for, and would take hours. I did not change the computer's
  setup to attempt that.
- Third-party reports (not measurements from this repository) say unproved
  Rattle programs run close to Rust `-O`, and Rattle's README gives running
  speed as a goal. Lumel currently loses to Rust on all five timed tasks in
  this report and wins only on `cycles` peak memory against Rust's leaking
  `Rc` cycle test. Lumel also has no formal proof system; Rattle's main
  feature is proofs down to x86 bytes.

`benchmarks/run_benchmarks.py` now has an optional `rattle` row. It compiles
the task's existing `.rs` file, because Rattle supports a Rust dialect. It runs
only when `RATTLE_BUILD_CMD` is set, for example:

```
RATTLE_BUILD_CMD='rattle build --unproved --output {out} {src}' \
  python benchmarks/run_benchmarks.py --runs 5 --warmup 1
```

The exact Rattle command needs the bootstrapped compiler and library crates;
placeholders `{src}`, `{out}` and `{name}` are replaced by the harness. This
path was tested only for Python syntax here, not against a real Rattle build,
and the Rust benchmark sources use standard-library calls such as `format!`
and `std::hint::black_box` that may need adjustment for Rattle's Rust dialect.

## Reproduction

```
MSYS_NO_PATHCONV=1 cmd.exe /c 'tools\build_v2.bat'
GOOSE_EXE='C:\path\to\goose.exe' python benchmarks/run_benchmarks.py --runs 5 --warmup 1
```

The harness writes `build/benchmarks/results.md` and `results.json`, and exits
nonzero if a program fails, changes its checksum, or prints a wrong checksum.
Without `GOOSE_EXE` (or `goose` on `PATH`) the Goose rows are skipped. Without
`LUMEL_VCVARS` the harness looks for common Visual Studio 2022/18 paths and
skips C++ if it cannot find `vcvars64.bat`.

## Checks run with these results

- Final compiler build: `tools/build_v2.bat` exit 0; `lumel2 verify` reports
  all 43 embedded parts match the manifest.
- `python tools/test_v2.py`: new tests 21 passed, 0 failed; legacy tests 12
  passed, 0 failed; stdlib imports ok (27 modules); CLI checks (`lumel fmt`,
  `lumel repl`, `lumel pkg`, and `--gui` engine mode) ok. New tests include
  `16_wide_interp` (220-part and 180-part interpolations), `17_checks` (318
  checks), and the ZIP, JSON decode, and SQLite tests 18 to 20.
- Earlier `LUMEL_GC_STRESS=1 python tools/test_v2.py` run: full suite passed
  with a collection before every allocation (new tests 18 passed, 0 failed;
  legacy tests 12 passed, 0 failed; stdlib imports ok; CLI checks ok). This
  run was before tests 18 to 20 and the package/GUI checks were added.
- Benchmark run: all 5 tasks, 19 language/task rows, all checksums correct,
  harness exit 0.
- Old release checks: `bin/lumel.exe version` prints `lumel 1.4.0`;
  `bin/lumel.exe verify` reports all 26 embedded parts match the manifest.
  The old binary was not rebuilt or changed.
- Anthropic's Rattle was not run (see the Rattle section above); there is no
  measured Rattle comparison in this report.
- Not tested on Linux/macOS/ARM hardware here; `tools/build_v2.sh` and POSIX
  stack scanning code were not run.
