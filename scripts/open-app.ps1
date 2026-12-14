# Used by the desktop shortcut: makes sure PostgreSQL is running, then opens the app.
$ErrorActionPreference = 'Stop'
& (Join-Path $PSScriptRoot 'start-db.ps1') | Out-Null
if ($LASTEXITCODE -ne 0) {
    Add-Type -AssemblyName PresentationFramework
    [System.Windows.MessageBox]::Show('The database did not start. See D:\PostgreSQL\server.log', 'Meridian') | Out-Null
    exit 1
}
Start-Process -FilePath 'D:\Builds\MeridianHub\package\Meridian Hotel Operations Hub\Meridian Hotel Operations Hub.exe'
