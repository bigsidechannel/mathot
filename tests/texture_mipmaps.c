/** @file texture_mipmaps.c
 * @brief D16.2 / D16.3 Vulkan mip chain, layout barrier, VkImageView
 *        levelCount, 1D/NPOT, color-space/alpha awareness, unsupported format,
 *        trilinear sampling, and real maxLod binding tests.
 */
#include "../src/renderer/atlas_pad.h"
#include "../src/renderer/vulkan/internal.h"
#include "check.h"
#include <SDL3/SDL_timer.h>
#include <inttypes.h>
#include <math.h>
#include <stdio.h>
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
      VK_FORMAT_R64G64B64A64_SFLOAT,   VK_FORMAT_R64G64B64_SFLOAT,
      VK_FORMAT_R64G64_SFLOAT,         VK_FORMAT_R64_SFLOAT,
      VK_FORMAT_ASTC_12x12_SRGB_BLOCK, VK_FORMAT_ETC2_R8G8B8_SRGB_BLOCK,
      VK_FORMAT_EAC_R11_UNORM_BLOCK,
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

static void capture_sprite_pixel(MtRenderer *r, MtTexture tex, MtVec2 center,
                                 float size_px, MtFilterMode filter,
                                 uint8_t out_rgba[4]) {
  const MtSpriteRegion reg = {
      .texture = tex,
      .center = center,
      .size = {size_px, size_px},
      .uv_min = {0.0f, 0.0f},
      .uv_max = {1.0f, 1.0f},
      .tint = {1.0f, 1.0f, 1.0f, 1.0f},
      .screen_space = true,
      .filter = filter,
      .blend = MT_BLEND_ALPHA,
  };
  CHECK(mt_renderer_sprite_regions(r, (MtCamera2){.zoom = 1.0f}, &reg, 1U) ==
        MT_SUCCESS);
  MtImage cap = {0};
  CHECK(mt_renderer_capture(r, (MtColor){0.0f, 0.0f, 0.0f, 1.0f}, &cap) ==
        MT_SUCCESS);
  CHECK(cap.rgba && cap.width >= 320U && cap.height >= 200U);
  const size_t idx = ((size_t)100U * cap.width + 160U) * 4U;
  for (size_t c = 0U; c < 4U; ++c)
    out_rgba[c] = cap.rgba[idx + c];
  mt_image_free(&cap);
}

static void check_sampler_lod_binding(MtRenderer *r) {
  const uint8_t teal[4] = {40U, 200U, 180U, 255U};
  uint8_t *px1 = alloc_solid(1U, 1U, teal);
  uint8_t *px4 = alloc_solid(4U, 4U, teal);
  uint8_t *px16 = alloc_solid(16U, 16U, teal);
  uint8_t *px32 = alloc_solid(32U, 32U, teal);
  uint8_t *px35 = alloc_solid(35U, 35U, teal);

  const MtTextureCreateOptions mips_on = {
      .color_space = MT_TEX_COLOR_SRGB,
      .alpha_mode = MT_TEX_ALPHA_STRAIGHT,
      .mip_mode = MT_TEX_MIPS_ON,
  };
  const MtTextureCreateOptions mips_off = {
      .color_space = MT_TEX_COLOR_SRGB,
      .alpha_mode = MT_TEX_ALPHA_STRAIGHT,
      .mip_mode = MT_TEX_MIPS_OFF,
  };

  MtTexture tex_legacy = {0}, tex_1x1 = {0}, tex_off = {0};
  MtTexture tex_4x4 = {0}, tex_16a = {0}, tex_16b = {0}, tex_35 = {0};
  CHECK(mt_texture_create(r, (MtImage){16U, 16U, px16}, &tex_legacy) ==
        MT_SUCCESS);
  CHECK(mt_texture_create_ex(r, (MtImage){1U, 1U, px1}, mips_on, &tex_1x1) ==
        MT_SUCCESS);
  CHECK(mt_texture_create_ex(r, (MtImage){32U, 32U, px32}, mips_off,
                             &tex_off) == MT_SUCCESS);
  CHECK(mt_texture_create_ex(r, (MtImage){4U, 4U, px4}, mips_on, &tex_4x4) ==
        MT_SUCCESS);
  CHECK(mt_texture_create_ex(r, (MtImage){16U, 16U, px16}, mips_on, &tex_16a) ==
        MT_SUCCESS);
  CHECK(mt_texture_create_ex(r, (MtImage){16U, 16U, px16}, mips_on, &tex_16b) ==
        MT_SUCCESS);
  CHECK(mt_texture_create_ex(r, (MtImage){35U, 35U, px35}, mips_on, &tex_35) ==
        MT_SUCCESS);

  MtRenderTarget rt = {0};
  CHECK(mt_render_target_create(r, 16U, 16U, &rt) == MT_SUCCESS);
  const MtTexture rt_tex = mt_render_target_texture(r, rt);
  CHECK(rt_tex.id != 0U);

  const MtTexture all[8] = {tex_legacy, tex_1x1, tex_off, rt_tex,
                            tex_4x4,    tex_16a, tex_16b, tex_35};
  const uint32_t expected_max_lod[8] = {0U, 0U, 0U, 0U, 2U, 4U, 4U, 5U};

  /* Bind both linear/trilinear and nearest descriptors via real draw calls. */
  MtSpriteRegion regs[16] = {0};
  for (size_t i = 0U; i < 8U; ++i) {
    MtTextureMipInfo mi = {0};
    CHECK(mt_texture_get_mip_info(r, all[i], &mi));
    CHECK(mi.view_level_count == mi.mip_levels);
    CHECK(mi.linear_sampler.linear_filter);
    CHECK(mi.linear_sampler.trilinear == (expected_max_lod[i] > 0U));
    CHECK(mi.linear_sampler.max_lod_level == expected_max_lod[i]);
    CHECK(mi.linear_sampler.min_lod == 0.0f &&
          mi.linear_sampler.max_lod == (float)expected_max_lod[i]);
    CHECK(!mi.nearest_sampler.linear_filter && !mi.nearest_sampler.trilinear &&
          mi.nearest_sampler.max_lod_level == 0U &&
          mi.nearest_sampler.min_lod == 0.0f &&
          mi.nearest_sampler.max_lod == 0.0f);

    regs[i * 2U] = (MtSpriteRegion){
        .texture = all[i],
        .center = {20.0f + (float)i * 24.0f, 40.0f},
        .size = {16.0f, 16.0f},
        .uv_min = {0.0f, 0.0f},
        .uv_max = {1.0f, 1.0f},
        .tint = {1.0f, 1.0f, 1.0f, 1.0f},
        .screen_space = true,
        .filter = MT_FILTER_LINEAR,
        .blend = MT_BLEND_ALPHA,
    };
    regs[i * 2U + 1U] = regs[i * 2U];
    regs[i * 2U + 1U].center.y = 80.0f;
    regs[i * 2U + 1U].filter = MT_FILTER_NEAREST;
  }
  CHECK(mt_renderer_sprite_regions(r, (MtCamera2){.zoom = 1.0f}, regs, 16U) ==
        MT_SUCCESS);
  CHECK(mt_renderer_present(r, (MtColor){0.0f, 0.0f, 0.0f, 1.0f}) ==
        MT_SUCCESS);
  CHECK(mt_renderer_wait(r) == MT_SUCCESS);

  /* Verify exact VkSampler cache binding and handle reuse/separation. */
  CHECK(r->nearest_sampler != VK_NULL_HANDLE);
  for (size_t i = 0U; i < 8U; ++i) {
    const MtGpuTexture *gt = mt_vk_texture(r, all[i]);
    CHECK(gt != nullptr);
    const VkSampler want_lin = r->linear_samplers[expected_max_lod[i]];
    CHECK(want_lin != VK_NULL_HANDLE);
    CHECK(gt->bound_linear_sampler == want_lin);
    CHECK(gt->bound_nearest_sampler == r->nearest_sampler);
    CHECK(gt->bound_linear_sampler != gt->bound_nearest_sampler);
  }
  CHECK(r->linear_samplers[0] != r->linear_samplers[2]);
  CHECK(r->linear_samplers[2] != r->linear_samplers[4]);
  CHECK(r->linear_samplers[4] != r->linear_samplers[5]);
  CHECK(mt_vk_texture(r, tex_16a)->bound_linear_sampler ==
        mt_vk_texture(r, tex_16b)->bound_linear_sampler);

  CHECK(mt_render_target_release(r, rt) == MT_SUCCESS);
  CHECK(mt_texture_release(r, tex_legacy) == MT_SUCCESS);
  CHECK(mt_texture_release(r, tex_1x1) == MT_SUCCESS);
  CHECK(mt_texture_release(r, tex_off) == MT_SUCCESS);
  CHECK(mt_texture_release(r, tex_4x4) == MT_SUCCESS);
  CHECK(mt_texture_release(r, tex_16a) == MT_SUCCESS);
  CHECK(mt_texture_release(r, tex_16b) == MT_SUCCESS);
  CHECK(mt_texture_release(r, tex_35) == MT_SUCCESS);
  free(px1);
  free(px4);
  free(px16);
  free(px32);
  free(px35);
}

static void check_color_coded_trilinear_and_lod(MtRenderer *r) {
  /* Build a 64x64 7-level linear texture where each mip level has a distinct
   * solid color so GPU minification directly proves mip level selection and
   * trilinear interpolation between adjacent levels. */
  static const uint8_t kLevelColors[7][4] = {
      {255U, 0U, 0U, 255U},     /* L0 (64x64): Red */
      {0U, 255U, 0U, 255U},     /* L1 (32x32): Green */
      {0U, 0U, 255U, 255U},     /* L2 (16x16): Blue */
      {255U, 255U, 0U, 255U},   /* L3 (8x8):   Yellow */
      {0U, 255U, 255U, 255U},   /* L4 (4x4):   Cyan */
      {255U, 0U, 255U, 255U},   /* L5 (2x2):   Magenta */
      {255U, 255U, 255U, 255U}, /* L6 (1x1):   White */
  };
  const MtMipExtent base = {64U, 64U};
  size_t chain_bytes = 0U;
  CHECK(mt_mipmap_chain_bytes(base, 7U, &chain_bytes));
  uint8_t *chain = malloc(chain_bytes);
  CHECK(chain != nullptr);
  size_t off = 0U;
  for (uint32_t lv = 0U; lv < 7U; ++lv) {
    const MtMipExtent ext = mt_mipmap_level_extent(base, lv);
    const size_t pixels = (size_t)ext.width * (size_t)ext.height;
    for (size_t p = 0U; p < pixels; ++p) {
      for (size_t c = 0U; c < 4U; ++c)
        chain[off + p * 4U + c] = kLevelColors[lv][c];
    }
    off += pixels * 4U;
  }
  CHECK(off == chain_bytes);

  /* Negative raw mip upload guards preserve sentinel handle. */
  MtTexture sentinel = {.id = UINT64_C(0xCAFEBABE)};
  CHECK(mt_vk_upload_mip_chain_raw(r,
                                   &(MtVkRawMipChainSpec){
                                       .base_extent = base,
                                       .mip_levels = 4U,
                                       .color_space = MT_TEX_COLOR_LINEAR,
                                       .chain_rgba = chain,
                                       .chain_bytes = chain_bytes,
                                   },
                                   &sentinel) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_vk_upload_mip_chain_raw(r,
                                   &(MtVkRawMipChainSpec){
                                       .base_extent = base,
                                       .mip_levels = 7U,
                                       .color_space = MT_TEX_COLOR_LINEAR,
                                       .chain_rgba = chain,
                                       .chain_bytes = chain_bytes - 4U,
                                   },
                                   &sentinel) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(sentinel.id == UINT64_C(0xCAFEBABE));

  MtTexture mip_tex = {0};
  CHECK(mt_vk_upload_mip_chain_raw(r,
                                   &(MtVkRawMipChainSpec){
                                       .base_extent = base,
                                       .mip_levels = 7U,
                                       .color_space = MT_TEX_COLOR_LINEAR,
                                       .chain_rgba = chain,
                                       .chain_bytes = chain_bytes,
                                   },
                                   &mip_tex) == MT_SUCCESS);
  MtTexture single_tex = {0};
  CHECK(mt_texture_create_ex(r, (MtImage){64U, 64U, chain},
                             (MtTextureCreateOptions){
                                 .color_space = MT_TEX_COLOR_LINEAR,
                                 .alpha_mode = MT_TEX_ALPHA_STRAIGHT,
                                 .mip_mode = MT_TEX_MIPS_OFF,
                             },
                             &single_tex) == MT_SUCCESS);

  uint8_t px[4] = {0};
  const MtVec2 even_c = {160.0f, 100.0f};
  const MtVec2 odd_c = {160.5f, 100.5f};

  /* Integer LODs: 100% -> L0 Red, 50% -> L1 Green, 25% -> L2 Blue,
   * 12.5% -> L3 Yellow, 6.25% -> L4 Cyan, 3.125% -> L5 Magenta,
   * 1.56% (maxLod = 6.0) -> L6 White. */
  capture_sprite_pixel(r, mip_tex, even_c, 64.0f, MT_FILTER_LINEAR, px);
  CHECK(px[0] >= 245U && px[1] <= 10U && px[2] <= 10U);
  capture_sprite_pixel(r, mip_tex, even_c, 32.0f, MT_FILTER_LINEAR, px);
  CHECK(px[0] <= 10U && px[1] >= 245U && px[2] <= 10U);
  capture_sprite_pixel(r, mip_tex, even_c, 16.0f, MT_FILTER_LINEAR, px);
  CHECK(px[0] <= 10U && px[1] <= 10U && px[2] >= 245U);
  capture_sprite_pixel(r, mip_tex, even_c, 8.0f, MT_FILTER_LINEAR, px);
  CHECK(px[0] >= 245U && px[1] >= 245U && px[2] <= 10U);
  capture_sprite_pixel(r, mip_tex, even_c, 4.0f, MT_FILTER_LINEAR, px);
  CHECK(px[0] <= 10U && px[1] >= 245U && px[2] >= 245U);
  capture_sprite_pixel(r, mip_tex, even_c, 2.0f, MT_FILTER_LINEAR, px);
  CHECK(px[0] >= 245U && px[1] <= 10U && px[2] >= 245U);
  capture_sprite_pixel(r, mip_tex, odd_c, 1.0f, MT_FILTER_LINEAR, px);
  CHECK(px[0] >= 245U && px[1] >= 245U && px[2] >= 245U);

  /* Fractional LODs prove TRUE trilinear (VK_SAMPLER_MIPMAP_MODE_LINEAR):
   * 45px -> LOD ~0.51 blends L0 Red + L1 Green (both R and G strongly lit);
   * 22px -> LOD ~1.54 blends L1 Green + L2 Blue (both G and B strongly lit). */
  capture_sprite_pixel(r, mip_tex, odd_c, 45.0f, MT_FILTER_LINEAR, px);
  CHECK(px[0] >= 120U && px[1] >= 120U && px[2] <= 10U);
  capture_sprite_pixel(r, mip_tex, even_c, 22.0f, MT_FILTER_LINEAR, px);
  CHECK(px[0] <= 10U && px[1] >= 120U && px[2] >= 120U);

  /* Pixel Art / MT_FILTER_NEAREST stays locked to L0 Red even on multi-mip. */
  capture_sprite_pixel(r, mip_tex, even_c, 32.0f, MT_FILTER_NEAREST, px);
  CHECK(px[0] >= 245U && px[1] <= 10U && px[2] <= 10U);
  capture_sprite_pixel(r, mip_tex, even_c, 16.0f, MT_FILTER_NEAREST, px);
  CHECK(px[0] >= 245U && px[1] <= 10U && px[2] <= 10U);
  capture_sprite_pixel(r, mip_tex, even_c, 2.0f, MT_FILTER_NEAREST, px);
  CHECK(px[0] >= 245U && px[1] <= 10U && px[2] <= 10U);

  /* Single-level texture (mipLevels == 1, maxLod == 0.0f) stays safely at L0
   * Red at 50%, 25%, and extreme 1x1 minification with zero validation errors.
   */
  capture_sprite_pixel(r, single_tex, even_c, 32.0f, MT_FILTER_LINEAR, px);
  CHECK(px[0] >= 245U && px[1] <= 10U && px[2] <= 10U);
  capture_sprite_pixel(r, single_tex, even_c, 16.0f, MT_FILTER_LINEAR, px);
  CHECK(px[0] >= 245U && px[1] <= 10U && px[2] <= 10U);
  capture_sprite_pixel(r, single_tex, odd_c, 1.0f, MT_FILTER_LINEAR, px);
  CHECK(px[0] >= 245U && px[1] <= 10U && px[2] <= 10U);

  CHECK(mt_texture_release(r, mip_tex) == MT_SUCCESS);
  CHECK(mt_texture_release(r, single_tex) == MT_SUCCESS);
  free(chain);
}

static void check_real_checkerboard_minification(MtRenderer *r) {
  /* Real 64x64 1px sRGB checkerboard: compare MT_TEX_MIPS_ON (trilinear) vs
   * MT_TEX_MIPS_OFF (single-level) at 25% scale (16x16) across subpixel shift.
   */
  uint8_t *checker = malloc(64U * 64U * 4U);
  CHECK(checker != nullptr);
  for (uint32_t y = 0U; y < 64U; ++y) {
    for (uint32_t x = 0U; x < 64U; ++x) {
      const uint8_t v = ((x + y) & 1U) == 0U ? 255U : 0U;
      uint8_t *p = checker + ((size_t)y * 64U + (size_t)x) * 4U;
      p[0] = v;
      p[1] = v;
      p[2] = v;
      p[3] = 255U;
    }
  }
  MtTexture smooth_tex = {0}, single_tex = {0};
  CHECK(mt_texture_create_ex(r, (MtImage){64U, 64U, checker},
                             (MtTextureCreateOptions){
                                 .color_space = MT_TEX_COLOR_SRGB,
                                 .alpha_mode = MT_TEX_ALPHA_STRAIGHT,
                                 .mip_mode = MT_TEX_MIPS_ON,
                             },
                             &smooth_tex) == MT_SUCCESS);
  CHECK(mt_texture_create_ex(r, (MtImage){64U, 64U, checker},
                             (MtTextureCreateOptions){
                                 .color_space = MT_TEX_COLOR_SRGB,
                                 .alpha_mode = MT_TEX_ALPHA_STRAIGHT,
                                 .mip_mode = MT_TEX_MIPS_OFF,
                             },
                             &single_tex) == MT_SUCCESS);

  /* At 25% (16x16 -> 4 texels/px), shifting sprite center by 0.25 px moves
   * texel sample centers from odd+odd (even sum = white 255) to even+odd
   * (odd sum = black 0) on level 0, whereas trilinear mips remain stable gray.
   */
  const MtVec2 shift_a = {160.125f, 100.125f};
  const MtVec2 shift_b = {160.375f, 100.125f};
  uint8_t trilin_a[4] = {0}, trilin_b[4] = {0};
  uint8_t single_a[4] = {0}, single_b[4] = {0};
  uint8_t near_a[4] = {0}, near_b[4] = {0};

  capture_sprite_pixel(r, smooth_tex, shift_a, 16.0f, MT_FILTER_LINEAR,
                       trilin_a);
  capture_sprite_pixel(r, smooth_tex, shift_b, 16.0f, MT_FILTER_LINEAR,
                       trilin_b);
  capture_sprite_pixel(r, single_tex, shift_a, 16.0f, MT_FILTER_LINEAR,
                       single_a);
  capture_sprite_pixel(r, single_tex, shift_b, 16.0f, MT_FILTER_LINEAR,
                       single_b);
  capture_sprite_pixel(r, smooth_tex, shift_a, 16.0f, MT_FILTER_NEAREST,
                       near_a);
  capture_sprite_pixel(r, smooth_tex, shift_b, 16.0f, MT_FILTER_NEAREST,
                       near_b);

  /* Trilinear multi-mip stays uniform linear-light sRGB gray (~188) on both
   * phases with negligible shimmer. */
  CHECK(trilin_a[0] >= 175U && trilin_a[0] <= 200U);
  CHECK(trilin_b[0] >= 175U && trilin_b[0] <= 200U);
  const unsigned trilin_diff = trilin_a[0] >= trilin_b[0]
                                   ? (unsigned)(trilin_a[0] - trilin_b[0])
                                   : (unsigned)(trilin_b[0] - trilin_a[0]);
  CHECK(trilin_diff <= 8U);

  /* Single-level (L0 only) and MT_FILTER_NEAREST sample L0 texels directly:
   * shift_a hits white (>=245), shift_b hits black (<=10). */
  CHECK(single_a[0] >= 245U && single_b[0] <= 10U);
  CHECK(near_a[0] >= 245U && near_b[0] <= 10U);

  CHECK(mt_texture_release(r, smooth_tex) == MT_SUCCESS);
  CHECK(mt_texture_release(r, single_tex) == MT_SUCCESS);
  free(checker);
}

static void capture_region_image(MtRenderer *r, MtSpriteRegion reg,
                                 MtColor clear, MtImage *out) {
  CHECK(mt_renderer_sprite_regions(r, (MtCamera2){.zoom = 1.0f}, &reg, 1U) ==
        MT_SUCCESS);
  CHECK(mt_renderer_capture(r, clear, out) == MT_SUCCESS);
  CHECK(out->rgba && out->width >= 320U && out->height >= 200U);
}

static void check_atlas_pad_and_no_dark_halo_gpu(MtRenderer *r) {
  /* 1. Neighbor-bleed test on tightly packed 64x32 atlas (left 32x32 Red,
   *    right 32x32 Blue, 0 spacing): padded/extruded atlas must show ZERO blue
   *    bleed on the Red frame's right edge at 100%, 58%, 50%, and 25% scale. */
  uint8_t *raw_atlas = calloc(64U * 32U * 4U, 1U);
  CHECK(raw_atlas != nullptr);
  for (uint32_t y = 0U; y < 32U; ++y) {
    for (uint32_t x = 0U; x < 64U; ++x) {
      uint8_t *p = raw_atlas + ((size_t)y * 64U + x) * 4U;
      p[0] = x < 32U ? 255U : 0U;
      p[2] = x >= 32U ? 255U : 0U;
      p[3] = 255U;
    }
  }
  const MtAtlasCellRect cells[2] = {{0U, 0U, 32U, 32U}, {32U, 0U, 32U, 32U}};
  const MtAtlasPadSpec pad_spec = {
      .pad_px = MT_ATLAS_DEFAULT_PAD_PX,
      .align_px = 0U,
      .max_sheet_dim = MT_ATLAS_DEFAULT_MAX_DIM,
      .color_space = MT_TEX_COLOR_SRGB,
      .alpha_mode = MT_TEX_ALPHA_STRAIGHT,
  };
  MtAtlasPlacedCell placed[2] = {0};
  MtAtlasPadLayout pad_layout = {0};
  CHECK(mt_atlas_pad_plan(cells, 2U, (MtMipExtent){64U, 32U}, pad_spec, placed,
                          &pad_layout));
  uint8_t *pad_atlas = calloc(pad_layout.sheet_bytes, 1U);
  CHECK(pad_atlas != nullptr);
  CHECK(mt_atlas_pad_build_rgba8(
      &(MtAtlasPadBuildSpec){
          .src_rgba = raw_atlas,
          .src_extent = {64U, 32U},
          .cells = cells,
          .placed = placed,
          .cell_count = 2U,
          .spec = pad_spec,
          .layout = pad_layout,
      },
      pad_atlas, pad_layout.sheet_bytes));

  const MtTextureCreateOptions smooth_opts = {
      .color_space = MT_TEX_COLOR_SRGB,
      .alpha_mode = MT_TEX_ALPHA_STRAIGHT,
      .mip_mode = MT_TEX_MIPS_ON,
  };
  MtTexture raw_tex = {0}, pad_tex = {0};
  CHECK(mt_texture_create_ex(r, (MtImage){64U, 32U, raw_atlas}, smooth_opts,
                             &raw_tex) == MT_SUCCESS);
  CHECK(mt_texture_create_ex(
            r, (MtImage){pad_layout.sheet_w, pad_layout.sheet_h, pad_atlas},
            smooth_opts, &pad_tex) == MT_SUCCESS);

  /* Render Red frame at 58% (18.56px), 50% (16px), and 25% (8px) with both
   * left and right subpixel shifts (159.75 pulls rightmost pixel center 0.25
   * texels past the last Red texel center into the neighbor border). */
  static const float kScales[3] = {18.56f, 16.0f, 8.0f};
  static const float kCentersX[2] = {159.75f, 160.25f};
  for (size_t si = 0U; si < 3U; ++si) {
    const float sz = kScales[si];
    for (size_t ci = 0U; ci < 2U; ++ci) {
      MtImage cap_pad = {0};
      capture_region_image(r,
                           (MtSpriteRegion){
                               .texture = pad_tex,
                               .center = {kCentersX[ci], 100.0f},
                               .size = {sz, sz},
                               .uv_min = {placed[0].u0, placed[0].v0},
                               .uv_max = {placed[0].u1, placed[0].v1},
                               .tint = {1.0f, 1.0f, 1.0f, 1.0f},
                               .screen_space = true,
                               .filter = MT_FILTER_LINEAR,
                               .blend = MT_BLEND_ALPHA,
                           },
                           (MtColor){0.0f, 0.0f, 0.0f, 1.0f}, &cap_pad);
      uint8_t max_blue = 0U;
      uint32_t red_hits = 0U;
      for (uint32_t y = 85U; y <= 115U; ++y) {
        for (uint32_t x = 145U; x <= 175U; ++x) {
          const uint8_t *p =
              cap_pad.rgba + ((size_t)y * cap_pad.width + x) * 4U;
          if (p[0] > 120U) {
            ++red_hits;
            if (p[2] > max_blue)
              max_blue = p[2];
          }
        }
      }
      CHECK(red_hits >= 36U && max_blue <= 2U);
      mt_image_free(&cap_pad);
    }
  }

  /* Negative control: unpadded atlas at 25% (8x8) shifted to 159.75 puts the
   * rightmost pixel at texel 7.75, pulling neighbor Blue (>25) into Red. */
  MtImage cap_raw = {0};
  capture_region_image(r,
                       (MtSpriteRegion){
                           .texture = raw_tex,
                           .center = {159.75f, 100.0f},
                           .size = {8.0f, 8.0f},
                           .uv_min = {0.0f, 0.0f},
                           .uv_max = {0.5f, 1.0f},
                           .tint = {1.0f, 1.0f, 1.0f, 1.0f},
                           .screen_space = true,
                           .filter = MT_FILTER_LINEAR,
                           .blend = MT_BLEND_ALPHA,
                       },
                       (MtColor){0.0f, 0.0f, 0.0f, 1.0f}, &cap_raw);
  uint8_t raw_max_blue = 0U;
  for (uint32_t y = 92U; y <= 108U; ++y) {
    for (uint32_t x = 152U; x <= 168U; ++x) {
      const uint8_t *p = cap_raw.rgba + ((size_t)y * cap_raw.width + x) * 4U;
      if (p[0] > 80U && p[2] > raw_max_blue)
        raw_max_blue = p[2];
    }
  }
  CHECK(raw_max_blue >= 25U);
  mt_image_free(&cap_raw);

  /* 2. Dark-halo GPU test: 32x32 straight-alpha yellow square (16x16) on
   *    transparent black (0,0,0,0) border rendered over pure white (1,1,1,1).
   *    Alpha-aware mips + level-0 RGB bleed keep R & G >= 242 across EVERY
   *    edge pixel at 100% (subpixel-shifted), 58%, and 50% scales, while an
   *    unbled single-level texture dips into a dark gray halo (R/G < 220). */
  uint8_t *yellow_sprite = calloc(32U * 32U * 4U, 1U);
  CHECK(yellow_sprite != nullptr);
  for (uint32_t y = 8U; y < 24U; ++y) {
    for (uint32_t x = 8U; x < 24U; ++x) {
      uint8_t *p = yellow_sprite + ((size_t)y * 32U + x) * 4U;
      p[0] = 255U;
      p[1] = 255U;
      p[2] = 0U;
      p[3] = 255U;
    }
  }
  MtTexture clean_tex = {0}, unbled_tex = {0};
  CHECK(mt_texture_create_ex(r, (MtImage){32U, 32U, yellow_sprite}, smooth_opts,
                             &clean_tex) == MT_SUCCESS);
  CHECK(mt_texture_create_ex(r, (MtImage){32U, 32U, yellow_sprite},
                             (MtTextureCreateOptions){
                                 .color_space = MT_TEX_COLOR_SRGB,
                                 .alpha_mode = MT_TEX_ALPHA_STRAIGHT,
                                 .mip_mode = MT_TEX_MIPS_OFF,
                             },
                             &unbled_tex) == MT_SUCCESS);

  static const float kHaloScales[3] = {32.0f, 18.56f, 16.0f};
  for (size_t si = 0U; si < 3U; ++si) {
    MtImage cap_clean = {0};
    capture_region_image(r,
                         (MtSpriteRegion){
                             .texture = clean_tex,
                             .center = {160.5f, 100.5f},
                             .size = {kHaloScales[si], kHaloScales[si]},
                             .uv_min = {0.0f, 0.0f},
                             .uv_max = {1.0f, 1.0f},
                             .tint = {1.0f, 1.0f, 1.0f, 1.0f},
                             .screen_space = true,
                             .filter = MT_FILTER_LINEAR,
                             .blend = MT_BLEND_ALPHA,
                         },
                         (MtColor){1.0f, 1.0f, 1.0f, 1.0f}, &cap_clean);
    uint8_t min_rg = 255U;
    uint32_t yellow_hits = 0U;
    for (uint32_t y = 80U; y <= 120U; ++y) {
      for (uint32_t x = 140U; x <= 180U; ++x) {
        const uint8_t *p =
            cap_clean.rgba + ((size_t)y * cap_clean.width + x) * 4U;
        if (p[2] < 240U)
          ++yellow_hits;
        if (p[0] < min_rg)
          min_rg = p[0];
        if (p[1] < min_rg)
          min_rg = p[1];
      }
    }
    CHECK(yellow_hits >= 48U && min_rg >= 250U);
    mt_image_free(&cap_clean);
  }

  /* Negative control: unbled straight-alpha L0 texture at 100% subpixel shift
   * blends src=(0.5,0.5,0,0.5) over white (1,1,1), yielding linear 0.75 ->
   * sRGB ~225 (a ~30-unit dark halo vs ~255 on the alpha-bled texture). */
  MtImage cap_unbled = {0};
  capture_region_image(r,
                       (MtSpriteRegion){
                           .texture = unbled_tex,
                           .center = {160.5f, 100.5f},
                           .size = {32.0f, 32.0f},
                           .uv_min = {0.0f, 0.0f},
                           .uv_max = {1.0f, 1.0f},
                           .tint = {1.0f, 1.0f, 1.0f, 1.0f},
                           .screen_space = true,
                           .filter = MT_FILTER_LINEAR,
                           .blend = MT_BLEND_ALPHA,
                       },
                       (MtColor){1.0f, 1.0f, 1.0f, 1.0f}, &cap_unbled);
  uint8_t unbled_min_rg = 255U;
  for (uint32_t y = 80U; y <= 120U; ++y) {
    for (uint32_t x = 140U; x <= 180U; ++x) {
      const uint8_t *p =
          cap_unbled.rgba + ((size_t)y * cap_unbled.width + x) * 4U;
      if (p[0] < unbled_min_rg)
        unbled_min_rg = p[0];
      if (p[1] < unbled_min_rg)
        unbled_min_rg = p[1];
    }
  }
  CHECK(unbled_min_rg <= 230U);
  mt_image_free(&cap_unbled);

  CHECK(mt_texture_release(r, raw_tex) == MT_SUCCESS);
  CHECK(mt_texture_release(r, pad_tex) == MT_SUCCESS);
  CHECK(mt_texture_release(r, clean_tex) == MT_SUCCESS);
  CHECK(mt_texture_release(r, unbled_tex) == MT_SUCCESS);
  free(yellow_sprite);
  free(pad_atlas);
  free(raw_atlas);
}

static int cmp_u64(const void *a, const void *b) {
  const uint64_t va = *(const uint64_t *)a;
  const uint64_t vb = *(const uint64_t *)b;
  return va < vb ? -1 : (va > vb ? 1 : 0);
}

static uint64_t fnv1a_rgba(const uint8_t *data, size_t bytes) {
  uint64_t h = 14695981039346656037ULL;
  for (size_t i = 0U; i < bytes; ++i) {
    h ^= (uint64_t)data[i];
    h *= 1099511628211ULL;
  }
  return h;
}

static void write_ppm_if_dir(const char *dir, const char *name,
                             const MtImage *img) {
  if (!dir || !name || !img || !img->rgba || img->width == 0U ||
      img->height == 0U)
    return;
  char path[512];
  const int n = snprintf(path, sizeof(path), "%s/%s", dir, name);
  CHECK(n > 0 && (size_t)n < sizeof(path));
  FILE *fp = fopen(path, "wb");
  CHECK(fp != nullptr);
  CHECK(fprintf(fp, "P6\n%u %u\n255\n", img->width, img->height) > 0);
  const size_t pixels = (size_t)img->width * (size_t)img->height;
  uint8_t *rgb = malloc(pixels * 3U);
  CHECK(rgb != nullptr);
  for (size_t i = 0U; i < pixels; ++i) {
    rgb[i * 3U + 0U] = img->rgba[i * 4U + 0U];
    rgb[i * 3U + 1U] = img->rgba[i * 4U + 1U];
    rgb[i * 3U + 2U] = img->rgba[i * 4U + 2U];
  }
  CHECK(fwrite(rgb, 1U, pixels * 3U, fp) == pixels * 3U);
  free(rgb);
  CHECK(fclose(fp) == 0);
}

static void measure_frame_us(MtRenderer *r, const MtSpriteRegion *batch,
                             size_t batch_count, size_t warmup, size_t runs,
                             double *out_p50_us, double *out_p95_us) {
  uint64_t samples[64];
  CHECK(runs > 0U && runs <= 64U);
  const MtCamera2 cam = {.zoom = 1.0f};
  const MtColor bg = {0.06f, 0.08f, 0.11f, 1.0f};
  for (size_t i = 0U; i < warmup; ++i) {
    CHECK(mt_renderer_sprite_regions(r, cam, batch, batch_count) == MT_SUCCESS);
    CHECK(mt_renderer_present(r, bg) == MT_SUCCESS);
    CHECK(mt_renderer_wait(r) == MT_SUCCESS);
  }
  for (size_t i = 0U; i < runs; ++i) {
    const uint64_t t0 = SDL_GetTicksNS();
    CHECK(mt_renderer_sprite_regions(r, cam, batch, batch_count) == MT_SUCCESS);
    CHECK(mt_renderer_present(r, bg) == MT_SUCCESS);
    CHECK(mt_renderer_wait(r) == MT_SUCCESS);
    const uint64_t t1 = SDL_GetTicksNS();
    samples[i] = t1 >= t0 ? (t1 - t0) : 0U;
  }
  qsort(samples, runs, sizeof(samples[0]), cmp_u64);
  const size_t i50 = (runs * 50U + 99U) / 100U - 1U;
  const size_t i95 = (runs * 95U + 99U) / 100U - 1U;
  *out_p50_us = (double)samples[i50] / 1000.0;
  *out_p95_us = (double)samples[i95] / 1000.0;
}

static void check_d167_vram_perf_and_refs(MtRenderer *r,
                                          const char *report_dir) {
  VkPhysicalDeviceProperties props = {0};
  vkGetPhysicalDeviceProperties(r->physical, &props);
  const char *device_kind = props.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU
                                ? "software_vulkan_cpu"
                                : "physical_gpu";

  /* 1. Build 256x256 high-frequency checkerboard + detail texture for VRAM and
   *    frame-time comparison: Single-level (Legacy/Pixel Art) vs Smooth 2D
   *    full mip chain (9 levels). */
  constexpr uint32_t kDim = 256U;
  uint8_t *tex256 = malloc((size_t)kDim * kDim * 4U);
  CHECK(tex256 != nullptr);
  for (uint32_t y = 0U; y < kDim; ++y) {
    for (uint32_t x = 0U; x < kDim; ++x) {
      const bool alt = ((x >> 1U) + (y >> 1U)) & 1U;
      const uint8_t v = alt ? 235U : 20U;
      uint8_t *p = tex256 + ((size_t)y * kDim + x) * 4U;
      p[0] = v;
      p[1] = alt ? 210U : 40U;
      p[2] = alt ? 185U : 70U;
      p[3] = 255U;
    }
  }

  const MtTextureCreateOptions single_opts = {
      .color_space = MT_TEX_COLOR_SRGB,
      .alpha_mode = MT_TEX_ALPHA_STRAIGHT,
      .mip_mode = MT_TEX_MIPS_OFF,
  };
  const MtTextureCreateOptions smooth_opts = {
      .color_space = MT_TEX_COLOR_SRGB,
      .alpha_mode = MT_TEX_ALPHA_STRAIGHT,
      .mip_mode = MT_TEX_MIPS_ON,
  };

  MtTexture single_tex = {0}, smooth_tex = {0};
  CHECK(mt_texture_create_ex(r, (MtImage){kDim, kDim, tex256}, single_opts,
                             &single_tex) == MT_SUCCESS);
  CHECK(mt_texture_create_ex(r, (MtImage){kDim, kDim, tex256}, smooth_opts,
                             &smooth_tex) == MT_SUCCESS);

  MtTextureMipInfo single_info = {0}, smooth_info = {0};
  CHECK(mt_texture_get_mip_info(r, single_tex, &single_info));
  CHECK(mt_texture_get_mip_info(r, smooth_tex, &smooth_info));
  CHECK(single_info.mip_levels == 1U && smooth_info.mip_levels == 9U);
  CHECK(single_info.vram_bytes > 0U &&
        smooth_info.vram_bytes >= single_info.vram_bytes);

  size_t single_chain_bytes = 0U, smooth_chain_bytes = 0U;
  CHECK(mt_mipmap_chain_bytes((MtMipExtent){kDim, kDim}, 1U,
                              &single_chain_bytes));
  CHECK(mt_mipmap_chain_bytes((MtMipExtent){kDim, kDim}, smooth_info.mip_levels,
                              &smooth_chain_bytes));
  CHECK(single_chain_bytes == 262144U && smooth_chain_bytes == 349524U);

  /* 2. Build 4x4 (64x64 cell) atlas: raw (Pixel Art) vs mip-aligned pad=4
   *    (Smooth 2D) to quantify exact padded atlas VRAM delta. */
  MtAtlasCellRect atlas_cells[16];
  for (uint32_t row = 0U; row < 4U; ++row) {
    for (uint32_t col = 0U; col < 4U; ++col) {
      atlas_cells[row * 4U + col] =
          (MtAtlasCellRect){.x = col * 64U, .y = row * 64U, .w = 64U, .h = 64U};
    }
  }
  const MtAtlasPadSpec pad_spec = {
      .pad_px = MT_ATLAS_DEFAULT_PAD_PX,
      .align_px = 8U,
      .max_sheet_dim = MT_ATLAS_DEFAULT_MAX_DIM,
      .color_space = MT_TEX_COLOR_SRGB,
      .alpha_mode = MT_TEX_ALPHA_STRAIGHT,
  };
  MtAtlasPadLayout pad_layout = {0};
  MtAtlasPlacedCell pad_cells[16];
  CHECK(mt_atlas_pad_plan(atlas_cells, 16U, (MtMipExtent){kDim, kDim}, pad_spec,
                          pad_cells, &pad_layout));
  uint8_t *pad_rgba = calloc(pad_layout.sheet_bytes, 1U);
  CHECK(pad_rgba != nullptr);
  const MtAtlasPadBuildSpec build_spec = {
      .src_rgba = tex256,
      .src_extent = {kDim, kDim},
      .cells = atlas_cells,
      .placed = pad_cells,
      .cell_count = 16U,
      .spec = pad_spec,
      .layout = pad_layout,
  };
  CHECK(
      mt_atlas_pad_build_rgba8(&build_spec, pad_rgba, pad_layout.sheet_bytes));
  MtTexture pad_atlas_tex = {0};
  CHECK(mt_texture_create_ex(
            r, (MtImage){pad_layout.sheet_w, pad_layout.sheet_h, pad_rgba},
            smooth_opts, &pad_atlas_tex) == MT_SUCCESS);
  MtTextureMipInfo pad_atlas_info = {0};
  CHECK(mt_texture_get_mip_info(r, pad_atlas_tex, &pad_atlas_info));
  CHECK(pad_atlas_info.vram_bytes >= smooth_info.vram_bytes);

  size_t pad_atlas_chain_bytes = 0U;
  CHECK(mt_mipmap_chain_bytes(
      (MtMipExtent){pad_layout.sheet_w, pad_layout.sheet_h},
      pad_atlas_info.mip_levels, &pad_atlas_chain_bytes));

  /* 3. Frame-time comparison (p50/p95 in us) across 32 sprites at 58% scale. */
  MtSpriteRegion single_batch[32];
  MtSpriteRegion smooth_batch[32];
  MtSpriteRegion mixed_batch[32];
  for (size_t i = 0U; i < 32U; ++i) {
    const float cx = 24.0f + (float)(i % 8U) * 38.0f;
    const float cy = 24.0f + (float)(i / 8U) * 44.0f;
    const MtSpriteRegion base = {
        .texture = single_tex,
        .center = {cx, cy},
        .size = {37.12f, 37.12f}, /* 58% of 64px tile */
        .uv_min = {0.0f, 0.0f},
        .uv_max = {1.0f, 1.0f},
        .tint = {1.0f, 1.0f, 1.0f, 1.0f},
        .screen_space = true,
        .filter = MT_FILTER_LINEAR,
        .blend = MT_BLEND_ALPHA,
    };
    single_batch[i] = base;
    smooth_batch[i] = base;
    smooth_batch[i].texture = smooth_tex;
    mixed_batch[i] = base;
    if ((i & 1U) == 0U) {
      mixed_batch[i].texture = smooth_tex;
      mixed_batch[i].filter = MT_FILTER_LINEAR;
    } else {
      mixed_batch[i].texture = single_tex;
      mixed_batch[i].filter = MT_FILTER_NEAREST;
    }
  }

  const size_t warmup = report_dir ? 12U : 4U;
  const size_t runs = report_dir ? 48U : 16U;
  double single_p50 = 0.0, single_p95 = 0.0;
  double smooth_p50 = 0.0, smooth_p95 = 0.0;
  double mixed_p50 = 0.0, mixed_p95 = 0.0;
  measure_frame_us(r, single_batch, 32U, warmup, runs, &single_p50,
                   &single_p95);
  measure_frame_us(r, smooth_batch, 32U, warmup, runs, &smooth_p50,
                   &smooth_p95);
  measure_frame_us(r, mixed_batch, 32U, warmup, runs, &mixed_p50, &mixed_p95);

  /* 4. Reference captures at 58% compare + 7 required zooms. */
  const MtSpriteRegion compare58[3] = {
      {.texture = single_tex,
       .center = {60.0f, 100.0f},
       .size = {74.24f, 74.24f},
       .uv_min = {0.0f, 0.0f},
       .uv_max = {1.0f, 1.0f},
       .tint = {1.0f, 1.0f, 1.0f, 1.0f},
       .screen_space = true,
       .filter = MT_FILTER_LINEAR,
       .blend = MT_BLEND_ALPHA},
      {.texture = smooth_tex,
       .center = {160.0f, 100.0f},
       .size = {74.24f, 74.24f},
       .uv_min = {0.0f, 0.0f},
       .uv_max = {1.0f, 1.0f},
       .tint = {1.0f, 1.0f, 1.0f, 1.0f},
       .screen_space = true,
       .filter = MT_FILTER_LINEAR,
       .blend = MT_BLEND_ALPHA},
      {.texture = single_tex,
       .center = {260.0f, 100.0f},
       .size = {74.0f, 74.0f},
       .uv_min = {0.0f, 0.0f},
       .uv_max = {1.0f, 1.0f},
       .tint = {1.0f, 1.0f, 1.0f, 1.0f},
       .screen_space = true,
       .filter = MT_FILTER_NEAREST,
       .blend = MT_BLEND_ALPHA},
  };
  CHECK(mt_renderer_sprite_regions(r, (MtCamera2){.zoom = 1.0f}, compare58,
                                   3U) == MT_SUCCESS);
  MtImage cap58 = {0};
  CHECK(mt_renderer_capture(r, (MtColor){0.08f, 0.09f, 0.12f, 1.0f}, &cap58) ==
        MT_SUCCESS);
  CHECK(cap58.rgba != nullptr && cap58.width >= 300U && cap58.height >= 180U);
  const uint64_t hash58 =
      fnv1a_rgba(cap58.rgba, (size_t)cap58.width * cap58.height * 4U);
  write_ppm_if_dir(report_dir, "d167_compare_58pct.ppm", &cap58);
  mt_image_free(&cap58);

  static const float kZooms[7] = {0.25f, 0.50f, 0.58f, 0.75f,
                                  1.00f, 1.50f, 2.00f};
  uint64_t zoom_hash_xor = 0U;
  for (size_t zi = 0U; zi < 7U; ++zi) {
    const float sz = 48.0f * kZooms[zi];
    const MtSpriteRegion pair[2] = {
        {.texture = smooth_tex,
         .center = {96.0f, 100.0f},
         .size = {sz, sz},
         .uv_min = {0.0f, 0.0f},
         .uv_max = {1.0f, 1.0f},
         .tint = {1.0f, 1.0f, 1.0f, 1.0f},
         .screen_space = true,
         .filter = MT_FILTER_LINEAR,
         .blend = MT_BLEND_ALPHA},
        {.texture = single_tex,
         .center = {224.0f, 100.0f},
         .size = {roundf(sz), roundf(sz)},
         .uv_min = {0.0f, 0.0f},
         .uv_max = {1.0f, 1.0f},
         .tint = {1.0f, 1.0f, 1.0f, 1.0f},
         .screen_space = true,
         .filter = MT_FILTER_NEAREST,
         .blend = MT_BLEND_ALPHA},
    };
    CHECK(mt_renderer_sprite_regions(r, (MtCamera2){.zoom = 1.0f}, pair, 2U) ==
          MT_SUCCESS);
    MtImage cap_z = {0};
    CHECK(mt_renderer_capture(r, (MtColor){0.08f, 0.09f, 0.12f, 1.0f},
                              &cap_z) == MT_SUCCESS);
    CHECK(cap_z.rgba != nullptr);
    zoom_hash_xor ^=
        fnv1a_rgba(cap_z.rgba, (size_t)cap_z.width * cap_z.height * 4U);
    if (report_dir && (zi == 0U || zi == 2U || zi == 4U || zi == 6U)) {
      char fname[64];
      snprintf(fname, sizeof(fname), "d167_mixed_zoom_%dpct.ppm",
               (int)roundf(kZooms[zi] * 100.0f));
      write_ppm_if_dir(report_dir, fname, &cap_z);
    }
    mt_image_free(&cap_z);
  }
  CHECK(zoom_hash_xor != 0U);

  printf("VULKAN_D167_METRICS_OK kind=%s device=\"%s\" "
         "single_chain=%zu smooth_chain=%zu pad_atlas_chain=%zu "
         "single_vram=%" PRIu64 " smooth_vram=%" PRIu64
         " pad_atlas_vram=%" PRIu64
         " pad_sheet=%ux%u single_p50_us=%.1f single_p95_us=%.1f "
         "smooth_p50_us=%.1f smooth_p95_us=%.1f mixed_p50_us=%.1f "
         "mixed_p95_us=%.1f hash58=%016" PRIx64 " zooms=7\n",
         device_kind, props.deviceName, single_chain_bytes, smooth_chain_bytes,
         pad_atlas_chain_bytes, single_info.vram_bytes, smooth_info.vram_bytes,
         pad_atlas_info.vram_bytes, pad_layout.sheet_w, pad_layout.sheet_h,
         single_p50, single_p95, smooth_p50, smooth_p95, mixed_p50, mixed_p95,
         hash58);

  CHECK(mt_texture_release(r, pad_atlas_tex) == MT_SUCCESS);
  CHECK(mt_texture_release(r, smooth_tex) == MT_SUCCESS);
  CHECK(mt_texture_release(r, single_tex) == MT_SUCCESS);
  free(pad_rgba);
  free(tex256);
}

void test_texture_mipmaps(MtRenderer *r, const char *d167_report_dir) {
  const uint64_t destroyed_before = mt_renderer_stats(r).textures_destroyed;
  const uint32_t live_before = r->tex_live;
  check_mip_off_and_1d_npot(r);
  check_color_space_and_alpha_gpu(r);
  check_fallback_unsupported_and_reupload(r);
  check_sampler_lod_binding(r);
  check_color_coded_trilinear_and_lod(r);
  check_real_checkerboard_minification(r);
  check_atlas_pad_and_no_dark_halo_gpu(r);
  check_d167_vram_perf_and_refs(r, d167_report_dir);
  CHECK(mt_renderer_wait(r) == MT_SUCCESS);
  CHECK(r->tex_live == live_before);
  CHECK(mt_renderer_stats(r).textures_destroyed == destroyed_before + 32U);
  puts("VULKAN_MIPMAP_D162_OK off=1 shapes_1d_npot=6 srgb_linear=1 "
       "straight_premul=1 cpu_fallback=1 unsupported_rejected=1 reupload=1");
  puts("VULKAN_TRILINEAR_D163_OK sampler_cache=1 lod_levels=7 trilinear=2 "
       "nearest_l0=1 single_l0=1 checker_shimmer_fix=1");
  puts("VULKAN_ATLAS_PAD_D164_OK extrude_no_bleed=1 raw_bleed_control=1 "
       "no_dark_halo=3 unbled_halo_control=1");
}
