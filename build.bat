@echo off
rem Builds out\MYDO.exe. Needs Visual Studio 2022 or its Build Tools with C++, and get_sdk.ps1 run once.
cd /d "%~dp0"
if not exist sdk\build\native\include\WebView2.h echo Run get_sdk.ps1 first. & exit /b 1
call "%~dp0tools.bat" || exit /b 1
if not exist out\obj mkdir out\obj
rc /nologo /c65001 /fo out\obj\program.res src\program.rc || exit /b 1
cl /nologo /MP /utf-8 /std:c++17 /EHsc /O2 /MT /W3 /DUNICODE /D_UNICODE /DNOMINMAX /Isdk\build\native\include /Foout\obj\ src\*.cpp out\obj\program.res /Feout\MYDO.exe /link /SUBSYSTEM:WINDOWS sdk\build\native\x64\WebView2LoaderStatic.lib user32.lib gdi32.lib ole32.lib oleaut32.lib uuid.lib shell32.lib winmm.lib winhttp.lib wininet.lib urlmon.lib dwmapi.lib advapi32.lib version.lib shlwapi.lib || exit /b 1
