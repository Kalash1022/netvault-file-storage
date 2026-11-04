@echo off
cd /d "%~dp0" || exit /b 1
if not exist "%~dp0resolver.exe" (
    echo Khong tim thay resolver.exe. Hay bien dich resolver.c truoc.
    pause
    exit /b 1
)

echo ========================================
echo  LE QUANG LOI - 20235767 - IT4062 HW2
echo ========================================
call :test google.com
call :test 8.8.8.8
call :test lequangloi-20235767.invalid
call :test 259.20.23.57
call :test 1.2.3
pause
exit /b 0

:test
echo.
echo ^> resolver.exe %1
"%~dp0resolver.exe" %1
exit /b 0
