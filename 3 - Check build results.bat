@echo off
setlocal EnableExtensions EnableDelayedExpansion
title TrapShack RGB - Build results
cd /d "%~dp0"

set "REPO=Kronos-VII/TrapShack-RGB"

call :tools
if errorlevel 1 goto :fail

if /i "%~1"=="watch" goto :watch

:menu
cls
echo.
echo   TrapShack RGB - latest results on GitHub
echo   ----------------------------------------
echo.
gh run list -R %REPO% -L 8
echo.
echo   W  Watch the newest push until it finishes
echo   E  Save the error log of the last failed run, to send to Claude
echo   S  Download the app screenshots from the last test run
echo   O  Open the results page in your browser
echo   D  Download the latest installer
echo   Q  Quit
echo.
choice /C WESODQ /N /M "Choose: "
if errorlevel 6 exit /b 0
if errorlevel 5 (call "%~dp04 - Download latest installer.bat" & goto :menu)
if errorlevel 4 (start "" "https://github.com/%REPO%/actions" & goto :menu)
if errorlevel 3 goto :screens
if errorlevel 2 goto :errors
goto :watch

:: ---------------------------------------------------------------------------
:watch
for /f "delims=" %%s in ('git rev-parse HEAD 2^>nul') do set "SHA=%%s"
if not defined SHA (
    echo Nothing has been pushed from this folder yet.
    goto :back
)
echo.
echo Waiting for GitHub to start the runs...
set "IDS="
for /l %%n in (1,1,20) do (
    if not defined IDS (
        for /f "delims=" %%i in ('gh run list -R %REPO% -c !SHA! --json databaseId --jq ".[].databaseId" 2^>nul') do set "IDS=!IDS! %%i"
        if not defined IDS timeout /t 3 /nobreak >nul
    )
)
if not defined IDS (
    echo GitHub hasn't started anything for your latest push yet. Try again in a minute.
    goto :back
)

set "FAILED=0"
for %%i in (!IDS!) do (
    echo.
    gh run watch %%i -R %REPO% --exit-status --interval 10
    if errorlevel 1 set "FAILED=1"
)
echo.
if "!FAILED!"=="1" (
    echo [X] Something failed.
    goto :errors
) else (
    echo [OK] Everything passed.
)
goto :back

:: ---------------------------------------------------------------------------
:errors
set "RUN="
for /f "delims=" %%i in ('gh run list -R %REPO% -s failure -L 1 --json databaseId --jq ".[0].databaseId" 2^>nul') do set "RUN=%%i"
if not defined RUN (
    echo.
    echo [OK] No failed runs.
    goto :back
)
echo Saving the error log...
gh run view !RUN! -R %REPO% --log-failed > "%~dp0last-error-log.txt" 2>&1
echo.
echo Saved to last-error-log.txt in your project folder.
echo Attach that file in your chat with Claude and ask for a fix.
start "" notepad "%~dp0last-error-log.txt"
goto :back

:: ---------------------------------------------------------------------------
:screens
set "RUN="
for /f "delims=" %%i in ('gh run list -R %REPO% -w checks-linux.yml -L 1 --json databaseId --jq ".[0].databaseId" 2^>nul') do set "RUN=%%i"
if not defined RUN (
    echo No test runs yet.
    goto :back
)
if exist "%~dp0screenshots" rd /s /q "%~dp0screenshots"
gh run download !RUN! -R %REPO% -n smoke-screenshots -D "%~dp0screenshots"
if errorlevel 1 (
    echo That run has no screenshots - it may still be running, or the build failed before the app could start.
    goto :back
)
start "" "%~dp0screenshots"
goto :back

:back
echo.
pause
if /i "%~1"=="watch" exit /b 0
goto :menu

:tools
where git >nul 2>nul || if exist "%ProgramFiles%\Git\cmd\git.exe" set "PATH=%ProgramFiles%\Git\cmd;%PATH%"
where gh >nul 2>nul || if exist "%ProgramFiles%\GitHub CLI\gh.exe" set "PATH=%ProgramFiles%\GitHub CLI;%PATH%"
where gh >nul 2>nul || (echo The GitHub tool isn't installed. Run "1 - First time setup.bat" first.& exit /b 1)
exit /b 0

:fail
echo.
pause
exit /b 1
