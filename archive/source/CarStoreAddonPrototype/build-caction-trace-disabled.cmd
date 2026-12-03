@echo off
setlocal
set "CXX=C:\Users\PUBLIC_PROFILE\Documents\Codex\_nfs_research\CarStoreReadOnlyProbe\toolchain\winlibs\mingw32\bin\i686-w64-mingw32-g++.exe"
"%CXX%" -std=c++17 -O2 -shared -static -Wl,--kill-at -o CActionTraceDisabled.asi CActionTraceDisabled.cpp
if errorlevel 1 exit /b 1
echo Built inert CActionTraceDisabled.asi
