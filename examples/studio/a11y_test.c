#include "studio.h"
#include <math.h>
#include <stdio.h>

static bool nearf(float a, float b) { return fabsf(a - b) < 1e-2f; }

static bool send_key(SDL_Keycode key) {
  SDL_Event e = {.key = {.type = SDL_EVENT_KEY_DOWN, .key = key}};
  return SDL_PushEvent(&e);
}

static bool send_text(const char *txt) {
  SDL_Event e = {.text = {.type = SDL_EVENT_TEXT_INPUT, .text = txt}};
  return SDL_PushEvent(&e);
}

static bool check_turkish_glyphs(const Studio *s) {
  const Uint32 tr[] = {0x00E7, 0x011F, 0x0131, 0x00F6, 0x015F, 0x00FC,
                       0x00C7, 0x011E, 0x0130, 0x00D6, 0x015E, 0x00DC};
  for (size_t i = 0; i < sizeof(tr) / sizeof(tr[0]); ++i) {
    int g = studio_glyph(tr[i]);
    if (g < 0 || s->advances[0][g] <= 0)
      return false;
  }
  return true;
}

static bool check_hits_in_bounds(const Studio *s) {
  if (s->hit_count <= 0)
    return false;
  const float w = (float)s->app.width;
  const float h = (float)s->app.height;
  for (int i = 0; i < s->hit_count; ++i) {
    const MtRect r = s->hits[i].area;
    if (r.width <= 0.0f || r.height <= 0.0f || r.x < -1.0f || r.y < -1.0f ||
        r.x + r.width > w + 1.0f || r.y + r.height > h + 1.0f)
      return false;
  }
  return true;
}

bool studio_check_a11y(Studio *s, int step, const char *proj_dir, int scale) {
  static float orig_x = 0.0f;
  if (step == 0) {
    int pw = 0, ph = 0;
    SDL_GetWindowSizeInPixels(s->window, &pw, &ph);
    float dens = SDL_GetWindowPixelDensity(s->window);
    if (fabsf(dens - (float)scale) > 0.05f || pw != 1360 * scale ||
        ph != 824 * scale)
      return false;
    if (!check_turkish_glyphs(s) || !check_hits_in_bounds(s))
      return false;
    if (!studio_new_project(s, proj_dir, "Klavye Erişim"))
      return false;
    MtEditorNode a = {
        .id = s->app.next_id++,
        .visible = true,
        .transform = {.translation = {-1.0f, 0.0f}, .scale = {1.0f, 1.0f}}};
    SDL_strlcpy(a.name, "Birinci", sizeof(a.name));
    SDL_strlcpy(a.asset, "sprites/player.png", sizeof(a.asset));
    MtEditorNode b = {
        .id = s->app.next_id++,
        .visible = true,
        .transform = {.translation = {1.0f, 0.0f}, .scale = {1.0f, 1.0f}}};
    SDL_strlcpy(b.name, "İkinci", sizeof(b.name));
    SDL_strlcpy(b.asset, "sprites/eksik_varlik.png", sizeof(b.asset));
    if (mt_editor_scene_add(&s->app.scene, a) != MT_SUCCESS ||
        mt_editor_scene_add(&s->app.scene, b) != MT_SUCCESS)
      return false;
    s->app.selected = 0;
    orig_x = b.transform.translation.x;
    if (mt_editor_history_push(s->app.history, &s->app.scene, 0) != MT_SUCCESS)
      return false;
    /* Fare kullanmadan Down ile ikinci nesneyi seç */
    return send_key(SDLK_DOWN);
  }
  if (!s->focus_visible || s->focus_rect.width <= 0.0f ||
      s->focus_rect.height <= 0.0f)
    return false;
  if (step == 1) {
    if (s->app.selected != 1 || !s->non_color_error_drawn)
      return false;
    /* F2 ile yeniden adlandırma aç */
    return send_key(SDLK_F2);
  }
  if (step == 2) {
    if (!s->editing || s->edit_field != -1)
      return false;
    return send_text("Şehir_Öncü") && send_key(SDLK_RETURN);
  }
  if (step == 3) {
    if (s->editing || SDL_strcmp(s->app.scene.nodes[1].name, "Şehir_Öncü") != 0)
      return false;
    /* F3 ile X özelliğini değiştir */
    return send_key(SDLK_F3);
  }
  if (step == 4) {
    if (!s->editing || s->edit_field != 0)
      return false;
    return send_text("3.25") && send_key(SDLK_RETURN);
  }
  if (step == 5) {
    if (!nearf(s->app.scene.nodes[1].transform.translation.x, 3.25f))
      return false;
    /* Z ile geri al */
    return send_key(SDLK_Z);
  }
  if (step == 6) {
    if (!nearf(s->app.scene.nodes[1].transform.translation.x, orig_x))
      return false;
    /* S ile kaydet */
    return send_key(SDLK_S);
  }
  if (step == 7) {
    if (studio_dirty(s) || !check_hits_in_bounds(s))
      return false;
    printf("a11y_ok scale=%d surface=%ux%u name=%s x=%.2f focus=%.0fx%.0f "
           "non_color_err=%d hits=%d\n",
           scale, s->app.width, s->app.height, s->app.scene.nodes[1].name,
           (double)s->app.scene.nodes[1].transform.translation.x,
           (double)s->focus_rect.width, (double)s->focus_rect.height,
           s->non_color_error_drawn ? 1 : 0, s->hit_count);
    fflush(stdout);
  }
  return true;
}
