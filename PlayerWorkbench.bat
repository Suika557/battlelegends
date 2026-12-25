@echo off
setlocal
title Battle Legends Player Workbench
powershell.exe -NoLogo -NoProfile -File "%~dp0PlayerWorkbench\toggle.ps1"
if errorlevel 1 (
    pause
    exit /b 1
)
exit /b 0
