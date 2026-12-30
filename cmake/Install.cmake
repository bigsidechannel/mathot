include(CMakePackageConfigHelpers)
set(mathot_config_dir lib/cmake/mathot)
install(TARGETS mathot EXPORT mathotTargets ARCHIVE DESTINATION lib)
install(EXPORT mathotTargets NAMESPACE mathot:: DESTINATION "${mathot_config_dir}")
install(DIRECTORY include/mathot DESTINATION include FILES_MATCHING PATTERN "*.h")
install(FILES VERSION CHANGELOG.md docs/API.md DESTINATION share/mathot)
install(FILES third_party/README.md DESTINATION share/mathot RENAME third_party.md)
if(MATHOT_FILES)
  install(FILES third_party/licenses/tomlc17.txt third_party/licenses/stb_image.txt
          DESTINATION share/mathot/licenses)
endif()
if(MATHOT_AUDIO)
  install(FILES third_party/licenses/miniaudio.txt
          DESTINATION share/mathot/licenses)
endif()
if(MATHOT_GRAPHICS)
  install(FILES third_party/licenses/VMA.txt
          DESTINATION share/mathot/licenses)
endif()
if(MATHOT_TRACY)
  install(FILES third_party/licenses/Tracy.txt
          DESTINATION share/mathot/licenses
          CONFIGURATIONS Debug RelWithDebInfo)
endif()
install(FILES tools/pack.py DESTINATION share/mathot/tools)
install(DIRECTORY examples/consumer DESTINATION share/mathot)
configure_package_config_file(cmake/mathotConfig.cmake.in mathotConfig.cmake
  INSTALL_DESTINATION "${mathot_config_dir}")
write_basic_package_version_file(mathotConfigVersion.cmake
  VERSION "${MATHOT_VERSION}" COMPATIBILITY SameMajorVersion)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/mathotConfig.cmake"
              "${CMAKE_CURRENT_BINARY_DIR}/mathotConfigVersion.cmake"
        DESTINATION "${mathot_config_dir}")
set(CPACK_PACKAGE_VERSION "${MATHOT_VERSION}")
set(CPACK_PACKAGE_FILE_NAME "mathot-${MATHOT_VERSION}-${CMAKE_SYSTEM_NAME}-${CMAKE_SYSTEM_PROCESSOR}")
if(WIN32)
  set(CPACK_GENERATOR ZIP)
else()
  set(CPACK_GENERATOR TGZ)
endif()
include(CPack)
