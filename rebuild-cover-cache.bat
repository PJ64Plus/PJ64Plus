@echo off
setlocal EnableExtensions

rem Rebuild the Shell64 cover thumbnail caches.
rem Only Covers.title.cache and Covers.box.cache (plus their .tmp files) are
rem removed; the PNG sources stay.

cd /d "%~dp0"
set "ROOT=%CD%"

echo Project64 Shell64 cover cache rebuild
echo.

tasklist /FI "IMAGENAME eq Project64.exe" 2>nul | find /I "Project64.exe" >nul
if not errorlevel 1 (
    echo [ERROR] Project64 is running.
    echo         Close Project64 first, then run this script again.
    echo         This script does not close any process.
    exit /b 1
)

set "FOUND=0"
for %%D in (
    "%ROOT%\Config"
    "%ROOT%\Bin\Win32\Release\Config"
    "%ROOT%\Bin\Win32\Debug\Config"
    "%ROOT%\Bin\x64\Release\Config"
    "%ROOT%\Bin\x64\Debug\Config"
) do (
    for %%F in ("%%~D\Covers.title.cache" "%%~D\Covers.title.cache.tmp" "%%~D\Covers.box.cache" "%%~D\Covers.box.cache.tmp" "%%~D\Covers.cache" "%%~D\Covers.cache.tmp") do (
        if exist "%%~F" (
            echo Removing "%%~F"
            del /f /q "%%~F"
            if exist "%%~F" (
                echo [ERROR] Could not remove "%%~F".
                exit /b 1
            )
            set "FOUND=1"
        )
    )
)

if "%FOUND%"=="0" (
    echo No cover cache found.
) else (
    echo.
    echo Cover caches cleared. Start Project64 to rebuild them.
)
echo The PNG files in Config\Covers were not touched.
endlocal
exit /b 0
