#include <mathot/mathot.h>
#include "check.h"
#include <math.h>
#include <stdint.h>

static uint64_t ms(uint64_t value) { return value * 1000000ULL; }

static bool near_f(float a, float b) { return fabsf(a - b) < 1e-4f; }

static void check_deterministic_lifecycle(void) {
  const MtParticleConfig cfg = {.capacity = 16, .seed = 123456789ULL};
  MtParticlePool2 *a = NULL;
  MtParticlePool2 *b = NULL;
  CHECK(mt_particles2_create(cfg, &a) == MT_SUCCESS);
  CHECK(mt_particles2_create(cfg, &b) == MT_SUCCESS);

  const MtEmitter2 emitter = {
      .origin = {1.0f, 2.0f},
      .velocity_min = {2.0f, 4.0f},
      .velocity_max = {2.0f, 4.0f},
      .acceleration = {0.0f, -10.0f},
      .lifetime_min_ns = ms(200),
      .lifetime_max_ns = ms(200),
      .size = 0.5f,
      .emit_interval_ns = ms(50),
  };

  size_t spawned_a = 0;
  size_t spawned_b = 0;
  CHECK(mt_particles2_burst(a, emitter, 3, &spawned_a) == MT_SUCCESS);
  CHECK(mt_particles2_burst(b, emitter, 3, &spawned_b) == MT_SUCCESS);
  CHECK(spawned_a == 3 && spawned_b == 3);

  /* 100 ms ilerlet: 3 ilk parçacık yaşar + 2 sürekli parçacık eklenir. */
  CHECK(mt_particles2_step(a, &emitter, ms(100)) == MT_SUCCESS);
  CHECK(mt_particles2_step(b, &emitter, ms(100)) == MT_SUCCESS);

  size_t count_a = 0;
  size_t count_b = 0;
  const MtParticle2 *items_a = mt_particles2_items(a, &count_a);
  const MtParticle2 *items_b = mt_particles2_items(b, &count_b);
  CHECK(count_a == 5 && count_b == 5);
  CHECK(items_a != NULL && items_b != NULL);
  for (size_t i = 0; i < count_a; ++i) {
    CHECK(items_a[i].position.x == items_b[i].position.x);
    CHECK(items_a[i].position.y == items_b[i].position.y);
    CHECK(items_a[i].velocity.x == items_b[i].velocity.x);
    CHECK(items_a[i].velocity.y == items_b[i].velocity.y);
    CHECK(items_a[i].age_ns == items_b[i].age_ns);
    CHECK(items_a[i].lifetime_ns == items_b[i].lifetime_ns);
  }
  /* İlk parçacığın hareketini analitik doğrula: v=(2,3), p=(1.2, 2.3) */
  CHECK(near_f(items_a[0].velocity.x, 2.0f));
  CHECK(near_f(items_a[0].velocity.y, 3.0f));
  CHECK(near_f(items_a[0].position.x, 1.2f));
  CHECK(near_f(items_a[0].position.y, 2.3f));

  /* Yayıcı kapalıyken 200 ms daha ilerlet: tüm parçacıkların ömrü bitmeli. */
  CHECK(mt_particles2_step(a, NULL, ms(200)) == MT_SUCCESS);
  const MtParticleStats stats = mt_particles2_stats(a);
  CHECK(stats.alive == 0);
  CHECK(stats.spawned == 5);
  CHECK(stats.expired == 5);
  CHECK(stats.dropped == 0);
  CHECK(mt_particles2_items(a, &count_a) == NULL && count_a == 0);

  mt_particles2_destroy(a);
  mt_particles2_destroy(b);
  CHECK(mt_particles2_live_bytes() == 0);
}

static void check_capacity_and_memory_bounds(void) {
  CHECK(mt_particles2_live_bytes() == 0);
  MtParticlePool2 *pool = NULL;
  CHECK(mt_particles2_create((MtParticleConfig){.capacity = 4, .seed = 42},
                             &pool) == MT_SUCCESS);
  const MtParticleStats initial = mt_particles2_stats(pool);
  CHECK(initial.current_bytes > 0);
  CHECK(initial.current_bytes == initial.peak_bytes);
  CHECK(mt_particles2_live_bytes() == initial.current_bytes);

  const MtEmitter2 emitter = {
      .origin = {0, 0},
      .velocity_min = {-1, -1},
      .velocity_max = {1, 1},
      .acceleration = {0, 0},
      .lifetime_min_ns = ms(500),
      .lifetime_max_ns = ms(1000),
      .size = 1.0f,
      .emit_interval_ns = ms(10),
  };

  size_t spawned = 0;
  CHECK(mt_particles2_burst(pool, emitter, 10, &spawned) == MT_SUCCESS);
  CHECK(spawned == 4);
  CHECK(mt_particles2_step(pool, &emitter, ms(100)) == MT_SUCCESS);

  const MtParticleStats full = mt_particles2_stats(pool);
  CHECK(full.alive == 4);
  CHECK(full.spawned == 4);
  CHECK(full.dropped == 16);
  CHECK(full.current_bytes == initial.current_bytes);
  CHECK(full.peak_bytes == initial.peak_bytes);
  CHECK(mt_particles2_live_bytes() == initial.current_bytes);

  mt_particles2_clear(pool);
  CHECK(mt_particles2_stats(pool).alive == 0);
  CHECK(mt_particles2_live_bytes() == initial.current_bytes);

  /* Sahne kapanışı: bellek sıfırlanmalı. */
  mt_particles2_destroy(pool);
  CHECK(mt_particles2_live_bytes() == 0);
}

static void check_invalid_inputs(void) {
  MtParticlePool2 *pool = NULL;
  CHECK(mt_particles2_create((MtParticleConfig){.capacity = 0, .seed = 1},
                             &pool) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_particles2_create((MtParticleConfig){.capacity = 4, .seed = 1},
                             NULL) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(pool == NULL);

  CHECK(mt_particles2_create((MtParticleConfig){.capacity = 2, .seed = 1},
                             &pool) == MT_SUCCESS);
  const MtEmitter2 bad_life = {
      .lifetime_min_ns = 0, .lifetime_max_ns = ms(10), .size = 1.0f};
  const MtEmitter2 bad_vel = {.velocity_min = {5, 0},
                              .velocity_max = {1, 0},
                              .lifetime_min_ns = ms(10),
                              .lifetime_max_ns = ms(10),
                              .size = 1.0f};
  CHECK(mt_particles2_burst(pool, bad_life, 1, NULL) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_particles2_step(pool, &bad_vel, ms(10)) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_particles2_step(NULL, NULL, ms(10)) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_particles2_stats(NULL).capacity == 0);

  mt_particles2_destroy(pool);
  mt_particles2_destroy(NULL);
  CHECK(mt_particles2_live_bytes() == 0);
}

int main(void) {
  check_deterministic_lifecycle();
  check_capacity_and_memory_bounds();
  check_invalid_inputs();
  return 0;
}
