#ifndef MATHOT_MATH2_H
#define MATHOT_MATH2_H

#include <mathot/log.h>
#include <stdint.h>

/** @file math2.h
 * @brief Two dimensions with X to the right and Y up. Value types require no
 * allocation.
 */

/** @brief Two finite components in the same unit. */
typedef struct {
  float x; /**< Horizontal component. */
  float y; /**< Vertical component. */
} MtVec2;

/** @brief Pixel position from the top left to the right and down, with
 * positive dimensions. */
typedef struct {
  /** @brief Distance from the left (pixels). */
  float x;
  /** @brief Distance from the top (pixels). */
  float y;
  /** @brief Width (pixels). */
  float width;
  /** @brief Height (pixels). */
  float height;
} MtRect;

/** @brief Local scale, counter-clockwise rotation in radians, and translation
 * in world units. Scale is dimensionless and may be zero.
 */
typedef struct {
  MtVec2 scale;       /**< Dimensionless local scale. */
  float radians;      /**< Rotation angle (radians). */
  MtVec2 translation; /**< Translation in world units. */
} MtTransform2;

/** @brief Returns the sum of two vectors in the same unit. The result must be
 * finite. */
MtVec2 mt_vec2_add(MtVec2 a, MtVec2 b);

/** @brief Returns the difference a - b in the same unit. The result must be
 * finite. */
MtVec2 mt_vec2_sub(MtVec2 a, MtVec2 b);

/**
 * @brief Produces a unit vector in the same direction.
 * @param value Finite, non-zero vector.
 * @param out Caller memory receiving the dimensionless result on success.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on an invalid value or NULL
 * output. On error the output is unchanged.
 */
MtResult mt_vec2_normalize(MtVec2 value, MtVec2 *out);

/** @brief Returns the identity transform that leaves points unchanged, as a
 * value. */
MtTransform2 mt_transform2_identity(void);

/**
 * @brief Scales the local point, then rotates it, then translates it.
 * @param transform Finite transform. Intermediate values must stay within
 * float range.
 * @param point Local point in the same unit as the translation.
 * @return Value copy in world coordinates.
 */
MtVec2 mt_transform2_point(MtTransform2 transform, MtVec2 point);

/** @brief Orthographic camera. Position is in world units, angle in radians,
 * and zoom is positive pixels per world unit.
 */
typedef struct {
  MtVec2 position; /**< World center position. */
  float radians;   /**< Camera angle (radians). */
  float zoom;      /**< Positive pixels per unit. */
} MtCamera2;

/**
 * @brief Maps a world point to pixels increasing from the top left to the
 * right and down.
 * The camera position falls at the center of the surface. No clipping or
 * rounding is performed.
 * @param camera Finite position and angle, positive finite zoom.
 * @param width Pixel width of the drawing surface, must not be zero.
 * @param height Pixel height of the drawing surface, must not be zero.
 * @param world Finite world point.
 * @param out Memory receiving the screen point on success. Unchanged on
 * error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input, NULL
 * output, or result overflow.
 */
MtResult mt_camera2_world_to_screen(MtCamera2 camera, uint32_t width,
                                    uint32_t height, MtVec2 world, MtVec2 *out);

/**
 * @brief Maps a screen pixel to a world point. Accepts points outside the
 * surface too.
 * @param camera Finite position and angle, positive finite zoom.
 * @param width Positive pixel width of the drawing surface.
 * @param height Positive pixel height of the drawing surface.
 * @param screen Finite pixel coordinate increasing from the top left to the
 * right and down.
 * @param out Memory receiving the world point on success. Unchanged on
 * error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input, NULL
 * output, or result overflow.
 */
MtResult mt_camera2_screen_to_world(MtCamera2 camera, uint32_t width,
                                    uint32_t height, MtVec2 screen,
                                    MtVec2 *out);

#endif
