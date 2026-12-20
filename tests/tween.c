#include <math.h>
#include <mathot/mathot.h>
#include <stdio.h>

static int near_f(float a, float b) { return fabsf(a - b) < 1e-3F; }

int main(void) {
  /* Easing uclari 0 -> 0 ve 1 -> 1 olmali */
  for (int k = 0; k <= (int)MT_EASE_OUT_BOUNCE; ++k) {
    const float y0 = mt_ease((MtEaseInput){(MtEaseKind)k, 0.0F});
    const float y1 = mt_ease((MtEaseInput){(MtEaseKind)k, 1.0F});
    if (!near_f(y0, 0.0F) || !near_f(y1, 1.0F)) {
      fputs("tween: easing uc degerleri hatali\n", stderr);
      return 1;
    }
  }
  if (mt_ease((MtEaseInput){MT_EASE_OUT_BACK, 0.7F}) <= 1.0F) {
    fputs("tween: out_back asim bekleniyordu\n", stderr);
    return 2;
  }

  /* Tek seferlik ve ping-pong tween */
  MtTween tw = {0};
  if (mt_tween_init(
          (MtTweenSpec){10.0F, 20.0F, 1.0F, MT_EASE_LINEAR, false, false},
          &tw) != MT_SUCCESS) {
    return 3;
  }
  float v = 0.0F;
  if (mt_tween_step(&tw, 0.5F, &v) != MT_SUCCESS || !near_f(v, 15.0F) ||
      tw.finished) {
    return 4;
  }
  if (mt_tween_step(&tw, 0.6F, &v) != MT_SUCCESS || !near_f(v, 20.0F) ||
      !tw.finished) {
    return 5;
  }

  MtTween pp = {0};
  if (mt_tween_init(
          (MtTweenSpec){0.0F, 100.0F, 1.0F, MT_EASE_LINEAR, true, true}, &pp) !=
      MT_SUCCESS) {
    return 6;
  }
  if (mt_tween_step(&pp, 1.25F, &v) != MT_SUCCESS || !near_f(v, 75.0F)) {
    return 7;
  }

  /* Kamera yumusak takip ve sarsinti */
  MtCameraRig2 rig = {0};
  if (mt_camera_rig2_init((MtCamera2){{0.0F, 0.0F}, 0.0F, 40.0F}, &rig) !=
      MT_SUCCESS) {
    return 8;
  }
  if (mt_camera_rig2_shake(&rig, 0.8F) != MT_SUCCESS) {
    return 9;
  }
  MtCamera2 cam = {0};
  if (mt_camera_rig2_step(&rig, (MtCameraFollowSpec){{10.0F, 0.0F}, 5.0F, 0.1F},
                          &cam) != MT_SUCCESS) {
    return 10;
  }
  if (!(rig.base.position.x > 3.0F && rig.base.position.x < 5.0F &&
        rig.trauma < 0.8F)) {
    return 11;
  }
  return 0;
}
