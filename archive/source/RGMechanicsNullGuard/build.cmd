@echo off
setlocal
cd /d "%~dp0"
if not exist artifacts mkdir artifacts
set "CXX=C:\Users\PUBLIC_USER\Documents\Codex\_nfs_research\CarStoreReadOnlyProbe\toolchain\winlibs\mingw32\bin\i686-w64-mingw32-g++.exe"
if not exist "%CXX%" (
  echo Missing portable i686 MinGW-w64 compiler: %CXX%
  exit /b 1
)
"%CXX%" -std=c++17 -O2 -shared -static -Wl,--kill-at -o artifacts\RGMechanicsBinaryLookupGuard.asi RGMechanicsBinaryLookupGuard.cpp -ladvapi32
if errorlevel 1 exit /b 1
echo Built RGMechanicsBinaryLookupGuard.asi
