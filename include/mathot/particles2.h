#ifndef MATHOT_PARTICLES2_H
#define MATHOT_PARTICLES2_H

#include <mathot/log.h>
#include <mathot/math2.h>
#include <stddef.h>
#include <stdint.h>

/** @file particles2.h
 * @brief Sabit kapasiteli, deterministik 2D parçacık havuzu ve yaşam döngüsü.
 */

/** @brief Tek iş parçacığında kullanılan sabit kapasiteli parçacık havuzu. */
typedef struct MtParticlePool2 MtParticlePool2;

/** @brief Havuz oluşturma ayarları. */
typedef struct {
  size_t capacity; /**< Pozitif azami canlı parçacık sayısı. */
  uint64_t seed;   /**< Deterministik üreteç tohumu. */
} MtParticleConfig;

/** @brief Etkin bir 2D parçacığın anlık durumu. */
typedef struct {
  MtVec2 position;      /**< Dünya konumu. */
  MtVec2 velocity;      /**< Hız (dünya birimi / saniye). */
  MtVec2 acceleration;  /**< İvme (dünya birimi / saniye²). */
  uint64_t age_ns;      /**< Geçen ömür (nanosaniye). */
  uint64_t lifetime_ns; /**< Toplam ömür (nanosaniye). */
  float size;           /**< Pozitif parçacık boyutu. */
} MtParticle2;

/** @brief Parçacık üretim aralığı ve hareket başlangıç koşulları. */
typedef struct {
  MtVec2 origin;             /**< Üretim başlangıç konumu. */
  MtVec2 velocity_min;       /**< En küçük başlangıç hızı. */
  MtVec2 velocity_max;       /**< En büyük başlangıç hızı. */
  MtVec2 acceleration;       /**< Tüm parçacıklara uygulanan ivme. */
  uint64_t lifetime_min_ns;  /**< En kısa ömür (ns, > 0). */
  uint64_t lifetime_max_ns;  /**< En uzun ömür (ns, >= min). */
  float size;                /**< Pozitif parçacık boyutu. */
  uint64_t emit_interval_ns; /**< Sürekli üretim aralığı (ns, 0 kapalı). */
} MtEmitter2;

/** @brief Havuzun anlık parçacık ve bellek sayaçları. */
typedef struct {
  size_t capacity;      /**< Sabit parçacık kapasitesi. */
  size_t alive;         /**< Etkin parçacık sayısı. */
  uint64_t spawned;     /**< Toplam üretilen parçacık. */
  uint64_t dropped;     /**< Kapasite nedeniyle bırakılan üretim. */
  uint64_t expired;     /**< Ömrü biten parçacık toplamı. */
  size_t current_bytes; /**< Havuzun ayrılmış belleği (bayt). */
  size_t peak_bytes;    /**< Havuzun en yüksek belleği (bayt). */
} MtParticleStats;

/**
 * @brief Sabit kapasiteli bir 2D parçacık havuzu oluşturur.
 * Çalışma sırasında kapasite dolsa bile ek bellek ayırmaz.
 * @param config Pozitif kapasite ve deterministik tohum.
 * @param out Başarıda havuz sahipliğini alan adres. mt_particles2_destroy ile
 * bırakılır. Hatada değişmez.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT veya MT_ERROR_OUT_OF_MEMORY.
 */
MtResult mt_particles2_create(MtParticleConfig config, MtParticlePool2 **out);

/** @brief Havuzu ve tüm parçacık belleğini serbest bırakır. NULL etkisiz. */
void mt_particles2_destroy(MtParticlePool2 *pool);

/** @brief Tüm etkin parçacıkları temizler, sabit belleği korur. NULL etkisiz.
 */
void mt_particles2_clear(MtParticlePool2 *pool);

/**
 * @brief Verilen yayıcı ile anlık parçacık patlaması üretir.
 * Kapasite dolduğunda kalan istekler dropped sayacına eklenir.
 * @param pool Yaşayan parçacık havuzu.
 * @param emitter Geçerli yayıcı başlangıç koşulları.
 * @param count İstenen parçacık sayısı. Sıfır etkisizdir.
 * @param out_spawned İsteğe bağlı üretilen parçacık sayısı. NULL olabilir.
 * @return MT_SUCCESS veya geçersiz havuz ya da yayıcıda
 * MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_particles2_burst(MtParticlePool2 *pool, MtEmitter2 emitter,
                             size_t count, size_t *out_spawned);

/**
 * @brief Etkin parçacıkları ilerletir, ömrü bitenleri kaldırır ve isteğe
 * bağlı sürekli yayıcıdan yeni parçacık üretir.
 * @param pool Yaşayan parçacık havuzu.
 * @param emitter Sürekli yayıcı veya yalnız güncelleme için NULL.
 * @param delta_ns Geçen süre (nanosaniye). Sıfır etkisizdir.
 * @return MT_SUCCESS veya geçersiz havuz ya da yayıcıda
 * MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_particles2_step(MtParticlePool2 *pool, const MtEmitter2 *emitter,
                            uint64_t delta_ns);

/** @brief Havuz istatistiklerinin kopyasını döndürür. NULL için sıfırdır. */
MtParticleStats mt_particles2_stats(const MtParticlePool2 *pool);

/**
 * @brief Etkin parçacıkların salt okunur dizisine işaretçi döndürür.
 * İşaretçi bir sonraki güncelleme veya havuz yok edilene kadar geçerlidir.
 * @param pool Yaşayan parçacık havuzu veya NULL.
 * @param out_count İsteğe bağlı etkin parçacık sayısı. NULL olabilir.
 * @return Etkin parçacık dizisi veya boş/NULL durumda NULL.
 */
const MtParticle2 *mt_particles2_items(const MtParticlePool2 *pool,
                                       size_t *out_count);

/** @brief Tüm açık parçacık havuzlarının toplam bellek kullanımını (bayt)
 * döndürür. Tüm havuzlar bırakıldığında sıfırdır.
 */
size_t mt_particles2_live_bytes(void);

#endif
