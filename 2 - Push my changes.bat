@echo off
setlocal EnableExtensions EnableDelayedExpansion
title TrapShack RGB - Push my changes
cd /d "%~dp0"

call :tools
if errorlevel 1 goto :fail

if not exist ".git" (
    echo This folder isn't connected to GitHub yet.
    echo Run "1 - First time setup.bat" first.
    goto :fail
)

echo.
echo   TrapShack RGB - send changes to GitHub
echo   --------------------------------------
echo.

git add -A
for /f "delims=" %%f in ('git ls-files "*.sh"') do git update-index --chmod=+x "%%f"

git diff --cached --quiet
if not errorlevel 1 (
    echo No changes since your last push.
    echo.
    git status -sb | findstr /c:"ahead" >nul
    if errorlevel 1 goto :done
    echo You have earlier changes that weren't uploaded - sending them now.
    goto :sync
)

echo Changed files:
git diff --cached --stat
echo.
set "MSG="
set /p MSG=Describe this update, or just press Enter:
if not defined MSG set "MSG=Update TrapShack RGB"
set "MSG=!MSG:"='!"

git commit -q -m "!MSG!"
if errorlevel 1 (
    echo [X] Could not save your changes to Git.
    goto :fail
)

:sync
:: Bring in anything GitHub added first (such as a merged device update).
:: Where both changed the same lines, the files in this folder win, so
:: unzipping a newer copy over the folder never causes a clash.
git pull -q --rebase --autostash -X theirs origin main
if errorlevel 1 (
    git rebase --abort >nul 2>nul
    echo [X] Your changes clash with changes already on GitHub.
    echo     Your files are untouched. Send me the message above and I'll sort it.
    goto :fail
)

git push -q origin main
if errorlevel 1 (
    echo [X] Upload failed. Check your internet connection and try again.
    goto :fail
)

echo.
echo [OK] Sent. GitHub is building and testing it now.
echo.
choice /C YN /M "Watch the results now"
if errorlevel 2 goto :done
call "%~dp03 - Check build results.bat" watch
exit /b 0

:tools
where git >nul 2>nul || if exist "%ProgramFiles%\Git\cmd\git.exe" set "PATH=%ProgramFiles%\Git\cmd;%PATH%"
where git >nul 2>nul || (echo Git isn't installed. Run "1 - First time setup.bat" first.& exit /b 1)
exit /b 0

:fail
echo.
pause
exit /b 1

:done
echo.
pause
exit /b 0
