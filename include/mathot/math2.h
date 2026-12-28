#ifndef MATHOT_MATH2_H
#define MATHOT_MATH2_H

#include <mathot/log.h>
#include <stdint.h>

/** @file math2.h
 * @brief İki boyutta sağa X, yukarı Y. Değer türleri tahsis gerektirmez.
 */

/** @brief Aynı birimde sonlu iki bileşen. */
typedef struct {
  float x; /**< Yatay bileşen. */
  float y; /**< Dikey bileşen. */
} MtVec2;

/** @brief Sol üstten sağa ve aşağı piksel konumu ile pozitif boyutlar. */
typedef struct {
  /** @brief Soldan uzaklık (piksel). */
  float x;
  /** @brief Üstten uzaklık (piksel). */
  float y;
  /** @brief Genişlik (piksel). */
  float width;
  /** @brief Yükseklik (piksel). */
  float height;
} MtRect;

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

/** @brief Ortografik kamera. Konum dünya biriminde, açı radyan, yakınlık
 * dünya birimi başına pozitif piksel sayısıdır.
 */
typedef struct {
  MtVec2 position; /**< Dünya merkez konumu. */
  float radians;   /**< Kamera açısı (radyan). */
  float zoom;      /**< Birim başına pozitif piksel sayısı. */
} MtCamera2;

/**
 * @brief Dünya noktasını sol üstten sağa ve aşağı artan piksele taşır.
 * Kamera konumu yüzeyin merkezine düşer. Kırpma ve yuvarlama yapılmaz.
 * @param camera Sonlu konum ve açı, pozitif sonlu yakınlık.
 * @param width Çizim yüzeyinin piksel genişliği, sıfır olamaz.
 * @param height Çizim yüzeyinin piksel yüksekliği, sıfır olamaz.
 * @param world Sonlu dünya noktası.
 * @param out Başarıda ekran noktasını alan bellek. Hatada değişmez.
 * @return MT_SUCCESS veya geçersiz girdi, NULL çıktı ya da sonuç
 * taşmasında MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_camera2_world_to_screen(MtCamera2 camera, uint32_t width,
                                    uint32_t height, MtVec2 world, MtVec2 *out);

/**
 * @brief Ekran pikselini dünya noktasına taşır. Yüzey dışını da kabul eder.
 * @param camera Sonlu konum ve açı, pozitif sonlu yakınlık.
 * @param width Çizim yüzeyinin pozitif piksel genişliği.
 * @param height Çizim yüzeyinin pozitif piksel yüksekliği.
 * @param screen Sol üstten sağa ve aşağı artan sonlu piksel koordinatı.
 * @param out Başarıda dünya noktasını alan bellek. Hatada değişmez.
 * @return MT_SUCCESS veya geçersiz girdi, NULL çıktı ya da sonuç
 * taşmasında MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_camera2_screen_to_world(MtCamera2 camera, uint32_t width,
                                    uint32_t height, MtVec2 screen,
                                    MtVec2 *out);

#endif
