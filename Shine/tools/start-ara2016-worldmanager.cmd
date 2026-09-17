@echo off
setlocal
cd /d "%~dp0"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0start-ara2016-worldmanager.ps1"
set "RC=%ERRORLEVEL%"
echo.
if not "%RC%"=="0" echo Ara 2016 WorldManager profile exited with code %RC%.
pause
exit /b %RC%
