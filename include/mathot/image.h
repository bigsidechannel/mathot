#ifndef MATHOT_IMAGE_H
#define MATHOT_IMAGE_H
#include <stdint.h>

/** @file image.h
 * @brief Sol üstten satır sırasıyla sıkı RGBA8 sRGB piksel dizisi.
 */

/** @brief Pozitif piksel boyutları ve satır başına 4 × width bayt.
 * Sahipliği veriyi sağlayan işlev tanımlar.
 */
typedef struct {
  unsigned width;  /**< Piksel genişliği. */
  unsigned height; /**< Piksel yüksekliği. */
  uint8_t *rgba;   /**< Sıkı RGBA8 piksel belleği. */
} MtImage;
#endif
