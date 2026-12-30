# Geçersiz argüman, bozuk boyut ve eksik yollar pencere açmadan reddedilmeli.
set(ENV{SDL_VIDEO_DRIVER} mathot_missing_driver)

file(REMOVE_RECURSE "${TEST_DIR}")
file(MAKE_DIRECTORY
  "${TEST_DIR}/valid_proj/scenes"
  "${TEST_DIR}/missing_scene_proj"
  "${TEST_DIR}/corrupt_proj"
  "${TEST_DIR}/dir_scene"
  "${TEST_DIR}/dir_input"
  "${TEST_DIR}/dir_state")

file(WRITE "${TEST_DIR}/valid_proj/project.mtproj"
  "mathot-project-v1\nchecksum=760a49204e2d8415\nname=Test\nengine=1.43.0\nmain_scene=scenes/main.mtscene\n")
file(WRITE "${TEST_DIR}/valid_proj/scenes/main.mtscene"
  "mathot-scene-v1\nchecksum=cbf29ce484222325\n")
file(WRITE "${TEST_DIR}/missing_scene_proj/project.mtproj"
  "mathot-project-v1\nchecksum=760a49204e2d8415\nname=Test\nengine=1.43.0\nmain_scene=scenes/main.mtscene\n")
file(WRITE "${TEST_DIR}/corrupt_proj/project.mtproj" "bozuk\n")
file(WRITE "${TEST_DIR}/corrupt.pak" "bozuk_pak\n")
file(WRITE "${TEST_DIR}/valid.mtscene"
  "mathot-scene-v1\nchecksum=cbf29ce484222325\n")
file(WRITE "${TEST_DIR}/corrupt.mtscene" "bozuk\n")
file(WRITE "${TEST_DIR}/valid.input" "16666667 0 0\n")
file(WRITE "${TEST_DIR}/bad_script.txt" "0 teleport 1 2\n")
file(WRITE "${TEST_DIR}/bad_pad.txt" "0 pad_down -1\n")
file(WRITE "${TEST_DIR}/extra_pad.txt" "0 pad_up 0 1\n")
file(WRITE "${TEST_DIR}/large_pad.txt" "0 pad_up 999999999999999999999999\n")
file(WRITE "${TEST_DIR}/ok_script.txt" "0 key_down 44\n")
file(WRITE "${TEST_DIR}/bad_replay.mtrply" "BADMAGIC\n")
file(WRITE "${TEST_DIR}/ok_save.mtsave" "mathot-save-v1\nscene=scenes/main.mtscene\npos=0.0 0.0\n")
file(WRITE "${TEST_DIR}/bad_save_v99.mtsave" "mathot-save-v99\nscene=s\npos=0.0 0.0\n")
file(WRITE "${TEST_DIR}/bad_save_v2_chk.mtsave" "mathot-save-v2\nchecksum=0000000000000000\nscene=s\npos=0.0 0.0\n")

function(expect_prewindow_reject expected_regex)
  execute_process(COMMAND "${PROGRAM}" ${ARGN}
    RESULT_VARIABLE status ERROR_VARIABLE error TIMEOUT 5)
  if(NOT status STREQUAL "1" OR NOT error MATCHES "${expected_regex}"
      OR error MATCHES "Pencere veya Vulkan")
    message(FATAL_ERROR "Beklenen pencere oncesi ret yok [${ARGN}] (${status}): ${error}")
  endif()
endfunction()

function(check_prewindow_result expected_regex status error label)
  if(NOT status STREQUAL "1" OR NOT error MATCHES "${expected_regex}"
      OR error MATCHES "Pencere veya Vulkan")
    message(FATAL_ERROR "Beklenen pencere oncesi ret yok [${label}] (${status}): ${error}")
  endif()
endfunction()

function(expect_reaches_video)
  execute_process(COMMAND "${PROGRAM}" ${ARGN}
    RESULT_VARIABLE status ERROR_VARIABLE error TIMEOUT 5)
  if(NOT status STREQUAL "1" OR NOT error MATCHES "Pencere veya Vulkan cizici baslatilamadi")
    message(FATAL_ERROR "Gecerli girdi video asamasina ulasamadi [${ARGN}] (${status}): ${error}")
  endif()
endfunction()

# Arguman sayisi ve bilinmeyen secenekler
execute_process(COMMAND "${PROGRAM}" RESULT_VARIABLE status ERROR_VARIABLE error TIMEOUT 5)
check_prewindow_result("Kullanim: mathot-player" "${status}" "${error}" "no-args")
expect_prewindow_reject("Kullanim: mathot-player" a b c)
expect_prewindow_reject("Kullanim: mathot-player" a b c d e f)
expect_prewindow_reject("Gecersiz secenek" --unknown)
expect_prewindow_reject("Gecersiz secenek" --unknown a b 960 600)

# Eksik veya bos --project / --pak yollari
expect_prewindow_reject("Eksik veya gecersiz proje/paket yolu" --project)
expect_prewindow_reject("Eksik veya gecersiz proje/paket yolu" --pak)
execute_process(COMMAND "${PROGRAM}" --project "" RESULT_VARIABLE status ERROR_VARIABLE error TIMEOUT 5)
check_prewindow_result("Eksik veya gecersiz proje/paket yolu" "${status}" "${error}" "--project empty")
execute_process(COMMAND "${PROGRAM}" --pak "" RESULT_VARIABLE status ERROR_VARIABLE error TIMEOUT 5)
check_prewindow_result("Eksik veya gecersiz proje/paket yolu" "${status}" "${error}" "--pak empty")
expect_prewindow_reject("Eksik veya gecersiz proje/paket yolu" --project --smoke-frames 5)

# Gecersiz --project secenekleri
set(vp "${TEST_DIR}/valid_proj")
expect_prewindow_reject("Gecersiz veya eksik arguman" --project "${vp}" --unknown-opt)
expect_prewindow_reject("Gecersiz --smoke-frames degeri" --project "${vp}" --smoke-frames)
expect_prewindow_reject("Gecersiz --smoke-frames degeri" --project "${vp}" --smoke-frames 0)
expect_prewindow_reject("Gecersiz --smoke-frames degeri" --project "${vp}" --smoke-frames -5)
expect_prewindow_reject("Gecersiz --smoke-frames degeri" --project "${vp}" --smoke-frames abc)
expect_prewindow_reject("Gecersiz --smoke-frames degeri" --project "${vp}" --smoke-frames 10x)
expect_prewindow_reject("Gecersiz --width degeri" --project "${vp}" --smoke-frames 1 --width)
expect_prewindow_reject("Gecersiz --width degeri" --project "${vp}" --smoke-frames 1 --width 319)
expect_prewindow_reject("Gecersiz --width degeri" --project "${vp}" --smoke-frames 1 --width 20000)
expect_prewindow_reject("Gecersiz --width degeri" --project "${vp}" --smoke-frames 1 --width abc)
expect_prewindow_reject("Gecersiz --height degeri" --project "${vp}" --smoke-frames 1 --height)
expect_prewindow_reject("Gecersiz --height degeri" --project "${vp}" --smoke-frames 1 --height 239)
expect_prewindow_reject("Gecersiz --height degeri" --project "${vp}" --smoke-frames 1 --height 20000)
expect_prewindow_reject("Gecersiz --height degeri" --project "${vp}" --smoke-frames 1 --height abc)
expect_prewindow_reject("Gecersiz --draw-budget degeri" --project "${vp}" --smoke-frames 1 --draw-budget)
expect_prewindow_reject("Gecersiz --draw-budget degeri" --project "${vp}" --smoke-frames 1 --draw-budget 0)
expect_prewindow_reject("Gecersiz --draw-budget degeri" --project "${vp}" --smoke-frames 1 --draw-budget -1)
expect_prewindow_reject("Gecersiz --draw-budget degeri" --project "${vp}" --smoke-frames 1 --draw-budget 5x)
expect_prewindow_reject("Gecersiz --test-jump-at degeri" --project "${vp}" --smoke-frames 5 --test-jump-at)
expect_prewindow_reject("Gecersiz --test-jump-at degeri" --project "${vp}" --smoke-frames 5 --test-jump-at -1)
expect_prewindow_reject("Gecersiz --test-jump-at degeri" --project "${vp}" --smoke-frames 5 --test-jump-at 3x)
expect_prewindow_reject("Gecersiz veya eksik --shot yolu" --project "${vp}" --smoke-frames 5 --shot)
execute_process(COMMAND "${PROGRAM}" --project "${vp}" --smoke-frames 5 --shot "" RESULT_VARIABLE status ERROR_VARIABLE error TIMEOUT 5)
check_prewindow_result("Gecersiz veya eksik --shot yolu" "${status}" "${error}" "--shot empty")
expect_prewindow_reject("Gecersiz veya eksik --shot yolu" --project "${vp}" --smoke-frames 5 --shot --test-right)
expect_prewindow_reject("Gecersiz veya eksik --shot yolu" --project "${vp}" --smoke-frames 5 --shot "${TEST_DIR}/no_dir/s.png")
expect_prewindow_reject("Gecersiz veya eksik --anim-trace yolu" --project "${vp}" --smoke-frames 5 --anim-trace)
execute_process(COMMAND "${PROGRAM}" --project "${vp}" --smoke-frames 5 --anim-trace "" RESULT_VARIABLE status ERROR_VARIABLE error TIMEOUT 5)
check_prewindow_result("Gecersiz veya eksik --anim-trace yolu" "${status}" "${error}" "--anim-trace empty")
expect_prewindow_reject("Gecersiz veya eksik --anim-trace yolu" --project "${vp}" --smoke-frames 5 --anim-trace "${TEST_DIR}/no_dir/t.log")
execute_process(COMMAND "${PROGRAM}" --project "${vp}" --frame-perf "" RESULT_VARIABLE status ERROR_VARIABLE error TIMEOUT 5)
check_prewindow_result("Gecersiz --frame-perf cikti yolu" "${status}" "${error}" "--frame-perf empty")
expect_prewindow_reject("Gecersiz --frame-perf cikti yolu" --project "${vp}" --frame-perf "${TEST_DIR}/no_dir/f.png")
expect_prewindow_reject("Gecersiz veya eksik --state-out yolu" --project "${vp}" --smoke-frames 5 --state-out)
execute_process(COMMAND "${PROGRAM}" --project "${vp}" --smoke-frames 5 --state-out "" RESULT_VARIABLE status ERROR_VARIABLE error TIMEOUT 5)
check_prewindow_result("Gecersiz veya eksik --state-out yolu" "${status}" "${error}" "--state-out empty")
expect_prewindow_reject("Gecersiz veya eksik --state-out yolu" --project "${vp}" --smoke-frames 5 --state-out --test-right)
expect_prewindow_reject("Gecersiz veya eksik --state-out yolu" --project "${vp}" --smoke-frames 5 --state-out "${TEST_DIR}/no_dir/s.state")
expect_prewindow_reject("Test ve izleme secenekleri --smoke-frames gerektirir" --project "${vp}" --state-out "${TEST_DIR}/ok.state")
expect_prewindow_reject("Test ve izleme secenekleri --smoke-frames gerektirir" --project "${vp}" --test-right)
expect_prewindow_reject("Gecersiz veya okunamayan --test-input-script dosyasi" --project "${vp}" --smoke-frames 5 --test-input-script)
execute_process(COMMAND "${PROGRAM}" --project "${vp}" --smoke-frames 5 --test-input-script "" RESULT_VARIABLE status ERROR_VARIABLE error TIMEOUT 5)
check_prewindow_result("Gecersiz veya okunamayan --test-input-script dosyasi" "${status}" "${error}" "--test-input-script empty")
expect_prewindow_reject("Gecersiz veya okunamayan --test-input-script dosyasi" --project "${vp}" --smoke-frames 5 --test-input-script "${TEST_DIR}/missing_script.txt")
expect_prewindow_reject("Gecersiz veya okunamayan --test-input-script dosyasi" --project "${vp}" --smoke-frames 5 --test-input-script "${TEST_DIR}/bad_script.txt")
foreach(sample IN ITEMS bad_pad extra_pad large_pad)
  expect_prewindow_reject("Gecersiz veya okunamayan --test-input-script dosyasi" --project "${vp}" --smoke-frames 5 --test-input-script "${TEST_DIR}/${sample}.txt")
endforeach()
expect_prewindow_reject("Test ve izleme secenekleri --smoke-frames gerektirir" --project "${vp}" --test-input-script "${TEST_DIR}/ok_script.txt")
expect_prewindow_reject("Gecersiz veya okunamayan --replay dosyasi" --project "${vp}" --smoke-frames 5 --replay)
execute_process(COMMAND "${PROGRAM}" --project "${vp}" --smoke-frames 5 --replay "" RESULT_VARIABLE status ERROR_VARIABLE error TIMEOUT 5)
check_prewindow_result("Gecersiz veya okunamayan --replay dosyasi" "${status}" "${error}" "--replay empty")
expect_prewindow_reject("Gecersiz veya okunamayan --replay dosyasi" --project "${vp}" --smoke-frames 5 --replay "${TEST_DIR}/missing.mtrply")
expect_prewindow_reject("Gecersiz veya okunamayan --replay dosyasi" --project "${vp}" --smoke-frames 5 --replay "${TEST_DIR}/bad_replay.mtrply")
expect_prewindow_reject("Gecersiz veya okunamayan --load-save dosyasi" --project "${vp}" --smoke-frames 5 --load-save)
execute_process(COMMAND "${PROGRAM}" --project "${vp}" --smoke-frames 5 --load-save "" RESULT_VARIABLE status ERROR_VARIABLE error TIMEOUT 5)
check_prewindow_result("Gecersiz veya okunamayan --load-save dosyasi" "${status}" "${error}" "--load-save empty")
expect_prewindow_reject("Gecersiz veya okunamayan --load-save dosyasi" --project "${vp}" --smoke-frames 5 --load-save "${TEST_DIR}/missing.mtsave")
expect_prewindow_reject("Gecersiz veya okunamayan --load-save dosyasi" --project "${vp}" --smoke-frames 5 --load-save "${TEST_DIR}/bad_save_v99.mtsave")
expect_prewindow_reject("Gecersiz veya okunamayan --load-save dosyasi" --project "${vp}" --smoke-frames 5 --load-save "${TEST_DIR}/bad_save_v2_chk.mtsave")
expect_prewindow_reject("Test ve izleme secenekleri --smoke-frames gerektirir" --project "${vp}" --load-save "${TEST_DIR}/ok_save.mtsave")

# Eksik veya bozuk proje ve paket
expect_prewindow_reject("Proje dosyasi bulunamadi" --project "${TEST_DIR}/missing_proj" --smoke-frames 1)
expect_prewindow_reject("Proje veya sahne yuklenemedi" --project "${TEST_DIR}/corrupt_proj" --smoke-frames 1)
expect_prewindow_reject("Proje veya sahne yuklenemedi" --project "${TEST_DIR}/missing_scene_proj" --smoke-frames 1)
expect_prewindow_reject("\\.pak dosyasi bulunamadi" --pak "${TEST_DIR}/missing.pak" --smoke-frames 1)
expect_prewindow_reject("\\.pak arsivi acilamadi veya bozuk" --pak "${TEST_DIR}/corrupt.pak" --smoke-frames 1)

# Bozuk 6-arguman pencere boyutlari
set(vs "${TEST_DIR}/valid.mtscene")
set(vi "${TEST_DIR}/valid.input")
set(os "${TEST_DIR}/out.state")
foreach(pair "319;240" "320;239" "0;0" "-100;600" "960;-240" "abc;600" "960px;600" "960;600.5" "20000;600" "999999999999;600")
  list(GET pair 0 bw)
  list(GET pair 1 bh)
  expect_prewindow_reject("Gecersiz pencere boyutu" "${vs}" "${vi}" "${os}" "${bw}" "${bh}")
endforeach()

# Eksik, bozuk veya dizin yollar
expect_prewindow_reject("Sahne dosyasi yuklenemedi" "${TEST_DIR}/missing.mtscene" "${vi}" "${os}" 960 600)
expect_prewindow_reject("Sahne dosyasi yuklenemedi" "${TEST_DIR}/corrupt.mtscene" "${vi}" "${os}" 960 600)
expect_prewindow_reject("Sahne dosyasi yuklenemedi" "${TEST_DIR}/dir_scene" "${vi}" "${os}" 960 600)
expect_prewindow_reject("Girdi dosyasi acilamadi" "${vs}" "${TEST_DIR}/missing.input" "${os}" 960 600)
expect_prewindow_reject("Girdi dosyasi acilamadi" "${vs}" "${TEST_DIR}/dir_input" "${os}" 960 600)
expect_prewindow_reject("Gecersiz durum cikti yolu" "${vs}" "${vi}" "${TEST_DIR}/no_dir/out.state" 960 600)
expect_prewindow_reject("Gecersiz durum cikti yolu" "${vs}" "${vi}" "${TEST_DIR}/dir_state" 960 600)
if(EXISTS "${os}")
  message(FATAL_ERROR "Reddedilen cagri cikti dosyasi olusturdu: ${os}")
endif()

# Kontrol: gecerli proje ve 6-arguman cagrilari pencere oncesi denetimi gecmeli.
expect_reaches_video(--project "${vp}" --smoke-frames 1)
expect_reaches_video("${vs}" "${vi}" "${os}" 960 600)

file(REMOVE_RECURSE "${TEST_DIR}")
