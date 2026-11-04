@echo off
cd /d "%~dp0Bai2" || exit /b 1
if not exist "server.exe" (
  echo Thieu server.exe. Hay bien dich Bai2 truoc.
  pause
  exit /b 1
)
if not exist "client.exe" (
  echo Thieu client.exe. Hay bien dich Bai2 truoc.
  pause
  exit /b 1
)
start "LE QUANG LOI 20235767 - HW4 BAI2 SERVER" /D "%CD%" cmd /k "server.exe 15652"
timeout /t 1 /nobreak >NUL
echo LE QUANG LOI - 20235767 - HW4 BAI2 CLIENT
echo Nhap duong dan file mau:
echo "%~dp0mau_LeQuangLoi_20235767.txt"
echo Nhap lai duong dan de thu loi trung ten. Thu mot duong dan khong co that.
echo Nhan Enter tai dong rong de thoat client.
client.exe 127.0.0.1 15652
echo Chup ca hai cua so client va server. Dong cua so server khi xong.
pause
