@echo off
setlocal
set "CXX=%~dp0toolchain\winlibs\mingw32\bin\i686-w64-mingw32-g++.exe"
if not exist "%CXX%" (
  echo Missing portable 32-bit MinGW-w64 compiler at:
  echo %CXX%
  exit /b 1
)
"%CXX%" -std=c++17 -O2 -shared -static -Wl,--kill-at -o CarStoreReadOnlyProbe.asi CarStoreReadOnlyProbe.cpp -ladvapi32
if errorlevel 1 exit /b 1
echo Built CarStoreReadOnlyProbe.asi
