@echo off
setlocal
title HW8 BAI 2 - LE QUANG LOI 20235767
mode con cols=116 lines=44
wsl.exe -d docker-desktop --cd "%~dp0Bai2" --exec sh ./DEMO_CHUP_ANH.sh
if errorlevel 1 echo Khong chay duoc demo. Doc HUONG_DAN.md de kiem tra.
echo.
echo Dung Win + Shift + S de chup ket qua Input / Output.
pause
