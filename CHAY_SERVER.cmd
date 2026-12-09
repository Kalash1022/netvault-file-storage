@echo off
setlocal
cd /d "%~dp0"
title NETVAULT SIMPLE - C SERVER
if not exist "bin\server-simple" (
    echo Chua co bin\server-simple. Doc README.md de bien dich tren Linux.
    pause
    exit /b 1
)
echo NETVAULT SIMPLE - TCP C server - port 5550
echo Giu cua so nay mo. Nhan Ctrl+C de dung server.
wsl.exe -d docker-desktop --cd "%~dp0." --exec ./bin/server-simple --port 5550
if errorlevel 1 echo Server chua chay duoc. Kiem tra WSL va cong 5550 trong README.md.
pause
