@echo off
setlocal EnableExtensions EnableDelayedExpansion

rem PJ64Plus release build for Windows.
rem Builds the Release Win32 emulator with all plugins, the installer and
rem the portable package in one run. Cover art is not part of the build.

cd /d "%~dp0"
set "ROOT=%CD%"
set "CONFIG=Release"
set "OUTDIR=bin\%CONFIG%"
set "PLUGINDIR=Plugin"
set "PACKAGEDIR=Package\PJ64Plus-Win32"
set "PACKAGEZIP="
set "SETUPEXE="
set "VERSION_TAG="

echo PJ64Plus full release
echo   Root:      %ROOT%
echo   Config:    %CONFIG%
echo   Platform:  Win32
echo   Output:    %OUTDIR%\PJ64Plus.exe
echo   Steps:     build + plugins, installer, portable ZIP
echo.

if not "%~1"=="" goto usage

for %%E in (PJ64Plus.exe Project64.exe) do (
    tasklist /FI "IMAGENAME eq %%E" 2>nul | find /I "%%E" >nul
    if not errorlevel 1 (
        echo [ERROR] %%E is running. Close it before building.
        endlocal & exit /B 1
    )
)

echo [1/9] Checking Git...
set "GIT="
for /f "delims=" %%I in ('where git 2^>nul') do if not defined GIT set "GIT=%%I"
if not defined GIT (
    echo   Git was not found; the build will use the fallback version.
) else (
    git rev-parse --is-inside-work-tree >nul 2>&1
    if errorlevel 1 (
        echo   Not a Git work tree; the build will use the fallback version.
    ) else (
        echo   Git work tree detected.
    )
)

echo [2/9] Locating Visual Studio / MSBuild...
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VSINSTALL="
if exist "%VSWHERE%" (
    set "VSINFO=%TEMP%\pj64plus_vswhere_%RANDOM%.txt"
    "%VSWHERE%" -latest -products * -property installationPath > "!VSINFO!" 2>nul
    if exist "!VSINFO!" set /p VSINSTALL=<"!VSINFO!"
    if exist "!VSINFO!" del "!VSINFO!" >nul 2>&1
)
if not defined VSINSTALL (
    if exist "%ProgramFiles(x86)%\Microsoft Visual Studio 14.0" set "VSINSTALL=%ProgramFiles(x86)%\Microsoft Visual Studio 14.0"
)
if not defined VSINSTALL (
    echo [ERROR] Visual Studio with the C++ toolset was not found.
    echo         Install "Desktop development with C++" in Visual Studio / Build Tools.
    goto fail
)

set "MSBUILD="
for %%P in (
    "%VSINSTALL%\MSBuild\Current\Bin\MSBuild.exe"
    "%VSINSTALL%\MSBuild\15.0\Bin\MSBuild.exe"
    "%VSINSTALL%\MSBuild\14.0\Bin\MSBuild.exe"
) do if not defined MSBUILD if exist "%%~P" set "MSBUILD=%%~P"
if not defined MSBUILD (
    for /f "delims=" %%I in ('where msbuild 2^>nul') do if not defined MSBUILD set "MSBUILD=%%I"
)
if not defined MSBUILD (
    echo [ERROR] MSBuild.exe was not found under: "%VSINSTALL%"
    goto fail
)

set "VCVARSALL="
for %%P in (
    "%VSINSTALL%\VC\Auxiliary\Build\vcvarsall.bat"
    "%VSINSTALL%\VC\vcvarsall.bat"
) do if not defined VCVARSALL if exist "%%~P" set "VCVARSALL=%%~P"
if not defined VCVARSALL (
    echo [ERROR] vcvarsall.bat was not found under "%VSINSTALL%".
    echo         Install the "Desktop development with C++" workload.
    goto fail
)
echo   VS install: %VSINSTALL%
echo   MSBuild:    %MSBUILD%

if not exist "%ProgramFiles(x86)%\Windows Kits\10\Include" echo [WARNING] Windows 10 SDK was not found in the default location.
if not exist "%VSINSTALL%\VC\Tools\MSVC" echo [WARNING] No VC++ toolset found under "%VSINSTALL%\VC\Tools\MSVC".

echo [3/9] Checking project files...
set "MISSING=0"
for %%F in (
    Source\Project64\Project64.vcxproj
    Source\Project64-input\Project64-input.vcxproj
    Source\GLideN64\GLideN64.vcxproj
    Source\GLideN64\ts2lang.vcxproj
    Source\UpdateVersion\UpdateVersion.vcxproj
    external\sdl.vcxproj
    PropertySheets\Platform.props
) do (
    if not exist "%%F" (
        echo [ERROR] Missing file: %%F
        set "MISSING=1"
    )
)
if "!MISSING!"=="1" goto fail

echo [4/9] Checking bundled dependencies...
if not exist "external\sdl\include\SDL.h" (
    echo [ERROR] Bundled SDL sources are missing.
    echo         This source tree is incomplete; clone the repository again.
    goto fail
)
if not exist "Source\GLideN64\Source\src\GLideN64.cpp" (
    echo [ERROR] Bundled GLideN64 sources are missing.
    echo         This source tree is incomplete; clone the repository again.
    goto fail
)
echo   GLideN64 and SDL sources are present.

echo [5/9] Checking tools...
set "ISCC=%ROOT%\Bin\Inno Setup\ISCC.exe"
if not exist "%ISCC%" (
    echo [ERROR] Inno Setup not found: "%ISCC%"
    goto fail
)
echo   Inno Setup: %ISCC%

set "SEVENZIP="
for /f "delims=" %%I in ('where 7z 2^>nul') do if not defined SEVENZIP set "SEVENZIP=%%I"
if not defined SEVENZIP if exist "%ProgramFiles%\7-Zip\7z.exe" set "SEVENZIP=%ProgramFiles%\7-Zip\7z.exe"
if defined SEVENZIP (
    echo   7-Zip:      !SEVENZIP!
) else (
    echo   7-Zip:      not found, using PowerShell for the ZIP files
)

echo [6/9] Initializing the Visual Studio environment (x86)...
call "%VCVARSALL%" x86
if errorlevel 1 (
    echo [ERROR] Failed to initialize the Visual Studio build environment.
    goto fail
)

set "THREADS=%NUMBER_OF_PROCESSORS%"
if not defined THREADS set "THREADS=4"

set "MSBCOMMON=/p:Configuration=%CONFIG% /p:Platform=Win32 /p:SolutionDir=%ROOT%\ /p:PlatformToolset=v143"
set "MSBOPTS=/nologo /m:1 /p:MultiProcessorCompilation=true /p:MinimalRebuild=false /p:CL_MPCount=%THREADS% /clp:ErrorsOnly;Summary %MSBCOMMON%"

echo [7/9] Building the emulator and plugins...
echo   - UpdateVersion ^(needed by the pre-build steps^)
"%MSBUILD%" "Source\UpdateVersion\UpdateVersion.vcxproj" %MSBOPTS% /t:Build
if errorlevel 1 goto fail

echo   - Project64 ^(%CONFIG%^|Win32^)
"%MSBUILD%" "Source\Project64\Project64.vcxproj" %MSBOPTS% /t:Build
if errorlevel 1 (
    echo [WARNING] Project64 build failed; retrying once...
    "%MSBUILD%" "Source\Project64\Project64.vcxproj" %MSBOPTS% /t:Build
    if errorlevel 1 goto fail
)

echo   - Project64-Input plugin
"%MSBUILD%" "Source\Project64-input\Project64-input.vcxproj" %MSBOPTS% /t:Build
if errorlevel 1 goto fail

echo   - GLideN64 plugin
"%MSBUILD%" "Source\GLideN64\GLideN64.vcxproj" %MSBOPTS% /t:Build
if errorlevel 1 goto fail

echo   - GLideN64 translations
"%MSBUILD%" "Source\GLideN64\ts2lang.vcxproj" %MSBOPTS% /t:Build
if errorlevel 1 goto fail

echo [8/9] Building the installer...
call :DetectVersion
if errorlevel 1 goto fail
echo   - Installer (%VERSION_TAG%)
"%ISCC%" /dConfiguration=%CONFIG% "%ROOT%\Source\Installer\Installer.iss"
if errorlevel 1 goto fail

echo [9/9] Packaging the release...
call :PackagePortable
if errorlevel 1 goto fail

echo [Verify] Checking required plugins...
set "MISSINGPLUGIN=0"
for %%F in (
    "%ROOT%\%PLUGINDIR%\Audio\Project64-Audio.dll"
    "%ROOT%\%PLUGINDIR%\GFX\Project64-Video.dll"
    "%ROOT%\%PLUGINDIR%\GFX\GLideN64\GLideN64.dll"
    "%ROOT%\%PLUGINDIR%\Input\PJ64_NRage.dll"
    "%ROOT%\%PLUGINDIR%\Input\Project64-Input.dll"
    "%ROOT%\%PLUGINDIR%\RSP\RSP 1.7.dll"
) do (
    if not exist %%F (
        echo [ERROR] Missing plugin: %%~F
        set "MISSINGPLUGIN=1"
    )
)
if "!MISSINGPLUGIN!"=="1" goto fail
echo   All required plugins are present.

echo [Verify] Checking release files...
set "MISSING=0"
call :CheckFile "%ROOT%\%OUTDIR%\PJ64Plus.exe"
call :CheckFile "%ROOT%\%PACKAGEZIP%"
if exist "%ROOT%\%SETUPEXE%" (
    for %%Z in ("%ROOT%\%SETUPEXE%") do echo   OK  %%~fZ ^(%%~zZ bytes^)
) else (
    echo   [ERROR] Missing: %SETUPEXE%
    set "MISSING=1"
)
if "!MISSING!"=="1" goto fail

echo.
echo FULL RELEASE OK.
echo   EXE:     "%ROOT%\%OUTDIR%\PJ64Plus.exe"
echo   Setup:   "%ROOT%\%SETUPEXE%"
echo   ZIP:     "%ROOT%\%PACKAGEZIP%"
endlocal & exit /B 0

:DetectVersion
rem Use the numeric file version of the built executable so the installer and
rem the portable ZIP carry the same short version (for example v3.5.1).
for /f "usebackq delims=" %%V in (`powershell -NoProfile -ExecutionPolicy Bypass -Command "(Get-Item '%ROOT%\%OUTDIR%\PJ64Plus.exe').VersionInfo.FileVersionRaw.ToString(3)"`) do set "VERSION_TAG=v%%V"
if not defined VERSION_TAG (
    echo [ERROR] Could not determine the program version from "%OUTDIR%\PJ64Plus.exe".
    exit /B 1
)
echo   Version:   %VERSION_TAG%
set "PACKAGEZIP=Package\PJ64Plus-Win32_%VERSION_TAG%.zip"
set "SETUPEXE=%OUTDIR%\Setup_PJ64Plus_%VERSION_TAG%.exe"
exit /B 0

:PackagePortable
set "OUT=%ROOT%\%PACKAGEDIR%"
set "ZIP=%ROOT%\%PACKAGEZIP%"

if not exist "%ROOT%\%OUTDIR%\PJ64Plus.exe" (
    echo [ERROR] Missing "%ROOT%\%OUTDIR%\PJ64Plus.exe".
    exit /B 1
)

echo   - Portable package
if exist "%OUT%" rmdir /S /Q "%OUT%" >nul 2>&1
if exist "%OUT%" (
    echo [ERROR] Could not remove "%OUT%".
    exit /B 1
)

for %%D in (
    "Config" "Config\Cheats" "Config\Enhancements" "Config\Covers"
    "Config\Cheats-User" "Config\Enhancements-User" "Lang" "licenses"
    "Plugin" "Plugin\Audio" "Plugin\GFX" "Plugin\GFX\GLideN64"
    "Plugin\Input" "Plugin\RSP" "Save" "Screenshots" "Logs" "Textures" "Scripts"
) do mkdir "%OUT%\%%~D" >nul 2>&1

call :CopyRequired "%ROOT%\%OUTDIR%\PJ64Plus.exe" "%OUT%\"
if errorlevel 1 exit /B 1

rem Seed data only. User files such as Project64.cfg, caches, notes and
rem Project64.rdb.user are deliberately not copied.
for %%F in (Audio.rdb Video.rdb Project64.rdb Project64.rdx) do (
    if exist "%ROOT%\Config\%%F" (
        call :CopyRequired "%ROOT%\Config\%%F" "%OUT%\Config\"
        if errorlevel 1 exit /B 1
    )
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
    echo Run PJ64Plus.exe.
    echo Settings, covers, saves and logs stay inside this folder.
    echo This build was packaged for Win32.
    echo Third-party licenses are in the licenses folder.
) > "%OUT%\README.txt"

call :CreateZip "%OUT%" "%ZIP%" "PJ64Plus-Win32" 9
if errorlevel 1 exit /B 1

echo   Folder: %OUT%
if exist "%ZIP%" for %%Z in ("%ZIP%") do echo   ZIP:    %%~fZ ^(%%~zZ bytes^)
echo.
exit /B 0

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

:CreateZip
set "ZIPSRC=%~1"
set "ZIPFILE=%~2"
set "ZIPBASE=%~3"
set "ZIPLEVEL=%~4"

if exist "%ZIPFILE%" del /F /Q "%ZIPFILE%" >nul 2>&1

if defined SEVENZIP (
    pushd "%ROOT%\Package"
    "%SEVENZIP%" a -tzip -mx=%ZIPLEVEL% "%ZIPFILE%" "%ZIPBASE%" >nul
    if errorlevel 1 (
        popd
        echo [ERROR] 7-Zip could not create "%ZIPFILE%".
        exit /B 1
    )
    popd
) else (
    powershell -NoProfile -ExecutionPolicy Bypass -Command "Compress-Archive -LiteralPath '%ZIPSRC%' -DestinationPath '%ZIPFILE%' -CompressionLevel Optimal -Force"
    if errorlevel 1 (
        echo [ERROR] Could not create "%ZIPFILE%".
        exit /B 1
    )
)
exit /B 0

:CheckFile
if exist "%~1" (
    for %%Z in ("%~1") do echo   OK  %%~fZ ^(%%~zZ bytes^)
) else (
    echo   [ERROR] Missing: %~1
    set "MISSING=1"
)
exit /B 0

:usage
echo Usage: build_source.bat
echo.
echo Builds Release Win32 with all plugins, the installer and the portable
echo package. Cover art is not included. This script takes no arguments.
endlocal & exit /B 1

:fail
echo.
echo RELEASE FAILED.
endlocal & exit /B 1
