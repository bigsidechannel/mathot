#include "gizmo_internal.h"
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

float studio_gizmo_window_density(const Studio *s) {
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

const MtEditorNode *studio_gizmo_primary_node(const Studio *s) {
  if (!s)
    return NULL;
  const MtEditorScene *sc = &s->app.scene;
  if (s->app.selected < sc->count)
    return &sc->nodes[s->app.selected];
  return NULL;
}

const MtEditorNode *studio_gizmo_primary_for_drag(const Studio *s) {
  if (!s)
    return NULL;
  const MtEditorScene *sc = &s->app.scene;
  const MtEditorNode *p = studio_gizmo_primary_node(s);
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

MtVec2 studio_gizmo_normalize_or(MtVec2 v, MtVec2 fallback) {
  const float len = hypotf(v.x, v.y);
  if (!isfinite(len) || len < 1e-5f)
    return fallback;
  return (MtVec2){v.x / len, v.y / len};
}

static bool studio_gizmo_world_axis_screen_dir(const Studio *s, MtVec2 origin_world,
                                  MtVec2 origin_screen, MtVec2 dir_world,
                                  MtVec2 fallback_screen, MtVec2 *out) {
  MtVec2 tip = {0};
  if (!studio_gizmo_world_to_screen(s, mt_vec2_add(origin_world, dir_world),
                                    &tip)) {
    *out = fallback_screen;
    return false;
  }
  *out = studio_gizmo_normalize_or(mt_vec2_sub(tip, origin_screen), fallback_screen);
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
      group_move ? studio_gizmo_primary_for_drag(s) : studio_gizmo_primary_node(s);
  if (!n || !n->visible)
    return false;

  const float d = studio_gizmo_window_density(s);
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
  (void)studio_gizmo_world_axis_screen_dir(s, out->origin_world, origin_screen,
                              (MtVec2){1.0f, 0.0f}, (MtVec2){1.0f, 0.0f},
                              &out->move_x_dir_screen);
  (void)studio_gizmo_world_axis_screen_dir(s, out->origin_world, origin_screen,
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
  (void)studio_gizmo_world_axis_screen_dir(s, out->origin_world, origin_screen,
                              (MtVec2){c, sn}, (MtVec2){c, -sn},
                              &rot_dir_screen);
  out->rotate_knob =
      (MtVec2){origin_screen.x + rot_dir_screen.x * out->ring_radius,
               origin_screen.y + rot_dir_screen.y * out->ring_radius};

  /* Scale (R): döndürülmüş yerel +X ve +Y eksenleri + 4 köşe */
  out->scale_x_dir_world = (MtVec2){c, sn};
  out->scale_y_dir_world = (MtVec2){-sn, c};
  (void)studio_gizmo_world_axis_screen_dir(s, out->origin_world, origin_screen,
                              out->scale_x_dir_world, (MtVec2){c, -sn},
                              &out->scale_x_dir_screen);
  (void)studio_gizmo_world_axis_screen_dir(s, out->origin_world, origin_screen,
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
  const MtEditorNode *primary = studio_gizmo_primary_for_drag(s);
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

