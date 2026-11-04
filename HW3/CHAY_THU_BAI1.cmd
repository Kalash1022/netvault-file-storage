@echo off
cd /d "%~dp0Bai1" || exit /b 1
if not exist server.exe (
    echo Khong tim thay Bai1\server.exe. Hay bien dich truoc.
    pause
    exit /b 1
)
if not exist client.exe (
    echo Khong tim thay Bai1\client.exe. Hay bien dich truoc.
    pause
    exit /b 1
)
start "LE QUANG LOI 20235767 - HW3 BAI 1 SERVER" /D "%CD%" cmd /k server.exe 15501
timeout /t 1 /nobreak >NUL
echo LE QUANG LOI - 20235767 - HW3 BAI 1 CLIENT
echo Goi y: LeQuangLoi20235767, 1a2b3cd, 123, abcd, Ab15CD$
echo Nhan Enter tai dong rong de thoat client.
echo.
client.exe 127.0.0.1 15501
echo Hay chup ca cua so client va server, sau do dong cua so server.
pause
