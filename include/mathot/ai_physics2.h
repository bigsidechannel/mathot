#ifndef MATHOT_AI_PHYSICS2_H
#define MATHOT_AI_PHYSICS2_H

#include <mathot/log.h>
#include <mathot/math2.h>
#include <mathot/physics2.h>
#include <mathot/tilemap.h>
#include <mathot/world2d.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file ai_physics2.h
 * @brief 2D ray casting, OBB collision (SAT), A* pathfinding, and AI
 * structures.
 */

/** @brief 2D ray with an origin, direction, and maximum length. */
typedef struct {
  MtVec2 origin;    /**< Origin point. */
  MtVec2 direction; /**< Non-zero direction vector. */
  float max_dist;   /**< Positive maximum distance. */
} MtRay2;

/** @brief 2D ray collision result. */
typedef struct {
  bool hit;       /**< Whether a collision occurred. */
  float distance; /**< Distance from the origin. */
  MtVec2 point;   /**< Impact point. */
  MtVec2 normal;  /**< Surface normal. */
} MtRayHit2;

/** @brief Layer-filtered 2D ray query target. */
typedef struct {
  MtAabb2 bounds;       /**< Target AABB bounds (min <= max). */
  MtLayerFilter filter; /**< Target collision layer and interaction mask. */
  uint32_t id;          /**< Caller-assigned target identifier. */
} MtRayTarget2;

/** @brief Layer-filtered 2D ray collision result. */
typedef struct {
  MtRayHit2 hit; /**< Nearest matching collision information. */
  size_t index;  /**< Array index of the matching target (0 if no hit). */
  uint32_t id;   /**< Identifier of the matching target (0 if no hit). */
} MtRayLayerHit2;

/** @brief Rotated 2D box (OBB). */
typedef struct {
  MtVec2 center;       /**< Center position. */
  MtVec2 half_extents; /**< Positive half extents. */
  float radians;       /**< Rotation angle (radians). */
} MtObb2;

/** @brief A* pathfinding start and goal cells. */
typedef struct {
  MtTileCoord start; /**< Start cell. */
  MtTileCoord goal;  /**< Goal cell. */
} MtPathQuery;

/** @brief Behavior tree node return status. */
typedef enum {
  MT_BT_SUCCESS = 0, /**< Success. */
  MT_BT_FAILURE = 1, /**< Failure. */
  MT_BT_RUNNING = 2, /**< Running. */
} MtBtStatus;

/** @brief Computes the nearest intersection of a ray with an axis-aligned
 * box. */
MtResult mt_raycast_aabb2(MtRay2 ray, MtAabb2 box, MtRayHit2 *out);

/** @brief Computes the nearest intersection of a ray with a 2D circle. */
MtResult mt_raycast_circle2(MtRay2 ray, MtCircle2 circle, MtRayHit2 *out);

/**
 * @brief Tests a ray against AABB targets with mutually matching layer/mask
 * and returns the nearest intersection.
 * On equal distance, the target with the lower array index is chosen.
 * @param ray Valid 2D ray (finite, non-zero direction, max_dist > 0).
 * @param ray_filter Ray layer and acceptance mask.
 * @param targets Target array to test. May be NULL when target_count == 0.
 * @param target_count Number of targets.
 * @param out Memory receiving the nearest matching result. Unchanged on
 * error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input or NULL
 * output.
 */
MtResult mt_raycast_aabb2_filtered(MtRay2 ray, MtLayerFilter ray_filter,
                                   const MtRayTarget2 *targets,
                                   size_t target_count, MtRayLayerHit2 *out);

/** @brief Performs the SAT collision test of two rotated 2D boxes (OBB). */
MtResult mt_collide_obb2(MtObb2 a, MtObb2 b, bool *out_hit);

/**
 * @brief Finds the 4-neighbor A* shortest path through empty (tile == 0)
 * cells of a tilemap.
 */
MtResult mt_astar_tilemap(MtTilemap2 map, MtPathQuery query,
                          MtTileCoord *out_path, size_t max_steps,
                          size_t *out_len);

/** @brief Danger/cost layer settings for weighted A* pathfinding. */
typedef struct {
  const MtDataLayer2 *danger_layer; /**< Optional danger/cost layer (may be
                                       NULL). */
  uint32_t danger_weight; /**< Extra cost multiplier per cell value. */
  uint16_t impassable_threshold; /**< This value and above are impassable
                                    (0 = tilemap only). */
} MtPathCostOptions;

/**
 * @brief Finds the 4-neighbor weighted A* shortest path with an optional
 * danger/cost data layer.
 * @param map Valid tilemap (0 = open, non-zero = wall).
 * @param query Start and goal cell coordinates.
 * @param options Optional danger layer, weight, and impassability threshold.
 * @param out_path Caller array receiving the path (may be NULL when
 * max_steps == 0).
 * @param max_steps Capacity of out_path.
 * @param out_len Memory receiving the path length on success. Unchanged on
 * error.
 * @return MT_SUCCESS, MT_ERROR_OUT_OF_MEMORY, or MT_ERROR_INVALID_ARGUMENT on
 * invalid input.
 */
MtResult mt_astar_tilemap_weighted(MtTilemap2 map, MtPathQuery query,
                                   MtPathCostOptions options,
                                   MtTileCoord *out_path, size_t max_steps,
                                   size_t *out_len);

/** @brief Sequence behavior tree node: SUCCESS if all children succeed. */
MtBtStatus mt_bt_sequence(const MtBtStatus *children, size_t count);

/** @brief Selector behavior tree node: SUCCESS if any child succeeds. */
MtBtStatus mt_bt_selector(const MtBtStatus *children, size_t count);

#endif
