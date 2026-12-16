@echo off
:: r6-unlock-all finish build script
:: Run this from a Developer Command Prompt for VS 2022.
:: Builds unlockall.exe (overlay + inventory server), lifus.sys (kernel driver, needs WDK),
:: and loader.exe (installs + starts the driver, then launches unlockall as admin).
:: All three are copied into bin/.

setlocal EnableDelayedExpansion

if "%1"=="" (
    echo Usage: build.bat [release|debug]
    echo Example: build.bat release
    exit /b 1
)

set CFG=%1
if /I "%CFG%"=="release" set CFG=Release
if /I "%CFG%"=="debug" set CFG=Debug
if /I not "%CFG%"=="Release" (
    if /I not "%CFG%"=="Debug" (
        echo Invalid config: %CFG% (use release or debug)
        exit /b 1
    )
)

set ROOT=%~dp0

:: Find cl.exe (MSVC compiler)
set CL_PATH=
for %%i in (cl.exe) do set "CL_PATH=%%~$PATH:i"
if not defined CL_PATH (
    echo ERROR: cl.exe not found. Run this from a Developer Command Prompt for VS 2022.
    exit /b 1
)
echo Using compiler: %CL_PATH%

echo [1/4] Building unlockall.exe...
pushd "%ROOT%"
msbuild unlockall.vcxproj /p:Configuration=%CFG% /p:Platform=x64 /m /v:m /nologo
if %errorlevel% neq 0 (
    echo ERROR: unlockall.exe build failed.
    popd
    exit /b %errorlevel%
)
popd
echo unlockall.exe built.

echo [2/4] Building lifus.sys driver (requires Windows Driver Kit)...
set WDK_FOUND=0
set KITS_ROOT=%ProgramFiles(x86)%\Windows Kits\10\Include

if exist "%KITS_ROOT%" (
    for /f "delims=" %%v in ('dir /b /ad "%KITS_ROOT%\10.*" 2^>nul') do (
        if exist "%KITS_ROOT%\%%v\km\ntifs.h" (
            set WDK_FOUND=1
            set WDK_VER=%%v
        )
    )
)

if %WDK_FOUND%==1 (
    echo Found WDK version %WDK_VER%
    pushd "%ROOT%driver"
    msbuild driver.vcxproj /p:Configuration=%CFG% /p:Platform=x64 /m /v:m /nologo
    if %errorlevel% neq 0 (
        echo WARNING: lifus.sys build failed. Continuing without it.
    ) else (
        echo lifus.sys built successfully.
    )
    popd
) else (
    echo WARNING: Windows Driver Kit headers not found in %KITS_ROOT%
    echo Install the WDK ^(not just the VS component^) if you need the kernel driver.
)

echo [3/4] Building loader.exe...
set LOADER_SRC="%ROOT%uwu\lifus\unlockall\loader\loader.cpp"
set LOADER_OUT="%ROOT%bin\loader.exe"
"%CL_PATH%" /nologo /EHsc /O2 /MT /DUNICODE /D_UNICODE /DWIN32 /D_WIN32_WINNT=0x0A00 /D_CRT_SECURE_NO_WARNINGS %LOADER_SRC% /Fe%LOADER_OUT% shlwapi.lib shell32.lib advapi32.lib
if %errorlevel% neq 0 (
    echo ERROR: loader.exe build failed.
    exit /b %errorlevel%
)
echo loader.exe built.

echo [4/4] Copying outputs to bin\...
set APP_OUT=""
set DRV_OUT=""

:: Check direct output dir first (MSBuild puts exe directly in out\Release\)
if exist "%ROOT%out\%CFG%\unlockall.exe" set "APP_OUT=%ROOT%out\%CFG%"
if exist "%ROOT%out\%CFG%\lifus.sys" set "DRV_OUT=%ROOT%out\%CFG%"

:: Also check subdirectories (some project layouts)
for /d %%d in ("%ROOT%out\%CFG%\*") do (
    if exist "%%d\unlockall.exe" set "APP_OUT=%%d"
    if exist "%%d\lifus.sys" set "DRV_OUT=%%d"
)

if defined APP_OUT (
    copy /y "%APP_OUT%\unlockall.exe" "%ROOT%bin\unlockall.exe" >nul
    echo   copied unlockall.exe
) else (
    echo WARNING: unlockall.exe output not found at expected path
)

if defined DRV_OUT (
    copy /y "%DRV_OUT%\lifus.sys" "%ROOT%bin\lifus.sys" >nul
    echo   copied lifus.sys
) else (
    echo   (no lifus.sys - driver was not built)
)

copy /y "%LOADER_OUT%" "%ROOT%bin\loader.exe" >nul
echo   copied loader.exe

echo.
echo ==========================================
echo Build complete. Artifacts in %ROOT%bin\
dir "%ROOT%bin\unlockall.exe" "%ROOT%bin\lifus.sys" "%ROOT%bin\loader.exe" 2>nul
echo ==========================================

endlocal
