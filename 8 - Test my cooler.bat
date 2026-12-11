@echo off
setlocal
title TrapShack RGB - Test my cooler
cd /d "%~dp0"

:: ---------------------------------------------------------------------------
:: Looks at your cooler and screen, changes nothing. Writes cooler-test.txt
:: and copies it, ready to paste to Claude.
:: ---------------------------------------------------------------------------
echo.
echo   Looking at your cooler and screen. This only looks, it changes nothing...
echo.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0scripts\test-cooler.ps1" -Out "%~dp0cooler-test.txt"
if errorlevel 1 (
    echo.
    echo   [X] The test could not finish. Send Claude a photo of this window.
    echo.
    pause
    exit /b 1
)
echo.
echo   [OK] Saved to cooler-test.txt in this folder, and copied.
echo        Paste it into your chat with Claude.
echo.
start "" notepad "%~dp0cooler-test.txt"
pause
