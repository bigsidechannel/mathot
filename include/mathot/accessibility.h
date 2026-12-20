#ifndef MATHOT_ACCESSIBILITY_H
#define MATHOT_ACCESSIBILITY_H

#include <mathot/log.h>
#include <mathot/renderer.h>
#include <stdbool.h>

/** @file accessibility.h
 * @brief Metin ölçekleme, azaltılmış hareket, yüksek karşıtlık ve renk
 * körlüğü uyarlama profili.
 */

/** @brief Renk körlüğü uyarlama kipleri. */
typedef enum {
  MT_COLORBLIND_NONE = 0,         /**< Renk dönüşümü yok. */
  MT_COLORBLIND_PROTANOPIA = 1,   /**< Kırmızı duyarsızlığı uyarlaması. */
  MT_COLORBLIND_DEUTERANOPIA = 2, /**< Yeşil duyarsızlığı uyarlaması. */
  MT_COLORBLIND_TRITANOPIA = 3    /**< Mavi duyarsızlığı uyarlaması. */
} MtColorblindMode;

/** @brief Kullanıcı erişilebilirlik profili. */
typedef struct {
  float text_scale;                 /**< Metin ölçek çarpanı [0.75..2.5]. */
  bool reduced_motion;              /**< Sarsıntı/hızlı animasyonu azalt. */
  bool high_contrast;               /**< Yüksek karşıtlık kipi. */
  MtColorblindMode colorblind_mode; /**< Renk körlüğü dönüşüm kipi. */
} MtAccessibility;

/** @brief Varsayılan erişilebilirlik profilini döndürür. */
MtAccessibility mt_accessibility_default(void);

/**
 * @brief Temel yazı boyutunu erişilebilirlik profiliyle ölçekler.
 * @param profile Geçerli erişilebilirlik profili.
 * @param base_px Pozitif temel piksel boyutu.
 * @param out_px Ölçeklenmiş piksel boyutu.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_accessibility_scale_font(const MtAccessibility *profile,
                                     float base_px, float *out_px);

/**
 * @brief Doğrusal RGBA rengini seçilen renk körlüğü ve yüksek karşıtlık
 * kipine göre dönüştürür.
 * @param color Girdi rengi [0..1].
 * @param mode Renk körlüğü kipi.
 * @param high_contrast Yüksek karşıtlık güçlendirmesi uygulansın mı?
 * @return Uyarlanmış doğrusal RGBA rengi.
 */
MtColor mt_color_accessibility(MtColor color, MtColorblindMode mode,
                               bool high_contrast);

#endif
