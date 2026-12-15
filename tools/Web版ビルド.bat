@echo off
chcp 65001 >nul
set PYTHONUTF8=1
cd /d "%~dp0"
echo Building the web version (x64/Web) ...
echo.
python web_build.py %*
echo.
echo Done. Press any key to close.
pause >nul
