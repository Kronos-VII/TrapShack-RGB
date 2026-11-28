@echo off
setlocal EnableDelayedExpansion
title TrapShack RGB - Build
cd /d "%~dp0"

echo.
echo   =============================================
echo     TrapShack RGB - one click build
echo   =============================================
echo.
echo   Needs: Visual Studio 2022 (Desktop C++ workload)
echo          Qt 6.8 for MSVC 2022 64-bit  (C:\Qt\6.8.x\msvc2022_64)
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

if not defined QTBIN (
    echo [X] Qt 6 for MSVC 2022 64-bit was not found in C:\Qt.
    echo     Install it with the Qt Online Installer, or set QTDIR to the msvc2022_64 folder.
    goto :fail
)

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
:: 5. Package into dist\TrapShack RGB
:: ---------------------------------------------------------------------------
powershell -NoProfile -ExecutionPolicy Bypass -File "scripts\package-windows.ps1"
if errorlevel 1 goto :fail

:: ---------------------------------------------------------------------------
:: 6. Installer (only if Inno Setup is installed)
:: ---------------------------------------------------------------------------
set "ISCC="
for %%p in ("%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe" "%ProgramFiles%\Inno Setup 6\ISCC.exe" "%ProgramFiles(x86)%\Inno Setup 7\ISCC.exe" "%ProgramFiles%\Inno Setup 7\ISCC.exe") do (
    if not defined ISCC if exist %%p set "ISCC=%%~p"
)

if defined ISCC (
    if not exist "installer\redist\PawnIO_setup.exe" (
        echo [..] Getting the PawnIO driver installer...
        if not exist "installer\redist" mkdir "installer\redist"
        powershell -NoProfile -ExecutionPolicy Bypass -Command "try { Invoke-WebRequest -Uri 'https://github.com/namazso/PawnIO.Setup/releases/latest/download/PawnIO_setup.exe' -OutFile 'installer\redist\PawnIO_setup.exe' } catch { exit 1 }" >nul 2>nul
    )
    echo [..] Building the installer...
    "!ISCC!" /Q "installer\TrapShackRGB.iss"
    if errorlevel 1 goto :fail
    echo [OK] Installer: dist\TrapShack-RGB-Setup.exe
) else (
    echo [i] Inno Setup not found - skipped the installer. Get it free from jrsoftware.org to build one.
)

echo.
echo   =============================================
echo     Done!  Your files are in the "dist" folder.
echo   =============================================
echo.
pause
exit /b 0

:fail
echo.
echo   Build failed - scroll up to see why.
echo.
pause
exit /b 1
