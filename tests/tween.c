#include <math.h>
#include <mathot/mathot.h>
#include <stdio.h>

static int near_f(float a, float b) { return fabsf(a - b) < 1e-3F; }

static uint64_t ms_ns(uint64_t v) { return v * UINT64_C(1000000); }

static int check_ease_and_same_frame_sync(void) {
  /* Tum 12 easing egrisi 21 ornekte deterministik ve sonlu olmali. */
  for (int k = 0; k <= (int)MT_EASE_OUT_BOUNCE; ++k) {
    float prev = -1.0F;
    MtTween tw = {0};
    if (mt_tween_init(
            (MtTweenSpec){0.0F, 10.0F, 1.0F, (MtEaseKind)k, false, false},
            &tw) != MT_SUCCESS) {
      return 20;
    }
    for (int i = 0; i <= 20; ++i) {
      const float t = (float)i * 0.05F;
      const float y = mt_ease((MtEaseInput){(MtEaseKind)k, t});
      if (!isfinite(y)) {
        return 21;
      }
      if (k != (int)MT_EASE_OUT_BACK && (y < -1e-4F || y > 1.0001F)) {
        return 22;
      }
      if (k <= (int)MT_EASE_IN_OUT_SINE && y + 1e-4F < prev) {
        return 23;
      }
      prev = y;
      float tv = 0.0F;
      if (i > 0 && mt_tween_step(&tw, 0.05F, &tv) != MT_SUCCESS) {
        return 24;
      }
      if (i > 0 && !near_f(tv, y * 10.0F)) {
        return 25;
      }
    }
  }

  /* 07.08: Kamera sarsintisi ve parcacik patlamasi ayni karede baslamali. */
  const uint64_t step_list[] = {33333333ULL, 16666667ULL, 8333333ULL};
  const MtAnimFrame a_frames[] = {
      {.frame_index = 0, .duration_ns = ms_ns(400)}};
  const MtAnimFrame b_frames[] = {
      {.frame_index = 1, .duration_ns = ms_ns(400)}};
  const MtAnimClip from_clip = {
      .frames = a_frames, .frame_count = 1, .mode = MT_ANIM_ONCE};
  const MtAnimClip to_clip = {
      .frames = b_frames, .frame_count = 1, .mode = MT_ANIM_ONCE};
  const MtAnimEvent boom_event = {.event_id = 7U, .time_ns = ms_ns(200)};
  const MtEmitter2 em = {
      .origin = {0.0F, 0.0F},
      .velocity_min = {-1.0F, -1.0F},
      .velocity_max = {1.0F, 1.0F},
      .acceleration = {0.0F, -2.0F},
      .lifetime_min_ns = ms_ns(400),
      .lifetime_max_ns = ms_ns(500),
      .size = 0.2F,
      .emit_interval_ns = 0U,
  };

  for (size_t s = 0; s < sizeof(step_list) / sizeof(step_list[0]); ++s) {
    const uint64_t step_ns = step_list[s];
    const float dt = (float)((double)step_ns * 1e-9);
    MtAnimState from_st = {0};
    MtAnimTransition tr = {0};
    MtCameraRig2 rig = {0};
    MtParticlePool2 *pool = NULL;
    if (mt_anim_init(from_clip, &from_st) != MT_SUCCESS ||
        mt_anim_transition_begin(from_clip, &from_st, to_clip, ms_ns(100),
                                 &tr) != MT_SUCCESS ||
        mt_camera_rig2_init((MtCamera2){{0.0F, 0.0F}, 0.0F, 40.0F}, &rig) !=
            MT_SUCCESS ||
        mt_particles2_create((MtParticleConfig){.capacity = 32, .seed = 99ULL},
                             &pool) != MT_SUCCESS) {
      mt_particles2_destroy(pool);
      return 26;
    }

    int event_tick = -1;
    int cam_tick = -1;
    int pt_tick = -1;
    int fired_count = 0;
    for (int tick = 1; tick <= 35; ++tick) {
      uint32_t ids[4] = {0};
      MtAnimTransitionOut out = {.event_ids = ids, .capacity = 4};
      if (mt_anim_transition_step(&tr,
                                  (MtAnimTransitionStep){
                                      .from_clip = from_clip,
                                      .to_clip = to_clip,
                                      .to_events = &boom_event,
                                      .to_event_count = 1,
                                      .delta_ns = step_ns,
                                  },
                                  &out) != MT_SUCCESS) {
        mt_particles2_destroy(pool);
        return 27;
      }
      for (size_t i = 0; i < out.count && i < out.capacity; ++i) {
        if (ids[i] == 7U) {
          ++fired_count;
          event_tick = tick;
          if (mt_camera_rig2_shake(&rig, 0.85F) != MT_SUCCESS ||
              mt_particles2_burst(pool, em, 12, NULL) != MT_SUCCESS) {
            mt_particles2_destroy(pool);
            return 28;
          }
        }
      }
      MtCamera2 cam = {0};
      if (mt_camera_rig2_step(&rig,
                              (MtCameraFollowSpec){{0.0F, 0.0F}, 4.0F, dt},
                              &cam) != MT_SUCCESS ||
          mt_particles2_step(pool, NULL, step_ns) != MT_SUCCESS) {
        mt_particles2_destroy(pool);
        return 29;
      }
      const float shake_d = hypotf(cam.position.x - rig.base.position.x,
                                   cam.position.y - rig.base.position.y);
      const MtParticleStats ps = mt_particles2_stats(pool);
      if (cam_tick < 0 && shake_d > 0.0F) {
        cam_tick = tick;
      }
      if (pt_tick < 0 && ps.alive > 0U) {
        pt_tick = tick;
      }
      if (event_tick < 0 && (shake_d > 0.0F || ps.alive > 0U)) {
        mt_particles2_destroy(pool);
        return 30;
      }
      if (tick == event_tick && (shake_d <= 0.0F || ps.alive != 12U)) {
        mt_particles2_destroy(pool);
        return 31;
      }
    }
    mt_particles2_destroy(pool);
    if (fired_count != 1 || event_tick <= 0 || cam_tick != event_tick ||
        pt_tick != event_tick) {
      return 32;
    }
  }
  return 0;
}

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
  return check_ease_and_same_frame_sync();
}
