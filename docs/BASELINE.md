# Lumel 2.0.0 baseline checks

Recorded on 2026-12-19 before any Lumel 2.0.0 language work starts.

- Base commit: `65a437ed9fad8feaac8eb912cdde3c64400ff453` on `main`
  (last 1.1.0 / 1.4.0 release commit)
- Machine: Windows 11 x86_64 PC, Git Bash, Python 3.14.10,
  MSVC from Visual Studio 18 Community
- Repository: `https://github.com/Next-Step-Studios-Official/Lumel`
  (renamed from `Next-Step-Studios-Official/LUMEL`)

## Phase 1 repository changes

- Renamed the GitHub repository from `LUMEL` to `Lumel`.
- Changed the `origin` remote to
  `https://github.com/Next-Step-Studios-Official/Lumel.git` and fetched it.
- Changed repository links to the new name in `learn/NOTICE.txt` (now the
  shared root `NOTICE.txt`) and `editors/vscode/package.json`.
- No compiler, runtime, standard library or course code changed yet.

## Baseline results

| Check | Result |
| --- | --- |
| `bin/lumel.exe version` | `lumel 1.4.0` |
| `bin/lumel.exe contents` | 26 embedded parts: runtime, 24 standard modules, terms. Exe 835,584 bytes; embedded text 101,798 bytes. |
| `bin/lumel.exe verify` | `All 26 embedded parts match the manifest.` |
| `bin/lumel.exe modules` | 24 modules: math, list, text, record, file, time, random, json, stats, sorting, set, matrix, datetime, geometry, paths, music, words, csv, web, test, package, regex, hash, ids. |
| Compiler tests `tests/01_hello` to `tests/12_sha256` | 12 passed, 0 failed. Each test built with `bin/lumel.exe build`, ran, and matched its `.expect` file. |
| Course content check `cd learn && LUMEL_BIN=/d/lumel/bin/lumel.exe python tools/check_content.py` | Passed. Output: `ok: 24 units, 240 lessons, 24 projects, 97 slide lessons, quiz types: blank, choice, order, tf` and `ok: all 240 lesson samples built; 49 sample and project runs passed; all 24 projects built and ran`. |
| Engine smoke test `learn/tools/smoke_engine.py` with the 1.1.0 Windows x64 engine and assets from the portable release zip (extracted to a temp folder) | `engine smoke test passed`. |

## Checks not run in this baseline

- Installer builds and the setup wizard check (`learn/tools/test_setup.py`)
  need a built setup payload. No payload was built in this phase. The
  existing GitHub Actions workflow still builds and tests the 1.1.0 / 1.4.0
  installers on Windows, Linux and macOS.
- The Linux and macOS jobs run only in GitHub Actions CI.
- Real hardware tests: this PC is the only test machine. There is no ARM,
  macOS or Android device here.
