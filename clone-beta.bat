@echo off
setlocal EnableExtensions

rem Usage: clone-beta.bat [repolink] [foldername] [branch]
rem Defaults: local beta repo, P64Plus_beta_tester, beta/p64plus

set "REPO=%~1"
set "FOLDER=%~2"
set "BRANCH=%~3"

if "%REPO%"=="" set "REPO=D:\AI\projects\project64"
if "%FOLDER%"=="" set "FOLDER=P64Plus_beta_tester"
if "%BRANCH%"=="" set "BRANCH=beta/p64plus"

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

for %%I in ("%FOLDER%") do set "TARGET=%%~fI"

echo.
echo CLONE OK: "%TARGET%"
echo Start de build zelf met build-win32.bat of build-x64.bat in die map.
endlocal
exit /b 0
