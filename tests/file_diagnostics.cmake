execute_process(COMMAND "${PROGRAM}" "${FIXTURES}" RESULT_VARIABLE status ERROR_VARIABLE errors)
if(NOT status STREQUAL "0")
  message(FATAL_ERROR "VFS testi başarısız oldu. ${errors}")
endif()
foreach(expected IN ITEMS "config/absent[.]toml.*Cannot open file"
    "config/broken[.]toml.*line [0-9]+"
    "config/app[.]toml.*window.width: invalid setting type"
    "config/app[.]toml.*window.height: missing setting")
  if(NOT errors MATCHES "${expected}")
    message(FATAL_ERROR "Beklenen tanı eksik. ${expected}\n${errors}")
  endif()
endforeach()
