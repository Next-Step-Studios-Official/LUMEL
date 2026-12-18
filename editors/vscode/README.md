# Lumel for VS Code and VS Code-compatible editors

This extension adds Lumel 1.3.0 support to VS Code, RS Code and other editors that use VS Code extensions.

- Colors for `.lml` files: keywords, built-ins, tasks, strings, numbers and comments.
- The Lumel file icon for `.lml` files.
- Snippets for `task`, `if`, `for each`, `import` and more.
- A **Run** button on the tab bar, in the editor context menu and on the status bar.
- Errors from `lumel check` show as red squiggles. Saving a `.lml` file checks it.
- **Build and Run File** builds the open file and runs it in a VS Code terminal, so `input(...)` works.

## Install from a VSIX file

Use the `lumel-1.3.0.vsix` file in this folder.

In VS Code or RS Code:

1. Open the Extensions view with `Ctrl+Shift+X`.
2. Select the `...` menu at the top of the Extensions view.
3. Select **Install from VSIX...**.
4. Choose `lumel-1.3.0.vsix`.
5. Reload the window if the editor asks. In a running VS Code window, press `Ctrl+Shift+P` and run **Developer: Reload Window** after the install.

From a terminal:

```bat
code --install-extension lumel-1.3.0.vsix
```

For RS Code, use its own CLI:

```bat
"%LOCALAPPDATA%\Programs\RSCode\bin\rscode.cmd" --install-extension lumel-1.3.0.vsix
```

You can also drag the VSIX file onto the Extensions view in some editors.

## Use

1. Open a `.lml` file. VS Code or RS Code should show "Lumel" in the language box at the bottom right.
2. Click the play button on the tab bar, or right-click the editor and choose **Lumel: Build and Run File**.
3. Press `Ctrl+Shift+P` and choose **Lumel: Check File** to check without running.
4. The **Lumel** Output panel shows build messages and check errors.

## Settings

- `lumel.compilerPath`: full path to `lumel.exe`. It can be empty to use auto-detection.
- `lumel.checkOnSave`: check the file after each save. Default: `true`.

### Where lumel.exe is

Search for `lumel.compilerPath` in Settings, or run **Lumel: Choose lumel.exe** from the command palette.

If `lumel.compilerPath` is empty, the extension looks for `lumel.exe` in this order:

1. `LUMEL_EXE` environment variable.
2. `bin\lumel.exe` in an open workspace folder.
3. `%USERPROFILE%\.lumel\bin\lumel.exe` from the setup wizard.
4. `lumel.exe` on your PATH.

You can use `${workspaceFolder}` in the setting. Example:

```json
"lumel.compilerPath": "D:\\lumel\\bin\\lumel.exe"
```

`lumel build` needs MSVC on the machine. Checking and editing `.lml` files do not need MSVC.

## Build this extension

The extension has no npm dependencies. From this folder:

```bat
npx @vscode/vsce package --no-dependencies
```

The icon source is `assets/lumel.ico` in the main Lumel repo. The extension uses `icons/icon.png` for both the extension icon and the `.lml` file icon.
