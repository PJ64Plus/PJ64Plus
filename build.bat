@echo off
setlocal EnableExtensions EnableDelayedExpansion

cd /d "%~dp0"
set "ROOT=%CD%"

set "BUILDCONFIG=Release"
set "BUILDPLATFORM=Win32"
set "ACTION=Build"
set "INIT_SUBMODULES=1"
set "BUILD_INSTALLER=0"
set "BUILD_ALLPLUGINS=0"
set "BUILD_INPUT=0"
set "BUILD_GLIDEN64=0"
set "MAKE_PACKAGE=0"
set "VERBOSE=0"

:parse_args
if "%~1"=="" goto args_done
set "KNOWN=0"
set "ARG=%~1"

if /I "%ARG%"=="debug"         (set "BUILDCONFIG=Debug"         & set "KNOWN=1")
if /I "%ARG%"=="release"       (set "BUILDCONFIG=Release"       & set "KNOWN=1")
if /I "%ARG%"=="win32"         (set "BUILDPLATFORM=Win32"       & set "KNOWN=1")
if /I "%ARG%"=="x64"           (set "BUILDPLATFORM=x64"         & set "KNOWN=1")
if /I "%ARG%"=="rebuild"       (set "ACTION=Rebuild"       & set "KNOWN=1")
if /I "%ARG%"=="clean"         (set "ACTION=Clean"         & set "KNOWN=1")
if /I "%ARG%"=="-nosubmodules" (set "INIT_SUBMODULES=0"    & set "KNOWN=1")
if /I "%ARG%"=="-installer"    (set "BUILD_INSTALLER=1"    & set "KNOWN=1")
if /I "%ARG%"=="-allplugins"   (set "BUILD_ALLPLUGINS=1"   & set "KNOWN=1")
if /I "%ARG%"=="-input"        (set "BUILD_INPUT=1"        & set "KNOWN=1")
if /I "%ARG%"=="-gliden64"     (set "BUILD_GLIDEN64=1"     & set "KNOWN=1")
if /I "%ARG%"=="-package"      (set "MAKE_PACKAGE=1"       & set "KNOWN=1")
if /I "%ARG%"=="-verbose"      (set "VERBOSE=1"            & set "KNOWN=1")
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

echo Project64 build script
echo   Config:      %BUILDCONFIG%
echo   Platform:    %BUILDPLATFORM%
echo   Action:      %ACTION%
echo.

echo [1/7] Checking Git...
set "GIT="
for /f "delims=" %%I in ('where git 2^>nul') do if not defined GIT set "GIT=%%I"
if not defined GIT (
    echo [ERROR] Git was not found in PATH. Install Git: https://git-scm.com/downloads
    goto fail
)
git rev-parse --is-inside-work-tree >nul 2>&1
if errorlevel 1 (
    echo [ERROR] "%ROOT%" is not a Git work tree. Clone the repository first.
    goto fail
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
for %%F in (Project64.sln Source\Project64\Project64.vcxproj Source\Project64-input\Project64-input.vcxproj Source\GLideN64\GLideN64.vcxproj Source\UpdateVersion\UpdateVersion.vcxproj external\sdl.vcxproj PropertySheets\Platform.props) do (
    if not exist "%%F" (
        echo [ERROR] Missing file: %%F
        set "MISSING=1"
    )
)
if "!MISSING!"=="1" goto fail

echo [4/7] Checking git submodules...
if "%INIT_SUBMODULES%"=="1" (
    set "NEED_SUBMODULES=0"
    if not exist "external\sdl\include\SDL.h" set "NEED_SUBMODULES=1"
    if not exist "Source\GLideN64\Source\src\GLideN64.cpp" set "NEED_SUBMODULES=1"
    if "!NEED_SUBMODULES!"=="1" (
        echo   Fetching submodules: GLideN64 and SDL...
        git submodule update --init --recursive
        if errorlevel 1 (
            echo [ERROR] Could not initialize the git submodules. Check your network/proxy and retry.
            goto fail
        )
    ) else (
        echo   Submodules are present.
    )
) else (
    echo   Skipped ^(-nosubmodules^).
)

echo [5/7] Checking optional tools...
if "%BUILD_INSTALLER%"=="1" if not exist "Bin\Inno Setup\ISCC.exe" (
    echo [ERROR] Inno Setup not found: "%ROOT%\Bin\Inno Setup\ISCC.exe"
    goto fail
)
if "%BUILD_GLIDEN64%"=="1" if not exist "Source\GLideN64\Source\src\GLideN64.cpp" (
    echo [ERROR] GLideN64 submodule is missing. Run without -nosubmodules.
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

set "MSBOPTS=/nologo /m:1 /clp:ErrorsOnly;Summary /p:Configuration=%BUILDCONFIG% /p:Platform=%BUILDPLATFORM% /p:SolutionDir=%ROOT%\"
if "%VERBOSE%"=="1" set "MSBOPTS=/nologo /m:1 /v:normal /p:Configuration=%BUILDCONFIG% /p:Platform=%BUILDPLATFORM% /p:SolutionDir=%ROOT%\"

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
set "RUNTIMECONFIG=%ROOT%\Bin\%BUILDPLATFORM%\%BUILDCONFIG%\Config"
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
        echo [WARNING] package_zip.cmd expects Release output; skipping the package.
    ) else (
        echo   - ZIP package
        call "Source\Script\package_zip.cmd" "project64-%BUILDPLATFORM%.zip" "%BUILDPLATFORM%"
        if errorlevel 1 goto fail
    )
)

if "%BUILD_ALLPLUGINS%"=="1" (
    echo.
    echo [Verify] Checking required plugins...
    set "MISSINGPLUGIN=0"
    for %%F in (
        "Plugin\%BUILDPLATFORM%\Audio\Project64-Audio.dll"
        "Plugin\%BUILDPLATFORM%\GFX\Project64-Video.dll"
        "Plugin\%BUILDPLATFORM%\GFX\GLideN64\GLideN64.dll"
        "Plugin\%BUILDPLATFORM%\Input\PJ64_NRage.dll"
        "Plugin\%BUILDPLATFORM%\Input\Project64-Input.dll"
        "Plugin\%BUILDPLATFORM%\RSP\Project64-RSP.dll"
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
echo BUILD OK: "%ROOT%\Bin\%BUILDPLATFORM%\%BUILDCONFIG%\Project64.exe"
endlocal & exit /B 0

:fail
echo.
echo BUILD FAILED. Fix the errors above and run build.bat again.
endlocal & exit /B 1

:usage
echo.
echo Usage: build.bat [Release^|Debug] [Win32^|x64] [rebuild^|clean] [options]
echo.
echo Options:
echo   -nosubmodules   Do not fetch GLideN64/SDL submodules
echo   -installer      Also build the Inno Setup installer ^(Win32 only; adds -allplugins^)
echo   -allplugins     Build all required plugins ^(audio, video, RSP, input, GLideN64^)
echo   -input          Also build the Project64-Input plugin
echo   -gliden64       Also build the GLideN64 plugin
echo   -package        Create a ZIP after a successful Release build ^(needs 7z; adds -allplugins^)
echo   -verbose        Show full MSBuild output
echo   -help           Show this help
echo.
echo Examples:
echo   build.bat
echo   build.bat Debug Win32
echo   build.bat Release x64 rebuild
echo   build.bat Release Win32 -installer -package
endlocal & exit /B 0
