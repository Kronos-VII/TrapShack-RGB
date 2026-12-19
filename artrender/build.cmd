@echo off
rem Builds the hardware renderer and renders every hardware picture into qt\images\hw.
rem Needs Visual Studio 2022 (C++) and Qt 6 for MSVC (QTDIR, default C:\Qt\6.8.3\msvc2022_64).
rem Optional: one model, its width and samples per pixel. Takes a while: it uses every core.
setlocal
if "%QTDIR%"=="" set "QTDIR=C:\Qt\6.8.3\msvc2022_64"
if "%ARTOUT%"=="" set "ARTOUT=%~dp0..\qt\images\hw"
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" for /f "usebackq tokens=*" %%i in (`call "%VSWHERE%" -latest -products * -property installationPath`) do set "VSDIR=%%i"
if "%VSDIR%"=="" for %%e in (BuildTools Community Professional Enterprise) do if exist "%ProgramFiles(x86)%\Microsoft Visual Studio\2022\%%e\VC" set "VSDIR=%ProgramFiles(x86)%\Microsoft Visual Studio\2022\%%e"
if "%VSDIR%"=="" for %%e in (BuildTools Community Professional Enterprise) do if exist "%ProgramFiles%\Microsoft Visual Studio\2022\%%e\VC" set "VSDIR=%ProgramFiles%\Microsoft Visual Studio\2022\%%e"
call "%VSDIR%\VC\Auxiliary\Build\vcvarsall.bat" x64 >nul || exit /b 1
set "OUT=%TEMP%\artrender"
if not exist "%OUT%" mkdir "%OUT%"
cl /nologo /std:c++17 /O2 /W4 /WX /EHsc /MD /Zc:__cplusplus /permissive- /I"%QTDIR%\include" /I"%QTDIR%\include\QtCore" /I"%QTDIR%\include\QtGui" /I"%~dp0..\qt\TrapShackUI" /Fo"%OUT%\\" /Fe"%OUT%\artrender.exe" "%~dp0artrender.cpp" "%~dp0..\qt\TrapShackUI\TrapShackArtCompose.cpp" /link /LIBPATH:"%QTDIR%\lib" Qt6Core.lib Qt6Gui.lib || exit /b 1
set "PATH=%QTDIR%\bin;%PATH%"
if not exist "%ARTOUT%" mkdir "%ARTOUT%"
if not "%~1"=="" ( "%OUT%\artrender.exe" "%ARTOUT%" %* & exit /b )
for %%m in (fans cooler panel) do "%OUT%\artrender.exe" "%ARTOUT%" %%m 880 256 || exit /b 1
for %%m in (board ram gpu hub strip keyboard mouse) do "%OUT%\artrender.exe" "%ARTOUT%" %%m 560 256 || exit /b 1
