@echo off
setlocal EnableExtensions DisableDelayedExpansion
if "%~1"=="" goto :usage
if not "%~2"=="" goto :usage

set "OBP_SOURCE=%~dp0"
for %%I in ("%OBP_SOURCE%..") do set "OBP_GAMEDATA=%%~fI"
where py >nul 2>nul
if not errorlevel 1 (
    py -3 "%OBP_SOURCE%tools\import_outcast_support.py" "%~f1" --mod-dir "%OBP_GAMEDATA%\openbattlefrontproject"
    exit /b
)
where python >nul 2>nul
if not errorlevel 1 (
    python "%OBP_SOURCE%tools\import_outcast_support.py" "%~f1" --mod-dir "%OBP_GAMEDATA%\openbattlefrontproject"
    exit /b
)
echo ERROR: This optional original-asset importer needs Python 3.8 or later.
echo Normal OBP builds do not require this importer or Python.
exit /b 1

:usage
echo Usage: %~nx0 "path\Jedi Outcast\GameData\base"
echo Also accepts an original PK3/ZIP containing strip/*.sp or a loose strip folder.
echo Creates OBP_Outcast_Campaign_Support.pk3 in the parent GameData\openbattlefrontproject.
echo Imports only original mission text, objective-code images and opening-crawl support.
exit /b 1
