@echo off
setlocal
set "UE="
for /f "delims=" %%i in ('py -3.10 "%~dp0Tools\EnginePath.py"') do set "UE=%%i"
if not defined UE exit /b 1
set "WARD_VERSION="
for /f "delims=" %%v in ('py -3.10 "%~dp0Tools\EnginePath.py" --project-version') do set "WARD_VERSION=%%v"
if not defined WARD_VERSION exit /b 1
if not defined WARD_ARCHIVE if "%WARD_VERSION%"=="5.9" set "WARD_ARCHIVE=%~dp0Dist\UE_5.9"
if not defined WARD_ARCHIVE set "WARD_ARCHIVE=%~dp0Dist"
call "%UE%\Build\BatchFiles\RunUAT.bat" BuildCookRun -project="%~dp0Ward.uproject" -platform=Win64 -clientconfig=Shipping -build -cook -stage -pak -archive -archivedirectory="%WARD_ARCHIVE%" -map=/Engine/Maps/Entry -nop4 -unattended -utf8output -nocompileeditor -nodebuginfo
if errorlevel 1 exit /b 1
copy /Y "%~dp0Tools\FaceTrack.py" "%WARD_ARCHIVE%\Windows\FaceTrack.py"
if errorlevel 1 exit /b 1
copy /Y "%~dp0Tools\FaceCapture.cmd" "%WARD_ARCHIVE%\Windows\FaceCapture.cmd"
if errorlevel 1 exit /b 1
