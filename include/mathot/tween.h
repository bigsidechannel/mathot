#ifndef MATHOT_TWEEN_H
#define MATHOT_TWEEN_H

#include <mathot/log.h>
#include <mathot/math2.h>
#include <stdbool.h>
#include <stdint.h>

/** @file tween.h
 * @brief 12 standard easing curves, deterministic tween engine, and smooth
 * follow / shake 2D camera controller (MtCameraRig2).
 */

/** @brief Standard easing curve types. */
typedef enum {
  MT_EASE_LINEAR = 0,       /**< Linear transition. */
  MT_EASE_IN_QUAD = 1,      /**< Quadratic acceleration. */
  MT_EASE_OUT_QUAD = 2,     /**< Quadratic deceleration. */
  MT_EASE_IN_OUT_QUAD = 3,  /**< Quadratic smooth S curve. */
  MT_EASE_IN_CUBIC = 4,     /**< Cubic acceleration. */
  MT_EASE_OUT_CUBIC = 5,    /**< Cubic deceleration. */
  MT_EASE_IN_OUT_CUBIC = 6, /**< Cubic smooth S curve. */
  MT_EASE_IN_SINE = 7,      /**< Sine acceleration. */
  MT_EASE_OUT_SINE = 8,     /**< Sine deceleration. */
  MT_EASE_IN_OUT_SINE = 9,  /**< Sine S curve. */
  MT_EASE_OUT_BACK = 10,    /**< Slightly overshoots the target and settles. */
  MT_EASE_OUT_BOUNCE = 11   /**< Bounces to a stop. */
} MtEaseKind;

/** @brief Parameters for starting a new tween. */
typedef struct {
  float from;      /**< Start value. */
  float to;        /**< End value. */
  float duration;  /**< Positive duration (seconds). */
  MtEaseKind ease; /**< Easing curve. */
  bool loop;       /**< Wrap to the start when the duration ends. */
  bool ping_pong;  /**< Oscillate back and forth in the loop. */
} MtTweenSpec;

/** @brief Running deterministic value animation (tween). */
typedef struct {
  float from;      /**< Start value. */
  float to;        /**< End value. */
  float duration;  /**< Positive duration (seconds). */
  float elapsed;   /**< Elapsed time (seconds). */
  MtEaseKind ease; /**< Easing curve. */
  bool loop;       /**< Whether looping is enabled. */
  bool ping_pong;  /**< Whether ping-pong oscillation is enabled. */
  bool reverse;    /**< Whether currently moving in reverse. */
  bool finished;   /**< Whether a one-shot animation has finished. */
} MtTween;

/** @brief 2D camera smooth follow and shake controller. */
typedef struct {
  MtCamera2 base;     /**< Base camera without shake. */
  float trauma;       /**< Shake energy [0..1]. */
  float decay_rate;   /**< Trauma decay rate (1/s). */
  float max_offset;   /**< Maximum shake offset (world). */
  float max_angle;    /**< Maximum shake angle (radians). */
  uint64_t rng_state; /**< Deterministic shake generator. */
} MtCameraRig2;

/** @brief 2D camera follow step inputs. */
typedef struct {
  MtVec2 target;   /**< Target position to follow (world). */
  float stiffness; /**< Follow stiffness (>= 0, 1/s). */
  float dt;        /**< Time step (seconds, >= 0). */
} MtCameraFollowSpec;

/** @brief Easing curve evaluation input. */
typedef struct {
  MtEaseKind kind; /**< Curve type. */
  float t;         /**< Progress ratio clamped to [0..1]. */
} MtEaseInput;

/**
 * @brief Evaluates the easing curve for t in [0..1].
 * @param input Curve type and progress ratio.
 * @return Curve output.
 */
float mt_ease(MtEaseInput input);

/**
 * @brief Starts a new tween with the given parameters.
 * @param spec Start, end, duration, and curve settings.
 * @param out Tween to initialize.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 */
MtResult mt_tween_init(MtTweenSpec spec, MtTween *out);

/**
 * @brief Advances the tween animation by dt seconds and produces the current
 * value.
 * @param tween Active tween.
 * @param dt Non-negative duration (seconds).
 * @param out_value Current computed value.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 */
MtResult mt_tween_step(MtTween *tween, float dt, float *out_value);

/**
 * @brief Initializes the 2D camera follow and shake controller.
 * @param base Initial base camera.
 * @param out Controller to initialize.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on an invalid camera.
 */
MtResult mt_camera_rig2_init(MtCamera2 base, MtCameraRig2 *out);

/**
 * @brief Adds shake trauma in [0..1] to the camera controller.
 * @param rig Active controller.
 * @param trauma Positive trauma value to add.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 */
MtResult mt_camera_rig2_shake(MtCameraRig2 *rig, float trauma);

/**
 * @brief Smoothly approaches the camera toward the target and produces the
 * shaken output.
 * @param rig Active controller.
 * @param spec Target, stiffness, and time step.
 * @param out_camera Current camera with shake applied.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 */
MtResult mt_camera_rig2_step(MtCameraRig2 *rig, MtCameraFollowSpec spec,
                             MtCamera2 *out_camera);

#endif
