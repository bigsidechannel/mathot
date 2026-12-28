#include "internal.h"
#include <string.h>

// glslc -mfmt=c çıktısı derleme sırasında hizalı SPIR-V dizisine dönüşür.
static const uint32_t fullscreen[] =
#include "fullscreen.vert.inc"
    ;
static const uint32_t effect[] =
#include "effect.frag.inc"
    ;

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
  const VkPipelineColorBlendAttachmentState blend = {
      .blendEnable = spec->blend || spec->additive,
      .srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA,
      .dstColorBlendFactor = spec->additive
                                 ? VK_BLEND_FACTOR_ONE
                                 : VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
      .srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE,
      .dstAlphaBlendFactor = spec->additive
                                 ? VK_BLEND_FACTOR_ONE
                                 : VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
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
  const VkPipelineRenderingCreateInfo rendering = {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
      .colorAttachmentCount = 1,
      .pColorAttachmentFormats = &r->format,
      .depthAttachmentFormat = r->depth_format};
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
