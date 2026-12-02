@echo off
REM Builds dist\Installers\CompMan-<version>-Windows-Setup.exe (needs Inno Setup 6, free).
setlocal EnableExtensions
cd /d "%~dp0.."

if not exist "dist\Windows\CompMan.vst3" (
    echo [X] Build Windows first - dist\Windows\CompMan.vst3 is missing.
    exit /b 1
)

set "ISCC="
for %%p in ("%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe" "%ProgramFiles%\Inno Setup 6\ISCC.exe" "%LocalAppData%\Programs\Inno Setup 6\ISCC.exe") do (
    if exist %%p set "ISCC=%%~p"
)
if not defined ISCC (
    where iscc >nul 2>nul && set "ISCC=iscc"
)
if not defined ISCC (
    echo [X] Inno Setup 6 not found. Install it free from https://jrsoftware.org/isdl.php
    echo     then click "Build Windows installer" again.
    exit /b 1
)

set "VERSION="
for /f "tokens=4 delims=( " %%v in ('findstr /r /c:"^project(CompMan VERSION" CMakeLists.txt') do set "VERSION=%%v"
if not defined VERSION set "VERSION=0.0.0"

echo Building installer for CompMan %VERSION% ...
"%ISCC%" /Q /DAppVersion=%VERSION% "/DSourceDir=%CD%\dist\Windows" "/DOutputDir=%CD%\dist\Installers" "installer\windows\CompMan.iss"
if errorlevel 1 (
    echo [X] Installer build failed - see the messages above.
    exit /b 1
)
echo.
echo [OK] dist\Installers\CompMan-%VERSION%-Windows-Setup.exe
exit /b 0
