@echo off
setlocal EnableExtensions EnableDelayedExpansion

rem PJ64Plus full release build for the Windows desktop source.
rem Builds Release for Win32 and/or x64 with all plugins, the Inno Setup
rem installer and a portable ZIP package per platform. Cover art is not part
rem of the build. Use -noinstaller to skip the installer.

cd /d "%~dp0"
set "ROOT=%CD%"
set "CONFIG=Release"
set "TARGETS=Win32 x64"
set "BUILD_INSTALLER=1"
set "MAKE_PACKAGE=1"
set "VERSION_TAG="

echo PJ64Plus full release
echo   Root:      %ROOT%
echo   Config:    %CONFIG%
echo   Platforms: %TARGETS%
echo   Steps:     build + plugins, installer, portable ZIP
echo   Optional:  -noinstaller to skip the installer
echo.

:parse_args
if "%~1"=="" goto args_done
set "ARG=%~1"
if /I "%ARG%"=="win32"      (set "TARGETS=Win32"            & shift & goto parse_args)
if /I "%ARG%"=="x64"        (set "TARGETS=x64"              & shift & goto parse_args)
if /I "%ARG%"=="all"        (set "TARGETS=Win32 x64"        & shift & goto parse_args)
if /I "%ARG%"=="-installer"  (set "BUILD_INSTALLER=1"        & shift & goto parse_args)
if /I "%ARG%"=="-noinstaller" (set "BUILD_INSTALLER=0"        & shift & goto parse_args)
if /I "%ARG%"=="-nopackage"  (set "MAKE_PACKAGE=0"           & shift & goto parse_args)
if /I "%ARG%"=="-help"      goto usage
if /I "%ARG%"=="/?"         goto usage
echo [ERROR] Unknown argument: "%ARG%"
goto usage

:args_done

for %%E in (PJ64Plus.exe) do (
    tasklist /FI "IMAGENAME eq %%E" 2>nul | find /I "%%E" >nul
    if not errorlevel 1 (
        echo [ERROR] %%E is running. Close it before building.
        echo.
        pause
        endlocal & exit /B 1
    )
)

echo [1/8] Checking Git...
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

echo [2/8] Locating Visual Studio / MSBuild...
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

echo [3/8] Checking project files...
set "MISSING=0"
for %%F in (
    Source\Project64\Project64.vcxproj
    Source\Project64-core\Project64-core.vcxproj
    Source\Project64-input\Project64-input.vcxproj
    Source\Project64-audio\Project64-audio.vcxproj
    Source\Project64-video\Project64-video.vcxproj
    Source\Project64-rsp\Project64-rsp.vcxproj
    Source\nragev20\NRage_Input_V2.vcxproj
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

echo [4/8] Checking bundled dependencies...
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

echo [5/8] Checking tools...
if "%BUILD_INSTALLER%"=="1" (
    set "ISCC=%ROOT%\Bin\Inno Setup\ISCC.exe"
    if not exist "!ISCC!" (
        echo [ERROR] Inno Setup not found: "!ISCC!"
        goto fail
    )
    echo   Inno Setup: !ISCC!
)

set "SEVENZIP="
for /f "delims=" %%I in ('where 7z 2^>nul') do if not defined SEVENZIP set "SEVENZIP=%%I"
if not defined SEVENZIP if exist "%ProgramFiles%\7-Zip\7z.exe" set "SEVENZIP=%ProgramFiles%\7-Zip\7z.exe"
if defined SEVENZIP (
    echo   7-Zip:      !SEVENZIP!
) else (
    echo   7-Zip:      not found, using PowerShell for the ZIP files
)

set "THREADS=%NUMBER_OF_PROCESSORS%"
if not defined THREADS set "THREADS=4"

if not exist "%ROOT%\Package" mkdir "%ROOT%\Package"

echo [6/8] Building...
for %%P in (%TARGETS%) do (
    call :BuildPlatform %%P
    if errorlevel 1 goto fail
)

echo [7/8] Packaging...
if "%MAKE_PACKAGE%"=="1" (
    for %%P in (%TARGETS%) do (
        call :PackagePlatform %%P
        if errorlevel 1 goto fail
    )
) else (
    echo   Skipped ^(-nopackage^).
)

echo [8/8] Checking release files...
set "MISSING=0"
for %%P in (%TARGETS%) do (
    set "EXENAME=PJ64Plus.exe"
    call :CheckFile "%ROOT%\Bin\%%P\%CONFIG%\!EXENAME!"
    if "%BUILD_INSTALLER%"=="1" (
        call :DetectVersion %%P
        if errorlevel 1 goto fail
        call :CheckFile "%ROOT%\Package\Setup_PJ64Plus_%%P_!VERSION_TAG!.exe"
    )
)
if "!MISSING!"=="1" goto fail

echo.
echo RELEASE OK.
for %%P in (%TARGETS%) do (
    set "EXENAME=PJ64Plus.exe"
    echo   %%~P EXE: "%ROOT%\Bin\%%P\%CONFIG%\!EXENAME!"
    if "%BUILD_INSTALLER%"=="1" (
        call :DetectVersion %%P
        echo   %%~P SETUP: "%ROOT%\Package\Setup_PJ64Plus_%%P_!VERSION_TAG!.exe"
    )
    if "%MAKE_PACKAGE%"=="1" echo   %%~P ZIP: "%ROOT%\Package\PJ64Plus-%%P_!VERSION_TAG!.zip"
)
echo.
pause
endlocal & exit /B 0

:BuildPlatform
set "PJPLATFORM=%~1"
if /I "%PJPLATFORM%"=="x64" (set "VCARCH=amd64") else (set "VCARCH=x86")

echo.
echo ============================================================
echo  Building %CONFIG% ^| %PJPLATFORM%
echo ============================================================

echo   [1/2] Initializing the Visual Studio environment ^(%VCARCH%^)...
call "%VCVARSALL%" %VCARCH%
if errorlevel 1 (
    echo [ERROR] Failed to initialize the Visual Studio build environment.
    exit /B 1
)

set "MSBCOMMON=/p:Configuration=%CONFIG% /p:Platform=%PJPLATFORM% /p:SolutionDir=%ROOT%\ /p:PlatformToolset=v143"
set "MSBOPTS=/nologo /m:1 /p:MultiProcessorCompilation=true /p:MinimalRebuild=false /p:CL_MPCount=%THREADS% /clp:ErrorsOnly;Summary %MSBCOMMON%"

echo   [2/2] Building targets...
echo     - UpdateVersion ^(needed by the pre-build steps^)
"%MSBUILD%" "Source\UpdateVersion\UpdateVersion.vcxproj" %MSBOPTS% /t:Build
if errorlevel 1 exit /B 1

for %%T in (
    "Source\Project64\Project64.vcxproj"
    "Source\Project64-input\Project64-input.vcxproj"
    "Source\Project64-audio\Project64-audio.vcxproj"
    "Source\Project64-video\Project64-video.vcxproj"
    "Source\Project64-rsp\Project64-rsp.vcxproj"
    "Source\nragev20\NRage_Input_V2.vcxproj"
    "Source\GLideN64\GLideN64.vcxproj"
    "Source\GLideN64\ts2lang.vcxproj"
) do (
    echo     - %%~nxT
    "%MSBUILD%" "%%~T" %MSBOPTS% /t:Build
    if errorlevel 1 (
        echo [WARNING] %%~nxT failed; retrying once...
        "%MSBUILD%" "%%~T" %MSBOPTS% /t:Build
        if errorlevel 1 exit /B 1
    )
)

if "%BUILD_INSTALLER%"=="1" (
    echo     - Installer
    if not exist "%ROOT%\Package" mkdir "%ROOT%\Package"
    "%ROOT%\Bin\Inno Setup\ISCC.exe" /dConfiguration=%CONFIG% /dPlatform=%PJPLATFORM% "%ROOT%\Source\Installer\Installer.iss"
    if errorlevel 1 (
        echo [ERROR] The installer failed to build.
        exit /B 1
    )
)

for %%F in (
    "Plugin\%PJPLATFORM%\Audio\Project64-Audio.dll"
    "Plugin\%PJPLATFORM%\GFX\Project64-Video.dll"
    "Plugin\%PJPLATFORM%\GFX\GLideN64\GLideN64.dll"
    "Plugin\%PJPLATFORM%\Input\PJ64_NRage.dll"
    "Plugin\%PJPLATFORM%\Input\Project64-Input.dll"
    "Plugin\%PJPLATFORM%\RSP\Project64-RSP.dll"
) do (
    if not exist "%%~F" (
        echo [ERROR] Missing plugin: %%~F
        exit /B 1
    )
)
echo     All required plugins are present.
exit /B 0

:PackagePlatform
set "PJPLATFORM=%~1"
set "EXENAME=PJ64Plus.exe"
set "OUT=%ROOT%\Package\PJ64Plus-%PJPLATFORM%"
set "EXE=%ROOT%\Bin\%PJPLATFORM%\%CONFIG%\%EXENAME%"

if not exist "%EXE%" (
    echo [ERROR] Missing "%EXE%".
    exit /B 1
)

call :DetectVersion %PJPLATFORM%
if errorlevel 1 exit /B 1
set "ZIP=%ROOT%\Package\PJ64Plus-%PJPLATFORM%_%VERSION_TAG%.zip"

echo.
echo  Packaging %PJPLATFORM% ^( %VERSION_TAG% ^)
if exist "%OUT%" rmdir /S /Q "%OUT%" >nul 2>&1
if exist "%OUT%" (
    echo [ERROR] Could not remove "%OUT%".
    exit /B 1
)

for %%D in (
    "Config" "Config\Cheats" "Config\Enhancements" "Config\Covers"
    "Config\Covers\title_covers" "Config\Covers\box_covers"
    "Config\Cheats-User" "Config\Enhancements-User" "Lang" "licenses"
    "Plugin" "Plugin\Audio" "Plugin\GFX" "Plugin\GFX\GLideN64"
    "Plugin\Input" "Plugin\RSP" "Save" "Screenshots" "Logs" "Textures" "Scripts"
) do mkdir "%OUT%\%%~D" >nul 2>&1

call :CopyRequired "%EXE%" "%OUT%\"
if errorlevel 1 exit /B 1
if exist "%ROOT%\Bin\vcruntime140_1.dll" copy /Y "%ROOT%\Bin\vcruntime140_1.dll" "%OUT%\" >nul

rem Seed data only. User files such as Project64.cfg, caches, notes and
rem Project64.rdb.user are deliberately not copied.
for %%F in (Audio.rdb Video.rdb Project64.rdb Project64.rdx Project64.sc3) do (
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
    if exist "%ROOT%\Plugin\%PJPLATFORM%\Audio\%%F" copy /Y "%ROOT%\Plugin\%PJPLATFORM%\Audio\%%F" "%OUT%\Plugin\Audio\" >nul
)
for %%F in (Project64-Video.dll Jabo_Direct3D8.dll) do (
    if exist "%ROOT%\Plugin\%PJPLATFORM%\GFX\%%F" copy /Y "%ROOT%\Plugin\%PJPLATFORM%\GFX\%%F" "%OUT%\Plugin\GFX\" >nul
)
for %%F in (PJ64_NRage.dll Project64-Input.dll) do (
    call :CopyRequired "%ROOT%\Plugin\%PJPLATFORM%\Input\%%F" "%OUT%\Plugin\Input\"
    if errorlevel 1 exit /B 1
)
call :CopyRequired "%ROOT%\Plugin\%PJPLATFORM%\RSP\Project64-RSP.dll" "%OUT%\Plugin\RSP\"
if errorlevel 1 exit /B 1

call :CopyRequired "%ROOT%\Plugin\%PJPLATFORM%\GFX\GLideN64\GLideN64.dll" "%OUT%\Plugin\GFX\GLideN64\"
if errorlevel 1 exit /B 1
rem GLideN64.ini is generated at runtime and contains absolute paths for the
rem machine that ran the plugin, so it is not shipped. GLideN64 creates a clean
rem one on first start. Fork-specific overrides live in GLideN64.custom.ini.
if exist "%ROOT%\Plugin\%PJPLATFORM%\GFX\GLideN64\GLideN64.custom.ini" copy /Y "%ROOT%\Plugin\%PJPLATFORM%\GFX\GLideN64\GLideN64.custom.ini" "%OUT%\Plugin\GFX\GLideN64\" >nul
rem Shader caches are GPU/driver specific and are rebuilt on demand.
for %%D in (shaders translations) do (
    if exist "%ROOT%\Plugin\%PJPLATFORM%\GFX\GLideN64\%%D" (
        call :CopyTree "%ROOT%\Plugin\%PJPLATFORM%\GFX\GLideN64\%%D" "%OUT%\Plugin\GFX\GLideN64\%%D"
        if errorlevel 1 exit /B 1
    )
)

if exist "%ROOT%\JS-API-Documentation.html" copy /Y "%ROOT%\JS-API-Documentation.html" "%OUT%\" >nul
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
    echo This build was packaged for %PJPLATFORM%.
    echo Third-party licenses are in the licenses folder.
) > "%OUT%\README.txt"

call :CreateZip "%OUT%" "%ZIP%" "PJ64Plus-%PJPLATFORM%" 9
if errorlevel 1 exit /B 1

echo   Folder: %OUT%
if exist "%ZIP%" for %%Z in ("%ZIP%") do echo   ZIP:    %%~fZ ^(%%~zZ bytes^)
exit /B 0

:DetectVersion
rem Use the release version of the built executable so the installer and the
rem portable ZIP carry the same short version (for example v4.5.1).
set "PJPLATFORM=%~1"
if not defined PJPLATFORM set "PJPLATFORM=Win32"
set "EXENAME=PJ64Plus.exe"
set "VERSION_TAG="
for /f "usebackq delims=" %%V in (`powershell -NoProfile -ExecutionPolicy Bypass -Command "try { $v = (Get-Item '!ROOT!\Bin\!PJPLATFORM!\!CONFIG!\!EXENAME!').VersionInfo.FileVersionRaw; '{0}.{1}.{2}' -f $v.Major, $v.Minor, $v.Build } catch { '' }"`) do set "VERSION_TAG=v%%V"
if not defined VERSION_TAG (
    echo [ERROR] Could not determine the program version from "%EXENAME%".
    exit /B 1
)
echo   Version:   !VERSION_TAG! ^(!PJPLATFORM!^)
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
echo Usage: build_source.bat [Win32^|x64^|all] [options]
echo.
echo   Default        Build Release for Win32 and x64 with all plugins,
echo                  the Inno Setup installer and Package\PJ64Plus-^<platform^>.zip.
echo   Win32 / x64    Build one platform only.
echo   -installer     Build the installer (default).
echo   -noinstaller   Skip the Inno Setup installer.
echo   -nopackage     Skip the portable ZIP packages.
echo   -help          Show this help.
echo.
pause
endlocal & exit /B 1

:fail
echo.
echo RELEASE FAILED.
echo.
pause
endlocal & exit /B 1



