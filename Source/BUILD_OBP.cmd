@echo off
setlocal EnableExtensions
cd /d "%~dp0"

where cmake >nul 2>nul
if errorlevel 1 (
    echo ERROR: CMake is not available in PATH.
    exit /b 1
)

set "OBP_PLATFORM=%~1"
if "%OBP_PLATFORM%"=="" set "OBP_PLATFORM=x64"
set "OBP_CONFIG=%~2"
if "%OBP_CONFIG%"=="" set "OBP_CONFIG=Release"
set "OBP_CLEAN=%~3"

if /I "%OBP_PLATFORM%"=="Win32" (
    set "OBP_CMAKE_PLATFORM=Win32"
    set "OBP_ARCH=x86"
    set "OBP_BUILD=%CD%\build\engine-vs2022-x86"
    set "OBP_TARGETS=openbattlefrontproject openbattlefrontprojectded jampgamex86 cgamex86 uix86 rd-vanilla_x86 rd-rend2_x86"
) else if /I "%OBP_PLATFORM%"=="x86" (
    set "OBP_CMAKE_PLATFORM=Win32"
    set "OBP_ARCH=x86"
    set "OBP_BUILD=%CD%\build\engine-vs2022-x86"
    set "OBP_TARGETS=openbattlefrontproject openbattlefrontprojectded jampgamex86 cgamex86 uix86 rd-vanilla_x86 rd-rend2_x86"
) else if /I "%OBP_PLATFORM%"=="x64" (
    set "OBP_CMAKE_PLATFORM=x64"
    set "OBP_ARCH=x64"
    set "OBP_BUILD=%CD%\build\engine-vs2022-x64"
    set "OBP_TARGETS=openbattlefrontproject openbattlefrontprojectded jampgamex86_64 cgamex86_64 uix86_64 rd-vanilla_x86_64 rd-rend2_x86_64"
) else (
    echo Usage: %~nx0 [Win32^|x64] [Debug^|Release] [--clean]
    exit /b 1
)

if /I not "%OBP_CONFIG%"=="Debug" if /I not "%OBP_CONFIG%"=="Release" (
    echo Usage: %~nx0 [Win32^|x64] [Debug^|Release] [--clean]
    exit /b 1
)

rem Native Windows build dependencies are distributed separately from source and gameplay assets.
if not exist "lib\SDL2\lib\%OBP_ARCH%\SDL2.lib" (
    echo ERROR [DEPENDENCIES]: lib\SDL2\lib\%OBP_ARCH%\SDL2.lib is missing.
    goto :missing_deps
)
if not exist "lib\SDL2\bin\%OBP_ARCH%\SDL2.dll" (
    echo ERROR [DEPENDENCIES]: lib\SDL2\bin\%OBP_ARCH%\SDL2.dll is missing.
    goto :missing_deps
)
if /I "%OBP_ARCH%"=="x86" (
    if not exist "codemp\OpenAL32.dll" (
        echo ERROR [DEPENDENCIES]: codemp\OpenAL32.dll is missing.
        goto :missing_deps
    )
    if not exist "codemp\EaxMan.dll" (
        echo ERROR [DEPENDENCIES]: codemp\EaxMan.dll is missing.
        goto :missing_deps
    )
)

if /I "%OBP_CLEAN%"=="--clean" if exist "%OBP_BUILD%" (
    echo Removing "%OBP_BUILD%"...
    cmake -E remove_directory "%OBP_BUILD%"
    if errorlevel 1 (
        echo ERROR [CLEAN]: Could not remove the CMake build tree. Close processes holding files in it.
        exit /b 1
    )
)

set "OBP_SOURCE=%CD%"
for %%I in ("%CD%\..") do set "OBP_GAMEDATA=%%~fI"

echo Configuring Open Battlefront Project V38 %OBP_CMAKE_PLATFORM%...
cmake -S "%OBP_SOURCE%" -B "%OBP_BUILD%" -G "Visual Studio 17 2022" -A %OBP_CMAKE_PLATFORM% ^
 "-DProjectName:STRING=Open Battlefront Project" ^
 "-DOBP_GAME_DATA_DIR:PATH=%OBP_GAMEDATA%" ^
 -DBuildPortableVersion:BOOL=ON ^
 -DBuildMPEngine:BOOL=ON -DBuildMPRdVanilla:BOOL=ON -DBuildMPDed:BOOL=ON ^
 -DBuildMPGame:BOOL=ON -DBuildMPCGame:BOOL=ON -DBuildMPUI:BOOL=ON ^
 -DBuildMPRend2:BOOL=ON -DBuildSPEngine:BOOL=OFF -DBuildSPGame:BOOL=OFF ^
 -DBuildSPRdVanilla:BOOL=OFF -DBuildJK2SPEngine:BOOL=OFF ^
 -DBuildJK2SPGame:BOOL=OFF -DBuildJK2SPRdVanilla:BOOL=OFF
if errorlevel 1 (
    echo ERROR [CONFIGURE]: CMake configuration failed. Read the first CMake error above.
    exit /b 1
)

echo Building %OBP_CMAKE_PLATFORM% targets (%OBP_CONFIG%)...
cmake --build "%OBP_BUILD%" --config "%OBP_CONFIG%" --target %OBP_TARGETS%
if errorlevel 1 (
    echo ERROR [COMPILE]: CMake build failed. Read the first compiler or linker error above.
    exit /b 1
)

echo Installing SDL2 runtime...
cmake -E copy_if_different "%OBP_SOURCE%\lib\SDL2\bin\%OBP_ARCH%\SDL2.dll" "%OBP_GAMEDATA%\SDL2.dll"
if errorlevel 1 (
    echo ERROR [COPY]: Could not copy SDL2.dll into GameData.
    exit /b 1
)
if /I "%OBP_ARCH%"=="x86" (
    cmake -E copy_if_different "%OBP_SOURCE%\codemp\OpenAL32.dll" "%OBP_GAMEDATA%\OpenAL32.dll"
    if errorlevel 1 (
        echo ERROR [COPY]: Could not copy OpenAL32.dll into GameData.
        exit /b 1
    )
    cmake -E copy_if_different "%OBP_SOURCE%\codemp\EaxMan.dll" "%OBP_GAMEDATA%\EaxMan.dll"
    if errorlevel 1 (
        echo ERROR [COPY]: Could not copy EaxMan.dll into GameData.
        exit /b 1
    )
)

echo.
echo Open Battlefront Project V38 %OBP_CMAKE_PLATFORM% build completed successfully.
echo Install the separate OBP_UI.pk3 in "%OBP_GAMEDATA%\openbattlefrontproject".
echo For a packaged distribution, run STAMP_OBP_PACKAGES.cmd --gamedata "%OBP_GAMEDATA%" after both architectures are ready.
exit /b 0

:missing_deps
echo.
echo Extract OBP_BUILD_RESOURCES_ONLY_20261129.zip into GameData\Source,
echo preserving its lib\ and codemp\ subdirectories. These are build dependencies,
echo not game assets, and do NOT belong inside OBP_UI.pk3 or the source ZIP.
exit /b 1
