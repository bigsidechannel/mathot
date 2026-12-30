#include "studio.h"
#include <math.h>
#include <stdio.h>

static bool push_key(SDL_Keycode code) {
  SDL_Event e = {.key = {.type = SDL_EVENT_KEY_DOWN, .key = code, .down = 1}};
  return SDL_PushEvent(&e);
}

static int window_count(void) {
  int n = 0;
  SDL_Window **list = SDL_GetWindows(&n);
  SDL_free(list);
  return n;
}

static int live_textures(const Studio *s) {
  int total = s->valley.id ? 1 : 0;
  for (int i = 0; i < s->count; ++i)
    if (s->media[i].texture.id)
      ++total;
  for (int f = 0; f < 3; ++f)
    for (int i = 0; i < GLYPHS; ++i)
      if (s->glyph[f][i].id)
        ++total;
  for (int i = 0; i < ICONS; ++i)
    if (s->icons[i].id)
      ++total;
  return total;
}

static bool input_clean(const Studio *s) {
  return !s->editing && !s->app.dragging && !s->pan && !s->picking_parent &&
         s->drag_asset < 0 && s->field < 0;
}

/* 20 ardışık tur × 7 adım + 1 başlangıç = 141 adım:
 * Her tur: oynat -> ilerlet -> duraklat -> duraklatmada sabit -> tek adım ->
 * sürdür -> durdur ve pencere/giriş/ses/kaynak sayılarını karşılaştır. */
bool studio_check_preview(Studio *s, int step, const char *wav_path) {
  static int base_windows = 0;
  static int base_textures = 0;
  static float base_goal_y = 0.0f;
  static uint64_t paused_steps = 0;
  static uint64_t paused_ns = 0;
  static Media *wav_media = NULL;

  const MtEditorApp *a = &s->app;
  if (step == 0) {
    studio_import(s, wav_path);
    wav_media = studio_find(s, "assets/tone.wav");
    if (!wav_media || !wav_media->audio)
      return false;
    base_windows = window_count();
    base_textures = live_textures(s);
    base_goal_y = a->scene.nodes[5].transform.translation.y;
    if (base_windows != 1 || !input_clean(s) || s->sound != NULL)
      return false;
    /* Ses önizlemesi başlat; oynatmaya geçince temiz kapanmalı. */
    if (!studio_listen(s, wav_media) || s->sound == NULL)
      return false;
    return push_key(SDLK_SPACE);
  }

  const int idx = step - 1;
  const int round = idx / 7;
  const int sub = idx % 7;

  if (sub == 0) {
    /* Oynat başladı; ses temizlendi; 1 kare sonra adım atmış olmalı. */
    return a->playing && a->preview.mode == MT_PREVIEW_PLAYING &&
           a->preview.runtime.count == a->scene.count &&
           a->preview.step_count >= 1 && s->sound == NULL && !studio_dirty(s) &&
           push_key(SDLK_P);
  }
  if (sub == 1) {
    /* Duraklatıldı. */
    if (!a->playing || a->preview.mode != MT_PREVIEW_PAUSED)
      return false;
    paused_steps = a->preview.step_count;
    paused_ns = a->preview.elapsed_ns;
    const uint64_t remaining = s->tick_remainder_ns;
    return studio_project_advance(s, UINT64_MAX, 1, 0) &&
           remaining == s->tick_remainder_ns;
  }
  if (sub == 2) {
    /* Duraklatmada zaman ilerlemedi; şimdi tek sabit adım (.) bas. */
    if (!a->playing || a->preview.mode != MT_PREVIEW_PAUSED ||
        a->preview.step_count != paused_steps ||
        a->preview.elapsed_ns != paused_ns)
      return false;
    return push_key(SDLK_PERIOD);
  }
  if (sub == 3) {
    /* Tek adım tam +1 adım ve +16666667 ns ilerledi; şimdi sürdür (P). */
    if (!a->playing || a->preview.mode != MT_PREVIEW_PAUSED ||
        a->preview.step_count != paused_steps + 1 ||
        a->preview.elapsed_ns != paused_ns + UINT64_C(16666667))
      return false;
    return push_key(SDLK_P);
  }
  if (sub == 4) {
    /* Sürdürülüyor; kristal hareket ediyor, düzenlenen sahne değişmedi. */
    if (!a->playing || a->preview.mode != MT_PREVIEW_PLAYING ||
        a->preview.step_count <= paused_steps + 1 ||
        fabsf(a->scene.nodes[5].transform.translation.y - base_goal_y) > 1e-6f)
      return false;
    /* Çok uzun beklemede tek kare sınırı aşılmamalı. Kalan küçük
     * kesir korunmalı, sonraki kareye ek adım sarkmamalı. */
    const uint64_t before = a->preview.step_count;
    const uint64_t remaining = s->tick_remainder_ns;
    if (!studio_project_advance(s, UINT64_MAX, 0, 0) ||
        a->preview.step_count != before + STUDIO_MAX_TICKS ||
        !studio_project_advance(s, 0, 0, 0) ||
        a->preview.step_count != before + STUDIO_MAX_TICKS ||
        s->tick_remainder_ns != remaining)
      return false;
    return push_key(SDLK_SPACE);
  }
  if (sub == 5) {
    /* Durduruldu: runtime serbest, pencere/giriş/ses/kaynak sayıları eşit. */
    if (a->playing || s->tick_remainder_ns ||
        a->preview.mode != MT_PREVIEW_STOPPED ||
        a->preview.runtime.nodes != NULL || a->preview.runtime.count != 0 ||
        window_count() != base_windows || live_textures(s) != base_textures ||
        s->sound != NULL || !input_clean(s) || studio_dirty(s) ||
        fabsf(a->scene.nodes[5].transform.translation.y - base_goal_y) > 1e-6f)
      return false;
    if (round == 19) {
      printf("preview_ok rounds=20 windows=%d textures=%d audio=0 dirty=0\n",
             base_windows, base_textures);
      return true;
    }
    return studio_listen(s, wav_media) && s->sound != NULL;
  }
  /* sub == 6: sonraki tur için oynatmayı başlat. */
  return round < 19 ? push_key(SDLK_SPACE) : true;
}
