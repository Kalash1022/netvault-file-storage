@echo off
cd /d "%~dp0Bai1" || exit /b 1
if not exist "server.exe" (
  echo Thieu server.exe. Hay bien dich Bai1 truoc.
  pause
  exit /b 1
)
if not exist "client.exe" (
  echo Thieu client.exe. Hay bien dich Bai1 truoc.
  pause
  exit /b 1
)
start "LE QUANG LOI 20235767 - HW4 BAI1 SERVER" /D "%CD%" cmd /k "server.exe 15651"
timeout /t 1 /nobreak >NUL
echo LE QUANG LOI - 20235767 - HW4 BAI1 CLIENT
echo Nhap: 1a2b3cd, LeQuangLoi20235767, 123, abcd, Ab15CD$
echo Nhan Enter tai dong rong de thoat client.
client.exe 127.0.0.1 15651
echo Chup ca hai cua so client va server. Dong cua so server khi xong.
pause
