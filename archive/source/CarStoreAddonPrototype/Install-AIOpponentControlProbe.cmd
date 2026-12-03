@echo off
setlocal
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Install-AIOpponentControlProbe.ps1"
if errorlevel 1 (
  echo.
  echo Installation stopped. Read the message above; no game files were changed unless verification completed.
)
echo.
pause
