#include "internal.h"

// Çiziciler ana iş parçacığında çalışır. Bırakılan kimliği tekrar verme.
static uint64_t next_texture = 1;

MtResult mt_vk_buffer(MtRenderer *r, VkDeviceSize size,
                      VkBufferUsageFlags usage, MtGpuBuffer *out) {
  const VkBufferCreateInfo create = {.sType =
                                         VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
                                     .size = size,
                                     .usage = usage};
  const bool host_cached = (usage == VK_BUFFER_USAGE_TRANSFER_DST_BIT);
  MtGpuBuffer buffer = {.size = size};
  MtResult res = mt_vk_alloc_buffer(r, &create, true, host_cached, true,
                                    &buffer.buffer, &buffer.allocation);
  if (res != MT_SUCCESS)
    return res;
  buffer.mapped = buffer.allocation.mapped;
  *out = buffer;
  return MT_SUCCESS;
}

void mt_vk_free_buffer(MtRenderer *r, MtGpuBuffer *buffer) {
  if (buffer->buffer)
    mt_vk_destroy_buffer(r, buffer->buffer, &buffer->allocation);
  *buffer = (MtGpuBuffer){0};
}

static uint32_t tex_hash_slot(uint64_t id, uint32_t mask) {
  return (uint32_t)((id * UINT64_C(11400714819323198485)) >> 32) & mask;
}

static bool tex_table_grow(MtRenderer *r, uint32_t next_cap) {
  MtGpuTexture **table = calloc(next_cap, sizeof(*table));
  if (!table)
    return false;
  const uint32_t mask = next_cap - 1U;
  for (uint32_t i = 0; i < r->tex_cap; ++i) {
    MtGpuTexture *t = r->tex_table[i];
    if (!t)
      continue;
    uint32_t slot = tex_hash_slot(t->handle.id, mask);
    while (table[slot])
      slot = (slot + 1U) & mask;
    table[slot] = t;
  }
  free(r->tex_table);
  r->tex_table = table;
  r->tex_cap = next_cap;
  return true;
}

static bool tex_table_insert(MtRenderer *r, MtGpuTexture *item) {
  if (!r->tex_cap) {
    if (!tex_table_grow(r, 64U))
      return false;
  } else if ((r->tex_live + 1U) * 2U > r->tex_cap) {
    if (r->tex_cap > UINT32_MAX / 2U || !tex_table_grow(r, r->tex_cap * 2U))
      return false;
  }
  const uint32_t mask = r->tex_cap - 1U;
  uint32_t slot = tex_hash_slot(item->handle.id, mask);
  while (r->tex_table[slot])
    slot = (slot + 1U) & mask;
  r->tex_table[slot] = item;
  ++r->tex_live;
  return true;
}

static void tex_table_remove(MtRenderer *r, uint64_t id) {
  if (!r->tex_table || !r->tex_cap || !id)
    return;
  const uint32_t mask = r->tex_cap - 1U;
  uint32_t slot = tex_hash_slot(id, mask);
  while (r->tex_table[slot]) {
    if (r->tex_table[slot]->handle.id == id) {
      /* Geri kaydırmalı silme: mezar taşı birikimi olmadan O(1) arama korunur.
       */
      uint32_t hole = slot;
      uint32_t cur = (hole + 1U) & mask;
      while (r->tex_table[cur]) {
        const uint32_t ideal =
            tex_hash_slot(r->tex_table[cur]->handle.id, mask);
        const uint32_t dist_cur = (cur - ideal) & mask;
        const uint32_t dist_hole = (cur - hole) & mask;
        if (dist_cur >= dist_hole) {
          r->tex_table[hole] = r->tex_table[cur];
          hole = cur;
        }
        cur = (cur + 1U) & mask;
      }
      r->tex_table[hole] = NULL;
      --r->tex_live;
      return;
    }
    slot = (slot + 1U) & mask;
  }
}

static void destroy_texture(MtRenderer *r, MtGpuTexture *item) {
  mt_vk_release_descriptor(r, item);
  vkDestroyImageView(r->device, item->view, NULL);
  if (item->image)
    mt_vk_destroy_image(r, item->image, &item->allocation);
  free(item);
}

MtGpuTexture *mt_vk_texture(MtRenderer *r, MtTexture texture) {
  if (!r || !texture.id || !r->tex_table || !r->tex_cap)
    return NULL;
  const uint32_t mask = r->tex_cap - 1U;
  uint32_t slot = tex_hash_slot(texture.id, mask);
  while (r->tex_table[slot]) {
    if (r->tex_table[slot]->handle.id == texture.id)
      return r->tex_table[slot];
    slot = (slot + 1U) & mask;
  }
  return NULL;
}

void mt_vk_unref(MtRenderer *r, MtGpuTexture *item) {
  if (!item || --item->references)
    return;
  MtGpuTexture **link = &r->textures;
  while (*link != item)
    link = &(*link)->next;
  *link = item->next;
  destroy_texture(r, item);
  r->stats.textures_destroyed++;
}

void mt_vk_frame_release(MtRenderer *r, MtFrame *frame) {
  mt_vk_unref(r, frame->background);
  for (uint32_t i = 0; i < frame->count; ++i)
    mt_vk_unref(r, frame->jobs[i].texture);
  frame->background = NULL;
  frame->count = 0;
}

void mt_renderer_cancel(MtRenderer *r) {
  if (r) {
    mt_vk_frame_release(r, &r->queued);
    mt_vk_frame_release(r, &r->target_frame);
    r->active_target = NULL;
  }
}

MtResult mt_renderer_wait(MtRenderer *r) {
  if (!r || r->failed)
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "wait", "Invalid renderer");
  MT_VK_TRY(vkWaitForFences(r->device, 1, &r->fence, VK_TRUE, UINT64_MAX));
  mt_vk_frame_release(r, &r->submitted);
  return MT_SUCCESS;
}

void mt_vk_free_textures(MtRenderer *r) {
  mt_renderer_cancel(r);
  mt_vk_frame_release(r, &r->submitted);
  free(r->submitted.jobs);
  free(r->queued.jobs);
  free(r->target_frame.jobs);
  r->submitted.jobs = NULL;
  r->queued.jobs = NULL;
  r->target_frame.jobs = NULL;
  r->submitted.capacity = 0;
  r->queued.capacity = 0;
  r->target_frame.capacity = 0;
  free(r->tex_table);
  r->tex_table = NULL;
  r->tex_cap = 0;
  r->tex_live = 0;
  while (r->textures) {
    MtGpuTexture *t = r->textures;
    r->textures = t->next;
    destroy_texture(r, t);
  }
}

static const VkImageSubresourceRange color_range = {
    .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .levelCount = 1, .layerCount = 1};

typedef struct {
  bool supports_linear_blit;
  bool supports_transfer_src;
  VkImageUsageFlags usage;
} MtVkFormatSupport;

typedef struct {
  VkImage image;
  uint32_t base_mip;
  uint32_t level_count;
  VkImageLayout old_layout;
  VkImageLayout new_layout;
  VkPipelineStageFlags2 src_stage;
  VkAccessFlags2 src_access;
  VkPipelineStageFlags2 dst_stage;
  VkAccessFlags2 dst_access;
} MtVkMipBarrier;

static VkFormat vk_format_for_color_space(MtTextureColorSpace color_space) {
  return color_space == MT_TEX_COLOR_LINEAR ? VK_FORMAT_R8G8B8A8_UNORM
                                            : VK_FORMAT_R8G8B8A8_SRGB;
}

static void cmd_mip_barrier(VkCommandBuffer cmd, MtVkMipBarrier b) {
  const VkImageMemoryBarrier2 barrier = {
      .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
      .srcStageMask = b.src_stage,
      .srcAccessMask = b.src_access,
      .dstStageMask = b.dst_stage,
      .dstAccessMask = b.dst_access,
      .oldLayout = b.old_layout,
      .newLayout = b.new_layout,
      .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
      .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
      .image = b.image,
      .subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                           .baseMipLevel = b.base_mip,
                           .levelCount = b.level_count,
                           .baseArrayLayer = 0U,
                           .layerCount = 1U}};
  const VkDependencyInfo dep = {.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
                                .imageMemoryBarrierCount = 1U,
                                .pImageMemoryBarriers = &barrier};
  vkCmdPipelineBarrier2(cmd, &dep);
}

static MtResult query_texture_format_support(MtRenderer *r, VkFormat format,
                                             MtMipExtent extent,
                                             uint32_t mip_levels,
                                             bool force_no_linear_blit,
                                             MtVkFormatSupport *out) {
  if (!r || !out || format == VK_FORMAT_UNDEFINED || extent.width == 0U ||
      extent.height == 0U || mip_levels == 0U)
    return MT_VK_FAIL(MT_ERROR_UNSUPPORTED, "texture_create",
                      "Unsupported texture format");
  VkFormatProperties props = {0};
  vkGetPhysicalDeviceFormatProperties(r->physical, format, &props);
  const VkFormatFeatureFlags required =
      (VkFormatFeatureFlags)VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT |
      (VkFormatFeatureFlags)VK_FORMAT_FEATURE_TRANSFER_DST_BIT;
  if ((props.optimalTilingFeatures & required) != required)
    return MT_VK_FAIL(MT_ERROR_UNSUPPORTED, "texture_create",
                      "Format lacks optimal sampled or transfer-dst support");

  const bool supports_transfer_src =
      (props.optimalTilingFeatures &
       (VkFormatFeatureFlags)VK_FORMAT_FEATURE_TRANSFER_SRC_BIT) != 0U;
  const VkFormatFeatureFlags blit_flags =
      (VkFormatFeatureFlags)VK_FORMAT_FEATURE_TRANSFER_SRC_BIT |
      (VkFormatFeatureFlags)VK_FORMAT_FEATURE_BLIT_SRC_BIT |
      (VkFormatFeatureFlags)VK_FORMAT_FEATURE_BLIT_DST_BIT |
      (VkFormatFeatureFlags)VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT;
  const bool supports_linear_blit =
      !force_no_linear_blit &&
      ((props.optimalTilingFeatures & blit_flags) == blit_flags);

  VkImageUsageFlags usage = (VkImageUsageFlags)VK_IMAGE_USAGE_TRANSFER_DST_BIT |
                            (VkImageUsageFlags)VK_IMAGE_USAGE_SAMPLED_BIT;
  if (supports_transfer_src)
    usage |= (VkImageUsageFlags)VK_IMAGE_USAGE_TRANSFER_SRC_BIT;

  VkImageFormatProperties img_props = {0};
  const VkResult fmt_res = vkGetPhysicalDeviceImageFormatProperties(
      r->physical, format, VK_IMAGE_TYPE_2D, VK_IMAGE_TILING_OPTIMAL, usage, 0U,
      &img_props);
  if (fmt_res != VK_SUCCESS || extent.width > img_props.maxExtent.width ||
      extent.height > img_props.maxExtent.height ||
      mip_levels > img_props.maxMipLevels)
    return MT_VK_FAIL(MT_ERROR_UNSUPPORTED, "texture_create",
                      "Texture format, extent, or mip level count unsupported");

  *out = (MtVkFormatSupport){
      .supports_linear_blit = supports_linear_blit,
      .supports_transfer_src = supports_transfer_src,
      .usage = usage,
  };
  return MT_SUCCESS;
}

static MtResult allocate_image(MtRenderer *r, MtGpuTexture *item, MtImage image,
                               VkImageUsageFlags usage) {
  const uint32_t mip_levels = item->mip_levels > 0U ? item->mip_levels : 1U;
  const VkFormat format = item->format != VK_FORMAT_UNDEFINED
                              ? item->format
                              : VK_FORMAT_R8G8B8A8_SRGB;
  const VkImageCreateInfo info = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
                                  .imageType = VK_IMAGE_TYPE_2D,
                                  .format = format,
                                  .extent = {image.width, image.height, 1U},
                                  .mipLevels = mip_levels,
                                  .arrayLayers = 1U,
                                  .samples = VK_SAMPLE_COUNT_1_BIT,
                                  .tiling = VK_IMAGE_TILING_OPTIMAL,
                                  .usage = usage};
  MtResult alloc_res =
      mt_vk_alloc_image(r, &info, &item->image, &item->allocation);
  if (alloc_res != MT_SUCCESS)
    return alloc_res;
  item->size = (VkExtent2D){image.width, image.height};
  item->format = format;
  item->mip_levels = mip_levels;
  const VkImageSubresourceRange view_range = {.aspectMask =
                                                  VK_IMAGE_ASPECT_COLOR_BIT,
                                              .baseMipLevel = 0U,
                                              .levelCount = mip_levels,
                                              .baseArrayLayer = 0U,
                                              .layerCount = 1U};
  const VkImageViewCreateInfo view = {
      .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
      .image = item->image,
      .viewType = VK_IMAGE_VIEW_TYPE_2D,
      .format = format,
      .subresourceRange = view_range};
  const VkResult view_status =
      vkCreateImageView(r->device, &view, NULL, &item->view);
  if (view_status != VK_SUCCESS) {
    mt_vk_destroy_image(r, item->image, &item->allocation);
    item->image = VK_NULL_HANDLE;
    item->view_level_count = 0U;
    return mt_vk_error("vkCreateImageView", view_status);
  }
  item->view_level_count = mip_levels;
  return MT_SUCCESS;
}

static MtResult submit_upload_cmd(MtRenderer *r) {
  MT_VK_TRY(vkEndCommandBuffer(r->command));
  const VkSubmitInfo submit = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
                               .commandBufferCount = 1U,
                               .pCommandBuffers = &r->command};
  MT_VK_TRY(vkQueueSubmit(r->queue, 1U, &submit, VK_NULL_HANDLE));
#ifdef MT_MEASURE_UPLOAD
  const uint64_t wait_start = mt_time_ns();
#endif
  MT_VK_TRY(vkQueueWaitIdle(r->queue));
#ifdef MT_MEASURE_UPLOAD
  r->upload_wait_ns = mt_time_ns() - wait_start;
#endif
  return MT_SUCCESS;
}

typedef struct {
  VkImageUsageFlags usage;
  MtTextureMipPath path;
} MtVkUploadPlan;

static MtResult upload_single_or_blit(MtRenderer *r, MtGpuTexture *item,
                                      MtGpuBuffer buffer, MtImage image,
                                      MtVkUploadPlan plan) {
  if (!buffer.allocation.memory)
    return MT_VK_FAIL(MT_ERROR_INTERNAL, "upload",
                      "Missing staging allocation");
  MtResult wr =
      mt_vk_alloc_write(r, &buffer.allocation, image.rgba, buffer.size);
  if (wr != MT_SUCCESS)
    return wr;
  if (!item->image) {
    MtResult created = allocate_image(r, item, image, plan.usage);
    if (created != MT_SUCCESS)
      return created;
  }

  const uint32_t mip_levels = item->mip_levels;
  const MtMipExtent base_ext = {image.width, image.height};

  // Ana komut tamponu ancak önceki kare tamamlandıktan sonra yeniden yazılır.
  MT_VK_TRY(vkResetCommandBuffer(r->command, 0U));
  const VkCommandBufferBeginInfo begin = {
      .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
      .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
  MT_VK_TRY(vkBeginCommandBuffer(r->command, &begin));

  cmd_mip_barrier(r->command,
                  (MtVkMipBarrier){
                      .image = item->image,
                      .base_mip = 0U,
                      .level_count = mip_levels,
                      .old_layout = VK_IMAGE_LAYOUT_UNDEFINED,
                      .new_layout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                      .src_stage = VK_PIPELINE_STAGE_2_NONE,
                      .src_access = 0U,
                      .dst_stage = VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                      .dst_access = VK_ACCESS_2_TRANSFER_WRITE_BIT,
                  });

  const VkBufferImageCopy copy = {
      .imageSubresource = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                           .mipLevel = 0U,
                           .baseArrayLayer = 0U,
                           .layerCount = 1U},
      .imageExtent = {image.width, image.height, 1U}};
  vkCmdCopyBufferToImage(r->command, buffer.buffer, item->image,
                         VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1U, &copy);

  if (mip_levels == 1U) {
    cmd_mip_barrier(r->command,
                    (MtVkMipBarrier){
                        .image = item->image,
                        .base_mip = 0U,
                        .level_count = 1U,
                        .old_layout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                        .new_layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                        .src_stage = VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                        .src_access = VK_ACCESS_2_TRANSFER_WRITE_BIT,
                        .dst_stage = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                        .dst_access = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
                    });
  } else {
    MtMipExtent src_ext = base_ext;
    for (uint32_t level = 1U; level < mip_levels; ++level) {
      const MtMipExtent dst_ext = mt_mipmap_level_extent(base_ext, level);
      cmd_mip_barrier(r->command,
                      (MtVkMipBarrier){
                          .image = item->image,
                          .base_mip = level - 1U,
                          .level_count = 1U,
                          .old_layout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                          .new_layout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                          .src_stage = VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                          .src_access = VK_ACCESS_2_TRANSFER_WRITE_BIT,
                          .dst_stage = VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                          .dst_access = VK_ACCESS_2_TRANSFER_READ_BIT,
                      });
      const VkImageBlit blit = {
          .srcSubresource = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                             .mipLevel = level - 1U,
                             .baseArrayLayer = 0U,
                             .layerCount = 1U},
          .srcOffsets = {{0, 0, 0},
                         {(int32_t)src_ext.width, (int32_t)src_ext.height, 1}},
          .dstSubresource = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                             .mipLevel = level,
                             .baseArrayLayer = 0U,
                             .layerCount = 1U},
          .dstOffsets = {{0, 0, 0},
                         {(int32_t)dst_ext.width, (int32_t)dst_ext.height, 1}},
      };
      vkCmdBlitImage(r->command, item->image,
                     VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, item->image,
                     VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1U, &blit,
                     VK_FILTER_LINEAR);
      cmd_mip_barrier(
          r->command,
          (MtVkMipBarrier){
              .image = item->image,
              .base_mip = level - 1U,
              .level_count = 1U,
              .old_layout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
              .new_layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
              .src_stage = VK_PIPELINE_STAGE_2_TRANSFER_BIT,
              .src_access = VK_ACCESS_2_TRANSFER_READ_BIT,
              .dst_stage = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
              .dst_access = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
          });
      src_ext = dst_ext;
    }
    cmd_mip_barrier(r->command,
                    (MtVkMipBarrier){
                        .image = item->image,
                        .base_mip = mip_levels - 1U,
                        .level_count = 1U,
                        .old_layout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                        .new_layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                        .src_stage = VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                        .src_access = VK_ACCESS_2_TRANSFER_WRITE_BIT,
                        .dst_stage = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                        .dst_access = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
                    });
  }

  MtResult submitted = submit_upload_cmd(r);
  if (submitted != MT_SUCCESS)
    return submitted;
  item->mip_path = plan.path;
  item->current_layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
  return MT_SUCCESS;
}

static MtResult upload_cpu_chain(MtRenderer *r, MtGpuTexture *item,
                                 MtGpuBuffer buffer, const uint8_t *chain_bytes,
                                 MtImage image, MtVkUploadPlan plan) {
  if (!buffer.allocation.memory || !chain_bytes)
    return MT_VK_FAIL(MT_ERROR_INTERNAL, "upload",
                      "Missing staging allocation");
  MtResult wr =
      mt_vk_alloc_write(r, &buffer.allocation, chain_bytes, buffer.size);
  if (wr != MT_SUCCESS)
    return wr;
  if (!item->image) {
    MtResult created = allocate_image(r, item, image, plan.usage);
    if (created != MT_SUCCESS)
      return created;
  }

  const uint32_t mip_levels = item->mip_levels;
  if (mip_levels == 0U || mip_levels > 32U)
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "upload",
                      "Invalid mip level count");

  const MtMipExtent base_ext = {image.width, image.height};
  VkBufferImageCopy copies[32];
  VkDeviceSize offset = 0U;
  for (uint32_t level = 0U; level < mip_levels; ++level) {
    const MtMipExtent ext = mt_mipmap_level_extent(base_ext, level);
    copies[level] = (VkBufferImageCopy){
        .bufferOffset = offset,
        .imageSubresource = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                             .mipLevel = level,
                             .baseArrayLayer = 0U,
                             .layerCount = 1U},
        .imageExtent = {ext.width, ext.height, 1U}};
    offset += (VkDeviceSize)ext.width * (VkDeviceSize)ext.height * 4U;
  }

  MT_VK_TRY(vkResetCommandBuffer(r->command, 0U));
  const VkCommandBufferBeginInfo begin = {
      .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
      .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
  MT_VK_TRY(vkBeginCommandBuffer(r->command, &begin));

  cmd_mip_barrier(r->command,
                  (MtVkMipBarrier){
                      .image = item->image,
                      .base_mip = 0U,
                      .level_count = mip_levels,
                      .old_layout = VK_IMAGE_LAYOUT_UNDEFINED,
                      .new_layout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                      .src_stage = VK_PIPELINE_STAGE_2_NONE,
                      .src_access = 0U,
                      .dst_stage = VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                      .dst_access = VK_ACCESS_2_TRANSFER_WRITE_BIT,
                  });

  vkCmdCopyBufferToImage(r->command, buffer.buffer, item->image,
                         VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, mip_levels,
                         copies);

  cmd_mip_barrier(r->command,
                  (MtVkMipBarrier){
                      .image = item->image,
                      .base_mip = 0U,
                      .level_count = mip_levels,
                      .old_layout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                      .new_layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                      .src_stage = VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                      .src_access = VK_ACCESS_2_TRANSFER_WRITE_BIT,
                      .dst_stage = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                      .dst_access = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
                  });

  MtResult submitted = submit_upload_cmd(r);
  if (submitted != MT_SUCCESS)
    return submitted;
  item->mip_path = plan.path;
  item->current_layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
  return MT_SUCCESS;
}

static MtResult upload_item_with_support(MtRenderer *r, MtImage image,
                                         MtGpuTexture *item,
                                         MtVkFormatSupport support) {
  const MtMipExtent base_ext = {image.width, image.height};
  const uint32_t mip_levels = item->mip_levels > 0U ? item->mip_levels : 1U;
  const bool has_transparency =
      mip_levels > 1U && item->options.alpha_mode == MT_TEX_ALPHA_STRAIGHT &&
      mt_mipmap_has_transparency(image.rgba, base_ext);
  const MtTextureMipPath path = mt_mipmap_choose_path((MtMipPathQuery){
      .mip_levels = mip_levels,
      .alpha_mode = item->options.alpha_mode,
      .has_transparency = has_transparency,
      .device_supports_linear_blit = support.supports_linear_blit,
  });

  if (path == MT_TEX_MIP_PATH_CPU_ALPHA_AWARE ||
      path == MT_TEX_MIP_PATH_CPU_FALLBACK) {
    size_t total_bytes = 0U;
    if (!mt_mipmap_chain_bytes(base_ext, mip_levels, &total_bytes))
      return MT_VK_FAIL(MT_ERROR_OUT_OF_MEMORY, "upload",
                        "Mip chain size overflow");
    uint8_t *chain = malloc(total_bytes);
    if (!chain)
      return MT_VK_FAIL(MT_ERROR_OUT_OF_MEMORY, "upload",
                        "CPU mip chain allocation failed");
    const MtMipChainSpec chain_spec = {
        .base_rgba = image.rgba,
        .base_extent = base_ext,
        .mip_levels = mip_levels,
        .options = item->options,
    };
    if (!mt_mipmap_build_chain_rgba8(&chain_spec, chain, total_bytes)) {
      free(chain);
      return MT_VK_FAIL(MT_ERROR_INTERNAL, "upload",
                        "CPU mip chain generation failed");
    }
    MtGpuBuffer staging = {0};
    MtResult result = mt_vk_buffer(r, (VkDeviceSize)total_bytes,
                                   VK_BUFFER_USAGE_TRANSFER_SRC_BIT, &staging);
    if (result == MT_SUCCESS)
      result = upload_cpu_chain(
          r, item, staging, chain, image,
          (MtVkUploadPlan){.usage = support.usage, .path = path});
    mt_vk_free_buffer(r, &staging);
    free(chain);
    return result;
  }

  MtGpuBuffer staging = {0};
  MtResult result = mt_vk_buffer(
      r, (VkDeviceSize)image.width * (VkDeviceSize)image.height * 4U,
      VK_BUFFER_USAGE_TRANSFER_SRC_BIT, &staging);
  if (result == MT_SUCCESS)
    result = upload_single_or_blit(
        r, item, staging, image,
        (MtVkUploadPlan){.usage = support.usage, .path = path});
  mt_vk_free_buffer(r, &staging);
  return result;
}

MtResult mt_vk_upload_image(MtRenderer *r, MtImage image, MtGpuTexture *item) {
  if (!r || !item || !image.rgba || !image.width || !image.height)
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "upload",
                      "Invalid renderer, texture, or pixels");
  if (item->image) {
    if (image.width != item->size.width || image.height != item->size.height ||
        !item->handle.id)
      return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "upload",
                        "Different dimensions or invalid pixels");
    MtResult waited = mt_renderer_wait(r);
    if (waited != MT_SUCCESS)
      return waited;
    // Gönderilmiş kare bırakıldı. Kuyruktaki işler eski pikselleri görmeli.
    if (item->references != 1)
      return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "upload",
                        "Texture is still queued");
    const MtVkFormatSupport support = {
        .supports_linear_blit = item->supports_linear_blit,
        .supports_transfer_src = item->supports_transfer_src,
        .usage = (VkImageUsageFlags)VK_IMAGE_USAGE_TRANSFER_DST_BIT |
                 (VkImageUsageFlags)VK_IMAGE_USAGE_SAMPLED_BIT |
                 (item->supports_transfer_src
                      ? (VkImageUsageFlags)VK_IMAGE_USAGE_TRANSFER_SRC_BIT
                      : 0U),
    };
    return upload_item_with_support(r, image, item, support);
  }

  if (item->mip_levels == 0U)
    item->mip_levels = 1U;
  if (item->format == VK_FORMAT_UNDEFINED) {
    item->options = mt_texture_options_default();
    item->format = vk_format_for_color_space(item->options.color_space);
  }
  MtVkFormatSupport support = {0};
  MtResult fmt_ok = query_texture_format_support(
      r, item->format, (MtMipExtent){image.width, image.height},
      item->mip_levels, false, &support);
  if (fmt_ok != MT_SUCCESS)
    return fmt_ok;
  item->supports_linear_blit = support.supports_linear_blit;
  item->supports_transfer_src = support.supports_transfer_src;
  return upload_item_with_support(r, image, item, support);
}

MtResult mt_vk_create_texture_spec(MtRenderer *r, MtImage image,
                                   MtVkTextureSpec spec, MtTexture *out) {
  if (!r || !out || !image.rgba || !image.width || !image.height ||
      image.width > SIZE_MAX / 4 / image.height || !next_texture ||
      !mt_texture_options_valid(spec.options))
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "texture_create",
                      "Invalid pixels, extent, options, or output");
  const MtMipExtent ext = {image.width, image.height};
  const uint32_t mip_levels = mt_mipmap_calc_levels(ext, spec.options.mip_mode);
  if (mip_levels == 0U)
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "texture_create",
                      "Invalid mip level configuration");
  VkPhysicalDeviceProperties properties;
  vkGetPhysicalDeviceProperties(r->physical, &properties);
  if (image.width > properties.limits.maxImageDimension2D ||
      image.height > properties.limits.maxImageDimension2D)
    return MT_VK_FAIL(MT_ERROR_UNSUPPORTED, "texture_create",
                      "Texture exceeds device dimensions");
  const VkFormat format =
      spec.format_override != VK_FORMAT_UNDEFINED
          ? spec.format_override
          : vk_format_for_color_space(spec.options.color_space);
  MtVkFormatSupport support = {0};
  MtResult fmt_ok = query_texture_format_support(
      r, format, ext, mip_levels, spec.force_no_linear_blit, &support);
  if (fmt_ok != MT_SUCCESS)
    return fmt_ok;

  MtResult result = mt_renderer_wait(r);
  if (result != MT_SUCCESS)
    return result;
  MtGpuTexture *item = calloc(1, sizeof(*item));
  if (!item)
    return MT_VK_FAIL(MT_ERROR_OUT_OF_MEMORY, "texture_create",
                      "Texture allocation failed");
  item->format = format;
  item->mip_levels = mip_levels;
  item->options = spec.options;
  item->supports_linear_blit = support.supports_linear_blit;
  item->supports_transfer_src = support.supports_transfer_src;

  result = upload_item_with_support(r, image, item, support);
  if (result != MT_SUCCESS) {
    destroy_texture(r, item);
    return result;
  }
  item->handle.id = next_texture++;
  if (!tex_table_insert(r, item)) {
    destroy_texture(r, item);
    return MT_VK_FAIL(MT_ERROR_OUT_OF_MEMORY, "texture_create",
                      "Texture table allocation failed");
  }
  item->references = 1U;
  item->next = r->textures;
  r->textures = item;
  *out = item->handle;
  return MT_SUCCESS;
}

MtResult mt_vk_upload_mip_chain_raw(MtRenderer *r,
                                    const MtVkRawMipChainSpec *spec,
                                    MtTexture *out) {
  if (!r || !spec || !out || !spec->chain_rgba ||
      spec->base_extent.width == 0U || spec->base_extent.height == 0U ||
      spec->mip_levels == 0U || spec->mip_levels > MT_MIP_MAX_LEVELS ||
      !next_texture ||
      (spec->color_space != MT_TEX_COLOR_SRGB &&
       spec->color_space != MT_TEX_COLOR_LINEAR))
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "upload_mip_chain_raw",
                      "Invalid raw mip chain specification");
  const MtTextureMipMode mode =
      spec->mip_levels > 1U ? MT_TEX_MIPS_ON : MT_TEX_MIPS_OFF;
  const uint32_t expected_levels =
      mt_mipmap_calc_levels(spec->base_extent, mode);
  if (spec->mip_levels != expected_levels)
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "upload_mip_chain_raw",
                      "Mip level count does not match full or single chain");
  size_t expected_bytes = 0U;
  if (!mt_mipmap_chain_bytes(spec->base_extent, spec->mip_levels,
                             &expected_bytes) ||
      spec->chain_bytes != expected_bytes)
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "upload_mip_chain_raw",
                      "Raw mip chain byte length mismatch");
  VkPhysicalDeviceProperties properties;
  vkGetPhysicalDeviceProperties(r->physical, &properties);
  if (spec->base_extent.width > properties.limits.maxImageDimension2D ||
      spec->base_extent.height > properties.limits.maxImageDimension2D)
    return MT_VK_FAIL(MT_ERROR_UNSUPPORTED, "upload_mip_chain_raw",
                      "Texture exceeds device dimensions");
  const VkFormat format = vk_format_for_color_space(spec->color_space);
  MtVkFormatSupport support = {0};
  MtResult fmt_ok = query_texture_format_support(
      r, format, spec->base_extent, spec->mip_levels, false, &support);
  if (fmt_ok != MT_SUCCESS)
    return fmt_ok;
  MtResult result = mt_renderer_wait(r);
  if (result != MT_SUCCESS)
    return result;
  MtGpuTexture *item = calloc(1, sizeof(*item));
  if (!item)
    return MT_VK_FAIL(MT_ERROR_OUT_OF_MEMORY, "upload_mip_chain_raw",
                      "Texture allocation failed");
  item->format = format;
  item->mip_levels = spec->mip_levels;
  item->options = (MtTextureCreateOptions){
      .color_space = spec->color_space,
      .alpha_mode = MT_TEX_ALPHA_STRAIGHT,
      .mip_mode = mode,
  };
  item->supports_linear_blit = support.supports_linear_blit;
  item->supports_transfer_src = support.supports_transfer_src;
  MtGpuBuffer staging = {0};
  result = mt_vk_buffer(r, (VkDeviceSize)spec->chain_bytes,
                        VK_BUFFER_USAGE_TRANSFER_SRC_BIT, &staging);
  if (result == MT_SUCCESS) {
    const MtTextureMipPath path = spec->mip_levels > 1U
                                      ? MT_TEX_MIP_PATH_CPU_FALLBACK
                                      : MT_TEX_MIP_PATH_SINGLE;
    result = upload_cpu_chain(
        r, item, staging, spec->chain_rgba,
        (MtImage){spec->base_extent.width, spec->base_extent.height, nullptr},
        (MtVkUploadPlan){.usage = support.usage, .path = path});
  }
  mt_vk_free_buffer(r, &staging);
  if (result != MT_SUCCESS) {
    destroy_texture(r, item);
    return result;
  }
  item->handle.id = next_texture++;
  if (!tex_table_insert(r, item)) {
    destroy_texture(r, item);
    return MT_VK_FAIL(MT_ERROR_OUT_OF_MEMORY, "upload_mip_chain_raw",
                      "Texture table allocation failed");
  }
  item->references = 1U;
  item->next = r->textures;
  r->textures = item;
  *out = item->handle;
  return MT_SUCCESS;
}

MtResult mt_texture_create_ex(MtRenderer *r, MtImage image,
                              MtTextureCreateOptions options, MtTexture *out) {
  return mt_vk_create_texture_spec(r, image,
                                   (MtVkTextureSpec){
                                       .options = options,
                                       .format_override = VK_FORMAT_UNDEFINED,
                                       .force_no_linear_blit = false,
                                   },
                                   out);
}

MtResult mt_texture_create(MtRenderer *r, MtImage image, MtTexture *out) {
  return mt_texture_create_ex(r, image, mt_texture_options_default(), out);
}

bool mt_texture_get_mip_info(const MtRenderer *r, MtTexture texture,
                             MtTextureMipInfo *out) {
  if (!r || !out || !texture.id)
    return false;
  const MtGpuTexture *item = mt_vk_texture((MtRenderer *)r, texture);
  if (!item)
    return false;
  *out = (MtTextureMipInfo){
      .width = item->size.width,
      .height = item->size.height,
      .mip_levels = item->mip_levels,
      .view_level_count = item->view_level_count,
      .vram_bytes = (uint64_t)item->allocation.size,
      .color_space = item->options.color_space,
      .alpha_mode = item->options.alpha_mode,
      .mip_mode = item->options.mip_mode,
      .mip_path = item->mip_path,
      .linear_sampler = mt_mipmap_sampler_spec((MtTextureSamplerQuery){
          .mip_levels = item->mip_levels,
          .view_level_count = item->view_level_count,
          .nearest = false,
      }),
      .nearest_sampler = mt_mipmap_sampler_spec((MtTextureSamplerQuery){
          .mip_levels = item->mip_levels,
          .view_level_count = item->view_level_count,
          .nearest = true,
      }),
  };
  return true;
}

MtResult mt_vk_readback_mip(MtRenderer *r, MtTexture texture,
                            uint32_t mip_level, MtImage *out) {
  if (!r || !out || !texture.id)
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "readback_mip",
                      "Invalid renderer, texture, or output");
  MtGpuTexture *item = mt_vk_texture(r, texture);
  if (!item || mip_level >= item->mip_levels)
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "readback_mip",
                      "Invalid texture handle or mip level");
  if (!item->supports_transfer_src)
    return MT_VK_FAIL(MT_ERROR_UNSUPPORTED, "readback_mip",
                      "Texture does not support transfer-src readback");
  MtResult waited = mt_renderer_wait(r);
  if (waited != MT_SUCCESS)
    return waited;

  const MtMipExtent ext = mt_mipmap_level_extent(
      (MtMipExtent){item->size.width, item->size.height}, mip_level);
  const size_t bytes = (size_t)ext.width * (size_t)ext.height * 4U;
  MtGpuBuffer staging = {0};
  MtResult buf_res = mt_vk_buffer(r, (VkDeviceSize)bytes,
                                  VK_BUFFER_USAGE_TRANSFER_DST_BIT, &staging);
  if (buf_res != MT_SUCCESS)
    return buf_res;

  MtResult result = MT_SUCCESS;
  VkResult vk_rc = vkResetCommandBuffer(r->command, 0U);
  if (vk_rc != VK_SUCCESS)
    result = mt_vk_error("vkResetCommandBuffer", vk_rc);
  if (result == MT_SUCCESS) {
    const VkCommandBufferBeginInfo begin = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    vk_rc = vkBeginCommandBuffer(r->command, &begin);
    if (vk_rc != VK_SUCCESS)
      result = mt_vk_error("vkBeginCommandBuffer", vk_rc);
  }
  if (result == MT_SUCCESS) {
    cmd_mip_barrier(r->command,
                    (MtVkMipBarrier){
                        .image = item->image,
                        .base_mip = mip_level,
                        .level_count = 1U,
                        .old_layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                        .new_layout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                        .src_stage = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                        .src_access = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
                        .dst_stage = VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                        .dst_access = VK_ACCESS_2_TRANSFER_READ_BIT,
                    });
    const VkBufferImageCopy copy = {
        .imageSubresource = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                             .mipLevel = mip_level,
                             .baseArrayLayer = 0U,
                             .layerCount = 1U},
        .imageExtent = {ext.width, ext.height, 1U}};
    vkCmdCopyImageToBuffer(r->command, item->image,
                           VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, staging.buffer,
                           1U, &copy);
    cmd_mip_barrier(r->command,
                    (MtVkMipBarrier){
                        .image = item->image,
                        .base_mip = mip_level,
                        .level_count = 1U,
                        .old_layout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                        .new_layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                        .src_stage = VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                        .src_access = VK_ACCESS_2_TRANSFER_READ_BIT,
                        .dst_stage = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                        .dst_access = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
                    });
    result = submit_upload_cmd(r);
  }

  uint8_t *pixels = NULL;
  if (result == MT_SUCCESS) {
    pixels = malloc(bytes);
    if (!pixels) {
      result = MT_VK_FAIL(MT_ERROR_OUT_OF_MEMORY, "readback_mip",
                          "Pixel allocation failed");
    } else {
      result =
          mt_vk_alloc_read(r, &staging.allocation, pixels, (VkDeviceSize)bytes);
      if (result != MT_SUCCESS) {
        free(pixels);
        pixels = NULL;
      }
    }
  }
  mt_vk_free_buffer(r, &staging);
  if (result != MT_SUCCESS)
    return result;
  *out = (MtImage){ext.width, ext.height, pixels};
  return MT_SUCCESS;
}

MtResult mt_texture_release(MtRenderer *r, MtTexture texture) {
  MtGpuTexture *item = mt_vk_texture(r, texture);
  if (!item || item->is_render_target)
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "texture_release",
                      "Invalid texture handle");
  tex_table_remove(r, item->handle.id);
  item->handle.id = 0;
  mt_vk_unref(r, item);
  return MT_SUCCESS;
}

MtResult mt_render_target_create(MtRenderer *r, uint32_t width, uint32_t height,
                                 MtRenderTarget *out) {
  if (!r || !out || !width || !height || !next_texture)
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "render_target_create",
                      "Invalid dimensions or output");
  VkPhysicalDeviceProperties properties;
  vkGetPhysicalDeviceProperties(r->physical, &properties);
  if (width > properties.limits.maxImageDimension2D ||
      height > properties.limits.maxImageDimension2D)
    return MT_VK_FAIL(MT_ERROR_UNSUPPORTED, "render_target_create",
                      "Render target exceeds device dimensions");
  MtResult waited = mt_renderer_wait(r);
  if (waited != MT_SUCCESS)
    return waited;
  MtGpuTexture *item = calloc(1, sizeof(*item));
  if (!item)
    return MT_VK_FAIL(MT_ERROR_OUT_OF_MEMORY, "render_target_create",
                      "Render target allocation failed");
  const VkImageCreateInfo info = {
      .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
      .imageType = VK_IMAGE_TYPE_2D,
      .format = VK_FORMAT_R8G8B8A8_SRGB,
      .extent = {width, height, 1},
      .mipLevels = 1,
      .arrayLayers = 1,
      .samples = VK_SAMPLE_COUNT_1_BIT,
      .tiling = VK_IMAGE_TILING_OPTIMAL,
      .usage = (VkImageUsageFlags)VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
               (VkImageUsageFlags)VK_IMAGE_USAGE_SAMPLED_BIT |
               (VkImageUsageFlags)VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
               (VkImageUsageFlags)VK_IMAGE_USAGE_TRANSFER_DST_BIT};
  MtResult alloc_res =
      mt_vk_alloc_image(r, &info, &item->image, &item->allocation);
  if (alloc_res != MT_SUCCESS) {
    free(item);
    return alloc_res;
  }
  item->size = (VkExtent2D){width, height};
  item->format = info.format;
  item->mip_levels = 1U;
  item->view_level_count = 1U;
  item->options = mt_texture_options_default();
  item->mip_path = MT_TEX_MIP_PATH_SINGLE;
  item->supports_transfer_src = true;
  const VkImageViewCreateInfo view = {
      .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
      .image = item->image,
      .viewType = VK_IMAGE_VIEW_TYPE_2D,
      .format = info.format,
      .subresourceRange = color_range};
  VkResult status = vkCreateImageView(r->device, &view, NULL, &item->view);
  if (status != VK_SUCCESS) {
    destroy_texture(r, item);
    return mt_vk_error("vkCreateImageView", status);
  }
  status = vkResetCommandBuffer(r->command, 0);
  if (status != VK_SUCCESS) {
    destroy_texture(r, item);
    return mt_vk_error("vkResetCommandBuffer", status);
  }
  const VkCommandBufferBeginInfo begin = {
      .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
      .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
  status = vkBeginCommandBuffer(r->command, &begin);
  if (status != VK_SUCCESS) {
    destroy_texture(r, item);
    return mt_vk_error("vkBeginCommandBuffer", status);
  }
  const VkImageMemoryBarrier2 barrier = {
      .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
      .dstStageMask = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
      .dstAccessMask = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
      .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
      .newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
      .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
      .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
      .image = item->image,
      .subresourceRange = color_range};
  const VkDependencyInfo dep = {.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
                                .imageMemoryBarrierCount = 1,
                                .pImageMemoryBarriers = &barrier};
  vkCmdPipelineBarrier2(r->command, &dep);
  MtResult submitted = submit_upload_cmd(r);
  if (submitted != MT_SUCCESS) {
    destroy_texture(r, item);
    return submitted;
  }
  item->is_render_target = true;
  item->current_layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
  item->handle.id = next_texture++;
  if (!tex_table_insert(r, item)) {
    destroy_texture(r, item);
    return MT_VK_FAIL(MT_ERROR_OUT_OF_MEMORY, "render_target_create",
                      "Texture table allocation failed");
  }
  item->references = 1;
  item->next = r->textures;
  r->textures = item;
  out->id = item->handle.id;
  return MT_SUCCESS;
}

MtResult mt_render_target_release(MtRenderer *r, MtRenderTarget target) {
  MtGpuTexture *item = mt_vk_texture(r, (MtTexture){target.id});
  if (!item || !item->is_render_target || item == r->active_target)
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "render_target_release",
                      "Invalid or active render target");
  tex_table_remove(r, item->handle.id);
  item->handle.id = 0;
  mt_vk_unref(r, item);
  return MT_SUCCESS;
}

MtTexture mt_render_target_texture(const MtRenderer *r, MtRenderTarget target) {
  if (!r || !target.id)
    return (MtTexture){0};
  const MtGpuTexture *item =
      mt_vk_texture((MtRenderer *)r, (MtTexture){target.id});
  if (!item || !item->is_render_target)
    return (MtTexture){0};
  return item->handle;
}

MtResult mt_renderer_background(MtRenderer *r, MtTexture texture) {
  MtGpuTexture *item = mt_vk_texture(r, texture);
  if (!item)
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "background",
                      "Invalid texture handle");
  ++item->references;
  mt_vk_unref(r, r->queued.background);
  r->queued.background = item;
  return MT_SUCCESS;
}

void mt_image_free(MtImage *image) {
  if (image) {
    free(image->rgba);
    *image = (MtImage){0};
  }
}

MtResult mt_renderer_capture(MtRenderer *r, MtColor clear, MtImage *out) {
  if (!r || !out || r->active_target)
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "capture",
                      "Missing renderer/output or active render target");
  uint64_t frames = r->stats.frames;
  r->capturing = true;
  MtResult result = mt_renderer_present(r, clear);
  r->capturing = false;
  if (result != MT_SUCCESS)
    return result;
  if (frames == r->stats.frames) {
    *out = (MtImage){0};
    return MT_SUCCESS;
  }
  result = mt_renderer_wait(r);
  if (result != MT_SUCCESS)
    return result;
  uint8_t *pixels = malloc((size_t)r->readback.size);
  if (!pixels)
    return MT_VK_FAIL(MT_ERROR_OUT_OF_MEMORY, "capture",
                      "Pixel allocation failed");
  MtResult rd =
      mt_vk_alloc_read(r, &r->readback.allocation, pixels, r->readback.size);
  if (rd != MT_SUCCESS) {
    free(pixels);
    return rd;
  }
  if (r->format == VK_FORMAT_B8G8R8A8_SRGB) {
    for (size_t i = 0; i < r->readback.size; i += 4) {
      uint8_t blue = pixels[i];
      pixels[i] = pixels[i + 2];
      pixels[i + 2] = blue;
    }
  }
  *out = (MtImage){r->extent.width, r->extent.height, pixels};
  return MT_SUCCESS;
}
