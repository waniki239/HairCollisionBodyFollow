@echo off
setlocal
set "PROJECT_DIR=%~dp0"
set "PREFIX=%PROJECT_DIR%..\CommonLibSSE-NG-install"

if not exist "%PROJECT_DIR%build\CMakeCache.txt" (
    echo [ERROR] Existing configured build directory was not found.
    echo Build the Fix17 project successfully before running this script.
    pause
    exit /b 1
)

echo Installing the already-built CommonLibSSE-NG Release artifacts to:
echo "%PREFIX%"
cmake --install "%PROJECT_DIR%build" --config Release --prefix "%PREFIX%"
if errorlevel 1 (
    echo [ERROR] CommonLibSSE-NG installation failed.
    pause
    exit /b 1
)

if not exist "%PREFIX%\lib\cmake\CommonLibSSE\CommonLibSSEConfig.cmake" (
    echo [ERROR] Expected CommonLibSSEConfig.cmake was not found:
    echo "%PREFIX%\lib\cmake\CommonLibSSE"
    pause
    exit /b 1
)

echo.
echo [SUCCESS] Shared CommonLibSSE-NG install is ready.
echo Keep this folder when creating new HCBF working directories:
echo "%PREFIX%"
pause
