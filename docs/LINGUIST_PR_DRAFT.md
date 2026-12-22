# GitHub Linguist pull request draft

**Do not open this pull request yet.** On 2026-12-20, Lumel has about 101
`.lml` files in one repository, created two days earlier, with 0 stars and 0
forks. GitHub Linguist requires at least 2,000 files per extension from many
repositories indexed in the last year. Maintainers close PRs for very new or
hobby languages. First complete the steps in `docs/LINGUIST.md` and refresh
all search counts.

Lumel 2.0.0 is being prepared locally and is not yet published. Before
submitting, publish the grammar repository, apply the prepared kit to a real
Linguist fork branch, run the Linguist tests, replace the counts below with
fresh results, and change every box to match the real branch. Then copy the
title and only the text between the two marker lines into GitHub.

**Title:** `Add Lumel language (.lml)`

<!-- ===== START COPYABLE PR BODY ===== -->
## Description

I made my own programming language, Lumel, with the help of AI. I want GitHub
to show `.lml` files as Lumel and to highlight them with the language grammar.

### About Lumel

Lumel is a small programming language made for clear, calm programs. It has
clear words, tasks, lists, records, modules, structs, enums, pattern matching,
errors, and built-in tools for text, files, web helpers, music, words, data,
tests, and desktop windows. The project is MIT licensed at
https://github.com/Next-Step-Studios-Official/Lumel .

A Lumel 2.0.0 line is being prepared locally and is not yet published. The
public repository and latest public release are still the 1.1.0 / 1.4.0
line, with a Windows compiler (`bin/lumel.exe`, version 1.4.0), a VS Code
extension, LUMEL Learn, and installers for Windows, Linux, and macOS. The
2.0.0 work adds a C compiler core, automatic mark-sweep memory cleanup,
optional type annotations, structs/enums/match, closures and tasks, channels,
and ZIP, SQLite, and full JSON decoder support. The 2.0.0 release is not yet
published, so this PR does not claim that it is already available.

### AI help and limits (full disclosure)

I made my own language with the help of AI. I used AI tools, including the
Freebuff coding agent, to help write compiler, runtime, standard library,
documentation, test, and benchmark code under my direction. I reviewed and
tested the work. The grammar, samples, heuristic, and pull request text were
also prepared with AI assistance.

I do not claim that Lumel is faster than Rust or any other language. In the
measured benchmark on the preparation PC, Rust was faster on all five timed
tasks; Goose was faster on the four tasks it ran; C++ was faster on four
tasks and slightly slower on `loop` (189.25 ms for Lumel vs 193.27 ms for
C++). Lumel used less peak memory only on `cycles`, where the Rust and C++
programs leak cycles. I could not run Anthropic's Rattle because it is
x86-64 Linux only, has no prebuilt binaries, and needs a 32 GiB bootstrap that
takes 4 to 6 hours. Lumel has no formal proof system. The measured results and
limits are in `docs/BENCHMARKS.md`; the public README describes the released
1.4.0 compiler until 2.0.0 is published.

### Usage and samples

- Search results for `.lml` with Lumel keywords:
  - https://github.com/search?type=code&q=NOT+is%3Afork+path%3A*.lml+%22task+main%22
  - https://github.com/search?type=code&q=NOT+is%3Afork+path%3A*.lml+%22say%28%22
- Current status on 2026-12-20: not met.
  - `extension:lml user:Next-Step-Studios-Official` returns 101 files.
  - The main repository was created on 2026-12-18 and has 0 stars and 0
    forks.
  - `extension:lml "say("` returns 73 files and `extension:lml "task main"`
    returns 13 files. These are inside the main repository.
  - Refresh these counts immediately before opening the PR.
- `.lml` is also used by the older LinearML project
  (`pikatchu/LinearML`, 41 `.lml` files on its default branch) and by other
  projects. The raw `extension:lml` count is 10,512 files, but most are not
  Lumel. On 2026-12-20, neither Lumel nor LinearML is in Linguist's
  `languages.yml`, and no registered language claims `.lml`. A prepared
  heuristic separates Lumel syntax from LinearML-style files if `.lml` is
  shared in the future.

Samples prepared for `samples/Lumel/` (all MIT licensed, copyright 2026 Next
Step Studios; covered by the Lumel repository's MIT license; not Hello World
or tutorial examples):

- `samples/Lumel/embed.lml`, copied from
  https://github.com/Next-Step-Studios-Official/Lumel/blob/main/tools/embed.lml
  (real build tool, 143 lines).
- `samples/Lumel/json.lml`, copied from
  https://github.com/Next-Step-Studios-Official/Lumel/blob/main/stdlib/json.lml
  (real standard library module, 53 lines).
- `samples/Lumel/memory.lml`, copied from
  https://github.com/Next-Step-Studios-Official/Lumel/blob/main/stdlib/memory.lml
  (real 2.0 memory module, 35 lines).
- `samples/Lumel/zip.lml`, copied from
  https://github.com/Next-Step-Studios-Official/Lumel/blob/main/stdlib/zip.lml
  (real 2.0 ZIP module, 28 lines).
- `samples/Lumel/sqlite.lml`, copied from
  https://github.com/Next-Step-Studios-Official/Lumel/blob/main/stdlib/sqlite.lml
  (real 2.0 SQLite module, 24 lines).

Sample license: MIT, copyright 2026 Next Step Studios. I am happy for these
samples to be included under Linguist's MIT license. Sample hashes and source
links are in `docs/linguist/samples/SOURCES.md` in the Lumel repository.

### Grammar and language entry

The standalone MIT grammar folder is prepared at `lumel-grammar/` in the Lumel
repository and is intended to be published as
https://github.com/Next-Step-Studios-Official/lumel-grammar with
`lumel.tmLanguage.json` at its root. Its scope is `source.lumel`, its file
type is `.lml`, and it is byte-identical with
`editors/vscode/syntaxes/lumel.tmLanguage.json`. Before opening this PR, it
must be published and added with `script/add-grammar` so `grammars.yml` and
`vendor/grammars` include it.

```yaml
Lumel:
  type: programming
  color: "#0D5284"
  extensions:
  - ".lml"
  tm_scope: source.lumel
  ace_mode: text
  language_id: 636836013
```

`script/update-ids` generates `636836013` from
`SHA256("Lumel") mod (2^30 - 1)`. The color `#0D5284` comes from the official
Lumel icon (`assets/lumel.svg` uses a gradient from `#081A36` to `#0D5284`
with a `#3FD8FF` accent) and gives readable white text on GitHub's language
bar.

The prepared `.lml` heuristic for `lib/linguist/heuristics.yml` (insert after
`.lean` and before `.lp`) is:

```yaml
- extensions: ['.lml']
  rules:
  - language: Lumel
    pattern:
    - '^[ \t]*(?:task\s+[A-Za-z_][A-Za-z0-9_]*(?:\.[A-Za-z_][A-Za-z0-9_]*)?\s*(?:\(|<)|make\s+[A-Za-z_][A-Za-z0-9_]*\s*=|set\s+[A-Za-z_][A-Za-z0-9_]*\s*=|if\s+[^\n]+\{|while\s+[^\n]+\{)'
    - '^[ \t]*(?:say\s*\(|show\s*\(|import\s+"|from\s+[A-Za-z_][A-Za-z0-9_]*\s+import\s+)'
    - '^[ \t]*(?:defer\s+\{|try\s*\{|throw\s+|struct\s+[A-Za-z_]|enum\s+[A-Za-z_]|match\s+[^\n]+\{|for\s+(?:each\s+)?[A-Za-z_][A-Za-z0-9_]*\s+in\s+)'
    - '^[ \t]*(?:spawn\s+[A-Za-z_]|await\s+[A-Za-z_]|window_(?:show|title|next)\s*\()'
```

The patterns are linear, RE2-compatible, have no fallback rule, and do not
match LinearML-style files. The accompanying heuristic test is:

```ruby
def test_lml_by_heuristics
  assert_heuristics({
    "Lumel" => all_fixtures("Lumel", "*.lml")
  }, "test.lml")
end
```

## Checklist:

- [x] **I am adding a new language.**
  - [ ] The extension of the new language is used in hundreds of repositories
    on GitHub.com.
    - Search results for each extension:
      - https://github.com/search?type=code&q=NOT+is%3Afork+path%3A*.lml+%22task+main%22
      - https://github.com/search?type=code&q=NOT+is%3Afork+path%3A*.lml+%22say%28%22
      - Not met on 2026-12-20: about 101 files in the main repository only.
        Replace with fresh counts before submitting.
  - [ ] I have included a real-world usage sample for all extensions added in
    this PR:
    - Sample source(s):
      - https://github.com/Next-Step-Studios-Official/Lumel/blob/main/tools/embed.lml
      - https://github.com/Next-Step-Studios-Official/Lumel/blob/main/stdlib/json.lml
      - https://github.com/Next-Step-Studios-Official/Lumel/blob/main/stdlib/memory.lml
      - https://github.com/Next-Step-Studios-Official/Lumel/blob/main/stdlib/zip.lml
      - https://github.com/Next-Step-Studios-Official/Lumel/blob/main/stdlib/sqlite.lml
    - Sample license(s): MIT, copyright 2026 Next Step Studios. I am happy for
      these samples to be included under Linguist's MIT license.
  - [ ] I have included a syntax highlighting grammar:
    The prepared repository folder is `lumel-grammar/`. Publish it as
    https://github.com/Next-Step-Studios-Official/lumel-grammar and add it
    with `script/add-grammar` before submitting.
  - [ ] I have added a color
    - Hex value: `#0D5284`
    - Rationale: Official Lumel icon color (`assets/lumel.svg` uses a gradient
      from `#081A36` to `#0D5284` with a `#3FD8FF` accent). `#0D5284` gives
      readable light text on GitHub's language bar.
- [x] I have updated the heuristics to distinguish my language from others
  using the same extension.
  - `.lml` is also used by LinearML and other projects. The prepared `.lml`
    heuristic matches Lumel syntax and has no fallback; LinearML-style files
    return no match. No other language currently claims `.lml` in
    `languages.yml`.
<!-- ===== END COPYABLE PR BODY ===== -->
