@echo off
setlocal
cd /d "%~dp0"
set "CXX=%~dp0..\CarStoreReadOnlyProbe\toolchain\winlibs\mingw32\bin\i686-w64-mingw32-g++.exe"
"%CXX%" -std=c++17 -O2 -Wall -Wextra -fno-omit-frame-pointer -static -o artifacts\MustangPrefetchSelfCheck.exe MustangPrefetchSelfCheck.cpp -ladvapi32
if errorlevel 1 exit /b 1
artifacts\MustangPrefetchSelfCheck.exe "C:\Games\NFSU Graphics Menu Test\Speed.exe"
exit /b %errorlevel%
