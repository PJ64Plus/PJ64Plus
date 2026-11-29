@echo off
rem Complete Release build for 64-bit Project64, including all required plugins.
call "%~dp0build.bat" Release x64 rebuild -allplugins
exit /B %ERRORLEVEL%
