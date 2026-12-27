@echo off
title BeepFP Uninstaller for Kenshi
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0install.ps1" -Uninstall %*
echo.
if errorlevel 1 (
    echo [BeepFP] Uninstall did not complete. See the message above.
)
pause
