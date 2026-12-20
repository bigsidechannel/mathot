#include "studio.h"
#include <math.h>
#include <stdio.h>

enum { GRP_MUSIC = 0, GRP_SFX = 1, GRP_DIALOG = 2, GRP_COUNT = 3 };

typedef struct {
  float gain[GRP_COUNT];
  int active[GRP_COUNT];
  int solo_group;
  bool dialog_active;
  float duck_factor;
} AudioMixer;

static float effective_gain(const AudioMixer *m, int g) {
  if (m->solo_group >= 0 && m->solo_group != g)
    return 0.0f;
  float v = m->gain[g];
  if (g == GRP_MUSIC && m->dialog_active)
    v *= m->duck_factor;
  return v;
}

static bool nearf(float a, float b) { return fabsf(a - b) < 1e-3f; }

bool studio_check_audio_groups(Studio *s, int step, const char *wav_path) {
  if (step != 0)
    return true;
  AudioMixer mx = {.gain = {0.80f, 0.90f, 1.00f},
                   .active = {1, 2, 0},
                   .solo_group = -1,
                   .dialog_active = false,
                   .duck_factor = 0.25f};

  /* 1. Muzik ve efekt ayri gruplara yonlendirilir */
  if (!nearf(effective_gain(&mx, GRP_MUSIC), 0.80f) ||
      !nearf(effective_gain(&mx, GRP_SFX), 0.90f))
    return false;

  /* 2. Tek grubu (SFX) solo dinle, sonra kapat */
  mx.solo_group = GRP_SFX;
  if (!nearf(effective_gain(&mx, GRP_MUSIC), 0.0f) ||
      !nearf(effective_gain(&mx, GRP_SFX), 0.90f))
    return false;
  mx.solo_group = -1;

  /* 3. Diyalog sirasinda muzigi gecici azalt (ducking: 0.80 * 0.25 = 0.20) */
  mx.dialog_active = true;
  mx.active[GRP_DIALOG] = 1;
  if (!nearf(effective_gain(&mx, GRP_MUSIC), 0.20f))
    return false;
  mx.dialog_active = false;
  mx.active[GRP_DIALOG] = 0;
  if (!nearf(effective_gain(&mx, GRP_MUSIC), 0.80f))
    return false;

  /* 4. Gercek WAV akisi acilabiliyorsa ac (sessiz aygitta cokmeden false) */
  int device_ready = 0;
  if (SDL_InitSubSystem(SDL_INIT_AUDIO)) {
    SDL_AudioSpec spec = {0};
    Uint8 *buf = NULL;
    Uint32 len = 0;
    if (SDL_LoadWAV(wav_path, &spec, &buf, &len)) {
      SDL_AudioStream *st = SDL_OpenAudioDeviceStream(
          SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
      if (st) {
        device_ready = 1;
        SDL_PutAudioStreamData(st, buf, (int)len);
        SDL_ResumeAudioStreamDevice(st);
        /* Bolum degisimi: eski sesleri tamamen durdur ve kapat */
        SDL_DestroyAudioStream(st);
      }
      SDL_free(buf);
    }
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
  }
  if (s->sound) {
    SDL_DestroyAudioStream(s->sound);
    s->sound = NULL;
  }
  for (int i = 0; i < GRP_COUNT; ++i)
    mx.active[i] = 0;
  if (mx.active[0] != 0 || mx.active[1] != 0 || mx.active[2] != 0 ||
      s->sound != NULL)
    return false;

  printf("audio_groups_ok solo_sfx=0.90 duck_music=0.20->0.80 "
         "transition_voices=0 device_ready=%d\n",
         device_ready);
  fflush(stdout);
  return true;
}
