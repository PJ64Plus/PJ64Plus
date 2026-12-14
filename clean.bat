@echo off
setlocal EnableExtensions EnableDelayedExpansion

cd /d "%~dp0"
set "ROOT=%CD%"

echo PJ64Plus clean
echo   Root: %ROOT%
echo.

rem Never delete files that the emulator has open. This only checks the name;
rem the production install lives elsewhere and is not touched by this script.
for %%E in (PJ64Plus.exe Project64.exe) do (
    tasklist /FI "IMAGENAME eq %%E" 2>nul | find /I "%%E" >nul
    if not errorlevel 1 (
        echo [ERROR] %%E is running. Close it and run clean.bat again.
        endlocal & exit /B 1
    )
)

set "FAILED=0"

echo [1/6] Removing MSBuild intermediate folders...
call :RemoveDir "%ROOT%\build"
call :RemoveDir "%ROOT%\.vs"
call :RemoveDir "%ROOT%\ipch"

echo [2/6] Removing package staging folders...
call :RemoveDir "%ROOT%\Package"

echo [3/6] Removing build products from runtime folders...
for %%P in (Win32 x64) do (
    for %%C in (Release Debug) do (
        set "OUT=%ROOT%\Bin\%%P\%%C"
        if exist "!OUT!" (
            rem Keep Config\Project64.cfg, Save, Logs, Screenshots, Scripts,
            rem Textures and Config\Covers; only generated binaries and symbol
            rem data go.
            call :RemoveFile "!OUT!\PJ64Plus.exe"
            call :RemoveFile "!OUT!\Project64.exe"
            call :RemoveFile "!OUT!\UpdateVersion.exe"
            call :RemoveFile "!OUT!\ts2lang.exe"
            call :RemoveFile "!OUT!\JoinSettings.exe"
            call :RemoveFile "!OUT!\SortRdb.exe"
            call :RemoveFile "!OUT!\crash.dmp"
            call :RemoveDir  "!OUT!\lib"
            call :RemoveDir  "!OUT!\map"
            call :RemoveDir  "!OUT!\pdb"
            call :RemoveGlob "!OUT!\*.dmp"
            call :RemoveGlob "!OUT!\*.pdb"
            call :RemoveGlob "!OUT!\*.ilk"
            call :RemoveGlob "!OUT!\*.idb"
            call :RemoveGlob "!OUT!\Setup*PJ64Plus*.exe"
            call :RemoveGlob "!OUT!\Setup Project64*.exe"
        )
    )
)

echo [4/6] Removing freshly built plugins...
rem Only the plugins that are rebuilt during a build. The committed
rem pre-built plugins (Jabo_Dsound.dll, Jabo_Direct3D8.dll) stay in place.
for %%P in (Win32 x64) do (
    for %%F in (
        "Project64-Audio.dll" "Project64-Audio_d.dll"
        "Project64-Video.dll" "Project64-Video_d.dll"
        "PJ64_NRage.dll" "PJ64_NRage_d.dll"
        "Project64-Input.dll" "Project64-Input_d.dll"
        "Project64-RSP.dll" "Project64-RSP_d.dll"
        "RSP 1.7.dll" "RSP_d 1.7.dll"
        "RSP-HLE.dll" "RSP-HLE_d.dll"
    ) do (
        call :RemoveFile "%ROOT%\Plugin\%%P\Audio\%%~F"
        call :RemoveFile "%ROOT%\Plugin\%%P\GFX\%%~F"
        call :RemoveFile "%ROOT%\Plugin\%%P\Input\%%~F"
        call :RemoveFile "%ROOT%\Plugin\%%P\RSP\%%~F"
    )
    rem GLideN64 build output only. GLideN64.custom.ini, hires_texture and
    rem texture_dump are user files and are left alone.
    call :RemoveFile "%ROOT%\Plugin\%%P\GFX\GLideN64\GLideN64.dll"
    call :RemoveFile "%ROOT%\Plugin\%%P\GFX\GLideN64\GLideN64_d.dll"
    call :RemoveFile "%ROOT%\Plugin\%%P\GFX\GLideN64\GLideN64.ini"
    call :RemoveDir  "%ROOT%\Plugin\%%P\GFX\GLideN64\cache"
    call :RemoveDir  "%ROOT%\Plugin\%%P\GFX\GLideN64\shaders"
    rem lib/map/pdb belong to the plugins that were just built.
    for %%D in (Audio GFX Input RSP) do (
        call :RemoveDir "%ROOT%\Plugin\%%P\%%D\lib"
        call :RemoveDir "%ROOT%\Plugin\%%P\%%D\map"
        call :RemoveDir "%ROOT%\Plugin\%%P\%%D\pdb"
    )
)

echo [5/6] Removing runtime caches...
call :RemoveGlob "%ROOT%\Config\Covers.title.cache*"
call :RemoveGlob "%ROOT%\Config\Covers.box.cache*"
call :RemoveGlob "%ROOT%\Config\Covers.cache*"
call :RemoveGlob "%ROOT%\Config\Project64.cache*"
call :RemoveGlob "%ROOT%\Config\Project64.zcache*"

echo [6/6] Removing stray compiler leftovers under Source...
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

echo CLEAN OK. Source, Config, Lang and the committed pre-built plugins are intact.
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
