@echo off
setlocal
cd /d "%~dp0"
wsl.exe -d Ubuntu -- bash ./Creeaza-update-linux.sh %*
set "result=%errorlevel%"
if not "%result%"=="0" echo Linux build failed. Check the messages above.
if /i not "%~1"=="--batch" pause
exit /b %result%
