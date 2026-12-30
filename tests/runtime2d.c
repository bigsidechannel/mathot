#include <assert.h>
#include <math.h>
#include <mathot/runtime2d.h>

static bool near_f(float a, float b, float eps) { return fabsf(a - b) <= eps; }

static void test_camera2d(void) {
  MtCamera2D cam;
  assert(mt_camera2d_init(NULL, (MtVec2){800.0f, 600.0f}) ==
         MT_ERROR_INVALID_ARGUMENT);
  assert(mt_camera2d_init(&cam, (MtVec2){0.0f, 600.0f}) ==
         MT_ERROR_INVALID_ARGUMENT);
  assert(mt_camera2d_init(&cam, (MtVec2){NAN, 600.0f}) ==
         MT_ERROR_INVALID_ARGUMENT);
  assert(mt_camera2d_init(&cam, (MtVec2){800.0f, 600.0f}) == MT_SUCCESS);
  assert(mt_camera2d_set_bounds(&cam, (MtVec2){10.0f, 0.0f},
                                (MtVec2){5.0f, 100.0f}) ==
         MT_ERROR_INVALID_ARGUMENT);
  assert(mt_camera2d_set_bounds(&cam, (MtVec2){0.0f, 0.0f},
                                (MtVec2){2000.0f, 1200.0f}) == MT_SUCCESS);
  cam.target = (MtVec2){100.0f, 100.0f};
  cam.follow_speed = 0.0f;
  assert(mt_camera2d_update(&cam, 0.016f) == MT_SUCCESS);
  /* Clamped to bounds_min + viewport/2 = (400, 300). */
  assert(near_f(cam.position.x, 400.0f, 0.01f));
  assert(near_f(cam.position.y, 300.0f, 0.01f));

  /* Smooth exponential follow moves part-way toward target. */
  cam.follow_speed = 10.0f;
  cam.target = (MtVec2){1000.0f, 600.0f};
  assert(mt_camera2d_update(&cam, 0.05f) == MT_SUCCESS);
  assert(cam.position.x > 400.0f && cam.position.x < 1000.0f);
  assert(cam.position.y > 300.0f && cam.position.y < 600.0f);

  /* Bounds smaller than viewport center the camera in the world. */
  assert(mt_camera2d_set_bounds(&cam, (MtVec2){100.0f, 50.0f},
                                (MtVec2){300.0f, 150.0f}) == MT_SUCCESS);
  assert(mt_camera2d_update(&cam, 0.016f) == MT_SUCCESS);
  assert(near_f(cam.position.x, 200.0f, 0.01f));
  assert(near_f(cam.position.y, 100.0f, 0.01f));

  /* Trauma shake, zoom != 1.0, and round-trip world <-> screen conversion. */
  cam.zoom = 2.0f;
  assert(mt_camera2d_add_trauma(&cam, -0.1f) == MT_ERROR_INVALID_ARGUMENT);
  assert(mt_camera2d_add_trauma(&cam, 0.8f) == MT_SUCCESS);
  assert(mt_camera2d_update(&cam, 0.016f) == MT_SUCCESS);
  const MtVec2 world_pt = {512.0f, 340.0f};
  const MtVec2 scr = mt_camera2d_world_to_screen(&cam, world_pt);
  const MtVec2 back = mt_camera2d_screen_to_world(&cam, scr);
  assert(near_f(back.x, world_pt.x, 0.01f));
  assert(near_f(back.y, world_pt.y, 0.01f));

  /* Trauma decays to zero and clears shake offset. */
  assert(mt_camera2d_update(&cam, 2.0f) == MT_SUCCESS);
  assert(mt_camera2d_update(&cam, 0.016f) == MT_SUCCESS);
  assert(near_f(cam.trauma, 0.0f, 0.0001f));
  assert(near_f(cam.shake_offset.x, 0.0f, 0.0001f));
  assert(near_f(cam.shake_offset.y, 0.0f, 0.0001f));

  /* Invalid update / NaN zoom guards. */
  assert(mt_camera2d_update(&cam, -0.01f) == MT_ERROR_INVALID_ARGUMENT);
  cam.zoom = NAN;
  assert(mt_camera2d_update(&cam, 0.016f) == MT_ERROR_INVALID_ARGUMENT);
  const MtVec2 zero_s = mt_camera2d_world_to_screen(&cam, world_pt);
  const MtVec2 zero_w = mt_camera2d_screen_to_world(&cam, scr);
  assert(zero_s.x == 0.0f && zero_s.y == 0.0f);
  assert(zero_w.x == 0.0f && zero_w.y == 0.0f);
}

static void test_fade_cooldown_and_loop(void) {
  /* Fade-out and fade-in transitions. */
  MtFade2D fade = {0};
  assert(mt_fade2d_start(&fade, true, 0.0f) == MT_ERROR_INVALID_ARGUMENT);
  assert(mt_fade2d_start(&fade, true, 0.5f) == MT_SUCCESS);
  assert(mt_fade2d_update(&fade, 0.25f) == true);
  assert(near_f(fade.alpha, 0.5f, 0.01f));
  assert(mt_fade2d_update(&fade, 0.30f) == false);
  assert(near_f(fade.alpha, 1.0f, 0.01f));
  assert(mt_fade2d_start(&fade, false, 0.4f) == MT_SUCCESS);
  assert(near_f(fade.alpha, 1.0f, 0.01f));
  assert(mt_fade2d_update(&fade, 0.2f) == true);
  assert(near_f(fade.alpha, 0.5f, 0.01f));
  assert(mt_fade2d_update(&fade, 0.25f) == false);
  assert(near_f(fade.alpha, 0.0f, 0.01f));

  /* Cooldowns including bounds checks. */
  MtCooldownBank2D cd = {0};
  assert(mt_cooldown2d_ready(&cd, 0));
  assert(!mt_cooldown2d_ready(&cd, MT_COOLDOWN_MAX));
  assert(mt_cooldown2d_ratio(&cd, MT_COOLDOWN_MAX) == 0.0f);
  assert(mt_cooldown2d_trigger(&cd, MT_COOLDOWN_MAX, 1.0f) ==
         MT_ERROR_INVALID_ARGUMENT);
  assert(mt_cooldown2d_trigger(&cd, 0, -1.0f) == MT_ERROR_INVALID_ARGUMENT);
  assert(mt_cooldown2d_trigger(&cd, 0, 1.0f) == MT_SUCCESS);
  assert(!mt_cooldown2d_ready(&cd, 0));
  mt_cooldown2d_update(&cd, 0.5f);
  assert(near_f(mt_cooldown2d_ratio(&cd, 0), 0.5f, 0.01f));
  mt_cooldown2d_update(&cd, 0.6f);
  assert(mt_cooldown2d_ready(&cd, 0));

  /* Fixed loop accumulator + clamping + invalid guards. */
  MtFixedLoop2D loop = {0};
  assert(mt_fixed_loop2d_init(&loop, 0.0, 0.1) == MT_ERROR_INVALID_ARGUMENT);
  assert(mt_fixed_loop2d_init(&loop, 0.05, 0.01) == MT_ERROR_INVALID_ARGUMENT);
  assert(mt_fixed_loop2d_init(&loop, 1.0 / 60.0, 0.1) == MT_SUCCESS);
  size_t steps = 0;
  assert(mt_fixed_loop2d_begin(&loop, -0.01, &steps) ==
         MT_ERROR_INVALID_ARGUMENT);
  assert(mt_fixed_loop2d_begin(&loop, NAN, &steps) ==
         MT_ERROR_INVALID_ARGUMENT);
  assert(mt_fixed_loop2d_begin(&loop, 0.05, &steps) == MT_SUCCESS);
  assert(steps == 3);
  assert(loop.ticks == 3);
  assert(loop.alpha >= 0.0f && loop.alpha < 1.0f);
  /* Large frame spike is clamped to max_frame_dt (0.1s -> 6 ticks). */
  assert(mt_fixed_loop2d_begin(&loop, 5.0, &steps) == MT_SUCCESS);
  assert(steps == 6);
  assert(loop.ticks == 9);
  assert(loop.alpha >= 0.0f && loop.alpha < 1.0f);
}

int main(void) {
  test_camera2d();
  test_fade_cooldown_and_loop();
  return 0;
}
