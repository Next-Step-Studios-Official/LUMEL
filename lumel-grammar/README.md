# lumel-grammar

This repository is the small, standalone MIT-licensed home of the TextMate
syntax grammar for the Lumel programming language. It exists so GitHub
Linguist can add the grammar with `script/add-grammar` without pulling in the
whole Lumel repository, which also contains the Learn app, audio, and release
installers.

## Files

- `lumel.tmLanguage.json`: TextMate grammar for Lumel 2.0.
  - Scope: `source.lumel`
  - Extension: `.lml`
  - Name: `Lumel`
- `LICENSE`: MIT license, copyright 2026 Next Step Studios.

## Use

The grammar is kept byte-identical with
`editors/vscode/syntaxes/lumel.tmLanguage.json` in the main Lumel repository.
VS Code and compatible editors can point their `grammars` contribution at
this file with scope `source.lumel`.

For GitHub Linguist, this folder is intended to become the public repository
`https://github.com/Next-Step-Studios-Official/lumel-grammar`. In a Linguist
fork, run:

```sh
script/add-grammar https://github.com/Next-Step-Studios-Official/lumel-grammar
```

`script/add-grammar` adds the repository as a submodule under
`vendor/grammars/` and registers the grammar in `grammars.yml`. The matching
`languages.yml` entry uses `tm_scope: source.lumel`.

## License

MIT. See `LICENSE`.
