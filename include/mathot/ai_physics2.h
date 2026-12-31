#ifndef MATHOT_AI_PHYSICS2_H
#define MATHOT_AI_PHYSICS2_H

#include <mathot/log.h>
#include <mathot/math2.h>
#include <mathot/physics2.h>
#include <mathot/tilemap.h>
#include <mathot/world2d.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file ai_physics2.h
 * @brief 2D ışın izleme, OBB çarpışma (SAT), A* yol bulma ve AI yapıları.
 */

/** @brief Başlangıç noktası, yön ve azami uzunluklu 2D ışın. */
typedef struct {
  MtVec2 origin;    /**< Başlangıç noktası. */
  MtVec2 direction; /**< Sıfırdan farklı yön vektörü. */
  float max_dist;   /**< Pozitif azami mesafe. */
} MtRay2;

/** @brief 2D ışın çarpışma sonucu. */
typedef struct {
  bool hit;       /**< Çarpışma oldu mu? */
  float distance; /**< Başlangıçtan mesafe. */
  MtVec2 point;   /**< Çarpma noktası. */
  MtVec2 normal;  /**< Yüzey normali. */
} MtRayHit2;

/** @brief Katman filtreli 2D ışın sorgusu hedefi. */
typedef struct {
  MtAabb2 bounds;       /**< Hedefin AABB sınırları (min <= max). */
  MtLayerFilter filter; /**< Hedefin çarpışma katmanı ve etkileşim maskesi. */
  uint32_t id;          /**< Çağıranın atadığı hedef kimliği. */
} MtRayTarget2;

/** @brief Katman filtreli 2D ışın çarpışma sonucu. */
typedef struct {
  MtRayHit2 hit; /**< En yakın eşleşen çarpışma bilgisi. */
  size_t index;  /**< Eşleşen hedefin dizi dizini (çarpışma yoksa 0). */
  uint32_t id;   /**< Eşleşen hedefin kimliği (çarpışma yoksa 0). */
} MtRayLayerHit2;

/** @brief Döndürülmüş 2D kutu (OBB). */
typedef struct {
  MtVec2 center;       /**< Merkez konumu. */
  MtVec2 half_extents; /**< Pozitif yarı boyutlar. */
  float radians;       /**< Dönüş açısı (radyan). */
} MtObb2;

/** @brief A* yol bulma başlangıç ve hedef hücreleri. */
typedef struct {
  MtTileCoord start; /**< Başlangıç hücresi. */
  MtTileCoord goal;  /**< Hedef hücresi. */
} MtPathQuery;

/** @brief Davranış ağacı düğüm dönüş durumu. */
typedef enum {
  MT_BT_SUCCESS = 0, /**< Başarılı. */
  MT_BT_FAILURE = 1, /**< Başarısız. */
  MT_BT_RUNNING = 2, /**< Sürüyor. */
} MtBtStatus;

/** @brief Işının eksen hizalı kutuyla en yakın kesişimini hesaplar. */
MtResult mt_raycast_aabb2(MtRay2 ray, MtAabb2 box, MtRayHit2 *out);

/** @brief Işının 2D daire ile en yakın kesişimini hesaplar. */
MtResult mt_raycast_circle2(MtRay2 ray, MtCircle2 circle, MtRayHit2 *out);

/**
 * @brief Işını karşılıklı katman/maske eşleşen AABB hedefleriyle sınar ve en
 * yakın kesişimi döndürür.
 * Eşit uzaklıkta daha düşük dizi dizinli hedef seçilir.
 * @param ray Geçerli 2D ışın (sonlu, sıfırdan farklı yön, max_dist > 0).
 * @param ray_filter Işının katman ve kabul maskesi.
 * @param targets Sınanacak hedef dizisi. target_count == 0 ise NULL olabilir.
 * @param target_count Hedef sayısı.
 * @param out En yakın eşleşen sonucu alan bellek. Hatada değişmez.
 * @return MT_SUCCESS veya geçersiz girdi ya da NULL çıktıda
 * MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_raycast_aabb2_filtered(MtRay2 ray, MtLayerFilter ray_filter,
                                   const MtRayTarget2 *targets,
                                   size_t target_count, MtRayLayerHit2 *out);

/** @brief İki döndürülmüş 2D kutunun (OBB) SAT çarpışma testini yapar. */
MtResult mt_collide_obb2(MtObb2 a, MtObb2 b, bool *out_hit);

/**
 * @brief Karo haritasında boş (tile == 0) hücreler üzerinden 4-komşulu A*
 * en kısa yolunu bulur.
 */
MtResult mt_astar_tilemap(MtTilemap2 map, MtPathQuery query,
                          MtTileCoord *out_path, size_t max_steps,
                          size_t *out_len);

/** @brief Ağırlıklı A* yol bulma için tehlike/maliyet katmanı ayarları. */
typedef struct {
  const MtDataLayer2 *danger_layer; /**< İsteğe bağlı tehlike/maliyet katmanı
                                       (NULL olabilir). */
  uint32_t danger_weight; /**< Hücre değeri başına ek maliyet çarpanı. */
  uint16_t impassable_threshold; /**< Bu değer ve üstü geçilmez (0 = yalnız
                                    karo haritası). */
} MtPathCostOptions;

/**
 * @brief Opsiyonel tehlike/maliyet veri katmanıyla 4-komşulu ağırlıklı A*
 * en kısa yolunu bulur.
 * @param map Geçerli karo haritası (0 = açık, sıfır dışı = duvar).
 * @param query Başlangıç ve hedef hücre koordinatları.
 * @param options Opsiyonel tehlike katmanı, ağırlık ve geçilmezlik eşiği.
 * @param out_path Yolu alan çağıran dizisi (max_steps == 0 ise NULL olabilir).
 * @param max_steps out_path kapasitesi.
 * @param out_len Başarıda yol uzunluğunu alan bellek. Hatada değişmez.
 * @return MT_SUCCESS, MT_ERROR_OUT_OF_MEMORY veya geçersiz girdide
 * MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_astar_tilemap_weighted(MtTilemap2 map, MtPathQuery query,
                                   MtPathCostOptions options,
                                   MtTileCoord *out_path, size_t max_steps,
                                   size_t *out_len);

/** @brief Sıralı davranış ağacı (Sequence): tümü başarılıysa SUCCESS. */
MtBtStatus mt_bt_sequence(const MtBtStatus *children, size_t count);

/** @brief Seçici davranış ağacı (Selector): biri başarılıysa SUCCESS. */
MtBtStatus mt_bt_selector(const MtBtStatus *children, size_t count);

#endif
