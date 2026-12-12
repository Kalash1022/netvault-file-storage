@echo off
setlocal
title HW8 BAI2 CLIENT - LE QUANG LOI 20235767
cd /d "%~dp0" || exit /b 1
echo LE QUANG LOI - 20235767 - HW8 BAI 2
echo Nhap thu: google.com, localhost, 127.0.0.1, 259.12.34.12
echo Bam Enter tren dong rong de thoat.
wsl.exe -d docker-desktop --cd "%~dp0." --exec ./client 127.0.0.1 15812
