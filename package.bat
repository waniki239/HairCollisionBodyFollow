@echo off
setlocal EnableExtensions
REM ==========================================
REM HairCollisionBodyFollow - Package
REM Supports Visual Studio multi-config output (build\Release)
REM and single-config output (build root).
REM ==========================================

set "PROJECT_DIR=%~dp0"
set "BUILD_DIR=%PROJECT_DIR%build"
set "DLL=%BUILD_DIR%\Release\HairCollisionBodyFollow.dll"
set "INI=%PROJECT_DIR%HairCollisionBodyFollow.ini"
set "PACKAGE_DIR=%PROJECT_DIR%package"
set "PLUGIN_DIR=%PACKAGE_DIR%\SKSE\Plugins"
set "SCRIPTS_DIR=%PACKAGE_DIR%\Scripts"
set "SOURCE_DIR=%SCRIPTS_DIR%\Source"
set "PEX=%PROJECT_DIR%scripts\HCBFNative.pex"
set "PSC=%PROJECT_DIR%scripts\source\HCBFNative.psc"

REM Prefer Release output from Visual Studio generator.
REM Fall back to the build-root DLL used by single-config generators.
if not exist "%DLL%" (
    if exist "%BUILD_DIR%\HairCollisionBodyFollow.dll" (
        set "DLL=%BUILD_DIR%\HairCollisionBodyFollow.dll"
    )
)

REM ZIP filename comes from the single-line version.txt in this source folder.
set "VERSION_FILE=%PROJECT_DIR%version.txt"
set "VERSION_OUTPUT=%PROJECT_DIR%version.validated.tmp"
if not exist "%VERSION_FILE%" (
    echo [ERROR] version.txt is missing: %VERSION_FILE%
    pause
    exit /b 1
)
powershell -NoProfile -ExecutionPolicy Bypass -File "%PROJECT_DIR%read-version.ps1" > "%VERSION_OUTPUT%"
if errorlevel 1 (
    if exist "%VERSION_OUTPUT%" del "%VERSION_OUTPUT%"
    echo [ERROR] version.txt is invalid. Use exactly one version line containing only letters, numbers, dot, underscore, or hyphen.
    pause
    exit /b 1
)
set /p VERSION=<"%VERSION_OUTPUT%"
del "%VERSION_OUTPUT%" >nul 2>&1
if not defined VERSION (
    echo [ERROR] version.txt is empty.
    pause
    exit /b 1
)
set "ZIP_NAME=HairCollisionBodyFollow-%VERSION%.zip"

REM Required file checks
if not exist "%DLL%" (
    echo [ERROR] DLL not found. Checked:
    echo   %BUILD_DIR%\Release\HairCollisionBodyFollow.dll
    echo   %BUILD_DIR%\HairCollisionBodyFollow.dll
    echo.
    echo Build output directories:
    if exist "%BUILD_DIR%\Release" dir /b "%BUILD_DIR%\Release"
    pause
    exit /b 1
)
if not exist "%PEX%" (
    echo [ERROR] Required Papyrus PEX not found:
    echo %PEX%
    pause
    exit /b 1
)
if not exist "%PSC%" (
    echo [ERROR] Papyrus source not found:
    echo %PSC%
    pause
    exit /b 1
)

echo [INFO] DLL: %DLL%
REM Clean old package
if exist "%PACKAGE_DIR%" rmdir /s /q "%PACKAGE_DIR%"
if exist "%PROJECT_DIR%%ZIP_NAME%" del "%PROJECT_DIR%%ZIP_NAME%"

REM Create directory structure
mkdir "%PLUGIN_DIR%"
mkdir "%SCRIPTS_DIR%"
mkdir "%SOURCE_DIR%"

REM Copy DLL
copy /y "%DLL%" "%PLUGIN_DIR%\HairCollisionBodyFollow.dll" >nul
if errorlevel 1 goto :copy_error

REM INI: both modes pack the INI from the source folder, so the package always has
REM every current section and comment. /release also requires that INI to say Enabled=0
REM (the INI used to be written here with only [Diagnostics], which dropped the newer settings).
if /i "%~1"=="/release" (
    if not exist "%INI%" (
        echo [ERROR] HairCollisionBodyFollow.ini is missing next to package.bat.
        pause
        exit /b 1
    )
    findstr /r /i /c:"^ *Enabled *= *0" "%INI%" >nul
    if errorlevel 1 (
        echo [ERROR] The source INI must say Enabled=0 for a release package.
        pause
        exit /b 1
    )
    copy /y "%INI%" "%PLUGIN_DIR%\HairCollisionBodyFollow.ini" >nul
    if errorlevel 1 goto :copy_error
    echo [INFO] Release INI included - source INI, diagnostics disabled.
) else if exist "%INI%" (
    copy /y "%INI%" "%PLUGIN_DIR%\HairCollisionBodyFollow.ini" >nul
    if errorlevel 1 goto :copy_error
    echo [INFO] Source INI included - diagnostics stay off unless the INI says Enabled=1.
) else (
    echo [INFO] INI not found. Plugin defaults will apply.
)

REM Copy compiled Papyrus script and its source
copy /y "%PEX%" "%SCRIPTS_DIR%\HCBFNative.pex" >nul
if errorlevel 1 goto :copy_error
copy /y "%PSC%" "%SOURCE_DIR%\HCBFNative.psc" >nul
if errorlevel 1 goto :copy_error
echo [INFO] HCBFNative.pex included.
echo [INFO] HCBFNative.psc included in Scripts\Source.

REM User documentation at the package root
for %%F in (README-INSTALL.txt RELEASE-NOTES.md) do (
    if exist "%PROJECT_DIR%%%F" (
        copy /y "%PROJECT_DIR%%%F" "%PACKAGE_DIR%\%%F" >nul
    ) else (
        echo [WARN] Missing documentation file: %%F
    )
)

REM GPL-3.0: license, notices and the HCBF corresponding source go inside the package
for %%F in (LICENSE THIRD-PARTY-NOTICES.txt) do (
    if exist "%PROJECT_DIR%%%F" (
        copy /y "%PROJECT_DIR%%%F" "%PACKAGE_DIR%\%%F" >nul
    ) else (
        echo [ERROR] Missing license file: %%F
        pause
        exit /b 1
    )
)
set "SRC_OUT=%PACKAGE_DIR%\Source\HairCollisionBodyFollow-source"
mkdir "%SRC_OUT%"
for %%D in (src include tests triplets scripts fsmp-license) do (
    if exist "%PROJECT_DIR%%%D" (
        robocopy "%PROJECT_DIR%%%D" "%SRC_OUT%\%%D" /E /NFL /NDL /NJH /NJS /NP >nul
        if errorlevel 8 goto :copy_error
    )
)
for %%F in (CMakeLists.txt vcpkg.json vcpkg-configuration.json version.txt read-version.ps1 package.bat BUILD-HCBF.bat INSTALL-COMMONLIB-ONCE.bat BUILD-WINDOWS.md HairCollisionBodyFollow.ini LICENSE THIRD-PARTY-NOTICES.txt README.md README-INSTALL.txt RELEASE-NOTES.md HCBF-FSMP-INTEGRATION.md HCBF-FSMP-API-BASE.md) do (
    if exist "%PROJECT_DIR%%%F" copy /y "%PROJECT_DIR%%%F" "%SRC_OUT%\%%F" >nul
)
echo [INFO] LICENSE, THIRD-PARTY-NOTICES.txt and HCBF source included.

REM Optional: source archive of the FSMP fork commit that was built (fsmp\*-source.zip)
if exist "%PROJECT_DIR%fsmp\hdtSMP64-HCBF-source.zip" (
    mkdir "%PACKAGE_DIR%\FSMP"
    copy /y "%PROJECT_DIR%fsmp\hdtSMP64-HCBF-source.zip" "%PACKAGE_DIR%\FSMP\hdtSMP64-HCBF-source.zip" >nul
    echo [INFO] FSMP source archive included.
) else (
    echo [WARN] fsmp\hdtSMP64-HCBF-source.zip not found. Attach it to the release page or rely on FSMP\SOURCE.txt.
)

REM Matching FSMP build: place the DLL built from hdtSMP64-HCBF branch hcbf-integration in fsmp\hdtSMP64.dll
set "FSMP_DLL=%PROJECT_DIR%fsmp\hdtSMP64.dll"
if exist "%FSMP_DLL%" (
    mkdir "%PACKAGE_DIR%\FSMP\SKSE\Plugins"
    copy /y "%FSMP_DLL%" "%PACKAGE_DIR%\FSMP\SKSE\Plugins\hdtSMP64.dll" >nul
    if errorlevel 1 goto :copy_error
    copy /y "%PROJECT_DIR%fsmp-license\LICENSE" "%PACKAGE_DIR%\FSMP\LICENSE" >nul
    copy /y "%PROJECT_DIR%fsmp-license\EXCEPTIONS" "%PACKAGE_DIR%\FSMP\EXCEPTIONS" >nul
    copy /y "%PROJECT_DIR%fsmp-license\SOURCE.txt" "%PACKAGE_DIR%\FSMP\SOURCE.txt" >nul
    echo [INFO] FSMP DLL and license files included.
) else (
    echo [WARN] fsmp\hdtSMP64.dll not found - the package contains HCBF only.
)

REM Create ZIP
powershell -NoProfile -Command "Compress-Archive -Path '%PACKAGE_DIR%\*' -DestinationPath '%PROJECT_DIR%%ZIP_NAME%' -Force"
if errorlevel 1 (
    echo [ERROR] ZIP creation failed.
    pause
    exit /b 1
)
echo.
echo [SUCCESS] Package created:
echo %PROJECT_DIR%%ZIP_NAME%
exit /b 0

:copy_error
echo [ERROR] Failed to copy one or more package files.
pause
exit /b 1
