@echo off
chcp 65001 >nul
set PYTHONUTF8=1
cd /d "%~dp0"
echo Comparing the newest D3D11 / GL captures in GameEngine/capture ...
echo.
python compare_capture.py
echo.
echo Done. Press any key to close.
pause >nul
