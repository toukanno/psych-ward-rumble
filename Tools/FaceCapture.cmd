@echo off
setlocal
cd /d "%~dp0"
if not "%~1"=="" goto setup
echo Start local webcam tracking? No video is saved. Close Ward to stop.
choice /c YN /n /m "Y to start, N to cancel "
if errorlevel 2 exit /b
:setup
set "PY=%~dp0FaceEnv\Scripts\python.exe"
if exist "%~dp0FaceEnv\ready.txt" goto play
echo Installing local face tracking tools for Python 3.10...
py -3.10 -m venv FaceEnv
if errorlevel 1 goto fail
"%PY%" -m pip install mediapipe==0.10.21 numpy==1.26.4 opencv-contrib-python==4.11.0.86
if errorlevel 1 goto fail
echo OK>FaceEnv\ready.txt
:play
if not "%~1"=="" goto video
"%PY%" FaceTrack.py --camera --game Ward.exe
if errorlevel 1 goto fail
exit /b
:video
"%PY%" FaceTrack.py --video "%~f1" --game Ward.exe
if errorlevel 1 goto fail
exit /b
:fail
echo Check Python 3.10, camera permissions or the selected video.
pause
exit /b 1
