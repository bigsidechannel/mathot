#include "atlas_pad.h"
#include "mipmap.h"
#include <math.h>

static double mip_srgb_u8_to_linear(uint8_t value) {
  const double c = (double)value * (1.0 / 255.0);
  if (c <= 0.04045)
    return c / 12.92;
  return pow((c + 0.055) / 1.055, 2.4);
}

static uint8_t mip_unit_to_u8(double value) {
  if (!(value > 0.0))
    return 0U;
  if (value >= 1.0)
    return 255U;
  const long rounded = lround(value * 255.0);
  if (rounded <= 0L)
    return 0U;
  if (rounded >= 255L)
    return 255U;
  return (uint8_t)rounded;
}

static uint8_t mip_linear_to_srgb_u8(double value) {
  if (!(value > 0.0))
    return 0U;
  if (value >= 1.0)
    return 255U;
  const double s = value <= 0.0031308 ? value * 12.92
                                      : 1.055 * pow(value, 1.0 / 2.4) - 0.055;
  return mip_unit_to_u8(s);
}

MtTextureCreateOptions mt_texture_options_default(void) {
  return (MtTextureCreateOptions){
      .color_space = MT_TEX_COLOR_SRGB,
      .alpha_mode = MT_TEX_ALPHA_STRAIGHT,
      .mip_mode = MT_TEX_MIPS_OFF,
  };
}

bool mt_texture_options_valid(MtTextureCreateOptions options) {
  const bool cs_ok = options.color_space == MT_TEX_COLOR_SRGB ||
                     options.color_space == MT_TEX_COLOR_LINEAR;
  const bool al_ok = options.alpha_mode == MT_TEX_ALPHA_STRAIGHT ||
                     options.alpha_mode == MT_TEX_ALPHA_PREMULTIPLIED;
  const bool mip_ok =
      options.mip_mode == MT_TEX_MIPS_OFF || options.mip_mode == MT_TEX_MIPS_ON;
  return cs_ok && al_ok && mip_ok;
}

uint32_t mt_mipmap_calc_levels(MtMipExtent extent, MtTextureMipMode mip_mode) {
  if (extent.width == 0U || extent.height == 0U)
    return 0U;
  if (mip_mode == MT_TEX_MIPS_OFF)
    return 1U;
  if (mip_mode != MT_TEX_MIPS_ON)
    return 0U;
  uint32_t max_dim =
      extent.width > extent.height ? extent.width : extent.height;
  uint32_t levels = 1U;
  while (max_dim > 1U) {
    max_dim >>= 1U;
    ++levels;
  }
  return levels;
}

MtMipExtent mt_mipmap_level_extent(MtMipExtent base, uint32_t level) {
  if (base.width == 0U || base.height == 0U)
    return (MtMipExtent){0U, 0U};
  if (level >= MT_MIP_MAX_LEVELS)
    return (MtMipExtent){1U, 1U};
  const uint32_t w = base.width >> level;
  const uint32_t h = base.height >> level;
  return (MtMipExtent){w > 0U ? w : 1U, h > 0U ? h : 1U};
}

bool mt_mipmap_chain_bytes(MtMipExtent base, uint32_t mip_levels,
                           size_t *out_bytes) {
  if (!out_bytes || base.width == 0U || base.height == 0U || mip_levels == 0U ||
      mip_levels > MT_MIP_MAX_LEVELS)
    return false;
  const uint32_t max_levels = mt_mipmap_calc_levels(base, MT_TEX_MIPS_ON);
  if (mip_levels > max_levels)
    return false;
  size_t total = 0U;
  for (uint32_t level = 0U; level < mip_levels; ++level) {
    const MtMipExtent ext = mt_mipmap_level_extent(base, level);
    const size_t w = (size_t)ext.width;
    const size_t h = (size_t)ext.height;
    if (w > SIZE_MAX / 4U || h > (SIZE_MAX / 4U) / w)
      return false;
    const size_t level_bytes = w * h * 4U;
    if (level_bytes > SIZE_MAX - total)
      return false;
    total += level_bytes;
  }
  *out_bytes = total;
  return true;
}

bool mt_mipmap_has_transparency(const uint8_t *rgba, MtMipExtent extent) {
  if (!rgba || extent.width == 0U || extent.height == 0U)
    return false;
  const size_t w = (size_t)extent.width;
  const size_t h = (size_t)extent.height;
  if (w > SIZE_MAX / 4U || h > (SIZE_MAX / 4U) / w)
    return false;
  const size_t pixels = w * h;
  for (size_t i = 0U; i < pixels; ++i) {
    if (rgba[i * 4U + 3U] < 255U)
      return true;
  }
  return false;
}

MtTextureMipPath mt_mipmap_choose_path(MtMipPathQuery query) {
  if (query.mip_levels <= 1U)
    return MT_TEX_MIP_PATH_SINGLE;
  if (query.alpha_mode == MT_TEX_ALPHA_STRAIGHT && query.has_transparency)
    return MT_TEX_MIP_PATH_CPU_ALPHA_AWARE;
  if (!query.device_supports_linear_blit)
    return MT_TEX_MIP_PATH_CPU_FALLBACK;
  return MT_TEX_MIP_PATH_GPU_BLIT;
}

MtTextureSamplerSpec mt_mipmap_sampler_spec(MtTextureSamplerQuery query) {
  if (query.nearest) {
    return (MtTextureSamplerSpec){
        .linear_filter = false,
        .trilinear = false,
        .max_lod_level = 0U,
        .min_lod = 0.0f,
        .max_lod = 0.0f,
    };
  }
  uint32_t levels = query.mip_levels;
  if (query.view_level_count < levels)
    levels = query.view_level_count;
  if (levels <= 1U) {
    return (MtTextureSamplerSpec){
        .linear_filter = true,
        .trilinear = false,
        .max_lod_level = 0U,
        .min_lod = 0.0f,
        .max_lod = 0.0f,
    };
  }
  if (levels > MT_MIP_MAX_LEVELS)
    levels = MT_MIP_MAX_LEVELS;
  const uint32_t max_level = levels - 1U;
  return (MtTextureSamplerSpec){
      .linear_filter = true,
      .trilinear = true,
      .max_lod_level = max_level,
      .min_lod = 0.0f,
      .max_lod = (float)max_level,
  };
}

bool mt_mipmap_downsample_rgba8(const MtMipDownsampleSpec *spec,
                                uint8_t *dst_rgba) {
  if (!spec || !spec->src_rgba || !dst_rgba || spec->src_extent.width == 0U ||
      spec->src_extent.height == 0U || spec->dst_extent.width == 0U ||
      spec->dst_extent.height == 0U)
    return false;
  const MtTextureCreateOptions opts = {
      .color_space = spec->color_space,
      .alpha_mode = spec->alpha_mode,
      .mip_mode = MT_TEX_MIPS_ON,
  };
  if (!mt_texture_options_valid(opts))
    return false;
  const uint32_t sw = spec->src_extent.width;
  const uint32_t sh = spec->src_extent.height;
  const uint32_t dw = spec->dst_extent.width;
  const uint32_t dh = spec->dst_extent.height;
  if ((size_t)sw > SIZE_MAX / 4U || (size_t)sh > (SIZE_MAX / 4U) / (size_t)sw ||
      (size_t)dw > SIZE_MAX / 4U || (size_t)dh > (SIZE_MAX / 4U) / (size_t)dw)
    return false;

  const bool is_srgb = spec->color_space == MT_TEX_COLOR_SRGB;
  const bool is_straight = spec->alpha_mode == MT_TEX_ALPHA_STRAIGHT;
  double srgb_lut[256];
  if (is_srgb) {
    for (uint32_t i = 0U; i < 256U; ++i)
      srgb_lut[i] = mip_srgb_u8_to_linear((uint8_t)i);
  }

  for (uint32_t dy = 0U; dy < dh; ++dy) {
    const double y0 = ((double)dy * (double)sh) / (double)dh;
    const double y1 = ((double)(dy + 1U) * (double)sh) / (double)dh;
    const uint32_t sy_begin = (uint32_t)floor(y0);
    uint32_t sy_end = (uint32_t)ceil(y1);
    if (sy_end > sh)
      sy_end = sh;

    for (uint32_t dx = 0U; dx < dw; ++dx) {
      const double x0 = ((double)dx * (double)sw) / (double)dw;
      const double x1 = ((double)(dx + 1U) * (double)sw) / (double)dw;
      const uint32_t sx_begin = (uint32_t)floor(x0);
      uint32_t sx_end = (uint32_t)ceil(x1);
      if (sx_end > sw)
        sx_end = sw;

      double sum_r = 0.0;
      double sum_g = 0.0;
      double sum_b = 0.0;
      double sum_a = 0.0;
      double sum_w = 0.0;

      for (uint32_t sy = sy_begin; sy < sy_end; ++sy) {
        const double oy0 = (double)sy > y0 ? (double)sy : y0;
        const double oy1 = (double)(sy + 1U) < y1 ? (double)(sy + 1U) : y1;
        const double wy = oy1 - oy0;
        if (wy <= 0.0)
          continue;

        for (uint32_t sx = sx_begin; sx < sx_end; ++sx) {
          const double ox0 = (double)sx > x0 ? (double)sx : x0;
          const double ox1 = (double)(sx + 1U) < x1 ? (double)(sx + 1U) : x1;
          const double wx = ox1 - ox0;
          if (wx <= 0.0)
            continue;

          const double w = wx * wy;
          const size_t soff = ((size_t)sy * (size_t)sw + (size_t)sx) * 4U;
          const uint8_t *px = spec->src_rgba + soff;
          const double a = (double)px[3] * (1.0 / 255.0);
          const double r =
              is_srgb ? srgb_lut[px[0]] : (double)px[0] * (1.0 / 255.0);
          const double g =
              is_srgb ? srgb_lut[px[1]] : (double)px[1] * (1.0 / 255.0);
          const double b =
              is_srgb ? srgb_lut[px[2]] : (double)px[2] * (1.0 / 255.0);

          sum_w += w;
          sum_a += a * w;
          if (is_straight) {
            const double aw = a * w;
            sum_r += r * aw;
            sum_g += g * aw;
            sum_b += b * aw;
          } else {
            sum_r += r * w;
            sum_g += g * w;
            sum_b += b * w;
          }
        }
      }

      const double out_a = sum_w > 0.0 ? sum_a / sum_w : 0.0;
      double out_r = 0.0;
      double out_g = 0.0;
      double out_b = 0.0;
      if (is_straight) {
        if (sum_a > 1e-12) {
          out_r = sum_r / sum_a;
          out_g = sum_g / sum_a;
          out_b = sum_b / sum_a;
        }
      } else if (sum_w > 0.0) {
        out_r = sum_r / sum_w;
        out_g = sum_g / sum_w;
        out_b = sum_b / sum_w;
      }

      const size_t doff = ((size_t)dy * (size_t)dw + (size_t)dx) * 4U;
      dst_rgba[doff + 0U] =
          is_srgb ? mip_linear_to_srgb_u8(out_r) : mip_unit_to_u8(out_r);
      dst_rgba[doff + 1U] =
          is_srgb ? mip_linear_to_srgb_u8(out_g) : mip_unit_to_u8(out_g);
      dst_rgba[doff + 2U] =
          is_srgb ? mip_linear_to_srgb_u8(out_b) : mip_unit_to_u8(out_b);
      dst_rgba[doff + 3U] = mip_unit_to_u8(out_a);
    }
  }
  return true;
}

bool mt_mipmap_build_chain_rgba8(const MtMipChainSpec *spec, uint8_t *dst_chain,
                                 size_t dst_cap) {
  if (!spec || !spec->base_rgba || !dst_chain ||
      !mt_texture_options_valid(spec->options))
    return false;
  size_t required = 0U;
  if (!mt_mipmap_chain_bytes(spec->base_extent, spec->mip_levels, &required) ||
      dst_cap < required)
    return false;

  const size_t base_bytes =
      (size_t)spec->base_extent.width * (size_t)spec->base_extent.height * 4U;
  for (size_t i = 0U; i < base_bytes; ++i)
    dst_chain[i] = spec->base_rgba[i];
  if (spec->options.alpha_mode == MT_TEX_ALPHA_STRAIGHT &&
      !mt_atlas_bleed_alpha_rgba8(dst_chain, spec->base_extent,
                                  spec->options.color_space))
    return false;

  size_t prev_offset = 0U;
  MtMipExtent prev_ext = spec->base_extent;
  size_t cur_offset = base_bytes;
  for (uint32_t level = 1U; level < spec->mip_levels; ++level) {
    const MtMipExtent cur_ext =
        mt_mipmap_level_extent(spec->base_extent, level);
    const MtMipDownsampleSpec step = {
        .src_rgba = dst_chain + prev_offset,
        .src_extent = prev_ext,
        .dst_extent = cur_ext,
        .color_space = spec->options.color_space,
        .alpha_mode = spec->options.alpha_mode,
    };
    if (!mt_mipmap_downsample_rgba8(&step, dst_chain + cur_offset))
      return false;
    if (spec->options.alpha_mode == MT_TEX_ALPHA_STRAIGHT &&
        !mt_atlas_bleed_alpha_rgba8(dst_chain + cur_offset, cur_ext,
                                    spec->options.color_space))
      return false;
    prev_offset = cur_offset;
    prev_ext = cur_ext;
    cur_offset += (size_t)cur_ext.width * (size_t)cur_ext.height * 4U;
  }
  return true;
}
