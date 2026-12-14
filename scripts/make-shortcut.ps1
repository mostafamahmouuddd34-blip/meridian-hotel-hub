# Puts a "Meridian Hotel Operations Hub" shortcut on the Windows desktop.
$launcher = Join-Path $PSScriptRoot 'open-app.ps1'
$exe = 'D:\Builds\MeridianHub\package\Meridian Hotel Operations Hub\Meridian Hotel Operations Hub.exe'
$lnk = Join-Path ([Environment]::GetFolderPath('Desktop')) 'Meridian Hotel Operations Hub.lnk'
$shell = New-Object -ComObject WScript.Shell
$s = $shell.CreateShortcut($lnk)
$s.TargetPath = "$env:SystemRoot\System32\WindowsPowerShell\v1.0\powershell.exe"
$s.Arguments = "-NoProfile -WindowStyle Hidden -ExecutionPolicy Bypass -File `"$launcher`""
$s.WorkingDirectory = Split-Path $PSScriptRoot
$s.IconLocation = "$exe,0"
$s.WindowStyle = 7   # start minimised, so no console flashes up
$s.Description = 'Meridian Hotel Operations Hub'
$s.Save()
Write-Host "Shortcut created: $lnk"
