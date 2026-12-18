@echo off
rem Builds the PC renderer and renders the Home page PC into qt\images\pc.
rem Needs Visual Studio 2022 (C++) and Qt 6 for MSVC (QTDIR, default C:\Qt\6.8.3\msvc2022_64).
rem Optional: width and samples per pixel. Takes a while: it uses every core.
setlocal
if "%QTDIR%"=="" set "QTDIR=C:\Qt\6.8.3\msvc2022_64"
if "%PCOUT%"=="" set "PCOUT=%~dp0..\qt\images\pc"
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" for /f "usebackq tokens=*" %%i in (`call "%VSWHERE%" -latest -products * -property installationPath`) do set "VSDIR=%%i"
if "%VSDIR%"=="" for %%e in (BuildTools Community Professional Enterprise) do if exist "%ProgramFiles(x86)%\Microsoft Visual Studio\2022\%%e\VC" set "VSDIR=%ProgramFiles(x86)%\Microsoft Visual Studio\2022\%%e"
if "%VSDIR%"=="" for %%e in (BuildTools Community Professional Enterprise) do if exist "%ProgramFiles%\Microsoft Visual Studio\2022\%%e\VC" set "VSDIR=%ProgramFiles%\Microsoft Visual Studio\2022\%%e"
call "%VSDIR%\VC\Auxiliary\Build\vcvarsall.bat" x64 >nul || exit /b 1
set "OUT=%TEMP%\pcrender"
if not exist "%OUT%" mkdir "%OUT%"
cl /nologo /std:c++17 /O2 /W4 /WX /EHsc /MD /Zc:__cplusplus /permissive- /I"%QTDIR%\include" /I"%QTDIR%\include\QtCore" /I"%QTDIR%\include\QtGui" /I"%~dp0..\qt\TrapShackUI" /Fo"%OUT%\\" /Fe"%OUT%\pcrender.exe" "%~dp0pcrender.cpp" "%~dp0..\qt\TrapShackUI\TrapShackPcCompose.cpp" /link /LIBPATH:"%QTDIR%\lib" Qt6Core.lib Qt6Gui.lib || exit /b 1
set "PATH=%QTDIR%\bin;%PATH%"
if not exist "%PCOUT%" mkdir "%PCOUT%"
"%OUT%\pcrender.exe" "%PCOUT%" %*
