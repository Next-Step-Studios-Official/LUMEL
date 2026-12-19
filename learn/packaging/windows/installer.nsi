; LUMEL Learn 1.0.0 combined setup for Windows (per-user, no admin needed).
; Installs the desktop app, offline narration, Lumel compiler, and editor extension.
; Build with:
;   makensis /DROOT=C:\path\to\LUMEL\learn /DOUTFILE=C:\path\to\dist\LumelLearn-1.0.0-windows-x64-Setup.exe installer.nsi
Unicode true
!include "MUI2.nsh"
!include "LogicLib.nsh"
!include "WinMessages.nsh"

!ifndef ROOT
  !define ROOT "."
!endif
!ifndef OUTFILE
  !define OUTFILE "dist\LumelLearn-1.0.0-windows-x64-Setup.exe"
!endif

!define APPNAME "LUMEL Learn"
!define APPVERSION "1.0.0"
!define LUMELVERSION "1.3.0"

Name "${APPNAME} ${APPVERSION}"
Caption "${APPNAME} ${APPVERSION} Setup"
OutFile "${OUTFILE}"
InstallDir "$LOCALAPPDATA\Programs\LumelLearn"
InstallDirRegKey HKCU "Software\LumelLearn" "InstallDir"
RequestExecutionLevel user
BrandingText "Next Step Studios"
ShowInstDetails show
ShowUninstDetails show

VIProductVersion "1.0.0.0"
VIAddVersionKey "ProductName" "LUMEL Learn"
VIAddVersionKey "CompanyName" "Next Step Studios"
VIAddVersionKey "FileDescription" "LUMEL Learn combined setup"
VIAddVersionKey "FileVersion" "1.0.0"
VIAddVersionKey "ProductVersion" "1.0.0"
VIAddVersionKey "LegalCopyright" "Next Step Studios"

!define MUI_ICON "${ROOT}\assets\app.ico"
!define MUI_UNICON "${ROOT}\assets\app.ico"
!define MUI_ABORTWARNING
!define MUI_WELCOMEPAGE_TITLE "Welcome to LUMEL Learn Setup"
!define MUI_WELCOMEPAGE_TEXT "This wizard installs LUMEL Learn, a calm offline course for the Lumel language, together with the Lumel compiler and the editor extension.$\r$\n$\r$\nYou will accept the Terms of Service, pick a folder, and choose shortcuts. The app works fully offline and needs no account. It is not signed with a paid certificate, so Windows may show a SmartScreen warning.$\r$\n$\r$\nClick Next to continue."
!insertmacro MUI_PAGE_WELCOME
!define MUI_LICENSEPAGE_TEXT_TOP "Read the Terms of Service. You must accept them to install LUMEL Learn."
!define MUI_LICENSEPAGE_CHECKBOX
!define MUI_LICENSEPAGE_CHECKBOX_TEXT "I accept the Terms of Service"
!insertmacro MUI_PAGE_LICENSE "${ROOT}\TERMS_OF_SERVICE.md"
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_COMPONENTS
Page custom OptionsPage OptionsLeave
!insertmacro MUI_PAGE_INSTFILES

!define MUI_FINISHPAGE_TITLE "LUMEL Learn is ready"
!define MUI_FINISHPAGE_TEXT "LUMEL Learn, the Lumel compiler, and the editor extension are installed.$\r$\n$\r$\nOpen a new terminal and type lumel version to check the compiler. Your progress and songs stay on this computer.$\r$\n$\r$\nClick Finish to close Setup or open the app."
!define MUI_FINISHPAGE_RUN "$INSTDIR\LumelLearn.exe"
!define MUI_FINISHPAGE_RUN_TEXT "Open LUMEL Learn now"
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

Var OPT_PATH
Var OPT_SHORTCUT
Var PATH_CHECK
Var SHORT_CHECK

Function .onInit
  StrCpy $OPT_PATH "1"
  StrCpy $OPT_SHORTCUT "1"
FunctionEnd

Function OptionsPage
  !insertmacro MUI_HEADER_TEXT "Install options" "Choose how LUMEL Learn works on this computer."
  nsDialogs::Create 1018
  Pop $0
  ${If} $0 == error
    Abort
  ${EndIf}
  ${NSD_CreateCheckbox} 0 12u 100% 12u "Add lumel to PATH so you can run it in a terminal"
  Pop $PATH_CHECK
  ${NSD_SetState} $PATH_CHECK ${BST_CHECKED}
  ${NSD_CreateCheckbox} 0 32u 100% 12u "Create shortcuts (Start menu and desktop)"
  Pop $SHORT_CHECK
  ${NSD_SetState} $SHORT_CHECK ${BST_CHECKED}
  ${NSD_CreateLabel} 0 60u 100% 44u "Setup installs the Lumel compiler to $INSTDIR\bin and stores the editor extension in $INSTDIR\editors. If VS Code or RS Code is found, Setup installs the extension for you. The app works offline. Progress stays in %APPDATA%\LumelLearn."
  Pop $0
  nsDialogs::Show
FunctionEnd

Function OptionsLeave
  ${NSD_GetState} $PATH_CHECK $OPT_PATH
  ${NSD_GetState} $SHORT_CHECK $OPT_SHORTCUT
FunctionEnd

Section "LUMEL Learn desktop app (required)" SecLearn
  SectionIn RO
  SetShellVarContext current
  SetOutPath "$INSTDIR"
  File "${ROOT}\dist\LumelLearn.exe"
  File "${ROOT}\dist\LumelLearnEngine.exe"
  SetOutPath "$INSTDIR\audio"
  File "${ROOT}\assets\audio\*.wav"
  SetOutPath "$INSTDIR\docs"
  File "${ROOT}\README.md"
  File "${ROOT}\LICENSE"
  File "${ROOT}\NOTICE.txt"
  File "${ROOT}\TERMS_OF_SERVICE.md"
  File "${ROOT}\RELEASE_NOTES.md"
  File "${ROOT}\packaging\windows\path-tool.ps1"
  FileOpen $0 "$INSTDIR\docs\UNSIGNED.txt" w
  FileWrite $0 "LUMEL Learn is not signed with a paid code signing certificate.$\r$\n"
  FileWrite $0 "Windows may show a SmartScreen warning. Choose More info, then Run anyway.$\r$\n"
  FileWrite $0 "The app works offline and stores your progress in %APPDATA%\LumelLearn.$\r$\n"
  FileWrite $0 "It uses the Microsoft Edge WebView2 runtime. Windows 10 and 11 include it.$\r$\n"
  FileClose $0
  SetOutPath "$INSTDIR"
  WriteUninstaller "$INSTDIR\uninstall.exe"

  ${If} $OPT_SHORTCUT == "1"
    CreateDirectory "$SMPROGRAMS\Lumel Learn"
    CreateShortCut "$SMPROGRAMS\Lumel Learn\LUMEL Learn.lnk" "$INSTDIR\LumelLearn.exe" "" "$INSTDIR\LumelLearn.exe" 0
    CreateShortCut "$SMPROGRAMS\Lumel Learn\Uninstall LUMEL Learn.lnk" "$INSTDIR\uninstall.exe" "" "$INSTDIR\uninstall.exe" 0
    CreateShortCut "$DESKTOP\LUMEL Learn.lnk" "$INSTDIR\LumelLearn.exe" "" "$INSTDIR\LumelLearn.exe" 0
  ${EndIf}

  WriteRegStr HKCU "Software\LumelLearn" "InstallDir" "$INSTDIR"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\LumelLearn" "DisplayName" "LUMEL Learn"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\LumelLearn" "DisplayVersion" "1.0.0"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\LumelLearn" "Publisher" "Next Step Studios"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\LumelLearn" "DisplayIcon" "$INSTDIR\LumelLearn.exe"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\LumelLearn" "UninstallString" '"$INSTDIR\uninstall.exe"'
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\LumelLearn" "InstallLocation" "$INSTDIR"
  WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\LumelLearn" "NoModify" 1
  WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\LumelLearn" "NoRepair" 1
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\LumelLearn" "Comments" "Calm offline course for Lumel, with compiler and editor extension"
SectionEnd

Section "Lumel compiler ${LUMELVERSION} (lumel.exe)" SecCompiler
  SetOutPath "$INSTDIR\bin"
  File "${ROOT}\dist\lumel.exe"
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
  File "${ROOT}\dist\lumel-1.3.0.vsix"
  File "${ROOT}\packaging\windows\install-extension.ps1"
  DetailPrint "Installing the editor extension if an editor is found..."
  nsExec::ExecToLog 'powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$INSTDIR\editors\install-extension.ps1" -Vsix "$INSTDIR\editors\lumel-1.3.0.vsix"'
  Pop $0
SectionEnd

!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
  !insertmacro MUI_DESCRIPTION_TEXT ${SecLearn} "LUMEL Learn desktop app with all 60 lessons, 12 projects, Music Studio, Word Lab, and offline narration audio."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecCompiler} "The Lumel 1.3.0 compiler. Adds lumel to your user PATH when selected on the options page."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecExtension} "Installs the Lumel editor extension for VS Code or RS Code when a compatible editor is found. The VSIX file is copied to the install folder."
!insertmacro MUI_FUNCTION_DESCRIPTION_END

Section "Uninstall"
  SetShellVarContext current
  ${If} ${FileExists} "$INSTDIR\docs\path-tool.ps1"
    nsExec::ExecToLog 'powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$INSTDIR\docs\path-tool.ps1" -Folder "$INSTDIR\bin" -Remove'
    Pop $0
  ${EndIf}
  Delete "$SMPROGRAMS\Lumel Learn\LUMEL Learn.lnk"
  Delete "$SMPROGRAMS\Lumel Learn\Uninstall LUMEL Learn.lnk"
  RMDir "$SMPROGRAMS\Lumel Learn"
  Delete "$DESKTOP\LUMEL Learn.lnk"
  RMDir /r "$INSTDIR\audio"
  RMDir /r "$INSTDIR\docs"
  RMDir /r "$INSTDIR\bin"
  RMDir /r "$INSTDIR\editors"
  Delete "$INSTDIR\LumelLearn.exe"
  Delete "$INSTDIR\LumelLearnEngine.exe"
  Delete "$INSTDIR\uninstall.exe"
  RMDir "$INSTDIR"
  DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\LumelLearn"
  DeleteRegKey HKCU "Software\LumelLearn"
  ; User progress and songs in %APPDATA%\LumelLearn stay so a reinstall keeps them.
SectionEnd
