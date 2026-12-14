# Builds the Release version and installs it as a new version folder, so it works even while the app is open:
#   D:\Apps\MeridianHub\<date-time>\     (the desktop shortcut always opens the newest one, see current.txt)
#   D:\Builds\MeridianHub\package\Meridian-Hotel-Operations-Hub-<version>-win64.zip   (to copy to another PC)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$qt = 'D:\Qt\6.10.3\mingw_64'
$pg = 'D:\PostgreSQL\pgsql\bin'
$apps = 'D:\Apps\MeridianHub'
$env:PATH = "D:\Qt\Tools\CMake_64\bin;D:\Qt\Tools\Ninja;D:\Qt\Tools\mingw1310_64\bin;$qt\bin;$env:PATH"

Push-Location $root
try {
    cmake --preset mingw-release
    if ($LASTEXITCODE -ne 0) { throw 'configure failed' }
    cmake --build --preset mingw-release --target MeridianHub
    if ($LASTEXITCODE -ne 0) { throw 'build failed' }
} finally { Pop-Location }

$exeName = 'Meridian Hotel Operations Hub.exe'
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$out = Join-Path $apps $stamp
New-Item -ItemType Directory -Force $out | Out-Null
Copy-Item "D:\Builds\MeridianHub\release\$exeName" $out

# Qt libraries, plugins (incl. the PostgreSQL driver) and the MinGW runtime
& "$qt\bin\windeployqt.exe" --release --no-translations --compiler-runtime "$out\$exeName" | Out-Null
if ($LASTEXITCODE -ne 0) { throw 'windeployqt failed' }

# libpq and the DLLs it depends on (the QPSQL driver needs them)
foreach ($dll in 'libpq.dll', 'libssl-3-x64.dll', 'libcrypto-3-x64.dll', 'libintl-9.dll', 'libiconv-2.dll',
                 'libwinpthread-1.dll', 'zlib1.dll', 'liblz4.dll', 'libzstd.dll') {
    if (Test-Path "$pg\$dll") { Copy-Item "$pg\$dll" $out -Force }
}
Copy-Item "$root\resources\fonts\OFL.txt" "$out\Font licence (OFL).txt"
if (-not (Test-Path "$out\sqldrivers\qsqlpsql.dll")) { throw 'PostgreSQL driver missing from the package' }

# The shortcut opens whatever current.txt points to; the icon lives outside the version folders.
Copy-Item "$root\resources\app.ico" "$apps\app.ico" -Force
Set-Content -Path "$apps\current.txt" -Value $out -Encoding ascii

# Zip for copying to another PC
$zipDir = 'D:\Builds\MeridianHub\package'
New-Item -ItemType Directory -Force $zipDir | Out-Null
$zip = Join-Path $zipDir 'Meridian-Hotel-Operations-Hub-1.0.0-win64.zip'
if (Test-Path $zip) { Remove-Item $zip }
$zipStage = Join-Path $env:TEMP "meridian-zip-$stamp\Meridian Hotel Operations Hub"
Copy-Item $out $zipStage -Recurse
Compress-Archive -Path $zipStage -DestinationPath $zip
Remove-Item (Split-Path $zipStage) -Recurse -Force

# Remove older versions that are not in use (a running copy keeps its folder until it closes)
Get-ChildItem $apps -Directory | Where-Object { $_.FullName -ne $out } | ForEach-Object {
    try { Remove-Item $_.FullName -Recurse -Force -ErrorAction Stop } catch { }
}
# The old single install folder, if it is free now
$old = Join-Path $zipDir 'Meridian Hotel Operations Hub'
if (Test-Path $old) { try { Remove-Item $old -Recurse -Force -ErrorAction Stop } catch { } }

Write-Host "Installed: $out"
Write-Host "Zip ready: $zip"
