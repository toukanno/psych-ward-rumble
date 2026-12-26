@echo off
setlocal
set "UE="
for /f "delims=" %%i in ('py -3.10 "%~dp0Tools\EnginePath.py"') do set "UE=%%i"
if not defined UE exit /b 1
call "%UE%\Build\BatchFiles\Build.bat" WardEditor Win64 Development -Project="%~dp0Ward.uproject" -WaitMutex -MaxParallelActions=4
if errorlevel 1 exit /b 1
set "WARD_REFRESH="
if not exist "%~dp0Content\WardData\Head.bin" set "WARD_REFRESH=1"
if not exist "%~dp0Content\WardData\Bind.bin" set "WARD_REFRESH=1"
if not exist "%~dp0Content\Real\WardDNA.uasset" set "WARD_REFRESH=1"
for %%i in (0 1 2 3 4 5 6 8 9) do if not exist "%~dp0Content\Real\Scan%%i.uasset" set "WARD_REFRESH=1"
for %%i in (0 1 2 3 4 5) do if not exist "%~dp0Content\Real\M_WardFaceSeamV1_%%i.uasset" set "WARD_REFRESH=1"
for %%i in (0 1 2) do if not exist "%~dp0Content\Real\M_Neck%%i.uasset" set "WARD_REFRESH=1"
for %%i in (0 1 2 3 4 5 6 8 9) do if not exist "%~dp0Content\Real\M_Scan%%i.uasset" set "WARD_REFRESH=1"
if not exist "%~dp0Content\Real\M_Cornea.uasset" set "WARD_REFRESH=1"
rem Check existing character materials in place without rewriting the head or source assets.
set "WARD_MATERIAL_CHECK="
rem On an existing project only add missing fallback materials, preserving the cached head and scans.
if not defined WARD_REFRESH (
 for %%i in (0 1 2) do if not exist "%~dp0Content\Real\M_WardFallbackV1_%%i.uasset" (
  set "WARD_MATERIAL_CHECK=fallback"
  set "WARD_REFRESH=1"
 )
)
if not defined WARD_REFRESH (
 py -3.10 "%~dp0Tools\Surfaces.py" --check
 if errorlevel 1 (
  set "WARD_MATERIAL_CHECK=1"
  set "WARD_REFRESH=1"
 )
)
if defined WARD_REFRESH (
 "%UE%\Binaries\Win64\UnrealEditor-Cmd.exe" "%~dp0Ward.uproject" -run=pythonscript -script="%~dp0Tools\Surfaces.py" -nullrhi -unattended -nosplash -nop4 -stdout
 if errorlevel 1 exit /b 1
 set "WARD_MATERIAL_CHECK="
 py -3.10 "%~dp0Tools\Surfaces.py" --check
 if errorlevel 1 exit /b 1
)
for %%i in (0 1 2 3 4 5) do if not exist "%~dp0Content\Real\M_WardFaceSeamV1_%%i.uasset" exit /b 1
for %%i in (0 1 2) do if not exist "%~dp0Content\Real\M_Neck%%i.uasset" exit /b 1
for %%i in (0 1 2) do if not exist "%~dp0Content\Real\M_WardFallbackV1_%%i.uasset" exit /b 1
for %%i in (0 1 2 3 4 5 6 8 9) do if not exist "%~dp0Content\Real\M_Scan%%i.uasset" exit /b 1
if not exist "%~dp0Content\Real\M_Cornea.uasset" exit /b 1
rem Import only the new portraits and create their missing materials. Keep existing head and scan assets intact.
py -3.10 "%~dp0Tools\Women.py" --check
if errorlevel 1 (
 "%UE%\Binaries\Win64\UnrealEditor-Cmd.exe" "%~dp0Ward.uproject" -run=pythonscript -script="%~dp0Tools\Women.py" -nullrhi -unattended -nosplash -nop4 -stdout
 if errorlevel 1 exit /b 1
 py -3.10 "%~dp0Tools\Women.py" --check
 if errorlevel 1 exit /b 1
)
rem Check generated instance shaders without rebuilding the head, scans or portrait materials.
py -3.10 "%~dp0Tools\Atmosphere.py" --check
if errorlevel 1 (
 "%UE%\Binaries\Win64\UnrealEditor-Cmd.exe" "%~dp0Ward.uproject" -run=pythonscript -script="%~dp0Tools\Atmosphere.py" -nullrhi -unattended -nosplash -nop4 -stdout
 if errorlevel 1 exit /b 1
 py -3.10 "%~dp0Tools\Atmosphere.py" --check
 if errorlevel 1 exit /b 1
)
for %%i in (Glass Droplet Curtain Wear Instanced) do if not exist "%~dp0Content\Real\M_Ward%%iV1.uasset" exit /b 1
if not exist "%~dp0Content\Real\WardWear.uasset" exit /b 1
if not exist "%~dp0Content\WardData\Head.bin" exit /b 1
if not exist "%~dp0Content\WardData\Bind.bin" exit /b 1
if not exist "%~dp0Content\Real\WardDNA.uasset" exit /b 1
rem Keep the old hairstyles intact. Only build missing versioned assets.
set "WARD_GROOM="
for %%i in (0 1 2 3 4 5 6) do (
 if not exist "%~dp0Content\Real\WardGroomV2_%%i.uasset" set "WARD_GROOM=1"
 if not exist "%~dp0Content\Real\M_WardFibreV2_%%i.uasset" set "WARD_GROOM=1"
)
if defined WARD_GROOM (
 "%UE%\Binaries\Win64\UnrealEditor-Cmd.exe" "%~dp0Ward.uproject" -run=pythonscript -script="%~dp0Tools\Groom.py" -nullrhi -unattended -nosplash -nop4 -stdout
 if errorlevel 1 exit /b 1
)
for %%i in (0 1 2 3 4 5 6) do (
 if not exist "%~dp0Content\Real\WardGroomV2_%%i.uasset" exit /b 1
 if not exist "%~dp0Content\Real\M_WardFibreV2_%%i.uasset" exit /b 1
)
rem Verify each existing cast member's local correction file before reuse.
py -3.10 "%~dp0Tools\Expressions.py" --check
if errorlevel 1 (
 "%UE%\Binaries\Win64\UnrealEditor-Cmd.exe" "%~dp0Ward.uproject" -run=pythonscript -script="%~dp0Tools\BakeFaces.py" -nullrhi -unattended -nosplash -nop4 -stdout
 if errorlevel 1 exit /b 1
 py -3.10 "%~dp0Tools\Expressions.py"
 if errorlevel 1 exit /b 1
 py -3.10 "%~dp0Tools\Expressions.py" --check
 if errorlevel 1 exit /b 1
)
