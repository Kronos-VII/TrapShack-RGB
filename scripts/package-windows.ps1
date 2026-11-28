#-----------------------------------------------------------------------------#
# package-windows.ps1                                                         #
#                                                                             #
#   Turns the compiled release\TrapShackRGB.exe into a ready-to-run folder:   #
#       dist\TrapShack RGB\TrapShack RGB.exe  (+ Qt, drivers, runtime)        #
#                                                                             #
#   Run from the project folder after building (6 - Build on this PC.bat does this).        #
#-----------------------------------------------------------------------------#
$ErrorActionPreference = "Stop"

$root    = Split-Path -Parent $PSScriptRoot
$release = Join-Path $root "release"
$dist    = Join-Path $root "dist"
$out     = Join-Path $dist "TrapShack RGB"
$built   = Join-Path $release "TrapShackRGB.exe"

if (-not (Test-Path $built)) {
    throw "release\TrapShackRGB.exe was not found - build the project first."
}

if (Test-Path $out) { Remove-Item $out -Recurse -Force }
New-Item -ItemType Directory -Force -Path $out | Out-Null

#-----------------------------------------------------------------------------#
# App + engine libraries + PawnIO modules (copied next to the exe by qmake)   #
#-----------------------------------------------------------------------------#
Copy-Item $built (Join-Path $out "TrapShack RGB.exe")

Get-ChildItem $release -File | Where-Object { $_.Extension -in ".dll", ".bin" } | ForEach-Object {
    Copy-Item $_.FullName $out
}

#-----------------------------------------------------------------------------#
# Qt libraries and plugins                                                    #
#-----------------------------------------------------------------------------#
& windeployqt --release --no-translations --no-system-d3d-compiler --no-compiler-runtime --no-opengl-sw --no-network (Join-Path $out "TrapShack RGB.exe")
if ($LASTEXITCODE -ne 0) { throw "windeployqt failed" }

# Also put Qt next to release\TrapShackRGB.exe so the raw build runs too
& windeployqt --release --no-translations --no-system-d3d-compiler --no-compiler-runtime --no-opengl-sw --no-network $built | Out-Null

#-----------------------------------------------------------------------------#
# Visual C++ runtime next to the app, so nothing else has to be installed     #
#-----------------------------------------------------------------------------#
$crt = $null

if ($env:VCToolsRedistDir) {
    $crt = Get-ChildItem (Join-Path $env:VCToolsRedistDir "x64") -Directory -Filter "Microsoft.VC*.CRT" -ErrorAction SilentlyContinue | Select-Object -First 1
}

if ($crt) {
    Copy-Item (Join-Path $crt.FullName "*.dll") $out
} else {
    Write-Warning "Visual C++ runtime folder not found (run from a Visual Studio developer prompt to bundle it)."
}

#-----------------------------------------------------------------------------#
# Licence (GPL requires it to travel with the program)                        #
#-----------------------------------------------------------------------------#
Copy-Item (Join-Path $root "LICENSE") (Join-Path $out "LICENSE.txt")

Write-Host ""
Write-Host "Packaged: $out" -ForegroundColor Green
