add_executable(mathot_sky_jumper_test
  sky_jumper.c
  main_test.c)
target_compile_features(mathot_sky_jumper_test PRIVATE c_std_23)
target_link_libraries(mathot_sky_jumper_test PRIVATE mathot::mathot)
if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
  add_test(NAME showcase.sky_jumper COMMAND mathot_sky_jumper_test)
  set_tests_properties(showcase.sky_jumper PROPERTIES TIMEOUT 20)
endif()
