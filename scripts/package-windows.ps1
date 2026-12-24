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
# Stop the background service if it runs from this folder. It is started      #
# again at the end, whatever happens in between                               #
#-----------------------------------------------------------------------------#
$serviceName    = "TrapShackRGB"
$restartService = $false
$service        = Get-CimInstance Win32_Service -Filter "Name='$serviceName'" -ErrorAction SilentlyContinue
$serviceIsHere  = $service -and $service.PathName -and $service.PathName.Trim('"').StartsWith("$out\", [StringComparison]::OrdinalIgnoreCase)

if ($serviceIsHere -and $service.State -eq "Running") {
    Write-Host "Stopping the background service to update it..."
    & sc.exe stop $serviceName | Out-Null
    for ($i = 0; $i -lt 80 -and (Get-Service $serviceName).Status -ne "Stopped"; $i++) { Start-Sleep -Milliseconds 250 }
    $restartService = $true
}

try {

# Close the app if it runs from here, and move aside what stays locked
& (Join-Path $PSScriptRoot "unlock-build.ps1")

# Clear out the old copy, except the background service's own settings
if (Test-Path $out) {
    Get-ChildItem $out -Force | Where-Object { $_.Name -ne "service_config" } | ForEach-Object {
        Remove-Item -LiteralPath $_.FullName -Recurse -Force -ErrorAction SilentlyContinue
    }
}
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
    New-Item -ItemType Directory -Force -Path (Join-Path $out "fans") | Out-Null
    Copy-Item (Join-Path $fans "*") (Join-Path $out "fans") -Recurse -Force -Exclude *.old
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
Copy-Item (Join-Path $root "NOTICE.md") (Join-Path $out "NOTICE.txt")

}
finally {
    if ($restartService) {
        & sc.exe start $serviceName | Out-Null
        Write-Host "Background service restarted."
    }
}

Write-Host ""
Write-Host "Packaged: $out" -ForegroundColor Green

#-----------------------------------------------------------------------------#
# Tell the user when the service runs a different copy (it gets an update    #
# prompt in the app)                                                          #
#-----------------------------------------------------------------------------#
if ($service -and -not $serviceIsHere) {
    Write-Host "Note: the background service runs another copy: $($service.PathName)"
    Write-Host "      The app will offer to update it when it opens."
}
