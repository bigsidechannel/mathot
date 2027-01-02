#ifndef MATHOT_EDITOR_ASSETS_H
#define MATHOT_EDITOR_ASSETS_H

#include <mathot/log.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file editor_assets.h
 * @brief Allocation-free per-asset import metadata model and strict codec.
 *
 * Defines deterministic import preferences (profile, color space, alpha mode,
 * and mip preference) for texture/image assets with zero heap allocation and
 * no SDL3 or Vulkan dependencies. Shared by Studio, the standalone player
 * runtime, packager/auditor tools, and headless unit tests.
 */

/** @brief Fixed limits for asset import metadata formatting and parsing. */
enum : uint32_t {
  MT_ASSET_META_LINE_MAX = 256U,  /**< Maximum serialized import= line bytes. */
  MT_ASSET_IMPORT_PATH_MAX = 192U /**< Maximum relative asset path bytes. */
};

/** @brief Asset rendering/filtering profile stored on import. */
typedef enum : uint32_t {
  MT_ASSET_PROFILE_LEGACY = 0U,    /**< Unspecified/legacy project default. */
  MT_ASSET_PROFILE_SMOOTH_2D = 1U, /**< Smooth 2D art (default: mips ON). */
  MT_ASSET_PROFILE_PIXEL_ART = 2U  /**< Pixel Art (default: mips OFF). */
} MtAssetProfile;

/** @brief Source color space encoding of an image asset. */
typedef enum : uint32_t {
  MT_ASSET_COLOR_SRGB = 0U,  /**< sRGB color-encoded image data. */
  MT_ASSET_COLOR_LINEAR = 1U /**< Linear non-color or linear color data. */
} MtAssetColorSpace;

/** @brief Alpha channel association mode of an image asset. */
typedef enum : uint32_t {
  MT_ASSET_ALPHA_STRAIGHT = 0U,     /**< Straight (unassociated) alpha. */
  MT_ASSET_ALPHA_PREMULTIPLIED = 1U /**< Premultiplied (associated) alpha. */
} MtAssetAlphaMode;

/** @brief Mipmap generation/sampling preference for an image asset. */
typedef enum : uint32_t {
  MT_ASSET_MIPS_OFF = 0U, /**< Single mip level only (no mip chain). */
  MT_ASSET_MIPS_ON = 1U   /**< Enable mip chain when supported by renderer. */
} MtAssetMipMode;

/** @brief Detailed validation/codec status for asset import metadata. */
typedef enum : uint32_t {
  MT_ASSET_META_OK = 0U,
  MT_ASSET_META_ERR_INVALID_ARG = 1U,
  MT_ASSET_META_ERR_INVALID_PROFILE = 2U,
  MT_ASSET_META_ERR_INVALID_COLOR_SPACE = 3U,
  MT_ASSET_META_ERR_INVALID_ALPHA_MODE = 4U,
  MT_ASSET_META_ERR_INVALID_MIP_MODE = 5U,
  MT_ASSET_META_ERR_INVALID_FORMAT = 6U,
  MT_ASSET_META_ERR_BUFFER_TOO_SMALL = 7U
} MtAssetMetaStatus;

/** @brief Per-asset deterministic import preferences (zero heap allocation). */
typedef struct {
  MtAssetProfile profile;        /**< Display/filtering profile. */
  MtAssetColorSpace color_space; /**< Source color space. */
  MtAssetAlphaMode alpha_mode;   /**< Alpha channel association mode. */
  MtAssetMipMode mip_mode;       /**< Mip chain preference. */
  bool has_explicit;             /**< True when explicitly configured/loaded. */
} MtAssetImportMeta;

/** @brief Output buffer descriptor for formatted import metadata lines. */
typedef struct {
  char *buf;       /**< Destination NUL-terminated text buffer. */
  size_t cap;      /**< Buffer capacity in bytes (including NUL). */
  size_t *out_len; /**< Optional output length in bytes (excluding NUL). */
} MtAssetTextOut;

/** @brief Pair of import metadata records for equality checks. */
typedef struct {
  const MtAssetImportMeta *lhs; /**< Left-hand metadata record. */
  const MtAssetImportMeta *rhs; /**< Right-hand metadata record. */
} MtAssetImportMetaPair;

/** @brief Returns legacy fallback metadata (LEGACY, sRGB, Straight, Mips OFF,
 *         has_explicit=false) used for old projects without import metadata. */
[[nodiscard]] MtAssetImportMeta mt_asset_import_meta_legacy(void);

/** @brief Returns canonical explicit defaults for a given profile.
 *
 * Smooth 2D defaults to sRGB, Straight alpha, Mips ON.
 * Pixel Art defaults to sRGB, Straight alpha, Mips OFF.
 * Legacy defaults to sRGB, Straight alpha, Mips OFF.
 * Invalid enum inputs fall back to mt_asset_import_meta_legacy().
 */
[[nodiscard]] MtAssetImportMeta
mt_asset_import_meta_for_profile(MtAssetProfile profile);

/** @brief Returns default explicit metadata for newly imported 2D images
 *         (Smooth 2D, sRGB, Straight alpha, Mips ON, has_explicit=true). */
[[nodiscard]] MtAssetImportMeta mt_asset_import_meta_default_import(void);

/** @brief Validates all enum fields of an import metadata record. */
[[nodiscard]] MtResult
mt_asset_import_meta_validate(const MtAssetImportMeta *meta,
                              MtAssetMetaStatus *out_status);

/** @brief Returns canonical ASCII token for a profile, or nullptr if invalid.
 */
[[nodiscard]] const char *mt_asset_profile_name(MtAssetProfile profile);

/** @brief Returns canonical ASCII token for a color space, or nullptr. */
[[nodiscard]] const char *
mt_asset_color_space_name(MtAssetColorSpace color_space);

/** @brief Returns canonical ASCII token for an alpha mode, or nullptr. */
[[nodiscard]] const char *mt_asset_alpha_mode_name(MtAssetAlphaMode alpha_mode);

/** @brief Returns canonical ASCII token for a mip mode, or nullptr. */
[[nodiscard]] const char *mt_asset_mip_mode_name(MtAssetMipMode mip_mode);

/** @brief Strictly parses a profile token; leaves *out unchanged on error. */
[[nodiscard]] bool mt_asset_profile_parse(const char *text,
                                          MtAssetProfile *out);

/** @brief Strictly parses a color space token; leaves *out unchanged on error.
 */
[[nodiscard]] bool mt_asset_color_space_parse(const char *text,
                                              MtAssetColorSpace *out);

/** @brief Strictly parses an alpha mode token; leaves *out unchanged on error.
 */
[[nodiscard]] bool mt_asset_alpha_mode_parse(const char *text,
                                             MtAssetAlphaMode *out);

/** @brief Strictly parses a mip mode token; leaves *out unchanged on error. */
[[nodiscard]] bool mt_asset_mip_mode_parse(const char *text,
                                           MtAssetMipMode *out);

/** @brief Formats a canonical project.meta import line without trailing LF:
 *         `import=<asset_id>|<profile>|<color_space>|<alpha_mode>|<mips>`. */
[[nodiscard]] MtResult
mt_asset_import_format_line(uint64_t asset_id, const MtAssetImportMeta *meta,
                            MtAssetTextOut out, MtAssetMetaStatus *out_status);

/** @brief Strictly parses a `project.meta` `import=` line.
 *
 * On error, *out_asset_id and *out_meta remain completely unchanged.
 * On success, *out_meta has `has_explicit = true`.
 */
[[nodiscard]] MtResult
mt_asset_import_parse_line(const char *line, uint64_t *out_asset_id,
                           MtAssetImportMeta *out_meta,
                           MtAssetMetaStatus *out_status);

/** @brief Compares two import metadata records field-by-field. */
[[nodiscard]] bool mt_asset_import_meta_equal(MtAssetImportMetaPair pair);

/** @brief Folds an import metadata record into a 64-bit FNV-1a digest. */
[[nodiscard]] uint64_t mt_asset_import_meta_hash(const MtAssetImportMeta *meta,
                                                 uint64_t seed);

#endif
