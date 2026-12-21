@echo off
setlocal
pushd "%~dp0" || exit /b 1
set "SDL_AUDIO_DRIVER=dummy"
if exist "lvp_icd.x86_64.json" set "VK_DRIVER_FILES=%CD%\lvp_icd.x86_64.json"
set "run=%TEMP%\mathot-%RANDOM%-%RANDOM%"
mkdir "%run%" || exit /b 1
set "project=%run%\oyun"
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
set "option="
set "score=10"
set "expected=max_x=0.500 final_x=-1.700 audio=1 score=10 restarts=1"
call :compare fast || goto fail
set "project=%run%\yavas"
set "option=--slow"
set "score=0"
set "expected=max_x=-1.717 final_x=-2.300 audio=0 score=0 restarts=1"
call :compare slow || goto fail
echo WINDOWS_PROJECT_OK
popd
exit /b 0

:compare
set "case=%~1"
mathot-editor.exe --test-nocode-build "%project%" "%CD%\fixtures\images\red.png" "%CD%\fixtures\images\green.png" "%CD%\fixtures\audio\tone.wav" %option% >"%run%\%case%-build.log" 2>&1
if errorlevel 1 exit /b 1
findstr /x /l /c:"nocode_build %expected%" "%run%\%case%-build.log" || exit /b 1
mathot-editor.exe --test-nocode-play "%project%" %option% >"%run%\%case%-play.log" 2>&1
if errorlevel 1 exit /b 1
findstr /x /l /c:"nocode_play %expected%" "%run%\%case%-play.log" || exit /b 1
mathot-player.exe --project "%project%" --smoke-frames 60 --test-right >"%run%\%case%-player.log" 2>&1
if errorlevel 1 exit /b 1
findstr /x /l /c:"PLAYER_PROJECT_OK nodes=2 rules=4 frames=60 score=%score%" "%run%\%case%-player.log" || exit /b 1
findstr /x /l /c:"nocode_player %expected%" "%run%\%case%-player.log" || exit /b 1
for %%i in (build play player) do (
  findstr /b /l /c:"project_frame=" "%run%\%case%-%%i.log" >"%run%\%case%-%%i.frames" || exit /b 1
)
findstr /b /l /c:"project_frame=60 " "%run%\%case%-play.frames" >nul || exit /b 1
fc /b "%run%\%case%-build.frames" "%run%\%case%-play.frames" >nul || exit /b 1
fc /b "%run%\%case%-play.frames" "%run%\%case%-player.frames" >nul || exit /b 1
echo WINDOWS_FRAMES_OK %case% 60
exit /b 0

:fail
type "%run%\*.log"
echo WINDOWS_PROJECT_FAILED
popd
exit /b 1
