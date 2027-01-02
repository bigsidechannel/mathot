#ifndef MATHOT_TILEMAP_H
#define MATHOT_TILEMAP_H

#include <mathot/log.h>
#include <mathot/math2.h>
#include <mathot/physics2.h>
#include <stddef.h>
#include <stdint.h>

#ifdef MATHOT_HAS_GRAPHICS
#include <mathot/renderer.h>
#endif

/** @file tilemap.h
 * @brief World-coordinate 2D tilemap transforms and visibility selection.
 */

/** @brief Row-major 2D tilemap. A tile with ID zero is empty. */
typedef struct {
  const uint32_t *tiles; /**< Tile array of length columns * rows. */
  uint32_t columns;      /**< Positive column count. */
  uint32_t rows;         /**< Positive row count. */
  MtVec2 origin;         /**< Bottom-left world position of cell (0, 0). */
  MtVec2 tile_size;      /**< Positive tile width and height. */
} MtTilemap2;

/** @brief Signed tile cell coordinate (column increases right, row up). */
typedef struct {
  int32_t column; /**< Horizontal cell index. */
  int32_t row;    /**< Vertical cell index. */
} MtTileCoord;

/** @brief Visible cell range [min, max) clamped to map bounds. */
typedef struct {
  uint32_t min_column; /**< Inclusive smallest column. */
  uint32_t min_row;    /**< Inclusive smallest row. */
  uint32_t max_column; /**< Exclusive largest column. */
  uint32_t max_row;    /**< Exclusive largest row. */
} MtTileBounds;

/**
 * @brief Validates the map dimensions, origin, and tile size.
 * @param map Tilemap to validate.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input or
 * dimension overflow.
 */
MtResult mt_tilemap_validate(MtTilemap2 map);

/**
 * @brief Converts a world coordinate to the signed cell index containing it.
 * Bottom and left boundaries are included in the cell (floor-based).
 * @param map Valid tilemap.
 * @param world Finite world coordinate.
 * @param out Memory receiving the cell coordinate on success. Unchanged on
 * error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input or int32
 * overflow.
 */
MtResult mt_tilemap_world_to_cell(MtTilemap2 map, MtVec2 world,
                                  MtTileCoord *out);

/**
 * @brief Computes the world center point of a cell coordinate.
 * @param map Valid tilemap.
 * @param cell Signed cell coordinate.
 * @param out_center Memory receiving the center point on success. Unchanged
 * on error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input or float
 * overflow.
 */
MtResult mt_tilemap_cell_to_world(MtTilemap2 map, MtTileCoord cell,
                                  MtVec2 *out_center);

/**
 * @brief Returns the axis-aligned bounding box of the cell in world
 * coordinates.
 * @param map Valid tilemap.
 * @param cell Signed cell coordinate.
 * @param out_bounds Memory receiving the bounding box on success. Unchanged
 * on error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input or float
 * overflow.
 */
MtResult mt_tilemap_cell_bounds(MtTilemap2 map, MtTileCoord cell,
                                MtAabb2 *out_bounds);

/**
 * @brief Reads the tile ID in the specified cell. Cells outside the map return
 * 0 (empty).
 * @param map Valid tilemap.
 * @param cell Cell coordinate to read.
 * @param out_tile Memory receiving the tile ID on success. Unchanged on
 * error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on an invalid map or NULL
 * output.
 */
MtResult mt_tilemap_get(MtTilemap2 map, MtTileCoord cell, uint32_t *out_tile);

/**
 * @brief Computes the visible map cell range for the given camera and surface
 * size. If the camera is completely outside the map, returns an empty range
 * (min == max).
 * @param map Valid tilemap.
 * @param camera Finite camera and positive zoom.
 * @param width Positive surface width (pixels).
 * @param height Positive surface height (pixels).
 * @param out Memory receiving the visible cell range on success. Unchanged on
 * error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input or
 * transform error.
 */
MtResult mt_tilemap_visible_bounds(MtTilemap2 map, MtCamera2 camera,
                                   uint32_t width, uint32_t height,
                                   MtTileBounds *out);

/**
 * @brief Clamps the camera within the map world bounds for the given surface
 * size. If the view is larger than the map, it is fixed to the map center on
 * that axis.
 * @param map Valid tilemap.
 * @param camera Finite camera and positive zoom.
 * @param width Positive surface width (pixels).
 * @param height Positive surface height (pixels).
 * @param out Memory receiving the clamped camera on success. Unchanged on
 * error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input or
 * transform error.
 */
MtResult mt_tilemap_clamp_camera(MtTilemap2 map, MtCamera2 camera,
                                 uint32_t width, uint32_t height,
                                 MtCamera2 *out);

/** @brief Bit flags and state counts for 4-bit and 47-state blob auto-tiling.
 */
enum : uint32_t {
  MT_AUTOTILE_CARDINAL_N = 1U << 0U, /**< North (+row) cardinal neighbor. */
  MT_AUTOTILE_CARDINAL_E = 1U << 1U, /**< East (+column) cardinal neighbor. */
  MT_AUTOTILE_CARDINAL_S = 1U << 2U, /**< South (-row) cardinal neighbor. */
  MT_AUTOTILE_CARDINAL_W = 1U << 3U, /**< West (-column) cardinal neighbor. */
  MT_AUTOTILE_BLOB_N = 1U << 0U,     /**< North (+row) neighbor bit. */
  MT_AUTOTILE_BLOB_NE = 1U << 1U,    /**< North-east corner neighbor bit. */
  MT_AUTOTILE_BLOB_E = 1U << 2U,     /**< East (+column) neighbor bit. */
  MT_AUTOTILE_BLOB_SE = 1U << 3U,    /**< South-east corner neighbor bit. */
  MT_AUTOTILE_BLOB_S = 1U << 4U,     /**< South (-row) neighbor bit. */
  MT_AUTOTILE_BLOB_SW = 1U << 5U,    /**< South-west corner neighbor bit. */
  MT_AUTOTILE_BLOB_W = 1U << 6U,     /**< West (-column) neighbor bit. */
  MT_AUTOTILE_BLOB_NW = 1U << 7U,    /**< North-west corner neighbor bit. */
  MT_AUTOTILE_16_STATES = 16U,       /**< State count for 4-bit auto-tiling. */
  MT_AUTOTILE_47_STATES = 47U        /**< State count for 47-state blob mode. */
};

/** @brief Auto-tiling rule evaluation mode. */
typedef enum {
  MT_AUTOTILE_MODE_4BIT = 0,  /**< 4-bit cardinal mask (16 states). */
  MT_AUTOTILE_MODE_BLOB47 = 1 /**< Corner-gated 8-neighbor blob (47 states). */
} MtAutoTileMode;

/** @brief Treatment of neighbor lookups outside tilemap bounds. */
typedef enum {
  MT_AUTOTILE_EDGE_EMPTY = 0, /**< Treat out-of-bounds cells as non-matching. */
  MT_AUTOTILE_EDGE_SOLID = 1  /**< Treat out-of-bounds cells as matching. */
} MtAutoTileEdgePolicy;

/** @brief Deterministic auto-tiling rule and optional weighted interior
 * variants. */
typedef struct {
  MtAutoTileMode mode;              /**< 4-bit cardinal or 47-state blob. */
  MtAutoTileEdgePolicy edge_policy; /**< Behavior beyond map boundaries. */
  uint32_t match_tile;              /**< Exact source tile ID to auto-tile. */
  uint32_t fallback_tile;           /**< Replacement when a state entry is 0. */
  const uint32_t *state_tiles;      /**< Lookup table of resolved tile IDs. */
  size_t state_tile_count;          /**< At least 16 (4-bit) or 47 (blob47). */
  const uint32_t *variant_tiles;    /**< Optional interior variant tile IDs. */
  const uint32_t *variant_weights;  /**< Optional weights (NULL = uniform). */
  size_t variant_count;             /**< Number of entries in variant_tiles. */
  uint32_t seed;                    /**< Deterministic seed for variants. */
} MtAutoTileRule;

/**
 * @brief Computes the 4-bit cardinal neighbor mask for a cell.
 * Uses N (+row), E (+col), S (-row), W (-col). Safe at INT32_MIN/INT32_MAX.
 * @param map Valid tilemap.
 * @param cell Target cell coordinate.
 * @param rule Rule supplying match_tile and edge_policy.
 * @param out_mask Receives mask in [0, 15]. Unchanged on error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_tilemap_autotile_mask4(MtTilemap2 map, MtTileCoord cell,
                                   MtAutoTileRule rule, uint8_t *out_mask);

/**
 * @brief Computes the corner-gated 8-neighbor blob mask for a cell.
 * Diagonal bits are cleared unless both adjacent cardinal bits are set.
 * @param map Valid tilemap.
 * @param cell Target cell coordinate.
 * @param rule Rule supplying match_tile and edge_policy.
 * @param out_mask Receives gated 8-bit blob mask. Unchanged on error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_tilemap_autotile_mask8(MtTilemap2 map, MtTileCoord cell,
                                   MtAutoTileRule rule, uint8_t *out_mask);

/**
 * @brief Maps an 8-neighbor mask to its canonical 47-state blob index [0, 46].
 * Corner bits are gated before lookup.
 * @param mask8 Raw or pre-gated 8-bit neighbor mask.
 * @param out_index Receives canonical index in [0, 46]. Unchanged on error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT when out_index is NULL.
 */
MtResult mt_tilemap_autotile_blob47_index(uint8_t mask8, uint8_t *out_index);

/**
 * @brief Applies an auto-tiling rule over a sub-region into a separate output
 * buffer with zero heap allocations.
 * Cells outside region are left unchanged in out_tiles; non-matching cells
 * inside region copy source tile IDs directly.
 * @param source Valid source tilemap.
 * @param region Half-open [min, max) region clamped within source dimensions.
 * @param rule Valid auto-tiling rule.
 * @param out_tiles Destination buffer distinct from source.tiles.
 * @param out_count Capacity of out_tiles (at least columns * rows).
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT without mutating out_tiles.
 */
MtResult mt_tilemap_autotile_apply(MtTilemap2 source, MtTileBounds region,
                                   MtAutoTileRule rule, uint32_t *out_tiles,
                                   size_t out_count);

/** @brief Supported 2D grid coordinate topologies. */
typedef enum {
  MT_GRID_ORTHOGONAL = 0,        /**< Axis-aligned rectangular grid. */
  MT_GRID_ISOMETRIC_DIAMOND = 1, /**< Diamond isometric grid. */
  MT_GRID_ISOMETRIC_STAGGERED =
      2, /**< Row-staggered (odd-row shifted) isometric grid. */
  MT_GRID_HEX_POINTY_ODD_R = 3, /**< Pointy-top hex grid, odd-row offset. */
  MT_GRID_HEX_FLAT_ODD_Q = 4    /**< Flat-top hex grid, odd-column offset. */
} MtGridTopology;

/** @brief Generalized 2D grid projection and spacing definition. */
typedef struct {
  MtGridTopology topology; /**< Grid coordinate topology. */
  MtVec2 origin;           /**< World origin reference coordinate. */
  MtVec2 tile_size;        /**< Positive cell width and height. */
} MtGrid2;

/** @brief Pair of signed cell coordinates for distance queries. */
typedef struct {
  MtTileCoord from; /**< Starting cell coordinate. */
  MtTileCoord to;   /**< Destination cell coordinate. */
} MtTilePair;

/**
 * @brief Validates a generalized 2D grid definition.
 * @param grid Grid to validate.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_grid2_validate(MtGrid2 grid);

/**
 * @brief Converts a cell coordinate to its world-space center point.
 * @param grid Valid grid definition.
 * @param cell Signed cell coordinate.
 * @param out_center Receives world center point. Unchanged on error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_grid2_cell_to_world(MtGrid2 grid, MtTileCoord cell,
                                MtVec2 *out_center);

/**
 * @brief Converts a world-space point to the enclosing cell coordinate.
 * Rejects non-finite and out-of-range coordinates without overflow.
 * @param grid Valid grid definition.
 * @param world Finite world-space point.
 * @param out_cell Receives signed cell coordinate. Unchanged on error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_grid2_world_to_cell(MtGrid2 grid, MtVec2 world,
                                MtTileCoord *out_cell);

/**
 * @brief Writes valid adjacent neighbor coordinates for a cell.
 * Orthogonal and isometric grids produce 4 neighbors (or 8 with diagonals);
 * hexagonal grids always produce 6 neighbors.
 * @param grid Valid grid definition.
 * @param cell Source cell coordinate.
 * @param include_diagonals Include diagonal/corner neighbors on non-hex grids.
 * @param out_neighbors Output array receiving neighbor coordinates.
 * @param capacity Element capacity of out_neighbors.
 * @param out_count Receives number of neighbors written. Unchanged on error.
 * @return MT_SUCCESS, MT_ERROR_OUT_OF_MEMORY if capacity is too small, or
 * MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_grid2_neighbors(MtGrid2 grid, MtTileCoord cell,
                            bool include_diagonals, MtTileCoord *out_neighbors,
                            size_t capacity, size_t *out_count);

/**
 * @brief Computes exact discrete step distance between two grid cells.
 * Uses Manhattan/diamond metric for orthogonal and isometric grids and cube
 * metric for hexagonal grids.
 * @param grid Valid grid definition.
 * @param pair Start and destination cell coordinates.
 * @param out_distance Receives step distance. Unchanged on error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_grid2_cell_distance(MtGrid2 grid, MtTilePair pair,
                                uint32_t *out_distance);

/**
 * @brief Computes a deterministic painter's-order Y-sort key for a cell.
 * Larger keys should be drawn later (closer to the camera).
 * @param grid Valid grid definition.
 * @param cell Cell coordinate.
 * @param elevation Finite elevation multiplier in tile_size.y units.
 * @param out_key Receives sort key. Unchanged on error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_grid2_sort_key(MtGrid2 grid, MtTileCoord cell, float elevation,
                           float *out_key);

/** @brief Caller-provided scratch buffer and filter for greedy collider
 * merging. */
typedef struct {
  uint8_t *scratch;     /**< Caller-owned zero-alloc visited bitset buffer. */
  size_t scratch_bytes; /**< Size of scratch in bytes. */
  uint32_t match_tile;  /**< Tile ID to merge, or 0 for all non-zero tiles. */
} MtTileMergeOptions;

/**
 * @brief Returns required bitset scratch buffer size in bytes for greedy
 * collider merging.
 * @param map Tilemap to inspect.
 * @return Required byte count, or 0 if map is invalid.
 */
size_t mt_tilemap_merge_scratch_bytes(MtTilemap2 map);

/**
 * @brief Merges contiguous matching tiles into maximal axis-aligned colliders
 * using greedy rectangle meshing with zero heap allocations.
 * Pass out_colliders = NULL and capacity = 0 to query the rectangle count.
 * @param map Valid tilemap.
 * @param options Caller scratch buffer and tile filter.
 * @param out_colliders Output collider array (may be NULL iff capacity == 0).
 * @param capacity Element capacity of out_colliders.
 * @param out_count Receives merged collider count. Unchanged on error.
 * @return MT_SUCCESS, MT_ERROR_OUT_OF_MEMORY if capacity is too small, or
 * MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_tilemap_merge_colliders(MtTilemap2 map, MtTileMergeOptions options,
                                    MtAabb2 *out_colliders, size_t capacity,
                                    size_t *out_count);

#ifdef MATHOT_HAS_GRAPHICS
/**
 * @brief Adds visible non-empty tiles to the draw queue using the given
 * palette.
 * For tile ID k >= 1, the palette[k - 1] texture is used.
 * @param renderer Open renderer.
 * @param camera Finite camera and positive zoom.
 * @param width Positive surface width (pixels).
 * @param height Positive surface height (pixels).
 * @param map Valid tilemap.
 * @param palette Texture palette. Must be large enough if there are visible
 * non-empty tiles.
 * @param palette_count Number of textures in the palette.
 * @param tint Linear RGBA multiplier.
 * @return MT_SUCCESS or the relevant error code on invalid input, overflowing
 * tile ID, or renderer error.
 */
MtResult mt_renderer_tilemap(MtRenderer *renderer, MtCamera2 camera,
                             uint32_t width, uint32_t height, MtTilemap2 map,
                             const MtTexture *palette, size_t palette_count,
                             MtColor tint);
#endif

#endif
