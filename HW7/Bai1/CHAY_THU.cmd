@echo off
setlocal
cd /d "%~dp0" || exit /b 1
if not exist server (
    echo Thieu file thuc thi Linux server. Hay giai nen toan bo ZIP.
    echo Neu da co GCC/Make trong Linux: vao Bai1 va chay make.
    pause
    exit /b 1
)
if not exist client (
    echo Thieu file thuc thi Linux client. Hay giai nen toan bo ZIP.
    pause
    exit /b 1
)
echo Le Quang Loi - 20235767 - HW7 Bai 1 - TCP poll()
echo Chuong trinh chay trong WSL docker-desktop.
start "HW7 BAI1 SERVER - LE QUANG LOI 20235767" "%ComSpec%" /k call "%~dp0MO_SERVER.cmd"
timeout /t 2 /nobreak >nul
call "%~dp0MO_CLIENT.cmd"
pause
