@echo off
setlocal
title HW7 BAI1 CLIENT - LE QUANG LOI 20235767
cd /d "%~dp0" || exit /b 1
echo LE QUANG LOI - 20235767 - HW7 BAI 1
echo Ma hoa: chon 1, key 3, file mau_LeQuangLoi_20235767.txt
echo Giai ma: chon 2, key 3, file output/mau_LeQuangLoi_20235767.txt.enc
echo Neu file .enc da ton tai, dung dung ten Output client vua in.
echo Chon 3 de thoat.
echo.
wsl.exe -d docker-desktop --cd "%~dp0." --exec ./client 127.0.0.1 15771
