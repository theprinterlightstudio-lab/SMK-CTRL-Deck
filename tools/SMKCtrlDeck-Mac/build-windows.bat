@echo off
REM Build Windows Installer for SMK CTRL Deck
REM Usage: build-windows.bat [dist|dev|pack]
REM   dist = Build NSIS installer + portable (default)
REM   dev  = Just build, don't package
REM   pack = Just package, skip build

cd /d "%~dp0"

echo.
echo ==========================================
echo SMK CTRL Deck - Windows Installer Builder
echo ==========================================
echo.

REM Check for Node.js
if not exist node_modules (
    echo [*] Installing dependencies...
    call npm install
    if errorlevel 1 (
        echo [X] npm install failed
        exit /b 1
    )
    echo [OK] Dependencies installed
)

REM Determine build action
set ACTION=%1
if "%ACTION%"=="" set ACTION=dist
if "%ACTION%"=="dist" goto BUILD_AND_PACKAGE
if "%ACTION%"=="dev" goto BUILD_ONLY
if "%ACTION%"=="pack" goto PACKAGE_ONLY

echo [X] Unknown action: %ACTION%
echo Usage: build-windows.bat [dist^|dev^|pack]
exit /b 1

:BUILD_ONLY
echo [*] Building application...
call npm run build
if errorlevel 1 (
    echo [X] Build failed
    exit /b 1
)
echo [OK] Build complete
goto END

:PACKAGE_ONLY
echo [*] Packaging application...
call npx electron-builder --win
if errorlevel 1 (
    echo [X] Packaging failed
    exit /b 1
)
echo [OK] Packaging complete
goto END

:BUILD_AND_PACKAGE
echo [*] Building application...
call npm run build
if errorlevel 1 (
    echo [X] Build failed
    exit /b 1
)
echo [OK] Build complete

echo [*] Packaging application...
call npm run dist:win
if errorlevel 1 (
    echo [X] Packaging failed
    exit /b 1
)
echo [OK] Packaging complete

:END
echo.
echo [OK] Build complete!
echo.
if "%ACTION%"=="pack" goto SHOW_OUTPUT
if "%ACTION%"=="BUILD_AND_PACKAGE" (
    echo Output directory: dist\
    dir dist\*.exe 2>nul
)

:SHOW_OUTPUT
echo.
echo Next steps:
echo - Test installer: dist\SMK CTRL Deck Setup*.exe
echo - Test portable: dist\SMK CTRL Deck-*-portable.exe
echo - Review generated files in dist\
echo.
exit /b 0
