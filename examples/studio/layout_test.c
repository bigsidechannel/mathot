#include "studio.h"
#include <math.h>
#include <stdio.h>

static bool nearf(float a, float b) { return fabsf(a - b) < 1.0f; }

static bool send_key(SDL_Keycode key) {
  SDL_Event e = {.key = {.type = SDL_EVENT_KEY_DOWN, .key = key}};
  return SDL_PushEvent(&e);
}

bool studio_check_layout(Studio *s, int step, const char *cfg_path, int mode) {
  SDL_strlcpy(s->layout_cfg_path, cfg_path, sizeof(s->layout_cfg_path));
  if (mode == 1) {
    if (step == 0) {
      if (s->app.scene.count < 3)
        return false;
      s->app.selected = 2;
      s->edit_field = 1;
      s->layout_custom = true;
      s->panel_left_w = 260.0f;
      s->panel_right_w = 310.0f;
      s->panel_bottom_h = 210.0f;
      studio_apply_layout(s);
      if (s->layout_overflow || !nearf(s->layout.hierarchy.width, 260.0f) ||
          !nearf(s->layout.inspector.width, 310.0f))
        return false;
      /* Daraltmada seçili nesne ve odak korunmalı */
      s->panel_left_w = 150.0f;
      s->panel_right_w = 200.0f;
      s->panel_bottom_h = 130.0f;
      studio_apply_layout(s);
      if (s->app.selected != 2 || s->edit_field != 1 || s->layout_overflow)
        return false;
      /* Kaydedilecek özel düzeni geri kur ve sakla */
      s->panel_left_w = 260.0f;
      s->panel_right_w = 310.0f;
      s->panel_bottom_h = 210.0f;
      studio_apply_layout(s);
      return studio_layout_save(s, cfg_path);
    }
    if (step == 2) {
      printf(
          "layout_save_ok lw=%.0f rw=%.0f vw=%.0f vh=%.0f sel=%zu focus=%d\n",
          (double)s->layout.hierarchy.width, (double)s->layout.inspector.width,
          (double)s->layout.viewport.width, (double)s->layout.viewport.height,
          s->app.selected, s->edit_field);
      fflush(stdout);
    }
    return true;
  }

  if (mode == 2) {
    if (step == 0) {
      if (studio_layout_load(s, cfg_path) != 1)
        return false;
      if (s->layout.viewport.width < 240.0f ||
          s->layout.viewport.height < 160.0f)
        return false;
      /* Küçük ekranda pencere dışına taşan düzeni dene */
      s->panel_left_w = 500.0f;
      s->panel_right_w = 500.0f;
      s->panel_bottom_h = 460.0f;
      studio_apply_layout(s);
      if (!s->layout_overflow || s->layout.viewport.width < 240.0f)
        return false;
      return send_key(SDLK_F8);
    }
    if (step == 2) {
      if (s->layout_custom || s->layout_overflow)
        return false;
      printf("layout_reload_reset_ok vw=%.0f vh=%.0f\n",
             (double)s->layout.viewport.width,
             (double)s->layout.viewport.height);
      fflush(stdout);
    }
    return true;
  }

  if (mode == 3) {
    if (step == 0) {
      if (studio_layout_load(s, cfg_path) != -1 || !s->layout_overflow)
        return false;
      return send_key(SDLK_F8);
    }
    if (step == 2) {
      if (s->layout_custom || s->layout_overflow)
        return false;
      printf("layout_corrupt_reset_ok vw=%.0f vh=%.0f\n",
             (double)s->layout.viewport.width,
             (double)s->layout.viewport.height);
      fflush(stdout);
    }
    return true;
  }

  return false;
}
