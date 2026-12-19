# Tek dosyalı bağımlılıkları derleme dizininde sakla. Çevrimdışı kurulumda
# aynı dosyalar MATHOT_DEPS_DIR altında önceden sağlanabilir.
set(MATHOT_DEPS_DIR "${CMAKE_CURRENT_BINARY_DIR}/_deps" CACHE PATH "mathot dependency directory")
function(mathot_download path url sha256)
  set(dest "${MATHOT_DEPS_DIR}/${path}")
  if(EXISTS "${dest}")
    file(SHA256 "${dest}" actual)
    if(NOT actual STREQUAL sha256)
      message(FATAL_ERROR "Unexpected checksum for ${dest}")
    endif()
  else()
    file(DOWNLOAD "${url}" "${dest}.part" EXPECTED_HASH "SHA256=${sha256}"
         TLS_VERIFY ON TIMEOUT 120)
    file(RENAME "${dest}.part" "${dest}")
  endif()
endfunction()
