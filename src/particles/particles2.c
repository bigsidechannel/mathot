#include <mathot/particles2.h>
#include <math.h>
#include <stdlib.h>

struct MtParticlePool2 {
  MtParticle2 *items;
  size_t capacity;
  size_t alive;
  uint64_t rng_state;
  uint64_t emit_accumulator_ns;
  uint64_t spawned;
  uint64_t dropped;
  uint64_t expired;
  size_t allocated_bytes;
};

static size_t g_live_bytes = 0;

static bool vec2_finite(MtVec2 v) { return isfinite(v.x) && isfinite(v.y); }

static bool emitter_valid(MtEmitter2 e) {
  return vec2_finite(e.origin) && vec2_finite(e.velocity_min) &&
         vec2_finite(e.velocity_max) && vec2_finite(e.acceleration) &&
         e.velocity_min.x <= e.velocity_max.x &&
         e.velocity_min.y <= e.velocity_max.y && e.lifetime_min_ns > 0 &&
         e.lifetime_min_ns <= e.lifetime_max_ns && isfinite(e.size) &&
         e.size > 0.0f;
}

static uint64_t next_u64(MtParticlePool2 *pool) {
  uint64_t x = pool->rng_state;
  if (x == 0) {
    x = 0x9e3779b97f4a7c15ULL;
  }
  x ^= x >> 12U;
  x ^= x << 25U;
  x ^= x >> 27U;
  pool->rng_state = x;
  return x * 0x2545f4914f6cdd1dULL;
}

static float next_unit_float(MtParticlePool2 *pool) {
  const uint64_t bits = next_u64(pool) >> 40U;
  return (float)bits / 16777216.0f;
}

static float lerp_f(float a, float b, float t) {
  return (float)((double)a + ((double)b - (double)a) * (double)t);
}

static uint64_t sample_lifetime(MtParticlePool2 *pool, uint64_t lo,
                                uint64_t hi) {
  if (lo == hi) {
    return lo;
  }
  const uint64_t span = hi - lo;
  if (span == UINT64_MAX) {
    return next_u64(pool);
  }
  return lo + (next_u64(pool) % (span + 1ULL));
}

static bool spawn_one(MtParticlePool2 *pool, MtEmitter2 emitter) {
  if (pool->alive >= pool->capacity) {
    ++pool->dropped;
    return false;
  }
  const float tx = next_unit_float(pool);
  const float ty = next_unit_float(pool);
  const MtParticle2 p = {
      .position = emitter.origin,
      .velocity =
          {
              .x = lerp_f(emitter.velocity_min.x, emitter.velocity_max.x, tx),
              .y = lerp_f(emitter.velocity_min.y, emitter.velocity_max.y, ty),
          },
      .acceleration = emitter.acceleration,
      .age_ns = 0,
      .lifetime_ns = sample_lifetime(pool, emitter.lifetime_min_ns,
                                     emitter.lifetime_max_ns),
      .size = emitter.size,
  };
  pool->items[pool->alive++] = p;
  ++pool->spawned;
  return true;
}

MtResult mt_particles2_create(MtParticleConfig config, MtParticlePool2 **out) {
  if (out == NULL || config.capacity == 0) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (config.capacity >
      (SIZE_MAX - sizeof(MtParticlePool2)) / sizeof(MtParticle2)) {
    return MT_ERROR_OUT_OF_MEMORY;
  }
  MtParticlePool2 *pool = calloc(1, sizeof(MtParticlePool2));
  if (pool == NULL) {
    return MT_ERROR_OUT_OF_MEMORY;
  }
  MtParticle2 *items = calloc(config.capacity, sizeof(MtParticle2));
  if (items == NULL) {
    free(pool);
    return MT_ERROR_OUT_OF_MEMORY;
  }
  const size_t bytes =
      sizeof(MtParticlePool2) + config.capacity * sizeof(MtParticle2);
  pool->items = items;
  pool->capacity = config.capacity;
  pool->rng_state = config.seed != 0 ? config.seed : 0x9e3779b97f4a7c15ULL;
  pool->allocated_bytes = bytes;
  g_live_bytes += bytes;
  *out = pool;
  return MT_SUCCESS;
}

void mt_particles2_destroy(MtParticlePool2 *pool) {
  if (pool == NULL) {
    return;
  }
  if (g_live_bytes >= pool->allocated_bytes) {
    g_live_bytes -= pool->allocated_bytes;
  } else {
    g_live_bytes = 0;
  }
  free(pool->items);
  free(pool);
}

void mt_particles2_clear(MtParticlePool2 *pool) {
  if (pool == NULL) {
    return;
  }
  pool->alive = 0;
  pool->emit_accumulator_ns = 0;
}

MtResult mt_particles2_burst(MtParticlePool2 *pool, MtEmitter2 emitter,
                             size_t count, size_t *out_spawned) {
  if (pool == NULL || !emitter_valid(emitter)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  size_t created = 0;
  for (size_t i = 0; i < count; ++i) {
    if (spawn_one(pool, emitter)) {
      ++created;
    }
  }
  if (out_spawned != NULL) {
    *out_spawned = created;
  }
  return MT_SUCCESS;
}

MtResult mt_particles2_step(MtParticlePool2 *pool, const MtEmitter2 *emitter,
                            uint64_t delta_ns) {
  if (pool == NULL || (emitter != NULL && !emitter_valid(*emitter))) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (delta_ns == 0) {
    return MT_SUCCESS;
  }

  const double dt = (double)delta_ns * 1e-9;
  size_t i = 0;
  while (i < pool->alive) {
    MtParticle2 *p = &pool->items[i];
    const uint64_t remaining = p->lifetime_ns - p->age_ns;
    if (delta_ns >= remaining) {
      pool->items[i] = pool->items[pool->alive - 1];
      --pool->alive;
      ++pool->expired;
      continue;
    }
    p->age_ns += delta_ns;
    p->velocity.x =
        (float)((double)p->velocity.x + (double)p->acceleration.x * dt);
    p->velocity.y =
        (float)((double)p->velocity.y + (double)p->acceleration.y * dt);
    p->position.x = (float)((double)p->position.x + (double)p->velocity.x * dt);
    p->position.y = (float)((double)p->position.y + (double)p->velocity.y * dt);
    ++i;
  }

  if (emitter != NULL && emitter->emit_interval_ns > 0) {
    if (UINT64_MAX - pool->emit_accumulator_ns < delta_ns) {
      return MT_ERROR_INVALID_ARGUMENT;
    }
    pool->emit_accumulator_ns += delta_ns;
    while (pool->emit_accumulator_ns >= emitter->emit_interval_ns) {
      pool->emit_accumulator_ns -= emitter->emit_interval_ns;
      (void)spawn_one(pool, *emitter);
    }
  }
  return MT_SUCCESS;
}

MtParticleStats mt_particles2_stats(const MtParticlePool2 *pool) {
  if (pool == NULL) {
    return (MtParticleStats){0};
  }
  return (MtParticleStats){
      .capacity = pool->capacity,
      .alive = pool->alive,
      .spawned = pool->spawned,
      .dropped = pool->dropped,
      .expired = pool->expired,
      .current_bytes = pool->allocated_bytes,
      .peak_bytes = pool->allocated_bytes,
  };
}

const MtParticle2 *mt_particles2_items(const MtParticlePool2 *pool,
                                       size_t *out_count) {
  if (pool == NULL) {
    if (out_count != NULL) {
      *out_count = 0;
    }
    return NULL;
  }
  if (out_count != NULL) {
    *out_count = pool->alive;
  }
  return pool->alive > 0 ? pool->items : NULL;
}

size_t mt_particles2_live_bytes(void) { return g_live_bytes; }
