@echo off
setlocal
set "UE=C:\Program Files\Epic Games\UE_5.8\Engine"
if not defined WARD_ARCHIVE set "WARD_ARCHIVE=%~dp0Dist"
call "%UE%\Build\BatchFiles\RunUAT.bat" BuildCookRun -project="%~dp0Ward.uproject" -platform=Win64 -clientconfig=Shipping -build -cook -stage -pak -archive -archivedirectory="%WARD_ARCHIVE%" -map=/Engine/Maps/Entry -nop4 -unattended -utf8output -nocompileeditor -nodebuginfo
if errorlevel 1 exit /b 1
copy /Y "%~dp0Tools\FaceTrack.py" "%WARD_ARCHIVE%\Windows\FaceTrack.py"
copy /Y "%~dp0Tools\FaceCapture.cmd" "%WARD_ARCHIVE%\Windows\FaceCapture.cmd"
