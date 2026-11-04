@echo off
cd /d "%~dp0Bai2" || exit /b 1
if not exist server.exe (
    echo Khong tim thay Bai2\server.exe. Hay bien dich truoc.
    pause
    exit /b 1
)
if not exist client.exe (
    echo Khong tim thay Bai2\client.exe. Hay bien dich truoc.
    pause
    exit /b 1
)
start "LE QUANG LOI 20235767 - HW3 BAI 2 SERVER" /D "%CD%" cmd /k server.exe 15502
timeout /t 1 /nobreak >NUL
echo LE QUANG LOI - 20235767 - HW3 BAI 2 CLIENT
echo Goi y: dns.google, 8.8.8.8, lequangloi-20235767.invalid, 259.12.34.12
echo Nhan Enter tai dong rong de thoat client.
echo.
client.exe 127.0.0.1 15502
echo Hay chup ca cua so client va server, sau do dong cua so server.
pause
