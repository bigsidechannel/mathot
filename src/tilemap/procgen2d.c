#include "procgen_internal.h"

/* Intrusive buckets avoid rescanning the grid on every collapse. Index zero
 * ends a list, so links and bucket heads store one-based cell indices. */
typedef struct {
  MtWfcCell *cells;
  uint32_t heads[MT_PROC_MAX_RULES + 1];
  uint32_t pending;
  uint32_t supports[4][MT_PROC_MAX_RULES];
} Wave;

static unsigned cardinality(uint32_t bits) {
  unsigned n = 0;
  while (bits) {
    bits &= bits - 1U;
    ++n;
  }
  return n;
}

static void wave_update(Wave *wave, uint32_t index, const uint32_t mask) {
  MtWfcCell *cell = &wave->cells[index - 1U];
  const unsigned old = cardinality(cell->mask);
  if (old > 1) {
    if (cell->prev)
      wave->cells[cell->prev - 1U].next = cell->next;
    else
      wave->heads[old] = cell->next;
    if (cell->next)
      wave->cells[cell->next - 1U].prev = cell->prev;
  }
  cell->mask = mask;
  const unsigned bucket = cardinality(mask);
  if (bucket > 1) {
    cell->prev = 0;
    cell->next = wave->heads[bucket];
    if (cell->next)
      wave->cells[cell->next - 1U].prev = index;
    wave->heads[bucket] = index;
  }
  if (cell->queued == UINT32_MAX) {
    cell->queued = wave->pending;
    wave->pending = index;
  }
}

static bool propagate(Wave *wave, MtProcGen2D gen) {
  const uint32_t w = gen.columns;
  const uint32_t n = proc_area(gen);
  while (wave->pending) {
    const uint32_t i = wave->pending - 1U;
    MtWfcCell *src = &wave->cells[i];
    wave->pending = src->queued;
    src->queued = UINT32_MAX;
    const uint32_t neighbors[] = {(i + 1U) % w ? i + 1U : n, i + w,
                                  i % w ? i - 1U : n, i >= w ? i - w : n};
    for (unsigned d = 0; d < 4; ++d) {
      const uint32_t j = neighbors[d];
      if (j >= n)
        continue;
      const uint32_t before = wave->cells[j].mask;
      uint32_t after = 0;
      uint32_t bits = src->mask;
      for (unsigned k = 0; bits && after != before; ++k, bits >>= 1U)
        if (bits & 1U)
          after |= wave->supports[d][k] & before;
      if (!after)
        return false;
      if (after != before)
        wave_update(wave, j + 1U, after);
    }
  }
  return true;
}

static uint32_t collapse(MtRng *rng, const MtWfcSpec *spec, uint32_t mask) {
  uint32_t sum = 0;
  for (size_t i = 0; i < spec->count; ++i)
    if (mask & (UINT32_C(1) << i))
      sum += spec->rules[i].weight;
  uint32_t pick = proc_pick(rng, sum);
  for (size_t i = 0; i < spec->count; ++i) {
    const uint32_t bit = UINT32_C(1) << i;
    if (mask & bit) {
      if (pick < spec->rules[i].weight)
        return bit;
      pick -= spec->rules[i].weight;
    }
  }
  return 0;
}

static bool prepare_wave(Wave *wave, const MtWfcSpec *spec, uint32_t full) {
  for (size_t i = 0; i < spec->count; ++i) {
    const MtWfcRule r = spec->rules[i];
    if (!r.weight || r.weight > UINT16_MAX ||
        ((r.east | r.north | r.west | r.south) & ~full))
      return false;
    /* A pair must agree in both directions, including pinned cells. */
    for (size_t j = 0; j < spec->count; ++j) {
      const MtWfcRule other = spec->rules[j];
      const uint32_t bit = UINT32_C(1) << j;
      const uint32_t self = UINT32_C(1) << i;
      if ((r.east & bit) && (other.west & self))
        wave->supports[0][i] |= bit;
      if ((r.north & bit) && (other.south & self))
        wave->supports[1][i] |= bit;
      if ((r.west & bit) && (other.east & self))
        wave->supports[2][i] |= bit;
      if ((r.south & bit) && (other.north & self))
        wave->supports[3][i] |= bit;
    }
  }
  return true;
}

MtResult mt_procgen2d_wfc(MtProcGen2D gen, MtWfcSpec spec, MtProcGrid out) {
  const uint32_t n = proc_area(gen);
  if (!n || !out.cells || !spec.rules || !spec.scratch || !spec.count ||
      spec.count > MT_PROC_MAX_RULES || spec.retries > 64 ||
      (!spec.allowed && spec.allowed_count))
    return MT_ERROR_INVALID_ARGUMENT;
  if (out.capacity < n || spec.capacity < n ||
      (spec.allowed && spec.allowed_count < n))
    return MT_ERROR_OUT_OF_MEMORY;
  const uint32_t full = UINT32_MAX >> (32U - spec.count);
  Wave wave = {.cells = spec.scratch};
  if (!prepare_wave(&wave, &spec, full))
    return MT_ERROR_INVALID_ARGUMENT;
  if (spec.allowed)
    for (uint32_t i = 0; i < n; ++i)
      if (!spec.allowed[i] || (spec.allowed[i] & ~full))
        return MT_ERROR_INVALID_ARGUMENT;
  MtRng rng;
  mt_rng_seed(&rng, gen.seed);
  for (unsigned attempt = 0; attempt <= spec.retries; ++attempt) {
    for (size_t k = 0; k <= spec.count; ++k)
      wave.heads[k] = 0;
    wave.pending = 0;
    const uint32_t start = proc_pick(&rng, n);
    for (uint32_t i = 0; i < n; ++i) {
      const uint32_t j = (i + start) % n;
      wave.cells[j] = (MtWfcCell){.queued = UINT32_MAX};
      wave_update(&wave, j + 1U, spec.allowed ? spec.allowed[j] : full);
    }
    while (propagate(&wave, gen)) {
      size_t k = 2;
      while (k <= spec.count && !wave.heads[k])
        ++k;
      if (k > spec.count) {
        for (uint32_t i = 0; i < n; ++i) {
          const unsigned rule = cardinality(wave.cells[i].mask - 1U);
          out.cells[i] = spec.rules[rule].tile;
        }
        return MT_SUCCESS;
      }
      const uint32_t index = wave.heads[k];
      wave_update(&wave, index,
                  collapse(&rng, &spec, wave.cells[index - 1U].mask));
    }
  }
  return MT_ERROR_UNSUPPORTED;
}

MtResult mt_procgen2d_cave(MtProcGen2D gen, MtCaveSpec spec, MtProcGrid out) {
  const uint32_t n = proc_area(gen);
  const uint32_t w = gen.columns;
  if (!n || w < 3 || gen.rows < 3 || !out.cells || !spec.scratch.cells ||
      out.cells == spec.scratch.cells || spec.wall_percent > 100 ||
      spec.iterations > 128)
    return MT_ERROR_INVALID_ARGUMENT;
  if (out.capacity < n || spec.scratch.capacity < n)
    return MT_ERROR_OUT_OF_MEMORY;
  MtRng rng;
  mt_rng_seed(&rng, gen.seed);
  uint32_t *a = (spec.iterations & 1U) ? spec.scratch.cells : out.cells;
  uint32_t *b = a == out.cells ? spec.scratch.cells : out.cells;
  for (uint32_t i = 0; i < n; ++i) {
    const bool border = i < w || i >= n - w || i % w == 0 || (i + 1U) % w == 0;
    a[i] = border || proc_pick(&rng, 100) < spec.wall_percent;
    b[i] = border;
  }
  for (uint32_t step = 0; step < spec.iterations; ++step) {
    for (uint32_t y = 1; y + 1 < gen.rows; ++y) {
      for (uint32_t x = 1; x + 1 < w; ++x) {
        const uint32_t i = y * w + x;
        const uint32_t walls = a[i - w - 1] + a[i - w] + a[i - w + 1] +
                               a[i - 1] + a[i + 1] + a[i + w - 1] + a[i + w] +
                               a[i + w + 1];
        b[i] = walls > 4 || (walls == 4 && a[i]);
      }
    }
    uint32_t *tmp = a;
    a = b;
    b = tmp;
  }
  return MT_SUCCESS;
}

typedef struct {
  uint32_t side;
  uint32_t stride;
  uint32_t height;
  uint32_t radius_sq;
  uint32_t *bins;
} SampleGrid;

static uint32_t bin_index(const SampleGrid *grid, MtTileCoord p) {
  return ((uint32_t)p.row / grid->side) * grid->stride +
         (uint32_t)p.column / grid->side;
}

static bool distant(const SampleGrid *grid, MtTileCoord p,
                    const MtTileCoord *points) {
  const uint32_t bx = (uint32_t)p.column / grid->side;
  const uint32_t by = (uint32_t)p.row / grid->side;
  /* floor(radius / 2) needs at most three neighbors on either side. */
  for (uint32_t y = by > 3 ? by - 3 : 0; y <= by + 3 && y < grid->height; ++y) {
    for (uint32_t x = bx > 3 ? bx - 3 : 0; x <= bx + 3 && x < grid->stride;
         ++x) {
      const uint32_t slot = grid->bins[y * grid->stride + x];
      if (slot && proc_dist2(points[slot - 1], p) < grid->radius_sq)
        return false;
    }
  }
  return true;
}

MtResult mt_procgen2d_poisson(MtProcGen2D gen, MtPoissonSpec spec,
                              MtProcSamples *out) {
  const uint32_t n = proc_area(gen);
  if (!n || !out || !out->points || !out->capacity || !spec.active.cells ||
      !spec.lookup.cells || spec.active.cells == spec.lookup.cells ||
      !spec.radius || spec.radius > MT_PROC_MAX_SIDE || !spec.attempts ||
      spec.attempts > 128)
    return MT_ERROR_INVALID_ARGUMENT;
  const uint32_t side = spec.radius > 1 ? spec.radius / 2 : 1;
  SampleGrid grid = {.side = side,
                     .stride = (gen.columns + side - 1) / side,
                     .height = (gen.rows + side - 1) / side,
                     .radius_sq = spec.radius * spec.radius,
                     .bins = spec.lookup.cells};
  const size_t limit = out->capacity < n ? out->capacity : n;
  const uint32_t bins = grid.stride * grid.height;
  if (spec.lookup.capacity < bins || spec.active.capacity < limit)
    return MT_ERROR_OUT_OF_MEMORY;
  for (uint32_t i = 0; i < bins; ++i)
    grid.bins[i] = 0;

  MtRng rng;
  mt_rng_seed(&rng, gen.seed);
  uint32_t *active = spec.active.cells;
  out->points[0].column = (int32_t)proc_pick(&rng, gen.columns);
  out->points[0].row = (int32_t)proc_pick(&rng, gen.rows);
  out->count = 1;
  grid.bins[bin_index(&grid, out->points[0])] = 1;
  uint32_t live = 1;
  active[0] = 0;
  const int32_t extent = 2 * (int32_t)spec.radius - 1;
  const MtRangeI32 offsets = {-extent, extent};
  while (live && out->count < limit) {
    const uint32_t slot = proc_pick(&rng, live);
    const MtTileCoord center = out->points[active[slot]];
    bool found = false;
    for (uint32_t attempt = 0; attempt < spec.attempts; ++attempt) {
      MtTileCoord p = center;
      p.column += mt_rng_range_i32(&rng, offsets);
      p.row += mt_rng_range_i32(&rng, offsets);
      if ((uint32_t)p.column >= gen.columns || (uint32_t)p.row >= gen.rows)
        continue;
      const uint32_t dist = proc_dist2(p, center);
      if (dist < grid.radius_sq || dist >= 4U * grid.radius_sq ||
          !distant(&grid, p, out->points))
        continue;
      out->points[out->count] = p;
      active[live++] = (uint32_t)out->count;
      grid.bins[bin_index(&grid, p)] = (uint32_t)++out->count;
      found = true;
      break;
    }
    if (!found) {
      --live;
      active[slot] = active[live];
    }
  }
  return MT_SUCCESS;
}
