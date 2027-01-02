#ifndef MATHOT_PARTICLES2_H
#define MATHOT_PARTICLES2_H

#include <mathot/log.h>
#include <mathot/math2.h>
#include <stddef.h>
#include <stdint.h>

/** @file particles2.h
 * @brief Fixed-capacity, deterministic 2D particle pool and lifecycle.
 */

/** @brief Fixed-capacity particle pool used on a single thread. */
typedef struct MtParticlePool2 MtParticlePool2;

/** @brief Pool creation settings. */
typedef struct {
  size_t capacity; /**< Positive maximum number of live particles. */
  uint64_t seed;   /**< Deterministic generator seed. */
} MtParticleConfig;

/** @brief Instantaneous state of an active 2D particle. */
typedef struct {
  MtVec2 position;      /**< World position. */
  MtVec2 velocity;      /**< Velocity (world units / second). */
  MtVec2 acceleration;  /**< Acceleration (world units / second²). */
  uint64_t age_ns;      /**< Elapsed lifetime (nanoseconds). */
  uint64_t lifetime_ns; /**< Total lifetime (nanoseconds). */
  float size;           /**< Positive particle size. */
} MtParticle2;

/** @brief Particle emission interval and initial motion conditions. */
typedef struct {
  MtVec2 origin;             /**< Initial emission position. */
  MtVec2 velocity_min;       /**< Minimum initial velocity. */
  MtVec2 velocity_max;       /**< Maximum initial velocity. */
  MtVec2 acceleration;       /**< Acceleration applied to all particles. */
  uint64_t lifetime_min_ns;  /**< Shortest lifetime (ns, > 0). */
  uint64_t lifetime_max_ns;  /**< Longest lifetime (ns, >= min). */
  float size;                /**< Positive particle size. */
  uint64_t emit_interval_ns; /**< Continuous emission interval (ns, 0 off). */
} MtEmitter2;

/** @brief Instantaneous particle and memory counters of the pool. */
typedef struct {
  size_t capacity;      /**< Fixed particle capacity. */
  size_t alive;         /**< Number of active particles. */
  uint64_t spawned;     /**< Total particles spawned. */
  uint64_t dropped;     /**< Spawns dropped due to capacity. */
  uint64_t expired;     /**< Total particles whose lifetime ended. */
  size_t current_bytes; /**< Memory allocated by the pool (bytes). */
  size_t peak_bytes;    /**< Peak memory of the pool (bytes). */
} MtParticleStats;

/**
 * @brief Creates a fixed-capacity 2D particle pool.
 * Allocates no additional memory during operation even if capacity fills up.
 * @param config Positive capacity and deterministic seed.
 * @param out Address taking pool ownership on success. Released with
 * mt_particles2_destroy. Unchanged on error.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT, or MT_ERROR_OUT_OF_MEMORY.
 */
MtResult mt_particles2_create(MtParticleConfig config, MtParticlePool2 **out);

/** @brief Frees the pool and all particle memory. NULL is a no-op. */
void mt_particles2_destroy(MtParticlePool2 *pool);

/** @brief Clears all active particles, preserving the fixed memory. NULL is a
 * no-op.
 */
void mt_particles2_clear(MtParticlePool2 *pool);

/**
 * @brief Emits an instantaneous burst of particles with the given emitter.
 * When capacity fills up, remaining requests are added to the dropped
 * counter.
 * @param pool Live particle pool.
 * @param emitter Valid emitter initial conditions.
 * @param count Requested particle count. Zero has no effect.
 * @param out_spawned Optional number of spawned particles. May be NULL.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on an invalid pool or
 * emitter.
 */
MtResult mt_particles2_burst(MtParticlePool2 *pool, MtEmitter2 emitter,
                             size_t count, size_t *out_spawned);

/**
 * @brief Advances active particles, removes expired ones, and optionally
 * spawns new particles from a continuous emitter.
 * @param pool Live particle pool.
 * @param emitter Continuous emitter or NULL for update only.
 * @param delta_ns Elapsed time (nanoseconds). Zero has no effect.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on an invalid pool or
 * emitter.
 */
MtResult mt_particles2_step(MtParticlePool2 *pool, const MtEmitter2 *emitter,
                            uint64_t delta_ns);

/** @brief Returns a copy of the pool statistics. Zero for NULL. */
MtParticleStats mt_particles2_stats(const MtParticlePool2 *pool);

/**
 * @brief Returns a pointer to the read-only array of active particles.
 * The pointer is valid until the next update or until the pool is destroyed.
 * @param pool Live particle pool or NULL.
 * @param out_count Optional number of active particles. May be NULL.
 * @return Active particle array or NULL when empty/NULL.
 */
const MtParticle2 *mt_particles2_items(const MtParticlePool2 *pool,
                                       size_t *out_count);

/** @brief Returns the total memory usage (bytes) of all open particle pools.
 * Zero when all pools have been released.
 */
size_t mt_particles2_live_bytes(void);

#endif
