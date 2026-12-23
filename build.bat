@echo off
setlocal
rem Builds and tests FightClub.asi, then packs dist\WagerFightClub.zip. Needs Visual Studio with the C++ tools,
rem CMake and Ninja (both come with Visual Studio's "C++ CMake tools"). Run from any prompt.
cd /d "%~dp0"

where cl >nul 2>nul
if not errorlevel 1 goto :build

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto :novs
set "VSDIR="
for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
if not defined VSDIR goto :novs
call "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" || goto :fail

:build
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release || goto :fail
cmake --build build || goto :fail
ctest --test-dir build --output-on-failure || goto :fail
if not exist dist mkdir dist
powershell -NoProfile -Command "Compress-Archive -Force -Path build\FightClub.asi, build\FightClub -DestinationPath dist\WagerFightClub.zip" || goto :fail
echo.
echo Done. Unzip dist\WagerFightClub.zip into your ViceHook mods folder.
exit /b 0

:novs
echo Visual Studio with the MSVC x64 tools was not found.
:fail
echo.
echo BUILD FAILED.
exit /b 1
