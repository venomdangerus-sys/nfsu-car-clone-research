@echo off
setlocal
cd /d "%~dp0"
set "CXX=%~dp0..\CarStoreReadOnlyProbe\toolchain\winlibs\mingw32\bin\i686-w64-mingw32-g++.exe"
if not exist "%CXX%" (
  echo Missing repository compiler: %CXX%
  exit /b 1
)
"%CXX%" -std=c++17 -O2 -Wall -Wextra -static -Wl,--no-insert-timestamp,--image-base,0x10000000 -o "artifacts\MustangPhysicsFormulaCheck.exe" "MustangPhysicsFormulaCheck.cpp"
if errorlevel 1 exit /b 1
echo BUILT MustangPhysicsFormulaCheck.exe
