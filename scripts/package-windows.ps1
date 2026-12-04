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

#-----------------------------------------------------------------------------#
# Free the old copy: close the app, and stop the background service if it     #
# runs from this folder (it is started again on the new build at the end)     #
#-----------------------------------------------------------------------------#
$serviceName    = "TrapShackRGB"
$restartService = $false
$service        = Get-CimInstance Win32_Service -Filter "Name='$serviceName'" -ErrorAction SilentlyContinue

Get-Process -Name "TrapShack RGB" -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue

if ($service -and $service.PathName -and ($service.PathName -like "*$out*")) {
    if ($service.State -eq "Running") {
        Write-Host "Stopping the background service to update it..."
        & sc.exe stop $serviceName | Out-Null
        for ($i = 0; $i -lt 80; $i++) {
            Start-Sleep -Milliseconds 250
            if ((Get-Service $serviceName).Status -eq "Stopped") { break }
        }
        $restartService = $true
    }
}

Start-Sleep -Milliseconds 500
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
# TrapShack Fan Control engine                                                #
#-----------------------------------------------------------------------------#
$fans = Join-Path $release "fans"
if (Test-Path (Join-Path $fans "TrapShackFans.exe")) {
    Copy-Item $fans (Join-Path $out "fans") -Recurse
} else {
    Write-Warning "Fan Control was not built (release\fans missing)."
}

#-----------------------------------------------------------------------------#
# Qt libraries and plugins                                                    #
#-----------------------------------------------------------------------------#
& windeployqt --release --no-translations --no-system-d3d-compiler --no-compiler-runtime --no-opengl-sw --skip-plugin-types qmltooling --qmldir (Join-Path $PSScriptRoot "..\qt\TrapShackQml") (Join-Path $out "TrapShack RGB.exe")
if ($LASTEXITCODE -ne 0) { throw "windeployqt failed" }

# Also put Qt next to release\TrapShackRGB.exe so the raw build runs too
& windeployqt --release --no-translations --no-system-d3d-compiler --no-compiler-runtime --no-opengl-sw --skip-plugin-types qmltooling --qmldir (Join-Path $PSScriptRoot "..\qt\TrapShackQml") $built | Out-Null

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

if ($restartService) {
    & sc.exe start $serviceName | Out-Null
    Write-Host "Background service restarted on the new build."
}

Write-Host ""
Write-Host "Packaged: $out" -ForegroundColor Green

#-----------------------------------------------------------------------------#
# Tell the user when the service runs a different copy (it gets an update    #
# prompt in the app)                                                          #
#-----------------------------------------------------------------------------#
if ($service -and $service.PathName -and -not ($service.PathName -like "*$out*")) {
    Write-Host "Note: the background service runs another copy: $($service.PathName)"
    Write-Host "      The app will offer to update it when it opens."
}
