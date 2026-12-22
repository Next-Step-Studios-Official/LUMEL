# GitHub Linguist status for Lumel

Checked on 2026-12-20. GitHub Linguist is the library that tells GitHub which
language to show for a repository. (GitHub Gist is a different service.)

## Decision

No pull request to `github-linguist/linguist` has been opened. No fork or
branch was created and nothing was posted. Lumel still has about 101 `.lml`
files in one repository. A pull request now would be closed under the usage
rule and the pattern in recent requests, so the technical pieces are prepared
in this repository and kept ready for later. Open the PR only when real
public usage meets the rule.

Lumel 2.0.0 is being prepared locally and is not yet published. The public
repository and latest public release are still the 1.1.0 / 1.4.0 line.

## What Linguist requires

The rules come from the current
[CONTRIBUTING.md](https://github.com/github-linguist/linguist/blob/main/CONTRIBUTING.md),
[AGENTS.md](https://github.com/github-linguist/linguist/blob/main/AGENTS.md),
and the
[pull request template](https://github.com/github-linguist/linguist/blob/main/.github/PULL_REQUEST_TEMPLATE.md).

1. Add the language to `lib/linguist/languages.yml`. The guide says to leave
   out `language_id` at first and run `script/update-ids`.
2. Add a syntax highlighting grammar with `script/add-grammar <grammar-url>`.
   The grammar needs a permitted license (MIT is allowed). The script needs
   Ruby, Bundler, Docker, and a public grammar repository; it adds the whole
   repository as a submodule under `vendor/grammars/` and updates
   `grammars.yml`.
3. Add real usage samples to `samples/Lumel/`. "Hello world" and tutorial
   examples are rejected. Samples must be small, real code, with a stated
   license and a link to the original source.
4. Generate the language ID with `script/update-ids`.
5. Fill in the pull request template with GitHub search results that show
   public use of the extension. The template says: "Pull requests will not be
   reviewed if the template is not used or not filled in."
6. Usage rule: at least 2,000 files per extension indexed in the last year,
   excluding forks, with a reasonable spread across unique `user/repo` pairs.
   The limit is 200 files if the extension is expected to occur once per
   repository. Maintainers filter out a user who dominates the results.
7. The document says: "This means we do not accept PRs for very new or hobby
   languages, and will close any such PRs that attempt to add them."

## Current Linguist main facts (checked 2026-12-20)

I read the current files from
`github-linguist/linguist` main:

- `lib/linguist/languages.yml`: there is no `Lumel` entry, no `LinearML`
  entry, and no language currently lists `.lml`. The alphabetical place for
  `Lumel` is between `Luau` and `Lumerical Script`.
- `lib/linguist/heuristics.yml`: there is no `.lml` block. The current format
  has top-level `disambiguations` and `named_patterns` keys. A disambiguation
  has `extensions` and ordered `rules`; a rule has `language` plus `pattern`
  (a string or list of strings), `named_pattern`, `negative_pattern`, or
  `and`. An empty rule with only `language` always matches. Rules are checked
  in order until one matches.
- `lib/linguist.rb`: the detection strategies are Modeline, Filename,
  Shebang, Extension, XML, Manpage, Heuristics, and Classifier. The Extension
  strategy stops early when it returns one language. Heuristics are used when
  more than one language remains as a candidate for the extension.
- `lib/linguist/heuristics.rb`: heuristic patterns are Ruby regular
  expressions. `AGENTS.md` also requires patterns to be linear, safe from
  ReDoS, and RE2 compatible, and all heuristics must have tests.
- `script/add-grammar`: adds a git submodule under `vendor/grammars/<repo>`,
  runs the Docker-based grammar compiler, caches the license, and updates
  `vendor/README.md` and `grammars.yml`. It requires `docker`, `git`, `sed`,
  `ruby`, and `bundle`. A single grammar should live in its own small repo;
  Linguist analyzes every grammar in the added repo.
- `test/test_samples.rb`: every file in `samples/<Language>/` is treated as a
  sample. Do not put a `LICENSE`, `README`, or test fixture inside
  `samples/Lumel/`.
- `vendor/licenses/config.yml`: `mit` is an allowed grammar license.

Because no other language currently claims `.lml`, the extension rule alone
will label Lumel files. Other projects (notably `pikatchu/LinearML`) use
`.lml` outside Linguist. The prepared `.lml` heuristic matches unmistakable
Lumel syntax and has no fallback rule. If another language later claims
`.lml`, non-matching LinearML-style files fall through to later strategies
instead of being forced to Lumel. If the maintainers ask for a LinearML
entry too, add its samples and heuristic rules at that time.

## Current public state

Measured on 2026-12-20; refresh these counts before opening a PR:

- `Next-Step-Studios-Official/Lumel` was created on 2026-12-18 at 21:32 UTC.
  It is public, MIT licensed, and uses `main`. It had 0 stars, 0 forks, and
  its last push was 2026-12-19 at 21:29 UTC.
- `git ls-files '*.lml'` in this repository listed 102 files.
- GitHub code search for `extension:lml user:Next-Step-Studios-Official`
  returned 101 files. The small difference is normal for search indexing.
- GitHub code search for `extension:lml` returned 10,512 files, but most are
  not Lumel. The first results came from `pikatchu/LinearML`, an older
  functional language for parallel programming. It was created in 2010, has
  437 stars and 38 forks, and has 41 `.lml` files on its default branch.
- Lumel-specific searches were small: `extension:lml "say("` returned 73
  files and `extension:lml "task main"` returned 13 files. These hits were
  from the main Lumel repository.
- No other public repositories appeared in those searches. Lumel is still far
  below 2,000 files from many `user/repo` pairs, and the main organization
  would be removed from the count during review.

Examples of recent maintainer replies are still useful for expectations:

- [PR #7884](https://github.com/github-linguist/linguist/pull/7884) was closed
  for not following `CONTRIBUTING.md` and not meeting minimum usage.
- [PR #8329](https://github.com/github-linguist/linguist/pull/8329) was closed
  with "No exceptions are made" for a language with 37 files.
- [PR #8309](https://github.com/github-linguist/linguist/pull/8309) (Lume)
  was closed; without the language owner it had about 100 files.
- [PR #7440](https://github.com/github-linguist/linguist/pull/7440) (Verse)
  shows that the same popularity check applies at release time.

## Prepared assets in this repository

All paths below are relative to the Lumel repository root.

| Asset | Path | Status |
| --- | --- | --- |
| Shared TextMate grammar | `editors/vscode/syntaxes/lumel.tmLanguage.json` | Updated for Lumel 2.0 syntax; scope `source.lumel`, file type `.lml`. |
| Standalone grammar folder | `lumel-grammar/` | Ready to become a separate MIT repo. Contains `lumel.tmLanguage.json`, `LICENSE`, `README.md`. Grammar is byte-identical to the editor copy. |
| Language entry | `docs/linguist/languages-entry.yml` | Exact `Lumel` entry; ID `636836013` verified from `SHA256("Lumel") mod (2^30 - 1)`. Re-run `script/update-ids` in the fork. |
| Heuristic entry | `docs/linguist/heuristics-entry.yml` | Exact `.lml` block in current `heuristics.yml` format; RE2-safe patterns; no fallback rule. |
| Samples | `docs/linguist/samples/Lumel/` | Five real MIT-licensed Lumel files: `embed.lml`, `json.lml`, `memory.lml`, `zip.lml`, `sqlite.lml`. |
| Sample license and sources | `docs/linguist/samples/LICENSE`, `docs/linguist/samples/SOURCES.md`, `docs/linguist/samples/README.md` | License statement and links/hashes; kept outside `samples/Lumel/` on purpose. |
| Test fixtures | `docs/linguist/tests/linearml_style.lml`, `docs/linguist/tests/lumel_minimal.lml` | Synthetic negative and positive fixtures for the heuristic. Never copy these into Linguist samples. |
| Drop-in guide | `docs/linguist/README.md` | Step-by-step apply instructions, heuristic test snippet, and caveats. |
| Sample sync tool | `tools/linguist/sync_samples.py` | Copies the real source files and writes `SOURCES.md`; use `--check` to verify. |
| Local validator | `tools/linguist/validate_assets.py` | Checks grammar JSON/copies/regexes, language entry/ID, heuristic format/behavior, samples, licenses, and docs. |
| Fork helper | `tools/linguist/apply_to_fork.sh`, `tools/linguist/apply_to_fork.py` | Optional helper for a local Linguist clone once Ruby, Bundler, Docker, and the published grammar repo exist. It edits files only. |

### Language entry

`docs/linguist/languages-entry.yml`:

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

`script/update-ids` generates `636836013` from `SHA256("Lumel") mod (2^30 - 1)`.
The color `#0D5284` comes from the official Lumel icon (`assets/lumel.svg`
uses a gradient from `#081A36` to `#0D5284` with a `#3FD8FF` accent). It gives
readable white text on GitHub's language bar. The entry goes between `Luau`
and `Lumerical Script` in `languages.yml`.

### Heuristic entry

`docs/linguist/heuristics-entry.yml`:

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

The patterns are anchored to line starts, use only linear constructs, and
avoid lookaround and backreferences. They match all five Lumel samples and the
positive fixture, and do not match the LinearML-style negative fixture. Insert
the block in alphabetical order after `.lean` and before `.lp` in
`heuristics.yml`. Add this test to `test/test_heuristics.rb` in the fork:

```ruby
def test_lml_by_heuristics
  assert_heuristics({
    "Lumel" => all_fixtures("Lumel", "*.lml")
  }, "test.lml")
end
```

If LinearML is ever registered with `.lml`, add its samples and include its
expected fallback in that test.

### Samples

The five samples in `docs/linguist/samples/Lumel/` are real files, not
teaching examples:

- `embed.lml` from `tools/embed.lml` (build tool; tasks, lists, loops, files,
  SHA-256, arguments; 143 lines).
- `json.lml` from `stdlib/json.lml` (real JSON encoder/decoder module; 53
  lines).
- `memory.lml` from `stdlib/memory.lml` (2.0 memory statistics module; 35
  lines).
- `zip.lml` from `stdlib/zip.lml` (2.0 ZIP archive module; 28 lines).
- `sqlite.lml` from `stdlib/sqlite.lml` (2.0 SQLite module; 24 lines).

All are MIT licensed, copyright 2026 Next Step Studios, and covered by the
root Lumel `LICENSE`. Original URLs and SHA-256 hashes are in
`docs/linguist/samples/SOURCES.md`. Copy only the `.lml` files into the fork's
`samples/Lumel/` folder. State the license in the PR body.

### Grammar repository

`lumel-grammar/` is a small MIT folder ready to publish as
`https://github.com/Next-Step-Studios-Official/lumel-grammar`. It contains
only:

- `lumel.tmLanguage.json` (scope `source.lumel`, extension `.lml`)
- `LICENSE` (MIT, copyright 2026 Next Step Studios)
- `README.md`

The grammar covers 2.0 keywords and declarations, raw/triple/interpolated
strings, escapes, number suffixes, builtins, types, operators, and
punctuation. It is byte-identical with
`editors/vscode/syntaxes/lumel.tmLanguage.json`. Publish it before running:

```sh
script/add-grammar https://github.com/Next-Step-Studios-Official/lumel-grammar
```

## Checks run on 2026-12-20

- `python tools/linguist/sync_samples.py --check`: passed; five sample copies
  and `SOURCES.md` match their real source files.
- `python tools/linguist/validate_assets.py`: passed (156 checks); checks grammar JSON,
  identical copies, include references, regex compilation, required 2.0
  keywords/builtins, language entry values and ID formula, heuristic YAML
  structure, RE2-safe pattern checks, positive and negative fixtures, sample
  sizes/content, licenses, and doc references.
- Ruby and Docker are not installed on this Windows PC. Therefore
  `script/add-grammar`, `bundle exec rake test`, and
  `bundle exec script/cross-validation --test` were not run. The optional
  `apply_to_fork.sh` helper was not run against a real Linguist clone. Do not
  claim these passed until they run on a machine with Ruby, Bundler, and
  Docker, or in PR CI.

## What must happen before sending

1. Grow real public use. Other people must publish Lumel code in their own
   repositories. Do not make empty or duplicate repositories to raise the
   count. Maintainers filter out the owner's repositories.
2. Watch GitHub code search for Lumel files outside
   `Next-Step-Studios-Official`. Aim well above 2,000 files with many
   `user/repo` pairs, not just files in one project.
3. Publish `lumel-grammar/` as its own MIT repository and confirm
   `script/add-grammar` succeeds on a machine with Ruby, Bundler, and Docker.
4. Fork `github-linguist/linguist`, create a branch, and apply the kit using
   `docs/linguist/README.md` (or `tools/linguist/apply_to_fork.sh`). Re-run
   `script/update-ids`, run `bundle exec rake test` and
   `bundle exec script/cross-validation --test`.
5. Refresh the public GitHub search counts and fill in every relevant box in
   the current PR template. Do not reuse old counts.
6. Open the pull request with full AI disclosure from
   `docs/LINGUIST_PR_DRAFT.md`, then answer review comments. Maintainers
   reassess popularity at release time, about every 3 to 4 months.
