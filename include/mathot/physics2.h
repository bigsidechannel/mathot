#ifndef MATHOT_PHYSICS2_H
#define MATHOT_PHYSICS2_H

#include <mathot/log.h>
#include <mathot/math2.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file physics2.h
 * @brief Basic 2D collision queries and fixed-step deterministic motion.
 */

/** @brief Axis-aligned 2D bounding box (min <= max). */
typedef struct {
  MtVec2 min; /**< Bottom-left corner (world units). */
  MtVec2 max; /**< Top-right corner (world units). */
} MtAabb2;

/** @brief 2D circle with center and non-negative radius. */
typedef struct {
  MtVec2 center; /**< Center position (world units). */
  float radius;  /**< Non-negative radius. */
} MtCircle2;

/** @brief Contact or intersection result between two shapes. */
typedef struct {
  bool hit;      /**< Whether there is an intersection or contact. */
  bool touching; /**< Whether it is boundary contact only. */
  MtVec2 normal; /**< Unit direction separating the first shape from the
                    second. */
  float depth;   /**< Penetration depth (0 on contact). */
} MtHit2;

/** @brief 2D moving body with an AABB collider. */
typedef struct {
  MtVec2 position;     /**< Center position (world units). */
  MtVec2 velocity;     /**< Velocity (world units / second). */
  MtVec2 acceleration; /**< Constant acceleration (world units / second²). */
  MtVec2 half_extents; /**< Non-negative half extents. */
} MtBody2;

/** @brief Nanosecond-based fixed physics step accumulator. */
typedef struct {
  uint64_t fixed_step_ns;  /**< Positive fixed step duration (ns). */
  uint64_t accumulator_ns; /**< Remaining accumulated time (ns). */
  uint64_t step_count;     /**< Total completed step count. */
} MtStepper2;

/**
 * @brief Computes the separated, touching, or intersecting state of two
 * axis-aligned boxes.
 * @param a Valid first box (finite, min <= max).
 * @param b Valid second box (finite, min <= max).
 * @param out Memory receiving the collision result on success. Unchanged on
 * error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on an invalid box or NULL
 * output.
 */
MtResult mt_collide_aabb2(MtAabb2 a, MtAabb2 b, MtHit2 *out);

/**
 * @brief Computes the separated, touching, or intersecting state of two
 * circles.
 * @param a Valid first circle (finite, radius >= 0).
 * @param b Valid second circle (finite, radius >= 0).
 * @param out Memory receiving the collision result on success. Unchanged on
 * error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on an invalid circle or
 * NULL output.
 */
MtResult mt_collide_circle2(MtCircle2 a, MtCircle2 b, MtHit2 *out);

/**
 * @brief Computes the separated, touching, or intersecting state of a box and
 * a circle.
 * The normal vector points in the direction separating the box from the
 * circle.
 * @param box Valid box (finite, min <= max).
 * @param circle Valid circle (finite, radius >= 0).
 * @param out Memory receiving the collision result on success. Unchanged on
 * error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on an invalid shape or NULL
 * output.
 */
MtResult mt_collide_aabb2_circle2(MtAabb2 box, MtCircle2 circle, MtHit2 *out);

/**
 * @brief Initializes the fixed-step physics accumulator in a zero state.
 * @param fixed_step_ns Positive fixed step duration (nanoseconds).
 * @param out Memory receiving the accumulator on success. Unchanged on error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on zero duration or NULL
 * output.
 */
MtResult mt_stepper2_init(uint64_t fixed_step_ns, MtStepper2 *out);

/**
 * @brief Advances the body by a single fixed step and resolves static
 * obstacles.
 * @param body Valid moving body. Unchanged on error.
 * @param step_ns Positive step duration (nanoseconds).
 * @param obstacles Static AABB obstacles. May be NULL when obstacle_count == 0.
 * @param obstacle_count Number of obstacles.
 * @param out_collided Optional collision flag. May be NULL.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input or numeric
 * overflow.
 */
MtResult mt_body2_step(MtBody2 *body, uint64_t step_ns,
                       const MtAabb2 *obstacles, size_t obstacle_count,
                       bool *out_collided);

/**
 * @brief Advances the body by splitting a variable frame duration into fixed
 * steps.
 * The same total duration given in different frame intervals produces the
 * same step count and the same body state.
 * @param stepper Valid fixed step accumulator. Unchanged on error.
 * @param delta_ns Elapsed frame duration (nanoseconds). Zero has no effect.
 * @param body Valid moving body. Unchanged on error.
 * @param obstacles Static AABB obstacles. May be NULL when obstacle_count == 0.
 * @param obstacle_count Number of obstacles.
 * @param out_steps Optional number of steps processed in this call. May be
 * NULL.
 * @param out_collided Optional collision flag. May be NULL.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input or
 * overflow.
 */
MtResult mt_body2_advance(MtStepper2 *stepper, uint64_t delta_ns, MtBody2 *body,
                          const MtAabb2 *obstacles, size_t obstacle_count,
                          size_t *out_steps, bool *out_collided);

/**
 * @brief Applies the normal and friction impulse on the top surface of a
 * horizontal platform.
 * Call after the free step. The platform is the box at that moment. The
 * body's bottom edge must be within the box height, with its center on or
 * above the top surface. If there is no positive horizontal overlap or the
 * body is rising, the operation has no effect.
 * @param body Valid body. Preserved on error.
 * @param platform Finite platform with positive dimensions.
 * @param speed_x Horizontal surface speed (units/s).
 * @param friction Finite, non-negative friction coefficient.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 */
MtResult mt_body2_resolve_platform(MtBody2 *body, MtAabb2 platform,
                                   float speed_x, float friction);

/**
 * @brief Constrains the center distance of two equal-mass bodies.
 * After the step, corrects the centers symmetrically and removes relative
 * velocity along the link. With coincident centers the direction is
 * ambiguous and the operation is rejected.
 * @param a First body. Preserved on error.
 * @param b Separate second body. Preserved on error.
 * @param length Positive finite target distance (world units).
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input,
 * unrepresentable result, or coincident centers.
 */
MtResult mt_body2_constrain_distance(MtBody2 *a, MtBody2 *b, float length);

/** @brief 32-bit collision layer and interaction mask. */
typedef struct {
  uint32_t layer; /**< Layer bits the object belongs to. */
  uint32_t mask;  /**< Target layer bits the object can collide with. */
} MtLayerFilter;

/** @brief Pair of filters for mutual layer/mask matching. */
typedef struct {
  MtLayerFilter a; /**< Layer and mask of the first object. */
  MtLayerFilter b; /**< Layer and mask of the second object. */
} MtLayerPair;

/** @brief Trigger zone state transition. */
typedef enum {
  MT_TRIGGER_NONE = 0,  /**< Remains outside the zone. */
  MT_TRIGGER_ENTER = 1, /**< Newly entered the zone in this step. */
  MT_TRIGGER_STAY = 2,  /**< Remains inside the zone. */
  MT_TRIGGER_EXIT = 3   /**< Left the zone in this step. */
} MtTriggerState;

/** @brief Layer-filtered 2D AABB trigger zone. */
typedef struct {
  MtAabb2 bounds;       /**< Trigger area (min <= max). */
  MtLayerFilter filter; /**< Zone layer and acceptance mask. */
  bool inside;          /**< Whether it was inside in the previous step. */
} MtTriggerZone2;

/** @brief Actor information tested against a trigger zone. */
typedef struct {
  MtAabb2 actor_bounds;       /**< Actor AABB bounds. */
  MtLayerFilter actor_filter; /**< Actor layer and mask. */
} MtTriggerProbe2;

/** @brief 2D line segment defined by two endpoints. */
typedef struct {
  MtVec2 start; /**< Start point (world units). */
  MtVec2 end;   /**< End point (world units). */
} MtSegment2;

/** @brief Returns whether the layer/mask filters of two objects match each
 * other. */
bool mt_layers_match(MtLayerPair pair);

/** @brief Initializes a 2D AABB trigger zone. */
MtResult mt_trigger2_init(MtAabb2 bounds, MtLayerFilter filter,
                          MtTriggerZone2 *out);

/** @brief Updates the trigger zone with the given actor and returns the state
 * transition. */
MtResult mt_trigger2_update(MtTriggerZone2 *zone, MtTriggerProbe2 probe,
                            MtTriggerState *out_state);

/** @brief Computes the collision between a 2D circle and a line segment. */
MtResult mt_collide_circle_segment2(MtCircle2 circle, MtSegment2 segment,
                                    MtHit2 *out);

/** @brief Swept AABB continuous collision detection (CCD) hit result. */
typedef struct {
  bool hit;      /**< Whether a collision occurred along the sweep. */
  float toi;     /**< Time of impact in [0, 1]. */
  MtVec2 normal; /**< Impact normal pushing moving box away from target. */
} MtSweepHit2;

/** @brief Maximum vertex count for convex 2D polygons. */
enum { MT_POLY2_MAX_VERTS = 16 };

/** @brief Convex 2D polygon (3..MT_POLY2_MAX_VERTS vertices, CCW or CW). */
typedef struct {
  MtVec2 verts[MT_POLY2_MAX_VERTS]; /**< Polygon vertex positions. */
  size_t count;                     /**< Active vertex count (3..16). */
} MtPoly2;

/** @brief Swept AABB vs static AABB continuous collision test (prevents
 * tunneling). */
MtResult mt_sweep_aabb2(MtAabb2 moving, MtVec2 delta, MtAabb2 target,
                        MtSweepHit2 *out);

/** @brief Step a 2D body with swept AABB CCD against static obstacles. */
MtResult mt_body2_step_ccd(MtBody2 *body, uint64_t step_ns,
                           const MtAabb2 *obstacles, size_t obstacle_count,
                           bool *out_collided);

/** @brief Convex polygon vs convex polygon SAT collision test. */
MtResult mt_collide_poly2(const MtPoly2 *a, const MtPoly2 *b, MtHit2 *out);

/** @brief Damped Hookean spring joint between two equal-mass 2D bodies. */
MtResult mt_body2_constrain_spring(MtBody2 *a, MtBody2 *b, float rest_length,
                                   float stiffness, float damping,
                                   float dt_sec);

/** @brief One-way platform resolution (only lands when descending from above).
 */
MtResult mt_body2_resolve_oneway(MtBody2 *body, MtAabb2 platform,
                                 float prev_bottom_y);

#endif
