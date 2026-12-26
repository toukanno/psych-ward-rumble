@echo off
setlocal
cd /d "%~dp0" || exit /b 1
py -3.10 -B -u "%~dp0Tools\VerifyGraphics59.py" %*
exit /b %errorlevel%
