@echo off
setlocal EnableExtensions EnableDelayedExpansion

cd /d "%~dp0"
set "ROOT=%CD%"

echo Shell64 clean
echo   Root: %ROOT%
echo.

rem Never delete files that the emulator has open. This only checks the name;
rem the production install lives elsewhere and is not touched by this script.
tasklist /FI "IMAGENAME eq Project64.exe" 2>nul | find /I "Project64.exe" >nul
if not errorlevel 1 (
    echo [ERROR] Project64.exe is running. Close it and run clean.bat again.
    endlocal & exit /B 1
)

set "FAILED=0"

echo [1/4] Removing MSBuild intermediate folders...
call :RemoveDir "%ROOT%\build"
call :RemoveDir "%ROOT%\.vs"
call :RemoveDir "%ROOT%\ipch"

echo [2/4] Removing package staging folders...
call :RemoveDir "%ROOT%\Package"
call :RemoveDir "%ROOT%\Bin\Package"

echo [3/4] Removing build products from runtime folders...
for %%P in (Win32 x64) do (
    for %%C in (Release Debug) do (
        set "OUT=%ROOT%\Bin\%%P\%%C"
        if exist "!OUT!" (
            rem Keep Config\Project64.cfg, Save, Logs, Screenshots, Scripts and
            rem Textures; only the generated executables and symbol data go.
            call :RemoveFile "!OUT!\Project64.exe"
            call :RemoveFile "!OUT!\UpdateVersion.exe"
            call :RemoveFile "!OUT!\JoinSettings.exe"
            call :RemoveFile "!OUT!\crash.dmp"
            call :RemoveDir  "!OUT!\lib"
            call :RemoveDir  "!OUT!\map"
            call :RemoveDir  "!OUT!\pdb"
            call :RemoveDir  "!OUT!\Config\Covers"
            call :RemoveGlob "!OUT!\*.dmp"
            call :RemoveGlob "!OUT!\*.pdb"
            call :RemoveGlob "!OUT!\*.ilk"
            call :RemoveGlob "!OUT!\*.idb"
            call :RemoveGlob "!OUT!\Setup Project64*.exe"
        )
    )
)

echo [4/4] Removing stray compiler leftovers under Source...
for %%E in (obj pch tlog lastbuildstate iobj ipdb res exp idb ilk) do (
    for /r "%ROOT%\Source" %%F in (*.%%E) do (
        del /F /Q "%%F" >nul 2>&1
    )
)

rem Resource-editor and IntelliSense caches are generated, never user data.
for %%E in (aps sdf VC.db opendb) do (
    for /r "%ROOT%" %%F in (*.%%E) do (
        del /F /Q "%%F" >nul 2>&1
    )
)

echo.
if "!FAILED!"=="1" (
    echo CLEAN FINISHED WITH WARNINGS. Close any program that has these files open
    echo and run clean.bat again.
    endlocal & exit /B 1
)

echo CLEAN OK. User configuration, covers and runtime plugins were left alone.
endlocal & exit /B 0

:RemoveDir
if exist "%~1" (
    rmdir /S /Q "%~1" >nul 2>&1
    if exist "%~1" (
        echo [WARN] Could not remove "%~1".
        set "FAILED=1"
    )
)
exit /B 0

:RemoveFile
if exist "%~1" (
    del /F /Q "%~1" >nul 2>&1
    if exist "%~1" (
        echo [WARN] Could not remove "%~1".
        set "FAILED=1"
    )
)
exit /B 0

:RemoveGlob
for %%F in ("%~1") do (
    del /F /Q "%%~F" >nul 2>&1
    if exist "%%~F" (
        echo [WARN] Could not remove "%%~F".
        set "FAILED=1"
    )
)
exit /B 0
