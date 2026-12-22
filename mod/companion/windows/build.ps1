# Run by build.bat, for testing on Windows; releases are made by package.sh.
# Runs build.sh in MSYS2, then installs the mod in Documents\Roadside Camera
# Mod. Only the mod's own files are replaced there: settings, logs and race
# lines stay. If the mod is open, its exe is moved aside; close and reopen the
# mod to get the new one.
# Needs MSYS2 (in C:\msys64, or where MSYS2_ROOT says) with the package
# mingw-w64-x86_64-gcc.
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path "$PSScriptRoot\..\..\..").Path
$msys = if ($env:MSYS2_ROOT) { $env:MSYS2_ROOT } else { 'C:\msys64' }
$bash = "$msys\usr\bin\bash.exe"
if (-not (Test-Path $bash)) { throw "MSYS2 not found in $msys" }

$env:MSYSTEM = 'MINGW64'
$env:MSYS2_PATH_TYPE = 'inherit'   # build.sh asks Git for the version
$env:CHERE_INVOKING = '1'          # stay in this folder
Set-Location $root
& $bash -lc 'sh mod/companion/build.sh'
if ($LASTEXITCODE) { throw 'build.sh failed' }

$to = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'Roadside Camera Mod'
New-Item -ItemType Directory -Force $to | Out-Null
# Exes moved aside by earlier builds, unless still running.
Get-ChildItem $to -Filter 'roadside.exe.old-*' | Remove-Item -Force -ErrorAction SilentlyContinue
$exe = "$to\roadside.exe"
if (Test-Path $exe) {
    try { Remove-Item -Force $exe }
    catch {
        Rename-Item $exe ('roadside.exe.old-' + (Get-Date -Format yyyyMMddHHmmss))
        Write-Host 'The mod is open: close and reopen it to get this build.'
    }
}
Copy-Item "$root\build\roadside.exe" $exe
Copy-Item "$root\mod\data\GameCameras.xml" $to -Force
Copy-Item "$root\mod\README_PLAYER.txt" "$to\README.txt" -Force
Copy-Item "$root\LICENSE" "$to\LICENSE.txt" -Force
if (-not (Test-Path "$to\roadside.ini")) { Copy-Item "$root\mod\companion\roadside.ini" $to }
Write-Host "Installed in $to"
