@echo off
setlocal
title HW7 BAI 1 - LE QUANG LOI 20235767
mode con cols=116 lines=42
cd /d "%~dp0Bai1" || exit /b 1
wsl.exe -d docker-desktop --cd "%~dp0Bai1" --exec sh ./DEMO_CHUP_ANH.sh
if errorlevel 1 (
    echo Loi chay. Doc HUONG_DAN.md de kiem tra WSL va file thuc thi.
)
echo.
echo Dung Win + Shift + S de chup ket qua Input / Output o tren.
pause
