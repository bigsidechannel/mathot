#include <mathot/physics2.h>
#include <float.h>
#include <math.h>

static bool vec2_finite(MtVec2 v) { return isfinite(v.x) && isfinite(v.y); }

static bool aabb_valid(MtAabb2 box) {
  return vec2_finite(box.min) && vec2_finite(box.max) &&
         box.min.x <= box.max.x && box.min.y <= box.max.y;
}

static bool circle_valid(MtCircle2 circle) {
  return vec2_finite(circle.center) && isfinite(circle.radius) &&
         circle.radius >= 0.0f;
}

static bool body_valid(const MtBody2 *body) {
  return body != NULL && vec2_finite(body->position) &&
         vec2_finite(body->velocity) && vec2_finite(body->acceleration) &&
         vec2_finite(body->half_extents) && body->half_extents.x >= 0.0f &&
         body->half_extents.y >= 0.0f;
}

static bool obstacles_valid(const MtAabb2 *obstacles, size_t count) {
  if (count > 0 && obstacles == NULL) {
    return false;
  }
  for (size_t i = 0; i < count; ++i) {
    if (!aabb_valid(obstacles[i])) {
      return false;
    }
  }
  return true;
}

MtResult mt_collide_aabb2(MtAabb2 a, MtAabb2 b, MtHit2 *out) {
  if (out == NULL || !aabb_valid(a) || !aabb_valid(b)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const double ox_right = (double)a.max.x - (double)b.min.x;
  const double ox_left = (double)b.max.x - (double)a.min.x;
  const double oy_top = (double)a.max.y - (double)b.min.y;
  const double oy_bottom = (double)b.max.y - (double)a.min.y;
  if (ox_right < 0.0 || ox_left < 0.0 || oy_top < 0.0 || oy_bottom < 0.0) {
    *out = (MtHit2){0};
    return MT_SUCCESS;
  }
  const double overlap_x = ox_right < ox_left ? ox_right : ox_left;
  const double overlap_y = oy_top < oy_bottom ? oy_top : oy_bottom;
  if (!isfinite(overlap_x) || !isfinite(overlap_y)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const double acx = 0.5 * ((double)a.min.x + (double)a.max.x);
  const double bcx = 0.5 * ((double)b.min.x + (double)b.max.x);
  const double acy = 0.5 * ((double)a.min.y + (double)a.max.y);
  const double bcy = 0.5 * ((double)b.min.y + (double)b.max.y);

  MtHit2 result = {.hit = true};
  if (overlap_x <= overlap_y) {
    result.depth = (float)overlap_x;
    result.touching = overlap_x == 0.0;
    result.normal = (MtVec2){acx < bcx ? -1.0f : 1.0f, 0.0f};
  } else {
    result.depth = (float)overlap_y;
    result.touching = overlap_y == 0.0;
    result.normal = (MtVec2){0.0f, acy < bcy ? -1.0f : 1.0f};
  }
  *out = result;
  return MT_SUCCESS;
}

MtResult mt_collide_circle2(MtCircle2 a, MtCircle2 b, MtHit2 *out) {
  if (out == NULL || !circle_valid(a) || !circle_valid(b)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const double dx = (double)a.center.x - (double)b.center.x;
  const double dy = (double)a.center.y - (double)b.center.y;
  const double r_sum = (double)a.radius + (double)b.radius;
  const double dist = hypot(dx, dy);
  if (!isfinite(dist) || !isfinite(r_sum)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (dist > r_sum) {
    *out = (MtHit2){0};
    return MT_SUCCESS;
  }
  MtHit2 result = {.hit = true};
  if (dist == r_sum) {
    result.touching = true;
    result.depth = 0.0f;
  } else {
    result.touching = false;
    result.depth = (float)(r_sum - dist);
  }
  if (dist > 0.0) {
    result.normal = (MtVec2){(float)(dx / dist), (float)(dy / dist)};
  } else {
    result.normal = (MtVec2){1.0f, 0.0f};
  }
  *out = result;
  return MT_SUCCESS;
}

MtResult mt_collide_aabb2_circle2(MtAabb2 box, MtCircle2 circle, MtHit2 *out) {
  if (out == NULL || !aabb_valid(box) || !circle_valid(circle)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const double cx = (double)circle.center.x;
  const double cy = (double)circle.center.y;
  double closest_x = cx;
  if (closest_x < (double)box.min.x) {
    closest_x = (double)box.min.x;
  } else if (closest_x > (double)box.max.x) {
    closest_x = (double)box.max.x;
  }
  double closest_y = cy;
  if (closest_y < (double)box.min.y) {
    closest_y = (double)box.min.y;
  } else if (closest_y > (double)box.max.y) {
    closest_y = (double)box.max.y;
  }

  /* Vektör daireden kutuya: kutuyu daireden ayıran yön. */
  const double dx = closest_x - cx;
  const double dy = closest_y - cy;
  const double dist = hypot(dx, dy);
  const double r = (double)circle.radius;
  if (!isfinite(dist)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (dist > r) {
    *out = (MtHit2){0};
    return MT_SUCCESS;
  }
  if (dist > 0.0) {
    *out = (MtHit2){
        .hit = true,
        .touching = dist == r,
        .normal = {(float)(dx / dist), (float)(dy / dist)},
        .depth = dist == r ? 0.0f : (float)(r - dist),
    };
    return MT_SUCCESS;
  }

  /* Daire merkezi kutunun içinde veya sınırında. */
  const double d_left = cx - (double)box.min.x;
  const double d_right = (double)box.max.x - cx;
  const double d_bottom = cy - (double)box.min.y;
  const double d_top = (double)box.max.y - cy;

  double min_edge = d_left;
  MtVec2 normal = {1.0f, 0.0f};
  if (d_right < min_edge) {
    min_edge = d_right;
    normal = (MtVec2){-1.0f, 0.0f};
  }
  if (d_bottom < min_edge) {
    min_edge = d_bottom;
    normal = (MtVec2){0.0f, 1.0f};
  }
  if (d_top < min_edge) {
    min_edge = d_top;
    normal = (MtVec2){0.0f, -1.0f};
  }
  const double depth = min_edge + r;
  *out = (MtHit2){
      .hit = true,
      .touching = depth == 0.0,
      .normal = normal,
      .depth = (float)depth,
  };
  return MT_SUCCESS;
}

MtResult mt_stepper2_init(uint64_t fixed_step_ns, MtStepper2 *out) {
  if (fixed_step_ns == 0 || out == NULL) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  *out = (MtStepper2){
      .fixed_step_ns = fixed_step_ns,
      .accumulator_ns = 0,
      .step_count = 0,
  };
  return MT_SUCCESS;
}

static MtAabb2 body_aabb(const MtBody2 *body) {
  return (MtAabb2){
      .min = {body->position.x - body->half_extents.x,
              body->position.y - body->half_extents.y},
      .max = {body->position.x + body->half_extents.x,
              body->position.y + body->half_extents.y},
  };
}

static MtResult body_step_validated(MtBody2 *body, uint64_t step_ns,
                                    const MtAabb2 *obstacles,
                                    size_t obstacle_count, bool *out_collided) {
  const double dt = (double)step_ns * 1e-9;
  MtBody2 next = *body;
  next.velocity.x =
      (float)((double)next.velocity.x + (double)next.acceleration.x * dt);
  next.velocity.y =
      (float)((double)next.velocity.y + (double)next.acceleration.y * dt);
  next.position.x =
      (float)((double)next.position.x + (double)next.velocity.x * dt);
  next.position.y =
      (float)((double)next.position.y + (double)next.velocity.y * dt);
  if (!body_valid(&next)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }

  bool collided = false;
  MtAabb2 box = body_aabb(&next);
  if (obstacle_count > 0 && !aabb_valid(box)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  for (size_t i = 0; i < obstacle_count; ++i) {
    const MtAabb2 obs = obstacles[i];
    if (box.max.x < obs.min.x || box.min.x > obs.max.x ||
        box.max.y < obs.min.y || box.min.y > obs.max.y) {
      continue;
    }
    MtHit2 hit = {0};
    const MtResult res = mt_collide_aabb2(box, obs, &hit);
    if (res != MT_SUCCESS) {
      return res;
    }
    if (hit.hit && !hit.touching) {
      collided = true;
      next.position.x += hit.normal.x * hit.depth;
      next.position.y += hit.normal.y * hit.depth;
      const float vn =
          next.velocity.x * hit.normal.x + next.velocity.y * hit.normal.y;
      if (vn < 0.0f) {
        next.velocity.x -= vn * hit.normal.x;
        next.velocity.y -= vn * hit.normal.y;
      }
      if (!body_valid(&next)) {
        return MT_ERROR_INVALID_ARGUMENT;
      }
      box = body_aabb(&next);
      if (!aabb_valid(box)) {
        return MT_ERROR_INVALID_ARGUMENT;
      }
    }
  }

  *body = next;
  if (out_collided != NULL) {
    *out_collided = collided;
  }
  return MT_SUCCESS;
}

MtResult mt_body2_step(MtBody2 *body, uint64_t step_ns,
                       const MtAabb2 *obstacles, size_t obstacle_count,
                       bool *out_collided) {
  if (!body_valid(body) || step_ns == 0 ||
      !obstacles_valid(obstacles, obstacle_count)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  return body_step_validated(body, step_ns, obstacles, obstacle_count,
                             out_collided);
}

MtResult mt_body2_advance(MtStepper2 *stepper, uint64_t delta_ns, MtBody2 *body,
                          const MtAabb2 *obstacles, size_t obstacle_count,
                          size_t *out_steps, bool *out_collided) {
  if (stepper == NULL || stepper->fixed_step_ns == 0 ||
      stepper->accumulator_ns >= stepper->fixed_step_ns || !body_valid(body) ||
      !obstacles_valid(obstacles, obstacle_count)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (UINT64_MAX - stepper->accumulator_ns < delta_ns) {
    return MT_ERROR_INVALID_ARGUMENT;
  }

  MtStepper2 next_stepper = *stepper;
  MtBody2 next_body = *body;
  next_stepper.accumulator_ns += delta_ns;
  size_t steps = 0;
  bool any_collision = false;
  while (next_stepper.accumulator_ns >= next_stepper.fixed_step_ns) {
    if (next_stepper.step_count == UINT64_MAX) {
      return MT_ERROR_INVALID_ARGUMENT;
    }
    bool step_collided = false;
    const MtResult res =
        body_step_validated(&next_body, next_stepper.fixed_step_ns, obstacles,
                            obstacle_count, &step_collided);
    if (res != MT_SUCCESS) {
      return res;
    }
    any_collision = any_collision || step_collided;
    next_stepper.accumulator_ns -= next_stepper.fixed_step_ns;
    ++next_stepper.step_count;
    ++steps;
  }

  *stepper = next_stepper;
  *body = next_body;
  if (out_steps != NULL) {
    *out_steps = steps;
  }
  if (out_collided != NULL) {
    *out_collided = any_collision;
  }
  return MT_SUCCESS;
}

MtResult mt_body2_resolve_platform(MtBody2 *body, MtAabb2 platform,
                                   float speed_x, float friction) {
  if (!body_valid(body) || !aabb_valid(platform) ||
      platform.min.x >= platform.max.x || platform.min.y >= platform.max.y ||
      !isfinite(speed_x) || !isfinite(friction) || friction < 0) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const MtAabb2 box = body_aabb(body);
  if (!aabb_valid(box)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (body->velocity.y > 0 || body->position.y < platform.max.y ||
      box.min.y > platform.max.y || box.min.y < platform.min.y ||
      fmaxf(box.min.x, platform.min.x) >= fminf(box.max.x, platform.max.x)) {
    return MT_SUCCESS;
  }
  const double y = (double)platform.max.y + body->half_extents.y;
  if (y > FLT_MAX) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const double limit = -(double)body->velocity.y * friction;
  const double slip = (double)speed_x - body->velocity.x;
  MtBody2 next = *body;
  next.position.y = (float)y;
  next.velocity.y = 0;
  next.velocity.x = fabs(slip) <= limit
                        ? speed_x
                        : (float)(body->velocity.x + copysign(limit, slip));
  if (!aabb_valid(body_aabb(&next))) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  *body = next;
  return MT_SUCCESS;
}

MtResult mt_body2_constrain_distance(MtBody2 *a, MtBody2 *b, float length) {
  if (!body_valid(a) || !body_valid(b) || a == b || !isfinite(length) ||
      length <= 0) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const double dx = (double)b->position.x - a->position.x;
  const double dy = (double)b->position.y - a->position.y;
  const double distance = hypot(dx, dy);
  if (distance == 0) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const double nx = dx / distance;
  const double ny = dy / distance;
  const double radial = ((double)b->velocity.x - a->velocity.x) * nx +
                        ((double)b->velocity.y - a->velocity.y) * ny;
  const double cx = ((double)a->position.x + b->position.x) * 0.5;
  const double cy = ((double)a->position.y + b->position.y) * 0.5;
  MtBody2 pair[2] = {*a, *b};
  for (int i = 0; i < 2; ++i) {
    const double sign = i == 0 ? -0.5 : 0.5;
    const double x = cx + sign * length * nx;
    const double y = cy + sign * length * ny;
    const double vx = pair[i].velocity.x - sign * radial * nx;
    const double vy = pair[i].velocity.y - sign * radial * ny;
    if (fabs(x) > FLT_MAX || fabs(y) > FLT_MAX || fabs(vx) > FLT_MAX ||
        fabs(vy) > FLT_MAX) {
      return MT_ERROR_INVALID_ARGUMENT;
    }
    pair[i].position = (MtVec2){(float)x, (float)y};
    pair[i].velocity = (MtVec2){(float)vx, (float)vy};
  }
  const double actual = hypot((double)pair[1].position.x - pair[0].position.x,
                              (double)pair[1].position.y - pair[0].position.y);
  if (fabs(actual - length) > 1e-5 * length) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  *a = pair[0];
  *b = pair[1];
  return MT_SUCCESS;
}
