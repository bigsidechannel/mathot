#include "internal.h"
#include <string.h>

MtResult mt_vk_error(const char *operation, VkResult result) {
  char message[96];
  SDL_snprintf(message, sizeof(message),
               "Vulkan operation failed (VkResult %d)", (int)result);
  return MT_VK_FAIL(MT_ERROR_INTERNAL, operation, message);
}

const char *mt_vk_missing(MtCapabilities caps) {
  if (caps.version < VK_API_VERSION_1_3)
    return "Vulkan 1.3 required";
  if (!caps.rendering)
    return "dynamicRendering required";
  if (!caps.sync)
    return "synchronization2 required";
  if (!caps.present)
    return "VK_KHR_swapchain and graphics queue with presentation support "
           "required";
  return NULL;
}

static bool presentation(MtRenderer *r, VkPhysicalDevice gpu,
                         uint32_t *family) {
  uint32_t count = 0;
  if (vkEnumerateDeviceExtensionProperties(gpu, NULL, &count, NULL) !=
          VK_SUCCESS ||
      !count)
    return false;
  VkExtensionProperties *extensions = calloc(count, sizeof(*extensions));
  if (!extensions)
    return false;
  bool swapchain = false;
  if (vkEnumerateDeviceExtensionProperties(gpu, NULL, &count, extensions) ==
      VK_SUCCESS) {
    for (uint32_t i = 0; i < count; ++i)
      if (strcmp(extensions[i].extensionName,
                 VK_KHR_SWAPCHAIN_EXTENSION_NAME) == 0)
        swapchain = true;
  }
  free(extensions);
  if (!swapchain)
    return false;

  vkGetPhysicalDeviceQueueFamilyProperties(gpu, &count, NULL);
  VkQueueFamilyProperties *families = calloc(count, sizeof(*families));
  if (!families)
    return false;
  vkGetPhysicalDeviceQueueFamilyProperties(gpu, &count, families);
  bool found = false;
  for (uint32_t i = 0; i < count; ++i) {
    VkBool32 supported = VK_FALSE;
    if ((families[i].queueFlags & (VkQueueFlags)VK_QUEUE_GRAPHICS_BIT) &&
        vkGetPhysicalDeviceSurfaceSupportKHR(gpu, i, r->surface, &supported) ==
            VK_SUCCESS &&
        supported) {
      *family = i;
      found = true;
      break;
    }
  }
  free(families);
  return found;
}

static MtResult choose_device(MtRenderer *r) {
  uint32_t count = 0;
  MT_VK_TRY(vkEnumeratePhysicalDevices(r->instance, &count, NULL));
  if (!count)
    return MT_VK_FAIL(MT_ERROR_UNSUPPORTED, "device",
                      "Vulkan 1.3 required, no physical device detected");
  VkPhysicalDevice *devices =
      (VkPhysicalDevice *)calloc(count, sizeof(*devices));
  if (!devices)
    return MT_VK_FAIL(MT_ERROR_OUT_OF_MEMORY, "device",
                      "Device list allocation failed");
  VkResult status = vkEnumeratePhysicalDevices(r->instance, &count, devices);
  if (status != VK_SUCCESS) {
    free((void *)devices);
    return mt_vk_error("vkEnumeratePhysicalDevices", status);
  }
  char detail[512] = "Vulkan 1.3 required, no suitable device";
  for (uint32_t i = 0; i < count; ++i) {
    VkPhysicalDeviceProperties properties;
    vkGetPhysicalDeviceProperties(devices[i], &properties);
    MtCapabilities caps = {.version = properties.apiVersion};
    if (caps.version >= VK_API_VERSION_1_3) {
      VkPhysicalDeviceVulkan13Features f13 = {
          .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES};
      VkPhysicalDeviceFeatures2 features = {
          .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &f13};
      vkGetPhysicalDeviceFeatures2(devices[i], &features);
      caps.rendering = f13.dynamicRendering;
      caps.sync = f13.synchronization2;
      caps.present = presentation(r, devices[i], &r->family);
    }
    const char *reason = mt_vk_missing(caps);
    SDL_snprintf(
        detail, sizeof(detail), "%s | Vulkan %u.%u.%u | %s",
        properties.deviceName, VK_API_VERSION_MAJOR(caps.version),
        VK_API_VERSION_MINOR(caps.version), VK_API_VERSION_PATCH(caps.version),
        reason ? reason : "dynamicRendering, synchronization2, presentation");
    if (!reason) {
      r->physical = devices[i];
      MT_LOG(NULL, MT_LOG_INFO, "vulkan", "device", detail);
      break;
    }
    if (i + 1 < count)
      MT_LOG(NULL, MT_LOG_WARN, "vulkan", "device", detail);
  }
  free((void *)devices);
  if (!r->physical)
    return MT_VK_FAIL(MT_ERROR_UNSUPPORTED, "device", detail);
  return MT_SUCCESS;
}

static MtResult initialize(MtRenderer *r) {
  uint32_t version = 0;
  MT_VK_TRY(vkEnumerateInstanceVersion(&version));
  if (version < VK_API_VERSION_1_3) {
    char message[100];
    SDL_snprintf(message, sizeof(message),
                 "Vulkan 1.3 loader required, found %u.%u",
                 VK_API_VERSION_MAJOR(version), VK_API_VERSION_MINOR(version));
    return MT_VK_FAIL(MT_ERROR_UNSUPPORTED, "instance", message);
  }
  Uint32 extension_count = 0;
  const char *const *extensions =
      SDL_Vulkan_GetInstanceExtensions(&extension_count);
  if (!extensions)
    return MT_VK_FAIL(MT_ERROR_UNSUPPORTED, "extensions", SDL_GetError());
  const VkApplicationInfo app = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
                                 .pEngineName = "mathot",
                                 .apiVersion = VK_API_VERSION_1_3};
  const VkInstanceCreateInfo instance = {
      .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
      .pApplicationInfo = &app,
      .enabledExtensionCount = extension_count,
      .ppEnabledExtensionNames = extensions};
  MT_VK_TRY(vkCreateInstance(&instance, NULL, &r->instance));
  if (!SDL_Vulkan_CreateSurface(r->window->handle, r->instance, NULL,
                                &r->surface))
    return MT_VK_FAIL(MT_ERROR_UNSUPPORTED, "surface", SDL_GetError());
  MtResult result = choose_device(r);
  if (result != MT_SUCCESS)
    return result;
  VkPresentModeKHR present_mode = VK_PRESENT_MODE_FIFO_KHR;
  result = mt_vk_select_present_mode(r, &present_mode);
  if (result != MT_SUCCESS)
    return result;

  const float priority = 1.0f;
  const VkDeviceQueueCreateInfo queue = {
      .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
      .queueFamilyIndex = r->family,
      .queueCount = 1,
      .pQueuePriorities = &priority};
  const char *extension = VK_KHR_SWAPCHAIN_EXTENSION_NAME;
  const VkPhysicalDeviceVulkan13Features f13 = {
      .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
      .dynamicRendering = VK_TRUE,
      .synchronization2 = VK_TRUE};
  const VkDeviceCreateInfo device = {.sType =
                                         VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
                                     .pNext = &f13,
                                     .queueCreateInfoCount = 1,
                                     .pQueueCreateInfos = &queue,
                                     .enabledExtensionCount = 1,
                                     .ppEnabledExtensionNames = &extension};
  MT_VK_TRY(vkCreateDevice(r->physical, &device, NULL, &r->device));
  mt_vk_alloc_init(r);
  vkGetDeviceQueue(r->device, r->family, 0, &r->queue);
  const VkCommandPoolCreateInfo pool = {
      .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
      .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
      .queueFamilyIndex = r->family};
  MT_VK_TRY(vkCreateCommandPool(r->device, &pool, NULL, &r->pool));
  const VkCommandBufferAllocateInfo command = {
      .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
      .commandPool = r->pool,
      .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
      .commandBufferCount = 1};
  MT_VK_TRY(vkAllocateCommandBuffers(r->device, &command, &r->command));
  const VkFenceCreateInfo fence = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
                                   .flags = VK_FENCE_CREATE_SIGNALED_BIT};
  MT_VK_TRY(vkCreateFence(r->device, &fence, NULL, &r->fence));
  const VkSemaphoreCreateInfo semaphore = {
      .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
  MT_VK_TRY(vkCreateSemaphore(r->device, &semaphore, NULL, &r->acquired));
  return MT_SUCCESS;
}

MtResult mt_renderer_create(MtWindow *window, MtRenderer **out) {
  if (!window || !out)
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "create",
                      "Missing window or output");
  MtRenderer *r = calloc(1, sizeof(*r));
  if (!r)
    return MT_VK_FAIL(MT_ERROR_OUT_OF_MEMORY, "create",
                      "Renderer allocation failed");
  r->window = window;
  MtResult result = initialize(r);
  if (result != MT_SUCCESS) {
    mt_renderer_destroy(r);
    return result;
  }
  *out = r;
  return MT_SUCCESS;
}

void mt_renderer_hook_attach(MtRenderer *renderer, MtRendererCleanup *node) {
  if (!renderer || !node || !node->fn)
    return;
  node->prev = NULL;
  node->next = renderer->cleanup_head;
  if (renderer->cleanup_head)
    renderer->cleanup_head->prev = node;
  renderer->cleanup_head = node;
}

void mt_renderer_hook_detach(MtRenderer *renderer, MtRendererCleanup *node) {
  if (!renderer || !node)
    return;
  if (node->prev)
    node->prev->next = node->next;
  else if (renderer->cleanup_head == node)
    renderer->cleanup_head = node->next;
  if (node->next)
    node->next->prev = node->prev;
  node->prev = NULL;
  node->next = NULL;
}

void mt_renderer_destroy(MtRenderer *r) {
  if (!r)
    return;
  if (r->device) {
    vkDeviceWaitIdle(r->device);
    while (r->cleanup_head) {
      MtRendererCleanup *node = r->cleanup_head;
      mt_renderer_hook_detach(r, node);
      node->fn(r, node->ctx);
    }
    mt_vk_drop_effect(r);
    mt_vk_drop_post(r);
    if (r->allocator_ready) {
      mt_vk_free_textures(r);
      mt_vk_free_buffer(r, &r->readback);
    }
    mt_vk_drop_sprites(r);
    mt_vk_drop_swapchain(r);
    r->allocator_ready = false;
    vkDestroySemaphore(r->device, r->acquired, NULL);
    vkDestroyFence(r->device, r->fence, NULL);
    vkDestroyCommandPool(r->device, r->pool, NULL);
    vkDestroyDevice(r->device, NULL);
  }
  if (r->surface)
    SDL_Vulkan_DestroySurface(r->instance, r->surface, NULL);
  if (r->instance)
    vkDestroyInstance(r->instance, NULL);
  free(r);
}

MtFrameStats mt_renderer_stats(const MtRenderer *renderer) {
  return renderer ? renderer->stats : (MtFrameStats){0};
}
