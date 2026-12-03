@echo off
setlocal
cd /d "%~dp0"
set "CXX=%~dp0..\CarStoreReadOnlyProbe\toolchain\winlibs\mingw32\bin\i686-w64-mingw32-g++.exe"
if not exist "%CXX%" exit /b 1
if not exist artifacts mkdir artifacts
"%CXX%" -std=c++17 -O2 -Wall -Wextra -shared -static -Wl,--kill-at -o artifacts\AIRaceTuningRestore.asi AIRaceTuningRestore.cpp -ladvapi32
if errorlevel 1 exit /b 1
echo Built artifacts\AIRaceTuningRestore.asi
