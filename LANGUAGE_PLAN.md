# Lumel language plan: ease of use and memory efficiency

This is the research plan from December 2026. It is a plan, not a claim about the current
compiler. Lumel 1.4.0 still uses a simple C runtime with manual memory handling. It is not yet
easier than Python for all work, and it is not yet at Rust or C++ memory efficiency.

## What the research says

- Keep the surface simple and hide ownership rules from the user. Nim's ORC model and Swift's
  automatic reference counting (ARC) show that deterministic memory use can work without a borrow
  checker in the language ([Nim memory management](https://nim-lang.org/docs/mm.html),
  [Swift ARC](https://docs.swift.org/swift-book/documentation/the-swift-programming-language/automaticreferencecounting/)).
- Values should be small and direct. A tagged value that stores numbers inline and uses pointers
  only for lists, records and text avoids boxing every number. Lua uses this model in a small C
  runtime ([Lua 5.4 manual](https://www.lua.org/manual/5.4/manual.html)).
- Reference counting without cycle handling leaks cycles. Rust documents this for `Rc`
  ([Rust reference cycles](https://doc.rust-lang.org/book/ch15-06-reference-cycles.html)). A
  production plan needs a cycle collector for containers and closures, as Nim ORC provides.
- Immutable strings and copy-on-write lists and records give value-like behavior without
  defensive copies. Swift strings are a proven example ([Swift strings](https://docs.swift.org/swift-book/documentation/the-swift-programming-language/stringsandcharacters/)).
- Escape analysis and arenas help the compiler itself and short-lived objects, but object lifetime
  must not change what a program means. The Go FAQ notes that escape behavior can change between
  compiler versions ([Go FAQ](https://go.dev/doc/faq)). Rust's compiler uses arenas heavily for
  compiler data ([rustc arenas](https://rustc-dev-guide.rust-lang.org/memory.html)).
- Authoring ease comes more from clear errors, inference and low ceremony than from adding many
  keywords. Helpful diagnostics with source locations are a force multiplier.

## Phases, in order

### Phase 1: make the current runtime measurable

1. Add allocation counters and peak memory stats to the C runtime, exposed by a debug command.
2. Add tests that allocate many lists, records and strings in loops.
3. Record baseline time and peak memory before changing the value model.

### Phase 2: compact tagged values (P0)

1. Replace the current large `LmValue` struct with a tagged value that stores a number or boolean
   inline and uses pointers only for heap values.
2. Intern short text literals and keep small strings inline.
3. Free temporary text buffers before return. Keep the current C11-only runtime.

### Phase 3: deterministic reference counting and cycles (P0)

1. Add a reference-count header to lists, records and heap text.
2. Make the compiler insert retain and release calls at scope exit and on moves. Add last-use
   moves so return values and temporaries do not churn the count.
3. Add cycle collection for containers and closures, or reject the few cycle forms until the
   collector exists. Do not hide a tracing garbage collector behind the claim "no GC".
4. Add a `defer` statement for files and handles so cleanup is visible when needed.

### Phase 4: copy-on-write values and string ergonomics (P1)

1. Make list and record assignment use copy-on-write, so aliasing bugs disappear without deep
   copies on every assignment.
2. Add string interpolation, multi-line strings and better formatting.
3. Add optional type annotations and local type inference. Keep annotations optional.
4. Add source-spanned errors with the file, line and column, and a short hint for common fixes.

### Phase 5: compiler and tooling ease (P2)

1. Store compiler tokens, syntax trees and type data in arenas that are freed at compile end.
2. Add a formatter (`lumel fmt`) and a REPL or watch mode after the core semantics are stable.
3. Document memory behavior with benchmarks, not promises. Compare against Python and Rust on the
   same tasks and publish the numbers and the machine details.

## Guardrails

- No borrow checker in user code. Ownership stays an implementation detail.
- No hidden tracing GC unless the cost is measured and explained.
- Every memory change must pass the full test set and keep `lumel.exe` a single file.
- Do not claim Rust or C++ parity until benchmarks show it on real programs.

## Sources checked

- Nim memory management: https://nim-lang.org/docs/mm.html
- Swift ARC: https://docs.swift.org/swift-book/documentation/the-swift-programming-language/automaticreferencecounting/
- Swift strings: https://docs.swift.org/swift-book/documentation/the-swift-programming-language/stringsandcharacters/
- Lua 5.4 manual: https://www.lua.org/manual/5.4/manual.html
- Rust reference cycles: https://doc.rust-lang.org/book/ch15-06-reference-cycles.html
- Go FAQ: https://go.dev/doc/faq
- rustc arenas: https://rustc-dev-guide.rust-lang.org/memory.html
