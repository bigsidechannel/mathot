#include <assert.h>
#include <math.h>
#include <mathot/runtime2d.h>

static bool near_f(float a, float b, float eps) { return fabsf(a - b) <= eps; }

int main(void) {
  MtCamera2D cam;
  assert(mt_camera2d_init(&cam, (MtVec2){800.0f, 600.0f}) == MT_SUCCESS);
  assert(mt_camera2d_set_bounds(&cam, (MtVec2){0.0f, 0.0f},
                                (MtVec2){2000.0f, 1200.0f}) == MT_SUCCESS);
  cam.target = (MtVec2){100.0f, 100.0f};
  cam.follow_speed = 0.0f;
  assert(mt_camera2d_update(&cam, 0.016f) == MT_SUCCESS);
  /* Clamped to bounds_min + viewport/2 = (400, 300). */
  assert(near_f(cam.position.x, 400.0f, 0.01f));
  assert(near_f(cam.position.y, 300.0f, 0.01f));

  /* Trauma shake and round-trip world <-> screen conversion. */
  assert(mt_camera2d_add_trauma(&cam, 0.8f) == MT_SUCCESS);
  assert(mt_camera2d_update(&cam, 0.016f) == MT_SUCCESS);
  const MtVec2 world_pt = {512.0f, 340.0f};
  const MtVec2 scr = mt_camera2d_world_to_screen(&cam, world_pt);
  const MtVec2 back = mt_camera2d_screen_to_world(&cam, scr);
  assert(near_f(back.x, world_pt.x, 0.01f));
  assert(near_f(back.y, world_pt.y, 0.01f));

  /* Fade transition. */
  MtFade2D fade = {0};
  assert(mt_fade2d_start(&fade, true, 0.5f) == MT_SUCCESS);
  assert(mt_fade2d_update(&fade, 0.25f) == true);
  assert(near_f(fade.alpha, 0.5f, 0.01f));
  assert(mt_fade2d_update(&fade, 0.30f) == false);
  assert(near_f(fade.alpha, 1.0f, 0.01f));

  /* Cooldowns. */
  MtCooldownBank2D cd = {0};
  assert(mt_cooldown2d_ready(&cd, 0));
  assert(mt_cooldown2d_trigger(&cd, 0, 1.0f) == MT_SUCCESS);
  assert(!mt_cooldown2d_ready(&cd, 0));
  mt_cooldown2d_update(&cd, 0.5f);
  assert(near_f(mt_cooldown2d_ratio(&cd, 0), 0.5f, 0.01f));
  mt_cooldown2d_update(&cd, 0.6f);
  assert(mt_cooldown2d_ready(&cd, 0));

  /* Fixed loop accumulator. */
  MtFixedLoop2D loop = {0};
  assert(mt_fixed_loop2d_init(&loop, 1.0 / 60.0, 0.1) == MT_SUCCESS);
  size_t steps = 0;
  assert(mt_fixed_loop2d_begin(&loop, 0.05, &steps) == MT_SUCCESS);
  assert(steps == 3);
  assert(loop.ticks == 3);
  assert(loop.alpha >= 0.0f && loop.alpha < 1.0f);
  return 0;
}
