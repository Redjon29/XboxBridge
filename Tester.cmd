@echo off
cd /d "%~dp0"
XboxBridge.exe --self-test > rapport.txt 2>&1
set result=%errorlevel%
echo GPU test exit code: %result%>>rapport.txt
BridgeInspect.exe XboxBridge.exe >>rapport.txt 2>&1
echo Inspector exit code: %errorlevel%>>rapport.txt
type rapport.txt
echo.
echo Rapport enregistre dans rapport.txt
pause
