# Builds the Release version and installs it as a new version folder, so it works even while the app is open:
#   D:\Apps\SobihOperation\<date-time>\     (the desktop shortcut always opens the newest one, see current.txt)
#   D:\Builds\MeridianHub\package\Sobih-Operation-<version>-win64.zip   (to copy to another PC)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$qt = 'D:\Qt\6.10.3\mingw_64'
$pg = 'D:\PostgreSQL\pgsql\bin'
$apps = 'D:\Apps\SobihOperation'
$env:PATH = "D:\Qt\Tools\CMake_64\bin;D:\Qt\Tools\Ninja;D:\Qt\Tools\mingw1310_64\bin;$qt\bin;$env:PATH"

Push-Location $root
try {
    cmake --preset mingw-release
    if ($LASTEXITCODE -ne 0) { throw 'configure failed' }
    cmake --build --preset mingw-release --target MeridianHub
    if ($LASTEXITCODE -ne 0) { throw 'build failed' }
} finally { Pop-Location }

$exeName = 'Sobih Operation.exe'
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
# libpq, OpenSSL, zlib and lz4 are built with Visual C++ and need its runtime. A new PC may not have the
# Visual C++ Redistributable installed, so the runtime DLLs travel with the app (app-local copy).
$sys = if ([Environment]::Is64BitProcess) { "$env:windir\System32" } else { "$env:windir\Sysnative" }
foreach ($dll in 'vcruntime140.dll', 'vcruntime140_1.dll') {
    if (Test-Path "$sys\$dll") { Copy-Item "$sys\$dll" $out -Force } elseif ($dll -eq 'vcruntime140.dll') { throw "$dll not found on this computer" }
}
# Only the PostgreSQL driver is used; the other database drivers need software a PC will not have.
foreach ($drv in 'qsqlibase.dll', 'qsqlmimer.dll', 'qsqloci.dll', 'qsqlodbc.dll') { Remove-Item "$out\sqldrivers\$drv" -ErrorAction SilentlyContinue }
Copy-Item "$root\resources\fonts\OFL.txt" "$out\Font licence (OFL).txt"
if (-not (Test-Path "$out\sqldrivers\qsqlpsql.dll")) { throw 'PostgreSQL driver missing from the package' }

# The shortcut opens whatever current.txt points to; the icon lives outside the version folders.
Copy-Item "$root\resources\app.ico" "$apps\app.ico" -Force
Set-Content -Path "$apps\current.txt" -Value $out -Encoding ascii

# Zip for copying to another PC
$zipDir = 'D:\Builds\MeridianHub\package'
New-Item -ItemType Directory -Force $zipDir | Out-Null
$zip = Join-Path $zipDir 'Sobih-Operation-1.0.0-win64.zip'
if (Test-Path $zip) { Remove-Item $zip }
$zipStage = Join-Path $env:TEMP "sobih-zip-$stamp\Sobih Operation"
Copy-Item $out $zipStage -Recurse
Compress-Archive -Path $zipStage -DestinationPath $zip

# Zip for the other office computers: same program, plus server.ini pointing at this computer
# (where the shared database runs) and a one-click desktop shortcut maker.
$ip = (Get-NetIPAddress -AddressFamily IPv4 | Where-Object {
        $_.IPAddress -notmatch '^(127\.|169\.254\.)' -and $_.InterfaceAlias -notmatch 'vEthernet|Loopback|VirtualBox|VMware' -and $_.PrefixOrigin -ne 'WellKnown'
      } | Sort-Object InterfaceMetric | Select-Object -First 1).IPAddress
if ($ip) {
    Set-Content -Path "$zipStage\server.ini" -Encoding ascii -Value @(
        '; Where the shared Sobih Operation database is: the main office computer, found by its network name.',
        '; backup_host is its network address, tried only if the name cannot be found.',
        '; To use another computer, change host= below (or press Ctrl+Shift+S on the sign-in screen).',
        '[database]', "host=$env:COMPUTERNAME", "backup_host=$ip", 'port=5432', 'name=meridian')
    Set-Content -Path "$zipStage\Add desktop icon.cmd" -Encoding ascii -Value @(
        '@echo off',
        'rem Creates a "Sobih Operation" icon on this computer''s desktop.',
        'powershell -NoProfile -ExecutionPolicy Bypass -Command "$exe = Join-Path ''%~dp0'' ''Sobih Operation.exe''; $w = New-Object -ComObject WScript.Shell; $s = $w.CreateShortcut([IO.Path]::Combine($w.SpecialFolders(''Desktop''), ''Sobih Operation.lnk'')); $s.TargetPath = $exe; $s.WorkingDirectory = ''%~dp0''; $s.IconLocation = $exe + '',0''; $s.Save()"',
        'echo Done. Open Sobih Operation from the icon on your desktop.',
        'pause')
    $officeZip = Join-Path $zipDir 'Sobih-Operation-for-office-computers.zip'
    if (Test-Path $officeZip) { Remove-Item $officeZip }
    Compress-Archive -Path $zipStage -DestinationPath $officeZip
    # a copy on the desktop, ready to send to the other office computers
    $desktopZip = Join-Path ([Environment]::GetFolderPath('Desktop')) (Split-Path $officeZip -Leaf)
    Copy-Item $officeZip $desktopZip -Force
    Write-Host "Office zip: $officeZip (database at $env:COMPUTERNAME, backup $ip), copy on desktop: $desktopZip"
}
Remove-Item (Split-Path $zipStage) -Recurse -Force

# Remove older versions that are not in use (a running copy keeps its folder until it closes)
Get-ChildItem $apps -Directory | Where-Object { $_.FullName -ne $out } | ForEach-Object {
    try { Remove-Item $_.FullName -Recurse -Force -ErrorAction Stop } catch { }
}
# The old single install folder, if it is free now
$old = Join-Path $zipDir 'Meridian Hotel Operations Hub'
if (Test-Path $old) { try { Remove-Item $old -Recurse -Force -ErrorAction Stop } catch { } }
# Files from before the app was renamed to Sobih Operation
foreach ($f in 'Meridian-Hotel-Operations-Hub-1.0.0-win64.zip', 'Meridian-for-office-computers.zip') {
    $p = Join-Path $zipDir $f; if (Test-Path $p) { Remove-Item $p -Force }
}
$oldRunning = @(Get-Process -Name 'Meridian Hotel Operations Hub' -ErrorAction SilentlyContinue).Count -gt 0
if (-not $oldRunning -and (Test-Path 'D:\Apps\MeridianHub')) { try { Remove-Item 'D:\Apps\MeridianHub' -Recurse -Force -ErrorAction Stop } catch { } }

Write-Host "Installed: $out"
Write-Host "Zip ready: $zip"
