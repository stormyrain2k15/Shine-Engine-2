@echo off
setlocal
cd /d "%~dp0"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0start-tw2012-zones.ps1"
set "RC=%ERRORLEVEL%"
echo.
if not "%RC%"=="0" echo Shine TW2012 Zone cluster launcher exited with code %RC%.
pause
exit /b %RC%
