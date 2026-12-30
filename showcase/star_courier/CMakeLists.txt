add_library(star_courier_core STATIC game.c)
target_compile_features(star_courier_core PRIVATE c_std_23)
target_link_libraries(star_courier_core PUBLIC mathot::mathot)

if(EMSCRIPTEN)
  add_executable(star_courier web_main.c)
  target_compile_features(star_courier PRIVATE c_std_23)
  target_link_libraries(star_courier PRIVATE star_courier_core)
  set_target_properties(star_courier PROPERTIES SUFFIX ".js")
  target_link_options(star_courier PRIVATE
    "-sWASM=1"
    "-sALLOW_MEMORY_GROWTH=1"
    "-sEXPORTED_RUNTIME_METHODS=['UTF8ToString']")
elseif(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
  add_executable(mathot_showcase_test main_test.c)
  target_compile_features(mathot_showcase_test PRIVATE c_std_23)
  target_link_libraries(mathot_showcase_test PRIVATE star_courier_core)
  add_test(NAME showcase.star_courier COMMAND mathot_showcase_test)
endif()
