@echo off
setlocal
cd /d "%~dp0"
title NETVAULT - INTEGRATION TESTS
set PYTHONIOENCODING=utf-8
py tests\integration.py --wsl
echo.
echo Ket qua chi tiet nam trong test-results\latest.json
pause
