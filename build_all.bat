@echo off
setlocal EnableExtensions EnableDelayedExpansion

rem Complete PJ64Plus release in one run: build, plugins, installer and package.
rem This is a launcher only. build.bat and package.bat stay the single source
rem of truth, so a fix in either script is picked up here automatically.

cd /d "%~dp0"

echo PJ64Plus full release
echo   Config:    Release
echo   Platform:  Win32
echo   Steps:     build + plugins, installer, portable ZIP, cover pack
echo.

if not "%~1"=="" goto usage

for %%E in (PJ64Plus.exe Project64.exe) do (
    tasklist /FI "IMAGENAME eq %%E" 2>nul | find /I "%%E" >nul
    if not errorlevel 1 (
        echo [ERROR] %%E is running. Close it before building.
        endlocal & exit /B 1
    )
)

echo [Step 1/2] Build, plugins, installer and package
rem -allplugins implies -input and -gliden64. -installer adds the setup, and
rem -package runs package.bat Win32, which also writes the cover pack.
call "%~dp0build.bat" release win32 -fast -allplugins -installer -package
if errorlevel 1 (
    echo.
    echo FULL RELEASE FAILED.
    endlocal & exit /B 1
)

echo [Step 2/2] Checking artifacts
set "MISSING=0"

call :CheckFile "bin\Release\PJ64Plus.exe"
call :CheckFile "Package\PJ64Plus-Win32.zip"
call :CheckFile "Package\PJ64Plus-Covers.zip"

set "SETUP="
for %%F in ("bin\Release\Setup PJ64Plus*.exe") do set "SETUP=%%~fF"
if defined SETUP (
    echo   OK  %SETUP%
) else (
    echo   [ERROR] Missing: bin\Release\Setup PJ64Plus*.exe
    set "MISSING=1"
)

if "%MISSING%"=="1" (
    echo.
    echo FULL RELEASE FAILED.
    endlocal & exit /B 1
)

echo.
echo FULL RELEASE OK.
endlocal & exit /B 0

:CheckFile
if exist "%~1" (
    for %%Z in ("%~1") do echo   OK  %%~fZ ^(%%~zZ bytes^)
) else (
    echo   [ERROR] Missing: %~1
    set "MISSING=1"
)
exit /B 0

:usage
echo Usage: build_all.bat
echo.
echo This script takes no arguments. It always builds Release Win32 with all
echo plugins, the installer, the portable ZIP and the cover pack.
endlocal & exit /B 0
