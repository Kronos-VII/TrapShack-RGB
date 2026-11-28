@echo off
setlocal EnableExtensions EnableDelayedExpansion
title TrapShack RGB - Download latest installer
cd /d "%~dp0"

set "REPO=Kronos-VII/TrapShack-RGB"

where gh >nul 2>nul || if exist "%ProgramFiles%\GitHub CLI\gh.exe" set "PATH=%ProgramFiles%\GitHub CLI;%PATH%"
where gh >nul 2>nul || (echo The GitHub tool isn't installed. Run "1 - First time setup.bat" first.& goto :end)

echo.
echo Finding the newest finished Windows build...
set "RUN="
for /f "delims=" %%i in ('gh run list -R %REPO% -w build-windows.yml -b main -s success -L 1 --json databaseId --jq ".[0].databaseId" 2^>nul') do set "RUN=%%i"
if not defined RUN (
    echo No finished Windows build yet. The first one takes 20 to 30 minutes
    echo after you push - check with "3 - Check build results.bat".
    goto :end
)

if exist "%~dp0downloads" rd /s /q "%~dp0downloads"
gh run download !RUN! -R %REPO% -n TrapShack-RGB-Setup -D "%~dp0downloads"
if not exist "%~dp0downloads\TrapShack-RGB-Setup.exe" (
    echo [X] The download didn't work. GitHub keeps builds for 90 days -
    echo     push a change to make a fresh one.
    goto :end
)

echo.
echo [OK] Saved to downloads\TrapShack-RGB-Setup.exe
echo.
choice /C YN /M "Install it now"
if errorlevel 2 (
    start "" "%~dp0downloads"
    goto :end
)
start "" "%~dp0downloads\TrapShack-RGB-Setup.exe"

:end
echo.
pause
