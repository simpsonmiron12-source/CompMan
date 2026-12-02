@echo off
REM Double-click this file to open the CompMan Builder window.
start "" powershell.exe -NoProfile -STA -ExecutionPolicy Bypass -WindowStyle Hidden -File "%~dp0tools\CompManBuilder.ps1"
