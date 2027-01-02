cmake_minimum_required(VERSION 3.25)
project(mathot LANGUAGES C)

set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION")
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" MATHOT_VERSION)
string(STRIP "${MATHOT_VERSION}" MATHOT_VERSION)
if(NOT MATHOT_VERSION MATCHES "^[0-9]+[.][0-9]+[.][0-9]+(-[0-9A-Za-z.-]+)?$")
  message(FATAL_ERROR "Invalid mathot VERSION")
endif()

set(CMAKE_C_EXTENSIONS OFF)
include(cmake/Dependencies.cmake)
include(cmake/Notices.cmake)
add_library(mathot_core OBJECT src/core/version.c src/core/log.c)
target_compile_features(mathot_core PRIVATE c_std_23)
target_compile_definitions(mathot_core PRIVATE MT_BUILD_VERSION="${MATHOT_VERSION}")
target_include_directories(mathot_core PRIVATE include)

add_library(mathot STATIC $<TARGET_OBJECTS:mathot_core>)
add_library(mathot::mathot ALIAS mathot)
target_include_directories(mathot PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
  "$<INSTALL_INTERFACE:include>")
target_compile_features(mathot PUBLIC c_std_23)

function(mathot_module name)
  add_library(mathot_${name} OBJECT ${ARGN})
  target_compile_features(mathot_${name} PRIVATE c_std_23)
  target_include_directories(mathot_${name} PRIVATE include)
  target_sources(mathot PRIVATE $<TARGET_OBJECTS:mathot_${name}>)
endfunction()

mathot_module(animation src/animation/animation.c)
mathot_module(input src/input/input.c src/input/keys.c)
mathot_module(save src/save/save.c)
add_library(mathot_editor_core STATIC
  src/editor/project.c src/editor/hub.c src/editor/scene.c src/editor/tools.c
  src/editor/runtime.c src/editor/logic.c src/editor/app.c
  src/editor/script_editor.c src/editor/palette.c
  src/editor/map_io.c src/editor/map_parse.c src/editor/map_scene.c src/editor/map_codec.c
  src/editor/map_ldtk.c src/editor/map_tiled.c src/editor/rules_bridge.c
  src/editor/vars.c src/editor/vars_codec.c src/editor/events.c src/editor/hud_bind.c
  src/editor/assets_meta.c)
include(cmake/Starters.cmake)
mathot_embed_starters(mathot_editor_core)
target_compile_features(mathot_editor_core PRIVATE c_std_23)
target_include_directories(mathot_editor_core PUBLIC
  "${CMAKE_CURRENT_SOURCE_DIR}/src/editor/include")
target_link_libraries(mathot_editor_core PUBLIC mathot::mathot)
mathot_module(ui src/ui/ui.c src/ui/text.c src/ui/ttf_validate.c src/ui/font.c)
mathot_module(math src/math/math2.c)
mathot_module(physics src/physics/physics2.c src/physics/physics2_ccd.c)
mathot_module(particles src/particles/particles2.c)
mathot_module(tilemap src/tilemap/tilemap.c src/tilemap/tilemap_world.c
  src/tilemap/procgen2d.c src/tilemap/procgen_graph.c
  src/tilemap/world_layers.c src/tilemap/camera_zones.c)
mathot_module(graphics2 src/graphics2/graphics2.c)
mathot_module(ai_physics2 src/ai_physics2/ai_physics2.c)
mathot_module(script src/script/script_vm.c src/script/script_compiler.c src/script/script_vm2.c src/script/script2_compiler.c)
include(cmake/ScriptAot.cmake)
mathot_module(soft2d src/renderer/soft2d/soft2d.c)
mathot_module(mipmap src/renderer/mipmap.c src/renderer/atlas_pad.c src/renderer/pixel_snap.c)
mathot_module(net src/net/net_replay.c)
mathot_module(audio_dsp src/audio_dsp/audio_dsp.c)
mathot_module(i18n src/i18n/i18n.c)
mathot_module(accessibility src/accessibility/accessibility.c)
mathot_module(tween src/tween/tween.c)
mathot_module(noise src/noise/noise.c)
mathot_module(spatial src/spatial/spatial2.c)
mathot_module(spline src/spline/spline.c)
mathot_module(events src/events/events.c)
mathot_module(rng src/rng/rng.c)
mathot_module(runtime2d src/runtime2d/runtime2d.c)
mathot_module(pool src/pool/pool.c)
mathot_module(jobs src/jobs/jobs.c)
mathot_module(timers src/timers/timers.c)
mathot_module(behavior src/behavior/behavior.c)
mathot_module(steering src/steering/steering.c)
if(UNIX AND NOT EMSCRIPTEN)
  find_package(Threads REQUIRED)
  target_link_libraries(mathot_jobs PRIVATE Threads::Threads)
  target_link_libraries(mathot PRIVATE m Threads::Threads)
elseif(EMSCRIPTEN)
  target_link_libraries(mathot PRIVATE m)
endif()

option(MATHOT_BUILD_EXAMPLES "Build mathot examples" ${PROJECT_IS_TOP_LEVEL})
option(MATHOT_BUILD_SHOWCASE "Build mathot 2D showcase game" ${PROJECT_IS_TOP_LEVEL})
option(MATHOT_BUILD_PLAYGROUND "Build Mathot Script 2.0 WebAssembly playground" ${PROJECT_IS_TOP_LEVEL})
if(MATHOT_BUILD_EXAMPLES)
  add_executable(mathot_version examples/version.c)
  target_link_libraries(mathot_version PRIVATE mathot::mathot)
  add_executable(mathot_log examples/log.c)
  target_link_libraries(mathot_log PRIVATE mathot::mathot)
endif()

if(PROJECT_IS_TOP_LEVEL)
  include(CTest)
  if(BUILD_TESTING)
    function(mathot_test module name)
      add_executable(mathot_${name}_test tests/${name}.c)
      target_link_libraries(mathot_${name}_test PRIVATE mathot::mathot)
      add_test(NAME ${module}.${name} COMMAND mathot_${name}_test)
    endfunction()
    mathot_test(animation animation)
    mathot_test(input input)
    mathot_test(save save_gamepad)
    function(mathot_editor_test name)
      add_executable(mathot_${name}_test tests/${name}.c)
      target_link_libraries(mathot_${name}_test PRIVATE mathot_editor_core mathot::mathot)
      add_test(NAME editor.${name} COMMAND mathot_${name}_test)
    endfunction()
    mathot_editor_test(editor_project)
    mathot_editor_test(editor_scene)
    mathot_editor_test(editor_scale)
    mathot_editor_test(editor_tools)
    mathot_editor_test(editor_runtime)
    mathot_editor_test(editor_logic)
    mathot_editor_test(editor_app)
    mathot_editor_test(editor_script)
    mathot_editor_test(editor_palette)
    mathot_editor_test(editor_map)
    mathot_editor_test(editor_rules)
    mathot_editor_test(editor_vars)
    mathot_editor_test(editor_events)
    mathot_editor_test(editor_hud)
    mathot_editor_test(editor_assets)
    add_executable(mathot_studio_theme_metrics_test
      tests/studio_theme_metrics.c src/game_runtime/theme.c)
    target_compile_features(mathot_studio_theme_metrics_test PRIVATE c_std_23)
    target_include_directories(mathot_studio_theme_metrics_test PRIVATE
      "${CMAKE_CURRENT_SOURCE_DIR}/apps/studio")
    target_link_libraries(mathot_studio_theme_metrics_test PRIVATE mathot::mathot)
    add_test(NAME editor.studio_theme_metrics COMMAND mathot_studio_theme_metrics_test)
    mathot_test(ui menu)
    mathot_test(ui ui_layout)
    mathot_test(ui ui_focus)
    mathot_test(ui ui_font)
    target_include_directories(mathot_ui_font_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/ui")
    mathot_test(math math2)
    mathot_test(physics physics2)
    mathot_test(physics physics2_ext)
    mathot_test(particles particles2)
    mathot_test(tilemap tilemap)
    mathot_test(tilemap procgen2d)
    mathot_test(tilemap world2d)
    mathot_test(adv2d adv2d)
    mathot_test(script_net script_net)
    if(NOT CMAKE_CROSSCOMPILING)
      mathot_test(script script_aot)
      set_tests_properties(script.script_aot PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/tests/aot")
      mathot_aot(mathot_script_aot_test parity tests/aot/parity.mt2)
      mathot_aot(mathot_script_aot_test host tests/aot/host.mtscript RULES)
      mathot_aot_directory(mathot_script_aot_test tests/aot/game)
      add_test(NAME script.aot_compiler COMMAND "${CMAKE_COMMAND}"
        "-DTOOL=$<TARGET_FILE:mtscript>" -P compiler.cmake
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/tests/aot")
    endif()
    mathot_test(soft2d soft2d)
    mathot_test(renderer mipmap)
    target_include_directories(mathot_mipmap_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/renderer")
    mathot_test(product product)
    mathot_test(tween tween)
    mathot_test(noise noise)
    mathot_test(spatial spatial2)
    mathot_test(spline spline)
    mathot_test(events events)
    mathot_test(rng rng)
    mathot_test(runtime2d runtime2d)
    mathot_test(pool pool)
    mathot_test(jobs jobs)
    set_tests_properties(jobs.jobs PROPERTIES TIMEOUT 30)
    mathot_test(timers timers)
    mathot_test(behavior behavior)
    mathot_test(steering steering)
    mathot_test(perf benchmark)
    mathot_test(stability soak)
    add_executable(mathot_version_test tests/version.c)
    target_link_libraries(mathot_version_test PRIVATE mathot::mathot)
    add_test(NAME core.version COMMAND mathot_version_test "${MATHOT_VERSION}")
    add_executable(mathot_log_test tests/log.c)
    target_link_libraries(mathot_log_test PRIVATE mathot::mathot)
    add_test(NAME core.log COMMAND mathot_log_test)
    add_executable(mathot_result_test tests/compat/results.c)
    target_link_libraries(mathot_result_test PRIVATE mathot::mathot)
    add_test(NAME core.results COMMAND mathot_result_test)
    add_executable(mathot_abi_compat_test tests/compat/abi_compat.c)
    target_link_libraries(mathot_abi_compat_test PRIVATE mathot::mathot)
    add_test(NAME core.abi_compat COMMAND mathot_abi_compat_test)
    if(MATHOT_BUILD_EXAMPLES)
      add_test(NAME example.version COMMAND mathot_version)
      add_test(NAME example.log COMMAND mathot_log)
      set_tests_properties(example.log PROPERTIES PASS_REGULAR_EXPRESSION "example.*set_volume.*log[.]c:[0-9]+.*MT_ERROR_INVALID_ARGUMENT")
    endif()
  endif()
endif()

option(MATHOT_CHECK_SDL "Build standalone SDL3 checks" OFF)
if(MATHOT_CHECK_SDL)
  find_package(SDL3 3.4.0 CONFIG REQUIRED)
  foreach(check IN ITEMS sdl_version sdl_window)
    add_executable(mathot_${check} src/platform/${check}.c)
    target_compile_features(mathot_${check} PRIVATE c_std_23)
    target_link_libraries(mathot_${check} PRIVATE SDL3::SDL3)
  endforeach()
  if(MATHOT_BUILD_EXAMPLES)
    add_executable(mathot_actions examples/actions.c)
    target_link_libraries(mathot_actions PRIVATE mathot::mathot SDL3::SDL3)
  endif()
  if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
    if(MATHOT_BUILD_EXAMPLES)
      add_test(NAME example.actions COMMAND mathot_actions --test)
      set_tests_properties(example.actions PROPERTIES ENVIRONMENT "SDL_VIDEO_DRIVER=dummy" TIMEOUT 10)
    endif()
    add_test(NAME platform.sdl_version COMMAND mathot_sdl_version)
    add_test(NAME platform.sdl_window COMMAND mathot_sdl_window --test-close)
    add_test(NAME platform.sdl_quit COMMAND mathot_sdl_window --test-quit)
    add_test(NAME platform.sdl_resize COMMAND mathot_sdl_window --test-resize)
    set_tests_properties(platform.sdl_window platform.sdl_quit platform.sdl_resize PROPERTIES
      ENVIRONMENT "SDL_VIDEO_DRIVER=dummy" TIMEOUT 10)
    foreach(stage IN ITEMS init create)
      add_test(NAME platform.sdl_${stage}_failure
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:mathot_sdl_window>"
                "-DSTAGE=${stage}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/sdl_failure.cmake")
      set_tests_properties(platform.sdl_${stage}_failure PROPERTIES TIMEOUT 10)
    endforeach()
  endif()
endif()

set(MATHOT_GAME_SCRIPTS "" CACHE PATH "Script 2.0 directory to embed in Studio and Player")
option(MATHOT_GRAPHICS "Build the SDL3 and Vulkan renderer" OFF)
option(MATHOT_GPU_TESTS "Run tests that require a desktop and Vulkan" OFF)
if(MATHOT_GRAPHICS)
  # SDL 3.4.0 is the minimum API level. CI and release packages are verified
  # with 3.4.22. The graphics backend needs Vulkan 1.3 and glslc; on macOS both
  # come from the LunarG Vulkan SDK (MoltenVK). macOS CI does not build this
  # path yet.
  find_package(SDL3 3.4.0 CONFIG REQUIRED)
  find_package(Vulkan 1.3 REQUIRED COMPONENTS glslc)
  mathot_module(platform src/platform/window.c)
  target_link_libraries(mathot_platform PRIVATE SDL3::SDL3)
  mathot_module(renderer src/renderer/vulkan/device.c src/renderer/vulkan/present.c
    src/renderer/vulkan/texture.c src/renderer/vulkan/alloc.c src/renderer/vulkan/shader.c
    src/renderer/vulkan/sprites.c)
  include(cmake/Shaders.cmake)
  target_compile_definitions(mathot PUBLIC "$<$<CONFIG:Debug>:MATHOT_DEVELOPER>")
  target_compile_definitions(mathot_renderer PRIVATE "$<$<CONFIG:Debug>:MATHOT_DEVELOPER>"
    "$<$<CONFIG:Debug>:MT_GLSLC=\"$<TARGET_FILE:Vulkan::glslc>\">")
  target_link_libraries(mathot_renderer PRIVATE SDL3::SDL3 Vulkan::Vulkan)
  target_link_libraries(mathot PRIVATE SDL3::SDL3 Vulkan::Vulkan)
  target_compile_definitions(mathot PUBLIC MATHOT_HAS_GRAPHICS)
  target_compile_definitions(mathot_ui PRIVATE MATHOT_HAS_GRAPHICS)
  mathot_download(stb/stb_truetype.h
    https://raw.githubusercontent.com/nothings/stb/1da9ade1e66195252114f5da497f244704a6c58d/stb_truetype.h
    428cfe93520f2aed5e413a220b0db5bba5b17e2ebe5a64e4a8efa9eeeb67ec5f)
  target_include_directories(mathot_ui SYSTEM PRIVATE "${MATHOT_DEPS_DIR}/stb")
  target_compile_definitions(mathot_tilemap PRIVATE MATHOT_HAS_GRAPHICS)
  if(MATHOT_BUILD_EXAMPLES)
    add_executable(mathot_sprites examples/sprites.c)
    target_link_libraries(mathot_sprites PRIVATE mathot::mathot)
    add_executable(mathot_clear examples/clear.c)
    target_link_libraries(mathot_clear PRIVATE mathot::mathot)
    add_library(mathot_studio_runtime OBJECT
      src/game_runtime/theme.c src/game_runtime/draw.c src/game_runtime/world.c
      src/game_runtime/map_runtime.c
      src/game_runtime/library.c src/game_runtime/library_assets.c src/game_runtime/atlas.c src/game_runtime/sim.c
      src/game_runtime/sim_physics.c src/game_runtime/sim_runtime.c src/game_runtime/sim_anim.c
      src/game_runtime/sim_timeline.c src/game_runtime/sim_lighting.c
      src/game_runtime/frame_metrics.c src/game_runtime/input_actions.c
      src/game_runtime/gamepad.c
      src/game_runtime/game_ui.c src/game_runtime/audio_mixer.c
      src/game_runtime/camera2d.c src/game_runtime/tile_physics.c
      src/game_runtime/particles_mat.c src/game_runtime/fsm_save.c
      src/game_runtime/nav_anim.c src/game_runtime/hot_reload.c
      src/game_runtime/ai_script.c
      src/game_runtime/asset_pipeline.c src/game_runtime/live_debug.c
      src/game_runtime/export_pak.c)
    target_include_directories(mathot_studio_runtime PRIVATE
      "${CMAKE_CURRENT_SOURCE_DIR}/src/game_runtime"
      "${CMAKE_CURRENT_SOURCE_DIR}/src/renderer"
      "${CMAKE_CURRENT_SOURCE_DIR}/apps/studio"
      "${CMAKE_CURRENT_SOURCE_DIR}/assets/editor")
    target_link_libraries(mathot_studio_runtime PRIVATE mathot_editor_core mathot::mathot SDL3::SDL3)
    if(MATHOT_GAME_SCRIPTS)
      mathot_aot_directory(mathot_studio_runtime "${MATHOT_GAME_SCRIPTS}")
      target_compile_definitions(mathot_studio_runtime PRIVATE MT_GAME_AOT=1)
    endif()
    add_executable(mathot_editor_app apps/studio/editor.c
      apps/studio/edit_storage.c tests/studio/foundation_test.c
      tests/studio/foundation_systems_test.c tests/studio/foundation_pipeline_test.c
      apps/studio/workspace.c apps/studio/workspace_tiles.c apps/studio/commands.c apps/studio/commands_selection.c
      apps/studio/input_events.c apps/studio/input_activate.c apps/studio/input_activate_anim.c
      apps/studio/input_activate_systems.c tests/studio/shell_test.c
      apps/studio/panels.c apps/studio/hierarchy_panel.c
      apps/studio/inspector_panel.c apps/studio/inspector_scope.c
      apps/studio/drawer.c apps/studio/drawer_layout.c
      apps/studio/rule_authoring.c apps/studio/vars_hud_panel.c
      apps/studio/drawer_tabs.c
      apps/studio/drawer_tabs_fx.c
      apps/studio/widgets.c apps/studio/selection.c apps/studio/hub_ui.c
      apps/studio/script_ui.c apps/studio/palette_ui.c apps/studio/map_import.c
      apps/studio/layout.c apps/studio/package.c apps/studio/persistence.c
      apps/studio/gizmo.c apps/studio/gizmo_draw.c tests/studio/gizmo_test.c
      tests/studio/zorder_align_test.c
      tests/studio/theme_test.c tests/studio/ergonomy_test.c
      tests/studio/delivery_test.c apps/studio/view.c apps/studio/outliner.c
      apps/studio/test_input.c
      apps/studio/placement.c
      apps/studio/inspector.c apps/studio/history.c
      apps/studio/project_flow.c apps/studio/project_flow_ops.c apps/studio/guard.c
      tests/studio/preview_test.c tests/studio/diag_test.c
      tests/studio/anim_test.c tests/studio/sprite_anim_test.c
      tests/studio/tile_test.c
      tests/studio/fx_test.c tests/studio/rules_test.c
      tests/studio/persist_test.c tests/studio/nocode_test.c
      tests/studio/recovery_test.c tests/studio/perf_test.c
      tests/studio/layout_test.c tests/studio/a11y_test.c
      tests/studio/keyboard_test.c
      tests/studio/diag_kb_test.c
      tests/studio/collider_prefab_test.c
      tests/studio/render2d_test.c
      tests/studio/map_world_test.c tests/studio/map_import_test.c
      tests/studio/anim_adv_test.c
      tests/studio/audio_adv_test.c
      tests/studio/input_ui_adv_test.c tests/studio/gamepad_test.c
      tests/studio/asset_adv_test.c
      tests/studio/logic_adv_test.c
      tests/studio/multi_test.c tests/studio/prefab_test.c
      tests/studio/layers_test.c tests/studio/camera_test.c
      tests/studio/rule_debug_test.c tests/studio/audio_group_test.c
      tests/studio/i18n_ui_test.c tests/studio/map_perf_test.c)
    mathot_editor_notices(mathot_editor_app)
    add_custom_target(mathot_editor_assets
      COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/editor" "$<TARGET_FILE_DIR:mathot_editor_app>/editor-data" VERBATIM)
    target_compile_definitions(mathot_editor_app PRIVATE MATHOT_STUDIO_EDITOR=1)
    add_dependencies(mathot_editor_app mathot_editor_assets)
    set_target_properties(mathot_editor_app PROPERTIES OUTPUT_NAME mathot-editor)
    target_include_directories(mathot_editor_app PRIVATE
      "${CMAKE_CURRENT_SOURCE_DIR}/src/game_runtime"
      "${CMAKE_CURRENT_SOURCE_DIR}/src/renderer"
      "${CMAKE_CURRENT_SOURCE_DIR}/apps/studio"
      "${CMAKE_CURRENT_SOURCE_DIR}/assets/editor")
    target_link_libraries(mathot_editor_app PRIVATE mathot_studio_runtime mathot_editor_core mathot::mathot SDL3::SDL3)
    if(UNIX AND NOT APPLE)
      target_link_libraries(mathot_editor_app PRIVATE ${CMAKE_DL_LIBS})
    endif()
    add_executable(mathot_player apps/player/player.c)
    add_dependencies(mathot_player mathot_editor_assets)
    set_target_properties(mathot_player PROPERTIES OUTPUT_NAME mathot-player)
    target_include_directories(mathot_player PRIVATE
      "${CMAKE_CURRENT_SOURCE_DIR}/src/game_runtime"
      "${CMAKE_CURRENT_SOURCE_DIR}/src/renderer"
      "${CMAKE_CURRENT_SOURCE_DIR}/apps/studio"
      "${CMAKE_CURRENT_SOURCE_DIR}/assets/editor")
    target_link_libraries(mathot_player PRIVATE mathot_studio_runtime mathot_editor_core mathot::mathot SDL3::SDL3)
    if(UNIX AND NOT APPLE)
      target_link_libraries(mathot_player PRIVATE ${CMAKE_DL_LIBS})
    endif()
    if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
      target_compile_options(mathot_studio_runtime PRIVATE -Wformat=2)
      target_compile_options(mathot_editor_app PRIVATE -Wformat=2)
      target_compile_options(mathot_player PRIVATE -Wformat=2)
    endif()
    if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
      if(NOT CMAKE_CROSSCOMPILING AND NOT EMSCRIPTEN)
        add_executable(mathot_reload_test tests/studio/reload_library.c src/game_runtime/hot_reload.c)
        target_include_directories(mathot_reload_test PRIVATE src/game_runtime assets/editor)
        target_link_libraries(mathot_reload_test PRIVATE mathot_editor_core mathot::mathot SDL3::SDL3)
        foreach(version IN ITEMS legacy first second invalid)
          add_library(reload_${version} MODULE tests/studio/reload_fixture.c)
          target_include_directories(reload_${version} PRIVATE assets/editor)
          target_compile_features(reload_${version} PRIVATE c_std_23)
          target_compile_definitions(reload_${version} PRIVATE FIXTURE_${version}=1)
          add_dependencies(mathot_reload_test reload_${version})
        endforeach()
        add_test(NAME editor.reload_library COMMAND mathot_reload_test
          "$<TARGET_FILE:reload_legacy>" "$<TARGET_FILE:reload_first>"
          "$<TARGET_FILE:reload_second>" "$<TARGET_FILE:reload_invalid>")
      endif()
      add_test(NAME editor.studio_scale COMMAND mathot_editor_app --test-foundation)
      set_tests_properties(editor.studio_scale PROPERTIES TIMEOUT 60)
      add_test(NAME editor.invalid_test_args COMMAND "${CMAKE_COMMAND}"
        "-DPROGRAM=$<TARGET_FILE:mathot_editor_app>" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/editor_args.cmake")
      set_tests_properties(editor.invalid_test_args PROPERTIES TIMEOUT 20)
      add_test(NAME player.invalid_args COMMAND "${CMAKE_COMMAND}"
        "-DPROGRAM=$<TARGET_FILE:mathot_player>"
        "-DTEST_DIR=${CMAKE_CURRENT_BINARY_DIR}/player_args_tmp"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/player_args.cmake")
      set_tests_properties(player.invalid_args PROPERTIES TIMEOUT 20)
    endif()
    add_executable(mathot_arcade examples/arcade.c)
    set_target_properties(mathot_arcade PROPERTIES OUTPUT_NAME mathot-arcade)
    target_link_libraries(mathot_arcade PRIVATE mathot::mathot SDL3::SDL3)
  endif()
  if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
    mathot_test(renderer capabilities)
    target_link_libraries(mathot_capabilities_test PRIVATE SDL3::SDL3 Vulkan::Vulkan)
    if(MATHOT_GPU_TESTS)
      mathot_test(renderer device)
      target_link_libraries(mathot_device_test PRIVATE SDL3::SDL3 Vulkan::Vulkan)
      mathot_test(renderer window_config)
      target_link_libraries(mathot_window_config_test PRIVATE SDL3::SDL3 Vulkan::Vulkan)
      mathot_test(renderer texture)
      target_compile_definitions(mathot_renderer PRIVATE MT_MEASURE_UPLOAD)
      target_sources(mathot_texture_test PRIVATE tests/texture_reuse.c tests/texture_mipmaps.c)
      target_link_libraries(mathot_texture_test PRIVATE SDL3::SDL3 Vulkan::Vulkan)
      mathot_test(renderer shader)
      mathot_test(renderer sprites)
      mathot_test(renderer render_target)
      mathot_test(renderer lines)
      mathot_test(renderer curves)
      mathot_test(ui ui_text)
      target_sources(mathot_ui_text_test PRIVATE tests/ui_font_gpu.c)
      set_tests_properties(renderer.device renderer.window_config renderer.texture renderer.shader renderer.sprites
        renderer.render_target renderer.lines renderer.curves ui.ui_text PROPERTIES TIMEOUT 30 LABELS gpu
        FAIL_REGULAR_EXPRESSION "VUID-|Validation Error|SYNC-HAZARD")
    endif()
    if(MATHOT_GPU_TESTS AND MATHOT_BUILD_EXAMPLES)
      add_test(NAME renderer.resize COMMAND mathot_clear --resize)
      add_test(NAME renderer.present COMMAND mathot_clear --test)
      add_test(NAME example.sprites COMMAND mathot_sprites --test)
      set_tests_properties(renderer.resize renderer.present example.sprites PROPERTIES TIMEOUT 30 LABELS gpu
        FAIL_REGULAR_EXPRESSION "VUID-|Validation Error|SYNC-HAZARD")
    endif()
  endif()
endif()

if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING AND (MATHOT_CHECK_SDL OR MATHOT_GRAPHICS))
  mathot_test(platform window_repeat)
  if(NOT MATHOT_GRAPHICS)
    # Ekransız SDL denetiminde platform kodunu yalnız test programına bağla.
    target_sources(mathot_window_repeat_test PRIVATE src/platform/window.c)
  endif()
  target_link_libraries(mathot_window_repeat_test PRIVATE SDL3::SDL3)
  set_tests_properties(platform.window_repeat PROPERTIES ENVIRONMENT "SDL_VIDEO_DRIVER=dummy" TIMEOUT 10)
endif()

option(MATHOT_FILES "Build the virtual filesystem and TOML reader" OFF)
if(MATHOT_FILES)
  set(toml_url https://raw.githubusercontent.com/cktan/tomlc17/R261116/src)
  mathot_download(toml/tomlc17.c "${toml_url}/tomlc17.c"
    41cedef3c1214a5bbfac750bd2017ac7ba2952429b436af50f2582decf6e29cf)
  mathot_download(toml/tomlc17.h "${toml_url}/tomlc17.h"
    29c0909092f4b23c7edce705167064f4a90548db5334b4aa2cd95d7ad801adb9)
  mathot_module(filesystem src/filesystem/files.c src/filesystem/package.c src/filesystem/settings.c
    "${MATHOT_DEPS_DIR}/toml/tomlc17.c")
  target_include_directories(mathot_filesystem SYSTEM PRIVATE "${MATHOT_DEPS_DIR}/toml")
  target_compile_definitions(mathot PUBLIC MATHOT_HAS_FILES)
  mathot_download(stb/stb_image.h
    https://raw.githubusercontent.com/nothings/stb/1da9ade1e66195252114f5da497f244704a6c58d/stb_image.h
    dfc2aadda6295f67f677587773f25e5bf8c8ad427ed0db7c518525c91e72e020)
  mathot_module(resources src/resources/resources.c src/resources/ktx2.c)
  mathot_module(scene src/scene/scene.c)
  target_include_directories(mathot_resources SYSTEM PRIVATE "${MATHOT_DEPS_DIR}/stb")
  target_include_directories(mathot_editor_core SYSTEM PRIVATE "${MATHOT_DEPS_DIR}/stb")
  if(UNIX)
    target_link_libraries(mathot_resources PRIVATE Threads::Threads)
  endif()
  if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
    find_package(Python3 3.9 REQUIRED COMPONENTS Interpreter)
    add_test(NAME build.dependency_download COMMAND Python3::Interpreter
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/dependency_download.py" "${CMAKE_COMMAND}")
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
      add_test(NAME tools.packager_audit COMMAND Python3::Interpreter
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/packager_audit.py")
      set_tests_properties(tools.packager_audit PROPERTIES TIMEOUT 30)
      add_test(NAME tools.license_audit COMMAND Python3::Interpreter
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/license_audit.py")
      set_tests_properties(tools.license_audit PROPERTIES TIMEOUT 30)
      add_test(NAME tools.merge_atlas COMMAND Python3::Interpreter
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/merge_atlas.py")
      set_tests_properties(tools.merge_atlas PROPERTIES TIMEOUT 30)
      add_test(NAME tools.crash_repro COMMAND Python3::Interpreter
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/crash_repro.py")
      set_tests_properties(tools.crash_repro PROPERTIES TIMEOUT 30)
      add_test(NAME tools.packaging_tracy COMMAND Python3::Interpreter
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/packaging_tracy.py")
      set_tests_properties(tools.packaging_tracy PROPERTIES TIMEOUT 30)
      add_test(NAME tools.gpu_disk_api COMMAND Python3::Interpreter
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/gpu_disk_api.py")
      set_tests_properties(tools.gpu_disk_api PROPERTIES TIMEOUT 30)
      add_test(NAME tools.consumer_colab COMMAND Python3::Interpreter
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/consumer_colab.py")
      set_tests_properties(tools.consumer_colab PROPERTIES TIMEOUT 30)
      add_test(NAME tools.build_sync_fixtures COMMAND Python3::Interpreter
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/build_sync_fixtures.py")
      set_tests_properties(tools.build_sync_fixtures PROPERTIES TIMEOUT 30)
      add_test(NAME tools.docs_quality_pack COMMAND Python3::Interpreter
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/docs_quality_pack.py")
      set_tests_properties(tools.docs_quality_pack PROPERTIES TIMEOUT 30)
      add_test(NAME tools.task_art_zorder COMMAND Python3::Interpreter
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/task_art_zorder.py")
      set_tests_properties(tools.task_art_zorder PROPERTIES TIMEOUT 30)
      add_test(NAME tools.frame_scale_update COMMAND Python3::Interpreter
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/frame_scale_update.py")
      set_tests_properties(tools.frame_scale_update PROPERTIES TIMEOUT 30)
      add_test(NAME tools.studio_pack_audit COMMAND Python3::Interpreter
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/studio_pack_audit.py")
      set_tests_properties(tools.studio_pack_audit PROPERTIES TIMEOUT 30)
      add_test(NAME tools.studio_delivery_scenes COMMAND Python3::Interpreter
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/studio_delivery_scenes.py")
      set_tests_properties(tools.studio_delivery_scenes PROPERTIES TIMEOUT 90)
      add_test(NAME tools.studio_anim_recovery COMMAND Python3::Interpreter
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/studio_anim_recovery.py")
      set_tests_properties(tools.studio_anim_recovery PROPERTIES TIMEOUT 90)
      add_test(NAME tools.studio_merge_anim_perf COMMAND Python3::Interpreter
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/studio_merge_anim_perf.py")
      set_tests_properties(tools.studio_merge_anim_perf PROPERTIES TIMEOUT 30)
      add_test(NAME tools.studio_splitter_parity_atlas COMMAND Python3::Interpreter
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/studio_splitter_parity_atlas.py")
      set_tests_properties(tools.studio_splitter_parity_atlas PROPERTIES TIMEOUT 30)
      add_test(NAME tools.studio_persist_rules_repro COMMAND Python3::Interpreter
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/studio_persist_rules_repro.py")
      set_tests_properties(tools.studio_persist_rules_repro PROPERTIES TIMEOUT 30)
      add_test(NAME tools.studio_png_stream COMMAND Python3::Interpreter
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/studio_png_stream.py")
      set_tests_properties(tools.studio_png_stream PROPERTIES TIMEOUT 10)
      add_test(NAME docs.progress_atlas COMMAND Python3::Interpreter
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/progress_atlas.py")
      set_tests_properties(docs.progress_atlas PROPERTIES TIMEOUT 20)
      add_test(NAME tools.studio_gizmo_ergonomy_drawer COMMAND Python3::Interpreter
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/studio_gizmo_ergonomy_drawer.py")
      set_tests_properties(tools.studio_gizmo_ergonomy_drawer PROPERTIES TIMEOUT 45)
      add_test(NAME tools.studio_project_guard_sample COMMAND Python3::Interpreter
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/studio_project_guard_sample.py")
      set_tests_properties(tools.studio_project_guard_sample PROPERTIES TIMEOUT 45)
      add_test(NAME tools.mathot_cli COMMAND Python3::Interpreter
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/mathot_cli.py")
      set_tests_properties(tools.mathot_cli PROPERTIES TIMEOUT 20)
      add_test(NAME tools.docs_site COMMAND Python3::Interpreter
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_docs_site.py")
      set_tests_properties(tools.docs_site PROPERTIES TIMEOUT 45)
      add_test(NAME tools.docs_examples COMMAND Python3::Interpreter
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_docs_examples.py")
      set_tests_properties(tools.docs_examples PROPERTIES TIMEOUT 60)
      add_test(NAME tools.new_project COMMAND Python3::Interpreter
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_new_project.py"
        --hub "$<TARGET_FILE:mathot_editor_project_test>")
      set_tests_properties(tools.new_project PROPERTIES TIMEOUT 90)
      add_test(NAME tools.scene_apply COMMAND Python3::Interpreter
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_scene_apply.py")
      set_tests_properties(tools.scene_apply PROPERTIES TIMEOUT 45)
      add_test(NAME tools.lsp_rules COMMAND Python3::Interpreter
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_lsp.py")
      set_tests_properties(tools.lsp_rules PROPERTIES
        TIMEOUT 45
        ENVIRONMENT "MATHOT_EDITOR_RULES_BIN=$<TARGET_FILE:mathot_editor_rules_test>")
      add_test(NAME tools.wasm_package COMMAND Python3::Interpreter
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/wasm_package.py")
      set_tests_properties(tools.wasm_package PROPERTIES TIMEOUT 20)
    endif()
    add_executable(mathot_package_test tests/package.c)
    target_link_libraries(mathot_package_test PRIVATE mathot::mathot)
    add_test(NAME filesystem.package COMMAND Python3::Interpreter
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/package.py" "$<TARGET_FILE:mathot_package_test>")
    add_executable(mathot_scene_test tests/scene.c)
    target_link_libraries(mathot_scene_test PRIVATE mathot::mathot)
    add_test(NAME scene.transition COMMAND mathot_scene_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")
    add_executable(mathot_resources_test tests/resources.c)
    target_link_libraries(mathot_resources_test PRIVATE mathot::mathot)
    add_test(NAME resources.image COMMAND mathot_resources_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")
    set_tests_properties(resources.image PROPERTIES RESOURCE_LOCK reload_file)
    add_executable(mathot_ktx2_test tests/ktx2.c)
    target_link_libraries(mathot_ktx2_test PRIVATE mathot::mathot)
    add_test(NAME resources.ktx2 COMMAND mathot_ktx2_test)
    add_executable(mathot_async_load_test tests/async_load.c)
    target_link_libraries(mathot_async_load_test PRIVATE mathot::mathot)
    add_test(NAME resources.async COMMAND mathot_async_load_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")
    if(MATHOT_GRAPHICS AND MATHOT_GPU_TESTS)
      if(MATHOT_BUILD_EXAMPLES)
        add_test(NAME editor.keyboard COMMAND Python3::Interpreter
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/mathot_cli.py" studio keyboard "$<TARGET_FILE:mathot_editor_app>")
        set_tests_properties(editor.keyboard PROPERTIES LABELS studio TIMEOUT 180
          FAIL_REGULAR_EXPRESSION "VUID-|Validation Error|SYNC-HAZARD")
        add_test(NAME editor.diag_kb COMMAND Python3::Interpreter
          "${CMAKE_CURRENT_SOURCE_DIR}/scripts/studyo-tani-klavye.py" "$<TARGET_FILE:mathot_editor_app>")
        set_tests_properties(editor.diag_kb PROPERTIES LABELS studio TIMEOUT 180
          FAIL_REGULAR_EXPRESSION "VUID-|Validation Error|SYNC-HAZARD")
        add_test(NAME editor.export_notices COMMAND Python3::Interpreter
          "${CMAKE_CURRENT_SOURCE_DIR}/tests/export_notices.py"
          "$<TARGET_FILE:mathot_editor_app>" "$<TARGET_FILE:mathot_player>")
        set_tests_properties(editor.export_notices PROPERTIES LABELS studio TIMEOUT 180
          FAIL_REGULAR_EXPRESSION "VUID-|Validation Error|SYNC-HAZARD")
        add_test(NAME editor.collider_prefab COMMAND Python3::Interpreter
          "${CMAKE_CURRENT_SOURCE_DIR}/scripts/studyo-carpisma-prefab.py"
          "$<TARGET_FILE:mathot_editor_app>" "$<TARGET_FILE:mathot_player>")
        set_tests_properties(editor.collider_prefab PROPERTIES LABELS studio TIMEOUT 180
          FAIL_REGULAR_EXPRESSION "VUID-|Validation Error|SYNC-HAZARD")
        add_test(NAME editor.render2d COMMAND Python3::Interpreter
          "${CMAKE_CURRENT_SOURCE_DIR}/scripts/studyo-cizim2d.py"
          "$<TARGET_FILE:mathot_editor_app>" "$<TARGET_FILE:mathot_player>")
        set_tests_properties(editor.render2d PROPERTIES LABELS studio TIMEOUT 180
          FAIL_REGULAR_EXPRESSION "VUID-|Validation Error|SYNC-HAZARD")
        add_test(NAME editor.map_world COMMAND Python3::Interpreter
          "${CMAKE_CURRENT_SOURCE_DIR}/scripts/studyo-harita-dunya.py"
          "$<TARGET_FILE:mathot_editor_app>" "$<TARGET_FILE:mathot_player>")
        set_tests_properties(editor.map_world PROPERTIES LABELS studio TIMEOUT 180
          FAIL_REGULAR_EXPRESSION "VUID-|Validation Error|SYNC-HAZARD")
        add_test(NAME editor.map_import COMMAND Python3::Interpreter
          "${CMAKE_CURRENT_SOURCE_DIR}/scripts/studyo-harita-aktar.py"
          "$<TARGET_FILE:mathot_editor_app>" "$<TARGET_FILE:mathot_player>")
        set_tests_properties(editor.map_import PROPERTIES LABELS studio TIMEOUT 180
          FAIL_REGULAR_EXPRESSION "VUID-|Validation Error|SYNC-HAZARD")
        add_test(NAME editor.anim_adv COMMAND Python3::Interpreter
          "${CMAKE_CURRENT_SOURCE_DIR}/scripts/studyo-anim-ileri.py"
          "$<TARGET_FILE:mathot_editor_app>" "$<TARGET_FILE:mathot_player>")
        set_tests_properties(editor.anim_adv PROPERTIES LABELS studio TIMEOUT 180
          FAIL_REGULAR_EXPRESSION "VUID-|Validation Error|SYNC-HAZARD")
        add_test(NAME editor.audio_adv COMMAND Python3::Interpreter
          "${CMAKE_CURRENT_SOURCE_DIR}/scripts/studyo-ses-ileri.py"
          "$<TARGET_FILE:mathot_editor_app>" "$<TARGET_FILE:mathot_player>")
        set_tests_properties(editor.audio_adv PROPERTIES LABELS studio TIMEOUT 180
          FAIL_REGULAR_EXPRESSION "VUID-|Validation Error|SYNC-HAZARD")
        add_test(NAME editor.input_ui_adv COMMAND Python3::Interpreter
          "${CMAKE_CURRENT_SOURCE_DIR}/scripts/studyo-girdi-arayuz.py"
          "$<TARGET_FILE:mathot_editor_app>" "$<TARGET_FILE:mathot_player>")
        set_tests_properties(editor.input_ui_adv PROPERTIES LABELS studio TIMEOUT 180
          FAIL_REGULAR_EXPRESSION "VUID-|Validation Error|SYNC-HAZARD")
        add_test(NAME editor.asset_adv COMMAND Python3::Interpreter
          "${CMAKE_CURRENT_SOURCE_DIR}/scripts/studyo-varlik-ileri.py"
          "$<TARGET_FILE:mathot_editor_app>" "$<TARGET_FILE:mathot_player>")
        set_tests_properties(editor.asset_adv PROPERTIES LABELS studio TIMEOUT 180
          FAIL_REGULAR_EXPRESSION "VUID-|Validation Error|SYNC-HAZARD")
        if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
          add_test(NAME editor.docs_player COMMAND Python3::Interpreter
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_docs_examples.py"
            --player "$<TARGET_FILE:mathot_player>")
          set_tests_properties(editor.docs_player PROPERTIES LABELS studio TIMEOUT 240
            FAIL_REGULAR_EXPRESSION "VUID-|Validation Error|SYNC-HAZARD")
        endif()
        add_test(NAME editor.logic_adv COMMAND Python3::Interpreter
          "${CMAKE_CURRENT_SOURCE_DIR}/scripts/studyo-oyun-mantigi.py"
          "$<TARGET_FILE:mathot_editor_app>" "$<TARGET_FILE:mathot_player>")
        set_tests_properties(editor.logic_adv PROPERTIES LABELS studio TIMEOUT 180
          FAIL_REGULAR_EXPRESSION "VUID-|Validation Error|SYNC-HAZARD")
      endif()
      add_test(NAME scene.pixels COMMAND mathot_scene_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures" --gpu)
      set_tests_properties(scene.pixels PROPERTIES LABELS gpu TIMEOUT 30
        FAIL_REGULAR_EXPRESSION "VUID-|Validation Error|SYNC-HAZARD")
      add_test(NAME resources.pixels COMMAND mathot_resources_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures" --gpu)
      set_tests_properties(resources.pixels PROPERTIES RESOURCE_LOCK reload_file LABELS gpu TIMEOUT 30
        FAIL_REGULAR_EXPRESSION "VUID-|Validation Error|SYNC-HAZARD")
    endif()
    add_executable(mathot_files_test tests/files.c)
    target_link_libraries(mathot_files_test PRIVATE mathot::mathot)
    add_test(NAME filesystem.files COMMAND mathot_files_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")
    add_test(NAME filesystem.diagnostics COMMAND "${CMAKE_COMMAND}"
      "-DPROGRAM=$<TARGET_FILE:mathot_files_test>" "-DFIXTURES=${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures"
      -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/file_diagnostics.cmake")
  endif()
endif()

option(MATHOT_AUDIO "Build miniaudio playback (requires MATHOT_FILES)" OFF)
if(MATHOT_AUDIO)
  if(NOT MATHOT_FILES)
    message(FATAL_ERROR "MATHOT_AUDIO requires MATHOT_FILES=ON")
  endif()
  mathot_download(miniaudio/miniaudio.h
    https://raw.githubusercontent.com/mackron/miniaudio/0.11.26/miniaudio.h
    6b376c7fbb1352ba1e0e432ab66069b335ea9405e45cb6c30b97ef0f3c9c3e0e)
  mathot_module(audio src/audio/audio.c src/audio/backend.c)
  target_include_directories(mathot_audio SYSTEM PRIVATE "${MATHOT_DEPS_DIR}/miniaudio")
  target_compile_definitions(mathot PUBLIC MATHOT_HAS_AUDIO)
  if(MATHOT_BUILD_EXAMPLES)
    add_executable(mathot_play examples/audio.c)
    target_link_libraries(mathot_play PRIVATE mathot::mathot)
  endif()
  if(UNIX)
    # Threads çekirdekteki iş kuyruğuyla zaten bağlıdır.
    target_link_libraries(mathot PRIVATE ${CMAKE_DL_LIBS})
  endif()
  if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
    add_executable(mathot_audio_test tests/audio.c)
    target_link_libraries(mathot_audio_test PRIVATE mathot::mathot)
    add_test(NAME audio.playback COMMAND mathot_audio_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")
  endif()
endif()

if(MATHOT_BUILD_EXAMPLES AND MATHOT_GRAPHICS AND MATHOT_AUDIO)
  add_executable(mathot_media examples/media.c)
  target_link_libraries(mathot_media PRIVATE mathot::mathot)
  if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING AND MATHOT_GPU_TESTS)
    add_test(NAME example.media COMMAND Python3::Interpreter
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/package.py" "$<TARGET_FILE:mathot_package_test>"
      "$<TARGET_FILE:mathot_media>")
    set_tests_properties(example.media PROPERTIES LABELS gpu TIMEOUT 30
      FAIL_REGULAR_EXPRESSION "VUID-|Validation Error|SYNC-HAZARD")
  endif()
endif()

if(MATHOT_BUILD_EXAMPLES AND MATHOT_GRAPHICS AND MATHOT_FILES)
  add_executable(mathot_scenes examples/scenes.c examples/landscape.c examples/label.c)
  target_sources(mathot_scenes PRIVATE "$<$<CONFIG:Debug,RelWithDebInfo>:examples/overlay.c>")
  target_link_libraries(mathot_scenes PRIVATE mathot::mathot SDL3::SDL3)
  if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING AND MATHOT_GPU_TESTS)
    add_test(NAME example.scenes COMMAND mathot_scenes --test)
    set_tests_properties(example.scenes PROPERTIES LABELS gpu TIMEOUT 30
      FAIL_REGULAR_EXPRESSION "VUID-|Validation Error|SYNC-HAZARD")
  endif()
endif()

if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING AND MATHOT_GRAPHICS
   AND MATHOT_BUILD_EXAMPLES AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
  include(CheckCSourceCompiles)
  check_c_source_compiles([=[
    #include <stdlib.h>
    #ifndef __GLIBC__
    #error "not glibc"
    #endif
    int main(void) { return 0; }
  ]=] MATHOT_HAS_GLIBC)
  if(MATHOT_HAS_GLIBC)
    add_library(mathot_alloc_probe SHARED tests/alloc_probe.c)
    target_compile_features(mathot_alloc_probe PRIVATE c_std_23)
  else()
    message(STATUS "mathot_alloc_probe skipped: glibc not detected")
  endif()
endif()

if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING AND MATHOT_GRAPHICS AND MATHOT_GPU_TESTS)
  include(cmake/Sanitizer.cmake)
  mathot_configure_gpu_lsan()
  if(MATHOT_BUILD_EXAMPLES AND MATHOT_AUDIO AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_test(NAME build.gpu_manifest COMMAND Python3::Interpreter
      "${CMAKE_CURRENT_SOURCE_DIR}/scripts/gpu-paketi.py" --check-list "${CMAKE_CURRENT_BINARY_DIR}")
    set_tests_properties(build.gpu_manifest PROPERTIES TIMEOUT 30)
  endif()
endif()

include(cmake/Debug.cmake)

if(MATHOT_BUILD_SHOWCASE)
  add_subdirectory(showcase/star_courier)
  add_subdirectory(showcase/sky_jumper)
  add_subdirectory(showcase/nova_swarm)
endif()

if(MATHOT_BUILD_PLAYGROUND)
  add_subdirectory(apps/playground)
endif()

if(PROJECT_IS_TOP_LEVEL)
  include(cmake/Install.cmake)
endif()
