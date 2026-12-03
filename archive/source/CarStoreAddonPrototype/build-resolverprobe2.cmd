@echo off
setlocal
set "CXX=C:\Users\PUBLIC_PROFILE\Documents\Codex\_nfs_research\CarStoreReadOnlyProbe\toolchain\winlibs\mingw32\bin\i686-w64-mingw32-g++.exe"
if not exist "%CXX%" (
  echo Missing portable i686 MinGW-w64 compiler: %CXX%
  exit /b 1
)
"%CXX%" -std=c++17 -O2 -shared -static -Wl,--kill-at -o CarStoreAddonPrototype.resolverprobe2.asi CarStoreAddonPrototype.resolverprobe2.cpp -ladvapi32
if errorlevel 1 exit /b 1
echo Built CarStoreAddonPrototype.resolverprobe2.asi

