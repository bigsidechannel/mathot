#ifndef MATHOT_IMAGE_H
#define MATHOT_IMAGE_H
#include <stdint.h>

/** @file image.h
 * @brief Tight RGBA8 sRGB pixel array in row order from the top left.
 */

/** @brief Positive pixel dimensions and 4 × width bytes per row.
 * The function providing the data defines ownership.
 */
typedef struct {
  unsigned width;  /**< Pixel width. */
  unsigned height; /**< Pixel height. */
  uint8_t *rgba;   /**< Tight RGBA8 pixel memory. */
} MtImage;
#endif
