#include "mipmap.h"
#include "check.h"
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

int main(void) {
  test_level_counts_and_extents();
  test_chain_bytes_and_policy();
  test_sampler_spec_policy();
  test_color_space_and_alpha_awareness();
  test_odd_npot_and_1d_chains();
  test_negative_guards();
  puts("RENDERER_MIPMAP_CPU_OK shapes=1D+NPOT color=sRGB+Linear "
       "alpha=Straight+Premul sampler_lod=1 negative=1");
  return 0;
}
