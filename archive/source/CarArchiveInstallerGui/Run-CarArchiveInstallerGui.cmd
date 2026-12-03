@echo off
rem Launches the GUI via the project's portable .NET 3.1 toolchain, since
rem this machine only has .NET 8 installed system-wide (the plain .exe's
rem own apphost only looks in system install locations and fails with
rem "You must install or update .NET to run this application").
set "DOTNET=C:\Users\PUBLIC_USER\Documents\Codex\_nfs_research\dotnet-x86\dotnet.exe"
if not exist "%DOTNET%" (
  echo Missing portable dotnet: %DOTNET%
  pause
  exit /b 1
)
start "" "%DOTNET%" exec "%~dp0bin\Release\netcoreapp3.1\CarArchiveInstallerGui.dll"
