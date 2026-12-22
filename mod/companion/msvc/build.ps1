# Run by build.bat. Compiles everything build.sh does, into build\msvc\, then
# installs the mod in Documents\Roadside Camera Mod. Only the mod's own files
# are replaced there: settings, logs and race lines stay. If the mod is open,
# its exe is moved aside; close and reopen the mod to get the new one.
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path "$PSScriptRoot\..\..\..").Path
$out = "$root\build\msvc"
$obj = "$out\obj"
if (Test-Path $obj) { Remove-Item -Recurse -Force $obj }
New-Item -ItemType Directory -Force $obj | Out-Null
Set-Location "$root\mod\companion"

# Tells in the log which build is running (src/version.h).
$version = git describe --tags --always --dirty
if (-not $version) { $version = 'unknown version' }
[IO.File]::WriteAllText("$obj\build_version.h", "#define MOD_VERSION `"$version`"`r`n")

$src = Get-ChildItem src\*.cpp, tests\*.cpp | ForEach-Object FullName
cl /nologo /c /MP8 /O2 /MT /std:c++17 /EHsc /utf-8 /W3 "/I$PSScriptRoot" "/I$obj" /FIcompat.h "/Fo$obj\" $src
if ($LASTEXITCODE) { throw 'compiling failed' }
# The icon.
rc /nologo /I src "/fo$obj\roadside_res.res" src\roadside.rc
if ($LASTEXITCODE) { throw 'compiling the icon failed' }

# What goes into each program: the CORE=... and link lines of build.sh.
$vars = @{}
$linked = 0
foreach ($line in (Get-Content build.sh -Raw) -replace '\\\r?\n', ' ' -split '\r?\n') {
    $line = [regex]::Replace($line, '\$([A-Z]+)', { param($m) $vars[$m.Groups[1].Value] })
    if ($line -match '^([A-Z]+)="([^"$]*)"$') { $vars[$Matches[1]] = $Matches[2]; continue }
    if ($line -notmatch '^link (\S+) ("[^"]*"|\S+) (.+)$') { continue }
    $exe = $Matches[1]
    $flags = $Matches[2].Trim('"') -split ' '
    $objs = $Matches[3].Trim() -split '\s+' | ForEach-Object { if ($_ -like '*_res') { "$obj\$_.res" } else { "$obj\$_.obj" } }
    $sub = if ($flags -contains '-mwindows') { 'WINDOWS' } else { 'CONSOLE' }
    $libs = @($flags | Where-Object { $_ -like '-l*' } | ForEach-Object { $_.Substring(2) + '.lib' })
    $libs += 'user32.lib', 'gdi32.lib', 'shell32.lib', 'advapi32.lib', 'ole32.lib', 'comdlg32.lib'
    link.exe /nologo "/SUBSYSTEM:$sub" /STACK:2097152 /MANIFEST:EMBED "/OUT:$out\$exe" $objs $libs
    if ($LASTEXITCODE) { throw "linking $exe failed" }
    $linked++
}
if (-not $linked) { throw 'no link lines found in build.sh' }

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
Copy-Item "$out\roadside.exe" $exe
Copy-Item "$root\mod\data\GameCameras.xml" $to -Force
Copy-Item "$root\mod\README_PLAYER.txt" "$to\README.txt" -Force
Copy-Item "$root\LICENSE" "$to\LICENSE.txt" -Force
if (-not (Test-Path "$to\roadside.ini")) { Copy-Item roadside.ini $to }
Write-Host "Installed $version in $to"
