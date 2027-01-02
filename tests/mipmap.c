#include "atlas_pad.h"
#include "check.h"
#include "mipmap.h"
#include "pixel_snap.h"
#include <math.h>
#include <string.h>

static void test_level_counts_and_extents(void) {
  /* Invalid inputs and mip_mode == OFF. */
  CHECK(mt_mipmap_calc_levels((MtMipExtent){0U, 0U}, MT_TEX_MIPS_ON) == 0U);
  CHECK(mt_mipmap_calc_levels((MtMipExtent){0U, 16U}, MT_TEX_MIPS_ON) == 0U);
  CHECK(mt_mipmap_calc_levels((MtMipExtent){16U, 0U}, MT_TEX_MIPS_ON) == 0U);
  CHECK(mt_mipmap_calc_levels((MtMipExtent){16U, 16U}, (MtTextureMipMode)9U) ==
        0U);

  CHECK(mt_mipmap_calc_levels((MtMipExtent){1U, 1U}, MT_TEX_MIPS_OFF) == 1U);
  CHECK(mt_mipmap_calc_levels((MtMipExtent){16U, 16U}, MT_TEX_MIPS_OFF) == 1U);
  CHECK(mt_mipmap_calc_levels((MtMipExtent){35U, 35U}, MT_TEX_MIPS_OFF) == 1U);
  CHECK(mt_mipmap_calc_levels((MtMipExtent){1U, 16U}, MT_TEX_MIPS_OFF) == 1U);

  /* 1D textures: 1x1, 1x16, 16x1. */
  CHECK(mt_mipmap_calc_levels((MtMipExtent){1U, 1U}, MT_TEX_MIPS_ON) == 1U);
  CHECK(mt_mipmap_calc_levels((MtMipExtent){1U, 16U}, MT_TEX_MIPS_ON) == 5U);
  CHECK(mt_mipmap_calc_levels((MtMipExtent){16U, 1U}, MT_TEX_MIPS_ON) == 5U);

  /* Odd / NPOT textures: 3x5, 13x17, 35x35. */
  CHECK(mt_mipmap_calc_levels((MtMipExtent){3U, 5U}, MT_TEX_MIPS_ON) == 3U);
  CHECK(mt_mipmap_calc_levels((MtMipExtent){13U, 17U}, MT_TEX_MIPS_ON) == 5U);
  CHECK(mt_mipmap_calc_levels((MtMipExtent){35U, 35U}, MT_TEX_MIPS_ON) == 6U);
  CHECK(mt_mipmap_calc_levels((MtMipExtent){64U, 64U}, MT_TEX_MIPS_ON) == 7U);
  CHECK(mt_mipmap_calc_levels((MtMipExtent){4096U, 1U}, MT_TEX_MIPS_ON) == 13U);

  /* Exact level extents for 3x5 -> 1x2 -> 1x1. */
  MtMipExtent e = mt_mipmap_level_extent((MtMipExtent){3U, 5U}, 0U);
  CHECK(e.width == 3U && e.height == 5U);
  e = mt_mipmap_level_extent((MtMipExtent){3U, 5U}, 1U);
  CHECK(e.width == 1U && e.height == 2U);
  e = mt_mipmap_level_extent((MtMipExtent){3U, 5U}, 2U);
  CHECK(e.width == 1U && e.height == 1U);

  /* Exact level extents for 13x17 -> 6x8 -> 3x4 -> 1x2 -> 1x1. */
  const MtMipExtent expected_13x17[5] = {
      {13U, 17U}, {6U, 8U}, {3U, 4U}, {1U, 2U}, {1U, 1U},
  };
  for (uint32_t lv = 0U; lv < 5U; ++lv) {
    e = mt_mipmap_level_extent((MtMipExtent){13U, 17U}, lv);
    CHECK(e.width == expected_13x17[lv].width &&
          e.height == expected_13x17[lv].height);
  }

  /* Exact level extents for 35x35 -> 17x17 -> 8x8 -> 4x4 -> 2x2 -> 1x1. */
  const uint32_t expected_35[6] = {35U, 17U, 8U, 4U, 2U, 1U};
  for (uint32_t lv = 0U; lv < 6U; ++lv) {
    e = mt_mipmap_level_extent((MtMipExtent){35U, 35U}, lv);
    CHECK(e.width == expected_35[lv] && e.height == expected_35[lv]);
  }

  /* Shift-UB safety for extreme mip levels and invalid base. */
  e = mt_mipmap_level_extent((MtMipExtent){35U, 35U}, 40U);
  CHECK(e.width == 1U && e.height == 1U);
  e = mt_mipmap_level_extent((MtMipExtent){0U, 10U}, 0U);
  CHECK(e.width == 0U && e.height == 0U);
}

static void test_chain_bytes_and_policy(void) {
  size_t bytes = 777U;
  CHECK(mt_mipmap_chain_bytes((MtMipExtent){3U, 5U}, 3U, &bytes));
  CHECK(bytes == (3U * 5U + 1U * 2U + 1U * 1U) * 4U);

  CHECK(mt_mipmap_chain_bytes((MtMipExtent){1U, 16U}, 5U, &bytes));
  CHECK(bytes == (16U + 8U + 4U + 2U + 1U) * 4U);

  /* Invalid & overflow cases preserve output. */
  bytes = 999U;
  CHECK(!mt_mipmap_chain_bytes((MtMipExtent){3U, 5U}, 4U, &bytes));
  CHECK(bytes == 999U);
  CHECK(!mt_mipmap_chain_bytes((MtMipExtent){3U, 5U}, 0U, &bytes));
  CHECK(!mt_mipmap_chain_bytes((MtMipExtent){0U, 5U}, 1U, &bytes));
  CHECK(!mt_mipmap_chain_bytes((MtMipExtent){UINT32_MAX, UINT32_MAX}, 1U,
                               &bytes));
  CHECK(!mt_mipmap_chain_bytes((MtMipExtent){4U, 4U}, 1U, nullptr));

  /* Policy selector truth table. */
  CHECK(mt_mipmap_choose_path((MtMipPathQuery){
            .mip_levels = 1U,
            .alpha_mode = MT_TEX_ALPHA_STRAIGHT,
            .has_transparency = true,
            .device_supports_linear_blit = true,
        }) == MT_TEX_MIP_PATH_SINGLE);
  CHECK(mt_mipmap_choose_path((MtMipPathQuery){
            .mip_levels = 5U,
            .alpha_mode = MT_TEX_ALPHA_STRAIGHT,
            .has_transparency = true,
            .device_supports_linear_blit = true,
        }) == MT_TEX_MIP_PATH_CPU_ALPHA_AWARE);
  CHECK(mt_mipmap_choose_path((MtMipPathQuery){
            .mip_levels = 5U,
            .alpha_mode = MT_TEX_ALPHA_STRAIGHT,
            .has_transparency = false,
            .device_supports_linear_blit = true,
        }) == MT_TEX_MIP_PATH_GPU_BLIT);
  CHECK(mt_mipmap_choose_path((MtMipPathQuery){
            .mip_levels = 5U,
            .alpha_mode = MT_TEX_ALPHA_PREMULTIPLIED,
            .has_transparency = true,
            .device_supports_linear_blit = true,
        }) == MT_TEX_MIP_PATH_GPU_BLIT);
  CHECK(mt_mipmap_choose_path((MtMipPathQuery){
            .mip_levels = 5U,
            .alpha_mode = MT_TEX_ALPHA_PREMULTIPLIED,
            .has_transparency = true,
            .device_supports_linear_blit = false,
        }) == MT_TEX_MIP_PATH_CPU_FALLBACK);
  CHECK(mt_mipmap_choose_path((MtMipPathQuery){
            .mip_levels = 5U,
            .alpha_mode = MT_TEX_ALPHA_STRAIGHT,
            .has_transparency = false,
            .device_supports_linear_blit = false,
        }) == MT_TEX_MIP_PATH_CPU_FALLBACK);
}

static void test_color_space_and_alpha_awareness(void) {
  /* 2x1 opaque black + white: sRGB linear average (~188) vs Linear (128). */
  const uint8_t bw[2 * 4] = {
      255U, 255U, 255U, 255U, 0U, 0U, 0U, 255U,
  };
  uint8_t out_srgb[4] = {0};
  uint8_t out_lin[4] = {0};
  CHECK(mt_mipmap_downsample_rgba8(
      &(MtMipDownsampleSpec){
          .src_rgba = bw,
          .src_extent = {2U, 1U},
          .dst_extent = {1U, 1U},
          .color_space = MT_TEX_COLOR_SRGB,
          .alpha_mode = MT_TEX_ALPHA_STRAIGHT,
      },
      out_srgb));
  CHECK(mt_mipmap_downsample_rgba8(
      &(MtMipDownsampleSpec){
          .src_rgba = bw,
          .src_extent = {2U, 1U},
          .dst_extent = {1U, 1U},
          .color_space = MT_TEX_COLOR_LINEAR,
          .alpha_mode = MT_TEX_ALPHA_STRAIGHT,
      },
      out_lin));
  CHECK(out_srgb[0] >= 186U && out_srgb[0] <= 189U && out_srgb[3] == 255U);
  CHECK(out_lin[0] >= 127U && out_lin[0] <= 128U && out_lin[3] == 255U);
  CHECK(out_srgb[0] > out_lin[0] + 50U);

  /* 2x2 transparent edge: 1 opaque white pixel + 3 transparent black pixels.
   * Straight alpha MUST preserve bright white RGB (255,255,255) with A=64
   * (zero dark halo!). Premultiplied averages RGB directly to ~64 (linear). */
  const uint8_t edge[4 * 4] = {
      255U, 255U, 255U, 255U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U,
  };
  CHECK(mt_mipmap_has_transparency(edge, (MtMipExtent){2U, 2U}));
  CHECK(!mt_mipmap_has_transparency(bw, (MtMipExtent){2U, 1U}));

  uint8_t out_straight[4] = {0};
  uint8_t out_premul[4] = {0};
  CHECK(mt_mipmap_downsample_rgba8(
      &(MtMipDownsampleSpec){
          .src_rgba = edge,
          .src_extent = {2U, 2U},
          .dst_extent = {1U, 1U},
          .color_space = MT_TEX_COLOR_SRGB,
          .alpha_mode = MT_TEX_ALPHA_STRAIGHT,
      },
      out_straight));
  CHECK(out_straight[0] == 255U && out_straight[1] == 255U &&
        out_straight[2] == 255U && out_straight[3] == 64U);

  CHECK(mt_mipmap_downsample_rgba8(
      &(MtMipDownsampleSpec){
          .src_rgba = edge,
          .src_extent = {2U, 2U},
          .dst_extent = {1U, 1U},
          .color_space = MT_TEX_COLOR_LINEAR,
          .alpha_mode = MT_TEX_ALPHA_PREMULTIPLIED,
      },
      out_premul));
  CHECK(out_premul[0] == 64U && out_premul[1] == 64U && out_premul[2] == 64U &&
        out_premul[3] == 64U);

  /* Fully transparent block produces clean (0,0,0,0) with no divide-by-zero. */
  const uint8_t zero[4 * 4] = {0};
  uint8_t out_zero[4] = {99U, 99U, 99U, 99U};
  CHECK(mt_mipmap_downsample_rgba8(
      &(MtMipDownsampleSpec){
          .src_rgba = zero,
          .src_extent = {2U, 2U},
          .dst_extent = {1U, 1U},
          .color_space = MT_TEX_COLOR_SRGB,
          .alpha_mode = MT_TEX_ALPHA_STRAIGHT,
      },
      out_zero));
  CHECK(out_zero[0] == 0U && out_zero[1] == 0U && out_zero[2] == 0U &&
        out_zero[3] == 0U);
}

static void test_odd_npot_and_1d_chains(void) {
  /* 3x5 odd NPOT solid coral with single transparent border row:
   * verifies last column/row contributes and final 1x1 preserves coral RGB. */
  uint8_t base_3x5[3 * 5 * 4];
  for (uint32_t y = 0U; y < 5U; ++y) {
    for (uint32_t x = 0U; x < 3U; ++x) {
      uint8_t *p = base_3x5 + ((size_t)y * 3U + (size_t)x) * 4U;
      if (y == 4U) {
        p[0] = 0U;
        p[1] = 0U;
        p[2] = 0U;
        p[3] = 0U;
      } else {
        p[0] = 240U;
        p[1] = 120U;
        p[2] = 60U;
        p[3] = 255U;
      }
    }
  }
  size_t need = 0U;
  CHECK(mt_mipmap_chain_bytes((MtMipExtent){3U, 5U}, 3U, &need));
  uint8_t *chain = calloc(need, 1U);
  CHECK(chain != nullptr);
  const MtTextureCreateOptions opts = {
      .color_space = MT_TEX_COLOR_SRGB,
      .alpha_mode = MT_TEX_ALPHA_STRAIGHT,
      .mip_mode = MT_TEX_MIPS_ON,
  };
  CHECK(mt_mipmap_build_chain_rgba8(
      &(MtMipChainSpec){
          .base_rgba = base_3x5,
          .base_extent = {3U, 5U},
          .mip_levels = 3U,
          .options = opts,
      },
      chain, need));
  /* Mip 2 (1x1) is at the last 4 bytes. RGB stays (240, 120, 60) with no dark
   * halo, and alpha reflects 4/5 = 80% (~204). */
  const uint8_t *last = chain + (need - 4U);
  CHECK(last[0] >= 238U && last[0] <= 242U);
  CHECK(last[1] >= 118U && last[1] <= 122U);
  CHECK(last[2] >= 58U && last[2] <= 62U);
  CHECK(last[3] >= 198U && last[3] <= 210U);
  free(chain);

  /* 35x35 odd NPOT full 6-level chain and 1x16 / 16x1 1D chains. */
  const MtMipExtent shapes[4] = {{1U, 1U}, {1U, 16U}, {16U, 1U}, {35U, 35U}};
  for (size_t s = 0U; s < 4U; ++s) {
    const MtMipExtent ext = shapes[s];
    const uint32_t levels = mt_mipmap_calc_levels(ext, MT_TEX_MIPS_ON);
    const size_t base_bytes = (size_t)ext.width * (size_t)ext.height * 4U;
    uint8_t *src = malloc(base_bytes);
    CHECK(src != nullptr);
    for (size_t i = 0U; i < base_bytes; i += 4U) {
      src[i + 0U] = 64U;
      src[i + 1U] = 192U;
      src[i + 2U] = 255U;
      src[i + 3U] = 255U;
    }
    size_t cbytes = 0U;
    CHECK(mt_mipmap_chain_bytes(ext, levels, &cbytes));
    uint8_t *buf = calloc(cbytes, 1U);
    CHECK(buf != nullptr);
    CHECK(mt_mipmap_build_chain_rgba8(
        &(MtMipChainSpec){
            .base_rgba = src,
            .base_extent = ext,
            .mip_levels = levels,
            .options = opts,
        },
        buf, cbytes));
    const uint8_t *tail = buf + (cbytes - 4U);
    CHECK(tail[0] == 64U && tail[1] == 192U && tail[2] == 255U &&
          tail[3] == 255U);
    free(buf);
    free(src);
  }
}

static void test_negative_guards(void) {
  uint8_t sentinel[16];
  memset(sentinel, 0x5A, sizeof sentinel);
  uint8_t dst[16];
  memcpy(dst, sentinel, sizeof dst);
  const uint8_t one[4] = {10U, 20U, 30U, 255U};

  CHECK(!mt_texture_options_valid((MtTextureCreateOptions){
      .color_space = (MtTextureColorSpace)9U,
      .alpha_mode = MT_TEX_ALPHA_STRAIGHT,
      .mip_mode = MT_TEX_MIPS_ON,
  }));
  CHECK(!mt_texture_options_valid((MtTextureCreateOptions){
      .color_space = MT_TEX_COLOR_SRGB,
      .alpha_mode = (MtTextureAlphaMode)9U,
      .mip_mode = MT_TEX_MIPS_ON,
  }));
  CHECK(!mt_texture_options_valid((MtTextureCreateOptions){
      .color_space = MT_TEX_COLOR_SRGB,
      .alpha_mode = MT_TEX_ALPHA_STRAIGHT,
      .mip_mode = (MtTextureMipMode)9U,
  }));

  CHECK(!mt_mipmap_downsample_rgba8(nullptr, dst));
  CHECK(!mt_mipmap_downsample_rgba8(
      &(MtMipDownsampleSpec){
          .src_rgba = one,
          .src_extent = {1U, 1U},
          .dst_extent = {0U, 1U},
          .color_space = MT_TEX_COLOR_SRGB,
          .alpha_mode = MT_TEX_ALPHA_STRAIGHT,
      },
      dst));
  CHECK(!mt_mipmap_build_chain_rgba8(
      &(MtMipChainSpec){
          .base_rgba = one,
          .base_extent = {1U, 1U},
          .mip_levels = 1U,
          .options = mt_texture_options_default(),
      },
      dst, 3U));
  CHECK(!mt_mipmap_build_chain_rgba8(
      &(MtMipChainSpec){
          .base_rgba = one,
          .base_extent = {1U, 1U},
          .mip_levels = 2U,
          .options = mt_texture_options_default(),
      },
      dst, sizeof dst));
  CHECK(memcmp(dst, sentinel, sizeof dst) == 0);
}

static void test_sampler_spec_policy(void) {
  /* Nearest / Pixel Art always clamps LOD to 0 and disables trilinear. */
  const uint32_t nearest_cases[4][2] = {
      {0U, 0U},
      {1U, 1U},
      {7U, 7U},
      {99U, 99U},
  };
  for (size_t i = 0U; i < 4U; ++i) {
    const MtTextureSamplerSpec s =
        mt_mipmap_sampler_spec((MtTextureSamplerQuery){
            .mip_levels = nearest_cases[i][0],
            .view_level_count = nearest_cases[i][1],
            .nearest = true,
        });
    CHECK(!s.linear_filter && !s.trilinear && s.max_lod_level == 0U &&
          s.min_lod == 0.0f && s.max_lod == 0.0f);
  }

  /* Single-level or zero/mismatched view_level_count stays safely at maxLod 0.
   */
  const uint32_t single_cases[5][2] = {
      {0U, 0U}, {1U, 1U}, {5U, 0U}, {0U, 5U}, {5U, 1U},
  };
  for (size_t i = 0U; i < 5U; ++i) {
    const MtTextureSamplerSpec s =
        mt_mipmap_sampler_spec((MtTextureSamplerQuery){
            .mip_levels = single_cases[i][0],
            .view_level_count = single_cases[i][1],
            .nearest = false,
        });
    CHECK(s.linear_filter && !s.trilinear && s.max_lod_level == 0U &&
          s.min_lod == 0.0f && s.max_lod == 0.0f);
  }

  /* Multi-level linear textures enable trilinear with exact maxLod = levels-1.
   */
  const MtTextureSamplerSpec s2 =
      mt_mipmap_sampler_spec((MtTextureSamplerQuery){
          .mip_levels = 2U,
          .view_level_count = 2U,
          .nearest = false,
      });
  CHECK(s2.linear_filter && s2.trilinear && s2.max_lod_level == 1U &&
        s2.min_lod == 0.0f && s2.max_lod == 1.0f);

  const MtTextureSamplerSpec s7 =
      mt_mipmap_sampler_spec((MtTextureSamplerQuery){
          .mip_levels = 7U,
          .view_level_count = 7U,
          .nearest = false,
      });
  CHECK(s7.linear_filter && s7.trilinear && s7.max_lod_level == 6U &&
        s7.min_lod == 0.0f && s7.max_lod == 6.0f);

  /* Smaller VkImageView levelCount clamps maxLod so sampling stays in-view. */
  const MtTextureSamplerSpec clamped =
      mt_mipmap_sampler_spec((MtTextureSamplerQuery){
          .mip_levels = 7U,
          .view_level_count = 4U,
          .nearest = false,
      });
  CHECK(clamped.linear_filter && clamped.trilinear &&
        clamped.max_lod_level == 3U && clamped.min_lod == 0.0f &&
        clamped.max_lod == 3.0f);

  /* Upper bound clamp at MT_MIP_MAX_LEVELS (32 -> maxLod = 31.0f). */
  const MtTextureSamplerSpec capped =
      mt_mipmap_sampler_spec((MtTextureSamplerQuery){
          .mip_levels = 99U,
          .view_level_count = 99U,
          .nearest = false,
      });
  CHECK(capped.linear_filter && capped.trilinear &&
        capped.max_lod_level == MT_MIP_MAX_LEVELS - 1U &&
        capped.min_lod == 0.0f &&
        capped.max_lod == (float)(MT_MIP_MAX_LEVELS - 1U));
}

static void test_atlas_bleed_and_padding_d164(void) {
  /* 1. Alpha-aware RGB dilation into alpha==0 neighbors (sRGB & Linear),
   *    preserving alpha==0 and all opaque pixels byte-for-byte. */
  uint8_t img[4 * 4 * 4];
  memset(img, 0, sizeof img);
  /* Center 2x2 is opaque bright yellow (255, 240, 0, 255); border is
   * transparent black (0, 0, 0, 0). */
  for (uint32_t y = 1U; y <= 2U; ++y) {
    for (uint32_t x = 1U; x <= 2U; ++x) {
      uint8_t *p = img + ((size_t)y * 4U + (size_t)x) * 4U;
      p[0] = 255U;
      p[1] = 240U;
      p[2] = 0U;
      p[3] = 255U;
    }
  }
  CHECK(mt_atlas_bleed_alpha_rgba8(img, (MtMipExtent){4U, 4U},
                                   MT_TEX_COLOR_SRGB));
  for (uint32_t y = 0U; y < 4U; ++y) {
    for (uint32_t x = 0U; x < 4U; ++x) {
      const uint8_t *p = img + ((size_t)y * 4U + (size_t)x) * 4U;
      const bool inside = x >= 1U && x <= 2U && y >= 1U && y <= 2U;
      CHECK(p[0] == 255U && p[1] == 240U && p[2] == 0U);
      CHECK(p[3] == (inside ? 255U : 0U));
    }
  }

  /* 2. Sub-rect isolation: transparent pixel in cell 0 must NEVER pull RGB
   *    from adjacent cell 1 (solid blue). */
  uint8_t pair[4 * 2 * 4];
  memset(pair, 0, sizeof pair);
  /* x=0: opaque red, x=1: transparent black (both in cell 0: [0..1]);
   * x=2..3: opaque blue (cell 1). */
  for (uint32_t y = 0U; y < 2U; ++y) {
    uint8_t *p0 = pair + ((size_t)y * 4U + 0U) * 4U;
    p0[0] = 255U;
    p0[3] = 255U;
    for (uint32_t x = 2U; x < 4U; ++x) {
      uint8_t *pb = pair + ((size_t)y * 4U + (size_t)x) * 4U;
      pb[2] = 255U;
      pb[3] = 255U;
    }
  }
  CHECK(mt_atlas_bleed_alpha_subrect_rgba8(pair, (MtMipExtent){4U, 2U},
                                           (MtAtlasCellRect){0U, 0U, 2U, 2U},
                                           MT_TEX_COLOR_SRGB));
  for (uint32_t y = 0U; y < 2U; ++y) {
    const uint8_t *p1 = pair + ((size_t)y * 4U + 1U) * 4U;
    CHECK(p1[0] == 255U && p1[1] == 0U && p1[2] == 0U && p1[3] == 0U);
  }

  /* 3. Tightly packed 2-frame atlas (32x32 red + 32x32 blue, plus odd 17x19
   *    transparent-bordered yellow cell): pad_px=4 -> align_px=8, mip levels
   *    down to 12.5% (level 3) must have ZERO neighbor color bleed and ZERO
   *    dark halo! */
  const MtMipExtent src_ext = {81U, 32U};
  uint8_t *src = calloc((size_t)src_ext.width * src_ext.height * 4U, 1U);
  CHECK(src != nullptr);
  /* Cell 0 [0,0,32,32]: solid Red (255,0,0,255). */
  for (uint32_t y = 0U; y < 32U; ++y) {
    for (uint32_t x = 0U; x < 32U; ++x) {
      uint8_t *p = src + ((size_t)y * src_ext.width + x) * 4U;
      p[0] = 255U;
      p[3] = 255U;
    }
  }
  /* Cell 1 [32,0,32,32]: solid Blue (0,0,255,255). */
  for (uint32_t y = 0U; y < 32U; ++y) {
    for (uint32_t x = 32U; x < 64U; ++x) {
      uint8_t *p = src + ((size_t)y * src_ext.width + x) * 4U;
      p[2] = 255U;
      p[3] = 255U;
    }
  }
  /* Cell 2 [64,0,17,19]: centered yellow (255,255,0,255) with 2px transparent
   * black border inside cell. */
  for (uint32_t y = 2U; y < 17U; ++y) {
    for (uint32_t x = 66U; x < 79U; ++x) {
      uint8_t *p = src + ((size_t)y * src_ext.width + x) * 4U;
      p[0] = 255U;
      p[1] = 255U;
      p[3] = 255U;
    }
  }

  const MtAtlasCellRect cells[3] = {
      {0U, 0U, 32U, 32U},
      {32U, 0U, 32U, 32U},
      {64U, 0U, 17U, 19U},
  };
  const MtAtlasPadSpec spec = {
      .pad_px = MT_ATLAS_DEFAULT_PAD_PX,
      .align_px = 0U,
      .max_sheet_dim = MT_ATLAS_DEFAULT_MAX_DIM,
      .color_space = MT_TEX_COLOR_SRGB,
      .alpha_mode = MT_TEX_ALPHA_STRAIGHT,
  };
  MtAtlasPlacedCell placed[3] = {0};
  MtAtlasPadLayout layout = {0};
  CHECK(mt_atlas_pad_plan(cells, 3U, src_ext, spec, placed, &layout));
  CHECK(layout.pad_px == 4U && layout.align_px == 8U);
  CHECK((layout.sheet_w % 8U) == 0U && (layout.sheet_h % 8U) == 0U);
  for (size_t i = 0U; i < 3U; ++i) {
    CHECK((placed[i].slot_x % 8U) == 0U && (placed[i].slot_y % 8U) == 0U);
    CHECK((placed[i].slot_w % 8U) == 0U && (placed[i].slot_h % 8U) == 0U);
    CHECK(placed[i].inner_x == placed[i].slot_x + 4U);
    CHECK(placed[i].inner_y == placed[i].slot_y + 4U);
  }

  uint8_t *padded = calloc(layout.sheet_bytes, 1U);
  CHECK(padded != nullptr);
  CHECK(mt_atlas_pad_build_rgba8(
      &(MtAtlasPadBuildSpec){
          .src_rgba = src,
          .src_extent = src_ext,
          .cells = cells,
          .placed = placed,
          .cell_count = 3U,
          .spec = spec,
          .layout = layout,
      },
      padded, layout.sheet_bytes));

  /* Verify full mip chain on padded atlas: cell 0 mip 1/2/3 texels inside its
   * slot have ZERO blue bleed, and cell 2 transparent-edge mip texels keep
   * bright yellow RGB with zero dark halo. */
  const MtMipExtent pad_ext = {layout.sheet_w, layout.sheet_h};
  const uint32_t levels = mt_mipmap_calc_levels(pad_ext, MT_TEX_MIPS_ON);
  CHECK(levels >= 4U);
  size_t chain_bytes = 0U;
  CHECK(mt_mipmap_chain_bytes(pad_ext, levels, &chain_bytes));
  uint8_t *chain = calloc(chain_bytes, 1U);
  CHECK(chain != nullptr);
  CHECK(mt_mipmap_build_chain_rgba8(
      &(MtMipChainSpec){
          .base_rgba = padded,
          .base_extent = pad_ext,
          .mip_levels = levels,
          .options =
              {
                  .color_space = MT_TEX_COLOR_SRGB,
                  .alpha_mode = MT_TEX_ALPHA_STRAIGHT,
                  .mip_mode = MT_TEX_MIPS_ON,
              },
      },
      chain, chain_bytes));

  size_t lv_off = 0U;
  for (uint32_t lv = 0U; lv <= 3U; ++lv) {
    const MtMipExtent le = mt_mipmap_level_extent(pad_ext, lv);
    if (lv >= 1U) {
      const uint32_t sx0 = placed[0].slot_x >> lv;
      const uint32_t sy0 = placed[0].slot_y >> lv;
      const uint32_t sw = placed[0].slot_w >> lv;
      const uint32_t sh = placed[0].slot_h >> lv;
      for (uint32_t y = sy0; y < sy0 + sh; ++y) {
        for (uint32_t x = sx0; x < sx0 + sw; ++x) {
          const uint8_t *p = chain + lv_off + ((size_t)y * le.width + x) * 4U;
          CHECK(p[0] == 255U && p[1] == 0U && p[2] == 0U && p[3] == 255U);
        }
      }
      const uint32_t cx0 = placed[2].slot_x >> lv;
      const uint32_t cy0 = placed[2].slot_y >> lv;
      const uint32_t cw = placed[2].slot_w >> lv;
      const uint32_t ch = placed[2].slot_h >> lv;
      for (uint32_t y = cy0; y < cy0 + ch; ++y) {
        for (uint32_t x = cx0; x < cx0 + cw; ++x) {
          const uint8_t *p = chain + lv_off + ((size_t)y * le.width + x) * 4U;
          if (p[3] > 0U)
            CHECK(p[0] >= 250U && p[1] >= 250U && p[2] <= 2U);
        }
      }
    }
    lv_off += (size_t)le.width * (size_t)le.height * 4U;
  }

  /* 4. Negative guards preserve output sentinels untouched. */
  MtAtlasPlacedCell sentinel_placed = {.inner_x = 777U};
  MtAtlasPadLayout sentinel_layout = {.sheet_w = 888U};
  const MtAtlasCellRect bad_cell = {70U, 0U, 20U, 10U};
  CHECK(!mt_atlas_pad_plan(&bad_cell, 1U, src_ext, spec, &sentinel_placed,
                           &sentinel_layout));
  CHECK(sentinel_placed.inner_x == 777U && sentinel_layout.sheet_w == 888U);
  CHECK(!mt_atlas_pad_plan(cells, 0U, src_ext, spec, &sentinel_placed,
                           &sentinel_layout));
  MtAtlasPadSpec bad_spec = spec;
  bad_spec.pad_px = MT_ATLAS_MAX_PAD_PX + 1U;
  CHECK(!mt_atlas_pad_plan(cells, 1U, src_ext, bad_spec, &sentinel_placed,
                           &sentinel_layout));
  CHECK(sentinel_placed.inner_x == 777U && sentinel_layout.sheet_w == 888U);

  uint8_t tiny[16];
  memset(tiny, 0xA5, sizeof tiny);
  CHECK(!mt_atlas_pad_build_rgba8(
      &(MtAtlasPadBuildSpec){
          .src_rgba = src,
          .src_extent = src_ext,
          .cells = cells,
          .placed = placed,
          .cell_count = 3U,
          .spec = spec,
          .layout = layout,
      },
      tiny, sizeof tiny));
  for (size_t i = 0U; i < sizeof tiny; ++i)
    CHECK(tiny[i] == 0xA5U);

  free(chain);
  free(padded);
  free(src);
}

static void test_pixel_snap_and_scale_d166(void) {
  /* 1. Edit scale vs Game scale separation. */
  const MtViewScaleResult edit_res = mt_view_resolve_scale((MtViewScaleQuery){
      .mode = MT_VIEW_SCALE_EDIT,
      .view_w = 640.0f,
      .view_h = 360.0f,
      .edit_zoom = 70.0f,
      .edit_home_zoom = 40.0f,
      .game_zoom = 0.58f,
      .game_pixel_perfect = true,
      .base_width = 320,
      .base_height = 180,
  });
  CHECK(edit_res.mode == MT_VIEW_SCALE_EDIT);
  CHECK(fabsf(edit_res.effective_zoom - 70.0f) < 1e-4f);
  CHECK(fabsf(edit_res.edit_zoom_ratio - 1.75f) < 1e-4f);
  CHECK(!edit_res.uses_integer_scale && edit_res.integer_scale == 0);
  CHECK(!edit_res.game_pixel_perfect);

  const MtViewScaleResult game_int = mt_view_resolve_scale((MtViewScaleQuery){
      .mode = MT_VIEW_SCALE_GAME,
      .view_w = 640.0f,
      .view_h = 360.0f,
      .edit_zoom = 70.0f,
      .edit_home_zoom = 40.0f,
      .game_zoom = 0.58f,
      .game_pixel_perfect = true,
      .base_width = 320,
      .base_height = 180,
  });
  CHECK(game_int.mode == MT_VIEW_SCALE_GAME);
  CHECK(game_int.uses_integer_scale && game_int.integer_scale == 2);
  CHECK(fabsf(game_int.effective_zoom - 24.0f) < 1e-4f);
  CHECK(game_int.game_pixel_perfect);
  CHECK(fabsf(game_int.edit_zoom_ratio - 1.75f) < 1e-4f);
  CHECK(fabsf(game_int.game_zoom_ratio - 0.60f) < 1e-4f);

  const MtViewScaleResult game_frac = mt_view_resolve_scale((MtViewScaleQuery){
      .mode = MT_VIEW_SCALE_GAME,
      .view_w = 640.0f,
      .view_h = 360.0f,
      .edit_zoom = 40.0f,
      .edit_home_zoom = 40.0f,
      .game_zoom = 0.58f,
      .game_pixel_perfect = false,
      .base_width = 320,
      .base_height = 180,
  });
  CHECK(!game_frac.uses_integer_scale && !game_frac.game_pixel_perfect);
  CHECK(fabsf(game_frac.effective_zoom - 23.2f) < 1e-4f);
  CHECK(fabsf(game_frac.game_zoom_ratio - 0.58f) < 1e-4f);

  /* Viewport zoom (58%) vs texture scale ratio (23.2 / 32 = 0.725). */
  const float tex_ratio = mt_view_texture_scale_ratio(23.2f, 32U);
  CHECK(fabsf(tex_ratio - 0.725f) < 1e-4f);
  CHECK(mt_view_texture_scale_ratio(0.0f, 32U) == 0.0f);
  CHECK(mt_view_texture_scale_ratio(23.2f, 0U) == 0.0f);
  CHECK(mt_view_texture_scale_ratio(NAN, 32U) == 0.0f);

  /* Invalid / NaN scale inputs degrade safely without UB. */
  const MtViewScaleResult bad_scale = mt_view_resolve_scale((MtViewScaleQuery){
      .mode = MT_VIEW_SCALE_GAME,
      .view_w = NAN,
      .view_h = -5.0f,
      .edit_zoom = -10.0f,
      .edit_home_zoom = NAN,
      .game_zoom = INFINITY,
      .game_pixel_perfect = false,
      .base_width = 0,
      .base_height = 0,
  });
  CHECK(isfinite(bad_scale.effective_zoom) && bad_scale.effective_zoom > 0.0f);

  /* 2. Profile snap truth table. */
  CHECK(!mt_pixel_should_snap(MT_PIXEL_PROFILE_SMOOTH_2D, false));
  CHECK(!mt_pixel_should_snap(MT_PIXEL_PROFILE_SMOOTH_2D, true));
  CHECK(mt_pixel_should_snap(MT_PIXEL_PROFILE_PIXEL_ART, false));
  CHECK(mt_pixel_should_snap(MT_PIXEL_PROFILE_PIXEL_ART, true));
  CHECK(!mt_pixel_should_snap(MT_PIXEL_PROFILE_LEGACY, false));
  CHECK(mt_pixel_should_snap(MT_PIXEL_PROFILE_LEGACY, true));

  /* 3. Fractional zooms (25/50/58/75/100/150/200%) & moving camera pan. */
  static const float kZooms[7] = {0.25f, 0.50f, 0.58f, 0.75f,
                                  1.00f, 1.50f, 2.00f};
  for (size_t zi = 0U; zi < 7U; ++zi) {
    const float z = 40.0f * kZooms[zi];
    float prev_px_w = -1.0f, prev_px_h = -1.0f;
    float prev_rel_x = 0.0f, prev_rel_y = 0.0f;
    float prev_tile_w[4] = {-1.0f, -1.0f, -1.0f, -1.0f};
    bool smooth_had_subpixel = false;

    for (int f = 0; f < 40; ++f) {
      const float cam_x = (float)f * 0.037f + 0.113f;
      const float cam_y = -(float)f * 0.019f + 0.071f;
      const MtPixelAlignOrigin orig =
          mt_pixel_align_origin((MtPixelOriginQuery){
              .view_cx = 320.0f,
              .view_cy = 180.0f,
              .cam_x = cam_x,
              .cam_y = cam_y,
              .zoom = z,
          });

      /* Pixel Art pair: 0 width/height jitter, 0 subpixel edge error, 0 drift.
       */
      const MtPixelSpritePlacement a = mt_pixel_align_sprite(
          orig, (MtPixelSpriteInput){.world_x = -1.37f,
                                     .world_y = 0.23f,
                                     .scale_x = 1.0f,
                                     .scale_y = 1.0f,
                                     .zoom = z,
                                     .profile = MT_PIXEL_PROFILE_PIXEL_ART,
                                     .game_pixel_perfect = false});
      const MtPixelSpritePlacement b = mt_pixel_align_sprite(
          orig, (MtPixelSpriteInput){.world_x = 1.84f,
                                     .world_y = -0.41f,
                                     .scale_x = 0.73f,
                                     .scale_y = 0.73f,
                                     .zoom = z,
                                     .profile = MT_PIXEL_PROFILE_PIXEL_ART,
                                     .game_pixel_perfect = false});
      CHECK(a.snapped && b.snapped);
      const float left_a = a.center_x - a.size_w * 0.5f;
      const float top_a = a.center_y - a.size_h * 0.5f;
      const float left_b = b.center_x - b.size_w * 0.5f;
      const float top_b = b.center_y - b.size_h * 0.5f;
      CHECK(fabsf(left_a - roundf(left_a)) < 1e-4f);
      CHECK(fabsf(top_a - roundf(top_a)) < 1e-4f);
      CHECK(fabsf(left_b - roundf(left_b)) < 1e-4f);
      CHECK(fabsf(top_b - roundf(top_b)) < 1e-4f);
      if (f == 0) {
        prev_px_w = a.size_w;
        prev_px_h = a.size_h;
        prev_rel_x = b.center_x - a.center_x;
        prev_rel_y = b.center_y - a.center_y;
      } else {
        CHECK(a.size_w == prev_px_w && a.size_h == prev_px_h);
        CHECK(fabsf((b.center_x - a.center_x) - prev_rel_x) < 1e-4f);
        CHECK(fabsf((b.center_y - a.center_y) - prev_rel_y) < 1e-4f);
      }

      /* Smooth 2D stays continuous even when game_pixel_perfect == true. */
      const MtPixelSpritePlacement sm = mt_pixel_align_sprite(
          orig, (MtPixelSpriteInput){.world_x = 0.5f,
                                     .world_y = 0.5f,
                                     .scale_x = 1.0f,
                                     .scale_y = 1.0f,
                                     .zoom = z,
                                     .profile = MT_PIXEL_PROFILE_SMOOTH_2D,
                                     .game_pixel_perfect = true});
      CHECK(!sm.snapped);
      CHECK(fabsf(sm.center_x - (orig.smooth_x + 0.5f * z)) < 1e-4f);
      CHECK(fabsf(sm.size_w - z) < 1e-4f);
      if (fabsf(sm.center_x - roundf(sm.center_x)) > 0.05f)
        smooth_had_subpixel = true;

      /* Pixel Art 4-tile row: 0 gaps, 0 overlaps, 0 width jitter across pan. */
      MtPixelTileRect row[4];
      for (int c = 0; c < 4; ++c) {
        row[c] = mt_pixel_align_tile_rect(
            orig, (MtPixelTileInput){.world_x = (float)(c - 2),
                                     .world_y = 0.0f,
                                     .world_w = 1.0f,
                                     .world_h = 1.0f,
                                     .zoom = z,
                                     .profile = MT_PIXEL_PROFILE_PIXEL_ART,
                                     .game_pixel_perfect = false});
        CHECK(row[c].snapped);
        CHECK(fabsf(row[c].x - roundf(row[c].x)) < 1e-4f);
        CHECK(fabsf(row[c].y - roundf(row[c].y)) < 1e-4f);
        CHECK(fabsf(row[c].width - roundf(row[c].width)) < 1e-4f);
        CHECK(fabsf(row[c].height - roundf(row[c].height)) < 1e-4f);
        if (f == 0)
          prev_tile_w[c] = row[c].width;
        else
          CHECK(row[c].width == prev_tile_w[c]);
        if (c > 0)
          CHECK(fabsf((row[c - 1].x + row[c - 1].width) - row[c].x) < 1e-4f);
      }
    }
    CHECK(smooth_had_subpixel);
  }

  /* 4. Parallax alignment respects profile. */
  MtPixelParallaxPos ppos = mt_pixel_align_parallax_pos((MtPixelParallaxInput){
      .raw_x = 12.35f,
      .raw_y = 44.65f,
      .profile = MT_PIXEL_PROFILE_SMOOTH_2D,
      .game_pixel_perfect = true,
  });
  CHECK(fabsf(ppos.x - 12.35f) < 1e-4f && fabsf(ppos.y - 44.65f) < 1e-4f);
  ppos = mt_pixel_align_parallax_pos((MtPixelParallaxInput){
      .raw_x = 12.35f,
      .raw_y = 44.65f,
      .profile = MT_PIXEL_PROFILE_PIXEL_ART,
      .game_pixel_perfect = false,
  });
  CHECK(ppos.x == 12.0f && ppos.y == 45.0f);
  ppos = mt_pixel_align_parallax_pos((MtPixelParallaxInput){
      .raw_x = 12.35f,
      .raw_y = 44.65f,
      .profile = MT_PIXEL_PROFILE_LEGACY,
      .game_pixel_perfect = false,
  });
  CHECK(fabsf(ppos.x - 12.35f) < 1e-4f && fabsf(ppos.y - 44.65f) < 1e-4f);
  ppos = mt_pixel_align_parallax_pos((MtPixelParallaxInput){
      .raw_x = 12.35f,
      .raw_y = 44.65f,
      .profile = MT_PIXEL_PROFILE_LEGACY,
      .game_pixel_perfect = true,
  });
  CHECK(ppos.x == 12.0f && ppos.y == 45.0f);
}

int main(void) {
  test_level_counts_and_extents();
  test_chain_bytes_and_policy();
  test_sampler_spec_policy();
  test_color_space_and_alpha_awareness();
  test_odd_npot_and_1d_chains();
  test_atlas_bleed_and_padding_d164();
  test_pixel_snap_and_scale_d166();
  test_negative_guards();
  puts("RENDERER_MIPMAP_CPU_OK shapes=1D+NPOT color=sRGB+Linear "
       "alpha=Straight+Premul sampler_lod=1 atlas_pad=1 pixel_snap=1 "
       "negative=1");
  return 0;
}
