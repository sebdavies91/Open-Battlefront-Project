@echo off
setlocal EnableExtensions DisableDelayedExpansion

if "%~1"=="" goto :usage
if not "%~2"=="" goto :usage
where cmake >nul 2>nul
if errorlevel 1 (
    echo ERROR: CMake is not available in PATH.
    exit /b 1
)

set "OBP_MEDIA_ARCHIVE=%~f1"
set "OBP_SOURCE=%~dp0"
for %%I in ("%OBP_SOURCE%..") do set "OBP_GAMEDATA=%%~fI"

cmake "-DMEDIA_ARCHIVE:FILEPATH=%OBP_MEDIA_ARCHIVE%" ^
 "-DMOD_DIR:PATH=%OBP_GAMEDATA%\openbattlefrontproject" ^
 -P "%OBP_SOURCE%cmake\InstallCampaignVideos.cmake"
if errorlevel 1 exit /b 1
exit /b 0

:usage
echo Usage: %~nx0 "path\scripts.zip"
echo Installs campaign videos into the parent GameData\openbattlefrontproject folder.
exit /b 1
