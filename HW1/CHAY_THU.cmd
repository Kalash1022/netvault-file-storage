@echo off
cd /d "%~dp0" || exit /b 1
echo Le Quang Loi - 20235767 - IT4062 HW1
if not exist "%~dp0account_manager.exe" (
    echo Khong tim thay account_manager.exe trong thu muc:
    echo "%~dp0"
    echo Hay giai nen TOAN BO file ZIP truoc khi chay CHAY_THU.cmd.
    pause
    exit /b 1
)
"%~dp0account_manager.exe"
pause
