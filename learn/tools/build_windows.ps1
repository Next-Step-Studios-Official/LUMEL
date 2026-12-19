param(
  [string]$Root = (Split-Path $PSScriptRoot -Parent),
  [string]$LumelRoot = "",
  [string]$Nsis = ""
)
# Build Windows release files for LUMEL Learn and the Lumel compiler setup.
$ErrorActionPreference = 'Stop'
if (-not $LumelRoot) { $LumelRoot = Split-Path $Root -Parent }
$ver = '1.0.0'
$lver = '1.3.0'
Set-Location $Root
New-Item -ItemType Directory -Force dist, build | Out-Null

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

$hostOut = Join-Path $Root 'dist\LumelLearn.exe'
$engineOut = Join-Path $Root 'dist\LumelLearnEngine.exe'
$buildBat = Join-Path $LumelRoot 'runtime\host\build.bat'
Write-Host "Building window host..."
& cmd.exe /c "`"$buildBat`" `"$hostOut`""
if ($LASTEXITCODE -ne 0 -or -not (Test-Path $hostOut)) { throw 'Host build failed' }
Write-Host "Building Lumel engine..."
& $lumelExe build (Join-Path $Root 'src\main.lml') -o $engineOut --gui
if ($LASTEXITCODE -ne 0 -or -not (Test-Path $engineOut)) { throw 'Engine build failed' }

Copy-Item $lumelExe (Join-Path $Root 'dist\lumel.exe') -Force
$vsix = Join-Path $LumelRoot 'editors\vscode\lumel-1.3.0.vsix'
if (-not (Test-Path $vsix)) { throw "VSIX not found: $vsix" }
Copy-Item $vsix (Join-Path $Root 'dist\lumel-1.3.0.vsix') -Force

# Portable zip with app, audio, compiler, extension, and docs.
$stage = Join-Path $Root "build\portable\LumelLearn-$ver-windows-x64"
if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
New-Item -ItemType Directory -Force (Join-Path $stage 'audio'), (Join-Path $stage 'bin'), (Join-Path $stage 'editors'), (Join-Path $stage 'docs') | Out-Null
Copy-Item $hostOut (Join-Path $stage 'LumelLearn.exe')
Copy-Item $engineOut (Join-Path $stage 'LumelLearnEngine.exe')
Copy-Item (Join-Path $Root 'assets\audio\*.wav') (Join-Path $stage 'audio')
Copy-Item (Join-Path $Root 'dist\lumel.exe') (Join-Path $stage 'bin\lumel.exe')
Copy-Item $vsix (Join-Path $stage 'editors\lumel-1.3.0.vsix')
foreach ($d in @('README.md', 'LICENSE', 'NOTICE.txt', 'TERMS_OF_SERVICE.md', 'RELEASE_NOTES.md')) {
  Copy-Item (Join-Path $Root $d) (Join-Path $stage "docs\$d")
}
@"
LUMEL Learn $ver for Windows x64 (portable)
==========================================
This build is not signed with a paid certificate. Windows may show a SmartScreen
warning. Choose More info, then Run anyway.

Run LumelLearn.exe from this folder. It opens a real desktop window with the
Microsoft Edge WebView2 runtime that comes with Windows 10 and 11.

The app works offline and saves progress in %APPDATA%\LumelLearn.
Narration audio is in the audio folder.
The Lumel compiler is in bin\lumel.exe.
The VS Code / RS Code extension is in editors\lumel-1.3.0.vsix.
For guided setup, use the Setup.exe file from the release page.
"@ | Set-Content -Encoding UTF8 (Join-Path $stage 'README-PORTABLE.txt')
$zip = Join-Path $Root "dist\LumelLearn-$ver-windows-x64-portable.zip"
if (Test-Path $zip) { Remove-Item -Force $zip }
Compress-Archive -Path (Join-Path $stage '*') -DestinationPath $zip -Force

# Locate makensis.
if (-not $Nsis) {
  $cands = @(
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

$setupOut = Join-Path $Root "dist\LumelLearn-$ver-windows-x64-Setup.exe"
& $Nsis "/DROOT=$Root" "/DOUTFILE=$setupOut" (Join-Path $Root 'packaging\windows\installer.nsi')
if ($LASTEXITCODE -ne 0 -or -not (Test-Path $setupOut)) { throw 'Learn setup build failed' }

$lumelSetup = Join-Path $Root "dist\lumel-$lver-windows-x64-Setup.exe"
& $Nsis "/DLUMELROOT=$LumelRoot" "/DOUTFILE=$lumelSetup" (Join-Path $Root 'packaging\windows\lumel-installer.nsi')
if ($LASTEXITCODE -ne 0 -or -not (Test-Path $lumelSetup)) { throw 'Lumel setup build failed' }

Get-ChildItem (Join-Path $Root 'dist') | Sort-Object Name | Format-Table Name, Length
