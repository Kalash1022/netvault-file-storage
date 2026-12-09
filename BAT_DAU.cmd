@echo off
setlocal
cd /d "%~dp0"
title NETVAULT - START
py scripts\launch.py
if errorlevel 1 pause
