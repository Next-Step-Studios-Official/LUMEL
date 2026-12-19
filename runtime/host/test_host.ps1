$host_exe = 'D:\LumelLearn\build_test\new\LumelLearn.exe'
$data = 'D:\LumelLearn\build_test\new\host_data'
$assets = 'D:\LumelLearn\build_test\new\assets'
New-Item -ItemType Directory -Force $data | Out-Null
$p = Start-Process -FilePath $host_exe -ArgumentList @('--data-dir', $data, '--assets-dir', $assets) -PassThru
Start-Sleep -Seconds 5
$procs = Get-Process | Where-Object { $_.ProcessName -like 'LumelLearn*' }
foreach ($x in $procs) {
  Write-Host ("PROC {0} pid={1} title=[{2}] exited={3}" -f $x.ProcessName, $x.Id, $x.MainWindowTitle, $x.HasExited)
}
Write-Host ("HOST_ID=" + $p.Id)
