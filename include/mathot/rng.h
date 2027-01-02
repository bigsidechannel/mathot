#ifndef MATHOT_RNG_H
#define MATHOT_RNG_H

#include <mathot/log.h>
#include <stddef.h>
#include <stdint.h>

/** @file rng.h
 * @brief PCG32-based deterministic random number generator, range sampling,
 * weighted selection, and Fisher-Yates shuffle helpers.
 */

/** @brief Deterministic PCG32 random number generator state. */
typedef struct {
  uint64_t state; /**< Internal state register. */
  uint64_t inc;   /**< Stream selector (always odd). */
} MtRng;

/** @brief PCG32 initial seed and stream identifier. */
typedef struct {
  uint64_t initstate; /**< Initial seed value. */
  uint64_t initseq;   /**< Independent stream identifier. */
} MtRngSeed;

/** @brief Closed integer range [min..max]. */
typedef struct {
  int32_t min; /**< Lower bound (inclusive). */
  int32_t max; /**< Upper bound (inclusive). */
} MtRangeI32;

/** @brief Floating-point range [min..max]. */
typedef struct {
  float min; /**< Lower bound. */
  float max; /**< Upper bound. */
} MtRangeF32;

/** @brief Weighted selection table view. */
typedef struct {
  const float *weights; /**< Array of non-negative finite weights. */
  size_t count;         /**< Item count (> 0). */
} MtWeightedTable;

/** @brief 32-bit integer slice to shuffle in place. */
typedef struct {
  uint32_t *values; /**< Array to shuffle. */
  size_t count;     /**< Item count. */
} MtShuffleSlice;

/**
 * @brief Deterministically initializes the generator with the given seed and
 * stream identifier.
 * @param rng Generator to initialize. NULL is a no-op.
 * @param seed Initial seed and stream identifier.
 */
void mt_rng_seed(MtRng *rng, MtRngSeed seed);

/**
 * @brief Produces the next 32-bit unsigned random number.
 * @param rng Active generator. Returns 0 if NULL.
 * @return 32-bit deterministic random value.
 */
uint32_t mt_rng_u32(MtRng *rng);

/**
 * @brief Produces a uniformly distributed float in [0.0F, 1.0F).
 * @param rng Active generator. Returns 0.0F if NULL.
 * @return Value in [0.0F, 1.0F).
 */
float mt_rng_unit(MtRng *rng);

/**
 * @brief Produces an unbiased integer in the closed range [min..max].
 * @param rng Active generator.
 * @param range Lower and upper bounds (returns min if max < min).
 * @return Selected integer.
 */
int32_t mt_rng_range_i32(MtRng *rng, MtRangeI32 range);

/**
 * @brief Produces a floating-point value in the range [min..max].
 * @param rng Active generator.
 * @param range Lower and upper bounds (returns min on invalid or reversed
 * range).
 * @return Selected floating-point value.
 */
float mt_rng_range_f32(MtRng *rng, MtRangeF32 range);

/**
 * @brief Deterministically selects an index according to the weight table.
 * @param rng Active generator.
 * @param table Table of non-negative weights with a positive sum.
 * @param out_index Selected index [0..count-1].
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 */
MtResult mt_rng_weighted_index(MtRng *rng, MtWeightedTable table,
                               size_t *out_index);

/**
 * @brief Shuffles the given uint32_t array in place with Fisher-Yates.
 * @param rng Active generator.
 * @param slice Array to shuffle and its length.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 */
MtResult mt_rng_shuffle_u32(MtRng *rng, MtShuffleSlice slice);

#endif
