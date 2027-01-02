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
    const MtRect r = s->edit->hits[i].area;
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

static bool rects_overlap(MtRect a, MtRect b) {
  return a.x < b.x + b.width && a.x + a.width > b.x && a.y < b.y + b.height &&
         a.y + a.height > b.y;
}

static bool push_drop_file(const char *path) {
  SDL_Event e = {.drop = {.type = SDL_EVENT_DROP_FILE, .data = path}};
  return SDL_PushEvent(&e);
}

static bool check_shelf_no_overlap(const Studio *s) {
  if (!s->browser_hint_visible || s->browser_hint_rect.width < 90.0f ||
      s->browser_hint_rect.height <= 0.0f)
    return false;
  const float w = (float)s->app.width;
  const float h = (float)s->app.height;
  const MtRect hint = s->browser_hint_rect;
  if (hint.x < 0.0f || hint.y < 0.0f || hint.x + hint.width > w + 1.0f ||
      hint.y + hint.height > h + 1.0f)
    return false;
  MtRect shelf[64];
  int shelf_n = 0;
  int tab_count = 0;
  int cat_count = 0;
  int folder_count = 0;
  for (int i = 0; i < s->hit_count; ++i) {
    const Action act = s->edit->hits[i].action;
    if (act != BOTTOM_TAB && act != FILTER && act != FOLDER_SELECT &&
        act != FOLDER_TOGGLE && act != FOLDER_SCROLL && act != BROWSER_PREV &&
        act != BROWSER_NEXT && act != ASSET && act != ASSET_SEARCH &&
        act != ASSET_SEARCH_CLEAR)
      continue;
    if (act == BOTTOM_TAB)
      ++tab_count;
    if (act == FILTER)
      ++cat_count;
    if (act == FOLDER_SELECT)
      ++folder_count;
    const MtRect r = s->edit->hits[i].area;
    if (rects_overlap(r, hint))
      return false;
    for (int j = 0; j < shelf_n; ++j)
      if (rects_overlap(r, shelf[j]))
        return false;
    if (shelf_n < 64)
      shelf[shelf_n++] = r;
  }
  return tab_count == STUDIO_BOTTOM_TAB_COUNT && cat_count == 3 &&
         folder_count >= 1 && check_hits_in_bounds(s);
}

bool studio_check_shelf(Studio *s, int step, int scale, char **args) {
  const char *proj_dir = args[0];
  const char *png_path = args[1];
  const char *wav_path = args[2];
  if (step == 0) {
    int lw = 0, lh = 0, pw = 0, ph = 0;
    SDL_GetWindowSize(s->window, &lw, &lh);
    SDL_GetWindowSizeInPixels(s->window, &pw, &ph);
    const float dens = SDL_GetWindowPixelDensity(s->window);
    if (fabsf(dens - (float)scale) > 0.05f || pw != lw * scale ||
        ph != lh * scale)
      return false;
    if (!check_shelf_no_overlap(s) ||
        !studio_new_project(s, proj_dir, "Raf Kontrol"))
      return false;
    return push_drop_file(png_path) && push_drop_file(wav_path);
  }
  if (step == 1) {
    if (!studio_find(s, "assets/red.png") ||
        !studio_find(s, "assets/tone.wav") || !check_shelf_no_overlap(s))
      return false;
    return studio_test_click(s, BOTTOM_TAB, STUDIO_BOTTOM_TAB_SYSTEMS);
  }
  if (step == 2) {
    MtVec2 pt;
    if (s->filter != 5 || !studio_test_hit(s, FX_LIFE_INC, 0, &pt))
      return false;
    return studio_test_click(s, BOTTOM_TAB, STUDIO_BOTTOM_TAB_RULES);
  }
  if (step == 3) {
    MtVec2 pt;
    if (s->filter != 6 || !studio_test_hit(s, RULE_ADD_MOVE, 0, &pt))
      return false;
    return studio_test_click(s, BOTTOM_TAB, STUDIO_BOTTOM_TAB_ASSETS);
  }
  if (step == 4) {
    if (s->filter != 0 || !check_shelf_no_overlap(s))
      return false;
    printf("shelf_ok scale=%d size=%ux%u hint=%.0f,%.0f,%.0fx%.0f tabs=5 "
           "cats=3 overlap=0\n",
           scale, s->app.width, s->app.height, (double)s->browser_hint_rect.x,
           (double)s->browser_hint_rect.y, (double)s->browser_hint_rect.width,
           (double)s->browser_hint_rect.height);
    fflush(stdout);
    return true;
  }
  return false;
}
