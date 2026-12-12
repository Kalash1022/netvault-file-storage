@echo off
setlocal
title HW8 BAI1 SERVER - LE QUANG LOI 20235767
cd /d "%~dp0" || exit /b 1
wsl.exe -d docker-desktop --cd "%~dp0." --exec ./server 15811
