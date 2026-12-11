#-----------------------------------------------------------------------------#
# Tests scripts/scan-build.ps1 with a pretend scanner                         #
#-----------------------------------------------------------------------------#
$ErrorActionPreference = "Stop"

$script = Join-Path (Split-Path -Parent (Split-Path -Parent $PSScriptRoot)) "scripts\scan-build.ps1"
$work   = Join-Path ([IO.Path]::GetTempPath()) "trapshack-scan-test"
$build  = Join-Path $work "build"
$empty  = Join-Path $work "empty"

New-Item -ItemType Directory -Force -Path "$build\TrapShack RGB\fans", $empty | Out-Null
foreach ($name in "TrapShack-RGB-Setup.exe", "TrapShack RGB\TrapShack RGB.exe", "TrapShack RGB\fans\TrapShackFans.exe") {
    Set-Content (Join-Path $build $name) "x"
}

Set-Content -Encoding ASCII "$work\clean.cmd"  "@echo off`r`necho found no threats.`r`nexit /b 0"
Set-Content -Encoding ASCII "$work\threat.cmd" "@echo off`r`necho Threat                  : Trojan:Win32/Example`r`nexit /b 2"
Set-Content -Encoding ASCII "$work\broken.cmd" "@echo off`r`necho CmdTool: Failed with hr = 0x80508023.`r`nexit /b 2"

function Test-Scan([string]$what, [string]$scanner, [string]$folder, [int]$wanted) {
    & powershell -NoProfile -ExecutionPolicy Bypass -File $script -Folder $folder -Scanner "$work\$scanner" | Out-Null
    if ($LASTEXITCODE -ne $wanted) { throw "FAIL $what (wanted $wanted, got $LASTEXITCODE)" }
    Write-Host "PASS $what"
}

Test-Scan "a clean build passes"                     "clean.cmd"  $build 0
Test-Scan "a build Defender would remove is stopped" "threat.cmd" $build 1
Test-Scan "a scan that fails is not called a virus"  "broken.cmd" $build 2
Test-Scan "a build that vanished is stopped"         "clean.cmd"  $empty 1
