# Updates existing databases (meridian and meridian_test) without losing data:
# runs database\migrations\*.sql, then reloads every function from schema.sql and re-applies the grants.
param([string[]]$Databases = @('meridian', 'meridian_test'))
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$psql = 'D:\PostgreSQL\pgsql\bin\psql.exe'
$schema = Get-Content "$root\database\schema.sql" -Raw

# Every function and trigger function, as CREATE OR REPLACE
$functions = [regex]::Matches($schema, '(?ms)^CREATE FUNCTION .*?\$\$;') |
    ForEach-Object { $_.Value -replace '^CREATE FUNCTION', 'CREATE OR REPLACE FUNCTION' }
# Triggers, views and grants at the end of the schema
$triggers = [regex]::Matches($schema, '(?m)^CREATE TRIGGER .*$') | ForEach-Object {
    $name = ($_.Value -split ' ')[2]; $table = ($_.Value -split ' ON ')[1].Split(' ')[0]
    "DROP TRIGGER IF EXISTS $name ON $table;`n" + $_.Value }
$grants = [regex]::Matches($schema, '(?ms)^(REVOKE EXECUTE|GRANT EXECUTE) .*?;') | ForEach-Object { $_.Value }

$reload = "SET search_path = app, pg_temp;`n" + ($functions -join "`n`n") + "`n" + ($triggers -join "`n") + "`n" + ($grants -join "`n") + "`n"
$tmp = Join-Path $env:TEMP 'meridian-reload-functions.sql'
Set-Content -Path $tmp -Value $reload -Encoding utf8

# The postgres password lives in the git-ignored dev credentials file
$pgPassword = ''
foreach ($line in Get-Content "$root\database\dev-credentials.local.ini") {
    if ($line -match '^\[(.+)\]$') { $section = $Matches[1]; continue }
    if ($section -eq 'postgres' -and $line -match '^password=(.*)$') { $pgPassword = $Matches[1].Trim() }
}
$env:PGPASSWORD = $pgPassword
$env:PGOPTIONS = '-c client_min_messages=warning'
try {
    foreach ($db in $Databases) {
        foreach ($m in Get-ChildItem "$root\database\migrations\*.sql" | Sort-Object Name) {
            & $psql -w -h localhost -U postgres -d $db -v ON_ERROR_STOP=1 -q -f $m.FullName
            if ($LASTEXITCODE -ne 0) { throw "Migration $($m.Name) failed on $db" }
        }
        & $psql -w -h localhost -U postgres -d $db -v ON_ERROR_STOP=1 -q -f $tmp
        if ($LASTEXITCODE -ne 0) { throw "Reloading functions failed on $db" }
        Write-Host "Updated ${db}"
    }
} finally {
    $env:PGPASSWORD = $null
    Remove-Item $tmp -ErrorAction SilentlyContinue
}
