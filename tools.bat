@echo off
rem Finds the C++ compiler
where cl >nul 2>nul && exit /b 0
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" echo Visual Studio Build Tools with C++ are missing. & exit /b 1
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
if not defined VS echo Visual Studio Build Tools with C++ are missing. & exit /b 1
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul
