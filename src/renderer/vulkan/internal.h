#ifndef MT_VULKAN_INTERNAL_H
#define MT_VULKAN_INTERNAL_H
#include <mathot/renderer.h>
#include "../mipmap.h"
#include "../renderer_hooks.h"
#include "../../platform/window.h"
#include <vulkan/vulkan.h>
#include <SDL3/SDL_vulkan.h>
#include <stdlib.h>

typedef struct {
  VkDeviceMemory memory;
  VkDeviceSize size;
  void *mapped;
  bool host_coherent;
} MtVkAlloc;

typedef struct {
  VkImage image;
  VkImageView view;
  VkSemaphore ready;
} MtBackbuffer;

typedef struct MtDescriptorChunk {
  VkDescriptorPool pool;
  uint32_t used;
  uint32_t capacity;
  struct MtDescriptorChunk *next;
} MtDescriptorChunk;

typedef struct MtGpuTexture {
  MtTexture handle;
  unsigned references;
  VkImage image;
  VkImageView view;
  MtVkAlloc allocation;
  VkExtent2D size;
  VkFormat format;
  uint32_t mip_levels;
  uint32_t view_level_count;
  MtTextureCreateOptions options;
  MtTextureMipPath mip_path;
  bool supports_linear_blit;
  bool supports_transfer_src;
  VkDescriptorSet descriptor;
  MtDescriptorChunk *descriptor_chunk;
  VkSampler bound_linear_sampler;
  VkDescriptorSet descriptor_nearest;
  MtDescriptorChunk *descriptor_nearest_chunk;
  VkSampler bound_nearest_sampler;
  bool is_render_target;
  VkImageLayout current_layout;
  struct MtGpuTexture *next;
} MtGpuTexture;

typedef struct {
  MtGpuTexture *texture;
  VkDescriptorSet descriptor;
  MtSprite sprite;
  MtCamera2 camera;
  MtVec2 uv_min;
  MtVec2 uv_max;
  bool nearest;
  MtBlendMode blend;
} MtSpriteJob;

typedef struct {
  MtGpuTexture *background;
  MtSpriteJob *jobs;
  uint32_t count, capacity;
} MtFrame;

typedef struct {
  VkBuffer buffer;
  MtVkAlloc allocation;
  VkDeviceSize size;
  void *mapped;
} MtGpuBuffer;

typedef struct {
  const uint32_t *data;
  size_t bytes;
} MtShaderCode;

typedef struct {
  VkPipelineLayout layout;
  const VkPipelineVertexInputStateCreateInfo *input;
  MtShaderCode vertex, fragment;
  bool blend;
  MtBlendMode blend_mode;
  VkFormat color_format;
  VkFormat depth_format;
  bool no_depth;
  bool cull_back;
  bool depth_test;
} MtPipelineSpec;

struct MtRenderer {
  VkPipelineLayout sprite_layout;
  VkPipeline sprite_pipelines[4];
  VkPipeline rt_sprite_pipelines[4];
  VkDescriptorSetLayout descriptor_layout;
  MtDescriptorChunk *descriptor_chunks;
  VkSampler linear_samplers[MT_MIP_MAX_LEVELS];
  VkSampler nearest_sampler;
  MtGpuBuffer instances;
  MtGpuTexture white_texture;
  VkPipelineLayout effect_layout;
  VkPipeline effect;
  MtPostProcess2 post_config;
  MtLighting2D lighting2d;
  VkPipelineLayout post_layout;
  VkPipeline post_pipeline;
  VkFormat post_format;
  uint32_t *post_custom_spirv;
  size_t post_custom_bytes;
  bool post_dirty;
  MtGpuTexture post_scene;
  VkFormat post_scene_format;
  MtGpuTexture *active_target;
  MtColor active_target_clear;
  MtRendererCleanup *cleanup_head;
  MtFrame target_frame;
  char *watch_path;
  void *watch_data;
  size_t watch_bytes;
  VkPhysicalDeviceMemoryProperties mem_props;
  bool allocator_ready;
  MtGpuTexture *textures;
  MtGpuTexture **tex_table;
  uint32_t tex_cap;
  uint32_t tex_live;
  MtFrame queued, submitted;
  MtGpuBuffer readback;
  MtWindow *window;
  VkInstance instance;
  VkSurfaceKHR surface;
  VkPhysicalDevice physical;
  VkDevice device;
  VkQueue queue;
  VkCommandPool pool;
  VkCommandBuffer command;
  VkFence fence;
  VkSemaphore acquired;
  VkSwapchainKHR swapchain;
  MtBackbuffer *buffers;
  VkImage depth_image;
  VkImageView depth_view;
  MtVkAlloc depth_alloc;
  VkFormat depth_format;
  MtFrameStats stats;
  unsigned draw_budget;
  uint64_t draw_budget_exceeded;
  uint64_t upload_wait_ns; // Yalnız GPU testlerinde ölçülür.
  VkFormat sprite_format;
  VkFormat effect_format;
  uint32_t family;
  VkFormat format;
  VkExtent2D extent;
  uint32_t count;
  bool unbatched;
  bool effect_enabled;
  bool watch_missing;
  bool capturing;
  bool supports_capture;
  bool supports_blit;
  bool rebuild;
  bool failed;
};

MtResult mt_vk_ensure_sprite_layout(MtRenderer *r);
MtResult mt_vk_ensure_descriptor(MtRenderer *r, MtGpuTexture *tex,
                                 bool nearest);
MtResult mt_vk_prepare_frame_sprites(MtRenderer *r, MtFrame *frame,
                                     VkExtent2D extent, bool offscreen);
void mt_vk_record_frame_sprites(MtRenderer *r, const MtFrame *frame,
                                bool offscreen);
MtResult mt_vk_prepare_sprites(MtRenderer *r);
void mt_vk_record_sprites(MtRenderer *r);
void mt_vk_drop_sprites(MtRenderer *r);
void mt_vk_release_descriptor(MtRenderer *r, MtGpuTexture *item);
MtResult mt_vk_pipeline(MtRenderer *r, const MtPipelineSpec *spec,
                        VkPipeline *out);
MtResult mt_vk_prepare_effect(MtRenderer *r);
void mt_vk_drop_effect(MtRenderer *r);
bool mt_vk_post_active(const MtRenderer *r);
MtResult mt_vk_prepare_post(MtRenderer *r);
void mt_vk_record_post(MtRenderer *r);
void mt_vk_drop_post_scene(MtRenderer *r);
void mt_vk_drop_post(MtRenderer *r);
MtResult mt_vk_buffer(MtRenderer *r, VkDeviceSize size,
                      VkBufferUsageFlags usage, MtGpuBuffer *out);
void mt_vk_alloc_init(MtRenderer *r);
MtResult mt_vk_alloc_buffer(MtRenderer *r, const VkBufferCreateInfo *ci,
                            bool host_visible, bool host_cached,
                            bool persistent_map, VkBuffer *out_buffer,
                            MtVkAlloc *out_alloc);
void mt_vk_destroy_buffer(MtRenderer *r, VkBuffer buffer, MtVkAlloc *alloc);
MtResult mt_vk_alloc_image(MtRenderer *r, const VkImageCreateInfo *ci,
                           VkImage *out_image, MtVkAlloc *out_alloc);
void mt_vk_destroy_image(MtRenderer *r, VkImage image, MtVkAlloc *alloc);
MtResult mt_vk_alloc_flush(MtRenderer *r, const MtVkAlloc *alloc);
MtResult mt_vk_alloc_write(MtRenderer *r, MtVkAlloc *alloc, const void *src,
                           VkDeviceSize size);
MtResult mt_vk_alloc_read(MtRenderer *r, MtVkAlloc *alloc, void *dst,
                          VkDeviceSize size);
void mt_vk_free_buffer(MtRenderer *r, MtGpuBuffer *buffer);
typedef struct {
  MtTextureCreateOptions options;
  VkFormat format_override;
  bool force_no_linear_blit;
} MtVkTextureSpec;

typedef struct {
  MtMipExtent base_extent;
  uint32_t mip_levels;
  MtTextureColorSpace color_space;
  const uint8_t *chain_rgba;
  size_t chain_bytes;
} MtVkRawMipChainSpec;

MtResult mt_vk_create_texture_spec(MtRenderer *r, MtImage image,
                                   MtVkTextureSpec spec, MtTexture *out);
MtResult mt_vk_upload_mip_chain_raw(MtRenderer *r,
                                    const MtVkRawMipChainSpec *spec,
                                    MtTexture *out);
MtResult mt_vk_readback_mip(MtRenderer *r, MtTexture texture,
                            uint32_t mip_level, MtImage *out);
void mt_vk_free_textures(MtRenderer *r);
MtResult mt_vk_upload_image(MtRenderer *r, MtImage image, MtGpuTexture *item);
MtGpuTexture *mt_vk_texture(MtRenderer *r, MtTexture texture);
void mt_vk_unref(MtRenderer *r, MtGpuTexture *item);
void mt_vk_frame_release(MtRenderer *r, MtFrame *frame);
MtResult mt_vk_error(const char *operation, VkResult result);
typedef struct {
  uint32_t version;
  bool rendering, sync, present;
} MtCapabilities;
const char *mt_vk_missing(MtCapabilities caps);
MtResult mt_vk_select_present_mode_from_list(MtVsyncMode mode,
                                             const VkPresentModeKHR *modes,
                                             uint32_t count,
                                             VkPresentModeKHR *out);
MtResult mt_vk_select_present_mode(MtRenderer *r, VkPresentModeKHR *out);
void mt_vk_drop_swapchain(MtRenderer *r);

#define MT_VK_TRY(call)                                                        \
  do {                                                                         \
    VkResult mt_status = (call);                                               \
    if (mt_status != VK_SUCCESS)                                               \
      return mt_vk_error(#call, mt_status);                                    \
  } while (0)
#define MT_VK_FAIL(code, op, msg) MT_FAIL(NULL, code, "vulkan", op, msg)
#endif
