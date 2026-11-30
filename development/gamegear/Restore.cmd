@echo off
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File "%~dp0Install-GameGearCatalog.ps1" -Action Restore %*
set "catalog_status=%errorlevel%"
pause
exit /b %catalog_status%
