@echo off
rem Starts the standalone game. Rebuild it with game\Denmark\package.bat
title Denmark
if not exist "%~dp0build\Windows\Denmark.exe" (echo The game has not been built yet. & pause & exit /b 1)
echo.
echo   Starting Denmark... Please start it only once.
start "" "%~dp0build\Windows\Denmark.exe" -fullscreen
timeout /t 8 /nobreak >nul
