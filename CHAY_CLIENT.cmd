@echo off
setlocal
cd /d "%~dp0"
title NETVAULT SIMPLE - GUI CLIENT
py client\app.py
if errorlevel 1 (
    echo Can Python 3.10 tro len co Tkinter. Doc README.md.
    pause
)
