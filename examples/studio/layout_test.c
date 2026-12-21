#include "studio.h"
#include <math.h>
#include <stdio.h>

static bool nearf(float a, float b) { return fabsf(a - b) < 1.0f; }

static bool send_key(SDL_Keycode key) {
  SDL_Event e = {.key = {.type = SDL_EVENT_KEY_DOWN, .key = key}};
  return SDL_PushEvent(&e);
}

bool studio_check_layout(Studio *s, int step, const char *cfg_path, int mode) {
  static float init_lw = 0.0f, init_rw = 0.0f, init_bh = 0.0f;
  static MtVec2 orig_pos = {0};
  const float d = SDL_GetWindowPixelDensity(s->window);
  SDL_strlcpy(s->layout_cfg_path, cfg_path, sizeof(s->layout_cfg_path));
  if (mode == 1) {
    if (step == 0) {
      if (s->app.scene.count < 3)
        return false;
      s->app.selected = 2;
      s->edit_field = 1;
      orig_pos = s->app.scene.nodes[2].transform.translation;
      init_lw = s->layout.hierarchy.width;
      init_rw = s->layout.inspector.width;
      init_bh = s->layout.statusbar.y -
                (s->layout.viewport.y + s->layout.viewport.height);
      const float sx = s->layout.viewport.x / d;
      const float sy = (s->layout.viewport.y + 80.0f) / d;
      return studio_test_drag((MtVec2){sx, sy}, (MtVec2){sx + 40.0f / d, sy},
                              SDL_BUTTON_LEFT);
    }
    if (step == 1) {
      if (!s->layout_custom || s->layout_overflow ||
          !nearf(s->layout.hierarchy.width, init_lw + 40.0f) ||
          s->app.selected != 2 || s->edit_field != 1 ||
          !nearf(s->app.scene.nodes[2].transform.translation.x, orig_pos.x))
        return false;
      const float sx = s->layout.inspector.x / d;
      const float sy = (s->layout.inspector.y + 80.0f) / d;
      return studio_test_drag((MtVec2){sx, sy}, (MtVec2){sx - 30.0f / d, sy},
                              SDL_BUTTON_LEFT);
    }
    if (step == 2) {
      if (s->layout_overflow ||
          !nearf(s->layout.inspector.width, init_rw + 30.0f) ||
          s->app.selected != 2 || s->edit_field != 1 ||
          !nearf(s->app.scene.nodes[2].transform.translation.x, orig_pos.x))
        return false;
      const float sx = (s->layout.viewport.x + 80.0f) / d;
      const float sy = (s->layout.viewport.y + s->layout.viewport.height) / d;
      return studio_test_drag((MtVec2){sx, sy}, (MtVec2){sx, sy - 30.0f / d},
                              SDL_BUTTON_LEFT);
    }
    if (step == 3) {
      const float bh = s->layout.statusbar.y -
                       (s->layout.viewport.y + s->layout.viewport.height);
      MtVec2 pt;
      if (s->layout_overflow || !nearf(bh, init_bh + 30.0f) ||
          s->app.selected != 2 || s->edit_field != 1 ||
          !nearf(s->app.scene.nodes[2].transform.translation.x, orig_pos.x) ||
          !studio_test_world_point(s, orig_pos, &pt) ||
          !SDL_GetPathInfo(cfg_path, NULL))
        return false;
      printf("layout_save_ok lw=%.0f rw=%.0f bh=%.0f vw=%.0f vh=%.0f sel=%zu "
             "focus=%d\n",
             (double)s->layout.hierarchy.width,
             (double)s->layout.inspector.width, (double)bh,
             (double)s->layout.viewport.width,
             (double)s->layout.viewport.height, s->app.selected, s->edit_field);
      fflush(stdout);
      return true;
    }
    return false;
  }

  if (mode == 2) {
    static float pre_vw = 0.0f, pre_vh = 0.0f;
    if (step == 0) {
      if (studio_layout_load(s, cfg_path) != 1)
        return false;
      if (s->layout.viewport.width < 240.0f ||
          s->layout.viewport.height < 160.0f)
        return false;
      pre_vw = s->layout.viewport.width;
      pre_vh = s->layout.viewport.height;
      /* F9/F10/F11 gizleme + F12 kenar takası -> dosyada saklanmalı. */
      return send_key(SDLK_F9) && send_key(SDLK_F10) && send_key(SDLK_F11) &&
             send_key(SDLK_F12);
    }
    if (step == 1) {
      if (!s->hide_left || !s->hide_right || !s->hide_bottom ||
          !s->swap_sides || s->layout.viewport.width <= pre_vw + 200.0f ||
          s->layout.viewport.height <= pre_vh + 100.0f)
        return false;
      s->hide_left = s->hide_right = s->hide_bottom = s->swap_sides = false;
      if (studio_layout_load(s, cfg_path) != 1 || !s->hide_left ||
          !s->hide_right || !s->hide_bottom || !s->swap_sides)
        return false;
      /* Takaslı düzende paneller açıkken hierarchy sağda, inspector solda. */
      s->hide_left = s->hide_right = false;
      studio_apply_layout(s);
      if (s->layout.hierarchy.x <= s->layout.inspector.x)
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
      if (s->layout_custom || s->layout_overflow || s->hide_left ||
          s->hide_right || s->hide_bottom || s->swap_sides ||
          s->layout.hierarchy.x >= s->layout.inspector.x)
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
