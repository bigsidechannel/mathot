add_library(mathot_playground_core STATIC playground.c)
target_compile_features(mathot_playground_core PRIVATE c_std_23)
target_include_directories(mathot_playground_core PUBLIC
  "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(mathot_playground_core PUBLIC mathot::mathot)

if(EMSCRIPTEN)
  add_executable(playground_wasm web_main.c)
  target_compile_features(playground_wasm PRIVATE c_std_23)
  target_link_libraries(playground_wasm PRIVATE mathot_playground_core)
  set_target_properties(playground_wasm PROPERTIES
    OUTPUT_NAME "playground-wasm"
    SUFFIX ".js")
  target_link_options(playground_wasm PRIVATE
    "-sWASM=1"
    "-sSINGLE_FILE=1"
    "-sMODULARIZE=1"
    "-sEXPORT_NAME=MathotPlaygroundWasm"
    "-sINITIAL_MEMORY=16777216"
    "-sSTACK_SIZE=131072"
    "-sALLOW_MEMORY_GROWTH=0"
    "-sENVIRONMENT=web,node"
    "-sEXPORTED_FUNCTIONS=['_pg_create','_pg_destroy','_pg_compile','_pg_reset','_pg_step','_pg_signal','_pg_set_input','_pg_snapshot_save','_pg_snapshot_load','_pg_has_snapshot','_pg_pixels','_pg_width','_pg_height','_pg_status','_pg_fault','_pg_result','_pg_steps','_pg_frames','_pg_draw_calls','_pg_error_line','_pg_error_col','_pg_error_msg','_pg_log_text','_pg_log_len','_pg_var_count','_pg_var_name','_pg_var_value','_pg_var_type','_malloc','_free']"
    "-sEXPORTED_RUNTIME_METHODS=['UTF8ToString','stringToUTF8','lengthBytesUTF8','HEAPU8']")
elseif(BUILD_TESTING)
  add_executable(mathot_playground_test "${CMAKE_SOURCE_DIR}/tests/playground.c")
  target_compile_features(mathot_playground_test PRIVATE c_std_23)
  target_link_libraries(mathot_playground_test PRIVATE mathot_playground_core mathot::mathot)
  add_test(NAME playground.core COMMAND mathot_playground_test)
endif()
