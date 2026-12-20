@echo off
setlocal
if not defined UE_ROOT set "UE_ROOT=%USERPROFILE%\Epic Games\UE_5.9"
start "" "%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0Arena.uproject" -game -windowed -ResX=1280 -ResY=720
