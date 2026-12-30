#include <mathot/mathot.h>
#include "check.h"
#include <stdint.h>

static uint64_t ms(uint64_t value) { return value * 1000000ULL; }

typedef struct {
  uint64_t total_ns;
  uint64_t step_ns;
} StepRun;

static bool states_equal(MtAnimState a, MtAnimState b) {
  return a.current == b.current && a.frame_elapsed_ns == b.frame_elapsed_ns &&
         a.total_elapsed_ns == b.total_elapsed_ns && a.playing == b.playing &&
         a.finished == b.finished;
}

static MtAnimState run_fixed_steps(MtAnimClip clip, StepRun run) {
  MtAnimState state = {0};
  CHECK(mt_anim_init(clip, &state) == MT_SUCCESS);
  uint64_t done = 0;
  while (done < run.total_ns) {
    const uint64_t remaining = run.total_ns - done;
    const uint64_t delta = remaining < run.step_ns ? remaining : run.step_ns;
    CHECK(mt_anim_step(clip, &state, delta) == MT_SUCCESS);
    done += delta;
  }
  return state;
}

static MtAnimState run_irregular_steps(MtAnimClip clip, uint64_t total_ns) {
  const uint64_t pattern[] = {
      ms(1), 16666667ULL, ms(7), 33333333ULL, ms(3), ms(29),
  };
  MtAnimState state = {0};
  CHECK(mt_anim_init(clip, &state) == MT_SUCCESS);
  uint64_t done = 0;
  size_t index = 0;
  while (done < total_ns) {
    const uint64_t remaining = total_ns - done;
    const uint64_t candidate =
        pattern[index % (sizeof(pattern) / sizeof(pattern[0]))];
    const uint64_t delta = remaining < candidate ? remaining : candidate;
    CHECK(mt_anim_step(clip, &state, delta) == MT_SUCCESS);
    done += delta;
    ++index;
  }
  return state;
}

static void check_once_and_loop_equivalence(void) {
  const MtAnimFrame frames[] = {
      {.frame_index = 10, .duration_ns = ms(100)},
      {.frame_index = 20, .duration_ns = ms(50)},
      {.frame_index = 30, .duration_ns = ms(150)},
  };
  const MtAnimClip once_clip = {
      .frames = frames, .frame_count = 3, .mode = MT_ANIM_ONCE};
  const MtAnimClip loop_clip = {
      .frames = frames, .frame_count = 3, .mode = MT_ANIM_LOOP};

  uint64_t total = 0;
  CHECK(mt_anim_validate(once_clip, &total) == MT_SUCCESS);
  CHECK(total == ms(300));

  const uint64_t step_sizes[] = {
      ms(1), ms(7), ms(10), 16666667ULL, ms(50), ms(120), ms(500),
  };
  const struct {
    uint64_t elapsed_ns;
    uint32_t once_frame;
    bool once_finished;
    uint32_t loop_frame;
  } samples[] = {
      {0, 10, false, 10},       {ms(99), 10, false, 10},
      {ms(100), 20, false, 20}, {ms(149), 20, false, 20},
      {ms(150), 30, false, 30}, {ms(299), 30, false, 30},
      {ms(300), 30, true, 10},  {ms(425), 30, true, 20},
      {ms(760), 30, true, 30},  {ms(900), 30, true, 10},
  };

  for (size_t s = 0; s < sizeof(samples) / sizeof(samples[0]); ++s) {
    const uint64_t elapsed = samples[s].elapsed_ns;
    const StepRun full_run = {.total_ns = elapsed,
                              .step_ns = elapsed > 0 ? elapsed : 1};
    const MtAnimState once_ref = run_fixed_steps(once_clip, full_run);
    const MtAnimState loop_ref = run_fixed_steps(loop_clip, full_run);

    uint32_t once_frame = 0;
    uint32_t loop_frame = 0;
    CHECK(mt_anim_current_frame(once_clip, &once_ref, &once_frame) ==
          MT_SUCCESS);
    CHECK(mt_anim_current_frame(loop_clip, &loop_ref, &loop_frame) ==
          MT_SUCCESS);
    CHECK(once_frame == samples[s].once_frame);
    CHECK(once_ref.finished == samples[s].once_finished);
    CHECK(once_ref.playing == !samples[s].once_finished);
    CHECK(loop_frame == samples[s].loop_frame);
    CHECK(!loop_ref.finished);
    CHECK(loop_ref.playing);
    CHECK(loop_ref.total_elapsed_ns == elapsed);

    for (size_t k = 0; k < sizeof(step_sizes) / sizeof(step_sizes[0]); ++k) {
      const StepRun run = {.total_ns = elapsed, .step_ns = step_sizes[k]};
      const MtAnimState once_step = run_fixed_steps(once_clip, run);
      const MtAnimState loop_step = run_fixed_steps(loop_clip, run);
      CHECK(states_equal(once_ref, once_step));
      CHECK(states_equal(loop_ref, loop_step));
    }
    CHECK(states_equal(once_ref, run_irregular_steps(once_clip, elapsed)));
    CHECK(states_equal(loop_ref, run_irregular_steps(loop_clip, elapsed)));
  }

  /* Çok büyük tek adım döngüde O(frame_count) ile doğru kareye düşmeli. */
  MtAnimState big_loop = {0};
  CHECK(mt_anim_init(loop_clip, &big_loop) == MT_SUCCESS);
  const uint64_t huge_delta = 1000000ULL * ms(300) + ms(125);
  CHECK(mt_anim_step(loop_clip, &big_loop, huge_delta) == MT_SUCCESS);
  uint32_t frame = 0;
  CHECK(mt_anim_current_frame(loop_clip, &big_loop, &frame) == MT_SUCCESS);
  CHECK(frame == 20);
  CHECK(big_loop.frame_elapsed_ns == ms(25));
  CHECK(big_loop.total_elapsed_ns == huge_delta);
}

static void check_pause_resume_restart(void) {
  const MtAnimFrame frames[] = {
      {.frame_index = 1, .duration_ns = ms(40)},
      {.frame_index = 2, .duration_ns = ms(60)},
  };
  const MtAnimClip clip = {
      .frames = frames, .frame_count = 2, .mode = MT_ANIM_ONCE};
  MtAnimState state = {0};
  CHECK(mt_anim_init(clip, &state) == MT_SUCCESS);

  CHECK(mt_anim_step(clip, &state, 0) == MT_SUCCESS);
  CHECK(state.current == 0 && state.frame_elapsed_ns == 0);

  CHECK(mt_anim_step(clip, &state, ms(30)) == MT_SUCCESS);
  CHECK(mt_anim_pause(&state) == MT_SUCCESS);
  CHECK(!state.playing);
  const MtAnimState paused = state;

  CHECK(mt_anim_step(clip, &state, ms(500)) == MT_SUCCESS);
  CHECK(states_equal(state, paused));

  CHECK(mt_anim_resume(&state) == MT_SUCCESS);
  CHECK(state.playing);
  CHECK(mt_anim_step(clip, &state, ms(20)) == MT_SUCCESS);
  CHECK(state.current == 1 && state.frame_elapsed_ns == ms(10));
  CHECK(state.total_elapsed_ns == ms(50));

  CHECK(mt_anim_step(clip, &state, ms(80)) == MT_SUCCESS);
  CHECK(state.finished && !state.playing);
  CHECK(state.current == 1 && state.frame_elapsed_ns == ms(60));
  CHECK(state.total_elapsed_ns == ms(100));

  /* Tamamlanmış tek seferlik klip resume ile tekrar oynamamalı. */
  CHECK(mt_anim_resume(&state) == MT_SUCCESS);
  CHECK(state.finished && !state.playing);

  /* Restart başa döndürüp oynatmayı yeniden açmalı. */
  CHECK(mt_anim_restart(clip, &state) == MT_SUCCESS);
  CHECK(state.current == 0 && state.frame_elapsed_ns == 0);
  CHECK(state.total_elapsed_ns == 0 && state.playing && !state.finished);
  CHECK(mt_anim_step(clip, &state, ms(40)) == MT_SUCCESS);
  uint32_t frame = 0;
  CHECK(mt_anim_current_frame(clip, &state, &frame) == MT_SUCCESS);
  CHECK(frame == 2);
}

static void check_invalid_inputs(void) {
  const MtAnimFrame zero_frame[] = {
      {.frame_index = 1, .duration_ns = ms(10)},
      {.frame_index = 2, .duration_ns = 0},
  };
  const MtAnimFrame overflow_frames[] = {
      {.frame_index = 1, .duration_ns = UINT64_MAX - 5},
      {.frame_index = 2, .duration_ns = 10},
  };
  const MtAnimFrame valid_frames[] = {
      {.frame_index = 7, .duration_ns = ms(25)},
  };
  const MtAnimClip valid_clip = {
      .frames = valid_frames, .frame_count = 1, .mode = MT_ANIM_LOOP};

  uint64_t total = 999;
  CHECK(mt_anim_validate((MtAnimClip){.frames = NULL, .frame_count = 1},
                         &total) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_anim_validate((MtAnimClip){.frames = valid_frames, .frame_count = 0},
                         &total) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_anim_validate((MtAnimClip){.frames = zero_frame, .frame_count = 2},
                         &total) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_anim_validate(
            (MtAnimClip){.frames = overflow_frames, .frame_count = 2},
            &total) == MT_ERROR_INVALID_ARGUMENT);
  MtAnimClip bad_mode = valid_clip;
  const union {
    int raw;
    MtAnimMode mode;
  } invalid_mode = {.raw = 99};
  bad_mode.mode = invalid_mode.mode;
  CHECK(mt_anim_validate(bad_mode, &total) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(total == 999);

  MtAnimState sentinel = {
      .current = 3,
      .frame_elapsed_ns = 123,
      .total_elapsed_ns = 456,
      .playing = false,
      .finished = true,
  };
  CHECK(mt_anim_init((MtAnimClip){.frames = zero_frame, .frame_count = 2},
                     &sentinel) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_anim_init(valid_clip, NULL) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_anim_restart(valid_clip, NULL) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_anim_pause(NULL) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_anim_resume(NULL) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(sentinel.current == 3 && sentinel.frame_elapsed_ns == 123 &&
        sentinel.total_elapsed_ns == 456);

  /* Uyumsuz durum belleği korunmalı ve hata dönmeli. */
  MtAnimState broken = {
      .current = 0,
      .frame_elapsed_ns = ms(25),
      .total_elapsed_ns = ms(25),
      .playing = true,
      .finished = false,
  };
  uint32_t frame = 77;
  CHECK(mt_anim_step(valid_clip, &broken, ms(5)) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_anim_current_frame(valid_clip, &broken, &frame) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(frame == 77);

  /* Toplam süre taşmasında durum korunmalı. */
  MtAnimState near_max = {0};
  CHECK(mt_anim_init(valid_clip, &near_max) == MT_SUCCESS);
  near_max.total_elapsed_ns = UINT64_MAX - 10;
  const MtAnimState before_overflow = near_max;
  CHECK(mt_anim_step(valid_clip, &near_max, 20) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(states_equal(near_max, before_overflow));
  CHECK(mt_anim_current_frame(valid_clip, &near_max, NULL) ==
        MT_ERROR_INVALID_ARGUMENT);
}

static void check_transition_single_fire_events(void) {
  const MtAnimFrame windup_frames[] = {
      {.frame_index = 1, .duration_ns = ms(150)},
      {.frame_index = 2, .duration_ns = ms(150)},
  };
  const MtAnimFrame strike_frames[] = {
      {.frame_index = 10, .duration_ns = ms(100)},
      {.frame_index = 11, .duration_ns = ms(200)},
  };
  const MtAnimClip from_clip = {
      .frames = windup_frames, .frame_count = 2, .mode = MT_ANIM_ONCE};
  const MtAnimClip to_clip = {
      .frames = strike_frames, .frame_count = 2, .mode = MT_ANIM_LOOP};
  const MtAnimEvent from_events[] = {
      {.event_id = 101U, .time_ns = ms(200)},
      {.event_id = 102U, .time_ns = ms(300)},
  };
  const MtAnimEvent to_events[] = {
      {.event_id = 101U, .time_ns = 0U},
      {.event_id = 103U, .time_ns = ms(50)},
      {.event_id = 104U, .time_ns = ms(220)},
  };

  const uint64_t step_patterns[] = {ms(1), 8333333ULL, 16666667ULL, 33333333ULL,
                                    ms(200)};
  MtAnimState ref_to_state = {0};
  bool have_ref = false;
  for (size_t p = 0; p < sizeof(step_patterns) / sizeof(step_patterns[0]);
       ++p) {
    MtAnimState from_state = {0};
    CHECK(mt_anim_init(from_clip, &from_state) == MT_SUCCESS);
    CHECK(mt_anim_step(from_clip, &from_state, ms(150)) == MT_SUCCESS);

    MtAnimTransition tr = {0};
    CHECK(mt_anim_transition_begin(from_clip, &from_state, to_clip, ms(120),
                                   &tr) == MT_SUCCESS);
    CHECK(tr.active && !tr.completed && tr.elapsed_ns == 0);

    uint32_t seen_101 = 0;
    uint32_t seen_102 = 0;
    uint32_t seen_103 = 0;
    uint32_t seen_104 = 0;
    uint64_t done = 0;
    const uint64_t total_run = ms(250);
    while (done < total_run) {
      const uint64_t rem = total_run - done;
      const uint64_t delta = rem < step_patterns[p] ? rem : step_patterns[p];
      uint32_t ids[16] = {0};
      MtAnimTransitionOut out = {.event_ids = ids, .capacity = 16};
      CHECK(mt_anim_transition_step(&tr,
                                    (MtAnimTransitionStep){
                                        .from_clip = from_clip,
                                        .from_events = from_events,
                                        .from_event_count = 2,
                                        .to_clip = to_clip,
                                        .to_events = to_events,
                                        .to_event_count = 3,
                                        .delta_ns = delta,
                                    },
                                    &out) == MT_SUCCESS);
      for (size_t i = 0; i < out.count && i < out.capacity; ++i) {
        if (ids[i] == 101U)
          ++seen_101;
        else if (ids[i] == 102U)
          ++seen_102;
        else if (ids[i] == 103U)
          ++seen_103;
        else if (ids[i] == 104U)
          ++seen_104;
      }
      done += delta;
    }
    CHECK(seen_101 == 1U);
    CHECK(seen_102 == 0U);
    CHECK(seen_103 == 1U);
    CHECK(seen_104 == 1U);
    CHECK(!tr.active && tr.completed && tr.elapsed_ns == ms(120));
    if (!have_ref) {
      ref_to_state = tr.to_state;
      have_ref = true;
    } else {
      CHECK(states_equal(ref_to_state, tr.to_state));
    }
  }

  /* Anlık geçiş (duration_ns == 0): t=0 olayı yalnız ilk adımda ateşlenir. */
  MtAnimState from_zero = {0};
  CHECK(mt_anim_init(from_clip, &from_zero) == MT_SUCCESS);
  MtAnimTransition ztr = {0};
  CHECK(mt_anim_transition_begin(from_clip, &from_zero, to_clip, 0, &ztr) ==
        MT_SUCCESS);
  CHECK(!ztr.active && ztr.completed);
  uint32_t zids[8] = {0};
  MtAnimTransitionOut zout = {.event_ids = zids, .capacity = 8};
  CHECK(mt_anim_transition_step(&ztr,
                                (MtAnimTransitionStep){
                                    .from_clip = from_clip,
                                    .to_clip = to_clip,
                                    .to_events = to_events,
                                    .to_event_count = 3,
                                    .delta_ns = ms(16),
                                },
                                &zout) == MT_SUCCESS);
  CHECK(zout.count == 1U && zids[0] == 101U && zout.weight == 1.0F);
  CHECK(mt_anim_transition_step(&ztr,
                                (MtAnimTransitionStep){
                                    .from_clip = from_clip,
                                    .to_clip = to_clip,
                                    .to_events = to_events,
                                    .to_event_count = 3,
                                    .delta_ns = ms(16),
                                },
                                &zout) == MT_SUCCESS);
  CHECK(zout.count == 0U && zout.weight == 1.0F);

  /* Geçersiz girdiler durum ve çıktıyı değiştirmemeli. */
  MtAnimTransition sentinel = ztr;
  const MtAnimEvent bad_event = {.event_id = 999U, .time_ns = ms(400)};
  uint32_t dummy[2] = {55U, 66U};
  MtAnimTransitionOut bad_out = {
      .event_ids = dummy, .capacity = 2, .count = 9, .weight = 0.25F};
  CHECK(mt_anim_transition_begin(from_clip, NULL, to_clip, ms(50), &sentinel) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_anim_transition_step(&sentinel,
                                (MtAnimTransitionStep){
                                    .from_clip = from_clip,
                                    .to_clip = to_clip,
                                    .to_events = &bad_event,
                                    .to_event_count = 1,
                                    .delta_ns = ms(10),
                                },
                                &bad_out) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(states_equal(sentinel.to_state, ztr.to_state));
  CHECK(bad_out.count == 9U && bad_out.weight == 0.25F && dummy[0] == 55U);
}

static void check_transition_bounds(void) {
  const MtAnimFrame frame = {.frame_index = 1, .duration_ns = 10};
  const MtAnimClip clip = {
      .frames = &frame, .frame_count = 1, .mode = MT_ANIM_LOOP};
  MtAnimState state = {0};
  MtAnimTransition tr = {0};
  CHECK(mt_anim_init(clip, &state) == MT_SUCCESS);
  CHECK(mt_anim_transition_begin(clip, &state, clip, 5, &tr) == MT_SUCCESS);
  const MtAnimEvent event = {.event_id = 42, .time_ns = 1};
  const MtAnimTransitionStep step = {.from_clip = clip,
                                     .to_clip = clip,
                                     .to_events = &event,
                                     .to_event_count = 1,
                                     .delta_ns = 1};
  uint32_t id = 99;
  MtAnimTransitionOut out = {
      .event_ids = &id, .capacity = 1, .count = 1, .weight = 0.5F};
  tr.fired_count = MT_ANIM_TRANSITION_MAX_FIRED + 1;
  CHECK(mt_anim_transition_step(&tr, step, &out) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(tr.elapsed_ns == 0 && states_equal(tr.to_state, state));
  CHECK(out.count == 1 && out.weight == 0.5F && id == 99);

  tr.fired_count = 0;
  tr.elapsed_ns = tr.duration_ns + 1;
  CHECK(mt_anim_transition_step(&tr, step, &out) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(tr.elapsed_ns == 6 && states_equal(tr.from_state, state));
  CHECK(out.count == 1 && out.weight == 0.5F && id == 99);

  tr.elapsed_ns = 0;
  tr.fired_count = MT_ANIM_TRANSITION_MAX_FIRED;
  tr.fired_ids[tr.fired_count - 1] = event.event_id;
  CHECK(mt_anim_transition_step(&tr, step, &out) == MT_SUCCESS);
  CHECK(tr.elapsed_ns == 1 && out.count == 0 && id == 99);
}

int main(void) {
  check_once_and_loop_equivalence();
  check_pause_resume_restart();
  check_invalid_inputs();
  check_transition_bounds();
  check_transition_single_fire_events();
  return 0;
}
