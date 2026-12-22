# Lumel benchmarks

Fair, same-workload programs in Lumel, Rust, C++, and Goose. The harness is
`python benchmarks/run_benchmarks.py`; see `docs/BENCHMARKS.md` for the
results and how to read them.

- `loop/` - bounded recurrence loop. The loop-body arithmetic is f64 in every
  language, matching Lumel's `number`; Goose uses an integer counter for its
  `for i in n` loop.
- `strings/` - build 20,000 interpolated strings and join them.
- `records/` - build 20,000 Point records/structs and sum the fields.
- `churn/` - allocate and discard short-lived records and strings 20,000
  times.
- `cycles/` - create and drop 100,000 two-node reference cycles. Lumel's
  collector reclaims them automatically. Rust uses `Rc<RefCell<..>>` and C++
  uses `std::shared_ptr`; both need `Weak`/manual breaking to avoid growing
  memory. Goose has no shared-owning cycle type and is not run for this case.

Optional: set `RATTLE_BUILD_CMD` to a wrapper command with `{src}`, `{out}`
and `{name}` placeholders to add Anthropic's Rattle compiler (Rust dialect,
x86-64 Linux only). No Rattle binary exists on this machine, so that row is
skipped unless you build Rattle yourself; see `docs/BENCHMARKS.md`.

Every program prints the same checksum (first line). Times are whole-process
wall clock, best of 5 runs after a warm-up. Peak working set is read from
Windows `GetProcessMemoryInfo` for the child process while it runs (the
harness polls every few milliseconds; programs with real work run long enough
for the peak to be observed). Values are one machine, not a universal score.
