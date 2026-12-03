@echo off
setlocal
cd /d "%~dp0"
>rapport.txt echo XboxBridge V0.3
XboxBridge.exe --self-test >>rapport.txt 2>&1
set gpu=%errorlevel%
>>rapport.txt echo GPU test exit code: %gpu%
BridgeInspect.exe BridgeGuest.dll >>rapport.txt 2>&1
set inspect=%errorlevel%
>>rapport.txt echo Inspector exit code: %inspect%
BridgeHost.exe >>rapport.txt 2>&1
set guest=%errorlevel%
>>rapport.txt echo Guest host exit code: %guest%
type rapport.txt
echo.
echo Rapport enregistre dans rapport.txt
pause
if not "%gpu%"=="0" exit /b 1
if not "%inspect%"=="0" exit /b 1
exit /b %guest%
