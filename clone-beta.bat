@echo off
setlocal EnableExtensions

rem Usage: clone-beta.bat [repolink] [foldername] [branch]
rem   repolink   - URL or local path to clone from (default: folder containing this bat)
rem   foldername - destination folder (default: P64Plus_beta_tester beside this bat)
rem   branch     - branch to check out (default: beta/p64plus)

set "REPO=%~1"
set "FOLDER=%~2"
set "BRANCH=%~3"

if "%REPO%"=="" set "REPO=%~dp0."
if "%FOLDER%"=="" set "FOLDER=%~dp0..\P64Plus_beta_tester"
if "%BRANCH%"=="" set "BRANCH=beta/p64plus"

rem Resolve the target to an absolute path so relative names and .. work.
for %%I in ("%FOLDER%") do set "FOLDER=%%~fI"

where git >nul 2>&1
if errorlevel 1 (
    echo [ERROR] Git was not found in PATH. Install Git: https://git-scm.com/downloads
    exit /b 1
)

if exist "%FOLDER%" (
    echo [ERROR] "%FOLDER%" already exists.
    echo          Choose another folder name or remove the existing one first.
    exit /b 1
)

echo [1/1] Cloning %BRANCH% ...
echo       From: %REPO%
echo       To:   %FOLDER%
echo.

git clone -b "%BRANCH%" "%REPO%" "%FOLDER%"
if errorlevel 1 (
    echo [ERROR] git clone failed.
    exit /b 1
)

echo.
echo CLONE OK: "%FOLDER%"
echo Start de build zelf met build-win32.bat of build-x64.bat in die map.
endlocal
exit /b 0
