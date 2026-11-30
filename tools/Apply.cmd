@echo off
setlocal
where py >nul 2>nul
if errorlevel 1 goto python
py -3 "%~dp0apply_patch.py" %*
goto done
:python
python "%~dp0apply_patch.py" %*
:done
set "patch_status=%errorlevel%"
pause
exit /b %patch_status%
