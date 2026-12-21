#include "studio.h"
#include <math.h>
#include <stdio.h>

static bool near(float a, float b, float tol) { return fabsf(a - b) <= tol; }

bool studio_check_inspector(const Studio *s, int step, bool reload) {
  const MtEditorApp *a = &s->app;
  const float target_rad = 35.0f * 0.017453293f;
  if (reload) {
    if (step == 0)
      return studio_test_key(SDLK_L);
    if (step == 1) {
      if (!s->opened || a->scene.count != 7)
        return false;
      const MtEditorNode *n = &a->scene.nodes[6];
      const MtEditorNode *p = &a->scene.nodes[2];
      MtVec2 parent, child;
      MtVec2 screen = {0};
      if (n->id != 7 || SDL_strcmp(n->name, "Öncü") != 0 || n->parent_id != 3 ||
          p->parent_id != 0 ||
          !near(n->transform.translation.x, 1.25f, 1e-4f) ||
          !near(n->transform.translation.y, -0.75f, 1e-4f) ||
          !near(n->transform.scale.x, 2.40f, 1e-4f) ||
          !near(n->transform.scale.y, 1.20f, 1e-4f) ||
          !near(n->transform.radians, target_rad, 1e-4f) ||
          !studio_test_hit(s, SELECT, 2, &parent) ||
          !studio_test_hit(s, SELECT, 6, &child) || child.y <= parent.y ||
          !studio_test_world_point(s, n->transform.translation, &screen))
        return false;
      printf("reload_ok id=%llu name=%s parent=%llu pos=(%.2f,%.2f) "
             "scale=(%.2f,%.2f) deg=%.2f\n",
             (unsigned long long)n->id, n->name,
             (unsigned long long)n->parent_id, n->transform.translation.x,
             n->transform.translation.y, n->transform.scale.x,
             n->transform.scale.y, n->transform.radians * 57.29578f);
      return studio_test_click_at(screen);
    }
    return step == 2 && a->selected == 6 && a->scene.nodes[6].id == 7 &&
           studio_test_hit(s, PARENT_CLEAR, 0, NULL);
  }

  if (a->scene.count != 7)
    return false;
  const MtEditorNode *n = &a->scene.nodes[6];
  MtVec2 p = {0};
  switch (step) {
  case 0:
    return a->selected == 6 && studio_test_edit(s, RENAME, 0, "Öncü");
  case 1:
    return SDL_strcmp(n->name, "Öncü") == 0 &&
           studio_test_edit(s, RENAME, 0, "bozuk|ad");
  case 2:
    return SDL_strcmp(n->name, "Öncü") == 0 &&
           SDL_strstr(a->status, "Geçersiz") != NULL &&
           studio_test_edit(s, PROPERTY, 0, "1.25");
  case 3:
    return near(n->transform.translation.x, 1.25f, 1e-4f) &&
           studio_test_edit(s, PROPERTY, 1, "-0.75");
  case 4:
    return near(n->transform.translation.y, -0.75f, 1e-4f) &&
           studio_test_edit(s, PROPERTY, 2, "2.40");
  case 5:
    return near(n->transform.scale.x, 2.40f, 1e-4f) &&
           studio_test_edit(s, PROPERTY, 3, "1.20");
  case 6:
    return near(n->transform.scale.y, 1.20f, 1e-4f) &&
           studio_test_edit(s, PROPERTY, 4, "35");
  case 7:
    return near(n->transform.radians, target_rad, 1e-4f) &&
           studio_test_edit(s, PROPERTY, 0, "abc");
  case 8:
    return near(n->transform.translation.x, 1.25f, 1e-4f) &&
           SDL_strstr(a->status, "Geçersiz") != NULL &&
           studio_test_edit(s, PROPERTY, 1, "nan");
  case 9:
    return near(n->transform.translation.y, -0.75f, 1e-4f) &&
           SDL_strstr(a->status, "Geçersiz") != NULL &&
           studio_test_edit(s, PROPERTY, 4, "inf");
  case 10:
    return near(n->transform.radians, target_rad, 1e-4f) &&
           SDL_strstr(a->status, "Geçersiz") != NULL &&
           studio_test_edit(s, PROPERTY, 2, "0");
  case 11:
    return near(n->transform.scale.x, 2.40f, 1e-4f) &&
           SDL_strstr(a->status, "Ölçek") != NULL &&
           studio_test_edit(s, PROPERTY, 3, "-2");
  case 12: {
    const MtRect v = s->layout.viewport;
    const float d = SDL_GetWindowPixelDensity(s->window);
    if (!near(n->transform.scale.y, 1.20f, 1e-4f) ||
        !SDL_strstr(a->status, "Ölçek") ||
        !studio_test_world_point(s, n->transform.translation, &p))
      return false;
    return studio_test_click_at((MtVec2){(v.x + 8) / d, (v.y + 8) / d}) &&
           studio_test_click_at(p);
  }
  case 13:
    return a->selected == 6 && n->id == 7 &&
           studio_test_click(s, PARENT_PICK, 0) &&
           studio_test_click(s, SELECT, 2);
  case 14: {
    MtVec2 parent, child;
    if (a->selected != 6 || n->parent_id != 3 ||
        !studio_test_hit(s, SELECT, 2, &parent) ||
        !studio_test_hit(s, SELECT, 6, &child) || child.y <= parent.y)
      return false;
    return studio_test_click_at(parent);
  }
  case 15:
    return a->selected == 2 && a->scene.nodes[2].id == 3 &&
           studio_test_click(s, PARENT_PICK, 0) &&
           studio_test_click(s, SELECT, 6);
  case 16:
    return a->selected == 2 && a->scene.nodes[2].parent_id == 0 &&
           SDL_strstr(a->status, "döngü") != NULL && studio_test_key(SDLK_S);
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
