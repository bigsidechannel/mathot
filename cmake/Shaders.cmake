# Derlenmiş 32 bit SPIR-V dizisini kütüphaneye göm.
function(mathot_shader name)
  set(source "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${name}")
  set(output "${CMAKE_CURRENT_BINARY_DIR}/shaders/${name}.inc")
  add_custom_command(OUTPUT "${output}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/shaders"
    COMMAND Vulkan::glslc --target-env=vulkan1.3 -Werror -mfmt=c "${source}" -o "${output}"
    DEPENDS "${source}" Vulkan::glslc VERBATIM)
  target_sources(mathot_renderer PRIVATE "${output}")
endfunction()
target_include_directories(mathot_renderer PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/shaders")
mathot_shader(fullscreen.vert)
mathot_shader(effect.frag)
mathot_shader(post2d.frag)
mathot_shader(sprite.vert)
mathot_shader(sprite.frag)
mathot_shader(mesh3d.vert)
mathot_shader(mesh3d.frag)
