@echo off
setlocal
cd /d "%~dp0"
py -3.10 -B Tools\Release.py --rebuild-cast --compare-rhi
if errorlevel 1 exit /b 1
echo Verified: Dist\Ward03-UE5.9-MetaHuman.zip
