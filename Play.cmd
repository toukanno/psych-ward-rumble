@echo off
setlocal
set "UE=C:\Program Files\Epic Games\UE_5.8\Engine"
if not exist "%~dp0Binaries\Win64\UnrealEditor-Ward.dll" call "%~dp0Build.cmd"
if errorlevel 1 (pause & exit /b 1)
start "" "%UE%\Binaries\Win64\UnrealEditor.exe" "%~dp0Ward.uproject" -game -nosplash -windowed -ResX=1600 -ResY=900 -d3d11
