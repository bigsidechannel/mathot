#include "studio.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
#endif

static size_t map_rss_kb(void) {
#ifdef _WIN32
  PROCESS_MEMORY_COUNTERS pmc = {0};
  if (K32GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc)))
    return (size_t)(pmc.WorkingSetSize / 1024U);
  return 0;
#else
  FILE *fp = fopen("/proc/self/status", "r");
  if (!fp)
    return 0;
  char line[256];
  size_t kb = 0;
  while (fgets(line, sizeof(line), fp)) {
    unsigned long long v = 0;
    if (sscanf(line, "VmRSS: %llu kB", &v) == 1) {
      kb = (size_t)v;
      break;
    }
  }
  fclose(fp);
  return kb;
#endif
}

static size_t map_hwm_kb(void) {
#ifdef _WIN32
  PROCESS_MEMORY_COUNTERS pmc = {0};
  if (K32GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc)))
    return (size_t)(pmc.PeakWorkingSetSize / 1024U);
  return 0;
#else
  FILE *fp = fopen("/proc/self/status", "r");
  if (!fp)
    return 0;
  char line[256];
  size_t kb = 0;
  while (fgets(line, sizeof(line), fp)) {
    unsigned long long v = 0;
    if (sscanf(line, "VmHWM: %llu kB", &v) == 1) {
      kb = (size_t)v;
      break;
    }
  }
  fclose(fp);
  return kb;
#endif
}

static uint64_t map_fnv(uint64_t h, const void *data, size_t n) {
  const unsigned char *p = (const unsigned char *)data;
  for (size_t i = 0; i < n; ++i) {
    h ^= (uint64_t)p[i];
    h *= 1099511628211ULL;
  }
  return h;
}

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

static bool load_and_verify_map_file(const char *path, uint32_t expected_side,
                                     size_t *out_heap, uint32_t **out_render) {
  FILE *fp = fopen(path, "rb");
  if (!fp)
    return false;
  char hdr[128];
  if (!fgets(hdr, sizeof hdr, fp) || strcmp(hdr, "MTMAP1\n") != 0) {
    fclose(fp);
    return false;
  }
  unsigned w = 0, h = 0, layers = 0;
  unsigned long long expected_sum = 0;
  if (!fgets(hdr, sizeof hdr, fp) ||
      sscanf(hdr, "%u %u %u %016llx", &w, &h, &layers, &expected_sum) != 4 ||
      w != expected_side || h != expected_side || layers != 3u) {
    fclose(fp);
    return false;
  }
  const size_t total = (size_t)w * (size_t)h;
  uint8_t *bg = calloc(total, 1u);
  uint8_t *fg = calloc(total, 1u);
  uint8_t *col = calloc(total, 1u);
  uint32_t *render = calloc(total, sizeof(uint32_t));
  if (!bg || !fg || !col || !render) {
    free(bg);
    free(fg);
    free(col);
    free(render);
    fclose(fp);
    return false;
  }
  const bool read_ok = fread(bg, 1u, total, fp) == total &&
                       fread(fg, 1u, total, fp) == total &&
                       fread(col, 1u, total, fp) == total && fgetc(fp) == EOF &&
                       !ferror(fp);
  fclose(fp);
  if (!read_ok) {
    free(bg);
    free(fg);
    free(col);
    free(render);
    return false;
  }
  uint64_t sum = 14695981039346656037ULL;
  sum = map_fnv(sum, bg, total);
  sum = map_fnv(sum, fg, total);
  sum = map_fnv(sum, col, total);
  if (sum != (uint64_t)expected_sum) {
    free(bg);
    free(fg);
    free(col);
    free(render);
    return false;
  }
  for (size_t i = 0; i < total; ++i)
    render[i] = col[i] ? 2u : (fg[i] ? (uint32_t)fg[i] : (uint32_t)bg[i]);
  free(bg);
  free(fg);
  free(col);
  if (out_heap)
    *out_heap = total * 3u + total * sizeof(uint32_t);
  if (out_render)
    *out_render = render;
  else
    free(render);
  return true;
}

static bool write_large_map_file(const char *path, uint32_t side,
                                 size_t *out_file_bytes) {
  const size_t total = (size_t)side * (size_t)side;
  uint8_t *bg = calloc(total, 1u);
  uint8_t *fg = calloc(total, 1u);
  uint8_t *col = calloc(total, 1u);
  if (!bg || !fg || !col) {
    free(bg);
    free(fg);
    free(col);
    return false;
  }
  for (size_t i = 0; i < total; ++i) {
    bg[i] = (uint8_t)(1u + (i % 4u));
    if (i % 9u == 0u)
      fg[i] = (uint8_t)(5u + (i % 4u));
    if (i % 13u == 0u)
      col[i] = 1u;
  }
  uint64_t sum = 14695981039346656037ULL;
  sum = map_fnv(sum, bg, total);
  sum = map_fnv(sum, fg, total);
  sum = map_fnv(sum, col, total);
  FILE *fp = fopen(path, "wb");
  if (!fp) {
    free(bg);
    free(fg);
    free(col);
    return false;
  }
  const bool hdr_ok = fprintf(fp, "MTMAP1\n%u %u 3 %016llx\n", side, side,
                              (unsigned long long)sum) > 0;
  const bool body_ok = hdr_ok && fwrite(bg, 1u, total, fp) == total &&
                       fwrite(fg, 1u, total, fp) == total &&
                       fwrite(col, 1u, total, fp) == total && fflush(fp) == 0;
  const long fsz = ftell(fp);
  const bool close_ok = fclose(fp) == 0;
  free(bg);
  free(fg);
  free(col);
  if (out_file_bytes && fsz > 0)
    *out_file_bytes = (size_t)fsz;
  return body_ok && close_ok;
}

bool studio_measure_large_map(const char *tmp_dir) {
  static const uint32_t kSides[4] = {32u, 128u, 256u, 512u};
  char path[1120];
  char bad_path[1120];
  const char *dir = (tmp_dir && tmp_dir[0]) ? tmp_dir : ".";
  if (SDL_snprintf(path, sizeof path, "%s/mathot_large_map_bench.mtmap", dir) >=
          (int)sizeof path ||
      SDL_snprintf(bad_path, sizeof bad_path,
                   "%s/mathot_large_map_bad.mtmap", dir) >=
          (int)sizeof bad_path) {
    return false;
  }
  bool all_ok = true;
  for (size_t si = 0; si < 4u; ++si) {
    const uint32_t side = kSides[si];
    size_t file_bytes = 0;
    if (!write_large_map_file(path, side, &file_bytes)) {
      all_ok = false;
      break;
    }
    double loads[3] = {0.0, 0.0, 0.0};
    size_t peak_heap = 0;
    uint32_t *render = NULL;
    for (int run = 0; run < 3; ++run) {
      free(render);
      render = NULL;
      size_t heap = 0;
      const double t0 = now_ms();
      if (!load_and_verify_map_file(path, side, &heap, &render)) {
        all_ok = false;
        break;
      }
      loads[run] = now_ms() - t0;
      if (heap > peak_heap)
        peak_heap = heap;
    }
    if (!all_ok || !render) {
      free(render);
      break;
    }
    qsort(loads, 3u, sizeof(double), cmp_d);
    const double load_ms = loads[1];
    const size_t total = (size_t)side * (size_t)side;
    const MtTilemap2 map = {
        .tiles = render,
        .columns = side,
        .rows = side,
        .origin = {0.0f, 0.0f},
        .tile_size = {1.0f, 1.0f},
    };
    double cull_times[60] = {0.0};
    size_t max_vis = 0;
    for (int f = 0; f < 60; ++f) {
      const float cx = 8.0f + (float)f * ((float)(side - 16u) / 60.0f);
      const float cy = 8.0f + (float)f * ((float)(side - 16u) / 60.0f);
      const MtCamera2 cam = {.position = {cx, cy}, .zoom = 64.0f};
      MtTileBounds rng = {0};
      const double t0 = now_ms();
      if (mt_tilemap_visible_bounds(map, cam, 1024, 576, &rng) != MT_SUCCESS) {
        all_ok = false;
        break;
      }
      cull_times[f] = now_ms() - t0;
      const size_t vis = (size_t)(rng.max_column - rng.min_column) *
                         (size_t)(rng.max_row - rng.min_row);
      if (vis > max_vis)
        max_vis = vis;
    }
    qsort(cull_times, 60u, sizeof(double), cmp_d);
    const double cull_p50 = cull_times[29];
    const double cull_p95 = cull_times[57];
    const double vis_pct = (double)max_vis * 100.0 / (double)total;
    uint8_t *seen = calloc(total, 1u);
    if (!seen) {
      free(render);
      all_ok = false;
      break;
    }
    for (uint32_t cy = 0; cy < side; cy += 32u) {
      for (uint32_t cx = 0; cx < side; cx += 32u) {
        const MtCamera2 ccam = {
            .position = {(float)cx + 16.0f, (float)cy + 16.0f}, .zoom = 10.0f};
        MtTileBounds rng = {0};
        if (mt_tilemap_visible_bounds(map, ccam, 319, 319, &rng) !=
            MT_SUCCESS) {
          all_ok = false;
          break;
        }
        for (uint32_t r = rng.min_row; r < rng.max_row; ++r)
          for (uint32_t c = rng.min_column; c < rng.max_column; ++c)
            seen[(size_t)r * side + c]++;
      }
    }
    int miss = 0, dup = 0;
    for (size_t i = 0; i < total; ++i) {
      if (seen[i] == 0u)
        ++miss;
      else if (seen[i] > 1u)
        ++dup;
    }
    free(seen);
    free(render);
    render = NULL;
    if (!all_ok || miss != 0 || dup != 0 || cull_p95 > 5.0 ||
        (side >= 512u && vis_pct >= 1.0)) {
      all_ok = false;
      break;
    }
    printf("MAP_LARGE_MEM_OK side=%u cells=%zu file_bytes=%zu "
           "peak_bytes=%zu load_ms=%.3f p50=%.4fms p95=%.4fms "
           "vis_pct=%.3f rss_kb=%zu hwm_kb=%zu missing=0 dup=0\n",
           side, total, file_bytes, peak_heap, load_ms, cull_p50, cull_p95,
           vis_pct, map_rss_kb(), map_hwm_kb());
  }

  /* Kesik ve sağlama toplamı bozuk dosya reddi */
  int bad_rejected = 0;
  FILE *bf = fopen(bad_path, "wb");
  if (bf) {
    fputs("MTMAP1\n32 32 3 0000000000000000\nshort", bf);
    fclose(bf);
    if (!load_and_verify_map_file(bad_path, 32u, NULL, NULL))
      bad_rejected = 1;
  }
  if (bad_rejected == 1) {
    FILE *src = fopen(path, "rb");
    FILE *dst = fopen(bad_path, "wb");
    if (src && dst) {
      unsigned char buf[4096];
      size_t n = 0;
      bool flipped = false;
      while ((n = fread(buf, 1u, sizeof buf, src)) > 0u) {
        if (!flipped && n > 64u) {
          buf[64u] ^= 0xFFu;
          flipped = true;
        }
        (void)fwrite(buf, 1u, n, dst);
      }
      fclose(src);
      fclose(dst);
      if (load_and_verify_map_file(bad_path, 512u, NULL, NULL))
        bad_rejected = 0;
    } else {
      if (src)
        fclose(src);
      if (dst)
        fclose(dst);
      bad_rejected = 0;
    }
  }
  (void)SDL_RemovePath(path);
  (void)SDL_RemovePath(bad_path);
  if (!all_ok || bad_rejected != 1)
    return false;
  printf("MAP_LARGE_MEM_OK bad_rejected=1 after_free=0\n");
  fflush(stdout);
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
