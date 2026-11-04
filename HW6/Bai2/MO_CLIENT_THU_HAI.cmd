@echo off
cd /d "%~dp0" || exit /b 1
client.exe 127.0.0.1 15762
pause
