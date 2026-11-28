@echo off
setlocal
title TrapShack RGB - Sync devices from upstream
cd /d "%~dp0"

where git >nul 2>nul || if exist "%ProgramFiles%\Git\cmd\git.exe" set "PATH=%ProgramFiles%\Git\cmd;%PATH%"
where git >nul 2>nul
if errorlevel 1 (
    echo Git is not installed. Get it from https://git-scm.com and run this again.
    pause
    exit /b 1
)

python --version >nul 2>nul
if errorlevel 1 (
    echo Python is needed for this. Installing it - say Yes if Windows asks...
    winget install --id Python.Python.3.12 -e --source winget --accept-package-agreements --accept-source-agreements --silent >nul
    echo Close this window and run it again so Windows picks up Python.
    pause
    exit /b 1
)

echo GitHub already does this for you once a month and opens a pull request.
echo Use this only if you want new device support right now.
echo.
echo Checking upstream OpenRGB for new device support...
echo.
python upstream\sync_upstream.py
echo.
choice /C YN /M "Apply these changes"
if errorlevel 2 exit /b 0

python upstream\sync_upstream.py --apply
echo.
echo Done. Read upstream\SYNC_REPORT.md, then run "2 - Push my changes.bat" to build it.
pause
