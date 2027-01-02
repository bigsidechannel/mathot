#ifndef MATHOT_WORLD2D_H
#define MATHOT_WORLD2D_H

#include <mathot/log.h>
#include <mathot/math2.h>
#include <mathot/physics2.h>
#include <mathot/tilemap.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file world2d.h
 * @brief Data layers, multi-layer parallax, and camera zone triggers.
 */

/** @brief Upper limits for data layers and world helpers. */
enum {
  /** Maximum number of cells per axis in a data layer. */
  MT_DATA_LAYER_MAX_SIDE = 65536,
  /** Maximum radius of a heat stamp (cells). */
  MT_DATA_LAYER_MAX_HEAT_RADIUS = 4096,
  /** Maximum number of layers supported in parallax sorting. */
  MT_WORLD_MAX_PARALLAX = 16,
  /** Maximum number of zones supported in camera zone queries. */
  MT_WORLD_MAX_CAM_ZONES = 64
};

/** @brief Value type stored by a data layer. */
typedef enum {
  MT_DATA_LAYER_INTGRID = 0, /**< General-purpose integer grid. */
  MT_DATA_LAYER_HEATMAP = 1, /**< Heat/danger map. */
  MT_DATA_LAYER_BIOME = 2,   /**< Biome identifier. */
  MT_DATA_LAYER_SURFACE = 3, /**< Surface material. */
  MT_DATA_LAYER_FLOW = 4     /**< Flow direction code. */
} MtDataLayerKind;

/** @brief Cell surface material. Values fit in an 8-bit cell. */
typedef enum : uint8_t {
  MT_SURFACE_NONE = 0U,  /**< Undefined surface. */
  MT_SURFACE_STONE = 1U, /**< Stone. */
  MT_SURFACE_GRASS = 2U, /**< Grass. */
  MT_SURFACE_METAL = 3U, /**< Metal. */
  MT_SURFACE_WATER = 4U, /**< Water. */
  MT_SURFACE_WOOD = 5U,  /**< Wood. */
  MT_SURFACE_SAND = 6U,  /**< Sand. */
  MT_SURFACE_ICE = 7U,   /**< Ice. */
  MT_SURFACE_MUD = 8U    /**< Mud. */
} MtSurfaceMaterial;

/** @brief Eight-direction flow code. Values fit in a 4-bit cell. */
typedef enum : uint8_t {
  MT_FLOW_NONE = 0U, /**< No flow. */
  MT_FLOW_N = 1U,    /**< North (+Y). */
  MT_FLOW_NE = 2U,   /**< North-east. */
  MT_FLOW_E = 3U,    /**< East (+X). */
  MT_FLOW_SE = 4U,   /**< South-east. */
  MT_FLOW_S = 5U,    /**< South (-Y). */
  MT_FLOW_SW = 6U,   /**< South-west. */
  MT_FLOW_W = 7U,    /**< West (-X). */
  MT_FLOW_NW = 8U    /**< North-west. */
} MtFlowDir;

/** @brief Size, layout, and cell width definition of a data layer. */
typedef struct {
  MtDataLayerKind kind;  /**< Value type. */
  uint32_t columns;      /**< Column count 1..MT_DATA_LAYER_MAX_SIDE. */
  uint32_t rows;         /**< Row count 1..MT_DATA_LAYER_MAX_SIDE. */
  MtVec2 origin;         /**< Bottom-left world position of cell (0, 0). */
  MtVec2 tile_size;      /**< Finite and positive cell width/height. */
  uint8_t bits_per_cell; /**< Cell width: 1, 2, 4, 8, or 16 bits. */
} MtDataLayerSpec;

/** @brief Data layer view using caller-provided memory. */
typedef struct {
  MtDataLayerSpec spec; /**< Validated layer definition. */
  uint8_t *bytes;       /**< Caller-owned bit-packed memory. */
  size_t byte_capacity; /**< Length of bytes (bytes). */
} MtDataLayer2;

/** @brief Value to write to a single cell. */
typedef struct {
  MtTileCoord cell; /**< Target cell coordinate. */
  uint16_t value;   /**< Value fitting in the cell width. */
} MtDataCellWrite;

/** @brief Radially decreasing heat stamp definition. */
typedef struct {
  MtTileCoord center; /**< Stamp center (may be outside the map). */
  uint32_t radius;    /**< Radius 0..MT_DATA_LAYER_MAX_HEAT_RADIUS. */
  uint16_t peak;      /**< Peak value at the center. */
} MtHeatStamp;

/**
 * @brief Returns the memory required by a layer definition in bytes.
 * @param spec Layer definition to validate.
 * @return Required byte count; 0 on invalid definition or overflow.
 */
size_t mt_data_layer_required_bytes(MtDataLayerSpec spec);

/**
 * @brief Checks the consistency of the layer view's definition, memory, and
 * capacity.
 * @param layer Layer view to check.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on an invalid definition,
 * NULL memory, or insufficient capacity.
 */
MtResult mt_data_layer_validate(const MtDataLayer2 *layer);

/**
 * @brief Initializes the layer on the caller's memory by zeroing it.
 * On error layer and storage are unchanged.
 * @param layer Layer view to initialize.
 * @param spec Valid layer definition.
 * @param storage Caller-provided memory of at least the required bytes.
 * @param storage_bytes Length of storage (bytes).
 * @return MT_SUCCESS, MT_ERROR_OUT_OF_MEMORY on insufficient memory, or
 * MT_ERROR_INVALID_ARGUMENT on invalid input.
 */
MtResult mt_data_layer_init(MtDataLayer2 *layer, MtDataLayerSpec spec,
                            uint8_t *storage, size_t storage_bytes);

/**
 * @brief Writes a bit-packed value to a single cell.
 * @param layer Valid layer view.
 * @param write Cell coordinate and value fitting in the cell width.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on an invalid layer,
 * out-of-bounds cell, or overflowing value.
 */
MtResult mt_data_layer_set(MtDataLayer2 *layer, MtDataCellWrite write);

/**
 * @brief Reads the bit-packed value in a cell. Cells outside the map return 0.
 * @param layer Valid layer view.
 * @param cell Cell coordinate to read.
 * @param out_value Memory receiving the value on success. Unchanged on error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on an invalid layer or NULL
 * output.
 */
MtResult mt_data_layer_get(const MtDataLayer2 *layer, MtTileCoord cell,
                           uint16_t *out_value);

/**
 * @brief Reads the value of the cell containing the world coordinate
 * (floor-based).
 * @param layer Valid layer view.
 * @param world Finite world coordinate.
 * @param out_value Memory receiving the value on success. Unchanged on error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input or int32
 * overflow.
 */
MtResult mt_data_layer_sample_world(const MtDataLayer2 *layer, MtVec2 world,
                                    uint16_t *out_value);

/**
 * @brief Fills a half-open [min, max) region clamped to the map bounds.
 * @param layer Valid layer view.
 * @param region Cell range to fill.
 * @param value Value fitting in the cell width.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on an invalid layer,
 * reversed range, or overflowing value.
 */
MtResult mt_data_layer_fill(MtDataLayer2 *layer, MtTileBounds region,
                            uint16_t value);

/**
 * @brief Applies a radially decreasing heat stamp with saturating addition.
 * If the center is outside the map, no cell changes and MT_SUCCESS is
 * returned.
 * @param layer Valid layer view.
 * @param stamp Center, radius, and peak value.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on an invalid layer,
 * excessive radius, or overflowing peak value.
 */
MtResult mt_data_layer_stamp_heat(MtDataLayer2 *layer, MtHeatStamp stamp);

/**
 * @brief Converts a flow code to a unit direction vector.
 * @param flow_code Flow code in the range 0..MT_FLOW_NW.
 * @param out_dir Memory receiving the unit direction on success. Unchanged on
 * error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on NULL output or an
 * out-of-range code.
 */
MtResult mt_data_layer_flow_vector(uint16_t flow_code, MtVec2 *out_dir);

/**
 * @brief Produces a 64-bit FNV-1a digest of the layer definition and
 * bit-packed content.
 * Unused high bits are not included in the digest.
 * @param layer Valid layer view.
 * @param out_hash Memory receiving the digest on success. Unchanged on error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on an invalid layer or NULL
 * output.
 */
MtResult mt_data_layer_hash(const MtDataLayer2 *layer, uint64_t *out_hash);

/** @brief Whether the parallax layer is drawn behind or in front of the
 * camera. */
typedef enum {
  MT_PARALLAX_BACKGROUND = 0, /**< Drawn behind the camera. */
  MT_PARALLAX_FOREGROUND = 1  /**< Drawn in front of the camera. */
} MtParallaxPlane;

/** @brief Scroll, tiling, and draw settings of a single parallax layer. */
typedef struct {
  MtVec2 scroll_factor;  /**< Finite scroll multiplier (0 = locked). */
  MtVec2 auto_velocity;  /**< Finite automatic scroll speed (units/second). */
  MtVec2 tile_size;      /**< Finite and positive tile size. */
  MtVec2 offset;         /**< Finite initial offset. */
  float opacity;         /**< Finite opacity in [0, 1]. */
  int32_t z_order;       /**< Increasing draw order within the same plane. */
  MtParallaxPlane plane; /**< Background or foreground plane. */
  bool repeat_x;         /**< Tile infinitely horizontally. */
  bool repeat_y;         /**< Tile infinitely vertically. */
} MtParallaxLayer2;

/** @brief Camera and time context for parallax computation. */
typedef struct {
  MtVec2 camera_pos; /**< Finite camera center (world units). */
  MtVec2 view_size;  /**< Finite and positive view size (world units). */
  float elapsed_sec; /**< Finite elapsed time (seconds). */
} MtParallaxView2;

/** @brief Tile range covering the view. */
typedef struct {
  MtVec2 origin;        /**< Bottom-left world position of the first tile. */
  MtVec2 tile_size;     /**< Tile size (world units). */
  uint32_t count_x;     /**< Horizontal tile count (at least 1). */
  uint32_t count_y;     /**< Vertical tile count (at least 1). */
  MtVec2 scroll_offset; /**< Scroll amount relative to the layer offset. */
} MtParallaxTileSpan2;

/**
 * @brief Validates the parallax layer settings.
 * @param layer Layer to check.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_parallax_validate(MtParallaxLayer2 layer);

/**
 * @brief Computes the tile range covering the view in double precision.
 * @param layer Valid parallax layer.
 * @param view Finite camera, positive view size, and finite duration.
 * @param out Memory receiving the range on success. Unchanged on error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input or
 * overflow.
 */
MtResult mt_parallax_compute_span(MtParallaxLayer2 layer, MtParallaxView2 view,
                                  MtParallaxTileSpan2 *out);

/**
 * @brief Stably sorts layers from back to front.
 * Background planes come first, then increasing z_order within the same
 * plane; ties preserve input order.
 * @param layers Layer array. May be NULL when count == 0.
 * @param count Layer count.
 * @param out_indices Memory receiving a permutation of 0..count-1 on success.
 * Unchanged on error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 */
MtResult mt_parallax_sort_order(const MtParallaxLayer2 *layers, size_t count,
                                size_t *out_indices);

/** @brief Metroidvania camera zone trigger. */
typedef struct {
  uint32_t id;          /**< Non-zero zone identifier. */
  MtAabb2 trigger;      /**< Trigger area capturing the target (min <= max). */
  MtAabb2 bounds;       /**< World bounds the camera is clamped to. */
  float transition_sec; /**< Non-negative transition duration (seconds). */
  float target_zoom;    /**< Non-negative target zoom (0 = keep). */
  int32_t priority;     /**< Larger value is selected first. */
} MtCameraZone2;

/** @brief Input set for a camera zone step. */
typedef struct {
  MtVec2 target_pos; /**< Finite target point to follow. */
  MtVec2 view_world; /**< Non-negative view size (world units). */
  MtVec2 deadzone;   /**< Non-negative dead zone half size. */
  float damping;     /**< Non-negative damping (0 = instant). */
  float dt;          /**< Positive and finite step duration (seconds). */
} MtCameraZoneStep2;

/** @brief Camera zone follow state. */
typedef struct {
  MtVec2 pos;                /**< Current camera center. */
  float zoom;                /**< Positive current zoom. */
  uint32_t active_zone_id;   /**< Active zone identifier (0 = no lock). */
  uint32_t previous_zone_id; /**< Previous zone identifier (0 = none). */
  bool transitioning;        /**< Whether a transition is running. */
  float transition_elapsed;  /**< Elapsed transition time (seconds). */
  float transition_duration; /**< Total transition duration (seconds). */
  MtVec2 blend_from_pos;     /**< Camera center where the transition started. */
  float blend_from_zoom;     /**< Zoom where the transition started. */
  MtAabb2 active_bounds;     /**< Bounds of the active zone. */
  bool has_active_bounds;    /**< Whether active_bounds is valid. */
} MtCameraZoneRig2;

/**
 * @brief Validates the camera zone definition.
 * @param zone Zone to check.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_camera_zone_validate(MtCameraZone2 zone);

/**
 * @brief Selects the highest-priority zone containing the point.
 * On equal priority the smallest index wins; returns SIZE_MAX if no match.
 * @param zones Zone array. May be NULL when count == 0.
 * @param count Zone count.
 * @param point Finite world point.
 * @param out_index Memory receiving the index on success. Unchanged on error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 */
MtResult mt_camera_zone_pick(const MtCameraZone2 *zones, size_t count,
                             MtVec2 point, size_t *out_index);

/**
 * @brief Resets the camera follow state with the initial position and zoom.
 * @param rig State to initialize.
 * @param initial_pos Finite initial center.
 * @param initial_zoom Finite and positive initial zoom.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_camera_zone_rig_init(MtCameraZoneRig2 *rig, MtVec2 initial_pos,
                                 float initial_zoom);

/**
 * @brief Advances the camera follow state by one step.
 * On error *rig is unchanged.
 * @param rig Valid follow state.
 * @param zones Zone array. May be NULL when zone_count == 0.
 * @param zone_count Zone count.
 * @param step Target, view, dead zone, damping, and step duration.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 */
MtResult mt_camera_zone_rig_step(MtCameraZoneRig2 *rig,
                                 const MtCameraZone2 *zones, size_t zone_count,
                                 MtCameraZoneStep2 step);

#endif
