@echo off
setlocal
title HW7 BAI2 CLIENT - LE QUANG LOI 20235767
cd /d "%~dp0" || exit /b 1
echo LE QUANG LOI - 20235767 - HW7 BAI 2
echo Tai khoan: LeQuangLoi20235767 / Loi20235767
echo Chon 1 de dang nhap, 2 de dang xuat, 3 de thoat.
echo Mo MO_CLIENT_THU_HAI.cmd de dang nhap cung tai khoan tren cua so khac.
wsl.exe -d docker-desktop --cd "%~dp0." --exec ./client 127.0.0.1 15773
