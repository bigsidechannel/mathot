#ifndef MATHOT_GRAPHICS2_H
#define MATHOT_GRAPHICS2_H

#include <mathot/log.h>
#include <mathot/math2.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file graphics2.h
 * @brief 2D light/shadow line of sight, 2D skeletal animation, and rich text.
 */

/** @brief 2D point light source. */
typedef struct {
  MtVec2 position; /**< World position. */
  float radius;    /**< Positive influence radius. */
  float intensity; /**< Non-negative brightness. */
} MtLight2;

/** @brief Shadow-casting 2D occluder line segment. */
typedef struct {
  MtVec2 a; /**< Start endpoint. */
  MtVec2 b; /**< End endpoint. */
} MtOccluder2;

/** @brief Single bone in a 2D skeleton hierarchy. */
typedef struct {
  int32_t parent;     /**< Parent bone index (-1 = root). */
  MtTransform2 local; /**< Local transform. */
} MtBone2;

/** @brief Rich text line wrapping result. */
typedef struct {
  size_t line_count;  /**< Total line count. */
  float max_width;    /**< Widest line (pixels). */
  float total_height; /**< Total height (pixels). */
} MtRichTextMetrics;

/** @brief Samples light intensity at a point, accounting for occluder
 * shadows.
 */
MtResult mt_light2_sample(MtLight2 light, MtVec2 point,
                          const MtOccluder2 *occluders, size_t occluder_count,
                          float *out_level);

/** @brief Computes world transforms of a 2D bone hierarchy. */
MtResult mt_skeleton2_solve(const MtBone2 *bones, size_t count,
                            MtTransform2 *out_world);

/** @brief Skeleton pose blend input. */
typedef struct {
  const MtBone2 *pose_a; /**< Start pose. */
  const MtBone2 *pose_b; /**< Target pose. */
  size_t count;          /**< Bone count. */
  float weight;          /**< Blend weight [0, 1]. */
} MtSkeletonBlendSpec;

/** @brief Rich text line wrapping layout. */
typedef struct {
  float scale;     /**< Positive font scale. */
  float max_width; /**< Positive maximum line width. */
} MtRichTextLayout;

/** @brief Interpolates between two 2D skeleton poses at ratio t in [0,1]. */
MtResult mt_skeleton2_blend(MtSkeletonBlendSpec spec, MtBone2 *out_pose);

/** @brief Strips color tags ([color=...], [/color]) and wraps the text. */
MtResult mt_richtext_wrap(const char *utf8, MtRichTextLayout layout,
                          MtRichTextMetrics *out);

#endif
