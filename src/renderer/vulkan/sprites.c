#include "internal.h"
#include <math.h>
#include <stddef.h>

static const uint32_t vertex[] =
#include "sprite.vert.inc"
    ;
static const uint32_t fragment[] =
#include "sprite.frag.inc"
    ;

typedef struct {
  MtVec2 center, axis_x, axis_y;
  MtColor tint;
  float u0, v0, u1, v1;
} Instance;

static bool finite_point(MtVec2 point) {
  return isfinite(point.x) && isfinite(point.y);
}

static bool valid_color(MtColor c) {
  return c.r >= 0 && c.r <= 1 && c.g >= 0 && c.g <= 1 && c.b >= 0 && c.b <= 1 &&
         c.a >= 0 && c.a <= 1;
}

static bool valid_camera(MtCamera2 camera) {
  return finite_point(camera.position) && isfinite(camera.radians) &&
         isfinite(camera.zoom) && camera.zoom > 0;
}

static bool valid_sprite(const MtSprite *s) {
  return finite_point(s->center) && finite_point(s->size) && s->size.x > 0 &&
         s->size.y > 0 && isfinite(s->radians) && valid_color(s->tint);
}

static MtResult reserve_jobs(MtFrame *frame, size_t count, const char *op) {
  const size_t total = count + frame->count;
  if (total > SIZE_MAX / sizeof(MtSpriteJob))
    return MT_VK_FAIL(MT_ERROR_OUT_OF_MEMORY, op, "Queue too large");
  if (total > frame->capacity) {
    size_t capacity = total;
    if (total <= UINT32_MAX / 2 && total <= SIZE_MAX / sizeof(MtSpriteJob) / 2)
      capacity = total * 2;
    MtSpriteJob *jobs = realloc(frame->jobs, capacity * sizeof(*jobs));
    if (!jobs)
      return MT_VK_FAIL(MT_ERROR_OUT_OF_MEMORY, op, "Cannot grow draw queue");
    frame->jobs = jobs;
    frame->capacity = (uint32_t)capacity;
  }
  return MT_SUCCESS;
}

static bool valid_uv(MtVec2 uv) {
  return finite_point(uv) && uv.x >= 0.0f && uv.x <= 1.0f && uv.y >= 0.0f &&
         uv.y <= 1.0f;
}

static MtFrame *active_frame(MtRenderer *r) {
  return r->active_target ? &r->target_frame : &r->queued;
}

MtResult mt_renderer_sprite_regions(MtRenderer *r, MtCamera2 camera,
                                    const MtSpriteRegion *regions,
                                    size_t count) {
  MtFrame *frame = r ? active_frame(r) : NULL;
  if (!r || (!regions && count) || !valid_camera(camera) ||
      count > UINT32_MAX - frame->count)
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "sprite_regions",
                      "Invalid camera, renderer or array");
  MtResult reserved = reserve_jobs(frame, count, "sprite_regions");
  if (reserved != MT_SUCCESS)
    return reserved;
  const size_t total = count + frame->count;
  for (size_t i = 0; i < count; ++i) {
    const MtSpriteRegion reg = regions[i];
    const MtSprite sprite = {.texture = reg.texture,
                             .center = reg.center,
                             .size = reg.size,
                             .tint = reg.tint,
                             .radians = reg.radians,
                             .screen_space = reg.screen_space};
    MtGpuTexture *texture =
        reg.texture.id ? mt_vk_texture(r, reg.texture) : NULL;
    if ((reg.texture.id && !texture) || !valid_sprite(&sprite) ||
        !valid_uv(reg.uv_min) || !valid_uv(reg.uv_max) ||
        (reg.filter != MT_FILTER_LINEAR && reg.filter != MT_FILTER_NEAREST) ||
        reg.blend < MT_BLEND_ALPHA || reg.blend > MT_BLEND_PREMULTIPLIED)
      return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "sprite_regions",
                        "Invalid texture, bounds, UV, filter or blend mode");
    frame->jobs[frame->count + i] =
        (MtSpriteJob){.sprite = sprite,
                      .camera = camera,
                      .texture = texture,
                      .uv_min = reg.uv_min,
                      .uv_max = reg.uv_max,
                      .nearest = reg.filter == MT_FILTER_NEAREST,
                      .blend = reg.blend};
  }
  for (size_t i = frame->count; i < total; ++i) {
    if (frame->jobs[i].texture)
      ++frame->jobs[i].texture->references;
  }
  frame->count = (uint32_t)total;
  return MT_SUCCESS;
}

MtResult mt_renderer_sprites(MtRenderer *r, MtCamera2 camera,
                             const MtSprite *sprites, size_t count) {
  MtFrame *frame = r ? active_frame(r) : NULL;
  if (!r || (!sprites && count) || !valid_camera(camera) ||
      count > UINT32_MAX - frame->count)
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "sprites",
                      "Invalid camera, renderer or array");
  MtResult reserved = reserve_jobs(frame, count, "sprites");
  if (reserved != MT_SUCCESS)
    return reserved;
  const size_t total = count + frame->count;
  // Bütün kimlikler doğrulanmadan kuyruk sayacı ve başvurular değişmez.
  for (size_t i = 0; i < count; ++i) {
    const MtSprite sprite = sprites[i];
    MtGpuTexture *texture = mt_vk_texture(r, sprite.texture);
    if (!texture || !valid_sprite(&sprite))
      return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "sprites",
                        "Invalid texture, size, position or color");
    frame->jobs[frame->count + i] = (MtSpriteJob){.sprite = sprite,
                                                  .camera = camera,
                                                  .texture = texture,
                                                  .uv_min = {0.0f, 0.0f},
                                                  .uv_max = {1.0f, 1.0f}};
  }
  for (size_t i = frame->count; i < total; ++i)
    ++frame->jobs[i].texture->references;
  frame->count = (uint32_t)total;
  return MT_SUCCESS;
}

static bool line_to_sprite(const MtLine2 *line, MtSprite *out) {
  if (!finite_point(line->start) || !finite_point(line->end) ||
      !isfinite(line->thickness) || line->thickness <= 0 ||
      !valid_color(line->color))
    return false;
  const float dx = line->end.x - line->start.x;
  const float dy = line->end.y - line->start.y;
  const bool horiz_pos = dy == 0.0f && dx > 0.0f;
  const float length = horiz_pos ? dx : hypotf(dx, dy);
  const MtVec2 center = {0.5f * (line->start.x + line->end.x),
                         0.5f * (line->start.y + line->end.y)};
  if (!isfinite(length) || !finite_point(center))
    return false;
  const float width = length > 0 ? length : line->thickness;
  const float radians =
      horiz_pos ? 0.0f
                : (length > 0
                       ? (line->screen_space ? atan2f(-dy, dx) : atan2f(dy, dx))
                       : 0.0f);
  *out = (MtSprite){.center = center,
                    .size = {width, line->thickness},
                    .tint = line->color,
                    .radians = radians,
                    .screen_space = line->screen_space};
  return true;
}

MtResult mt_renderer_lines(MtRenderer *r, MtCamera2 camera,
                           const MtLine2 *lines, size_t count) {
  MtFrame *frame = r ? active_frame(r) : NULL;
  if (!r || (!lines && count) || !valid_camera(camera) ||
      count > UINT32_MAX - frame->count)
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "lines",
                      "Invalid camera, renderer or array");
  MtResult reserved = reserve_jobs(frame, count, "lines");
  if (reserved != MT_SUCCESS)
    return reserved;
  // Bütün çizgiler doğrulanmadan kuyruk sayacı değişmez.
  for (size_t i = 0; i < count; ++i) {
    MtSprite sprite = {0};
    if (!line_to_sprite(&lines[i], &sprite))
      return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "lines",
                        "Invalid endpoints, thickness or color");
    frame->jobs[frame->count + i] = (MtSpriteJob){.sprite = sprite,
                                                  .camera = camera,
                                                  .texture = NULL,
                                                  .uv_min = {0.0f, 0.0f},
                                                  .uv_max = {1.0f, 1.0f}};
  }
  frame->count += (uint32_t)count;
  return MT_SUCCESS;
}

MtResult mt_renderer_polyline(MtRenderer *r, MtCamera2 camera,
                              MtPolyline2 polyline) {
  if (!r || !polyline.points || polyline.count < 2 || !valid_camera(camera) ||
      !isfinite(polyline.thickness) || polyline.thickness <= 0 ||
      !valid_color(polyline.color))
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "polyline",
                      "Invalid renderer, camera, points or style");
  const size_t segments = polyline.closed && polyline.count >= 3
                              ? polyline.count
                              : polyline.count - 1;
  MtFrame *frame = active_frame(r);
  if (segments > UINT32_MAX - frame->count)
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "polyline", "Queue overflow");
  MtResult reserved = reserve_jobs(frame, segments, "polyline");
  if (reserved != MT_SUCCESS)
    return reserved;
  for (size_t i = 0; i < segments; ++i) {
    const MtLine2 line = {.start = polyline.points[i],
                          .end = polyline.points[(i + 1) % polyline.count],
                          .color = polyline.color,
                          .thickness = polyline.thickness,
                          .screen_space = polyline.screen_space};
    MtSprite sprite = {0};
    if (!line_to_sprite(&line, &sprite))
      return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "polyline",
                        "Invalid point coordinates");
    frame->jobs[frame->count + i] = (MtSpriteJob){.sprite = sprite,
                                                  .camera = camera,
                                                  .texture = NULL,
                                                  .uv_min = {0.0f, 0.0f},
                                                  .uv_max = {1.0f, 1.0f}};
  }
  frame->count += (uint32_t)segments;
  return MT_SUCCESS;
}

MtResult mt_renderer_curve(MtRenderer *r, MtCamera2 camera, MtCurve2 curve) {
  enum { MAX_SEGMENTS = 4096 };
  if (!r || !valid_camera(camera) || !finite_point(curve.start) ||
      !finite_point(curve.control) || !finite_point(curve.end) ||
      !isfinite(curve.thickness) || curve.thickness <= 0 ||
      !valid_color(curve.color) || !curve.segments ||
      curve.segments > MAX_SEGMENTS ||
      curve.segments > UINT32_MAX - active_frame(r)->count)
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "curve",
                      "Invalid renderer, camera, curve or segment count");
  MtFrame *frame = active_frame(r);
  MtResult reserved = reserve_jobs(frame, curve.segments, "curve");
  if (reserved != MT_SUCCESS)
    return reserved;
  MtVec2 prev = curve.start;
  const float inv = 1.0f / (float)curve.segments;
  for (unsigned i = 1; i <= curve.segments; ++i) {
    const float t = (i == curve.segments) ? 1.0f : (float)i * inv;
    const float u = 1.0f - t;
    const MtVec2 next = {
        u * u * curve.start.x + 2.0f * u * t * curve.control.x +
            t * t * curve.end.x,
        u * u * curve.start.y + 2.0f * u * t * curve.control.y +
            t * t * curve.end.y,
    };
    const MtLine2 line = {.start = prev,
                          .end = next,
                          .color = curve.color,
                          .thickness = curve.thickness,
                          .screen_space = curve.screen_space};
    MtSprite sprite = {0};
    if (!line_to_sprite(&line, &sprite))
      return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "curve",
                        "Non-finite curve segment");
    frame->jobs[frame->count + i - 1] = (MtSpriteJob){.sprite = sprite,
                                                      .camera = camera,
                                                      .texture = NULL,
                                                      .uv_min = {0.0f, 0.0f},
                                                      .uv_max = {1.0f, 1.0f}};
    prev = next;
  }
  frame->count += curve.segments;
  return MT_SUCCESS;
}

void mt_renderer_batching(MtRenderer *r, bool enabled) {
  if (r)
    r->unbatched = !enabled;
}

MtResult mt_renderer_draw_budget(MtRenderer *r, unsigned max_draw_calls) {
  if (!r)
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "draw_budget",
                      "Invalid renderer");
  r->draw_budget = max_draw_calls;
  return MT_SUCCESS;
}

unsigned mt_renderer_draw_budget_limit(const MtRenderer *r) {
  return r ? r->draw_budget : 0u;
}

uint64_t mt_renderer_draw_budget_exceeded(const MtRenderer *r) {
  return r ? r->draw_budget_exceeded : 0u;
}

void mt_renderer_draw_budget_reset(MtRenderer *r) {
  if (r)
    r->draw_budget_exceeded = 0u;
}

static Instance project(const MtSpriteJob *job, VkExtent2D extent) {
  const MtSprite s = job->sprite;
  MtVec2 p = s.center;
  float angle = s.radians;
  float zoom = 1;
  if (s.screen_space) {
    p.x -= (float)extent.width * 0.5f;
    p.y = (float)extent.height * 0.5f - p.y;
  } else {
    const MtCamera2 camera = job->camera;
    MtTransform2 inverse = mt_transform2_identity();
    inverse.radians = -camera.radians;
    p = mt_transform2_point(inverse, mt_vec2_sub(p, camera.position));
    zoom = camera.zoom;
    angle -= camera.radians;
  }
  const float x = 2 * zoom / (float)extent.width;
  const float y = -2 * zoom / (float)extent.height;
  const float c = angle == 0.0f ? 1.0f : cosf(angle);
  const float v = angle == 0.0f ? 0.0f : sinf(angle);
  return (Instance){.center = {p.x * x, p.y * y},
                    .axis_x = {c * s.size.x * x, v * s.size.x * y},
                    .axis_y = {-v * s.size.y * x, c * s.size.y * y},
                    .tint = s.tint,
                    .u0 = job->uv_min.x,
                    .v0 = job->uv_min.y,
                    .u1 = job->uv_max.x,
                    .v1 = job->uv_max.y};
}

static MtResult ensure_sampler(MtRenderer *r, const MtGpuTexture *tex,
                               bool nearest, VkSampler *out_sampler) {
  const MtTextureSamplerSpec spec =
      mt_mipmap_sampler_spec((MtTextureSamplerQuery){
          .mip_levels = tex ? tex->mip_levels : 1U,
          .view_level_count = tex ? tex->view_level_count : 1U,
          .nearest = nearest,
      });
  VkSampler *slot = nullptr;
  if (!spec.linear_filter) {
    slot = &r->nearest_sampler;
  } else {
    const uint32_t idx = spec.max_lod_level < MT_MIP_MAX_LEVELS
                             ? spec.max_lod_level
                             : (MT_MIP_MAX_LEVELS - 1U);
    slot = &r->linear_samplers[idx];
  }
  if (!*slot) {
    const VkFilter filter =
        spec.linear_filter ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
    const VkSamplerMipmapMode mipmap_mode =
        spec.trilinear ? VK_SAMPLER_MIPMAP_MODE_LINEAR
                       : VK_SAMPLER_MIPMAP_MODE_NEAREST;
    const VkSamplerCreateInfo ci = {
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .magFilter = filter,
        .minFilter = filter,
        .mipmapMode = mipmap_mode,
        .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .mipLodBias = 0.0f,
        .anisotropyEnable = VK_FALSE,
        .maxAnisotropy = 1.0f,
        .compareEnable = VK_FALSE,
        .compareOp = VK_COMPARE_OP_ALWAYS,
        .minLod = spec.min_lod,
        .maxLod = spec.max_lod,
        .borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK,
        .unnormalizedCoordinates = VK_FALSE,
    };
    MT_VK_TRY(vkCreateSampler(r->device, &ci, nullptr, slot));
  }
  *out_sampler = *slot;
  return MT_SUCCESS;
}

MtResult mt_vk_ensure_sprite_layout(MtRenderer *r) {
  if (r->sprite_layout)
    return MT_SUCCESS;
  if (!r->descriptor_layout) {
    const VkDescriptorSetLayoutBinding binding = {
        .binding = 0,
        .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT};
    const VkDescriptorSetLayoutCreateInfo descriptors = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = 1,
        .pBindings = &binding};
    MT_VK_TRY(vkCreateDescriptorSetLayout(r->device, &descriptors, NULL,
                                          &r->descriptor_layout));
  }
  const VkPushConstantRange push_range = {
      .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT, .offset = 0, .size = 128};
  const VkPipelineLayoutCreateInfo layout = {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
      .setLayoutCount = 1,
      .pSetLayouts = &r->descriptor_layout,
      .pushConstantRangeCount = 1,
      .pPushConstantRanges = &push_range};
  MT_VK_TRY(
      vkCreatePipelineLayout(r->device, &layout, NULL, &r->sprite_layout));
  return MT_SUCCESS;
}

static MtResult build_sprite_pipelines(MtRenderer *r, VkFormat color_fmt,
                                       bool no_depth, VkPipeline dst[4]) {
  const VkVertexInputBindingDescription binding = {
      .stride = sizeof(Instance), .inputRate = VK_VERTEX_INPUT_RATE_INSTANCE};
  const VkVertexInputAttributeDescription attributes[] = {
      {0, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(Instance, center)},
      {1, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(Instance, axis_x)},
      {2, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(Instance, axis_y)},
      {3, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(Instance, tint)},
      {4, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(Instance, u0)}};
  const VkPipelineVertexInputStateCreateInfo input = {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
      .vertexBindingDescriptionCount = 1,
      .pVertexBindingDescriptions = &binding,
      .vertexAttributeDescriptionCount = 5,
      .pVertexAttributeDescriptions = attributes};
  VkPipeline built[4] = {VK_NULL_HANDLE};
  for (int m = 0; m < 4; ++m) {
    const MtPipelineSpec spec = {.layout = r->sprite_layout,
                                 .input = &input,
                                 .vertex = {vertex, sizeof(vertex)},
                                 .fragment = {fragment, sizeof(fragment)},
                                 .blend = true,
                                 .blend_mode = (MtBlendMode)m,
                                 .color_format = color_fmt,
                                 .no_depth = no_depth};
    MtResult result = mt_vk_pipeline(r, &spec, &built[m]);
    if (result != MT_SUCCESS) {
      for (int k = 0; k < m; ++k)
        vkDestroyPipeline(r->device, built[k], NULL);
      return result;
    }
  }
  for (int m = 0; m < 4; ++m) {
    vkDestroyPipeline(r->device, dst[m], NULL);
    dst[m] = built[m];
  }
  return MT_SUCCESS;
}

static MtResult setup(MtRenderer *r, bool offscreen) {
  MtResult layout = mt_vk_ensure_sprite_layout(r);
  if (layout != MT_SUCCESS)
    return layout;
  if (offscreen) {
    if (r->rt_sprite_pipelines[0])
      return MT_SUCCESS;
    return build_sprite_pipelines(r, VK_FORMAT_R8G8B8A8_SRGB, true,
                                  r->rt_sprite_pipelines);
  }
  if (r->sprite_format == r->format && r->sprite_pipelines[0])
    return MT_SUCCESS;
  MtResult built =
      build_sprite_pipelines(r, r->format, false, r->sprite_pipelines);
  if (built == MT_SUCCESS)
    r->sprite_format = r->format;
  return built;
}

static MtResult ensure_white_texture(MtRenderer *r) {
  if (r->white_texture.view)
    return MT_SUCCESS;
  uint8_t pixel[] = {255, 255, 255, 255};
  MtGpuTexture white = {0};
  MtResult result = mt_vk_upload_image(r, (MtImage){1, 1, pixel}, &white);
  if (result != MT_SUCCESS) {
    if (white.view)
      vkDestroyImageView(r->device, white.view, NULL);
    if (white.image)
      mt_vk_destroy_image(r, white.image, &white.allocation);
    return result;
  }
  r->white_texture = white;
  return MT_SUCCESS;
}

MtResult mt_vk_ensure_descriptor(MtRenderer *r, MtGpuTexture *tex,
                                 bool nearest) {
  MtResult layout = mt_vk_ensure_sprite_layout(r);
  if (layout != MT_SUCCESS)
    return layout;
  VkDescriptorSet *slot = nearest ? &tex->descriptor_nearest : &tex->descriptor;
  MtDescriptorChunk **chunk_slot =
      nearest ? &tex->descriptor_nearest_chunk : &tex->descriptor_chunk;
  if (*slot)
    return MT_SUCCESS;
  VkSampler sampler = VK_NULL_HANDLE;
  MtResult samp_res = ensure_sampler(r, tex, nearest, &sampler);
  if (samp_res != MT_SUCCESS)
    return samp_res;
  enum { CHUNK_CAPACITY = 256 };
  MtDescriptorChunk *chunk = r->descriptor_chunks;
  while (chunk && chunk->used >= chunk->capacity)
    chunk = chunk->next;
  if (!chunk) {
    chunk = calloc(1, sizeof(*chunk));
    if (!chunk)
      return MT_VK_FAIL(MT_ERROR_OUT_OF_MEMORY, "descriptors",
                        "Descriptor chunk allocation failed");
    const VkDescriptorPoolSize size = {
        VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, CHUNK_CAPACITY};
    const VkDescriptorPoolCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT,
        .maxSets = CHUNK_CAPACITY,
        .poolSizeCount = 1,
        .pPoolSizes = &size};
    const VkResult created =
        vkCreateDescriptorPool(r->device, &info, NULL, &chunk->pool);
    if (created != VK_SUCCESS) {
      free(chunk);
      return mt_vk_error("vkCreateDescriptorPool", created);
    }
    chunk->capacity = CHUNK_CAPACITY;
    chunk->next = r->descriptor_chunks;
    r->descriptor_chunks = chunk;
  }
  const VkDescriptorSetAllocateInfo alloc = {
      .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
      .descriptorPool = chunk->pool,
      .descriptorSetCount = 1,
      .pSetLayouts = &r->descriptor_layout};
  VkDescriptorSet set = VK_NULL_HANDLE;
  MT_VK_TRY(vkAllocateDescriptorSets(r->device, &alloc, &set));
  const VkDescriptorImageInfo image = {
      .sampler = sampler,
      .imageView = tex->view,
      .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
  const VkWriteDescriptorSet write = {
      .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
      .dstSet = set,
      .descriptorCount = 1,
      .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
      .pImageInfo = &image};
  vkUpdateDescriptorSets(r->device, 1, &write, 0, NULL);
  *slot = set;
  *chunk_slot = chunk;
  if (nearest)
    tex->bound_nearest_sampler = sampler;
  else
    tex->bound_linear_sampler = sampler;
  ++chunk->used;
  return MT_SUCCESS;
}

void mt_vk_release_descriptor(MtRenderer *r, MtGpuTexture *item) {
  if (!r || !item)
    return;
  if (item->descriptor && item->descriptor_chunk) {
    if (r->device && item->descriptor_chunk->pool) {
      vkFreeDescriptorSets(r->device, item->descriptor_chunk->pool, 1,
                           &item->descriptor);
    }
    if (item->descriptor_chunk->used > 0)
      --item->descriptor_chunk->used;
    item->descriptor = VK_NULL_HANDLE;
    item->descriptor_chunk = NULL;
    item->bound_linear_sampler = VK_NULL_HANDLE;
  }
  if (item->descriptor_nearest && item->descriptor_nearest_chunk) {
    if (r->device && item->descriptor_nearest_chunk->pool) {
      vkFreeDescriptorSets(r->device, item->descriptor_nearest_chunk->pool, 1,
                           &item->descriptor_nearest);
    }
    if (item->descriptor_nearest_chunk->used > 0)
      --item->descriptor_nearest_chunk->used;
    item->descriptor_nearest = VK_NULL_HANDLE;
    item->descriptor_nearest_chunk = NULL;
    item->bound_nearest_sampler = VK_NULL_HANDLE;
  }
}

static MtResult bind_frame_textures(MtRenderer *r, MtFrame *frame) {
  for (uint32_t i = 0; i < frame->count; ++i) {
    MtSpriteJob *job = &frame->jobs[i];
    MtGpuTexture *tex = job->texture;
    if (!tex) {
      if (!r->white_texture.view) {
        MtResult white = ensure_white_texture(r);
        if (white != MT_SUCCESS)
          return white;
      }
      tex = &r->white_texture;
    }
    const bool nearest = job->nearest;
    VkDescriptorSet *slot =
        nearest ? &tex->descriptor_nearest : &tex->descriptor;
    if (!*slot) {
      MtResult bound = mt_vk_ensure_descriptor(r, tex, nearest);
      if (bound != MT_SUCCESS)
        return bound;
    }
    job->descriptor = *slot;
  }
  return MT_SUCCESS;
}

MtResult mt_vk_prepare_frame_sprites(MtRenderer *r, MtFrame *frame,
                                     VkExtent2D extent, bool offscreen) {
  if (!frame->count)
    return MT_SUCCESS;
  MtResult result = setup(r, offscreen);
  if (result != MT_SUCCESS)
    return result;
  result = bind_frame_textures(r, frame);
  if (result != MT_SUCCESS)
    return result;
  const size_t size = sizeof(Instance) * frame->count;
  if (size > r->instances.size) {
    /* Start with at least 64 instances to avoid early reallocation churn and
     * ensure the vertex buffer always exceeds the 6-vertex quad draw stride
     * even under older Vulkan validation layer sync trackers. */
    const size_t min_alloc = sizeof(Instance) * 64U;
    size_t alloc_size = size < min_alloc ? min_alloc : size;
    if (r->instances.size > 0 && r->instances.size <= SIZE_MAX / 2 &&
        r->instances.size * 2 > alloc_size)
      alloc_size = (size_t)r->instances.size * 2;
    mt_vk_free_buffer(r, &r->instances);
    result = mt_vk_buffer(r, alloc_size, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                          &r->instances);
    if (result != MT_SUCCESS)
      return result;
  }
  Instance *instances = (Instance *)r->instances.mapped;
  bool temp_map = false;
  if (!instances) {
    void *mapped = NULL;
    MT_VK_TRY(vkMapMemory(r->device, r->instances.allocation.memory, 0,
                          VK_WHOLE_SIZE, 0, &mapped));
    instances = (Instance *)mapped;
    temp_map = true;
  }
  for (uint32_t i = 0; i < frame->count; ++i)
    instances[i] = project(&frame->jobs[i], extent);
  MtResult flush_res = mt_vk_alloc_flush(r, &r->instances.allocation);
  if (temp_map)
    vkUnmapMemory(r->device, r->instances.allocation.memory);
  if (flush_res != MT_SUCCESS)
    return flush_res;
  return MT_SUCCESS;
}

MtResult mt_vk_prepare_sprites(MtRenderer *r) {
  return mt_vk_prepare_frame_sprites(r, &r->queued, r->extent, false);
}

typedef struct {
  float ambient_params[4];
  float light_pos[3][4];
  float light_col[3][4];
  float material_params[4];
} SpriteLightingPC;

static_assert(sizeof(SpriteLightingPC) == 128,
              "SpriteLightingPC must be 128 bytes");

MtResult mt_renderer_set_lighting2d(MtRenderer *r,
                                    const MtLighting2D *lighting) {
  if (!r)
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "set_lighting2d",
                      "Missing renderer");
  if (!lighting) {
    r->lighting2d = (MtLighting2D){0};
    return MT_SUCCESS;
  }
  if (lighting->light_count > 3U || !valid_color(lighting->ambient) ||
      !isfinite(lighting->sdf_edge) || lighting->sdf_edge < 0.0f ||
      !isfinite(lighting->emissive_boost) || lighting->emissive_boost < 0.0f) {
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "set_lighting2d",
                      "Invalid lighting parameters");
  }
  for (uint32_t i = 0; i < lighting->light_count; ++i) {
    const MtPointLight2D *l = &lighting->lights[i];
    if (!finite_point(l->position) || !isfinite(l->radius) ||
        l->radius <= 0.0f || !isfinite(l->intensity) || l->intensity < 0.0f ||
        !valid_color(l->color) || !isfinite(l->falloff) || l->falloff < 0.0f) {
      return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "set_lighting2d",
                        "Invalid point light parameters");
    }
  }
  r->lighting2d = *lighting;
  return MT_SUCCESS;
}

void mt_vk_record_frame_sprites(MtRenderer *r, const MtFrame *frame,
                                bool offscreen) {
  if (!frame->count)
    return;
  const VkPipeline *pipelines =
      offscreen ? r->rt_sprite_pipelines : r->sprite_pipelines;
  const VkDeviceSize offset = 0;
  VkPipeline active_pipeline = VK_NULL_HANDLE;
  SpriteLightingPC pc = {0};
  const VkExtent2D extent = offscreen ? r->active_target->size : r->extent;
  const float aspect =
      (extent.height > 0U) ? (float)extent.width / (float)extent.height : 1.0f;
  pc.ambient_params[0] = r->lighting2d.ambient.r;
  pc.ambient_params[1] = r->lighting2d.ambient.g;
  pc.ambient_params[2] = r->lighting2d.ambient.b;
  pc.ambient_params[3] =
      r->lighting2d.enabled ? (float)r->lighting2d.light_count : -1.0f;
  for (uint32_t i = 0; r->lighting2d.enabled && i < r->lighting2d.light_count;
       ++i) {
    const MtPointLight2D *l = &r->lighting2d.lights[i];
    pc.light_pos[i][0] = l->position.x;
    pc.light_pos[i][1] = l->position.y;
    pc.light_pos[i][2] = l->radius;
    pc.light_pos[i][3] = l->intensity;
    pc.light_col[i][0] = l->color.r;
    pc.light_col[i][1] = l->color.g;
    pc.light_col[i][2] = l->color.b;
    pc.light_col[i][3] = l->falloff > 0.0f ? l->falloff : 1.5f;
  }
  pc.material_params[0] = r->lighting2d.sdf_mode ? 1.0f : 0.0f;
  pc.material_params[1] =
      r->lighting2d.sdf_edge > 0.0f ? r->lighting2d.sdf_edge : 0.08f;
  pc.material_params[2] = r->lighting2d.emissive_boost;
  pc.material_params[3] = aspect;

  vkCmdBindVertexBuffers(r->command, 0, 1, &r->instances.buffer, &offset);
  vkCmdPushConstants(r->command, r->sprite_layout, VK_SHADER_STAGE_FRAGMENT_BIT,
                     0, sizeof(pc), &pc);
  for (uint32_t first = 0; first < frame->count;) {
    const MtBlendMode mode = frame->jobs[first].blend;
    VkPipeline want = pipelines[mode];
    if (want != active_pipeline) {
      vkCmdBindPipeline(r->command, VK_PIPELINE_BIND_POINT_GRAPHICS, want);
      active_pipeline = want;
    }
    uint32_t end = first + 1;
    const VkDescriptorSet set = frame->jobs[first].descriptor;
    while (!r->unbatched && end < frame->count &&
           frame->jobs[end].descriptor == set && frame->jobs[end].blend == mode)
      ++end;
    vkCmdBindDescriptorSets(r->command, VK_PIPELINE_BIND_POINT_GRAPHICS,
                            r->sprite_layout, 0, 1, &set, 0, NULL);
    vkCmdDraw(r->command, 6, end - first, 0, first);
    ++r->stats.draw_calls;
    first = end;
  }
}

void mt_vk_record_sprites(MtRenderer *r) {
  mt_vk_record_frame_sprites(r, &r->queued, false);
}

MtResult mt_renderer_begin_target(MtRenderer *r, MtRenderTarget target,
                                  MtColor clear) {
  if (!r || r->failed || r->active_target || !valid_color(clear))
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "begin_target",
                      "Invalid renderer, state or clear color");
  MtGpuTexture *item = mt_vk_texture(r, (MtTexture){target.id});
  if (!item || !item->is_render_target)
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "begin_target",
                      "Invalid render target");
  r->active_target = item;
  r->active_target_clear = clear;
  return MT_SUCCESS;
}

MtResult mt_renderer_end_target(MtRenderer *r) {
  if (!r || !r->active_target)
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "end_target",
                      "No active render target");
  MtGpuTexture *item = r->active_target;
  MtFrame *frame = &r->target_frame;
  for (uint32_t i = 0; i < frame->count; ++i) {
    if (frame->jobs[i].texture == item) {
      mt_vk_frame_release(r, frame);
      r->active_target = NULL;
      return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "end_target",
                        "Render target cannot sample itself");
    }
  }
  MtResult result = mt_renderer_wait(r);
  if (result == MT_SUCCESS)
    result = mt_vk_prepare_frame_sprites(r, frame, item->size, true);
  if (result == MT_SUCCESS) {
    const VkImageSubresourceRange color_range = {.aspectMask =
                                                     VK_IMAGE_ASPECT_COLOR_BIT,
                                                 .levelCount = 1,
                                                 .layerCount = 1};
    const VkCommandBufferBeginInfo begin = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    if (vkResetCommandBuffer(r->command, 0) != VK_SUCCESS) {
      result = MT_VK_FAIL(MT_ERROR_INTERNAL, "end_target",
                          "vkResetCommandBuffer failed");
    } else if (vkBeginCommandBuffer(r->command, &begin) != VK_SUCCESS) {
      result = MT_VK_FAIL(MT_ERROR_INTERNAL, "end_target",
                          "vkBeginCommandBuffer failed");
    } else {
      result = MT_SUCCESS;
      const VkImageMemoryBarrier2 to_color = {
          .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
          .srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
          .srcAccessMask = 0,
          .dstStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
          .dstAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT |
                           VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
          .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
          .newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
          .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
          .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
          .image = item->image,
          .subresourceRange = color_range};
      const VkDependencyInfo dep_color = {.sType =
                                              VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
                                          .imageMemoryBarrierCount = 1,
                                          .pImageMemoryBarriers = &to_color};
      vkCmdPipelineBarrier2(r->command, &dep_color);
      const MtColor c = r->active_target_clear;
      const VkRenderingAttachmentInfo att = {
          .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
          .imageView = item->view,
          .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
          .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
          .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
          .clearValue.color.float32 = {c.r, c.g, c.b, c.a}};
      const VkRenderingInfo rinfo = {.sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
                                     .renderArea.extent = item->size,
                                     .layerCount = 1,
                                     .colorAttachmentCount = 1,
                                     .pColorAttachments = &att};
      vkCmdBeginRendering(r->command, &rinfo);
      const VkViewport vp = {.width = (float)item->size.width,
                             .height = (float)item->size.height,
                             .maxDepth = 1.0f};
      vkCmdSetViewport(r->command, 0, 1, &vp);
      vkCmdSetScissor(r->command, 0, 1, &rinfo.renderArea);
      mt_vk_record_frame_sprites(r, frame, true);
      vkCmdEndRendering(r->command);
      const VkImageMemoryBarrier2 to_sample = {
          .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
          .srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
          .srcAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
          .dstStageMask = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
          .dstAccessMask = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
          .oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
          .newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
          .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
          .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
          .image = item->image,
          .subresourceRange = color_range};
      const VkDependencyInfo dep_sample = {
          .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
          .imageMemoryBarrierCount = 1,
          .pImageMemoryBarriers = &to_sample};
      vkCmdPipelineBarrier2(r->command, &dep_sample);
      VkResult st = vkEndCommandBuffer(r->command);
      if (st != VK_SUCCESS)
        result = mt_vk_error("vkEndCommandBuffer", st);
      if (result == MT_SUCCESS) {
        const VkSubmitInfo submit = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
                                     .commandBufferCount = 1,
                                     .pCommandBuffers = &r->command};
        st = vkResetFences(r->device, 1, &r->fence);
        if (st != VK_SUCCESS)
          result = mt_vk_error("vkResetFences", st);
        if (result == MT_SUCCESS) {
          st = vkQueueSubmit(r->queue, 1, &submit, r->fence);
          if (st != VK_SUCCESS)
            result = mt_vk_error("vkQueueSubmit", st);
          else {
            st = vkWaitForFences(r->device, 1, &r->fence, VK_TRUE, UINT64_MAX);
            if (st != VK_SUCCESS)
              result = mt_vk_error("vkWaitForFences", st);
          }
        }
      }
      item->current_layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    }
  }
  mt_vk_frame_release(r, frame);
  r->active_target = NULL;
  if (result != MT_SUCCESS)
    r->failed = true;
  return result;
}

void mt_vk_drop_sprites(MtRenderer *r) {
  mt_vk_release_descriptor(r, &r->white_texture);
  for (int m = 0; m < 4; ++m) {
    vkDestroyPipeline(r->device, r->sprite_pipelines[m], NULL);
    vkDestroyPipeline(r->device, r->rt_sprite_pipelines[m], NULL);
    r->sprite_pipelines[m] = VK_NULL_HANDLE;
    r->rt_sprite_pipelines[m] = VK_NULL_HANDLE;
  }
  vkDestroyPipelineLayout(r->device, r->sprite_layout, NULL);
  while (r->descriptor_chunks) {
    MtDescriptorChunk *chunk = r->descriptor_chunks;
    r->descriptor_chunks = chunk->next;
    vkDestroyDescriptorPool(r->device, chunk->pool, NULL);
    free(chunk);
  }
  vkDestroyDescriptorSetLayout(r->device, r->descriptor_layout, NULL);
  r->descriptor_layout = VK_NULL_HANDLE;
  vkDestroySampler(r->device, r->nearest_sampler, NULL);
  r->nearest_sampler = VK_NULL_HANDLE;
  for (uint32_t i = 0U; i < MT_MIP_MAX_LEVELS; ++i) {
    if (r->linear_samplers[i]) {
      vkDestroySampler(r->device, r->linear_samplers[i], NULL);
      r->linear_samplers[i] = VK_NULL_HANDLE;
    }
  }
  mt_vk_free_buffer(r, &r->instances);
  if (r->white_texture.view)
    vkDestroyImageView(r->device, r->white_texture.view, NULL);
  if (r->white_texture.image)
    mt_vk_destroy_image(r, r->white_texture.image,
                        &r->white_texture.allocation);
  r->white_texture = (MtGpuTexture){0};
}
