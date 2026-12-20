#ifndef MATHOT_RNG_H
#define MATHOT_RNG_H

#include <mathot/log.h>
#include <stddef.h>
#include <stdint.h>

/** @file rng.h
 * @brief PCG32 tabanlı deterministik rastgele sayı üreteci, aralık örnekleme,
 * ağırlıklı seçim ve Fisher-Yates karıştırma yardımcıları.
 */

/** @brief Deterministik PCG32 rastgele sayı üreteci durumu. */
typedef struct {
  uint64_t state; /**< İç durum kaydedicisi. */
  uint64_t inc;   /**< Akış seçici (her zaman tek sayı). */
} MtRng;

/** @brief PCG32 başlangıç tohumu ve akış kimliği. */
typedef struct {
  uint64_t initstate; /**< Başlangıç tohum değeri. */
  uint64_t initseq;   /**< Bağımsız akış kimliği. */
} MtRngSeed;

/** @brief Kapalı tam sayı aralığı [min..max]. */
typedef struct {
  int32_t min; /**< Alt sınır (dahil). */
  int32_t max; /**< Üst sınır (dahil). */
} MtRangeI32;

/** @brief Kayan noktalı aralık [min..max]. */
typedef struct {
  float min; /**< Alt sınır. */
  float max; /**< Üst sınır. */
} MtRangeF32;

/** @brief Ağırlıklı seçim tablosu görünümü. */
typedef struct {
  const float *weights; /**< Negatif olmayan sonlu ağırlıklar dizisi. */
  size_t count;         /**< Öğe sayısı (> 0). */
} MtWeightedTable;

/** @brief Yerinde karıştırılacak 32-bit tam sayı dilimi. */
typedef struct {
  uint32_t *values; /**< Karıştırılacak dizi. */
  size_t count;     /**< Öğe sayısı. */
} MtShuffleSlice;

/**
 * @brief Üreteci verilen tohum ve akış kimliğiyle deterministik başlatır.
 * @param rng Başlatılacak üreteç. NULL ise etkisizdir.
 * @param seed Başlangıç tohumu ve akış kimliği.
 */
void mt_rng_seed(MtRng *rng, MtRngSeed seed);

/**
 * @brief Bir sonraki 32-bit işaretsiz rastgele sayıyı üretir.
 * @param rng Etkin üreteç. NULL ise 0 döner.
 * @return 32-bit deterministik rastgele değer.
 */
uint32_t mt_rng_u32(MtRng *rng);

/**
 * @brief [0.0F, 1.0F) aralığında düzgün dağılımlı float üretir.
 * @param rng Etkin üreteç. NULL ise 0.0F döner.
 * @return [0.0F, 1.0F) aralığında değer.
 */
float mt_rng_unit(MtRng *rng);

/**
 * @brief [min..max] kapalı aralığında yansız tam sayı üretir.
 * @param rng Etkin üreteç.
 * @param range Alt ve üst sınır (max < min ise min döner).
 * @return Seçilen tam sayı.
 */
int32_t mt_rng_range_i32(MtRng *rng, MtRangeI32 range);

/**
 * @brief [min..max] aralığında kayan noktalı değer üretir.
 * @param rng Etkin üreteç.
 * @param range Alt ve üst sınır (geçersiz veya ters aralıkta min döner).
 * @return Seçilen kayan noktalı değer.
 */
float mt_rng_range_f32(MtRng *rng, MtRangeF32 range);

/**
 * @brief Ağırlık tablosuna göre deterministik indis seçer.
 * @param rng Etkin üreteç.
 * @param table Pozitif toplamlı, negatif olmayan ağırlıklar tablosu.
 * @param out_index Seçilen indis [0..count-1].
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_rng_weighted_index(MtRng *rng, MtWeightedTable table,
                               size_t *out_index);

/**
 * @brief Verilen uint32_t dizisini yerinde Fisher-Yates ile karıştırır.
 * @param rng Etkin üreteç.
 * @param slice Karıştırılacak dizi ve uzunluğu.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_rng_shuffle_u32(MtRng *rng, MtShuffleSlice slice);

#endif
