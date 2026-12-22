# Lumel 2.0.0 automatic memory

Date: 2026-12-20. This describes memory behavior of programs built with the
separate 2.0 core (`build/v2/lumel2.exe`). The old 1.4 release in
`bin/lumel.exe` and its embedded runtime are not changed.

## What the runtime does

Every heap allocation made by the 2.0 runtime goes through a conservative
mark-sweep collector (`runtime/v2_gc.h`). This covers lists, records, structs,
enums, text buffers, closures, cells, sets, tuples, errors, tasks and the
internal helper buffers of built-in tasks.

- **No reference counting.** The collector is a tracing garbage collector, not
  reference counting. It is not hidden: this document and
  `docs/BENCHMARKS.md` describe its cost, and the program can inspect it with
  `memory_*` builtins.
- **Cycles are reclaimed.** Two records, closures or lists that point to each
  other become garbage when no root reaches them, and a collection frees them.
  `benchmarks/cycles` shows this against Rust `Rc<RefCell<..>>` and C++
  `std::shared_ptr`, which keep cycles alive unless the program uses `Weak`.
- **Roots.** The collector scans the C stack from the current frame to the
  stack high address, saved registers from `setjmp`, registered globals
  (`lm2_ts`, method tables, type tables, module names), and the payload of all
  marked objects. A word that looks like a pointer inside a managed block
  keeps that block alive. This is conservative: an integer or stale stack
  slot that happens to equal an address can delay a free until a later
  collection, but it cannot corrupt memory or free a live object.
- **Allocation.** Each block has a 32-byte `Lm2GcHdr` header
  (`size`, `next`, `prev`, `magic`, `mark`). The linked list is doubly linked
  so `realloc` unlinks an old block in constant time. New payloads are zeroed.
- **Free.** `free()` is a no-op in 2.0 programs. Blocks stay in the managed
  heap until a collection sweeps them. Code that drops a large value with
  `drop` should call `memory.collect()` (or `memory_collect()`) when it needs
  the memory back right away.

## When collection runs

- Automatic collection starts when the managed heap passes a threshold.
  The default minimum threshold is 1 MiB. After a collection the next
  threshold is `max(1 MiB, live * 2)`. If at least half of the heap before the
  sweep was live, the program is building a working set, so the threshold
  jumps to at least 8 MiB to avoid repeated collections.
- Programs that mostly make garbage keep the 1 MiB threshold and a small peak.
  Programs that keep most of their data live collect less often.
- `memory_collect()` collects immediately and returns `true`, or returns
  `false` when spawned task threads are still active.
- Automatic collection pauses while spawned task threads are active, because
  the collector does not stop other threads. It runs again from `await` after
  the last task thread is joined, or from an explicit `memory_collect()` call
  after the join. Each task thread's own stack is not scanned while it runs.
- Collection does not move objects. Pointers into object payloads stay valid.

## Builtins and standard module

Builtins (available in every 2.0 program):

| Builtin | Result |
| --- | --- |
| `memory_used()` | Managed payload bytes currently allocated, including garbage not yet collected |
| `memory_peak()` | Highest managed payload bytes seen |
| `memory_allocations()` | Number of managed allocations |
| `memory_collections()` | Number of collections that ran |
| `memory_os_peak_kb()` | Peak working set of the process in KiB (Windows; `ru_maxrss` on POSIX) |
| `memory_collect()` | Collect now; `true` if it ran, `false` if task threads are active |

`stdlib/memory.lml` (the 25th standard module) wraps these as tasks:

```
import "memory"
say(memory.used())
say(memory.peak())
say(memory.allocations())
say(memory.collections())
say(memory.os_peak_kb())
say(memory.collect())
memory.report()
```

## Debug controls

| Environment variable | Effect |
| --- | --- |
| `LUMEL_GC_STRESS=1` | Collect before every allocation. Slow; used by tests to find root bugs. |
| `LUMEL_GC_THRESHOLD_KB=<n>` | Fix the minimum collection threshold at `n` KiB and disable the 8 MiB working-set jump. Useful for measuring speed/memory trade-offs. |
| `LUMEL_GC_REPORT=1` | Print one `[gc]` summary line to standard error at exit: collections, GC time, live bytes, peak bytes, allocations, and blocks released by sweep or `realloc`. |

## Tests

- `tests2/15_memory.lml` checks acyclic garbage collection, live values,
  record cycles, a live closure cycle and its reclamation after the helper
  task returns, a self-containing list cycle and its reclamation, a live
  collection returning `false` while a spawned task runs, and the statistics
  builtins.
- `LUMEL_GC_STRESS=1 python tools/test_v2.py` runs the whole suite with a
  collection before every allocation. The concurrent task test can keep many
  allocations alive until its join, so that run takes longer. The latest full
  stress run result is recorded in `docs/PHASE3.md`.

## Limits

- Deterministic reference counting and copy-on-write lists/records are not
  implemented. Assignment still shares the list or record object, as in 1.4.
- There are no destructors or finalizers, so nothing runs at collection time.
- The collector is conservative and non-moving, not precise and compacting.
- Pointers stored only in machine registers not spilled by `setjmp`, or in
  memory outside the scanned stack/root ranges, are not visible to it. The 2.0
  compiler keeps all live values either on the C stack or in registered
  globals, and the stress run tests this.
- POSIX stack-window code exists in `runtime/v2_gc.h` but was not run on Linux
  or macOS hardware here.
- `free()` is a no-op, so a single huge temporary stays allocated until the
  next collection unless the program calls `memory_collect()`.
