#include "studio.h"
#include <math.h>
#include <stdio.h>

static bool near(float a, float b) { return fabsf(a - b) <= 0.01f; }

static bool near2(MtVec2 a, MtVec2 b) {
  return near(a.x, b.x) && near(a.y, b.y);
}

static bool send_mod_key(SDL_Keycode code, SDL_Keymod mod) {
  SDL_Event ev = {
      .key = {.type = SDL_EVENT_KEY_DOWN, .key = code, .mod = mod, .down = 1}};
  return SDL_PushEvent(&ev);
}

static bool capture_ergonomy_png(Studio *s, const char *path) {
  if (!path || !path[0])
    return true;
  const MtColor clear_bg =
      studio_theme_color(studio_theme_current()->background, 1.0f);
  MtImage img = {0};
  for (int attempt = 0; attempt < 4; ++attempt) {
    if (!studio_draw(s))
      return false;
    if (mt_renderer_capture(s->renderer, clear_bg, &img) != MT_SUCCESS)
      return false;
    if (img.rgba && img.width > 0 && img.height > 0)
      break;
    mt_image_free(&img);
  }
  if (!img.rgba || img.width == 0 || img.height == 0) {
    mt_image_free(&img);
    return false;
  }
  SDL_Surface *surf = SDL_CreateSurfaceFrom((int)img.width, (int)img.height,
                                            SDL_PIXELFORMAT_RGBA32, img.rgba,
                                            (int)img.width * 4);
  const bool saved = surf && SDL_SavePNG(surf, path);
  SDL_DestroySurface(surf);
  mt_image_free(&img);
  return saved;
}

static const MtEditorNode *find_node(const Studio *s, uint64_t id) {
  for (size_t i = 0; i < s->app.scene.count; ++i) {
    if (s->app.scene.nodes[i].id == id)
      return &s->app.scene.nodes[i];
  }
  return NULL;
}

static bool node_dup_parity(const MtEditorNode *src, const MtEditorNode *dup) {
  if (!src || !dup)
    return false;
  return src->id != dup->id && SDL_strcmp(src->asset, dup->asset) == 0 &&
         near(src->transform.radians, dup->transform.radians) &&
         near2(src->transform.scale, dup->transform.scale) &&
         SDL_strstr(dup->name, "Copy") != NULL;
}

static bool node_asset_valid(Studio *s, const MtEditorNode *n) {
  if (!s || !n || !n->asset[0])
    return false;
  const Media *m = studio_find(s, n->asset);
  return m && !m->audio && !m->broken && m->texture.id != 0;
}

static bool is_snapped(MtVec2 p, float step) {
  return near(p.x, roundf(p.x / step) * step) &&
         near(p.y, roundf(p.y / step) * step);
}

bool studio_check_ergonomy(Studio *s, int step, bool compact, char **args,
                           bool reload) {
  static MtVec2 drag_before = {0};
  static MtVec2 rel_offset = {0};
  static MtVec2 multi_a_before = {0};
  static MtVec2 multi_b_before = {0};
  static uint64_t dup_id = 0;

  if (reload) {
    if (step != 0)
      return false;
    const MtEditorNode *a = find_node(s, 1);
    const MtEditorNode *b = find_node(s, 2);
    const MtEditorNode *c = find_node(s, 3);
    const MtEditorNode *dup = NULL;
    for (size_t i = 0; i < s->app.scene.count; ++i) {
      const MtEditorNode *n = &s->app.scene.nodes[i];
      if (n->id != 1 && n->id != 2 && n->id != 3) {
        dup = n;
        break;
      }
    }
    if (s->app.scene.count != 4 || !a || !b || !c || !dup)
      return false;
    if (b->parent_id != a->id || !node_dup_parity(a, dup) ||
        SDL_strcmp(a->asset, "sprites/box.png") != 0 ||
        SDL_strcmp(b->asset, "sprites/box.png") != 0 ||
        SDL_strcmp(c->asset, "sprites/box.png") != 0 ||
        !node_asset_valid(s, a) || !node_asset_valid(s, b) ||
        !node_asset_valid(s, c) || !node_asset_valid(s, dup) ||
        !is_snapped(a->transform.translation, 0.25f) ||
        !is_snapped(dup->transform.translation, 0.25f))
      return false;
    printf(
        "ergonomy_reopen_ok count=%zu parent_ok=1 dup_parity=1 assets_ok=1\n",
        s->app.scene.count);
    fflush(stdout);
    return true;
  }

  switch (step) {
  case 0: {
    drag_before = (MtVec2){0};
    rel_offset = (MtVec2){0};
    multi_a_before = (MtVec2){0};
    multi_b_before = (MtVec2){0};
    dup_id = 0;
    if (!studio_new_project(s, args[0], "Ergonomi"))
      return false;
    /* TEST-ONLY: Başlangıç sahnesini off-grid/negatif konum, dönüş, ölçek,
     * üst/çocuk bağı ve kilitli katman ile kur. */
    mt_editor_scene_free(&s->app.scene);
    mt_editor_scene_init(&s->app.scene);
    const MtEditorNode nodes[3] = {
        {.id = 1,
         .parent_id = 0,
         .visible = true,
         .name = "ParentA",
         .asset = "sprites/box.png",
         .transform = {.translation = {-1.37f, -0.63f},
                       .radians = 0.4f,
                       .scale = {1.5f, 0.75f}}},
        {.id = 2,
         .parent_id = 1,
         .visible = true,
         .name = "ChildB",
         .asset = "sprites/box.png",
         .transform = {.translation = {0.37f, 0.63f},
                       .radians = 0.0f,
                       .scale = {1.0f, 1.0f}}},
        {.id = 3,
         .parent_id = 0,
         .visible = true,
         .name = "LayerLockedC",
         .asset = "sprites/box.png",
         .transform = {.translation = {2.0f, 0.0f},
                       .radians = 0.0f,
                       .scale = {1.0f, 1.0f}}},
    };
    for (int i = 0; i < 3; ++i) {
      if (mt_editor_scene_add(&s->app.scene, nodes[i]) != MT_SUCCESS ||
          !node_asset_valid(s, &s->app.scene.nodes[i]))
        return false;
    }
    s->app.next_id = 4;
    s->app.selected = 0;
    s->app.grid_snap = false;
    s->app.grid_size = 0.5f;
    s->app.camera.position = (MtVec2){0.0f, 0.0f};
    studio_sel_clear(s);
    /* TEST-ONLY: LayerLockedC düğümünü kilitli bir katmana ata. */
    s->layer_count = 1;
    SDL_strlcpy(s->layers[0].name, "LockedLayer", sizeof(s->layers[0].name));
    s->layers[0].visible = true;
    s->layers[0].locked = true;
    s->node_meta_count = 1;
    s->node_meta[0].node_id = 3;
    s->node_meta[0].layer_index = 0;
    SDL_strlcpy(s->node_meta[0].tag, "bg", sizeof(s->node_meta[0].tag));
    if (mt_editor_history_push(s->app.history, &s->app.scene, 0U) != MT_SUCCESS)
      return false;
    s->edit->saved_hash = studio_edit_hash(s);
    /* Gerçek Outliner tıklamasıyla ChildB seçimi. */
    return studio_test_click(s, SELECT, 1);
  }
  case 1: {
    const MtEditorNode *sel = s->app.selected < s->app.scene.count
                                  ? &s->app.scene.nodes[s->app.selected]
                                  : NULL;
    if (!sel || sel->id != 2)
      return false;
    /* Gerçek Viewport tıklamasıyla ParentA seçimi. */
    MtVec2 pt = {0};
    const MtEditorNode *a = find_node(s, 1);
    if (!a || !studio_test_world_point(s, a->transform.translation, &pt))
      return false;
    return studio_test_click_at(pt);
  }
  case 2: {
    const MtEditorNode *sel = s->app.selected < s->app.scene.count
                                  ? &s->app.scene.nodes[s->app.selected]
                                  : NULL;
    if (!sel || sel->id != 1)
      return false;
    return send_mod_key(SDLK_D, SDL_KMOD_CTRL);
  }
  case 3: {
    const MtEditorNode *a = find_node(s, 1);
    const MtEditorNode *dup =
        s->app.scene.count == 4 ? &s->app.scene.nodes[3] : NULL;
    if (!a || !dup || !node_dup_parity(a, dup))
      return false;
    if (!near2(dup->transform.translation,
               (MtVec2){a->transform.translation.x + 0.35f,
                        a->transform.translation.y - 0.25f}))
      return false;
    if (!capture_ergonomy_png(s, args[1]))
      return false;
    return studio_test_key(SDLK_Z);
  }
  case 4:
    if (s->app.scene.count != 3)
      return false;
    return studio_test_key(SDLK_Y);
  case 5:
    if (s->app.scene.count != 4)
      return false;
    return studio_test_key(SDLK_Z);
  case 6:
    if (s->app.scene.count != 3)
      return false;
    /* Redo dalını iptal etmek için geri alma sonrası ParentA seçip yeni nudge
     * işlemi. */
    return studio_test_click(s, SELECT, 0) &&
           send_mod_key(SDLK_RIGHT, SDL_KMOD_SHIFT);
  case 7: {
    const MtEditorNode *a = find_node(s, 1);
    if (!a || !near2(a->transform.translation, (MtVec2){-1.12f, -0.63f}))
      return false;
    return studio_test_key(SDLK_Y);
  }
  case 8: {
    const MtEditorNode *a = find_node(s, 1);
    if (s->app.scene.count != 3 || !a ||
        !near2(a->transform.translation, (MtVec2){-1.12f, -0.63f}))
      return false;
    return studio_test_key(SDLK_Z);
  }
  case 9: {
    const MtEditorNode *a = find_node(s, 1);
    if (!a || !near2(a->transform.translation, (MtVec2){-1.37f, -0.63f}))
      return false;
    /* Inspector Copy düğmesi (menü kapalı). */
    return studio_test_click(s, DUPLICATE_NODE, 0);
  }
  case 10: {
    const MtEditorNode *a = find_node(s, 1);
    const MtEditorNode *dup =
        s->app.scene.count == 4 ? &s->app.scene.nodes[3] : NULL;
    if (!a || !dup || !node_dup_parity(a, dup))
      return false;
    /* Inspector Delete düğmesi (menü kapalı). */
    return studio_test_click(s, COMMAND, MT_ECMD_DELETE_NODE);
  }
  case 11:
    if (s->app.scene.count != 3)
      return false;
    return studio_test_click(s, SELECT, 0) &&
           studio_test_click(s, SHELL_MENU, 2);
  case 12:
    if (s->shell_menu != 2)
      return false;
    /* Edit menüsü -> Duplicate. */
    return studio_test_click(s, DUPLICATE_NODE, 0);
  case 13:
    if (s->app.scene.count != 4)
      return false;
    return studio_test_click(s, SHELL_MENU, 2);
  case 14:
    if (s->shell_menu != 2)
      return false;
    /* Edit menüsü -> Delete Object. */
    return studio_test_click(s, COMMAND, MT_ECMD_DELETE_NODE);
  case 15:
    if (s->app.scene.count != 3)
      return false;
    return studio_test_click(s, SELECT, 0);
  case 16:
    /* Oynatma koruması: Play sırasında Duplicate/Delete/Nudge/Undo/Redo. */
    return studio_test_key(SDLK_SPACE) && send_mod_key(SDLK_D, SDL_KMOD_CTRL) &&
           studio_test_key(SDLK_DELETE) &&
           send_mod_key(SDLK_RIGHT, SDL_KMOD_SHIFT) &&
           studio_test_key(SDLK_Z) && studio_test_key(SDLK_Y);
  case 17: {
    const MtEditorNode *a = find_node(s, 1);
    if (!s->app.playing || s->app.scene.count != 3 || !a ||
        !near2(a->transform.translation, (MtVec2){-1.37f, -0.63f}))
      return false;
    return studio_test_key(SDLK_SPACE);
  }
  case 18:
    if (s->app.playing)
      return false;
    /* Katman kilidi koruması: LayerLockedC seç, Delete ve Nudge dene. */
    return studio_test_click(s, SELECT, 2);
  case 19:
    return studio_test_key(SDLK_DELETE) &&
           send_mod_key(SDLK_RIGHT, SDL_KMOD_SHIFT);
  case 20: {
    const MtEditorNode *c = find_node(s, 3);
    if (s->app.scene.count != 3 || !c ||
        !near2(c->transform.translation, (MtVec2){2.0f, 0.0f}))
      return false;
    /* Nesne kilidi koruması: ParentA seç, kilitle, Delete ve Nudge dene. */
    return studio_test_click(s, SELECT, 0);
  }
  case 21:
    return studio_test_click(s, LOCK_NODE, 0);
  case 22:
    if (!studio_is_locked(s, 1))
      return false;
    return studio_test_key(SDLK_DELETE) &&
           send_mod_key(SDLK_RIGHT, SDL_KMOD_SHIFT);
  case 23: {
    const MtEditorNode *a = find_node(s, 1);
    if (s->app.scene.count != 3 || !a ||
        !near2(a->transform.translation, (MtVec2){-1.37f, -0.63f}))
      return false;
    return studio_test_click(s, LOCK_NODE, 0);
  }
  case 24:
    if (studio_is_locked(s, 1))
      return false;
    /* Snap açık + grid adım 0.5 / 1 / 2 / 0.25 + negatif off-grid nudge. */
    return studio_test_key(SDLK_G) && send_mod_key(SDLK_RIGHT, SDL_KMOD_SHIFT);
  case 25: {
    const MtEditorNode *a = find_node(s, 1);
    if (!s->app.grid_snap || !near(s->app.grid_size, 0.5f) || !a ||
        !near2(a->transform.translation, (MtVec2){-1.0f, -0.5f}))
      return false;
    return studio_test_key(SDLK_RIGHTBRACKET) &&
           send_mod_key(SDLK_LEFT, SDL_KMOD_SHIFT);
  }
  case 26: {
    const MtEditorNode *a = find_node(s, 1);
    if (!near(s->app.grid_size, 1.0f) || !a ||
        !near2(a->transform.translation, (MtVec2){-2.0f, -1.0f}))
      return false;
    return studio_test_key(SDLK_RIGHTBRACKET) &&
           send_mod_key(SDLK_RIGHT, SDL_KMOD_SHIFT);
  }
  case 27: {
    const MtEditorNode *a = find_node(s, 1);
    if (!near(s->app.grid_size, 2.0f) || !a ||
        !near2(a->transform.translation, (MtVec2){0.0f, -2.0f}))
      return false;
    return studio_test_key(SDLK_LEFTBRACKET) &&
           studio_test_key(SDLK_LEFTBRACKET) &&
           studio_test_key(SDLK_LEFTBRACKET) &&
           send_mod_key(SDLK_UP, SDL_KMOD_SHIFT);
  }
  case 28: {
    const MtEditorNode *a = find_node(s, 1);
    if (!near(s->app.grid_size, 0.25f) || !a ||
        !near2(a->transform.translation, (MtVec2){0.0f, -1.75f}))
      return false;
    drag_before = a->transform.translation;
    MtVec2 from = {0}, to = {0};
    if (!studio_test_world_point(s, drag_before, &from) ||
        !studio_test_world_point(s, (MtVec2){0.62f, -1.13f}, &to))
      return false;
    return studio_test_drag(from, to, SDL_BUTTON_LEFT);
  }
  case 29: {
    const MtEditorNode *a = find_node(s, 1);
    if (!a || near2(a->transform.translation, drag_before) ||
        !is_snapped(a->transform.translation, 0.25f))
      return false;
    /* Çoklu seçim göreli düzen: Ctrl+A (katman kilitli C hariç A ve B). */
    return send_mod_key(SDLK_A, SDL_KMOD_CTRL);
  }
  case 30: {
    const MtEditorNode *a = find_node(s, 1);
    const MtEditorNode *b = find_node(s, 2);
    if (!a || !b || s->multi_sel_count != 2 || !studio_is_selected(s, 1) ||
        !studio_is_selected(s, 2) || studio_is_selected(s, 3))
      return false;
    multi_a_before = a->transform.translation;
    multi_b_before = b->transform.translation;
    rel_offset = (MtVec2){multi_b_before.x - multi_a_before.x,
                          multi_b_before.y - multi_a_before.y};
    return send_mod_key(SDLK_RIGHT, SDL_KMOD_SHIFT);
  }
  case 31: {
    const MtEditorNode *a = find_node(s, 1);
    const MtEditorNode *b = find_node(s, 2);
    if (!a || !b ||
        !near2(
            (MtVec2){b->transform.translation.x - a->transform.translation.x,
                     b->transform.translation.y - a->transform.translation.y},
            rel_offset) ||
        near2(a->transform.translation, multi_a_before))
      return false;
    return studio_test_key(SDLK_Z);
  }
  case 32: {
    const MtEditorNode *a = find_node(s, 1);
    const MtEditorNode *b = find_node(s, 2);
    if (!a || !b || !near2(a->transform.translation, multi_a_before) ||
        !near2(b->transform.translation, multi_b_before))
      return false;
    /* Üst/çocuk silme ve geri alma. */
    return studio_test_click(s, SELECT, 0);
  }
  case 33:
    return studio_test_key(SDLK_DELETE);
  case 34: {
    const MtEditorNode *b = find_node(s, 2);
    if (s->app.scene.count != 2 || !b || b->parent_id != 0)
      return false;
    return studio_test_key(SDLK_Z);
  }
  case 35: {
    const MtEditorNode *a = find_node(s, 1);
    const MtEditorNode *b = find_node(s, 2);
    if (s->app.scene.count != 3 || !a || !b || b->parent_id != a->id)
      return false;
    /* Kayıt öncesi ParentA seçip Snap açık çoğaltma -> yeni süreçte eşlik
     * doğrulanacak. */
    return studio_test_click(s, SELECT, 0) &&
           send_mod_key(SDLK_D, SDL_KMOD_CTRL);
  }
  case 36: {
    const MtEditorNode *a = find_node(s, 1);
    const MtEditorNode *dup =
        s->app.scene.count == 4 ? &s->app.scene.nodes[3] : NULL;
    if (!a || !dup || !node_dup_parity(a, dup) ||
        !is_snapped(dup->transform.translation, 0.25f))
      return false;
    dup_id = dup->id;
    return studio_test_key(SDLK_S);
  }
  case 37:
    if (studio_dirty(s) || dup_id == 0 || s->app.scene.count != 4)
      return false;
    for (size_t i = 0; i < s->app.scene.count; ++i) {
      if (!node_asset_valid(s, &s->app.scene.nodes[i]))
        return false;
    }
    printf("ERGONOMY_TEST_OK compact=%d size=%ux%u count=%zu outliner=1 "
           "viewport=1 ctrl_d=1 menu=1 inspector=1 del_key=1 guards=1 snap=1 "
           "multi_rel=1 parent_child=1 redo_cancel=1 assets_ok=1\n",
           compact ? 1 : 0, s->app.width, s->app.height, s->app.scene.count);
    fflush(stdout);
    return true;
  default:
    return false;
  }
}
