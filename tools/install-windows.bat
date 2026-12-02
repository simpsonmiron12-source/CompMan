@echo off
REM Copies the built CompMan.vst3 into the standard Windows VST3 folder (needs admin).
setlocal EnableExtensions
cd /d "%~dp0.."

net session >nul 2>&1
if errorlevel 1 (
    echo Asking Windows for administrator permission...
    powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs -Wait"
    exit /b %errorlevel%
)

set "SRC="
if exist "dist\Windows\CompMan.vst3" set "SRC=dist\Windows\CompMan.vst3"
if not defined SRC if exist "dist\Cloud\CompMan-Windows\CompMan.vst3" set "SRC=dist\Cloud\CompMan-Windows\CompMan.vst3"
if not defined SRC (
    echo [X] No CompMan.vst3 found. Build first.
    exit /b 1
)

set "DEST=%CommonProgramFiles%\VST3\CompMan.vst3"
if exist "%DEST%" rmdir /s /q "%DEST%"
robocopy "%SRC%" "%DEST%" /E /NFL /NDL /NJH /NJS >nul
if errorlevel 8 (
    echo [X] Copy failed. Close your DAW and try again.
    exit /b 1
)
echo [OK] Installed to %DEST%
echo      Rescan plugins in your DAW (FL Studio: Options ^> Manage plugins ^> Find plugins).
exit /b 0
