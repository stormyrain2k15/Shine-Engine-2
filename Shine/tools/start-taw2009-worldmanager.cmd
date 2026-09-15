@echo off
setlocal
cd /d "%~dp0"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0start-taw2009-worldmanager.ps1"
set "RC=%ERRORLEVEL%"
echo.
if not "%RC%"=="0" echo TAW 2009 WorldManager profile exited with code %RC%.
pause
exit /b %RC%
