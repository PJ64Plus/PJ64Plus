@echo off
setlocal EnableExtensions EnableDelayedExpansion

cd /d "%~dp0"
set "ROOT=%CD%"

set "BUILDCONFIG=Release"
set "BUILDPLATFORM=Win32"
set "ACTION=Build"
set "BUILD_INSTALLER=0"
set "BUILD_ALLPLUGINS=0"
set "BUILD_INPUT=0"
set "BUILD_GLIDEN64=0"
set "MAKE_PACKAGE=0"
set "VERBOSE=0"
set "FAST=0"
set "THREADS=1"
set "PLATFORM_SPECIFIED=0"

:parse_args
if "%~1"=="" goto args_done
set "KNOWN=0"
set "ARG=%~1"

if /I "%ARG%"=="debug"         (set "BUILDCONFIG=Debug"         & set "KNOWN=1")
if /I "%ARG%"=="release"       (set "BUILDCONFIG=Release"       & set "KNOWN=1")
if /I "%ARG%"=="win32"         (set "BUILDPLATFORM=Win32"       & set "KNOWN=1" & set "PLATFORM_SPECIFIED=1")
if /I "%ARG%"=="x64"           (set "BUILDPLATFORM=x64"         & set "KNOWN=1" & set "PLATFORM_SPECIFIED=1")
if /I "%ARG%"=="rebuild"       (set "ACTION=Rebuild"            & set "KNOWN=1")
if /I "%ARG%"=="clean"         (set "ACTION=Clean"              & set "KNOWN=1")
if /I "%ARG%"=="-installer"    (set "BUILD_INSTALLER=1"         & set "KNOWN=1")
if /I "%ARG%"=="-allplugins"   (set "BUILD_ALLPLUGINS=1"        & set "KNOWN=1")
if /I "%ARG%"=="-input"        (set "BUILD_INPUT=1"             & set "KNOWN=1")
if /I "%ARG%"=="-gliden64"     (set "BUILD_GLIDEN64=1"          & set "KNOWN=1")
if /I "%ARG%"=="-package"      (set "MAKE_PACKAGE=1"            & set "KNOWN=1")
if /I "%ARG%"=="-verbose"      (set "VERBOSE=1"                 & set "KNOWN=1")
if /I "%ARG%"=="-fast"         (set "FAST=1"                    & set "KNOWN=1")
if /I "%ARG%"=="-help"         goto usage
if /I "%ARG%"=="/?"            goto usage

if "%KNOWN%"=="0" (
    echo [ERROR] Unknown argument: "%ARG%"
    goto usage
)
shift
goto parse_args

:args_done
rem The installer and ZIP package expect all release plugins to be present.
if "%BUILD_INSTALLER%"=="1" set "BUILD_ALLPLUGINS=1"
if "%MAKE_PACKAGE%"=="1" set "BUILD_ALLPLUGINS=1"
if "%BUILD_ALLPLUGINS%"=="1" (
    set "BUILD_INPUT=1"
    set "BUILD_GLIDEN64=1"
)

rem Output layout of this Release source tree:
rem   Win32 -> bin\Release\   + Plugin\
rem   x64   -> bin\Release64\ + Plugin64\
if /I "%BUILDPLATFORM%"=="x64" (set "OUTSUFFIX=64") else (set "OUTSUFFIX=")
set "OUTDIR=bin\%BUILDCONFIG%%OUTSUFFIX%"
set "PLUGINDIR=Plugin%OUTSUFFIX%"

rem Without an explicit platform, build both targets with all plugins.
if "%PLATFORM_SPECIFIED%"=="0" (
    echo No platform specified: building Win32 and x64 ^(Release, all plugins^).
    echo.
    call "%~dp0build.bat" %* win32 -allplugins
    if errorlevel 1 goto fail
    call "%~dp0build.bat" %* x64 -allplugins
    if errorlevel 1 goto fail
    echo.
    echo BOTH BUILDS OK:
    echo   "%ROOT%\bin\Release\PJ64Plus.exe"
    echo   "%ROOT%\bin\Release64\Project64.exe"
    endlocal & exit /B 0
)

rem -fast uses every logical core. The default stays serial so release builds
rem are reproducible and easy to diagnose.
if "%FAST%"=="1" (
    set "THREADS=%NUMBER_OF_PROCESSORS%"
    if not defined THREADS set "THREADS=4"
)

echo Project64 build script
echo   Config:      %BUILDCONFIG%
echo   Platform:    %BUILDPLATFORM%
echo   Output:      %OUTDIR%
echo   Plugins:     %PLUGINDIR%
echo   Action:      %ACTION%
echo   Threads:     %THREADS%
echo.

echo [1/7] Checking Git...
set "GIT="
for /f "delims=" %%I in ('where git 2^>nul') do if not defined GIT set "GIT=%%I"
if not defined GIT (
    echo   Git was not found; building from the bundled sources.
) else (
    git rev-parse --is-inside-work-tree >nul 2>&1
    if errorlevel 1 (
        echo   Not a Git work tree; building from the bundled sources.
    ) else (
        echo   Git work tree detected.
    )
)

echo [2/7] Locating Visual Studio / MSBuild...
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VSINSTALL="
if exist "%VSWHERE%" (
    set "VSINFO=%TEMP%\project64_vswhere_%RANDOM%.txt"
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
set "CAND=%VSINSTALL%\MSBuild\Current\Bin\MSBuild.exe"
if exist "%CAND%" set "MSBUILD=%CAND%"
set "CAND=%VSINSTALL%\MSBuild\15.0\Bin\MSBuild.exe"
if not defined MSBUILD if exist "%CAND%" set "MSBUILD=%CAND%"
set "CAND=%VSINSTALL%\MSBuild\14.0\Bin\MSBuild.exe"
if not defined MSBUILD if exist "%CAND%" set "MSBUILD=%CAND%"
if not defined MSBUILD (
    for /f "delims=" %%I in ('where msbuild 2^>nul') do if not defined MSBUILD set "MSBUILD=%%I"
)
if not defined MSBUILD (
    echo [ERROR] MSBuild.exe was not found under: "%VSINSTALL%"
    goto fail
)

set "VCVARSALL="
set "CAND=%VSINSTALL%\VC\Auxiliary\Build\vcvarsall.bat"
if exist "%CAND%" set "VCVARSALL=%CAND%"
set "CAND=%VSINSTALL%\VC\vcvarsall.bat"
if not defined VCVARSALL if exist "%CAND%" set "VCVARSALL=%CAND%"
if not defined VCVARSALL (
    echo [ERROR] vcvarsall.bat was not found under: "%VSINSTALL%"
    echo         Install the "Desktop development with C++" workload.
    goto fail
)
echo   VS install: %VSINSTALL%
echo   MSBuild:    %MSBUILD%

if not exist "%ProgramFiles(x86)%\Windows Kits\10\Include" (
    echo [WARNING] Windows 10 SDK was not found in the default location.
)
if not exist "%VSINSTALL%\VC\Tools\MSVC" (
    echo [WARNING] No VC++ toolset found under "%VSINSTALL%\VC\Tools\MSVC".
)

echo [3/7] Checking required project files...
set "MISSING=0"
for %%F in (Project64.sln Source\Project64\Project64.vcxproj Source\Project64-input\Project64-input.vcxproj Source\GLideN64\GLideN64.vcxproj Source\GLideN64\ts2lang.vcxproj Source\UpdateVersion\UpdateVersion.vcxproj external\sdl.vcxproj PropertySheets\Platform.props) do (
    if not exist "%%F" (
        echo [ERROR] Missing file: %%F
        set "MISSING=1"
    )
)
if "!MISSING!"=="1" goto fail

echo [4/7] Checking bundled dependencies...
set "NEED_DEPENDENCIES=0"
if not exist "external\sdl\include\SDL.h" set "NEED_DEPENDENCIES=1"
if not exist "Source\GLideN64\Source\src\GLideN64.cpp" set "NEED_DEPENDENCIES=1"
if "!NEED_DEPENDENCIES!"=="1" (
    echo [ERROR] Bundled GLideN64/SDL sources are missing.
    echo         This source tree is incomplete; clone the repository again.
    goto fail
)
echo   GLideN64 and SDL sources are present.

echo [5/7] Checking optional tools...
if "%BUILD_INSTALLER%"=="1" if not exist "Bin\Inno Setup\ISCC.exe" (
    echo [ERROR] Inno Setup not found: "%ROOT%\Bin\Inno Setup\ISCC.exe"
    goto fail
)
if "%MAKE_PACKAGE%"=="1" (
    set "SEVENZ="
    for /f "delims=" %%I in ('where 7z 2^>nul') do if not defined SEVENZ set "SEVENZ=%%I"
    if not defined SEVENZ if exist "%ProgramFiles%\7-Zip\7z.exe" set "SEVENZ=%ProgramFiles%\7-Zip\7z.exe"
    if not defined SEVENZ (
        echo [ERROR] 7-Zip ^(7z.exe^) was not found. Install 7-Zip or drop -package.
        goto fail
    )
)

if /I "%BUILDPLATFORM%"=="x64" (set "VCARCH=amd64") else (set "VCARCH=x86")

rem This Release branch targets the XP toolset (v143_xp) which is usually not
rem installed. Force the plain v143 toolset so the normal VS2022 Build Tools
rem build works. Override this line if your toolset differs.
set "MSBCOMMON=/p:Configuration=%BUILDCONFIG% /p:Platform=%BUILDPLATFORM% /p:SolutionDir=%ROOT%\ /p:PlatformToolset=v143"
set "MSBOPTS=/nologo /m:1 /clp:ErrorsOnly;Summary %MSBCOMMON%"
if "%VERBOSE%"=="1" set "MSBOPTS=/nologo /m:1 /v:normal %MSBCOMMON%"
rem /MP compiles files inside one project in parallel; it cannot be combined
rem with MinimalRebuild, hence the override. Projects stay sequential (/m:1)
rem because several pre-build steps run UpdateVersion.exe, and a parallel
rem project build can relink that exe while it is in use (LNK1104).
if "%FAST%"=="1" (
    set "MSBFAST=/nologo /m:1 /p:MultiProcessorCompilation=true /p:MinimalRebuild=false /p:CL_MPCount=!THREADS!"
    set "MSBOPTS=!MSBFAST! /clp:ErrorsOnly;Summary %MSBCOMMON%"
    if "%VERBOSE%"=="1" set "MSBOPTS=!MSBFAST! /v:normal %MSBCOMMON%"
)

echo [6/7] Initializing Visual Studio environment ^(%VCARCH%^)...
call "%VCVARSALL%" %VCARCH%
if errorlevel 1 (
    echo [ERROR] Failed to initialize the Visual Studio build environment.
    goto fail
)

if /I "%ACTION%"=="Clean" (
    echo [7/7] Cleaning Project64...
    "%MSBUILD%" "Source\Project64\Project64.vcxproj" %MSBOPTS% /t:Clean
    if errorlevel 1 goto fail
    echo Clean finished.
    endlocal & exit /B 0
)

if /I "%ACTION%"=="Rebuild" (
    echo Cleaning before rebuild...
    "%MSBUILD%" "Source\Project64\Project64.vcxproj" %MSBOPTS% /t:Clean
    if errorlevel 1 goto fail
    set "ACTION=Build"
)

echo [7/7] Building...
echo   - UpdateVersion ^(needed by the pre-build steps^)
"%MSBUILD%" "Source\UpdateVersion\UpdateVersion.vcxproj" %MSBOPTS% /t:Build
if errorlevel 1 goto fail

echo   - Project64 ^(%BUILDCONFIG%^|%BUILDPLATFORM%^)
"%MSBUILD%" "Source\Project64\Project64.vcxproj" %MSBOPTS% /t:%ACTION%
if errorlevel 1 (
    echo [WARNING] Project64 build failed; retrying once without rebuilding...
    "%MSBUILD%" "Source\Project64\Project64.vcxproj" %MSBOPTS% /t:Build
    if errorlevel 1 goto fail
)

if "%BUILD_INPUT%"=="1" (
    echo   - Project64-Input plugin
    "%MSBUILD%" "Source\Project64-input\Project64-input.vcxproj" %MSBOPTS% /t:%ACTION%
    if errorlevel 1 goto fail
)

if "%BUILD_GLIDEN64%"=="1" (
    echo   - GLideN64 plugin
    "%MSBUILD%" "Source\GLideN64\GLideN64.vcxproj" %MSBOPTS% /t:%ACTION%
    if errorlevel 1 goto fail
    echo   - GLideN64 translations
    "%MSBUILD%" "Source\GLideN64\ts2lang.vcxproj" %MSBOPTS% /t:%ACTION%
    if errorlevel 1 goto fail
)

if "%BUILD_INSTALLER%"=="1" (
    if /I "%BUILDPLATFORM%"=="x64" (
        echo [WARNING] The installer project has no x64 configuration; skipping it.
    ) else (
        echo   - Installer
        "%MSBUILD%" "Source\Installer\Installer.vcxproj" %MSBOPTS% /t:%ACTION%
        if errorlevel 1 goto fail
    )
)

echo   - Covers
set "RUNTIMECONFIG=%ROOT%\%OUTDIR%\Config"
if not exist "%RUNTIMECONFIG%" mkdir "%RUNTIMECONFIG%"
if exist "%RUNTIMECONFIG%\Covers" rmdir /S /Q "%RUNTIMECONFIG%\Covers"
if exist "%ROOT%\Config\Covers" (
    xcopy /E /Y /I /Q "%ROOT%\Config\Covers\*" "%RUNTIMECONFIG%\Covers\" >nul
    if errorlevel 1 (
        echo [ERROR] Failed to copy covers.
        goto fail
    )
)

if "%MAKE_PACKAGE%"=="1" (
    if /I "%BUILDCONFIG%"=="Debug" (
        echo [WARNING] package.bat expects Release output; skipping the package.
    ) else (
        echo   - Portable package
        call "%~dp0package.bat" %BUILDPLATFORM%
        if errorlevel 1 goto fail
    )
)

if "%BUILD_ALLPLUGINS%"=="1" (
    echo.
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
)

echo.
if /I "%BUILDPLATFORM%"=="x64" (set "OUTEXE=Project64.exe") else (set "OUTEXE=PJ64Plus.exe")
echo BUILD OK: "%ROOT%\%OUTDIR%\%OUTEXE%"
endlocal & exit /B 0

:fail
echo.
echo BUILD FAILED. Fix the errors above and run build.bat again.
endlocal & exit /B 1

:usage
echo.
echo Usage: build.bat [Release^|Debug] [Win32^|x64] [rebuild^|clean] [options]
echo.
echo   Options:
echo     -allplugins   Build all plugins ^(audio, video, GLideN64, input, RSP^)
echo     -gliden64     Build the GLideN64 plugin
echo     -input        Build the Project64-Input plugin
echo     -installer    Build the installer ^(needs Inno Setup^)
echo     -package      Build a portable folder + ZIP after building
echo     -fast         Parallel compile using all CPU cores
echo     -verbose      Full MSBuild output
echo.
echo   Examples:
echo     build.bat                         Win32 + x64, Release, all plugins
echo     build.bat win32 -gliden64         Win32 only, Project64 + GLideN64
echo     build.bat release x64 -allplugins x64 Release, all plugins
echo     build.bat clean                   Clean the Win32 Release build
echo.
endlocal & exit /B 0
