#-----------------------------------------------------------------------------#
# TrapShack RGB - packaging over a copy that is running and has settings      #
#                                                                             #
#   A pretend project folder, with Windows' own ping standing in for a fan    #
#   engine that is still running.                                             #
#-----------------------------------------------------------------------------#
$ErrorActionPreference = "Stop"

$root    = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$project = Join-Path ([IO.Path]::GetTempPath()) "TrapShack package test"
$dist    = Join-Path $project "dist\TrapShack RGB"
$engine  = Join-Path $dist "fans\TrapShackFans.exe"
$failed  = 0

function Assert-That([bool]$ok, [string]$what) {
    Write-Host $(if ($ok) { "PASS $what" } else { $script:failed++; "FAIL $what" })
}

Remove-Item -LiteralPath $project -Recurse -Force -ErrorAction SilentlyContinue
foreach ($folder in "scripts", "release\fans", "dist\TrapShack RGB\fans", "dist\TrapShack RGB\service_config", "qt\TrapShackQml", "tools") {
    [IO.Directory]::CreateDirectory((Join-Path $project $folder)) | Out-Null
}
foreach ($script in "package-windows.ps1", "unlock-build.ps1") {
    [IO.File]::Copy("$root\scripts\$script", "$project\scripts\$script")
}
[IO.File]::WriteAllText("$project\release\TrapShackRGB.exe", "new app")
[IO.File]::WriteAllText("$project\release\hidapi.dll", "new library")
[IO.File]::WriteAllText("$project\release\fans\TrapShackFans.exe", "new engine")
[IO.File]::WriteAllText("$project\LICENSE", "licence")
[IO.File]::WriteAllText("$project\NOTICE.md", "credits")
[IO.File]::WriteAllText("$project\tools\windeployqt.cmd", "@exit /b 0")
[IO.File]::WriteAllText("$dist\removed.dll", "gone from the new build")
[IO.File]::WriteAllText("$dist\service_config\fans.json", "my curves")
[IO.File]::Copy("$env:WINDIR\System32\PING.EXE", $engine)

$path    = $env:PATH
$running = Start-Process -FilePath $engine -ArgumentList "-n 120 127.0.0.1" -PassThru -WindowStyle Hidden

try {
    $env:PATH = "$project\tools;$path"
    $result   = "packaged"
    try { & "$project\scripts\package-windows.ps1" | Out-Null } catch { $result = $_.ToString() }

    Assert-That ($result -eq "packaged") "packages while the old fan engine runs ($result)"
    Assert-That (-not $running.HasExited) "the running fan engine is left alone"
    Assert-That ([IO.File]::ReadAllText($engine) -eq "new engine") "the new fan engine is in place"
    Assert-That (-not [IO.Directory]::Exists("$dist\fans\fans")) "and only there"
    Assert-That ([IO.File]::Exists("$dist\TrapShack RGB.exe") -and [IO.File]::Exists("$dist\hidapi.dll")) "so is the new app"
    Assert-That ([IO.File]::Exists("$dist\LICENSE.txt") -and [IO.File]::Exists("$dist\NOTICE.txt")) "with its licence and credits"
    Assert-That (-not [IO.File]::Exists("$dist\removed.dll")) "what the new build no longer has is gone"
    Assert-That ([IO.File]::Exists("$dist\service_config\fans.json") -and [IO.File]::ReadAllText("$dist\service_config\fans.json") -eq "my curves") "the background service's settings are kept"
}
finally {
    $env:PATH = $path
    Stop-Process -Id $running.Id -Force -ErrorAction SilentlyContinue
    $running.WaitForExit(5000) | Out-Null
    Remove-Item -LiteralPath $project -Recurse -Force -ErrorAction SilentlyContinue
}

if ($failed) { throw "The packaging tests failed" }
