#include "internal.h"
#include <string.h>

static bool find_memory_type(const VkPhysicalDeviceMemoryProperties *props,
                             uint32_t type_bits, VkMemoryPropertyFlags required,
                             VkMemoryPropertyFlags preferred,
                             uint32_t *out_index, bool *out_coherent) {
  if (!props || !out_index || !out_coherent)
    return false;
  uint32_t fallback = UINT32_MAX;
  bool fallback_coherent = false;
  for (uint32_t i = 0; i < props->memoryTypeCount; ++i) {
    if ((type_bits & (1U << i)) == 0U)
      continue;
    const VkMemoryPropertyFlags flags = props->memoryTypes[i].propertyFlags;
    if ((flags & required) != required)
      continue;
    const bool coherent = (flags & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) != 0U;
    if ((flags & preferred) == preferred) {
      *out_index = i;
      *out_coherent = coherent;
      return true;
    }
    if (fallback == UINT32_MAX) {
      fallback = i;
      fallback_coherent = coherent;
    }
  }
  if (fallback != UINT32_MAX) {
    *out_index = fallback;
    *out_coherent = fallback_coherent;
    return true;
  }
  return false;
}

void mt_vk_alloc_init(MtRenderer *r) {
  if (!r || !r->physical)
    return;
  vkGetPhysicalDeviceMemoryProperties(r->physical, &r->mem_props);
  r->allocator_ready = true;
}

MtResult mt_vk_alloc_buffer(MtRenderer *r, const VkBufferCreateInfo *ci,
                            bool host_visible, bool host_cached,
                            bool persistent_map, VkBuffer *out_buffer,
                            MtVkAlloc *out_alloc) {
  if (!r || !ci || !out_buffer || !out_alloc)
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "alloc_buffer",
                      "Invalid arguments");
  *out_buffer = VK_NULL_HANDLE;
  *out_alloc = (MtVkAlloc){0};

  VkBuffer buf = VK_NULL_HANDLE;
  MT_VK_TRY(vkCreateBuffer(r->device, ci, NULL, &buf));

  VkMemoryRequirements req = {0};
  vkGetBufferMemoryRequirements(r->device, buf, &req);

  const VkMemoryPropertyFlags required =
      host_visible ? VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT
                   : VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
  VkMemoryPropertyFlags preferred = required;
  if (host_visible) {
    preferred |= VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    if (host_cached)
      preferred |= VK_MEMORY_PROPERTY_HOST_CACHED_BIT;
  }

  uint32_t mem_index = 0;
  bool coherent = false;
  if (!find_memory_type(&r->mem_props, req.memoryTypeBits, required, preferred,
                        &mem_index, &coherent)) {
    if (host_visible || !find_memory_type(&r->mem_props, req.memoryTypeBits, 0,
                                          0, &mem_index, &coherent)) {
      vkDestroyBuffer(r->device, buf, NULL);
      return MT_VK_FAIL(MT_ERROR_OUT_OF_MEMORY, "alloc_buffer",
                        "No compatible Vulkan buffer memory type");
    }
  }

  const VkMemoryAllocateInfo ai = {.sType =
                                       VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
                                   .allocationSize = req.size,
                                   .memoryTypeIndex = mem_index};
  VkDeviceMemory mem = VK_NULL_HANDLE;
  VkResult status = vkAllocateMemory(r->device, &ai, NULL, &mem);
  if (status != VK_SUCCESS) {
    vkDestroyBuffer(r->device, buf, NULL);
    return mt_vk_error("vkAllocateMemory", status);
  }
  status = vkBindBufferMemory(r->device, buf, mem, 0);
  if (status != VK_SUCCESS) {
    vkFreeMemory(r->device, mem, NULL);
    vkDestroyBuffer(r->device, buf, NULL);
    return mt_vk_error("vkBindBufferMemory", status);
  }

  void *mapped = NULL;
  if (host_visible && persistent_map) {
    status = vkMapMemory(r->device, mem, 0, req.size, 0, &mapped);
    if (status != VK_SUCCESS) {
      vkFreeMemory(r->device, mem, NULL);
      vkDestroyBuffer(r->device, buf, NULL);
      return mt_vk_error("vkMapMemory", status);
    }
  }

  *out_buffer = buf;
  *out_alloc = (MtVkAlloc){.memory = mem,
                           .size = req.size,
                           .mapped = mapped,
                           .host_coherent = coherent};
  return MT_SUCCESS;
}

void mt_vk_destroy_buffer(MtRenderer *r, VkBuffer buffer, MtVkAlloc *alloc) {
  if (!r || !r->device)
    return;
  if (alloc && alloc->memory) {
    if (alloc->mapped)
      vkUnmapMemory(r->device, alloc->memory);
    vkFreeMemory(r->device, alloc->memory, NULL);
    *alloc = (MtVkAlloc){0};
  }
  if (buffer)
    vkDestroyBuffer(r->device, buffer, NULL);
}

MtResult mt_vk_alloc_image(MtRenderer *r, const VkImageCreateInfo *ci,
                           VkImage *out_image, MtVkAlloc *out_alloc) {
  if (!r || !ci || !out_image || !out_alloc)
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "alloc_image",
                      "Invalid arguments");
  *out_image = VK_NULL_HANDLE;
  *out_alloc = (MtVkAlloc){0};

  VkImage img = VK_NULL_HANDLE;
  MT_VK_TRY(vkCreateImage(r->device, ci, NULL, &img));

  VkMemoryRequirements req = {0};
  vkGetImageMemoryRequirements(r->device, img, &req);

  uint32_t mem_index = 0;
  bool coherent = false;
  if (!find_memory_type(&r->mem_props, req.memoryTypeBits,
                        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
                        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &mem_index,
                        &coherent)) {
    if (!find_memory_type(&r->mem_props, req.memoryTypeBits, 0, 0, &mem_index,
                          &coherent)) {
      vkDestroyImage(r->device, img, NULL);
      return MT_VK_FAIL(MT_ERROR_OUT_OF_MEMORY, "alloc_image",
                        "No compatible Vulkan image memory type");
    }
  }

  const VkMemoryAllocateInfo ai = {.sType =
                                       VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
                                   .allocationSize = req.size,
                                   .memoryTypeIndex = mem_index};
  VkDeviceMemory mem = VK_NULL_HANDLE;
  VkResult status = vkAllocateMemory(r->device, &ai, NULL, &mem);
  if (status != VK_SUCCESS) {
    vkDestroyImage(r->device, img, NULL);
    return mt_vk_error("vkAllocateMemory", status);
  }
  status = vkBindImageMemory(r->device, img, mem, 0);
  if (status != VK_SUCCESS) {
    vkFreeMemory(r->device, mem, NULL);
    vkDestroyImage(r->device, img, NULL);
    return mt_vk_error("vkBindImageMemory", status);
  }

  *out_image = img;
  *out_alloc = (MtVkAlloc){.memory = mem,
                           .size = req.size,
                           .mapped = NULL,
                           .host_coherent = coherent};
  return MT_SUCCESS;
}

void mt_vk_destroy_image(MtRenderer *r, VkImage image, MtVkAlloc *alloc) {
  if (!r || !r->device)
    return;
  if (image)
    vkDestroyImage(r->device, image, NULL);
  if (alloc && alloc->memory) {
    if (alloc->mapped)
      vkUnmapMemory(r->device, alloc->memory);
    vkFreeMemory(r->device, alloc->memory, NULL);
    *alloc = (MtVkAlloc){0};
  }
}

MtResult mt_vk_alloc_flush(MtRenderer *r, const MtVkAlloc *alloc) {
  if (!r || !alloc || !alloc->memory)
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "alloc_flush",
                      "Invalid allocation");
  if (alloc->host_coherent)
    return MT_SUCCESS;
  const VkMappedMemoryRange range = {.sType =
                                         VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE,
                                     .memory = alloc->memory,
                                     .offset = 0,
                                     .size = VK_WHOLE_SIZE};
  MT_VK_TRY(vkFlushMappedMemoryRanges(r->device, 1, &range));
  return MT_SUCCESS;
}

MtResult mt_vk_alloc_write(MtRenderer *r, MtVkAlloc *alloc, const void *src,
                           VkDeviceSize size) {
  if (!r || !alloc || !alloc->memory || !src || size > alloc->size)
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "alloc_write",
                      "Invalid write arguments");
  void *dst = alloc->mapped;
  bool temp_map = false;
  if (!dst) {
    MT_VK_TRY(vkMapMemory(r->device, alloc->memory, 0, VK_WHOLE_SIZE, 0, &dst));
    temp_map = true;
  }
  memcpy(dst, src, (size_t)size);
  MtResult res = mt_vk_alloc_flush(r, alloc);
  if (temp_map)
    vkUnmapMemory(r->device, alloc->memory);
  return res;
}

MtResult mt_vk_alloc_read(MtRenderer *r, MtVkAlloc *alloc, void *dst,
                          VkDeviceSize size) {
  if (!r || !alloc || !alloc->memory || !dst || size > alloc->size)
    return MT_VK_FAIL(MT_ERROR_INVALID_ARGUMENT, "alloc_read",
                      "Invalid read arguments");
  void *src = alloc->mapped;
  bool temp_map = false;
  if (!src) {
    MT_VK_TRY(vkMapMemory(r->device, alloc->memory, 0, VK_WHOLE_SIZE, 0, &src));
    temp_map = true;
  }
  if (!alloc->host_coherent) {
    const VkMappedMemoryRange range = {
        .sType = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE,
        .memory = alloc->memory,
        .offset = 0,
        .size = VK_WHOLE_SIZE};
    VkResult inv = vkInvalidateMappedMemoryRanges(r->device, 1, &range);
    if (inv != VK_SUCCESS) {
      if (temp_map)
        vkUnmapMemory(r->device, alloc->memory);
      return mt_vk_error("vkInvalidateMappedMemoryRanges", inv);
    }
  }
  memcpy(dst, src, (size_t)size);
  if (temp_map)
    vkUnmapMemory(r->device, alloc->memory);
  return MT_SUCCESS;
}
