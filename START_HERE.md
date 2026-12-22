# Start here

LUMEL 2.0.0 is the Lumel programming language and **LUMEL Learn 2.0.0**, a
calm offline course for it. Everything uses one version: 2.0.0.

## 1. Pick your file

Go to the release page and pick your computer:

| Your computer | Setup file | Portable file |
| --- | --- | --- |
| Windows x86 (32-bit) | `LUMEL-Learn-2.0.0-windows-x86-Setup.exe` | `...-windows-x86-portable.zip` |
| Windows x64 | `LUMEL-Learn-2.0.0-windows-x64-Setup.exe` | `...-windows-x64-portable.zip` |
| Windows ARM64 | `LUMEL-Learn-2.0.0-windows-arm64-Setup.exe` | `...-windows-arm64-portable.zip` |
| Linux x86 (32-bit) | `LUMEL-Learn-2.0.0-linux-x86.AppImage` | `...-linux-x86-portable.tar.gz` |
| Linux x64 | `LUMEL-Learn-2.0.0-linux-x64.AppImage` | `...-linux-x64-portable.tar.gz` |
| Linux ARM32 (ARMv7) | `LUMEL-Learn-2.0.0-linux-arm32.AppImage` | `...-linux-arm32-portable.tar.gz` |
| Linux ARM64 | `LUMEL-Learn-2.0.0-linux-arm64.AppImage` | `...-linux-arm64-portable.tar.gz` |
| macOS Intel (x64) | `LUMEL-Learn-2.0.0-macOS-x64.dmg` | `...-macOS-x64.zip` |
| macOS Apple Silicon (arm64) | `LUMEL-Learn-2.0.0-macOS-arm64.dmg` | `...-macOS-arm64.zip` |

Setup is the easy choice. It installs the app, the 2.0.0 compiler, the
extension, and the examples in one folder named **LUMEL**. The portable file
holds the same folder.

The files are unsigned. If your system shows a warning, read **How to open
an unsigned file** in [`INSTALL.txt`](INSTALL.txt). Only run files you trust.

## 2. Run setup

- Windows: open the `Setup.exe` file. If SmartScreen warns, choose **More
  info**, then **Run anyway**.
- Linux: run `chmod +x LUMEL-Learn-2.0.0-linux-<chip>.AppImage`, then open
  the file. It needs WebKitGTK.
- macOS: open the `.dmg`, right-click **LUMEL Learn Setup**, choose **Open**,
  then confirm.

Read and accept the Terms of Service. Keep **Add lumel to PATH** checked if
you want to type `lumel` in a new terminal.

## 3. Open the app and try the compiler

Start **LUMEL Learn** from the shortcut or app menu. The app works offline
and saves your progress on this computer.

In a new terminal, run:

```sh
lumel version
lumel new hello my-first-app
cd my-first-app
lumel build main.lml -o hello
```

Windows makes `hello.exe`. Linux and macOS make `hello`. On Windows you can
add `--target x86`, `--target x64`, or `--target arm64` to pick the chip.
Building a program needs a C compiler: MSVC on Windows, or `cc` on Linux and
macOS.

## 4. Read more

- [`README.md`](README.md): what is in the repository and every download.
- [`INSTALL.txt`](INSTALL.txt): full install, uninstall, and unsigned steps.
- [`RELEASE_NOTES.md`](RELEASE_NOTES.md): what changed in 2.0.0.
- `docs/LINGUIST.md`: GitHub Linguist status. The kit is ready; no pull
  request is open yet.
- `examples/`: nine short programs you can open and run.

The old v1.1.0 / 1.4.0 GitHub release and its files stay untouched.
