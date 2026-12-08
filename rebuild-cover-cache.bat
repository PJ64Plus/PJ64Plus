@echo off
setlocal EnableExtensions

rem Rebuild the PJ64Plus cover thumbnail caches.
rem Only Covers.title.cache and Covers.box.cache (plus their .tmp files) are
rem removed; the PNG sources stay.

cd /d "%~dp0"
set "ROOT=%CD%"

echo PJ64Plus cover cache rebuild
echo.

for %%E in (PJ64Plus.exe Project64.exe) do (
    tasklist /FI "IMAGENAME eq %%E" 2>nul | find /I "%%E" >nul
    if not errorlevel 1 (
        echo [ERROR] %%E is running.
        echo         Close it first, then run this script again.
        echo         This script does not close any process.
        exit /b 1
    )
)

set "FOUND=0"
for %%D in (
    "%ROOT%\Config"
    "%ROOT%\bin\Release\Config"
    "%ROOT%\bin\Debug\Config"
    "%ROOT%\bin\Release64\Config"
    "%ROOT%\bin\Debug64\Config"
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
