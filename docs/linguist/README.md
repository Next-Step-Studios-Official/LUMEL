# GitHub Linguist drop-in kit for Lumel

This folder holds the technical pieces needed for a future
`github-linguist/linguist` pull request. **Do not open the pull request yet.**
On 2026-12-20, Lumel still has about 101 `.lml` files in one repository and
does not meet Linguist's usage rule of at least 2,000 files per extension
from many public repositories in the last year. See `docs/LINGUIST.md` and
`docs/LINGUIST_PR_DRAFT.md`.

## What is here

| Path | Purpose |
| --- | --- |
| `languages-entry.yml` | Language entry to add between `Luau` and `Lumerical Script` in `lib/linguist/languages.yml`. |
| `heuristics-entry.yml` | `.lml` disambiguation block to add in `lib/linguist/heuristics.yml` in alphabetical order (after `.lean`, before `.lp`). |
| `samples/Lumel/*.lml` | Real MIT-licensed Lumel source files for `samples/Lumel/` in Linguist. |
| `samples/LICENSE` | MIT license covering the sample files. |
| `samples/SOURCES.md` | Original URLs, sizes, line counts, and SHA-256 hashes. |
| `tests/linearml_style.lml` | Synthetic LinearML-style negative fixture; never add it to `samples/Lumel/`. |
| `tests/lumel_minimal.lml` | Synthetic Lumel positive fixture for the heuristic test. |
| `../../lumel-grammar/` | Standalone MIT grammar folder ready to become its own repository. |
| `../../tools/linguist/sync_samples.py` | Refreshes the sample copies from the real source files. |
| `../../tools/linguist/validate_assets.py` | Local checks for the grammar, entry, heuristic, samples, and docs. |
| `../../tools/linguist/apply_to_fork.sh` | Optional helper to prepare a local Linguist clone (requires Ruby, Bundler, Docker, and the published grammar repo). |

## Why the new grammar repo is separate

Linguist adds a whole repository as a submodule with
`script/add-grammar <url>`. The main Lumel repository contains the Learn app,
240 audio files, installers, and other files that do not belong in a grammar
submodule. The `lumel-grammar/` folder contains only the TextMate grammar,
the MIT license, and a short README.

## Apply to a Linguist fork

Do these steps only after the public usage rule is met and the user has
agreed to open the pull request. No fork, commit, or PR was made here.

1. Publish `lumel-grammar/` as
   `https://github.com/Next-Step-Studios-Official/lumel-grammar`. Keep the
   `lumel.tmLanguage.json`, `LICENSE`, and `README.md` files at the root.
2. Fork `github-linguist/linguist` and create a branch.
3. Add the grammar:
   ```sh
   script/add-grammar https://github.com/Next-Step-Studios-Official/lumel-grammar
   ```
   This needs Ruby, Bundler, and Docker. It adds the submodule, updates
   `grammars.yml`, and updates `vendor/README.md` and license metadata.
4. Insert `languages-entry.yml` between the `Luau:` and `Lumerical Script:`
   entries of `lib/linguist/languages.yml`, indented to match neighboring
   entries. Keep the entry without `language_id` if you prefer to let
   `script/update-ids` create it; the prepared value
   `636836013` is the value that script generates for `Lumel`.
   Run:
   ```sh
   script/update-ids
   ```
5. Insert `heuristics-entry.yml` in `lib/linguist/heuristics.yml` after the
   `.lean` block and before the `.lp` block. Add this test to
   `test/test_heuristics.rb` (and keep the Lumel sample files in
   `samples/Lumel/`):
   ```ruby
   def test_lml_by_heuristics
     assert_heuristics({
       "Lumel" => all_fixtures("Lumel", "*.lml")
     }, "test.lml")
   end
   ```
   If LinearML is ever registered with `.lml`, add two LinearML samples and
   extend that test with the LinearML fixtures and the expected fallback
   behavior.
6. Copy only `samples/Lumel/*.lml` into `samples/Lumel/` in the fork. Do not
   copy `tests/`, `LICENSE`, or `README.md` into `samples/Lumel/`.
7. Check that no other language currently claims `.lml` and refresh the
   public GitHub code-search counts. Put the exact search URLs and counts in
   the PR body.
8. Run the real checks on a machine with Ruby, Bundler, and Docker:
   ```sh
   bundle exec rake test
   bundle exec script/cross-validation --test
   ```
9. Complete every relevant box in Linguist's current pull request template
   and include the full AI disclosure from `docs/LINGUIST_PR_DRAFT.md`.
10. Open the PR only when the usage counts and review conditions are met.

## Notes about `.lml`

On 2026-12-20, `github-linguist/linguist` main has no `Lumel`, no `LinearML`,
and no `.lml` extension in `languages.yml`. Because only Lumel would claim
`.lml`, the extension rule alone would identify Lumel files. The heuristic
block is still prepared and tested so it can separate Lumel from older
LinearML-style `.lml` files if `.lml` becomes shared later. The heuristic has
no fallback rule: a LinearML-style file returns no match and is left to the
classifier or another strategy instead of being labeled Lumel.

## Validation

From the repository root:

```sh
python tools/linguist/validate_assets.py
python tools/linguist/sync_samples.py --check
```

Ruby and Docker are not installed on this Windows PC, so the real Linguist
test suite and `script/add-grammar` were not run here. Do not claim they
passed until they are run on a machine that has them (or in PR CI).
