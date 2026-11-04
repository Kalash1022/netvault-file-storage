@echo off
cd /d "%~dp0" || exit /b 1
if not exist server.exe (
    echo Thieu server.exe. Hay bien dich ban Windows demo truoc.
    pause
    exit /b 1
)
if not exist client.exe (
    echo Thieu client.exe. Hay bien dich client truoc.
    pause
    exit /b 1
)
echo Windows chi chay ban demo select; ma nguon fork() nam trong server.c cho Linux.
start "LE QUANG LOI 20235767 - HW6 BAI2 WINDOWS DEMO" /D "%CD%" cmd /k "server.exe 15762"
timeout /t 1 /nobreak >NUL
echo Tai khoan mau: LeQuangLoi20235767 / Loi20235767
client.exe 127.0.0.1 15762
echo Chup hai cua so, sau do dong server.
pause
