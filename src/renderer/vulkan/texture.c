#include "internal.h"

// Çiziciler ana iş parçacığında çalışır. Bırakılan kimliği tekrar verme.
static uint64_t next_texture = 1;

MtResult mt_vk_buffer(MtRenderer *r, VkDeviceSize size,
                      VkBufferUsageFlags usage, MtGpuBuffer *out) {
  const VkBufferCreateInfo create = {.sType =
                                         VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
                                     .size = size,
                                     .usage = usage};
  const VmaAllocationCreateInfo alloc = {
      .usage = VMA_MEMORY_USAGE_AUTO,
      .flags = usage == VK_BUFFER_USAGE_TRANSFER_DST_BIT
                   ? VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT
                   : VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT};
  MtGpuBuffer buffer = {.size = size};
  MT_VK_TRY(vmaCreateBuffer(r->allocator, &create, &alloc, &buffer.buffer,
                            &buffer.allocation, NULL));
  *out = buffer;
  return MT_SUCCESS;
}

void mt_vk_free_buffer(MtRenderer *r, MtGpuBuffer *buffer) {
  if (buffer->buffer)
    vmaDestroyBuffer(r->allocator, buffer->buffer, buffer->allocation);
  *buffer = (MtGpuBuffer){0};
}

static void destroy_texture(MtRenderer *r, MtGpuTexture *item) {
  vkDestroyImageView(r->device, item->view, NULL);
  if (item->image)
    vmaDestroyImage(r->allocator, item->image, item->allocation);
  free(item);
}

MtGpuTexture *mt_vk_texture(MtRenderer *r, MtTexture texture) {
  if (r && texture.id)
    for (MtGpuTexture *t = r->textures; t; t = t->next)
      if (t->handle.id == texture.id)
        return t;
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
  if (r)
    mt_vk_frame_release(r, &r->queued);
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
  while (r->textures) {
    MtGpuTexture *t = r->textures;
    r->textures = t->next;
    destroy_texture(r, t);
  }
}

static const VkImageSubresourceRange color_range = {
    .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .levelCount = 1, .layerCount = 1};

static MtResult allocate_image(MtRenderer *r, MtGpuTexture *item,
                               MtImage image) {
  const VkImageCreateInfo info = {
      .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
      .imageType = VK_IMAGE_TYPE_2D,
      .format = VK_FORMAT_R8G8B8A8_SRGB,
      .extent = {image.width, image.height, 1},
      .mipLevels = 1,
      .arrayLayers = 1,
      .samples = VK_SAMPLE_COUNT_1_BIT,
      .tiling = VK_IMAGE_TILING_OPTIMAL,
      .usage = (VkImageUsageFlags)VK_IMAGE_USAGE_TRANSFER_DST_BIT |
               (VkImageUsageFlags)VK_IMAGE_USAGE_SAMPLED_BIT |
               (VkImageUsageFlags)VK_IMAGE_USAGE_TRANSFER_SRC_BIT};
  const VmaAllocationCreateInfo alloc = {
      .usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE};
  MT_VK_TRY(vmaCreateImage(r->allocator, &info, &alloc, &item->image,
                           &item->allocation, NULL));
  item->size = (VkExtent2D){image.width, image.height};
  const VkImageViewCreateInfo view = {
      .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
      .image = item->image,
      .viewType = VK_IMAGE_VIEW_TYPE_2D,
      .format = info.format,
      .subresourceRange = color_range};
  MT_VK_TRY(vkCreateImageView(r->device, &view, NULL, &item->view));

  return MT_SUCCESS;
}

static MtResult upload(MtRenderer *r, MtGpuTexture *item, MtGpuBuffer buffer,
                       MtImage image) {
  if (!buffer.allocation)
    return MT_VK_FAIL(MT_ERROR_INTERNAL, "upload",
                      "Missing staging allocation");
  MT_VK_TRY(vmaCopyMemoryToAllocation(r->allocator, image.rgba,
                                      buffer.allocation, 0, buffer.size));
  if (!item->image) {
    MtResult created = allocate_image(r, item, image);
    if (created != MT_SUCCESS)
      return created;
  }

  // Ana komut tamponu ancak önceki kare tamamlandıktan sonra yeniden yazılır.
  MT_VK_TRY(vkResetCommandBuffer(r->command, 0));
  const VkCommandBufferBeginInfo begin = {
      .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
      .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
  MT_VK_TRY(vkBeginCommandBuffer(r->command, &begin));
  VkImageMemoryBarrier2 barrier = {
      .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
      .dstStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT,
      .dstAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
      // Tamamı değişir. Önceki okuma çit ile bitirildi, eski içerik atılır.
      .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
      .newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
      .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
      .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
      .image = item->image,
      .subresourceRange = color_range};
  const VkDependencyInfo dep = {.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
                                .imageMemoryBarrierCount = 1,
                                .pImageMemoryBarriers = &barrier};
  vkCmdPipelineBarrier2(r->command, &dep);
  const VkBufferImageCopy copy = {
      .imageSubresource = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                           .layerCount = 1},
      .imageExtent = {image.width, image.height, 1}};
  vkCmdCopyBufferToImage(r->command, buffer.buffer, item->image,
                         VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
  barrier.oldLayout = barrier.newLayout;
  barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
  barrier.srcStageMask = barrier.dstStageMask;
  barrier.srcAccessMask = barrier.dstAccessMask;
  barrier.dstStageMask = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
  barrier.dstAccessMask = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
  vkCmdPipelineBarrier2(r->command, &dep);
  MT_VK_TRY(vkEndCommandBuffer(r->command));
  const VkSubmitInfo submit = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
                               .commandBufferCount = 1,
                               .pCommandBuffers = &r->command};
  MT_VK_TRY(vkQueueSubmit(r->queue, 1, &submit, VK_NULL_HANDLE));
#ifdef MT_MEASURE_UPLOAD
  const uint64_t wait_start = mt_time_ns();
#endif
  MT_VK_TRY(vkQueueWaitIdle(r->queue));
#ifdef MT_MEASURE_UPLOAD
  r->upload_wait_ns = mt_time_ns() - wait_start;
#endif
  return MT_SUCCESS;
}

MtResult mt_vk_upload_image(MtRenderer *r, MtImage image, MtGpuTexture *item) {
  if (item->image) {
    if (!image.rgba || image.width != item->size.width ||
        image.height != item->size.height || !item->handle.id)
      return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "upload",
                        "Different dimensions or invalid pixels");
    MtResult waited = mt_renderer_wait(r);
    if (waited != MT_SUCCESS)
      return waited;
    // Gönderilmiş kare bırakıldı. Kuyruktaki işler eski pikselleri görmeli.
    if (item->references != 1)
      return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "upload",
                        "Texture is still queued");
  }
  MtGpuBuffer staging = {0};
  MtResult result =
      mt_vk_buffer(r, (VkDeviceSize)image.width * image.height * 4,
                   VK_BUFFER_USAGE_TRANSFER_SRC_BIT, &staging);
  if (result == MT_SUCCESS)
    result = upload(r, item, staging, image);
  mt_vk_free_buffer(r, &staging);
  return result;
}

MtResult mt_texture_create(MtRenderer *r, MtImage image, MtTexture *out) {
  if (!r || !out || !image.rgba || !image.width || !image.height ||
      image.width > SIZE_MAX / 4 / image.height || !next_texture)
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "texture_create",
                      "Invalid pixels, extent or output");
  VkPhysicalDeviceProperties properties;
  vkGetPhysicalDeviceProperties(r->physical, &properties);
  if (image.width > properties.limits.maxImageDimension2D ||
      image.height > properties.limits.maxImageDimension2D)
    return MT_VK_FAIL(MT_ERROR_UNSUPPORTED, "texture_create",
                      "Texture exceeds device dimensions");
  MtResult result = mt_renderer_wait(r);
  if (result != MT_SUCCESS)
    return result;
  MtGpuTexture *item = calloc(1, sizeof(*item));
  if (!item)
    return MT_VK_FAIL(MT_ERROR_OUT_OF_MEMORY, "texture_create",
                      "Texture allocation failed");
  result = mt_vk_upload_image(r, image, item);
  if (result != MT_SUCCESS) {
    destroy_texture(r, item);
    return result;
  }
  item->handle.id = next_texture++;
  item->references = 1;
  item->next = r->textures;
  r->textures = item;
  *out = item->handle;
  return MT_SUCCESS;
}

MtResult mt_texture_release(MtRenderer *r, MtTexture texture) {
  MtGpuTexture *item = mt_vk_texture(r, texture);
  if (!item)
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "texture_release",
                      "Invalid texture handle");
  item->handle.id = 0;
  mt_vk_unref(r, item);
  return MT_SUCCESS;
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
  if (!r || !out)
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "capture",
                      "Missing renderer or output");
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
  VkResult status = vmaCopyAllocationToMemory(
      r->allocator, r->readback.allocation, 0, pixels, r->readback.size);
  if (status != VK_SUCCESS) {
    free(pixels);
    return mt_vk_error("vmaCopyAllocationToMemory", status);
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
