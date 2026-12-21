@echo off
setlocal
title Battle Legends Studio
powershell.exe -NoLogo -NoProfile -File "%~dp0Studio\toggle.ps1"
if errorlevel 1 (
    pause
    exit /b 1
)
exit /b 0
