#ifndef MATHOT_MATH2_H
#define MATHOT_MATH2_H

#include <mathot/log.h>

/** @file math2.h
 * @brief İki boyutta sağa X, yukarı Y. Değer türleri tahsis gerektirmez.
 */

/** @brief Aynı birimde sonlu iki bileşen. */
typedef struct {
  float x; /**< Yatay bileşen. */
  float y; /**< Dikey bileşen. */
} MtVec2;

/** @brief Yerel ölçek, radyan cinsinden saat yönünün tersine dönüş ve
 * dünya biriminde öteleme. Ölçek boyutsuzdur ve sıfır olabilir.
 */
typedef struct {
  MtVec2 scale;       /**< Boyutsuz yerel ölçek. */
  float radians;      /**< Dönüş açısı (radyan). */
  MtVec2 translation; /**< Dünya biriminde öteleme. */
} MtTransform2;

/** @brief İki vektörün toplamını aynı birimde döndürür. Sonuç sonlu olmalı. */
MtVec2 mt_vec2_add(MtVec2 a, MtVec2 b);

/** @brief a - b farkını aynı birimde döndürür. Sonuç sonlu olmalı. */
MtVec2 mt_vec2_sub(MtVec2 a, MtVec2 b);

/**
 * @brief Aynı yönde birim vektör üretir.
 * @param value Sonlu, sıfırdan farklı vektör.
 * @param out Başarıda boyutsuz sonucu alan çağıran belleği.
 * @return MT_SUCCESS veya geçersiz değer ya da NULL çıktıda
 * MT_ERROR_INVALID_ARGUMENT. Hata halinde çıktı değişmez.
 */
MtResult mt_vec2_normalize(MtVec2 value, MtVec2 *out);

/** @brief Noktaları değiştirmeyen birim dönüşümü değer olarak döndürür. */
MtTransform2 mt_transform2_identity(void);

/**
 * @brief Yerel noktayı önce ölçekleyip döndürür, sonra öteler.
 * @param transform Sonlu dönüşüm. Ara değerler float aralığında kalmalı.
 * @param point Ötelemeyle aynı birimde yerel nokta.
 * @return Dünya koordinatlarında değer kopyası.
 */
MtVec2 mt_transform2_point(MtTransform2 transform, MtVec2 point);

#endif
