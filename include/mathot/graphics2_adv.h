#ifndef MATHOT_GRAPHICS2_ADV_H
#define MATHOT_GRAPHICS2_ADV_H

#include <mathot/log.h>
#include <mathot/math2.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file graphics2_adv.h
 * @brief 2D ışık/gölge görüş hattı, 2D iskelet animasyonu ve zengin metin.
 */

/** @brief 2D noktasal ışık kaynağı. */
typedef struct {
  MtVec2 position; /**< Dünya konumu. */
  float radius;    /**< Pozitif etki yarıçapı. */
  float intensity; /**< Negatif olmayan parlaklık. */
} MtLight2;

/** @brief Gölge oluşturan 2D engel doğru parçası. */
typedef struct {
  MtVec2 a; /**< Başlangıç ucu. */
  MtVec2 b; /**< Bitiş ucu. */
} MtOccluder2;

/** @brief 2D iskelet hiyerarşisindeki tek bir kemik. */
typedef struct {
  int32_t parent;     /**< Üst kemik dizini (-1 = kök). */
  MtTransform2 local; /**< Yerel dönüşüm. */
} MtBone2;

/** @brief Zengin metin satır kırma sonucu. */
typedef struct {
  size_t line_count;  /**< Toplam satır sayısı. */
  float max_width;    /**< En geniş satır (piksel). */
  float total_height; /**< Toplam yükseklik (piksel). */
} MtRichTextMetrics;

/** @brief Noktadaki ışık şiddetini engel gölgelerini de hesaba katarak ölçer.
 */
MtResult mt_light2_sample(MtLight2 light, MtVec2 point,
                          const MtOccluder2 *occluders, size_t occluder_count,
                          float *out_level);

/** @brief 2D kemik hiyerarşisinin dünya dönüşümlerini hesaplar. */
MtResult mt_skeleton2_solve(const MtBone2 *bones, size_t count,
                            MtTransform2 *out_world);

/** @brief İskelet poz karışımı girdisi. */
typedef struct {
  const MtBone2 *pose_a; /**< Başlangıç pozu. */
  const MtBone2 *pose_b; /**< Hedef pozu. */
  size_t count;          /**< Kemik sayısı. */
  float weight;          /**< Karışım ağırlığı [0, 1]. */
} MtSkeletonBlendSpec;

/** @brief Zengin metin satır kırma düzeni. */
typedef struct {
  float scale;     /**< Pozitif yazı ölçeği. */
  float max_width; /**< Pozitif azami satır genişliği. */
} MtRichTextLayout;

/** @brief İki 2D iskelet pozu arasında t in [0,1] oranında ara değerler. */
MtResult mt_skeleton2_blend(MtSkeletonBlendSpec spec, MtBone2 *out_pose);

/** @brief Renk etiketlerini ([color=...], [/color]) ayıklayıp metni kırar. */
MtResult mt_richtext_wrap(const char *utf8, MtRichTextLayout layout,
                          MtRichTextMetrics *out);

#endif
