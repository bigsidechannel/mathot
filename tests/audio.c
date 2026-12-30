#include "check.h"
#include <math.h>
#include <mathot/mathot.h>
#include <string.h>

enum {
  MIX_FRAMES = 4800,
  MIX_SAMPLES = MIX_FRAMES * 2,
  CHUNK_FRAMES = 1200,
  PAN_FRAMES = 2400,
  PAN_SAMPLES = PAN_FRAMES * 2
};

typedef struct {
  float rms_l;
  float rms_r;
  float max_abs;
} StereoStats;

static uint64_t hash_pcm_f32(const float *pcm, size_t count) {
  uint64_t h = UINT64_C(14695981039346656037);
  for (size_t i = 0; i < count; ++i) {
    const union {
      float f;
      uint32_t u;
    } bits = {.f = pcm[i] == 0.0f ? 0.0f : pcm[i]};
    h ^= (uint64_t)bits.u;
    h *= UINT64_C(1099511628211);
  }
  return h;
}

static StereoStats measure_stereo(const float *pcm, size_t frames) {
  double sum_l = 0.0;
  double sum_r = 0.0;
  float max_abs = 0.0f;
  for (size_t i = 0; i < frames; ++i) {
    const float l = pcm[i * 2U];
    const float r = pcm[i * 2U + 1U];
    CHECK(isfinite(l) && isfinite(r));
    sum_l += (double)l * l;
    sum_r += (double)r * r;
    if (fabsf(l) > max_abs)
      max_abs = fabsf(l);
    if (fabsf(r) > max_abs)
      max_abs = fabsf(r);
  }
  return (StereoStats){
      .rms_l = (float)sqrt(sum_l / (double)frames),
      .rms_r = (float)sqrt(sum_r / (double)frames),
      .max_abs = max_abs,
  };
}

static float max_diff_f32(const float *a, const float *b, size_t count) {
  float worst = 0.0f;
  for (size_t i = 0; i < count; ++i) {
    const float d = fabsf(a[i] - b[i]);
    if (d > worst)
      worst = d;
  }
  return worst;
}

static float amplitude(MtAudio *audio) {
  enum { FRAMES = 2400 };
  float pcm[FRAMES * 2];
  CHECK(mt_audio_mix(audio, pcm, FRAMES) == MT_SUCCESS);
  double sum = 0;
  for (size_t i = 0; i < (size_t)FRAMES * 2; ++i) {
    CHECK(isfinite(pcm[i]));
    sum += (double)pcm[i] * pcm[i];
  }
  return (float)sqrt(sum / (FRAMES * 2));
}

static void playback(MtResources *resources, MtAudio *audio, const char *path) {
  MtAsset asset = {0};
  CHECK(mt_asset_acquire(resources, path, MT_ASSET_BYTES, &asset) ==
        MT_SUCCESS);
  MtVoice a = {0}, b = {0};
  CHECK(mt_audio_play(audio, asset, (MtPlayback){1, true}, &a) == MT_SUCCESS);
  float loud = amplitude(audio);
  CHECK(loud > 0.03f);
  CHECK(mt_audio_volume(audio, a, 0.5f) == MT_SUCCESS);
  CHECK(mt_audio_volume(audio, a, NAN) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_audio_volume(audio, a, -1) == MT_ERROR_INVALID_ARGUMENT);
  float quiet = amplitude(audio);
  printf("%s RMS %.4f -> %.4f\n", path, (double)loud, (double)quiet);
  CHECK(quiet > 0.45f * loud && quiet < 0.55f * loud);
  CHECK(mt_audio_volume(audio, a, 0) == MT_SUCCESS);
  CHECK(amplitude(audio) < 0.0001f);
  CHECK(mt_audio_play(audio, asset, (MtPlayback){1, true}, &b) == MT_SUCCESS);
  CHECK(a.id != b.id);
  CHECK(mt_asset_release(resources, asset) == MT_SUCCESS);
  CHECK(mt_audio_playing(audio, a) && mt_audio_playing(audio, b));
  CHECK(mt_audio_stop(audio, a) == MT_SUCCESS);
  CHECK(!mt_audio_playing(audio, a) && mt_audio_playing(audio, b));
  CHECK(mt_audio_stop(audio, a) == MT_ERROR_INVALID_ARGUMENT);
  for (unsigned i = 0; i < 7; ++i)
    CHECK(amplitude(audio) > 0.03f);
  CHECK(mt_audio_stop(audio, b) == MT_SUCCESS);
  CHECK(amplitude(audio) < 0.0001f);
}

static uint64_t test_offline_mix_determinism(MtVfs *files) {
  MtResources *res = NULL;
  CHECK(mt_resources_create(files, &res) == MT_SUCCESS);
  MtAsset wav = {0}, flac = {0}, mp3 = {0};
  CHECK(mt_asset_acquire(res, "audio/tone.wav", MT_ASSET_BYTES, &wav) ==
        MT_SUCCESS);
  CHECK(mt_asset_acquire(res, "audio/tone.flac", MT_ASSET_BYTES, &flac) ==
        MT_SUCCESS);
  CHECK(mt_asset_acquire(res, "audio/tone.mp3", MT_ASSET_BYTES, &mp3) ==
        MT_SUCCESS);

  float buf_a[MIX_FRAMES * 2];
  float buf_b[MIX_FRAMES * 2];
  float buf_chunk[MIX_FRAMES * 2];
  float buf_full[MIX_FRAMES * 2];
  float buf_half[MIX_FRAMES * 2];
  float buf_w[MIX_FRAMES * 2];
  float buf_f[MIX_FRAMES * 2];
  float buf_wf[MIX_FRAMES * 2];

  MtAudio *a = NULL, *b = NULL, *ch = NULL;
  CHECK(mt_audio_create(res, MT_AUDIO_OFFLINE, &a) == MT_SUCCESS);
  CHECK(mt_audio_create(res, MT_AUDIO_OFFLINE, &b) == MT_SUCCESS);
  CHECK(mt_audio_create(res, MT_AUDIO_OFFLINE, &ch) == MT_SUCCESS);

  MtVoice va = {0}, vb = {0}, vc = {0};
  MtAudio *engines[3] = {a, b, ch};
  for (int i = 0; i < 3; ++i) {
    CHECK(
        mt_audio_play_bus(engines[i], wav,
                          (MtVoiceSpec){MT_AUDIO_BUS_MUSIC, 0.7f, -0.3f, true},
                          &va) == MT_SUCCESS);
    CHECK(mt_audio_play_bus(engines[i], flac,
                            (MtVoiceSpec){MT_AUDIO_BUS_SFX, 0.6f, 0.4f, true},
                            &vb) == MT_SUCCESS);
    CHECK(mt_audio_play_bus(engines[i], mp3,
                            (MtVoiceSpec){MT_AUDIO_BUS_VOICE, 0.5f, 0.0f, true},
                            &vc) == MT_SUCCESS);
  }
  CHECK(mt_audio_mix(a, buf_a, MIX_FRAMES) == MT_SUCCESS);
  CHECK(mt_audio_mix(b, buf_b, MIX_FRAMES) == MT_SUCCESS);
  for (int k = 0; k < MIX_FRAMES / CHUNK_FRAMES; ++k) {
    CHECK(mt_audio_mix(ch, buf_chunk + (size_t)k * CHUNK_FRAMES * 2,
                       CHUNK_FRAMES) == MT_SUCCESS);
  }
  CHECK(max_diff_f32(buf_a, buf_b, MIX_SAMPLES) == 0.0f);
  const uint64_t h1 = hash_pcm_f32(buf_a, MIX_SAMPLES);
  const uint64_t h2 = hash_pcm_f32(buf_b, MIX_SAMPLES);
  CHECK(h1 == h2);
  CHECK(max_diff_f32(buf_a, buf_chunk, MIX_SAMPLES) <= 1e-6f);
  mt_audio_destroy(ch);
  mt_audio_destroy(b);
  mt_audio_destroy(a);

  /* Ölçekleme ve doğrusal süperpozisyon doğrulaması. */
  MtAudio *e_full = NULL, *e_half = NULL, *ew = NULL, *ef = NULL, *ewf = NULL;
  CHECK(mt_audio_create(res, MT_AUDIO_OFFLINE, &e_full) == MT_SUCCESS);
  CHECK(mt_audio_create(res, MT_AUDIO_OFFLINE, &e_half) == MT_SUCCESS);
  CHECK(mt_audio_create(res, MT_AUDIO_OFFLINE, &ew) == MT_SUCCESS);
  CHECK(mt_audio_create(res, MT_AUDIO_OFFLINE, &ef) == MT_SUCCESS);
  CHECK(mt_audio_create(res, MT_AUDIO_OFFLINE, &ewf) == MT_SUCCESS);
  CHECK(mt_audio_play_bus(e_full, wav,
                          (MtVoiceSpec){MT_AUDIO_BUS_MUSIC, 1.0f, -0.25f, true},
                          &va) == MT_SUCCESS);
  CHECK(mt_audio_play_bus(e_half, wav,
                          (MtVoiceSpec){MT_AUDIO_BUS_MUSIC, 0.5f, -0.25f, true},
                          &va) == MT_SUCCESS);
  CHECK(mt_audio_mix(e_full, buf_full, MIX_FRAMES) == MT_SUCCESS);
  CHECK(mt_audio_mix(e_half, buf_half, MIX_FRAMES) == MT_SUCCESS);
  for (size_t i = 0; i < (size_t)MIX_FRAMES * 2; ++i)
    CHECK(fabsf(buf_half[i] - 0.5f * buf_full[i]) <= 1e-6f);

  CHECK(mt_audio_play_bus(ew, wav,
                          (MtVoiceSpec){MT_AUDIO_BUS_MUSIC, 0.4f, -0.3f, true},
                          &va) == MT_SUCCESS);
  CHECK(mt_audio_play_bus(ef, flac,
                          (MtVoiceSpec){MT_AUDIO_BUS_SFX, 0.35f, 0.4f, true},
                          &vb) == MT_SUCCESS);
  CHECK(mt_audio_play_bus(ewf, wav,
                          (MtVoiceSpec){MT_AUDIO_BUS_MUSIC, 0.4f, -0.3f, true},
                          &va) == MT_SUCCESS);
  CHECK(mt_audio_play_bus(ewf, flac,
                          (MtVoiceSpec){MT_AUDIO_BUS_SFX, 0.35f, 0.4f, true},
                          &vb) == MT_SUCCESS);
  CHECK(mt_audio_mix(ew, buf_w, MIX_FRAMES) == MT_SUCCESS);
  CHECK(mt_audio_mix(ef, buf_f, MIX_FRAMES) == MT_SUCCESS);
  CHECK(mt_audio_mix(ewf, buf_wf, MIX_FRAMES) == MT_SUCCESS);
  for (size_t i = 0; i < (size_t)MIX_FRAMES * 2; ++i)
    CHECK(fabsf(buf_wf[i] - (buf_w[i] + buf_f[i])) <= 1e-6f);

  mt_audio_destroy(ewf);
  mt_audio_destroy(ef);
  mt_audio_destroy(ew);
  mt_audio_destroy(e_half);
  mt_audio_destroy(e_full);
  CHECK(mt_asset_release(res, mp3) == MT_SUCCESS);
  CHECK(mt_asset_release(res, flac) == MT_SUCCESS);
  CHECK(mt_asset_release(res, wav) == MT_SUCCESS);
  CHECK(mt_resources_stats(res).released == 3);
  mt_resources_destroy(res);
  return h1;
}

static float test_bus_solo_mute_pcm(MtResources *res) {
  MtAsset wav = {0}, flac = {0}, mp3 = {0};
  CHECK(mt_asset_acquire(res, "audio/tone.wav", MT_ASSET_BYTES, &wav) ==
        MT_SUCCESS);
  CHECK(mt_asset_acquire(res, "audio/tone.flac", MT_ASSET_BYTES, &flac) ==
        MT_SUCCESS);
  CHECK(mt_asset_acquire(res, "audio/tone.mp3", MT_ASSET_BYTES, &mp3) ==
        MT_SUCCESS);

  float buf_all[PAN_FRAMES * 2];
  float buf_ref[PAN_FRAMES * 2];
  float buf_other[PAN_FRAMES * 2];

  MtAudio *eng = NULL, *ref_sfx = NULL, *ref_mus = NULL, *others = NULL;
  MtAudio *ref_all = NULL;
  CHECK(mt_audio_create(res, MT_AUDIO_OFFLINE, &eng) == MT_SUCCESS);
  CHECK(mt_audio_create(res, MT_AUDIO_OFFLINE, &ref_sfx) == MT_SUCCESS);
  CHECK(mt_audio_create(res, MT_AUDIO_OFFLINE, &ref_mus) == MT_SUCCESS);
  CHECK(mt_audio_create(res, MT_AUDIO_OFFLINE, &others) == MT_SUCCESS);
  CHECK(mt_audio_create(res, MT_AUDIO_OFFLINE, &ref_all) == MT_SUCCESS);

  MtVoice v = {0};
  CHECK(mt_audio_play_bus(eng, wav,
                          (MtVoiceSpec){MT_AUDIO_BUS_MUSIC, 0.4f, 0.0f, true},
                          &v) == MT_SUCCESS);
  CHECK(mt_audio_play_bus(eng, flac,
                          (MtVoiceSpec){MT_AUDIO_BUS_SFX, 0.4f, 0.0f, true},
                          &v) == MT_SUCCESS);
  CHECK(mt_audio_play_bus(eng, mp3,
                          (MtVoiceSpec){MT_AUDIO_BUS_VOICE, 0.4f, 0.0f, true},
                          &v) == MT_SUCCESS);

  CHECK(mt_audio_play_bus(ref_sfx, flac,
                          (MtVoiceSpec){MT_AUDIO_BUS_SFX, 0.4f, 0.0f, true},
                          &v) == MT_SUCCESS);
  CHECK(mt_audio_play_bus(ref_mus, wav,
                          (MtVoiceSpec){MT_AUDIO_BUS_MUSIC, 0.4f, 0.0f, true},
                          &v) == MT_SUCCESS);
  CHECK(mt_audio_play_bus(others, wav,
                          (MtVoiceSpec){MT_AUDIO_BUS_MUSIC, 0.4f, 0.0f, true},
                          &v) == MT_SUCCESS);
  CHECK(mt_audio_play_bus(others, mp3,
                          (MtVoiceSpec){MT_AUDIO_BUS_VOICE, 0.4f, 0.0f, true},
                          &v) == MT_SUCCESS);
  CHECK(mt_audio_play_bus(ref_all, wav,
                          (MtVoiceSpec){MT_AUDIO_BUS_MUSIC, 0.4f, 0.0f, true},
                          &v) == MT_SUCCESS);
  CHECK(mt_audio_play_bus(ref_all, flac,
                          (MtVoiceSpec){MT_AUDIO_BUS_SFX, 0.4f, 0.0f, true},
                          &v) == MT_SUCCESS);
  CHECK(mt_audio_play_bus(ref_all, mp3,
                          (MtVoiceSpec){MT_AUDIO_BUS_VOICE, 0.4f, 0.0f, true},
                          &v) == MT_SUCCESS);

  /* SFX solo: diger gruplar tamamen sessiz ve cikti SFX referansiyla esit. */
  MtAudioBusMixer mx = mt_audio_bus_mixer_default();
  mx.buses[MT_AUDIO_BUS_SFX].solo = true;
  CHECK(mt_audio_set_mixer(eng, &mx) == MT_SUCCESS);
  CHECK(mt_audio_set_mixer(others, &mx) == MT_SUCCESS);
  CHECK(mt_audio_mix(eng, buf_all, PAN_FRAMES) == MT_SUCCESS);
  CHECK(mt_audio_mix(ref_sfx, buf_ref, PAN_FRAMES) == MT_SUCCESS);
  CHECK(mt_audio_mix(others, buf_other, PAN_FRAMES) == MT_SUCCESS);
  const float solo_diff = max_diff_f32(buf_all, buf_ref, PAN_SAMPLES);
  CHECK(solo_diff <= 1e-6f);
  const StereoStats other_st = measure_stereo(buf_other, PAN_FRAMES);
  CHECK(other_st.max_abs == 0.0f);

  /* Gecersiz mikserler canli mikseri degistirmemeli. */
  MtAudioBusMixer bad_nan = mx;
  bad_nan.master = NAN;
  MtAudioBusMixer bad_neg = mx;
  bad_neg.buses[MT_AUDIO_BUS_MUSIC].volume = -0.1f;
  MtAudioBusMixer bad_hi = mx;
  bad_hi.buses[MT_AUDIO_BUS_VOICE].volume = 1.2f;
  CHECK(mt_audio_set_mixer(eng, NULL) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_audio_set_mixer(eng, &bad_nan) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_audio_set_mixer(eng, &bad_neg) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_audio_set_mixer(eng, &bad_hi) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_audio_mix(eng, buf_all, PAN_FRAMES) == MT_SUCCESS);
  CHECK(mt_audio_mix(ref_sfx, buf_ref, PAN_FRAMES) == MT_SUCCESS);
  CHECK(max_diff_f32(buf_all, buf_ref, PAN_SAMPLES) <= 1e-6f);

  /* MUSIC solo -> yalniz MUSIC duyulur (okuma konumu hizalama). */
  mx = mt_audio_bus_mixer_default();
  mx.buses[MT_AUDIO_BUS_MUSIC].solo = true;
  CHECK(mt_audio_set_mixer(eng, &mx) == MT_SUCCESS);
  for (int skip = 0; skip < 2; ++skip)
    CHECK(mt_audio_mix(ref_mus, buf_ref, PAN_FRAMES) == MT_SUCCESS);
  CHECK(mt_audio_mix(eng, buf_all, PAN_FRAMES) == MT_SUCCESS);
  CHECK(mt_audio_mix(ref_mus, buf_ref, PAN_FRAMES) == MT_SUCCESS);
  CHECK(max_diff_f32(buf_all, buf_ref, PAN_SAMPLES) <= 1e-6f);

  /* Solo + mute -> tam sessizlik. */
  mx.buses[MT_AUDIO_BUS_MUSIC].muted = true;
  CHECK(mt_audio_set_mixer(eng, &mx) == MT_SUCCESS);
  CHECK(mt_audio_mix(eng, buf_all, PAN_FRAMES) == MT_SUCCESS);
  CHECK(measure_stereo(buf_all, PAN_FRAMES).max_abs == 0.0f);

  /* Master mute -> tam sessizlik. */
  mx = mt_audio_bus_mixer_default();
  mx.muted = true;
  CHECK(mt_audio_set_mixer(eng, &mx) == MT_SUCCESS);
  CHECK(mt_audio_mix(eng, buf_all, PAN_FRAMES) == MT_SUCCESS);
  CHECK(measure_stereo(buf_all, PAN_FRAMES).max_abs == 0.0f);

  /* Solo kapatilinca 3 veri yolu yeniden birlesir. */
  mx = mt_audio_bus_mixer_default();
  CHECK(mt_audio_set_mixer(eng, &mx) == MT_SUCCESS);
  /* ref_all ile ayni okuma konumuna hizala (5 blok = 5*PAN_FRAMES). */
  for (int skip = 0; skip < 5; ++skip)
    CHECK(mt_audio_mix(ref_all, buf_ref, PAN_FRAMES) == MT_SUCCESS);
  CHECK(mt_audio_mix(eng, buf_all, PAN_FRAMES) == MT_SUCCESS);
  CHECK(mt_audio_mix(ref_all, buf_ref, PAN_FRAMES) == MT_SUCCESS);
  CHECK(max_diff_f32(buf_all, buf_ref, PAN_SAMPLES) <= 1e-6f);

  mt_audio_destroy(ref_all);
  mt_audio_destroy(others);
  mt_audio_destroy(ref_mus);
  mt_audio_destroy(ref_sfx);
  mt_audio_destroy(eng);
  CHECK(mt_asset_release(res, mp3) == MT_SUCCESS);
  CHECK(mt_asset_release(res, flac) == MT_SUCCESS);
  CHECK(mt_asset_release(res, wav) == MT_SUCCESS);
  return solo_diff;
}

static float test_moving_spatial_stereo_pcm(MtResources *res) {
  MtAsset wav = {0};
  CHECK(mt_asset_acquire(res, "audio/tone.wav", MT_ASSET_BYTES, &wav) ==
        MT_SUCCESS);
  MtAudio *eng = NULL;
  CHECK(mt_audio_create(res, MT_AUDIO_OFFLINE, &eng) == MT_SUCCESS);
  MtVoice v = {0};
  CHECK(mt_audio_play_bus(eng, wav,
                          (MtVoiceSpec){MT_AUDIO_BUS_SFX, 1.0f, 0.0f, true},
                          &v) == MT_SUCCESS);

  /* Dogrudan stereo pan ve gecersiz deger reddi. */
  float pcm[PAN_SAMPLES];
  CHECK(mt_audio_pan(eng, v, -1.0f) == MT_SUCCESS);
  CHECK(mt_audio_mix(eng, pcm, PAN_FRAMES) == MT_SUCCESS);
  StereoStats st = measure_stereo(pcm, PAN_FRAMES);
  CHECK(st.rms_l > 0.03f && st.rms_r == 0.0f);

  CHECK(mt_audio_pan(eng, v, 0.0f) == MT_SUCCESS);
  CHECK(mt_audio_mix(eng, pcm, PAN_FRAMES) == MT_SUCCESS);
  st = measure_stereo(pcm, PAN_FRAMES);
  CHECK(fabsf(st.rms_l - st.rms_r) <= 1e-5f && st.rms_l > 0.03f);

  CHECK(mt_audio_pan(eng, v, 1.0f) == MT_SUCCESS);
  CHECK(mt_audio_mix(eng, pcm, PAN_FRAMES) == MT_SUCCESS);
  st = measure_stereo(pcm, PAN_FRAMES);
  CHECK(st.rms_r > 0.03f && st.rms_l == 0.0f);

  CHECK(mt_audio_pan(eng, v, -1.5f) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_audio_pan(eng, v, 1.5f) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_audio_pan(eng, v, NAN) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_audio_pan(eng, (MtVoice){999999}, 0.0f) ==
        MT_ERROR_INVALID_ARGUMENT);

  /* Hareketli uzamsal kaynak taramasi (sol -> merkez -> sag -> menzil disi). */
  const MtSpatialListener listener = {
      .position = {0.0f, 0.0f, 0.0f},
      .right = {1.0f, 0.0f, 0.0f},
  };
  static const float kXs[8] = {-8.0f, -4.0f, -2.0f, 0.0f,
                               2.0f,  4.0f,  8.0f,  25.0f};
  float prev_bal = -2.0f;
  float neg4_l = 0.0f, neg4_r = 0.0f, pos4_l = 0.0f, pos4_r = 0.0f;
  float peak_bal = 0.0f;
  for (size_t i = 0; i < 8U; ++i) {
    const MtSpatialSource src = {
        .position = {kXs[i], 2.0f, 0.0f},
        .ref_dist = 2.0f,
        .max_dist = 20.0f,
        .rolloff = 1.0f,
    };
    CHECK(mt_audio_set_spatial(eng, v, &listener, &src) == MT_SUCCESS);
    CHECK(mt_audio_mix(eng, pcm, PAN_FRAMES) == MT_SUCCESS);
    st = measure_stereo(pcm, PAN_FRAMES);
    if (i < 7U) {
      CHECK(st.rms_l + st.rms_r > 0.005f);
      const float bal = (st.rms_r - st.rms_l) / (st.rms_r + st.rms_l);
      CHECK(bal > prev_bal);
      prev_bal = bal;
      if (i == 0U)
        CHECK(bal < -0.85f);
      if (i == 1U) {
        neg4_l = st.rms_l;
        neg4_r = st.rms_r;
      }
      if (i == 3U)
        CHECK(fabsf(bal) < 0.01f);
      if (i == 5U) {
        pos4_l = st.rms_l;
        pos4_r = st.rms_r;
      }
      if (i == 6U) {
        CHECK(bal > 0.85f);
        peak_bal = bal;
      }
    } else {
      CHECK(st.max_abs == 0.0f);
    }
  }
  CHECK(fabsf(neg4_l - pos4_r) < 0.005f && fabsf(neg4_r - pos4_l) < 0.005f);

  mt_audio_destroy(eng);
  CHECK(mt_asset_release(res, wav) == MT_SUCCESS);
  return peak_bal;
}

typedef struct {
  MtResources *resources;
  MtAudio *audio;
  MtVoice voices[3];
  size_t voice_count;
  bool fail_after_voice;
  unsigned leaves;
} AudioSceneCtx;

static MtResult audio_scene_enter(MtSceneScope *scope, void *user) {
  AudioSceneCtx *ctx = user;
  ctx->voice_count = 0;
  MtAsset a0 = {0}, a1 = {0}, a2 = {0};
  CHECK(mt_scene_acquire(scope, "audio/tone.wav", MT_ASSET_BYTES, &a0) ==
        MT_SUCCESS);
  if (ctx->fail_after_voice) {
    CHECK(mt_audio_play_bus(ctx->audio, a0,
                            (MtVoiceSpec){MT_AUDIO_BUS_SFX, 0.5f, 0.0f, true},
                            &ctx->voices[ctx->voice_count++]) == MT_SUCCESS);
    MtAsset missing = {0};
    return mt_scene_acquire(scope, "audio/missing.wav", MT_ASSET_BYTES,
                            &missing);
  }
  if (ctx->resources && !ctx->audio)
    return MT_ERROR_INVALID_ARGUMENT;
  CHECK(mt_audio_play_bus(ctx->audio, a0,
                          (MtVoiceSpec){MT_AUDIO_BUS_MUSIC, 0.5f, 0.0f, true},
                          &ctx->voices[ctx->voice_count++]) == MT_SUCCESS);
  if (mt_scene_acquire(scope, "audio/tone.flac", MT_ASSET_BYTES, &a1) ==
          MT_SUCCESS &&
      mt_scene_acquire(scope, "audio/tone.mp3", MT_ASSET_BYTES, &a2) ==
          MT_SUCCESS) {
    CHECK(mt_audio_play_bus(ctx->audio, a1,
                            (MtVoiceSpec){MT_AUDIO_BUS_SFX, 0.5f, 0.0f, true},
                            &ctx->voices[ctx->voice_count++]) == MT_SUCCESS);
    CHECK(mt_audio_play_bus(ctx->audio, a2,
                            (MtVoiceSpec){MT_AUDIO_BUS_VOICE, 0.5f, 0.0f, true},
                            &ctx->voices[ctx->voice_count++]) == MT_SUCCESS);
  }
  return MT_SUCCESS;
}

static void audio_scene_step(void *user, const MtStep *step) {
  (void)user;
  (void)step;
}

static void audio_scene_leave(void *user) {
  AudioSceneCtx *ctx = user;
  for (size_t i = 0; i < ctx->voice_count; ++i) {
    if (mt_audio_playing(ctx->audio, ctx->voices[i]))
      CHECK(mt_audio_stop(ctx->audio, ctx->voices[i]) == MT_SUCCESS);
  }
  ctx->voice_count = 0;
  ++ctx->leaves;
}

static void test_scene_close_releases_audio(MtVfs *files) {
  MtResources *res = NULL;
  MtAudio *audio = NULL;
  CHECK(mt_resources_create(files, &res) == MT_SUCCESS);
  CHECK(mt_audio_create(res, MT_AUDIO_OFFLINE, &audio) == MT_SUCCESS);

  AudioSceneCtx menu = {.resources = res, .audio = audio};
  AudioSceneCtx level = {.resources = res, .audio = audio};
  AudioSceneCtx broken = {
      .resources = res, .audio = audio, .fail_after_voice = true};
  MtScene table[] = {
      {"menu", &menu, audio_scene_enter, audio_scene_step, audio_scene_leave},
      {"level", &level, audio_scene_enter, audio_scene_step, audio_scene_leave},
      {"broken", &broken, audio_scene_enter, audio_scene_step,
       audio_scene_leave},
  };
  MtScenes *scenes = NULL;
  CHECK(mt_scenes_create(res, table, 3, &scenes) == MT_SUCCESS);
  CHECK(mt_scenes_switch(scenes, "menu") == MT_SUCCESS);
  CHECK(mt_audio_voice_count(audio) == 3);
  CHECK(amplitude(audio) > 0.03f);
  const MtVoice menu_v0 = menu.voices[0];
  const MtVoice menu_v1 = menu.voices[1];
  const MtVoice menu_v2 = menu.voices[2];

  /* Basarisiz gecis menu seslerini korur, kismi sesi temizler. */
  CHECK(mt_scenes_switch(scenes, "broken") == MT_ERROR_IO);
  CHECK(broken.leaves == 1);
  CHECK(strcmp(mt_scenes_active(scenes), "menu") == 0);
  CHECK(mt_audio_voice_count(audio) == 3);
  CHECK(mt_audio_playing(audio, menu_v0) && mt_audio_playing(audio, menu_v1) &&
        mt_audio_playing(audio, menu_v2));

  /* Tek veri yolunu durdurma. */
  CHECK(mt_audio_stop_bus(audio, MT_AUDIO_BUS_SFX) == MT_SUCCESS);
  CHECK(mt_audio_voice_count(audio) == 2);
  CHECK(!mt_audio_playing(audio, menu_v1));
  const union {
    int raw;
    MtAudioBus bus;
  } invalid_bus = {.raw = 99};
  CHECK(mt_audio_stop_bus(audio, invalid_bus.bus) == MT_ERROR_INVALID_ARGUMENT);

  /* Sahne degisiminde onceki sesler birakilir, yeni sahne sesleri acilir. */
  CHECK(mt_scenes_switch(scenes, "level") == MT_SUCCESS);
  CHECK(menu.leaves == 1);
  CHECK(!mt_audio_playing(audio, menu_v0) && !mt_audio_playing(audio, menu_v2));
  CHECK(mt_audio_voice_count(audio) == 3);
  const MtVoice lvl_v0 = level.voices[0];
  CHECK(mt_audio_playing(audio, lvl_v0));

  /* Sahne yoneticisi kapaninca tum sesler ve varliklar serbest kalir. */
  mt_scenes_destroy(scenes);
  CHECK(level.leaves == 1);
  CHECK(mt_audio_voice_count(audio) == 0);
  CHECK(!mt_audio_playing(audio, lvl_v0));
  float silence[PAN_SAMPLES];
  CHECK(mt_audio_mix(audio, silence, PAN_FRAMES) == MT_SUCCESS);
  CHECK(measure_stereo(silence, PAN_FRAMES).max_abs == 0.0f);

  const MtResourceStats stats = mt_resources_stats(res);
  CHECK(stats.released == stats.loaded && stats.current_bytes == 0);

  /* Acik mt_audio_stop_all dogrulamasi (NULL guvenli + tum sesleri birakir). */
  MtAsset sw = {0}, sf = {0};
  MtVoice sv0 = {0}, sv1 = {0};
  CHECK(mt_asset_acquire(res, "audio/tone.wav", MT_ASSET_BYTES, &sw) ==
        MT_SUCCESS);
  CHECK(mt_asset_acquire(res, "audio/tone.flac", MT_ASSET_BYTES, &sf) ==
        MT_SUCCESS);
  CHECK(mt_audio_play_bus(audio, sw,
                          (MtVoiceSpec){MT_AUDIO_BUS_MUSIC, 0.5f, 0.0f, true},
                          &sv0) == MT_SUCCESS);
  CHECK(mt_audio_play_bus(audio, sf,
                          (MtVoiceSpec){MT_AUDIO_BUS_SFX, 0.5f, 0.0f, true},
                          &sv1) == MT_SUCCESS);
  CHECK(mt_asset_release(res, sw) == MT_SUCCESS);
  CHECK(mt_asset_release(res, sf) == MT_SUCCESS);
  CHECK(mt_audio_voice_count(audio) == 2);
  mt_audio_stop_all(NULL);
  mt_audio_stop_all(audio);
  CHECK(mt_audio_voice_count(audio) == 0);
  CHECK(mt_audio_mix(audio, silence, PAN_FRAMES) == MT_SUCCESS);
  CHECK(measure_stereo(silence, PAN_FRAMES).max_abs == 0.0f);
  const MtResourceStats stats2 = mt_resources_stats(res);
  CHECK(stats2.released == stats2.loaded && stats2.current_bytes == 0);

  mt_audio_destroy(audio);
  mt_resources_destroy(res);
}

int main(int argc, char **argv) {
  CHECK(argc == 2);
  MtVfs *files = NULL;
  MtResources *resources = NULL;
  MtAudio *audio = NULL;
  CHECK(mt_vfs_open(argv[1], &files) == MT_SUCCESS);
  CHECK(mt_resources_create(files, &resources) == MT_SUCCESS);
  CHECK(mt_audio_create(resources, MT_AUDIO_OFFLINE, &audio) == MT_SUCCESS);
  CHECK(amplitude(audio) == 0);
  playback(resources, audio, "audio/tone.wav");
  playback(resources, audio, "audio/tone.flac");
  playback(resources, audio, "audio/tone.mp3");
  CHECK(mt_resources_stats(resources).released == 3);
  MtAsset asset;
  MtVoice voice = {0};
  CHECK(mt_asset_acquire(resources, "config/app.toml", MT_ASSET_BYTES,
                         &asset) == MT_SUCCESS);
  CHECK(mt_audio_play(audio, asset, (MtPlayback){1, false}, &voice) ==
        MT_ERROR_IO);
  CHECK(voice.id == 0 && mt_asset_release(resources, asset) == MT_SUCCESS);
  CHECK(mt_asset_acquire(resources, "audio/tone.wav", MT_ASSET_BYTES, &asset) ==
        MT_SUCCESS);
  CHECK(mt_audio_play(audio, asset, (MtPlayback){1, false}, &voice) ==
        MT_SUCCESS);
  CHECK(mt_asset_release(resources, asset) == MT_SUCCESS);
  for (unsigned i = 0; i < 7; ++i)
    amplitude(audio);
  CHECK(!mt_audio_playing(audio, voice));
  mt_audio_collect(audio);
  CHECK(mt_resources_stats(resources).released == 5);
  mt_audio_destroy(audio);

  const float solo_diff = test_bus_solo_mute_pcm(resources);
  const float pan_bal = test_moving_spatial_stereo_pcm(resources);
  mt_resources_destroy(resources);

  const uint64_t offline_hash = test_offline_mix_determinism(files);
  test_scene_close_releases_audio(files);
  mt_vfs_close(files);
  printf("AUDIO_CORE_OK offline_hash=%016llx solo_diff=%.6f pan_bal=%.4f "
         "scene_voices=0 scene_bytes=0\n",
         (unsigned long long)offline_hash, (double)solo_diff, (double)pan_bal);
  return 0;
}
