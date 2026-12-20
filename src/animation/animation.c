#include <mathot/animation.h>

static bool mode_valid(MtAnimMode mode) {
  return mode == MT_ANIM_ONCE || mode == MT_ANIM_LOOP;
}

static bool state_matches_clip(MtAnimClip clip, const MtAnimState *state) {
  if (state == NULL || state->current >= clip.frame_count) {
    return false;
  }
  const uint64_t limit = clip.frames[state->current].duration_ns;
  if (clip.mode == MT_ANIM_ONCE && state->finished) {
    return state->current == clip.frame_count - 1 &&
           state->frame_elapsed_ns == limit && !state->playing;
  }
  return state->frame_elapsed_ns < limit;
}

MtResult mt_anim_validate(MtAnimClip clip, uint64_t *total_duration_ns) {
  if (clip.frames == NULL || clip.frame_count == 0 || !mode_valid(clip.mode)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  uint64_t total = 0;
  for (size_t i = 0; i < clip.frame_count; ++i) {
    const uint64_t duration = clip.frames[i].duration_ns;
    if (duration == 0 || UINT64_MAX - total < duration) {
      return MT_ERROR_INVALID_ARGUMENT;
    }
    total += duration;
  }
  if (total_duration_ns != NULL) {
    *total_duration_ns = total;
  }
  return MT_SUCCESS;
}

MtResult mt_anim_init(MtAnimClip clip, MtAnimState *out) {
  if (out == NULL) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const MtResult check = mt_anim_validate(clip, NULL);
  if (check != MT_SUCCESS) {
    return check;
  }
  *out = (MtAnimState){
      .current = 0,
      .frame_elapsed_ns = 0,
      .total_elapsed_ns = 0,
      .playing = true,
      .finished = false,
  };
  return MT_SUCCESS;
}

MtResult mt_anim_restart(MtAnimClip clip, MtAnimState *state) {
  return mt_anim_init(clip, state);
}

MtResult mt_anim_pause(MtAnimState *state) {
  if (state == NULL) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  state->playing = false;
  return MT_SUCCESS;
}

MtResult mt_anim_resume(MtAnimState *state) {
  if (state == NULL) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (!state->finished) {
    state->playing = true;
  }
  return MT_SUCCESS;
}

static uint64_t clip_position_ns(MtAnimClip clip, const MtAnimState *state) {
  uint64_t position = 0;
  for (size_t i = 0; i < state->current; ++i) {
    position += clip.frames[i].duration_ns;
  }
  return position + state->frame_elapsed_ns;
}

static void locate_frame(MtAnimClip clip, uint64_t position_ns,
                         MtAnimState *state) {
  uint64_t remaining = position_ns;
  for (size_t i = 0; i < clip.frame_count; ++i) {
    const uint64_t duration = clip.frames[i].duration_ns;
    if (remaining < duration) {
      state->current = i;
      state->frame_elapsed_ns = remaining;
      return;
    }
    remaining -= duration;
  }
  state->current = clip.frame_count - 1;
  state->frame_elapsed_ns = clip.frames[clip.frame_count - 1].duration_ns;
}

MtResult mt_anim_step(MtAnimClip clip, MtAnimState *state, uint64_t delta_ns) {
  uint64_t total_duration = 0;
  const MtResult check = mt_anim_validate(clip, &total_duration);
  if (check != MT_SUCCESS || !state_matches_clip(clip, state)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (!state->playing || state->finished || delta_ns == 0) {
    return MT_SUCCESS;
  }

  const uint64_t position = clip_position_ns(clip, state);
  if (clip.mode == MT_ANIM_ONCE) {
    const uint64_t remaining_clip = total_duration - position;
    if (delta_ns >= remaining_clip) {
      state->current = clip.frame_count - 1;
      state->frame_elapsed_ns = clip.frames[state->current].duration_ns;
      state->total_elapsed_ns = total_duration;
      state->playing = false;
      state->finished = true;
      return MT_SUCCESS;
    }
    const uint64_t next_pos = position + delta_ns;
    locate_frame(clip, next_pos, state);
    state->total_elapsed_ns = next_pos;
    return MT_SUCCESS;
  }

  if (UINT64_MAX - state->total_elapsed_ns < delta_ns) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const uint64_t wrapped_delta = delta_ns % total_duration;
  uint64_t next_pos = position + wrapped_delta;
  if (next_pos >= total_duration) {
    next_pos -= total_duration;
  }
  locate_frame(clip, next_pos, state);
  state->total_elapsed_ns += delta_ns;
  return MT_SUCCESS;
}

MtResult mt_anim_current_frame(MtAnimClip clip, const MtAnimState *state,
                               uint32_t *out_frame_index) {
  if (out_frame_index == NULL) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const MtResult check = mt_anim_validate(clip, NULL);
  if (check != MT_SUCCESS || !state_matches_clip(clip, state)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  *out_frame_index = clip.frames[state->current].frame_index;
  return MT_SUCCESS;
}
