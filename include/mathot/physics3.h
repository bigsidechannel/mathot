#ifndef MATHOT_PHYSICS3_H
#define MATHOT_PHYSICS3_H

#include <mathot/log.h>
#include <mathot/math3.h>
#include <stdbool.h>

/** @file physics3.h
 * @brief 3B eksen hizalı kutu (AABB3), küre çarpışmaları ve 3B ışın izleme.
 */

/** @brief 3B eksen hizalı sınırlayıcı kutu (min <= max). */
typedef struct {
  MtVec3 min; /**< Minimum köşe. */
  MtVec3 max; /**< Maksimum köşe. */
} MtAabb3;

/** @brief 3B küre. */
typedef struct {
  MtVec3 center; /**< Merkez konumu. */
  float radius;  /**< Negatif olmayan yarıçap. */
} MtSphere3;

/** @brief 3B ışın (başlangıç, yön ve en fazla uzaklık). */
typedef struct {
  MtVec3 origin;    /**< Başlangıç noktası. */
  MtVec3 direction; /**< Sıfırdan farklı yön vektörü. */
  float max_dist;   /**< Pozitif en fazla uzaklık. */
} MtRay3;

/** @brief 3B ışın çarpma sonucu. */
typedef struct {
  bool hit;       /**< Çarpma var mı? */
  float distance; /**< Başlangıçtan uzaklık. */
  MtVec3 point;   /**< Çarpma noktası. */
  MtVec3 normal;  /**< Yüzey normali. */
} MtRayHit3;

/**
 * @brief İki 3B AABB kutusunun kesişip kesişmediğini denetler.
 * @param a Birinci kutu.
 * @param b İkinci kutu.
 * @param out_hit Kesişim varsa true.
 * @return MT_SUCCESS veya geçersiz kutuda MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_collide_aabb3(MtAabb3 a, MtAabb3 b, bool *out_hit);

/**
 * @brief İki 3B kürenin kesişip kesişmediğini denetler.
 * @param a Birinci küre.
 * @param b İkinci küre.
 * @param out_hit Kesişim varsa true.
 * @return MT_SUCCESS veya geçersiz kürede MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_collide_sphere3(MtSphere3 a, MtSphere3 b, bool *out_hit);

/**
 * @brief 3B ışının AABB kutusuyla kesişimini hesaplar.
 * @param ray Geçerli 3B ışın.
 * @param box Geçerli 3B AABB.
 * @param out Çarpma sonucu.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_raycast_aabb3(MtRay3 ray, MtAabb3 box, MtRayHit3 *out);

/**
 * @brief 3B ışının küreyle kesişimini hesaplar.
 * @param ray Geçerli 3B ışın.
 * @param sphere Geçerli 3B küre.
 * @param out Çarpma sonucu.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_raycast_sphere3(MtRay3 ray, MtSphere3 sphere, MtRayHit3 *out);

#endif
