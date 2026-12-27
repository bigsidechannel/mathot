#include "studio.h"
#include <math.h>
#include <stdio.h>

static const float kEps = 0.02f;
static const float kDegToRad = 0.01745329251994329577f;
static const float kRadToDeg = 57.2957795130823208768f;

static bool near(float a, float b) { return fabsf(a - b) <= kEps; }

static bool near2(MtVec2 a, MtVec2 b) {
  return near(a.x, b.x) && near(a.y, b.y);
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

static bool send_drag(const Studio *s, MtVec2 a, MtVec2 b) {
  const MtVec2 mid = {(a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f};
  return send_motion(s, a) && send_button(s, a, SDL_BUTTON_LEFT, true) &&
         send_motion(s, mid) && send_motion(s, b) &&
         send_button(s, b, SDL_BUTTON_LEFT, false);
}

static bool send_drag_cancel_esc(const Studio *s, MtVec2 a, MtVec2 b) {
  return send_motion(s, a) && send_button(s, a, SDL_BUTTON_LEFT, true) &&
         send_motion(s, b) && send_key(SDLK_ESCAPE, SDL_KMOD_NONE) &&
         send_button(s, b, SDL_BUTTON_LEFT, false);
}

static bool send_drag_cancel_rclick(const Studio *s, MtVec2 a, MtVec2 b) {
  return send_motion(s, a) && send_button(s, a, SDL_BUTTON_LEFT, true) &&
         send_motion(s, b) && send_button(s, b, SDL_BUTTON_RIGHT, true) &&
         send_button(s, b, SDL_BUTTON_RIGHT, false) &&
         send_button(s, b, SDL_BUTTON_LEFT, false);
}

static bool send_click_with_mod(const Studio *s, MtVec2 surface_pt,
                                SDL_Keymod mod) {
  SDL_SetModState(mod);
  const bool ok = send_motion(s, surface_pt) &&
                  send_button(s, surface_pt, SDL_BUTTON_LEFT, true) &&
                  send_button(s, surface_pt, SDL_BUTTON_LEFT, false);
  return ok;
}

static bool capture_gizmo_png(Studio *s, const char *path) {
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

static const StudioPrefabRef *find_prefab_ref(const Studio *s, uint64_t id) {
  for (int i = 0; i < s->prefab_ref_count; ++i) {
    if (s->prefab_refs[i].node_id == id)
      return &s->prefab_refs[i];
  }
  return NULL;
}

static bool check_clipped_zero(const Studio *s) {
  return s && s->ui_clipped_count == 0;
}

/**
 * @brief #159 2D dönüşüm gizmosu ve Camera Bounds kabul testini yürütür.
 */
bool studio_check_gizmo(Studio *s, int step, bool compact, char **args,
                        bool reload) {
  static MtTransform2 saved_parent = {0};
  static MtTransform2 saved_child = {0};
  static MtTransform2 before_move_x = {0};
  static MtTransform2 after_move_x = {0};
  static MtTransform2 before_move_y = {0};
  static MtTransform2 after_move_y = {0};
  static MtTransform2 before_free = {0};
  static MtTransform2 after_free = {0};
  static MtTransform2 before_snap_x = {0};
  static MtTransform2 after_snap_x = {0};
  static MtTransform2 before_rot = {0};
  static MtTransform2 after_rot = {0};
  static MtTransform2 before_rot_snap = {0};
  static MtTransform2 before_sc_x = {0};
  static MtTransform2 after_sc_x = {0};
  static MtTransform2 before_sc_y = {0};
  static MtTransform2 after_sc_y = {0};
  static MtTransform2 before_sc_c = {0};
  static MtTransform2 after_sc_c = {0};
  static MtRect bounds_base = {0};
  static MtRect bounds_zoomed = {0};
  static MtVec2 drag_start = {0};
  static MtVec2 drag_end = {0};

  if (reload) {
    if (step != 0)
      return false;
    const MtEditorNode *p = find_node(s, 1);
    const MtEditorNode *c = find_node(s, 2);
    const MtEditorNode *o = find_node(s, 3);
    if (s->layer_count != 1 || s->layers[0].name[0] || !s->layers[0].visible ||
        s->app.scene.count != 3 || !p || !c || !o)
      return false;
    char exp_path[512];
    SDL_strlcpy(exp_path, args[0], sizeof(exp_path));
    char *slash = SDL_strrchr(exp_path, '/');
    if (!slash)
      slash = SDL_strrchr(exp_path, '\\');
    if (slash)
      SDL_strlcpy(slash + 1, "gizmo_expect.txt",
                  sizeof(exp_path) - (size_t)(slash + 1 - exp_path));
    else
      SDL_strlcpy(exp_path, "gizmo_expect.txt", sizeof(exp_path));
    FILE *f = fopen(exp_path, "r");
    if (!f)
      return false;
    double px = 0, py = 0, prad = 0, psx = 1, psy = 1;
    double cx = 0, cy = 0, crad = 0;
    const int got = fscanf(f, "%lf %lf %lf %lf %lf %lf %lf %lf", &px, &py,
                           &prad, &psx, &psy, &cx, &cy, &crad);
    fclose(f);
    if (got != 8)
      return false;
    if (!near2(p->transform.translation, (MtVec2){(float)px, (float)py}) ||
        !near(p->transform.radians, (float)prad) ||
        !near2(p->transform.scale, (MtVec2){(float)psx, (float)psy}))
      return false;
    if (!near2(c->transform.translation, (MtVec2){(float)cx, (float)cy}) ||
        !near(c->transform.radians, (float)crad) || c->parent_id != p->id)
      return false;
    printf("gizmo_reopen_ok count=3 parent_ok=1 child_ok=1\n");
    fflush(stdout);
    return true;
  }

  StudioGizmoGeom g = {0};
  MtEditorNode *p = NULL;
  MtEditorNode *c = NULL;
  MtEditorNode *o = NULL;

  switch (step) {
  case 0:
    /* Kurulum: off-grid Parent (0.37, 0.63), Child (1.37, 0.63), Other. */
    if (!studio_new_project(s, args[0], "GizmoTest"))
      return false;
    s->app.grid_snap = false;
    s->app.grid_size = 0.5f;
    s->app.camera.position = (MtVec2){0.0f, 0.0f};
    s->app.camera.zoom = 48.0f;
    s->show_camera_bounds = true;
    {
      MtEditorNode n1 = {.id = 1,
                         .visible = true,
                         .parent_id = 0,
                         .transform = {.translation = {0.37f, 0.63f},
                                       .scale = {1.0f, 1.0f},
                                       .radians = 0.0f}};
      SDL_strlcpy(n1.name, "Parent", sizeof(n1.name));
      SDL_strlcpy(n1.asset, "sprites/box.png", sizeof(n1.asset));
      MtEditorNode n2 = {.id = 2,
                         .visible = true,
                         .parent_id = 1,
                         .transform = {.translation = {1.37f, 0.63f},
                                       .scale = {0.8f, 0.8f},
                                       .radians = 0.0f}};
      SDL_strlcpy(n2.name, "Child", sizeof(n2.name));
      SDL_strlcpy(n2.asset, "sprites/box.png", sizeof(n2.asset));
      MtEditorNode n3 = {.id = 3,
                         .visible = true,
                         .parent_id = 0,
                         .transform = {.translation = {0.37f, 0.63f},
                                       .scale = {1.0f, 1.0f},
                                       .radians = 0.0f}};
      SDL_strlcpy(n3.name, "Overlap", sizeof(n3.name));
      SDL_strlcpy(n3.asset, "sprites/box.png", sizeof(n3.asset));
      if (mt_editor_scene_add(&s->app.scene, n1) != MT_SUCCESS ||
          mt_editor_scene_add(&s->app.scene, n2) != MT_SUCCESS ||
          mt_editor_scene_add(&s->app.scene, n3) != MT_SUCCESS)
        return false;
    }
    /* Prefab override doğrulaması için Parent düğümüne prefab referansı ekle.
     */
    s->prefab_ref_count = 1;
    s->prefab_refs[0].node_id = 1;
    SDL_strlcpy(s->prefab_refs[0].prefab_path, "prefabs/parent.mtprefab",
                sizeof(s->prefab_refs[0].prefab_path));
    s->prefab_refs[0].override_mask = 0;
    /* Katman 0 tanımla (kilit testi için sonradan kilitlenecek). */
    if (s->layer_count < 1)
      s->layer_count = 1;
    s->layers[0].order = 0;
    s->layers[0].visible = true;
    s->layers[0].locked = false;
    s->node_meta_count = 1;
    s->node_meta[0].node_id = 1;
    s->node_meta[0].layer_index = 0;
    s->app.selected = 0;
    s->app.tool = MT_ETOOL_SELECT;
    (void)mt_editor_history_push(s->app.history, &s->app.scene, 0U);
    return send_key(SDLK_W, SDL_KMOD_NONE);

  case 1:
    /* W Move X ekseni sürüklemesi (Y sabit kalmalı, child birlikte taşınır). */
    if (!check_clipped_zero(s) || s->gizmo_mode != STUDIO_GIZMO_MOVE)
      return false;
    if (!studio_gizmo_compute(s, &g))
      return false;
    p = find_node(s, 1);
    c = find_node(s, 2);
    if (!p || !c)
      return false;
    before_move_x = p->transform;
    saved_child = c->transform;
    drag_start = (MtVec2){g.origin_screen.x +
                              (g.move_x_end.x - g.origin_screen.x) * 0.55f,
                          g.move_x_end.y};
    if (studio_gizmo_hit(s, drag_start) != STUDIO_GIZMO_HANDLE_MOVE_X)
      return false;
    drag_end = (MtVec2){drag_start.x + 60.0f * g.density,
                        drag_start.y - 35.0f * g.density};
    return send_drag(s, drag_start, drag_end);

  case 2:
    p = find_node(s, 1);
    c = find_node(s, 2);
    after_move_x = p->transform;
    if (fabsf(after_move_x.translation.x - before_move_x.translation.x) < 0.3f)
      return false;
    if (!near(after_move_x.translation.y, before_move_x.translation.y))
      return false;
    if (!near(c->transform.translation.x - saved_child.translation.x,
              after_move_x.translation.x - before_move_x.translation.x))
      return false;
    if (!find_prefab_ref(s, 1) ||
        !(find_prefab_ref(s, 1)->override_mask & PREFAB_OVR_POS))
      return false;
    /* Tam tek undo kontrolü: 1x Undo başa döner, 2x Undo aynı kalır. */
    return send_key(SDLK_Z, SDL_KMOD_NONE);

  case 3:
    /* 1x Undo tam başlangıca döner (sürükleme birden çok kayıt açmadı). */
    p = find_node(s, 1);
    if (!p || !near2(p->transform.translation, before_move_x.translation))
      return false;
    return send_key(SDLK_Y, SDL_KMOD_NONE);

  case 4:
    /* 1x Redo tam son konuma döner (tam tek atomik undo/redo). */
    p = find_node(s, 1);
    if (!p || !near2(p->transform.translation, after_move_x.translation))
      return false;
    return send_key(SDLK_Z, SDL_KMOD_NONE) && send_key(SDLK_Y, SDL_KMOD_NONE);

  case 5:
    /* Redo geri yükler; şimdi Move Y (X sabit). */
    p = find_node(s, 1);
    if (!near2(p->transform.translation, after_move_x.translation))
      return false;
    if (!studio_gizmo_compute(s, &g))
      return false;
    before_move_y = p->transform;
    drag_start = (MtVec2){g.move_y_end.x,
                          g.origin_screen.y +
                              (g.move_y_end.y - g.origin_screen.y) * 0.55f};
    if (studio_gizmo_hit(s, drag_start) != STUDIO_GIZMO_HANDLE_MOVE_Y)
      return false;
    drag_end = (MtVec2){drag_start.x + 30.0f * g.density,
                        drag_start.y - 50.0f * g.density};
    return send_drag(s, drag_start, drag_end);

  case 6:
    p = find_node(s, 1);
    after_move_y = p->transform;
    if (fabsf(after_move_y.translation.y - before_move_y.translation.y) < 0.3f)
      return false;
    if (!near(after_move_y.translation.x, before_move_y.translation.x))
      return false;
    return send_key(SDLK_Z, SDL_KMOD_NONE);

  case 7:
    p = find_node(s, 1);
    if (!near2(p->transform.translation, before_move_y.translation))
      return false;
    return send_key(SDLK_Y, SDL_KMOD_NONE);

  case 8:
    /* Merkez serbest taşıma (X ve Y değişir) + undo/redo. */
    p = find_node(s, 1);
    if (!near2(p->transform.translation, after_move_y.translation))
      return false;
    if (!studio_gizmo_compute(s, &g))
      return false;
    before_free = p->transform;
    if (studio_gizmo_hit(s, g.origin_screen) != STUDIO_GIZMO_HANDLE_MOVE_FREE)
      return false;
    drag_end = (MtVec2){g.origin_screen.x - 40.0f * g.density,
                        g.origin_screen.y + 30.0f * g.density};
    return send_drag(s, g.origin_screen, drag_end);

  case 9:
    p = find_node(s, 1);
    after_free = p->transform;
    if (fabsf(after_free.translation.x - before_free.translation.x) < 0.2f ||
        fabsf(after_free.translation.y - before_free.translation.y) < 0.2f)
      return false;
    return send_key(SDLK_Z, SDL_KMOD_NONE);

  case 10:
    /* Snap açıkken off-grid Y korunmalı, yalnız hareket eden X snaplenmeli. */
    p = find_node(s, 1);
    if (!near2(p->transform.translation, before_free.translation))
      return false;
    p->transform.translation = (MtVec2){0.37f, 0.63f};
    s->app.grid_snap = true;
    s->app.grid_size = 0.5f;
    before_snap_x = p->transform;
    if (!studio_gizmo_compute(s, &g))
      return false;
    drag_start = (MtVec2){g.origin_screen.x +
                              (g.move_x_end.x - g.origin_screen.x) * 0.55f,
                          g.move_x_end.y};
    drag_end = (MtVec2){drag_start.x + 42.0f * g.density,
                        drag_start.y - 25.0f * g.density};
    return send_drag(s, drag_start, drag_end);

  case 11:
    p = find_node(s, 1);
    after_snap_x = p->transform;
    {
      const float sx = roundf(after_snap_x.translation.x / 0.5f) * 0.5f;
      if (!near(after_snap_x.translation.x, sx))
        return false;
      /* Off-grid sabit Y ekseni tam 0.63 olarak korunmalı! */
      if (!near(after_snap_x.translation.y, before_snap_x.translation.y))
        return false;
    }
    s->app.grid_snap = false;
    /* Normal boyutta Move + Camera Bounds ekran görüntüsü al (PNG #1). */
    if (!compact && args[1] && args[1][0]) {
      if (!capture_gizmo_png(s, args[1]))
        return false;
    }
    /* E tuşu ile Rotate moduna geç. */
    return send_key(SDLK_E, SDL_KMOD_NONE);

  case 12:
    /* E halka döndürme (serbest + canlı açı + child dönüşü). */
    if (s->gizmo_mode != STUDIO_GIZMO_ROTATE)
      return false;
    if (!studio_gizmo_compute(s, &g))
      return false;
    p = find_node(s, 1);
    before_rot = p->transform;
    drag_start = (MtVec2){g.origin_screen.x + g.ring_radius, g.origin_screen.y};
    if (studio_gizmo_hit(s, drag_start) != STUDIO_GIZMO_HANDLE_ROTATE_RING)
      return false;
    drag_end = (MtVec2){g.origin_screen.x, g.origin_screen.y - g.ring_radius};
    return send_drag(s, drag_start, drag_end);

  case 13:
    p = find_node(s, 1);
    after_rot = p->transform;
    if (fabsf(after_rot.radians - before_rot.radians) < 0.4f)
      return false;
    return send_key(SDLK_Z, SDL_KMOD_NONE);

  case 14:
    p = find_node(s, 1);
    if (!near(p->transform.radians, before_rot.radians))
      return false;
    return send_key(SDLK_Y, SDL_KMOD_NONE);

  case 15:
    /* E halka döndürme Snap 15°. */
    p = find_node(s, 1);
    if (!near(p->transform.radians, after_rot.radians))
      return false;
    p->transform.radians = 0.0f;
    s->app.grid_snap = true;
    before_rot_snap = p->transform;
    if (!studio_gizmo_compute(s, &g))
      return false;
    drag_start = (MtVec2){g.origin_screen.x + g.ring_radius, g.origin_screen.y};
    drag_end =
        (MtVec2){g.origin_screen.x + cosf(22.0f * kDegToRad) * g.ring_radius,
                 g.origin_screen.y - sinf(22.0f * kDegToRad) * g.ring_radius};
    return send_drag(s, drag_start, drag_end);

  case 16:
    p = find_node(s, 1);
    {
      const float deg =
          (p->transform.radians - before_rot_snap.radians) * kRadToDeg;
      const float snapped = roundf(deg / 15.0f) * 15.0f;
      if (fabsf(deg - snapped) > 0.5f || fabsf(deg) < 10.0f)
        return false;
    }
    s->app.grid_snap = false;
    /* R tuşu ile Scale moduna geç. */
    return send_key(SDLK_R, SDL_KMOD_NONE);

  case 17:
    /* R Scale X ekseni. */
    if (s->gizmo_mode != STUDIO_GIZMO_SCALE)
      return false;
    p = find_node(s, 1);
    p->transform.radians = 0.0f;
    p->transform.scale = (MtVec2){1.0f, 1.0f};
    if (!studio_gizmo_compute(s, &g))
      return false;
    before_sc_x = p->transform;
    drag_start = g.scale_x_end;
    if (studio_gizmo_hit(s, drag_start) != STUDIO_GIZMO_HANDLE_SCALE_X)
      return false;
    drag_end = (MtVec2){drag_start.x + 40.0f * g.density, drag_start.y};
    return send_drag(s, drag_start, drag_end);

  case 18:
    p = find_node(s, 1);
    after_sc_x = p->transform;
    if (after_sc_x.scale.x <= before_sc_x.scale.x + 0.1f)
      return false;
    if (!near(after_sc_x.scale.y, before_sc_x.scale.y))
      return false;
    if (!find_prefab_ref(s, 1) ||
        !(find_prefab_ref(s, 1)->override_mask & PREFAB_OVR_SCALE))
      return false;
    return send_key(SDLK_Z, SDL_KMOD_NONE);

  case 19:
    p = find_node(s, 1);
    if (!near2(p->transform.scale, before_sc_x.scale))
      return false;
    return send_key(SDLK_Y, SDL_KMOD_NONE);

  case 20:
    /* R Scale Y ekseni. */
    p = find_node(s, 1);
    if (!near2(p->transform.scale, after_sc_x.scale))
      return false;
    if (!studio_gizmo_compute(s, &g))
      return false;
    before_sc_y = p->transform;
    drag_start = g.scale_y_end;
    if (studio_gizmo_hit(s, drag_start) != STUDIO_GIZMO_HANDLE_SCALE_Y)
      return false;
    drag_end = (MtVec2){drag_start.x, drag_start.y - 40.0f * g.density};
    return send_drag(s, drag_start, drag_end);

  case 21:
    p = find_node(s, 1);
    after_sc_y = p->transform;
    if (after_sc_y.scale.y <= before_sc_y.scale.y + 0.1f)
      return false;
    if (!near(after_sc_y.scale.x, before_sc_y.scale.x))
      return false;
    return send_key(SDLK_Z, SDL_KMOD_NONE);

  case 22:
    /* R Scale köşe orantılı ölçek (en-boy oranı korunmalı). */
    p = find_node(s, 1);
    if (!near2(p->transform.scale, before_sc_y.scale))
      return false;
    if (!studio_gizmo_compute(s, &g))
      return false;
    before_sc_c = p->transform;
    drag_start = g.corners_screen[1];
    if (studio_gizmo_hit(s, drag_start) != STUDIO_GIZMO_HANDLE_SCALE_CORNER_1)
      return false;
    drag_end = (MtVec2){drag_start.x + 30.0f * g.density,
                        drag_start.y - 30.0f * g.density};
    return send_drag(s, drag_start, drag_end);

  case 23:
    p = find_node(s, 1);
    after_sc_c = p->transform;
    {
      const float r_before = before_sc_c.scale.x / before_sc_c.scale.y;
      const float r_after = after_sc_c.scale.x / after_sc_c.scale.y;
      if (after_sc_c.scale.x <= before_sc_c.scale.x + 0.05f ||
          fabsf(r_after - r_before) > 0.02f || after_sc_c.scale.x < 0.1f ||
          after_sc_c.scale.y < 0.1f)
        return false;
    }
    /* Kompakt boyutta Scale + Camera Bounds ekran görüntüsü al (PNG #2). */
    if (compact && args[1] && args[1][0]) {
      if (!capture_gizmo_png(s, args[1]))
        return false;
    }
    /* No-op: tıkla ve hareket ettirmeden bırak. */
    return send_key(SDLK_W, SDL_KMOD_NONE);

  case 24:
    if (!studio_gizmo_compute(s, &g))
      return false;
    p = find_node(s, 1);
    before_move_x = p->transform;
    return send_button(s, g.origin_screen, SDL_BUTTON_LEFT, true) &&
           send_button(s, g.origin_screen, SDL_BUTTON_LEFT, false);

  case 25:
    /* Esc iptal testi. */
    p = find_node(s, 1);
    if (!near2(p->transform.translation, before_move_x.translation))
      return false;
    if (!studio_gizmo_compute(s, &g))
      return false;
    drag_start = (MtVec2){g.origin_screen.x +
                              (g.move_x_end.x - g.origin_screen.x) * 0.55f,
                          g.move_x_end.y};
    drag_end = (MtVec2){drag_start.x + 70.0f * g.density, drag_start.y};
    return send_drag_cancel_esc(s, drag_start, drag_end);

  case 26:
    /* Sağ tık iptal testi. */
    p = find_node(s, 1);
    if (!near2(p->transform.translation, before_move_x.translation))
      return false;
    if (!studio_gizmo_compute(s, &g))
      return false;
    drag_start = (MtVec2){g.origin_screen.x +
                              (g.move_x_end.x - g.origin_screen.x) * 0.55f,
                          g.move_x_end.y};
    drag_end = (MtVec2){drag_start.x + 70.0f * g.density, drag_start.y};
    return send_drag_cancel_rclick(s, drag_start, drag_end);

  case 27:
    /* Kilitli düğüm + kilitli katman + oynatma + hide_gizmo + Tile öncelikleri.
     */
    p = find_node(s, 1);
    if (!near2(p->transform.translation, before_move_x.translation))
      return false;
    /* Düğüm kilidi */
    studio_set_locked(s, 1, true);
    if (!studio_gizmo_compute(s, &g) || !g.locked)
      return false;
    drag_start = (MtVec2){g.origin_screen.x +
                              (g.move_x_end.x - g.origin_screen.x) * 0.55f,
                          g.move_x_end.y};
    drag_end = (MtVec2){drag_start.x + 50.0f * g.density, drag_start.y};
    if (!send_drag(s, drag_start, drag_end))
      return false;
    return true;

  case 28:
    p = find_node(s, 1);
    if (!near2(p->transform.translation, before_move_x.translation))
      return false;
    s->locked_count = 0;
    /* Katman kilidi */
    s->layers[0].locked = true;
    if (!studio_gizmo_compute(s, &g) || !g.locked)
      return false;
    drag_start = (MtVec2){g.origin_screen.x +
                              (g.move_x_end.x - g.origin_screen.x) * 0.55f,
                          g.move_x_end.y};
    drag_end = (MtVec2){drag_start.x + 50.0f * g.density, drag_start.y};
    return send_drag(s, drag_start, drag_end);

  case 29:
    p = find_node(s, 1);
    if (!near2(p->transform.translation, before_move_x.translation))
      return false;
    s->layers[0].locked = false;
    /* hide_gizmo */
    s->hide_gizmo = true;
    if (studio_gizmo_compute(s, &g))
      return false;
    s->hide_gizmo = false;
    /* Tile ve Collision araçları */
    s->app.tool = MT_ETOOL_TILE_PAINT;
    if (studio_gizmo_compute(s, &g))
      return false;
    s->app.tool = MT_ETOOL_COLLIDER_PAINT;
    if (studio_gizmo_compute(s, &g))
      return false;
    s->app.tool = MT_ETOOL_SELECT;
    /* Play sırasında gizmo gizli */
    return send_key(SDLK_SPACE, SDL_KMOD_NONE);

  case 30:
    if (!s->app.playing || studio_gizmo_compute(s, &g))
      return false;
    return send_key(SDLK_SPACE, SDL_KMOD_NONE);

  case 31:
    /* Shift (çoklu seçim) ve Alt (overlap pick) önceliği. */
    if (s->app.playing || !studio_gizmo_compute(s, &g))
      return false;
    o = find_node(s, 3);
    o->transform.translation = find_node(s, 1)->transform.translation;
    return send_click_with_mod(s, g.origin_screen, SDL_KMOD_SHIFT);

  case 32:
    SDL_SetModState(SDL_KMOD_NONE);
    if (!studio_gizmo_compute(s, &g))
      return false;
    return send_click_with_mod(s, g.origin_screen, SDL_KMOD_ALT);

  case 33:
    /* Camera Bounds View menüsü toggle + 960x600 zoom=60 (16:10 = 1.6) +
     * pan/zoom. */
    SDL_SetModState(SDL_KMOD_NONE);
    if (!s->show_camera_bounds)
      return false;
    if (!studio_camera_bounds_compute(s, NULL, &bounds_base))
      return false;
    if (fabsf((bounds_base.width / bounds_base.height) - (960.0f / 600.0f)) >
        0.02f)
      return false;
    /* Pan + Zoom testi */
    s->app.camera.zoom = 96.0f;
    s->app.camera.position = (MtVec2){1.5f, -1.0f};
    if (!studio_camera_bounds_compute(s, NULL, &bounds_zoomed))
      return false;
    if (fabsf((bounds_zoomed.width / bounds_zoomed.height) -
              (960.0f / 600.0f)) > 0.02f)
      return false;
    if (bounds_zoomed.width <= bounds_base.width * 1.5f ||
        fabsf(bounds_zoomed.x - bounds_base.x) < 10.0f)
      return false;
    s->app.camera.zoom = 48.0f;
    s->app.camera.position = (MtVec2){0.0f, 0.0f};
    /* View menüsünü aç (SHELL_MENU index=3). */
    return studio_test_click(s, SHELL_MENU, 3);

  case 34:
    /* View -> Camera Bounds kapat. */
    if (!studio_test_click(s, CAMERA_BOUNDS, 0))
      return false;
    return true;

  case 35:
    if (s->show_camera_bounds)
      return false;
    /* Yeniden aç. */
    return studio_test_click(s, SHELL_MENU, 3);

  case 36:
    return studio_test_click(s, CAMERA_BOUNDS, 0);

  case 37:
    /* Kaydet ve yeni süreçte açma için son durumları sakla. */
    if (!s->show_camera_bounds || !check_clipped_zero(s))
      return false;
    p = find_node(s, 1);
    c = find_node(s, 2);
    saved_parent = p->transform;
    saved_child = c->transform;
    {
      char exp_path[512];
      SDL_snprintf(exp_path, sizeof(exp_path), "%s/gizmo_expect.txt", args[0]);
      FILE *f = fopen(exp_path, "w");
      if (!f)
        return false;
      fprintf(f, "%.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f\n",
              (double)saved_parent.translation.x,
              (double)saved_parent.translation.y, (double)saved_parent.radians,
              (double)saved_parent.scale.x, (double)saved_parent.scale.y,
              (double)saved_child.translation.x,
              (double)saved_child.translation.y, (double)saved_child.radians);
      fclose(f);
    }
    return send_key(SDLK_S, SDL_KMOD_NONE);

  case 38:
    if (studio_dirty(s))
      return false;
    printf("GIZMO_TEST_OK compact=%d width=%u height=%u clipped=%d "
           "bounds_ratio=%.3f\n",
           compact ? 1 : 0, s->app.width, s->app.height, s->ui_clipped_count,
           (double)(bounds_base.width / bounds_base.height));
    fflush(stdout);
    return true;

  default:
    return false;
  }
}
