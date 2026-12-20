#include <mathot/mathot.h>
#include "check.h"
#include <math.h>
#include <float.h>

static bool near_point(MtVec2 a, MtVec2 b) {
  return fabsf(a.x - b.x) < 1e-5f && fabsf(a.y - b.y) < 1e-5f;
}

static void check_camera(void) {
  const MtCamera2 camera = {{10, -3}, 1.57079632679f, 2};
  const MtVec2 point = {13, 1};
  MtVec2 pixel, world;
  CHECK(mt_camera2_world_to_screen(camera, 321, 181, point, &pixel) ==
        MT_SUCCESS);
  CHECK(near_point(pixel, (MtVec2){168.5f, 96.5f}));
  CHECK(mt_camera2_screen_to_world(camera, 321, 181, pixel, &world) ==
        MT_SUCCESS);
  CHECK(near_point(world, point));
  MtCamera2 c = {.zoom = 0.5f};
  CHECK(mt_camera2_screen_to_world(c, 100, 200, (MtVec2){-10, 220}, &world) ==
        MT_SUCCESS);
  CHECK(near_point(world, (MtVec2){-120, -240}));
  CHECK(mt_camera2_world_to_screen(c, 100, 200, world, &pixel) == MT_SUCCESS);
  CHECK(near_point(pixel, (MtVec2){-10, 220}));
  MtVec2 result = {42, 17};
  CHECK(mt_camera2_world_to_screen(c, 0, 1, point, &result) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_camera2_screen_to_world(c, 1, 0, point, &result) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_camera2_world_to_screen(c, 1, 1, point, NULL) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_camera2_screen_to_world(c, 1, 1, (MtVec2){NAN, 0}, &result) ==
        MT_ERROR_INVALID_ARGUMENT);
  const float invalid[] = {0, -1, NAN, INFINITY};
  for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); ++i) {
    c.zoom = invalid[i];
    CHECK(mt_camera2_screen_to_world(c, 1, 1, point, &result) ==
          MT_ERROR_INVALID_ARGUMENT);
    CHECK(mt_camera2_world_to_screen(c, 1, 1, point, &result) ==
          MT_ERROR_INVALID_ARGUMENT);
  }
  c.zoom = FLT_MAX;
  CHECK(mt_camera2_world_to_screen(c, 1, 1, point, &result) ==
        MT_ERROR_INVALID_ARGUMENT);
  c.zoom = FLT_MIN;
  CHECK(mt_camera2_screen_to_world(c, 1, 1, point, &result) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(near_point(result, (MtVec2){42, 17}));
}

int main(void) {
  check_camera();
  MtTransform2 t = mt_transform2_identity();
  const MtVec2 p = {3, 4};
  CHECK(near_point(mt_transform2_point(t, p), p));
  t.translation = (MtVec2){2, -7};
  CHECK(near_point(mt_transform2_point(t, p), (MtVec2){5, -3}));
  CHECK(near_point(mt_vec2_sub(mt_transform2_point(t, p), t.translation), p));
  t.radians = 1.57079632679f;
  CHECK(near_point(mt_transform2_point(t, p), (MtVec2){-2, -4}));
  t.scale = (MtVec2){2, -3};
  CHECK(near_point(mt_transform2_point(t, p), (MtVec2){14, -1}));
  MtVec2 unit;
  CHECK(mt_vec2_normalize(p, &unit) == MT_SUCCESS);
  CHECK(near_point(unit, (MtVec2){0.6f, 0.8f}));
  CHECK(mt_vec2_normalize((MtVec2){0}, &unit) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_vec2_normalize((MtVec2){INFINITY, 1}, &unit) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_vec2_normalize((MtVec2){NAN, 1}, &unit) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_vec2_normalize(p, NULL) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(near_point(unit, (MtVec2){0.6f, 0.8f}));
  CHECK(mt_vec2_normalize((MtVec2){FLT_MAX, FLT_MAX}, &unit) == MT_SUCCESS);
  CHECK(near_point(unit, (MtVec2){0.70710678f, 0.70710678f}));
  CHECK(mt_vec2_normalize((MtVec2){FLT_MIN, 0}, &unit) == MT_SUCCESS);
  CHECK(near_point(unit, (MtVec2){1, 0}));
  return 0;
}
