@echo off
cd /d "%~dp0.."
call "%~dp0..\tools.bat" || exit /b 1
if not exist out\tests mkdir out\tests
set F=/nologo /MP /utf-8 /std:c++17 /EHsc /O2 /MT /DUNICODE /D_UNICODE /DNOMINMAX /Foout\tests\
set L=/link user32.lib gdi32.lib ole32.lib oleaut32.lib uuid.lib winmm.lib
cl %F% tests\game_call_test.cpp /Fe:out\tests\game_call_test.exe || exit /b 1
cl %F% tests\parts_test.cpp src\earnings.cpp src\remember.cpp src\update.cpp /Fe:out\tests\parts_test.exe /link winhttp.lib || exit /b 1
cl %F% tests\fast_test.cpp src\fast.cpp /Fe:out\tests\fast_test.exe || exit /b 1
cl %F% tests\palladium_test.cpp src\palladium.cpp src\autopilot.cpp src\star_map.cpp src\way.cpp /Fe:out\tests\palladium_test.exe || exit /b 1
cl %F% tests\collector_test.cpp src\collector.cpp src\autopilot.cpp src\star_map.cpp src\way.cpp /Fe:out\tests\collector_test.exe || exit /b 1
cl %F% tests\world_test.cpp src\world.cpp src\mission_reader.cpp src\hero_reader.cpp src\missions.cpp src\star_map.cpp src\earnings.cpp /Fe:out\tests\world_test.exe || exit /b 1
cl %F% tests\sale_test.cpp src\palladium.cpp src\autopilot.cpp src\pilot.cpp src\world.cpp src\mission_reader.cpp src\hero_reader.cpp src\missions.cpp src\earnings.cpp src\star_map.cpp src\way.cpp /Fe:out\tests\sale_test.exe user32.lib || exit /b 1
cl %F% tests\click_test.cpp src\pilot.cpp src\world.cpp src\mission_reader.cpp src\hero_reader.cpp src\missions.cpp src\star_map.cpp src\earnings.cpp /Fe:out\tests\click_test.exe user32.lib || exit /b 1
if exist tests\local\build.bat call tests\local\build.bat || exit /b 1
for %%t in (fps busy reader reopen hidden) do cl %F% tests\%%t_test.cpp src\frame_rate.cpp src\fast.cpp src\flash_host.cpp /Fe:out\tests\%%t_test.exe %L% || exit /b 1
