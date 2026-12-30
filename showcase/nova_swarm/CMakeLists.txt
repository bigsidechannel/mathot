add_executable(mathot_nova_swarm_test
  nova_swarm.c
  main_test.c)
target_compile_features(mathot_nova_swarm_test PRIVATE c_std_23)
target_link_libraries(mathot_nova_swarm_test PRIVATE mathot::mathot)
if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
  add_test(NAME showcase.nova_swarm COMMAND mathot_nova_swarm_test)
  set_tests_properties(showcase.nova_swarm PROPERTIES TIMEOUT 20)
endif()
