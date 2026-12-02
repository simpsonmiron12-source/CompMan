@echo off
REM Downloads the newest successful cloud build into dist\Cloud and unzips it.
setlocal EnableExtensions
cd /d "%~dp0.."
where gh >nul 2>nul || (echo [X] GitHub CLI not found - run "Connect GitHub" first. & exit /b 1)

set "RUN="
for /f "delims=" %%i in ('gh run list --workflow build.yml --status success --limit 1 --json databaseId --jq ".[0].databaseId"') do set "RUN=%%i"
if not defined RUN (
    echo [X] No finished successful cloud build yet. Check status and try again in a few minutes.
    exit /b 1
)

echo Downloading build #%RUN% ...
if exist dist\Cloud rmdir /s /q dist\Cloud
mkdir dist\Cloud
gh run download %RUN% -D dist\Cloud
if errorlevel 1 (echo [X] Download failed. & exit /b 1)

echo Unpacking the Windows build...
if exist "dist\Cloud\CompMan-Windows\CompMan-Windows.zip" powershell -NoProfile -Command "Expand-Archive -LiteralPath 'dist\Cloud\CompMan-Windows\CompMan-Windows.zip' -DestinationPath 'dist\Cloud\CompMan-Windows' -Force"
REM The Mac zip is left zipped on purpose: unzipping Mac plugins on Windows breaks them.

echo.
echo ============================================================
echo   Downloaded to dist\Cloud
echo.
echo   MAC  (copy to the Mac, open there - not on Windows):
echo     Installers: dist\Cloud\CompMan-Installer-macOS\CompMan-x.x.x-macOS-Universal.pkg
echo                                                   ...-AppleSilicon.pkg / ...-Intel.pkg
echo     Zips:       dist\Cloud\CompMan-macOS\CompMan-macOS-Universal.zip  (and AppleSilicon / Intel)
echo     HOW TO INSTALL (not Apple-verified yet): "INSTALL ON MAC - READ ME FIRST.txt" in the same folders
echo.
echo   WINDOWS:
echo     Installer:  dist\Cloud\CompMan-Installer-Windows\CompMan-x.x.x-Windows-Setup.exe
echo     Plugin:     dist\Cloud\CompMan-Windows\
echo ============================================================
start "" explorer "dist\Cloud"
exit /b 0
