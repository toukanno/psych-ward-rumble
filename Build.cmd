@echo off
setlocal
where.exe py.exe >nul 2>&1
if errorlevel 1 if exist "%LocalAppData%\Programs\Python\Launcher\py.exe" set "PATH=%LocalAppData%\Programs\Python\Launcher;%PATH%"
set "WARD_PROFILE_TEXTURES=WardMenV1 WardMenV2 WardWomenV1"
for %%i in (%WARD_PROFILE_TEXTURES%) do if not exist "%~dp0Art\%%i.png" (
 echo Missing source image Art\%%i.png
 exit /b 1
)
set "UE="
for /f "delims=" %%i in ('py -3.10 "%~dp0Tools\EnginePath.py"') do set "UE=%%i"
if not defined UE exit /b 1
call "%UE%\Build\BatchFiles\Build.bat" WardEditor Win64 Development -Project="%~dp0Ward.uproject" -WaitMutex -MaxParallelActions=4
if errorlevel 1 exit /b 1
set "WARD_REFRESH="
set "WARD_SCANS=0 1 2 3 4 5 6 8 9"
set "WARD_COLLARS=M_WardCollarV2_0 M_WardCollarV2_1 M_WardCollarV2_2"
set "WARD_FALLBACK_MATERIALS=M_WardWomenBodyV1_0 M_WardWomenBodyV1_1 M_WardWomenBodyV1_2"
set "WARD_FACE_TEXTURES=T_SkinMicroNormal T_Iris001_01_D T_EyeSclera_D"
set "WARD_PORTRAITS=M_Cornea_V2 Hair0_V2 Hair1_V2 Hair2_V2 Hair3_V2 Hair4_V2 Hair6_V2 MisakiBob_V2 M_Fibre0_V2 M_Fibre1_V2 M_Fibre2_V2 M_Fibre3_V2 M_Fibre4_V2 M_Fibre5_V2"
set "WARD_SCENE_MATERIALS=M_WardInstancedV1 M_WardGlassV1 M_WardDropletV2 M_WardCurtainV1 M_WardWearV1"
for %%i in (WardDNA M_Neck0 M_Neck1 M_Neck2 %WARD_COLLARS% %WARD_FACE_TEXTURES% %WARD_PORTRAITS% %WARD_SCENE_MATERIALS% %WARD_PROFILE_TEXTURES%) do if not exist "%~dp0Content\Real\%%i.uasset" set "WARD_REFRESH=1"
if not exist "%~dp0Content\WardData\Head.bin" set "WARD_REFRESH=1"
if not exist "%~dp0Content\WardData\Bind.bin" set "WARD_REFRESH=1"
for %%i in (%WARD_SCANS%) do if not exist "%~dp0Content\Real\Scan%%i.uasset" set "WARD_REFRESH=1"
for %%i in (%WARD_SCANS%) do if not exist "%~dp0Content\Real\M_Scan%%i.uasset" set "WARD_REFRESH=1"
for %%i in (0 1 2 3 4 5) do if not exist "%~dp0Content\Real\M_WardFaceSeamV4_%%i.uasset" set "WARD_REFRESH=1"
if not exist "%~dp0Content\Real\WardWear.uasset" set "WARD_REFRESH=1"
if defined WARD_REFRESH (
 "%UE%\Binaries\Win64\UnrealEditor-Cmd.exe" "%~dp0Ward.uproject" -run=pythonscript -script="%~dp0Tools\Surfaces.py" -AllowCommandletRendering -RenderOffscreen -unattended -nosplash -nop4 -stdout
 if errorlevel 1 exit /b 1
)
for %%i in (WardDNA M_Neck0 M_Neck1 M_Neck2 %WARD_COLLARS% %WARD_FACE_TEXTURES% %WARD_PORTRAITS% %WARD_SCENE_MATERIALS% %WARD_PROFILE_TEXTURES% WardWear) do if not exist "%~dp0Content\Real\%%i.uasset" exit /b 1
for %%i in (%WARD_SCANS%) do if not exist "%~dp0Content\Real\Scan%%i.uasset" exit /b 1
for %%i in (%WARD_SCANS%) do if not exist "%~dp0Content\Real\M_Scan%%i.uasset" exit /b 1
for %%i in (0 1 2 3 4 5) do if not exist "%~dp0Content\Real\M_WardFaceSeamV4_%%i.uasset" exit /b 1
if not exist "%~dp0Content\WardData\Head.bin" exit /b 1
if not exist "%~dp0Content\WardData\Bind.bin" exit /b 1
set "WARD_FALLBACK="
for %%i in (%WARD_FALLBACK_MATERIALS%) do if not exist "%~dp0Content\Real\%%i.uasset" set "WARD_FALLBACK=1"
if defined WARD_FALLBACK (
 "%UE%\Binaries\Win64\UnrealEditor-Cmd.exe" "%~dp0Ward.uproject" -run=pythonscript -script="%~dp0Tools\Women.py" -AllowCommandletRendering -RenderOffscreen -unattended -nosplash -nop4 -stdout
 if errorlevel 1 exit /b 1
)
for %%i in (%WARD_FALLBACK_MATERIALS%) do if not exist "%~dp0Content\Real\%%i.uasset" exit /b 1
set "WARD_BAKE="
for %%i in (0 1 2 3 4 5) do if exist "%~dp0Content\Real\WardCast%%i_Head.uasset" if not exist "%~dp0Content\WardData\Corrections%%i.bin" set "WARD_BAKE=1"
if defined WARD_BAKE (
 "%UE%\Binaries\Win64\UnrealEditor-Cmd.exe" "%~dp0Ward.uproject" -run=pythonscript -script="%~dp0Tools\BakeFaces.py" -nullrhi -unattended -nosplash -nop4 -stdout
 if errorlevel 1 exit /b 1
 py -3.10 "%~dp0Tools\Expressions.py"
 if errorlevel 1 exit /b 1
)
exit /b 0
