#include "studio.h"
#include "widgets.h"
#include <math.h>
#include <stdio.h>

static const float kPi = 3.14159265358979323846f;
static const float kRadToDeg = 57.2957795130823208768f;
static const float kDegToRad = 0.01745329251994329577f;
static const float kScaleMin = 0.1f;
static const float kScaleMax = 1000.0f;
static const float kRotateSnapDeg = 15.0f;
static const float kEps = 1e-5f;

static float clampf(float v, float lo, float hi) {
  return v < lo ? lo : (v > hi ? hi : v);
}

static float clean_zero(float v) { return fabsf(v) < 1e-7f ? 0.0f : v; }

static float window_density(const Studio *s) {
  if (!s || !s->window)
    return 1.0f;
  const float d = SDL_GetWindowPixelDensity(s->window);
  return isfinite(d) && d > 0.5f ? d : 1.0f;
}

static MtEditorNode *find_node_mut(MtEditorScene *scene, uint64_t id) {
  if (!scene || id == 0U)
    return NULL;
  for (size_t i = 0; i < scene->count; ++i) {
    if (scene->nodes[i].id == id)
      return &scene->nodes[i];
  }
  return NULL;
}

static const MtEditorNode *primary_node_const(const Studio *s) {
  if (!s)
    return NULL;
  const MtEditorScene *sc = &s->app.scene;
  if (s->app.selected < sc->count)
    return &sc->nodes[s->app.selected];
  return NULL;
}

static const MtEditorNode *gizmo_primary_for_drag(const Studio *s) {
  if (!s)
    return NULL;
  const MtEditorScene *sc = &s->app.scene;
  const MtEditorNode *p = primary_node_const(s);
  if (s->multi_sel_count > 1) {
    if (p && p->visible && !studio_gizmo_node_locked(s, p->id) &&
        studio_is_selected(s, p->id))
      return p;
    for (size_t i = 0; i < sc->count; ++i) {
      const MtEditorNode *n = &sc->nodes[i];
      if (n->visible && !studio_gizmo_node_locked(s, n->id) &&
          studio_is_selected(s, n->id))
        return n;
    }
  }
  return p;
}

static int collect_group_bounds(const Studio *s, MtVec2 *out_center_world,
                                MtVec2 *out_min_screen,
                                MtVec2 *out_max_screen) {
  if (!s || s->multi_sel_count < 2)
    return 0;
  const MtEditorScene *sc = &s->app.scene;
  int count = 0;
  float wmin_x = 0.0f, wmax_x = 0.0f, wmin_y = 0.0f, wmax_y = 0.0f;
  float smin_x = 0.0f, smax_x = 0.0f, smin_y = 0.0f, smax_y = 0.0f;
  bool has_pt = false;
  for (size_t i = 0; i < sc->count; ++i) {
    const MtEditorNode *n = &sc->nodes[i];
    if (!n->visible || studio_gizmo_node_locked(s, n->id) ||
        !studio_is_selected(s, n->id))
      continue;
    ++count;
    for (int c = 0; c < 4; ++c) {
      const MtVec2 lc = {(c == 0 || c == 3) ? -0.5f : 0.5f,
                         c < 2 ? 0.5f : -0.5f};
      const MtVec2 wp = mt_transform2_point(n->transform, lc);
      MtVec2 sp = {0};
      if (!studio_gizmo_world_to_screen(s, wp, &sp))
        return 0;
      if (!has_pt) {
        wmin_x = wmax_x = wp.x;
        wmin_y = wmax_y = wp.y;
        smin_x = smax_x = sp.x;
        smin_y = smax_y = sp.y;
        has_pt = true;
      } else {
        if (wp.x < wmin_x)
          wmin_x = wp.x;
        if (wp.x > wmax_x)
          wmax_x = wp.x;
        if (wp.y < wmin_y)
          wmin_y = wp.y;
        if (wp.y > wmax_y)
          wmax_y = wp.y;
        if (sp.x < smin_x)
          smin_x = sp.x;
        if (sp.x > smax_x)
          smax_x = sp.x;
        if (sp.y < smin_y)
          smin_y = sp.y;
        if (sp.y > smax_y)
          smax_y = sp.y;
      }
    }
  }
  if (count < 2 || !has_pt)
    return 0;
  if (out_center_world)
    *out_center_world =
        (MtVec2){(wmin_x + wmax_x) * 0.5f, (wmin_y + wmax_y) * 0.5f};
  if (out_min_screen)
    *out_min_screen = (MtVec2){smin_x, smin_y};
  if (out_max_screen)
    *out_max_screen = (MtVec2){smax_x, smax_y};
  return count;
}

bool studio_gizmo_node_locked(const Studio *s, uint64_t node_id) {
  if (!s || node_id == 0U)
    return false;
  return studio_is_locked(s, node_id) || studio_node_layer_locked(s, node_id);
}

bool studio_gizmo_world_to_screen(const Studio *s, MtVec2 world, MtVec2 *out) {
  if (!s || !out)
    return false;
  const MtRect v = s->layout.viewport;
  if (v.width <= 0.0f || v.height <= 0.0f)
    return false;
  MtVec2 local = {0};
  if (mt_camera2_world_to_screen(s->app.camera, (uint32_t)v.width,
                                 (uint32_t)v.height, world,
                                 &local) != MT_SUCCESS)
    return false;
  *out = (MtVec2){v.x + local.x, v.y + local.y};
  return true;
}

bool studio_gizmo_screen_to_world(const Studio *s, MtVec2 screen, MtVec2 *out) {
  if (!s || !out)
    return false;
  const MtRect v = s->layout.viewport;
  if (v.width <= 0.0f || v.height <= 0.0f)
    return false;
  return mt_camera2_screen_to_world(
             s->app.camera, (uint32_t)v.width, (uint32_t)v.height,
             (MtVec2){screen.x - v.x, screen.y - v.y}, out) == MT_SUCCESS;
}

static MtVec2 normalize_or(MtVec2 v, MtVec2 fallback) {
  const float len = hypotf(v.x, v.y);
  if (!isfinite(len) || len < 1e-5f)
    return fallback;
  return (MtVec2){v.x / len, v.y / len};
}

static bool world_axis_screen_dir(const Studio *s, MtVec2 origin_world,
                                  MtVec2 origin_screen, MtVec2 dir_world,
                                  MtVec2 fallback_screen, MtVec2 *out) {
  MtVec2 tip = {0};
  if (!studio_gizmo_world_to_screen(s, mt_vec2_add(origin_world, dir_world),
                                    &tip)) {
    *out = fallback_screen;
    return false;
  }
  *out = normalize_or(mt_vec2_sub(tip, origin_screen), fallback_screen);
  return true;
}

bool studio_gizmo_compute(const Studio *s, StudioGizmoGeom *out) {
  if (!out)
    return false;
  *out = (StudioGizmoGeom){0};
  if (!s || s->app.playing || s->hide_gizmo || s->app.tool != MT_ETOOL_SELECT)
    return false;
  const MtRect v = s->layout.viewport;
  if (v.width < 16.0f || v.height < 16.0f)
    return false;

  MtVec2 group_center = {0};
  MtVec2 group_min_s = {0};
  MtVec2 group_max_s = {0};
  const int group_count =
      collect_group_bounds(s, &group_center, &group_min_s, &group_max_s);
  const bool group_move =
      (s->gizmo_mode == STUDIO_GIZMO_MOVE) && (group_count >= 2);

  const MtEditorNode *n =
      group_move ? gizmo_primary_for_drag(s) : primary_node_const(s);
  if (!n || !n->visible)
    return false;

  const float d = window_density(s);
  const MtVec2 origin_world =
      group_move ? group_center : n->transform.translation;
  MtVec2 origin_screen = {0};
  if (!studio_gizmo_world_to_screen(s, origin_world, &origin_screen))
    return false;

  out->valid = true;
  out->locked = group_move ? false : studio_gizmo_node_locked(s, n->id);
  out->is_group = group_move;
  out->mode = s->gizmo_mode;
  out->density = d;
  out->viewport = v;
  out->origin_world = origin_world;
  out->origin_screen = origin_screen;
  out->group_min_screen = group_min_s;
  out->group_max_screen = group_max_s;

  float max_corner_dist = 0.0f;
  for (int i = 0; i < 4; ++i) {
    const MtVec2 local_c = {(i == 0 || i == 3) ? -0.5f : 0.5f,
                            i < 2 ? 0.5f : -0.5f};
    out->corners_world[i] = mt_transform2_point(n->transform, local_c);
    if (!studio_gizmo_world_to_screen(s, out->corners_world[i],
                                      &out->corners_screen[i]))
      return false;
    const float dist = hypotf(out->corners_screen[i].x - origin_screen.x,
                              out->corners_screen[i].y - origin_screen.y);
    if (dist > max_corner_dist)
      max_corner_dist = dist;
  }

  /* Move (W): dünya +X ve +Y eksenleri */
  (void)world_axis_screen_dir(s, out->origin_world, origin_screen,
                              (MtVec2){1.0f, 0.0f}, (MtVec2){1.0f, 0.0f},
                              &out->move_x_dir_screen);
  (void)world_axis_screen_dir(s, out->origin_world, origin_screen,
                              (MtVec2){0.0f, 1.0f}, (MtVec2){0.0f, -1.0f},
                              &out->move_y_dir_screen);
  const float max_arm = fmaxf(32.0f * d, fminf(v.width, v.height) * 0.36f);
  const float move_arm = clampf(58.0f * d, 36.0f * d, max_arm);
  out->move_x_end =
      (MtVec2){origin_screen.x + out->move_x_dir_screen.x * move_arm,
               origin_screen.y + out->move_x_dir_screen.y * move_arm};
  out->move_y_end =
      (MtVec2){origin_screen.x + out->move_y_dir_screen.x * move_arm,
               origin_screen.y + out->move_y_dir_screen.y * move_arm};
  out->center_half = 8.0f * d;

  /* Rotate (E): mavi halka ve güncel açı tutamacı */
  out->ring_radius =
      clampf(max_corner_dist + 16.0f * d, 46.0f * d, fminf(96.0f * d, max_arm));
  out->ring_hit_band = 10.0f * d;
  const float c = cosf(n->transform.radians);
  const float sn = sinf(n->transform.radians);
  MtVec2 rot_dir_screen = {1.0f, 0.0f};
  (void)world_axis_screen_dir(s, out->origin_world, origin_screen,
                              (MtVec2){c, sn}, (MtVec2){c, -sn},
                              &rot_dir_screen);
  out->rotate_knob =
      (MtVec2){origin_screen.x + rot_dir_screen.x * out->ring_radius,
               origin_screen.y + rot_dir_screen.y * out->ring_radius};

  /* Scale (R): döndürülmüş yerel +X ve +Y eksenleri + 4 köşe */
  out->scale_x_dir_world = (MtVec2){c, sn};
  out->scale_y_dir_world = (MtVec2){-sn, c};
  (void)world_axis_screen_dir(s, out->origin_world, origin_screen,
                              out->scale_x_dir_world, (MtVec2){c, -sn},
                              &out->scale_x_dir_screen);
  (void)world_axis_screen_dir(s, out->origin_world, origin_screen,
                              out->scale_y_dir_world, (MtVec2){-sn, -c},
                              &out->scale_y_dir_screen);
  const float z = fmaxf(s->app.camera.zoom, 1.0f);
  const float sx_arm =
      clampf(fabsf(n->transform.scale.x) * 0.5f * z + 18.0f * d, 46.0f * d,
             fminf(110.0f * d, max_arm));
  const float sy_arm =
      clampf(fabsf(n->transform.scale.y) * 0.5f * z + 18.0f * d, 46.0f * d,
             fminf(110.0f * d, max_arm));
  out->scale_x_end =
      (MtVec2){origin_screen.x + out->scale_x_dir_screen.x * sx_arm,
               origin_screen.y + out->scale_x_dir_screen.y * sx_arm};
  out->scale_y_end =
      (MtVec2){origin_screen.x + out->scale_y_dir_screen.x * sy_arm,
               origin_screen.y + out->scale_y_dir_screen.y * sy_arm};
  out->handle_half = 5.0f * d;
  return true;
}

static float point_segment_dist(MtVec2 p, MtVec2 a, MtVec2 b) {
  const float vx = b.x - a.x;
  const float vy = b.y - a.y;
  const float len2 = vx * vx + vy * vy;
  if (len2 < 1e-6f)
    return hypotf(p.x - a.x, p.y - a.y);
  const float t =
      clampf(((p.x - a.x) * vx + (p.y - a.y) * vy) / len2, 0.0f, 1.0f);
  const float px = a.x + vx * t;
  const float py = a.y + vy * t;
  return hypotf(p.x - px, p.y - py);
}

StudioGizmoHandle studio_gizmo_hit(const Studio *s, MtVec2 pointer) {
  StudioGizmoGeom g = {0};
  if (!studio_gizmo_compute(s, &g) || !studio_inside(g.viewport, pointer))
    return STUDIO_GIZMO_HANDLE_NONE;

  const float d = g.density;
  if (g.mode == STUDIO_GIZMO_MOVE) {
    /* 1. Merkez serbest taşıma tutamacı (mevcut merkez sürükleme önceliği). */
    const float ch = g.center_half + 3.0f * d;
    if (fabsf(pointer.x - g.origin_screen.x) <= ch &&
        fabsf(pointer.y - g.origin_screen.y) <= ch)
      return STUDIO_GIZMO_HANDLE_MOVE_FREE;

    /* 2. Kırmızı X ve Yeşil Y eksen okları (kırpılmış tuval içinde). */
    const float start_off = ch;
    const float tip_pad = 8.0f * d;
    const MtVec2 x0 = {g.origin_screen.x + g.move_x_dir_screen.x * start_off,
                       g.origin_screen.y + g.move_x_dir_screen.y * start_off};
    const MtVec2 x1 = {g.move_x_end.x + g.move_x_dir_screen.x * tip_pad,
                       g.move_x_end.y + g.move_x_dir_screen.y * tip_pad};
    const MtVec2 y0 = {g.origin_screen.x + g.move_y_dir_screen.x * start_off,
                       g.origin_screen.y + g.move_y_dir_screen.y * start_off};
    const MtVec2 y1 = {g.move_y_end.x + g.move_y_dir_screen.x * tip_pad,
                       g.move_y_end.y + g.move_y_dir_screen.y * tip_pad};
    const float dx = point_segment_dist(pointer, x0, x1);
    const float dy = point_segment_dist(pointer, y0, y1);
    const float hit_r = 10.0f * d;
    if (dx <= hit_r && dy <= hit_r)
      return dx <= dy ? STUDIO_GIZMO_HANDLE_MOVE_X : STUDIO_GIZMO_HANDLE_MOVE_Y;
    if (dx <= hit_r)
      return STUDIO_GIZMO_HANDLE_MOVE_X;
    if (dy <= hit_r)
      return STUDIO_GIZMO_HANDLE_MOVE_Y;
    return STUDIO_GIZMO_HANDLE_NONE;
  }

  if (g.mode == STUDIO_GIZMO_ROTATE) {
    const float dist_knob =
        hypotf(pointer.x - g.rotate_knob.x, pointer.y - g.rotate_knob.y);
    if (dist_knob <= 12.0f * d)
      return STUDIO_GIZMO_HANDLE_ROTATE_RING;
    const float dist =
        hypotf(pointer.x - g.origin_screen.x, pointer.y - g.origin_screen.y);
    if (fabsf(dist - g.ring_radius) <= g.ring_hit_band)
      return STUDIO_GIZMO_HANDLE_ROTATE_RING;
    return STUDIO_GIZMO_HANDLE_NONE;
  }

  /* STUDIO_GIZMO_SCALE */
  const float tip_r = 11.0f * d;
  const float dx_tip =
      hypotf(pointer.x - g.scale_x_end.x, pointer.y - g.scale_x_end.y);
  const float dy_tip =
      hypotf(pointer.x - g.scale_y_end.x, pointer.y - g.scale_y_end.y);
  if (dx_tip <= tip_r && dy_tip <= tip_r)
    return dx_tip <= dy_tip ? STUDIO_GIZMO_HANDLE_SCALE_X
                            : STUDIO_GIZMO_HANDLE_SCALE_Y;
  if (dx_tip <= tip_r)
    return STUDIO_GIZMO_HANDLE_SCALE_X;
  if (dy_tip <= tip_r)
    return STUDIO_GIZMO_HANDLE_SCALE_Y;

  int best_corner = -1;
  float best_cdist = 10.0f * d;
  for (int i = 0; i < 4; ++i) {
    if (!studio_inside(g.viewport, g.corners_screen[i]))
      continue;
    const float cd = hypotf(pointer.x - g.corners_screen[i].x,
                            pointer.y - g.corners_screen[i].y);
    if (cd <= best_cdist) {
      best_cdist = cd;
      best_corner = i;
    }
  }
  if (best_corner >= 0)
    return (StudioGizmoHandle)(STUDIO_GIZMO_HANDLE_SCALE_CORNER_0 +
                               best_corner);

  const float shaft_off = 12.0f * d;
  const MtVec2 sx0 = {g.origin_screen.x + g.scale_x_dir_screen.x * shaft_off,
                      g.origin_screen.y + g.scale_x_dir_screen.y * shaft_off};
  const MtVec2 sy0 = {g.origin_screen.x + g.scale_y_dir_screen.x * shaft_off,
                      g.origin_screen.y + g.scale_y_dir_screen.y * shaft_off};
  const float dx_shaft = point_segment_dist(pointer, sx0, g.scale_x_end);
  const float dy_shaft = point_segment_dist(pointer, sy0, g.scale_y_end);
  const float shaft_r = 8.0f * d;
  if (dx_shaft <= shaft_r && dy_shaft <= shaft_r)
    return dx_shaft <= dy_shaft ? STUDIO_GIZMO_HANDLE_SCALE_X
                                : STUDIO_GIZMO_HANDLE_SCALE_Y;
  if (dx_shaft <= shaft_r)
    return STUDIO_GIZMO_HANDLE_SCALE_X;
  if (dy_shaft <= shaft_r)
    return STUDIO_GIZMO_HANDLE_SCALE_Y;
  return STUDIO_GIZMO_HANDLE_NONE;
}

void studio_gizmo_update_hover(Studio *s) {
  if (!s)
    return;
  if (s->gizmo.active) {
    s->gizmo.hover = s->gizmo.handle;
    return;
  }
  if (s->shell_menu != 0 || s->edit->pending != PENDING_NONE ||
      s->drag_split != 0 || s->pan || s->drag_asset >= 0 || s->field >= 0 ||
      s->app.playing || s->hide_gizmo || s->app.tool != MT_ETOOL_SELECT) {
    s->gizmo.hover = STUDIO_GIZMO_HANDLE_NONE;
    return;
  }
  for (int i = s->hit_count - 1; i >= 0; --i) {
    if (studio_inside(s->edit->hits[i].area, s->mouse)) {
      s->gizmo.hover = STUDIO_GIZMO_HANDLE_NONE;
      return;
    }
  }
  s->gizmo.hover = studio_gizmo_hit(s, s->mouse);
}

static bool has_target_id(const StudioGizmoTarget *list, int count,
                          uint64_t id) {
  for (int i = 0; i < count; ++i)
    if (list[i].node_id == id)
      return true;
  return false;
}

static bool is_descendant_of_any(const MtEditorScene *sc, uint64_t node_id,
                                 const StudioGizmoTarget *roots,
                                 int root_count) {
  const MtEditorNode *cur = NULL;
  for (size_t i = 0; i < sc->count; ++i) {
    if (sc->nodes[i].id == node_id) {
      cur = &sc->nodes[i];
      break;
    }
  }
  if (!cur)
    return false;
  uint64_t pid = cur->parent_id;
  size_t hops = 0;
  while (pid != 0U && hops < sc->count) {
    if (has_target_id(roots, root_count, pid))
      return true;
    const MtEditorNode *p = NULL;
    for (size_t i = 0; i < sc->count; ++i) {
      if (sc->nodes[i].id == pid) {
        p = &sc->nodes[i];
        break;
      }
    }
    if (!p)
      break;
    pid = p->parent_id;
    ++hops;
  }
  return false;
}

bool studio_gizmo_begin(Studio *s, StudioGizmoHandle handle, MtVec2 pointer) {
  if (!s || handle == STUDIO_GIZMO_HANDLE_NONE)
    return false;
  studio_gizmo_cancel(s, false);

  StudioGizmoGeom g = {0};
  if (!studio_gizmo_compute(s, &g))
    return false;
  if (g.locked) {
    studio_status(s, "Cannot transform locked object.");
    return false;
  }
  MtVec2 world_pt = {0};
  if (!studio_gizmo_screen_to_world(s, pointer, &world_pt))
    return false;

  const MtEditorScene *sc = &s->app.scene;
  const MtEditorNode *primary = gizmo_primary_for_drag(s);
  if (!primary)
    return false;

  const size_t cap = sc->count > 0 ? sc->count : 1U;
  StudioGizmoTarget *targets =
      (StudioGizmoTarget *)SDL_calloc(cap, sizeof(StudioGizmoTarget));
  if (!targets)
    return false;

  int count = 0;
  targets[count++] = (StudioGizmoTarget){.node_id = primary->id,
                                         .start_transform = primary->transform,
                                         .is_primary = true};

  /* Çoklu seçimdeki diğer görünür ve kilitsiz düğümler. */
  if (s->multi_sel_count > 1 && studio_is_selected(s, primary->id)) {
    for (size_t i = 0; i < sc->count; ++i) {
      const MtEditorNode *n = &sc->nodes[i];
      if (!n->visible || studio_gizmo_node_locked(s, n->id) ||
          !studio_is_selected(s, n->id) || has_target_id(targets, count, n->id))
        continue;
      targets[count++] = (StudioGizmoTarget){.node_id = n->id,
                                             .start_transform = n->transform,
                                             .is_primary = false};
    }
  }

  /* Parent dönüşümü: seçili köklerin kilitsiz ve görünür alt düğümlerini ekle.
   * Çift dönüşümü önlemek için zaten listede olanlar tekrar eklenmez. */
  const int root_count = count;
  for (size_t i = 0; i < sc->count; ++i) {
    const MtEditorNode *n = &sc->nodes[i];
    if (!n->visible || studio_gizmo_node_locked(s, n->id) ||
        has_target_id(targets, count, n->id))
      continue;
    if (is_descendant_of_any(sc, n->id, targets, root_count)) {
      targets[count++] = (StudioGizmoTarget){.node_id = n->id,
                                             .start_transform = n->transform,
                                             .is_primary = false};
    }
  }

  s->gizmo.active = true;
  s->gizmo.mode = g.mode;
  s->gizmo.handle = handle;
  s->gizmo.hover = handle;
  s->gizmo.primary_id = primary->id;
  s->gizmo.start_mouse_screen = pointer;
  s->gizmo.start_world_mouse = world_pt;
  s->gizmo.start_primary = primary->transform;
  s->gizmo.changed = false;
  s->gizmo.targets = targets;
  s->gizmo.target_count = count;

  const MtVec2 rel = mt_vec2_sub(world_pt, primary->transform.translation);
  const float ang = atan2f(rel.y, rel.x);
  s->gizmo.start_pointer_angle = ang;
  s->gizmo.last_pointer_angle = ang;
  s->gizmo.raw_delta_rad = 0.0f;
  s->gizmo.current_delta_rad = 0.0f;

  const float c = cosf(primary->transform.radians);
  const float sn = sinf(primary->transform.radians);
  if (handle == STUDIO_GIZMO_HANDLE_SCALE_X) {
    float proj = rel.x * c + rel.y * sn;
    if (fabsf(proj) < 0.05f)
      proj = proj < 0.0f ? -0.5f : 0.5f;
    s->gizmo.start_axis_proj = proj;
  } else if (handle == STUDIO_GIZMO_HANDLE_SCALE_Y) {
    float proj = -rel.x * sn + rel.y * c;
    if (fabsf(proj) < 0.05f)
      proj = proj < 0.0f ? -0.5f : 0.5f;
    s->gizmo.start_axis_proj = proj;
  } else if (handle >= STUDIO_GIZMO_HANDLE_SCALE_CORNER_0 &&
             handle <= STUDIO_GIZMO_HANDLE_SCALE_CORNER_3) {
    const float dist = hypotf(rel.x, rel.y);
    if (dist >= 0.05f) {
      s->gizmo.start_corner_dist = dist;
      s->gizmo.start_corner_dir = (MtVec2){rel.x / dist, rel.y / dist};
    } else {
      s->gizmo.start_corner_dist = 0.5f;
      s->gizmo.start_corner_dir = (MtVec2){0.70710678f, 0.70710678f};
    }
  }
  return true;
}

static bool transform_changed(MtTransform2 a, MtTransform2 b) {
  return fabsf(a.translation.x - b.translation.x) > kEps ||
         fabsf(a.translation.y - b.translation.y) > kEps ||
         fabsf(a.scale.x - b.scale.x) > kEps ||
         fabsf(a.scale.y - b.scale.y) > kEps ||
         fabsf(a.radians - b.radians) > kEps;
}

void studio_gizmo_update(Studio *s, MtVec2 pointer) {
  if (!s || !s->gizmo.active || s->app.playing)
    return;
  MtVec2 cur_world = {0};
  if (!studio_gizmo_screen_to_world(s, pointer, &cur_world))
    return;

  StudioGizmoDrag *gz = &s->gizmo;
  const MtTransform2 sp = gz->start_primary;
  const bool snap = s->app.grid_snap && s->app.grid_size > 0.0f;
  const float gstep = s->app.grid_size > 0.0f ? s->app.grid_size : 0.5f;
  bool any_changed = false;

  if (gz->handle == STUDIO_GIZMO_HANDLE_MOVE_X ||
      gz->handle == STUDIO_GIZMO_HANDLE_MOVE_Y ||
      gz->handle == STUDIO_GIZMO_HANDLE_MOVE_FREE) {
    const MtVec2 raw = mt_vec2_sub(cur_world, gz->start_world_mouse);
    MtVec2 target = sp.translation;
    bool moved = false;
    if (gz->handle == STUDIO_GIZMO_HANDLE_MOVE_X) {
      /* W eksen kilidi: yalnız gerçek X hareketi varsa X snaplenir, Y sabit. */
      if (fabsf(raw.x) > kEps) {
        moved = true;
        target.x = sp.translation.x + raw.x;
        if (snap)
          target.x = clean_zero(roundf(target.x / gstep) * gstep);
      }
      target.y = sp.translation.y;
    } else if (gz->handle == STUDIO_GIZMO_HANDLE_MOVE_Y) {
      /* W eksen kilidi: yalnız gerçek Y hareketi varsa Y snaplenir, X sabit. */
      target.x = sp.translation.x;
      if (fabsf(raw.y) > kEps) {
        moved = true;
        target.y = sp.translation.y + raw.y;
        if (snap)
          target.y = clean_zero(roundf(target.y / gstep) * gstep);
      }
    } else {
      /* Serbest taşıma: gerçek hareket olmadan off-grid konum snaplenmez. */
      if (hypotf(raw.x, raw.y) > kEps) {
        moved = true;
        target = mt_vec2_add(sp.translation, raw);
        if (snap)
          (void)mt_editor_snap_grid(target, gstep, &target);
        target.x = clean_zero(target.x);
        target.y = clean_zero(target.y);
      }
    }
    const MtVec2 delta =
        moved ? mt_vec2_sub(target, sp.translation) : (MtVec2){0.0f, 0.0f};
    for (int i = 0; i < gz->target_count; ++i) {
      MtEditorNode *n = find_node_mut(&s->app.scene, gz->targets[i].node_id);
      if (!n)
        continue;
      MtTransform2 next = gz->targets[i].start_transform;
      if (moved) {
        next.translation.x = clean_zero(next.translation.x + delta.x);
        next.translation.y = clean_zero(next.translation.y + delta.y);
      }
      n->transform = next;
      if (transform_changed(next, gz->targets[i].start_transform))
        any_changed = true;
    }
  } else if (gz->handle == STUDIO_GIZMO_HANDLE_ROTATE_RING) {
    const MtVec2 rel = mt_vec2_sub(cur_world, sp.translation);
    if (hypotf(rel.x, rel.y) >= 1e-4f) {
      const float ang = atan2f(rel.y, rel.x);
      float step_rad = ang - gz->last_pointer_angle;
      while (step_rad > kPi)
        step_rad -= 2.0f * kPi;
      while (step_rad < -kPi)
        step_rad += 2.0f * kPi;
      gz->last_pointer_angle = ang;
      gz->raw_delta_rad += step_rad;
    }
    /* Gerçek açısal hareket olmadan off-grid açı snaplenmez. */
    const bool moved = fabsf(gz->raw_delta_rad) > kEps;
    float delta_rad = 0.0f;
    if (moved) {
      delta_rad = gz->raw_delta_rad;
      if (snap) {
        const float snap_rad = kRotateSnapDeg * kDegToRad;
        const float target_rad =
            roundf((sp.radians + delta_rad) / snap_rad) * snap_rad;
        delta_rad = target_rad - sp.radians;
      }
    }
    gz->current_delta_rad = delta_rad;
    const float c = cosf(delta_rad);
    const float sn = sinf(delta_rad);
    for (int i = 0; i < gz->target_count; ++i) {
      MtEditorNode *n = find_node_mut(&s->app.scene, gz->targets[i].node_id);
      if (!n)
        continue;
      MtTransform2 next = gz->targets[i].start_transform;
      if (moved) {
        next.radians = clean_zero(next.radians + delta_rad);
        if (!gz->targets[i].is_primary) {
          const MtVec2 r = mt_vec2_sub(
              gz->targets[i].start_transform.translation, sp.translation);
          next.translation =
              (MtVec2){clean_zero(sp.translation.x + c * r.x - sn * r.y),
                       clean_zero(sp.translation.y + sn * r.x + c * r.y)};
        }
      }
      n->transform = next;
      if (transform_changed(next, gz->targets[i].start_transform))
        any_changed = true;
    }
  } else if (gz->handle == STUDIO_GIZMO_HANDLE_SCALE_X ||
             gz->handle == STUDIO_GIZMO_HANDLE_SCALE_Y ||
             (gz->handle >= STUDIO_GIZMO_HANDLE_SCALE_CORNER_0 &&
              gz->handle <= STUDIO_GIZMO_HANDLE_SCALE_CORNER_3)) {
    const float c = cosf(sp.radians);
    const float sn = sinf(sp.radians);
    const MtVec2 ux = {c, sn};
    const MtVec2 uy = {-sn, c};
    const MtVec2 raw = mt_vec2_sub(cur_world, gz->start_world_mouse);
    const MtVec2 rel = mt_vec2_sub(cur_world, sp.translation);
    const float base_sx = fmaxf(fabsf(sp.scale.x), kScaleMin);
    const float base_sy = fmaxf(fabsf(sp.scale.y), kScaleMin);
    float rx = 1.0f;
    float ry = 1.0f;
    bool moved = false;

    if (gz->handle == STUDIO_GIZMO_HANDLE_SCALE_X) {
      /* Gerçek yerel X ölçek hareketi olmadan off-grid ölçek snaplenmez. */
      const float delta_proj = raw.x * ux.x + raw.y * ux.y;
      if (fabsf(delta_proj) > kEps) {
        moved = true;
        const float proj = rel.x * ux.x + rel.y * ux.y;
        float target_sx = base_sx * (proj / gz->start_axis_proj);
        if (snap)
          target_sx = roundf(target_sx / gstep) * gstep;
        target_sx = clampf(target_sx, kScaleMin, kScaleMax);
        rx = target_sx / base_sx;
      }
    } else if (gz->handle == STUDIO_GIZMO_HANDLE_SCALE_Y) {
      /* Gerçek yerel Y ölçek hareketi olmadan off-grid ölçek snaplenmez. */
      const float delta_proj = raw.x * uy.x + raw.y * uy.y;
      if (fabsf(delta_proj) > kEps) {
        moved = true;
        const float proj = rel.x * uy.x + rel.y * uy.y;
        float target_sy = base_sy * (proj / gz->start_axis_proj);
        if (snap)
          target_sy = roundf(target_sy / gstep) * gstep;
        target_sy = clampf(target_sy, kScaleMin, kScaleMax);
        ry = target_sy / base_sy;
      }
    } else {
      /* Gerçek köşe ölçek hareketi olmadan off-grid ölçek snaplenmez. */
      const float delta_dist =
          raw.x * gz->start_corner_dir.x + raw.y * gz->start_corner_dir.y;
      if (fabsf(delta_dist) > kEps) {
        moved = true;
        const float cur_dist =
            rel.x * gz->start_corner_dir.x + rel.y * gz->start_corner_dir.y;
        float ratio = cur_dist / gz->start_corner_dist;
        const float min_r = fmaxf(kScaleMin / base_sx, kScaleMin / base_sy);
        const float max_r = fminf(kScaleMax / base_sx, kScaleMax / base_sy);
        if (snap) {
          const float major = fmaxf(base_sx, base_sy);
          const float snapped_major =
              fmaxf(kScaleMin, roundf((major * ratio) / gstep) * gstep);
          ratio = snapped_major / major;
        }
        ratio = clampf(ratio, min_r, max_r);
        rx = ratio;
        ry = ratio;
      }
    }

    for (int i = 0; i < gz->target_count; ++i) {
      MtEditorNode *n = find_node_mut(&s->app.scene, gz->targets[i].node_id);
      if (!n)
        continue;
      MtTransform2 next = gz->targets[i].start_transform;
      if (moved) {
        const float sgn_x = next.scale.x < 0.0f ? -1.0f : 1.0f;
        const float sgn_y = next.scale.y < 0.0f ? -1.0f : 1.0f;
        next.scale.x =
            sgn_x * clampf(fabsf(next.scale.x) * rx, kScaleMin, kScaleMax);
        next.scale.y =
            sgn_y * clampf(fabsf(next.scale.y) * ry, kScaleMin, kScaleMax);
        if (!gz->targets[i].is_primary) {
          const MtVec2 d = mt_vec2_sub(
              gz->targets[i].start_transform.translation, sp.translation);
          const float lx = (d.x * ux.x + d.y * ux.y) * rx;
          const float ly = (d.x * uy.x + d.y * uy.y) * ry;
          next.translation =
              (MtVec2){clean_zero(sp.translation.x + ux.x * lx + uy.x * ly),
                       clean_zero(sp.translation.y + ux.y * lx + uy.y * ly)};
        }
      }
      n->transform = next;
      if (transform_changed(next, gz->targets[i].start_transform))
        any_changed = true;
    }
  }
  gz->changed = any_changed;
}

static void mark_gizmo_prefab_override(Studio *s, uint64_t node_id,
                                       uint32_t mask) {
  for (int i = 0; i < s->prefab_ref_count; ++i) {
    if (s->prefab_refs[i].node_id == node_id)
      s->prefab_refs[i].override_mask |= mask;
  }
}

static void free_gizmo_targets(Studio *s) {
  if (!s)
    return;
  SDL_free(s->gizmo.targets);
  s->gizmo.targets = NULL;
  s->gizmo.target_count = 0;
  s->gizmo.active = false;
  s->gizmo.handle = STUDIO_GIZMO_HANDLE_NONE;
  s->gizmo.primary_id = 0U;
  s->gizmo.changed = false;
  s->gizmo.raw_delta_rad = 0.0f;
  s->gizmo.current_delta_rad = 0.0f;
}

bool studio_gizmo_end(Studio *s) {
  if (!s || !s->gizmo.active)
    return false;
  StudioGizmoDrag *gz = &s->gizmo;
  bool real_change = false;
  for (int i = 0; i < gz->target_count; ++i) {
    const MtEditorNode *n =
        find_node_mut(&s->app.scene, gz->targets[i].node_id);
    if (n && transform_changed(n->transform, gz->targets[i].start_transform)) {
      real_change = true;
      break;
    }
  }
  if (!real_change) {
    for (int i = 0; i < gz->target_count; ++i) {
      MtEditorNode *n = find_node_mut(&s->app.scene, gz->targets[i].node_id);
      if (n)
        n->transform = gz->targets[i].start_transform;
    }
    free_gizmo_targets(s);
    return false;
  }

  const StudioGizmoMode used_mode = gz->mode;
  const int affected = gz->target_count;
  const MtResult hres =
      mt_editor_history_push(s->app.history, &s->app.scene, 0U);
  if (hres != MT_SUCCESS) {
    for (int i = 0; i < gz->target_count; ++i) {
      MtEditorNode *n = find_node_mut(&s->app.scene, gz->targets[i].node_id);
      if (n)
        n->transform = gz->targets[i].start_transform;
    }
    free_gizmo_targets(s);
    studio_status(s, "Failed to record transform in history.");
    return false;
  }

  /* Prefab override maskeleri yalnız başarılı geçmiş kaydından sonra işlenir.
   */
  for (int i = 0; i < gz->target_count; ++i) {
    const MtEditorNode *n =
        find_node_mut(&s->app.scene, gz->targets[i].node_id);
    if (!n)
      continue;
    const MtTransform2 st = gz->targets[i].start_transform;
    if (fabsf(n->transform.translation.x - st.translation.x) > kEps ||
        fabsf(n->transform.translation.y - st.translation.y) > kEps)
      mark_gizmo_prefab_override(s, n->id, PREFAB_OVR_POS);
    if (fabsf(n->transform.scale.x - st.scale.x) > kEps ||
        fabsf(n->transform.scale.y - st.scale.y) > kEps)
      mark_gizmo_prefab_override(s, n->id, PREFAB_OVR_SCALE);
  }

  if (s->has_project)
    (void)studio_autosave_write(s);

  free_gizmo_targets(s);
  if (used_mode == STUDIO_GIZMO_MOVE)
    studio_status(s, affected > 1 ? "Moved objects." : "Moved object.");
  else if (used_mode == STUDIO_GIZMO_ROTATE)
    studio_status(s, affected > 1 ? "Rotated objects." : "Rotated object.");
  else
    studio_status(s, affected > 1 ? "Scaled objects." : "Scaled object.");
  return true;
}

void studio_gizmo_cancel(Studio *s, bool notify) {
  if (!s)
    return;
  if (s->gizmo.active) {
    for (int i = 0; i < s->gizmo.target_count; ++i) {
      MtEditorNode *n =
          find_node_mut(&s->app.scene, s->gizmo.targets[i].node_id);
      if (n)
        n->transform = s->gizmo.targets[i].start_transform;
    }
    free_gizmo_targets(s);
    if (notify)
      studio_status(s, "Transform cancelled.");
  } else if (s->gizmo.targets) {
    free_gizmo_targets(s);
  }
}

void studio_gizmo_reset(Studio *s) {
  if (!s)
    return;
  free_gizmo_targets(s);
  s->gizmo.hover = STUDIO_GIZMO_HANDLE_NONE;
}

/* ==================== Viewport kırpmalı çizim yardımcıları ==================
 */

static unsigned clip_outcode(MtRect r, MtVec2 p) {
  unsigned c = 0U;
  if (p.x < r.x)
    c |= 1U;
  else if (p.x > r.x + r.width)
    c |= 2U;
  if (p.y < r.y)
    c |= 4U;
  else if (p.y > r.y + r.height)
    c |= 8U;
  return c;
}

static bool clip_line_to_rect(MtRect r, MtVec2 *a, MtVec2 *b) {
  MtVec2 p0 = *a;
  MtVec2 p1 = *b;
  unsigned c0 = clip_outcode(r, p0);
  unsigned c1 = clip_outcode(r, p1);
  for (int iter = 0; iter < 16; ++iter) {
    if ((c0 | c1) == 0U) {
      *a = p0;
      *b = p1;
      return true;
    }
    if ((c0 & c1) != 0U)
      return false;
    const unsigned out = c0 ? c0 : c1;
    MtVec2 q = {0};
    const float dx = p1.x - p0.x;
    const float dy = p1.y - p0.y;
    if (out & 8U) {
      q.y = r.y + r.height;
      q.x = fabsf(dy) > 1e-6f ? p0.x + dx * (q.y - p0.y) / dy : p0.x;
    } else if (out & 4U) {
      q.y = r.y;
      q.x = fabsf(dy) > 1e-6f ? p0.x + dx * (q.y - p0.y) / dy : p0.x;
    } else if (out & 2U) {
      q.x = r.x + r.width;
      q.y = fabsf(dx) > 1e-6f ? p0.y + dy * (q.x - p0.x) / dx : p0.y;
    } else {
      q.x = r.x;
      q.y = fabsf(dx) > 1e-6f ? p0.y + dy * (q.x - p0.x) / dx : p0.y;
    }
    if (out == c0) {
      p0 = q;
      c0 = clip_outcode(r, p0);
    } else {
      p1 = q;
      c1 = clip_outcode(r, p1);
    }
  }
  return false;
}

static bool clip_rect_to_rect(MtRect clip, MtRect r, MtRect *out) {
  const float x0 = fmaxf(clip.x, r.x);
  const float y0 = fmaxf(clip.y, r.y);
  const float x1 = fminf(clip.x + clip.width, r.x + r.width);
  const float y1 = fminf(clip.y + clip.height, r.y + r.height);
  if (x1 <= x0 || y1 <= y0)
    return false;
  *out = (MtRect){x0, y0, x1 - x0, y1 - y0};
  return true;
}

typedef struct {
  MtLine2 items[256];
  size_t count;
} LineBatch;

static void batch_flush(Studio *s, LineBatch *b) {
  if (b->count == 0)
    return;
  if (mt_renderer_lines(s->renderer, (MtCamera2){.zoom = 1.0f}, b->items,
                        b->count) != MT_SUCCESS)
    s->ok = false;
  b->count = 0;
}

static void batch_line(Studio *s, LineBatch *b, MtRect clip, MtVec2 a, MtVec2 c,
                       float thickness, MtColor color) {
  if (!clip_line_to_rect(clip, &a, &c))
    return;
  if (b->count == 256)
    batch_flush(s, b);
  b->items[b->count++] = (MtLine2){.start = a,
                                   .end = c,
                                   .color = color,
                                   .thickness = thickness,
                                   .screen_space = true};
}

static void batch_rect_fill(Studio *s, LineBatch *b, MtRect clip, MtRect r,
                            MtColor color) {
  MtRect cr = {0};
  if (!clip_rect_to_rect(clip, r, &cr))
    return;
  if (b->count == 256)
    batch_flush(s, b);
  b->items[b->count++] =
      (MtLine2){.start = {cr.x, cr.y + cr.height * 0.5f},
                .end = {cr.x + cr.width, cr.y + cr.height * 0.5f},
                .color = color,
                .thickness = cr.height,
                .screen_space = true};
}

static void batch_rect_border(Studio *s, LineBatch *b, MtRect clip, MtRect r,
                              float bw, MtColor color) {
  batch_rect_fill(s, b, clip, (MtRect){r.x, r.y, r.width, bw}, color);
  batch_rect_fill(s, b, clip, (MtRect){r.x, r.y + r.height - bw, r.width, bw},
                  color);
  batch_rect_fill(s, b, clip, (MtRect){r.x, r.y, bw, r.height}, color);
  batch_rect_fill(s, b, clip, (MtRect){r.x + r.width - bw, r.y, bw, r.height},
                  color);
}

static float gizmo_text_width(const Studio *s, int font, const char *text) {
  float w = 0.0f;
  const char *p = text;
  while (*p) {
    const int g = studio_glyph(SDL_StepUTF8(&p, NULL));
    w += (float)s->advances[font][g];
  }
  return w;
}

static void draw_text_in_viewport(Studio *s, MtRect clip, float x, float y,
                                  int font, uint32_t rgb, const char *text) {
  if (!text || !text[0])
    return;
  const float tw = gizmo_text_width(s, font, text);
  if (x < clip.x + 2.0f || x + tw > clip.x + clip.width - 2.0f ||
      y - 8.0f < clip.y + 1.0f || y + 8.0f > clip.y + clip.height - 1.0f)
    return;
  const MtColor color = studio_theme_color(rgb, 1.0f);
  MtSprite batch[64];
  size_t count = 0;
  float cx = roundf(x);
  const float cy = roundf(y);
  const char *p = text;
  while (*p) {
    const int g = studio_glyph(SDL_StepUTF8(&p, NULL));
    const int adv = s->advances[font][g];
    if (s->glyph[font][g].id) {
      if (count == 64) {
        if (mt_renderer_sprites(s->renderer, (MtCamera2){.zoom = 1.0f}, batch,
                                count) != MT_SUCCESS)
          s->ok = false;
        count = 0;
      }
      batch[count++] = (MtSprite){.texture = s->glyph[font][g],
                                  .center = {cx - 1.0f + 12.0f, cy},
                                  .size = {24.0f, 26.0f},
                                  .tint = color,
                                  .screen_space = true};
    }
    cx += (float)adv;
  }
  if (count > 0 && mt_renderer_sprites(s->renderer, (MtCamera2){.zoom = 1.0f},
                                       batch, count) != MT_SUCCESS)
    s->ok = false;
}

static void draw_badge_in_viewport(Studio *s, MtRect clip, float x, float y,
                                   int font, uint32_t border_rgb,
                                   uint32_t text_rgb, const char *text) {
  if (!text || !text[0])
    return;
  const StudioTheme *th = studio_theme_current();
  const float tw = gizmo_text_width(s, font, text);
  const float bw = tw + 12.0f;
  const float bh = 20.0f;
  if (clip.width < bw + 8.0f || clip.height < bh + 8.0f)
    return;
  const float bx =
      roundf(clampf(x, clip.x + 4.0f, clip.x + clip.width - bw - 4.0f));
  const float by =
      roundf(clampf(y, clip.y + 4.0f, clip.y + clip.height - bh - 4.0f));
  const MtRect r = {bx, by, bw, bh};
  LineBatch b = {0};
  batch_rect_fill(s, &b, clip, r,
                  studio_theme_color(th->panel, th->overlay_alpha));
  batch_rect_border(s, &b, clip, r, th->border_width,
                    studio_theme_color(border_rgb, 1.0f));
  batch_flush(s, &b);
  draw_text_in_viewport(s, clip, bx + 6.0f, by + bh * 0.5f, font, text_rgb,
                        text);
}

static void draw_arrow_head(Studio *s, LineBatch *b, MtRect clip, MtVec2 tip,
                            MtVec2 dir, float len, float half_w,
                            MtColor color) {
  const MtVec2 perp = {-dir.y, dir.x};
  const MtVec2 base = {tip.x - dir.x * len, tip.y - dir.y * len};
  const MtVec2 left = {base.x + perp.x * half_w, base.y + perp.y * half_w};
  const MtVec2 right = {base.x - perp.x * half_w, base.y - perp.y * half_w};
  /* Ok ucunu doldurmak için merkezden yanlara sık çizgiler. */
  for (int k = 0; k <= 4; ++k) {
    const float t = (float)k / 4.0f;
    const MtVec2 m = {left.x + (right.x - left.x) * t,
                      left.y + (right.y - left.y) * t};
    batch_line(s, b, clip, tip, m, 2.2f, color);
  }
  batch_line(s, b, clip, left, right, 2.0f, color);
}

static void draw_handle_square(Studio *s, LineBatch *b, MtRect clip,
                               MtVec2 center, float half, MtColor fill,
                               MtColor border_c, float bw) {
  const MtRect r = {roundf(center.x - half), roundf(center.y - half),
                    roundf(half * 2.0f), roundf(half * 2.0f)};
  batch_rect_fill(s, b, clip, r, fill);
  batch_rect_border(s, b, clip, r, bw, border_c);
}

void studio_gizmo_draw(Studio *s, const MtEditorScene *scene) {
  if (!s || !scene || s->app.playing || s->hide_gizmo)
    return;
  const StudioTheme *th = studio_theme_current();
  const MtRect v = s->layout.viewport;
  if (v.width < 16.0f || v.height < 16.0f)
    return;

  LineBatch batch = {0};

  /* Çoklu seçim ikincil çerçeveleri (viewport'a kırpılı). */
  for (size_t k = 0; k < scene->count; ++k) {
    if (k == s->app.selected || !scene->nodes[k].visible ||
        !studio_is_selected(s, scene->nodes[k].id))
      continue;
    MtVec2 p[4];
    bool ok = true;
    for (int i = 0; i < 4; ++i) {
      const MtVec2 q = mt_transform2_point(
          scene->nodes[k].transform,
          (MtVec2){(i == 0 || i == 3) ? -0.5f : 0.5f, i < 2 ? 0.5f : -0.5f});
      if (!studio_gizmo_world_to_screen(s, q, &p[i])) {
        ok = false;
        break;
      }
    }
    if (!ok)
      continue;
    const MtColor mc = studio_theme_color(th->pause, 1.0f);
    for (int i = 0; i < 4; ++i)
      batch_line(s, &batch, v, p[i], p[(i + 1) % 4], 2.0f, mc);
  }

  /* Birincil seçim çerçevesi. */
  const MtEditorNode *sel =
      (s->app.selected < scene->count && scene->nodes[s->app.selected].visible)
          ? &scene->nodes[s->app.selected]
          : NULL;
  const float d = window_density(s);
  if (sel) {
    const bool sel_locked = studio_gizmo_node_locked(s, sel->id);
    MtVec2 p[4];
    bool box_ok = true;
    for (int i = 0; i < 4; ++i) {
      const MtVec2 q = mt_transform2_point(
          sel->transform,
          (MtVec2){(i == 0 || i == 3) ? -0.5f : 0.5f, i < 2 ? 0.5f : -0.5f});
      if (!studio_gizmo_world_to_screen(s, q, &p[i])) {
        box_ok = false;
        break;
      }
    }
    if (box_ok) {
      const uint32_t box_rgb = sel_locked ? th->text_muted : th->focus;
      const MtColor box_c = studio_theme_color(box_rgb, 1.0f);
      for (int i = 0; i < 4; ++i)
        batch_line(s, &batch, v, p[i], p[(i + 1) % 4], 2.0f, box_c);
    }
  }

  /* Tile/Collider fırçası etkinken yalnızca seçim çerçevesi gösterilir. */
  StudioGizmoGeom g = {0};
  if (!studio_gizmo_compute(s, &g)) {
    batch_flush(s, &batch);
    return;
  }
  const bool locked = g.locked;
  if (!sel)
    sel = gizmo_primary_for_drag(s);
  if (!sel) {
    batch_flush(s, &batch);
    return;
  }

  /* Çoklu seçim Move kipinde tüm seçili grubun dış zarfını ince göster. */
  if (g.is_group) {
    const float pad = 4.0f * d;
    const MtVec2 gc[4] = {
        {g.group_min_screen.x - pad, g.group_min_screen.y - pad},
        {g.group_max_screen.x + pad, g.group_min_screen.y - pad},
        {g.group_max_screen.x + pad, g.group_max_screen.y + pad},
        {g.group_min_screen.x - pad, g.group_max_screen.y + pad}};
    const MtColor env_c = studio_theme_color(th->focus, 0.55f);
    for (int i = 0; i < 4; ++i)
      batch_line(s, &batch, v, gc[i], gc[(i + 1) % 4], 1.5f * d, env_c);
  }

  const StudioGizmoHandle active_h =
      s->gizmo.active ? s->gizmo.handle : s->gizmo.hover;
  const MtColor bg_c = studio_theme_color(th->background, 1.0f);
  const MtColor hi_c = studio_theme_color(th->text_on_accent, 1.0f);

  if (g.mode == STUDIO_GIZMO_MOVE) {
    const bool hx = !locked && active_h == STUDIO_GIZMO_HANDLE_MOVE_X;
    const bool hy = !locked && active_h == STUDIO_GIZMO_HANDLE_MOVE_Y;
    const bool hf = !locked && active_h == STUDIO_GIZMO_HANDLE_MOVE_FREE;
    const uint32_t x_rgb = locked ? th->text_muted : th->axis_x;
    const uint32_t y_rgb = locked ? th->text_muted : th->axis_y;
    const MtColor xc = studio_theme_color(x_rgb, locked ? 0.65f : 1.0f);
    const MtColor yc = studio_theme_color(y_rgb, locked ? 0.65f : 1.0f);

    /* X ve Y ok gövdeleri (kontrast alt çizgi + ana renk). */
    const MtVec2 x_start = {
        g.origin_screen.x + g.move_x_dir_screen.x * (g.center_half + 1.0f),
        g.origin_screen.y + g.move_x_dir_screen.y * (g.center_half + 1.0f)};
    const MtVec2 y_start = {
        g.origin_screen.x + g.move_y_dir_screen.x * (g.center_half + 1.0f),
        g.origin_screen.y + g.move_y_dir_screen.y * (g.center_half + 1.0f)};
    batch_line(s, &batch, v, x_start, g.move_x_end, (hx ? 5.5f : 4.2f) * d,
               bg_c);
    batch_line(s, &batch, v, x_start, g.move_x_end, (hx ? 3.4f : 2.4f) * d,
               hx ? hi_c : xc);
    draw_arrow_head(s, &batch, v, g.move_x_end, g.move_x_dir_screen, 12.0f * d,
                    5.5f * d, hx ? hi_c : xc);

    batch_line(s, &batch, v, y_start, g.move_y_end, (hy ? 5.5f : 4.2f) * d,
               bg_c);
    batch_line(s, &batch, v, y_start, g.move_y_end, (hy ? 3.4f : 2.4f) * d,
               hy ? hi_c : yc);
    draw_arrow_head(s, &batch, v, g.move_y_end, g.move_y_dir_screen, 12.0f * d,
                    5.5f * d, hy ? hi_c : yc);

    /* Merkez free-drag karesi. */
    const MtColor cfill = locked ? studio_theme_color(th->disabled, 0.85f)
                          : hf   ? studio_theme_color(th->focus, 0.90f)
                                 : studio_theme_color(th->focus_tint, 0.88f);
    const MtColor cedge = locked ? studio_theme_color(th->text_muted, 1.0f)
                          : hf   ? hi_c
                                 : studio_theme_color(th->focus, 1.0f);
    draw_handle_square(s, &batch, v, g.origin_screen, g.center_half, cfill,
                       cedge, (hf ? 2.0f : 1.5f) * d);
    batch_flush(s, &batch);

    /* Okunabilir X ve Y etiketleri. */
    draw_text_in_viewport(s, v,
                          g.move_x_end.x + g.move_x_dir_screen.x * 7.0f * d,
                          g.move_x_end.y + g.move_x_dir_screen.y * 7.0f * d, 1,
                          hx ? th->text_on_accent : x_rgb, "X");
    draw_text_in_viewport(
        s, v, g.move_y_end.x + g.move_y_dir_screen.x * 10.0f * d - 4.0f,
        g.move_y_end.y + g.move_y_dir_screen.y * 10.0f * d, 1,
        hy ? th->text_on_accent : y_rgb, "Y");
  } else if (g.mode == STUDIO_GIZMO_ROTATE) {
    const bool hr = !locked && active_h == STUDIO_GIZMO_HANDLE_ROTATE_RING;
    const uint32_t r_rgb = locked ? th->text_muted : th->axis_rotation;
    const MtColor rc = studio_theme_color(r_rgb, locked ? 0.65f : 1.0f);
    const MtColor ring_c = hr ? hi_c : rc;
    enum { SEGMENTS = 48 };
    for (int i = 0; i < SEGMENTS; ++i) {
      const float a0 = (float)i * (2.0f * kPi / (float)SEGMENTS);
      const float a1 = (float)(i + 1) * (2.0f * kPi / (float)SEGMENTS);
      const MtVec2 s0 = {g.origin_screen.x + cosf(a0) * g.ring_radius,
                         g.origin_screen.y - sinf(a0) * g.ring_radius};
      const MtVec2 s1 = {g.origin_screen.x + cosf(a1) * g.ring_radius,
                         g.origin_screen.y - sinf(a1) * g.ring_radius};
      batch_line(s, &batch, v, s0, s1, (hr ? 5.0f : 3.8f) * d,
                 studio_theme_color(th->background, 0.75f));
      batch_line(s, &batch, v, s0, s1, (hr ? 3.0f : 2.2f) * d, ring_c);
    }

    /* Döndürme sırasında başlangıç açısı referansı ve yay. */
    if (s->gizmo.active && s->gizmo.handle == STUDIO_GIZMO_HANDLE_ROTATE_RING) {
      const float r0 = s->gizmo.start_primary.radians;
      const float dr = s->gizmo.current_delta_rad;
      MtVec2 dir0 = {cosf(r0), -sinf(r0)};
      (void)world_axis_screen_dir(s, g.origin_world, g.origin_screen,
                                  (MtVec2){cosf(r0), sinf(r0)}, dir0, &dir0);
      const MtVec2 p0 = {g.origin_screen.x + dir0.x * g.ring_radius,
                         g.origin_screen.y + dir0.y * g.ring_radius};
      batch_line(s, &batch, v, g.origin_screen, p0, 1.5f * d,
                 studio_theme_color(th->text_secondary, 0.75f));
      const int arc_steps = 24;
      const float arc_r = g.ring_radius * 0.65f;
      if (fabsf(dr) > 0.01f) {
        const MtColor arc_c = studio_theme_color(th->focus, 0.9f);
        for (int k = 0; k < arc_steps; ++k) {
          const float t0 = r0 + dr * ((float)k / (float)arc_steps);
          const float t1 = r0 + dr * ((float)(k + 1) / (float)arc_steps);
          MtVec2 u0 = {cosf(t0), -sinf(t0)};
          MtVec2 u1 = {cosf(t1), -sinf(t1)};
          (void)world_axis_screen_dir(s, g.origin_world, g.origin_screen,
                                      (MtVec2){cosf(t0), sinf(t0)}, u0, &u0);
          (void)world_axis_screen_dir(s, g.origin_world, g.origin_screen,
                                      (MtVec2){cosf(t1), sinf(t1)}, u1, &u1);
          batch_line(s, &batch, v,
                     (MtVec2){g.origin_screen.x + u0.x * arc_r,
                              g.origin_screen.y + u0.y * arc_r},
                     (MtVec2){g.origin_screen.x + u1.x * arc_r,
                              g.origin_screen.y + u1.y * arc_r},
                     2.0f * d, arc_c);
        }
      }
    }

    /* Güncel dönüş kolu ve halka tutamak noktası. */
    batch_line(s, &batch, v, g.origin_screen, g.rotate_knob, 2.0f * d, ring_c);
    draw_handle_square(s, &batch, v, g.rotate_knob, 5.0f * d, ring_c, bg_c,
                       1.5f * d);
    batch_flush(s, &batch);

    /* Canlı açı etiketi (sürükleme sırasında delta + toplam, aksi halde
     * toplam).
     */
    char ang_txt[48];
    const float cur_deg = sel->transform.radians * kRadToDeg;
    if (s->gizmo.active && s->gizmo.handle == STUDIO_GIZMO_HANDLE_ROTATE_RING) {
      const float ddeg = s->gizmo.current_delta_rad * kRadToDeg;
      SDL_snprintf(ang_txt, sizeof(ang_txt), "%+.1f° (%.1f°)", (double)ddeg,
                   (double)cur_deg);
      draw_badge_in_viewport(s, v, g.rotate_knob.x + 10.0f * d,
                             g.rotate_knob.y - 24.0f * d, 1, th->axis_rotation,
                             th->text_primary, ang_txt);
    } else {
      SDL_snprintf(ang_txt, sizeof(ang_txt), "%.1f°", (double)cur_deg);
      draw_badge_in_viewport(s, v, g.rotate_knob.x + 10.0f * d,
                             g.rotate_knob.y - 10.0f * d, 0, th->axis_rotation,
                             th->text_secondary, ang_txt);
    }
  } else {
    /* STUDIO_GIZMO_SCALE: yerel X/Y eksen + 4 orantılı köşe tutamacı. */
    const bool hx = !locked && active_h == STUDIO_GIZMO_HANDLE_SCALE_X;
    const bool hy = !locked && active_h == STUDIO_GIZMO_HANDLE_SCALE_Y;
    const uint32_t x_rgb = locked ? th->text_muted : th->axis_x;
    const uint32_t y_rgb = locked ? th->text_muted : th->axis_y;
    const MtColor xc = studio_theme_color(x_rgb, locked ? 0.65f : 1.0f);
    const MtColor yc = studio_theme_color(y_rgb, locked ? 0.65f : 1.0f);

    batch_line(s, &batch, v, g.origin_screen, g.scale_x_end,
               (hx ? 5.0f : 3.8f) * d, bg_c);
    batch_line(s, &batch, v, g.origin_screen, g.scale_x_end,
               (hx ? 3.2f : 2.2f) * d, hx ? hi_c : xc);
    draw_handle_square(s, &batch, v, g.scale_x_end,
                       g.handle_half + (hx ? 1.5f * d : 0.0f), hx ? hi_c : xc,
                       bg_c, 1.5f * d);

    batch_line(s, &batch, v, g.origin_screen, g.scale_y_end,
               (hy ? 5.0f : 3.8f) * d, bg_c);
    batch_line(s, &batch, v, g.origin_screen, g.scale_y_end,
               (hy ? 3.2f : 2.2f) * d, hy ? hi_c : yc);
    draw_handle_square(s, &batch, v, g.scale_y_end,
                       g.handle_half + (hy ? 1.5f * d : 0.0f), hy ? hi_c : yc,
                       bg_c, 1.5f * d);

    for (int i = 0; i < 4; ++i) {
      const StudioGizmoHandle ch =
          (StudioGizmoHandle)(STUDIO_GIZMO_HANDLE_SCALE_CORNER_0 + i);
      const bool hc = !locked && active_h == ch;
      const MtColor cfill = locked ? studio_theme_color(th->text_muted, 0.7f)
                            : hc   ? hi_c
                                   : studio_theme_color(th->focus, 1.0f);
      draw_handle_square(s, &batch, v, g.corners_screen[i],
                         (hc ? 5.5f : 4.2f) * d, cfill, bg_c, 1.5f * d);
    }
    batch_flush(s, &batch);

    draw_text_in_viewport(s, v,
                          g.scale_x_end.x + g.scale_x_dir_screen.x * 9.0f * d,
                          g.scale_x_end.y + g.scale_x_dir_screen.y * 9.0f * d,
                          1, hx ? th->text_on_accent : x_rgb, "X");
    draw_text_in_viewport(
        s, v, g.scale_y_end.x + g.scale_y_dir_screen.x * 10.0f * d - 4.0f,
        g.scale_y_end.y + g.scale_y_dir_screen.y * 10.0f * d, 1,
        hy ? th->text_on_accent : y_rgb, "Y");
    if (s->gizmo.active) {
      char sc_txt[48];
      SDL_snprintf(sc_txt, sizeof(sc_txt), "%.2f x %.2f",
                   (double)sel->transform.scale.x,
                   (double)sel->transform.scale.y);
      draw_badge_in_viewport(s, v, g.origin_screen.x + 12.0f * d,
                             g.origin_screen.y + 12.0f * d, 0, th->focus,
                             th->text_primary, sc_txt);
    }
  }
}

/* ==================== Camera Bounds (960x600 oyuncu kamerası) ===============
 */

bool studio_camera_bounds_compute(const Studio *s, MtVec2 out_corners_screen[4],
                                  MtRect *out_bounds_screen) {
  if (!s)
    return false;
  const float half_w = (STUDIO_GAME_CAM_W / STUDIO_GAME_CAM_ZOOM) * 0.5f;
  const float half_h = (STUDIO_GAME_CAM_H / STUDIO_GAME_CAM_ZOOM) * 0.5f;
  const MtVec2 world_c[4] = {{-half_w, half_h},
                             {half_w, half_h},
                             {half_w, -half_h},
                             {-half_w, -half_h}};
  MtVec2 scr[4];
  float min_x = 0.0f, max_x = 0.0f, min_y = 0.0f, max_y = 0.0f;
  for (int i = 0; i < 4; ++i) {
    if (!studio_gizmo_world_to_screen(s, world_c[i], &scr[i]))
      return false;
    if (i == 0) {
      min_x = max_x = scr[i].x;
      min_y = max_y = scr[i].y;
    } else {
      if (scr[i].x < min_x)
        min_x = scr[i].x;
      if (scr[i].x > max_x)
        max_x = scr[i].x;
      if (scr[i].y < min_y)
        min_y = scr[i].y;
      if (scr[i].y > max_y)
        max_y = scr[i].y;
    }
  }
  if (out_corners_screen) {
    for (int i = 0; i < 4; ++i)
      out_corners_screen[i] = scr[i];
  }
  if (out_bounds_screen)
    *out_bounds_screen = (MtRect){min_x, min_y, max_x - min_x, max_y - min_y};
  return true;
}

static void draw_dashed_edge(Studio *s, LineBatch *b, MtRect clip, MtVec2 a,
                             MtVec2 c, float dash_len, float gap_len,
                             float thickness, MtColor color) {
  const float total = hypotf(c.x - a.x, c.y - a.y);
  if (total < 1.0f)
    return;
  const float step = fmaxf(4.0f, dash_len + gap_len);
  const float ux = (c.x - a.x) / total;
  const float uy = (c.y - a.y) / total;
  const int max_segs = 128;
  int drawn = 0;
  for (float t = 0.0f; t < total && drawn < max_segs; t += step, ++drawn) {
    const float t1 = fminf(t + dash_len, total);
    batch_line(s, b, clip, (MtVec2){a.x + ux * t, a.y + uy * t},
               (MtVec2){a.x + ux * t1, a.y + uy * t1}, thickness, color);
  }
}

void studio_camera_bounds_draw(Studio *s) {
  if (!s || s->app.playing || !s->show_camera_bounds)
    return;
  const MtRect v = s->layout.viewport;
  if (v.width < 32.0f || v.height < 32.0f)
    return;

  MtVec2 scr[4];
  MtRect bounds = {0};
  if (!studio_camera_bounds_compute(s, scr, &bounds))
    return;

  const StudioTheme *th = studio_theme_current();
  const float d = window_density(s);
  const MtColor dash_c = studio_theme_color(th->text_secondary, 0.70f);
  const MtColor corner_c = studio_theme_color(th->text_primary, 0.90f);
  const MtColor cross_c = studio_theme_color(th->text_secondary, 0.45f);
  LineBatch batch = {0};

  for (int i = 0; i < 4; ++i)
    draw_dashed_edge(s, &batch, v, scr[i], scr[(i + 1) % 4], 8.0f * d, 6.0f * d,
                     1.5f * d, dash_c);

  /* Dört köşede okunaklı L-kılavuzları. */
  const float tick =
      fminf(12.0f * d, fminf(bounds.width, bounds.height) * 0.25f);
  for (int i = 0; i < 4; ++i) {
    const MtVec2 prev = scr[(i + 3) % 4];
    const MtVec2 next = scr[(i + 1) % 4];
    const MtVec2 d1 = normalize_or(mt_vec2_sub(prev, scr[i]), (MtVec2){1, 0});
    const MtVec2 d2 = normalize_or(mt_vec2_sub(next, scr[i]), (MtVec2){0, 1});
    batch_line(s, &batch, v, scr[i],
               (MtVec2){scr[i].x + d1.x * tick, scr[i].y + d1.y * tick},
               2.0f * d, corner_c);
    batch_line(s, &batch, v, scr[i],
               (MtVec2){scr[i].x + d2.x * tick, scr[i].y + d2.y * tick},
               2.0f * d, corner_c);
  }

  /* Kamera merkezi (0, 0) ince artı işareti. */
  MtVec2 center = {0};
  if (studio_gizmo_world_to_screen(s, (MtVec2){0.0f, 0.0f}, &center)) {
    const float cr = 5.0f * d;
    batch_line(s, &batch, v, (MtVec2){center.x - cr, center.y},
               (MtVec2){center.x + cr, center.y}, 1.0f * d, cross_c);
    batch_line(s, &batch, v, (MtVec2){center.x, center.y - cr},
               (MtVec2){center.x, center.y + cr}, 1.0f * d, cross_c);
  }
  batch_flush(s, &batch);

  /* Çerçeve üst-sol veya kırpılmış üst kenarda okunabilir kamera etiketi. */
  MtRect vis = {0};
  if (clip_rect_to_rect(v, bounds, &vis) && vis.width >= 120.0f &&
      vis.height >= 40.0f) {
    const float safe_top = v.y + 46.0f;
    const float ly = vis.y >= safe_top ? (vis.y + 6.0f) : safe_top;
    if (ly + 24.0f <= v.y + v.height - 4.0f) {
      draw_badge_in_viewport(s, v, vis.x + 6.0f, ly, 0, th->border,
                             th->text_secondary, "Camera 960x600");
    }
  }
}

bool studio_gizmo_hint(const Studio *s, char *out, size_t cap) {
  if (!s || !out || cap < 16U || s->app.playing)
    return false;
  if (s->gizmo.active) {
    const MtEditorNode *n = primary_node_const(s);
    if (!n)
      return false;
    switch (s->gizmo.handle) {
    case STUDIO_GIZMO_HANDLE_MOVE_X:
      SDL_snprintf(out, cap, "Move X: %.2f  ·  Esc or Right-click to cancel",
                   (double)n->transform.translation.x);
      return true;
    case STUDIO_GIZMO_HANDLE_MOVE_Y:
      SDL_snprintf(out, cap, "Move Y: %.2f  ·  Esc or Right-click to cancel",
                   (double)n->transform.translation.y);
      return true;
    case STUDIO_GIZMO_HANDLE_MOVE_FREE:
      SDL_snprintf(out, cap,
                   "Move: %.2f, %.2f  ·  Esc or Right-click to cancel",
                   (double)n->transform.translation.x,
                   (double)n->transform.translation.y);
      return true;
    case STUDIO_GIZMO_HANDLE_ROTATE_RING:
      SDL_snprintf(out, cap,
                   "Rotate: %+.1f° (%.1f°)  ·  Esc or Right-click to cancel",
                   (double)(s->gizmo.current_delta_rad * kRadToDeg),
                   (double)(n->transform.radians * kRadToDeg));
      return true;
    case STUDIO_GIZMO_HANDLE_SCALE_X:
      SDL_snprintf(out, cap, "Scale X: %.2f  ·  Esc or Right-click to cancel",
                   (double)n->transform.scale.x);
      return true;
    case STUDIO_GIZMO_HANDLE_SCALE_Y:
      SDL_snprintf(out, cap, "Scale Y: %.2f  ·  Esc or Right-click to cancel",
                   (double)n->transform.scale.y);
      return true;
    case STUDIO_GIZMO_HANDLE_SCALE_CORNER_0:
    case STUDIO_GIZMO_HANDLE_SCALE_CORNER_1:
    case STUDIO_GIZMO_HANDLE_SCALE_CORNER_2:
    case STUDIO_GIZMO_HANDLE_SCALE_CORNER_3:
      SDL_snprintf(
          out, cap,
          "Scale Uniform: %.2f x %.2f  ·  Esc or Right-click to cancel",
          (double)n->transform.scale.x, (double)n->transform.scale.y);
      return true;
    default:
      return false;
    }
  }
  switch (s->gizmo.hover) {
  case STUDIO_GIZMO_HANDLE_MOVE_X:
    SDL_strlcpy(out, "Move X axis  ·  Drag to move along X", cap);
    return true;
  case STUDIO_GIZMO_HANDLE_MOVE_Y:
    SDL_strlcpy(out, "Move Y axis  ·  Drag to move along Y", cap);
    return true;
  case STUDIO_GIZMO_HANDLE_MOVE_FREE:
    SDL_strlcpy(out, "Free Move  ·  Drag to move in 2D", cap);
    return true;
  case STUDIO_GIZMO_HANDLE_ROTATE_RING:
    SDL_strlcpy(out, "Rotate ring  ·  Drag to rotate around center", cap);
    return true;
  case STUDIO_GIZMO_HANDLE_SCALE_X:
    SDL_strlcpy(out, "Scale X axis  ·  Drag to scale width", cap);
    return true;
  case STUDIO_GIZMO_HANDLE_SCALE_Y:
    SDL_strlcpy(out, "Scale Y axis  ·  Drag to scale height", cap);
    return true;
  case STUDIO_GIZMO_HANDLE_SCALE_CORNER_0:
  case STUDIO_GIZMO_HANDLE_SCALE_CORNER_1:
  case STUDIO_GIZMO_HANDLE_SCALE_CORNER_2:
  case STUDIO_GIZMO_HANDLE_SCALE_CORNER_3:
    SDL_strlcpy(out, "Scale corner  ·  Drag for proportional scale", cap);
    return true;
  default:
    return false;
  }
}

static void collider_cardinal_world(const MtEditorNode *n,
                                    const StudioCollider *c, MtVec2 out[4]) {
  const MtVec2 ctr = {n->transform.translation.x + c->offset.x,
                      n->transform.translation.y + c->offset.y};
  const float hx = c->shape == STUDIO_COLLIDER_CIRCLE
                       ? fmaxf(0.05f, c->radius)
                       : fmaxf(0.05f, c->size.x * 0.5f);
  const float hy = c->shape == STUDIO_COLLIDER_CIRCLE
                       ? fmaxf(0.05f, c->radius)
                       : fmaxf(0.05f, c->size.y * 0.5f);
  out[0] = (MtVec2){ctr.x + hx, ctr.y}; /* Right */
  out[1] = (MtVec2){ctr.x - hx, ctr.y}; /* Left */
  out[2] = (MtVec2){ctr.x, ctr.y + hy}; /* Top */
  out[3] = (MtVec2){ctr.x, ctr.y - hy}; /* Bottom */
}

void studio_colliders_draw(Studio *s, const MtEditorScene *scene) {
  if (!s || !scene || s->physics_bank.count <= 0 || s->app.playing)
    return;
  const StudioTheme *th = studio_theme_current();
  for (size_t i = 0; i < scene->count; ++i) {
    const MtEditorNode *n = &scene->nodes[i];
    if (!n->visible)
      continue;
    const StudioCollider *c =
        studio_physics_bank_find_const(&s->physics_bank, n->id);
    if (!c || c->shape == STUDIO_COLLIDER_NONE)
      continue;
    const bool selected = !s->app.playing && i == s->app.selected;
    const uint32_t col = c->is_trigger ? th->pause
                         : selected    ? th->focus
                                       : th->play;
    const float lw = selected ? 2.0f : 1.5f;
    const MtVec2 ctr = {n->transform.translation.x + c->offset.x,
                        n->transform.translation.y + c->offset.y};
    if (c->shape == STUDIO_COLLIDER_BOX) {
      const float hx = fmaxf(0.05f, c->size.x * 0.5f);
      const float hy = fmaxf(0.05f, c->size.y * 0.5f);
      const MtVec2 wc[4] = {{ctr.x - hx, ctr.y - hy},
                            {ctr.x + hx, ctr.y - hy},
                            {ctr.x + hx, ctr.y + hy},
                            {ctr.x - hx, ctr.y + hy}};
      MtVec2 sc[4];
      bool ok = true;
      for (int k = 0; k < 4; ++k) {
        if (!studio_gizmo_world_to_screen(s, wc[k], &sc[k])) {
          ok = false;
          break;
        }
      }
      if (!ok)
        continue;
      if (selected) {
        const float min_x = fminf(sc[0].x, sc[2].x);
        const float min_y = fminf(sc[0].y, sc[2].y);
        const float bw = fabsf(sc[2].x - sc[0].x);
        const float bh = fabsf(sc[2].y - sc[0].y);
        if (bw > 1.0f && bh > 1.0f)
          studio_ui_box_alpha(s, studio_ui_area(min_x, min_y, bw, bh), col,
                              0.08f);
      }
      for (int k = 0; k < 4; ++k)
        studio_ui_stroke(s, sc[k], sc[(k + 1) % 4], lw, col);
    } else if (c->shape == STUDIO_COLLIDER_CIRCLE) {
      const float r = fmaxf(0.05f, c->radius);
      const int segs = 24;
      MtVec2 prev = {0};
      bool has_prev = false;
      for (int k = 0; k <= segs; ++k) {
        const float ang = (float)k * (6.2831853f / (float)segs);
        const MtVec2 wp = {ctr.x + cosf(ang) * r, ctr.y + sinf(ang) * r};
        MtVec2 sp = {0};
        if (studio_gizmo_world_to_screen(s, wp, &sp)) {
          if (has_prev)
            studio_ui_stroke(s, prev, sp, lw, col);
          prev = sp;
          has_prev = true;
        } else {
          has_prev = false;
        }
      }
    } else if (c->shape == STUDIO_COLLIDER_POLYGON && c->poly_count >= 3) {
      MtVec2 sc[STUDIO_COLLIDER_MAX_VERTS];
      bool ok = true;
      for (int k = 0; k < c->poly_count && k < STUDIO_COLLIDER_MAX_VERTS; ++k) {
        const MtVec2 wp = {ctr.x + c->poly_verts[k].x,
                           ctr.y + c->poly_verts[k].y};
        if (!studio_gizmo_world_to_screen(s, wp, &sc[k])) {
          ok = false;
          break;
        }
      }
      if (!ok)
        continue;
      for (int k = 0; k < c->poly_count; ++k)
        studio_ui_stroke(s, sc[k], sc[(k + 1) % c->poly_count], lw, col);
    }

    if (selected) {
      if (c->shape == STUDIO_COLLIDER_POLYGON && c->poly_count >= 3) {
        for (int h = 0; h < c->poly_count && h < STUDIO_COLLIDER_MAX_VERTS;
             ++h) {
          const MtVec2 wp = {ctr.x + c->poly_verts[h].x,
                             ctr.y + c->poly_verts[h].y};
          MtVec2 hs = {0};
          if (!studio_gizmo_world_to_screen(s, wp, &hs))
            continue;
          const bool active_h = s->collider_drag_handle == h + 1;
          const MtRect hr =
              studio_ui_area(hs.x - 4.0f, hs.y - 4.0f, 8.0f, 8.0f);
          studio_ui_rounded_framed(s, hr, 2.0f, active_h ? col : th->panel,
                                   col);
        }
      } else {
        MtVec2 hw[4];
        collider_cardinal_world(n, c, hw);
        for (int h = 0; h < 4; ++h) {
          MtVec2 hs = {0};
          if (!studio_gizmo_world_to_screen(s, hw[h], &hs))
            continue;
          const bool active_h = s->collider_drag_handle == h + 1;
          const MtRect hr =
              studio_ui_area(hs.x - 4.0f, hs.y - 4.0f, 8.0f, 8.0f);
          studio_ui_rounded_framed(s, hr, 2.0f, active_h ? col : th->panel,
                                   col);
        }
      }
    }
  }
}

int studio_collider_hit_handle(const Studio *s, const MtEditorScene *scene,
                               MtVec2 mouse) {
  if (!s || !scene || s->app.playing || s->app.selected >= scene->count)
    return 0;
  const MtEditorNode *n = &scene->nodes[s->app.selected];
  if (!n->visible || !studio_node_layer_visible(s, n->id) ||
      studio_is_locked(s, n->id) || studio_node_layer_locked(s, n->id))
    return 0;
  const StudioCollider *c =
      studio_physics_bank_find_const(&s->physics_bank, n->id);
  if (!c || c->shape == STUDIO_COLLIDER_NONE)
    return 0;
  if (c->shape == STUDIO_COLLIDER_POLYGON && c->poly_count >= 3) {
    const MtVec2 ctr = {n->transform.translation.x + c->offset.x,
                        n->transform.translation.y + c->offset.y};
    for (int h = 0; h < c->poly_count && h < STUDIO_COLLIDER_MAX_VERTS; ++h) {
      const MtVec2 wp = {ctr.x + c->poly_verts[h].x,
                         ctr.y + c->poly_verts[h].y};
      MtVec2 hs = {0};
      if (!studio_gizmo_world_to_screen(s, wp, &hs))
        continue;
      const float dx = mouse.x - hs.x;
      const float dy = mouse.y - hs.y;
      if (dx * dx + dy * dy <= 81.0f)
        return h + 1;
    }
    return 0;
  }
  MtVec2 hw[4];
  collider_cardinal_world(n, c, hw);
  for (int h = 0; h < 4; ++h) {
    MtVec2 hs = {0};
    if (!studio_gizmo_world_to_screen(s, hw[h], &hs))
      continue;
    const float dx = mouse.x - hs.x;
    const float dy = mouse.y - hs.y;
    if (dx * dx + dy * dy <= 81.0f)
      return h + 1;
  }
  return 0;
}

void studio_collider_drag_update(Studio *s, const MtEditorScene *scene,
                                 MtVec2 mouse, bool snap) {
  if (!s || !scene || s->collider_drag_handle < 1 ||
      s->collider_drag_handle > STUDIO_COLLIDER_MAX_VERTS ||
      s->app.selected >= scene->count)
    return;
  const MtEditorNode *n = &scene->nodes[s->app.selected];
  StudioCollider *c = studio_physics_bank_find(&s->physics_bank, n->id);
  if (!c || c->shape == STUDIO_COLLIDER_NONE)
    return;
  MtVec2 cur_w = {0};
  if (!studio_gizmo_screen_to_world(s, mouse, &cur_w))
    return;
  const float dx = cur_w.x - s->collider_drag_origin.x;
  const float dy = cur_w.y - s->collider_drag_origin.y;
  const float step =
      (snap && s->app.grid_size > 0.0f) ? s->app.grid_size * 0.5f : 0.0f;
  const StudioCollider base = s->collider_drag_start;

  if (c->shape == STUDIO_COLLIDER_POLYGON) {
    const int vi = s->collider_drag_handle - 1;
    if (vi < 0 || vi >= base.poly_count ||
        base.poly_count > STUDIO_COLLIDER_MAX_VERTS)
      return;
    MtVec2 cand[STUDIO_COLLIDER_MAX_VERTS];
    SDL_memcpy(cand, base.poly_verts, sizeof(cand));
    float nx = base.poly_verts[vi].x + dx;
    float ny = base.poly_verts[vi].y + dy;
    if (step > 0.0f) {
      nx = roundf(nx / step) * step;
      ny = roundf(ny / step) * step;
    }
    cand[vi] = (MtVec2){nx, ny};
    if (studio_polygon_is_convex(cand, base.poly_count)) {
      c->poly_count = base.poly_count;
      SDL_memcpy(c->poly_verts, cand, sizeof(cand));
    }
    return;
  }
  if (c->shape == STUDIO_COLLIDER_CIRCLE) {
    float delta = 0.0f;
    if (s->collider_drag_handle == 1)
      delta = dx;
    else if (s->collider_drag_handle == 2)
      delta = -dx;
    else if (s->collider_drag_handle == 3)
      delta = dy;
    else
      delta = -dy;
    float nr = fmaxf(0.1f, base.radius + delta);
    if (step > 0.0f)
      nr = fmaxf(0.1f, roundf(nr / step) * step);
    c->radius = nr;
  } else if (c->shape == STUDIO_COLLIDER_BOX) {
    if (s->collider_drag_handle == 1) {
      float nw = fmaxf(0.1f, base.size.x + dx);
      if (step > 0.0f)
        nw = fmaxf(0.1f, roundf(nw / step) * step);
      c->size.x = nw;
      c->offset.x = base.offset.x + (nw - base.size.x) * 0.5f;
    } else if (s->collider_drag_handle == 2) {
      float nw = fmaxf(0.1f, base.size.x - dx);
      if (step > 0.0f)
        nw = fmaxf(0.1f, roundf(nw / step) * step);
      c->size.x = nw;
      c->offset.x = base.offset.x - (nw - base.size.x) * 0.5f;
    } else if (s->collider_drag_handle == 3) {
      float nh = fmaxf(0.1f, base.size.y + dy);
      if (step > 0.0f)
        nh = fmaxf(0.1f, roundf(nh / step) * step);
      c->size.y = nh;
      c->offset.y = base.offset.y + (nh - base.size.y) * 0.5f;
    } else {
      float nh = fmaxf(0.1f, base.size.y - dy);
      if (step > 0.0f)
        nh = fmaxf(0.1f, roundf(nh / step) * step);
      c->size.y = nh;
      c->offset.y = base.offset.y - (nh - base.size.y) * 0.5f;
    }
  }
}
