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

int main(void) {
  check_once_and_loop_equivalence();
  check_pause_resume_restart();
  check_invalid_inputs();
  return 0;
}
