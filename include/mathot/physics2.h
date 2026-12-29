#ifndef MATHOT_PHYSICS2_H
#define MATHOT_PHYSICS2_H

#include <mathot/log.h>
#include <mathot/math2.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file physics2.h
 * @brief Temel 2D çarpışma sorguları ve sabit adımlı deterministik hareket.
 */

/** @brief Eksenlere hizalı 2D sınırlayıcı kutu (min <= max). */
typedef struct {
  MtVec2 min; /**< Alt sol köşe (dünya birimi). */
  MtVec2 max; /**< Üst sağ köşe (dünya birimi). */
} MtAabb2;

/** @brief Merkez ve negatif olmayan yarıçaplı 2D daire. */
typedef struct {
  MtVec2 center; /**< Merkez konumu (dünya birimi). */
  float radius;  /**< Negatif olmayan yarıçap. */
} MtCircle2;

/** @brief İki şekil arasındaki temas veya kesişme sonucu. */
typedef struct {
  bool hit;      /**< Kesişim veya temas var mı? */
  bool touching; /**< Yalnızca sınır teması mı? */
  MtVec2 normal; /**< Birinci şekli ikinciden ayıran birim yön. */
  float depth;   /**< İç içe geçme derinliği (temasta 0). */
} MtHit2;

/** @brief AABB çarpıştırıcılı 2D hareketli gövde. */
typedef struct {
  MtVec2 position;     /**< Merkez konumu (dünya birimi). */
  MtVec2 velocity;     /**< Hız (dünya birimi / saniye). */
  MtVec2 acceleration; /**< Sabit ivme (dünya birimi / saniye²). */
  MtVec2 half_extents; /**< Negatif olmayan yarı boyutlar. */
} MtBody2;

/** @brief Nanosaniye tabanlı sabit fizik adımı biriktiricisi. */
typedef struct {
  uint64_t fixed_step_ns;  /**< Pozitif sabit adım süresi (ns). */
  uint64_t accumulator_ns; /**< Kalan birikmiş süre (ns). */
  uint64_t step_count;     /**< Tamamlanan toplam adım sayısı. */
} MtStepper2;

/**
 * @brief İki eksen hizalı kutunun ayrık, temas veya kesişim durumunu hesaplar.
 * @param a Geçerli birinci kutu (sonlu, min <= max).
 * @param b Geçerli ikinci kutu (sonlu, min <= max).
 * @param out Başarıda çarpışma sonucunu alan bellek. Hatada değişmez.
 * @return MT_SUCCESS veya geçersiz kutu ya da NULL çıktıda
 * MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_collide_aabb2(MtAabb2 a, MtAabb2 b, MtHit2 *out);

/**
 * @brief İki dairenin ayrık, temas veya kesişim durumunu hesaplar.
 * @param a Geçerli birinci daire (sonlu, radius >= 0).
 * @param b Geçerli ikinci daire (sonlu, radius >= 0).
 * @param out Başarıda çarpışma sonucunu alan bellek. Hatada değişmez.
 * @return MT_SUCCESS veya geçersiz daire ya da NULL çıktıda
 * MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_collide_circle2(MtCircle2 a, MtCircle2 b, MtHit2 *out);

/**
 * @brief Kutu ile dairenin ayrık, temas veya kesişim durumunu hesaplar.
 * Normal vektörü kutuyu daireden ayıran yöndedir.
 * @param box Geçerli kutu (sonlu, min <= max).
 * @param circle Geçerli daire (sonlu, radius >= 0).
 * @param out Başarıda çarpışma sonucunu alan bellek. Hatada değişmez.
 * @return MT_SUCCESS veya geçersiz şekil ya da NULL çıktıda
 * MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_collide_aabb2_circle2(MtAabb2 box, MtCircle2 circle, MtHit2 *out);

/**
 * @brief Sabit adımlı fizik biriktiricisini sıfır durumda başlatır.
 * @param fixed_step_ns Pozitif sabit adım süresi (nanosaniye).
 * @param out Başarıda biriktiriciyi alan bellek. Hatada değişmez.
 * @return MT_SUCCESS veya sıfır süre ya da NULL çıktıda
 * MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_stepper2_init(uint64_t fixed_step_ns, MtStepper2 *out);

/**
 * @brief Gövdeyi tek bir sabit adımda ilerletir ve statik engelleri çözer.
 * @param body Geçerli hareketli gövde. Hatada değişmez.
 * @param step_ns Pozitif adım süresi (nanosaniye).
 * @param obstacles Statik AABB engelleri. obstacle_count == 0 ise NULL
 * olabilir.
 * @param obstacle_count Engel sayısı.
 * @param out_collided İsteğe bağlı çarpışma bayrağı. NULL olabilir.
 * @return MT_SUCCESS veya geçersiz girdi ya da sayısal taşmada
 * MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_body2_step(MtBody2 *body, uint64_t step_ns,
                       const MtAabb2 *obstacles, size_t obstacle_count,
                       bool *out_collided);

/**
 * @brief Değişken kare süresini sabit adımlara bölerek gövdeyi ilerletir.
 * Aynı toplam süre farklı kare aralıklarıyla verildiğinde aynı adım sayısını
 * ve aynı gövde durumunu üretir.
 * @param stepper Geçerli sabit adım biriktiricisi. Hatada değişmez.
 * @param delta_ns Geçen kare süresi (nanosaniye). Sıfır etkisizdir.
 * @param body Geçerli hareketli gövde. Hatada değişmez.
 * @param obstacles Statik AABB engelleri. obstacle_count == 0 ise NULL
 * olabilir.
 * @param obstacle_count Engel sayısı.
 * @param out_steps İsteğe bağlı bu çağrıda işlenen adım sayısı. NULL olabilir.
 * @param out_collided İsteğe bağlı çarpışma bayrağı. NULL olabilir.
 * @return MT_SUCCESS veya geçersiz girdi ya da taşmada
 * MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_body2_advance(MtStepper2 *stepper, uint64_t delta_ns, MtBody2 *body,
                          const MtAabb2 *obstacles, size_t obstacle_count,
                          size_t *out_steps, bool *out_collided);

/**
 * @brief Yatay platformun üst yüzeyindeki normal ve sürtünme itkisini uygular.
 * Serbest adımdan sonra çağır. Platform o andaki kutudur. Gövdenin alt
 * kenarı kutu yüksekliği içinde, merkezi üst yüzeyde veya yukarıda olmalı.
 * Pozitif yatay örtüşme yoksa veya gövde yükseliyorsa işlem etkisizdir.
 * @param body Geçerli gövde. Hatada korunur.
 * @param platform Sonlu ve pozitif boyutlu platform.
 * @param speed_x Yatay yüzey hızı (birim/s).
 * @param friction Sonlu ve negatif olmayan sürtünme katsayısı.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_body2_resolve_platform(MtBody2 *body, MtAabb2 platform,
                                   float speed_x, float friction);

/**
 * @brief Eşit kütleli iki gövdenin merkez uzaklığını sabitler.
 * Adımdan sonra merkezleri simetrik düzeltir, bağ boyunca göreli hızı
 * kaldırır. Çakışık merkezlerde yön belirsizdir ve işlem reddedilir.
 * @param a Birinci gövde. Hatada korunur.
 * @param b Ayrı ikinci gövde. Hatada korunur.
 * @param length Pozitif sonlu hedef uzaklık (dünya birimi).
 * @return MT_SUCCESS veya geçersiz girdi, temsil edilemeyen sonuç
 * ya da çakışık merkezlerde MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_body2_constrain_distance(MtBody2 *a, MtBody2 *b, float length);

#endif
