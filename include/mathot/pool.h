#ifndef MATHOT_POOL_H
#define MATHOT_POOL_H

#include <mathot/log.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file pool.h
 * @brief Kuşaklı (generational) tutamaç havuzu (MtHandlePool) ve sabit
 * tamponlu hizalı doğrusal arena tahsisçisi (MtArena).
 */

/** @brief Tutamaç havuzundaki en fazla yuva sayısı. */
#define MT_HANDLE_POOL_MAX 512U

/** @brief Kuşak korumalı 32-bit nesne tutamacı. */
typedef struct {
  uint16_t index;      /**< Yuva indisi. */
  uint16_t generation; /**< Yuva kuşak numarası (0 geçersiz). */
} MtHandle;

/** @brief Sarkan tutamaçları algılayan sabit kapasiteli tutamaç havuzu. */
typedef struct {
  uint16_t capacity;    /**< Etkin yuva kapasitesi [1..MT_HANDLE_POOL_MAX]. */
  uint16_t alive_count; /**< Şu an tahsisli yuva sayısı. */
  uint16_t free_top;    /**< Serbest yığın üst indisi. */
  /** Her yuvanın güncel kuşak numarası. */
  uint16_t generations[MT_HANDLE_POOL_MAX];
  /** Serbest yuva indisleri yığını. */
  uint16_t free_stack[MT_HANDLE_POOL_MAX];
  /** Yuva doluluk bayrakları. */
  bool occupied[MT_HANDLE_POOL_MAX];
} MtHandlePool;

/** @brief Doğrusal arena başlatma parametreleri. */
typedef struct {
  uint8_t *buffer; /**< Çağıranın sağladığı ham bellek bloğu. */
  size_t capacity; /**< Bloğun bayt kapasitesi (> 0). */
} MtArenaSpec;

/** @brief Dinamik tahsissiz doğrusal bellek arenası. */
typedef struct {
  uint8_t *buffer; /**< Ham bellek başlangıcı. */
  size_t capacity; /**< Toplam bayt kapasitesi. */
  size_t offset;   /**< Kullanılan bayt miktarı. */
} MtArena;

/** @brief Arena tahsis isteği (boyut ve hizalama). */
typedef struct {
  size_t size;  /**< İstenen bayt boyutu (> 0). */
  size_t align; /**< 2'nin kuvveti hizalama (0 ise 1 kabul edilir). */
} MtArenaAllocSpec;

/**
 * @brief Kuşaklı tutamaç havuzunu verilen kapasiteyle başlatır.
 * @param capacity Yuva sayısı [1..MT_HANDLE_POOL_MAX].
 * @param out Başlatılacak havuz.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_handle_pool_init(uint16_t capacity, MtHandlePool *out);

/**
 * @brief Havuzdan yeni bir kuşaklı tutamaç tahsis eder.
 * @param pool Etkin havuz.
 * @param out_handle Üretilen geçerli tutamaç.
 * @return MT_SUCCESS, geçersiz girdide MT_ERROR_INVALID_ARGUMENT veya havuz
 * doluysa MT_ERROR_OUT_OF_MEMORY.
 */
MtResult mt_handle_pool_alloc(MtHandlePool *pool, MtHandle *out_handle);

/**
 * @brief Tutamacın havuzda hâlâ canlı ve aynı kuşakta olup olmadığını sınar.
 * @param pool Etkin havuz.
 * @param handle Denetlenecek tutamaç.
 * @return Geçerliyse true, aksi halde false.
 */
bool mt_handle_pool_valid(const MtHandlePool *pool, MtHandle handle);

/**
 * @brief Geçerli bir tutamacı serbest bırakır ve yuvanın kuşağını artırır.
 * @param pool Etkin havuz.
 * @param handle Serbest bırakılacak tutamaç.
 * @return MT_SUCCESS veya geçersiz/eski tutamaçta MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_handle_pool_free(MtHandlePool *pool, MtHandle handle);

/**
 * @brief Çağıran tamponu üzerinde doğrusal arena başlatır.
 * @param spec Tampon işaretçisi ve kapasitesi.
 * @param out Başlatılacak arena.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_arena_init(MtArenaSpec spec, MtArena *out);

/**
 * @brief Arenadan hizalı bir bellek dilimi ayırır.
 * @param arena Etkin arena.
 * @param spec Bayt boyutu ve 2'nin kuvveti hizalama.
 * @return Hizalı işaretçi veya yetersiz alan/geçersiz girdide NULL.
 */
void *mt_arena_alloc(MtArena *arena, MtArenaAllocSpec spec);

/**
 * @brief Arena konumunu başa sararak tüm tahsisleri tek adımda serbest bırakır.
 * @param arena Sıfırlanacak arena. NULL ise etkisizdir.
 */
void mt_arena_reset(MtArena *arena);

#endif
