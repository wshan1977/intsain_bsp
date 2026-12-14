@echo off
rem ---------------------------------------------------------------------------
rem  L-100 BSP: build + flash + boot (MIMXRT798S cm33_core0, J-Link)
rem
rem  Usage : scripts\flash.bat [app] [preset] [nobuild]
rem          app     folder under apps\        (default: bsp_test_app)
rem          preset  build folder / preset     (default: debug)
rem          nobuild skip the build, flash the existing .bin
rem  Example: scripts\flash.bat
rem           scripts\flash.bat bsp_test_app release
rem           scripts\flash.bat bsp_test_app debug nobuild
rem
rem  Steps : 1. stop a leftover J-Link GDB server (it holds the core halted)
rem          2. cmake --build apps\<app>\<preset>   (folder must be configured once in VS Code)
rem          3. J-Link: load .bin to flash 0x28000000 + verify
rem          4. J-Link: plain Cortex-M33 SYSRESETREQ reset -> boot ROM starts the new image
rem             (J-Link V10 RT700 reset leaves the core in ROM, so it is not used)
rem
rem  J-Link : software found automatically (SEGGER registry, else newest JLink_V* folder);
rem           set JLINK_EXE=<path to JLink.exe> to override.
rem           Probe: the connected one, any serial number; JLINK_SN=<serial> picks one of several.
rem ---------------------------------------------------------------------------
setlocal EnableExtensions

set "APP=%~1"
if "%APP%"=="" set "APP=bsp_test_app"
set "PRESET=%~2"
if "%PRESET%"=="" set "PRESET=debug"
set "NOBUILD=%~3"

set "ROOT=%~dp0.."
for %%I in ("%ROOT%") do set "ROOT=%%~fI"
set "OUTDIR=%ROOT%\apps\%APP%\%PRESET%"

rem toolchain for a CMake re-configure (VS Code sets these itself)
if "%ARMGCC_DIR%"=="" set "ARMGCC_DIR=%ROOT%\tools\arm-gnu-toolchain-14.2"
if "%SdkRootDirPath%"=="" set "SdkRootDirPath=%ROOT%\mcuxsdk_26.09.00\mcuxsdk"

rem J-Link software: JLINK_EXE if set, else the install SEGGER registered as current, else the newest
rem C:\Program Files\SEGGER\JLink_V* folder. No version is fixed here.
if not defined JLINK_EXE call :find_jlink
if not defined JLINK_EXE (
    echo [ERROR] J-Link software not found. Install it from segger.com or
    echo         set JLINK_EXE=^<path to JLink.exe^>
    exit /b 1
)
if not exist "%JLINK_EXE%" (
    echo [ERROR] J-Link not found: %JLINK_EXE%
    exit /b 1
)
echo [INFO] J-Link software: %JLINK_EXE%

rem J-Link probe: with one probe connected, J-Link uses it whatever its serial number.
rem With several, set JLINK_SN=<serial number> to pick one.
set "JLINK_SEL="
if defined JLINK_SN (
    set "JLINK_SEL=-USB %JLINK_SN%"
    echo [INFO] J-Link probe S/N %JLINK_SN%
)

rem --- 1. leftover debug session --------------------------------------------
taskkill /f /im JLinkGDBServerCL.exe >nul 2>&1 && echo [INFO] stopped JLinkGDBServerCL
taskkill /f /im JLinkGDBServer.exe   >nul 2>&1 && echo [INFO] stopped JLinkGDBServer

rem --- 2. build ---------------------------------------------------------------
if /i not "%NOBUILD%"=="nobuild" (
    if not exist "%OUTDIR%\build.ninja" (
        echo [ERROR] %OUTDIR% is not configured. Build once in VS Code with preset "%PRESET%".
        exit /b 1
    )
    echo === build %APP% [%PRESET%]
    cmake --build "%OUTDIR%"
    if errorlevel 1 (
        echo [ERROR] build failed
        exit /b 1
    )
)

rem --- find the newest .bin ---------------------------------------------------
set "BIN="
for /f "delims=" %%F in ('dir /b /o-d "%OUTDIR%\*.bin" 2^>nul') do if not defined BIN set "BIN=%OUTDIR%\%%F"
if not defined BIN (
    echo [ERROR] no .bin in %OUTDIR%
    exit /b 1
)
set "BIN_FWD=%BIN:\=/%"

rem --- 3. flash + verify ------------------------------------------------------
set "FLASH_JL=%TEMP%\l100_flash.jlink"
set "BOOT_JL=%TEMP%\l100_boot.jlink"
(
    echo ExitOnError 1
    echo r
    echo loadfile %BIN_FWD% 0x28000000
    echo verifybin %BIN_FWD% 0x28000000
    echo qc
) > "%FLASH_JL%"
(
    echo ExitOnError 1
    echo RSetType 0
    echo rnh
    echo qc
) > "%BOOT_JL%"

echo === flash %BIN%
"%JLINK_EXE%" %JLINK_SEL% -NoGui 1 -AutoConnect 1 -Device MIMXRT798S_M33_0 -If SWD -Speed 4000 -CommandFile "%FLASH_JL%"
if errorlevel 1 (
    echo [ERROR] flash/verify failed
    exit /b 1
)

rem --- 4. plain reset -> boot -------------------------------------------------
echo === boot (SYSRESETREQ)
"%JLINK_EXE%" %JLINK_SEL% -NoGui 1 -AutoConnect 1 -Device Cortex-M33 -If SWD -Speed 4000 -CommandFile "%BOOT_JL%"
if errorlevel 1 (
    echo [WARN] reset failed: press the board RESET button
    exit /b 1
)

echo.
echo [OK] %APP% flashed and started. Boot banner is on the debug console (COM30, 115200).
endlocal
exit /b 0

rem --- find JLink.exe -----------------------------------------------------------
rem SEGGER installers write the current install folder to J-Link\InstallPath (user, then machine).
:find_jlink
set "JLINK_DIR="
for /f "tokens=2,*" %%A in ('reg query "HKCU\Software\SEGGER\J-Link" /v InstallPath 2^>nul ^| find "InstallPath"') do set "JLINK_DIR=%%B"
if not defined JLINK_DIR for /f "tokens=2,*" %%A in ('reg query "HKLM\SOFTWARE\SEGGER\J-Link" /v InstallPath 2^>nul ^| find "InstallPath"') do set "JLINK_DIR=%%B"
if defined JLINK_DIR if "%JLINK_DIR:~-1%"=="\" set "JLINK_DIR=%JLINK_DIR:~0,-1%"
if defined JLINK_DIR if exist "%JLINK_DIR%\JLink.exe" (
    set "JLINK_EXE=%JLINK_DIR%\JLink.exe"
    goto :eof
)
for /f "delims=" %%D in ('dir /b /ad /o-n "%ProgramFiles%\SEGGER\JLink_V*" 2^>nul') do (
    if not defined JLINK_EXE if exist "%ProgramFiles%\SEGGER\%%D\JLink.exe" set "JLINK_EXE=%ProgramFiles%\SEGGER\%%D\JLink.exe"
)
goto :eof
