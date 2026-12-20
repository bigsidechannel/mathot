#include <math.h>
#include <mathot/physics2_ext.h>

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
