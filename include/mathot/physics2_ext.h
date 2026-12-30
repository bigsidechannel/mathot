#ifndef MATHOT_PHYSICS2_EXT_H
#define MATHOT_PHYSICS2_EXT_H

#include <mathot/physics2.h>
#include <stdbool.h>
#include <stdint.h>

/** @file physics2_ext.h
 * @brief 2D fizik katman/maske filtreleme, Enter/Stay/Exit tetikleyici
 * bölgeleri ve daire-doğru parçası çarpışma sorguları.
 */

/** @brief 32-bit çarpışma katmanı ve etkileşim maskesi. */
typedef struct {
  uint32_t layer; /**< Nesnenin bulunduğu katman bitleri. */
  uint32_t mask;  /**< Nesnenin çarpışabileceği hedef katman bitleri. */
} MtLayerFilter;

/** @brief Karşılıklı katman/maske eşleşmesi için iki filtre çifti. */
typedef struct {
  MtLayerFilter a; /**< Birinci nesnenin katman ve maskesi. */
  MtLayerFilter b; /**< İkinci nesnenin katman ve maskesi. */
} MtLayerPair;

/** @brief Tetikleyici bölge durum geçişi. */
typedef enum {
  MT_TRIGGER_NONE = 0,  /**< Bölge dışında kalmaya devam ediyor. */
  MT_TRIGGER_ENTER = 1, /**< Bu adımda bölgeye yeni girdi. */
  MT_TRIGGER_STAY = 2,  /**< Bölge içinde kalmaya devam ediyor. */
  MT_TRIGGER_EXIT = 3   /**< Bu adımda bölgeden çıktı. */
} MtTriggerState;

/** @brief Katman filtreli 2D AABB tetikleyici bölgesi. */
typedef struct {
  MtAabb2 bounds;       /**< Tetikleyici alanı (min <= max). */
  MtLayerFilter filter; /**< Bölgenin katman ve kabul maskesi. */
  bool inside;          /**< Bir önceki adımda içeride miydi? */
} MtTriggerZone2;

/** @brief Tetikleyici bölgeye karşı sınanan aktör bilgisi. */
typedef struct {
  MtAabb2 actor_bounds;       /**< Aktörün AABB sınırları. */
  MtLayerFilter actor_filter; /**< Aktörün katman ve maskesi. */
} MtTriggerProbe2;

/** @brief İki uç nokta ile tanımlı 2D doğru parçası. */
typedef struct {
  MtVec2 start; /**< Başlangıç noktası (dünya birimi). */
  MtVec2 end;   /**< Bitiş noktası (dünya birimi). */
} MtSegment2;

/**
 * @brief İki nesnenin katman/maske filtrelerinin karşılıklı eşleşip
 * eşleşmediğini döndürür.
 * @param pair Karşılaştırılacak iki filtre.
 * @return Her iki taraf da birbirini kabul ediyorsa true.
 */
bool mt_layers_match(MtLayerPair pair);

/**
 * @brief 2D AABB tetikleyici bölgesini başlatır.
 * @param bounds Geçerli AABB sınırı (sonlu, min <= max).
 * @param filter Katman ve maske filtresi.
 * @param out Başlatılacak bölge. Hatada değişmez.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_trigger2_init(MtAabb2 bounds, MtLayerFilter filter,
                          MtTriggerZone2 *out);

/**
 * @brief Tetikleyici bölgeyi verilen aktörle günceller ve durum geçişini
 * döndürür.
 * @param zone Etkin tetikleyici bölgesi.
 * @param probe Aktörün sınırları ve katman filtresi.
 * @param out_state Enter/Stay/Exit/None durum çıktısı.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_trigger2_update(MtTriggerZone2 *zone, MtTriggerProbe2 probe,
                            MtTriggerState *out_state);

/**
 * @brief 2D daire ile doğru parçası arasındaki çarpışmayı hesaplar.
 * Normal vektörü daireyi doğru parçasından ayıran yöndedir.
 * @param circle Geçerli 2D daire (sonlu, radius >= 0).
 * @param segment Geçerli 2D doğru parçası (sonlu uçlar).
 * @param out Çarpışma sonucu. Hatada değişmez.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_collide_circle_segment2(MtCircle2 circle, MtSegment2 segment,
                                    MtHit2 *out);

/** @brief 2D ray with origin, direction (need not be unit), and max distance. */
typedef struct {
  MtVec2 origin;
  MtVec2 direction;
  float max_distance;
} MtRay2;

/** @brief 2D raycast hit result. */
typedef struct {
  bool hit;
  float distance;
  MtVec2 point;
  MtVec2 normal;
} MtRayHit2;

/** @brief Swept AABB continuous collision detection (CCD) hit result. */
typedef struct {
  bool hit;
  float toi;     /**< Time of impact in [0, 1]. */
  MtVec2 normal; /**< Impact normal pushing moving box away from target. */
} MtSweepHit2;

enum { MT_POLY2_MAX_VERTS = 16 };

/** @brief Convex 2D polygon (3..MT_POLY2_MAX_VERTS vertices, CCW or CW). */
typedef struct {
  MtVec2 verts[MT_POLY2_MAX_VERTS];
  size_t count;
} MtPoly2;

/** @brief Raycast against an axis-aligned 2D box. */
MtResult mt_raycast_aabb2(MtRay2 ray, MtAabb2 box, MtRayHit2 *out);

/** @brief Raycast against a 2D circle. */
MtResult mt_raycast_circle2(MtRay2 ray, MtCircle2 circle, MtRayHit2 *out);

/** @brief Swept AABB vs static AABB continuous collision test (prevents tunneling). */
MtResult mt_sweep_aabb2(MtAabb2 moving, MtVec2 delta, MtAabb2 target,
                        MtSweepHit2 *out);

/** @brief Step a 2D body with swept AABB CCD against static obstacles. */
MtResult mt_body2_step_ccd(MtBody2 *body, uint64_t step_ns,
                           const MtAabb2 *obstacles, size_t obstacle_count,
                           bool *out_collided);

/** @brief Convex polygon vs convex polygon SAT collision test. */
MtResult mt_collide_poly2(const MtPoly2 *a, const MtPoly2 *b, MtHit2 *out);

/** @brief Damped Hookean spring joint between two equal-mass 2D bodies. */
MtResult mt_body2_constrain_spring(MtBody2 *a, MtBody2 *b, float rest_length,
                                   float stiffness, float damping,
                                   float dt_sec);

/** @brief One-way platform resolution (only lands when descending from above). */
MtResult mt_body2_resolve_oneway(MtBody2 *body, MtAabb2 platform,
                                 float prev_bottom_y);

#endif
