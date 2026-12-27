@echo off
title BeepFP Installer for Kenshi
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0install.ps1" %*
echo.
if errorlevel 1 (
    echo [BeepFP] Setup did not complete. See the message above.
)
pause
