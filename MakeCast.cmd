@echo off
setlocal
set "UE=C:\Program Files\Epic Games\UE_5.8\Engine"
set "WARD_EPIC_RIG="
set "WARD_LOCAL_CAST=1"
if /i "%~1"=="cloud" set "WARD_EPIC_RIG=1"
"%UE%\Binaries\Win64\UnrealEditor-Cmd.exe" "%~dp0Ward.uproject" -run=pythonscript -script="%~dp0Tools\AutoRig.py" -nullrhi -unattended -nosplash -nop4 -stdout
if errorlevel 1 exit /b 1
if /i "%~1"=="cloud" call "%~dp0Package.cmd"
