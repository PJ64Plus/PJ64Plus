@echo off
rem Complete Release build for 32-bit Project64, including all required plugins.
call "%~dp0build.bat" Release Win32 rebuild -allplugins
exit /B %ERRORLEVEL%
