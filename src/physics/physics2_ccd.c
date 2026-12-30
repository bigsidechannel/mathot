#include <math.h>
#include <mathot/physics2.h>

static bool valid_vec2(MtVec2 v) { return isfinite(v.x) && isfinite(v.y); }

static bool valid_aabb2(MtAabb2 box) {
  return valid_vec2(box.min) && valid_vec2(box.max) && box.min.x <= box.max.x &&
         box.min.y <= box.max.y;
}

bool mt_layers_match(MtLayerPair pair) {
  return ((pair.a.layer & pair.b.mask) != 0U) &&
         ((pair.b.layer & pair.a.mask) != 0U);
}

MtResult mt_trigger2_init(MtAabb2 bounds, MtLayerFilter filter,
                          MtTriggerZone2 *out) {
  if (!out || !valid_aabb2(bounds)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  *out = (MtTriggerZone2){
      .bounds = bounds,
      .filter = filter,
      .inside = false,
  };
  return MT_SUCCESS;
}

MtResult mt_trigger2_update(MtTriggerZone2 *zone, MtTriggerProbe2 probe,
                            MtTriggerState *out_state) {
  if (!zone || !out_state || !valid_aabb2(zone->bounds) ||
      !valid_aabb2(probe.actor_bounds)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  bool overlapping = false;
  if (mt_layers_match((MtLayerPair){zone->filter, probe.actor_filter})) {
    MtHit2 hit = {0};
    const MtResult res =
        mt_collide_aabb2(zone->bounds, probe.actor_bounds, &hit);
    if (res != MT_SUCCESS) {
      return res;
    }
    overlapping = hit.hit;
  }
  if (overlapping) {
    *out_state = zone->inside ? MT_TRIGGER_STAY : MT_TRIGGER_ENTER;
  } else {
    *out_state = zone->inside ? MT_TRIGGER_EXIT : MT_TRIGGER_NONE;
  }
  zone->inside = overlapping;
  return MT_SUCCESS;
}

MtResult mt_collide_circle_segment2(MtCircle2 circle, MtSegment2 segment,
                                    MtHit2 *out) {
  if (!out || !valid_vec2(circle.center) || !isfinite(circle.radius) ||
      circle.radius < 0.0F || !valid_vec2(segment.start) ||
      !valid_vec2(segment.end)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const float abx = segment.end.x - segment.start.x;
  const float aby = segment.end.y - segment.start.y;
  const float ab_len2 = (abx * abx) + (aby * aby);

  float t = 0.0F;
  if (ab_len2 > 1e-12F) {
    const float acx = circle.center.x - segment.start.x;
    const float acy = circle.center.y - segment.start.y;
    t = ((acx * abx) + (acy * aby)) / ab_len2;
    if (t < 0.0F) {
      t = 0.0F;
    } else if (t > 1.0F) {
      t = 1.0F;
    }
  }
  const MtVec2 closest = {
      segment.start.x + (abx * t),
      segment.start.y + (aby * t),
  };
  const float dx = circle.center.x - closest.x;
  const float dy = circle.center.y - closest.y;
  const float dist2 = (dx * dx) + (dy * dy);
  const float r = circle.radius;
  const float r2 = r * r;
  const float eps = 1e-5F;

  if (dist2 > (r2 + eps)) {
    *out = (MtHit2){
        .hit = false, .touching = false, .normal = {0.0F, 0.0F}, .depth = 0.0F};
    return MT_SUCCESS;
  }

  const float dist = sqrtf(dist2);
  MtVec2 normal = {0.0F, 1.0F};
  if (dist > 1e-6F) {
    normal = (MtVec2){dx / dist, dy / dist};
  } else if (ab_len2 > 1e-12F) {
    const float ab_len = sqrtf(ab_len2);
    normal = (MtVec2){-aby / ab_len, abx / ab_len};
  }

  float depth = r - dist;
  bool touching = false;
  if (depth <= eps) {
    depth = 0.0F;
    touching = true;
  }
  *out = (MtHit2){
      .hit = true,
      .touching = touching,
      .normal = normal,
      .depth = depth,
  };
  return MT_SUCCESS;
}

static bool sweep_ray_aabb(MtVec2 origin, MtVec2 delta, float dir_len,
                           MtAabb2 box, float *out_dist, MtVec2 *out_normal) {
  const MtVec2 d = {delta.x / dir_len, delta.y / dir_len};
  float tmin = 0.0F;
  float tmax = dir_len;
  MtVec2 normal = {0.0F, 0.0F};
  const float orig[2] = {origin.x, origin.y};
  const float dir[2] = {d.x, d.y};
  const float bmin[2] = {box.min.x, box.min.y};
  const float bmax[2] = {box.max.x, box.max.y};
  for (int axis = 0; axis < 2; ++axis) {
    if (fabsf(dir[axis]) < 1e-8F) {
      if (orig[axis] < bmin[axis] || orig[axis] > bmax[axis])
        return false;
    } else {
      const float inv = 1.0F / dir[axis];
      float t1 = (bmin[axis] - orig[axis]) * inv;
      float t2 = (bmax[axis] - orig[axis]) * inv;
      float sign = -1.0F;
      if (t1 > t2) {
        const float tmp = t1;
        t1 = t2;
        t2 = tmp;
        sign = 1.0F;
      }
      if (t1 > tmin) {
        tmin = t1;
        normal = axis == 0 ? (MtVec2){sign, 0.0F} : (MtVec2){0.0F, sign};
      }
      if (t2 < tmax)
        tmax = t2;
      if (tmin > tmax)
        return false;
    }
  }
  *out_dist = tmin;
  *out_normal = normal;
  return true;
}

MtResult mt_sweep_aabb2(MtAabb2 moving, MtVec2 delta, MtAabb2 target,
                        MtSweepHit2 *out) {
  if (!out || !valid_aabb2(moving) || !valid_aabb2(target) ||
      !valid_vec2(delta)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const MtVec2 half = {(moving.max.x - moving.min.x) * 0.5F,
                       (moving.max.y - moving.min.y) * 0.5F};
  const MtVec2 center = {(moving.min.x + moving.max.x) * 0.5F,
                         (moving.min.y + moving.max.y) * 0.5F};
  const MtAabb2 expanded = {
      .min = {target.min.x - half.x, target.min.y - half.y},
      .max = {target.max.x + half.x, target.max.y + half.y},
  };
  if (!valid_vec2(half) || !valid_vec2(center) || !valid_aabb2(expanded)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const float dlen = hypotf(delta.x, delta.y);
  if (!isfinite(dlen)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (dlen <= 1e-8F) {
    MtHit2 overlap = {0};
    const MtResult r = mt_collide_aabb2(moving, target, &overlap);
    if (r != MT_SUCCESS)
      return r;
    *out = (MtSweepHit2){
        .hit = overlap.hit, .toi = 0.0F, .normal = overlap.normal};
    return MT_SUCCESS;
  }
  float hit_dist = 0.0F;
  MtVec2 hit_normal = {0.0F, 0.0F};
  if (!sweep_ray_aabb(center, delta, dlen, expanded, &hit_dist, &hit_normal)) {
    *out = (MtSweepHit2){0};
    return MT_SUCCESS;
  }
  if (hit_dist == 0.0F && hit_normal.x == 0.0F && hit_normal.y == 0.0F) {
    MtHit2 overlap = {0};
    const MtResult r = mt_collide_aabb2(moving, target, &overlap);
    if (r != MT_SUCCESS)
      return r;
    hit_normal = overlap.normal;
  }
  float toi = hit_dist / dlen;
  if (toi < 0.0F)
    toi = 0.0F;
  if (toi > 1.0F)
    toi = 1.0F;
  *out = (MtSweepHit2){.hit = true, .toi = toi, .normal = hit_normal};
  return MT_SUCCESS;
}

MtResult mt_body2_step_ccd(MtBody2 *body, uint64_t step_ns,
                           const MtAabb2 *obstacles, size_t obstacle_count,
                           bool *out_collided) {
  if (!body || step_ns == 0 || (obstacle_count > 0 && !obstacles) ||
      !valid_vec2(body->position) || !valid_vec2(body->velocity) ||
      !valid_vec2(body->acceleration) || !valid_vec2(body->half_extents) ||
      body->half_extents.x < 0.0F || body->half_extents.y < 0.0F) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const float dt = (float)((double)step_ns * 1e-9);
  MtBody2 next = *body;
  next.velocity.x += next.acceleration.x * dt;
  next.velocity.y += next.acceleration.y * dt;
  if (!valid_vec2(next.velocity)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }

  float remaining = 1.0F;
  bool collided = false;
  for (int iter = 0; iter < 3 && remaining > 1e-5F; ++iter) {
    const MtVec2 delta = {next.velocity.x * dt * remaining,
                          next.velocity.y * dt * remaining};
    const MtAabb2 cur = {
        .min = {next.position.x - next.half_extents.x,
                next.position.y - next.half_extents.y},
        .max = {next.position.x + next.half_extents.x,
                next.position.y + next.half_extents.y},
    };
    if (!valid_vec2(delta) || !valid_aabb2(cur)) {
      return MT_ERROR_INVALID_ARGUMENT;
    }
    float best_toi = 1.0F;
    MtVec2 best_normal = {0.0F, 0.0F};
    bool hit_any = false;
    for (size_t i = 0; i < obstacle_count; ++i) {
      MtSweepHit2 sh = {0};
      const MtResult r = mt_sweep_aabb2(cur, delta, obstacles[i], &sh);
      if (r != MT_SUCCESS)
        return r;
      if (sh.hit && sh.toi < best_toi) {
        best_toi = sh.toi;
        best_normal = sh.normal;
        hit_any = true;
      }
    }
    if (!hit_any) {
      next.position.x += delta.x;
      next.position.y += delta.y;
      if (!valid_vec2(next.position))
        return MT_ERROR_INVALID_ARGUMENT;
      break;
    }
    collided = true;
    const float safe_toi = best_toi > 1e-4F ? (best_toi - 1e-4F) : 0.0F;
    next.position.x += delta.x * safe_toi;
    next.position.y += delta.y * safe_toi;
    /* Slide along the remaining tangent velocity. */
    const float vn =
        next.velocity.x * best_normal.x + next.velocity.y * best_normal.y;
    if (vn < 0.0F) {
      next.velocity.x -= vn * best_normal.x;
      next.velocity.y -= vn * best_normal.y;
    }
    if (!valid_vec2(next.position) || !valid_vec2(next.velocity)) {
      return MT_ERROR_INVALID_ARGUMENT;
    }
    remaining *= (1.0F - best_toi);
  }
  *body = next;
  if (out_collided)
    *out_collided = collided;
  return MT_SUCCESS;
}

typedef struct {
  float min;
  float max;
} PolySpan;

static PolySpan poly_project(const MtPoly2 *p, MtVec2 axis) {
  float mn = p->verts[0].x * axis.x + p->verts[0].y * axis.y;
  float mx = mn;
  for (size_t i = 1; i < p->count; ++i) {
    const float d = p->verts[i].x * axis.x + p->verts[i].y * axis.y;
    if (d < mn)
      mn = d;
    if (d > mx)
      mx = d;
  }
  return (PolySpan){.min = mn, .max = mx};
}

static MtVec2 poly_centroid(const MtPoly2 *p) {
  MtVec2 c = {0.0F, 0.0F};
  for (size_t i = 0; i < p->count; ++i) {
    c.x += p->verts[i].x;
    c.y += p->verts[i].y;
  }
  c.x /= (float)p->count;
  c.y /= (float)p->count;
  return c;
}

MtResult mt_collide_poly2(const MtPoly2 *a, const MtPoly2 *b, MtHit2 *out) {
  if (!a || !b || !out || a->count < 3 || a->count > MT_POLY2_MAX_VERTS ||
      b->count < 3 || b->count > MT_POLY2_MAX_VERTS) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  for (size_t i = 0; i < a->count; ++i) {
    if (!valid_vec2(a->verts[i]))
      return MT_ERROR_INVALID_ARGUMENT;
  }
  for (size_t i = 0; i < b->count; ++i) {
    if (!valid_vec2(b->verts[i]))
      return MT_ERROR_INVALID_ARGUMENT;
  }

  float min_overlap = 1e30F;
  MtVec2 best_axis = {0.0F, 1.0F};
  bool tested_axis = false;
  const MtPoly2 *polys[2] = {a, b};
  for (int pi = 0; pi < 2; ++pi) {
    const MtPoly2 *p = polys[pi];
    for (size_t i = 0; i < p->count; ++i) {
      const MtVec2 p0 = p->verts[i];
      const MtVec2 p1 = p->verts[(i + 1) % p->count];
      const float ex = p1.x - p0.x;
      const float ey = p1.y - p0.y;
      const float len = hypotf(ex, ey);
      if (!isfinite(len) || len <= 1e-7F)
        continue;
      tested_axis = true;
      const MtVec2 axis = {-ey / len, ex / len};
      const PolySpan sa = poly_project(a, axis);
      const PolySpan sb = poly_project(b, axis);
      if (!isfinite(sa.min) || !isfinite(sa.max) || !isfinite(sb.min) ||
          !isfinite(sb.max)) {
        return MT_ERROR_INVALID_ARGUMENT;
      }
      const float overlap = (sa.max < sb.max ? sa.max : sb.max) -
                            (sa.min > sb.min ? sa.min : sb.min);
      if (overlap < -1e-5F) {
        *out = (MtHit2){0};
        return MT_SUCCESS;
      }
      if (overlap < min_overlap) {
        min_overlap = overlap;
        best_axis = axis;
      }
    }
  }
  if (!tested_axis) {
    return MT_ERROR_INVALID_ARGUMENT;
  }

  const MtVec2 ca = poly_centroid(a);
  const MtVec2 cb = poly_centroid(b);
  const MtVec2 ab = {ca.x - cb.x, ca.y - cb.y};
  if (ab.x * best_axis.x + ab.y * best_axis.y < 0.0F) {
    best_axis.x = -best_axis.x;
    best_axis.y = -best_axis.y;
  }
  const bool touching = min_overlap <= 1e-5F;
  *out = (MtHit2){
      .hit = true,
      .touching = touching,
      .normal = best_axis,
      .depth = touching ? 0.0F : min_overlap,
  };
  return MT_SUCCESS;
}

MtResult mt_body2_constrain_spring(MtBody2 *a, MtBody2 *b, float rest_length,
                                   float stiffness, float damping,
                                   float dt_sec) {
  if (!a || !b || a == b || !valid_vec2(a->position) ||
      !valid_vec2(a->velocity) || !valid_vec2(b->position) ||
      !valid_vec2(b->velocity) || !isfinite(rest_length) ||
      rest_length < 0.0F || !isfinite(stiffness) || stiffness < 0.0F ||
      !isfinite(damping) || damping < 0.0F || !isfinite(dt_sec) ||
      dt_sec < 0.0F) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const float dx = b->position.x - a->position.x;
  const float dy = b->position.y - a->position.y;
  const float dist = hypotf(dx, dy);
  if (!isfinite(dist)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (dist <= 1e-6F) {
    return MT_SUCCESS;
  }
  const MtVec2 dir = {dx / dist, dy / dist};
  const float stretch = dist - rest_length;
  const float rel_v = (b->velocity.x - a->velocity.x) * dir.x +
                      (b->velocity.y - a->velocity.y) * dir.y;
  const float force = stiffness * stretch + damping * rel_v;
  const float impulse = force * dt_sec * 0.5F;
  if (!isfinite(impulse)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const MtVec2 va = {a->velocity.x + dir.x * impulse,
                     a->velocity.y + dir.y * impulse};
  const MtVec2 vb = {b->velocity.x - dir.x * impulse,
                     b->velocity.y - dir.y * impulse};
  if (!valid_vec2(va) || !valid_vec2(vb)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  a->velocity = va;
  b->velocity = vb;
  return MT_SUCCESS;
}

MtResult mt_body2_resolve_oneway(MtBody2 *body, MtAabb2 platform,
                                 float prev_bottom_y) {
  if (!body || !valid_vec2(body->position) || !valid_vec2(body->velocity) ||
      !valid_vec2(body->half_extents) || body->half_extents.x < 0.0F ||
      body->half_extents.y < 0.0F || !valid_aabb2(platform) ||
      !isfinite(prev_bottom_y)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const float left = body->position.x - body->half_extents.x;
  const float right = body->position.x + body->half_extents.x;
  if (right <= platform.min.x || left >= platform.max.x) {
    return MT_SUCCESS;
  }
  const float cur_bottom = body->position.y - body->half_extents.y;
  if (body->velocity.y <= 0.0F && prev_bottom_y >= platform.max.y - 1e-3F &&
      cur_bottom <= platform.max.y) {
    body->position.y = platform.max.y + body->half_extents.y;
    body->velocity.y = 0.0F;
  }
  return MT_SUCCESS;
}
