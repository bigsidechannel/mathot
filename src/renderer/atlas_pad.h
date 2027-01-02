#ifndef MATHOT_RENDERER_ATLAS_PAD_H
#define MATHOT_RENDERER_ATLAS_PAD_H

#include "mipmap.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file atlas_pad.h
 * @brief Internal allocation-free atlas edge padding (extrude) and
 *        alpha-aware transparent-edge color dilation for RGBA8 textures.
 *
 * Shared by the mipmap chain builder, sprite atlas loader, external map
 * tilesheet loader, and headless CPU/GPU tests without exposing internal
 * symbols in the public C23 SDK (`include/mathot/`).
 */

/** @brief Fixed limits and defaults for padded atlas sheet layouts. */
enum : uint32_t {
  MT_ATLAS_DEFAULT_PAD_PX = 4U,     /**< Default extrude border per side. */
  MT_ATLAS_MAX_PAD_PX = 16U,        /**< Maximum extrude border per side. */
  MT_ATLAS_MAX_ALIGN_PX = 32U,      /**< Maximum mip-boundary slot alignment. */
  MT_ATLAS_DEFAULT_MAX_DIM = 4096U, /**< Default max padded sheet dimension. */
};

/** @brief Source sub-rectangle of one frame or tile inside an atlas PNG. */
typedef struct {
  uint32_t x; /**< Source X offset in pixels. */
  uint32_t y; /**< Source Y offset in pixels. */
  uint32_t w; /**< Source width in pixels (> 0). */
  uint32_t h; /**< Source height in pixels (> 0). */
} MtAtlasCellRect;

/** @brief Placed frame or tile slot inside a padded GPU atlas sheet. */
typedef struct {
  uint32_t slot_x;  /**< Outer padded slot X in pixels (aligned). */
  uint32_t slot_y;  /**< Outer padded slot Y in pixels (aligned). */
  uint32_t slot_w;  /**< Outer padded slot width in pixels (aligned). */
  uint32_t slot_h;  /**< Outer padded slot height in pixels (aligned). */
  uint32_t inner_x; /**< Inner unpadded content X in pixels. */
  uint32_t inner_y; /**< Inner unpadded content Y in pixels. */
  uint32_t w;       /**< Inner content width in pixels. */
  uint32_t h;       /**< Inner content height in pixels. */
  float u0;         /**< Normalized left UV coordinate. */
  float v0;         /**< Normalized top UV coordinate. */
  float u1;         /**< Normalized right UV coordinate. */
  float v1;         /**< Normalized bottom UV coordinate. */
} MtAtlasPlacedCell;

/** @brief Options controlling atlas edge extrusion and alpha-aware filtering.
 */
typedef struct {
  uint32_t pad_px;                 /**< Extrude border per side (0..16). */
  uint32_t align_px;               /**< Power-of-2 slot align (0 = auto). */
  uint32_t max_sheet_dim;          /**< Max output sheet side (0 = 4096). */
  MtTextureColorSpace color_space; /**< Source color space. */
  MtTextureAlphaMode alpha_mode;   /**< Alpha association mode. */
} MtAtlasPadSpec;

/** @brief Computed output dimensions and byte requirement for a padded atlas.
 */
typedef struct {
  uint32_t sheet_w;   /**< Padded sheet width in pixels. */
  uint32_t sheet_h;   /**< Padded sheet height in pixels. */
  size_t sheet_bytes; /**< Tight RGBA8 byte size (`sheet_w * sheet_h * 4`). */
  uint32_t pad_px;    /**< Active extrude border per side. */
  uint32_t align_px;  /**< Active mip-boundary slot alignment. */
} MtAtlasPadLayout;

/** @brief Inputs for building a padded, extruded, alpha-bled RGBA8 sheet. */
typedef struct {
  const uint8_t *src_rgba;         /**< Source RGBA8 atlas image pixels. */
  MtMipExtent src_extent;          /**< Source RGBA8 image dimensions. */
  const MtAtlasCellRect *cells;    /**< Source cell rectangles. */
  const MtAtlasPlacedCell *placed; /**< Planned output placements. */
  size_t cell_count;               /**< Number of cells (> 0). */
  MtAtlasPadSpec spec;             /**< Color space, alpha, and pad options. */
  MtAtlasPadLayout layout;         /**< Planned output sheet layout. */
} MtAtlasPadBuildSpec;

/** @brief In-place 8-connected alpha-aware RGB dilation inside a sub-rectangle.
 *
 * For every pixel with `alpha == 0` inside `rect`, computes the linear-light
 * (when sRGB) alpha-weighted average RGB of its 8-connected neighbors inside
 * `rect` that have `alpha > 0`, writing the dilated RGB while strictly keeping
 * `alpha == 0`. Never modifies pixels with `alpha > 0` or pixels outside
 * `rect`. Zero heap allocation and strictly order-independent.
 */
[[nodiscard]] bool
mt_atlas_bleed_alpha_subrect_rgba8(uint8_t *rgba, MtMipExtent extent,
                                   MtAtlasCellRect rect,
                                   MtTextureColorSpace color_space);

/** @brief In-place 8-connected alpha-aware RGB dilation across a full image. */
[[nodiscard]] bool mt_atlas_bleed_alpha_rgba8(uint8_t *rgba, MtMipExtent extent,
                                              MtTextureColorSpace color_space);

/** @brief Plans a mip-aligned, edge-padded atlas layout with zero heap usage.
 *
 * Leaves `out_placed` and `out_layout` completely untouched on any validation
 * or capacity error.
 */
[[nodiscard]] bool mt_atlas_pad_plan(const MtAtlasCellRect *cells,
                                     size_t cell_count, MtMipExtent src_extent,
                                     MtAtlasPadSpec spec,
                                     MtAtlasPlacedCell *out_placed,
                                     MtAtlasPadLayout *out_layout);

/** @brief Builds a padded, extruded, alpha-bled RGBA8 atlas sheet.
 *
 * Copies each cell into its inner rect, performs per-cell straight-alpha RGB
 * dilation isolated from neighboring cells, and extrudes edge/corner texels
 * across the entire aligned slot. Leaves `dst_rgba` untouched on error.
 */
[[nodiscard]] bool mt_atlas_pad_build_rgba8(const MtAtlasPadBuildSpec *spec,
                                            uint8_t *dst_rgba, size_t dst_cap);

#endif
