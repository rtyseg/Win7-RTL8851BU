@echo off
net session >nul 2>&1
if errorlevel 1 goto noadmin
schtasks /delete /tn rtlboot /f
rmdir /s /q "%ProgramFiles%\rtlboot"
echo Removed the startup task. Drivers were left installed.
pause
exit /b 0
:noadmin
echo Right-click uninstall.bat and choose "Run as administrator".
pause
exit /b 1
