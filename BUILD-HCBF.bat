@echo off
setlocal EnableExtensions
for %%I in ("%~dp0.") do set "PROJECT_DIR=%%~fI"
set "BUILD_DIR=%PROJECT_DIR%\build"
set "COMMONLIB_PREFIX=%PROJECT_DIR%\..\CommonLibSSE-NG-install"
set "TOOLCHAIN=%VCPKG_ROOT%\scripts\buildsystems\vcpkg.cmake"
set "OVERLAY=%PROJECT_DIR%\triplets"

if not defined VCPKG_ROOT (
  echo [ERROR] VCPKG_ROOT is not set. Run: set "VCPKG_ROOT=C:\vcpkg"
  exit /b 1
)
if not exist "%TOOLCHAIN%" (
  echo [ERROR] vcpkg toolchain not found: "%TOOLCHAIN%"
  exit /b 1
)
if not exist "%OVERLAY%\x64-windows-static-md.cmake" (
  echo [ERROR] Overlay triplet not found: "%OVERLAY%\x64-windows-static-md.cmake"
  exit /b 1
)
if not exist "%COMMONLIB_PREFIX%\lib\cmake\CommonLibSSE\CommonLibSSEConfig.cmake" (
  echo [ERROR] Shared CommonLibSSE-NG install is missing:
  echo %COMMONLIB_PREFIX%
  echo Keep the existing CommonLibSSE-NG-install folder beside this HCBF project folder.
  exit /b 1
)
if not exist "%BUILD_DIR%" mkdir "%BUILD_DIR%"

pushd "%BUILD_DIR%"
echo [1/2] Configure HCBF against the existing shared CommonLibSSE-NG install...
cmake -DCMAKE_TOOLCHAIN_FILE="%TOOLCHAIN%" -DVCPKG_TARGET_TRIPLET=x64-windows-static-md -DVCPKG_OVERLAY_TRIPLETS="%OVERLAY%" -DHCBF_COMMONLIB_PREFIX="%COMMONLIB_PREFIX%" -DHCBF_ANALYSIS_ONLY=OFF "%PROJECT_DIR%"
if errorlevel 1 (
  popd
  goto :failed
)
popd

echo [2/2] Build HCBF only (FSMP writeback enabled; CommonLib is imported, not rebuilt)...
cmake --build "%BUILD_DIR%" --config Release
if errorlevel 1 goto :failed

echo.
echo [SUCCESS] HCBF build completed.
echo Run package.bat to create the install ZIP.
pause
exit /b 0

:failed
echo.
echo [ERROR] HCBF build failed. Keep the complete output.
pause
exit /b 1
