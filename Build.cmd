@echo off
setlocal
set "UE="
for /f "delims=" %%i in ('py -3.10 "%~dp0Tools\EnginePath.py"') do set "UE=%%i"
if not defined UE exit /b 1
call "%UE%\Build\BatchFiles\Build.bat" WardEditor Win64 Development -Project="%~dp0Ward.uproject" -WaitMutex -MaxParallelActions=4
if errorlevel 1 exit /b 1
if not exist "%~dp0Content\Real\M_Portrait5.uasset" (
 "%UE%\Binaries\Win64\UnrealEditor-Cmd.exe" "%~dp0Ward.uproject" -run=pythonscript -script="%~dp0Tools\Surfaces.py" -nullrhi -unattended -nosplash -nop4 -stdout
 if errorlevel 1 exit /b 1
)
if not exist "%~dp0Content\Real\MisakiBob.uasset" (
 "%UE%\Binaries\Win64\UnrealEditor-Cmd.exe" "%~dp0Ward.uproject" -run=pythonscript -script="%~dp0Tools\BakeFaces.py" -nullrhi -unattended -nosplash -nop4 -stdout
 if errorlevel 1 exit /b 1
 py -3.10 "%~dp0Tools\Expressions.py"
 if errorlevel 1 exit /b 1
)
