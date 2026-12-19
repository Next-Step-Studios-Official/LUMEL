; Lumel compiler 1.3.0 per-user GUI setup for Windows.
; Build with:
;   makensis /DLUMELROOT=C:\path\to\LUMEL /DOUTFILE=C:\path\to\dist\lumel-1.3.0-windows-x64-Setup.exe lumel-installer.nsi
Unicode true
!include "MUI2.nsh"
!include "LogicLib.nsh"

!ifndef LUMELROOT
  !define LUMELROOT "."
!endif
!ifndef OUTFILE
  !define OUTFILE "dist\lumel-1.3.0-windows-x64-Setup.exe"
!endif

!define LUMELVERSION "1.3.0"

Name "Lumel ${LUMELVERSION}"
Caption "Lumel ${LUMELVERSION} Setup"
OutFile "${OUTFILE}"
InstallDir "$LOCALAPPDATA\Programs\Lumel"
InstallDirRegKey HKCU "Software\Lumel" "InstallDir"
RequestExecutionLevel user
BrandingText "Next Step Studios"
ShowInstDetails show

VIProductVersion "1.3.0.0"
VIAddVersionKey "ProductName" "Lumel compiler"
VIAddVersionKey "CompanyName" "Next Step Studios"
VIAddVersionKey "FileDescription" "Lumel compiler GUI setup"
VIAddVersionKey "FileVersion" "1.3.0"
VIAddVersionKey "ProductVersion" "1.3.0"
VIAddVersionKey "LegalCopyright" "Next Step Studios"

!define MUI_ICON "${LUMELROOT}\learn\assets\app.ico"
!define MUI_UNICON "${LUMELROOT}\learn\assets\app.ico"
!define MUI_ABORTWARNING
!define MUI_WELCOMEPAGE_TITLE "Welcome to Lumel Setup"
!define MUI_WELCOMEPAGE_TEXT "This wizard installs the Lumel ${LUMELVERSION} compiler (lumel.exe) and the editor extension for VS Code or RS Code.$\r$\n$\r$\nYou will accept the Terms of Service, pick a folder, and choose options. The compiler works fully offline. It is not signed with a paid certificate.$\r$\n$\r$\nClick Next to continue."
!insertmacro MUI_PAGE_WELCOME
!define MUI_LICENSEPAGE_TEXT_TOP "Read the Terms of Service. You must accept them to install Lumel."
!define MUI_LICENSEPAGE_CHECKBOX
!define MUI_LICENSEPAGE_CHECKBOX_TEXT "I accept the Terms of Service"
!insertmacro MUI_PAGE_LICENSE "${LUMELROOT}\TERMS_OF_SERVICE.md"
!insertmacro MUI_PAGE_DIRECTORY
Page custom OptionsPage OptionsLeave
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_TITLE "Lumel is ready"
!define MUI_FINISHPAGE_TEXT "The Lumel compiler is installed in $INSTDIR\bin.$\r$\n$\r$\nOpen a new terminal and type lumel version to check it. Type lumel help to see all commands.$\r$\n$\r$\nThe editor extension file is in $INSTDIR\editors. Setup installed it if VS Code or RS Code was found."
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

Var OPT_PATH
Var PATH_CHECK

Function .onInit
  StrCpy $OPT_PATH "1"
FunctionEnd

Function OptionsPage
  !insertmacro MUI_HEADER_TEXT "Lumel options" "Choose how to use the compiler."
  nsDialogs::Create 1018
  Pop $0
  ${If} $0 == error
    Abort
  ${EndIf}
  ${NSD_CreateCheckbox} 0 12u 100% 12u "Add lumel to PATH so you can run it in a terminal"
  Pop $PATH_CHECK
  ${NSD_SetState} $PATH_CHECK ${BST_CHECKED}
  ${NSD_CreateLabel} 0 40u 100% 40u "Setup puts lumel.exe in $INSTDIR\bin and the extension in $INSTDIR\editors. If VS Code or RS Code is found, Setup installs the extension for you."
  Pop $0
  nsDialogs::Show
FunctionEnd

Function OptionsLeave
  ${NSD_GetState} $PATH_CHECK $OPT_PATH
FunctionEnd

Section "Lumel compiler ${LUMELVERSION}" SecCompiler
  SectionIn RO
  SetShellVarContext current
  SetOutPath "$INSTDIR\bin"
  File "${LUMELROOT}\bin\lumel.exe"
  SetOutPath "$INSTDIR\editors"
  File "${LUMELROOT}\editors\vscode\lumel-1.3.0.vsix"
  File "${LUMELROOT}\learn\packaging\windows\install-extension.ps1"
  SetOutPath "$INSTDIR\docs"
  File "${LUMELROOT}\TERMS_OF_SERVICE.md"
  File "${LUMELROOT}\README.md"
  File "${LUMELROOT}\learn\packaging\windows\path-tool.ps1"
  SetOutPath "$INSTDIR"
  WriteUninstaller "$INSTDIR\uninstall.exe"
  ${If} $OPT_PATH == "1"
    DetailPrint "Adding $INSTDIR\bin to PATH..."
    nsExec::ExecToLog 'powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$INSTDIR\docs\path-tool.ps1" -Folder "$INSTDIR\bin"'
    Pop $0
  ${EndIf}
  DetailPrint "Installing the editor extension if an editor is found..."
  nsExec::ExecToLog 'powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$INSTDIR\editors\install-extension.ps1" -Vsix "$INSTDIR\editors\lumel-1.3.0.vsix"'
  Pop $0
  WriteRegStr HKCU "Software\Lumel" "InstallDir" "$INSTDIR"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\LumelCompiler" "DisplayName" "Lumel compiler"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\LumelCompiler" "DisplayVersion" "1.3.0"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\LumelCompiler" "Publisher" "Next Step Studios"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\LumelCompiler" "UninstallString" '"$INSTDIR\uninstall.exe"'
  WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\LumelCompiler" "NoModify" 1
  WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\LumelCompiler" "NoRepair" 1
SectionEnd

Section "Uninstall"
  SetShellVarContext current
  ${If} ${FileExists} "$INSTDIR\docs\path-tool.ps1"
    nsExec::ExecToLog 'powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$INSTDIR\docs\path-tool.ps1" -Folder "$INSTDIR\bin" -Remove'
    Pop $0
  ${EndIf}
  RMDir /r "$INSTDIR\bin"
  RMDir /r "$INSTDIR\editors"
  RMDir /r "$INSTDIR\docs"
  Delete "$INSTDIR\uninstall.exe"
  RMDir "$INSTDIR"
  DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\LumelCompiler"
  DeleteRegKey HKCU "Software\Lumel"
SectionEnd
