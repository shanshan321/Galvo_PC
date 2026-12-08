@echo off
setlocal
title Galvo_IDEA - Windows x64 Packaging
"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoProfile -ExecutionPolicy RemoteSigned -File "%~dp0package-windows.ps1"
set "packageStatus=%ERRORLEVEL%"
if not "%packageStatus%"=="0" echo Packaging failed with exit code %packageStatus%.
if /i not "%~1"=="--no-pause" pause
exit /b %packageStatus%
