param(
  [ValidateSet('x86','x64','arm64')][string]$Arch = 'x64',
  [string]$LumelRoot = "",
  [switch]$RealInstall
)
# Test the Windows release files for one chip.
# Without -RealInstall this only uses build\ci (no PATH, registry, or
# shortcuts change). With -RealInstall it also runs the real silent setup and
# uninstaller, like GitHub Actions does on a fresh runner.
$ErrorActionPreference = 'Stop'
$learn = Split-Path $PSScriptRoot -Parent
if (-not $LumelRoot) { $LumelRoot = Split-Path $learn -Parent }
$LumelRoot = [System.IO.Path]::GetFullPath($LumelRoot)
$learn = [System.IO.Path]::GetFullPath($learn)
$ver = '2.0.0'
$archLabel = $Arch
$dist = Join-Path $learn 'dist'
$setupName = "LUMEL-Learn-$ver-windows-$archLabel-Setup.exe"
$zipName = "LUMEL-Learn-$ver-windows-$archLabel-portable.zip"
$setup = Join-Path $dist $setupName
$zip = Join-Path $dist $zipName
function Need([bool]$cond, [string]$msg) { if (-not $cond) { throw $msg } }
function Get-PeMachine([string]$path) {
  $fs = [System.IO.File]::OpenRead($path)
  try {
    $br = New-Object System.IO.BinaryReader($fs)
    $fs.Position = 0x3C
    $pe = $br.ReadInt32()
    $fs.Position = $pe
    if ($br.ReadUInt32() -ne 0x00004550) { throw "not a PE file: $path" }
    return [int]$br.ReadUInt16()
  } finally { $fs.Dispose() }
}
$wantMachine = switch ($Arch) { 'x86' { 0x014c } 'x64' { 0x8664 } 'arm64' { 0xaa64 } }
function NeedArch([string]$path, [string]$what) {
  Need (Test-Path $path) "missing $what`: $path"
  $m = Get-PeMachine $path
  Need ($m -eq $wantMachine) ("wrong chip for {0}: machine 0x{1:X4}, wanted 0x{2:X4}" -f $what, $m, $wantMachine)
}
function NeedDocs([string]$dir, [string]$label) {
  foreach ($f in @('README.md', 'LICENSE', 'NOTICE.txt', 'TERMS_OF_SERVICE.md', 'RELEASE_NOTES.md', 'INSTALL.txt', 'UNSIGNED.txt')) {
    Need (Test-Path (Join-Path $dir $f)) "$label doc missing: $f"
  }
}

Need (Test-Path $setup) "missing setup file: $setupName"
Need (Test-Path $zip) "missing portable zip: $zipName"
$old = & (Join-Path $LumelRoot 'bin\lumel.exe') version
Need ($LASTEXITCODE -eq 0 -and "$old" -match '1\.4\.0') "old release compiler changed: $old"

$ci = Join-Path $LumelRoot "build\ci\win-$Arch"
if (Test-Path $ci) { Remove-Item -Recurse -Force $ci }
New-Item -ItemType Directory -Force $ci | Out-Null

Write-Host "Checking Windows $Arch portable zip..."
Expand-Archive -Path $zip -DestinationPath (Join-Path $ci 'portable') -Force
$pa = Join-Path $ci 'portable\LUMEL'
Need (Test-Path "$pa\LumelLearn.exe") 'portable host missing in LUMEL folder'
Need (Test-Path "$pa\runtime\LumelLearnEngine.exe") 'portable engine missing from runtime'
Need (-not (Test-Path "$pa\LumelLearnEngine.exe")) 'engine should be hidden in runtime'
NeedArch "$pa\LumelLearn.exe" 'portable host'
NeedArch "$pa\runtime\LumelLearnEngine.exe" 'portable engine'
NeedArch "$pa\bin\lumel.exe" 'portable compiler'
Need ((Get-ChildItem "$pa\audio\*.mp3").Count -eq 240) 'portable audio count wrong'
Need (Test-Path "$pa\editors\lumel-2.0.0.vsix") 'portable vsix missing'
NeedDocs "$pa\docs" 'portable'
Need (Test-Path "$pa\INSTALL.txt") 'portable root INSTALL.txt missing'
Need (Test-Path "$pa\README-PORTABLE.txt") 'portable README-PORTABLE.txt missing'
Need ((Get-ChildItem "$pa\examples\*.lml").Count -ge 9) 'portable examples missing'
$cver = & "$pa\bin\lumel.exe" version
Need ($LASTEXITCODE -eq 0 -and "$cver" -match '2\.0\.0') "portable compiler is not 2.0.0: $cver"
$mb = ((Get-ChildItem $pa -Recurse -File | Measure-Object Length -Sum).Sum) / 1MB
Write-Host ("portable content size MB: " + [math]::Round($mb, 1))
Need ($mb -ge 80) 'portable content is under 80 MB'
python "$learn\tools\smoke_engine.py" --engine "$pa\runtime\LumelLearnEngine.exe" --assets-dir $pa --data-dir "$ci\smoke-portable"
Need ($LASTEXITCODE -eq 0) 'portable engine smoke failed'

Write-Host 'Checking setup wizard protocol with a payload staged from the portable folder...'
$payload = Join-Path $ci 'payload'
New-Item -ItemType Directory -Force "$payload\app\runtime", "$payload\app\audio", "$payload\docs", "$payload\examples", "$payload\bin", "$payload\editors", "$payload\icon" | Out-Null
Copy-Item "$pa\LumelLearn.exe" "$payload\app\LumelLearn.exe"
Copy-Item "$pa\runtime\LumelLearnEngine.exe" "$payload\app\runtime\LumelLearnEngine.exe"
Copy-Item "$pa\audio\*.mp3" "$payload\app\audio"
Copy-Item "$pa\docs\*" "$payload\docs"
Copy-Item "$pa\examples\*.lml" "$payload\examples"
Copy-Item "$pa\bin\lumel.exe" "$payload\bin\lumel.exe"
Copy-Item "$pa\editors\lumel-2.0.0.vsix" "$payload\editors\lumel-2.0.0.vsix"
Copy-Item (Join-Path $LumelRoot 'assets\icon-256.png') "$payload\icon\lumel-learn.png"
python "$learn\tools\test_setup.py" --engine "$pa\runtime\LumelLearnEngine.exe" --payload $payload --install-dir "$ci\setup-protocol" --platform windows
Need ($LASTEXITCODE -eq 0) 'setup protocol test failed'
$protoExe = Join-Path $ci 'setup-protocol\LumelLearn.exe'
NeedArch $protoExe 'setup protocol host'
NeedArch (Join-Path $ci 'setup-protocol\runtime\LumelLearnEngine.exe') 'setup protocol engine'
NeedArch (Join-Path $ci 'setup-protocol\bin\lumel.exe') 'setup protocol compiler'
$pcver = & (Join-Path $ci 'setup-protocol\bin\lumel.exe') version
Need ($LASTEXITCODE -eq 0 -and "$pcver" -match '2\.0\.0') 'setup protocol compiler is not 2.0.0'

if ($RealInstall) {
  Write-Host 'Checking real silent setup, installed app, shortcuts, PATH, and uninstaller...'
  $old1 = Join-Path $env:LOCALAPPDATA 'Programs\LumelLearn'
  $old2 = Join-Path $env:LOCALAPPDATA 'Programs\Lumel'
  New-Item -ItemType Directory -Force $old1, $old2 | Out-Null
  Set-Content (Join-Path $old1 'old.txt') 'old'
  Set-Content (Join-Path $old2 'old.txt') 'old'
  $oldLnkDir = Join-Path $env:APPDATA 'Microsoft\Windows\Start Menu\Programs\Lumel Learn'
  New-Item -ItemType Directory -Force $oldLnkDir | Out-Null
  Set-Content (Join-Path $oldLnkDir 'LUMEL Learn.lnk') 'old'
  $oldDesk = Join-Path ([Environment]::GetFolderPath('Desktop')) 'LUMEL Learn.lnk'
  Set-Content $oldDesk 'old'

  Start-Process -FilePath $setup -ArgumentList '/S' -Wait
  $dir = Join-Path $env:LOCALAPPDATA 'Programs\LUMEL'
  $exe = Join-Path $dir 'LumelLearn.exe'
  Need (Test-Path $exe) 'setup did not install the host in Programs\LUMEL'
  NeedArch $exe 'installed host'
  Need (Test-Path (Join-Path $dir 'runtime\LumelLearnEngine.exe')) 'setup did not install engine in runtime'
  NeedArch (Join-Path $dir 'runtime\LumelLearnEngine.exe') 'installed engine'
  Need (-not (Test-Path (Join-Path $dir 'LumelLearnEngine.exe'))) 'engine should be hidden in runtime'
  NeedArch (Join-Path $dir 'bin\lumel.exe') 'installed compiler'
  Need ((Get-ChildItem (Join-Path $dir 'audio\*.mp3')).Count -eq 240) 'installed audio count wrong'
  Need (Test-Path (Join-Path $dir 'editors\lumel-2.0.0.vsix')) 'VSIX missing from install'
  NeedDocs (Join-Path $dir 'docs') 'installed'
  Need ((Get-ChildItem (Join-Path $dir 'examples\*.lml')).Count -ge 9) 'examples missing from install'
  Need (-not (Test-Path $old1)) 'old LumelLearn folder was not cleaned'
  Need (-not (Test-Path (Join-Path $old2 'old.txt'))) 'old Lumel folder files were not cleaned'
  $smb = ((Get-ChildItem $dir -Recurse -File | Measure-Object Length -Sum).Sum) / 1MB
  Write-Host ("installed size MB: " + [math]::Round($smb, 1))
  Need ($smb -ge 80) 'installed app is under 80 MB'
  $lnk = Join-Path $env:APPDATA 'Microsoft\Windows\Start Menu\Programs\LUMEL Learn\LUMEL Learn.lnk'
  Need (Test-Path $lnk) 'Start menu shortcut missing'
  $desk = Join-Path ([Environment]::GetFolderPath('Desktop')) 'LUMEL Learn.lnk'
  Need (Test-Path $desk) 'desktop shortcut missing'
  $cver = & (Join-Path $dir 'bin\lumel.exe') version
  Need ($LASTEXITCODE -eq 0 -and "$cver" -match '2\.0\.0') 'installed compiler failed'
  $userPath = [Environment]::GetEnvironmentVariable('Path', 'User')
  Need ($userPath -like "*$dir\bin*") 'PATH entry missing after setup'
  $assoc = Get-ItemProperty -Path 'HKCU:\Software\Classes\.lml' -ErrorAction SilentlyContinue
  Need ($null -ne $assoc -and $assoc.'(default)' -eq 'Lumel.Source') '.lml association missing'
  $cmd = (Get-ItemProperty -Path 'HKCU:\Software\Classes\Lumel.Source\shell\open\command' -ErrorAction SilentlyContinue).'(default)'
  Need ($cmd -like '*--open*') '.lml open command missing --open'
  python "$learn\tools\smoke_engine.py" --engine (Join-Path $dir 'runtime\LumelLearnEngine.exe') --assets-dir $dir --data-dir "$ci\smoke-installed"
  Need ($LASTEXITCODE -eq 0) 'installed engine smoke failed'

  Start-Process -FilePath (Join-Path $dir 'uninstall.exe') -ArgumentList '/S' -Wait
  for ($i = 0; $i -lt 40 -and (Test-Path $exe); $i++) { Start-Sleep -Milliseconds 500 }
  Need (-not (Test-Path $exe)) 'uninstaller did not remove the app'
  $userPath2 = [Environment]::GetEnvironmentVariable('Path', 'User')
  Need ($userPath2 -notlike "*$dir\bin*") 'uninstaller did not remove PATH entry'
  Need (-not (Test-Path 'HKCU:\Software\Classes\Lumel.Source')) 'uninstaller did not remove .lml association'
  Write-Host 'real silent install and uninstall checks passed.'
}

Write-Host "Windows $Arch checks passed."
