# Builds release\<version>\QVLauncher-Setup.exe and its SHA256SUMS.txt.
#
#   powershell -ExecutionPolicy Bypass -File scripts\build-installer.ps1 [-NoBuild]
#
# Steps: a Release build (scripts\build-windows.bat), a fresh install tree in an empty staging folder (never dist\,
# which may hold a used portable copy with personal data), the payload (a compressed Qt resource bundle of that tree),
# QVLauncher Setup with the Qt runtime it needs, and the NSIS self-extractor that ties them into one executable.
param(
    [string]$Build = $(if ($env:QV_BUILD) { $env:QV_BUILD } else { "$env:USERPROFILE\qvbuild\build" }),
    [string]$Qt = $(if ($env:Qt6_DIR) { $env:Qt6_DIR } else { "$env:USERPROFILE\qvbuild\Qt\6.11.2\msvc2022_64" }),
    [string]$Nsis = $(if ($env:QV_NSIS) { $env:QV_NSIS } else { "$env:USERPROFILE\qvbuild\nsis-dl\nsis-3.11" }),
    [string]$VS = $(if ($env:QV_VS) { $env:QV_VS } else { "C:\Program Files\Microsoft Visual Studio\18\Community" }),
    [switch]$NoBuild
)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$cmake = "$VS\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
function Check($what) { if ($LASTEXITCODE -ne 0) { throw "$what failed (exit code $LASTEXITCODE)" } }

# version, from the one place it is defined
$cmakeLists = Get-Content "$root\CMakeLists.txt" -Raw
$version = ('MAJOR', 'MINOR', 'PATCH' | ForEach-Object { [regex]::Match($cmakeLists, "set\(Launcher_VERSION_$_ (\d+)\)").Groups[1].Value }) -join '.'
Write-Host "QVLauncher $version"

if (-not $NoBuild) {
    $env:QV_BUILD = $Build; $env:Qt6_DIR = $Qt; $env:QV_VS = $VS
    cmd /c "`"$root\scripts\build-windows.bat`" nobundle"; Check 'Release build'
}

$stage = "$Build\installer-stage"
$out = "$root\release\$version"
foreach ($dir in $stage, $out) { if (Test-Path $dir) { Remove-Item -Recurse -Force $dir } }
New-Item -ItemType Directory -Force "$stage\app", "$stage\setup\platforms", $out | Out-Null

# the application, installed fresh (the default component only: no portable.txt)
& $cmake --install $Build --config Release --prefix "$stage\app" | Out-Null; Check 'cmake --install'
if (Test-Path "$stage\app\portable.txt") { throw 'the staged application is portable; the installer must not ship portable.txt' }
if (-not (Test-Path "$stage\app\qvlauncher.exe")) { throw 'the staged application has no qvlauncher.exe' }

# QVLauncher Setup and its runtime (the same list qvsetup.cpp copies for the uninstaller)
Copy-Item "$Build\qvsetup.exe" "$stage\setup\"  # executables land in the build root
foreach ($file in 'Qt6Core.dll', 'Qt6Gui.dll', 'Qt6Widgets.dll', 'platforms\qwindows.dll', 'vcruntime140.dll', 'vcruntime140_1.dll',
                  'msvcp140.dll', 'msvcp140_1.dll', 'msvcp140_2.dll', 'concrt140.dll') {
    if (Test-Path "$stage\app\$file") { Copy-Item "$stage\app\$file" "$stage\setup\$file" }
}

# the payload: every installed file, as a compressed resource bundle mounted by Setup at :/payload
$appRoot = (Resolve-Path "$stage\app").Path
$entries = Get-ChildItem -Recurse -File $appRoot | ForEach-Object {
    $relative = $_.FullName.Substring($appRoot.Length + 1).Replace('\', '/')
    "    <file alias=`"$([Security.SecurityElement]::Escape($relative))`">$([Security.SecurityElement]::Escape($_.FullName))</file>"
}
Set-Content "$stage\payload.qrc" -Encoding UTF8 -Value (@('<!DOCTYPE RCC><RCC version="1.0">', '<qresource prefix="/">') + $entries + @('</qresource>', '</RCC>'))
& "$Qt\bin\rcc.exe" --binary --compress 9 --threshold 5 -o "$stage\payload.rcc" "$stage\payload.qrc"; Check 'rcc'
Write-Host "payload: $($entries.Count) files"

# the self-extractor
$setupExe = "$out\QVLauncher-Setup.exe"
& "$Nsis\makensis.exe" /V2 /INPUTCHARSET UTF8 "/DSTAGE=$stage" "/DOUTFILE=$setupExe" "$Build\program_info\win_install.nsi"; Check 'makensis'

$hash = (Get-FileHash $setupExe -Algorithm SHA256).Hash.ToLower()
Set-Content "$out\SHA256SUMS.txt" -Encoding ASCII -Value "$hash *QVLauncher-Setup.exe"
Write-Host ("{0}  ({1:N1} MB)`nsha256 {2}" -f $setupExe, ((Get-Item $setupExe).Length / 1MB), $hash)
