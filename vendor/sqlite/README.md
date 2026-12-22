# SQLite amalgamation for Lumel 2.0.0

This folder vendors the official SQLite amalgamation used by the Lumel 2.0.0
`sqlite` standard module. It contains only the library source and public header:
`sqlite3.c` and `sqlite3.h`.

- Product: SQLite 3.55.0 amalgamation
- Source page: https://www.sqlite.org/download.html
- Download URL: https://www.sqlite.org/2026/sqlite-amalgamation-3550000.zip
- Download date: 2026-12-20
- Check-in in `sqlite3.c`: `c63252be05c68d554991a6c822b67595ea35`

## Hashes

- ZIP archive SHA-256:
  `c3408626159420e3096ff78825648787eb92e3e1250ecbae1ea096cfeb1fd782`
- ZIP archive SHA3-256 (matches the value on the SQLite download page):
  `d1ae05ff834bde94ce8d795034d3727ea12fae09711b96703539ba580b824214`
- `sqlite3.c` (9,796,105 bytes) SHA-256:
  `d16663a4682aed21b2e595c68d94758b94c1efba655636093cf18f12b4c1df5a`
- `sqlite3.h` (699,967 bytes) SHA-256:
  `40f64c4288bb9ec835d5f8926bfcbb610e715af625d4041a4d82beaaa3945ed6`

`shell.c` and `sqlite3ext.h` from the ZIP are not used by Lumel and are not
vendored here.

## License

SQLite is in the public domain. The header of `sqlite3.h` says:

> The author disclaims copyright to this source code. In place of a legal
> notice, here is a blessing:
>
> May you do good and not evil.
> May you find forgiveness for yourself and forgive others.
> May you share freely, never taking more than you give.

See https://www.sqlite.org/copyright.html and `LICENSE.txt` in this folder.
