@echo off
cd /d "%~dp0.."
if /i "%~1"=="update" (
    git pull --ff-only
    if errorlevel 1 exit /b 1
)
python server/server.py
