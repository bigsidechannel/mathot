@echo off
setlocal
pushd "%~dp0" || exit /b 1
set "project=%TEMP%\Mathot-pad-%RANDOM%-%RANDOM%"
if exist "%project%" goto fail
echo Project: "%project%"
mathot-editor.exe --test-input-ui-build "%project%"
if errorlevel 1 goto fail
mathot-player.exe --project "%project%"
if errorlevel 1 goto fail
popd
exit /b 0
:fail
echo Menu test failed. Please save the error message.
pause
popd
exit /b 1
