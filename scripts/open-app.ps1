# Used by the desktop shortcut: makes sure PostgreSQL is running, then opens the newest installed version.
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName PresentationFramework
& (Join-Path $PSScriptRoot 'start-db.ps1') | Out-Null
if ($LASTEXITCODE -ne 0) {
    [System.Windows.MessageBox]::Show('The database did not start. See D:\PostgreSQL\server.log', 'Sobih Operation') | Out-Null
    exit 1
}
$current = 'D:\Apps\SobihOperation\current.txt'
$exe = if (Test-Path $current) { Join-Path (Get-Content $current -TotalCount 1).Trim() 'Sobih Operation.exe' } else { '' }
if (-not $exe -or -not (Test-Path $exe)) {
    [System.Windows.MessageBox]::Show('Sobih Operation is not installed yet. Run scripts\package.ps1 first.', 'Sobih Operation') | Out-Null
    exit 1
}
Start-Process -FilePath $exe
