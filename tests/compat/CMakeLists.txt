cmake_minimum_required(VERSION 3.25)
project(mathot_result_comparison LANGUAGES C)
set(CMAKE_C_EXTENSIONS OFF)
find_package(mathot 2.0 CONFIG REQUIRED PATHS "${mathot_DIR}" NO_DEFAULT_PATH)
if(mathot_GRAPHICS)
  enable_language(CXX)
endif()

# Referans ve güncel paket aynı çeviri birimini ayrı başlıklarla derler.
add_executable(reference results.c old/src/core/log.c old/src/input/input.c
  old/src/math/math2.c)
target_compile_features(reference PRIVATE c_std_23)
target_include_directories(reference PRIVATE old/include)
if(UNIX)
  target_link_libraries(reference PRIVATE m)
endif()
add_executable(current results.c)
target_link_libraries(current PRIVATE mathot::mathot)

# Eski sürümün özgün günlük tüketicisini değiştirmeden de çalıştır.
add_executable(legacy_log old/tests/log.c)
target_link_libraries(legacy_log PRIVATE mathot::mathot)

# Faz 2.5 ABI ve geriye uyumluluk sözleşmesini kurulu paketle sına.
add_executable(abi_compat abi_compat.c)
target_compile_features(abi_compat PRIVATE c_std_23)
target_link_libraries(abi_compat PRIVATE mathot::mathot)
