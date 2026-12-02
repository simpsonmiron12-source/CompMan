@echo off
REM Uploads your latest code to GitHub and starts a cloud build (macOS + Windows + Linux).
REM   cloud-build.bat [all|universal|apple-silicon|intel]   - which Mac version(s) to make
setlocal EnableExtensions
cd /d "%~dp0.."

where gh >nul 2>nul || (echo [X] GitHub CLI not found - run "Connect GitHub" first. & exit /b 1)
gh auth status >nul 2>nul || (echo [X] Not logged in to GitHub - click "1. Connect GitHub" first. & exit /b 1)

call "%~dp0cloud-connect.bat"
if errorlevel 1 exit /b 1
echo.
call "%~dp0cloud-start.bat" %1
if errorlevel 1 exit /b 1

echo.
echo The Mac build takes about 10-20 minutes. Use "Check cloud status", then "Download builds".
exit /b 0
