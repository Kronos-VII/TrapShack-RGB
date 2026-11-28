@echo off
setlocal EnableDelayedExpansion
title TrapShack RGB - Push to GitHub
cd /d "%~dp0"

where git >nul 2>nul
if errorlevel 1 (
    echo Git is not installed. Get it from https://git-scm.com and run this again.
    pause
    exit /b 1
)

if not exist ".git" (
    git init -b main
    echo.
    set /p REPO=Paste your GitHub repository URL, for example https://github.com/Kronos-VII/TrapShack-RGB.git :
    git remote add origin "!REPO!"
)

git add -A

echo.
set "MSG="
set /p MSG=Describe this update, or just press Enter:
if "!MSG!"=="" set "MSG=Update TrapShack RGB"

git commit -m "!MSG!"
git push -u origin main

echo.
echo Pushed. Open the repository's "Actions" tab on GitHub to watch the build,
echo then download TrapShack-RGB-Setup from the finished run's Artifacts.
echo.
pause
