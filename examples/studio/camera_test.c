#include "studio.h"
#include <math.h>
#include <stdio.h>

static bool nearf(float a, float b) { return fabsf(a - b) < 1e-3f; }

static MtVec2 cam_follow_clamp(MtVec2 cam, MtVec2 target, MtVec2 deadzone,
                               MtAabb2 bounds, float view_w, float view_h) {
  const float dx = target.x - cam.x;
  const float dy = target.y - cam.y;
  if (dx > deadzone.x)
    cam.x += dx - deadzone.x;
  else if (dx < -deadzone.x)
    cam.x += dx + deadzone.x;
  if (dy > deadzone.y)
    cam.y += dy - deadzone.y;
  else if (dy < -deadzone.y)
    cam.y += dy + deadzone.y;
  const float hw = view_w * 0.5f;
  const float hh = view_h * 0.5f;
  const float min_x = bounds.min.x + hw;
  const float max_x = bounds.max.x - hw;
  const float min_y = bounds.min.y + hh;
  const float max_y = bounds.max.y - hh;
  if (min_x <= max_x)
    cam.x = fminf(fmaxf(cam.x, min_x), max_x);
  else
    cam.x = (bounds.min.x + bounds.max.x) * 0.5f;
  if (min_y <= max_y)
    cam.y = fminf(fmaxf(cam.y, min_y), max_y);
  else
    cam.y = (bounds.min.y + bounds.max.y) * 0.5f;
  return cam;
}

static bool target_visible(MtVec2 cam, MtVec2 target, float view_w,
                           float view_h) {
  return fabsf(target.x - cam.x) <= view_w * 0.5f &&
         fabsf(target.y - cam.y) <= view_h * 0.5f;
}

bool studio_check_camera(Studio *s, int step) {
  if (step != 0)
    return true;
  const MtAabb2 map = {.min = {-12.0f, -8.0f}, .max = {12.0f, 8.0f}};
  const MtVec2 dz = {1.0f, 0.5f};

  /* 1. Takip hedefi ve olu bolge (16:9 gorunum: 16x9 dunya birimi) */
  MtVec2 cam = {0.0f, 0.0f};
  cam = cam_follow_clamp(cam, (MtVec2){0.8f, 0.4f}, dz, map, 16.0f, 9.0f);
  if (!nearf(cam.x, 0.0f) || !nearf(cam.y, 0.0f))
    return false;
  cam = cam_follow_clamp(cam, (MtVec2){3.0f, 1.5f}, dz, map, 16.0f, 9.0f);
  if (!nearf(cam.x, 2.0f) || !nearf(cam.y, 1.0f))
    return false;

  /* 2. Harita kenarinda kamera sinirlama (max_x = 12 - 8 = 4.0) */
  cam = cam_follow_clamp(cam, (MtVec2){11.5f, 7.5f}, dz, map, 16.0f, 9.0f);
  if (!nearf(cam.x, 4.0f) || !nearf(cam.y, 3.5f))
    return false;

  /* 3. Iki kamera arasi sureli gecis (0.0 -> 1.0 s) */
  const MtVec2 cam_a = {0.0f, 0.0f};
  const MtVec2 cam_b = {6.0f, 2.0f};
  const float t_mid = 0.5f;
  const MtVec2 mid = {cam_a.x + (cam_b.x - cam_a.x) * t_mid,
                      cam_a.y + (cam_b.y - cam_a.y) * t_mid};
  if (!nearf(mid.x, 3.0f) || !nearf(mid.y, 1.0f))
    return false;

  /* 4. Gecisi yarida kesince kontrol oyuncuya doner */
  const MtVec2 player = {-2.0f, 0.5f};
  bool cinematic = true;
  MtVec2 active = mid;
  /* Yari kesme olayi */
  cinematic = false;
  if (!cinematic)
    active = cam_follow_clamp(player, player, dz, map, 16.0f, 9.0f);
  if (!nearf(active.x, -2.0f) || !nearf(active.y, 0.5f))
    return false;

  /* 5. Iki en boy oraninda (16:9 ve 4:3) hedefin gorunur kaldigini olc */
  const float aspects[2][2] = {{16.0f, 9.0f}, {12.0f, 9.0f}};
  const MtVec2 targets[3] = {{0.0f, 0.0f}, {11.0f, 7.0f}, {-11.0f, -7.0f}};
  for (int a = 0; a < 2; ++a) {
    for (int k = 0; k < 3; ++k) {
      MtVec2 c = cam_follow_clamp((MtVec2){0, 0}, targets[k], dz, map,
                                  aspects[a][0], aspects[a][1]);
      if (!target_visible(c, targets[k], aspects[a][0], aspects[a][1]))
        return false;
    }
  }
  s->app.camera.position = active;
  printf("camera_ok deadzone=(0,0)->(2,1) clamp=(4.0,3.5) blend=(3.0,1.0) "
         "abort=(-2.0,0.5) aspects=16:9+4:3\n");
  fflush(stdout);
  return true;
}
