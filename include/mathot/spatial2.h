#ifndef MATHOT_SPATIAL2_H
#define MATHOT_SPATIAL2_H

#include <mathot/physics2.h>
#include <stddef.h>
#include <stdint.h>

/** @file spatial2.h
 * @brief Sabit kapasiteli, dinamik bellek ayırmayan 2D uzamsal hash ızgarası
 * (broad-phase komşuluk ve alan sorguları).
 */

/** @brief Uzamsal hash tablosundaki kova sayısı. */
#define MT_SPATIAL2_MAX_BUCKETS 256U

/** @brief Izgarada tutulabilecek en fazla öğe sayısı. */
#define MT_SPATIAL2_MAX_ITEMS 512U

/** @brief Hücre-öğe bağlantıları için sabit düğüm havuzu boyutu. */
#define MT_SPATIAL2_MAX_LINKS 2048U

/** @brief Uzamsal ızgaraya eklenen tanımlı AABB öğesi. */
typedef struct {
  uint32_t id;    /**< Çağıran tarafından verilen öğe kimliği. */
  MtAabb2 bounds; /**< Öğenin dünya eksenli sınır kutusu. */
} MtSpatialItem2;

/** @brief Hash kovası içindeki tekil hücre-öğe düğümü. */
typedef struct {
  uint32_t item_index; /**< items dizisindeki konum. */
  int32_t next_link;   /**< Sonraki düğüm indisi veya -1. */
} MtSpatialLink2;

/** @brief Bellek tahsissiz 2D uzamsal hash ızgarası. */
typedef struct {
  float cell_size;     /**< Pozitif hücre boyutu (dünya birimi). */
  uint32_t item_count; /**< Eklenmiş öğe sayısı. */
  uint32_t link_count; /**< Kullanılan hücre bağlantı sayısı. */
  /** Eklenmiş öğe deposu. */
  MtSpatialItem2 items[MT_SPATIAL2_MAX_ITEMS];
  /** Her hash kovasının baş düğüm indisi (-1 boş). */
  int32_t bucket_head[MT_SPATIAL2_MAX_BUCKETS];
  /** Hücre bağlantı düğümü havuzu. */
  MtSpatialLink2 links[MT_SPATIAL2_MAX_LINKS];
} MtSpatialGrid2;

/** @brief 2D alan sorgusu girdi ve çıktı tamponu. */
typedef struct {
  MtAabb2 region;    /**< Sorgulanacak dünya alanı (min <= max). */
  uint32_t *out_ids; /**< Eşleşen öğe kimliklerinin yazılacağı dizi. */
  size_t max_ids;    /**< out_ids dizisinin kapasitesi. */
} MtSpatialQuery2;

/**
 * @brief 2D uzamsal hash ızgarasını verilen hücre boyutuyla başlatır.
 * @param cell_size Pozitif sonlu hücre boyutu (dünya birimi).
 * @param out Başlatılacak ızgara.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_spatial2_init(float cell_size, MtSpatialGrid2 *out);

/**
 * @brief Izgaradaki tüm öğe ve hücre bağlantılarını sıfırlar.
 * @param grid Sıfırlanacak ızgara. NULL ise etkisizdir.
 */
void mt_spatial2_clear(MtSpatialGrid2 *grid);

/**
 * @brief Izgaraya yeni bir AABB öğesi ekler.
 * @param grid Etkin uzamsal ızgara.
 * @param item Eklenecek öğe kimliği ve sınır kutusu.
 * @return MT_SUCCESS, geçersiz girdide MT_ERROR_INVALID_ARGUMENT veya
 * kapasite dolduğunda MT_ERROR_OUT_OF_MEMORY.
 */
MtResult mt_spatial2_insert(MtSpatialGrid2 *grid, MtSpatialItem2 item);

/**
 * @brief Verilen AABB alanıyla kesişen benzersiz öğe kimliklerini toplar.
 * @param grid Etkin uzamsal ızgara.
 * @param query Sorgu alanı ve çağıran çıktı dizisi.
 * @param out_count Bulunan benzersiz öğe sayısı (max_ids ile sınırlı).
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_spatial2_query(const MtSpatialGrid2 *grid, MtSpatialQuery2 query,
                           size_t *out_count);

#endif
