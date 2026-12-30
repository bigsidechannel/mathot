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

static bool push_motion(MtVec2 from, MtVec2 to) {
  SDL_Event e = {.motion = {.type = SDL_EVENT_MOUSE_MOTION,
                            .x = to.x,
                            .y = to.y,
                            .xrel = to.x - from.x,
                            .yrel = to.y - from.y}};
  return SDL_PushEvent(&e);
}

static bool push_drag_multi(MtVec2 a, MtVec2 b, MtVec2 c) {
  return push_button(a, SDL_BUTTON_LEFT, true) && push_motion(a, b) &&
         push_motion(b, c) && push_button(c, SDL_BUTTON_LEFT, false);
}

static bool push_click(MtVec2 point) {
  return push_button(point, SDL_BUTTON_LEFT, true) &&
         push_button(point, SDL_BUTTON_LEFT, false);
}

static bool push_key(SDL_Keycode code) {
  SDL_Event e = {.key = {.type = SDL_EVENT_KEY_DOWN, .key = code, .down = 1}};
  return SDL_PushEvent(&e);
}

static bool find_hit(const Studio *s, Action action, int index, MtVec2 *out) {
  const float d = SDL_GetWindowPixelDensity(s->window);
  for (int i = 0; i < s->hit_count; ++i) {
    const Hit h = s->edit->hits[i];
    if (h.action == action && h.index == index) {
      *out = (MtVec2){(h.area.x + h.area.width / 2) / d,
                      (h.area.y + h.area.height / 2) / d};
      return true;
    }
  }
  return false;
}

static bool node_screen(const Studio *s, const MtEditorNode *n, MtVec2 *out) {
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

static bool near(float a, float b) { return fabsf(a - b) <= 1e-4f; }
static bool near2(MtVec2 a, MtVec2 b) {
  return near(a.x, b.x) && near(a.y, b.y);
}

static bool is_snapped(MtVec2 p, float step) {
  return near(p.x, roundf(p.x / step) * step) &&
         near(p.y, roundf(p.y / step) * step);
}

bool studio_check_history(const Studio *s, int step) {
  static MtVec2 pos0, pos1, pos2;
  static float scale0_x, scale1_x, rad1;
  static char parent_asset[MT_SCENE_ASSET_PATH_MAX];
  static char child_asset[MT_SCENE_ASSET_PATH_MAX];

  const MtEditorApp *a = &s->app;
  const MtEditorNode *n = a->scene.count > 6 ? &a->scene.nodes[6] : NULL;
  MtVec2 p = {0}, q = {0};

  switch (step) {
  case 0:
    if (!n || a->selected != 6 || a->grid_snap)
      return false;
    pos0 = n->transform.translation;
    scale0_x = n->transform.scale.x;
    SDL_strlcpy(parent_asset, a->scene.nodes[2].asset, sizeof(parent_asset));
    SDL_strlcpy(child_asset, n->asset, sizeof(child_asset));
    if (!node_screen(s, n, &p))
      return false;
    return push_drag_multi(p, (MtVec2){p.x + 11, p.y - 8},
                           (MtVec2){p.x + 23, p.y - 17});
  case 1:
    if (!n)
      return false;
    pos1 = n->transform.translation;
    if (near2(pos1, pos0) || is_snapped(pos1, a->grid_size))
      return false;
    return push_key(SDLK_G);
  case 2:
    if (!n || !a->grid_snap || !node_screen(s, n, &p))
      return false;
    return push_drag_multi(p, (MtVec2){p.x + 20, p.y + 14},
                           (MtVec2){p.x + 41, p.y + 29});
  case 3:
    if (!n)
      return false;
    pos2 = n->transform.translation;
    if (near2(pos2, pos1) || !is_snapped(pos2, a->grid_size))
      return false;
    if (!find_hit(s, PROPERTY, 4, &p))
      return false;
    return push_drag_multi(p, (MtVec2){p.x + 20, p.y}, (MtVec2){p.x + 40, p.y});
  case 4:
    if (!n)
      return false;
    rad1 = n->transform.radians;
    if (rad1 <= 0.1f || !find_hit(s, PROPERTY, 2, &p))
      return false;
    return push_drag_multi(p, (MtVec2){p.x + 20, p.y}, (MtVec2){p.x + 40, p.y});
  case 5:
    if (!n)
      return false;
    scale1_x = n->transform.scale.x;
    if (scale1_x <= scale0_x + 0.5f)
      return false;
    return push_key(SDLK_Z);
  case 6:
    return n && near(n->transform.scale.x, scale0_x) &&
           near(n->transform.radians, rad1) && push_key(SDLK_Z);
  case 7:
    return n && near(n->transform.radians, 0.0f) &&
           near2(n->transform.translation, pos2) && push_key(SDLK_Z);
  case 8:
    return n && near2(n->transform.translation, pos1) && push_key(SDLK_Z);
  case 9:
    return n && near2(n->transform.translation, pos0) && push_key(SDLK_Y);
  case 10:
    return n && near2(n->transform.translation, pos1) && push_key(SDLK_Y);
  case 11:
    return n && near2(n->transform.translation, pos2) && push_key(SDLK_Y);
  case 12:
    return n && near(n->transform.radians, rad1) && push_key(SDLK_Y);
  case 13:
    return n && near(n->transform.scale.x, scale1_x) &&
           find_hit(s, PARENT_PICK, 0, &p) && find_hit(s, SELECT, 2, &q) &&
           push_click(p) && push_click(q);
  case 14:
    return n && n->parent_id == 3 && find_hit(s, SELECT, 2, &p) &&
           push_click(p);
  case 15:
    return a->selected == 2 && a->scene.nodes[2].id == 3 &&
           push_key(SDLK_DELETE);
  case 16:
    return a->scene.count == 6 && a->scene.nodes[5].id == 7 &&
           a->scene.nodes[5].parent_id == 0 && push_key(SDLK_Z);
  case 17:
    if (a->scene.count != 7 || a->scene.nodes[2].id != 3 ||
        SDL_strcmp(a->scene.nodes[2].asset, parent_asset) != 0 ||
        a->scene.nodes[6].id != 7 || a->scene.nodes[6].parent_id != 3 ||
        SDL_strcmp(a->scene.nodes[6].asset, child_asset) != 0)
      return false;
    return push_key(SDLK_N);
  case 18:
    return a->scene.count == 8 && push_key(SDLK_Y);
  case 19:
    if (a->scene.count != 8 || a->scene.nodes[2].id != 3 ||
        a->scene.nodes[6].parent_id != 3)
      return false;
    printf("history_ok free=(%.3f,%.3f) snap=(%.2f,%.2f) rad=%.3f scale=%.2f "
           "restored_parent=%llu count=%zu\n",
           pos1.x, pos1.y, pos2.x, pos2.y, rad1, scale1_x,
           (unsigned long long)a->scene.nodes[6].parent_id, a->scene.count);
    return true;
  default:
    return false;
  }
}
