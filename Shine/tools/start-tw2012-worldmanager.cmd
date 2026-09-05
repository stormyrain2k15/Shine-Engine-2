@echo off
setlocal
cd /d "%~dp0"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0start-tw2012-worldmanager.ps1"
set "RC=%ERRORLEVEL%"
echo.
if not "%RC%"=="0" echo Shine TW2012 WorldManager exited with code %RC%.
pause
exit /b %RC%
