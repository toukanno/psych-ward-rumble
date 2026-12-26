@echo off
setlocal
cd /d "%~dp0" || exit /b 1
py -3.10 -c "from PIL import Image" >nul 2>&1
if errorlevel 1 (
 echo Python 3.10 and Pillow are required. See README.md.
 echo py -3.10 -m pip install "Pillow>=10,<12"
 exit /b 1
)
call "%~dp0VerifyGraphics59.cmd"
if errorlevel 1 (
 echo Test build failed. See Saved\Graphics59\last.json and Saved\Release.
 exit /b 1
)
echo Windows test build ready for visual review. See Dist\TestBuilds.
exit /b 0
