@echo off
setlocal
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0start-tw2012-gamelog.ps1"
exit /b %ERRORLEVEL%
