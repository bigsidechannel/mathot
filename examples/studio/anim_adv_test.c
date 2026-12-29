#include "editor_internal.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { AA_SAMPLE_COUNT = 17, AA_TOTAL_KEYS = 17 };

typedef struct {
  int track_idx;
  uint32_t time_ms;
  float value;
  StudioEaseKind ease;
} AaKeyDef;

static bool aa_add_node(Studio *s, uint64_t id, const char *name,
                        const char *asset, MtVec2 pos) {
  MtEditorNode n = {.id = id,
                    .visible = true,
                    .transform = {.translation = pos, .scale = {1.0f, 1.0f}}};
  SDL_strlcpy(n.name, name, sizeof n.name);
  SDL_strlcpy(n.asset, asset, sizeof n.asset);
  return mt_editor_scene_add(&s->app.scene, n) == MT_SUCCESS;
}

static bool aa_write_text(const char *path, const char *body) {
  FILE *fp = fopen(path, "wb");
  if (!fp)
    return false;
  const bool ok = fputs(body, fp) >= 0 && fflush(fp) == 0;
  return fclose(fp) == 0 && ok;
}

static bool aa_capture_png(Studio *s, MtEditorScene *sc, MtRect area,
                           const char *out_path) {
  const MtColor clear = {.009f, .012f, .018f, 1.0f};
  for (int attempt = 0; attempt < 8; ++attempt) {
    if (!studio_draw_scene_only(s, sc, area))
      return false;
    MtImage img = {0};
    if (mt_renderer_capture(s->renderer, clear, &img) != MT_SUCCESS) {
      mt_image_free(&img);
      return false;
    }
    if (img.rgba && img.width > 0 && img.height > 0) {
      SDL_Surface *surf = SDL_CreateSurfaceFrom((int)img.width, (int)img.height,
                                                SDL_PIXELFORMAT_RGBA32,
                                                img.rgba, (int)img.width * 4);
      const bool ok = surf && SDL_SavePNG(surf, out_path);
      SDL_DestroySurface(surf);
      mt_image_free(&img);
      return ok;
    }
    mt_image_free(&img);
    SDL_PumpEvents();
    SDL_Delay(16);
  }
  return false;
}

static const AaKeyDef kAaKeys[AA_TOTAL_KEYS] = {
    {STUDIO_PROP_POS_X, 0U, -4.0f, STUDIO_EASE_LINEAR},
    {STUDIO_PROP_POS_X, 400U, 0.0f, STUDIO_EASE_EASE_IN},
    {STUDIO_PROP_POS_X, 800U, 4.0f, STUDIO_EASE_LINEAR},
    {STUDIO_PROP_POS_Y, 0U, -2.0f, STUDIO_EASE_EASE_OUT},
    {STUDIO_PROP_POS_Y, 400U, 1.5f, STUDIO_EASE_EASE_IN_OUT},
    {STUDIO_PROP_POS_Y, 800U, -1.0f, STUDIO_EASE_LINEAR},
    {STUDIO_PROP_ROT, 0U, 0.0f, STUDIO_EASE_EASE_IN_OUT},
    {STUDIO_PROP_ROT, 800U, 1.5708f, STUDIO_EASE_LINEAR},
    {STUDIO_PROP_SCALE_X, 0U, 0.75f, STUDIO_EASE_EASE_IN},
    {STUDIO_PROP_SCALE_X, 400U, 1.50f, STUDIO_EASE_EASE_OUT},
    {STUDIO_PROP_SCALE_X, 800U, 1.00f, STUDIO_EASE_LINEAR},
    {STUDIO_PROP_SCALE_Y, 0U, 1.25f, STUDIO_EASE_STEP},
    {STUDIO_PROP_SCALE_Y, 400U, 0.85f, STUDIO_EASE_LINEAR},
    {STUDIO_PROP_SCALE_Y, 800U, 1.10f, STUDIO_EASE_LINEAR},
    {STUDIO_PROP_VISIBLE, 0U, 1.0f, STUDIO_EASE_STEP},
    {STUDIO_PROP_VISIBLE, 600U, 0.0f, STUDIO_EASE_STEP},
    {STUDIO_PROP_VISIBLE, 700U, 1.0f, STUDIO_EASE_STEP},
};

static bool aa_build(Studio *s, const char *proj_dir, const char *curves_path) {
  if (!studio_new_project(s, proj_dir, "AnimIleri"))
    return false;
  s->app.scene.count = 0;
  s->studio_rule_count = 0;
  s->tiles = (TileSnap){0};
  studio_timeline_bank_clear(&s->timeline_bank);
  SDL_memset(&s->anim_events, 0, sizeof s->anim_events);
  studio_particles_clear(&s->particle_bank);
  studio_fsm_clear(&s->fsm_bank);
  studio_camera2d_init(&s->camera2d);

  if (!aa_add_node(s, 10U, "Hero", "sprites/player.png",
                   (MtVec2){-4.0f, -2.0f}) ||
      !aa_add_node(s, 20U, "Target", "sprites/goal.png",
                   (MtVec2){3.0f, 0.0f}) ||
      !aa_add_node(s, 30U, "Marker", "sprites/box.png",
                   (MtVec2){-3.0f, 1.5f})) {
    return false;
  }

  StudioNodeTimeline *nt =
      studio_timeline_bank_get_or_add(&s->timeline_bank, 10U);
  if (!nt)
    return false;
  nt->duration_ms = 800U;
  nt->loop = false;
  for (int i = 0; i < AA_TOTAL_KEYS; ++i) {
    const AaKeyDef *k = &kAaKeys[i];
    if (studio_timeline_track_set_key(&nt->tracks[k->track_idx], k->time_ms,
                                      k->value, k->ease) < 0)
      return false;
  }

  StudioParticleEmitter em = studio_particle_preset(STUDIO_PARTICLE_EXPLOSION);
  em.node_id = 10U;
  em.rate = 0.0f;
  em.looping = false;
  em.enabled = true;
  em.lifetime = 0.8f;
  em.size_start = 0.45f;
  em.size_end = 0.15f;
  em.color_start_hex = 0xFFFF66U;
  em.color_end_hex = 0xFF4400U;
  if (studio_particles_add_emitter(&s->particle_bank, em) != 0)
    return false;

  s->camera2d.follow_node_id = 0U;
  s->camera2d.pos = (MtVec2){0.0f, 0.0f};
  s->camera2d.zoom = 1.0f;

  if (studio_fsm_get_or_add(&s->fsm_bank, 10U, "Idle") < 0 ||
      !studio_fsm_add_transition(&s->fsm_bank, 10U, "Idle", "Impact",
                                 "Burst") ||
      !studio_fsm_add_transition(&s->fsm_bank, 10U, "Burst", "End", "Done")) {
    return false;
  }

  /* Ayni anda iki kez tanimlanan Impact olayi yalniz bir kez ateslenmeli. */
  if (!studio_anim_events_add(&s->anim_events, 200U, "Impact",
                              "shake=0.85,burst=0:12") ||
      !studio_anim_events_add(&s->anim_events, 200U, "Impact",
                              "shake=0.85,burst=0:12") ||
      !studio_anim_events_add(&s->anim_events, 600U, "End", "auto")) {
    return false;
  }

  FILE *cf = fopen(curves_path, "wb");
  if (!cf)
    return false;
  bool cok = true;
  for (int p = 0; cok && p < STUDIO_PROP_COUNT; ++p) {
    for (int i = 0; cok && i < AA_SAMPLE_COUNT; ++i) {
      const uint32_t t_ms = (uint32_t)(i * 50);
      float val = 0.0f;
      if (!studio_timeline_eval_track(&nt->tracks[p], (StudioTrackProp)p, t_ms,
                                      &val) ||
          fprintf(cf, "%d %u %.6f\n", p, (unsigned)t_ms, (double)val) < 0) {
        cok = false;
      }
    }
  }
  if (cok && fflush(cf) != 0)
    cok = false;
  if (fclose(cf) != 0 || !cok)
    return false;

  if (!studio_dirty(s) || !editor_save_current(s) || studio_dirty(s)) {
    fprintf(stderr, "anim_adv build save failed\n");
    return false;
  }
  printf("ANIM_ADV_BUILD_OK keys=%d curves=5 events=3 samples=%d\n",
         AA_TOTAL_KEYS, STUDIO_PROP_COUNT * AA_SAMPLE_COUNT);
  fflush(stdout);
  return true;
}

static bool aa_verify_curves_and_bad(const Studio *s, const char *proj_dir,
                                     const char *curves_path,
                                     float *out_max_err) {
  const StudioNodeTimeline *nt =
      studio_timeline_bank_find_const(&s->timeline_bank, 10U);
  if (!nt || nt->duration_ms != 800U || nt->loop || s->anim_events.count != 3) {
    fprintf(stderr, "anim_adv reload timeline mismatch\n");
    return false;
  }

  /* Tum 17 anahtar karenin deger ve egrisi korunmali. */
  for (int i = 0; i < AA_TOTAL_KEYS; ++i) {
    const AaKeyDef *k = &kAaKeys[i];
    const StudioKeyTrack *tr = &nt->tracks[k->track_idx];
    bool matched = false;
    for (int j = 0; j < tr->count; ++j) {
      if (tr->keys[j].time_ms == k->time_ms && tr->keys[j].ease == k->ease &&
          fabsf(tr->keys[j].value - k->value) <= 1e-4f) {
        matched = true;
        break;
      }
    }
    if (!matched) {
      fprintf(stderr, "anim_adv key mismatch idx=%d\n", i);
      return false;
    }
  }

  FILE *cf = fopen(curves_path, "rb");
  if (!cf)
    return false;
  float max_err = 0.0f;
  int seen = 0;
  int prop = -1;
  unsigned t_ms = 0;
  float ref_val = 0.0f;
  while (fscanf(cf, "%d %u %f", &prop, &t_ms, &ref_val) == 3) {
    if (prop < 0 || prop >= STUDIO_PROP_COUNT) {
      fclose(cf);
      return false;
    }
    float got = 0.0f;
    if (!studio_timeline_eval_track(&nt->tracks[prop], (StudioTrackProp)prop,
                                    (uint32_t)t_ms, &got)) {
      fclose(cf);
      return false;
    }
    const float err = fabsf(got - ref_val);
    if (err > max_err)
      max_err = err;
    if (err > 1e-4f) {
      fprintf(stderr, "anim_adv curve drift p=%d t=%u ref=%.6f got=%.6f\n",
              prop, t_ms, (double)ref_val, (double)got);
      fclose(cf);
      return false;
    }
    ++seen;
  }
  fclose(cf);
  if (seen != STUDIO_PROP_COUNT * AA_SAMPLE_COUNT)
    return false;

  /* Bozuk/eski .timeline surumleri mevcut bankayi degistirmeden reddedilmeli.
   */
  static const char *const kBadPayloads[] = {
      "mathot-timeline-v2\nitems=0\n",
      "mathot-timeline-v1\nitems=1\nnode|10|800|0\nkey|0|0|1.0|9\n",
      "mathot-timeline-v1\nitems=1\nnode|10|800|0\nkey|0|0|1.0|0junk\n",
      "mathot-timeline-v1\nitems=2\nnode|10|800|0\nnode|10|400|1\n",
  };
  char bad_scene[1080];
  char bad_tl[1100];
  if (SDL_snprintf(bad_scene, sizeof bad_scene, "%s/_bad_anim.mtscene",
                   proj_dir) >= (int)sizeof bad_scene ||
      SDL_snprintf(bad_tl, sizeof bad_tl, "%s.timeline", bad_scene) >=
          (int)sizeof bad_tl) {
    return false;
  }
  for (size_t i = 0; i < SDL_arraysize(kBadPayloads); ++i) {
    if (!aa_write_text(bad_tl, kBadPayloads[i]))
      return false;
    StudioTimelineBank keep = {0};
    StudioNodeTimeline *kn = studio_timeline_bank_get_or_add(&keep, 99U);
    const bool rejected =
        kn != NULL && studio_timeline_load_full(&keep, NULL, bad_scene) == -1 &&
        keep.count == 1 && keep.items[0].node_id == 99U;
    studio_timeline_bank_free(&keep);
    (void)SDL_RemovePath(bad_tl);
    if (!rejected) {
      fprintf(stderr, "anim_adv bad payload not rejected idx=%zu\n", i);
      return false;
    }
  }
  *out_max_err = max_err;
  return true;
}

static bool aa_verify_core_transition(void) {
  const MtAnimFrame a_frames[] = {
      {.frame_index = 1, .duration_ns = UINT64_C(300000000)}};
  const MtAnimFrame b_frames[] = {
      {.frame_index = 2, .duration_ns = UINT64_C(300000000)}};
  const MtAnimClip from_c = {
      .frames = a_frames, .frame_count = 1, .mode = MT_ANIM_ONCE};
  const MtAnimClip to_c = {
      .frames = b_frames, .frame_count = 1, .mode = MT_ANIM_LOOP};
  const MtAnimEvent fev = {.event_id = 42U, .time_ns = UINT64_C(180000000)};
  const MtAnimEvent tev = {.event_id = 42U, .time_ns = 0U};
  const uint64_t steps[] = {33333333ULL, 16666667ULL, 8333333ULL};
  for (size_t s = 0; s < SDL_arraysize(steps); ++s) {
    MtAnimState fs = {0};
    MtAnimTransition tr = {0};
    if (mt_anim_init(from_c, &fs) != MT_SUCCESS ||
        mt_anim_step(from_c, &fs, UINT64_C(140000000)) != MT_SUCCESS ||
        mt_anim_transition_begin(from_c, &fs, to_c, UINT64_C(120000000), &tr) !=
            MT_SUCCESS) {
      return false;
    }
    int fired = 0;
    uint64_t elapsed = 0;
    while (elapsed < UINT64_C(200000000)) {
      uint32_t ids[4] = {0};
      MtAnimTransitionOut out = {.event_ids = ids, .capacity = 4};
      if (mt_anim_transition_step(&tr,
                                  (MtAnimTransitionStep){
                                      .from_clip = from_c,
                                      .from_events = &fev,
                                      .from_event_count = 1,
                                      .to_clip = to_c,
                                      .to_events = &tev,
                                      .to_event_count = 1,
                                      .delta_ns = steps[s],
                                  },
                                  &out) != MT_SUCCESS) {
        return false;
      }
      for (size_t k = 0; k < out.count && k < out.capacity; ++k) {
        if (ids[k] == 42U)
          ++fired;
      }
      elapsed += steps[s];
    }
    if (fired != 1)
      return false;
  }
  return true;
}

static bool aa_reopen(Studio *s, const char *proj_dir, const char *curves_path,
                      const char *out_prefix) {
  float max_err = 0.0f;
  if (!aa_verify_curves_and_bad(s, proj_dir, curves_path, &max_err))
    return false;
  printf("ANIM_ADV_CURVES_OK samples=%d eases=5 max_err=%.6f bad_rejected=1\n",
         STUDIO_PROP_COUNT * AA_SAMPLE_COUNT, (double)max_err);

  if (!aa_verify_core_transition()) {
    fprintf(stderr, "anim_adv core transition failed\n");
    return false;
  }

  /* Yeniden acilan kamera ayarlari player ile birebir ayni olmali. */
  s->home_zoom = 40.0f;
  s->app.camera = (MtCamera2){.zoom = 40.0f};
  s->live_debugger.show_nav_grid = false;
  s->live_debugger.show_camera_bounds = false;
  s->show_colliders = false;
  if (!studio_runtime_start_play(s))
    return false;

  const MtRect area = {0.0f, 0.0f, 640.0f, 360.0f};
  char path[1152];
  float f12_shake_px = 0.0f;
  for (int f = 1; f <= 48; ++f) {
    if (!studio_project_advance(s, STUDIO_TICK_NS, 0, 0))
      return false;
    const char *fsm = studio_fsm_state(&s->fsm_bank, 10U);
    if (f <= 11) {
      if (s->anim_events_fired_total != 0U || s->cam_shake_start_frame != 0U ||
          s->particle_burst_start_frame != 0U ||
          s->particle_bank.active_count != 0 ||
          fabsf(s->camera2d.shake_offset.x) > 0.0f ||
          fabsf(s->camera2d.shake_offset.y) > 0.0f || !fsm ||
          SDL_strcmp(fsm, "Idle") != 0) {
        fprintf(stderr, "anim_adv early trigger at frame=%d\n", f);
        return false;
      }
      if (f == 11) {
        SDL_snprintf(path, sizeof path, "%s_ed_f11.state", out_prefix);
        if (!studio_write_runtime_state(s, 11, path))
          return false;
        SDL_snprintf(path, sizeof path, "%s_ed_f11.png", out_prefix);
        if (!aa_capture_png(s, &s->app.preview.runtime, area, path))
          return false;
      }
    } else if (f == 12) {
      f12_shake_px =
          hypotf(s->camera2d.shake_offset.x, s->camera2d.shake_offset.y) *
          40.0f;
      if (s->anim_events_fired_total != 1U ||
          s->anim_event_first_frame != 12U || s->cam_shake_start_frame != 12U ||
          s->particle_burst_start_frame != 12U ||
          s->particle_bank.active_count != 12 || f12_shake_px <= 0.5f || !fsm ||
          SDL_strcmp(fsm, "Burst") != 0) {
        fprintf(stderr,
                "anim_adv frame12 mismatch fired=%u ev=%u cam=%u pt=%u "
                "cnt=%d shake_px=%.3f fsm=%s\n",
                s->anim_events_fired_total, s->anim_event_first_frame,
                s->cam_shake_start_frame, s->particle_burst_start_frame,
                s->particle_bank.active_count, (double)f12_shake_px,
                fsm ? fsm : "(null)");
        return false;
      }
      SDL_snprintf(path, sizeof path, "%s_ed_f12.state", out_prefix);
      if (!studio_write_runtime_state(s, 12, path))
        return false;
      SDL_snprintf(path, sizeof path, "%s_ed_f12.png", out_prefix);
      if (!aa_capture_png(s, &s->app.preview.runtime, area, path))
        return false;
    } else if (f == 36) {
      if (s->anim_events_fired_total != 2U || !fsm ||
          SDL_strcmp(fsm, "Done") != 0) {
        fprintf(stderr, "anim_adv frame36 mismatch fired=%u fsm=%s\n",
                s->anim_events_fired_total, fsm ? fsm : "(null)");
        return false;
      }
    } else if (f == 48) {
      if (s->anim_events_fired_total != 2U || !fsm ||
          SDL_strcmp(fsm, "Done") != 0) {
        fprintf(stderr, "anim_adv frame48 mismatch fired=%u fsm=%s\n",
                s->anim_events_fired_total, fsm ? fsm : "(null)");
        return false;
      }
      SDL_snprintf(path, sizeof path, "%s_ed_f48.state", out_prefix);
      if (!studio_write_runtime_state(s, 48, path))
        return false;
      SDL_snprintf(path, sizeof path, "%s_ed_f48.png", out_prefix);
      if (!aa_capture_png(s, &s->app.preview.runtime, area, path))
        return false;
    }
  }

  printf("ANIM_ADV_SYNC_OK fired=%u ev_frame=%u cam_frame=%u pt_frame=%u "
         "frame_delta=%u particles=12 shake_px=%.2f fsm_final=Done "
         "trans_once=1\n",
         s->anim_events_fired_total, s->anim_event_first_frame,
         s->cam_shake_start_frame, s->particle_burst_start_frame,
         s->cam_shake_start_frame - s->particle_burst_start_frame,
         (double)f12_shake_px);
  fflush(stdout);
  return true;
}

bool studio_check_anim_adv(Studio *s, bool reopen, char **args) {
  if (!s || !args || !args[0] || !args[1])
    return false;
  if (!reopen)
    return aa_build(s, args[0], args[1]);
  if (!args[2])
    return false;
  return aa_reopen(s, args[0], args[1], args[2]);
}
