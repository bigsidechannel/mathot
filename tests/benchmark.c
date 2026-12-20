#include <mathot/mathot.h>
#include "check.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

enum {
  BENCH_FRAMES = 300,
  BENCH_BODIES = 48,
  BENCH_OBSTACLES = 256,
  BENCH_PARTICLES = 1024,
  BENCH_ANIMS = 16,
  BENCH_MAP_DIM = 64,
};

static uint64_t now_ns(void) {
  struct timespec ts = {0};
  (void)timespec_get(&ts, TIME_UTC);
  return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

static void sort_u64(uint64_t *values, size_t count) {
  for (size_t i = 1; i < count; ++i) {
    const uint64_t key = values[i];
    size_t j = i;
    while (j > 0 && values[j - 1] > key) {
      values[j] = values[j - 1];
      --j;
    }
    values[j] = key;
  }
}

static uint64_t float_bits(float v) {
  const union {
    float f;
    uint32_t u;
  } conv = {.f = v};
  return (uint64_t)conv.u;
}

static uint64_t mix_hash(uint64_t hash, uint64_t value) {
  hash ^= value;
  hash *= 1099511628211ULL;
  return hash;
}

int main(void) {
  MtAabb2 obstacles[BENCH_OBSTACLES];
  for (size_t i = 0; i < BENCH_OBSTACLES; ++i) {
    const size_t col = i % 32U;
    const size_t row = i / 32U;
    const float x = (float)col * 4.0f;
    const float y = (float)row * 4.0f;
    obstacles[i] = (MtAabb2){.min = {x, y}, .max = {x + 1.5f, y + 1.0f}};
  }

  MtBody2 bodies[BENCH_BODIES];
  MtStepper2 steppers[BENCH_BODIES];
  for (size_t i = 0; i < BENCH_BODIES; ++i) {
    const size_t col = i % 16U;
    const size_t row = i / 16U;
    bodies[i] = (MtBody2){
        .position = {(float)col * 5.0f + 2.0f, 35.0f + (float)row},
        .velocity = {3.0f, -1.0f},
        .acceleration = {0.0f, -9.8f},
        .half_extents = {0.4f, 0.4f},
    };
    CHECK(mt_stepper2_init(10000000ULL, &steppers[i]) == MT_SUCCESS);
  }

  const size_t map_cells = (size_t)BENCH_MAP_DIM * (size_t)BENCH_MAP_DIM;
  uint32_t map_tiles[BENCH_MAP_DIM * BENCH_MAP_DIM];
  for (size_t i = 0; i < map_cells; ++i) {
    map_tiles[i] = (uint32_t)((i * 7U + 3U) % 5U);
  }
  const MtTilemap2 map = {
      .tiles = map_tiles,
      .columns = BENCH_MAP_DIM,
      .rows = BENCH_MAP_DIM,
      .origin = {0.0f, 0.0f},
      .tile_size = {2.0f, 2.0f},
  };

  static const MtAnimFrame anim_frames[4] = {
      {.frame_index = 0, .duration_ns = 80000000ULL},
      {.frame_index = 1, .duration_ns = 80000000ULL},
      {.frame_index = 2, .duration_ns = 80000000ULL},
      {.frame_index = 3, .duration_ns = 80000000ULL},
  };
  const MtAnimClip clip = {
      .frames = anim_frames, .frame_count = 4, .mode = MT_ANIM_LOOP};
  MtAnimState anims[BENCH_ANIMS];
  for (size_t i = 0; i < BENCH_ANIMS; ++i) {
    CHECK(mt_anim_init(clip, &anims[i]) == MT_SUCCESS);
  }

  MtParticlePool2 *pool = NULL;
  CHECK(mt_particles2_create((MtParticleConfig){.capacity = BENCH_PARTICLES,
                                                .seed = 20261220ULL},
                             &pool) == MT_SUCCESS);
  const MtEmitter2 emitter = {
      .origin = {16.0f, 16.0f},
      .velocity_min = {-4.0f, 1.0f},
      .velocity_max = {4.0f, 6.0f},
      .acceleration = {0.0f, -9.8f},
      .lifetime_min_ns = 400000000ULL,
      .lifetime_max_ns = 800000000ULL,
      .size = 0.25f,
      .emit_interval_ns = 1000000ULL,
  };
  CHECK(mt_particles2_burst(pool, emitter, 256, NULL) == MT_SUCCESS);

  uint64_t samples_ns[BENCH_FRAMES];
  const uint64_t frame_dt_ns = 16666667ULL;
  uint64_t checksum = 14695981039346656037ULL;

  for (size_t f = 0; f < BENCH_FRAMES; ++f) {
    const uint64_t t0 = now_ns();

    for (size_t i = 0; i < BENCH_BODIES; ++i) {
      CHECK(mt_body2_advance(&steppers[i], frame_dt_ns, &bodies[i], obstacles,
                             BENCH_OBSTACLES, NULL, NULL) == MT_SUCCESS);
    }
    CHECK(mt_particles2_step(pool, &emitter, frame_dt_ns) == MT_SUCCESS);
    for (size_t i = 0; i < BENCH_ANIMS; ++i) {
      CHECK(mt_anim_step(clip, &anims[i], frame_dt_ns) == MT_SUCCESS);
    }
    const MtCamera2 camera = {
        .position = {16.0f + (float)f * 0.05f, 16.0f},
        .radians = 0.0f,
        .zoom = 16.0f,
    };
    MtTileBounds visible = {0};
    CHECK(mt_tilemap_visible_bounds(map, camera, 1280, 720, &visible) ==
          MT_SUCCESS);
    checksum = mix_hash(checksum, (uint64_t)visible.min_column);
    checksum = mix_hash(checksum, (uint64_t)visible.max_column);

    samples_ns[f] = now_ns() - t0;
  }

  for (size_t i = 0; i < BENCH_BODIES; ++i) {
    checksum = mix_hash(checksum, float_bits(bodies[i].position.x));
    checksum = mix_hash(checksum, float_bits(bodies[i].position.y));
    checksum = mix_hash(checksum, float_bits(bodies[i].velocity.x));
    checksum = mix_hash(checksum, float_bits(bodies[i].velocity.y));
  }
  const MtParticleStats pstats = mt_particles2_stats(pool);
  checksum = mix_hash(checksum, (uint64_t)pstats.alive);
  checksum = mix_hash(checksum, pstats.spawned);
  checksum = mix_hash(checksum, pstats.expired);

  sort_u64(samples_ns, BENCH_FRAMES);
  const size_t idx_p50 = BENCH_FRAMES / 2;
  const size_t idx_p95 = (BENCH_FRAMES * 95) / 100;
  const size_t idx_p99 = (BENCH_FRAMES * 99) / 100;
  const double p50_us = (double)samples_ns[idx_p50] / 1000.0;
  const double p95_us = (double)samples_ns[idx_p95] / 1000.0;
  const double p99_us = (double)samples_ns[idx_p99] / 1000.0;
  const double max_us = (double)samples_ns[BENCH_FRAMES - 1] / 1000.0;

  printf("BENCH frames=%d p50_us=%.2f p95_us=%.2f p99_us=%.2f max_us=%.2f "
         "mem_bytes=%zu alive=%zu checksum=%016" PRIx64 "\n",
         BENCH_FRAMES, p50_us, p95_us, p99_us, max_us, pstats.current_bytes,
         pstats.alive, checksum);

  mt_particles2_destroy(pool);
  CHECK(mt_particles2_live_bytes() == 0);
  return 0;
}
