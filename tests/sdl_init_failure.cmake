# Çıktı eşleşse bile başarılı çıkışı veya çökmeyi kabul etme.
set(ENV{SDL_VIDEO_DRIVER} mathot_missing_driver)
execute_process(COMMAND "${PROGRAM}" RESULT_VARIABLE status OUTPUT_VARIABLE output)
if(NOT status STREQUAL "1" OR NOT output MATCHES "SDL_Init failed: .*SDL shutdown complete")
  message(FATAL_ERROR "Beklenen SDL başlatma hatası ve kapanış doğrulanamadı (${status})\n${output}")
endif()
