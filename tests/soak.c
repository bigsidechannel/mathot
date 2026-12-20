#include <mathot/mathot.h>
#include "check.h"
#include <stdio.h>
#include <string.h>

enum {
  SOAK_FRAMES = 10000,
  SOAK_MAP_DIM = 16,
};

int main(void) {
  const char *save_path = "mathot_soak_test.sav";
  (void)remove(save_path);

  MtInput *input = NULL;
  CHECK(mt_input_create(10000000ULL, &input) == MT_SUCCESS);
  CHECK(mt_input_bind(input, 44, 0) == MT_SUCCESS);
  CHECK(mt_input_bind_gamepad(input, MT_PAD_SOUTH, 0) == MT_SUCCESS);
  CHECK(mt_input_bind_gamepad(input, MT_PAD_DPAD_RIGHT, 1) == MT_SUCCESS);

  static const MtAnimFrame anim_frames[3] = {
      {.frame_index = 1, .duration_ns = 50000000ULL},
      {.frame_index = 2, .duration_ns = 70000000ULL},
      {.frame_index = 3, .duration_ns = 80000000ULL},
  };
  const MtAnimClip once_clip = {
      .frames = anim_frames, .frame_count = 3, .mode = MT_ANIM_ONCE};
  const MtAnimClip loop_clip = {
      .frames = anim_frames, .frame_count = 3, .mode = MT_ANIM_LOOP};
  MtAnimState once_state = {0};
  MtAnimState loop_state = {0};
  CHECK(mt_anim_init(once_clip, &once_state) == MT_SUCCESS);
  CHECK(mt_anim_init(loop_clip, &loop_state) == MT_SUCCESS);

  const MtAabb2 obstacles[2] = {
      {.min = {-100.0f, -2.0f}, .max = {1000.0f, 0.0f}},
      {.min = {50.0f, 0.0f}, .max = {52.0f, 10.0f}},
  };
  MtBody2 body = {
      .position = {0.0f, 5.0f},
      .velocity = {2.0f, 0.0f},
      .acceleration = {0.0f, -9.8f},
      .half_extents = {0.5f, 0.5f},
  };
  MtStepper2 stepper = {0};
  CHECK(mt_stepper2_init(10000000ULL, &stepper) == MT_SUCCESS);

  uint32_t tiles[SOAK_MAP_DIM * SOAK_MAP_DIM];
  for (size_t i = 0; i < (size_t)SOAK_MAP_DIM * (size_t)SOAK_MAP_DIM; ++i)
    tiles[i] = (uint32_t)((i % 3U) + 1U);
  const MtTilemap2 map = {
      .tiles = tiles,
      .columns = SOAK_MAP_DIM,
      .rows = SOAK_MAP_DIM,
      .origin = {0.0f, 0.0f},
      .tile_size = {2.0f, 2.0f},
  };

  MtParticlePool2 *pool = NULL;
  CHECK(mt_particles2_create((MtParticleConfig){.capacity = 128, .seed = 999},
                             &pool) == MT_SUCCESS);
  const MtEmitter2 emitter = {
      .origin = {4.0f, 4.0f},
      .velocity_min = {-2.0f, 1.0f},
      .velocity_max = {2.0f, 4.0f},
      .acceleration = {0.0f, -5.0f},
      .lifetime_min_ns = 100000000ULL,
      .lifetime_max_ns = 250000000ULL,
      .size = 0.25f,
      .emit_interval_ns = 20000000ULL,
  };
  const size_t initial_bytes = mt_particles2_stats(pool).current_bytes;

  const MtUiWidget widgets[3] = {
      {.id = 1, .bounds = {0, 0, 80, 24}, .enabled = false},
      {.id = 2, .bounds = {0, 30, 80, 24}, .enabled = true},
      {.id = 3, .bounds = {0, 60, 80, 24}, .enabled = true},
  };
  MtUiFocus focus = {.focused = 0, .previous = 2, .next = 1, .confirm = 0};

  const uint64_t dt_ns = 16666667ULL;
  uint64_t elapsed_ns = 0;
  uint64_t input_steps = 0;
  uint64_t restarts = 0;
  uint64_t save_checks = 0;

  for (size_t frame = 0; frame < SOAK_FRAMES; ++frame) {
    elapsed_ns += dt_ns;
    const size_t phase = frame % 500U;
    if (phase == 0) {
      CHECK(mt_input_gamepad_connect(input, 1) == MT_SUCCESS);
      CHECK(mt_input_push_gamepad(
                input, (MtGamepadEvent){.time_ns = elapsed_ns - 1000000ULL,
                                        .device_id = 1,
                                        .button = MT_PAD_DPAD_RIGHT,
                                        .down = true}) == MT_SUCCESS);
    } else if (phase == 50) {
      CHECK(mt_input_gamepad_disconnect(
                input, (MtGamepadDisconnect){
                           .device_id = 1,
                           .time_ns = elapsed_ns - 500000ULL}) == MT_SUCCESS);
    }

    MtStep step = {0};
    while (mt_input_step(input, elapsed_ns, &step)) {
      MtUiEvent ev = {0};
      CHECK(mt_ui_focus_step(&focus, widgets, 3, &step, &ev) == MT_SUCCESS);
      CHECK(ev.focused_index == 1 || ev.focused_index == 2);
      ++input_steps;
    }

    CHECK(mt_anim_step(once_clip, &once_state, dt_ns) == MT_SUCCESS);
    if (once_state.finished) {
      CHECK(mt_anim_restart(once_clip, &once_state) == MT_SUCCESS);
      ++restarts;
    }
    CHECK(mt_anim_step(loop_clip, &loop_state, dt_ns) == MT_SUCCESS);

    CHECK(mt_body2_advance(&stepper, dt_ns, &body, obstacles, 2, NULL, NULL) ==
          MT_SUCCESS);
    CHECK(mt_particles2_step(pool, &emitter, dt_ns) == MT_SUCCESS);

    const MtCamera2 camera = {
        .position = {8.0f + (float)(frame % 100U) * 0.1f, 8.0f},
        .radians = 0.0f,
        .zoom = 16.0f,
    };
    MtTileBounds visible = {0};
    CHECK(mt_tilemap_visible_bounds(map, camera, 640, 360, &visible) ==
          MT_SUCCESS);

    if (frame > 0 && frame % 2500U == 0) {
      MtSave *save = NULL;
      CHECK(mt_save_create(&save) == MT_SUCCESS);
      CHECK(mt_save_set(save, "soak.frame",
                        (MtSaveValue){.type = MT_SAVE_INT,
                                      .integer = (int64_t)frame}) ==
            MT_SUCCESS);
      CHECK(
          mt_save_set(save, "soak.steps",
                      (MtSaveValue){.type = MT_SAVE_INT,
                                    .integer = (int64_t)stepper.step_count}) ==
          MT_SUCCESS);
      CHECK(mt_save_write_file(save, save_path) == MT_SUCCESS);
      mt_save_destroy(save);

      MtSave *loaded = NULL;
      CHECK(mt_save_read_file(save_path, &loaded) == MT_SUCCESS);
      int64_t got_frame = 0;
      CHECK(mt_save_get_int(loaded, "soak.frame", &got_frame) == MT_SUCCESS);
      CHECK(got_frame == (int64_t)frame);
      mt_save_destroy(loaded);
      ++save_checks;
    }
  }

  CHECK(input_steps == 16666);
  CHECK(stepper.step_count == 16666);
  CHECK(restarts > 500);
  CHECK(save_checks == 3);
  CHECK(mt_particles2_stats(pool).current_bytes == initial_bytes);
  CHECK(mt_particles2_stats(pool).peak_bytes == initial_bytes);

  mt_particles2_destroy(pool);
  mt_input_destroy(input);
  (void)remove(save_path);
  CHECK(mt_particles2_live_bytes() == 0);
  return 0;
}
