@echo off
setlocal
title HW7 BAI1 SERVER - LE QUANG LOI 20235767
cd /d "%~dp0" || exit /b 1
wsl.exe -d docker-desktop --cd "%~dp0." --exec ./server 15771
