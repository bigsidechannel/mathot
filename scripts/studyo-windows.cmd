@echo off
setlocal
pushd "%~dp0" || exit /b 1
set "SDL_AUDIO_DRIVER=dummy"
if exist "lvp_icd.x86_64.json" set "VK_DRIVER_FILES=%CD%\lvp_icd.x86_64.json"
set "run=%TEMP%\mathot-%RANDOM%-%RANDOM%"
mkdir "%run%" || exit /b 1
set "project=%run%\oyun"
set "expected=max_x=0.500 final_x=-1.700 audio=1 score=10 restarts=1"
echo Test: "%run%"
if exist COMMIT type COMMIT
if exist mathot_device_test.exe (
  mathot_device_test.exe >"%run%\device.log" 2>&1
  if errorlevel 1 goto fail
  type "%run%\device.log"
)
mathot-editor.exe --test-guard "%run%\a" "%run%\b" >"%run%\guard.log" 2>&1
if errorlevel 1 goto fail
findstr /x /l /c:"guard_ok rules=protected" "%run%\guard.log" || goto fail
mathot-editor.exe --test-nocode-build "%project%" "%CD%\fixtures\images\red.png" "%CD%\fixtures\images\green.png" "%CD%\fixtures\audio\tone.wav" >"%run%\build.log" 2>&1
if errorlevel 1 goto fail
findstr /x /l /c:"nocode_build %expected%" "%run%\build.log" || goto fail
mathot-editor.exe --test-nocode-play "%project%" >"%run%\play.log" 2>&1
if errorlevel 1 goto fail
findstr /x /l /c:"nocode_play %expected%" "%run%\play.log" || goto fail
mathot-player.exe --project "%project%" --smoke-frames 60 --test-right >"%run%\player.log" 2>&1
if errorlevel 1 goto fail
findstr /x /l /c:"PLAYER_PROJECT_OK nodes=2 rules=4 frames=60 score=10" "%run%\player.log" || goto fail
findstr /x /l /c:"nocode_player %expected%" "%run%\player.log" || goto fail
echo WINDOWS_PROJECT_OK
popd
exit /b 0
:fail
type "%run%\*.log"
echo WINDOWS_PROJECT_FAILED
popd
exit /b 1
