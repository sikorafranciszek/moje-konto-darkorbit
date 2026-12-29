@echo off
cd /d "%~dp0.."
call "%~dp0..\tools.bat" || exit /b 1
if not exist out\tests mkdir out\tests
set F=/nologo /utf-8 /std:c++17 /EHsc /O2 /MT /DUNICODE /D_UNICODE /DNOMINMAX /Foout\tests\
set L=/link user32.lib gdi32.lib ole32.lib oleaut32.lib uuid.lib winmm.lib
cl %F% tests\game_call_test.cpp /Fe:out\tests\game_call_test.exe || exit /b 1
for %%t in (fps busy reader) do cl %F% tests\%%t_test.cpp src\frame_rate.cpp src\fast.cpp src\flash_host.cpp /Fe:out\tests\%%t_test.exe %L% || exit /b 1
