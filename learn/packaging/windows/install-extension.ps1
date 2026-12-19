param(
  [Parameter(Mandatory=$true)][string]$Vsix
)
# Install the Lumel extension for a compatible editor if one is found.
$ErrorActionPreference = 'SilentlyContinue'
$cands = @()
foreach ($n in @('code.cmd', 'code-insiders.cmd', 'codium.cmd', 'rscode.cmd')) {
  $c = Get-Command $n -ErrorAction SilentlyContinue
  if ($c -and $c.Source) { $cands += $c.Source }
}
$paths = @(
  (Join-Path $env:LOCALAPPDATA 'Programs\Microsoft VS Code\bin\code.cmd'),
  (Join-Path $env:ProgramFiles 'Microsoft VS Code\bin\code.cmd'),
  (Join-Path ${env:ProgramFiles(x86)} 'Microsoft VS Code\bin\code.cmd'),
  (Join-Path $env:LOCALAPPDATA 'Programs\RS Code\bin\rscode.cmd'),
  (Join-Path $env:LOCALAPPDATA 'Programs\RS Code\bin\code.cmd'),
  (Join-Path $env:ProgramFiles 'RS Code\bin\rscode.cmd'),
  (Join-Path $env:LOCALAPPDATA 'Programs\VSCodium\bin\codium.cmd')
)
foreach ($p in $paths) {
  if ($p -and (Test-Path $p) -and ($cands -notcontains $p)) { $cands += $p }
}
foreach ($c in $cands) {
  try {
    $out = & $c --install-extension $Vsix --force 2>&1
    if ($LASTEXITCODE -eq 0) {
      Write-Host "Lumel extension installed with $c"
      exit 0
    }
  } catch {}
}
Write-Host "No VS Code or RS Code editor was found. The extension file is at $Vsix."
exit 0
