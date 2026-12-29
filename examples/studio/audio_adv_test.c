#include "editor_internal.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool aud_add_node(Studio *s, uint64_t id, const char *name,
                         const char *asset, MtVec2 pos) {
  MtEditorNode n = {.id = id,
                    .visible = true,
                    .transform = {.translation = pos, .scale = {1.0f, 1.0f}}};
  SDL_strlcpy(n.name, name, sizeof n.name);
  SDL_strlcpy(n.asset, asset, sizeof n.asset);
  return mt_editor_scene_add(&s->app.scene, n) == MT_SUCCESS;
}

static bool aud_write_text(const char *path, const char *body) {
  FILE *fp = fopen(path, "wb");
  if (!fp)
    return false;
  const bool ok = fputs(body, fp) >= 0 && fflush(fp) == 0;
  return fclose(fp) == 0 && ok;
}

static bool aud_load_stereo_f32(const char *wav_path, float **out_pcm,
                                int *out_frames) {
  *out_pcm = NULL;
  *out_frames = 0;
  SDL_AudioSpec spec = {0};
  Uint8 *raw = NULL;
  Uint32 raw_len = 0;
  if (!SDL_LoadWAV(wav_path, &spec, &raw, &raw_len) || raw_len == 0) {
    SDL_free(raw);
    return false;
  }
  const SDL_AudioSpec dst = {
      .format = SDL_AUDIO_F32, .channels = 2, .freq = 48000};
  Uint8 *conv = NULL;
  int conv_len = 0;
  const bool ok = SDL_ConvertAudioSamples(&spec, raw, (int)raw_len, &dst, &conv,
                                          &conv_len) &&
                  conv && conv_len >= 8;
  SDL_free(raw);
  if (!ok) {
    SDL_free(conv);
    return false;
  }
  *out_pcm = (float *)conv;
  *out_frames = conv_len / (int)(2 * sizeof(float));
  return true;
}

static float aud_max_diff(const float *a, const float *b, int samples) {
  float worst = 0.0f;
  for (int i = 0; i < samples; ++i) {
    const float d = fabsf(a[i] - b[i]);
    if (d > worst)
      worst = d;
  }
  return worst;
}

static bool aud_all_bus_activity_zero(const StudioAudioMixer *mx) {
  for (int i = 0; i < STUDIO_BUS_COUNT; ++i) {
    if (mx->bus_activity[i] != 0.0f)
      return false;
  }
  return true;
}

static bool aud_build(Studio *s, const char *proj_dir, const char *wav_path) {
  if (!studio_new_project(s, proj_dir, "SesIleri"))
    return false;
  s->app.scene.count = 0;
  s->studio_rule_count = 0;
  s->tiles = (TileSnap){0};
  studio_timeline_bank_clear(&s->timeline_bank);
  SDL_memset(&s->anim_events, 0, sizeof s->anim_events);
  studio_audio_mixer_clear(&s->audio_mixer);
  studio_camera2d_init(&s->camera2d);

  studio_import(s, wav_path);
  if (!studio_find(s, "assets/tone.wav")) {
    fprintf(stderr, "audio_adv import failed for %s\n", wav_path);
    return false;
  }

  if (!aud_add_node(s, 10U, "Mover", "sprites/player.png",
                    (MtVec2){-8.0f, 0.0f}) ||
      !aud_add_node(s, 20U, "Goal", "sprites/goal.png", (MtVec2){3.0f, 0.0f})) {
    return false;
  }

  StudioNodeTimeline *nt =
      studio_timeline_bank_get_or_add(&s->timeline_bank, 10U);
  if (!nt)
    return false;
  nt->duration_ms = 800U;
  nt->loop = false;
  if (studio_timeline_track_set_key(&nt->tracks[STUDIO_PROP_POS_X], 0U, -8.0f,
                                    STUDIO_EASE_LINEAR) < 0 ||
      studio_timeline_track_set_key(&nt->tracks[STUDIO_PROP_POS_X], 800U, 8.0f,
                                    STUDIO_EASE_LINEAR) < 0) {
    return false;
  }

  if (!studio_anim_events_add(&s->anim_events, 100U, "Ping", "spatial") ||
      !studio_anim_events_add(&s->anim_events, 400U, "Ping", "spatial") ||
      !studio_anim_events_add(&s->anim_events, 700U, "Ping", "spatial")) {
    return false;
  }

  s->audio_mixer.buses[STUDIO_BUS_MASTER].volume = 1.0f;
  s->audio_mixer.buses[STUDIO_BUS_MUSIC].volume = 0.80f;
  s->audio_mixer.buses[STUDIO_BUS_SFX].volume = 0.90f;
  s->audio_mixer.buses[STUDIO_BUS_UI].volume = 0.70f;
  s->audio_mixer.duck_music = false;

  StudioAudioCue c_ping = {.bus = STUDIO_BUS_SFX,
                           .volume = 1.0f,
                           .pitch = 1.0f,
                           .spatial_radius = 12.0f,
                           .loop = false};
  SDL_strlcpy(c_ping.event_name, "Ping", sizeof c_ping.event_name);
  SDL_strlcpy(c_ping.asset_path, "assets/tone.wav", sizeof c_ping.asset_path);
  StudioAudioCue c_bgm = {.bus = STUDIO_BUS_MUSIC,
                          .volume = 0.8f,
                          .pitch = 1.0f,
                          .spatial_radius = 0.0f,
                          .loop = true};
  SDL_strlcpy(c_bgm.event_name, "BGM", sizeof c_bgm.event_name);
  SDL_strlcpy(c_bgm.asset_path, "assets/tone.wav", sizeof c_bgm.asset_path);
  StudioAudioCue c_click = {.bus = STUDIO_BUS_UI,
                            .volume = 0.7f,
                            .pitch = 1.0f,
                            .spatial_radius = 0.0f,
                            .loop = false};
  SDL_strlcpy(c_click.event_name, "Click", sizeof c_click.event_name);
  SDL_strlcpy(c_click.asset_path, "assets/tone.wav", sizeof c_click.asset_path);
  if (studio_audio_mixer_set_cue(&s->audio_mixer, c_ping) < 0 ||
      studio_audio_mixer_set_cue(&s->audio_mixer, c_bgm) < 0 ||
      studio_audio_mixer_set_cue(&s->audio_mixer, c_click) < 0) {
    return false;
  }

  s->studio_rule_count = 1;
  s->studio_rules[0] = (StudioRule){
      .trigger = SR_TRIG_TIMER,
      .effect = SR_ACT_SWITCH_SCENE,
      .interval_ms = 900U,
  };
  SDL_strlcpy(s->studio_rules[0].payload, "scene2.mtscene",
              sizeof s->studio_rules[0].payload);

  if (!editor_save_current(s) || studio_dirty(s)) {
    fprintf(stderr, "audio_adv save scene1 failed\n");
    return false;
  }
  if (!editor_create_project_scene(s)) {
    fprintf(stderr, "audio_adv create scene2 failed\n");
    return false;
  }
  if (!aud_add_node(s, 100U, "EndMarker", "sprites/box.png",
                    (MtVec2){0.0f, 0.0f})) {
    return false;
  }
  if (!editor_save_current(s) || studio_dirty(s)) {
    fprintf(stderr, "audio_adv save scene2 failed\n");
    return false;
  }
  if (!editor_open_project_scene_name(s, "main.mtscene")) {
    fprintf(stderr, "audio_adv return to main.mtscene failed\n");
    return false;
  }
  printf("AUDIO_ADV_BUILD_OK cues=3 scenes=2\n");
  fflush(stdout);
  return true;
}

static bool aud_verify_offline_mix(const float *src, int frames) {
  const int samples = frames * 2;
  float *mix_a = SDL_calloc((size_t)samples, sizeof(float));
  float *mix_b = SDL_calloc((size_t)samples, sizeof(float));
  float *mix_half = SDL_calloc((size_t)samples, sizeof(float));
  float *mix_mus = SDL_calloc((size_t)samples, sizeof(float));
  float *mix_sfx = SDL_calloc((size_t)samples, sizeof(float));
  float *mix_sum = SDL_calloc((size_t)samples, sizeof(float));
  if (!mix_a || !mix_b || !mix_half || !mix_mus || !mix_sfx || !mix_sum) {
    SDL_free(mix_a);
    SDL_free(mix_b);
    SDL_free(mix_half);
    SDL_free(mix_mus);
    SDL_free(mix_sfx);
    SDL_free(mix_sum);
    return false;
  }

  StudioAudioMixer mx;
  studio_audio_mixer_init(&mx);
  const float g_mus = studio_audio_mixer_bus_gain(&mx, STUDIO_BUS_MUSIC);
  const float g_sfx = studio_audio_mixer_bus_gain(&mx, STUDIO_BUS_SFX);
  const float g_ui = studio_audio_mixer_bus_gain(&mx, STUDIO_BUS_UI);
  studio_audio_mix_add_stereo(mix_a, src, frames,
                              (StudioStereoGain){g_mus, g_mus});
  studio_audio_mix_add_stereo(mix_a, src, frames,
                              (StudioStereoGain){g_sfx * 0.5f, g_sfx * 0.2f});
  studio_audio_mix_add_stereo(mix_a, src, frames,
                              (StudioStereoGain){g_ui * 0.3f, g_ui * 0.3f});

  studio_audio_mix_add_stereo(mix_b, src, frames,
                              (StudioStereoGain){g_mus, g_mus});
  studio_audio_mix_add_stereo(mix_b, src, frames,
                              (StudioStereoGain){g_sfx * 0.5f, g_sfx * 0.2f});
  studio_audio_mix_add_stereo(mix_b, src, frames,
                              (StudioStereoGain){g_ui * 0.3f, g_ui * 0.3f});

  StudioAudioMixStats sa = {0}, sb = {0};
  studio_audio_mix_stats(mix_a, frames, &sa);
  studio_audio_mix_stats(mix_b, frames, &sb);
  const float det_diff = aud_max_diff(mix_a, mix_b, samples);

  studio_audio_mix_add_stereo(mix_mus, src, frames,
                              (StudioStereoGain){1.0f, 1.0f});
  studio_audio_mix_add_stereo(mix_half, src, frames,
                              (StudioStereoGain){0.5f, 0.5f});
  StudioAudioMixStats sfull = {0}, shalf = {0};
  studio_audio_mix_stats(mix_mus, frames, &sfull);
  studio_audio_mix_stats(mix_half, frames, &shalf);
  const float ratio =
      sfull.rms_left > 1e-6f ? shalf.rms_left / sfull.rms_left : 0.0f;

  studio_audio_mix_add_stereo(mix_sfx, src, frames,
                              (StudioStereoGain){0.25f, 0.40f});
  studio_audio_mix_add_stereo(mix_sum, src, frames,
                              (StudioStereoGain){1.0f, 1.0f});
  studio_audio_mix_add_stereo(mix_sum, src, frames,
                              (StudioStereoGain){0.25f, 0.40f});
  float sup_diff = 0.0f;
  for (int i = 0; i < samples; ++i) {
    const float d = fabsf(mix_sum[i] - (mix_mus[i] + mix_sfx[i]));
    if (d > sup_diff)
      sup_diff = d;
  }

  const bool ok = sa.sample_hash == sb.sample_hash && det_diff == 0.0f &&
                  fabsf(ratio - 0.5f) < 1e-4f && sup_diff <= 1e-6f;
  if (ok) {
    printf("AUDIO_ADV_OFFLINE_OK hash=%016llx frames=%d diff=%.6f "
           "scale_ratio=%.4f superpose_diff=%.6f\n",
           (unsigned long long)sa.sample_hash, frames, (double)det_diff,
           (double)ratio, (double)sup_diff);
  }
  studio_audio_mixer_free(&mx);
  SDL_free(mix_a);
  SDL_free(mix_b);
  SDL_free(mix_half);
  SDL_free(mix_mus);
  SDL_free(mix_sfx);
  SDL_free(mix_sum);
  return ok;
}

static bool aud_verify_solo_and_bad(Studio *s, const char *proj_dir,
                                    const float *src, int frames) {
  if (s->audio_mixer.cue_count != 3 ||
      studio_audio_mixer_find_cue(&s->audio_mixer, "Ping") < 0 ||
      studio_audio_mixer_find_cue(&s->audio_mixer, "BGM") < 0 ||
      studio_audio_mixer_find_cue(&s->audio_mixer, "Click") < 0) {
    fprintf(stderr, "audio_adv reloaded cue count mismatch (%d)\n",
            s->audio_mixer.cue_count);
    return false;
  }

  /* Bozuk/eski .audio dosyalari mevcut mikseri bozmadan reddedilmeli. */
  static const char *const kBadPayloads[] = {
      "mathot-audio-v2\n",
      "mathot-audio-v1\nbus=1 1.500 0 0\n",
      "mathot-audio-v1\nbus=2 0.800 3 0\n",
      "mathot-audio-v1\ncue=Bad|assets/tone.wav|2|0.9|1.0|5.0|1junk\n",
  };
  char bad_scene[1080];
  char bad_aud[1100];
  if (SDL_snprintf(bad_scene, sizeof bad_scene, "%s/_bad_aud.mtscene",
                   proj_dir) >= (int)sizeof bad_scene ||
      SDL_snprintf(bad_aud, sizeof bad_aud, "%s.audio", bad_scene) >=
          (int)sizeof bad_aud) {
    return false;
  }
  for (size_t i = 0; i < SDL_arraysize(kBadPayloads); ++i) {
    if (!aud_write_text(bad_aud, kBadPayloads[i]))
      return false;
    StudioAudioMixer keep;
    studio_audio_mixer_init(&keep);
    keep.buses[STUDIO_BUS_SFX].volume = 0.33f;
    const bool rej = studio_audio_mixer_load(&keep, bad_scene) == -1 &&
                     fabsf(keep.buses[STUDIO_BUS_SFX].volume - 0.33f) < 1e-4f;
    studio_audio_mixer_free(&keep);
    (void)SDL_RemovePath(bad_aud);
    if (!rej) {
      fprintf(stderr, "audio_adv bad payload not rejected idx=%zu\n", i);
      return false;
    }
  }

  const int samples = frames * 2;
  float *mix_full = SDL_calloc((size_t)samples, sizeof(float));
  float *mix_ref = SDL_calloc((size_t)samples, sizeof(float));
  float *mix_other = SDL_calloc((size_t)samples, sizeof(float));
  if (!mix_full || !mix_ref || !mix_other) {
    SDL_free(mix_full);
    SDL_free(mix_ref);
    SDL_free(mix_other);
    return false;
  }

  StudioAudioMixer saved = {0};
  studio_audio_mixer_init(&saved);
  bool ok = studio_audio_mixer_copy(&saved, &s->audio_mixer);
  studio_audio_stop_all(s);

  /* SFX solo: MUSIC ve UI tamamen susturulur. */
  s->audio_mixer.buses[STUDIO_BUS_SFX].solo = true;
  const float gm =
      studio_audio_mixer_bus_gain(&s->audio_mixer, STUDIO_BUS_MUSIC);
  const float gs = studio_audio_mixer_bus_gain(&s->audio_mixer, STUDIO_BUS_SFX);
  const float gu = studio_audio_mixer_bus_gain(&s->audio_mixer, STUDIO_BUS_UI);
  studio_audio_mix_add_stereo(mix_full, src, frames,
                              (StudioStereoGain){gm, gm});
  studio_audio_mix_add_stereo(mix_full, src, frames,
                              (StudioStereoGain){gs, gs});
  studio_audio_mix_add_stereo(mix_full, src, frames,
                              (StudioStereoGain){gu, gu});
  studio_audio_mix_add_stereo(mix_ref, src, frames,
                              (StudioStereoGain){0.90f, 0.90f});
  studio_audio_mix_add_stereo(mix_other, src, frames,
                              (StudioStereoGain){gm, gm});
  studio_audio_mix_add_stereo(mix_other, src, frames,
                              (StudioStereoGain){gu, gu});
  StudioAudioMixStats s_full = {0}, s_ref = {0}, s_oth = {0};
  studio_audio_mix_stats(mix_full, frames, &s_full);
  studio_audio_mix_stats(mix_ref, frames, &s_ref);
  studio_audio_mix_stats(mix_other, frames, &s_oth);
  const float solo_diff = aud_max_diff(mix_full, mix_ref, samples);
  ok = ok && gm == 0.0f && gu == 0.0f && fabsf(gs - 0.90f) < 1e-4f &&
       s_oth.max_abs == 0.0f && solo_diff == 0.0f;

  /* Solo SFX acikken BGM tetiklenirse sessiz kalir, akis acilmaz. */
  ok = ok && studio_play_spatial_cue(s, "BGM", (MtVec2){0.0f, 0.0f}, false) &&
       s->audio_mixer.last_stereo.left == 0.0f &&
       s->audio_mixer.last_stereo.right == 0.0f &&
       s->audio_mixer.bus_activity[STUDIO_BUS_MUSIC] == 0.0f &&
       s->sound == NULL;

  /* MUSIC solo -> SFX ve UI sifir. */
  s->audio_mixer.buses[STUDIO_BUS_SFX].solo = false;
  s->audio_mixer.buses[STUDIO_BUS_MUSIC].solo = true;
  ok = ok &&
       fabsf(studio_audio_mixer_bus_gain(&s->audio_mixer, STUDIO_BUS_MUSIC) -
             0.80f) < 1e-4f &&
       studio_audio_mixer_bus_gain(&s->audio_mixer, STUDIO_BUS_SFX) == 0.0f &&
       studio_audio_mixer_bus_gain(&s->audio_mixer, STUDIO_BUS_UI) == 0.0f;

  /* Solo kapat -> uc kanal da aktif. */
  s->audio_mixer.buses[STUDIO_BUS_MUSIC].solo = false;
  ok = ok &&
       studio_audio_mixer_bus_gain(&s->audio_mixer, STUDIO_BUS_MUSIC) > 0.7f &&
       studio_audio_mixer_bus_gain(&s->audio_mixer, STUDIO_BUS_SFX) > 0.8f &&
       studio_audio_mixer_bus_gain(&s->audio_mixer, STUDIO_BUS_UI) > 0.6f;

  /* Solo + mute ve master mute -> sifir. */
  s->audio_mixer.buses[STUDIO_BUS_MUSIC].solo = true;
  s->audio_mixer.buses[STUDIO_BUS_MUSIC].muted = true;
  ok = ok &&
       studio_audio_mixer_bus_gain(&s->audio_mixer, STUDIO_BUS_MUSIC) == 0.0f;
  s->audio_mixer.buses[STUDIO_BUS_MUSIC].solo = false;
  s->audio_mixer.buses[STUDIO_BUS_MUSIC].muted = false;
  s->audio_mixer.buses[STUDIO_BUS_MASTER].muted = true;
  ok = ok &&
       studio_audio_mixer_bus_gain(&s->audio_mixer, STUDIO_BUS_SFX) == 0.0f;

  ok = ok && studio_audio_mixer_copy(&s->audio_mixer, &saved);
  studio_audio_mixer_free(&saved);
  studio_audio_stop_all(s);
  SDL_free(mix_full);
  SDL_free(mix_ref);
  SDL_free(mix_other);
  if (ok) {
    printf("AUDIO_ADV_SOLO_OK solo_diff=%.6f others_rms=0.0000 "
           "bad_rejected=1\n",
           (double)solo_diff);
  }
  return ok;
}

static bool aud_verify_spatial_sweep(const float *src, int frames) {
  static const float kXs[8] = {-10.0f, -6.0f, -3.0f, 0.0f,
                               3.0f,   6.0f,  10.0f, 14.0f};
  StudioAudioMixer mx;
  studio_audio_mixer_init(&mx);
  mx.listener_pos = (MtVec2){0.0f, 0.0f};
  const int samples = frames * 2;
  float *buf = SDL_calloc((size_t)samples, sizeof(float));
  if (!buf) {
    studio_audio_mixer_free(&mx);
    return false;
  }
  float prev_bal = -2.0f;
  float neg6_l = 0.0f, neg6_r = 0.0f, pos6_l = 0.0f, pos6_r = 0.0f;
  float bal_neg10 = 0.0f, bal_pos10 = 0.0f;
  bool ok = true;
  for (size_t i = 0; ok && i < SDL_arraysize(kXs); ++i) {
    const StudioStereoGain sg = studio_audio_mixer_spatial_gain(
        &mx, STUDIO_BUS_SFX, 1.0f, (MtVec2){kXs[i], 0.0f}, 12.0f);
    SDL_memset(buf, 0, (size_t)samples * sizeof(float));
    studio_audio_mix_add_stereo(buf, src, frames, sg);
    StudioAudioMixStats st = {0};
    studio_audio_mix_stats(buf, frames, &st);
    if (i < 7U) {
      ok = ok && st.rms_left + st.rms_right > 1e-4f && st.balance > prev_bal;
      prev_bal = st.balance;
      if (i == 0U)
        bal_neg10 = st.balance;
      if (i == 1U) {
        neg6_l = st.rms_left;
        neg6_r = st.rms_right;
      }
      if (i == 3U)
        ok = ok && fabsf(st.balance) < 1e-5f;
      if (i == 5U) {
        pos6_l = st.rms_left;
        pos6_r = st.rms_right;
      }
      if (i == 6U)
        bal_pos10 = st.balance;
    } else {
      ok = ok && st.max_abs == 0.0f;
    }
  }
  ok = ok && fabsf(neg6_l - pos6_r) < 1e-6f && fabsf(neg6_r - pos6_l) < 1e-6f;
  if (ok) {
    printf("AUDIO_ADV_SPATIAL_OK bal_left=%.4f bal_center=0.0000 "
           "bal_right=%.4f out_of_range=0\n",
           (double)bal_neg10, (double)bal_pos10);
  }
  SDL_free(buf);
  studio_audio_mixer_free(&mx);
  return ok;
}

static bool aud_reopen(Studio *s, const char *proj_dir, const char *wav_path,
                       const char *out_prefix) {
  float *src = NULL;
  int frames = 0;
  if (!aud_load_stereo_f32(wav_path, &src, &frames)) {
    fprintf(stderr, "audio_adv wav load failed: %s\n", wav_path);
    return false;
  }
  bool ok = aud_verify_offline_mix(src, frames) &&
            aud_verify_solo_and_bad(s, proj_dir, src, frames) &&
            aud_verify_spatial_sweep(src, frames);
  SDL_free(src);
  if (!ok)
    return false;

  /* 1. Editor sahne degisiminde aktif ses ve aktivite birakilir. */
  if (!studio_play_spatial_cue(s, "Ping", (MtVec2){-6.0f, 0.0f}, true) ||
      s->sound == NULL) {
    fprintf(stderr, "audio_adv editor trigger failed (check audio driver)\n");
    return false;
  }
  if (!editor_open_project_scene_name(s, "scene2.mtscene") ||
      s->sound != NULL || !aud_all_bus_activity_zero(&s->audio_mixer)) {
    fprintf(stderr, "audio_adv editor scene switch did not release audio\n");
    return false;
  }
  if (!editor_open_project_scene_name(s, "main.mtscene"))
    return false;

  /* 2. Calisma aninda hareketli stereo kaynak + otomatik sahne gecisinde
   * birakma. */
  s->home_zoom = 40.0f;
  s->app.camera = (MtCamera2){.zoom = 40.0f};
  s->live_debugger.show_nav_grid = false;
  s->live_debugger.show_camera_bounds = false;
  s->show_colliders = false;
  if (!studio_runtime_start_play(s))
    return false;

  char path[1152];
  for (int f = 1; f <= 60; ++f) {
    if (!studio_project_advance(s, STUDIO_TICK_NS, 0, 0))
      return false;
    if (f == 6) {
      if (s->audio_mixer.cues_triggered != 1U || s->sound == NULL ||
          s->audio_mixer.last_stereo.left <= s->audio_mixer.last_stereo.right) {
        fprintf(stderr,
                "audio_adv f6 mismatch cues=%u stream=%d l=%.4f r=%.4f\n",
                s->audio_mixer.cues_triggered, s->sound != NULL ? 1 : 0,
                (double)s->audio_mixer.last_stereo.left,
                (double)s->audio_mixer.last_stereo.right);
        return false;
      }
      SDL_snprintf(path, sizeof path, "%s_ed_f6.state", out_prefix);
      if (!studio_write_runtime_state(s, 6, path))
        return false;
    } else if (f == 24) {
      if (s->audio_mixer.cues_triggered != 2U || s->sound == NULL ||
          fabsf(s->audio_mixer.last_stereo.left -
                s->audio_mixer.last_stereo.right) > 1e-4f) {
        fprintf(stderr,
                "audio_adv f24 mismatch cues=%u stream=%d l=%.4f r=%.4f\n",
                s->audio_mixer.cues_triggered, s->sound != NULL ? 1 : 0,
                (double)s->audio_mixer.last_stereo.left,
                (double)s->audio_mixer.last_stereo.right);
        return false;
      }
      SDL_snprintf(path, sizeof path, "%s_ed_f24.state", out_prefix);
      if (!studio_write_runtime_state(s, 24, path))
        return false;
    } else if (f == 42) {
      if (s->audio_mixer.cues_triggered != 3U || s->sound == NULL ||
          s->audio_mixer.last_stereo.right <= s->audio_mixer.last_stereo.left) {
        fprintf(stderr,
                "audio_adv f42 mismatch cues=%u stream=%d l=%.4f r=%.4f\n",
                s->audio_mixer.cues_triggered, s->sound != NULL ? 1 : 0,
                (double)s->audio_mixer.last_stereo.left,
                (double)s->audio_mixer.last_stereo.right);
        return false;
      }
      SDL_snprintf(path, sizeof path, "%s_ed_f42.state", out_prefix);
      if (!studio_write_runtime_state(s, 42, path))
        return false;
    } else if (f == 60) {
      if (s->rule_scene_switches != 1 || s->sound != NULL ||
          !aud_all_bus_activity_zero(&s->audio_mixer)) {
        fprintf(stderr, "audio_adv f60 mismatch switches=%d stream=%d\n",
                s->rule_scene_switches, s->sound != NULL ? 1 : 0);
        return false;
      }
      SDL_snprintf(path, sizeof path, "%s_ed_f60.state", out_prefix);
      if (!studio_write_runtime_state(s, 60, path))
        return false;
    }
  }

  /* 3. Play durdurulurken acik ses akisi serbest birakilir. */
  editor_command(s, MT_ECMD_TOGGLE_PLAY);
  if (s->app.playing || s->sound != NULL)
    return false;
  if (!studio_play_spatial_cue(s, "Click", (MtVec2){0.0f, 0.0f}, false) ||
      s->sound == NULL) {
    return false;
  }
  editor_command(s, MT_ECMD_TOGGLE_PLAY);
  if (s->sound != NULL || !aud_all_bus_activity_zero(&s->audio_mixer))
    return false;
  editor_command(s, MT_ECMD_TOGGLE_PLAY);
  if (s->app.playing || s->sound != NULL)
    return false;

  printf("AUDIO_ADV_SCENE_RELEASE_OK editor_switch_closed=1 "
         "runtime_switch_closed=1 stop_play_closed=1\n");
  fflush(stdout);
  return true;
}

bool studio_check_audio_adv(Studio *s, bool reopen, char **args) {
  if (!s || !args || !args[0] || !args[1])
    return false;
  if (!reopen)
    return aud_build(s, args[0], args[1]);
  if (!args[2])
    return false;
  return aud_reopen(s, args[0], args[1], args[2]);
}
