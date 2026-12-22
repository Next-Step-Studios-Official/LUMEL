# Lumel Learn course content guide

Read `src/course_u7.lml`, `src/course_u12.lml`, `src/reference.lml`, and
`tools/check_content.py` before writing. Each unit is one Lumel task that returns
one big string of `||`-separated rows.

## Hard format rules

- One row per line inside the returned string. Never put `"` or `\` in any row.
  In code rows use backticks for string literals (they become double quotes when
  the lesson is shown and checked): `say(\`Hello\`)`.
- Never write `||` inside a field. Never use a literal pipe pair in prose.
- Rows are split on `||`. Field counts:
  - `U||unit||Title||One sentence description.`
  - `L||uNlM||N||Lesson title||minutes`
  - `I||intro text` (one or two calm sentences)
  - `H||heading`
  - `P||paragraph`
  - `C||one line of a complete sample program` (all C rows in a lesson join into one program)
  - `K||key point sentence`
  - `SLIDE||Slide title||Caption sentence` (3 slides per slide lesson)
  - `PR||Practice task||Short hint` (required on every lesson)
  - `PS||one line of the practice solution` (required on every lesson)
  - `Q||choice||question||option1~~option2~~option3||answer index (1-based)||explanation`
  - `Q||tf||statement||True~~False||1 or 2||explanation`
  - `Q||blank||question||answer||_||explanation`
  - `Q||order||question||step1~~step2~~step3||comma order like 1,2,3||explanation`
  - `PRJ||uN||Project Name||One sentence description.||file_name.lml`
  - `STEP||a step for the project build`
- A lesson starts with its `L` row and runs until the next `L`, `PRJ`, or end.
  All `U` rows come first. Add new lessons before the `PRJ` row.
- Every lesson needs: title, minutes (4 or 5), `I`, at least one `H`/`P`, at
  least one complete working sample program in `C` rows, `K`, `PR`, `PS`, and at
  least 3 `Q` rows. Across a unit, use all four quiz types (choice, tf, blank,
  order). Answers and explanations must be correct.
- A slide lesson has 4 or more `SLIDE` rows (use 3-4 short slides). Only mark
  the lessons assigned as slide lessons.

## Project rows (after all lesson rows)

```
PRJ||u13||Caesar Cipher||Encode and decode a short message with a shift.||caesar_cipher.lml
H||How it works
P||...
STEP||Build it and try the sample input.
K||...
C||... code line 1 ...
C||... code line 2 ...
```

The `C` rows after the `PRJ` row must match `projects/<file>.lml` exactly, line
for line, after replacing every backtick in the rows with a double quote. The
disk file uses normal double-quoted Lumel strings and must contain no backticks.
The project must build and run.

## Style and quality

- Plain, calm, simple English. Short sentences. Active voice. Explain new words.
- Each lesson teaches one clear idea with a real, runnable example. Vary examples
  and avoid copying existing lessons.
- Only use Lumel features that already exist in this repo (check `stdlib/`,
  `src/reference.lml`, and existing lessons). Do not use features beyond the
  1.4-era language taught by the course (the 2.0 compiler still builds every
  lesson unchanged). Test every feature by building and running the sample
  with the compiler.
- Every sample must print useful output. Practice solutions should solve the task.
- Projects read input with `ask(...)` (look at existing `projects/*.lml`), handle
  blank input with a sample default where that helps, and print clear output.

## Check

From `learn/`:

```
python tools/check_unit.py src/course_u13.lml
```

It must print `ok ...`. Fix all errors before you finish.
