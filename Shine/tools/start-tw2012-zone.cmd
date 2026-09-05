@echo off
setlocal
cd /d "%~dp0"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0start-tw2012-zone.ps1"
set "RC=%ERRORLEVEL%"
echo.
if not "%RC%"=="0" echo Shine TW2012 Zone exited with code %RC%.
pause
exit /b %RC%
