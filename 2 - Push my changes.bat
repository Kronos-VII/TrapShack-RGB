@echo off
setlocal EnableExtensions EnableDelayedExpansion
title TrapShack RGB - Push my changes
cd /d "%~dp0"

set "REPO_URL=https://github.com/Kronos-VII/TrapShack-RGB.git"
set "MSGFILE=%TEMP%\trapshack-push-message.txt"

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

:: ---------------------------------------------------------------------------
:: Tidy up anything an earlier run left half-done, so it can't block this one
:: ---------------------------------------------------------------------------
if exist ".git\rebase-merge" git rebase --abort >nul 2>nul
if exist ".git\rebase-apply" git rebase --abort >nul 2>nul
if exist ".git\MERGE_HEAD"   git merge --abort  >nul 2>nul
if exist ".git\index.lock"   del /f /q ".git\index.lock" >nul 2>nul

:: This folder may live on a second drive: let Git trust it
set "HERE=%CD:\=/%"
git config --global --get-all safe.directory 2>nul | findstr /x /c:"%HERE%" >nul
if errorlevel 1 git config --global --add safe.directory "%HERE%"
git config --global core.longpaths true

:: The repository moved once: always use its current address
git remote set-url origin %REPO_URL% >nul 2>nul || git remote add origin %REPO_URL%

:: Always work on "main"
git symbolic-ref -q HEAD >nul 2>nul || git checkout -q -B main
git branch -M main >nul 2>nul

:: ---------------------------------------------------------------------------
:: What's on GitHub now
:: ---------------------------------------------------------------------------
echo Checking GitHub...
git fetch -q origin main
if errorlevel 1 (
    echo [X] Could not reach GitHub. Check your internet connection and try again.
    echo     If it says you're not signed in, run "1 - First time setup.bat" again.
    goto :fail
)

:: Gather this folder's files
git add -A
for /f "delims=" %%f in ('git ls-files "*.sh"') do git update-index --chmod=+x "%%f"

set "TREE="
set "REMOTE_TREE="
for /f "delims=" %%t in ('git write-tree') do set "TREE=%%t"
for /f "delims=" %%t in ('git show -s --format^=%%T origin/main') do set "REMOTE_TREE=%%t"
if not defined TREE (
    echo [X] Could not read the files in this folder.
    goto :fail
)

if "!TREE!"=="!REMOTE_TREE!" (
    echo.
    echo [OK] GitHub already has exactly these files. Nothing to send.
    git reset -q --soft origin/main
    goto :done
)

echo.
echo Changes compared with GitHub:
git diff --cached --stat origin/main
echo.
set "MSG="
set /p "MSG=Describe this update, or just press Enter: "
if not defined MSG set "MSG=Update TrapShack RGB"
> "%MSGFILE%" echo(!MSG!

:: Save the changes locally (skipped when they were saved by an earlier run)
git diff --cached --quiet
if errorlevel 1 (
    git commit -q -F "%MSGFILE%"
    if errorlevel 1 (
        echo [X] Could not save your changes to Git.
        echo     If Git asks who you are, run "1 - First time setup.bat" again.
        goto :fail
    )
)

:: ---------------------------------------------------------------------------
:: Combine with GitHub. Anything GitHub has that this folder doesn't (such
:: as a merged device update) is kept; where both changed the same file,
:: the files in this folder win, so unzipping a newer copy over the folder
:: never causes a clash.
:: ---------------------------------------------------------------------------
git merge -q --no-edit --allow-unrelated-histories -X ours origin/main >nul 2>nul
if errorlevel 1 (
    git merge --abort >nul 2>nul
    echo   Some files couldn't be combined automatically - sending this folder's
    echo   versions of everything.
    set "NEW="
    for /f "delims=" %%c in ('git commit-tree !TREE! -p origin/main -F "%MSGFILE%"') do set "NEW=%%c"
    if not defined NEW (
        echo [X] Could not prepare the upload.
        goto :fail
    )
    git reset -q --soft !NEW!
)

echo.
echo Uploading...
git push -q origin main
if errorlevel 1 (
    echo.
    echo [X] Upload failed.
    echo     - Check your internet connection and run this again.
    echo     - If it mentions signing in or permission, run "1 - First time setup.bat" again.
    goto :fail
)

del /f /q "%MSGFILE%" >nul 2>nul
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
