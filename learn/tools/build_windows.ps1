param(
  [string]$Root = (Split-Path $PSScriptRoot -Parent),
  [string]$LumelRoot = "",
  [string]$Nsis = ""
)
# Build Windows release files for LUMEL Learn 1.1.0 + Lumel 1.4.0.
# Outputs only: LUMEL-Learn-1.1.0-windows-x64-Setup.exe and
# LUMEL-Learn-1.1.0-windows-x64-portable.zip in learn\dist.
$ErrorActionPreference = 'Stop'
if (-not $LumelRoot) { $LumelRoot = Split-Path $Root -Parent }
$ver = '1.1.0'
$lver = '1.4.0'
Set-Location $Root
if (Test-Path 'dist') { Remove-Item -Recurse -Force 'dist' }
New-Item -ItemType Directory -Force dist, build, (Join-Path $Root 'build\win') | Out-Null

$lumelExe = $env:LUMEL_BIN
if (-not $lumelExe) { $lumelExe = Join-Path $LumelRoot 'bin\lumel.exe' }
if (-not (Test-Path $lumelExe)) { throw "Lumel compiler not found: $lumelExe" }

if (-not $env:LUMEL_VCVARS -and -not (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
  $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
  if (Test-Path $vswhere) {
    $vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if ($vs) {
      $vc = Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'
      if (Test-Path $vc) { $env:LUMEL_VCVARS = $vc }
    }
  }
}

$winDir = Join-Path $Root 'build\win'
$hostOut = Join-Path $winDir 'LumelLearn.exe'
$engineOut = Join-Path $winDir 'LumelLearnEngine.exe'
$buildBat = Join-Path $LumelRoot 'runtime\host\build.bat'
Write-Host "Building window host..."
& cmd.exe /c "`"$buildBat`" `"$hostOut`""
if ($LASTEXITCODE -ne 0 -or -not (Test-Path $hostOut)) { throw 'Host build failed' }
Write-Host "Building Lumel engine..."
& $lumelExe build (Join-Path $Root 'src\main.lml') -o $engineOut --gui
if ($LASTEXITCODE -ne 0 -or -not (Test-Path $engineOut)) { throw 'Engine build failed' }

$vsix = Join-Path $LumelRoot "editors\vscode\lumel-$lver.vsix"
if (-not (Test-Path $vsix)) { throw "VSIX not found: $vsix" }

# Portable zip: one top folder named LUMEL with engine in runtime\.
$stage = Join-Path $Root "build\portable\LUMEL"
if (Test-Path (Join-Path $Root 'build\portable')) { Remove-Item -Recurse -Force (Join-Path $Root 'build\portable') }
New-Item -ItemType Directory -Force (Join-Path $stage 'runtime'), (Join-Path $stage 'audio'), (Join-Path $stage 'bin'), (Join-Path $stage 'editors'), (Join-Path $stage 'examples'), (Join-Path $stage 'docs') | Out-Null
Copy-Item $hostOut (Join-Path $stage 'LumelLearn.exe')
Copy-Item $engineOut (Join-Path $stage 'runtime\LumelLearnEngine.exe')
Copy-Item (Join-Path $Root 'assets\audio\*.mp3') (Join-Path $stage 'audio')
if (-not (Test-Path (Join-Path $stage 'audio\u1l1.mp3'))) { throw 'Narration MP3 files are missing from assets\audio' }
Copy-Item $lumelExe (Join-Path $stage 'bin\lumel.exe')
Copy-Item $vsix (Join-Path $stage "editors\lumel-$lver.vsix")
Copy-Item (Join-Path $LumelRoot 'examples\*.lml') (Join-Path $stage 'examples')
foreach ($d in @('README.md', 'LICENSE', 'NOTICE.txt', 'TERMS_OF_SERVICE.md', 'RELEASE_NOTES.md', 'INSTALL.txt')) {
  Copy-Item (Join-Path $Root $d) (Join-Path $stage "docs\$d")
}
Copy-Item (Join-Path $Root 'INSTALL.txt') (Join-Path $stage 'docs\UNSIGNED.txt')
Copy-Item (Join-Path $Root 'INSTALL.txt') (Join-Path $stage 'INSTALL.txt')
@"
LUMEL Learn $ver for Windows x64 (portable)
==========================================
This build is not signed with a paid certificate. Windows may show a SmartScreen
warning. Choose More info, then Run anyway.

This folder is named LUMEL. Run LumelLearn.exe to open the app. Do not start the
engine in the runtime folder directly; it has no window.

The app works offline and saves progress in %APPDATA%\LumelLearn.
Narration audio (MP3) is in the audio folder.
The Lumel $lver compiler is in bin\lumel.exe.
The VS Code / RS Code extension is in editors\lumel-$lver.vsix.
Examples are in the examples folder.

Read INSTALL.txt for unsigned build steps for every system and file type.
For guided setup, use the Setup.exe file from the release page.
"@ | Set-Content -Encoding UTF8 (Join-Path $stage 'README-PORTABLE.txt')
$zip = Join-Path $Root "dist\LUMEL-Learn-$ver-windows-x64-portable.zip"
Compress-Archive -Path $stage -DestinationPath $zip -Force

# Locate makensis.
if (-not $Nsis) {
  $cands = @(
    "$env:LOCALAPPDATA\Temp\nsis_portable\nsis-3.10\makensis.exe",
    'C:\Program Files (x86)\NSIS\makensis.exe',
    'C:\Program Files\NSIS\makensis.exe',
    (Join-Path $env:LOCALAPPDATA 'Programs\NSIS\makensis.exe'),
    (Join-Path $Root 'build\tools\NSIS\makensis.exe')
  )
  foreach ($c in $cands) { if (Test-Path $c) { $Nsis = $c; break } }
}
if (-not $Nsis -and (Get-Command makensis.exe -ErrorAction SilentlyContinue)) { $Nsis = (Get-Command makensis.exe).Source }
if (-not $Nsis) {
  $zipTool = Join-Path $Root 'build\tools\nsis.zip'
  $dirTool = Join-Path $Root 'build\tools'
  New-Item -ItemType Directory -Force $dirTool | Out-Null
  if (-not (Test-Path $zipTool)) {
    Write-Host 'Downloading NSIS...'
    & curl.exe -fsSL -o $zipTool 'https://sourceforge.net/projects/nsis/files/NSIS%203/3.10/nsis-3.10.zip/download'
  }
  Expand-Archive -Path $zipTool -DestinationPath (Join-Path $dirTool 'NSIS') -Force
  $found = Get-ChildItem (Join-Path $dirTool 'NSIS') -Recurse -Filter makensis.exe | Select-Object -First 1
  if ($found) { $Nsis = $found.FullName }
}
if (-not $Nsis -or -not (Test-Path $Nsis)) { throw 'makensis.exe not found. Install NSIS 3 or pass -Nsis.' }
Write-Host "Using NSIS: $Nsis"

$setupOut = Join-Path $Root "dist\LUMEL-Learn-$ver-windows-x64-Setup.exe"
& $Nsis "/DROOT=$Root" "/DOUTFILE=$setupOut" (Join-Path $Root 'packaging\windows\installer.nsi')
if ($LASTEXITCODE -ne 0 -or -not (Test-Path $setupOut)) { throw 'Learn setup build failed' }

Get-ChildItem (Join-Path $Root 'dist') | Sort-Object Name | Format-Table Name, Length
