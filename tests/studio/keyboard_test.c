#include "studio.h"
#include <inttypes.h>
#include <stdio.h>

enum { NODE_COUNT = 24 };
typedef enum { SINGLE, FILTERED, TWO, THREE } Group;

typedef struct {
  SDL_Keycode key;
  SDL_Keymod mods;
  uint64_t focus;
  Group group;
  int aligned_x;
  const char *query;
} KeyStep;

/* Her olaydan sonraki gerçek çizimi denetle. 103, 101'in altındadır.
 * 109, kapalı 104 dalında ancak arama sonucunda görünür. */
static const KeyStep steps[] = {
    {SDLK_TAB, 0, 103, SINGLE, 0, NULL},
    {SDLK_DOWN, 0, 102, SINGLE, 0, NULL},
    {SDLK_UP, 0, 103, SINGLE, 0, NULL},
    {SDLK_TAB, SDL_KMOD_SHIFT, 101, SINGLE, 0, NULL},
    {SDLK_TAB, SDL_KMOD_SHIFT, 124, SINGLE, 0, NULL},
    {SDLK_TAB, 0, 101, SINGLE, 0, NULL},
    {SDLK_F, SDL_KMOD_CTRL, 101, SINGLE, 0, NULL},
    {SDLK_RETURN, 0, 103, SINGLE, 0, "#pair"},
    {SDLK_A, SDL_KMOD_CTRL, 103, FILTERED, 0, NULL},
    {SDLK_TAB, 0, 102, SINGLE, 0, NULL},
    {SDLK_DOWN, 0, 109, SINGLE, 0, NULL},
    {SDLK_UP, 0, 102, SINGLE, 0, NULL},
    {SDLK_F, SDL_KMOD_CTRL, 102, SINGLE, 0, NULL},
    {SDLK_ESCAPE, 0, 102, SINGLE, 0, NULL},
    {SDLK_TAB, SDL_KMOD_SHIFT, 103, SINGLE, 0, NULL},
    {SDLK_DOWN, SDL_KMOD_CTRL, 102, TWO, 0, NULL},
    {SDLK_DOWN, SDL_KMOD_CTRL, 108, THREE, 0, NULL},
    {SDLK_UP, SDL_KMOD_CTRL, 102, THREE, 0, NULL},
    {SDLK_DOWN, SDL_KMOD_CTRL, 108, THREE, 0, NULL},
    {SDLK_L, SDL_KMOD_ALT, 108, THREE, 1, NULL},
    {SDLK_Z, SDL_KMOD_CTRL, 108, THREE, 0, NULL},
    {SDLK_Y, SDL_KMOD_CTRL, 108, THREE, 1, NULL},
    {SDLK_Z, SDL_KMOD_CTRL, 108, THREE, 0, NULL},
    {SDLK_R, SDL_KMOD_ALT, 108, THREE, 7, NULL},
    {SDLK_Y, SDL_KMOD_CTRL, 108, THREE, 7, NULL},
    {SDLK_S, SDL_KMOD_CTRL, 108, THREE, 7, NULL},
};

int studio_keyboard_frames(void) { return (int)SDL_arraysize(steps) + 1; }

static bool setup(Studio *s, const char *project) {
  if (!studio_new_project(s, project, "Klavye") || !studio_reserve_layers(s, 3))
    return false;
  s->layer_count = 3;
  s->layers[0] = (StudioLayer){.name = "Main", .visible = true};
  s->layers[1] = (StudioLayer){.name = "Background", .order = 1};
  s->layers[2] = (StudioLayer){
      .name = "Overlay", .order = 2, .visible = true, .locked = true};
  for (int i = 0; i < NODE_COUNT; ++i) {
    MtEditorNode node = {
        .id = UINT64_C(101) + (uint64_t)i,
        .parent_id = i == 2   ? 101
                     : i == 8 ? 104
                              : 0,
        .visible = i != 4,
        .transform = {.translation = {(float)i, (float)-i}, .scale = {1, 1}}};
    SDL_snprintf(node.name, sizeof node.name, "Node %d", i);
    SDL_strlcpy(node.asset, "sprites/player.png", sizeof node.asset);
    const int layer = i == 5 ? 1 : i == 6 ? 2 : 0;
    const char *tag = i == 1 || i == 2 || i == 8 ? "pair" : "other";
    if (mt_editor_scene_add(&s->app.scene, node) != MT_SUCCESS ||
        !studio_node_meta_set(s, node.id, layer, tag))
      return false;
  }
  s->app.next_id = 101 + NODE_COUNT;
  s->app.selected = 0;
  studio_set_locked(s, 104, true);
  studio_tree_toggle_collapse(s, 104);
  return studio_tree_is_collapsed(s, 104) &&
         mt_editor_history_push(s->app.history, &s->app.scene, 0) == MT_SUCCESS;
}

static bool focus_matches(const Studio *s, uint64_t id) {
  if (s->app.selected >= s->app.scene.count ||
      s->app.scene.nodes[s->app.selected].id != id || !s->focus_visible)
    return false;
  const MtRect r = s->focus_rect;
  if (r.x < 0 || r.y < 0 || r.width <= 0 || r.height <= 0 ||
      r.x + r.width > (float)s->app.width ||
      r.y + r.height > (float)s->app.height)
    return false;
  for (int i = 0; i < s->hit_count; ++i) {
    const Hit h = s->edit->hits[i];
    const bool target =
        s->searching_tree
            ? h.action == TREE_SEARCH
            : h.action == SELECT && (size_t)h.index == s->app.selected;
    if (target && h.area.x == r.x && h.area.y == r.y &&
        h.area.width == r.width && h.area.height == r.height)
      return true;
  }
  return false;
}

static bool group_matches(const Studio *s, Group group) {
  if (group == SINGLE)
    return s->multi_sel_count == 0;
  return s->multi_sel_count == (group == TWO ? 2 : 3) &&
         s->multi_sel[0] == 103 && s->multi_sel[1] == 102 &&
         (group == TWO || s->multi_sel[2] == (group == THREE ? 108 : 109));
}

static bool positions_match(const Studio *s, int aligned_x) {
  if (s->app.scene.count != NODE_COUNT || !studio_is_locked(s, 104) ||
      studio_node_layer_visible(s, 106) || !studio_node_layer_locked(s, 107))
    return false;
  for (int i = 0; i < NODE_COUNT; ++i) {
    const MtEditorNode *node = &s->app.scene.nodes[i];
    const bool moved = aligned_x && (i == 1 || i == 2 || i == 7);
    if (node->id != UINT64_C(101) + (uint64_t)i || node->visible != (i != 4) ||
        node->parent_id != (uint64_t)(i == 2   ? 101
                                      : i == 8 ? 104
                                               : 0) ||
        node->transform.translation.x != (float)(moved ? aligned_x : i) ||
        node->transform.translation.y != (float)-i)
      return false;
  }
  return true;
}

bool studio_check_keyboard(Studio *s, int frame, const char *project,
                           bool reopen) {
  if (!reopen && frame == 0) {
    if (!setup(s, project))
      return false;
  } else {
    const KeyStep prev =
        steps[reopen ? SDL_arraysize(steps) - 1 : (size_t)frame - 1];
    const bool focus = focus_matches(s, prev.focus);
    const bool group = group_matches(s, prev.group);
    const bool positions = positions_match(s, prev.aligned_x);
    if (!focus || !group || !positions || (prev.focus == 124 && s->row <= 0)) {
      fprintf(stderr,
              "keyboard frame=%d focus=%d group=%d positions=%d "
              "selected=%zu row=%d members=%d\n",
              frame, focus, group, positions, s->app.selected, s->row,
              s->multi_sel_count);
      return false;
    }
    printf("keyboard_focus=%" PRIu64 "\n",
           s->app.scene.nodes[s->app.selected].id);
    if (reopen || (size_t)frame == SDL_arraysize(steps)) {
      printf("keyboard_%s_ok %dx%d\n", reopen ? "reopen" : "save",
             (int)s->app.width, (int)s->app.height);
      return true;
    }
  }
  const KeyStep next = steps[frame];
  if (next.query) {
    SDL_Event text = {
        .text = {.type = SDL_EVENT_TEXT_INPUT, .text = next.query}};
    if (!s->searching_tree || !SDL_PushEvent(&text))
      return false;
  }
  SDL_Event key = {
      .key = {.type = SDL_EVENT_KEY_DOWN, .key = next.key, .mod = next.mods}};
  return SDL_PushEvent(&key);
}
