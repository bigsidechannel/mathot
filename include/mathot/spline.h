#ifndef MATHOT_SPLINE_H
#define MATHOT_SPLINE_H

#include <mathot/log.h>
#include <mathot/math2.h>
#include <stdbool.h>
#include <stdint.h>

/** @file spline.h
 * @brief Cubic Bézier, 2D Catmull-Rom curves, and constant-speed
 * arc-length-parameterized 2D path follower (MtPath2).
 */

/** @brief Maximum number of control points that can be held in a 2D path. */
#define MT_PATH2_MAX_POINTS 64U

/** @brief 2D cubic Bézier curve control points. */
typedef struct {
  MtVec2 p0; /**< Start point. */
  MtVec2 p1; /**< First control handle. */
  MtVec2 p2; /**< Second control handle. */
  MtVec2 p3; /**< End point. */
} MtCubicBezier2;

/** @brief 2D Catmull-Rom curve segment (between p1..p2). */
typedef struct {
  MtVec2 p0; /**< Previous neighbor point. */
  MtVec2 p1; /**< Segment start (t = 0). */
  MtVec2 p2; /**< Segment end (t = 1). */
  MtVec2 p3; /**< Next neighbor point. */
} MtCatmullRom2;

/** @brief Input for creating a new 2D polyline path. */
typedef struct {
  const MtVec2 *points; /**< Array of at least 2 finite control points. */
  uint32_t count;       /**< Point count [2..MT_PATH2_MAX_POINTS]. */
  bool closed;          /**< Whether the last point closes to the first. */
} MtPath2Spec;

/** @brief 2D path with arc-length cache. */
typedef struct {
  /** Control points. */
  MtVec2 points[MT_PATH2_MAX_POINTS];
  /** Accumulated arc length up to each point. */
  float cum_lengths[MT_PATH2_MAX_POINTS];
  uint32_t count;     /**< Number of active points. */
  float total_length; /**< Total path length (including closure if closed). */
  bool closed;        /**< Whether the path is a closed loop. */
} MtPath2;

/** @brief 2D path sampling output. */
typedef struct {
  MtVec2 position; /**< Sampled world position. */
  MtVec2 tangent;  /**< Unit tangent vector in the direction of travel. */
} MtPathSample2;

/**
 * @brief Evaluates a 2D cubic Bézier curve for t in [0..1].
 * @param curve Control points.
 * @param t Parameter clamped to [0..1].
 * @return 2D position on the curve.
 */
MtVec2 mt_bezier2_eval(MtCubicBezier2 curve, float t);

/**
 * @brief Returns the derivative of a 2D cubic Bézier curve at t in [0..1].
 * @param curve Control points.
 * @param t Parameter clamped to [0..1].
 * @return Curve tangent vector (not normalized).
 */
MtVec2 mt_bezier2_tangent(MtCubicBezier2 curve, float t);

/**
 * @brief Evaluates a 2D Catmull-Rom segment (between p1..p2) for t in [0..1].
 * @param seg Four control points.
 * @param t Parameter clamped to [0..1].
 * @return 2D position on the curve.
 */
MtVec2 mt_catmull_rom2_eval(MtCatmullRom2 seg, float t);

/**
 * @brief Builds a 2D path with an arc-length cache from control points.
 * @param spec Control points, count, and closed flag.
 * @param out Path to build. Unchanged on error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 */
MtResult mt_path2_init(MtPath2Spec spec, MtPath2 *out);

/**
 * @brief Computes the position and unit tangent at the given distance along
 * the path.
 * On closed paths the distance wraps modulo the total length; on open paths
 * it is clamped to [0..total_length].
 * @param path Active 2D path.
 * @param distance Distance from the start of the path.
 * @param out_sample Position and unit tangent output.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 */
MtResult mt_path2_sample_distance(const MtPath2 *path, float distance,
                                  MtPathSample2 *out_sample);

#endif
