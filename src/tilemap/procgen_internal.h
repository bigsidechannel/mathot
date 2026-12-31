#ifndef MATHOT_PROCGEN_INTERNAL_H
#define MATHOT_PROCGEN_INTERNAL_H

#include <mathot/procgen2d.h>
#include <stdbool.h>

static inline uint32_t proc_area(MtProcGen2D gen) {
  if (gen.columns > MT_PROC_MAX_SIDE || gen.rows > MT_PROC_MAX_SIDE)
    return 0;
  return gen.columns * gen.rows;
}

static inline uint32_t proc_pick(MtRng *rng, uint32_t bound) {
  return (uint32_t)mt_rng_range_i32(rng, (MtRangeI32){0, (int32_t)bound - 1});
}

static inline uint32_t proc_dist2(MtTileCoord a, MtTileCoord b) {
  const int32_t x = a.column - b.column;
  const int32_t y = a.row - b.row;
  return (uint32_t)(x * x + y * y);
}
#endif
