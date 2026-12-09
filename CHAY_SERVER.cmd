@echo off
setlocal
cd /d "%~dp0"
title NETVAULT - C SERVER
if not exist "bin\server" (
    echo Chua co bin\server. Doc README.md de bien dich tren Linux.
    pause
    exit /b 1
)
echo NETVAULT - TCP/TLS C server - port 5500
echo Giu cua so nay mo. Nhan Ctrl+C de dung server.
wsl.exe -d docker-desktop --cd "%~dp0." --exec ./bin/server --port 5500
if errorlevel 1 echo Server chua chay duoc. Kiem tra WSL va cong 5500 trong README.md.
pause
