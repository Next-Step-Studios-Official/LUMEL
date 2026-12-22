# Linguist sample sources for Lumel

These files are real Lumel source files from the MIT-licensed Lumel
repository, copyright 2026 Next Step Studios. They are not Hello World or
tutorial examples:

- `Lumel/embed.lml` is copied from `tools/embed.lml`, the build tool that
  embeds the runtime and standard library and writes the manifest.
- `Lumel/json.lml` is copied from `stdlib/json.lml`, the JSON encoder and
  decoder module.
- `Lumel/memory.lml` is copied from `stdlib/memory.lml`, a 2.0 standard
  library module for memory statistics and control.
- `Lumel/zip.lml` is copied from `stdlib/zip.lml`, a 2.0 standard library
  module for ZIP archives.
- `Lumel/sqlite.lml` is copied from `stdlib/sqlite.lml`, a 2.0 standard
  library module for SQLite databases.

When a Linguist pull request is prepared, copy only the `.lml` files into the
fork's `samples/Lumel/` folder. Do not put this README or `LICENSE` inside
`samples/Lumel/`; Linguist treats every file in a sample language folder as a
sample. The license statement belongs in the pull request body and here.

## License

MIT License, copyright 2026 Next Step Studios. See `LICENSE` in this folder
and the root `LICENSE` of Lumel. The original files are covered by the Lumel
repository's MIT license:

- https://github.com/Next-Step-Studios-Official/Lumel/blob/main/tools/embed.lml
- https://github.com/Next-Step-Studios-Official/Lumel/blob/main/stdlib/json.lml
- https://github.com/Next-Step-Studios-Official/Lumel/blob/main/stdlib/memory.lml
- https://github.com/Next-Step-Studios-Official/Lumel/blob/main/stdlib/zip.lml
- https://github.com/Next-Step-Studios-Official/Lumel/blob/main/stdlib/sqlite.lml

Run `python tools/linguist/sync_samples.py` from the repository root to
refresh the copies. `SOURCES.md` records the source hashes.
