#include "studio.h"
#include <math.h>
#include <stdio.h>

static bool push_button(MtVec2 point, Uint8 key, bool down) {
  SDL_Event e = {.button = {.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN
                                         : SDL_EVENT_MOUSE_BUTTON_UP,
                            .button = key,
                            .down = down,
                            .x = point.x,
                            .y = point.y}};
  return SDL_PushEvent(&e);
}

static bool push_click(MtVec2 point) {
  return push_button(point, SDL_BUTTON_LEFT, true) &&
         push_button(point, SDL_BUTTON_LEFT, false);
}

static bool push_key(SDL_Keycode code) {
  SDL_Event e = {.key = {.type = SDL_EVENT_KEY_DOWN, .key = code, .down = 1}};
  return SDL_PushEvent(&e);
}

static bool push_text(const char *text) {
  SDL_Event e = {.text = {.type = SDL_EVENT_TEXT_INPUT, .text = text}};
  return SDL_PushEvent(&e);
}

static bool find_hit(const Studio *s, Action action, int index, MtVec2 *out,
                     float *out_y) {
  const float d = SDL_GetWindowPixelDensity(s->window);
  for (int i = 0; i < s->hit_count; ++i) {
    const Hit h = s->hits[i];
    if (h.action == action && h.index == index) {
      if (out)
        *out = (MtVec2){(h.area.x + h.area.width / 2) / d,
                        (h.area.y + h.area.height / 2) / d};
      if (out_y)
        *out_y = h.area.y;
      return true;
    }
  }
  return false;
}

static bool edit_control(const Studio *s, Action action, int index,
                         const char *text) {
  MtVec2 p;
  return find_hit(s, action, index, &p, NULL) && push_click(p) &&
         push_key(SDLK_DELETE) && push_text(text) && push_key(SDLK_RETURN);
}

static bool near(float a, float b, float tol) { return fabsf(a - b) <= tol; }

static bool node_screen_point(const Studio *s, const MtEditorNode *n,
                              MtVec2 *out) {
  const MtRect v = s->layout.viewport;
  const float d = SDL_GetWindowPixelDensity(s->window);
  MtVec2 px = {0};
  if (mt_camera2_world_to_screen(s->app.camera, (uint32_t)v.width,
                                 (uint32_t)v.height, n->transform.translation,
                                 &px) != MT_SUCCESS)
    return false;
  *out = (MtVec2){(v.x + px.x) / d, (v.y + px.y) / d};
  return true;
}

bool studio_check_inspector(const Studio *s, int step, bool reload) {
  const MtEditorApp *a = &s->app;
  const float target_rad = 35.0f * 0.017453293f;
  if (reload) {
    if (step == 0)
      return push_key(SDLK_L);
    if (step == 1) {
      if (!s->opened || a->scene.count != 7)
        return false;
      const MtEditorNode *n = &a->scene.nodes[6];
      const MtEditorNode *p = &a->scene.nodes[2];
      float py = 0, cy = 0;
      MtVec2 screen = {0};
      if (n->id != 7 || SDL_strcmp(n->name, "Öncü") != 0 || n->parent_id != 3 ||
          p->parent_id != 0 ||
          !near(n->transform.translation.x, 1.25f, 1e-4f) ||
          !near(n->transform.translation.y, -0.75f, 1e-4f) ||
          !near(n->transform.scale.x, 2.40f, 1e-4f) ||
          !near(n->transform.scale.y, 1.20f, 1e-4f) ||
          !near(n->transform.radians, target_rad, 1e-4f) ||
          !find_hit(s, SELECT, 2, NULL, &py) ||
          !find_hit(s, SELECT, 6, NULL, &cy) || !(cy > py) ||
          !node_screen_point(s, n, &screen))
        return false;
      printf("reload_ok id=%llu name=%s parent=%llu pos=(%.2f,%.2f) "
             "scale=(%.2f,%.2f) deg=%.2f\n",
             (unsigned long long)n->id, n->name,
             (unsigned long long)n->parent_id, n->transform.translation.x,
             n->transform.translation.y, n->transform.scale.x,
             n->transform.scale.y, n->transform.radians * 57.29578f);
      return push_click(screen);
    }
    return step == 2 && a->selected == 6 && a->scene.nodes[6].id == 7 &&
           find_hit(s, PARENT_CLEAR, 0, NULL, NULL);
  }

  if (a->scene.count != 7)
    return false;
  const MtEditorNode *n = &a->scene.nodes[6];
  MtVec2 p = {0}, q = {0};
  switch (step) {
  case 0:
    return a->selected == 6 && edit_control(s, RENAME, 0, "Öncü");
  case 1:
    return SDL_strcmp(n->name, "Öncü") == 0 &&
           edit_control(s, RENAME, 0, "bozuk|ad");
  case 2:
    return SDL_strcmp(n->name, "Öncü") == 0 &&
           SDL_strstr(a->status, "Geçersiz") != NULL &&
           edit_control(s, PROPERTY, 0, "1.25");
  case 3:
    return near(n->transform.translation.x, 1.25f, 1e-4f) &&
           edit_control(s, PROPERTY, 1, "-0.75");
  case 4:
    return near(n->transform.translation.y, -0.75f, 1e-4f) &&
           edit_control(s, PROPERTY, 2, "2.40");
  case 5:
    return near(n->transform.scale.x, 2.40f, 1e-4f) &&
           edit_control(s, PROPERTY, 3, "1.20");
  case 6:
    return near(n->transform.scale.y, 1.20f, 1e-4f) &&
           edit_control(s, PROPERTY, 4, "35");
  case 7:
    return near(n->transform.radians, target_rad, 1e-4f) &&
           edit_control(s, PROPERTY, 0, "abc");
  case 8:
    return near(n->transform.translation.x, 1.25f, 1e-4f) &&
           SDL_strstr(a->status, "Geçersiz") != NULL &&
           edit_control(s, PROPERTY, 1, "nan");
  case 9:
    return near(n->transform.translation.y, -0.75f, 1e-4f) &&
           SDL_strstr(a->status, "Geçersiz") != NULL &&
           edit_control(s, PROPERTY, 4, "inf");
  case 10:
    return near(n->transform.radians, target_rad, 1e-4f) &&
           SDL_strstr(a->status, "Geçersiz") != NULL &&
           edit_control(s, PROPERTY, 2, "0");
  case 11:
    return near(n->transform.scale.x, 2.40f, 1e-4f) &&
           SDL_strstr(a->status, "Ölçek") != NULL &&
           edit_control(s, PROPERTY, 3, "-2");
  case 12: {
    const MtRect v = s->layout.viewport;
    const float d = SDL_GetWindowPixelDensity(s->window);
    if (!near(n->transform.scale.y, 1.20f, 1e-4f) ||
        !SDL_strstr(a->status, "Ölçek") || !node_screen_point(s, n, &p))
      return false;
    return push_click((MtVec2){(v.x + 8) / d, (v.y + 8) / d}) && push_click(p);
  }
  case 13:
    return a->selected == 6 && n->id == 7 &&
           find_hit(s, PARENT_PICK, 0, &p, NULL) &&
           find_hit(s, SELECT, 2, &q, NULL) && push_click(p) && push_click(q);
  case 14: {
    float py = 0, cy = 0;
    if (a->selected != 6 || n->parent_id != 3 ||
        !find_hit(s, SELECT, 2, &p, &py) ||
        !find_hit(s, SELECT, 6, NULL, &cy) || !(cy > py))
      return false;
    return push_click(p);
  }
  case 15:
    return a->selected == 2 && a->scene.nodes[2].id == 3 &&
           find_hit(s, PARENT_PICK, 0, &p, NULL) &&
           find_hit(s, SELECT, 6, &q, NULL) && push_click(p) && push_click(q);
  case 16:
    return a->selected == 2 && a->scene.nodes[2].parent_id == 0 &&
           SDL_strstr(a->status, "döngü") != NULL && push_key(SDLK_S);
  case 17:
    printf("save_ok id=%llu name=%s parent=%llu pos=(%.2f,%.2f) "
           "scale=(%.2f,%.2f) deg=%.2f\n",
           (unsigned long long)n->id, n->name, (unsigned long long)n->parent_id,
           n->transform.translation.x, n->transform.translation.y,
           n->transform.scale.x, n->transform.scale.y,
           n->transform.radians * 57.29578f);
    return s->opened && SDL_GetPathInfo(a->save_path, NULL);
  default:
    return false;
  }
}
