# Unicode database

`unicode_db.txt` is the Unicode 16.0.0 character database. It was generated on 18 December 2026 from Python 3.14 `unicodedata` (unidata version 16.0.0). It has 294,579 records.

It is embedded into `lumel.exe` by `tools/embed.lml`. It is not copied into programs that you compile with `lumel build`.

## Record format

One record per line, with 15 semicolon-separated fields:

```
codepoint;name;category;combining;bidi;east_asian;mirrored;decimal;digit;numeric;decomposition;uppercase;lowercase;titlecase;utf8
```

Example:

```
U+0041;LATIN CAPITAL LETTER A;Lu;0;L;Na;N;;;;;;U+0061;;41
```

- `codepoint`: `U+` followed by four or more hex digits.
- `name`: official Unicode name, or empty when Unicode has no name.
- `category`: two-letter Unicode general category (`Lu`, `Ll`, `So`, `Cn` and so on).
- `combining`: canonical combining class.
- `bidi`: bidirectional class.
- `east_asian`: East Asian width (`N`, `W`, `F`, `H`, `Na`, `A`).
- `mirrored`: `Y` or `N`.
- `decimal`, `digit`, `numeric`: numeric values when present.
- `decomposition`: Unicode decomposition mapping when present.
- `uppercase`, `lowercase`, `titlecase`: simple case mapping as `U+` code points when different from the character.
- `utf8`: UTF-8 bytes in hex, or `surrogate` for surrogate code points.

The file stores every code point whose general category is not unassigned (`Cn`): 294,579 records in Unicode 16.0.0. This includes private-use (`Co`, 137,468 records) and surrogate (`Cs`, 2,048 records) code points. Unassigned code points are not stored. The first two lines of the file are comments that start with `#`.

The build tool `tools/embed.lml` records this file in the embedded manifest with 294,579 records,
15,438,447 bytes and a SHA-256 hash. Run `lumel contents` to see the live values and
`lumel verify` to check every embedded part against the manifest.

Use `lumel unicode info U+0041` to read one record, and `lumel unicode search <text>` to search names and fields.
