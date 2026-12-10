@echo off
setlocal EnableExtensions EnableDelayedExpansion

cd /d "%~dp0"
set "ROOT=%CD%"
set "TARGETS="

if "%~1"==""       set "TARGETS=Win32 x64"
if /I "%~1"=="all"  set "TARGETS=Win32 x64"
if /I "%~1"=="both" set "TARGETS=Win32 x64"
if /I "%~1"=="Win32" set "TARGETS=Win32"
if /I "%~1"=="x64"   set "TARGETS=x64"
if "%TARGETS%"=="" goto usage

echo PJ64Plus portable package
echo   Root: %ROOT%
echo.

for %%E in (PJ64Plus.exe Project64.exe) do (
    tasklist /FI "IMAGENAME eq %%E" 2>nul | find /I "%%E" >nul
    if not errorlevel 1 (
        echo [ERROR] %%E is running. Close it before packaging.
        endlocal & exit /B 1
    )
)

for %%P in (%TARGETS%) do (
    call :PackagePlatform %%P
    if errorlevel 1 goto fail
)

echo.
echo PACKAGE OK
endlocal & exit /B 0

:CopyRequired
if not exist "%~1" (
    echo [ERROR] Missing required file: "%~1".
    exit /B 1
)
copy /Y "%~1" "%~2" >nul
if errorlevel 1 (
    echo [ERROR] Could not copy "%~1".
    exit /B 1
)
exit /B 0

:CopyTree
if not exist "%~1" (
    echo [ERROR] Missing required folder: "%~1".
    exit /B 1
)
xcopy /E /I /Y /Q "%~1\*" "%~2\" >nul
if errorlevel 1 (
    echo [ERROR] Could not copy "%~1".
    exit /B 1
)
exit /B 0

:PackagePlatform
set "PLATFORM=%~1"
rem Release tree layout: Win32 -> bin\Release\ + Plugin\, x64 -> bin\Release64\ + Plugin64\
if /I "%PLATFORM%"=="x64" (set "SUFFIX=64") else (set "SUFFIX=")
if /I "%PLATFORM%"=="x64" (set "EXENAME=Project64.exe") else (set "EXENAME=PJ64Plus.exe")
set "EXE=%ROOT%\bin\Release%SUFFIX%\%EXENAME%"
set "PLUGINDIR=Plugin%SUFFIX%"
set "OUT=%ROOT%\Package\PJ64Plus-%PLATFORM%"

if not exist "%EXE%" (
    echo [ERROR] Missing "%EXE%". Build %PLATFORM% first:
    echo         build.bat Release %PLATFORM% -allplugins
    exit /B 1
)

for /f "usebackq delims=" %%V in (`powershell -NoProfile -ExecutionPolicy Bypass -Command "(Get-Item '%EXE%').VersionInfo.FileVersionRaw.ToString(3)"`) do set "SHORTVERSION=%%V"
if not defined SHORTVERSION (
    echo [ERROR] Could not determine the version of "%EXE%".
    exit /B 1
)
set "ZIP=%ROOT%\Package\PJ64Plus-%PLATFORM%_v!SHORTVERSION!.zip"

echo [%PLATFORM%] Building portable folder...
if exist "%OUT%" rmdir /S /Q "%OUT%" >nul 2>&1
if exist "%OUT%" (
    echo [ERROR] Could not remove "%OUT%".
    exit /B 1
)

for %%D in ("Config" "Config\Cheats" "Config\Enhancements" "Config\Covers" "Config\Cheats-User" "Config\Enhancements-User" "Lang" "licenses" "Plugin" "Plugin\Audio" "Plugin\GFX" "Plugin\GFX\GLideN64" "Plugin\Input" "Plugin\RSP" "Save" "Screenshots" "Logs" "Textures" "Scripts") do mkdir "%OUT%\%%~D" >nul 2>&1

call :CopyRequired "%EXE%" "%OUT%\"
if errorlevel 1 exit /B 1

rem Seed data only. User files such as Project64.cfg, caches, notes and
rem Project64.rdb.user are deliberately not copied.
for %%F in (Audio.rdb Video.rdb Project64.rdb Project64.rdx) do (
    if exist "%ROOT%\Config\%%F" call :CopyRequired "%ROOT%\Config\%%F" "%OUT%\Config\"
    if errorlevel 1 exit /B 1
)
if exist "%ROOT%\Config\RDB Info.txt" copy /Y "%ROOT%\Config\RDB Info.txt" "%OUT%\Config\" >nul

call :CopyTree "%ROOT%\Config\Cheats" "%OUT%\Config\Cheats"
if errorlevel 1 exit /B 1
call :CopyTree "%ROOT%\Config\Enhancements" "%OUT%\Config\Enhancements"
if errorlevel 1 exit /B 1
rem Cover art is not distributed (copyright). Ship only the lookup rules so users
rem can drop their own title_covers and box_covers sets into Config\Covers.
if exist "%ROOT%\Config\Covers\README.txt" copy /Y "%ROOT%\Config\Covers\README.txt" "%OUT%\Config\Covers\" >nul

call :CopyTree "%ROOT%\Lang" "%OUT%\Lang"
if errorlevel 1 exit /B 1
call :CopyTree "%ROOT%\Scripts" "%OUT%\Scripts"
if errorlevel 1 exit /B 1

for %%F in (Project64-Audio.dll Jabo_Dsound.dll) do (
    if exist "%ROOT%\%PLUGINDIR%\Audio\%%F" copy /Y "%ROOT%\%PLUGINDIR%\Audio\%%F" "%OUT%\Plugin\Audio\" >nul
)
for %%F in (Project64-Video.dll Jabo_Direct3D8.dll) do (
    if exist "%ROOT%\%PLUGINDIR%\GFX\%%F" copy /Y "%ROOT%\%PLUGINDIR%\GFX\%%F" "%OUT%\Plugin\GFX\" >nul
)
for %%F in (PJ64_NRage.dll Project64-Input.dll) do (
    if exist "%ROOT%\%PLUGINDIR%\Input\%%F" copy /Y "%ROOT%\%PLUGINDIR%\Input\%%F" "%OUT%\Plugin\Input\" >nul
)
for %%F in ("RSP 1.7.dll" RSP-HLE.dll) do (
    if exist "%ROOT%\%PLUGINDIR%\RSP\%%~F" copy /Y "%ROOT%\%PLUGINDIR%\RSP\%%~F" "%OUT%\Plugin\RSP\" >nul
)

call :CopyRequired "%ROOT%\%PLUGINDIR%\GFX\GLideN64\GLideN64.dll" "%OUT%\Plugin\GFX\GLideN64\"
if errorlevel 1 exit /B 1
rem GLideN64.ini is generated at runtime and contains absolute paths for the
rem machine that ran the plugin, so it is not shipped. GLideN64 creates a clean
rem one on first start. Fork-specific overrides live in GLideN64.custom.ini.
if exist "%ROOT%\%PLUGINDIR%\GFX\GLideN64\GLideN64.custom.ini" copy /Y "%ROOT%\%PLUGINDIR%\GFX\GLideN64\GLideN64.custom.ini" "%OUT%\Plugin\GFX\GLideN64\" >nul
rem Shader caches are GPU/driver specific and are rebuilt on demand.
if exist "%ROOT%\%PLUGINDIR%\GFX\GLideN64\translations" (
    call :CopyTree "%ROOT%\%PLUGINDIR%\GFX\GLideN64\translations" "%OUT%\Plugin\GFX\GLideN64\translations"
    if errorlevel 1 exit /B 1
)

if exist "%ROOT%\apidoc.htm" copy /Y "%ROOT%\apidoc.htm" "%OUT%\" >nul
if exist "%ROOT%\license.md" copy /Y "%ROOT%\license.md" "%OUT%\license.md" >nul

call :CopyRequired "%ROOT%\Source\GLideN64\Source\LICENSE" "%OUT%\licenses\GLideN64-LICENSE.txt"
if errorlevel 1 exit /B 1
call :CopyRequired "%ROOT%\external\sdl\LICENSE.txt" "%OUT%\licenses\SDL-LICENSE.txt"
if errorlevel 1 exit /B 1

(
    echo Third-party licenses
    echo.
    echo GLideN64 is licensed under the GNU General Public License version 2
    echo and is modified for PJ64Plus. See GLideN64-LICENSE.txt here and
    echo Source\GLideN64\VENDORED.md in the PJ64Plus source tree.
    echo SDL is licensed under the zlib license. See SDL-LICENSE.txt here.
    echo PJ64Plus/Project64 itself is licensed under the GPLv2; see license.md
    echo in the package root.
    echo.
    echo The complete corresponding source code for this package, including
    echo the PJ64Plus modifications to GLideN64, is available from the PJ64Plus
    echo source tree used to build this package. Contact the distributor if
    echo you need a copy of that source.
) > "%OUT%\licenses\README.txt"

(
    echo PJ64Plus portable
    echo.
    echo Run %EXENAME%.
    echo Settings, covers, saves and logs stay inside this folder.
    echo This build was packaged for %PLATFORM%.
    echo Third-party licenses are in the licenses folder.
) > "%OUT%\README.txt"

echo   Creating ZIP...
if exist "%ZIP%" del /F /Q "%ZIP%" >nul 2>&1
set "SEVENZIP="
for /F "delims=" %%I in ('where 7z 2^>nul') do if not defined SEVENZIP set "SEVENZIP=%%I"
if not defined SEVENZIP if exist "%ProgramFiles%\7-Zip\7z.exe" set "SEVENZIP=%ProgramFiles%\7-Zip\7z.exe"

if defined SEVENZIP (
    pushd "%ROOT%\Package"
    "%SEVENZIP%" a -tzip -mx=9 "%ZIP%" "PJ64Plus-%PLATFORM%" >nul
    if errorlevel 1 (
        popd
        echo [ERROR] 7-Zip could not create "%ZIP%".
        exit /B 1
    )
    popd
) else (
    powershell -NoProfile -ExecutionPolicy Bypass -Command "Compress-Archive -LiteralPath '%OUT%' -DestinationPath '%ZIP%' -CompressionLevel Optimal -Force"
    if errorlevel 1 (
        echo [ERROR] Could not create "%ZIP%".
        exit /B 1
    )
)

echo   Folder: %OUT%
if exist "%ZIP%" for %%Z in ("%ZIP%") do echo   ZIP:    %%~fZ ^(%%~zZ bytes^)
echo.
exit /B 0

:usage
echo Usage: package.bat [Win32^|x64^|all^]
echo.
echo Builds a portable folder and ZIP in Package\. Cover art is not included.
echo Without an argument both Win32 and x64 are packaged.
endlocal & exit /B 0

:fail
echo.
echo PACKAGE FAILED.
endlocal & exit /B 1
