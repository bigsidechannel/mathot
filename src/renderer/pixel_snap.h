#ifndef MATHOT_RENDERER_PIXEL_SNAP_H
#define MATHOT_RENDERER_PIXEL_SNAP_H

#include <stdbool.h>
#include <stdint.h>

/** @file pixel_snap.h
 * @brief Internal allocation-free profile-aware pixel alignment and Edit vs
 *        Game camera scale resolution.
 *
 * Shared between the Studio/Player 2D world renderer, external tilemap
 * renderer, Studio status bar, and headless CPU/GPU tests without exposing
 * internal types in the public C23 SDK (`include/mathot/`).
 */

/** @brief Active viewport scale context (Studio Edit vs Play/Player Game). */
typedef enum : uint32_t {
  MT_VIEW_SCALE_EDIT = 0U, /**< Studio editing viewport camera scale. */
  MT_VIEW_SCALE_GAME = 1U  /**< Studio Play / standalone Player game scale. */
} MtViewScaleMode;

/** @brief Asset rendering profile governing sub-pixel vs pixel-grid alignment.
 */
typedef enum : uint32_t {
  MT_PIXEL_PROFILE_LEGACY = 0U,    /**< Follows camera pixel_perfect in Game. */
  MT_PIXEL_PROFILE_SMOOTH_2D = 1U, /**< Never pixel-snapped (continuous). */
  MT_PIXEL_PROFILE_PIXEL_ART = 2U  /**< Always pixel-grid aligned. */
} MtPixelAlignProfile;

/** @brief Inputs to Edit vs Game scale resolution. */
typedef struct {
  MtViewScaleMode mode;    /**< Active Edit vs Game mode. */
  float view_w;            /**< Viewport width in pixels. */
  float view_h;            /**< Viewport height in pixels. */
  float edit_zoom;         /**< Editor camera zoom (px per world unit). */
  float edit_home_zoom;    /**< Reference 100% editor zoom (px per unit). */
  float game_zoom;         /**< Game camera zoom multiplier (default 1.0f). */
  bool game_pixel_perfect; /**< Game camera pixel-perfect flag. */
  int base_width;          /**< Pixel-perfect logical width (0 = disabled). */
  int base_height;         /**< Pixel-perfect logical height (0 = disabled). */
} MtViewScaleQuery;

/** @brief Resolved camera scale distinguishing Edit zoom from Game scale. */
typedef struct {
  MtViewScaleMode mode;  /**< Active scale mode echoed from query. */
  float effective_zoom;  /**< Active world-to-pixel zoom used for drawing. */
  float edit_zoom_ratio; /**< Editor zoom relative to edit_home_zoom. */
  float game_zoom_ratio; /**< Effective zoom relative to edit_home_zoom. */
  int integer_scale;     /**< Integer scale factor (>= 1) when active. */
  bool
      uses_integer_scale; /**< True when Game integer scaling overrides zoom. */
  bool game_pixel_perfect; /**< True only in Game mode with pixel_perfect. */
} MtViewScaleResult;

/** @brief Inputs for computing continuous and pixel-snapped screen origins. */
typedef struct {
  float view_cx; /**< Viewport center X in screen pixels. */
  float view_cy; /**< Viewport center Y in screen pixels. */
  float cam_x;   /**< Camera world X. */
  float cam_y;   /**< Camera world Y. */
  float zoom;    /**< Effective pixels per world unit. */
} MtPixelOriginQuery;

/** @brief Dual continuous and pixel-snapped world origin in screen pixels. */
typedef struct {
  float smooth_x;  /**< Continuous unrounded screen X of world origin. */
  float smooth_y;  /**< Continuous unrounded screen Y of world origin. */
  float snapped_x; /**< Integer-rounded screen X of world origin. */
  float snapped_y; /**< Integer-rounded screen Y of world origin. */
} MtPixelAlignOrigin;

/** @brief Inputs for profile-aware parallax screen-position alignment. */
typedef struct {
  float raw_x;                 /**< Continuous unrounded screen X. */
  float raw_y;                 /**< Continuous unrounded screen Y. */
  MtPixelAlignProfile profile; /**< Asset alignment profile. */
  bool game_pixel_perfect;     /**< Game camera pixel-perfect state. */
} MtPixelParallaxInput;

/** @brief Resolved parallax layer screen position. */
typedef struct {
  float x; /**< Aligned screen X. */
  float y; /**< Aligned screen Y. */
} MtPixelParallaxPos;

/** @brief Sprite alignment query in world units. */
typedef struct {
  float world_x;               /**< Sprite center world X. */
  float world_y;               /**< Sprite center world Y. */
  float scale_x;               /**< Sprite world width (signed ok). */
  float scale_y;               /**< Sprite world height (signed ok). */
  float zoom;                  /**< Effective pixels per world unit. */
  MtPixelAlignProfile profile; /**< Asset alignment profile. */
  bool game_pixel_perfect;     /**< Game camera pixel-perfect state. */
} MtPixelSpriteInput;

/** @brief Resolved screen-space sprite placement. */
typedef struct {
  float center_x; /**< Screen X of sprite center. */
  float center_y; /**< Screen Y of sprite center. */
  float size_w;   /**< Screen width in pixels. */
  float size_h;   /**< Screen height in pixels. */
  bool snapped;   /**< True when pixel-grid alignment was applied. */
} MtPixelSpritePlacement;

/** @brief Tile rectangle alignment query in world units (Y-up). */
typedef struct {
  float world_x;               /**< Tile left world X. */
  float world_y;               /**< Tile bottom world Y. */
  float world_w;               /**< Tile world width. */
  float world_h;               /**< Tile world height. */
  float zoom;                  /**< Effective pixels per world unit. */
  MtPixelAlignProfile profile; /**< Asset alignment profile. */
  bool game_pixel_perfect;     /**< Game camera pixel-perfect state. */
} MtPixelTileInput;

/** @brief Resolved screen-space tile rectangle (top-left Y-down). */
typedef struct {
  float x;      /**< Screen left X. */
  float y;      /**< Screen top Y. */
  float width;  /**< Screen width in pixels. */
  float height; /**< Screen height in pixels. */
  bool snapped; /**< True when pixel-grid edge snapping was applied. */
} MtPixelTileRect;

/** @brief Resolves effective zoom while separating Edit scale from Game scale.
 *
 * In `MT_VIEW_SCALE_EDIT`, `game_zoom` and `game_pixel_perfect` integer scaling
 * are never applied. In `MT_VIEW_SCALE_GAME`, integer scaling applies when
 * `game_pixel_perfect` is enabled with positive `base_width`/`base_height`,
 * otherwise `edit_zoom * game_zoom` is used.
 */
[[nodiscard]] MtViewScaleResult mt_view_resolve_scale(MtViewScaleQuery query);

/** @brief Computes exact drawn-pixel to source-texel display ratio.
 *
 * Distinct from viewport zoom percentage (`edit_zoom / edit_home_zoom`).
 * Returns `0.0f` for invalid/non-positive inputs.
 */
[[nodiscard]] float mt_view_texture_scale_ratio(float drawn_px,
                                                uint32_t tex_px);

/** @brief Returns whether a draw item should snap to the integer pixel grid.
 *
 * - `MT_PIXEL_PROFILE_SMOOTH_2D`: always `false` (continuous sub-pixel).
 * - `MT_PIXEL_PROFILE_PIXEL_ART`: always `true` (crisp pixel grid).
 * - `MT_PIXEL_PROFILE_LEGACY`: `game_pixel_perfect`.
 */
[[nodiscard]] bool mt_pixel_should_snap(MtPixelAlignProfile profile,
                                        bool game_pixel_perfect);

/** @brief Computes both continuous and pixel-snapped screen origins. */
[[nodiscard]] MtPixelAlignOrigin
mt_pixel_align_origin(MtPixelOriginQuery query);

/** @brief Aligns a sprite center and size according to its asset profile. */
[[nodiscard]] MtPixelSpritePlacement
mt_pixel_align_sprite(MtPixelAlignOrigin origin, MtPixelSpriteInput input);

/** @brief Aligns a tile rectangle according to its asset profile.
 *
 * When snapped, snaps left/right/top/bottom edges relative to the snapped
 * camera origin so adjacent tiles meet with zero seams/cracks and zero width
 * jitter during fractional camera panning and fractional zoom.
 */
[[nodiscard]] MtPixelTileRect
mt_pixel_align_tile_rect(MtPixelAlignOrigin origin, MtPixelTileInput input);

/** @brief Aligns a parallax layer screen position according to its profile. */
[[nodiscard]] MtPixelParallaxPos
mt_pixel_align_parallax_pos(MtPixelParallaxInput input);

#endif
