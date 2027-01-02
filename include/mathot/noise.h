#ifndef MATHOT_NOISE_H
#define MATHOT_NOISE_H

#include <mathot/log.h>
#include <mathot/math2.h>
#include <stddef.h>
#include <stdint.h>

/** @file noise.h
 * @brief Deterministic 2D value noise, fBm (Fractal Brownian Motion), and
 * procedural RGBA8 texture generators (checkerboard and noise map).
 */

/** @brief RGBA color value with 8-bit channels. */
typedef struct {
  uint8_t r; /**< Red channel [0..255]. */
  uint8_t g; /**< Green channel [0..255]. */
  uint8_t b; /**< Blue channel [0..255]. */
  uint8_t a; /**< Alpha channel [0..255]. */
} MtRgba8;

/** @brief 2D value noise sampling input. */
typedef struct {
  uint32_t seed; /**< Deterministic seed value. */
  MtVec2 pos;    /**< Finite 2D sampling position. */
} MtNoise2Spec;

/** @brief 2D Fractal Brownian Motion (fBm) sampling input. */
typedef struct {
  uint32_t seed;    /**< Deterministic seed value. */
  MtVec2 pos;       /**< Finite 2D sampling position. */
  uint32_t octaves; /**< Octave count [1..12]. */
  float lacunarity; /**< Frequency multiplier per octave (> 0). */
  float gain;       /**< Amplitude multiplier per octave (0..1]. */
} MtFbm2Spec;

/** @brief RGBA8 texture target buffer provided by the caller. */
typedef struct {
  uint32_t width;    /**< Pixel width (> 0). */
  uint32_t height;   /**< Pixel height (> 0). */
  uint8_t *rgba_out; /**< Buffer of at least width * height * 4 bytes. */
  size_t rgba_size;  /**< Byte size of the target buffer. */
} MtProcTexDesc;

/** @brief Procedural checkerboard texture parameters. */
typedef struct {
  uint32_t cell_size; /**< Cell edge (pixels, > 0). */
  MtRgba8 color_a;    /**< Even cell color. */
  MtRgba8 color_b;    /**< Odd cell color. */
} MtCheckerSpec;

/** @brief Procedural fBm noise texture parameters. */
typedef struct {
  uint32_t seed;    /**< Deterministic seed value. */
  float scale;      /**< Spatial frequency scale (> 0). */
  uint32_t octaves; /**< fBm octave count [1..12]. */
  MtRgba8 low;      /**< Color corresponding to value 0.0. */
  MtRgba8 high;     /**< Color corresponding to value 1.0. */
} MtNoiseTexSpec;

/**
 * @brief Produces deterministic smooth 2D value noise.
 * @param spec Seed and 2D position.
 * @return Noise value in [0..1] (0.0F for a non-finite position).
 */
float mt_noise_value2(MtNoise2Spec spec);

/**
 * @brief Produces multi-octave 2D fBm noise.
 * @param spec Seed, position, octave, lacunarity, and gain settings.
 * @return Normalized fBm value in [0..1] (0.0F on invalid input).
 */
float mt_noise_fbm2(MtFbm2Spec spec);

/**
 * @brief Writes a procedural checkerboard texture into the caller's RGBA8
 * buffer.
 * @param desc Target dimensions and RGBA8 buffer.
 * @param spec Cell size and two colors.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 */
MtResult mt_proc_tex_checker(MtProcTexDesc desc, MtCheckerSpec spec);

/**
 * @brief Writes a procedural fBm noise texture into the caller's RGBA8
 * buffer.
 * @param desc Target dimensions and RGBA8 buffer.
 * @param spec Seed, scale, octaves, and color range.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 */
MtResult mt_proc_tex_noise(MtProcTexDesc desc, MtNoiseTexSpec spec);

#endif
