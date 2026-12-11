@echo off
setlocal EnableExtensions EnableDelayedExpansion
title TrapShack RGB - Publish an update
cd /d "%~dp0"

:: ---------------------------------------------------------------------------
:: Sends the build you just tested to everyone. It does NOT build again: it
:: publishes the exact installer "6 - Build on this PC.bat" made, so what you
:: tried is what your friends get.
::
:: Each build has its own version (date and time). The app compares that with
:: the newest release on GitHub, so after updating it is on the same version
:: and never asks again.
:: ---------------------------------------------------------------------------
set "REPO=Kronos-VII/TrapShack-RGB"
set "SETUP=dist\TrapShack-RGB-Setup.exe"
set "NOTESFILE=%TEMP%\trapshack-release-notes.txt"

echo.
echo   =============================================
echo     TrapShack RGB - publish an update
echo   =============================================
echo.

:: 1. Is there a finished build to send? --------------------------------------
if not exist "dist\release-ready.txt" (
    echo [X] There's no finished build to publish yet.
    echo     Run "6 - Build on this PC.bat", try the app, then run this again.
    goto :end
)
if not exist "%SETUP%" (
    echo [X] The installer from your last build is missing.
    echo     Run "6 - Build on this PC.bat" again, then run this.
    goto :end
)

set "VERSION="
set /p VERSION=<"dist\release-ready.txt"
set "VERSION=!VERSION: =!"
if not defined VERSION (
    echo [X] Couldn't read the build's version. Run "6 - Build on this PC.bat" again.
    goto :end
)

:: The installer must really be that build, or people would be offered the
:: update over and over
set "SETUPVER="
for /f "delims=" %%v in ('powershell -NoProfile -Command "(Get-Item '%SETUP%').VersionInfo.ProductVersion"') do set "SETUPVER=%%v"
set "SETUPVER=!SETUPVER: =!"
if /i not "!SETUPVER!"=="!VERSION!" (
    echo [X] The installer in dist doesn't match your last build ^(!SETUPVER! vs !VERSION!^).
    echo     Run "6 - Build on this PC.bat" again, then run this.
    goto :end
)
echo [OK] Ready to publish version !VERSION!

:: Windows must not remove it from people's PCs the moment they install it
echo [..] Asking Microsoft Defender about it...
powershell -NoProfile -ExecutionPolicy Bypass -File "scripts\scan-build.ps1" -Folder dist
if !errorlevel! equ 1 (
    echo.
    echo [X] Not published: Windows would remove this build from people's PCs.
    echo     Report it to Microsoft as a mistake, then run this again:
    echo     https://www.microsoft.com/wdsi/filesubmission
    goto :end
)

:: 2. GitHub CLI and sign-in ---------------------------------------------------
where gh >nul 2>nul || if exist "%ProgramFiles%\GitHub CLI\gh.exe" set "PATH=%ProgramFiles%\GitHub CLI;%PATH%"
where gh >nul 2>nul
if errorlevel 1 (
    echo [..] Installing the GitHub CLI once...
    winget install --id GitHub.cli -e --silent --accept-package-agreements --accept-source-agreements >nul 2>nul
    set "PATH=%ProgramFiles%\GitHub CLI;%PATH%"
    where gh >nul 2>nul
    if errorlevel 1 (
        echo [X] The GitHub CLI couldn't be installed. Get it from cli.github.com, then run this again.
        goto :end
    )
)
gh auth status -h github.com >nul 2>nul
if errorlevel 1 (
    echo [..] Sign in to GitHub in the browser that opens - only needed once.
    gh auth login -h github.com -p https -w
    gh auth status -h github.com >nul 2>nul
    if errorlevel 1 (
        echo [X] Not signed in to GitHub.
        goto :end
    )
)
echo [OK] Signed in to GitHub

:: 3. Already published, or older than what's out there? ----------------------
gh release view "v!VERSION!" --repo %REPO% >nul 2>nul
if not errorlevel 1 (
    echo.
    echo [OK] Version !VERSION! is already published. Nothing to do.
    echo     To send out changes, run "6 - Build on this PC.bat" first.
    goto :end
)

set "LATEST="
for /f "delims=" %%t in ('gh release view --repo %REPO% --json tagName --jq .tagName 2^>nul') do set "LATEST=%%t"
if defined LATEST (
    set "NEWER="
    for /f "delims=" %%r in ('powershell -NoProfile -Command "$a=[version]('!VERSION!');$b=[version]('!LATEST!'.TrimStart('v','V'));if($a -gt $b){'yes'}" 2^>nul ^|^| echo yes') do set "NEWER=%%r"
    if not defined NEWER (
        echo [X] This build ^(!VERSION!^) isn't newer than the one already out ^(!LATEST!^).
        echo     Run "6 - Build on this PC.bat" to make a fresh build, then run this.
        goto :end
    )
    echo [OK] Replaces !LATEST!
)

:: 4. What's new ---------------------------------------------------------------
echo.
set "NOTES="
set /p "NOTES=  What's new in this update? (one line, or just press Enter): "
if not defined NOTES set "NOTES=Improvements and fixes."
> "%NOTESFILE%" echo(!NOTES!

:: 5. Publish ------------------------------------------------------------------
echo.
echo [..] Uploading version !VERSION!...
set "ASSETS="%SETUP%""
if exist "dist\TrapShack-RGB-Portable.zip" set "ASSETS=!ASSETS! "dist\TrapShack-RGB-Portable.zip""

gh release create "v!VERSION!" !ASSETS! --repo %REPO% --title "TrapShack RGB !VERSION!" --notes-file "%NOTESFILE%" --latest
if errorlevel 1 (
    echo [X] Publishing failed - see the message above.
    gh release delete "v!VERSION!" --repo %REPO% --yes --cleanup-tag >nul 2>nul
    goto :end
)

:: Make sure GitHub sees it as the newest release with the installer on it
set "CHECK="
for /f "delims=" %%t in ('gh release view --repo %REPO% --json tagName --jq .tagName 2^>nul') do set "CHECK=%%t"
set "HASSETUP="
for /f "delims=" %%a in ('gh release view "v!VERSION!" --repo %REPO% --json assets --jq ".assets[].name" 2^>nul ^| findstr /i /c:"-Setup.exe"') do set "HASSETUP=1"
if /i not "!CHECK!"=="v!VERSION!" (
    echo [WARN] GitHub doesn't list this as the latest release yet. Check:
    echo     https://github.com/%REPO%/releases
)
if not defined HASSETUP (
    echo [WARN] The installer didn't show up on the release. Check:
    echo     https://github.com/%REPO%/releases
)
del /f /q "%NOTESFILE%" >nul 2>nul

echo.
echo   =============================================
echo     Published TrapShack RGB !VERSION!
echo   =============================================
echo.
echo   Everyone gets the update popup the next time they open the app,
echo   or within a few hours if it's already open.
echo   Friends without the app can download it here:
echo   https://github.com/%REPO%/releases/latest
echo.

:end
echo.
pause
