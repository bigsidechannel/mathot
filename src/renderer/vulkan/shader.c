#include "internal.h"
#include <math.h>
#include <string.h>

// glslc -mfmt=c çıktısı derleme sırasında hizalı SPIR-V dizisine dönüşür.
static const uint32_t fullscreen[] =
#include "fullscreen.vert.inc"
    ;
static const uint32_t effect[] =
#include "effect.frag.inc"
    ;
static const uint32_t post2d_frag[] =
#include "post2d.frag.inc"
    ;

typedef struct {
  float params[4];
  float tint[4];
  float resolution[4];
  float region[4];
} MtPostPush;

static VkResult module(VkDevice device, MtShaderCode code,
                       VkShaderModule *out) {
  const VkShaderModuleCreateInfo info = {
      .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
      .codeSize = code.bytes,
      .pCode = code.data};
  return vkCreateShaderModule(device, &info, NULL, out);
}

MtResult mt_vk_pipeline(MtRenderer *r, const MtPipelineSpec *spec,
                        VkPipeline *out) {
  VkShaderModule vertex, fragment;
  MT_VK_TRY(module(r->device, spec->vertex, &vertex));
  VkResult status = module(r->device, spec->fragment, &fragment);
  if (status != VK_SUCCESS) {
    vkDestroyShaderModule(r->device, vertex, NULL);
    return mt_vk_error("fragment", status);
  }
  const VkPipelineShaderStageCreateInfo stages[] = {
      {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
       .stage = VK_SHADER_STAGE_VERTEX_BIT,
       .module = vertex,
       .pName = "main"},
      {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
       .stage = VK_SHADER_STAGE_FRAGMENT_BIT,
       .module = fragment,
       .pName = "main"}};
  const VkPipelineInputAssemblyStateCreateInfo assembly = {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
      .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
  const VkPipelineViewportStateCreateInfo viewport = {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
      .viewportCount = 1,
      .scissorCount = 1};
  const VkPipelineRasterizationStateCreateInfo raster = {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
      .polygonMode = VK_POLYGON_MODE_FILL,
      .cullMode = spec->cull_back ? VK_CULL_MODE_BACK_BIT : VK_CULL_MODE_NONE,
      .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE,
      .lineWidth = 1};
  const VkPipelineMultisampleStateCreateInfo samples = {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
      .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT};
  const VkPipelineDepthStencilStateCreateInfo depth_state = {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
      .depthTestEnable = spec->depth_test ? VK_TRUE : VK_FALSE,
      .depthWriteEnable = spec->depth_test ? VK_TRUE : VK_FALSE,
      .depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL};
  const bool enable_blend = spec->blend || spec->blend_mode != MT_BLEND_ALPHA;
  VkBlendFactor src_rgb = VK_BLEND_FACTOR_SRC_ALPHA;
  VkBlendFactor dst_rgb = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
  VkBlendFactor src_a = VK_BLEND_FACTOR_ONE;
  VkBlendFactor dst_a = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
  switch (spec->blend_mode) {
  case MT_BLEND_ADDITIVE:
    src_rgb = VK_BLEND_FACTOR_SRC_ALPHA;
    dst_rgb = VK_BLEND_FACTOR_ONE;
    src_a = VK_BLEND_FACTOR_ONE;
    dst_a = VK_BLEND_FACTOR_ONE;
    break;
  case MT_BLEND_MULTIPLY:
    src_rgb = VK_BLEND_FACTOR_DST_COLOR;
    dst_rgb = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    src_a = VK_BLEND_FACTOR_ZERO;
    dst_a = VK_BLEND_FACTOR_ONE;
    break;
  case MT_BLEND_PREMULTIPLIED:
    src_rgb = VK_BLEND_FACTOR_ONE;
    dst_rgb = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    src_a = VK_BLEND_FACTOR_ONE;
    dst_a = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    break;
  case MT_BLEND_ALPHA:
  default:
    break;
  }
  const VkPipelineColorBlendAttachmentState blend = {
      .blendEnable = enable_blend,
      .srcColorBlendFactor = src_rgb,
      .dstColorBlendFactor = dst_rgb,
      .srcAlphaBlendFactor = src_a,
      .dstAlphaBlendFactor = dst_a,
      .colorWriteMask = 0xf};
  const VkPipelineColorBlendStateCreateInfo colors = {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
      .attachmentCount = 1,
      .pAttachments = &blend};
  const VkDynamicState dynamic[] = {VK_DYNAMIC_STATE_VIEWPORT,
                                    VK_DYNAMIC_STATE_SCISSOR};
  const VkPipelineDynamicStateCreateInfo state = {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
      .dynamicStateCount = 2,
      .pDynamicStates = dynamic};
  const VkFormat color_fmt =
      spec->color_format ? spec->color_format : r->format;
  const VkFormat depth_fmt =
      spec->no_depth
          ? VK_FORMAT_UNDEFINED
          : (spec->depth_format ? spec->depth_format : r->depth_format);
  const VkPipelineRenderingCreateInfo rendering = {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
      .colorAttachmentCount = 1,
      .pColorAttachmentFormats = &color_fmt,
      .depthAttachmentFormat = depth_fmt};
  const VkGraphicsPipelineCreateInfo create = {
      .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
      .pNext = &rendering,
      .stageCount = 2,
      .pStages = stages,
      .pVertexInputState = spec->input,
      .pInputAssemblyState = &assembly,
      .pViewportState = &viewport,
      .pRasterizationState = &raster,
      .pMultisampleState = &samples,
      .pDepthStencilState = &depth_state,
      .pColorBlendState = &colors,
      .pDynamicState = &state,
      .layout = spec->layout};
  VkPipeline pipeline = VK_NULL_HANDLE;
  status = vkCreateGraphicsPipelines(r->device, VK_NULL_HANDLE, 1, &create,
                                     NULL, &pipeline);
  vkDestroyShaderModule(r->device, fragment, NULL);
  vkDestroyShaderModule(r->device, vertex, NULL);
  if (status != VK_SUCCESS)
    return mt_vk_error("vkCreateGraphicsPipelines", status);
  *out = pipeline;
  return MT_SUCCESS;
}

static MtResult replace_effect(MtRenderer *r, MtShaderCode fragment) {
  const VkPipelineVertexInputStateCreateInfo input = {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
  const MtPipelineSpec spec = {.layout = r->effect_layout,
                               .input = &input,
                               .vertex = {fullscreen, sizeof(fullscreen)},
                               .fragment = fragment};
  VkPipeline next = VK_NULL_HANDLE;
  MtResult result = mt_vk_pipeline(r, &spec, &next);
  if (result == MT_SUCCESS) {
    // Hazırlık önceki karenin çitinden sonra çalışır.
    vkDestroyPipeline(r->device, r->effect, NULL);
    r->effect = next;
    r->effect_format = r->format;
  }
  return result;
}

MtResult mt_renderer_effect(MtRenderer *r, bool enabled) {
  if (!r)
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "effect", "Missing renderer");
  r->effect_enabled = enabled;
  return MT_SUCCESS;
}

#ifdef MATHOT_DEVELOPER
MtResult mt_renderer_watch_fragment(MtRenderer *r, const char *path) {
  if (!r || (path && (!*path || *path == '-')))
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "watch",
                      "Invalid renderer or path");
  char *name = path ? SDL_strdup(path) : NULL;
  if (path && !name)
    return MT_VK_FAIL(MT_ERROR_OUT_OF_MEMORY, "watch",
                      "Cannot copy shader path");
  SDL_free(r->watch_path);
  SDL_free(r->watch_data);
  r->watch_path = name;
  r->watch_data = NULL;
  r->watch_bytes = 0;
  r->watch_missing = false;
  return MT_SUCCESS;
}

static void refresh(MtRenderer *r) {
  size_t length = 0;
  void *data = SDL_LoadFile(r->watch_path, &length);
  if (!data) {
    if (!r->watch_missing)
      MT_FAIL(NULL, MT_ERROR_IO, "shader", r->watch_path, SDL_GetError());
    r->watch_missing = true;
    return;
  }
  r->watch_missing = false;
  if (r->watch_data && length == r->watch_bytes &&
      memcmp(data, r->watch_data, length) == 0) {
    SDL_free(data);
    return;
  }
  SDL_free(r->watch_data);
  r->watch_data = data;
  r->watch_bytes = length;
  // Yolu kabuğa aktarmadan derleyiciye ayrı bir argüman olarak ilet.
  const char *args[] = {MT_GLSLC,      "--target-env=vulkan1.3",
                        "-Werror",     "-fshader-stage=frag",
                        "-o",          "-",
                        r->watch_path, NULL};
  SDL_PropertiesID props = SDL_CreateProperties();
  SDL_Process *process = NULL;
  if (props &&
      SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER,
                             (void *)args) &&
      SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER,
                            SDL_PROCESS_STDIO_APP) &&
      SDL_SetBooleanProperty(
          props, SDL_PROP_PROCESS_CREATE_STDERR_TO_STDOUT_BOOLEAN, true))
    process = SDL_CreateProcessWithProperties(props);
  SDL_DestroyProperties(props);
  if (!process) {
    MT_FAIL(NULL, MT_ERROR_IO, "shader", "glslc", SDL_GetError());
    return;
  }
  int code = -1;
  size_t bytes = 0;
  void *output = SDL_ReadProcess(process, &bytes, &code);
  SDL_DestroyProcess(process);
  if (code != 0 || !output || bytes < 20 || bytes % 4 ||
      ((uint32_t *)output)[0] != 0x07230203) {
    MT_FAIL(NULL, MT_ERROR_IO, "shader", r->watch_path,
            code != 0 && output ? (char *)output : "Invalid SPIR-V output");
  } else {
    replace_effect(r, (MtShaderCode){output, bytes});
  }
  SDL_free(output);
}
#endif

MtResult mt_vk_prepare_effect(MtRenderer *r) {
  if (!r->effect_enabled)
    return MT_SUCCESS;
  if (!r->effect_layout) {
    const VkPipelineLayoutCreateInfo layout = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    MT_VK_TRY(
        vkCreatePipelineLayout(r->device, &layout, NULL, &r->effect_layout));
  }
  if (!r->effect || r->effect_format != r->format) {
    MtResult result = replace_effect(r, (MtShaderCode){effect, sizeof(effect)});
    if (result != MT_SUCCESS)
      return result;
    SDL_free(r->watch_data);
    r->watch_data = NULL;
  }
#ifdef MATHOT_DEVELOPER
  if (r->watch_path)
    refresh(r);
#endif
  return MT_SUCCESS;
}

void mt_vk_drop_effect(MtRenderer *r) {
  SDL_free(r->watch_data);
  SDL_free(r->watch_path);
  vkDestroyPipeline(r->device, r->effect, NULL);
  vkDestroyPipelineLayout(r->device, r->effect_layout, NULL);
}

static bool valid_color_range(MtColor c) {
  return c.r >= 0.0f && c.r <= 1.0f && c.g >= 0.0f && c.g <= 1.0f &&
         c.b >= 0.0f && c.b <= 1.0f && c.a >= 0.0f && c.a <= 1.0f;
}

bool mt_vk_post_active(const MtRenderer *r) {
  if (!r)
    return false;
  return r->post_custom_spirv != NULL ||
         (r->post_config.effect != MT_POST_NONE &&
          r->post_config.strength > 0.0001f) ||
         r->post_config.tint.a > 0.0001f;
}

static MtResult ensure_post_layout(MtRenderer *r) {
  MtResult sprite_layout = mt_vk_ensure_sprite_layout(r);
  if (sprite_layout != MT_SUCCESS)
    return sprite_layout;
  if (r->post_layout)
    return MT_SUCCESS;
  const VkPushConstantRange range = {.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
                                     .offset = 0,
                                     .size = sizeof(MtPostPush)};
  const VkPipelineLayoutCreateInfo info = {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
      .setLayoutCount = 1,
      .pSetLayouts = &r->descriptor_layout,
      .pushConstantRangeCount = 1,
      .pPushConstantRanges = &range};
  MT_VK_TRY(vkCreatePipelineLayout(r->device, &info, NULL, &r->post_layout));
  return MT_SUCCESS;
}

static MtResult build_post_pipeline(MtRenderer *r, MtShaderCode fragment,
                                    VkPipeline *out) {
  const VkPipelineVertexInputStateCreateInfo input = {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
  const MtPipelineSpec spec = {.layout = r->post_layout,
                               .input = &input,
                               .vertex = {fullscreen, sizeof(fullscreen)},
                               .fragment = fragment,
                               .color_format = r->format,
                               .no_depth = true};
  return mt_vk_pipeline(r, &spec, out);
}

MtResult mt_renderer_post_process(MtRenderer *r, MtPostProcess2 config) {
  if (!r || config.effect < MT_POST_NONE || config.effect > MT_POST_CRT ||
      !isfinite(config.strength) || config.strength < 0.0f ||
      config.strength > 1.0f || !isfinite(config.param0) ||
      !isfinite(config.param1) || !valid_color_range(config.tint) ||
      !isfinite(config.region.x) || !isfinite(config.region.y) ||
      !isfinite(config.region.width) || !isfinite(config.region.height) ||
      config.region.width < 0.0f || config.region.height < 0.0f)
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "post_process",
                      "Invalid renderer or post-process configuration");
  r->post_config = config;
  return MT_SUCCESS;
}

MtResult mt_renderer_post_shader(MtRenderer *r, const uint32_t *spirv,
                                 size_t bytes) {
  if (!r)
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "post_shader",
                      "Missing renderer");
  if (!spirv && bytes == 0) {
    MtResult waited = mt_renderer_wait(r);
    if (waited != MT_SUCCESS)
      return waited;
    free(r->post_custom_spirv);
    r->post_custom_spirv = NULL;
    r->post_custom_bytes = 0;
    r->post_dirty = true;
    return MT_SUCCESS;
  }
  if (!spirv || bytes < 20 || (bytes % 4) != 0 || spirv[0] != 0x07230203u)
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "post_shader",
                      "Invalid SPIR-V bytecode");
  uint32_t *copy = malloc(bytes);
  if (!copy)
    return MT_VK_FAIL(MT_ERROR_OUT_OF_MEMORY, "post_shader",
                      "Cannot copy SPIR-V bytecode");
  memcpy(copy, spirv, bytes);
  MtResult waited = mt_renderer_wait(r);
  if (waited != MT_SUCCESS) {
    free(copy);
    return waited;
  }
  if (r->format != VK_FORMAT_UNDEFINED) {
    MtResult layout = ensure_post_layout(r);
    if (layout != MT_SUCCESS) {
      free(copy);
      return layout;
    }
    VkPipeline next = VK_NULL_HANDLE;
    MtResult built = build_post_pipeline(r, (MtShaderCode){copy, bytes}, &next);
    if (built != MT_SUCCESS) {
      free(copy);
      return built;
    }
    vkDestroyPipeline(r->device, r->post_pipeline, NULL);
    r->post_pipeline = next;
    r->post_format = r->format;
    r->post_dirty = false;
  } else {
    r->post_dirty = true;
  }
  free(r->post_custom_spirv);
  r->post_custom_spirv = copy;
  r->post_custom_bytes = bytes;
  return MT_SUCCESS;
}

MtResult mt_vk_prepare_post(MtRenderer *r) {
  if (!mt_vk_post_active(r))
    return MT_SUCCESS;
  MtResult layout = ensure_post_layout(r);
  if (layout != MT_SUCCESS)
    return layout;
  if (!r->post_pipeline || r->post_format != r->format || r->post_dirty) {
    const MtShaderCode frag =
        r->post_custom_spirv
            ? (MtShaderCode){r->post_custom_spirv, r->post_custom_bytes}
            : (MtShaderCode){post2d_frag, sizeof(post2d_frag)};
    VkPipeline next = VK_NULL_HANDLE;
    MtResult built = build_post_pipeline(r, frag, &next);
    if (built != MT_SUCCESS)
      return built;
    vkDestroyPipeline(r->device, r->post_pipeline, NULL);
    r->post_pipeline = next;
    r->post_format = r->format;
    r->post_dirty = false;
  }
  return MT_SUCCESS;
}

void mt_vk_record_post(MtRenderer *r) {
  const float w = (float)r->extent.width;
  const float h = (float)r->extent.height;
  float u0 = 0.0f, v0 = 0.0f, u1 = 1.0f, v1 = 1.0f;
  if (r->post_config.region.width > 0.0f &&
      r->post_config.region.height > 0.0f && w > 0.0f && h > 0.0f) {
    u0 = SDL_clamp(r->post_config.region.x / w, 0.0f, 1.0f);
    v0 = SDL_clamp(r->post_config.region.y / h, 0.0f, 1.0f);
    u1 = SDL_clamp((r->post_config.region.x + r->post_config.region.width) / w,
                   0.0f, 1.0f);
    v1 = SDL_clamp((r->post_config.region.y + r->post_config.region.height) / h,
                   0.0f, 1.0f);
  }
  const MtPostPush pc = {
      .params = {(float)r->post_config.effect, r->post_config.strength,
                 r->post_config.param0, r->post_config.param1},
      .tint = {r->post_config.tint.r, r->post_config.tint.g,
               r->post_config.tint.b, r->post_config.tint.a},
      .resolution = {w, h, w > 0.0f ? 1.0f / w : 0.0f,
                     h > 0.0f ? 1.0f / h : 0.0f},
      .region = {u0, v0, u1, v1}};
  vkCmdBindPipeline(r->command, VK_PIPELINE_BIND_POINT_GRAPHICS,
                    r->post_pipeline);
  vkCmdBindDescriptorSets(r->command, VK_PIPELINE_BIND_POINT_GRAPHICS,
                          r->post_layout, 0, 1, &r->post_scene.descriptor, 0,
                          NULL);
  vkCmdPushConstants(r->command, r->post_layout, VK_SHADER_STAGE_FRAGMENT_BIT,
                     0, sizeof(pc), &pc);
  vkCmdDraw(r->command, 3, 1, 0, 0);
  ++r->stats.draw_calls;
}

void mt_vk_drop_post_scene(MtRenderer *r) {
  if (!r)
    return;
  mt_vk_release_descriptor(r, &r->post_scene);
  if (r->post_scene.view)
    vkDestroyImageView(r->device, r->post_scene.view, NULL);
  if (r->post_scene.image && r->allocator)
    vmaDestroyImage(r->allocator, r->post_scene.image,
                    r->post_scene.allocation);
  r->post_scene = (MtGpuTexture){0};
  r->post_scene_format = VK_FORMAT_UNDEFINED;
}

void mt_vk_drop_post(MtRenderer *r) {
  if (!r)
    return;
  mt_vk_drop_post_scene(r);
  free(r->post_custom_spirv);
  r->post_custom_spirv = NULL;
  r->post_custom_bytes = 0;
  vkDestroyPipeline(r->device, r->post_pipeline, NULL);
  r->post_pipeline = VK_NULL_HANDLE;
  vkDestroyPipelineLayout(r->device, r->post_layout, NULL);
  r->post_layout = VK_NULL_HANDLE;
}
