@echo off
setlocal
if not defined UE_ROOT set "UE_ROOT=%USERPROFILE%\Epic Games\UE_5.9"
cd /d "%~dp0"
set "RUNTIME=node.exe"
if exist "%USERPROFILE%\.cache\codex-runtimes\codex-primary-runtime\dependencies\node\bin\node.exe" set "RUNTIME=%USERPROFILE%\.cache\codex-runtimes\codex-primary-runtime\dependencies\node\bin\node.exe"
"%RUNTIME%" PlayerWorkbench\tools\trials.mjs
if errorlevel 1 (
    pause
    exit /b 1
)
echo 1  Standard / Heavy - attachments
echo 2  SKS - Walnut / Advanced
echo 3  M249 box / AWM - iron sights
echo 4  M249 magazine / AWM - optics
echo 5  Standard / Heavy - iron sights
choice /C 12345 /N /M "Loadout: "
if errorlevel 5 (set "KIT=Factory") else if errorlevel 4 (set "KIT=Optics") else if errorlevel 3 (set "KIT=Support") else if errorlevel 2 (set "KIT=SKS") else (set "KIT=Rifles")
start "" "%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0Arena.uproject" /Game/FPS/Maps/L_TrainingRange -game -DisablePlugins=AndroidFileServer -NoSaveConfig -windowed -ResX=1600 -ResY=900 "-PlayerEquipment=%~dp0Saved\Trials\%KIT%.json"
