#ifndef MATHOT_NOISE_H
#define MATHOT_NOISE_H

#include <mathot/log.h>
#include <mathot/math2.h>
#include <stddef.h>
#include <stdint.h>

/** @file noise.h
 * @brief Deterministik 2D değer gürültüsü, fBm (Fractal Brownian Motion) ve
 * prosedürel RGBA8 doku üreticileri (dama tahtası ve gürültü haritası).
 */

/** @brief 8-bit kanallı RGBA renk değeri. */
typedef struct {
  uint8_t r; /**< Kırmızı kanal [0..255]. */
  uint8_t g; /**< Yeşil kanal [0..255]. */
  uint8_t b; /**< Mavi kanal [0..255]. */
  uint8_t a; /**< Saydamlık kanalı [0..255]. */
} MtRgba8;

/** @brief 2D değer gürültüsü örnekleme girdisi. */
typedef struct {
  uint32_t seed; /**< Deterministik tohum değeri. */
  MtVec2 pos;    /**< Sonlu 2D örnekleme konumu. */
} MtNoise2Spec;

/** @brief 2D Fractal Brownian Motion (fBm) örnekleme girdisi. */
typedef struct {
  uint32_t seed;    /**< Deterministik tohum değeri. */
  MtVec2 pos;       /**< Sonlu 2D örnekleme konumu. */
  uint32_t octaves; /**< Katman sayısı [1..12]. */
  float lacunarity; /**< Oktav başına frekans çarpanı (> 0). */
  float gain;       /**< Oktav başına genlik çarpanı (0..1]. */
} MtFbm2Spec;

/** @brief Çağıranın sağladığı RGBA8 doku hedef tamponu. */
typedef struct {
  uint32_t width;    /**< Piksel genişliği (> 0). */
  uint32_t height;   /**< Piksel yüksekliği (> 0). */
  uint8_t *rgba_out; /**< En az width * height * 4 bayt tampon. */
  size_t rgba_size;  /**< Hedef tamponun bayt boyutu. */
} MtProcTexDesc;

/** @brief Prosedürel dama tahtası doku parametreleri. */
typedef struct {
  uint32_t cell_size; /**< Hücre kenarı (piksel, > 0). */
  MtRgba8 color_a;    /**< Çift hücre rengi. */
  MtRgba8 color_b;    /**< Tek hücre rengi. */
} MtCheckerSpec;

/** @brief Prosedürel fBm gürültü dokusu parametreleri. */
typedef struct {
  uint32_t seed;    /**< Deterministik tohum değeri. */
  float scale;      /**< Uzaysal frekans ölçeği (> 0). */
  uint32_t octaves; /**< fBm katman sayısı [1..12]. */
  MtRgba8 low;      /**< 0.0 değerine karşılık gelen renk. */
  MtRgba8 high;     /**< 1.0 değerine karşılık gelen renk. */
} MtNoiseTexSpec;

/**
 * @brief Deterministik yumuşak 2D değer gürültüsü üretir.
 * @param spec Tohum ve 2D konum.
 * @return [0..1] aralığında gürültü değeri (sonlu olmayan konumda 0.0F).
 */
float mt_noise_value2(MtNoise2Spec spec);

/**
 * @brief Çok katmanlı 2D fBm gürültüsü üretir.
 * @param spec Tohum, konum, oktav, lacunarity ve gain ayarları.
 * @return [0..1] aralığında normalize fBm değeri (geçersiz girdide 0.0F).
 */
float mt_noise_fbm2(MtFbm2Spec spec);

/**
 * @brief Çağıranın RGBA8 tamponuna prosedürel dama tahtası dokusu yazar.
 * @param desc Hedef boyut ve RGBA8 tamponu.
 * @param spec Hücre boyutu ve iki renk.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_proc_tex_checker(MtProcTexDesc desc, MtCheckerSpec spec);

/**
 * @brief Çağıranın RGBA8 tamponuna prosedürel fBm gürültü dokusu yazar.
 * @param desc Hedef boyut ve RGBA8 tamponu.
 * @param spec Tohum, ölçek, oktav ve renk aralığı.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_proc_tex_noise(MtProcTexDesc desc, MtNoiseTexSpec spec);

#endif
