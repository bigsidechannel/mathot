# Linux LSan GPU testleri için dar dış sürücü bastırma ve modül eşleme ayarı.
# libmathot.a, normal derlemeler ve Windows GPU paketi bu dosyadan etkilenmez.
set(mathot_san_flags
  "${CMAKE_C_FLAGS} ${CMAKE_C_FLAGS_DEBUG} ${CMAKE_EXE_LINKER_FLAGS} $ENV{CFLAGS}")
if(CMAKE_SYSTEM_NAME STREQUAL "Linux"
   AND mathot_san_flags MATCHES "-fsanitize=[^ ]*(address|leak)")
  set(MATHOT_LINUX_LSAN ON)
else()
  set(MATHOT_LINUX_LSAN OFF)
endif()

function(mathot_configure_gpu_lsan)
  if(NOT MATHOT_LINUX_LSAN)
    return()
  endif()
  set(lsan_supp "${CMAKE_CURRENT_SOURCE_DIR}/cmake/lsan.supp")
  set(lsan_shim "${CMAKE_CURRENT_SOURCE_DIR}/tests/lsan_nodelete.c")
  set(gpu_targets
    mathot_editor_app
    mathot_player
    mathot_device_test
    mathot_window_config_test
    mathot_texture_test
    mathot_shader_test
    mathot_sprites_test
    mathot_render_target_test
    mathot_lines_test
    mathot_curves_test
    mathot_ui_text_test
    mathot_clear
    mathot_sprites
    mathot_scene_test
    mathot_resources_test
    mathot_media
    mathot_scenes)
  foreach(target IN LISTS gpu_targets)
    if(TARGET ${target})
      target_sources(${target} PRIVATE "${lsan_shim}")
      set_target_properties(${target} PROPERTIES ENABLE_EXPORTS ON)
    endif()
  endforeach()
  set(gpu_tests
    renderer.device
    renderer.window_config
    renderer.texture
    renderer.shader
    renderer.sprites
    renderer.render_target
    renderer.lines
    renderer.curves
    ui.ui_text
    renderer.resize
    renderer.present
    example.sprites
    scene.pixels
    resources.pixels
    example.media
    example.scenes)
  foreach(test_name IN LISTS gpu_tests)
    if(TEST ${test_name})
      set_property(TEST ${test_name} APPEND PROPERTY ENVIRONMENT_MODIFICATION
        "LSAN_OPTIONS=path_list_prepend:suppressions=${lsan_supp}")
    endif()
  endforeach()
endfunction()
