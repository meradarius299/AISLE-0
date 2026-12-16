@echo off
setlocal
cd /d "%~dp0"
call :package
set "result=%errorlevel%"
if not "%result%"=="0" echo Generarea versiunii a esuat. Verifica mesajele de mai sus.
if /i not "%~1"=="--batch" pause
exit /b %result%

:package
set "vswhere=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq tokens=*" %%i in (`"%vswhere%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "aisleVS=%%i"
if not defined aisleVS (
    echo Instaleaza Visual Studio cu Desktop development with C++.
    exit /b 1
)
call "%aisleVS%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
set "cmakeTools=%aisleVS%\Common7\IDE\CommonExtensions\Microsoft\CMake"
set "PATH=%cmakeTools%\CMake\bin;%cmakeTools%\Ninja;%PATH%"
set "build=cmake-build-distribution"
cmake -S . -B "%build%" -G Ninja -DCMAKE_BUILD_TYPE=Release -DAISLE_WINDOWS_RELEASE=ON
if errorlevel 1 exit /b 1
cmake --build "%build%" --parallel 6
if errorlevel 1 exit /b 1
python tools\package_windows.py "%build%\AISLE_0.exe"
exit /b %errorlevel%
