param(
  [Parameter(Mandatory=$true)][string]$Folder,
  [switch]$Remove
)
# Add or remove one folder in the per-user PATH for LUMEL Learn setup.
$ErrorActionPreference = 'SilentlyContinue'
$target = $Folder.TrimEnd('\')
$current = [Environment]::GetEnvironmentVariable('Path', 'User')
if ($null -eq $current) { $current = '' }
$parts = @($current.Split(';') | Where-Object { $_ -ne '' })
if ($Remove) {
  $next = @($parts | Where-Object { $_.TrimEnd('\') -ine $target }) -join ';'
} else {
  $has = @($parts | Where-Object { $_.TrimEnd('\') -ieq $target })
  if ($has.Count -gt 0) { exit 0 }
  if ($current.Trim().Length -gt 0) { $next = $current.TrimEnd(';') + ';' + $target } else { $next = $target }
}
if ($next -ne $current) {
  [Environment]::SetEnvironmentVariable('Path', $next, 'User')
  try {
    Add-Type -Namespace LumelWin32 -Name NativeMethods -MemberDefinition '[DllImport("user32.dll", SetLastError = true, CharSet = CharSet.Auto)] public static extern IntPtr SendMessageTimeout(IntPtr hWnd, uint Msg, UIntPtr wParam, string lParam, uint fuFlags, uint uTimeout, out UIntPtr lpdwResult);'
    $res = [UIntPtr]::Zero
    [LumelWin32.NativeMethods]::SendMessageTimeout([IntPtr]0xffff, 0x001A, [UIntPtr]::Zero, 'Environment', 2, 5000, [ref]$res) | Out-Null
  } catch {}
}
exit 0
