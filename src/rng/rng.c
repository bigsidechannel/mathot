#include <math.h>
#include <mathot/rng.h>

static uint32_t pcg32_step(MtRng *rng) {
  const uint64_t oldstate = rng->state;
  rng->state =
      (oldstate * UINT64_C(6364136223846793005)) + (rng->inc | UINT64_C(1));
  const uint32_t xorshifted = (uint32_t)(((oldstate >> 18U) ^ oldstate) >> 27U);
  const uint32_t rot = (uint32_t)(oldstate >> 59U);
  return (xorshifted >> rot) | (xorshifted << ((-rot) & 31U));
}

static uint32_t rng_bounded(MtRng *rng, uint32_t bound) {
  const uint32_t threshold = (-bound) % bound;
  for (;;) {
    const uint32_t r = pcg32_step(rng);
    if (r >= threshold) {
      return r % bound;
    }
  }
}

void mt_rng_seed(MtRng *rng, MtRngSeed seed) {
  if (!rng) {
    return;
  }
  rng->state = 0U;
  rng->inc = (seed.initseq << 1U) | UINT64_C(1);
  (void)pcg32_step(rng);
  rng->state += seed.initstate;
  (void)pcg32_step(rng);
}

uint32_t mt_rng_u32(MtRng *rng) {
  if (!rng) {
    return 0U;
  }
  return pcg32_step(rng);
}

float mt_rng_unit(MtRng *rng) {
  if (!rng) {
    return 0.0F;
  }
  /* 24-bit hassasiyet: [0.0F, 1.0F) */
  const uint32_t bits = pcg32_step(rng) >> 8U;
  return (float)bits * (1.0F / 16777216.0F);
}

int32_t mt_rng_range_i32(MtRng *rng, MtRangeI32 range) {
  if (!rng || range.max <= range.min) {
    return range.min;
  }
  const uint64_t span =
      ((uint64_t)(int64_t)range.max - (uint64_t)(int64_t)range.min) +
      UINT64_C(1);
  if (span > UINT64_C(0xFFFFFFFF)) {
    return (int32_t)pcg32_step(rng);
  }
  const uint32_t offset = rng_bounded(rng, (uint32_t)span);
  return (int32_t)((int64_t)range.min + (int64_t)offset);
}

float mt_rng_range_f32(MtRng *rng, MtRangeF32 range) {
  if (!rng || !isfinite(range.min) || !isfinite(range.max) ||
      range.max <= range.min) {
    return range.min;
  }
  return range.min + ((range.max - range.min) * mt_rng_unit(rng));
}

MtResult mt_rng_weighted_index(MtRng *rng, MtWeightedTable table,
                               size_t *out_index) {
  if (!rng || !out_index || !table.weights || table.count == 0U) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  double total = 0.0;
  for (size_t i = 0U; i < table.count; ++i) {
    const float w = table.weights[i];
    if (!isfinite(w) || w < 0.0F) {
      return MT_ERROR_INVALID_ARGUMENT;
    }
    total += (double)w;
  }
  if (total <= 0.0) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const double target = (double)mt_rng_unit(rng) * total;
  double acc = 0.0;
  size_t last_nonzero = 0U;
  for (size_t i = 0U; i < table.count; ++i) {
    if (table.weights[i] > 0.0F) {
      last_nonzero = i;
      acc += (double)table.weights[i];
      if (target < acc) {
        *out_index = i;
        return MT_SUCCESS;
      }
    }
  }
  *out_index = last_nonzero;
  return MT_SUCCESS;
}

MtResult mt_rng_shuffle_u32(MtRng *rng, MtShuffleSlice slice) {
  if (!rng || (slice.count > 0U && !slice.values)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (slice.count < 2U) {
    return MT_SUCCESS;
  }
  for (size_t i = slice.count - 1U; i > 0U; --i) {
    const uint32_t j = rng_bounded(rng, (uint32_t)(i + 1U));
    const uint32_t tmp = slice.values[i];
    slice.values[i] = slice.values[j];
    slice.values[j] = tmp;
  }
  return MT_SUCCESS;
}
