@echo off
setlocal EnableDelayedExpansion
title TrapShack RGB - Publish an update
cd /d "%~dp0"

:: ---------------------------------------------------------------------------
:: Builds a fresh version and puts it on GitHub as a release. Everyone with
:: TrapShack RGB (you, your friends) then gets "Update now" in the app.
::
:: Uses the GitHub CLI. The first time, it is installed for you and a browser
:: opens once so you can sign in to GitHub.
:: ---------------------------------------------------------------------------
echo.
echo   =============================================
echo     TrapShack RGB - publish an update
echo   =============================================
echo.

:: 1. GitHub CLI ---------------------------------------------------------------
where gh >nul 2>nul
if errorlevel 1 (
    echo [..] Installing the GitHub CLI once...
    winget install --id GitHub.cli -e --silent --accept-package-agreements --accept-source-agreements >nul 2>nul
    set "PATH=%PATH%;%ProgramFiles%\GitHub CLI"
    where gh >nul 2>nul
    if errorlevel 1 (
        echo [X] The GitHub CLI could not be installed. Get it from cli.github.com, then run this again.
        goto :end
    )
)

gh auth status >nul 2>nul
if errorlevel 1 (
    echo [..] Sign in to GitHub in the browser that opens - this is only needed once.
    gh auth login --hostname github.com --git-protocol https --web
    gh auth status >nul 2>nul
    if errorlevel 1 (
        echo [X] Not signed in to GitHub.
        goto :end
    )
)
echo [OK] Signed in to GitHub.

:: 2. What changed (optional) --------------------------------------------------
echo.
set "NOTES="
set /p "NOTES=  What's new in this update? (one line, or just press Enter): "
if not defined NOTES set "NOTES=Improvements and fixes."

:: 3. Build --------------------------------------------------------------------
echo.
echo [..] Building - this takes a while. The full log goes to build-log.txt.
call "6 - Build on this PC.bat" --quiet
if errorlevel 1 (
    echo [X] The build failed. Paste build-log.txt to Claude.
    start "" notepad "%~dp0build-log.txt"
    goto :end
)

if not exist "dist\TrapShack-RGB-Setup.exe" (
    echo [X] No installer was made, so there is nothing to publish. Check build-log.txt for [WARN] lines.
    goto :end
)

set /p VERSION=<build-version.txt
set "VERSION=!VERSION: =!"
echo [OK] Built version !VERSION!

:: 4. Publish ------------------------------------------------------------------
echo [..] Publishing v!VERSION! to GitHub...
set "ASSETS="dist\TrapShack-RGB-Setup.exe""
if exist "dist\TrapShack-RGB-Portable.zip" set "ASSETS=!ASSETS! "dist\TrapShack-RGB-Portable.zip""

gh release create "v!VERSION!" !ASSETS! --repo Kronos-VII/TrapShack-RGB --title "TrapShack RGB !VERSION!" --notes "!NOTES!" --latest
if errorlevel 1 (
    echo [X] Publishing failed - see the message above.
    goto :end
)

echo.
echo   =============================================
echo     Published TrapShack RGB !VERSION!
echo   =============================================
echo.
echo   Everyone's app will offer "Update now" within a few hours,
echo   or straight away from Settings - Check now.
echo   Friends without the app yet can download it here:
echo   https://github.com/Kronos-VII/TrapShack-RGB/releases/latest
echo.

:end
echo.
pause
