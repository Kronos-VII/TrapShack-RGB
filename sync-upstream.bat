@echo off
setlocal
title TrapShack RGB - Sync devices from upstream
cd /d "%~dp0"

where git >nul 2>nul
if errorlevel 1 (
    echo Git is not installed. Get it from https://git-scm.com and run this again.
    pause
    exit /b 1
)

where python >nul 2>nul
if errorlevel 1 (
    echo Python is not installed. Get it from https://python.org and run this again.
    pause
    exit /b 1
)

echo Checking upstream OpenRGB for new device support...
echo.
python upstream\sync_upstream.py
echo.
choice /C YN /M "Apply these changes"
if errorlevel 2 exit /b 0

python upstream\sync_upstream.py --apply
echo.
echo Done. Read upstream\SYNC_REPORT.md, then run push.bat to build.
pause
