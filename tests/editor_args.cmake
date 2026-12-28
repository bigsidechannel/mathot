# Yanlış test komutu, video başlatmadan ve pencere açmadan hata vermeli.
set(ENV{SDL_VIDEO_DRIVER} mathot_missing_driver)
function(expect_invalid option)
  execute_process(COMMAND "${PROGRAM}" "${option}" ${ARGN}
    RESULT_VARIABLE status ERROR_VARIABLE error TIMEOUT 5)
  if(NOT status STREQUAL "1" OR NOT error MATCHES "Invalid editor test or arguments: ${option}")
    message(FATAL_ERROR "${option} reddedilmedi (${status}): ${error}")
  endif()
endfunction()
expect_invalid(--test-scale)
expect_invalid(--test-foundation extra)
expect_invalid(--test-project-flow)
