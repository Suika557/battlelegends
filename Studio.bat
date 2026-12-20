@echo off
setlocal
set "RUNTIME=node.exe"
if exist "%USERPROFILE%\.cache\codex-runtimes\codex-primary-runtime\dependencies\node\bin\node.exe" set "RUNTIME=%USERPROFILE%\.cache\codex-runtimes\codex-primary-runtime\dependencies\node\bin\node.exe"
"%RUNTIME%" "%~dp0Studio\server.mjs"
if errorlevel 1 pause
