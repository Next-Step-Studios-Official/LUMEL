# LUMEL Learn 1.0.0

LUMEL Learn is a calm offline course for the Lumel language, built with Lumel 1.3.0. This release replaces the first v1.0.0 files with the expanded app, desktop window host, combined setup, and full narration.

## Highlights

- **Real desktop window**: the app runs in a native window with the system web view (WebView2, WKWebView, or WebKitGTK). Pages go straight to the window. No local server, no port, no browser tab.
- **Combined setup wizard** for Windows, Linux, and macOS: Welcome, Terms of Service (you must accept), folder, components, PATH and shortcut checkboxes, progress, Finish, and launch. It installs LUMEL Learn, the Lumel 1.3.0 compiler, and the VS Code / RS Code extension. A separate Lumel compiler setup is included for Windows; the Linux and macOS setup installs both together.
- **60 lessons in 12 units**: 30 new lessons cover music patterns, words and lyrics, desktop windows, files and data, web APIs, games and graphics, testing, packages, and everyday tools.
- **12 tested projects**: six new projects include Music Pattern Player, Lyrics Karaoke Player, Desktop Notes App, Data Tracker, Mini Game, and Study Planner.
- **Offline narration**: 60 WAV files (about 58 minutes, 148 MB installed) made with the Windows SAPI voice. Each lesson has a saved narration button. Files stay on your computer.
- **18 animated slide lessons** with calm captions, optional spoken captions, and a slide player.
- **Music Studio**: Strudel-style mini notation in Lumel, built-in synth and drums, sample import, WAV export, live pads and keys, USB MIDI, songs saved as text files, and a words track spoken by your computer voice with karaoke highlight.
- **Word Lab**: offline poems, raps, stories, and rhyme ideas from word lists. Send them straight to Music Studio.
- **Expanded glossary and code reference** for music, words, window tools, JSON, CSV, web helpers, tests, packages, and setup.
- **Lumel 1.3.0**: desktop window tools, music and word modules, JSON/CSV/web helpers, test and package modules, base64 and URL helpers. The 15.4 MB Unicode database was removed, so `lumel.exe` is about 755 KB. The Unicode commands are gone.
- **Editor run keeps the terminal open**: the VS Code / RS Code extension builds with a pause prompt, and runs show "Press Enter to close" on success and on errors.
- **Accessibility**: Read aloud, calm mode, reduced motion, text size, high contrast, light and dark themes, review, glossary, reference, progress with resume, and certificate.

## Downloads

| System | Files |
| --- | --- |
| Windows x64 | `LumelLearn-1.0.0-windows-x64-Setup.exe` (combined setup), `LumelLearn-1.0.0-windows-x64-portable.zip` |
| Windows x64 compiler | `lumel-1.3.0-windows-x64-Setup.exe` (compiler and extension setup) |
| Linux x64 | `LumelLearn-1.0.0-linux-x64.AppImage` (combined setup), `lumel-learn_1.0.0_amd64.deb`, `LumelLearn-1.0.0-linux-x64.tar.gz` |
| macOS Apple Silicon | `LumelLearn-1.0.0-macOS-arm64.dmg` (combined setup), `LumelLearn-1.0.0-macOS-arm64.zip` (portable app) |
| macOS Intel | `LumelLearn-1.0.0-macOS-x64.dmg` (combined setup), `LumelLearn-1.0.0-macOS-x64.zip` (portable app) |
| Checksums | `SHA256SUMS.txt` |

## Unsigned builds

These builds are not signed with a paid code signing certificate.

- **Windows**: if SmartScreen appears, choose **More info**, then **Run anyway**.
- **macOS**: the app is not notarized by Apple. Right-click the app and choose **Open**, or allow it in **System Settings > Privacy & Security**.
- **Linux**: AppImage may need `chmod +x` before the first run.

## Notes

- Installed size is about 150 MB, mostly real narration audio. No placeholder files.
- The app works fully offline. It has no accounts and makes no tracking calls. `http_get` exists in Lumel for lessons and your own programs, but LUMEL Learn never calls it.
- Progress, saved songs, and narration stay on your computer. Use **Exit app** on the Help and settings page to close the window.
- Every build compiles all 60 lesson samples and all 12 projects, runs sample programs and projects, and checks that project files match the lesson code. CI tests the installers, shortcuts, PATH entry, compiler, extension file, engine protocol, setup wizard, and uninstaller on each platform where it can run.
- Check `SHA256SUMS.txt` to verify downloads.

## Built with Lumel 1.3.0

Lumel 1.3.0 adds the window tools (`window_title`, `window_show`, `window_audio`, `window_stop_audio`, `window_save`, `window_toast`, `window_exit`, `window_next`), `chmod_exec`, `seed_random`, base64 and URL helpers, and the `music`, `words`, `csv`, `web`, `test`, and `package` modules. The compiler build adds `--wait` for editor runs. The runtime adds a pause on exit when `LM_PAUSE_ON_EXIT` is set.
