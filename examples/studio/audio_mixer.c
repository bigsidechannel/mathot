#include "engine_systems.h"

#include <SDL3/SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint64_t aud_fnv(uint64_t h, const void *data, size_t n) {
  const unsigned char *p = (const unsigned char *)data;
  for (size_t i = 0; i < n; ++i) {
    h ^= (uint64_t)p[i];
    h *= 1099511628211ULL;
  }
  return h;
}

static float clamp01(float v) {
  if (!isfinite(v) || v < 0.0f)
    return 0.0f;
  if (v > 1.0f)
    return 1.0f;
  return v;
}

static bool reserve_cues(StudioAudioMixer *mx, int need) {
  if (need <= mx->cue_capacity)
    return true;
  int cap = mx->cue_capacity > 0 ? mx->cue_capacity * 2 : 16;
  while (cap < need)
    cap *= 2;
  StudioAudioCue *next =
      SDL_realloc(mx->cues, (size_t)cap * sizeof(StudioAudioCue));
  if (!next)
    return false;
  mx->cues = next;
  mx->cue_capacity = cap;
  return true;
}

static void reset_buses(StudioAudioMixer *mx) {
  for (int i = 0; i < STUDIO_BUS_COUNT; ++i) {
    mx->buses[i] = (StudioAudioBus){.volume = 1.0f,
                                    .muted = false,
                                    .solo = false,
                                    .fade_target = 1.0f,
                                    .fade_rate = 0.0f};
  }
  mx->buses[STUDIO_BUS_MUSIC].volume = 0.75f;
  mx->buses[STUDIO_BUS_MUSIC].fade_target = 0.75f;
}

void studio_audio_mixer_init(StudioAudioMixer *mx) {
  if (!mx)
    return;
  memset(mx, 0, sizeof *mx);
  reset_buses(mx);
}

void studio_audio_mixer_clear(StudioAudioMixer *mx) {
  if (!mx)
    return;
  mx->cue_count = 0;
  mx->listener_pos = (MtVec2){0.0f, 0.0f};
  mx->duck_music = false;
  mx->bus_activity[0] = 0.0f;
  memset(mx->bus_activity, 0, sizeof mx->bus_activity);
  mx->last_stereo = (StudioStereoGain){0.0f, 0.0f};
  mx->cues_triggered = 0U;
  reset_buses(mx);
}

void studio_audio_mixer_free(StudioAudioMixer *mx) {
  if (!mx)
    return;
  SDL_free(mx->cues);
  memset(mx, 0, sizeof *mx);
}

bool studio_audio_mixer_copy(StudioAudioMixer *dst,
                             const StudioAudioMixer *src) {
  if (!dst || !src)
    return false;
  studio_audio_mixer_clear(dst);
  memcpy(dst->buses, src->buses, sizeof dst->buses);
  dst->listener_pos = src->listener_pos;
  dst->duck_music = src->duck_music;
  if (src->cue_count > 0) {
    if (!reserve_cues(dst, src->cue_count))
      return false;
    memcpy(dst->cues, src->cues,
           (size_t)src->cue_count * sizeof(StudioAudioCue));
    dst->cue_count = src->cue_count;
  }
  return true;
}

void studio_audio_mixer_move(StudioAudioMixer *dst, StudioAudioMixer *src) {
  if (!dst || !src || dst == src)
    return;
  studio_audio_mixer_free(dst);
  *dst = *src;
  memset(src, 0, sizeof *src);
}

void studio_audio_mixer_fade_bus(StudioAudioMixer *mx, StudioAudioBusId bus,
                                 float target_vol, float duration_sec) {
  if (!mx || (int)bus < 0 || bus >= STUDIO_BUS_COUNT)
    return;
  StudioAudioBus *b = &mx->buses[bus];
  b->fade_target = clamp01(target_vol);
  if (!isfinite(duration_sec) || duration_sec <= 1e-4f) {
    b->volume = b->fade_target;
    b->fade_rate = 0.0f;
  } else {
    b->fade_rate = fabsf(b->fade_target - b->volume) / duration_sec;
  }
}

void studio_audio_mixer_step(StudioAudioMixer *mx, float dt) {
  if (!mx || !isfinite(dt) || dt <= 0.0f)
    return;
  for (int i = 0; i < STUDIO_BUS_COUNT; ++i) {
    if (mx->bus_activity[i] > 0.0f) {
      mx->bus_activity[i] -= 2.2f * dt;
      if (mx->bus_activity[i] < 0.0f)
        mx->bus_activity[i] = 0.0f;
    }
    StudioAudioBus *b = &mx->buses[i];
    if (b->fade_rate <= 0.0f)
      continue;
    const float diff = b->fade_target - b->volume;
    const float step = b->fade_rate * dt;
    if (fabsf(diff) <= step) {
      b->volume = b->fade_target;
      b->fade_rate = 0.0f;
    } else {
      b->volume += (diff > 0.0f ? step : -step);
    }
    b->volume = clamp01(b->volume);
  }
}

float studio_audio_mixer_bus_gain(const StudioAudioMixer *mx,
                                  StudioAudioBusId bus) {
  if (!mx || (int)bus < 0 || bus >= STUDIO_BUS_COUNT)
    return 0.0f;
  if (mx->buses[STUDIO_BUS_MASTER].muted)
    return 0.0f;
  const float master = clamp01(mx->buses[STUDIO_BUS_MASTER].volume);
  if (bus == STUDIO_BUS_MASTER)
    return master;
  bool any_solo = false;
  for (int i = 1; i < STUDIO_BUS_COUNT; ++i) {
    if (mx->buses[i].solo)
      any_solo = true;
  }
  const StudioAudioBus *b = &mx->buses[bus];
  if (b->muted)
    return 0.0f;
  if (any_solo && !b->solo)
    return 0.0f;
  float g = master * clamp01(b->volume);
  if (bus == STUDIO_BUS_MUSIC && mx->duck_music &&
      (mx->bus_activity[STUDIO_BUS_SFX] > 0.05f ||
       mx->bus_activity[STUDIO_BUS_UI] > 0.05f)) {
    g *= 0.35f;
  }
  return g;
}

StudioStereoGain studio_audio_mixer_spatial_gain(const StudioAudioMixer *mx,
                                                 StudioAudioBusId bus,
                                                 float base_vol,
                                                 MtVec2 emitter_pos,
                                                 float max_radius) {
  const float gain = studio_audio_mixer_bus_gain(mx, bus) * clamp01(base_vol);
  if (gain <= 0.0f)
    return (StudioStereoGain){0.0f, 0.0f};
  if (!isfinite(max_radius) || max_radius <= 0.0f)
    return (StudioStereoGain){gain, gain};
  const float dx = emitter_pos.x - mx->listener_pos.x;
  const float dy = emitter_pos.y - mx->listener_pos.y;
  const float dist = sqrtf(dx * dx + dy * dy);
  if (dist >= max_radius)
    return (StudioStereoGain){0.0f, 0.0f};
  const float atten = 1.0f - (dist / max_radius);
  float pan = dx / max_radius;
  if (pan < -1.0f)
    pan = -1.0f;
  if (pan > 1.0f)
    pan = 1.0f;
  const float l = gain * atten * (pan <= 0.0f ? 1.0f : 1.0f - pan);
  const float r = gain * atten * (pan >= 0.0f ? 1.0f : 1.0f + pan);
  return (StudioStereoGain){l, r};
}

void studio_audio_mix_add_stereo(float *dst_stereo, const float *src_stereo,
                                 int frames, StudioStereoGain gain) {
  if (!dst_stereo || !src_stereo || frames <= 0)
    return;
  const float gl = isfinite(gain.left) ? gain.left : 0.0f;
  const float gr = isfinite(gain.right) ? gain.right : 0.0f;
  for (int i = 0; i < frames; ++i) {
    dst_stereo[i * 2] += src_stereo[i * 2] * gl;
    dst_stereo[i * 2 + 1] += src_stereo[i * 2 + 1] * gr;
  }
}

void studio_audio_mix_stats(const float *stereo, int frames,
                            StudioAudioMixStats *out) {
  if (!out)
    return;
  memset(out, 0, sizeof *out);
  if (!stereo || frames <= 0)
    return;
  uint64_t h = UINT64_C(14695981039346656037);
  double sum_l = 0.0;
  double sum_r = 0.0;
  float max_abs = 0.0f;
  for (int i = 0; i < frames; ++i) {
    float l = stereo[i * 2];
    float r = stereo[i * 2 + 1];
    if (l == 0.0f)
      l = 0.0f;
    if (r == 0.0f)
      r = 0.0f;
    h = aud_fnv(h, &l, sizeof l);
    h = aud_fnv(h, &r, sizeof r);
    sum_l += (double)l * l;
    sum_r += (double)r * r;
    const float al = fabsf(l);
    const float ar = fabsf(r);
    if (al > max_abs)
      max_abs = al;
    if (ar > max_abs)
      max_abs = ar;
  }
  const float rms_l = (float)sqrt(sum_l / (double)frames);
  const float rms_r = (float)sqrt(sum_r / (double)frames);
  out->rms_left = rms_l;
  out->rms_right = rms_r;
  out->balance =
      (rms_l + rms_r) > 1e-8f ? (rms_r - rms_l) / (rms_r + rms_l) : 0.0f;
  out->max_abs = max_abs;
  out->sample_hash = h;
  out->frames = frames;
}

int studio_audio_mixer_find_cue(const StudioAudioMixer *mx,
                                const char *event_name) {
  if (!mx || !event_name || !event_name[0])
    return -1;
  for (int i = 0; i < mx->cue_count; ++i) {
    if (strcmp(mx->cues[i].event_name, event_name) == 0)
      return i;
  }
  return -1;
}

int studio_audio_mixer_set_cue(StudioAudioMixer *mx, StudioAudioCue cue) {
  if (!mx || !cue.event_name[0] || !cue.asset_path[0] || (int)cue.bus < 0 ||
      cue.bus >= STUDIO_BUS_COUNT)
    return -1;
  cue.volume = clamp01(cue.volume);
  if (!isfinite(cue.pitch) || cue.pitch < 0.25f)
    cue.pitch = 1.0f;
  if (cue.pitch > 4.0f)
    cue.pitch = 4.0f;
  if (!isfinite(cue.spatial_radius) || cue.spatial_radius < 0.0f)
    cue.spatial_radius = 0.0f;
  int idx = studio_audio_mixer_find_cue(mx, cue.event_name);
  if (idx < 0) {
    if (!reserve_cues(mx, mx->cue_count + 1))
      return -1;
    idx = mx->cue_count++;
  }
  mx->cues[idx] = cue;
  return idx;
}

bool studio_audio_mixer_remove_cue(StudioAudioMixer *mx,
                                   const char *event_name) {
  const int idx = studio_audio_mixer_find_cue(mx, event_name);
  if (idx < 0)
    return false;
  if (idx + 1 < mx->cue_count) {
    memmove(&mx->cues[idx], &mx->cues[idx + 1],
            (size_t)(mx->cue_count - idx - 1) * sizeof(StudioAudioCue));
  }
  mx->cue_count--;
  return true;
}

bool studio_audio_mixer_is_default(const StudioAudioMixer *mx) {
  if (!mx)
    return true;
  if (mx->cue_count > 0 || mx->duck_music)
    return false;
  for (int i = 0; i < STUDIO_BUS_COUNT; ++i) {
    const float expected_vol = (i == STUDIO_BUS_MUSIC) ? 0.75f : 1.0f;
    if (mx->buses[i].muted || mx->buses[i].solo ||
        fabsf(mx->buses[i].volume - expected_vol) > 1e-4f)
      return false;
  }
  return true;
}

uint64_t studio_audio_mixer_hash(const StudioAudioMixer *mx, uint64_t seed) {
  if (!mx)
    return seed;
  uint64_t h = aud_fnv(seed, mx->buses, sizeof mx->buses);
  h = aud_fnv(h, &mx->duck_music, sizeof mx->duck_music);
  h = aud_fnv(h, &mx->cue_count, sizeof mx->cue_count);
  for (int i = 0; i < mx->cue_count; ++i) {
    const StudioAudioCue *c = &mx->cues[i];
    h = aud_fnv(h, c->event_name, strlen(c->event_name));
    h = aud_fnv(h, c->asset_path, strlen(c->asset_path));
    h = aud_fnv(h, &c->bus, sizeof c->bus);
    h = aud_fnv(h, &c->volume, sizeof c->volume);
    h = aud_fnv(h, &c->pitch, sizeof c->pitch);
    h = aud_fnv(h, &c->spatial_radius, sizeof c->spatial_radius);
    h = aud_fnv(h, &c->loop, sizeof c->loop);
  }
  return h;
}

bool studio_audio_mixer_write_fp(const StudioAudioMixer *mx, FILE *fp) {
  if (!mx || !fp)
    return false;
  bool ok = fprintf(fp, "mathot-audio-v1\n") >= 0;
  if (ok && mx->duck_music)
    ok = fprintf(fp, "duck=1\n") >= 0;
  for (int i = 0; ok && i < STUDIO_BUS_COUNT; ++i) {
    ok = fprintf(fp, "bus=%d %.3f %d %d\n", i, (double)mx->buses[i].volume,
                 mx->buses[i].muted ? 1 : 0, mx->buses[i].solo ? 1 : 0) >= 0;
  }
  for (int i = 0; ok && i < mx->cue_count; ++i) {
    const StudioAudioCue *c = &mx->cues[i];
    ok =
        fprintf(fp, "cue=%s|%s|%d|%.3f|%.3f|%.2f|%d\n", c->event_name,
                c->asset_path, (int)c->bus, (double)c->volume, (double)c->pitch,
                (double)c->spatial_radius, c->loop ? 1 : 0) >= 0;
  }
  return ok;
}

bool studio_audio_mixer_save(const StudioAudioMixer *mx,
                             const char *scene_path) {
  if (!mx || !scene_path || !scene_path[0])
    return false;
  char dst[1100], tmp[1120];
  if (SDL_snprintf(dst, sizeof dst, "%s.audio", scene_path) >=
          (int)sizeof dst ||
      SDL_snprintf(tmp, sizeof tmp, "%s.tmp", dst) >= (int)sizeof tmp)
    return false;
  FILE *fp = fopen(tmp, "wb");
  if (!fp)
    return false;
  bool ok = studio_audio_mixer_write_fp(mx, fp);
  if (ok && fflush(fp) != 0)
    ok = false;
  if (fclose(fp) != 0)
    ok = false;
  if (!ok) {
    (void)SDL_RemovePath(tmp);
    return false;
  }
  if (!SDL_RenamePath(tmp, dst)) {
    (void)SDL_RemovePath(tmp);
    return false;
  }
  return true;
}

static bool split_tok(const char **p, char *out, size_t cap, bool last) {
  const char *s = *p;
  const char *end = last ? strpbrk(s, "\r\n") : strchr(s, '|');
  if (!end) {
    if (!last)
      return false;
    end = s + strlen(s);
  }
  const size_t n = (size_t)(end - s);
  if (n >= cap)
    return false;
  memcpy(out, s, n);
  out[n] = '\0';
  *p = last ? end : end + 1;
  return true;
}

static bool only_ws_tail(const char *s) {
  while (s && *s) {
    if (*s != ' ' && *s != '\t' && *s != '\r' && *s != '\n')
      return false;
    ++s;
  }
  return true;
}

static bool parse_strict_int(const char *tok, int *out) {
  if (!tok || !tok[0] || !out)
    return false;
  char *end = NULL;
  const long v = strtol(tok, &end, 10);
  if (end == tok || !only_ws_tail(end) || v < -1000000L || v > 1000000L)
    return false;
  *out = (int)v;
  return true;
}

static bool parse_strict_float(const char *tok, float *out) {
  if (!tok || !tok[0] || !out)
    return false;
  char *end = NULL;
  const float v = strtof(tok, &end);
  if (end == tok || !only_ws_tail(end) || !isfinite(v))
    return false;
  *out = v;
  return true;
}

int studio_audio_mixer_load(StudioAudioMixer *mx, const char *scene_path) {
  if (!mx || !scene_path || !scene_path[0])
    return -1;
  char src[1100];
  if (SDL_snprintf(src, sizeof src, "%s.audio", scene_path) >= (int)sizeof src)
    return -1;
  FILE *fp = fopen(src, "rb");
  if (!fp)
    return 0;
  char line[512];
  if (!fgets(line, sizeof line, fp) ||
      strncmp(line, "mathot-audio-v1", 15) != 0 ||
      (line[15] != '\n' && line[15] != '\r' && line[15] != '\0')) {
    fclose(fp);
    return -1;
  }
  StudioAudioMixer parsed;
  studio_audio_mixer_init(&parsed);
  bool ok = true;
  while (ok && fgets(line, sizeof line, fp)) {
    if (line[0] == '\n' || line[0] == '\r' || line[0] == '#')
      continue;
    if (strncmp(line, "duck=", 5) == 0) {
      int dv = -1;
      if (!parse_strict_int(line + 5, &dv) || (dv != 0 && dv != 1))
        ok = false;
      else
        parsed.duck_music = dv != 0;
    } else if (strncmp(line, "bus=", 4) == 0) {
      int id = -1, m = 0, s = 0, used = 0;
      float v = 1.0f;
      if (sscanf(line + 4, "%d %f %d %d %n", &id, &v, &m, &s, &used) != 4 ||
          !only_ws_tail(line + 4 + used) || id < 0 || id >= STUDIO_BUS_COUNT ||
          !isfinite(v) || v < 0.0f || v > 1.0f || (m != 0 && m != 1) ||
          (s != 0 && s != 1)) {
        ok = false;
      } else {
        parsed.buses[id].volume = v;
        parsed.buses[id].fade_target = v;
        parsed.buses[id].muted = m != 0;
        parsed.buses[id].solo = s != 0;
      }
    } else if (strncmp(line, "cue=", 4) == 0) {
      const char *p = line + 4;
      char tok[64];
      StudioAudioCue c = {0};
      int bus = 0, lp = 0;
      if (!split_tok(&p, c.event_name, sizeof c.event_name, false) ||
          !split_tok(&p, c.asset_path, sizeof c.asset_path, false) ||
          !split_tok(&p, tok, sizeof tok, false) ||
          !parse_strict_int(tok, &bus) || bus < 0 || bus >= STUDIO_BUS_COUNT ||
          !split_tok(&p, tok, sizeof tok, false) ||
          !parse_strict_float(tok, &c.volume) || c.volume < 0.0f ||
          c.volume > 1.0f || !split_tok(&p, tok, sizeof tok, false) ||
          !parse_strict_float(tok, &c.pitch) || c.pitch < 0.25f ||
          c.pitch > 4.0f || !split_tok(&p, tok, sizeof tok, false) ||
          !parse_strict_float(tok, &c.spatial_radius) ||
          c.spatial_radius < 0.0f || !split_tok(&p, tok, sizeof tok, true) ||
          !parse_strict_int(tok, &lp) || (lp != 0 && lp != 1)) {
        ok = false;
      } else {
        c.bus = (StudioAudioBusId)bus;
        c.loop = lp != 0;
        if (studio_audio_mixer_set_cue(&parsed, c) < 0)
          ok = false;
      }
    } else {
      ok = false;
    }
  }
  fclose(fp);
  if (!ok) {
    studio_audio_mixer_free(&parsed);
    return -1;
  }
  studio_audio_mixer_move(mx, &parsed);
  return 1;
}
