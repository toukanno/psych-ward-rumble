@echo off
setlocal
cd /d "%~dp0"
py -3.10 Tools\Release.py --cloud
if errorlevel 1 (
 echo Release stopped. See Dist\ReleaseStatus.txt for details.
 pause
 exit /b 1
)
echo Verified: See Dist\ReleaseStatus.txt for the engine-specific archive name.
