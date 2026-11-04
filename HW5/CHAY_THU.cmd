@echo off
cd /d "%~dp0" || exit /b 1
if not exist "server.exe" (
    echo Khong tim thay server.exe. Hay bien dich truoc.
    pause
    exit /b 1
)
if not exist "client.exe" (
    echo Khong tim thay client.exe. Hay bien dich truoc.
    pause
    exit /b 1
)
start "HW5 - LE QUANG LOI 20235767 - SERVER" /D "%CD%" cmd /k "server.exe 15505"
timeout /t 1 /nobreak >NUL
echo Le Quang Loi - 20235767 - HW5 TCP CLIENT
echo Tai khoan mau: LeQuangLoi20235767 / Loi20235767
echo Thu mo them cua so client de kiem tra dang nhap dong thoi.
echo.
client.exe 127.0.0.1 15505
pause
