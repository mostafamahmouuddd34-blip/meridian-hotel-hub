# Makes sure the Meridian database is running.
# Normally it is the Windows service "MeridianPostgreSQL", which starts by itself with Windows.
#   powershell -ExecutionPolicy Bypass -File scripts\start-db.ps1
$pgBin = 'D:\PostgreSQL\pgsql\bin'
& "$pgBin\pg_isready.exe" -h localhost -p 5432 -q
if ($LASTEXITCODE -eq 0) { Write-Host 'PostgreSQL is already running.'; exit 0 }

$service = Get-Service -Name 'MeridianPostgreSQL' -ErrorAction SilentlyContinue
Write-Host 'Starting PostgreSQL...'
if ($service) {
    try { Start-Service -Name 'MeridianPostgreSQL' -ErrorAction Stop } catch { Write-Host $_.Exception.Message }
} else {
    # Launched detached so this script does not wait on the server's output.
    Start-Process -FilePath "$pgBin\pg_ctl.exe" -WindowStyle Hidden `
        -ArgumentList @('-D', '"D:\PostgreSQL\data"', '-l', '"D:\PostgreSQL\server.log"', 'start')
}
for ($i = 0; $i -lt 30; $i++) {
    Start-Sleep -Seconds 1
    & "$pgBin\pg_isready.exe" -h localhost -p 5432 -q
    if ($LASTEXITCODE -eq 0) { Write-Host 'PostgreSQL is running.'; exit 0 }
}
Write-Host 'PostgreSQL did not start. See Windows Event Viewer (service MeridianPostgreSQL) or D:\PostgreSQL\server.log'
exit 1
