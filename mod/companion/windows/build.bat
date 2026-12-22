@echo off
rem For testing on Windows: builds the mod with MSYS2's MinGW and installs it
rem in Documents\Roadside Camera Mod. See build.ps1.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0build.ps1"
exit /b %ERRORLEVEL%
