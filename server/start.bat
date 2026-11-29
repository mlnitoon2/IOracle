@echo off
cd /d "%~dp0"
if /i "%~1"=="update" (
    git rev-parse --is-inside-work-tree >nul 2>&1
    if errorlevel 1 (
        echo This standalone copy is not a Git checkout. Download updated server files and keep your database.
        exit /b 1
    )
    git pull --ff-only
    if errorlevel 1 exit /b 1
)
python server.py
