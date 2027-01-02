#include "atlas_pad.h"
#include <math.h>

static double atlas_srgb_u8_to_linear(uint8_t value) {
  const double c = (double)value * (1.0 / 255.0);
  if (c <= 0.04045)
    return c / 12.92;
  return pow((c + 0.055) / 1.055, 2.4);
}

static uint8_t atlas_unit_to_u8(double value) {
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

static uint8_t atlas_linear_to_srgb_u8(double value) {
  if (!(value > 0.0))
    return 0U;
  if (value >= 1.0)
    return 255U;
  const double s = value <= 0.0031308 ? value * 12.92
                                      : 1.055 * pow(value, 1.0 / 2.4) - 0.055;
  return atlas_unit_to_u8(s);
}

static bool atlas_extent_bytes(MtMipExtent ext, size_t *out_bytes) {
  if (ext.width == 0U || ext.height == 0U)
    return false;
  const size_t w = (size_t)ext.width;
  const size_t h = (size_t)ext.height;
  if (w > SIZE_MAX / 4U || h > (SIZE_MAX / 4U) / w)
    return false;
  if (out_bytes)
    *out_bytes = w * h * 4U;
  return true;
}

static bool atlas_cell_in_bounds(MtAtlasCellRect cell, MtMipExtent ext) {
  return cell.w > 0U && cell.h > 0U && cell.x <= ext.width &&
         cell.w <= ext.width - cell.x && cell.y <= ext.height &&
         cell.h <= ext.height - cell.y;
}

static bool atlas_is_pow2(uint32_t v) { return v > 0U && (v & (v - 1U)) == 0U; }

static uint32_t atlas_resolve_align(MtAtlasPadSpec spec) {
  if (spec.align_px > 0U) {
    if (!atlas_is_pow2(spec.align_px) || spec.align_px > MT_ATLAS_MAX_ALIGN_PX)
      return 0U;
    return spec.align_px;
  }
  if (spec.pad_px == 0U)
    return 1U;
  uint32_t a = 1U;
  const uint32_t min_a = spec.pad_px * 2U;
  while (a < min_a && a < MT_ATLAS_MAX_ALIGN_PX)
    a <<= 1U;
  return a;
}

static bool atlas_round_up(uint32_t v, uint32_t align, uint32_t *out) {
  if (align == 0U)
    return false;
  const uint32_t rem = v % align;
  if (rem == 0U) {
    *out = v;
    return true;
  }
  const uint32_t add = align - rem;
  if (v > UINT32_MAX - add)
    return false;
  *out = v + add;
  return true;
}

bool mt_atlas_bleed_alpha_subrect_rgba8(uint8_t *rgba, MtMipExtent extent,
                                        MtAtlasCellRect rect,
                                        MtTextureColorSpace color_space) {
  if (!rgba || !atlas_extent_bytes(extent, nullptr) ||
      !atlas_cell_in_bounds(rect, extent))
    return false;
  if (color_space != MT_TEX_COLOR_SRGB && color_space != MT_TEX_COLOR_LINEAR)
    return false;

  const bool is_srgb = color_space == MT_TEX_COLOR_SRGB;
  double srgb_lut[256];
  if (is_srgb) {
    for (uint32_t i = 0U; i < 256U; ++i)
      srgb_lut[i] = atlas_srgb_u8_to_linear((uint8_t)i);
  }

  const uint32_t x_end = rect.x + rect.w;
  const uint32_t y_end = rect.y + rect.h;
  const size_t stride = (size_t)extent.width;

  /* Because pixels with alpha > 0 are never modified and pixels with
   * alpha == 0 keep alpha == 0, reading neighbors with alpha > 0 is strictly
   * order-independent and exact in-place with zero scratch memory. */
  for (uint32_t y = rect.y; y < y_end; ++y) {
    for (uint32_t x = rect.x; x < x_end; ++x) {
      const size_t off = ((size_t)y * stride + (size_t)x) * 4U;
      if (rgba[off + 3U] != 0U)
        continue;

      double sum_r = 0.0;
      double sum_g = 0.0;
      double sum_b = 0.0;
      double sum_w = 0.0;

      for (int dy = -1; dy <= 1; ++dy) {
        if ((dy < 0 && y == rect.y) || (dy > 0 && y + 1U >= y_end))
          continue;
        const uint32_t ny = (uint32_t)((int64_t)y + (int64_t)dy);
        for (int dx = -1; dx <= 1; ++dx) {
          if (dx == 0 && dy == 0)
            continue;
          if ((dx < 0 && x == rect.x) || (dx > 0 && x + 1U >= x_end))
            continue;
          const uint32_t nx = (uint32_t)((int64_t)x + (int64_t)dx);
          const size_t noff = ((size_t)ny * stride + (size_t)nx) * 4U;
          const uint8_t na = rgba[noff + 3U];
          if (na == 0U)
            continue;

          const double spatial = (dx == 0 || dy == 0) ? 2.0 : 1.0;
          const double w = spatial * ((double)na * (1.0 / 255.0));
          const double nr = is_srgb ? srgb_lut[rgba[noff + 0U]]
                                    : (double)rgba[noff + 0U] * (1.0 / 255.0);
          const double ng = is_srgb ? srgb_lut[rgba[noff + 1U]]
                                    : (double)rgba[noff + 1U] * (1.0 / 255.0);
          const double nb = is_srgb ? srgb_lut[rgba[noff + 2U]]
                                    : (double)rgba[noff + 2U] * (1.0 / 255.0);
          sum_r += nr * w;
          sum_g += ng * w;
          sum_b += nb * w;
          sum_w += w;
        }
      }

      if (sum_w > 1e-12) {
        const double inv = 1.0 / sum_w;
        const double rr = sum_r * inv;
        const double gg = sum_g * inv;
        const double bb = sum_b * inv;
        rgba[off + 0U] =
            is_srgb ? atlas_linear_to_srgb_u8(rr) : atlas_unit_to_u8(rr);
        rgba[off + 1U] =
            is_srgb ? atlas_linear_to_srgb_u8(gg) : atlas_unit_to_u8(gg);
        rgba[off + 2U] =
            is_srgb ? atlas_linear_to_srgb_u8(bb) : atlas_unit_to_u8(bb);
        rgba[off + 3U] = 0U;
      }
    }
  }
  return true;
}

bool mt_atlas_bleed_alpha_rgba8(uint8_t *rgba, MtMipExtent extent,
                                MtTextureColorSpace color_space) {
  return mt_atlas_bleed_alpha_subrect_rgba8(
      rgba, extent, (MtAtlasCellRect){0U, 0U, extent.width, extent.height},
      color_space);
}

typedef struct {
  const MtAtlasCellRect *cells;
  size_t cell_count;
  uint32_t pad_px;
  uint32_t align;
  uint32_t target_w;
  uint32_t max_dim;
} AtlasShelfQuery;

static bool atlas_simulate_shelf(const AtlasShelfQuery *q,
                                 MtMipExtent *out_used) {
  uint32_t cx = 0U;
  uint32_t cy = 0U;
  uint32_t shelf_h = 0U;
  uint32_t used_w = 0U;

  for (size_t i = 0U; i < q->cell_count; ++i) {
    uint32_t sw = 0U;
    uint32_t sh = 0U;
    if (!atlas_round_up(q->cells[i].w + q->pad_px * 2U, q->align, &sw) ||
        !atlas_round_up(q->cells[i].h + q->pad_px * 2U, q->align, &sh))
      return false;
    if (sw > q->target_w || sh > q->max_dim)
      return false;
    if (cx > 0U && cx + sw > q->target_w) {
      if (cy > q->max_dim - shelf_h)
        return false;
      cy += shelf_h;
      cx = 0U;
      shelf_h = 0U;
    }
    if (cy > q->max_dim - sh)
      return false;
    cx += sw;
    if (cx > used_w)
      used_w = cx;
    if (sh > shelf_h)
      shelf_h = sh;
  }
  if (cy > q->max_dim - shelf_h)
    return false;
  const uint32_t used_h = cy + shelf_h;
  if (used_w == 0U || used_h == 0U || used_w > q->max_dim ||
      used_h > q->max_dim)
    return false;
  *out_used = (MtMipExtent){used_w, used_h};
  return true;
}

bool mt_atlas_pad_plan(const MtAtlasCellRect *cells, size_t cell_count,
                       MtMipExtent src_extent, MtAtlasPadSpec spec,
                       MtAtlasPlacedCell *out_placed,
                       MtAtlasPadLayout *out_layout) {
  if (!cells || cell_count == 0U || !out_placed || !out_layout ||
      !atlas_extent_bytes(src_extent, nullptr))
    return false;
  if (spec.pad_px > MT_ATLAS_MAX_PAD_PX)
    return false;
  if (!mt_texture_options_valid((MtTextureCreateOptions){
          .color_space = spec.color_space,
          .alpha_mode = spec.alpha_mode,
          .mip_mode = MT_TEX_MIPS_ON,
      }))
    return false;

  const uint32_t align = atlas_resolve_align(spec);
  if (align == 0U)
    return false;
  const uint32_t max_dim =
      spec.max_sheet_dim > 0U ? spec.max_sheet_dim : MT_ATLAS_DEFAULT_MAX_DIM;
  if (max_dim < align)
    return false;

  uint32_t max_sw = 0U;
  uint64_t total_area = 0U;
  for (size_t i = 0U; i < cell_count; ++i) {
    const MtAtlasCellRect c = cells[i];
    if (!atlas_cell_in_bounds(c, src_extent))
      return false;
    if (c.w > UINT32_MAX - spec.pad_px * 2U ||
        c.h > UINT32_MAX - spec.pad_px * 2U)
      return false;
    uint32_t sw = 0U;
    uint32_t sh = 0U;
    if (!atlas_round_up(c.w + spec.pad_px * 2U, align, &sw) ||
        !atlas_round_up(c.h + spec.pad_px * 2U, align, &sh))
      return false;
    if (sw > max_dim || sh > max_dim)
      return false;
    if (sw > max_sw)
      max_sw = sw;
    const uint64_t cell_area = (uint64_t)sw * (uint64_t)sh;
    if (cell_area > UINT64_MAX - total_area)
      return false;
    total_area += cell_area;
  }

  /* Pick compact aligned shelf width near sqrt(total_area), growing up to
   * max_dim if needed to fit height within max_dim. */
  const uint32_t side_est = (uint32_t)ceil(sqrt((double)total_area));
  uint32_t target_w = max_sw;
  if (side_est > target_w)
    target_w = side_est;
  if (target_w > max_dim)
    target_w = max_dim;
  if (!atlas_round_up(target_w, align, &target_w))
    target_w = max_dim - (max_dim % align);
  if (target_w > max_dim)
    target_w = max_dim - (max_dim % align);
  if (target_w < max_sw)
    return false;

  MtMipExtent used_ext = {0U, 0U};
  bool packed = false;
  for (;;) {
    const AtlasShelfQuery query = {
        .cells = cells,
        .cell_count = cell_count,
        .pad_px = spec.pad_px,
        .align = align,
        .target_w = target_w,
        .max_dim = max_dim,
    };
    if (atlas_simulate_shelf(&query, &used_ext)) {
      packed = true;
      break;
    }
    const uint32_t cap_w = max_dim - (max_dim % align);
    if (target_w >= cap_w)
      break;
    uint32_t next_w = target_w <= cap_w / 2U ? target_w * 2U : cap_w;
    if (!atlas_round_up(next_w, align, &next_w) || next_w > cap_w)
      next_w = cap_w;
    if (next_w <= target_w)
      break;
    target_w = next_w;
  }
  if (!packed)
    return false;

  uint32_t aligned_w = 0U;
  uint32_t aligned_h = 0U;
  if (!atlas_round_up(used_ext.width, align, &aligned_w) ||
      !atlas_round_up(used_ext.height, align, &aligned_h) ||
      aligned_w > max_dim || aligned_h > max_dim)
    return false;

  size_t sheet_bytes = 0U;
  if (!atlas_extent_bytes((MtMipExtent){aligned_w, aligned_h}, &sheet_bytes))
    return false;

  /* Dry-run succeeded; commit outputs cleanly. */
  const float inv_w = 1.0f / (float)aligned_w;
  const float inv_h = 1.0f / (float)aligned_h;
  uint32_t cx = 0U;
  uint32_t cy = 0U;
  uint32_t shelf_h = 0U;
  for (size_t i = 0U; i < cell_count; ++i) {
    uint32_t sw = 0U;
    uint32_t sh = 0U;
    (void)atlas_round_up(cells[i].w + spec.pad_px * 2U, align, &sw);
    (void)atlas_round_up(cells[i].h + spec.pad_px * 2U, align, &sh);
    if (cx > 0U && cx + sw > target_w) {
      cy += shelf_h;
      cx = 0U;
      shelf_h = 0U;
    }
    const uint32_t ix = cx + spec.pad_px;
    const uint32_t iy = cy + spec.pad_px;
    out_placed[i] = (MtAtlasPlacedCell){
        .slot_x = cx,
        .slot_y = cy,
        .slot_w = sw,
        .slot_h = sh,
        .inner_x = ix,
        .inner_y = iy,
        .w = cells[i].w,
        .h = cells[i].h,
        .u0 = (float)ix * inv_w,
        .v0 = (float)iy * inv_h,
        .u1 = (float)(ix + cells[i].w) * inv_w,
        .v1 = (float)(iy + cells[i].h) * inv_h,
    };
    cx += sw;
    if (sh > shelf_h)
      shelf_h = sh;
  }

  *out_layout = (MtAtlasPadLayout){
      .sheet_w = aligned_w,
      .sheet_h = aligned_h,
      .sheet_bytes = sheet_bytes,
      .pad_px = spec.pad_px,
      .align_px = align,
  };
  return true;
}

bool mt_atlas_pad_build_rgba8(const MtAtlasPadBuildSpec *spec,
                              uint8_t *dst_rgba, size_t dst_cap) {
  if (!spec || !spec->src_rgba || !spec->cells || !spec->placed ||
      spec->cell_count == 0U || !dst_rgba)
    return false;
  if (!mt_texture_options_valid((MtTextureCreateOptions){
          .color_space = spec->spec.color_space,
          .alpha_mode = spec->spec.alpha_mode,
          .mip_mode = MT_TEX_MIPS_ON,
      }))
    return false;

  const MtMipExtent dst_ext = {spec->layout.sheet_w, spec->layout.sheet_h};
  size_t expect_bytes = 0U;
  if (!atlas_extent_bytes(spec->src_extent, nullptr) ||
      !atlas_extent_bytes(dst_ext, &expect_bytes) ||
      spec->layout.sheet_bytes != expect_bytes || dst_cap < expect_bytes)
    return false;

  /* Validate all source & destination bounds before mutating dst_rgba. */
  for (size_t i = 0U; i < spec->cell_count; ++i) {
    const MtAtlasCellRect src = spec->cells[i];
    const MtAtlasPlacedCell p = spec->placed[i];
    if (!atlas_cell_in_bounds(src, spec->src_extent))
      return false;
    if (p.w != src.w || p.h != src.h)
      return false;
    const MtAtlasCellRect slot_r = {p.slot_x, p.slot_y, p.slot_w, p.slot_h};
    const MtAtlasCellRect inner_r = {p.inner_x, p.inner_y, p.w, p.h};
    if (!atlas_cell_in_bounds(slot_r, dst_ext) ||
        !atlas_cell_in_bounds(inner_r, dst_ext))
      return false;
    if (p.inner_x < p.slot_x || p.inner_y < p.slot_y ||
        p.inner_x + p.w > p.slot_x + p.slot_w ||
        p.inner_y + p.h > p.slot_y + p.slot_h)
      return false;
  }

  for (size_t b = 0U; b < expect_bytes; ++b)
    dst_rgba[b] = 0U;

  const size_t src_stride = (size_t)spec->src_extent.width;
  const size_t dst_stride = (size_t)dst_ext.width;

  for (size_t i = 0U; i < spec->cell_count; ++i) {
    const MtAtlasCellRect src = spec->cells[i];
    const MtAtlasPlacedCell p = spec->placed[i];

    /* 1. Copy cell interior verbatim into padded inner rect. */
    for (uint32_t row = 0U; row < src.h; ++row) {
      const size_t s_row =
          ((size_t)(src.y + row) * src_stride + (size_t)src.x) * 4U;
      const size_t d_row =
          ((size_t)(p.inner_y + row) * dst_stride + (size_t)p.inner_x) * 4U;
      const size_t row_bytes = (size_t)src.w * 4U;
      for (size_t b = 0U; b < row_bytes; ++b)
        dst_rgba[d_row + b] = spec->src_rgba[s_row + b];
    }

    /* 2. For straight alpha, dilate foreground RGB into alpha==0 pixels
     *    strictly within the cell's inner rect (isolated from neighbors). */
    if (spec->spec.alpha_mode == MT_TEX_ALPHA_STRAIGHT) {
      const MtAtlasCellRect inner_r = {p.inner_x, p.inner_y, p.w, p.h};
      if (!mt_atlas_bleed_alpha_subrect_rgba8(dst_rgba, dst_ext, inner_r,
                                              spec->spec.color_space))
        return false;
    }

    /* 3. Extrude edges and corners across the entire aligned slot. */
    const uint32_t ix_max = p.inner_x + p.w - 1U;
    const uint32_t iy_max = p.inner_y + p.h - 1U;
    const uint32_t sx_end = p.slot_x + p.slot_w;
    const uint32_t sy_end = p.slot_y + p.slot_h;
    for (uint32_t dy = p.slot_y; dy < sy_end; ++dy) {
      const uint32_t cy =
          dy < p.inner_y ? p.inner_y : (dy > iy_max ? iy_max : dy);
      for (uint32_t dx = p.slot_x; dx < sx_end; ++dx) {
        if (dx >= p.inner_x && dx <= ix_max && dy >= p.inner_y && dy <= iy_max)
          continue;
        const uint32_t cx =
            dx < p.inner_x ? p.inner_x : (dx > ix_max ? ix_max : dx);
        const size_t coff = ((size_t)cy * dst_stride + (size_t)cx) * 4U;
        const size_t doff = ((size_t)dy * dst_stride + (size_t)dx) * 4U;
        dst_rgba[doff + 0U] = dst_rgba[coff + 0U];
        dst_rgba[doff + 1U] = dst_rgba[coff + 1U];
        dst_rgba[doff + 2U] = dst_rgba[coff + 2U];
        dst_rgba[doff + 3U] = dst_rgba[coff + 3U];
      }
    }
  }
  return true;
}
