@echo off
setlocal EnableDelayedExpansion
title TrapShack RGB - Build
cd /d "%~dp0"

:: ---------------------------------------------------------------------------
:: Everything below is also saved to build-log.txt, so there is always a log
:: to paste. The build runs as a child; this part only shows the result.
:: ---------------------------------------------------------------------------
set "QUIET="
if "%~1"=="--quiet" set "QUIET=1"
if not "%~1"=="--logged" (
    if exist "build-failed.flag" del "build-failed.flag"
    if exist "build-ok.flag" del "build-ok.flag"
    cmd /c ""%~f0" --logged" 2>&1 | powershell -NoProfile -ExecutionPolicy Bypass -Command "$input | Tee-Object -FilePath 'build-log.txt'"
    echo.
    if exist "build-ok.flag" (
        del "build-ok.flag"
        echo   Log saved: build-log.txt
        echo.
        if defined QUIET exit /b 0
        echo   Run this one:  dist\TrapShack RGB\TrapShack RGB.exe
        echo.
        echo   To share: send dist\TrapShack-RGB-Setup.exe or dist\TrapShack-RGB-Portable.zip,
        echo   never the .exe on its own.
        echo.
        start "" explorer "%~dp0dist"
        choice /C YN /N /M "  Start TrapShack RGB now? [Y/N] "
        if not errorlevel 2 start "" "%~dp0dist\TrapShack RGB\TrapShack RGB.exe"
        exit /b 0
    )
    if exist "build-failed.flag" del "build-failed.flag"
    echo   =============================================
    echo     Build failed. The log is open in Notepad:
    echo     copy all of it and paste it to Claude.
    echo   =============================================
    if defined QUIET exit /b 1
    start "" notepad "%~dp0build-log.txt"
    echo.
    pause
    exit /b 1
)

echo.
echo   =============================================
echo     TrapShack RGB - one click build
echo   =============================================
echo.
echo   Needs: Visual Studio 2022 (Desktop C++ workload)
echo          Qt 6.8 for MSVC 2022 64-bit  - downloaded for you if missing
echo.

:: ---------------------------------------------------------------------------
:: 1. Visual Studio compiler
:: ---------------------------------------------------------------------------
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (
    echo [X] Visual Studio was not found. Install "Visual Studio 2022" with "Desktop development with C++".
    goto :fail
)

for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
if not defined VSDIR (
    echo [X] Visual Studio is installed but the C++ tools are missing.
    goto :fail
)

call "%VSDIR%\VC\Auxiliary\Build\vcvarsall.bat" x64 >nul
if errorlevel 1 (
    echo [X] Could not set up the Visual Studio compiler.
    goto :fail
)
echo [OK] Visual Studio: %VSDIR%

:: ---------------------------------------------------------------------------
:: 2. Qt (use QTDIR if set, otherwise the newest C:\Qt\6.x\msvc2022_64)
:: ---------------------------------------------------------------------------
if defined QTDIR if exist "%QTDIR%\bin\qmake.exe" set "QTBIN=%QTDIR%\bin"

if not defined QTBIN (
    for /f "delims=" %%d in ('dir /b /ad /o-n "C:\Qt\6.*" 2^>nul') do (
        if not defined QTBIN if exist "C:\Qt\%%d\msvc2022_64\bin\qmake.exe" set "QTBIN=C:\Qt\%%d\msvc2022_64\bin"
    )
)

if defined QTBIN goto :qt_found

:: Not installed: fetch Qt with aqtinstall (the tool GitHub's build uses).
:: Free, no Qt account, one time only.
echo.
echo [..] Qt 6.8 isn't installed yet. Downloading it now - about 1 GB, one time only.
echo     This can take 5 to 15 minutes. Please leave this window open.
echo.
call :find_python
if not defined PY goto :fail

"%PY%" -m pip install --quiet --disable-pip-version-check --upgrade aqtinstall
if errorlevel 1 (
    echo [X] Could not install the Qt download tool. Check your internet connection.
    goto :fail
)

"%PY%" -m aqt install-qt windows desktop 6.8.3 win64_msvc2022_64 -O C:\Qt
if errorlevel 1 (
    echo [X] Qt download failed. Check your internet connection and run this again.
    goto :fail
)

if exist "C:\Qt\6.8.3\msvc2022_64\bin\qmake.exe" set "QTBIN=C:\Qt\6.8.3\msvc2022_64\bin"
if not defined QTBIN (
    echo [X] Qt downloaded but qmake.exe was not found in C:\Qt\6.8.3\msvc2022_64\bin.
    goto :fail
)

:qt_found

set "PATH=%QTBIN%;%PATH%"
echo [OK] Qt: %QTBIN%

:: ---------------------------------------------------------------------------
:: 3. jom (parallel build) - optional, falls back to nmake
:: ---------------------------------------------------------------------------
set "MAKE=nmake"
where jom >nul 2>nul && set "MAKE=jom"
if "%MAKE%"=="nmake" if exist "C:\Qt\Tools\QtCreator\bin\jom\jom.exe" (
    set "PATH=C:\Qt\Tools\QtCreator\bin\jom;%PATH%"
    set "MAKE=jom"
)
if "%MAKE%"=="nmake" (
    echo [..] Getting jom for a faster build...
    if not exist "tools\jom" mkdir "tools\jom"
    powershell -NoProfile -ExecutionPolicy Bypass -Command "try { Invoke-WebRequest -Uri 'https://download.qt.io/official_releases/jom/jom.zip' -OutFile 'tools\jom\jom.zip'; Expand-Archive -Force 'tools\jom\jom.zip' 'tools\jom' } catch { exit 1 }" >nul 2>nul
    if exist "tools\jom\jom.exe" (
        set "PATH=%CD%\tools\jom;%PATH%"
        set "MAKE=jom"
    )
)
echo [OK] Build tool: %MAKE%
echo.

:: ---------------------------------------------------------------------------
:: 4. Build
:: ---------------------------------------------------------------------------
:: Every build gets a version from the date and time, so a newer build is
:: always a higher number (the app's updater compares these)
for /f %%v in ('powershell -NoProfile -Command "(Get-Date).ToString('yyyy.M.d.Hmm')"') do set "TS_VERSION=%%v"
if not defined TS_VERSION set "TS_VERSION=0.0.0.0"
> "qt\TrapShackUI\TrapShackVersion.h" echo #define TRAPSHACK_VERSION "!TS_VERSION!"
:: Until this build finishes, there is nothing ready to release
if exist "dist\release-ready.txt" del /f /q "dist\release-ready.txt"
> "build-version.txt" echo !TS_VERSION!
echo [OK] Version: !TS_VERSION!

:: A copy of the app still running from this folder (an earlier build you
:: tried) locks its files, and the build fails copying over them: close it
set "RUNNING="
for /f "delims=" %%p in ('powershell -NoProfile -Command "$here = (Resolve-Path .).Path.TrimEnd('\') + '\'; Get-Process -ErrorAction SilentlyContinue | Where-Object { $_.Path -and $_.Path.StartsWith($here, [StringComparison]::OrdinalIgnoreCase) } | ForEach-Object { $_.ProcessName; try { Stop-Process -Id $_.Id -Force -ErrorAction Stop } catch {} }"') do set "RUNNING=1"
if defined RUNNING (
    echo [OK] Closed TrapShack RGB running from this folder, so the build can replace it
    timeout /t 2 /nobreak >nul
)
:: Files a running TrapShack RGB (the app, or the background service running
:: from this folder) keeps open are moved aside, so the build can replace them
powershell -NoProfile -ExecutionPolicy Bypass -File "scripts\unlock-build.ps1"
echo [..] Configuring...
qmake TrapShackRGB.pro CONFIG-=debug_and_release CONFIG+=release
if errorlevel 1 goto :fail

echo [..] Compiling (the first build takes a while)...
if "%MAKE%"=="jom" (
    jom /J %NUMBER_OF_PROCESSORS%
) else (
    nmake
)
if errorlevel 1 goto :fail
echo [OK] Compiled.
echo.

:: ---------------------------------------------------------------------------
:: 4b. TrapShack Fan Control engine (.NET SDK, installed once if missing)
:: ---------------------------------------------------------------------------
call :find_dotnet
if not defined DOTNET (
    echo [WARN] The .NET SDK could not be installed, so Fan Control is skipped this time.
    echo     Get it free from https://dotnet.microsoft.com/download and build again to add it.
    echo.
    goto :fans_done
)
echo [..] Building TrapShack Fan Control...
:: Built into a fresh folder, then copied over: a running copy of Fan Control
:: may still hold files in release\fans (moved aside at the start)
set "FANS_OUT=%TEMP%\TrapShackFans-build"
if exist "!FANS_OUT!" rmdir /s /q "!FANS_OUT!"
"!DOTNET!" publish "fans\TrapShackFans\TrapShackFans.csproj" -c Release -o "!FANS_OUT!" --nologo
set "FANS_FAIL="
if errorlevel 1 set "FANS_FAIL=1"
if not defined FANS_FAIL (
    robocopy "!FANS_OUT!" "release\fans" /E /IS /IT /R:2 /W:1 /NFL /NDL /NJH /NJS /NP >nul
    if errorlevel 8 set "FANS_FAIL=1"
)
if defined FANS_FAIL (
    echo [X] Fan Control did not build. Paste this log to Claude.
    goto :fail
)
"release\fans\TrapShackFans.exe" --self-test > "release\fans-selftest.txt" 2>&1
if errorlevel 1 (
    type "release\fans-selftest.txt"
    echo [X] Fan Control built but failed its self-test. Paste this log to Claude.
    goto :fail
)
echo [OK] Fan Control built and passed its self-test.
echo.
:fans_done

:: ---------------------------------------------------------------------------
:: 5. Package into dist\TrapShack RGB
:: ---------------------------------------------------------------------------
powershell -NoProfile -ExecutionPolicy Bypass -File "scripts\package-windows.ps1"
if errorlevel 1 goto :fail

:: ---------------------------------------------------------------------------
:: Clean copy to share from: the background service runs from dist and keeps
:: some files busy, and logs or settings must never go out to friends
:: ---------------------------------------------------------------------------
set "STAGE=%TEMP%\TrapShack-RGB-share\TrapShack RGB"
if exist "%TEMP%\TrapShack-RGB-share" rmdir /s /q "%TEMP%\TrapShack-RGB-share"
robocopy "dist\TrapShack RGB" "!STAGE!" /E /R:3 /W:1 /XF *.log *.old *.tmp *.bak fans.json /NFL /NDL /NJH /NJS /NP >nul
if errorlevel 8 (
    echo [X] Could not copy the app for sharing.
    goto :fail
)

:: ---------------------------------------------------------------------------
:: 6. Installer (only if Inno Setup is installed)
:: ---------------------------------------------------------------------------
call :find_iscc
if not defined ISCC (
    where winget >nul 2>nul
    if not errorlevel 1 (
        echo [..] Getting Inno Setup once, so there is an installer to share...
        winget install --id JRSoftware.InnoSetup -e --silent --accept-package-agreements --accept-source-agreements >nul 2>nul
        call :find_iscc
    )
)

if defined ISCC (
    if not exist "installer\redist\PawnIO_setup.exe" (
        echo [..] Getting the PawnIO driver installer...
        if not exist "installer\redist" mkdir "installer\redist"
        powershell -NoProfile -ExecutionPolicy Bypass -Command "try { Invoke-WebRequest -Uri 'https://github.com/namazso/PawnIO.Setup/releases/latest/download/PawnIO_setup.exe' -OutFile 'installer\redist\PawnIO_setup.exe' } catch { exit 1 }" >nul 2>nul
    )
    echo [..] Building the installer...
    "!ISCC!" /Q "/DAppSource=!STAGE!" "/DAppVersion=!TS_VERSION!" "installer\TrapShackRGB.iss"
    if errorlevel 1 (
        echo [..] A file was busy, trying again...
        timeout /t 5 /nobreak >nul
        "!ISCC!" /Q "/DAppSource=!STAGE!" "/DAppVersion=!TS_VERSION!" "installer\TrapShackRGB.iss"
        if errorlevel 1 goto :fail
    )
    echo [OK] Installer: dist\TrapShack-RGB-Setup.exe
    rem This exact installer is the one "7 - Publish an update.bat" sends out
    > "dist\release-ready.txt" echo !TS_VERSION!
) else (
    echo [WARN] Inno Setup could not be installed - skipped the installer. Get it free from jrsoftware.org.
)

:: ---------------------------------------------------------------------------
:: 7. A zip of the whole app folder, for sharing without the installer
:: ---------------------------------------------------------------------------
echo [..] Making the share zip...
if exist "dist\TrapShack-RGB-Portable.zip" del "dist\TrapShack-RGB-Portable.zip"
powershell -NoProfile -ExecutionPolicy Bypass -Command "try { Compress-Archive -Path $env:STAGE -DestinationPath 'dist\TrapShack-RGB-Portable.zip' -CompressionLevel Optimal } catch { exit 1 }"
if errorlevel 1 (
    echo [WARN] Could not make the share zip.
) else (
    echo [OK] Share zip: dist\TrapShack-RGB-Portable.zip
)

echo.
echo   =============================================
echo     Done!  Your files are in the "dist" folder.
echo   =============================================
echo.
echo   To share with a friend, send ONE of these (never the .exe on its own -
echo   it needs the files next to it):
if defined ISCC echo     dist\TrapShack-RGB-Setup.exe     installer, best choice
echo     dist\TrapShack-RGB-Portable.zip  unzip it, then run TrapShack RGB.exe
echo.
if defined ISCC echo   Happy with it? Run "7 - Publish an update.bat" to send this build to everyone.
if defined SERVICE_HERE (
    sc start TrapShackRGB >nul 2>nul
    echo   The background service from this folder is running again.
)
echo.> "build-ok.flag"
exit /b 0

:fail
if defined SERVICE_HERE sc start TrapShackRGB >nul 2>nul
echo.
echo   Build failed - see above.
echo.> "build-failed.flag"
exit /b 1

:: ---------------------------------------------------------------------------
:: :find_iscc - sets ISCC to Inno Setup's compiler if it is installed
:: ---------------------------------------------------------------------------
:find_iscc
set "ISCC="
for %%p in ("%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe" "%ProgramFiles%\Inno Setup 6\ISCC.exe" "%LOCALAPPDATA%\Programs\Inno Setup 6\ISCC.exe" "%ProgramFiles(x86)%\Inno Setup 7\ISCC.exe" "%ProgramFiles%\Inno Setup 7\ISCC.exe" "%LOCALAPPDATA%\Programs\Inno Setup 7\ISCC.exe") do (
    if not defined ISCC if exist %%p set "ISCC=%%~p"
)
exit /b 0

:: ---------------------------------------------------------------------------
:: :find_python - sets PY to a working python.exe, installing Python if needed
:: ---------------------------------------------------------------------------
:find_python
set "PY="
python --version >nul 2>nul && set "PY=python"
if defined PY exit /b 0
for /d %%d in ("%LocalAppData%\Programs\Python\Python3*") do (
    if exist "%%d\python.exe" set "PY=%%d\python.exe"
)
if defined PY exit /b 0
where winget >nul 2>nul
if errorlevel 1 (
    echo [X] Python is needed to download Qt. Get it from https://python.org and run this again.
    exit /b 1
)
echo [..] Installing Python to download Qt - say Yes if Windows asks...
winget install --id Python.Python.3.12 -e --source winget --accept-package-agreements --accept-source-agreements --silent >nul
if exist "%LocalAppData%\Programs\Python\Python312\python.exe" set "PY=%LocalAppData%\Programs\Python\Python312\python.exe"
if exist "%ProgramFiles%\Python312\python.exe" set "PY=%ProgramFiles%\Python312\python.exe"
if not defined PY (
    echo [X] Python install didn't finish. Get it from https://python.org and run this again.
    exit /b 1
)
exit /b 0

:: ---------------------------------------------------------------------------
:: :find_dotnet - sets DOTNET to a dotnet.exe that has an SDK, installing the
:: .NET 8 SDK with winget if needed
:: ---------------------------------------------------------------------------
:find_dotnet
set "DOTNET="
if exist "%ProgramFiles%\dotnet\dotnet.exe" set "DOTNET=%ProgramFiles%\dotnet\dotnet.exe"
if not defined DOTNET for /f "delims=" %%d in ('where dotnet 2^>nul') do if not defined DOTNET set "DOTNET=%%d"
if defined DOTNET (
    "!DOTNET!" --list-sdks 2>nul | findstr /r "^[0-9]" >nul && exit /b 0
)
echo [..] Installing the .NET SDK (one time, needed to build Fan Control)...
winget install --id Microsoft.DotNet.SDK.8 -e --silent --accept-package-agreements --accept-source-agreements
set "DOTNET="
if exist "%ProgramFiles%\dotnet\dotnet.exe" set "DOTNET=%ProgramFiles%\dotnet\dotnet.exe"
if defined DOTNET (
    "!DOTNET!" --list-sdks 2>nul | findstr /r "^[0-9]" >nul || set "DOTNET="
)
exit /b 0
