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

typedef struct {
  const MtAnimEvent *events;
  size_t count;
  uint64_t total_ns;
} EventSlice;

typedef struct {
  MtAnimClip clip;
  MtAnimState prev_state;
  MtAnimState next_state;
  uint64_t delta_ns;
  uint64_t total_ns;
  EventSlice slice;
} EventCollectCtx;

typedef struct {
  uint32_t event_id;
  uint64_t offset_ns;
} EventHit;

typedef struct {
  MtAnimTransition *transition;
  MtAnimTransitionOut *out;
  bool dedup_transition;
} EventEmitCtx;

static bool events_valid(EventSlice slice) {
  if (slice.count > 0 && slice.events == NULL) {
    return false;
  }
  for (size_t i = 0; i < slice.count; ++i) {
    if (slice.events[i].time_ns > slice.total_ns) {
      return false;
    }
  }
  return true;
}

static bool event_already_fired(const MtAnimTransition *tr, uint32_t event_id) {
  for (size_t i = 0; i < tr->fired_count; ++i) {
    if (tr->fired_ids[i] == event_id) {
      return true;
    }
  }
  return false;
}

static bool emit_single_event(EventEmitCtx ctx, uint32_t event_id) {
  if (ctx.dedup_transition) {
    if (event_already_fired(ctx.transition, event_id)) {
      return true;
    }
    if (ctx.transition->fired_count >= MT_ANIM_TRANSITION_MAX_FIRED) {
      return false;
    }
    ctx.transition->fired_ids[ctx.transition->fired_count++] = event_id;
  }
  if (ctx.out->count < ctx.out->capacity) {
    ctx.out->event_ids[ctx.out->count] = event_id;
  }
  ctx.out->count++;
  return true;
}

static bool event_hits_window(const EventCollectCtx *ctx, uint64_t time_ns,
                              uint64_t *out_offset_ns) {
  const uint64_t prev_pos = clip_position_ns(ctx->clip, &ctx->prev_state);
  const uint64_t next_pos = clip_position_ns(ctx->clip, &ctx->next_state);
  const bool first_tick = ctx->prev_state.total_elapsed_ns == 0;
  if (first_tick && time_ns == 0) {
    *out_offset_ns = 0;
    return true;
  }
  if (ctx->clip.mode == MT_ANIM_ONCE) {
    if (time_ns > prev_pos && time_ns <= next_pos) {
      *out_offset_ns = time_ns - prev_pos;
      return true;
    }
    return false;
  }
  const uint64_t rem = ctx->total_ns - prev_pos;
  const uint64_t wraps =
      ctx->delta_ns >= rem ? 1 + ((ctx->delta_ns - rem) / ctx->total_ns) : 0;
  if (wraps == 0) {
    if (time_ns > prev_pos && time_ns <= next_pos) {
      *out_offset_ns = time_ns - prev_pos;
      return true;
    }
    return false;
  }
  if (wraps == 1) {
    if (time_ns > prev_pos && time_ns <= ctx->total_ns) {
      *out_offset_ns = time_ns - prev_pos;
      return true;
    }
    if (time_ns <= next_pos) {
      *out_offset_ns = rem + time_ns;
      return true;
    }
    return false;
  }
  *out_offset_ns = time_ns > prev_pos ? (time_ns - prev_pos) : (rem + time_ns);
  return true;
}

static bool collect_and_emit(const EventCollectCtx *ctx, EventEmitCtx emit) {
  if (!ctx->prev_state.playing || ctx->prev_state.finished ||
      ctx->delta_ns == 0 || ctx->slice.count == 0) {
    return true;
  }
  EventHit hits[MT_ANIM_TRANSITION_MAX_FIRED];
  size_t hit_count = 0;
  for (size_t i = 0; i < ctx->slice.count; ++i) {
    uint64_t offset = 0;
    if (!event_hits_window(ctx, ctx->slice.events[i].time_ns, &offset)) {
      continue;
    }
    if (hit_count >= MT_ANIM_TRANSITION_MAX_FIRED) {
      return false;
    }
    hits[hit_count++] = (EventHit){
        .event_id = ctx->slice.events[i].event_id,
        .offset_ns = offset,
    };
  }
  for (size_t i = 1; i < hit_count; ++i) {
    const EventHit key = hits[i];
    size_t j = i;
    while (j > 0 && hits[j - 1].offset_ns > key.offset_ns) {
      hits[j] = hits[j - 1];
      --j;
    }
    hits[j] = key;
  }
  for (size_t i = 0; i < hit_count; ++i) {
    if (!emit_single_event(emit, hits[i].event_id)) {
      return false;
    }
  }
  return true;
}

static float transition_weight(const MtAnimTransition *tr) {
  if (tr->duration_ns == 0 || tr->completed || !tr->active) {
    return 1.0F;
  }
  return (float)((double)tr->elapsed_ns / (double)tr->duration_ns);
}

MtResult mt_anim_transition_begin(MtAnimClip from_clip,
                                  const MtAnimState *from_state,
                                  MtAnimClip to_clip, uint64_t duration_ns,
                                  MtAnimTransition *out) {
  if (out == NULL || mt_anim_validate(from_clip, NULL) != MT_SUCCESS ||
      !state_matches_clip(from_clip, from_state)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  MtAnimState to_state = {0};
  if (mt_anim_init(to_clip, &to_state) != MT_SUCCESS) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  *out = (MtAnimTransition){
      .from_state = *from_state,
      .to_state = to_state,
      .duration_ns = duration_ns,
      .elapsed_ns = 0,
      .fired_count = 0,
      .active = duration_ns > 0,
      .completed = duration_ns == 0,
  };
  return MT_SUCCESS;
}

MtResult mt_anim_transition_step(MtAnimTransition *transition,
                                 MtAnimTransitionStep step,
                                 MtAnimTransitionOut *out) {
  if (transition == NULL || out == NULL ||
      transition->fired_count > MT_ANIM_TRANSITION_MAX_FIRED ||
      transition->elapsed_ns > transition->duration_ns ||
      (out->capacity > 0 && out->event_ids == NULL)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  uint64_t from_total = 0;
  uint64_t to_total = 0;
  if (mt_anim_validate(step.from_clip, &from_total) != MT_SUCCESS ||
      mt_anim_validate(step.to_clip, &to_total) != MT_SUCCESS ||
      !state_matches_clip(step.from_clip, &transition->from_state) ||
      !state_matches_clip(step.to_clip, &transition->to_state) ||
      !events_valid((EventSlice){.events = step.from_events,
                                 .count = step.from_event_count,
                                 .total_ns = from_total}) ||
      !events_valid((EventSlice){.events = step.to_events,
                                 .count = step.to_event_count,
                                 .total_ns = to_total})) {
    return MT_ERROR_INVALID_ARGUMENT;
  }

  MtAnimTransition next = *transition;
  MtAnimTransitionOut next_out = {
      .event_ids = out->event_ids,
      .capacity = out->capacity,
      .count = 0,
      .weight = transition_weight(&next),
  };
  if (step.delta_ns == 0) {
    out->count = 0;
    out->weight = next_out.weight;
    return MT_SUCCESS;
  }

  const bool was_active = next.active && !next.completed;
  if (was_active) {
    const uint64_t remaining = next.duration_ns - next.elapsed_ns;
    const uint64_t from_delta =
        step.delta_ns < remaining ? step.delta_ns : remaining;
    const MtAnimState from_prev = next.from_state;
    const MtAnimState to_prev = next.to_state;
    if (mt_anim_step(step.from_clip, &next.from_state, from_delta) !=
            MT_SUCCESS ||
        mt_anim_step(step.to_clip, &next.to_state, step.delta_ns) !=
            MT_SUCCESS) {
      return MT_ERROR_INVALID_ARGUMENT;
    }
    const EventEmitCtx emit = {
        .transition = &next,
        .out = &next_out,
        .dedup_transition = true,
    };
    const EventCollectCtx from_ctx = {
        .clip = step.from_clip,
        .prev_state = from_prev,
        .next_state = next.from_state,
        .delta_ns = from_delta,
        .total_ns = from_total,
        .slice = {.events = step.from_events,
                  .count = step.from_event_count,
                  .total_ns = from_total},
    };
    const EventCollectCtx to_ctx = {
        .clip = step.to_clip,
        .prev_state = to_prev,
        .next_state = next.to_state,
        .delta_ns = step.delta_ns,
        .total_ns = to_total,
        .slice = {.events = step.to_events,
                  .count = step.to_event_count,
                  .total_ns = to_total},
    };
    if (!collect_and_emit(&from_ctx, emit) ||
        !collect_and_emit(&to_ctx, emit)) {
      return MT_ERROR_INVALID_ARGUMENT;
    }
    if (step.delta_ns >= remaining) {
      next.elapsed_ns = next.duration_ns;
      next.active = false;
      next.completed = true;
    } else {
      next.elapsed_ns += step.delta_ns;
    }
  } else {
    const MtAnimState to_prev = next.to_state;
    if (mt_anim_step(step.to_clip, &next.to_state, step.delta_ns) !=
        MT_SUCCESS) {
      return MT_ERROR_INVALID_ARGUMENT;
    }
    const EventEmitCtx emit = {
        .transition = &next,
        .out = &next_out,
        .dedup_transition = false,
    };
    const EventCollectCtx to_ctx = {
        .clip = step.to_clip,
        .prev_state = to_prev,
        .next_state = next.to_state,
        .delta_ns = step.delta_ns,
        .total_ns = to_total,
        .slice = {.events = step.to_events,
                  .count = step.to_event_count,
                  .total_ns = to_total},
    };
    if (!collect_and_emit(&to_ctx, emit)) {
      return MT_ERROR_INVALID_ARGUMENT;
    }
  }

  next_out.weight = transition_weight(&next);
  *transition = next;
  out->count = next_out.count;
  out->weight = next_out.weight;
  return MT_SUCCESS;
}
