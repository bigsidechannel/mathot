#ifndef MT_VULKAN_INTERNAL_H
#define MT_VULKAN_INTERNAL_H
#include <mathot/renderer.h>
#include "../../platform/window.h"
#include <vulkan/vulkan.h>
#include <SDL3/SDL_vulkan.h>
#include <stdlib.h>
#include <vk_mem_alloc.h>

typedef struct {
  VkImage image;
  VkImageView view;
  VkSemaphore ready;
} MtBackbuffer;

typedef struct MtGpuTexture {
  MtTexture handle;
  unsigned references;
  VkImage image;
  VkImageView view;
  VmaAllocation allocation;
  VkExtent2D size;
  struct MtGpuTexture *next;
} MtGpuTexture;

typedef struct {
  MtGpuTexture *background;
} MtFrame;

typedef struct {
  VkBuffer buffer;
  VmaAllocation allocation;
  VkDeviceSize size;
} MtGpuBuffer;

struct MtRenderer {
  VmaAllocator allocator;
  MtGpuTexture *textures;
  MtFrame queued, submitted;
  MtGpuBuffer readback;
  bool capturing;
  bool supports_capture;
  bool supports_blit;
  MtWindow *window;
  VkInstance instance;
  VkSurfaceKHR surface;
  VkPhysicalDevice physical;
  uint32_t family;
  VkDevice device;
  VkQueue queue;
  VkCommandPool pool;
  VkCommandBuffer command;
  VkFence fence;
  VkSemaphore acquired;
  VkSwapchainKHR swapchain;
  VkFormat format;
  VkExtent2D extent;
  MtBackbuffer *buffers;
  uint32_t count;
  bool rebuild;
  bool failed;
  MtFrameStats stats;
};

MtResult mt_vk_buffer(MtRenderer *r, VkDeviceSize size,
                      VkBufferUsageFlags usage, MtGpuBuffer *out);
void mt_vk_free_buffer(MtRenderer *r, MtGpuBuffer *buffer);
void mt_vk_free_textures(MtRenderer *r);
MtGpuTexture *mt_vk_texture(MtRenderer *r, MtTexture texture);
void mt_vk_unref(MtRenderer *r, MtGpuTexture *item);
void mt_vk_frame_release(MtRenderer *r, MtFrame *frame);
MtResult mt_vk_error(const char *operation, VkResult result);
typedef struct {
  uint32_t version;
  bool rendering, sync, present;
} MtCapabilities;
const char *mt_vk_missing(MtCapabilities caps);
void mt_vk_drop_swapchain(MtRenderer *r);

#define MT_VK_TRY(call)                                                        \
  do {                                                                         \
    VkResult mt_status = (call);                                               \
    if (mt_status != VK_SUCCESS)                                               \
      return mt_vk_error(#call, mt_status);                                    \
  } while (0)
#define MT_VK_FAIL(code, op, msg) MT_FAIL(NULL, code, "vulkan", op, msg)
#endif
