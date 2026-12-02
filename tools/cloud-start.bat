@echo off
REM Starts a cloud build of what's on GitHub.   cloud-start.bat [all|universal|apple-silicon|intel]
setlocal EnableExtensions
cd /d "%~dp0.."
set "MACV=%~1"
if "%MACV%"=="" set "MACV=all"
for /f "delims=" %%b in ('git rev-parse --abbrev-ref HEAD 2^>nul') do set "BRANCH=%%b"
if not defined BRANCH set "BRANCH=main"

echo Starting the cloud build (Mac versions: %MACV%) ...
set /a TRY=0
:again
gh workflow run build.yml --ref %BRANCH% -f mac_versions=%MACV% >nul 2>nul
if not errorlevel 1 goto :started
set /a TRY+=1
REM GitHub needs a few seconds to see a freshly uploaded workflow file
if %TRY% lss 4 (ping -n 6 127.0.0.1 >nul & goto :again)
gh workflow run build.yml --ref %BRANCH%
if errorlevel 1 (echo [X] Could not start the cloud build. & exit /b 1)
:started
echo [OK] Cloud build started.
echo Waiting for GitHub to register the run...
ping -n 8 127.0.0.1 >nul
gh run list --workflow build.yml --limit 3
exit /b 0
