#include "internal.h"

static const VkImageSubresourceRange color_range = {
    .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .levelCount = 1, .layerCount = 1};
static const VkImageSubresourceRange depth_range = {
    .aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT, .levelCount = 1, .layerCount = 1};

void mt_vk_drop_swapchain(MtRenderer *r) {
  mt_vk_drop_post_scene(r);
  if (r->depth_view) {
    vkDestroyImageView(r->device, r->depth_view, NULL);
    r->depth_view = VK_NULL_HANDLE;
  }
  if (r->depth_image && r->allocator_ready) {
    mt_vk_destroy_image(r, r->depth_image, &r->depth_alloc);
    r->depth_image = VK_NULL_HANDLE;
  }
  for (uint32_t i = 0; i < r->count; ++i) {
    vkDestroyImageView(r->device, r->buffers[i].view, NULL);
    vkDestroySemaphore(r->device, r->buffers[i].ready, NULL);
  }
  free(r->buffers);
  r->buffers = NULL;
  r->count = 0;
  vkDestroySwapchainKHR(r->device, r->swapchain, NULL);
  r->swapchain = VK_NULL_HANDLE;
}

static MtResult desired_present_mode(MtVsyncMode mode, VkPresentModeKHR *out) {
  switch (mode) {
  case MT_VSYNC_DEFAULT:
  case MT_VSYNC_ON:
    *out = VK_PRESENT_MODE_FIFO_KHR;
    return MT_SUCCESS;
  case MT_VSYNC_OFF:
    *out = VK_PRESENT_MODE_IMMEDIATE_KHR;
    return MT_SUCCESS;
  case MT_VSYNC_MAILBOX:
    *out = VK_PRESENT_MODE_MAILBOX_KHR;
    return MT_SUCCESS;
  case MT_VSYNC_ADAPTIVE:
    *out = VK_PRESENT_MODE_FIFO_RELAXED_KHR;
    return MT_SUCCESS;
  default:
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "present_mode",
                      "Invalid VSync mode");
  }
}

MtResult mt_vk_select_present_mode_from_list(MtVsyncMode mode,
                                             const VkPresentModeKHR *modes,
                                             uint32_t count,
                                             VkPresentModeKHR *out) {
  if (!out || (count > 0 && !modes))
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "present_mode",
                      "Missing present mode list or output");
  VkPresentModeKHR wanted = VK_PRESENT_MODE_FIFO_KHR;
  MtResult result = desired_present_mode(mode, &wanted);
  if (result != MT_SUCCESS)
    return result;
  for (uint32_t i = 0; i < count; ++i) {
    if (modes[i] == wanted) {
      *out = wanted;
      return MT_SUCCESS;
    }
  }
  return MT_VK_FAIL(MT_ERROR_UNSUPPORTED, "present_mode",
                    "Requested VSync mode is not supported by this surface");
}

MtResult mt_vk_select_present_mode(MtRenderer *r, VkPresentModeKHR *out) {
  if (!r || !r->window || !out)
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "present_mode",
                      "Missing renderer or window");
  uint32_t count = 0;
  MT_VK_TRY(vkGetPhysicalDeviceSurfacePresentModesKHR(r->physical, r->surface,
                                                      &count, NULL));
  if (!count)
    return MT_VK_FAIL(MT_ERROR_UNSUPPORTED, "present_mode",
                      "No surface present modes");
  VkPresentModeKHR *modes = calloc(count, sizeof(*modes));
  if (!modes)
    return MT_VK_FAIL(MT_ERROR_OUT_OF_MEMORY, "present_mode",
                      "Present mode list allocation failed");
  VkResult status = vkGetPhysicalDeviceSurfacePresentModesKHR(
      r->physical, r->surface, &count, modes);
  MtResult result = MT_SUCCESS;
  if (status != VK_SUCCESS)
    result = mt_vk_error("vkGetPhysicalDeviceSurfacePresentModesKHR", status);
  else
    result = mt_vk_select_present_mode_from_list(r->window->vsync, modes, count,
                                                 out);
  free(modes);
  return result;
}

static MtResult surface_format(MtRenderer *r, VkSurfaceFormatKHR *out) {
  uint32_t count = 0;
  MT_VK_TRY(vkGetPhysicalDeviceSurfaceFormatsKHR(r->physical, r->surface,
                                                 &count, NULL));
  if (!count)
    return MT_VK_FAIL(MT_ERROR_UNSUPPORTED, "surface", "No surface formats");
  VkSurfaceFormatKHR *formats = calloc(count, sizeof(*formats));
  if (!formats)
    return MT_VK_FAIL(MT_ERROR_OUT_OF_MEMORY, "surface",
                      "Format list allocation failed");
  VkResult status = vkGetPhysicalDeviceSurfaceFormatsKHR(
      r->physical, r->surface, &count, formats);
  bool found = false;
  if (status == VK_SUCCESS) {
    for (uint32_t i = 0; i < count; ++i) {
      if (formats[i].colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR &&
          (formats[i].format == VK_FORMAT_B8G8R8A8_SRGB ||
           formats[i].format == VK_FORMAT_R8G8B8A8_SRGB)) {
        *out = formats[i];
        found = true;
        break;
      }
    }
  }
  free(formats);
  if (status != VK_SUCCESS)
    return mt_vk_error("vkGetPhysicalDeviceSurfaceFormatsKHR", status);
  if (!found)
    return MT_VK_FAIL(MT_ERROR_UNSUPPORTED, "surface",
                      "RGBA8 or BGRA8 sRGB surface required");
  return MT_SUCCESS;
}

static MtResult backbuffers(MtRenderer *r) {
  uint32_t count = 0;
  MT_VK_TRY(vkGetSwapchainImagesKHR(r->device, r->swapchain, &count, NULL));
  VkImage *images = (VkImage *)calloc(count, sizeof(*images));
  r->buffers = calloc(count, sizeof(*r->buffers));
  if (!images || !r->buffers) {
    free((void *)images);
    return MT_VK_FAIL(MT_ERROR_OUT_OF_MEMORY, "swapchain",
                      "Backbuffer allocation failed");
  }
  VkResult status =
      vkGetSwapchainImagesKHR(r->device, r->swapchain, &count, images);
  if (status != VK_SUCCESS) {
    free((void *)images);
    return mt_vk_error("vkGetSwapchainImagesKHR", status);
  }
  r->count = count;
  for (uint32_t i = 0; i < count; ++i)
    r->buffers[i].image = images[i];
  free((void *)images);
  const VkSemaphoreCreateInfo semaphore = {
      .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
  for (uint32_t i = 0; i < count; ++i) {
    MtBackbuffer *b = &r->buffers[i];
    const VkImageViewCreateInfo view = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = b->image,
        .viewType = VK_IMAGE_VIEW_TYPE_2D,
        .format = r->format,
        .subresourceRange = color_range};
    MT_VK_TRY(vkCreateImageView(r->device, &view, NULL, &b->view));
    // Sunumun beklediği semafor ancak aynı görüntü yeniden alınınca
    // kullanılabilir.
    MT_VK_TRY(vkCreateSemaphore(r->device, &semaphore, NULL, &b->ready));
  }
  return MT_SUCCESS;
}

static MtResult rebuild(MtRenderer *r, VkExtent2D extent) {
  VkSurfaceCapabilitiesKHR caps;
  MT_VK_TRY(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(r->physical, r->surface,
                                                      &caps));
  if (caps.currentExtent.width != UINT32_MAX)
    extent = caps.currentExtent;
  else {
    extent.width = SDL_clamp(extent.width, caps.minImageExtent.width,
                             caps.maxImageExtent.width);
    extent.height = SDL_clamp(extent.height, caps.minImageExtent.height,
                              caps.maxImageExtent.height);
  }
  if (!extent.width || !extent.height) {
    r->rebuild = true;
    return MT_SUCCESS;
  }
  VkSurfaceFormatKHR format = {0};
  MtResult result = surface_format(r, &format);
  if (result != MT_SUCCESS)
    return result;
  VkPresentModeKHR present_mode = VK_PRESENT_MODE_FIFO_KHR;
  result = mt_vk_select_present_mode(r, &present_mode);
  if (result != MT_SUCCESS)
    return result;
  uint32_t count = caps.minImageCount + 1;
  if (caps.maxImageCount && count > caps.maxImageCount)
    count = caps.maxImageCount;
  VkCompositeAlphaFlagsKHR alpha = caps.supportedCompositeAlpha;
  VkFormatProperties source, destination;
  vkGetPhysicalDeviceFormatProperties(r->physical, VK_FORMAT_R8G8B8A8_SRGB,
                                      &source);
  vkGetPhysicalDeviceFormatProperties(r->physical, format.format, &destination);
  r->supports_capture =
      (caps.supportedUsageFlags &
       (VkImageUsageFlags)VK_IMAGE_USAGE_TRANSFER_SRC_BIT) != 0;
  r->supports_blit = (caps.supportedUsageFlags &
                      (VkImageUsageFlags)VK_IMAGE_USAGE_TRANSFER_DST_BIT) &&
                     (source.optimalTilingFeatures &
                      (VkFormatFeatureFlags)VK_FORMAT_FEATURE_BLIT_SRC_BIT) &&
                     (destination.optimalTilingFeatures &
                      (VkFormatFeatureFlags)VK_FORMAT_FEATURE_BLIT_DST_BIT);
  VkImageUsageFlags usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
  if (r->supports_capture)
    usage |= (VkImageUsageFlags)VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
  if (r->supports_blit)
    usage |= (VkImageUsageFlags)VK_IMAGE_USAGE_TRANSFER_DST_BIT;
  const VkSwapchainCreateInfoKHR create = {
      .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
      .surface = r->surface,
      .minImageCount = count,
      .imageFormat = format.format,
      .imageColorSpace = format.colorSpace,
      .imageExtent = extent,
      .imageArrayLayers = 1,
      .imageUsage = usage,
      .imageSharingMode = VK_SHARING_MODE_EXCLUSIVE,
      .preTransform = caps.currentTransform,
      .compositeAlpha = (VkCompositeAlphaFlagBitsKHR)(alpha & (~alpha + 1u)),
      .presentMode = present_mode,
      .clipped = VK_FALSE};
  MT_VK_TRY(vkDeviceWaitIdle(r->device));
  mt_vk_drop_swapchain(r);
  VkSwapchainKHR chain = VK_NULL_HANDLE;
  VkResult status = vkCreateSwapchainKHR(r->device, &create, NULL, &chain);
  if (status == VK_ERROR_OUT_OF_DATE_KHR) {
    r->rebuild = true;
    return MT_SUCCESS;
  }
  if (status == VK_ERROR_INITIALIZATION_FAILED) {
    VkPhysicalDeviceProperties properties;
    vkGetPhysicalDeviceProperties(r->physical, &properties);
    char message[512];
    SDL_snprintf(message, sizeof(message),
                 "%s (%s): swapchain initialization failed (VkResult %d). "
                 "Check GPU and display driver compatibility.",
                 properties.deviceName, SDL_GetCurrentVideoDriver(),
                 (int)status);
    return MT_VK_FAIL(MT_ERROR_UNSUPPORTED, "vkCreateSwapchainKHR", message);
  }
  if (status != VK_SUCCESS)
    return mt_vk_error("vkCreateSwapchainKHR", status);
  r->swapchain = chain;
  r->extent = extent;
  r->format = format.format;
  r->depth_format = VK_FORMAT_D32_SFLOAT;
  const VkImageCreateInfo depth_ci = {
      .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
      .imageType = VK_IMAGE_TYPE_2D,
      .format = r->depth_format,
      .extent = {extent.width, extent.height, 1},
      .mipLevels = 1,
      .arrayLayers = 1,
      .samples = VK_SAMPLE_COUNT_1_BIT,
      .tiling = VK_IMAGE_TILING_OPTIMAL,
      .usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
      .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED};
  result = mt_vk_alloc_image(r, &depth_ci, &r->depth_image, &r->depth_alloc);
  if (result != MT_SUCCESS)
    return result;
  const VkImageViewCreateInfo depth_vi = {
      .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
      .image = r->depth_image,
      .viewType = VK_IMAGE_VIEW_TYPE_2D,
      .format = r->depth_format,
      .subresourceRange = depth_range};
  MT_VK_TRY(vkCreateImageView(r->device, &depth_vi, NULL, &r->depth_view));
  result = backbuffers(r);
  if (result == MT_SUCCESS) {
    r->stats.width = extent.width;
    r->stats.height = extent.height;
    r->rebuild = false;
  }
  return result;
}

typedef struct {
  VkImageLayout layout;
  VkPipelineStageFlags2 stage;
  VkAccessFlags2 access;
} ImageUse;

static const ImageUse discard = {VK_IMAGE_LAYOUT_UNDEFINED,
                                 VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, 0};
static const ImageUse color = {VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                               VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                               VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT |
                                   VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT};
static const ImageUse sample = {VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                                VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                                VK_ACCESS_2_SHADER_SAMPLED_READ_BIT};
static const ImageUse source_use = {VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                                    VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                                    VK_ACCESS_2_TRANSFER_READ_BIT};
static const ImageUse target_use = {VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                                    VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                                    VK_ACCESS_2_TRANSFER_WRITE_BIT};
/* Synchronization2 layout transition to PRESENT_SRC_KHR must target a real
 * destination execution stage (ALL_COMMANDS, access 0) so the layout
 * transition write chains into vkQueueSubmit's semaphore signal before
 * vkQueuePresentKHR (avoids SYNC-HAZARD-PRESENT-AFTER-WRITE). */
static const ImageUse display = {VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
                                 VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, 0};

static void transition(MtRenderer *r, VkImage image, ImageUse from,
                       ImageUse to) {
  const VkImageMemoryBarrier2 barrier = {
      .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
      .srcStageMask = from.stage,
      .srcAccessMask = from.access,
      .dstStageMask = to.stage,
      .dstAccessMask = to.access,
      .oldLayout = from.layout,
      .newLayout = to.layout,
      .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
      .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
      .image = image,
      .subresourceRange = color_range};
  const VkDependencyInfo info = {.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
                                 .imageMemoryBarrierCount = 1,
                                 .pImageMemoryBarriers = &barrier};
  vkCmdPipelineBarrier2(r->command, &info);
}

static MtResult ensure_post_scene(MtRenderer *r) {
  if (r->post_scene.image && r->post_scene.size.width == r->extent.width &&
      r->post_scene.size.height == r->extent.height &&
      r->post_scene_format == r->format)
    return MT_SUCCESS;
  mt_vk_drop_post_scene(r);
  const VkImageCreateInfo info = {
      .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
      .imageType = VK_IMAGE_TYPE_2D,
      .format = r->format,
      .extent = {r->extent.width, r->extent.height, 1},
      .mipLevels = 1,
      .arrayLayers = 1,
      .samples = VK_SAMPLE_COUNT_1_BIT,
      .tiling = VK_IMAGE_TILING_OPTIMAL,
      .usage = (VkImageUsageFlags)VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
               (VkImageUsageFlags)VK_IMAGE_USAGE_SAMPLED_BIT |
               (VkImageUsageFlags)VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
               (VkImageUsageFlags)VK_IMAGE_USAGE_TRANSFER_DST_BIT};
  MtResult alloc_res = mt_vk_alloc_image(r, &info, &r->post_scene.image,
                                         &r->post_scene.allocation);
  if (alloc_res != MT_SUCCESS)
    return alloc_res;
  r->post_scene.size = r->extent;
  r->post_scene.format = r->format;
  r->post_scene.mip_levels = 1U;
  r->post_scene.view_level_count = 1U;
  const VkImageViewCreateInfo view = {
      .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
      .image = r->post_scene.image,
      .viewType = VK_IMAGE_VIEW_TYPE_2D,
      .format = r->format,
      .subresourceRange = color_range};
  MT_VK_TRY(vkCreateImageView(r->device, &view, NULL, &r->post_scene.view));
  MtResult desc = mt_vk_ensure_descriptor(r, &r->post_scene, false);
  if (desc != MT_SUCCESS) {
    mt_vk_drop_post_scene(r);
    return desc;
  }
  r->post_scene_format = r->format;
  return MT_SUCCESS;
}

static MtResult record(MtRenderer *r, MtBackbuffer *b, MtColor clear) {
  const bool post_active = mt_vk_post_active(r);
  const VkImage scene_image = post_active ? r->post_scene.image : b->image;
  const VkImageView scene_view = post_active ? r->post_scene.view : b->view;
  MT_VK_TRY(vkResetCommandBuffer(r->command, 0));
  const VkCommandBufferBeginInfo begin = {
      .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
      .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
  MT_VK_TRY(vkBeginCommandBuffer(r->command, &begin));
  const MtGpuTexture *bg = r->queued.background;
  if (bg) {
    transition(r, scene_image, discard, target_use);
    transition(r, bg->image, sample, source_use);
    const VkImageSubresourceLayers layer = {
        .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .layerCount = 1};
    const VkImageBlit blit = {
        .srcSubresource = layer,
        .dstSubresource = layer,
        .srcOffsets[1] = {(int32_t)bg->size.width, (int32_t)bg->size.height, 1},
        .dstOffsets[1] = {(int32_t)r->extent.width, (int32_t)r->extent.height,
                          1}};
    vkCmdBlitImage(r->command, bg->image, source_use.layout, scene_image,
                   target_use.layout, 1, &blit, VK_FILTER_NEAREST);
    transition(r, bg->image, source_use, sample);
    transition(r, scene_image, target_use, color);
  } else {
    transition(r, scene_image, discard, color);
  }
  const VkImageMemoryBarrier2 depth_barrier = {
      .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
      .srcStageMask = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT |
                      VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT,
      .srcAccessMask = 0,
      .dstStageMask = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT |
                      VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT,
      .dstAccessMask = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT |
                       VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
      .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
      .newLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
      .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
      .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
      .image = r->depth_image,
      .subresourceRange = depth_range};
  const VkDependencyInfo depth_dep = {.sType =
                                          VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
                                      .imageMemoryBarrierCount = 1,
                                      .pImageMemoryBarriers = &depth_barrier};
  vkCmdPipelineBarrier2(r->command, &depth_dep);
  const VkRenderingAttachmentInfo attachment = {
      .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
      .imageView = scene_view,
      .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
      .loadOp = bg ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_CLEAR,
      .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
      .clearValue.color.float32 = {clear.r, clear.g, clear.b, clear.a}};
  const VkRenderingAttachmentInfo depth_att = {
      .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
      .imageView = r->depth_view,
      .imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
      .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
      .storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
      .clearValue.depthStencil = {1.0F, 0}};
  const VkRenderingInfo info = {.sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
                                .renderArea.extent = r->extent,
                                .layerCount = 1,
                                .colorAttachmentCount = 1,
                                .pColorAttachments = &attachment,
                                .pDepthAttachment = &depth_att};
  vkCmdBeginRendering(r->command, &info);
  const VkViewport viewport = {.width = (float)r->extent.width,
                               .height = (float)r->extent.height,
                               .maxDepth = 1};
  vkCmdSetViewport(r->command, 0, 1, &viewport);
  vkCmdSetScissor(r->command, 0, 1, &info.renderArea);
  r->stats.draw_calls = 0;
  if (r->effect_enabled) {
    vkCmdBindPipeline(r->command, VK_PIPELINE_BIND_POINT_GRAPHICS, r->effect);
    vkCmdDraw(r->command, 3, 1, 0, 0);
    r->stats.draw_calls++;
  }
  mt_vk_record_sprites(r);
  vkCmdEndRendering(r->command);
  if (post_active) {
    transition(r, r->post_scene.image, color, sample);
    transition(r, b->image, discard, color);
    const VkRenderingAttachmentInfo post_att = {
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = b->view,
        .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        .loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE};
    const VkRenderingInfo post_info = {.sType =
                                           VK_STRUCTURE_TYPE_RENDERING_INFO,
                                       .renderArea.extent = r->extent,
                                       .layerCount = 1,
                                       .colorAttachmentCount = 1,
                                       .pColorAttachments = &post_att};
    vkCmdBeginRendering(r->command, &post_info);
    vkCmdSetViewport(r->command, 0, 1, &viewport);
    vkCmdSetScissor(r->command, 0, 1, &post_info.renderArea);
    mt_vk_record_post(r);
    vkCmdEndRendering(r->command);
  }
  if (r->capturing) {
    transition(r, b->image, color, source_use);
    const VkBufferImageCopy copy = {
        .imageSubresource = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                             .layerCount = 1},
        .imageExtent = {r->extent.width, r->extent.height, 1}};
    vkCmdCopyImageToBuffer(r->command, b->image, source_use.layout,
                           r->readback.buffer, 1, &copy);
    transition(r, b->image, source_use, display);
  } else {
    transition(r, b->image, color, display);
  }
  MT_VK_TRY(vkEndCommandBuffer(r->command));
  return MT_SUCCESS;
}

static MtResult draw(MtRenderer *r, MtColor clear) {
  int width = 0, height = 0;
  if (!SDL_GetWindowSizeInPixels(r->window->handle, &width, &height))
    return MT_VK_FAIL(MT_ERROR_INTERNAL, "extent", SDL_GetError());
  if (width <= 0 || height <= 0 || mt_window_minimized(r->window)) {
    r->rebuild = true;
    return MT_SUCCESS;
  }
  MtResult waited = mt_renderer_wait(r);
  if (waited != MT_SUCCESS)
    return waited;
  if (r->rebuild || r->extent.width != (uint32_t)width ||
      r->extent.height != (uint32_t)height) {
    MtResult result =
        rebuild(r, (VkExtent2D){(uint32_t)width, (uint32_t)height});
    if (result != MT_SUCCESS || r->rebuild)
      return result;
  }
  if (r->queued.background && !r->supports_blit)
    return MT_VK_FAIL(MT_ERROR_UNSUPPORTED, "background",
                      "Surface does not support blitting");
  if (r->capturing) {
    if (!r->supports_capture)
      return MT_VK_FAIL(MT_ERROR_UNSUPPORTED, "capture",
                        "Surface cannot be copied");
    VkDeviceSize size = (VkDeviceSize)r->extent.width * r->extent.height * 4;
    if (size != r->readback.size) {
      mt_vk_free_buffer(r, &r->readback);
      MtResult allocation =
          mt_vk_buffer(r, size, VK_BUFFER_USAGE_TRANSFER_DST_BIT, &r->readback);
      if (allocation != MT_SUCCESS)
        return allocation;
    }
  }
  MtResult effect = mt_vk_prepare_effect(r);
  if (effect != MT_SUCCESS)
    return effect;
  MtResult sprites = mt_vk_prepare_sprites(r);
  if (sprites != MT_SUCCESS)
    return sprites;
  if (mt_vk_post_active(r)) {
    MtResult post_scene = ensure_post_scene(r);
    if (post_scene != MT_SUCCESS)
      return post_scene;
    MtResult post = mt_vk_prepare_post(r);
    if (post != MT_SUCCESS)
      return post;
  }
  uint32_t index = 0;
  VkResult status = vkAcquireNextImageKHR(r->device, r->swapchain, 100000000,
                                          r->acquired, VK_NULL_HANDLE, &index);
  if (status == VK_TIMEOUT || status == VK_NOT_READY)
    return MT_SUCCESS;
  if (status == VK_ERROR_OUT_OF_DATE_KHR) {
    r->rebuild = true;
    return MT_SUCCESS;
  }
  if (status == VK_SUBOPTIMAL_KHR)
    r->rebuild = true;
  else if (status != VK_SUCCESS)
    return mt_vk_error("vkAcquireNextImageKHR", status);
  if (!r->buffers || index >= r->count)
    return MT_VK_FAIL(MT_ERROR_INTERNAL, "acquire",
                      "Invalid swapchain image index");
  MtBackbuffer *b = &r->buffers[index];
  MtResult result = record(r, b, clear);
  if (result != MT_SUCCESS)
    return result;
  const VkPipelineStageFlags wait = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;
  const VkSubmitInfo submit = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
                               .waitSemaphoreCount = 1,
                               .pWaitSemaphores = &r->acquired,
                               .pWaitDstStageMask = &wait,
                               .commandBufferCount = 1,
                               .pCommandBuffers = &r->command,
                               .signalSemaphoreCount = 1,
                               .pSignalSemaphores = &b->ready};
  // Atlanan karede bekleyeni kilitlememek için çiti yalnızca gönderirken
  // sıfırla.
  MT_VK_TRY(vkResetFences(r->device, 1, &r->fence));
  MT_VK_TRY(vkQueueSubmit(r->queue, 1, &submit, r->fence));
  MtFrame recycled = r->submitted;
  r->submitted = r->queued;
  r->queued = recycled;
  const VkPresentInfoKHR present = {.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
                                    .waitSemaphoreCount = 1,
                                    .pWaitSemaphores = &b->ready,
                                    .swapchainCount = 1,
                                    .pSwapchains = &r->swapchain,
                                    .pImageIndices = &index};
  status = vkQueuePresentKHR(r->queue, &present);
  if (status == VK_SUBOPTIMAL_KHR || status == VK_ERROR_OUT_OF_DATE_KHR)
    r->rebuild = true;
  else if (status != VK_SUCCESS)
    return mt_vk_error("vkQueuePresentKHR", status);
  if (status != VK_ERROR_OUT_OF_DATE_KHR) {
    ++r->stats.frames;
    if (r->draw_budget > 0u && r->stats.draw_calls > r->draw_budget) {
      ++r->draw_budget_exceeded;
      char msg[128];
      SDL_snprintf(msg, sizeof(msg), "Draw call budget exceeded: %u > %u",
                   r->stats.draw_calls, r->draw_budget);
      MT_LOG(NULL, MT_LOG_WARN, "vulkan", "draw_budget", msg);
    }
  }
  return MT_SUCCESS;
}

MtResult mt_renderer_present(MtRenderer *r, MtColor clear) {
  if (!r || r->active_target ||
      !(clear.r >= 0 && clear.r <= 1 && clear.g >= 0 && clear.g <= 1 &&
        clear.b >= 0 && clear.b <= 1 && clear.a >= 0 && clear.a <= 1))
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "present",
                      "Invalid renderer, active target or clear color");
  if (r->failed)
    return MT_VK_FAIL(MT_ERROR_INTERNAL, "present",
                      "Renderer needs recreation");
  MtResult result = draw(r, clear);
  mt_renderer_cancel(r);
  r->failed = result != MT_SUCCESS;
  return result;
}
