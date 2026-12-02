@echo off
REM ==========================================================================
REM  Sign in to a DIFFERENT GitHub account for the Mac cloud build.
REM  Signs out every GitHub account the builder knows, forgets the saved
REM  Git password, signs in fresh, and connects CompMan to the new account.
REM ==========================================================================
setlocal EnableExtensions
cd /d "%~dp0.."
where gh  >nul 2>nul || (echo [X] GitHub CLI not found. Install: https://cli.github.com/ & goto :end)
where git >nul 2>nul || (echo [X] Git not found. Install: https://git-scm.com/download/win & goto :end)

set "OLDUSER="
for /f "delims=" %%u in ('gh api user --jq .login 2^>nul') do set "OLDUSER=%%u"
if defined OLDUSER (echo Currently signed in as: %OLDUSER%) else (echo Not signed in.)
echo.

echo [1/4] Signing out of GitHub...
set /a TRIES=0
:logout_loop
set "U="
for /f "delims=" %%u in ('gh api user --jq .login 2^>nul') do set "U=%%u"
if not defined U goto :logged_out
gh auth logout --hostname github.com --user %U%
set /a TRIES+=1
if %TRIES% lss 6 goto :logout_loop
:logged_out
REM forget the password Windows saved for github.com (Git Credential Manager)
(echo protocol=https& echo host=github.com& echo.) | git credential reject >nul 2>nul
(echo protocol=https& echo host=github.com& echo.) | git credential-manager erase >nul 2>nul
echo [OK] Signed out.

echo.
echo [2/4] Sign in with the NEW account.
echo ------------------------------------------------------------------
echo  Your browser will open GitHub. IMPORTANT: your browser is probably
echo  still signed in to the OLD account. Before entering the code:
echo    - click your profile picture (top right) and choose "Sign out"
echo      or "Switch account", then sign in with the NEW account,
echo    - OR copy  https://github.com/login/device  into a private /
echo      InPrivate window and sign in there.
echo  Then type the one-time code shown below.
echo ------------------------------------------------------------------
pause
gh auth login --hostname github.com --web --git-protocol https
if errorlevel 1 (echo [X] Sign-in failed or was cancelled. & goto :end)
gh auth setup-git >nul 2>nul

set "NEWUSER="
for /f "delims=" %%u in ('gh api user --jq .login 2^>nul') do set "NEWUSER=%%u"
echo.
echo [OK] Signed in as: %NEWUSER%
if /i "%NEWUSER%"=="%OLDUSER%" (
    echo [!] That's the SAME account as before - the browser was still signed in to it.
    echo     Run "Switch GitHub account" again and sign out on github.com first.
    goto :end
)

echo.
echo [3/4] Pointing CompMan at %NEWUSER%/CompMan ...
git remote remove origin >nul 2>nul

echo.
echo [4/4] Uploading and starting the first cloud build...
call "%~dp0cloud-connect.bat"
if errorlevel 1 goto :end
call "%~dp0cloud-start.bat" all
echo.
echo ============================================================
echo   Done. CompMan now builds on %NEWUSER%'s GitHub.
echo   Note: signing secrets (Apple / Windows certificates) are
echo   per-repository - add them again on the new account if you use them.
echo ============================================================

:end
echo.
pause
