#ifndef MATHOT_RENDERER_MIPMAP_H
#define MATHOT_RENDERER_MIPMAP_H

#include <mathot/renderer.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file mipmap.h
 * @brief Internal allocation-free mipmap level calculation, policy selection,
 *        and color-space / alpha-aware RGBA8 downsampling.
 *
 * Shared between the Vulkan texture uploader, the Studio/Player asset runtime,
 * and headless CPU/GPU tests without exposing internal types in the public
 * C23 SDK (`include/mathot/`).
 */

/** @brief Maximum mip levels supported for 2D textures (`2^31`). */
enum : uint32_t {
  MT_MIP_MAX_LEVELS = 32U,
};

/** @brief Texture color space encoding for GPU format and mip filtering. */
typedef enum : uint32_t {
  MT_TEX_COLOR_SRGB = 0U,  /**< sRGB-encoded color texture (R8G8B8A8_SRGB). */
  MT_TEX_COLOR_LINEAR = 1U /**< Linear data/color texture (R8G8B8A8_UNORM). */
} MtTextureColorSpace;

/** @brief Texture alpha association mode for mipmap filtering. */
typedef enum : uint32_t {
  MT_TEX_ALPHA_STRAIGHT = 0U,     /**< Straight (unassociated) alpha. */
  MT_TEX_ALPHA_PREMULTIPLIED = 1U /**< Premultiplied (associated) alpha. */
} MtTextureAlphaMode;

/** @brief Texture mip chain preference. */
typedef enum : uint32_t {
  MT_TEX_MIPS_OFF = 0U, /**< Single mip level only (`mipLevels = 1`). */
  MT_TEX_MIPS_ON = 1U   /**< Full mip chain `floor(log2(max(w, h))) + 1`. */
} MtTextureMipMode;

/** @brief Mip chain generation strategy chosen during GPU upload. */
typedef enum : uint32_t {
  MT_TEX_MIP_PATH_SINGLE = 0U,          /**< Single level (no mip gen). */
  MT_TEX_MIP_PATH_GPU_BLIT = 1U,        /**< Vulkan linear blit chain. */
  MT_TEX_MIP_PATH_CPU_ALPHA_AWARE = 2U, /**< CPU straight-alpha linear mip. */
  MT_TEX_MIP_PATH_CPU_FALLBACK = 3U     /**< CPU fallback (no linear blit). */
} MtTextureMipPath;

/** @brief Internal options for creating a GPU texture. */
typedef struct {
  MtTextureColorSpace color_space; /**< Source color space. */
  MtTextureAlphaMode alpha_mode;   /**< Alpha association mode. */
  MtTextureMipMode mip_mode;       /**< Mip chain mode. */
} MtTextureCreateOptions;

/** @brief Inputs to deterministic sampler filter and LOD bound selection. */
typedef struct {
  uint32_t mip_levels;       /**< Allocated VkImage mipLevels (>= 1). */
  uint32_t view_level_count; /**< VkImageView subresource levelCount (>= 1). */
  bool nearest;              /**< True for Pixel Art / nearest filtering. */
} MtTextureSamplerQuery;

/** @brief Sampler filter, mipmap mode, and LOD bounds for a texture. */
typedef struct {
  bool linear_filter; /**< True for linear min/mag, false for nearest. */
  bool trilinear;     /**< True for linear mipmap mode, false for nearest. */
  uint32_t max_lod_level; /**< Integer max mip index (`0 .. effective - 1`). */
  float min_lod;          /**< Minimum LOD clamp (always 0.0f). */
  float max_lod;          /**< Maximum LOD clamp (`(float)max_lod_level`). */
} MtTextureSamplerSpec;

/** @brief Inspectable mip metadata recorded on a live GPU texture. */
typedef struct {
  uint32_t width;                       /**< Base mip 0 width in pixels. */
  uint32_t height;                      /**< Base mip 0 height in pixels. */
  uint32_t mip_levels;                  /**< Allocated VkImage mipLevels. */
  uint32_t view_level_count;            /**< VkImageView levelCount. */
  uint64_t vram_bytes;                  /**< Allocated VkDeviceMemory bytes. */
  MtTextureColorSpace color_space;      /**< Active color space. */
  MtTextureAlphaMode alpha_mode;        /**< Active alpha mode. */
  MtTextureMipMode mip_mode;            /**< Requested mip mode. */
  MtTextureMipPath mip_path;            /**< Generation path used on upload. */
  MtTextureSamplerSpec linear_sampler;  /**< Linear/trilinear sampler spec. */
  MtTextureSamplerSpec nearest_sampler; /**< Nearest/Pixel Art sampler spec. */
} MtTextureMipInfo;

/** @brief Positive 2D pixel dimensions for mipmap helpers. */
typedef struct {
  uint32_t width;  /**< Width in pixels. */
  uint32_t height; /**< Height in pixels. */
} MtMipExtent;

/** @brief Inputs to the deterministic mip generation path selector. */
typedef struct {
  uint32_t mip_levels;           /**< Computed mip level count. */
  MtTextureAlphaMode alpha_mode; /**< Texture alpha association mode. */
  bool has_transparency;         /**< True if any base pixel has alpha < 255. */
  bool device_supports_linear_blit; /**< True if format supports linear blit. */
} MtMipPathQuery;

/** @brief Inputs to single-step RGBA8 box downsampling. */
typedef struct {
  const uint8_t *src_rgba;         /**< Source level RGBA8 pixels. */
  MtMipExtent src_extent;          /**< Source level dimensions. */
  MtMipExtent dst_extent;          /**< Destination level dimensions. */
  MtTextureColorSpace color_space; /**< Color space for linear-light filter. */
  MtTextureAlphaMode alpha_mode;   /**< Alpha handling mode. */
} MtMipDownsampleSpec;

/** @brief Inputs to full RGBA8 mip chain generation into a caller buffer. */
typedef struct {
  const uint8_t *base_rgba;       /**< Base mip 0 RGBA8 pixels. */
  MtMipExtent base_extent;        /**< Base mip 0 dimensions. */
  uint32_t mip_levels;            /**< Total mip levels to build (>= 1). */
  MtTextureCreateOptions options; /**< Color space, alpha, and mip options. */
} MtMipChainSpec;

/** @brief Returns legacy default texture options (sRGB, straight, mips OFF). */
[[nodiscard]] MtTextureCreateOptions mt_texture_options_default(void);

/** @brief Validates enum values in MtTextureCreateOptions. */
[[nodiscard]] bool mt_texture_options_valid(MtTextureCreateOptions options);

/** @brief Computes exact Vulkan mip level count for dimensions and mode.
 *
 * Returns 0 for invalid dimensions (0 width/height) or invalid mip_mode.
 * Returns 1 when `mip_mode == MT_TEX_MIPS_OFF` or extent is `1x1`.
 * Returns `floor(log2(max(w, h))) + 1` when `mip_mode == MT_TEX_MIPS_ON`.
 */
[[nodiscard]] uint32_t mt_mipmap_calc_levels(MtMipExtent extent,
                                             MtTextureMipMode mip_mode);

/** @brief Computes dimensions of mip level `level` (`max(1, base >> level)`).
 * Returns `{0, 0}` if `base` has a zero dimension.
 */
[[nodiscard]] MtMipExtent mt_mipmap_level_extent(MtMipExtent base,
                                                 uint32_t level);

/** @brief Computes total tightly packed RGBA8 bytes for `mip_levels` levels.
 * Rejects invalid dimensions/level counts and `size_t` overflow.
 */
[[nodiscard]] bool mt_mipmap_chain_bytes(MtMipExtent base, uint32_t mip_levels,
                                         size_t *out_bytes);

/** @brief Returns true if any RGBA8 pixel in `rgba` has alpha < 255. */
[[nodiscard]] bool mt_mipmap_has_transparency(const uint8_t *rgba,
                                              MtMipExtent extent);

/** @brief Deterministically selects GPU blit vs CPU mip generation path. */
[[nodiscard]] MtTextureMipPath mt_mipmap_choose_path(MtMipPathQuery query);

/** @brief Computes exact sampler filter, mipmap mode, and LOD bounds.
 *
 * Clamps `mip_levels` against `view_level_count` and `MT_MIP_MAX_LEVELS`.
 * Single-level textures (`<= 1`) and `nearest == true` always clamp
 * `min_lod = 0.0f`, `max_lod = 0.0f`, `trilinear = false`.
 * Multi-level linear textures (`> 1`, `nearest == false`) enable trilinear
 * filtering with `min_lod = 0.0f` and `max_lod = (float)(effective - 1)`.
 */
[[nodiscard]] MtTextureSamplerSpec
mt_mipmap_sampler_spec(MtTextureSamplerQuery query);

/** @brief Downsamples one RGBA8 mip level using continuous box coverage.
 *
 * Handles even, odd/NPOT, and 1D extents cleanly without dropping border
 * texels. Filters in linear light for sRGB textures and weights RGB by alpha
 * for straight alpha to prevent dark haloing around transparent edges.
 */
[[nodiscard]] bool mt_mipmap_downsample_rgba8(const MtMipDownsampleSpec *spec,
                                              uint8_t *dst_rgba);

/** @brief Builds a tightly packed RGBA8 mip chain (`0 .. mip_levels - 1`).
 *
 * Writes level 0 followed immediately by levels `1 .. mip_levels - 1` into
 * `dst_chain` (`dst_cap >= mt_mipmap_chain_bytes(...)`). Leaves `dst_chain`
 * untouched on validation failure.
 */
[[nodiscard]] bool mt_mipmap_build_chain_rgba8(const MtMipChainSpec *spec,
                                               uint8_t *dst_chain,
                                               size_t dst_cap);

#ifdef MATHOT_HAS_GRAPHICS
/** @brief Internal graphics API creating a GPU texture with mip/color options.
 */
[[nodiscard]] MtResult mt_texture_create_ex(MtRenderer *renderer, MtImage image,
                                            MtTextureCreateOptions options,
                                            MtTexture *out);

/** @brief Queries mip metadata of a live GPU texture handle. */
[[nodiscard]] bool mt_texture_get_mip_info(const MtRenderer *renderer,
                                           MtTexture texture,
                                           MtTextureMipInfo *out);
#endif

#endif
