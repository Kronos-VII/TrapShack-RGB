#-----------------------------------------------------------------------------#
# TrapShack RGB - the tests that need Windows                                 #
#                                                                             #
#   Needs a Visual Studio developer prompt. The screen player test starts it  #
#   the way the background service does, so it runs as SYSTEM and needs an    #
#   administrator; GitHub Actions is one.                                     #
#-----------------------------------------------------------------------------#
param([Parameter(Mandatory)][string]$App)

$ErrorActionPreference = "Stop"

$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$out  = Join-Path ([IO.Path]::GetTempPath()) "trapshack-windows-tests"
New-Item -ItemType Directory -Force -Path $out | Out-Null

& "$PSScriptRoot\test_package.ps1"
& "$PSScriptRoot\test_newest.ps1"
& "$PSScriptRoot\test_scan.ps1"

function Invoke-Compiler([string]$name, [string[]]$arguments) {
    & cl /nologo /std:c++17 /EHsc /W4 /WX /O1 /MT "/Fo$out\" "/Fe$out\$name.exe" @arguments advapi32.lib
    if ($LASTEXITCODE -ne 0) { throw "$name did not compile" }
}

Invoke-Compiler "test_pipe" @("/I$root\tests\windows", "/I$root\service", "$root\tests\windows\test_pipe.cpp", "$root\service\TrapShackPipe.cpp")
& "$out\test_pipe.exe"
if ($LASTEXITCODE -ne 0) { throw "The pipe tests failed" }

Invoke-Compiler "test_armoury" @("/I$root\aio\windows", "/I$root\aio\service", "$root\tests\windows\test_armoury.cpp", "$root\aio\windows\ArmouryPrograms.cpp")
& "$out\test_armoury.exe"
if ($LASTEXITCODE -ne 0) { throw "The Armoury Crate tests failed" }

Invoke-Compiler "test_jpeg" @("/I$root\aio\windows", "/I$root\aio\include", "$root\tests\windows\test_jpeg.cpp", "$root\aio\windows\WindowsJpeg.cpp",
                              "$root\aio\src\frame.cpp", "windowscodecs.lib", "ole32.lib")
& "$out\test_jpeg.exe"
if ($LASTEXITCODE -ne 0) { throw "The JPEG tests failed" }

Invoke-Compiler "test_player" @("/I$root\aio\service", "/I$root\aio\include", "$root\tests\windows\test_player.cpp",
                                "$root\aio\service\TrapShackPlayerProcess.cpp", "$root\aio\src\frame.cpp")

# The player runs under an account with few rights: what it reads must be somewhere every account may read
$shared = Join-Path $env:ProgramData "TrapShackPlayerTest"
New-Item -ItemType Directory -Force -Path $shared | Out-Null
Copy-Item "$out\test_player.exe" $shared

Add-Type -AssemblyName System.Drawing
$bitmap = [System.Drawing.Bitmap]::new(64, 48)
$bitmap.Save("$shared\test.gif", [System.Drawing.Imaging.ImageFormat]::Gif)
$bitmap.Dispose()

@"
"$shared\test_player.exe" "$App" "$shared\test.gif" > "$shared\log.txt" 2>&1
echo %ERRORLEVEL% > "$shared\result.txt"
"@ | Set-Content -Encoding ASCII "$shared\run.cmd"

try {
    & schtasks /create /f /tn TrapShackPlayerTest /ru SYSTEM /sc once /st 00:00 /tr "cmd /c $shared\run.cmd" | Out-Null
    & schtasks /run /tn TrapShackPlayerTest | Out-Null

    for ($i = 0; $i -lt 90 -and -not (Test-Path "$shared\result.txt"); $i++) { Start-Sleep -Seconds 1 }

    Get-Content "$shared\log.txt"
    if ((Get-Content "$shared\result.txt" -ErrorAction SilentlyContinue | Select-Object -First 1) -notmatch "^0\s*$") {
        throw "The screen player test failed"
    }
}
finally {
    & schtasks /delete /f /tn TrapShackPlayerTest | Out-Null
    Remove-Item $shared -Recurse -Force -ErrorAction SilentlyContinue
}

# Before a device's firmware is updated the service has to be stopped for sure, and its program gone.
# A copy of the app, so the one that gets published stays as it is
$copy = Join-Path $env:ProgramData "TrapShackServiceTest"
Copy-Item (Split-Path $App) $copy -Recurse
$copied = Join-Path $copy (Split-Path $App -Leaf)

function Invoke-App($switch) {
    $run = Start-Process -FilePath $copied -ArgumentList $switch -PassThru
    if (-not $run.WaitForExit(120000)) { $run.Kill(); throw "$switch did not finish" }
    if ($run.ExitCode -ne 0) { throw "$switch failed: $($run.ExitCode)" }
}

try {
    Invoke-App "--service-install"
    Start-Service TrapShackRGB
    $service = Get-CimInstance Win32_Service -Filter "Name='TrapShackRGB'"
    if ($service.State -ne "Running") { throw "The service is not running: $($service.State)" }

    Invoke-App "--service-stop"
    if ((Get-Service TrapShackRGB).Status -ne "Stopped") { throw "The service is still there after --service-stop" }
    if (Get-Process -Id $service.ProcessId -ErrorAction SilentlyContinue) { throw "The service's program is still there after --service-stop" }
    Write-Host "PASS the service stops and its program is gone"

    Invoke-App "--service-stop"
    Write-Host "PASS stopping it twice is fine"
}
finally {
    Invoke-App "--service-uninstall"
}

Invoke-App "--service-stop"
Write-Host "PASS nothing to stop without the service"
Remove-Item $copy -Recurse -Force -ErrorAction SilentlyContinue
