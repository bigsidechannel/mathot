#include "studio.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static double now_ms(void) {
  return (double)SDL_GetPerformanceCounter() * 1000.0 /
         (double)SDL_GetPerformanceFrequency();
}

static int cmp_d(const void *a, const void *b) {
  const double da = *(const double *)a, db = *(const double *)b;
  return (da > db) - (da < db);
}

static bool measure_map(uint32_t side, double *out_p95, int *out_missing,
                        int *out_dup, size_t *out_bytes,
                        const char **out_top_op) {
  const size_t total = (size_t)side * (size_t)side;
  uint32_t *tiles = (uint32_t *)calloc(total, sizeof(uint32_t));
  uint8_t *seen = (uint8_t *)calloc(total, sizeof(uint8_t));
  if (!tiles || !seen) {
    free(tiles);
    free(seen);
    return false;
  }
  for (size_t i = 0; i < total; ++i)
    tiles[i] = (uint32_t)((i % 7 == 0) ? 2 : 1);

  const MtTilemap2 map = {
      .tiles = tiles,
      .columns = (int)side,
      .rows = (int)side,
      .origin = {0.0f, 0.0f},
      .tile_size = {1.0f, 1.0f},
  };

  double times[60] = {0};
  double max_cull = 0.0, max_iter = 0.0;
  for (int f = 0; f < 60; ++f) {
    const float cx = 8.0f + (float)f * ((float)(side - 16) / 60.0f);
    const float cy = 8.0f + (float)f * ((float)(side - 16) / 60.0f);
    const MtCamera2 cam = {.position = {cx, cy}, .zoom = 64.0f};
    MtTileBounds rng = {0};
    const double t0 = now_ms();
    if (mt_tilemap_visible_bounds(map, cam, 1024, 576, &rng) != MT_SUCCESS) {
      free(tiles);
      free(seen);
      return false;
    }
    const double t1 = now_ms();
    uint64_t acc = 0;
    for (uint32_t r = rng.min_row; r < rng.max_row; ++r)
      for (uint32_t c = rng.min_column; c < rng.max_column; ++c)
        acc += tiles[(size_t)r * (size_t)side + (size_t)c];
    const double t2 = now_ms();
    (void)acc;
    if (t1 - t0 > max_cull)
      max_cull = t1 - t0;
    if (t2 - t1 > max_iter)
      max_iter = t2 - t1;
    times[f] = t2 - t0;
  }
  qsort(times, 60, sizeof(double), cmp_d);
  *out_p95 = times[57];
  *out_top_op = (max_iter >= max_cull) ? "tile_iterate" : "visible_bounds";

  /* Bolge (32x32) sinirinda kayip veya cift cizilen karo sayimi */
  const int chunk = 32;
  for (uint32_t cy = 0; cy < side; cy += (uint32_t)chunk) {
    for (uint32_t cx = 0; cx < side; cx += (uint32_t)chunk) {
      const MtCamera2 ccam = {
          .position = {(float)cx + 16.0f, (float)cy + 16.0f}, .zoom = 10.0f};
      MtTileBounds rng = {0};
      if (mt_tilemap_visible_bounds(map, ccam, 319, 319, &rng) != MT_SUCCESS) {
        free(tiles);
        free(seen);
        return false;
      }
      for (uint32_t r = rng.min_row; r < rng.max_row; ++r)
        for (uint32_t c = rng.min_column; c < rng.max_column; ++c)
          seen[(size_t)r * (size_t)side + (size_t)c]++;
    }
  }
  int miss = 0, dup = 0;
  for (size_t i = 0; i < total; ++i) {
    if (seen[i] == 0)
      ++miss;
    else if (seen[i] > 1)
      ++dup;
  }
  *out_missing = miss;
  *out_dup = dup;
  *out_bytes = total * sizeof(uint32_t);
  free(tiles);
  free(seen);
  return true;
}

bool studio_check_map_perf(Studio *s, int step) {
  (void)s;
  if (step != 0)
    return true;
  double p95_small = 0.0, p95_large = 0.0;
  int m_s = -1, d_s = -1, m_l = -1, d_l = -1;
  size_t b_s = 0, b_l = 0;
  const char *op_s = "", *op_l = "";
  if (!measure_map(32, &p95_small, &m_s, &d_s, &b_s, &op_s) ||
      !measure_map(256, &p95_large, &m_l, &d_l, &b_l, &op_l))
    return false;
  if (m_s != 0 || d_s != 0 || m_l != 0 || d_l != 0 || p95_large > 5.0)
    return false;
  if (b_s >= b_l)
    return false;
  printf("map_perf_ok small_p95=%.4fms large_p95=%.4fms missing=0 dup=0 "
         "mem=%zu->%zu top_op=%s\n",
         p95_small, p95_large, b_l, b_s, op_l);
  fflush(stdout);
  return true;
}
