@echo off
setlocal
node "%~dp0AutoDonorPlanner.mjs" %*
exit /b %ERRORLEVEL%
