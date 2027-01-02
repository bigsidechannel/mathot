#ifndef MATHOT_STEERING_H
#define MATHOT_STEERING_H

#include <mathot/log.h>
#include <mathot/math2.h>
#include <stddef.h>

/** @file steering.h
 * @brief 2D autonomous agent steering behaviors (Seek, Flee, Arrive,
 * Separation, and speed-limited integration).
 */

/** @brief 2D steerable agent state. */
typedef struct {
  MtVec2 position; /**< Current world position. */
  MtVec2 velocity; /**< Current velocity vector. */
  float max_speed; /**< Positive maximum speed (world units / second). */
  float max_force; /**< Positive maximum steering acceleration. */
} MtSteerAgent2;

/** @brief Slowing-down arrival (Arrive) target definition. */
typedef struct {
  MtVec2 target;     /**< Target position. */
  float slow_radius; /**< Slowdown radius (> 0). */
} MtSteerTarget2;

/** @brief Separation neighbor list. */
typedef struct {
  const MtVec2 *positions; /**< Array of neighbor positions. */
  size_t count;            /**< Number of neighbors. */
  float radius;            /**< Personal space radius (> 0). */
} MtSteerNeighbors2;

/**
 * @brief Computes the Seek force steering the agent toward the target.
 * @param agent Valid agent state.
 * @param target Target position.
 * @param out_force Steering acceleration limited by max force.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 */
MtResult mt_steer2_seek(MtSteerAgent2 agent, MtVec2 target, MtVec2 *out_force);

/**
 * @brief Computes the Flee force steering the agent away from the threat.
 * @param agent Valid agent state.
 * @param threat Threat position to flee from.
 * @param out_force Steering acceleration limited by max force.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 */
MtResult mt_steer2_flee(MtSteerAgent2 agent, MtVec2 threat, MtVec2 *out_force);

/**
 * @brief Computes the Arrive force that smoothly slows down while approaching
 * the target.
 * @param agent Valid agent state.
 * @param spec Target position and slowdown radius.
 * @param out_force Steering acceleration limited by max force.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 */
MtResult mt_steer2_arrive(MtSteerAgent2 agent, MtSteerTarget2 spec,
                          MtVec2 *out_force);

/**
 * @brief Computes the repulsive Separation force from nearby neighbors.
 * @param agent Valid agent state.
 * @param neighbors Neighbor positions and separation radius.
 * @param out_force Steering acceleration limited by max force.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 */
MtResult mt_steer2_separation(MtSteerAgent2 agent, MtSteerNeighbors2 neighbors,
                              MtVec2 *out_force);

/**
 * @brief Applies the steering force to the agent for dt seconds.
 * Velocity magnitude is limited by agent->max_speed.
 * With zero duration the state is preserved. If the position overflows,
 * returns MT_ERROR_INVALID_ARGUMENT and leaves the agent unchanged.
 * @param agent Agent to update.
 * @param steering_force Steering acceleration to apply.
 * @param dt Non-negative finite time step (seconds).
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 */
MtResult mt_steer2_integrate(MtSteerAgent2 *agent, MtVec2 steering_force,
                             float dt);

#endif
