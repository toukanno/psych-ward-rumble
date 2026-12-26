@echo off
setlocal
cd /d "%~dp0"
py -3.10 -B Tools\Release.py --steam
if errorlevel 1 (
 echo Steam candidate not verified. Inspect Dist\ReleaseStatus59.txt and Saved\Release logs.
 exit /b 1
)
echo Automated candidate created under Dist\SteamCandidates.
echo Complete ManualChecks.json, including clean install, rights and Steam private testing.
echo This script never uploads, sets a live branch, or publishes.
