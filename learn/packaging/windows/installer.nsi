; LUMEL Learn 2.0.0 combined setup for Windows (per-user, no admin needed).
; Installs the desktop app, offline narration, examples, Lumel 2.0.0 compiler,
; and editor extension into ONE folder named LUMEL, and cleans old install folders.
; Build with:
;   makensis /DROOT=C:\path\to\LUMEL\learn /DOUTFILE=C:\path\to\dist\LUMEL-Learn-2.0.0-windows-x64-Setup.exe /DLUMEL_EXE=C:\path\to\build\v2\lumel2.exe installer.nsi
Unicode true
!include "MUI2.nsh"
!include "LogicLib.nsh"
!include "WinMessages.nsh"

!ifndef ROOT
  !define ROOT "."
!endif
!ifndef OUTFILE
  !define OUTFILE "dist\LUMEL-Learn-2.0.0-windows-x64-Setup.exe"
!endif
!ifndef LUMEL_EXE
  !define LUMEL_EXE "${ROOT}\..\build\v2\lumel2.exe"
!endif
!ifndef ARCHLABEL
  !define ARCHLABEL "x64"
!endif

!define APPNAME "LUMEL Learn"
!define APPVERSION "2.0.0"
!define LUMELVERSION "2.0.0"

Name "${APPNAME} ${APPVERSION} (Windows ${ARCHLABEL})"
Caption "${APPNAME} ${APPVERSION} Setup (Windows ${ARCHLABEL})"
OutFile "${OUTFILE}"
InstallDir "$LOCALAPPDATA\Programs\LUMEL"
InstallDirRegKey HKCU "Software\LUMEL" "InstallDir"
RequestExecutionLevel user
BrandingText "Next Step Studios"
ShowInstDetails show
ShowUninstDetails show

VIProductVersion "2.0.0.0"
VIAddVersionKey "ProductName" "LUMEL Learn"
VIAddVersionKey "CompanyName" "Next Step Studios"
VIAddVersionKey "FileDescription" "LUMEL Learn combined setup"
VIAddVersionKey "FileVersion" "2.0.0"
VIAddVersionKey "ProductVersion" "2.0.0"
VIAddVersionKey "LegalCopyright" "Next Step Studios"

!define MUI_ICON "${ROOT}\..\assets\app.ico"
!define MUI_UNICON "${ROOT}\..\assets\app.ico"
!define MUI_ABORTWARNING
!define MUI_WELCOMEPAGE_TITLE "Welcome to LUMEL Learn Setup"
!define MUI_WELCOMEPAGE_TEXT "This wizard installs LUMEL Learn 2.0.0 for Windows ${ARCHLABEL}, a calm offline course for the Lumel language with 240 lessons, 24 projects, and offline narration. It also installs the Lumel 2.0.0 compiler and the editor extension.$\r$\n$\r$\nThis is the Windows ${ARCHLABEL} build. Everything goes into one folder named LUMEL. Old LumelLearn, Lumel, and .lumel folders from earlier versions are cleaned up. You will accept the Terms of Service, pick a folder, and choose shortcuts and file options. The app works fully offline and needs no account.$\r$\n$\r$\nThis build is not signed with a paid certificate, so Windows may show a SmartScreen warning. Click Next to continue."
!insertmacro MUI_PAGE_WELCOME
!define MUI_LICENSEPAGE_TEXT_TOP "Read the Terms of Service. You must accept them to install LUMEL Learn."
!define MUI_LICENSEPAGE_CHECKBOX
!define MUI_LICENSEPAGE_CHECKBOX_TEXT "I accept the Terms of Service"
!insertmacro MUI_PAGE_LICENSE "${ROOT}\..\TERMS_OF_SERVICE.md"
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_COMPONENTS
Page custom OptionsPage OptionsLeave
!insertmacro MUI_PAGE_INSTFILES

!define MUI_FINISHPAGE_TITLE "LUMEL Learn is ready"
!define MUI_FINISHPAGE_TEXT "LUMEL Learn, the Lumel 2.0.0 compiler, and the editor extension are installed in one folder named LUMEL.$\r$\n$\r$\nStart the app with LumelLearn.exe in the install folder or from a shortcut. Open a new terminal and type lumel version to check the compiler. Your progress and songs stay on this computer.$\r$\n$\r$\nClick Finish to close Setup or open the app."
!define MUI_FINISHPAGE_RUN "$INSTDIR\LumelLearn.exe"
!define MUI_FINISHPAGE_RUN_TEXT "Open LUMEL Learn now"
!define MUI_FINISHPAGE_SHOWREADME "$INSTDIR\docs\INSTALL.txt"
!define MUI_FINISHPAGE_SHOWREADME_TEXT "Open the install and unsigned build guide"
!define MUI_FINISHPAGE_SHOWREADME_NOTCHECKED
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

Var OPT_PATH
Var OPT_SHORTCUT
Var OPT_ASSOC
Var PATH_CHECK
Var SHORT_CHECK
Var ASSOC_CHECK

Function .onInit
  StrCpy $OPT_PATH "1"
  StrCpy $OPT_SHORTCUT "1"
  StrCpy $OPT_ASSOC "1"
FunctionEnd

Function OptionsPage
  !insertmacro MUI_HEADER_TEXT "Install options" "Choose how LUMEL Learn works on this computer."
  nsDialogs::Create 1018
  Pop $0
  ${If} $0 == error
    Abort
  ${EndIf}
  ${NSD_CreateCheckbox} 0 6u 100% 12u "Add lumel to PATH so you can run it in a terminal"
  Pop $PATH_CHECK
  ${NSD_SetState} $PATH_CHECK ${BST_CHECKED}
  ${NSD_CreateCheckbox} 0 24u 100% 12u "Create shortcuts (Start menu and desktop)"
  Pop $SHORT_CHECK
  ${NSD_SetState} $SHORT_CHECK ${BST_CHECKED}
  ${NSD_CreateCheckbox} 0 42u 100% 12u "Open .lml files with LUMEL Learn"
  Pop $ASSOC_CHECK
  ${NSD_SetState} $ASSOC_CHECK ${BST_CHECKED}
  ${NSD_CreateLabel} 0 68u 100% 70u "Setup installs everything into one folder named LUMEL: the app (LumelLearn.exe), the hidden engine in the runtime subfolder, narration audio, examples, the compiler in bin, and the editor extension in editors. If VS Code or RS Code is found, Setup installs the extension for you. The app works offline. Progress stays in %APPDATA%\LumelLearn. Do not start the engine file directly; it has no window."
  Pop $0
  nsDialogs::Show
FunctionEnd

Function OptionsLeave
  ${NSD_GetState} $PATH_CHECK $OPT_PATH
  ${NSD_GetState} $SHORT_CHECK $OPT_SHORTCUT
  ${NSD_GetState} $ASSOC_CHECK $OPT_ASSOC
FunctionEnd

Function CleanOldDir
  StrCmp $R0 "$INSTDIR" cleanold_done
  IfFileExists "$R0\*.*" 0 cleanold_done
  IfFileExists "$R0\docs\path-tool.ps1" 0 cleanold_path
  nsExec::ExecToLog 'powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$R0\docs\path-tool.ps1" -Folder "$R0\bin" -Remove'
  Pop $1
cleanold_path:
  DetailPrint "Removing old folder $R0"
  RMDir /r "$R0"
cleanold_done:
FunctionEnd

Section "LUMEL Learn desktop app (required)" SecLearn
  SectionIn RO
  SetShellVarContext current

  ; One folder only: remove old LumelLearn and Lumel install folders and shortcuts.
  StrCpy $R0 "$LOCALAPPDATA\Programs\LumelLearn"
  Call CleanOldDir
  StrCpy $R0 "$LOCALAPPDATA\Programs\Lumel"
  Call CleanOldDir
  StrCpy $R0 "$PROFILE\.lumel"
  Call CleanOldDir
  Delete "$SMPROGRAMS\Lumel Learn\LUMEL Learn.lnk"
  Delete "$SMPROGRAMS\Lumel Learn\Uninstall LUMEL Learn.lnk"
  RMDir "$SMPROGRAMS\Lumel Learn"
  Delete "$SMPROGRAMS\Lumel\LUMEL Learn.lnk"
  Delete "$SMPROGRAMS\Lumel\Uninstall LUMEL Learn.lnk"
  RMDir "$SMPROGRAMS\Lumel"
  Delete "$DESKTOP\LUMEL Learn.lnk"
  DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\LumelLearn"
  DeleteRegKey HKCU "Software\LumelLearn"
  DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\Lumel"
  DeleteRegKey HKCU "Software\Lumel"

  ; Clear stale files from an old Lumel folder. On Windows, Lumel and LUMEL are the same folder.
  RMDir /r "$INSTDIR"

  SetOutPath "$INSTDIR"
  File "${ROOT}\build\win\LumelLearn.exe"
  SetOutPath "$INSTDIR\runtime"
  File "${ROOT}\build\win\LumelLearnEngine.exe"
  SetOutPath "$INSTDIR\audio"
  File "${ROOT}\..\assets\audio\*.mp3"
  SetOutPath "$INSTDIR\examples"
  File "${ROOT}\..\examples\*.lml"
  SetOutPath "$INSTDIR\docs"
  File "${ROOT}\..\README.md"
  File "${ROOT}\..\LICENSE"
  File "${ROOT}\..\NOTICE.txt"
  File "${ROOT}\..\TERMS_OF_SERVICE.md"
  File "${ROOT}\..\RELEASE_NOTES.md"
  File "${ROOT}\..\INSTALL.txt"
  File /oname=UNSIGNED.txt "${ROOT}\..\INSTALL.txt"
  File "${ROOT}\packaging\windows\path-tool.ps1"

  ${If} $OPT_SHORTCUT == "1"
    CreateDirectory "$SMPROGRAMS\LUMEL Learn"
    CreateShortCut "$SMPROGRAMS\LUMEL Learn\LUMEL Learn.lnk" "$INSTDIR\LumelLearn.exe" "" "$INSTDIR\LumelLearn.exe" 0
    CreateShortCut "$SMPROGRAMS\LUMEL Learn\Uninstall LUMEL Learn.lnk" "$INSTDIR\uninstall.exe" "" "$INSTDIR\uninstall.exe" 0
    CreateShortCut "$DESKTOP\LUMEL Learn.lnk" "$INSTDIR\LumelLearn.exe" "" "$INSTDIR\LumelLearn.exe" 0
  ${EndIf}

  ${If} $OPT_ASSOC == "1"
    WriteRegStr HKCU "Software\Classes\.lml" "" "Lumel.Source"
    WriteRegStr HKCU "Software\Classes\.lml" "Content Type" "text/x-lumel"
    WriteRegStr HKCU "Software\Classes\Lumel.Source" "" "Lumel source file"
    WriteRegStr HKCU "Software\Classes\Lumel.Source\DefaultIcon" "" "$INSTDIR\LumelLearn.exe,0"
    WriteRegStr HKCU "Software\Classes\Lumel.Source\shell\open\command" "" '"$INSTDIR\LumelLearn.exe" --open "%1"'
  ${EndIf}

  WriteRegStr HKCU "Software\LUMEL" "InstallDir" "$INSTDIR"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\LUMEL" "DisplayName" "LUMEL Learn"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\LUMEL" "DisplayVersion" "2.0.0"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\LUMEL" "Publisher" "Next Step Studios"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\LUMEL" "DisplayIcon" "$INSTDIR\LumelLearn.exe"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\LUMEL" "UninstallString" '"$INSTDIR\uninstall.exe"'
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\LUMEL" "InstallLocation" "$INSTDIR"
  WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\LUMEL" "NoModify" 1
  WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\LUMEL" "NoRepair" 1
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\LUMEL" "Comments" "Calm offline course for Lumel with 240 lessons, compiler, and editor extension"
  WriteUninstaller "$INSTDIR\uninstall.exe"
SectionEnd

Section "Lumel compiler ${LUMELVERSION} (lumel.exe)" SecCompiler
  SetOutPath "$INSTDIR\bin"
  File /oname=lumel.exe "${LUMEL_EXE}"
  IfSilent comp_path
  IfFileExists "$INSTDIR\bin\lumel.exe" 0 comp_done
  comp_path:
  ${If} $OPT_PATH == "1"
    DetailPrint "Adding $INSTDIR\bin to PATH..."
    nsExec::ExecToLog 'powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$INSTDIR\docs\path-tool.ps1" -Folder "$INSTDIR\bin"'
    Pop $0
  ${EndIf}
  comp_done:
SectionEnd

Section "VS Code / RS Code extension ${LUMELVERSION}" SecExtension
  SetOutPath "$INSTDIR\editors"
  File "${ROOT}\..\editors\vscode\lumel-2.0.0.vsix"
  File "${ROOT}\packaging\windows\install-extension.ps1"
  DetailPrint "Installing the editor extension if an editor is found..."
  nsExec::ExecToLog 'powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$INSTDIR\editors\install-extension.ps1" -Vsix "$INSTDIR\editors\lumel-2.0.0.vsix"'
  Pop $0
SectionEnd

!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
  !insertmacro MUI_DESCRIPTION_TEXT ${SecLearn} "LUMEL Learn desktop app with 240 lessons in 24 units, 24 projects, slide lessons, Music Studio, Word Lab, examples, and offline narration MP3 audio."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecCompiler} "The Lumel 2.0.0 compiler, with fmt, lint, new, repl, pkg, zip and sqlite modules, a JSON decoder, and real desktop GUI builds. Adds lumel to your user PATH when selected on the options page."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecExtension} "Installs the Lumel 2.0.0 editor extension for VS Code or RS Code when a compatible editor is found. The VSIX file is copied to the install folder."
!insertmacro MUI_FUNCTION_DESCRIPTION_END

Section "Uninstall"
  SetShellVarContext current
  ${If} ${FileExists} "$INSTDIR\docs\path-tool.ps1"
    nsExec::ExecToLog 'powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$INSTDIR\docs\path-tool.ps1" -Folder "$INSTDIR\bin" -Remove'
    Pop $0
  ${EndIf}
  Delete "$SMPROGRAMS\LUMEL Learn\LUMEL Learn.lnk"
  Delete "$SMPROGRAMS\LUMEL Learn\Uninstall LUMEL Learn.lnk"
  RMDir "$SMPROGRAMS\LUMEL Learn"
  Delete "$DESKTOP\LUMEL Learn.lnk"
  ReadRegStr $0 HKCU "Software\Classes\.lml" ""
  StrCmp $0 "Lumel.Source" 0 uninstall_keep_assoc
  DeleteRegKey HKCU "Software\Classes\.lml"
uninstall_keep_assoc:
  DeleteRegKey HKCU "Software\Classes\Lumel.Source"
  RMDir /r "$INSTDIR\audio"
  RMDir /r "$INSTDIR\docs"
  RMDir /r "$INSTDIR\bin"
  RMDir /r "$INSTDIR\editors"
  RMDir /r "$INSTDIR\examples"
  RMDir /r "$INSTDIR\runtime"
  Delete "$INSTDIR\LumelLearn.exe"
  Delete "$INSTDIR\uninstall.exe"
  RMDir "$INSTDIR"
  DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\LUMEL"
  DeleteRegKey HKCU "Software\LUMEL"
  ; User progress and songs in %APPDATA%\LumelLearn stay so a reinstall keeps them.
SectionEnd
