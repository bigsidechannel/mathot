/** @file texture_mipmaps.c
 * @brief D16.2 Vulkan mip chain, layout barrier, VkImageView levelCount,
 *        1D/NPOT, color-space/alpha awareness, and unsupported format tests.
 */
#include "../src/renderer/vulkan/internal.h"
#include "check.h"
#include <string.h>

static uint8_t *alloc_solid(uint32_t w, uint32_t h, const uint8_t rgba[4]) {
  uint8_t *px = malloc((size_t)w * (size_t)h * 4U);
  CHECK(px != nullptr);
  for (size_t i = 0U; i < (size_t)w * (size_t)h; ++i)
    memcpy(px + i * 4U, rgba, 4U);
  return px;
}

static void render_and_present_sprite(MtRenderer *r, MtTexture tex) {
  const MtSprite sp = {
      .texture = tex,
      .center = {0.0f, 0.0f},
      .size = {48.0f, 48.0f},
      .tint = {1.0f, 1.0f, 1.0f, 1.0f},
  };
  CHECK(mt_renderer_sprites(r, (MtCamera2){.zoom = 1.0f}, &sp, 1U) ==
        MT_SUCCESS);
  CHECK(mt_renderer_present(r, (MtColor){0.0f, 0.0f, 0.0f, 1.0f}) ==
        MT_SUCCESS);
  CHECK(mt_renderer_wait(r) == MT_SUCCESS);
}

static VkFormat find_unsupported_format(MtRenderer *r) {
  static const VkFormat kCandidates[] = {
      VK_FORMAT_PVRTC1_2BPP_SRGB_BLOCK_IMG,
      VK_FORMAT_PVRTC2_4BPP_UNORM_BLOCK_IMG,
      VK_FORMAT_ASTC_12x12_SRGB_BLOCK,
      VK_FORMAT_R64G64B64A64_SFLOAT,
      VK_FORMAT_G16_B16_R16_3PLANE_420_UNORM,
      VK_FORMAT_R10X6G10X6B10X6A10X6_UNORM_4PACK16,
  };
  const VkFormatFeatureFlags required =
      (VkFormatFeatureFlags)VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT |
      (VkFormatFeatureFlags)VK_FORMAT_FEATURE_TRANSFER_DST_BIT;
  for (size_t i = 0U; i < sizeof(kCandidates) / sizeof(kCandidates[0]); ++i) {
    VkFormatProperties props = {0};
    vkGetPhysicalDeviceFormatProperties(r->physical, kCandidates[i], &props);
    if ((props.optimalTilingFeatures & required) != required)
      return kCandidates[i];
  }
  return VK_FORMAT_UNDEFINED;
}

static void check_mip_off_and_1d_npot(MtRenderer *r) {
  const uint8_t teal[4] = {40U, 200U, 180U, 255U};

  /* 1. mip_mode == OFF keeps exactly 1 level and view_level_count == 1. */
  uint8_t *px16 = alloc_solid(16U, 16U, teal);
  MtTexture off_tex = {0};
  CHECK(mt_texture_create_ex(r, (MtImage){16U, 16U, px16},
                             (MtTextureCreateOptions){
                                 .color_space = MT_TEX_COLOR_SRGB,
                                 .alpha_mode = MT_TEX_ALPHA_STRAIGHT,
                                 .mip_mode = MT_TEX_MIPS_OFF,
                             },
                             &off_tex) == MT_SUCCESS);
  MtTextureMipInfo info = {0};
  CHECK(mt_texture_get_mip_info(r, off_tex, &info));
  CHECK(info.width == 16U && info.height == 16U && info.mip_levels == 1U &&
        info.view_level_count == 1U && info.mip_mode == MT_TEX_MIPS_OFF &&
        info.mip_path == MT_TEX_MIP_PATH_SINGLE);
  MtImage bad_rb = {0};
  CHECK(mt_vk_readback_mip(r, off_tex, 1U, &bad_rb) ==
        MT_ERROR_INVALID_ARGUMENT);
  render_and_present_sprite(r, off_tex);
  CHECK(mt_texture_release(r, off_tex) == MT_SUCCESS);
  free(px16);

  /* 2. 1D (1x1, 1x16, 16x1) and odd/NPOT (3x5, 13x17, 35x35) full chains. */
  typedef struct {
    uint32_t w;
    uint32_t h;
    uint32_t expected_levels;
  } ShapeCase;
  static const ShapeCase kShapes[6] = {
      {1U, 1U, 1U}, {1U, 16U, 5U},  {16U, 1U, 5U},
      {3U, 5U, 3U}, {13U, 17U, 5U}, {35U, 35U, 6U},
  };
  for (size_t i = 0U; i < 6U; ++i) {
    const ShapeCase sc = kShapes[i];
    uint8_t *px = alloc_solid(sc.w, sc.h, teal);
    MtTexture tex = {0};
    CHECK(mt_texture_create_ex(r, (MtImage){sc.w, sc.h, px},
                               (MtTextureCreateOptions){
                                   .color_space = MT_TEX_COLOR_SRGB,
                                   .alpha_mode = MT_TEX_ALPHA_STRAIGHT,
                                   .mip_mode = MT_TEX_MIPS_ON,
                               },
                               &tex) == MT_SUCCESS);
    CHECK(mt_texture_get_mip_info(r, tex, &info));
    CHECK(info.width == sc.w && info.height == sc.h &&
          info.mip_levels == sc.expected_levels &&
          info.view_level_count == sc.expected_levels);
    if (sc.expected_levels == 1U)
      CHECK(info.mip_path == MT_TEX_MIP_PATH_SINGLE);
    else
      CHECK(info.mip_path == MT_TEX_MIP_PATH_GPU_BLIT ||
            info.mip_path == MT_TEX_MIP_PATH_CPU_FALLBACK);

    /* Verify every mip level layout + extent + GPU pixel contents. */
    for (uint32_t lv = 0U; lv < sc.expected_levels; ++lv) {
      const MtMipExtent want =
          mt_mipmap_level_extent((MtMipExtent){sc.w, sc.h}, lv);
      MtImage rb = {0};
      CHECK(mt_vk_readback_mip(r, tex, lv, &rb) == MT_SUCCESS);
      CHECK(rb.width == want.width && rb.height == want.height && rb.rgba);
      for (size_t p = 0U; p < (size_t)rb.width * (size_t)rb.height; ++p) {
        const uint8_t *c = rb.rgba + p * 4U;
        CHECK(c[0] >= 38U && c[0] <= 42U);
        CHECK(c[1] >= 198U && c[1] <= 202U);
        CHECK(c[2] >= 178U && c[2] <= 182U);
        CHECK(c[3] == 255U);
      }
      mt_image_free(&rb);
    }
    render_and_present_sprite(r, tex);
    CHECK(mt_texture_release(r, tex) == MT_SUCCESS);
    free(px);
  }
}

static void check_color_space_and_alpha_gpu(MtRenderer *r) {
  /* 3. sRGB vs Linear checkerboard on GPU (4x4 opaque -> GPU blit chain). */
  uint8_t checker[4 * 4 * 4];
  for (uint32_t y = 0U; y < 4U; ++y) {
    for (uint32_t x = 0U; x < 4U; ++x) {
      const uint8_t v = ((x + y) & 1U) == 0U ? 255U : 0U;
      uint8_t *p = checker + ((size_t)y * 4U + (size_t)x) * 4U;
      p[0] = v;
      p[1] = v;
      p[2] = v;
      p[3] = 255U;
    }
  }
  MtTexture srgb_tex = {0}, lin_tex = {0};
  CHECK(mt_texture_create_ex(r, (MtImage){4U, 4U, checker},
                             (MtTextureCreateOptions){
                                 .color_space = MT_TEX_COLOR_SRGB,
                                 .alpha_mode = MT_TEX_ALPHA_STRAIGHT,
                                 .mip_mode = MT_TEX_MIPS_ON,
                             },
                             &srgb_tex) == MT_SUCCESS);
  CHECK(mt_texture_create_ex(r, (MtImage){4U, 4U, checker},
                             (MtTextureCreateOptions){
                                 .color_space = MT_TEX_COLOR_LINEAR,
                                 .alpha_mode = MT_TEX_ALPHA_STRAIGHT,
                                 .mip_mode = MT_TEX_MIPS_ON,
                             },
                             &lin_tex) == MT_SUCCESS);

  MtTextureMipInfo si = {0}, li = {0};
  CHECK(mt_texture_get_mip_info(r, srgb_tex, &si) && si.mip_levels == 3U &&
        si.view_level_count == 3U && si.color_space == MT_TEX_COLOR_SRGB);
  CHECK(mt_texture_get_mip_info(r, lin_tex, &li) && li.mip_levels == 3U &&
        li.view_level_count == 3U && li.color_space == MT_TEX_COLOR_LINEAR);

  MtImage rb_srgb = {0}, rb_lin = {0};
  CHECK(mt_vk_readback_mip(r, srgb_tex, 1U, &rb_srgb) == MT_SUCCESS);
  CHECK(mt_vk_readback_mip(r, lin_tex, 1U, &rb_lin) == MT_SUCCESS);
  CHECK(rb_srgb.rgba[0] >= 184U && rb_srgb.rgba[0] <= 191U);
  CHECK(rb_lin.rgba[0] >= 125U && rb_lin.rgba[0] <= 130U);
  CHECK(rb_srgb.rgba[0] > rb_lin.rgba[0] + 50U);
  mt_image_free(&rb_srgb);
  mt_image_free(&rb_lin);
  render_and_present_sprite(r, srgb_tex);
  render_and_present_sprite(r, lin_tex);
  CHECK(mt_texture_release(r, srgb_tex) == MT_SUCCESS);
  CHECK(mt_texture_release(r, lin_tex) == MT_SUCCESS);

  /* 4. Straight alpha transparent edge (no dark halo) vs Premultiplied. */
  uint8_t edge[4 * 4 * 4];
  for (uint32_t y = 0U; y < 4U; ++y) {
    for (uint32_t x = 0U; x < 4U; ++x) {
      uint8_t *p = edge + ((size_t)y * 4U + (size_t)x) * 4U;
      if ((x & 1U) == 0U) {
        p[0] = 255U;
        p[1] = 255U;
        p[2] = 255U;
        p[3] = 255U;
      } else {
        p[0] = 0U;
        p[1] = 0U;
        p[2] = 0U;
        p[3] = 0U;
      }
    }
  }
  MtTexture straight_tex = {0}, premul_tex = {0};
  CHECK(mt_texture_create_ex(r, (MtImage){4U, 4U, edge},
                             (MtTextureCreateOptions){
                                 .color_space = MT_TEX_COLOR_SRGB,
                                 .alpha_mode = MT_TEX_ALPHA_STRAIGHT,
                                 .mip_mode = MT_TEX_MIPS_ON,
                             },
                             &straight_tex) == MT_SUCCESS);
  CHECK(mt_texture_create_ex(r, (MtImage){4U, 4U, edge},
                             (MtTextureCreateOptions){
                                 .color_space = MT_TEX_COLOR_LINEAR,
                                 .alpha_mode = MT_TEX_ALPHA_PREMULTIPLIED,
                                 .mip_mode = MT_TEX_MIPS_ON,
                             },
                             &premul_tex) == MT_SUCCESS);

  MtTextureMipInfo sti = {0}, pmi = {0};
  CHECK(mt_texture_get_mip_info(r, straight_tex, &sti) &&
        sti.mip_levels == 3U && sti.view_level_count == 3U &&
        sti.mip_path == MT_TEX_MIP_PATH_CPU_ALPHA_AWARE);
  CHECK(mt_texture_get_mip_info(r, premul_tex, &pmi) && pmi.mip_levels == 3U &&
        pmi.view_level_count == 3U &&
        (pmi.mip_path == MT_TEX_MIP_PATH_GPU_BLIT ||
         pmi.mip_path == MT_TEX_MIP_PATH_CPU_FALLBACK));

  MtImage rb_st = {0}, rb_pm = {0};
  CHECK(mt_vk_readback_mip(r, straight_tex, 2U, &rb_st) == MT_SUCCESS);
  CHECK(mt_vk_readback_mip(r, premul_tex, 2U, &rb_pm) == MT_SUCCESS);
  /* Straight alpha keeps pure white (255,255,255) at 50% alpha -> no halo! */
  CHECK(rb_st.rgba[0] == 255U && rb_st.rgba[1] == 255U &&
        rb_st.rgba[2] == 255U && rb_st.rgba[3] >= 126U &&
        rb_st.rgba[3] <= 130U);
  /* Premultiplied linear averages RGB and alpha identically (~128). */
  CHECK(rb_pm.rgba[0] >= 125U && rb_pm.rgba[0] <= 131U &&
        rb_pm.rgba[3] >= 125U && rb_pm.rgba[3] <= 131U);
  mt_image_free(&rb_st);
  mt_image_free(&rb_pm);
  render_and_present_sprite(r, straight_tex);
  render_and_present_sprite(r, premul_tex);
  CHECK(mt_texture_release(r, straight_tex) == MT_SUCCESS);
  CHECK(mt_texture_release(r, premul_tex) == MT_SUCCESS);
}

static void check_fallback_unsupported_and_reupload(MtRenderer *r) {
  const uint8_t gold[4] = {240U, 190U, 40U, 255U};
  const uint8_t green[4] = {20U, 220U, 60U, 255U};

  /* 5. Simulated format without linear blit -> safe CPU fallback full chain. */
  uint8_t *px35 = alloc_solid(35U, 35U, gold);
  MtTexture fb_tex = {0};
  CHECK(
      mt_vk_create_texture_spec(r, (MtImage){35U, 35U, px35},
                                (MtVkTextureSpec){
                                    .options =
                                        {
                                            .color_space = MT_TEX_COLOR_SRGB,
                                            .alpha_mode = MT_TEX_ALPHA_STRAIGHT,
                                            .mip_mode = MT_TEX_MIPS_ON,
                                        },
                                    .format_override = VK_FORMAT_UNDEFINED,
                                    .force_no_linear_blit = true,
                                },
                                &fb_tex) == MT_SUCCESS);
  MtTextureMipInfo fbi = {0};
  CHECK(mt_texture_get_mip_info(r, fb_tex, &fbi) && fbi.mip_levels == 6U &&
        fbi.view_level_count == 6U &&
        fbi.mip_path == MT_TEX_MIP_PATH_CPU_FALLBACK);
  MtImage rb_fb = {0};
  CHECK(mt_vk_readback_mip(r, fb_tex, 5U, &rb_fb) == MT_SUCCESS);
  CHECK(rb_fb.width == 1U && rb_fb.height == 1U && rb_fb.rgba[0] == 240U &&
        rb_fb.rgba[1] == 190U && rb_fb.rgba[2] == 40U && rb_fb.rgba[3] == 255U);
  mt_image_free(&rb_fb);
  render_and_present_sprite(r, fb_tex);
  CHECK(mt_texture_release(r, fb_tex) == MT_SUCCESS);
  free(px35);

  /* 6. Unsupported format & invalid options: clean error, sentinel preserved,
   *    zero VkImage/VkDeviceMemory leaks. */
  const VkFormat bad_fmt = find_unsupported_format(r);
  CHECK(bad_fmt != VK_FORMAT_UNDEFINED);
  const uint32_t live_before = r->tex_live;
  const MtGpuTexture *head_before = r->textures;
  const uint64_t destroyed_before = mt_renderer_stats(r).textures_destroyed;
  uint8_t px4[4 * 4 * 4];
  memset(px4, 255, sizeof px4);
  MtTexture sentinel = {.id = UINT64_C(0xDEADBEEF)};
  CHECK(
      mt_vk_create_texture_spec(r, (MtImage){4U, 4U, px4},
                                (MtVkTextureSpec){
                                    .options =
                                        {
                                            .color_space = MT_TEX_COLOR_SRGB,
                                            .alpha_mode = MT_TEX_ALPHA_STRAIGHT,
                                            .mip_mode = MT_TEX_MIPS_ON,
                                        },
                                    .format_override = bad_fmt,
                                    .force_no_linear_blit = false,
                                },
                                &sentinel) == MT_ERROR_UNSUPPORTED);
  CHECK(sentinel.id == UINT64_C(0xDEADBEEF));
  CHECK(r->tex_live == live_before && r->textures == head_before &&
        mt_renderer_stats(r).textures_destroyed == destroyed_before);

  /* Invalid options enum rejected cleanly. */
  CHECK(mt_texture_create_ex(r, (MtImage){4U, 4U, px4},
                             (MtTextureCreateOptions){
                                 .color_space = (MtTextureColorSpace)99U,
                                 .alpha_mode = MT_TEX_ALPHA_STRAIGHT,
                                 .mip_mode = MT_TEX_MIPS_ON,
                             },
                             &sentinel) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(sentinel.id == UINT64_C(0xDEADBEEF));
  CHECK(r->tex_live == live_before && r->textures == head_before);

  /* 7. Multi-mip texture re-upload preserves VkImage and updates all mips. */
  uint8_t *px_gold = alloc_solid(16U, 16U, gold);
  uint8_t *px_green = alloc_solid(16U, 16U, green);
  MtTexture reup = {0};
  CHECK(mt_texture_create_ex(r, (MtImage){16U, 16U, px_gold},
                             (MtTextureCreateOptions){
                                 .color_space = MT_TEX_COLOR_SRGB,
                                 .alpha_mode = MT_TEX_ALPHA_STRAIGHT,
                                 .mip_mode = MT_TEX_MIPS_ON,
                             },
                             &reup) == MT_SUCCESS);
  MtGpuTexture *item = mt_vk_texture(r, reup);
  CHECK(item != nullptr);
  const VkImage orig_img = item->image;
  CHECK(mt_vk_upload_image(r, (MtImage){16U, 16U, px_green}, item) ==
        MT_SUCCESS);
  CHECK(item->image == orig_img && item->mip_levels == 5U &&
        item->view_level_count == 5U);
  MtImage rb_re = {0};
  CHECK(mt_vk_readback_mip(r, reup, 4U, &rb_re) == MT_SUCCESS);
  CHECK(rb_re.width == 1U && rb_re.height == 1U && rb_re.rgba[0] <= 25U &&
        rb_re.rgba[1] >= 215U && rb_re.rgba[2] <= 65U);
  mt_image_free(&rb_re);
  CHECK(mt_texture_release(r, reup) == MT_SUCCESS);
  free(px_gold);
  free(px_green);
}

void test_texture_mipmaps(MtRenderer *r) {
  const uint64_t destroyed_before = mt_renderer_stats(r).textures_destroyed;
  const uint32_t live_before = r->tex_live;
  check_mip_off_and_1d_npot(r);
  check_color_space_and_alpha_gpu(r);
  check_fallback_unsupported_and_reupload(r);
  CHECK(mt_renderer_wait(r) == MT_SUCCESS);
  CHECK(r->tex_live == live_before);
  CHECK(mt_renderer_stats(r).textures_destroyed == destroyed_before + 13U);
  puts("VULKAN_MIPMAP_D162_OK off=1 shapes_1d_npot=6 srgb_linear=1 "
       "straight_premul=1 cpu_fallback=1 unsupported_rejected=1 reupload=1");
}
