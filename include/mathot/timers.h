#ifndef MATHOT_TIMERS_H
#define MATHOT_TIMERS_H

#include <mathot/log.h>
#include <stdbool.h>
#include <stdint.h>

/** @file timers.h
 * @brief Fixed-capacity deterministic timer scheduler (MtTimerScheduler) and
 * ability/action cooldown manager (MtCooldown).
 */

/** @brief Maximum number of timers that can be active at once in the
 * scheduler. */
#define MT_SCHEDULER_MAX_TIMERS 64U

/** @brief Callback function invoked when a timer fires. */
typedef void (*MtTimerCallback)(uint32_t timer_id, void *user_data);

/** @brief Parameters for adding a new timer. */
typedef struct {
  uint32_t id;              /**< Non-zero timer identifier. */
  float duration;           /**< Positive trigger duration (seconds). */
  bool repeating;           /**< Whether to repeat periodically. */
  MtTimerCallback callback; /**< Function called when triggered. */
  void *user_data;          /**< User context passed to the function. */
} MtTimerSpec;

/** @brief Single timer slot inside the scheduler. */
typedef struct {
  MtTimerSpec spec; /**< Timer definition. */
  float remaining;  /**< Remaining time (seconds). */
  bool active;      /**< Whether the slot is active. */
} MtTimerSlot;

/** @brief Deterministic timer scheduler without dynamic allocation. */
typedef struct {
  /** Timer slots. */
  MtTimerSlot slots[MT_SCHEDULER_MAX_TIMERS];
  uint32_t active_count; /**< Number of active timers. */
} MtTimerScheduler;

/** @brief Single action/ability cooldown counter. */
typedef struct {
  float duration;  /**< Positive cooldown duration (seconds). */
  float remaining; /**< Remaining cooldown time (0 means ready). */
} MtCooldown;

/**
 * @brief Initializes the timer scheduler in an empty state.
 * @param sched Scheduler to initialize. NULL is a no-op.
 */
void mt_timer_scheduler_init(MtTimerScheduler *sched);

/**
 * @brief Adds a one-shot or repeating timer to the scheduler.
 * @param sched Active scheduler.
 * @param spec Identifier (> 0), positive duration, and callback.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT on invalid input, or
 * MT_ERROR_OUT_OF_MEMORY if capacity is full.
 */
MtResult mt_timer_scheduler_add(MtTimerScheduler *sched, MtTimerSpec spec);

/**
 * @brief Cancels all active timers with the given identifier.
 * @param sched Active scheduler.
 * @param timer_id Identifier to cancel (> 0).
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 */
MtResult mt_timer_scheduler_cancel(MtTimerScheduler *sched, uint32_t timer_id);

/**
 * @brief Advances the scheduler by dt seconds and triggers expired timers.
 * @param sched Active scheduler.
 * @param dt Non-negative finite time step (seconds).
 * @param out_fired Optional total number of calls triggered in this step.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 */
MtResult mt_timer_scheduler_step(MtTimerScheduler *sched, float dt,
                                 uint32_t *out_fired);

/**
 * @brief Initializes the cooldown counter in the ready state.
 * @param duration Positive cooldown duration (seconds).
 * @param out Counter to initialize.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 */
MtResult mt_cooldown_init(float duration, MtCooldown *out);

/**
 * @brief Returns whether the cooldown has elapsed.
 * @param cd Counter to check.
 * @return True if ready.
 */
bool mt_cooldown_ready(const MtCooldown *cd);

/**
 * @brief If the counter is ready, starts the cooldown and returns true.
 * @param cd Active counter.
 * @return True if triggered, false if still waiting or NULL.
 */
bool mt_cooldown_trigger(MtCooldown *cd);

/**
 * @brief Reduces the cooldown by dt seconds (does not go below 0).
 * @param cd Active counter.
 * @param dt Non-negative finite time step (seconds).
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 */
MtResult mt_cooldown_step(MtCooldown *cd, float dt);

#endif
