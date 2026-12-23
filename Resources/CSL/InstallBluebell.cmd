@echo off
setlocal EnableExtensions DisableDelayedExpansion
pushd "%~dp0" || goto folderError
"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoProfile -ExecutionPolicy Bypass -File ".\InstallBluebell-do.ps1"
set "result=%errorlevel%"
popd
if "%result%"=="0" goto done
echo Installer exited with code %result%. See the message above.
goto support

:folderError
set "result=1"
echo Cannot open the installer folder "%~dp0".

:support
echo Support: https://forums.x-plane.org/forums/forum/457-livetraffic-support/

:done
pause
exit /b %result%
