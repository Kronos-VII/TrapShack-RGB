@echo off
setlocal EnableExtensions EnableDelayedExpansion
title TrapShack RGB - First time setup
cd /d "%~dp0"

set "REPO=Kronos-VII/TrapShack-RGB"
set "REPO_URL=https://github.com/Kronos-VII/TrapShack-RGB.git"

echo.
echo   =====================================================
echo     TrapShack RGB - first time setup
echo   =====================================================
echo.
echo   This puts the project on GitHub at:
echo     %REPO_URL%
echo.
echo   It installs Git and the GitHub tool if you don't have
echo   them, signs you in once, and uploads everything.
echo   You only ever need to run this once.
echo.
pause

if not exist "TrapShackRGB.pro" (
    echo [X] Run this from inside the TrapShack RGB project folder.
    goto :fail
)

:: ---------------------------------------------------------------------------
:: 1. Tools
:: ---------------------------------------------------------------------------
echo.
echo [1/6] Checking tools...
call :ensure git Git.Git "%ProgramFiles%\Git\cmd" "https://git-scm.com/download/win"
if errorlevel 1 goto :fail
call :ensure gh GitHub.cli "%ProgramFiles%\GitHub CLI" "https://cli.github.com"
if errorlevel 1 goto :fail

:: Allow this folder on a second drive, and the project's long file paths
set "HERE=%CD:\=/%"
git config --global --get-all safe.directory 2>nul | findstr /x /c:"%HERE%" >nul
if errorlevel 1 git config --global --add safe.directory "%HERE%"
git config --global core.longpaths true

:: ---------------------------------------------------------------------------
:: 2. Sign in to GitHub (browser, once)
:: ---------------------------------------------------------------------------
echo.
echo [2/6] Signing in to GitHub...
gh auth status -h github.com >nul 2>nul
if errorlevel 1 goto :login
gh auth status -h github.com 2>&1 | findstr /c:"workflow" >nul
if errorlevel 1 goto :addscope
goto :signedin

:login
echo.
echo   A one-time code will show below. Press Enter, your browser opens,
echo   paste the code and click Authorize.
echo.
gh auth login -h github.com -p https -w -s workflow
if errorlevel 1 (
    echo [X] GitHub sign-in did not finish.
    goto :fail
)
goto :signedin

:addscope
echo   GitHub needs one more permission so it can upload the build scripts.
gh auth refresh -h github.com -s workflow
if errorlevel 1 (
    echo [X] GitHub sign-in did not finish.
    goto :fail
)

:signedin
gh auth setup-git >nul 2>nul
echo [OK] Signed in to GitHub

:: Name on your commits: your GitHub name and private no-reply address
git config --global user.name >nul 2>nul
if errorlevel 1 (
    for /f "delims=" %%a in ('gh api user --jq .login') do set "GH_LOGIN=%%a"
    git config --global user.name "!GH_LOGIN!"
)
git config --global user.email >nul 2>nul
if errorlevel 1 (
    for /f "delims=" %%a in ('gh api user --jq .login') do set "GH_LOGIN=%%a"
    for /f "delims=" %%a in ('gh api user --jq .id') do set "GH_ID=%%a"
    git config --global user.email "!GH_ID!+!GH_LOGIN!@users.noreply.github.com"
)

:: ---------------------------------------------------------------------------
:: 3. Make sure the repository exists
:: ---------------------------------------------------------------------------
echo.
echo [3/6] Finding your repository...
set "VIS="
for /f "delims=" %%v in ('gh repo view %REPO% --json visibility --jq .visibility 2^>nul') do set "VIS=%%v"
if not defined VIS (
    echo [X] Could not find %REPO% on GitHub.
    echo     Check the repository exists and that you signed in as its owner.
    goto :fail
)
echo [OK] Found %REPO% - !VIS!

:: ---------------------------------------------------------------------------
:: 4. Set up this folder
:: ---------------------------------------------------------------------------
echo.
echo [4/6] Preparing your files...
if not exist ".git" (
    git init -q -b main
    if errorlevel 1 (
        echo [X] Could not set up Git in this folder.
        goto :fail
    )
)
git remote get-url origin >nul 2>nul
if errorlevel 1 (
    git remote add origin %REPO_URL%
) else (
    git remote set-url origin %REPO_URL%
)

git add -A
:: Keep Linux scripts runnable after uploading from Windows
for /f "delims=" %%f in ('git ls-files "*.sh"') do git update-index --chmod=+x "%%f"

git diff --cached --quiet
if errorlevel 1 (
    git commit -q -m "TrapShack RGB"
    if errorlevel 1 (
        echo [X] Could not save your files to Git.
        goto :fail
    )
)
echo [OK] Files ready

:: ---------------------------------------------------------------------------
:: 5. Upload
:: ---------------------------------------------------------------------------
echo.
echo [5/6] Uploading to GitHub - the first upload can take a few minutes...
git ls-remote --exit-code --heads origin main >nul 2>nul
if not errorlevel 1 (
    echo   GitHub already has some starter files - keeping them alongside yours.
    git fetch -q origin main
    git merge -q origin/main --allow-unrelated-histories -X ours -m "Merge GitHub starter files"
    if errorlevel 1 (
        git merge --abort >nul 2>nul
        echo [X] Could not combine with the files already on GitHub.
        goto :fail
    )
)

git push -u origin main
if errorlevel 1 (
    echo [X] Upload failed. Check your internet connection and run this again.
    goto :fail
)
echo [OK] Uploaded

:: ---------------------------------------------------------------------------
:: 6. GitHub settings
:: ---------------------------------------------------------------------------
echo.
echo [6/6] Turning on the monthly device update...
:: Lets the monthly "new device support" job open a pull request for you
gh api -X PUT repos/%REPO%/actions/permissions/workflow -f default_workflow_permissions=read -F can_approve_pull_request_reviews=true >nul 2>nul
if errorlevel 1 (
    echo [!] Could not change this setting automatically. On GitHub open
    echo     Settings - Actions - General and tick
    echo     "Allow GitHub Actions to create and approve pull requests".
) else (
    echo [OK] Done
)

echo.
echo   =====================================================
echo     All set. GitHub is now building and testing the app.
echo   =====================================================
echo.
echo   The first build takes about 20 to 30 minutes.
echo.
echo   From now on:
echo     2 - Push my changes.bat        send changes to GitHub
echo     3 - Check build results.bat    see if everything passed
echo     4 - Download latest installer.bat
echo.
if /i "!VIS!"=="PRIVATE" (
    echo   Note: your repo is private, so the CodeQL security scan is skipped.
    echo   GitHub only offers it free on public repos. Everything else runs.
    echo.
)
choice /C YN /M "Watch the build now"
if errorlevel 2 goto :done
call "%~dp03 - Check build results.bat" watch
goto :done

:: ---------------------------------------------------------------------------
:: :ensure <command> <winget id> <install folder> <download page>
:: ---------------------------------------------------------------------------
:ensure
where %1 >nul 2>nul
if not errorlevel 1 goto :ensure_ok
if exist "%~3\%1.exe" goto :ensure_path
where winget >nul 2>nul
if errorlevel 1 (
    echo [X] %1 is not installed. Download it from %~4 and run this again.
    exit /b 1
)
echo   Installing %1 - say Yes if Windows asks...
winget install --id %2 -e --source winget --accept-package-agreements --accept-source-agreements --silent >nul
if exist "%~3\%1.exe" goto :ensure_path
echo [X] Could not install %1. Download it from %~4 and run this again.
exit /b 1
:ensure_path
set "PATH=%~3;%PATH%"
:ensure_ok
echo [OK] %1
exit /b 0

:fail
echo.
echo Setup stopped. Fix the problem above and run this again -
echo it picks up where it left off.
echo.
pause
exit /b 1

:done
echo.
pause
exit /b 0
