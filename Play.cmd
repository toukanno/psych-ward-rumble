@echo off
setlocal
set "UE="
for /f "delims=" %%i in ('py -3.10 "%~dp0Tools\EnginePath.py"') do set "UE=%%i"
if not defined UE exit /b 1
set "WARD_ENGINE=%UE%"
call "%~dp0Build.cmd"
if errorlevel 1 exit /b 1
start "" "%UE%\Binaries\Win64\UnrealEditor.exe" "%~dp0Ward.uproject" -game -ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False -nosplash -windowed -ResX=1600 -ResY=900 %*
