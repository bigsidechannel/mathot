#ifndef MATHOT_STEERING_H
#define MATHOT_STEERING_H

#include <mathot/log.h>
#include <mathot/math2.h>
#include <stddef.h>

/** @file steering.h
 * @brief 2D özerk ajan yönlendirme davranışları (Seek, Flee, Arrive,
 * Separation ve hız sınırlı entegrasyon).
 */

/** @brief 2D yönlendirilebilir ajan durumu. */
typedef struct {
  MtVec2 position; /**< Güncel dünya konumu. */
  MtVec2 velocity; /**< Güncel hız vektörü. */
  float max_speed; /**< Pozitif azami hız (dünya birimi / saniye). */
  float max_force; /**< Pozitif azami yönlendirme ivmesi. */
} MtSteerAgent2;

/** @brief Yavaşlayarak varış (Arrive) hedef tanımı. */
typedef struct {
  MtVec2 target;     /**< Hedef konumu. */
  float slow_radius; /**< Yavaşlama yarıçapı (> 0). */
} MtSteerTarget2;

/** @brief Sürü ayrışma (Separation) komşu listesi. */
typedef struct {
  const MtVec2 *positions; /**< Komşu konumları dizisi. */
  size_t count;            /**< Komşu sayısı. */
  float radius;            /**< Kişisel alan yarıçapı (> 0). */
} MtSteerNeighbors2;

/**
 * @brief Ajanı hedefe doğru yönlendiren Seek kuvvetini hesaplar.
 * @param agent Geçerli ajan durumu.
 * @param target Hedef konumu.
 * @param out_force Azami kuvvetle sınırlanmış yönlendirme ivmesi.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_steer2_seek(MtSteerAgent2 agent, MtVec2 target, MtVec2 *out_force);

/**
 * @brief Ajanı tehditten uzaklaştıran Flee kuvvetini hesaplar.
 * @param agent Geçerli ajan durumu.
 * @param threat Kaçılacak tehdit konumu.
 * @param out_force Azami kuvvetle sınırlanmış yönlendirme ivmesi.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_steer2_flee(MtSteerAgent2 agent, MtVec2 threat, MtVec2 *out_force);

/**
 * @brief Hedefe yaklaşırken yumuşak yavaşlayarak duran Arrive kuvvetini
 * hesaplar.
 * @param agent Geçerli ajan durumu.
 * @param spec Hedef konumu ve yavaşlama yarıçapı.
 * @param out_force Azami kuvvetle sınırlanmış yönlendirme ivmesi.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_steer2_arrive(MtSteerAgent2 agent, MtSteerTarget2 spec,
                          MtVec2 *out_force);

/**
 * @brief Yakın komşulardan itici ayrışma (Separation) kuvvetini hesaplar.
 * @param agent Geçerli ajan durumu.
 * @param neighbors Komşu konumları ve ayrışma yarıçapı.
 * @param out_force Azami kuvvetle sınırlanmış yönlendirme ivmesi.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_steer2_separation(MtSteerAgent2 agent, MtSteerNeighbors2 neighbors,
                              MtVec2 *out_force);

/**
 * @brief Yönlendirme kuvvetini ajana dt saniye boyunca uygular.
 * Hız büyüklüğü agent->max_speed ile sınırlandırılır.
 * Sıfır sürede durum korunur. Konum taşarsa MT_ERROR_INVALID_ARGUMENT
 * döner ve ajan değişmez.
 * @param agent Güncellenecek ajan.
 * @param steering_force Uygulanacak yönlendirme ivmesi.
 * @param dt Negatif olmayan sonlu zaman adımı (saniye).
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_steer2_integrate(MtSteerAgent2 *agent, MtVec2 steering_force,
                             float dt);

#endif
