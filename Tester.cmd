@echo off
setlocal
if not "%~2"=="" goto usage
set "backend=hardware"
set "buffer_mode=--self-test"
set "triangle_mode=--triangle"
if /i "%~1"=="--warp" (
    set "backend=WARP"
    set "buffer_mode=--self-test-warp"
    set "triangle_mode=--triangle-capture"
) else if not "%~1"=="" goto usage

cd /d "%~dp0" || exit /b 1
>rapport.txt echo XboxBridge V1.0
if errorlevel 1 exit /b 1
>>rapport.txt echo D3D12 backend: %backend%
XboxBridge.exe %buffer_mode% >>rapport.txt 2>&1
set gpu=%errorlevel%
>>rapport.txt echo GPU test exit code: %gpu%
BridgeInspect.exe BridgeGuest.dll >>rapport.txt 2>&1
set inspect=%errorlevel%
>>rapport.txt echo Inspector exit code: %inspect%
BridgeHost.exe >>rapport.txt 2>&1
set guest=%errorlevel%
>>rapport.txt echo Guest host exit code: %guest%
if /i "%backend%"=="hardware" echo Fermez la fenetre du triangle pour terminer le test.
XboxBridge.exe %triangle_mode% triangle.bmp >>rapport.txt 2>&1
set triangle=%errorlevel%
>>rapport.txt echo Triangle exit code: %triangle%
type rapport.txt
echo.
echo Rapport enregistre dans rapport.txt
if /i "%backend%"=="hardware" pause
if not "%gpu%"=="0" exit /b 1
if not "%inspect%"=="0" exit /b 1
if not "%guest%"=="0" exit /b 1
exit /b %triangle%

:usage
echo Usage: Tester.cmd [--warp]
exit /b 2
