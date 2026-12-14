# Builds the Release version and gathers everything it needs into one folder:
#   D:\Builds\MeridianHub\package\Meridian Hotel Operations Hub\
# That folder can be zipped and copied to any Windows 10/11 PC (no Qt install needed).
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$qt = 'D:\Qt\6.10.3\mingw_64'
$pg = 'D:\PostgreSQL\pgsql\bin'
$env:PATH = "D:\Qt\Tools\CMake_64\bin;D:\Qt\Tools\Ninja;D:\Qt\Tools\mingw1310_64\bin;$qt\bin;$env:PATH"

Push-Location $root
try {
    cmake --preset mingw-release
    if ($LASTEXITCODE -ne 0) { throw 'configure failed' }
    cmake --build --preset mingw-release --target MeridianHub
    if ($LASTEXITCODE -ne 0) { throw 'build failed' }
} finally { Pop-Location }

$exeName = 'Meridian Hotel Operations Hub.exe'
$out = 'D:\Builds\MeridianHub\package\Meridian Hotel Operations Hub'
if (Test-Path $out) { Remove-Item -Recurse -Force $out }
New-Item -ItemType Directory -Force $out | Out-Null
Copy-Item "D:\Builds\MeridianHub\release\$exeName" $out

# Qt libraries, plugins (incl. the PostgreSQL driver) and the MinGW runtime
& "$qt\bin\windeployqt.exe" --release --no-translations --compiler-runtime "$out\$exeName"
if ($LASTEXITCODE -ne 0) { throw 'windeployqt failed' }

# libpq and the DLLs it depends on (the QPSQL driver needs them)
foreach ($dll in 'libpq.dll', 'libssl-3-x64.dll', 'libcrypto-3-x64.dll', 'libintl-9.dll', 'libiconv-2.dll',
                 'libwinpthread-1.dll', 'zlib1.dll', 'liblz4.dll', 'libzstd.dll') {
    if (Test-Path "$pg\$dll") { Copy-Item "$pg\$dll" $out -Force }
}
Copy-Item "$root\resources\fonts\OFL.txt" "$out\Font licence (OFL).txt"

$zip = 'D:\Builds\MeridianHub\package\Meridian-Hotel-Operations-Hub-1.0.0-win64.zip'
if (Test-Path $zip) { Remove-Item $zip }
Compress-Archive -Path $out -DestinationPath $zip
Write-Host "Package ready: $out"
Write-Host "Zip ready:     $zip"
