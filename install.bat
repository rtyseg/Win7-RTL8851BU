@echo off
setlocal
rem Usage:  install.bat          install
rem         install.bat check    only report which drivers are present
set "HERE=%~dp0"
set "STORE=%SystemRoot%\System32\DriverStore\FileRepository"
set "DEST=%ProgramFiles%\rtlboot"
set "FW=rtl8851b_bt_fw_rom_patch.dat"
set "DRIVERS=RtkA2dp RtkAvrcp RtkAvrcpCtrlr RtkHfp RtkHandsfree bthvirtual"
set MISSING=0

if not exist "%STORE%\" goto nostore
if /i "%~1"=="check" goto check

net session >nul 2>&1
if errorlevel 1 goto noadmin
if /i not "%PROCESSOR_ARCHITECTURE%"=="AMD64" goto not64
if not exist "%HERE%rtlboot.exe" goto noexe
if not exist "%HERE%%FW%" if not exist "%HERE%drivers\%FW%" goto nofw

echo Checking drivers...
for %%D in (%DRIVERS%) do call :install %%D

echo.
echo Installing the startup task...
if not exist "%DEST%\" mkdir "%DEST%"
copy /y "%HERE%rtlboot.exe" "%DEST%\" >nul
if errorlevel 1 goto fail
if exist "%HERE%drivers\%FW%" copy /y "%HERE%drivers\%FW%" "%DEST%\" >nul
if exist "%HERE%%FW%" copy /y "%HERE%%FW%" "%DEST%\" >nul
if not exist "%DEST%\%FW%" goto fail
schtasks /create /tn rtlboot /tr "\"%DEST%\rtlboot.exe\"" /sc onstart /ru SYSTEM /rl highest /f
if errorlevel 1 goto fail

echo.
if "%MISSING%"=="1" echo Finished, but at least one driver is NOT installed. See above.
if "%MISSING%"=="0" echo Finished. All drivers are present.
echo To run the loader now:  schtasks /run /tn rtlboot
pause
exit /b %MISSING%

:check
for %%D in (%DRIVERS%) do call :report %%D
pause
exit /b %MISSING%

:report
call :present %1
if errorlevel 1 goto report_missing
echo   %1: installed
exit /b 0
:report_missing
echo   %1: NOT installed
set MISSING=1
exit /b 0

:install
call :present %1
if not errorlevel 1 echo   %1: already installed, skipping
if not errorlevel 1 exit /b 0
set "INF=%HERE%drivers\%1.inf"
if not exist "%INF%" set "INF=%HERE%%1.inf"
if not exist "%INF%" goto install_nofile
echo   %1: installing...
pnputil -i -a "%INF%"
call :present %1
if errorlevel 1 goto install_failed
echo   %1: installed
exit /b 0
:install_nofile
echo   %1: missing, and %1.inf was not found in the drivers folder
set MISSING=1
exit /b 0
:install_failed
echo   %1: FAILED to install
set MISSING=1
exit /b 0

rem returns 0 if the driver store holds a package made from %1.inf
:present
dir /b /ad "%STORE%\%1.inf_amd64_*" >nul 2>&1
exit /b %errorlevel%

:nostore
echo Cannot find the Windows driver store.
goto stop
:noadmin
echo Right-click install.bat and choose "Run as administrator".
goto stop
:not64
echo This package needs 64-bit Windows.
goto stop
:noexe
echo rtlboot.exe is missing. Extract the whole zip first.
goto stop
:nofw
echo %FW% was not found. Copy it next to install.bat. See README.txt.
goto stop
:fail
echo Install failed.
:stop
pause
exit /b 1
