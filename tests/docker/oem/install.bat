@echo off
rem Runs once, at the end of installing Windows
set S=\\host.lan\Data
robocopy %S%\tools\node C:\tools\node /E /R:3 /W:2 /NFL /NDL /NP >nul
robocopy %S%\tools\git C:\tools\git /E /MT:16 /R:3 /W:2 /NFL /NDL /NP >nul
setx /M PATH "%PATH%;C:\tools\node;C:\tools\git\cmd;C:\tools\git\bin;C:\tools\git\mingw64\bin" >nul
rem The screen stays on, and Windows doesn't update or restart in the middle of a test
powercfg /change monitor-timeout-ac 0
powercfg /change standby-timeout-ac 0
reg add "HKLM\SOFTWARE\Policies\Microsoft\Windows\WindowsUpdate\AU" /v NoAutoUpdate /t REG_DWORD /d 1 /f
reg add "HKLM\SOFTWARE\Policies\Microsoft\Windows\OOBE" /v DisablePrivacyExperience /t REG_DWORD /d 1 /f
rem Programs start without the rights of an administrator, like on a usual computer. With them WebView2 ignores what the tests tell it.
reg add "HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\Policies\System" /v EnableLUA /t REG_DWORD /d 1 /f
rem Waits for work on the desktop, as a normal program without more rights
reg add "HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\Run" /v TestAgent /t REG_SZ /d "powershell.exe -NoProfile -ExecutionPolicy Bypass -WindowStyle Minimized -File C:\OEM\agent.ps1" /f
echo installed > %S%\installed.txt
shutdown /r /t 5
