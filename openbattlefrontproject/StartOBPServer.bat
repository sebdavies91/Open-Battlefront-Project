@echo off
setlocal
cd /d "%~dp0"

if not exist "openbattlefrontprojectded.exe" (
    echo ERROR: openbattlefrontprojectded.exe was not found in:
    echo %CD%
    pause
    exit /b 1
)

if not exist "openbattlefrontproject\OBPServer_fixed.cfg" (
    echo ERROR: openbattlefrontproject\OBPServer_fixed.cfg was not found.
    echo Copy OBPServer_fixed.cfg into the openbattlefrontproject folder.
    pause
    exit /b 1
)

echo Starting Open Battlefront Project dedicated server on UDP port 29071...
echo The client can connect with: connect 127.0.0.1:29071
echo.

openbattlefrontprojectded.exe ^
 +set fs_game openbattlefrontproject ^
 +set dedicated 2 ^
 +set net_ip 0.0.0.0 ^
 +set net_port 29071 ^
 +exec OBPServer_fixed.cfg

endlocal
