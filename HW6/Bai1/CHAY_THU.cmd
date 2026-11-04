@echo off
cd /d "%~dp0" || exit /b 1
if not exist "%~dp0server.exe" (
    echo Khong tim thay server.exe trong:
    echo %~dp0
    echo Hay mo CHAY_THU.cmd trong D:\Net dev\HW6\Bai1
    echo hoac giai nen TOAN BO ZIP truoc khi chay.
    pause
    exit /b 1
)
if not exist "%~dp0client.exe" (
    echo Khong tim thay client.exe trong:
    echo %~dp0
    echo Hay giai nen TOAN BO ZIP truoc khi chay.
    pause
    exit /b 1
)
start "LE QUANG LOI 20235767 - HW6 BAI1 SERVER" /D "%CD%" cmd /k "server.exe 15761"
timeout /t 1 /nobreak >NUL
echo Le Quang Loi - 20235767 - HW6 Bai 1
echo Chon 1 (Encrypt), key 3, file:
echo %~dp0mau_LeQuangLoi_20235767.txt
echo Sau do chon 2 (Decrypt), key 3, va nhap duong dan Output ma client vua in.
echo Chon 3 de thoat.
echo.
client.exe 127.0.0.1 15761
echo Chup cua so client va server, sau do dong server.
pause
