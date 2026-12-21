@echo off
setlocal EnableExtensions
cd /d "%~dp0"
where py >nul 2>nul
if not errorlevel 1 (
    py -3 STAMP_OBP_PACKAGES.py %*
) else (
    python STAMP_OBP_PACKAGES.py %*
)
if errorlevel 1 (
    echo.
    echo Open Battlefront Project package stamping or verification failed.
    exit /b 1
)
echo.
echo Open Battlefront Project package stamping and verification completed successfully.
endlocal
