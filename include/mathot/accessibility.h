#ifndef MATHOT_ACCESSIBILITY_H
#define MATHOT_ACCESSIBILITY_H

#include <mathot/log.h>
#include <mathot/renderer.h>
#include <stdbool.h>

/** @file accessibility.h
 * @brief Text scaling, reduced motion, high contrast, and colorblind
 * adaptation profile.
 */

/** @brief Colorblind adaptation modes. */
typedef enum {
  MT_COLORBLIND_NONE = 0,         /**< No transformation. */
  MT_COLORBLIND_PROTANOPIA = 1,   /**< Red-blindness. */
  MT_COLORBLIND_DEUTERANOPIA = 2, /**< Green-blindness. */
  MT_COLORBLIND_TRITANOPIA = 3    /**< Blue-blindness. */
} MtColorblindMode;

/** @brief User accessibility profile. */
typedef struct {
  float text_scale;                 /**< Text scale multiplier [0.75..2.5]. */
  bool reduced_motion;              /**< Reduce shake and fast animation. */
  bool high_contrast;               /**< High contrast mode. */
  MtColorblindMode colorblind_mode; /**< Colorblind transformation mode. */
} MtAccessibility;

/** @brief Returns the default accessibility profile. */
MtAccessibility mt_accessibility_default(void);

/**
 * @brief Scales a base font size using the accessibility profile.
 * @param profile Valid accessibility profile.
 * @param base_px Positive base pixel size.
 * @param out_px Scaled pixel size.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 */
MtResult mt_accessibility_scale_font(const MtAccessibility *profile,
                                     float base_px, float *out_px);

/**
 * @brief Transforms a linear RGBA color according to the selected colorblind
 * and high contrast mode.
 * @param color Input color [0..1].
 * @param mode Colorblind mode.
 * @param high_contrast Whether to apply high contrast enhancement.
 * @return Adapted linear RGBA color.
 */
MtColor mt_color_accessibility(MtColor color, MtColorblindMode mode,
                               bool high_contrast);

/** @brief Foreground and background color pair (for contrast measurement). */
typedef struct {
  MtColor foreground; /**< Foreground / text color [0..1]. */
  MtColor background; /**< Background color [0..1]. */
} MtColorPair;

/**
 * @brief Computes the Rec.709 relative luminance of a linear RGB color.
 * Non-finite channels or channels outside [0..1] are safely clamped.
 * @param color Linear RGBA color.
 * @return Relative luminance value in [0..1].
 */
float mt_color_luminance(MtColor color);

/**
 * @brief Computes the WCAG relative contrast ratio between two linear colors.
 * @param pair Foreground and background color pair.
 * @return Contrast ratio in [1..21].
 */
float mt_color_contrast_ratio(MtColorPair pair);

/**
 * @brief Converts a linear RGBA color to grayscale while preserving the alpha
 * channel.
 * @param color Input linear RGBA color.
 * @return Grayscale color with r == g == b == luminance.
 */
MtColor mt_color_grayscale(MtColor color);

#endif
