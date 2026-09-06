@echo off
setlocal
cd /d "%~dp0"
echo Starting TW2012 Retail Zone oracle checksum proxy...
echo   Client/proxy: 127.0.0.1:9121
echo   Retail Zone:  127.0.0.1:9120
echo.
ShineTw2012ZoneOracleProxy.exe 9121 9120 127.0.0.1
pause
