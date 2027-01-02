#ifndef MATHOT_ANIMATION_H
#define MATHOT_ANIMATION_H

#include <mathot/log.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file animation.h
 * @brief Deterministic sprite animation timing and state transitions.
 */

/** @brief Behavior of an animation clip when it reaches its last frame. */
typedef enum {
  MT_ANIM_ONCE = 0, /**< Stops on the last frame and becomes finished. */
  MT_ANIM_LOOP = 1, /**< Wraps to the start and keeps playing. */
} MtAnimMode;

/** @brief Index and positive display duration of one animation frame. */
typedef struct {
  uint32_t frame_index; /**< Application frame or atlas index. */
  uint64_t duration_ns; /**< Positive frame duration (nanoseconds). */
} MtAnimFrame;

/** @brief Caller-owned frame array and playback mode. */
typedef struct {
  const MtAnimFrame *frames; /**< Array of at least one valid frame. */
  size_t frame_count;        /**< Positive frame count. */
  MtAnimMode mode;           /**< One-shot or looping mode. */
} MtAnimClip;

/** @brief Instantaneous time and state copy of an animation playback. */
typedef struct {
  size_t current;            /**< Index of the active frame within the clip. */
  uint64_t frame_elapsed_ns; /**< Time spent in the active frame (ns). */
  uint64_t total_elapsed_ns; /**< Total elapsed playback time (ns). */
  bool playing;              /**< Whether playback is active. */
  bool finished;             /**< Whether a one-shot clip has finished. */
} MtAnimState;

/**
 * @brief Validates the clip's frame array, mode, and total duration.
 * @param clip Valid frame array, positive durations, and valid mode.
 * @param total_duration_ns Optional total duration output (ns). May be NULL;
 * unchanged on error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on an invalid clip, zero
 * frame duration, or total duration overflow.
 */
MtResult mt_anim_validate(MtAnimClip clip, uint64_t *total_duration_ns);

/**
 * @brief Validates the clip and initializes the animation state at the first
 * frame.
 * @param clip Valid animation clip.
 * @param out Caller memory receiving the initial state on success. Unchanged
 * on error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on an invalid clip or NULL
 * output.
 */
MtResult mt_anim_init(MtAnimClip clip, MtAnimState *out);

/**
 * @brief Rewinds playback to the first frame and zero time, then restarts.
 * @param clip Valid animation clip.
 * @param state Animation state to update. Unchanged on error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on an invalid clip or NULL
 * state.
 */
MtResult mt_anim_restart(MtAnimClip clip, MtAnimState *state);

/**
 * @brief Pauses playback at the current frame and time.
 * @param state Animation state to update.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on NULL state.
 */
MtResult mt_anim_pause(MtAnimState *state);

/**
 * @brief Resumes a paused, unfinished playback from where it stopped.
 * A finished one-shot clip is restarted with mt_anim_restart.
 * @param state Animation state to update.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on NULL state.
 */
MtResult mt_anim_resume(MtAnimState *state);

/**
 * @brief Advances the animation state by the given interval in nanoseconds.
 * Splitting the same total duration into different positive intervals reaches
 * the same frame and in-frame time. A paused or finished state is unchanged.
 * @param clip Valid animation clip.
 * @param state Animation state compatible with the clip. Unchanged on error.
 * @param delta_ns Duration to advance (nanoseconds). Zero has no effect.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on an invalid clip,
 * incompatible state, or total duration overflow.
 */
MtResult mt_anim_step(MtAnimClip clip, MtAnimState *state, uint64_t delta_ns);

/** @brief Maximum number of event IDs tracked once per transition. */
enum { MT_ANIM_TRANSITION_MAX_FIRED = 32 };

/** @brief Deterministic in-clip animation event marker. */
typedef struct {
  uint32_t event_id; /**< Application-defined stable event identifier. */
  uint64_t time_ns; /**< In-clip trigger time (nanoseconds, <= total duration). */
} MtAnimEvent;

/** @brief Transition and one-shot trigger state between two animation clips. */
typedef struct {
  MtAnimState from_state; /**< Instantaneous playback state of the outgoing
                             clip. */
  MtAnimState to_state;   /**< Instantaneous playback state of the incoming
                             clip. */
  uint64_t duration_ns;   /**< Total transition (blend) duration (ns). */
  uint64_t elapsed_ns;    /**< Time elapsed in the transition (ns). */
  uint32_t fired_ids[MT_ANIM_TRANSITION_MAX_FIRED]; /**< IDs fired in this
                                                       transition. */
  size_t fired_count; /**< Number of fired IDs. */
  bool active;        /**< Whether the transition is still blending. */
  bool completed;     /**< Whether the transition finished and switched to the
                         incoming clip. */
} MtAnimTransition;

/** @brief Input bundle for mt_anim_transition_step. */
typedef struct {
  MtAnimClip from_clip;           /**< Outgoing animation clip. */
  const MtAnimEvent *from_events; /**< Outgoing clip events (may be empty). */
  size_t from_event_count;        /**< Outgoing clip event count. */
  MtAnimClip to_clip;             /**< Incoming animation clip. */
  const MtAnimEvent *to_events;   /**< Incoming clip events (may be empty). */
  size_t to_event_count;          /**< Incoming clip event count. */
  uint64_t delta_ns;              /**< Duration to advance (nanoseconds). */
} MtAnimTransitionStep;

/** @brief Output buffer and weight for mt_anim_transition_step. */
typedef struct {
  uint32_t *event_ids; /**< Caller array receiving triggered event IDs. */
  size_t capacity;     /**< Element capacity of the event_ids array. */
  size_t count;        /**< Total events triggered in this step. */
  float weight;        /**< Incoming clip blend weight [0..1]. */
} MtAnimTransitionOut;

/**
 * @brief Returns the application index of the active frame.
 * @param clip Valid animation clip.
 * @param state Animation state compatible with the clip.
 * @param out_frame_index Memory receiving the frame index on success.
 * Unchanged on error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input or
 * incompatible state.
 */
MtResult mt_anim_current_frame(MtAnimClip clip, const MtAnimState *state,
                               uint32_t *out_frame_index);

/**
 * @brief Starts a deterministic transition from the outgoing clip to the
 * incoming clip.
 * If the duration is zero, the transition is immediately completed and handed
 * over to the incoming clip.
 * @param from_clip Valid outgoing animation clip.
 * @param from_state Instantaneous state compatible with the outgoing clip.
 * @param to_clip Valid incoming animation clip.
 * @param duration_ns Blend duration (nanoseconds; 0 = instant transition).
 * @param out Caller memory receiving the transition state on success.
 * Unchanged on error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on an invalid clip,
 * incompatible state, or NULL output.
 */
MtResult mt_anim_transition_begin(MtAnimClip from_clip,
                                  const MtAnimState *from_state,
                                  MtAnimClip to_clip, uint64_t duration_ns,
                                  MtAnimTransition *out);

/**
 * @brief Advances the animation transition and returns events once per
 * transition.
 * Even when the same event ID exists in both the outgoing and incoming clip,
 * it is emitted only once during the active transition. Even if the output
 * buffer fills up, count reports the total triggered count; IDs beyond the
 * capacity are not written.
 * @param transition Transition state to update. Unchanged on error.
 * @param step Two clips, event arrays, and advance duration.
 * @param out Triggered events and [0..1] weight. Unchanged on error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input,
 * out-of-range event time, tracking limit exceeded, or duration overflow.
 */
MtResult mt_anim_transition_step(MtAnimTransition *transition,
                                 MtAnimTransitionStep step,
                                 MtAnimTransitionOut *out);

#endif
