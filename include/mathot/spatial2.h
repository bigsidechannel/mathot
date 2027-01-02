#ifndef MATHOT_SPATIAL2_H
#define MATHOT_SPATIAL2_H

#include <mathot/physics2.h>
#include <stddef.h>
#include <stdint.h>

/** @file spatial2.h
 * @brief Fixed-capacity, allocation-free 2D spatial hash grid (broad-phase
 * neighborhood and area queries).
 */

/** @brief Number of buckets in the spatial hash table. */
#define MT_SPATIAL2_MAX_BUCKETS 256U

/** @brief Maximum number of items that can be held in the grid. */
#define MT_SPATIAL2_MAX_ITEMS 512U

/** @brief Fixed node pool size for cell-item links. */
#define MT_SPATIAL2_MAX_LINKS 2048U

/** @brief Defined AABB item added to the spatial grid. */
typedef struct {
  uint32_t id;    /**< Caller-provided item identifier. */
  MtAabb2 bounds; /**< World axis-aligned bounding box of the item. */
} MtSpatialItem2;

/** @brief Single cell-item node inside a hash bucket. */
typedef struct {
  uint32_t item_index; /**< Position in the items array. */
  int32_t next_link;   /**< Next node index or -1. */
} MtSpatialLink2;

/** @brief Allocation-free 2D spatial hash grid. */
typedef struct {
  float cell_size;     /**< Positive cell size (world units). */
  uint32_t item_count; /**< Number of added items. */
  uint32_t link_count; /**< Number of cell links used. */
  /** Storage of added items. */
  MtSpatialItem2 items[MT_SPATIAL2_MAX_ITEMS];
  /** Head node index of each hash bucket (-1 is empty). */
  int32_t bucket_head[MT_SPATIAL2_MAX_BUCKETS];
  /** Cell link node pool. */
  MtSpatialLink2 links[MT_SPATIAL2_MAX_LINKS];
} MtSpatialGrid2;

/** @brief 2D area query input and output buffer. */
typedef struct {
  MtAabb2 region;    /**< World area to query (min <= max). */
  uint32_t *out_ids; /**< Array receiving matching item identifiers. */
  size_t max_ids;    /**< Capacity of the out_ids array. */
} MtSpatialQuery2;

/**
 * @brief Initializes the 2D spatial hash grid with the given cell size.
 * @param cell_size Positive finite cell size (world units).
 * @param out Grid to initialize.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 */
MtResult mt_spatial2_init(float cell_size, MtSpatialGrid2 *out);

/**
 * @brief Resets all items and cell links in the grid.
 * @param grid Grid to reset. NULL is a no-op.
 */
void mt_spatial2_clear(MtSpatialGrid2 *grid);

/**
 * @brief Adds a new AABB item to the grid.
 * @param grid Active spatial grid.
 * @param item Item identifier and bounding box to add.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT on invalid input, or
 * MT_ERROR_OUT_OF_MEMORY when capacity is full.
 */
MtResult mt_spatial2_insert(MtSpatialGrid2 *grid, MtSpatialItem2 item);

/**
 * @brief Collects unique item identifiers intersecting the given AABB area.
 * @param grid Active spatial grid.
 * @param query Query area and caller output array.
 * @param out_count Number of unique items found (limited by max_ids).
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 */
MtResult mt_spatial2_query(const MtSpatialGrid2 *grid, MtSpatialQuery2 query,
                           size_t *out_count);

#endif
