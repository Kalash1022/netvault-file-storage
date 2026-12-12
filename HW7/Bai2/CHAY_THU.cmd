@echo off
setlocal
cd /d "%~dp0" || exit /b 1
if not exist server (
    echo Thieu file Linux server. Hay giai nen toan bo ZIP hoac bien dich bang make.
    pause
    exit /b 1
)
if not exist client (
    echo Thieu file Linux client. Hay giai nen toan bo ZIP hoac bien dich bang make.
    pause
    exit /b 1
)
start "HW7 BAI2 SERVER - LE QUANG LOI 20235767" "%ComSpec%" /k call "%~dp0MO_SERVER.cmd"
timeout /t 2 /nobreak >nul
call "%~dp0MO_CLIENT.cmd"
pause
