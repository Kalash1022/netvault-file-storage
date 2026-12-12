@echo off
setlocal
title HW7 BAI 2 - LE QUANG LOI 20235767
mode con cols=116 lines=42
cd /d "%~dp0Bai2" || exit /b 1
wsl.exe -d docker-desktop --cd "%~dp0Bai2" --exec sh ./DEMO_CHUP_ANH.sh
if errorlevel 1 echo Khong chay duoc demo. Doc HUONG_DAN_BAI2.md.
echo.
echo Dung Win + Shift + S de chup Input / Output o tren.
pause
