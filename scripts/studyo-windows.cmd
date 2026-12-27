@echo off
setlocal
pushd "%~dp0" || exit /b 1
set "SDL_AUDIO_DRIVER=dummy"
if exist "lvp_icd.x86_64.json" (
  set "VK_DRIVER_FILES=%CD%\lvp_icd.x86_64.json"
  set "PATH=%CD%;%PATH%"
)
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
findstr /x /l /c:"guard_bundle_ok atomic=5" "%run%\guard.log" || goto fail
findstr /x /l /c:"guard_ok rules=protected" "%run%\guard.log" || goto fail
mathot-editor.exe --test-guard-reopen "%run%\b\project.mtproj" >"%run%\guard-reopen.log" 2>&1
if errorlevel 1 goto fail
findstr /x /l /c:"guard_settings_ok frames=2 life=600 volume=0.700" "%run%\guard-reopen.log" || goto fail
findstr /x /l /c:"guard_tiles_ok bg=1 fg=1 col=1" "%run%\guard-reopen.log" || goto fail
mathot-editor.exe --test-guard-reopen "%run%\a\project.mtproj" >"%run%\guard-reopen-a.log" 2>&1
if errorlevel 1 goto fail
findstr /x /l /c:"guard_bundle_reopen_ok nodes=2 col=1 rules=2 frames=1 life=600 play=ok" "%run%\guard-reopen-a.log" || goto fail
mathot-editor.exe --test-layout-save "%run%\layout.cfg" >"%run%\layout-save.log" 2>&1
if errorlevel 1 goto fail
findstr /b /l /c:"layout_save_ok " "%run%\layout-save.log" || goto fail
mathot-editor.exe --test-layout-reload "%run%\layout.cfg" >"%run%\layout-reload.log" 2>&1
if errorlevel 1 goto fail
findstr /b /l /c:"layout_reload_reset_ok " "%run%\layout-reload.log" || goto fail
pushd "%run%" || goto fail
"%~dp0mathot-editor.exe" --test-rules "%~dp0fixtures\audio\tone.wav" >"%run%\rules.log" 2>&1
set "rc=%errorlevel%"
popd
if not "%rc%"=="0" goto fail
findstr /x /l /c:"rules_ok speed=6 timer_ms=600 target=5 audio=tone2.wav del=1 move_up=1 move_down=1 undo=1 diag_errors=3" "%run%\rules.log" || goto fail
set "option="
set "score=10"
set "expected=max_x=0.500 final_x=-1.700 audio=1 score=10 restarts=1"
call :compare fast || goto fail
set "project=%run%\yavas"
set "option=--slow"
set "score=0"
set "expected=max_x=-1.717 final_x=-2.300 audio=0 score=0 restarts=1"
call :compare slow || goto fail
mathot-editor.exe --test-export-game "%run%\oyun" "%run%\export-win" >"%run%\export.log" 2>&1
if errorlevel 1 goto fail
findstr /x /l /c:"export_game_ok files=6 guard=preserved" "%run%\export.log" || goto fail
call "%run%\export-win\oyna.bat" --smoke-frames 5 >"%run%\export-play.log" 2>&1
if errorlevel 1 goto fail
findstr /b /l /c:"PLAYER_PROJECT_OK nodes=2 rules=4 frames=5" "%run%\export-play.log" || goto fail
mathot-editor.exe --test-tree-search >"%run%\tree-search.log" 2>&1
if errorlevel 1 goto fail
findstr /b /l /c:"tree_search_ok matches=2" "%run%\tree-search.log" || goto fail
mathot-editor.exe --test-multi-scene "%run%\multi" >"%run%\multi.log" 2>&1
if errorlevel 1 goto fail
findstr /x /l /c:"multi_scene_ok scenes=2 s1_nodes=1 s2_nodes=2 switch=scene2" "%run%\multi.log" || goto fail
mathot-editor.exe --test-multi-scene-reopen "%run%\multi\project.mtproj" >"%run%\multi-reopen.log" 2>&1
if errorlevel 1 goto fail
findstr /x /l /c:"multi_scene_reopen_ok scenes=2 s1_nodes=1 s2_nodes=2" "%run%\multi-reopen.log" || goto fail
mathot-player.exe --project "%run%\multi" --smoke-frames 20 >"%run%\multi-player.log" 2>&1
if errorlevel 1 goto fail
findstr /x /l /c:"PLAYER_PROJECT_OK nodes=2 rules=0 frames=20 score=0" "%run%\multi-player.log" || goto fail
findstr /x /l /c:"PLAYER_SCENE_SWITCH target=scenes/scene2.mtscene count=1 nodes=2" "%run%\multi-player.log" || goto fail
mathot-editor.exe --test-export-game "%run%\multi" "%run%\export-multi" >"%run%\export-multi.log" 2>&1
if errorlevel 1 goto fail
findstr /x /l /c:"export_game_ok files=6 guard=preserved" "%run%\export-multi.log" || goto fail
mkdir "%run%\Temiz Sistem"
move "%run%\export-multi" "%run%\Temiz Sistem\Oyun Paketi Test" >nul || goto fail
call "%run%\Temiz Sistem\Oyun Paketi Test\oyna.bat" --smoke-frames 20 >"%run%\export-multi-play.log" 2>&1
if errorlevel 1 goto fail
findstr /x /l /c:"PLAYER_PROJECT_OK nodes=2 rules=0 frames=20 score=0" "%run%\export-multi-play.log" || goto fail
findstr /x /l /c:"PLAYER_SCENE_SWITCH target=scenes/scene2.mtscene count=1 nodes=2" "%run%\export-multi-play.log" || goto fail
mathot-editor.exe --test-asset-search "%run%\varlik" "%CD%\fixtures\images\red.png" >"%run%\asset-search.log" 2>&1
if errorlevel 1 goto fail
findstr /x /l /c:"asset_search_ok matches=2 dup=relative cleared=1" "%run%\asset-search.log" || goto fail
mathot-editor.exe --test-duplicate "%run%\cogalt" >"%run%\dup.log" 2>&1
if errorlevel 1 goto fail
findstr /x /l /c:"duplicate_ok nodes=2 unique_id=1 undo=1 redo=1" "%run%\dup.log" || goto fail
mathot-editor.exe --test-duplicate-reopen "%run%\cogalt\project.mtproj" >"%run%\dup-reopen.log" 2>&1
if errorlevel 1 goto fail
findstr /x /l /c:"duplicate_reopen_ok nodes=2 unique_id=1 asset_match=1" "%run%\dup-reopen.log" || goto fail
mathot-editor.exe --test-reorder "%run%\sirala" >"%run%\reorder.log" 2>&1
if errorlevel 1 goto fail
findstr /x /l /c:"reorder_ok nodes=2 swapped=1 undo=1 redo=1" "%run%\reorder.log" || goto fail
mathot-editor.exe --test-reorder-reopen "%run%\sirala\project.mtproj" >"%run%\reorder-reopen.log" 2>&1
if errorlevel 1 goto fail
findstr /x /l /c:"reorder_reopen_ok nodes=2 swapped=1" "%run%\reorder-reopen.log" || goto fail
mathot-editor.exe --test-quick-keys "%run%\kisayol" >"%run%\qk.log" 2>&1
if errorlevel 1 goto fail
findstr /x /l /c:"quick_keys_ok visible=0 deg=0 scale=1.0 undo=1 redo=1" "%run%\qk.log" || goto fail
mathot-editor.exe --test-quick-keys-reopen "%run%\kisayol\project.mtproj" >"%run%\qk-reopen.log" 2>&1
if errorlevel 1 goto fail
findstr /x /l /c:"quick_keys_reopen_ok visible=0 deg=0 scale=1.0 focus=1" "%run%\qk-reopen.log" || goto fail
mathot-editor.exe --test-rebind "%run%\rebind" "%CD%\fixtures\images\red.png" >"%run%\rebind.log" 2>&1
if errorlevel 1 goto fail
findstr /x /l /c:"rebind_ok asset=assets/red.png undo=1 redo=1" "%run%\rebind.log" || goto fail
mathot-editor.exe --test-rebind-reopen "%run%\rebind\project.mtproj" >"%run%\rebind-reopen.log" 2>&1
if errorlevel 1 goto fail
findstr /x /l /c:"rebind_reopen_ok asset=assets/red.png" "%run%\rebind-reopen.log" || goto fail
mathot-editor.exe --test-multi-ops "%run%\multi-ops" >"%run%\multi-ops.log" 2>&1
if errorlevel 1 goto fail
findstr /x /l /c:"multi_ops_ok sel=2 move=1 hide=2 lock=2 play_guard=1 del=2 undo=1 redo=1" "%run%\multi-ops.log" || goto fail
mathot-editor.exe --test-multi-ops-reopen "%run%\multi-ops\project.mtproj" >"%run%\multi-ops-reopen.log" 2>&1
if errorlevel 1 goto fail
findstr /x /l /c:"multi_ops_reopen_ok count=2" "%run%\multi-ops-reopen.log" || goto fail
mathot-editor.exe --test-marquee-align "%run%\marquee-align" >"%run%\marquee-align.log" 2>&1
if errorlevel 1 goto fail
findstr /x /l /c:"marquee_align_ok box=2 drag=2 align_l=1 align_t=1 align_r=1 align_b=1 align_h=1 align_v=1 undo=1 redo=1" "%run%\marquee-align.log" || goto fail
mathot-editor.exe --test-marquee-align-reopen "%run%\marquee-align\project.mtproj" >"%run%\marquee-align-reopen.log" 2>&1
if errorlevel 1 goto fail
findstr /x /l /c:"marquee_align_reopen_ok aligned=1 locked_intact=1" "%run%\marquee-align-reopen.log" || goto fail
mathot-editor.exe --test-lock-node "%run%\lock-node" >"%run%\lock-node.log" 2>&1
if errorlevel 1 goto fail
findstr /x /l /c:"lock_node_ok locked=1 guard_del=1 guard_move=1 guard_rot=1 play_guard=1 unlocked_move=1 dirty=1 atomic=1" "%run%\lock-node.log" || goto fail
mathot-editor.exe --test-lock-node-reopen "%run%\lock-node\project.mtproj" >"%run%\lock-node-reopen.log" 2>&1
if errorlevel 1 goto fail
findstr /x /l /c:"lock_node_reopen_ok locked=1 guard=1" "%run%\lock-node-reopen.log" || goto fail
mathot-editor.exe --test-perf-hud >"%run%\perf-hud.log" 2>&1
if errorlevel 1 goto fail
findstr /x /l /c:"perf_hud_ok toggle=1 play=1 clean=1" "%run%\perf-hud.log" || goto fail
mathot-editor.exe --test-rule-trace-ui >"%run%\rule-trace-ui.log" 2>&1
if errorlevel 1 goto fail
findstr /x /l /c:"rule_trace_ui_ok parity=1 move=1 score=1 step=1 clean=1" "%run%\rule-trace-ui.log" || goto fail
mathot-editor.exe --test-prefab-ui "%run%\prefab-ui" >"%run%\prefab-ui.log" 2>&1
if errorlevel 1 goto fail
findstr /x /l /c:"prefab_ui_ok saved=1 placed=3 refs=2 scale=1.80 ovr=1.00 undo=1 redo=1 atomic=1 s2=1" "%run%\prefab-ui.log" || goto fail
mathot-editor.exe --test-prefab-ui-reopen "%run%\prefab-ui\project.mtproj" >"%run%\prefab-ui-reopen.log" 2>&1
if errorlevel 1 goto fail
findstr /x /l /c:"prefab_ui_reopen_ok count=3 refs=1 synced=2.40 kept=1.00 undo=1 redo=1 reset=2.40 detach=1 s2_sync=2.40 broken_jump=1" "%run%\prefab-ui-reopen.log" || goto fail
mathot-editor.exe --test-recovery-prep "%run%\recovery-ui" >"%run%\rec-prep.log" 2>&1
if errorlevel 1 goto fail
findstr /x /l /c:"recovery_prep_ok" "%run%\rec-prep.log" || goto fail
copy /y "%run%\recovery-ui\scenes\main.mtscene.autosave" "%run%\recovery-ui.autosave.bak" >nul || goto fail
mathot-editor.exe --test-recovery-discard "%run%\recovery-ui" >"%run%\rec-disc.log" 2>&1
if errorlevel 1 goto fail
findstr /x /l /c:"recovery_discard_ok x=0.00 y=0.00 ui=1 play_guard=1" "%run%\rec-disc.log" || goto fail
copy /y "%run%\recovery-ui.autosave.bak" "%run%\recovery-ui\scenes\main.mtscene.autosave" >nul || goto fail
mathot-editor.exe --test-recovery-corrupt "%run%\recovery-ui" >"%run%\rec-corrupt.log" 2>&1
if errorlevel 1 goto fail
findstr /x /l /c:"recovery_corrupt_ok preserved=1 x=0.00 y=0.00" "%run%\rec-corrupt.log" || goto fail
copy /y "%run%\recovery-ui.autosave.bak" "%run%\recovery-ui\scenes\main.mtscene.autosave" >nul || goto fail
mathot-editor.exe --test-recovery-apply "%run%\recovery-ui" >"%run%\rec-apply.log" 2>&1
if errorlevel 1 goto fail
findstr /x /l /c:"recovery_apply_ok x=4.25 y=-1.50 ui=1 undo=1 redo=1" "%run%\rec-apply.log" || goto fail
mathot-editor.exe --test-recovery-verify "%run%\recovery-ui" >"%run%\rec-verify.log" 2>&1
if errorlevel 1 goto fail
findstr /l /c:"x=4.25 y=-1.50" "%run%\rec-verify.log" || goto fail
mathot-editor.exe --test-overlap-pick >"%run%\overlap-pick.log" 2>&1
if errorlevel 1 goto fail
findstr /x /l /c:"overlap_pick_ok cycle=1,2,3,1 hidden_skip=1 play_guard=1 empty_clear=1 clean=1" "%run%\overlap-pick.log" || goto fail
mathot-editor.exe --test-grid-step >"%run%\grid-step.log" 2>&1
if errorlevel 1 goto fail
findstr /x /l /c:"grid_step_ok sizes=0.50,1.00,2.00,0.25 nudge_1=1.00 nudge_025=0.25 clean=1" "%run%\grid-step.log" || goto fail
mkdir "%run%\anim" || goto fail
pushd "%run%\anim" || goto fail
"%~dp0mathot-editor.exe" --test-anim-save >"%run%\anim-save.log" 2>&1
set "rc=%errorlevel%"
popd
if not "%rc%"=="0" goto fail
findstr /x /l /c:"anim_save_ok frames=3 del=1 play_guard=1 mode=1" "%run%\anim-save.log" || goto fail
pushd "%run%\anim" || goto fail
"%~dp0mathot-editor.exe" --test-anim-reload >"%run%\anim-reload.log" 2>&1
set "rc=%errorlevel%"
popd
if not "%rc%"=="0" goto fail
findstr /x /l /c:"anim_reload_ok frames=3 order=0,2,1 ms=150,200,100 samples=18" "%run%\anim-reload.log" || goto fail
echo WINDOWS_PROJECT_OK
popd
exit /b 0

:compare
set "case=%~1"
mathot-editor.exe --test-nocode-build "%project%" "%CD%\fixtures\images\red.png" "%CD%\fixtures\images\green.png" "%CD%\fixtures\audio\tone.wav" %option% >"%run%\%case%-build.log" 2>&1
if errorlevel 1 exit /b 1
findstr /x /l /c:"nocode_build %expected%" "%run%\%case%-build.log" || exit /b 1
findstr /b /l /c:"project_frame=" "%run%\%case%-build.log" >"%run%\%case%-build.frames" || exit /b 1
call :play 60 --test-nocode-play --test-right || exit /b 1
call :play 40 --test-nocode-paced --test-right-paced || exit /b 1
exit /b 0

:play
set "series=%case%-%1"
mathot-editor.exe %2 "%project%" %option% >"%run%\%series%-play.log" 2>&1
if errorlevel 1 exit /b 1
findstr /x /l /c:"nocode_play %expected%" "%run%\%series%-play.log" || exit /b 1
mathot-player.exe --project "%project%" --smoke-frames %1 %3 >"%run%\%series%-player.log" 2>&1
if errorlevel 1 exit /b 1
findstr /x /l /c:"PLAYER_PROJECT_OK nodes=2 rules=4 frames=%1 score=%score%" "%run%\%series%-player.log" || exit /b 1
findstr /x /l /c:"nocode_player %expected%" "%run%\%series%-player.log" || exit /b 1
for %%i in (play player) do (
  findstr /b /l /c:"project_frame=" "%run%\%series%-%%i.log" >"%run%\%series%-%%i.frames" || exit /b 1
)
findstr /b /l /c:"project_frame=60 " "%run%\%series%-play.frames" >nul || exit /b 1
if "%1"=="60" (
  fc /b "%run%\%case%-build.frames" "%run%\%series%-play.frames" >nul || exit /b 1
)
fc /b "%run%\%series%-play.frames" "%run%\%series%-player.frames" >nul || exit /b 1
echo WINDOWS_FRAMES_OK %case% %1
exit /b 0

:fail
type "%run%\*.log"
echo WINDOWS_PROJECT_FAILED
popd
exit /b 1
