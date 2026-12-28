#include "studio.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const float kEps = 0.02f;

static bool nearf(float a, float b) { return fabsf(a - b) <= kEps; }

static bool near2(MtVec2 a, MtVec2 b) {
  return nearf(a.x, b.x) && nearf(a.y, b.y);
}

static float win_density(const Studio *s) {
  if (!s || !s->window)
    return 1.0f;
  const float d = SDL_GetWindowPixelDensity(s->window);
  return isfinite(d) && d > 0.5f ? d : 1.0f;
}

static bool send_key(SDL_Keycode code, SDL_Keymod mod) {
  SDL_Event ev = {
      .key = {.type = SDL_EVENT_KEY_DOWN, .key = code, .mod = mod, .down = 1}};
  return SDL_PushEvent(&ev);
}

static bool send_motion(const Studio *s, MtVec2 surface_pt) {
  const float d = win_density(s);
  SDL_Event ev = {.motion = {.type = SDL_EVENT_MOUSE_MOTION,
                             .x = surface_pt.x / d,
                             .y = surface_pt.y / d,
                             .xrel = 0.0f,
                             .yrel = 0.0f}};
  return SDL_PushEvent(&ev);
}

static bool send_button(const Studio *s, MtVec2 surface_pt, Uint8 btn,
                        bool down) {
  const float d = win_density(s);
  SDL_Event ev = {.button = {.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN
                                          : SDL_EVENT_MOUSE_BUTTON_UP,
                             .button = btn,
                             .down = down,
                             .x = surface_pt.x / d,
                             .y = surface_pt.y / d}};
  return SDL_PushEvent(&ev);
}

static bool send_click_mod(const Studio *s, MtVec2 pt, SDL_Keymod mod) {
  SDL_SetModState(mod);
  return send_motion(s, pt) && send_button(s, pt, SDL_BUTTON_LEFT, true) &&
         send_button(s, pt, SDL_BUTTON_LEFT, false);
}

static bool send_drag_mod(const Studio *s, MtVec2 a, MtVec2 b, SDL_Keymod mod) {
  const MtVec2 mid = {(a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f};
  SDL_SetModState(mod);
  return send_motion(s, a) && send_button(s, a, SDL_BUTTON_LEFT, true) &&
         send_motion(s, mid) && send_motion(s, b) &&
         send_button(s, b, SDL_BUTTON_LEFT, false);
}

static bool send_drag_cancel_esc(const Studio *s, MtVec2 a, MtVec2 b,
                                 SDL_Keymod mod) {
  SDL_SetModState(mod);
  return send_motion(s, a) && send_button(s, a, SDL_BUTTON_LEFT, true) &&
         send_motion(s, b) && send_key(SDLK_ESCAPE, SDL_KMOD_NONE) &&
         send_button(s, b, SDL_BUTTON_LEFT, false);
}

static bool send_drag_cancel_rclick(const Studio *s, MtVec2 a, MtVec2 b) {
  SDL_SetModState(SDL_KMOD_NONE);
  return send_motion(s, a) && send_button(s, a, SDL_BUTTON_LEFT, true) &&
         send_motion(s, b) && send_button(s, b, SDL_BUTTON_RIGHT, true) &&
         send_button(s, b, SDL_BUTTON_RIGHT, false) &&
         send_button(s, b, SDL_BUTTON_LEFT, false);
}

static bool capture_png(Studio *s, const char *path) {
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

static MtEditorNode *find_node(Studio *s, uint64_t id) {
  for (size_t i = 0; i < s->app.scene.count; ++i) {
    if (s->app.scene.nodes[i].id == id)
      return &s->app.scene.nodes[i];
  }
  return NULL;
}

static int find_node_index(const Studio *s, uint64_t id) {
  for (size_t i = 0; i < s->app.scene.count; ++i) {
    if (s->app.scene.nodes[i].id == id)
      return (int)i;
  }
  return -1;
}

static bool node_pos(const Studio *s, uint64_t id, MtVec2 *out) {
  for (size_t i = 0; i < s->app.scene.count; ++i) {
    if (s->app.scene.nodes[i].id == id) {
      *out = s->app.scene.nodes[i].transform.translation;
      return true;
    }
  }
  return false;
}

static bool world_to_screen(const Studio *s, MtVec2 world, MtVec2 *out) {
  return studio_gizmo_world_to_screen(s, world, out);
}

static void format_order_csv(const Studio *s, char *buf, size_t size) {
  buf[0] = '\0';
  size_t pos = 0;
  for (size_t i = 0; i < s->app.scene.count; ++i) {
    const int n =
        SDL_snprintf(buf + pos, size - pos, "%s%llu", i == 0 ? "" : ",",
                     (unsigned long long)s->app.scene.nodes[i].id);
    if (n <= 0 || pos + (size_t)n >= size)
      break;
    pos += (size_t)n;
  }
}

static bool copy_file_bytes(const char *src, const char *dst) {
  size_t n = 0;
  void *data = SDL_LoadFile(src, &n);
  if (!data || n == 0) {
    SDL_free(data);
    return false;
  }
  const bool ok = SDL_SaveFile(dst, data, n);
  SDL_free(data);
  return ok;
}

static bool add_sprite_node(Studio *s, uint64_t id, const char *name,
                            const char *asset, float x, float y, float sx,
                            float sy, uint64_t parent_id, bool visible) {
  MtEditorNode n = {0};
  n.id = id;
  n.parent_id = parent_id;
  n.visible = visible;
  n.transform.translation = (MtVec2){x, y};
  n.transform.scale = (MtVec2){sx, sy};
  SDL_strlcpy(n.name, name, sizeof(n.name));
  SDL_strlcpy(n.asset, asset, sizeof(n.asset));
  return mt_editor_scene_add(&s->app.scene, n) == MT_SUCCESS;
}

static bool rects_overlap(MtRect a, MtRect b) {
  return a.x < b.x + b.width && a.x + a.width > b.x && a.y < b.y + b.height &&
         a.y + a.height > b.y;
}

static bool check_hits_clean_161(const Studio *s, bool require_align,
                                 bool require_zorder) {
  if (!s || s->hit_count <= 0)
    return false;
  const float w = (float)s->app.width;
  const float h = (float)s->app.height;
  int align_hits = 0;
  int zorder_node_hits = 0;
  int zorder_out_hits = 0;
  MtRect ui_rects[96];
  int ui_n = 0;
  for (int i = 0; i < s->hit_count; ++i) {
    const Hit hit = s->edit->hits[i];
    const MtRect r = hit.area;
    if (r.width <= 0.0f || r.height <= 0.0f || r.x < -1.0f || r.y < -1.0f ||
        r.x + r.width > w + 1.0f || r.y + r.height > h + 1.0f) {
      SDL_SetError("#161 hit sinir disi: action=%d idx=%d "
                   "rect=(%.1f,%.1f,%.1f,%.1f) win=(%.0f,%.0f)",
                   (int)hit.action, hit.index, r.x, r.y, r.width, r.height, w,
                   h);
      return false;
    }
    const bool track =
        (hit.action == ALIGN_NODES || hit.action == ZORDER_NODE ||
         hit.action == ZORDER_OUTLINER);
    if (!track)
      continue;
    if (hit.action == ALIGN_NODES)
      ++align_hits;
    if (hit.action == ZORDER_NODE)
      ++zorder_node_hits;
    if (hit.action == ZORDER_OUTLINER)
      ++zorder_out_hits;
    for (int j = 0; j < ui_n; ++j) {
      if (rects_overlap(r, ui_rects[j])) {
        SDL_SetError(
            "#161 hit cakismasi: action=%d idx=%d rect=(%.1f,%.1f,%.1f,%.1f)",
            (int)hit.action, hit.index, r.x, r.y, r.width, r.height);
        return false;
      }
    }
    if (ui_n < 96)
      ui_rects[ui_n++] = r;
  }
  if (require_align && align_hits != 6) {
    SDL_SetError("#161 ALIGN_NODES sayisi beklenen=6 gercek=%d", align_hits);
    return false;
  }
  if (require_zorder) {
    const int expected_zorder =
        (studio_can_reorder_selected(s, STUDIO_ZORDER_BACK) ? 1 : 0) +
        (studio_can_reorder_selected(s, STUDIO_ZORDER_BACKWARD) ? 1 : 0) +
        (studio_can_reorder_selected(s, STUDIO_ZORDER_FORWARD) ? 1 : 0) +
        (studio_can_reorder_selected(s, STUDIO_ZORDER_FRONT) ? 1 : 0);
    if (expected_zorder <= 0 || zorder_node_hits != expected_zorder ||
        zorder_out_hits != 0) {
      SDL_SetError("#161 ZORDER hit sayilari beklenen=%d node=%d outliner=%d",
                   expected_zorder, zorder_node_hits, zorder_out_hits);
      return false;
    }
  }
  return true;
}

static bool has_hit(const Studio *s, Action action, int index) {
  for (int i = 0; i < s->hit_count; ++i) {
    if (s->edit->hits[i].action == action && s->edit->hits[i].index == index)
      return true;
  }
  return false;
}

static bool set_multi_ids(Studio *s, const uint64_t *ids, int count) {
  if (!studio_reserve_ids(&s->multi_sel, &s->multi_sel_capacity, (size_t)count))
    return false;
  studio_sel_clear(s);
  for (int i = 0; i < count; ++i) {
    s->multi_sel[s->multi_sel_count++] = ids[i];
  }
  if (count > 0) {
    const int idx = find_node_index(s, ids[0]);
    s->app.selected = idx >= 0 ? (size_t)idx : SIZE_MAX;
  } else {
    s->app.selected = SIZE_MAX;
  }
  return true;
}

static bool multi_eq(const Studio *s, const uint64_t *expected, int count) {
  if (s->multi_sel_count != count)
    return false;
  for (int i = 0; i < count; ++i) {
    if (s->multi_sel[i] != expected[i])
      return false;
  }
  return true;
}

static bool order_eq(const Studio *s, const uint64_t *expected, size_t count) {
  if (s->app.scene.count != count)
    return false;
  for (size_t i = 0; i < count; ++i) {
    if (s->app.scene.nodes[i].id != expected[i])
      return false;
  }
  return true;
}

static void reset_test_positions(Studio *s) {
  MtEditorNode *r = find_node(s, 1);
  MtEditorNode *g = find_node(s, 2);
  MtEditorNode *b = find_node(s, 3);
  MtEditorNode *c = find_node(s, 4);
  MtEditorNode *l = find_node(s, 5);
  MtEditorNode *h = find_node(s, 6);
  if (r)
    r->transform.translation = (MtVec2){-2.0f, 0.8f};
  if (g)
    g->transform.translation = (MtVec2){0.0f, 0.0f};
  if (b)
    b->transform.translation = (MtVec2){2.0f, -0.8f};
  if (c)
    c->transform.translation = (MtVec2){-2.0f, -1.2f};
  if (l)
    l->transform.translation = (MtVec2){0.0f, 1.8f};
  if (h)
    h->transform.translation = (MtVec2){2.0f, 1.8f};
  (void)mt_editor_history_push(s->app.history, &s->app.scene, 0U);
}

static struct {
  MtVec2 r0, g0, b0, c0, l0, h0;
  MtVec2 group_center0;
  char saved_order[128];
  bool shot_saved;
} g_st;

bool studio_check_zorder_align(Studio *s, int step, bool compact, int mode,
                               char **args) {
  /* mode: 0 = full suite, 1 = reopen verify, 2 = parity project save */
  if (mode == 1) {
    char actual[128];
    format_order_csv(s, actual, sizeof(actual));
    const char *expected = args[1] ? args[1] : "";
    if (s->app.scene.count != 6 || strcmp(actual, expected) != 0) {
      SDL_SetError(
          "#161 reopen order uyusmazligi: beklenen=%s gercek=%s count=%zu",
          expected, actual, s->app.scene.count);
      return false;
    }
    const MtEditorNode *child = find_node(s, 4);
    if (!child || child->parent_id != 1) {
      SDL_SetError("#161 reopen parent-child bozuldu");
      return false;
    }
    const MtEditorNode *hidden = find_node(s, 6);
    if (!hidden || hidden->visible) {
      SDL_SetError("#161 reopen hidden gorunurluk bozuldu");
      return false;
    }
    const uint64_t primary = s->app.selected < s->app.scene.count
                                 ? s->app.scene.nodes[s->app.selected].id
                                 : 0;
    printf("ZORDER_ALIGN_REOPEN_OK count=%zu order=%s parent_ok=1 hidden_ok=1 "
           "primary=%llu group=",
           s->app.scene.count, actual, (unsigned long long)primary);
    if (!s->multi_sel_count)
      putchar('-');
    for (int i = 0; i < s->multi_sel_count; ++i)
      printf("%s%llu", i ? "," : "", (unsigned long long)s->multi_sel[i]);
    putchar('\n');
    fflush(stdout);
    return true;
  }

  if (mode == 2) {
    const char *proj_dir = args[0];
    const char *red_src = args[1];
    const char *green_src = args[2];
    const int order = args[3] ? atoi(args[3]) : 0;
    if (step == 0) {
      if (!studio_new_project(s, proj_dir, "ZOrderParity161"))
        return false;
      char dst_r[1024], dst_g[1024];
      SDL_snprintf(dst_r, sizeof(dst_r), "%s/assets/red.png", proj_dir);
      SDL_snprintf(dst_g, sizeof(dst_g), "%s/assets/green.png", proj_dir);
      if (!copy_file_bytes(red_src, dst_r) ||
          !copy_file_bytes(green_src, dst_g))
        return false;
      studio_reload_assets(s);
      mt_editor_scene_free(&s->app.scene);
      mt_editor_scene_init(&s->app.scene);
      if (!add_sprite_node(s, 1, "Red", "assets/red.png", 0.0f, 0.0f, 3.0f,
                           3.0f, 0, true) ||
          !add_sprite_node(s, 2, "Green", "assets/green.png", 0.0f, 0.0f, 3.0f,
                           3.0f, 0, true))
        return false;
      s->app.next_id = 3;
      s->app.selected = 0; /* Red */
      s->app.camera.position = (MtVec2){0.0f, 0.0f};
      s->app.camera.zoom = 60.0f;
      s->app.tool = MT_ETOOL_SELECT;
      s->gizmo_mode = STUDIO_GIZMO_MOVE;
      studio_sel_clear(s);
      (void)mt_editor_history_push(s->app.history, &s->app.scene, 0U);
      return true;
    }
    if (step == 1) {
      if (order == 1) {
        if (!has_hit(s, ZORDER_NODE, STUDIO_ZORDER_FRONT)) {
          SDL_SetError("#161 parity ZORDER_NODE Front bulunamadi");
          return false;
        }
        return studio_test_click(s, ZORDER_NODE, STUDIO_ZORDER_FRONT);
      }
      return true;
    }
    if (step == 2) {
      const uint64_t expected_top = order == 1 ? 1U : 2U;
      if (s->app.scene.count != 2 ||
          s->app.scene.nodes[s->app.scene.count - 1].id != expected_top) {
        SDL_SetError("#161 parity siralama hatali: order=%d", order);
        return false;
      }
      return send_key(SDLK_S, SDL_KMOD_NONE);
    }
    if (step == 3) {
      printf("ZORDER_PARITY_SAVED order=%d top=%s\n", order,
             order == 1 ? "red" : "green");
      fflush(stdout);
      return true;
    }
    return true;
  }

  /* mode == 0: Full real SDL suite */
  const char *proj_dir = args[0];
  const char *red_src = args[1];
  const char *green_src = args[2];
  const char *blue_src = args[3];
  const char *shot_path = args[4];

  switch (step) {
  case 0: {
    g_st.shot_saved = false;
    g_st.saved_order[0] = '\0';
    if (!studio_new_project(s, proj_dir, "ZOrderAlign161"))
      return false;
    char dst_r[1024], dst_g[1024], dst_b[1024];
    SDL_snprintf(dst_r, sizeof(dst_r), "%s/assets/red.png", proj_dir);
    SDL_snprintf(dst_g, sizeof(dst_g), "%s/assets/green.png", proj_dir);
    SDL_snprintf(dst_b, sizeof(dst_b), "%s/assets/blue.png", proj_dir);
    if (!copy_file_bytes(red_src, dst_r) ||
        !copy_file_bytes(green_src, dst_g) || !copy_file_bytes(blue_src, dst_b))
      return false;
    studio_reload_assets(s);
    mt_editor_scene_free(&s->app.scene);
    mt_editor_scene_init(&s->app.scene);
    if (!add_sprite_node(s, 1, "Red", "assets/red.png", -2.0f, 0.8f, 1.0f, 1.0f,
                         0, true) ||
        !add_sprite_node(s, 2, "Green", "assets/green.png", 0.0f, 0.0f, 1.0f,
                         1.0f, 0, true) ||
        !add_sprite_node(s, 3, "Blue", "assets/blue.png", 2.0f, -0.8f, 1.0f,
                         1.0f, 0, true) ||
        !add_sprite_node(s, 4, "Child", "assets/green.png", -2.0f, -1.2f, 0.7f,
                         0.7f, 1, true) ||
        !add_sprite_node(s, 5, "Locked", "assets/blue.png", 0.0f, 1.8f, 1.0f,
                         1.0f, 0, true) ||
        !add_sprite_node(s, 6, "Hidden", "assets/red.png", 2.0f, 1.8f, 1.0f,
                         1.0f, 0, false))
      return false;
    s->app.next_id = 7;
    s->app.selected = 0;
    s->app.camera.position = (MtVec2){0.0f, 0.0f};
    s->app.camera.zoom = compact ? 52.0f : 60.0f;
    s->app.tool = MT_ETOOL_SELECT;
    s->gizmo_mode = STUDIO_GIZMO_MOVE;
    s->hide_gizmo = false;
    s->app.grid_snap = false;
    studio_set_locked(s, 5, true);
    studio_sel_clear(s);
    (void)mt_editor_history_push(s->app.history, &s->app.scene, 0U);
    return true;
  }
  case 1: {
    /* Plain marquee covering Red(1), Green(2), Locked(5), Hidden(6). */
    MtVec2 p0, p1;
    if (!world_to_screen(s, (MtVec2){-3.0f, 2.5f}, &p0) ||
        !world_to_screen(s, (MtVec2){1.0f, -0.4f}, &p1))
      return false;
    return send_drag_mod(s, p0, p1, SDL_KMOD_NONE);
  }
  case 2: {
    SDL_SetModState(SDL_KMOD_NONE);
    const uint64_t want[] = {1, 2};
    if (!multi_eq(s, want, 2)) {
      SDL_SetError("#161 plain marquee hatali: count=%d", s->multi_sel_count);
      return false;
    }
    /* Shift+Marquee adding Blue(3). */
    MtVec2 p0, p1;
    if (!world_to_screen(s, (MtVec2){1.2f, 0.1f}, &p0) ||
        !world_to_screen(s, (MtVec2){3.0f, -1.6f}, &p1))
      return false;
    return send_drag_mod(s, p0, p1, SDL_KMOD_LSHIFT);
  }
  case 3: {
    SDL_SetModState(SDL_KMOD_NONE);
    const uint64_t want[] = {1, 2, 3};
    if (!multi_eq(s, want, 3)) {
      SDL_SetError("#161 Shift+Marquee hatali: count=%d", s->multi_sel_count);
      return false;
    }
    /* Shift+Marquee cancel via Esc preserves selection. */
    MtVec2 p0, p1;
    if (!world_to_screen(s, (MtVec2){-3.0f, -0.8f}, &p0) ||
        !world_to_screen(s, (MtVec2){-1.0f, -2.0f}, &p1))
      return false;
    return send_drag_cancel_esc(s, p0, p1, SDL_KMOD_LSHIFT);
  }
  case 4: {
    SDL_SetModState(SDL_KMOD_NONE);
    const uint64_t want[] = {1, 2, 3};
    if (s->box_selecting || !multi_eq(s, want, 3)) {
      SDL_SetError("#161 marquee Esc iptali hatali");
      return false;
    }
    /* Shift+Click remove Green(2), keeping order {1, 3}. */
    MtVec2 pg;
    if (!world_to_screen(s, (MtVec2){0.0f, 0.0f}, &pg))
      return false;
    return send_click_mod(s, pg, SDL_KMOD_LSHIFT);
  }
  case 5: {
    SDL_SetModState(SDL_KMOD_NONE);
    const uint64_t want[] = {1, 3};
    if (!multi_eq(s, want, 2)) {
      SDL_SetError("#161 Shift+Click cikarma sira bozuk: count=%d",
                   s->multi_sel_count);
      return false;
    }
    /* Shift+Click re-add Green(2) -> order {1, 3, 2}. */
    MtVec2 pg;
    if (!world_to_screen(s, (MtVec2){0.0f, 0.0f}, &pg))
      return false;
    return send_click_mod(s, pg, SDL_KMOD_LSHIFT);
  }
  case 6: {
    SDL_SetModState(SDL_KMOD_NONE);
    const uint64_t want[] = {1, 3, 2};
    if (!multi_eq(s, want, 3)) {
      SDL_SetError("#161 Shift+Click ekleme sira bozuk: count=%d",
                   s->multi_sel_count);
      return false;
    }
    /* Shift+Click Locked(5) is rejected. */
    MtVec2 pl;
    if (!world_to_screen(s, (MtVec2){0.0f, 1.8f}, &pl))
      return false;
    return send_click_mod(s, pl, SDL_KMOD_LSHIFT);
  }
  case 7: {
    SDL_SetModState(SDL_KMOD_NONE);
    const uint64_t want[] = {1, 3, 2};
    if (!multi_eq(s, want, 3)) {
      SDL_SetError("#161 kilitli Shift+Click reddedilmedi");
      return false;
    }
    /* Check Outliner single-click then Shift+Click removes last item to empty.
     */
    return studio_test_click(s, SELECT, 0);
  }
  case 8: {
    if (s->multi_sel_count != 0 || s->app.selected != 0) {
      fprintf(stderr, "#161 step 8: multi_sel=%d selected=%zu\n",
              s->multi_sel_count, s->app.selected);
      return false;
    }
    MtVec2 pr;
    if (!world_to_screen(s, (MtVec2){-2.0f, 0.8f}, &pr))
      return false;
    return send_click_mod(s, pr, SDL_KMOD_LSHIFT);
  }
  case 9: {
    SDL_SetModState(SDL_KMOD_NONE);
    if (s->app.selected != SIZE_MAX || s->multi_sel_count != 0) {
      SDL_SetError("#161 son secili oge Shift+Click ile kaldirilamadi");
      return false;
    }
    /* Set group {1, 2, 3} for group Move gizmo checks. */
    const uint64_t grp[] = {1, 2, 3};
    set_multi_ids(s, grp, 3);
    s->gizmo_mode = STUDIO_GIZMO_MOVE;
    return node_pos(s, 1, &g_st.r0) && node_pos(s, 2, &g_st.g0) &&
           node_pos(s, 3, &g_st.b0) && node_pos(s, 4, &g_st.c0) &&
           node_pos(s, 5, &g_st.l0) && node_pos(s, 6, &g_st.h0);
  }
  case 10: {
    StudioGizmoGeom g = {0};
    if (!studio_gizmo_compute(s, &g) || !g.valid || !g.is_group) {
      SDL_SetError("#161 grup Move gizmo olusturulamadi");
      return false;
    }
    g_st.group_center0 = g.origin_screen;
    /* No-op click on center. */
    return send_click_mod(s, g.origin_screen, SDL_KMOD_NONE);
  }
  case 11: {
    MtVec2 r, g, b, c;
    if (!node_pos(s, 1, &r) || !node_pos(s, 2, &g) || !node_pos(s, 3, &b) ||
        !node_pos(s, 4, &c))
      return false;
    if (!near2(r, g_st.r0) || !near2(g, g_st.g0) || !near2(b, g_st.b0) ||
        !near2(c, g_st.c0)) {
      SDL_SetError("#161 no-op grup gizmo pozisyon degistirdi");
      return false;
    }
    /* Cancel via Esc. */
    const MtVec2 dst = {g_st.group_center0.x + 36.0f,
                        g_st.group_center0.y - 24.0f};
    return send_drag_cancel_esc(s, g_st.group_center0, dst, SDL_KMOD_NONE);
  }
  case 12: {
    MtVec2 r, g, b, c;
    if (!node_pos(s, 1, &r) || !node_pos(s, 2, &g) || !node_pos(s, 3, &b) ||
        !node_pos(s, 4, &c))
      return false;
    if (!near2(r, g_st.r0) || !near2(g, g_st.g0) || !near2(b, g_st.b0) ||
        !near2(c, g_st.c0)) {
      SDL_SetError("#161 Esc grup gizmo iptali basarisiz");
      return false;
    }
    /* Cancel via Right-click. */
    const MtVec2 dst = {g_st.group_center0.x + 36.0f,
                        g_st.group_center0.y - 24.0f};
    return send_drag_cancel_rclick(s, g_st.group_center0, dst);
  }
  case 13: {
    MtVec2 r, g, b, c;
    if (!node_pos(s, 1, &r) || !node_pos(s, 2, &g) || !node_pos(s, 3, &b) ||
        !node_pos(s, 4, &c))
      return false;
    if (!near2(r, g_st.r0) || !near2(g, g_st.g0) || !near2(b, g_st.b0) ||
        !near2(c, g_st.c0)) {
      SDL_SetError("#161 sag-tik grup gizmo iptali basarisiz");
      return false;
    }
    /* Free center drag of group {1, 2, 3} -> Child(4) moves once with Red(1).
     */
    const MtVec2 dst = {g_st.group_center0.x + 30.0f,
                        g_st.group_center0.y - 24.0f};
    return send_drag_mod(s, g_st.group_center0, dst, SDL_KMOD_NONE);
  }
  case 14: {
    MtVec2 r, g, b, c, l, h;
    if (!node_pos(s, 1, &r) || !node_pos(s, 2, &g) || !node_pos(s, 3, &b) ||
        !node_pos(s, 4, &c) || !node_pos(s, 5, &l) || !node_pos(s, 6, &h))
      return false;
    const MtVec2 dr = {r.x - g_st.r0.x, r.y - g_st.r0.y};
    if (fabsf(dr.x) < 0.1f || fabsf(dr.y) < 0.1f ||
        !near2((MtVec2){g.x - g_st.g0.x, g.y - g_st.g0.y}, dr) ||
        !near2((MtVec2){b.x - g_st.b0.x, b.y - g_st.b0.y}, dr) ||
        !near2((MtVec2){c.x - g_st.c0.x, c.y - g_st.c0.y}, dr) ||
        !near2(l, g_st.l0) || !near2(h, g_st.h0)) {
      SDL_SetError("#161 grup serbest tasima veya parent-child hatali");
      return false;
    }
    /* Single atomic Undo. */
    return send_key(SDLK_Z, SDL_KMOD_CTRL);
  }
  case 15: {
    MtVec2 r, g, b, c;
    if (!node_pos(s, 1, &r) || !node_pos(s, 2, &g) || !node_pos(s, 3, &b) ||
        !node_pos(s, 4, &c))
      return false;
    if (!near2(r, g_st.r0) || !near2(g, g_st.g0) || !near2(b, g_st.b0) ||
        !near2(c, g_st.c0)) {
      SDL_SetError("#161 atomik Undo basarisiz");
      return false;
    }
    /* Single atomic Redo. */
    return send_key(SDLK_Y, SDL_KMOD_CTRL);
  }
  case 16: {
    MtVec2 r, g, b, c;
    if (!node_pos(s, 1, &r) || !node_pos(s, 2, &g) || !node_pos(s, 3, &b) ||
        !node_pos(s, 4, &c))
      return false;
    if (near2(r, g_st.r0) || near2(c, g_st.c0)) {
      SDL_SetError("#161 atomik Redo basarisiz");
      return false;
    }
    /* Undo back to baseline for X/Y/Snap drags. */
    return send_key(SDLK_Z, SDL_KMOD_CTRL);
  }
  case 17: {
    StudioGizmoGeom g = {0};
    if (!studio_gizmo_compute(s, &g) || !g.is_group)
      return false;
    const MtVec2 x_end = g.move_x_end;
    return send_drag_mod(s, x_end, (MtVec2){x_end.x + 36.0f, x_end.y},
                         SDL_KMOD_NONE);
  }
  case 18: {
    MtVec2 r, g, b, c;
    if (!node_pos(s, 1, &r) || !node_pos(s, 2, &g) || !node_pos(s, 3, &b) ||
        !node_pos(s, 4, &c))
      return false;
    const float dx = r.x - g_st.r0.x;
    if (fabsf(dx) < 0.1f || !nearf(r.y, g_st.r0.y) ||
        !nearf(g.x - g_st.g0.x, dx) || !nearf(g.y, g_st.g0.y) ||
        !nearf(c.x - g_st.c0.x, dx) || !nearf(c.y, g_st.c0.y)) {
      SDL_SetError("#161 grup X eksen tasima hatali");
      return false;
    }
    return send_key(SDLK_Z, SDL_KMOD_CTRL);
  }
  case 19: {
    StudioGizmoGeom g = {0};
    if (!studio_gizmo_compute(s, &g) || !g.is_group)
      return false;
    const MtVec2 y_end = g.move_y_end;
    return send_drag_mod(s, y_end, (MtVec2){y_end.x, y_end.y - 36.0f},
                         SDL_KMOD_NONE);
  }
  case 20: {
    MtVec2 r, g, b, c;
    if (!node_pos(s, 1, &r) || !node_pos(s, 2, &g) || !node_pos(s, 3, &b) ||
        !node_pos(s, 4, &c))
      return false;
    const float dy = r.y - g_st.r0.y;
    if (fabsf(dy) < 0.1f || !nearf(r.x, g_st.r0.x) ||
        !nearf(g.y - g_st.g0.y, dy) || !nearf(g.x, g_st.g0.x) ||
        !nearf(c.y - g_st.c0.y, dy) || !nearf(c.x, g_st.c0.x)) {
      SDL_SetError("#161 grup Y eksen tasima hatali");
      return false;
    }
    return send_key(SDLK_Z, SDL_KMOD_CTRL);
  }
  case 21: {
    /* Snap ON group move drag. */
    s->app.grid_snap = true;
    s->app.grid_size = 0.5f;
    StudioGizmoGeom g = {0};
    if (!studio_gizmo_compute(s, &g) || !g.is_group)
      return false;
    const MtVec2 dst = {g.origin_screen.x + 52.0f, g.origin_screen.y};
    return send_drag_mod(s, g.origin_screen, dst, SDL_KMOD_NONE);
  }
  case 22: {
    MtVec2 r, c;
    if (!node_pos(s, 1, &r) || !node_pos(s, 4, &c))
      return false;
    const float dx = r.x - g_st.r0.x;
    const float snapped = roundf(r.x / 0.5f) * 0.5f;
    if (fabsf(dx) < 0.25f || !nearf(r.x, snapped) ||
        !nearf(c.x - g_st.c0.x, dx)) {
      SDL_SetError("#161 Snap grup tasima hatali: r.x=%.3f dx=%.3f", r.x, dx);
      return false;
    }
    s->app.grid_snap = false;
    return send_key(SDLK_Z, SDL_KMOD_CTRL);
  }
  case 23: {
    /* Both parent(1) and child(4) selected: NO double-move! */
    const uint64_t grp[] = {1, 2, 3, 4};
    set_multi_ids(s, grp, 4);
    StudioGizmoGeom g = {0};
    if (!studio_gizmo_compute(s, &g) || !g.is_group)
      return false;
    const MtVec2 dst = {g.origin_screen.x + 30.0f, g.origin_screen.y - 18.0f};
    return send_drag_mod(s, g.origin_screen, dst, SDL_KMOD_NONE);
  }
  case 24: {
    MtVec2 r, c;
    if (!node_pos(s, 1, &r) || !node_pos(s, 4, &c))
      return false;
    const MtVec2 dr = {r.x - g_st.r0.x, r.y - g_st.r0.y};
    const MtVec2 dc = {c.x - g_st.c0.x, c.y - g_st.c0.y};
    if (fabsf(dr.x) < 0.1f || !near2(dr, dc)) {
      SDL_SetError(
          "#161 parent+child cift tasima hatasi: dr=(%.2f,%.2f) dc=(%.2f,%.2f)",
          dr.x, dr.y, dc.x, dc.y);
      return false;
    }
    return send_key(SDLK_Z, SDL_KMOD_CTRL);
  }
  case 25: {
    /* Play guard: enter Play, verify gizmo off, align/zorder blocked. */
    const uint64_t grp[] = {1, 2, 3};
    set_multi_ids(s, grp, 3);
    return studio_test_click(s, COMMAND, MT_ECMD_TOGGLE_PLAY);
  }
  case 26: {
    StudioGizmoGeom g = {0};
    if (!s->app.playing || studio_gizmo_compute(s, &g)) {
      SDL_SetError("#161 Play sirasinda gizmo aktif kaldi");
      return false;
    }
    if (studio_align_selected(s, 0) ||
        studio_reorder_selected(s, STUDIO_ZORDER_FRONT)) {
      SDL_SetError("#161 Play sirasinda align/zorder engellenmedi");
      return false;
    }
    return studio_test_click(s, COMMAND, MT_ECMD_TOGGLE_PLAY);
  }
  case 27: {
    if (s->app.playing) {
      SDL_SetError("#161 Play modundan cikilamadi");
      return false;
    }
    reset_test_positions(s);
    const uint64_t grp[] = {1, 2, 3};
    set_multi_ids(s, grp, 3);
    return true;
  }
  case 28: {
    /* Verify all 6 ALIGN_NODES buttons visible and click Left(0). */
    if (!check_hits_clean_161(s, true, true))
      return false;
    return studio_test_click(s, ALIGN_NODES, 0); /* Left */
  }
  case 29: {
    MtVec2 r, g, b;
    if (!node_pos(s, 1, &r) || !node_pos(s, 2, &g) || !node_pos(s, 3, &b))
      return false;
    if (!nearf(r.x, g.x) || !nearf(g.x, b.x)) {
      SDL_SetError("#161 ALIGN Left basarisiz");
      return false;
    }
    return send_key(SDLK_Z, SDL_KMOD_CTRL) &&
           studio_test_click(s, ALIGN_NODES, 4); /* Center */
  }
  case 30: {
    MtVec2 r, g, b;
    if (!node_pos(s, 1, &r) || !node_pos(s, 2, &g) || !node_pos(s, 3, &b))
      return false;
    if (!nearf(r.x, g.x) || !nearf(g.x, b.x)) {
      SDL_SetError("#161 ALIGN Center basarisiz");
      return false;
    }
    return send_key(SDLK_Z, SDL_KMOD_CTRL) &&
           studio_test_click(s, ALIGN_NODES, 2); /* Right */
  }
  case 31: {
    MtVec2 r, g, b;
    if (!node_pos(s, 1, &r) || !node_pos(s, 2, &g) || !node_pos(s, 3, &b))
      return false;
    if (!nearf(r.x, g.x) || !nearf(g.x, b.x)) {
      SDL_SetError("#161 ALIGN Right basarisiz");
      return false;
    }
    return send_key(SDLK_Z, SDL_KMOD_CTRL) &&
           studio_test_click(s, ALIGN_NODES, 1); /* Top */
  }
  case 32: {
    MtVec2 r, g, b;
    if (!node_pos(s, 1, &r) || !node_pos(s, 2, &g) || !node_pos(s, 3, &b))
      return false;
    if (!nearf(r.y, g.y) || !nearf(g.y, b.y)) {
      SDL_SetError("#161 ALIGN Top basarisiz");
      return false;
    }
    return send_key(SDLK_Z, SDL_KMOD_CTRL) &&
           studio_test_click(s, ALIGN_NODES, 5); /* Middle */
  }
  case 33: {
    MtVec2 r, g, b;
    if (!node_pos(s, 1, &r) || !node_pos(s, 2, &g) || !node_pos(s, 3, &b))
      return false;
    if (!nearf(r.y, g.y) || !nearf(g.y, b.y)) {
      SDL_SetError("#161 ALIGN Middle basarisiz");
      return false;
    }
    return send_key(SDLK_Z, SDL_KMOD_CTRL) &&
           studio_test_click(s, ALIGN_NODES, 3); /* Bottom */
  }
  case 34: {
    MtVec2 r, g, b;
    if (!node_pos(s, 1, &r) || !node_pos(s, 2, &g) || !node_pos(s, 3, &b))
      return false;
    if (!nearf(r.y, g.y) || !nearf(g.y, b.y)) {
      SDL_SetError("#161 ALIGN Bottom basarisiz");
      return false;
    }
    return send_key(SDLK_Z, SDL_KMOD_CTRL);
  }
  case 35: {
    /* Single-selection Z-Order: Inspector ZORDER_NODE + Outliner
     * ZORDER_OUTLINER */
    studio_sel_clear(s);
    s->app.selected = 0; /* Red id=1 at index 0 */
    if (studio_can_reorder_selected(s, STUDIO_ZORDER_BACK) ||
        studio_can_reorder_selected(s, STUDIO_ZORDER_BACKWARD)) {
      SDL_SetError("#161 sinir no-op kontrolu basarisiz");
      return false;
    }
    return studio_test_click(s, ZORDER_NODE, STUDIO_ZORDER_FORWARD);
  }
  case 36: {
    const uint64_t want[] = {2, 1, 3, 4, 5, 6};
    if (!order_eq(s, want, 6) || s->app.scene.nodes[s->app.selected].id != 1) {
      SDL_SetError("#161 ZORDER_NODE FORWARD hatali");
      return false;
    }
    return studio_test_click(s, ZORDER_NODE, STUDIO_ZORDER_FRONT) &&
           send_key(SDLK_F10, SDL_KMOD_NONE);
  }
  case 37: {
    const uint64_t want[] = {2, 3, 4, 5, 6, 1};
    if (!order_eq(s, want, 6) || s->app.scene.nodes[s->app.selected].id != 1) {
      SDL_SetError("#161 ZORDER_NODE FRONT hatali");
      return false;
    }
    return studio_test_click(s, ZORDER_OUTLINER, STUDIO_ZORDER_BACKWARD);
  }
  case 38: {
    const uint64_t want[] = {2, 3, 4, 5, 1, 6};
    if (!order_eq(s, want, 6) || s->app.scene.nodes[s->app.selected].id != 1) {
      SDL_SetError("#161 ZORDER_OUTLINER BACKWARD hatali");
      return false;
    }
    return studio_test_click(s, ZORDER_OUTLINER, STUDIO_ZORDER_BACK);
  }
  case 39: {
    const uint64_t want[] = {1, 2, 3, 4, 5, 6};
    if (!order_eq(s, want, 6) || s->app.scene.nodes[s->app.selected].id != 1) {
      SDL_SetError("#161 ZORDER_OUTLINER BACK hatali");
      return false;
    }
    /* Undo returns to {2,3,4,5,1,6}, keeps ID selection on 1. */
    return send_key(SDLK_Z, SDL_KMOD_CTRL);
  }
  case 40: {
    const uint64_t want[] = {2, 3, 4, 5, 1, 6};
    if (!order_eq(s, want, 6) || s->app.scene.nodes[s->app.selected].id != 1) {
      SDL_SetError("#161 ZORDER Undo ID secim bozuk");
      return false;
    }
    /* Multi-selection stable order: {Green(2), Blue(3)} -> Outliner BACK. */
    const uint64_t grp[] = {2, 3};
    set_multi_ids(s, grp, 2);
    return studio_test_click(s, ZORDER_OUTLINER, STUDIO_ZORDER_FRONT) &&
           send_key(SDLK_F10, SDL_KMOD_NONE);
  }
  case 41: {
    const uint64_t want[] = {4, 5, 1, 6, 2, 3};
    if (!order_eq(s, want, 6)) {
      SDL_SetError("#161 multi ZORDER_OUTLINER FRONT stabil sira bozuk");
      return false;
    }
    return studio_test_click(s, ZORDER_NODE, STUDIO_ZORDER_BACK);
  }
  case 42: {
    const uint64_t want[] = {2, 3, 4, 5, 1, 6};
    if (!order_eq(s, want, 6)) {
      SDL_SetError("#161 multi ZORDER_NODE BACK stabil sira bozuk");
      return false;
    }
    /* Save project for reopen test in new process. */
    format_order_csv(s, g_st.saved_order, sizeof(g_st.saved_order));
    const uint64_t grp[] = {1, 2, 3};
    if (!set_multi_ids(s, grp, 3))
      return false;
    s->gizmo_mode = STUDIO_GIZMO_MOVE;
    s->hide_gizmo = false;
    s->inspector_scroll = 0.0f;
    return send_key(SDLK_S, SDL_KMOD_NONE) &&
           studio_test_click(s, BOTTOM_TAB, s->show_log ? 1 : 0);
  }
  case 43: {
    for (size_t j = 0; j < s->app.scene.count; ++j) {
      const char *path = s->app.scene.nodes[j].asset;
      const Media *asset = studio_find(s, path);
      if (!asset || asset->broken) {
        SDL_SetError("#161 missing sprite: %s", path);
        return false;
      }
    }
    if (!s->hide_bottom)
      return false;
    if (s->ui_clipped_count != 0 || !check_hits_clean_161(s, true, true)) {
      SDL_SetError("#161 screenshot oncesi clipped=%d", s->ui_clipped_count);
      return false;
    }
    if (shot_path && shot_path[0]) {
      if (!capture_png(s, shot_path)) {
        SDL_SetError("#161 PNG kaydedilemedi: %s", shot_path);
        return false;
      }
      g_st.shot_saved = true;
    }
    /* Switch to min splitters and re-verify layout on next draw frame. */
    s->panel_left_w = STUDIO_LEFT_MIN_W;
    s->panel_right_w = STUDIO_RIGHT_MIN_W;
    s->panel_bottom_h = STUDIO_BOTTOM_MIN_H;
    return studio_draw(s);
  }
  case 44: {
    if (s->ui_clipped_count != 0 || !check_hits_clean_161(s, true, true)) {
      SDL_SetError("#161 min splitter clipped=%d", s->ui_clipped_count);
      return false;
    }
    /* Görüntüden sonra dar pencerede grubu tekli seçimle değiştir.
     * Geniş pencerede S ile kaydedilen üçlü grup diskte kalır. */
    if (compact) {
      studio_sel_clear(s);
      s->app.selected = (size_t)find_node_index(s, 3);
      if (studio_save_bundle(s, s->scene_path) != STUDIO_SAVE_OK)
        return false;
    }
    /* Sahne hedefe taşındıktan sonra hata üret. Yeni süreçte hem gizli
     * düğümün hem de önceki seçimin korunduğunu denetle. */
    MtEditorNode *hidden = find_node(s, 6);
    if (!hidden || hidden->visible)
      return false;
    hidden->visible = true;
    studio_sel_clear(s);
    s->app.selected = SIZE_MAX;
    s->edit->save_fail_commit = 2;
    const StudioSaveStatus failed = studio_save_bundle(s, s->scene_path);
    s->edit->save_fail_commit = 0;
    if (failed != STUDIO_SAVE_FAILED)
      return false;
    printf("ZORDER_ALIGN_OK compact=%d size=%ux%u marquee=1 shift_marquee=1 "
           "shift_click=1 group_gizmo=1 snap=1 parent_child=1 undo_redo=1 "
           "cancel_play=1 align_6=1 zorder_ui=1 min_splitters=1 clipped=0 "
           "overlap=0 order=%s shot=%d\n",
           compact ? 1 : 0, s->app.width, s->app.height, g_st.saved_order,
           g_st.shot_saved ? 1 : 0);
    fflush(stdout);
    return true;
  }
  default:
    return true;
  }
}
