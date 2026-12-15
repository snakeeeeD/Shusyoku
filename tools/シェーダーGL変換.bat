@echo off
chcp 65001 >nul
set PYTHONUTF8=1
cd /d "%~dp0"
echo Converting GameEngine/Shaders/*.hlsl to GameEngine/Shaders/GL/*.glsl ...
echo.
python shader_gl.py
echo.
echo Done. Press any key to close.
pause >nul
