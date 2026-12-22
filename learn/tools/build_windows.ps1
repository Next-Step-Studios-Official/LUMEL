param(
  [string]$Root = (Split-Path $PSScriptRoot -Parent),
  [string]$LumelRoot = "",
  [string]$Nsis = "",
  [ValidateSet('x86','x64','arm64')][string]$Arch = 'x64',
  [string]$LumelBin = ""
)
# Build Windows release files for LUMEL Learn 2.0.0 + Lumel 2.0.0.
# Writes two 2.0.0 files for one chip to learn\dist:
#   LUMEL-Learn-2.0.0-windows-<arch>-Setup.exe
#   LUMEL-Learn-2.0.0-windows-<arch>-portable.zip
# Other files in learn\dist (such as old 1.1.0 downloads) are kept.
$ErrorActionPreference = 'Stop'
if (-not $LumelRoot) { $LumelRoot = Split-Path $Root -Parent }
$Root = [System.IO.Path]::GetFullPath($Root)
$LumelRoot = [System.IO.Path]::GetFullPath($LumelRoot)
$ver = '2.0.0'
$lver = '2.0.0'
$archLabel = $Arch
Set-Location $Root
New-Item -ItemType Directory -Force dist, build, (Join-Path $Root 'build\win') | Out-Null
$setupName = "LUMEL-Learn-$ver-windows-$archLabel-Setup.exe"
$zipName = "LUMEL-Learn-$ver-windows-$archLabel-portable.zip"
Remove-Item -Force -ErrorAction SilentlyContinue (Join-Path $Root "dist\$setupName"), (Join-Path $Root "dist\$zipName")

function Get-ArchCompilerPath([string]$a) {
  if ($a -eq 'x86') { return (Join-Path $LumelRoot 'build\v2\lumel2-x86.exe') }
  if ($a -eq 'arm64') { return (Join-Path $LumelRoot 'build\v2\lumel2-arm64.exe') }
  return (Join-Path $LumelRoot 'build\v2\lumel2.exe')
}

$hostOs = $env:PROCESSOR_ARCHITEW6432
if (-not $hostOs) { $hostOs = $env:PROCESSOR_ARCHITECTURE }
if ($hostOs -match 'ARM64') { $hostArch = 'arm64' } elseif ($hostOs -match '64') { $hostArch = 'x64' } else { $hostArch = 'x86' }

$compiler = $LumelBin
if (-not $compiler) { $compiler = $env:LUMEL_BIN }
if (-not $compiler) { $compiler = Get-ArchCompilerPath $Arch }
if (-not (Test-Path $compiler)) {
  throw "Lumel 2.0.0 compiler for Windows $Arch not found: $compiler. Build it first with tools\build_v2.bat $Arch."
}
$compilerVersion = & $compiler version 2>$null
if ($LASTEXITCODE -ne 0 -or "$compilerVersion" -notmatch '2\.0\.0') {
  throw "This is not a Lumel 2.0.0 compiler: $compiler ($compilerVersion)"
}
if ($hostArch -eq $Arch) {
  $engineBuilder = $compiler
  $targetArgs = @()
} else {
  $engineBuilder = Get-ArchCompilerPath $hostArch
  if (-not (Test-Path $engineBuilder)) {
    throw "Host compiler for Windows $hostArch not found: $engineBuilder. Build it first with tools\build_v2.bat $hostArch."
  }
  $targetArgs = @('--target', $Arch)
}

foreach ($d in @('README.md', 'LICENSE', 'NOTICE.txt', 'TERMS_OF_SERVICE.md', 'RELEASE_NOTES.md', 'INSTALL.txt')) {
  $p = Join-Path $LumelRoot $d
  if (-not (Test-Path $p)) { throw "Shared doc missing: $p" }
}
if (-not (Test-Path (Join-Path $LumelRoot 'assets\app.ico'))) { throw 'assets\app.ico is missing' }
if (-not (Test-Path (Join-Path $LumelRoot 'assets\audio\u1l1.mp3'))) { throw 'Narration MP3 files are missing from assets\audio' }

function Find-VcVars([string]$HostArch, [string]$TargetArch) {
  $vs = ''
  foreach ($vswhere in @(
    (Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'),
    (Join-Path $env:ProgramFiles 'Microsoft Visual Studio\Installer\vswhere.exe')
  )) {
    if (Test-Path $vswhere) {
      $vs = & $vswhere -latest -products * -property installationPath 2>$null | Select-Object -First 1
      if ($vs) { break }
    }
  }
  if (-not $vs) {
    $cands = @(
      (Join-Path $env:ProgramFiles 'Microsoft Visual Studio\18\Community'),
      (Join-Path $env:ProgramFiles 'Microsoft Visual Studio\18\Professional'),
      (Join-Path $env:ProgramFiles 'Microsoft Visual Studio\18\Enterprise'),
      (Join-Path $env:ProgramFiles 'Microsoft Visual Studio\18\BuildTools'),
      (Join-Path $env:ProgramFiles 'Microsoft Visual Studio\2022\Community'),
      (Join-Path $env:ProgramFiles 'Microsoft Visual Studio\2022\Professional'),
      (Join-Path $env:ProgramFiles 'Microsoft Visual Studio\2022\Enterprise'),
      (Join-Path $env:ProgramFiles 'Microsoft Visual Studio\2022\BuildTools'),
      (Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\2022\BuildTools')
    )
    foreach ($c in $cands) { if (Test-Path (Join-Path $c 'VC\Auxiliary\Build\vcvarsall.bat')) { $vs = $c; break } }
  }
  if (-not $vs) { throw 'Visual Studio was not found. Install MSVC build tools, or set LUMEL_VCVARS.' }
  $map = @{
    'x64-x86' = 'vcvarsamd64_x86.bat'; 'x64-x64' = 'vcvars64.bat'; 'x64-arm64' = 'vcvarsamd64_arm64.bat';
    'arm64-x86' = 'vcvarsarm64_x86.bat'; 'arm64-x64' = 'vcvarsarm64_amd64.bat'; 'arm64-arm64' = 'vcvarsarm64.bat';
    'x86-x86' = 'vcvars32.bat'; 'x86-x64' = 'vcvarsx86_amd64.bat'; 'x86-arm64' = 'vcvarsx86_arm64.bat'
  }
  $file = Join-Path $vs ("VC\Auxiliary\Build\" + $map["$HostArch-$TargetArch"])
  if (-not (Test-Path $file)) { throw "Visual Studio build script not found for Windows $TargetArch`: $file" }
  return $file
}

$winDir = Join-Path $Root 'build\win'
$hostOut = Join-Path $winDir 'LumelLearn.exe'
$engineOut = Join-Path $winDir 'LumelLearnEngine.exe'
$buildBat = Join-Path $LumelRoot 'runtime\host\build.bat'
Write-Host "Building window host for Windows $Arch..."
$env:LUMEL_VCVARS = Find-VcVars $hostArch $Arch
& cmd.exe /c "`"$buildBat`" `"$hostOut`""
if ($LASTEXITCODE -ne 0 -or -not (Test-Path $hostOut)) { throw 'Host build failed' }
Write-Host "Building Lumel engine for Windows $Arch..."
# The Learn engine is a protocol engine launched by LumelLearn.exe. Do not
# pass --gui: in Lumel 2.0.0 that builds a self-hosted desktop window app.
& $engineBuilder build (Join-Path $Root 'src\main.lml') -o $engineOut @targetArgs
if ($LASTEXITCODE -ne 0 -or -not (Test-Path $engineOut)) { throw 'Engine build failed' }

$vsix = Join-Path $LumelRoot "editors\vscode\lumel-$lver.vsix"
if (-not (Test-Path $vsix)) { throw "VSIX not found: $vsix" }

# Portable zip: one top folder named LUMEL with engine in runtime\.
$stage = Join-Path $Root "build\portable-$Arch\LUMEL"
if (Test-Path (Join-Path $Root "build\portable-$Arch")) { Remove-Item -Recurse -Force (Join-Path $Root "build\portable-$Arch") }
New-Item -ItemType Directory -Force (Join-Path $stage 'runtime'), (Join-Path $stage 'audio'), (Join-Path $stage 'bin'), (Join-Path $stage 'editors'), (Join-Path $stage 'examples'), (Join-Path $stage 'docs') | Out-Null
Copy-Item $hostOut (Join-Path $stage 'LumelLearn.exe')
Copy-Item $engineOut (Join-Path $stage 'runtime\LumelLearnEngine.exe')
Copy-Item (Join-Path $LumelRoot 'assets\audio\*.mp3') (Join-Path $stage 'audio')
Copy-Item $compiler (Join-Path $stage 'bin\lumel.exe')
Copy-Item $vsix (Join-Path $stage "editors\lumel-$lver.vsix")
Copy-Item (Join-Path $LumelRoot 'examples\*.lml') (Join-Path $stage 'examples')
foreach ($d in @('README.md', 'LICENSE', 'NOTICE.txt', 'TERMS_OF_SERVICE.md', 'RELEASE_NOTES.md', 'INSTALL.txt')) {
  Copy-Item (Join-Path $LumelRoot $d) (Join-Path $stage "docs\$d")
}
Copy-Item (Join-Path $LumelRoot 'INSTALL.txt') (Join-Path $stage 'docs\UNSIGNED.txt')
Copy-Item (Join-Path $LumelRoot 'INSTALL.txt') (Join-Path $stage 'INSTALL.txt')
@"
LUMEL Learn $ver for Windows $archLabel (portable)
=================================================
This build is not signed with a paid certificate. Windows may show a SmartScreen
warning. Choose More info, then Run anyway.

This folder is named LUMEL. Run LumelLearn.exe to open the app. Do not start the
engine in the runtime folder directly; it has no window.

This is the Windows $archLabel build. Use it on a Windows PC with a matching chip.
The app works offline and saves progress in %APPDATA%\LumelLearn.
Narration audio (MP3) is in the audio folder.
The Lumel $lver compiler is in bin\lumel.exe.
The VS Code / RS Code extension is in editors\lumel-$lver.vsix.
Examples are in the examples folder.

Read INSTALL.txt for unsigned build steps for every chip and system.
For guided setup, use the Setup.exe file from the release page.
"@ | Set-Content -Encoding UTF8 (Join-Path $stage 'README-PORTABLE.txt')
$zip = Join-Path $Root "dist\$zipName"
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

$setupOut = Join-Path $Root "dist\$setupName"
& $Nsis "/DROOT=$Root" "/DOUTFILE=$setupOut" "/DLUMEL_EXE=$compiler" "/DARCHLABEL=$archLabel" (Join-Path $Root 'packaging\windows\installer.nsi')
if ($LASTEXITCODE -ne 0 -or -not (Test-Path $setupOut)) { throw 'Learn setup build failed' }

if (Test-Path (Join-Path $Root 'build')) { Remove-Item -Recurse -Force (Join-Path $Root 'build') }
Get-ChildItem (Join-Path $Root 'dist') | Sort-Object Name | Format-Table Name, Length
