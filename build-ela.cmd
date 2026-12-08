@echo off
setlocal
cd /d "%~dp0"
if not defined QT_ROOT (
    echo Set QT_ROOT to your Qt 6.6.3 MSVC x64 installation directory first.
    exit /b 1
)
where cl >nul 2>&1
if errorlevel 1 (
    echo Run this script from an x64 Native Tools Command Prompt for Visual Studio.
    exit /b 1
)
cmake --preset windows-release
if errorlevel 1 exit /b %errorlevel%
set "buildOptions="
if /i "%~1"=="--clean-first" set "buildOptions=--clean-first"
cmake --build --preset windows-release %buildOptions%
exit /b %errorlevel%
