#include "internal.h"

static const VkImageSubresourceRange color_range = {
    .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .levelCount = 1, .layerCount = 1};

void mt_vk_drop_swapchain(MtRenderer *r) {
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
  uint32_t count = caps.minImageCount + 1;
  if (caps.maxImageCount && count > caps.maxImageCount)
    count = caps.maxImageCount;
  VkCompositeAlphaFlagsKHR alpha = caps.supportedCompositeAlpha;
  const VkSwapchainCreateInfoKHR create = {
      .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
      .surface = r->surface,
      .minImageCount = count,
      .imageFormat = format.format,
      .imageColorSpace = format.colorSpace,
      .imageExtent = extent,
      .imageArrayLayers = 1,
      .imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
      .imageSharingMode = VK_SHARING_MODE_EXCLUSIVE,
      .preTransform = caps.currentTransform,
      .compositeAlpha = (VkCompositeAlphaFlagBitsKHR)(alpha & (~alpha + 1u)),
      .presentMode = VK_PRESENT_MODE_FIFO_KHR,
      .clipped = VK_TRUE};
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
  result = backbuffers(r);
  if (result == MT_SUCCESS) {
    r->stats.width = extent.width;
    r->stats.height = extent.height;
    r->rebuild = false;
  }
  return result;
}

static void transition(MtRenderer *r, VkImage image, bool present) {
  const VkPipelineStageFlags2 stage =
      VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
  const VkAccessFlags2 write = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
  const VkImageMemoryBarrier2 barrier = {
      .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
      .srcStageMask = stage,
      .srcAccessMask = present ? write : 0,
      .dstStageMask = present ? VK_PIPELINE_STAGE_2_NONE : stage,
      .dstAccessMask = present ? 0 : write,
      .oldLayout = present ? VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
                           : VK_IMAGE_LAYOUT_UNDEFINED,
      .newLayout = present ? VK_IMAGE_LAYOUT_PRESENT_SRC_KHR
                           : VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
      .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
      .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
      .image = image,
      .subresourceRange = color_range};
  const VkDependencyInfo info = {.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
                                 .imageMemoryBarrierCount = 1,
                                 .pImageMemoryBarriers = &barrier};
  vkCmdPipelineBarrier2(r->command, &info);
}

static MtResult record(MtRenderer *r, MtBackbuffer *b, MtColor clear) {
  MT_VK_TRY(vkResetCommandBuffer(r->command, 0));
  const VkCommandBufferBeginInfo begin = {
      .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
      .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
  MT_VK_TRY(vkBeginCommandBuffer(r->command, &begin));
  transition(r, b->image, false);
  const VkRenderingAttachmentInfo attachment = {
      .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
      .imageView = b->view,
      .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
      .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
      .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
      .clearValue.color.float32 = {clear.r, clear.g, clear.b, clear.a}};
  const VkRenderingInfo info = {.sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
                                .renderArea.extent = r->extent,
                                .layerCount = 1,
                                .colorAttachmentCount = 1,
                                .pColorAttachments = &attachment};
  vkCmdBeginRendering(r->command, &info);
  vkCmdEndRendering(r->command);
  transition(r, b->image, true);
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
  MT_VK_TRY(vkWaitForFences(r->device, 1, &r->fence, VK_TRUE, UINT64_MAX));
  if (r->rebuild || r->extent.width != (uint32_t)width ||
      r->extent.height != (uint32_t)height) {
    MtResult result =
        rebuild(r, (VkExtent2D){(uint32_t)width, (uint32_t)height});
    if (result != MT_SUCCESS || r->rebuild)
      return result;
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
  const VkPipelineStageFlags wait =
      VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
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
  if (status != VK_ERROR_OUT_OF_DATE_KHR)
    ++r->stats.frames;
  return MT_SUCCESS;
}

MtResult mt_renderer_present(MtRenderer *r, MtColor clear) {
  if (!r || !(clear.r >= 0 && clear.r <= 1 && clear.g >= 0 && clear.g <= 1 &&
              clear.b >= 0 && clear.b <= 1 && clear.a >= 0 && clear.a <= 1))
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "present",
                      "Invalid renderer or clear color");
  if (r->failed)
    return MT_VK_FAIL(MT_ERROR_INTERNAL, "present",
                      "Renderer needs recreation");
  MtResult result = draw(r, clear);
  r->failed = result != MT_SUCCESS;
  return result;
}
