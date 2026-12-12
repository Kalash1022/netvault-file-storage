@echo off
setlocal
cd /d "%~dp0" || exit /b 1
if not exist server (
    echo Thieu server Linux. Hay giai nen TOAN BO ZIP hoac chay make tren Linux.
    pause
    exit /b 1
)
if not exist client (
    echo Thieu client Linux. Hay giai nen TOAN BO ZIP hoac chay make tren Linux.
    pause
    exit /b 1
)
start "HW8 BAI2 SERVER - LE QUANG LOI 20235767" "%ComSpec%" /k call "%~dp0MO_SERVER.cmd"
timeout /t 2 /nobreak >nul
call "%~dp0MO_CLIENT.cmd"
pause
