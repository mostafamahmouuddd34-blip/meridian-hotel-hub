# Creates (or re-creates) the local development database on drive D:.
#   powershell -ExecutionPolicy Bypass -File scripts\setup-db.ps1
# Generates random passwords on first run and keeps them in database\dev-credentials.local.ini
# (that file is git-ignored; open it to see the sign-in passwords for the sample staff).
$ErrorActionPreference = 'Stop'
$root    = Split-Path -Parent $PSScriptRoot
$pgBin   = 'D:\PostgreSQL\pgsql\bin'
$dataDir = 'D:\PostgreSQL\data'
$logFile = 'D:\PostgreSQL\server.log'
$creds   = Join-Path $root 'database\dev-credentials.local.ini'
$staff   = 'ahmed', 'nour', 'karim', 'salma', 'youssef', 'mariam', 'mustafa'

function New-Password {
    $chars = 'abcdefghijkmnpqrstuvwxyzABCDEFGHJKLMNPQRSTUVWXYZ23456789'.ToCharArray()
    $bytes = New-Object byte[] 20
    [Security.Cryptography.RandomNumberGenerator]::Create().GetBytes($bytes)
    -join ($bytes | ForEach-Object { $chars[$_ % $chars.Length] })
}

function Read-Ini($path) {
    $ini = @{}; $section = ''
    foreach ($line in Get-Content $path) {
        if ($line -match '^\[(.+)\]$') { $section = $Matches[1]; continue }
        if ($line -match '^([^=]+)=(.*)$') { $ini["$section.$($Matches[1].Trim())"] = $Matches[2].Trim() }
    }
    $ini
}

if (-not (Test-Path $creds)) {
    $lines = @('[database]', 'host=localhost', 'port=5432', 'name=meridian', '', '[postgres]', "password=$(New-Password)", '', '[staff]')
    foreach ($s in $staff) { $lines += "$s=$(New-Password)" }
    Set-Content -Path $creds -Value $lines -Encoding ascii
    Write-Host "Created $creds"
}
$ini = Read-Ini $creds
# Staff added after the file was created get a password too (you can edit it in the file)
foreach ($s in $staff) {
    if (-not $ini.ContainsKey("staff.$s")) {
        Add-Content -Path $creds -Value "$s=$(New-Password)" -Encoding ascii
        $ini["staff.$s"] = (Read-Ini $creds)["staff.$s"]
    }
}

if (-not (Test-Path (Join-Path $dataDir 'PG_VERSION'))) {
    Write-Host 'Initialising the database cluster on D:...'
    # initdb drops admin rights, so the folder must exist and belong to this user
    New-Item -ItemType Directory -Force $dataDir | Out-Null
    & icacls $dataDir /grant "$($env:USERNAME):(OI)(CI)F" /T /Q | Out-Null
    & icacls (Split-Path $dataDir) /grant "$($env:USERNAME):(OI)(CI)M" /Q | Out-Null
    $pwFile = Join-Path $env:TEMP "pg-init-$([guid]::NewGuid()).txt"
    Set-Content -Path $pwFile -Value $ini['postgres.password'] -Encoding ascii -NoNewline
    try {
        & "$pgBin\initdb.exe" -D $dataDir -U postgres -A scram-sha-256 --pwfile=$pwFile -E UTF8 --no-locale | Out-Host
        if ($LASTEXITCODE -ne 0) { throw 'initdb failed' }
    } finally { Remove-Item $pwFile -Force }
}

& (Join-Path $PSScriptRoot 'start-db.ps1')
if ($LASTEXITCODE -ne 0) { throw "PostgreSQL did not start, see $logFile" }

$env:PGPASSWORD = $ini['postgres.password']
$psql = @("$pgBin\psql.exe", '-h', 'localhost', '-p', $ini['database.port'], '-U', 'postgres', '-v', 'ON_ERROR_STOP=1', '-q')

Write-Host 'Dropping the old databases and staff logins (if any)...'
foreach ($db in 'meridian', 'meridian_test') {
    & $psql[0] $psql[1..($psql.Length - 1)] -d postgres -c "DROP DATABASE IF EXISTS $db WITH (FORCE);"
}
$oldLogins = & $psql[0] $psql[1..($psql.Length - 1)] -d postgres -At -c @"
SELECT r.rolname FROM pg_roles r JOIN pg_auth_members m ON m.member = r.oid JOIN pg_roles g ON g.oid = m.roleid
WHERE g.rolname IN ('ops_team','sales_team','manager_team') AND r.rolname <> 'postgres';
"@
foreach ($login in $oldLogins) {
    if ($login) { & $psql[0] $psql[1..($psql.Length - 1)] -d postgres -c "DROP ROLE IF EXISTS `"$login`";" }
}

$vars = @()
foreach ($s in $staff) { $vars += '-v'; $vars += "pw_$s=$($ini["staff.$s"])" }
# meridian = the app's database; meridian_test = used by the automated tests
foreach ($db in 'meridian', 'meridian_test') {
    Write-Host "Creating database $db..."
    & $psql[0] $psql[1..($psql.Length - 1)] -d postgres -c "CREATE DATABASE $db ENCODING 'UTF8' TEMPLATE template0;"
    if ($LASTEXITCODE -ne 0) { throw 'CREATE DATABASE failed' }
    & $psql[0] $psql[1..($psql.Length - 1)] -d $db -f (Join-Path $root 'database\schema.sql')
    if ($LASTEXITCODE -ne 0) { throw 'schema.sql failed' }
    & $psql[0] $psql[1..($psql.Length - 1)] -d $db @vars -f (Join-Path $root 'database\seed.sql') | Out-Null
    if ($LASTEXITCODE -ne 0) { throw 'seed.sql failed' }
}
Remove-Item Env:PGPASSWORD

Write-Host 'Database ready. Sign-in passwords are in database\dev-credentials.local.ini'
