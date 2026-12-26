@echo off
setlocal
set "UE="
for /f "delims=" %%i in ('py -3.10 "%~dp0Tools\EnginePath.py"') do set "UE=%%i"
if not defined UE exit /b 1
set "WARD_ENGINE=%UE%"
set "WARD_EPIC_RIG="
set "WARD_LOCAL_CAST=1"
if /i "%~1"=="cloud" set "WARD_EPIC_RIG=1"
"%UE%\Binaries\Win64\UnrealEditor-Cmd.exe" "%~dp0Ward.uproject" -ExecutePythonScript="%~dp0Tools\AutoRig.py" -nullrhi -unattended -nosplash -nop4 -stdout
if errorlevel 1 exit /b 1
if /i "%~1"=="cloud" py -3.10 "%~dp0Tools\Release.py" --rebuild-cast
