#include "sim_internal.h"
#include <limits.h>

bool studio_collider_equal(const StudioCollider *a, const StudioCollider *b) {
  if (!a || !b)
    return a == b;
  if (a->node_id != b->node_id || a->shape != b->shape ||
      a->body_type != b->body_type || a->is_trigger != b->is_trigger ||
      a->offset.x != b->offset.x || a->offset.y != b->offset.y ||
      a->size.x != b->size.x || a->size.y != b->size.y ||
      a->radius != b->radius || a->gravity_scale != b->gravity_scale ||
      a->friction != b->friction || a->restitution != b->restitution ||
      a->layer != b->layer || a->mask != b->mask ||
      a->char_mode != b->char_mode || a->move_speed != b->move_speed ||
      a->ccd != b->ccd)
    return false;
  if (a->shape == STUDIO_COLLIDER_POLYGON) {
    if (a->poly_count != b->poly_count)
      return false;
    for (int i = 0; i < a->poly_count; ++i) {
      if (a->poly_verts[i].x != b->poly_verts[i].x ||
          a->poly_verts[i].y != b->poly_verts[i].y)
        return false;
    }
  }
  return true;
}

uint64_t studio_physics_bank_hash(const StudioPhysicsBank *bank, uint64_t h) {
  const int count = bank ? bank->count : 0;
  h = studio_sim_phys_fnv(h, &count, sizeof(count));
  if (!bank)
    return h;
  for (int i = 0; i < bank->count; ++i) {
    const StudioCollider *c = &bank->items[i];
    h = studio_sim_phys_fnv(h, &c->node_id, sizeof(c->node_id));
    h = studio_sim_phys_fnv(h, &c->shape, sizeof(c->shape));
    h = studio_sim_phys_fnv(h, &c->body_type, sizeof(c->body_type));
    h = studio_sim_phys_fnv(h, &c->is_trigger, sizeof(c->is_trigger));
    h = studio_sim_phys_fnv(h, &c->offset, sizeof(c->offset));
    h = studio_sim_phys_fnv(h, &c->size, sizeof(c->size));
    h = studio_sim_phys_fnv(h, &c->radius, sizeof(c->radius));
    h = studio_sim_phys_fnv(h, &c->gravity_scale, sizeof(c->gravity_scale));
    h = studio_sim_phys_fnv(h, &c->friction, sizeof(c->friction));
    h = studio_sim_phys_fnv(h, &c->restitution, sizeof(c->restitution));
    h = studio_sim_phys_fnv(h, &c->layer, sizeof(c->layer));
    h = studio_sim_phys_fnv(h, &c->mask, sizeof(c->mask));
    h = studio_sim_phys_fnv(h, &c->char_mode, sizeof(c->char_mode));
    h = studio_sim_phys_fnv(h, &c->move_speed, sizeof(c->move_speed));
    h = studio_sim_phys_fnv(h, &c->ccd, sizeof(c->ccd));
    if (c->shape == STUDIO_COLLIDER_POLYGON) {
      h = studio_sim_phys_fnv(h, &c->poly_count, sizeof(c->poly_count));
      for (int k = 0; k < c->poly_count && k < STUDIO_COLLIDER_MAX_VERTS; ++k)
        h = studio_sim_phys_fnv(h, &c->poly_verts[k], sizeof(c->poly_verts[k]));
    }
  }
  return h;
}

StudioCollider studio_physics_collider_defaults(uint64_t node_id,
                                                MtVec2 scale) {
  const float sx = fmaxf(0.1f, fabsf(scale.x));
  const float sy = fmaxf(0.1f, fabsf(scale.y));
  const float hx = sx * 0.5f;
  const float hy = sy * 0.5f;
  return (StudioCollider){
      .node_id = node_id,
      .shape = STUDIO_COLLIDER_BOX,
      .body_type = STUDIO_BODY_STATIC,
      .is_trigger = false,
      .offset = {0.0f, 0.0f},
      .size = {sx, sy},
      .radius = fmaxf(0.1f, fminf(sx, sy) * 0.5f),
      .gravity_scale = 1.0f,
      .friction = 0.2f,
      .restitution = 0.0f,
      .layer = 1U,
      .mask = 0xFFFFU,
      .char_mode = STUDIO_CHAR_NONE,
      .move_speed = 5.5f,
      .ccd = false,
      .poly_count = 4,
      .poly_verts = {{-hx, -hy}, {hx, -hy}, {hx, hy}, {-hx, hy}},
  };
}

void studio_physics_bank_clear(StudioPhysicsBank *bank) {
  if (!bank)
    return;
  bank->count = 0;
}

void studio_physics_bank_free(StudioPhysicsBank *bank) {
  if (!bank)
    return;
  SDL_free(bank->items);
  bank->items = NULL;
  bank->count = 0;
  bank->capacity = 0;
}

static bool physics_bank_reserve(StudioPhysicsBank *bank, int need) {
  if (!bank || need < 0)
    return false;
  if (need <= bank->capacity)
    return true;
  int cap = bank->capacity > 0 ? bank->capacity : 8;
  while (cap < need) {
    if (cap > INT_MAX / 2) {
      cap = need;
      break;
    }
    cap *= 2;
  }
  StudioCollider *next =
      SDL_realloc(bank->items, (size_t)cap * sizeof(StudioCollider));
  if (!next)
    return false;
  bank->items = next;
  bank->capacity = cap;
  return true;
}

bool studio_physics_bank_copy(StudioPhysicsBank *dst,
                              const StudioPhysicsBank *src) {
  if (!dst)
    return false;
  if (!src || src->count <= 0) {
    dst->count = 0;
    return true;
  }
  if (!physics_bank_reserve(dst, src->count))
    return false;
  SDL_memcpy(dst->items, src->items,
             (size_t)src->count * sizeof(StudioCollider));
  dst->count = src->count;
  return true;
}

void studio_physics_bank_move(StudioPhysicsBank *dst, StudioPhysicsBank *src) {
  if (!dst || !src || dst == src)
    return;
  studio_physics_bank_free(dst);
  *dst = *src;
  *src = (StudioPhysicsBank){0};
}

StudioCollider *studio_physics_bank_find(StudioPhysicsBank *bank,
                                         uint64_t node_id) {
  if (!bank || node_id == 0)
    return NULL;
  for (int i = 0; i < bank->count; ++i) {
    if (bank->items[i].node_id == node_id)
      return &bank->items[i];
  }
  return NULL;
}

const StudioCollider *
studio_physics_bank_find_const(const StudioPhysicsBank *bank,
                               uint64_t node_id) {
  if (!bank || node_id == 0)
    return NULL;
  for (int i = 0; i < bank->count; ++i) {
    if (bank->items[i].node_id == node_id)
      return &bank->items[i];
  }
  return NULL;
}

StudioCollider *studio_physics_bank_get_or_add(StudioPhysicsBank *bank,
                                               uint64_t node_id, MtVec2 scale) {
  if (!bank || node_id == 0)
    return NULL;
  StudioCollider *existing = studio_physics_bank_find(bank, node_id);
  if (existing)
    return existing;
  if (!physics_bank_reserve(bank, bank->count + 1))
    return NULL;
  StudioCollider *out = &bank->items[bank->count++];
  *out = studio_physics_collider_defaults(node_id, scale);
  return out;
}

bool studio_physics_bank_remove(StudioPhysicsBank *bank, uint64_t node_id) {
  if (!bank || node_id == 0)
    return false;
  for (int i = 0; i < bank->count; ++i) {
    if (bank->items[i].node_id == node_id) {
      if (i + 1 < bank->count)
        SDL_memmove(&bank->items[i], &bank->items[i + 1],
                    (size_t)(bank->count - i - 1) * sizeof(StudioCollider));
      --bank->count;
      return true;
    }
  }
  return false;
}

static bool collider_valid(const StudioCollider *c) {
  if (!c || c->node_id == 0)
    return false;
  return studio_sim_prefab_physics_valid(c);
}

int studio_physics_bank_load(StudioPhysicsBank *bank, const char *scene_path) {
  if (!bank || !scene_path || !scene_path[0])
    return -1;
  char path[1100];
  if (SDL_snprintf(path, sizeof(path), "%s.physics", scene_path) >=
      (int)sizeof(path))
    return -1;
  FILE *fp = fopen(path, "r");
  if (!fp)
    return errno == ENOENT ? 0 : -1;

  char line[512];
  if (!fgets(line, sizeof(line), fp) ||
      SDL_strncmp(line, "mathot-physics-v1", 17) != 0 ||
      (line[17] != '\n' && line[17] != '\r' && line[17] != '\0')) {
    fclose(fp);
    return -1;
  }

  StudioPhysicsBank tmp = {0};
  int pending_poly_idx = -1;
  bool ok = true;
  while (ok && fgets(line, sizeof(line), fp)) {
    char *nl = line + SDL_strlen(line);
    while (nl > line && (nl[-1] == '\n' || nl[-1] == '\r'))
      *--nl = '\0';
    if (!line[0])
      continue;
    if (SDL_strncmp(line, "collider|", 9) == 0) {
      if (pending_poly_idx >= 0) {
        ok = false;
        break;
      }
      unsigned long long nid = 0;
      int shape = 0, body = 0, trig = 0, char_mode = 0, ccd_i = 0;
      float ox = 0.0f, oy = 0.0f, sx = 1.0f, sy = 1.0f, rad = 0.5f;
      float grav = 1.0f, fric = 0.2f, rest = 0.0f, move_speed = 5.5f;
      unsigned int layer = 1U, mask = 0xFFFFU;
      const int parsed = sscanf(
          line + 9, "%llu|%d|%d|%d|%f|%f|%f|%f|%f|%f|%f|%f|%u|%u|%d|%d|%f",
          &nid, &shape, &body, &trig, &ox, &oy, &sx, &sy, &rad, &grav, &fric,
          &rest, &layer, &mask, &char_mode, &ccd_i, &move_speed);
      if ((parsed != 14 && parsed != 17) ||
          (parsed == 17 && ccd_i != 0 && ccd_i != 1)) {
        ok = false;
        break;
      }
      StudioCollider item = {
          .node_id = (uint64_t)nid,
          .shape = (StudioColliderShape)shape,
          .body_type = (StudioBodyType)body,
          .is_trigger = trig != 0,
          .offset = {ox, oy},
          .size = {sx, sy},
          .radius = rad,
          .gravity_scale = grav,
          .friction = fric,
          .restitution = rest,
          .layer = (uint32_t)layer,
          .mask = (uint32_t)mask,
          .char_mode =
              parsed == 17 ? (StudioCharMode)char_mode : STUDIO_CHAR_NONE,
          .move_speed = parsed == 17 ? move_speed : 5.5f,
          .ccd = parsed == 17 && ccd_i != 0,
      };
      if (item.node_id == 0 || !studio_sim_collider_basic_valid(&item)) {
        ok = false;
        break;
      }
      if (item.shape == STUDIO_COLLIDER_NONE)
        continue;
      StudioCollider *existing = studio_physics_bank_find(&tmp, item.node_id);
      if (existing) {
        *existing = item;
        if (item.shape == STUDIO_COLLIDER_POLYGON)
          pending_poly_idx = (int)(existing - tmp.items);
      } else {
        if (!physics_bank_reserve(&tmp, tmp.count + 1)) {
          ok = false;
          break;
        }
        tmp.items[tmp.count] = item;
        if (item.shape == STUDIO_COLLIDER_POLYGON)
          pending_poly_idx = tmp.count;
        ++tmp.count;
      }
    } else if (SDL_strncmp(line, "poly|", 5) == 0) {
      if (pending_poly_idx < 0 || pending_poly_idx >= tmp.count) {
        ok = false;
        break;
      }
      unsigned long long nid = 0;
      int pcount = 0;
      MtVec2 pverts[STUDIO_COLLIDER_MAX_VERTS] = {0};
      if (!studio_sim_parse_poly_line_delim(line + 5, '|', &nid, &pcount,
                                            pverts) ||
          (uint64_t)nid != tmp.items[pending_poly_idx].node_id) {
        ok = false;
        break;
      }
      tmp.items[pending_poly_idx].poly_count = pcount;
      SDL_memcpy(tmp.items[pending_poly_idx].poly_verts, pverts,
                 sizeof(pverts));
      if (!collider_valid(&tmp.items[pending_poly_idx])) {
        ok = false;
        break;
      }
      pending_poly_idx = -1;
    } else {
      ok = false;
      break;
    }
  }
  fclose(fp);
  if (!ok || pending_poly_idx >= 0) {
    studio_physics_bank_free(&tmp);
    return -1;
  }
  studio_physics_bank_move(bank, &tmp);
  return 1;
}

static bool layers_match(const StudioCollider *a, const StudioCollider *b) {
  const uint32_t la = a ? a->layer : 1U;
  const uint32_t ma = a ? a->mask : 0xFFFFU;
  const uint32_t lb = b ? b->layer : 1U;
  const uint32_t mb = b ? b->mask : 0xFFFFU;
  return ((la & mb) != 0U) && ((lb & ma) != 0U);
}

static MtAabb2 collider_aabb(const MtEditorNode *n, const StudioCollider *c) {
  const MtVec2 pos = n->transform.translation;
  if (c && c->shape == STUDIO_COLLIDER_POLYGON && c->poly_count >= 3) {
    const float ox = pos.x + c->offset.x;
    const float oy = pos.y + c->offset.y;
    float min_x = ox + c->poly_verts[0].x;
    float max_x = min_x;
    float min_y = oy + c->poly_verts[0].y;
    float max_y = min_y;
    for (int i = 1; i < c->poly_count && i < STUDIO_COLLIDER_MAX_VERTS; ++i) {
      const float vx = ox + c->poly_verts[i].x;
      const float vy = oy + c->poly_verts[i].y;
      if (vx < min_x)
        min_x = vx;
      if (vx > max_x)
        max_x = vx;
      if (vy < min_y)
        min_y = vy;
      if (vy > max_y)
        max_y = vy;
    }
    return (MtAabb2){.min = {min_x, min_y}, .max = {max_x, max_y}};
  }
  if (c && c->shape == STUDIO_COLLIDER_BOX) {
    const MtVec2 ctr = {pos.x + c->offset.x, pos.y + c->offset.y};
    const MtVec2 half = {fmaxf(0.05f, c->size.x * 0.5f),
                         fmaxf(0.05f, c->size.y * 0.5f)};
    return (MtAabb2){.min = {ctr.x - half.x, ctr.y - half.y},
                     .max = {ctr.x + half.x, ctr.y + half.y}};
  }
  const MtVec2 half = {fabsf(n->transform.scale.x) * 0.5f,
                       fabsf(n->transform.scale.y) * 0.5f};
  return (MtAabb2){.min = {pos.x - half.x, pos.y - half.y},
                   .max = {pos.x + half.x, pos.y + half.y}};
}

static int collider_world_poly(const MtEditorNode *n, const StudioCollider *c,
                               MtVec2 out[STUDIO_COLLIDER_MAX_VERTS]) {
  if (c && c->shape == STUDIO_COLLIDER_POLYGON &&
      studio_polygon_is_convex(c->poly_verts, c->poly_count)) {
    const MtVec2 ctr = {n->transform.translation.x + c->offset.x,
                        n->transform.translation.y + c->offset.y};
    for (int i = 0; i < c->poly_count; ++i)
      out[i] = (MtVec2){ctr.x + c->poly_verts[i].x, ctr.y + c->poly_verts[i].y};
    return c->poly_count;
  }
  const MtAabb2 b = collider_aabb(n, c);
  out[0] = (MtVec2){b.min.x, b.min.y};
  out[1] = (MtVec2){b.max.x, b.min.y};
  out[2] = (MtVec2){b.max.x, b.max.y};
  out[3] = (MtVec2){b.min.x, b.max.y};
  return 4;
}

static MtVec2 poly_centroid(const MtVec2 *verts, int count) {
  float sx = 0.0f, sy = 0.0f;
  for (int i = 0; i < count; ++i) {
    sx += verts[i].x;
    sy += verts[i].y;
  }
  const float inv = count > 0 ? 1.0f / (float)count : 0.0f;
  return (MtVec2){sx * inv, sy * inv};
}

static void poly_project(const MtVec2 *verts, int count, MtVec2 axis,
                         float *out_min, float *out_max) {
  float mn = verts[0].x * axis.x + verts[0].y * axis.y;
  float mx = mn;
  for (int i = 1; i < count; ++i) {
    const float d = verts[i].x * axis.x + verts[i].y * axis.y;
    if (d < mn)
      mn = d;
    if (d > mx)
      mx = d;
  }
  *out_min = mn;
  *out_max = mx;
}

static bool sat_test_axis(const MtVec2 *a, int na, const MtVec2 *b, int nb,
                          MtVec2 axis, float *min_overlap, MtVec2 *best_axis) {
  float min_a = 0.0f, max_a = 0.0f, min_b = 0.0f, max_b = 0.0f;
  poly_project(a, na, axis, &min_a, &max_a);
  poly_project(b, nb, axis, &min_b, &max_b);
  const float overlap = fminf(max_a, max_b) - fmaxf(min_a, min_b);
  if (overlap < -1e-6f)
    return false;
  if (overlap < *min_overlap) {
    *min_overlap = overlap;
    *best_axis = axis;
  }
  return true;
}

static bool collide_poly_poly(const MtVec2 *a, int na, const MtVec2 *b, int nb,
                              MtHit2 *out) {
  float min_overlap = INFINITY;
  MtVec2 best = {0.0f, 1.0f};
  for (int s = 0; s < 2; ++s) {
    const MtVec2 *p = s == 0 ? a : b;
    const int n = s == 0 ? na : nb;
    for (int i = 0; i < n; ++i) {
      const MtVec2 p0 = p[i];
      const MtVec2 p1 = p[(i + 1) % n];
      const float ex = p1.x - p0.x;
      const float ey = p1.y - p0.y;
      const float len = hypotf(ex, ey);
      if (len <= 1e-6f)
        continue;
      const MtVec2 axis = {ey / len, -ex / len};
      if (!sat_test_axis(a, na, b, nb, axis, &min_overlap, &best))
        return false;
    }
  }
  const MtVec2 ca = poly_centroid(a, na);
  const MtVec2 cb = poly_centroid(b, nb);
  if ((ca.x - cb.x) * best.x + (ca.y - cb.y) * best.y < 0.0f) {
    best.x = -best.x;
    best.y = -best.y;
  }
  if (out) {
    *out = (MtHit2){.hit = true,
                    .touching = min_overlap <= 1e-6f,
                    .normal = best,
                    .depth = fmaxf(0.0f, min_overlap)};
  }
  return true;
}

static bool collide_poly_circle(const MtVec2 *poly, int n, MtCircle2 circ,
                                MtHit2 *out) {
  float min_overlap = INFINITY;
  MtVec2 best = {0.0f, 1.0f};
  for (int i = 0; i < n; ++i) {
    const MtVec2 p0 = poly[i];
    const MtVec2 p1 = poly[(i + 1) % n];
    const float ex = p1.x - p0.x;
    const float ey = p1.y - p0.y;
    const float len = hypotf(ex, ey);
    if (len <= 1e-6f)
      continue;
    const MtVec2 axis = {ey / len, -ex / len};
    float min_p = 0.0f, max_p = 0.0f;
    poly_project(poly, n, axis, &min_p, &max_p);
    const float cc = circ.center.x * axis.x + circ.center.y * axis.y;
    const float overlap =
        fminf(max_p, cc + circ.radius) - fmaxf(min_p, cc - circ.radius);
    if (overlap < -1e-6f)
      return false;
    if (overlap < min_overlap) {
      min_overlap = overlap;
      best = axis;
    }
  }
  int closest = 0;
  float best_d2 = INFINITY;
  for (int i = 0; i < n; ++i) {
    const float dx = circ.center.x - poly[i].x;
    const float dy = circ.center.y - poly[i].y;
    const float d2 = dx * dx + dy * dy;
    if (d2 < best_d2) {
      best_d2 = d2;
      closest = i;
    }
  }
  if (best_d2 > 1e-12f) {
    const float len = sqrtf(best_d2);
    const MtVec2 axis = {(circ.center.x - poly[closest].x) / len,
                         (circ.center.y - poly[closest].y) / len};
    float min_p = 0.0f, max_p = 0.0f;
    poly_project(poly, n, axis, &min_p, &max_p);
    const float cc = circ.center.x * axis.x + circ.center.y * axis.y;
    const float overlap =
        fminf(max_p, cc + circ.radius) - fmaxf(min_p, cc - circ.radius);
    if (overlap < -1e-6f)
      return false;
    if (overlap < min_overlap) {
      min_overlap = overlap;
      best = axis;
    }
  }
  const MtVec2 cp = poly_centroid(poly, n);
  if ((cp.x - circ.center.x) * best.x + (cp.y - circ.center.y) * best.y <
      0.0f) {
    best.x = -best.x;
    best.y = -best.y;
  }
  if (out) {
    *out = (MtHit2){.hit = true,
                    .touching = min_overlap <= 1e-6f,
                    .normal = best,
                    .depth = fmaxf(0.0f, min_overlap)};
  }
  return true;
}

static MtCircle2 collider_circle(const MtEditorNode *n,
                                 const StudioCollider *c) {
  const MtVec2 pos = n->transform.translation;
  return (MtCircle2){
      .center = {pos.x + c->offset.x, pos.y + c->offset.y},
      .radius = fmaxf(0.05f, c->radius),
  };
}

static bool collide_pair(const MtEditorNode *na, const StudioCollider *ca,
                         const MtEditorNode *nb, const StudioCollider *cb,
                         MtHit2 *out) {
  const bool a_circ = ca && ca->shape == STUDIO_COLLIDER_CIRCLE;
  const bool b_circ = cb && cb->shape == STUDIO_COLLIDER_CIRCLE;
  const bool a_poly = ca && ca->shape == STUDIO_COLLIDER_POLYGON;
  const bool b_poly = cb && cb->shape == STUDIO_COLLIDER_POLYGON;
  MtHit2 hit = {0};
  if (a_circ && b_circ) {
    if (mt_collide_circle2(collider_circle(na, ca), collider_circle(nb, cb),
                           &hit) != MT_SUCCESS)
      return false;
  } else if (a_poly || b_poly) {
    if (a_poly && b_circ) {
      MtVec2 pa[STUDIO_COLLIDER_MAX_VERTS];
      const int np = collider_world_poly(na, ca, pa);
      if (!collide_poly_circle(pa, np, collider_circle(nb, cb), &hit))
        return false;
    } else if (b_poly && a_circ) {
      MtVec2 pb[STUDIO_COLLIDER_MAX_VERTS];
      const int np = collider_world_poly(nb, cb, pb);
      if (!collide_poly_circle(pb, np, collider_circle(na, ca), &hit))
        return false;
      hit.normal.x = -hit.normal.x;
      hit.normal.y = -hit.normal.y;
    } else {
      MtVec2 pa[STUDIO_COLLIDER_MAX_VERTS];
      MtVec2 pb[STUDIO_COLLIDER_MAX_VERTS];
      const int na_cnt = collider_world_poly(na, ca, pa);
      const int nb_cnt = collider_world_poly(nb, cb, pb);
      if (!collide_poly_poly(pa, na_cnt, pb, nb_cnt, &hit))
        return false;
    }
  } else if (!a_circ && !b_circ) {
    if (mt_collide_aabb2(collider_aabb(na, ca), collider_aabb(nb, cb), &hit) !=
        MT_SUCCESS)
      return false;
  } else if (!a_circ && b_circ) {
    if (mt_collide_aabb2_circle2(collider_aabb(na, ca), collider_circle(nb, cb),
                                 &hit) != MT_SUCCESS)
      return false;
  } else {
    if (mt_collide_aabb2_circle2(collider_aabb(nb, cb), collider_circle(na, ca),
                                 &hit) != MT_SUCCESS)
      return false;
    hit.normal.x = -hit.normal.x;
    hit.normal.y = -hit.normal.y;
  }
  if (out)
    *out = hit;
  return hit.hit;
}

bool studio_physics_nodes_overlap(const Studio *s, const MtEditorNode *a,
                                  const MtEditorNode *b) {
  if (!s || !a || !b)
    return false;
  if (studio_sim_rule_target_removed(s, a->id) ||
      studio_sim_rule_target_removed(s, b->id))
    return false;
  const StudioCollider *ca =
      studio_physics_bank_find_const(&s->physics_bank, a->id);
  const StudioCollider *cb =
      studio_physics_bank_find_const(&s->physics_bank, b->id);
  if (ca && ca->shape == STUDIO_COLLIDER_NONE)
    ca = NULL;
  if (cb && cb->shape == STUDIO_COLLIDER_NONE)
    cb = NULL;
  if ((ca || cb) && !layers_match(ca, cb))
    return false;
  return collide_pair(a, ca, b, cb, NULL);
}

void studio_physics_runtime_free(Studio *s) {
  if (!s)
    return;
  SDL_free(s->physics_runtime);
  s->physics_runtime = NULL;
  s->physics_runtime_count = 0;
  s->physics_runtime_capacity = 0;
}

void studio_physics_runtime_stop(Studio *s) {
  if (!s)
    return;
  s->physics_runtime_count = 0;
  s->debug_contact_count = 0;
}

void studio_physics_runtime_start(Studio *s) {
  if (!s)
    return;
  s->physics_runtime_count = 0;
  s->debug_contact_count = 0;
  const int n = s->physics_bank.count;
  if (n <= 0)
    return;
  if (n > s->physics_runtime_capacity) {
    StudioPhysicsRuntime *next = SDL_realloc(
        s->physics_runtime, (size_t)n * sizeof(StudioPhysicsRuntime));
    if (!next)
      return;
    s->physics_runtime = next;
    s->physics_runtime_capacity = n;
  }
  for (int i = 0; i < n; ++i) {
    s->physics_runtime[i] = (StudioPhysicsRuntime){
        .node_id = s->physics_bank.items[i].node_id,
        .velocity = {0.0f, 0.0f},
        .grounded = false,
        .hit_last_step = false,
    };
  }
  s->physics_runtime_count = n;
}

static StudioPhysicsRuntime *physics_rt_find(Studio *s, uint64_t node_id) {
  for (int i = 0; i < s->physics_runtime_count; ++i) {
    if (s->physics_runtime[i].node_id == node_id)
      return &s->physics_runtime[i];
  }
  return NULL;
}

static void record_debug_contact(Studio *s, MtVec2 point, MtVec2 normal,
                                 bool is_trigger) {
  if (!s || s->debug_contact_count >= STUDIO_DEBUG_CONTACTS_MAX)
    return;
  s->debug_contacts[s->debug_contact_count++] = (StudioPhysicsContact){
      .point = point,
      .normal = normal,
      .is_trigger = is_trigger,
  };
}

static MtVec2 collider_center(const MtEditorNode *n, const StudioCollider *c) {
  if (!c)
    return n->transform.translation;
  return (MtVec2){n->transform.translation.x + c->offset.x,
                  n->transform.translation.y + c->offset.y};
}

static MtVec2 collider_contact_point(const MtEditorNode *na,
                                     const StudioCollider *ca,
                                     MtVec2 target_center, MtVec2 normal) {
  if (ca && ca->shape == STUDIO_COLLIDER_CIRCLE) {
    const MtVec2 ctr = collider_center(na, ca);
    const float r = fmaxf(0.05f, ca->radius);
    return (MtVec2){ctr.x - normal.x * r, ctr.y - normal.y * r};
  }
  const MtAabb2 b = collider_aabb(na, ca);
  return (MtVec2){SDL_clamp(target_center.x, b.min.x, b.max.x),
                  SDL_clamp(target_center.y, b.min.y, b.max.y)};
}

static void resolve_tilemap_body(Studio *s, const MtEditorApp *a,
                                 MtEditorNode *n, const StudioCollider *c,
                                 StudioPhysicsRuntime *rt,
                                 StudioPhysMaterialKind s_mat_kind,
                                 bool apply_fric) {
  static const uint32_t dummy_tiles[MT_EDITOR_TILE_CELLS] = {0};
  const MtTilemap2 map = {
      .tiles = dummy_tiles,
      .columns = MT_EDITOR_TILE_COLS,
      .rows = MT_EDITOR_TILE_ROWS,
      .origin = {-(float)MT_EDITOR_TILE_COLS * 0.5f,
                 -(float)MT_EDITOR_TILE_ROWS * 0.5f},
      .tile_size = {1.0f, 1.0f},
  };
  const uint32_t extra = a->world_map ? a->world_map->collider_count : 0;
  for (uint32_t i = 0; i < MT_EDITOR_TILE_CELLS + extra; ++i) {
    MtAabb2 cell = {0};
    MtHit2 hit = {0};
    if (i < MT_EDITOR_TILE_CELLS) {
      if (a->tiles[i] != 2)
        continue;
      const MtTileCoord coord = {.column = (int32_t)(i % MT_EDITOR_TILE_COLS),
                                 .row = (int32_t)(i / MT_EDITOR_TILE_COLS)};
      if (mt_tilemap_cell_bounds(map, coord, &cell) != MT_SUCCESS)
        continue;
    } else {
      MtAabb2 body = collider_aabb(n, c);
      if (c->shape == STUDIO_COLLIDER_CIRCLE) {
        const MtCircle2 circle = collider_circle(n, c);
        body.min = (MtVec2){circle.center.x - circle.radius,
                            circle.center.y - circle.radius};
        body.max = (MtVec2){circle.center.x + circle.radius,
                            circle.center.y + circle.radius};
      }
      const uint32_t next =
          mt_map_next_collider(a->world_map, body, i - MT_EDITOR_TILE_CELLS);
      if (next == UINT32_MAX)
        break;
      i = MT_EDITOR_TILE_CELLS + next;
      cell = a->world_map->colliders[next].box;
    }
    bool collided = false;
    if (c->shape == STUDIO_COLLIDER_CIRCLE) {
      if (mt_collide_aabb2_circle2(cell, collider_circle(n, c), &hit) ==
              MT_SUCCESS &&
          hit.hit) {
        hit.normal.x = -hit.normal.x;
        hit.normal.y = -hit.normal.y;
        collided = true;
      }
    } else if (c->shape == STUDIO_COLLIDER_POLYGON) {
      MtVec2 poly[STUDIO_COLLIDER_MAX_VERTS];
      const int np = collider_world_poly(n, c, poly);
      const MtVec2 cell_poly[4] = {{cell.min.x, cell.min.y},
                                   {cell.max.x, cell.min.y},
                                   {cell.max.x, cell.max.y},
                                   {cell.min.x, cell.max.y}};
      if (collide_poly_poly(poly, np, cell_poly, 4, &hit) && hit.hit)
        collided = true;
    } else {
      if (mt_collide_aabb2(collider_aabb(n, c), cell, &hit) == MT_SUCCESS &&
          hit.hit)
        collided = true;
    }
    if (!collided || hit.depth <= 0.0f)
      continue;
    n->transform.translation.x += hit.normal.x * hit.depth;
    n->transform.translation.y += hit.normal.y * hit.depth;
    rt->hit_last_step = true;
    const MtVec2 cell_ctr = {0.5f * (cell.min.x + cell.max.x),
                             0.5f * (cell.min.y + cell.max.y)};
    record_debug_contact(s, collider_contact_point(n, c, cell_ctr, hit.normal),
                         hit.normal, false);
    const float vn =
        rt->velocity.x * hit.normal.x + rt->velocity.y * hit.normal.y;
    if (vn < 0.0f) {
      const StudioPhysMaterial mat = studio_phys_material_preset(s_mat_kind);
      const float eff_rest =
          s_mat_kind != STUDIO_PMAT_DEFAULT ? mat.restitution : c->restitution;
      const float bounce = 1.0f + eff_rest;
      rt->velocity.x -= bounce * vn * hit.normal.x;
      rt->velocity.y -= bounce * vn * hit.normal.y;
    }
    if (hit.normal.y > 0.5f) {
      rt->grounded = true;
      if (apply_fric) {
        const StudioPhysMaterial mat = studio_phys_material_preset(s_mat_kind);
        const float eff_fric =
            s_mat_kind != STUDIO_PMAT_DEFAULT ? mat.friction : c->friction;
        rt->velocity.x *= fmaxf(0.0f, 1.0f - eff_fric * 0.25f);
      }
    }
  }
}

static void resolve_body_vs_statics(Studio *s, MtEditorScene *scene,
                                    int body_idx, MtEditorNode *n,
                                    const StudioCollider *c,
                                    StudioPhysicsRuntime *rt) {
  for (int j = 0; j < s->physics_bank.count; ++j) {
    if (j == body_idx)
      continue;
    const StudioCollider *cb = &s->physics_bank.items[j];
    if (cb->shape == STUDIO_COLLIDER_NONE || cb->is_trigger ||
        cb->body_type == STUDIO_BODY_DYNAMIC)
      continue;
    if (!layers_match(c, cb))
      continue;
    MtEditorNode *nb = studio_sim_find_node_by_id(scene, cb->node_id);
    if (!nb || studio_sim_rule_target_removed(s, nb->id))
      continue;
    MtHit2 hit = {0};
    if (!collide_pair(n, c, nb, cb, &hit) || hit.depth <= 0.0f)
      continue;
    n->transform.translation.x += hit.normal.x * hit.depth;
    n->transform.translation.y += hit.normal.y * hit.depth;
    rt->hit_last_step = true;
    record_debug_contact(
        s, collider_contact_point(n, c, collider_center(nb, cb), hit.normal),
        hit.normal, false);
    const float rest = fmaxf(c->restitution, cb->restitution);
    const float vn =
        rt->velocity.x * hit.normal.x + rt->velocity.y * hit.normal.y;
    if (vn < 0.0f) {
      const float bounce = 1.0f + rest;
      rt->velocity.x -= bounce * vn * hit.normal.x;
      rt->velocity.y -= bounce * vn * hit.normal.y;
    }
    if (hit.normal.y > 0.5f)
      rt->grounded = true;
  }
}

void studio_physics_runtime_step(Studio *s, uint64_t step_ns) {
  if (!s || !s->app.playing || s->physics_bank.count <= 0)
    return;
  const float dt = (float)((double)step_ns * 1e-9);
  if (dt <= 0.0f)
    return;
  MtEditorScene *scene = &s->app.preview.runtime;
  s->debug_contact_count = 0;

  const bool jump_pressed = studio_input_map_pressed(&s->input_map, "Jump");
  const MtVec2 move_axis = studio_input_map_axis2d(
      &s->input_map, "MoveLeft", "MoveRight", "MoveDown", "MoveUp");
  const float move_len = hypotf(move_axis.x, move_axis.y);
  /* 1. Dinamik gövdeleri kontrolcü kipi, yerçekimi ve süpürmeli CCD alt
   * adımlarıyla ilerlet. */
  const StudioPhysMaterial mat = studio_phys_material_preset(s->phys_material);
  for (int i = 0; i < s->physics_bank.count; ++i) {
    const StudioCollider *c = &s->physics_bank.items[i];
    if (c->shape == STUDIO_COLLIDER_NONE || c->body_type != STUDIO_BODY_DYNAMIC)
      continue;
    MtEditorNode *n = studio_sim_find_node_by_id(scene, c->node_id);
    StudioPhysicsRuntime *rt = physics_rt_find(s, c->node_id);
    if (!n || !rt || studio_sim_rule_target_removed(s, n->id))
      continue;
    const float eff_fric =
        s->phys_material != STUDIO_PMAT_DEFAULT ? mat.friction : c->friction;
    const float eff_speed = c->move_speed > 0.0f ? c->move_speed : 5.5f;
    if (c->char_mode == STUDIO_CHAR_TOPDOWN) {
      rt->coyote_timer = 0.0f;
      rt->jump_buffer_timer = 0.0f;
      rt->grounded = false;
      rt->hit_last_step = false;
      if (move_len > 0.01f) {
        rt->velocity.x = move_axis.x * eff_speed;
        rt->velocity.y = move_axis.y * eff_speed;
      } else {
        const float td_damp =
            fmaxf(0.0f, 1.0f - (0.35f + eff_fric) * 18.0f * dt);
        rt->velocity.x *= td_damp;
        rt->velocity.y *= td_damp;
      }
    } else {
      if (rt->grounded)
        rt->coyote_timer = 0.12f;
      else if (rt->coyote_timer > 0.0f)
        rt->coyote_timer = fmaxf(0.0f, rt->coyote_timer - dt);
      if (jump_pressed)
        rt->jump_buffer_timer = 0.12f;
      else if (rt->jump_buffer_timer > 0.0f)
        rt->jump_buffer_timer = fmaxf(0.0f, rt->jump_buffer_timer - dt);
      if (rt->jump_buffer_timer > 0.0f && rt->coyote_timer > 0.0f) {
        rt->velocity.y = 8.5f;
        rt->coyote_timer = 0.0f;
        rt->jump_buffer_timer = 0.0f;
        rt->grounded = false;
        (void)studio_play_spatial_cue(s, "Jump", n->transform.translation,
                                      true);
        if (s->particle_bank.emitter_count > 0)
          studio_particles_burst(&s->particle_bank, 0, 6);
      }
      rt->grounded = false;
      rt->hit_last_step = false;
      rt->velocity.y -= 9.8f * c->gravity_scale * dt;
      if (c->char_mode == STUDIO_CHAR_PLATFORMER) {
        if (fabsf(move_axis.x) > 0.01f) {
          rt->velocity.x = move_axis.x * eff_speed;
        } else {
          const float pf_k = SDL_clamp(0.45f + eff_fric * 0.55f, 0.45f, 1.0f);
          rt->velocity.x *= fmaxf(0.0f, 1.0f - pf_k * 20.0f * dt);
        }
      } else {
        const float damp = fmaxf(0.0f, 1.0f - eff_fric * 0.05f * dt);
        rt->velocity.x *= damp;
      }
    }
    float min_dim = 0.1f;
    if (c->shape == STUDIO_COLLIDER_CIRCLE) {
      min_dim = fmaxf(0.1f, c->radius * 2.0f);
    } else if (c->shape == STUDIO_COLLIDER_POLYGON) {
      const MtAabb2 ab = collider_aabb(n, c);
      min_dim = fmaxf(0.1f, fminf(ab.max.x - ab.min.x, ab.max.y - ab.min.y));
    } else {
      min_dim = fmaxf(0.1f, fminf(c->size.x, c->size.y));
    }
    const float step_dist = hypotf(rt->velocity.x * dt, rt->velocity.y * dt);
    int substeps = 1;
    if (c->ccd || step_dist > min_dim * 0.45f) {
      const int need = (int)ceilf(step_dist / fmaxf(0.05f, min_dim * 0.35f));
      substeps = SDL_clamp(need, 1, 8);
    }
    const float sdt = dt / (float)substeps;
    const bool apply_ground_fric =
        !(c->char_mode == STUDIO_CHAR_PLATFORMER &&
          fabsf(move_axis.x) > 0.01f) &&
        !(c->char_mode == STUDIO_CHAR_TOPDOWN && move_len > 0.01f);
    for (int st = 0; st < substeps; ++st) {
      n->transform.translation.x += rt->velocity.x * sdt;
      n->transform.translation.y += rt->velocity.y * sdt;
      if (!c->is_trigger) {
        resolve_tilemap_body(s, &s->app, n, c, rt, s->phys_material, false);
        if (substeps > 1 || c->ccd)
          resolve_body_vs_statics(s, scene, i, n, c, rt);
      }
    }
    if (rt->grounded && apply_ground_fric)
      rt->velocity.x *= fmaxf(0.0f, 1.0f - eff_fric * 0.25f);
  }

  /* 2. Katı collider çiftlerini deterministik sırada çöz. */
  for (int i = 0; i < s->physics_bank.count; ++i) {
    const StudioCollider *ca = &s->physics_bank.items[i];
    if (ca->shape == STUDIO_COLLIDER_NONE || ca->is_trigger)
      continue;
    MtEditorNode *na = studio_sim_find_node_by_id(scene, ca->node_id);
    if (!na || studio_sim_rule_target_removed(s, na->id))
      continue;
    for (int j = i + 1; j < s->physics_bank.count; ++j) {
      const StudioCollider *cb = &s->physics_bank.items[j];
      if (cb->shape == STUDIO_COLLIDER_NONE || cb->is_trigger)
        continue;
      if (ca->body_type != STUDIO_BODY_DYNAMIC &&
          cb->body_type != STUDIO_BODY_DYNAMIC)
        continue;
      if (!layers_match(ca, cb))
        continue;
      MtEditorNode *nb = studio_sim_find_node_by_id(scene, cb->node_id);
      if (!nb || studio_sim_rule_target_removed(s, nb->id))
        continue;
      MtHit2 hit = {0};
      if (!collide_pair(na, ca, nb, cb, &hit) || hit.depth <= 0.0f)
        continue;
      record_debug_contact(
          s,
          collider_contact_point(na, ca, collider_center(nb, cb), hit.normal),
          hit.normal, false);
      StudioPhysicsRuntime *ra = physics_rt_find(s, ca->node_id);
      StudioPhysicsRuntime *rb = physics_rt_find(s, cb->node_id);
      const bool a_dyn = ca->body_type == STUDIO_BODY_DYNAMIC && ra != NULL;
      const bool b_dyn = cb->body_type == STUDIO_BODY_DYNAMIC && rb != NULL;
      const float rest = fmaxf(ca->restitution, cb->restitution);
      const float fric = fmaxf(ca->friction, cb->friction);
      if (a_dyn && b_dyn) {
        const float half = hit.depth * 0.5f;
        na->transform.translation.x += hit.normal.x * half;
        na->transform.translation.y += hit.normal.y * half;
        nb->transform.translation.x -= hit.normal.x * half;
        nb->transform.translation.y -= hit.normal.y * half;
        ra->hit_last_step = true;
        rb->hit_last_step = true;
        const float rvx = ra->velocity.x - rb->velocity.x;
        const float rvy = ra->velocity.y - rb->velocity.y;
        const float vn = rvx * hit.normal.x + rvy * hit.normal.y;
        if (vn < 0.0f) {
          const float imp = -(1.0f + rest) * vn * 0.5f;
          ra->velocity.x += imp * hit.normal.x;
          ra->velocity.y += imp * hit.normal.y;
          rb->velocity.x -= imp * hit.normal.x;
          rb->velocity.y -= imp * hit.normal.y;
        }
        if (hit.normal.y > 0.5f)
          ra->grounded = true;
        if (hit.normal.y < -0.5f)
          rb->grounded = true;
      } else if (a_dyn) {
        na->transform.translation.x += hit.normal.x * hit.depth;
        na->transform.translation.y += hit.normal.y * hit.depth;
        ra->hit_last_step = true;
        const float vn =
            ra->velocity.x * hit.normal.x + ra->velocity.y * hit.normal.y;
        if (vn < 0.0f) {
          const float bounce = 1.0f + rest;
          ra->velocity.x -= bounce * vn * hit.normal.x;
          ra->velocity.y -= bounce * vn * hit.normal.y;
        }
        if (hit.normal.y > 0.5f) {
          ra->grounded = true;
          if (!(ca->char_mode == STUDIO_CHAR_PLATFORMER &&
                fabsf(move_axis.x) > 0.01f))
            ra->velocity.x *= fmaxf(0.0f, 1.0f - fric * 0.25f);
        }
      } else if (b_dyn) {
        nb->transform.translation.x -= hit.normal.x * hit.depth;
        nb->transform.translation.y -= hit.normal.y * hit.depth;
        rb->hit_last_step = true;
        const float nx = -hit.normal.x;
        const float ny = -hit.normal.y;
        const float vn = rb->velocity.x * nx + rb->velocity.y * ny;
        if (vn < 0.0f) {
          const float bounce = 1.0f + rest;
          rb->velocity.x -= bounce * vn * nx;
          rb->velocity.y -= bounce * vn * ny;
        }
        if (ny > 0.5f) {
          rb->grounded = true;
          if (!(cb->char_mode == STUDIO_CHAR_PLATFORMER &&
                fabsf(move_axis.x) > 0.01f))
            rb->velocity.x *= fmaxf(0.0f, 1.0f - fric * 0.25f);
        }
      }
    }
  }

  /* 3. Tetikleyici (trigger) örtüşmelerini canlı hata çizimi için kaydet. */
  for (int i = 0; i < s->physics_bank.count &&
                  s->debug_contact_count < STUDIO_DEBUG_CONTACTS_MAX;
       ++i) {
    const StudioCollider *ca = &s->physics_bank.items[i];
    if (ca->shape == STUDIO_COLLIDER_NONE)
      continue;
    MtEditorNode *na = studio_sim_find_node_by_id(scene, ca->node_id);
    if (!na || studio_sim_rule_target_removed(s, na->id))
      continue;
    for (int j = i + 1; j < s->physics_bank.count &&
                        s->debug_contact_count < STUDIO_DEBUG_CONTACTS_MAX;
         ++j) {
      const StudioCollider *cb = &s->physics_bank.items[j];
      if (cb->shape == STUDIO_COLLIDER_NONE ||
          (!ca->is_trigger && !cb->is_trigger))
        continue;
      if (!layers_match(ca, cb))
        continue;
      MtEditorNode *nb = studio_sim_find_node_by_id(scene, cb->node_id);
      if (!nb || studio_sim_rule_target_removed(s, nb->id))
        continue;
      MtHit2 hit = {0};
      if (!collide_pair(na, ca, nb, cb, &hit))
        continue;
      const MtVec2 ca_ctr = collider_center(na, ca);
      const MtVec2 cb_ctr = collider_center(nb, cb);
      const MtVec2 mid = {0.5f * (ca_ctr.x + cb_ctr.x),
                          0.5f * (ca_ctr.y + cb_ctr.y)};
      record_debug_contact(s, mid, hit.normal, true);
    }
  }
}

void studio_step_engine_systems(Studio *s, uint64_t step_ns) {
  const float dt = (float)((double)step_ns * 1e-9);
  if (dt <= 0.0f)
    return;
  /* Stage 11: 2D audio bus fades & listener sync. */
  s->audio_mixer.listener_pos = s->app.camera.position;
  studio_audio_mixer_step(&s->audio_mixer, dt);

  /* Stage 12: 2D camera follow, bounds, shake & pixel-perfect sync. */
  if (s->camera2d.follow_node_id != 0 || s->camera2d.shake_trauma > 0.0001f ||
      s->camera2d.use_bounds || s->camera2d.zone_count > 0) {
    MtVec2 target = s->camera2d.pos;
    bool has_target = false;
    if (s->camera2d.follow_node_id != 0) {
      const MtEditorNode *fn = studio_sim_find_node_by_id(
          &s->app.preview.runtime, s->camera2d.follow_node_id);
      if (fn) {
        target = fn->transform.translation;
        has_target = true;
      }
    }
    if (s->camera2d.zone_count > 0) {
      const MtVec2 view_world = {
          fmaxf(1.0f, (float)s->camera2d.base_width / 20.0f),
          fmaxf(1.0f, (float)s->camera2d.base_height / 20.0f)};
      studio_camera2d_step_clamped(&s->camera2d, target, has_target, dt,
                                   view_world);
    } else {
      studio_camera2d_step(&s->camera2d, target, has_target, dt);
    }
    s->app.camera.position =
        studio_camera2d_render_pos(&s->camera2d, s->app.camera.zoom);
  }

  /* Stage 14: 2D particle emitters (sync to bound node + step). */
  for (int i = 0; i < s->particle_bank.emitter_count; ++i) {
    StudioParticleEmitter *em = &s->particle_bank.emitters[i];
    if (em->node_id != 0) {
      const MtEditorNode *en =
          studio_sim_find_node_by_id(&s->app.preview.runtime, em->node_id);
      if (en)
        em->pos = en->transform.translation;
    }
  }
  studio_particles_step(&s->particle_bank, dt);

  /* Stage 15: Timers -> FSM triggers + audio cue. */
  int prev_fired[32] = {0};
  const int tcount = s->timer_bank.count < 32 ? s->timer_bank.count : 32;
  for (int i = 0; i < tcount; ++i)
    prev_fired[i] = s->timer_bank.items[i].fired_count;
  if (studio_timers_step(&s->timer_bank, dt) > 0) {
    for (int i = 0; i < tcount; ++i) {
      if (s->timer_bank.items[i].fired_count > prev_fired[i]) {
        for (int f = 0; f < s->fsm_bank.count; ++f) {
          if (studio_fsm_trigger(&s->fsm_bank, s->fsm_bank.items[f].node_id,
                                 s->timer_bank.items[i].name)) {
            (void)studio_play_spatial_cue(s, s->timer_bank.items[i].name,
                                          s->app.camera.position, false);
          }
        }
      }
    }
  }

  /* Stage 10: Bind score widgets dynamically during Play. */
  for (int i = 0; i < s->game_ui.count; ++i) {
    StudioUiWidget *w = &s->game_ui.items[i];
    if (SDL_strcmp(w->action, "bind:score") == 0) {
      w->value = SDL_clamp((float)s->app.preview_score, 0.0f,
                           w->max_value > 0.0f ? w->max_value : 100.0f);
      SDL_snprintf(w->text, sizeof w->text, "%s %lld",
                   studio_game_ui_resolve_text(&s->game_ui, "@menu.score"),
                   (long long)s->app.preview_score);
    }
  }

  /* Stage 16: A* navigation agent step. */
  if (s->nav_active && s->nav_agent_id && s->nav_target_id) {
    MtEditorNode *agent =
        studio_sim_find_node_by_id(&s->app.preview.runtime, s->nav_agent_id);
    const MtEditorNode *target =
        studio_sim_find_node_by_id(&s->app.preview.runtime, s->nav_target_id);
    if (agent && target) {
      const int hw = MT_EDITOR_TILE_COLS / 2;
      const int hh = MT_EDITOR_TILE_ROWS / 2;
      if ((s->nav_step_counter++ % 12U) == 0U ||
          s->nav_last_col_rev != s->tile_col_rev) {
        uint8_t blocked[MT_EDITOR_TILE_CELLS];
        for (int i = 0; i < MT_EDITOR_TILE_CELLS; ++i)
          blocked[i] = studio_nav_blocked(s, i) ? 1U : 0U;
        const StudioGridCell start = {
            SDL_clamp((int)floorf(agent->transform.translation.x) + hw, 0,
                      MT_EDITOR_TILE_COLS - 1),
            SDL_clamp((int)floorf(agent->transform.translation.y) + hh, 0,
                      MT_EDITOR_TILE_ROWS - 1)};
        const StudioGridCell goal = {
            SDL_clamp((int)floorf(target->transform.translation.x) + hw, 0,
                      MT_EDITOR_TILE_COLS - 1),
            SDL_clamp((int)floorf(target->transform.translation.y) + hh, 0,
                      MT_EDITOR_TILE_ROWS - 1)};
        s->nav_path_len = studio_nav2d_find_path(blocked, MT_EDITOR_TILE_COLS,
                                                 MT_EDITOR_TILE_ROWS, start,
                                                 goal, s->nav_path, 64);
        s->nav_last_col_rev = s->tile_col_rev;
      }
      if (s->nav_path_len > 1) {
        const MtVec2 wp = {(float)(s->nav_path[1].x - hw) + 0.5f,
                           (float)(s->nav_path[1].y - hh) + 0.5f};
        const float dx = wp.x - agent->transform.translation.x;
        const float dy = wp.y - agent->transform.translation.y;
        const float d = hypotf(dx, dy);
        if (d > 0.05f) {
          const float step = fminf(d, 2.2f * dt);
          agent->transform.translation.x += (dx / d) * step;
          agent->transform.translation.y += (dy / d) * step;
        }
      }
    }
  }

  /* Wave 4 (D4.2): Multi-agent AI/pathfinding bank step. */
  if (s->ai_bank.count > 0) {
    const bool ai_map_changed = (s->ai_last_col_rev != s->tile_col_rev);
    uint8_t blocked[MT_EDITOR_TILE_CELLS];
    for (int bi = 0; bi < MT_EDITOR_TILE_CELLS; ++bi)
      blocked[bi] = studio_nav_blocked(s, bi) ? 1U : 0U;
    const int hw = MT_EDITOR_TILE_COLS / 2;
    const int hh = MT_EDITOR_TILE_ROWS / 2;
    for (int k = 0; k < s->ai_bank.count && k < STUDIO_AI_AGENTS_MAX; ++k) {
      StudioAiAgent *ai = &s->ai_bank.items[k];
      MtEditorNode *agent =
          studio_sim_find_node_by_id(&s->app.preview.runtime, ai->node_id);
      if (!agent)
        continue;
      const MtEditorNode *target = NULL;
      if (ai->target_id != 0U) {
        target =
            studio_sim_find_node_by_id(&s->app.preview.runtime, ai->target_id);
      } else {
        for (size_t ni = 0; ni < s->app.preview.runtime.count; ++ni) {
          if (s->app.preview.runtime.nodes[ni].id != ai->node_id) {
            target = &s->app.preview.runtime.nodes[ni];
            break;
          }
        }
      }
      const float spd =
          (isfinite(ai->speed) && ai->speed > 0.0f) ? ai->speed : 2.2f;
      MtVec2 cur = agent->transform.translation;
      if (ai->mode == STUDIO_AI_CHASE && target) {
        const float dx_t = target->transform.translation.x - cur.x;
        const float dy_t = target->transform.translation.y - cur.y;
        const float dist_t = hypotf(dx_t, dy_t);
        if (ai->aggro_radius <= 0.0f || dist_t <= ai->aggro_radius) {
          if ((ai->replan_tick++ % 12U) == 0U || ai_map_changed) {
            const StudioGridCell start = {
                SDL_clamp((int)floorf(cur.x) + hw, 0, MT_EDITOR_TILE_COLS - 1),
                SDL_clamp((int)floorf(cur.y) + hh, 0, MT_EDITOR_TILE_ROWS - 1)};
            const StudioGridCell goal = {
                SDL_clamp((int)floorf(target->transform.translation.x) + hw, 0,
                          MT_EDITOR_TILE_COLS - 1),
                SDL_clamp((int)floorf(target->transform.translation.y) + hh, 0,
                          MT_EDITOR_TILE_ROWS - 1)};
            ai->path_len = studio_nav2d_find_path(blocked, MT_EDITOR_TILE_COLS,
                                                  MT_EDITOR_TILE_ROWS, start,
                                                  goal, ai->path, 64);
          }
          MtVec2 wp = target->transform.translation;
          if (ai->path_len > 1) {
            wp = (MtVec2){(float)(ai->path[1].x - hw) + 0.5f,
                          (float)(ai->path[1].y - hh) + 0.5f};
          }
          const float wx = wp.x - cur.x;
          const float wy = wp.y - cur.y;
          const float wd = hypotf(wx, wy);
          if (wd > 0.05f) {
            const float step = fminf(wd, spd * dt);
            const MtVec2 nx = {cur.x + (wx / wd) * step, cur.y};
            if (!studio_collides_solid(&s->app, nx, agent->transform.scale))
              cur.x = nx.x;
            const MtVec2 ny = {cur.x, cur.y + (wy / wd) * step};
            if (!studio_collides_solid(&s->app, ny, agent->transform.scale))
              cur.y = ny.y;
            agent->transform.translation = cur;
          }
        }
      } else if (ai->mode == STUDIO_AI_PATROL) {
        MtVec2 goal = ai->patrol_to_b ? ai->patrol_b : ai->patrol_a;
        float gx = goal.x - cur.x;
        float gy = goal.y - cur.y;
        float gd = hypotf(gx, gy);
        if (gd < 0.35f) {
          ai->patrol_to_b = !ai->patrol_to_b;
          goal = ai->patrol_to_b ? ai->patrol_b : ai->patrol_a;
          gx = goal.x - cur.x;
          gy = goal.y - cur.y;
          gd = hypotf(gx, gy);
        }
        if (gd > 0.02f) {
          const float step = fminf(gd, spd * dt);
          const MtVec2 nx = {cur.x + (gx / gd) * step, cur.y};
          if (!studio_collides_solid(&s->app, nx, agent->transform.scale))
            cur.x = nx.x;
          const MtVec2 ny = {cur.x, cur.y + (gy / gd) * step};
          if (!studio_collides_solid(&s->app, ny, agent->transform.scale))
            cur.y = ny.y;
          agent->transform.translation = cur;
        }
      } else if (ai->mode == STUDIO_AI_FLEE && target) {
        const float fx = cur.x - target->transform.translation.x;
        const float fy = cur.y - target->transform.translation.y;
        const float fd = hypotf(fx, fy);
        if (ai->aggro_radius <= 0.0f || fd <= ai->aggro_radius) {
          const float ux = fd < 1e-4f ? 1.0f : (fx / fd);
          const float uy = fd < 1e-4f ? 0.0f : (fy / fd);
          const float step = spd * dt;
          const MtVec2 nx = {cur.x + ux * step, cur.y};
          if (!studio_collides_solid(&s->app, nx, agent->transform.scale))
            cur.x = nx.x;
          const MtVec2 ny = {cur.x, cur.y + uy * step};
          if (!studio_collides_solid(&s->app, ny, agent->transform.scale))
            cur.y = ny.y;
          agent->transform.translation = cur;
        }
      }
    }
    s->ai_last_col_rev = s->tile_col_rev;
  }

  /* Stage 16: 2D skeleton forward kinematics solve. */
  if (s->skeleton.count > 0 && s->app.preview.runtime.count > 0) {
    const MtEditorNode *root =
        s->app.selected < s->app.preview.runtime.count
            ? &s->app.preview.runtime.nodes[s->app.selected]
            : &s->app.preview.runtime.nodes[0];
    studio_skeleton2d_solve_fk(&s->skeleton, root->transform.translation,
                               root->transform.radians);
  }

  /* Stage 17: Unified hot-reload poll (C23 + .mtvm) & script step. */
  const bool poll_due = (s->hot_poll_counter++ % 30U) == 0U;
  if (s->hot_watch_enabled && poll_due) {
    if (s->script_vm.loaded && studio_vm_poll_reload(&s->script_vm))
      studio_status(s, "VM script hot-reloaded live.");
    if (s->has_project && s->project_dir[0] && s->hot_module.loaded) {
      StudioC23Paths paths;
      if (studio_c23_project_paths(s->project_dir, &paths)) {
        bool src_changed = false;
        if (mt_hotreload_check(paths.script, &s->c23_src_stamp, &src_changed) ==
                MT_SUCCESS &&
            src_changed) {
          (void)studio_c23_build_and_reload_project(s);
        }
      }
    }
  }
  if (s->hot_module.loaded) {
    studio_sdk2d_bind_host(s);
    if (poll_due && studio_hot_module_needs_reload(&s->hot_module)) {
      const bool ok = studio_hot_module_load_so(
          &s->hot_module, s->hot_module.module_path, &s->sdk2d_host);
      studio_status(s, ok ? "C23 module hot-reloaded live."
                          : "C23 reload failed. Previous module kept.");
    }
    if (s->hot_module.api.on_step)
      s->hot_module.api.on_step(&s->sdk2d_host, dt);
  }
  if (s->script_vm.loaded) {
    int64_t iv[8] = {0};
    iv[0] = s->app.preview_score;
    if (s->app.preview.runtime.count > 0) {
      const size_t ni =
          s->app.selected < s->app.preview.runtime.count ? s->app.selected : 0U;
      const MtVec2 pos = s->app.preview.runtime.nodes[ni].transform.translation;
      iv[1] = (int64_t)llroundf(pos.x * 1000.0f);
      iv[2] = (int64_t)llroundf(pos.y * 1000.0f);
    }
    iv[3] = (int64_t)s->hot_poll_counter;
    for (int vi = 0; vi < s->rule_vars.count; ++vi) {
      if (SDL_strcmp(s->rule_vars.items[vi].name, "keys") == 0) {
        iv[6] = s->rule_vars.items[vi].value;
        break;
      }
    }
    if (studio_vm_exec(&s->script_vm, iv, 256) == MT_SUCCESS) {
      int64_t delta = s->script_vm.last_result.vars[7];
      if (delta > 1000)
        delta = 1000;
      if (delta < -1000)
        delta = -1000;
      if (delta != 0) {
        int64_t next_score = s->app.preview_score + delta;
        if (next_score < 0)
          next_score = 0;
        s->app.preview_score = next_score;
      }
    }
  }
}
