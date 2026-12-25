@echo off
set "UE=C:\Program Files\Epic Games\UE_5.8\Engine"
call "%UE%\Build\BatchFiles\Build.bat" WardEditor Win64 Development -Project="%~dp0Ward.uproject" -WaitMutex -MaxParallelActions=4
if errorlevel 1 exit /b 1
if not exist "%~dp0Content\Real\M_Portrait5.uasset" (
 "%UE%\Binaries\Win64\UnrealEditor-Cmd.exe" "%~dp0Ward.uproject" -run=pythonscript -script="%~dp0Tools\Surfaces.py" -nullrhi -unattended -nosplash -nop4 -stdout
 if errorlevel 1 exit /b 1
)
