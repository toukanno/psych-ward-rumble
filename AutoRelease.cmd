@echo off
setlocal
cd /d "%~dp0"
py -3.10 Tools\Release.py --cloud
if errorlevel 1 (
 echo Release stopped. See Dist\ReleaseStatus59.txt for details.
 pause
 exit /b 1
)
echo Verified: Dist\Ward03-UE59-MetaHuman.zip
