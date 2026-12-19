# lumel Terms of Service and Terms of Use

Effective date: 18 December 2026

These terms apply to the lumel language, the lumel.exe program, its standard library and its installer ("lumel"). lumel is provided by Next Step Studios ("we", "us").

By installing or using lumel, you agree to these terms. If you do not agree, do not install or use lumel.

## 1. What lumel is

lumel is a scripting and programming language. The lumel.exe file contains the compiler, runtime, standard library and setup wizard. Programs that you write with lumel belong to you. We do not claim ownership of source files or programs that you create.

## 2. Your licence to use lumel

We give you a personal, worldwide, royalty-free, non-exclusive licence to download, install and use lumel for personal, educational and commercial work. You may share the original lumel.exe file without changes. You may not sell lumel by itself as your own product or claim that you wrote it.

## 3. What the installer changes

The setup wizard can make these changes on your Windows computer:

- Create the install folder that you choose. The default is %USERPROFILE%\.lumel.
- Copy lumel.exe to the bin folder and to a versioned toolchain folder under toolchains, like Rust setup does.
- Write a settings.toml file and create cache, downloads and tmp folders under the install folder.
- Add the bin folder to your user PATH when you accept the PATH option.
- Create a user file link for .lml files when you accept the file link option.
- Remove those changes when you run `lumel uninstall`.

The installer does not collect personal data and does not send telemetry. It uses PowerShell and Windows user settings to make the changes that you approve.

## 4. Acceptable use

You agree not to use lumel to break the law, to harm other people or computers, to spread malware, or to attack systems without permission. You are responsible for the programs you write and for how you use them.

## 5. Other software and services

lumel can call tools that are already on your computer, such as PowerShell and the Microsoft C compiler. Those tools have their own terms. lumel is not made or supported by Microsoft. You need Microsoft Visual Studio or another supported MSVC build tools install to compile programs with `lumel build`.

## 6. No warranty

lumel is provided "as is" and "as available". We do not promise that it will be free of errors, that it will always be available, or that it will fit a particular purpose. To the fullest extent allowed by law, we give no warranties, express or implied, including warranties of merchantability, fitness for a particular purpose and non-infringement.

## 7. Limit of liability

To the fullest extent allowed by law, Next Step Studios is not liable for indirect, incidental, special or consequential damages, or for lost data, lost profits or lost work, that come from using or not being able to use lumel. Where the law does not allow a full exclusion, our total liability is limited to the amount that you paid us for lumel, which is zero.

## 8. Changes to lumel and these terms

we may update lumel and these terms. A new version of the terms will show a new effective date. If you continue to use lumel after a change, the new terms apply. If you do not agree to a change, stop using lumel and run `lumel uninstall`.

## 9. Ending use

You may stop using lumel at any time. You can remove it with `lumel uninstall` or by deleting the install folder and removing the PATH entry and .lml link yourself.

## 10. Contact

Questions about these terms can go through the contact page on the Next Step Studios website:
https://next-step-studios-official.github.io/contact

You can read the latest version of these terms on the Lumel page:
https://next-step-studios-official.github.io/lumel
