@echo off
setlocal
cd /d "%~dp0"

if not exist "openbattlefrontproject.exe" (
    echo ERROR: openbattlefrontproject.exe was not found in:
    echo %CD%
    pause
    exit /b 1
)

echo Connecting to the local OBP dedicated server on UDP port 29071...
openbattlefrontproject.exe ^
 +set fs_game openbattlefrontproject ^
 +connect 127.0.0.1:29071

endlocal
