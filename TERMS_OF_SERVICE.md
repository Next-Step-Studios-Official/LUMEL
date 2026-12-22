# lumel Terms of Service and Terms of Use

Effective date: 22 December 2026

These terms apply to the lumel programming language, the Lumel compiler and
standard library, LUMEL Learn, its setup files and portable packages, and the
Lumel editor extension ("lumel" and "LUMEL Learn"). They are provided by Next
Step Studios ("we", "us").

By installing or using lumel or LUMEL Learn, you agree to these terms. If you
do not agree, do not install or use them.

## 1. What lumel is

lumel is a programming language. LUMEL Learn is an offline course for it.
The setup packages contain the Lumel 2.0.0 compiler, runtime, standard
library, the LUMEL Learn app, examples, documentation, and the editor
extension. Programs and source files that you write with lumel belong to
you. We do not claim ownership of source files or programs that you create.

## 2. Your licence to use lumel

We give you a personal, worldwide, royalty-free, non-exclusive licence to
download, install, and use lumel and LUMEL Learn for personal, educational,
and commercial work. You may share the original unmodified setup or portable
files. You may not sell lumel or LUMEL Learn by itself as your own product or
claim that you wrote it.

## 3. What setup changes

Setup runs for your user account and can make these changes on your computer:

- Create the install folder named LUMEL. On Windows the default is
  `%LOCALAPPDATA%\Programs\LUMEL`, on Linux it is `~/.local/share/LUMEL`,
  and on macOS the app is installed as `~/Applications/LUMEL Learn.app`.
- Copy the app, the hidden engine, narration audio, examples, documentation,
  the Lumel compiler in `bin`, and the editor extension in `editors`.
- Add the compiler folder to your user PATH when you accept the PATH option.
  On Linux this also copies `lumel` to `~/.local/bin` and adds PATH lines to
  `~/.profile`, `~/.bashrc`, and `~/.zshrc`. On macOS it adds the app bundle
  `bin` folder to `~/.zshrc`, `~/.bash_profile`, and `~/.profile`.
- Create shortcuts when you accept the shortcut option.
- Make `.lml` files open with LUMEL Learn when you accept that option:
  Windows adds a per-user file association, Linux adds a `text/x-lumel` MIME
  entry and app menu entry, and macOS declares the file type in the app
  bundle.
- Install the editor extension if you accept that option and a compatible
  editor is found.
- Remove old `LumelLearn`, `Lumel`, and `.lumel` install folders and old
  shortcuts. Progress, settings, and saved songs stay in the user data folder.

You can remove the changes yourself. On Windows, uninstall LUMEL Learn from
Installed apps or run `uninstall.exe` in the install folder. On Linux, delete
the install folder, the app menu and MIME files, `~/.local/bin/lumel`, any
desktop shortcut, and the PATH lines. On macOS, move the app to the Trash and
remove the PATH lines. The installer does not collect personal data and does
not send telemetry.

## 4. Acceptable use

You agree not to use lumel to break the law, to harm other people or
computers, to spread malware, or to attack systems without permission. You
are responsible for the programs you write and for how you use them.

## 5. Other software and services

lumel can call tools that are already on your computer. Building a program
needs a C compiler: Microsoft Visual Studio or MSVC Build Tools on Windows,
or a C compiler such as `cc` on Linux and macOS. Building a `--gui` program
also needs the window host build tools for that system. The app needs the
system web view: WebView2 on Windows, WKWebView on macOS, and WebKitGTK on
Linux. Those tools and libraries have their own terms. lumel is not made or
supported by Microsoft, Apple, the GTK project, or the WebKit project.

## 6. No warranty

lumel and LUMEL Learn are provided "as is" and "as available". We do not
promise that they will be free of errors, that they will always be
available, or that they will fit a particular purpose. To the fullest extent
allowed by law, we give no warranties, express or implied, including
warranties of merchantability, fitness for a particular purpose, and
non-infringement.

## 7. Limit of liability

To the fullest extent allowed by law, Next Step Studios is not liable for
indirect, incidental, special, or consequential damages, or for lost data,
lost profits, or lost work, that come from using or not being able to use
lumel or LUMEL Learn. Where the law does not allow a full exclusion, our
total liability is limited to the amount that you paid us for lumel, which is
zero.

## 8. Changes to lumel and these terms

We may update lumel and these terms. A new version of the terms will show a
new effective date. If you continue to use lumel after a change, the new
terms apply. If you do not agree to a change, stop using lumel and remove the
app as described in section 3.

## 9. Ending use

You may stop using lumel at any time. You can remove it as described in
section 3, or by deleting the install folder and removing the PATH entry and
`.lml` association yourself.

## 10. Contact

Questions about these terms can go through the contact page on the Next Step
Studios website:
https://next-step-studios-official.github.io/contact

You can read the latest version of these terms on the Lumel page:
https://next-step-studios-official.github.io/lumel
