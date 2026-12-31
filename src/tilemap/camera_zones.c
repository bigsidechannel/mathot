#include <mathot/world2d.h>
#include <math.h>

typedef struct {
  double base;
  double tile;
  double view_min;
  double view_max;
  bool repeat;
} SpanAxis;

typedef struct {
  double origin;
  uint32_t count;
} SpanResult;

typedef struct {
  float desired;
  float min_edge;
  float max_edge;
  float view;
} AxisClamp;

typedef struct {
  MtVec2 desired;
  MtAabb2 bounds;
  MtVec2 view_world;
} ClampRequest;

typedef struct {
  float current;
  float target;
  float deadzone;
  float damping;
  float dt;
} FollowAxis;

typedef struct {
  MtVec2 current;
  MtVec2 target;
  MtVec2 deadzone;
  float damping;
  float dt;
} FollowRequest;

static bool vec2_is_finite(MtVec2 v) { return isfinite(v.x) && isfinite(v.y); }

static bool aabb2_is_finite(MtAabb2 box) {
  return vec2_is_finite(box.min) && vec2_is_finite(box.max) &&
         box.min.x <= box.max.x && box.min.y <= box.max.y;
}

static bool parallax_plane_valid(MtParallaxPlane plane) {
  return plane == MT_PARALLAX_BACKGROUND || plane == MT_PARALLAX_FOREGROUND;
}

static MtResult span_axis(SpanAxis axis, SpanResult *out) {
  if (!axis.repeat) {
    out->origin = axis.base;
    out->count = 1U;
    return MT_SUCCESS;
  }
  double rem = fmod(axis.view_min - axis.base, axis.tile);
  if (rem < 0.0) {
    rem += axis.tile;
  }
  const double origin = axis.view_min - rem;
  const double span_count = ceil((axis.view_max - origin) / axis.tile);
  if (!isfinite(span_count) || span_count > (double)(UINT32_MAX / 2U)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  uint32_t count = (span_count < 1.0) ? 1U : (uint32_t)span_count;
  while (origin + (double)count * axis.tile < axis.view_max) {
    if (count >= UINT32_MAX / 2U) {
      return MT_ERROR_INVALID_ARGUMENT;
    }
    ++count;
  }
  out->origin = origin;
  out->count = count;
  return MT_SUCCESS;
}

static bool parallax_before(MtParallaxLayer2 a, MtParallaxLayer2 b) {
  if (a.plane != b.plane) {
    return a.plane == MT_PARALLAX_BACKGROUND;
  }
  return a.z_order < b.z_order;
}

static float clamp_axis(AxisClamp axis) {
  const float lo = axis.min_edge + 0.5f * axis.view;
  const float hi = axis.max_edge - 0.5f * axis.view;
  if (lo > hi) {
    return 0.5f * (axis.min_edge + axis.max_edge);
  }
  if (axis.desired < lo) {
    return lo;
  }
  if (axis.desired > hi) {
    return hi;
  }
  return axis.desired;
}

static MtVec2 clamp_to_bounds(ClampRequest req) {
  return (MtVec2){
      .x = clamp_axis((AxisClamp){.desired = req.desired.x,
                                  .min_edge = req.bounds.min.x,
                                  .max_edge = req.bounds.max.x,
                                  .view = req.view_world.x}),
      .y = clamp_axis((AxisClamp){.desired = req.desired.y,
                                  .min_edge = req.bounds.min.y,
                                  .max_edge = req.bounds.max.y,
                                  .view = req.view_world.y}),
  };
}

static float follow_axis(FollowAxis axis) {
  float desired = axis.current;
  const float delta = axis.target - axis.current;
  if (delta > axis.deadzone) {
    desired = axis.target - axis.deadzone;
  } else if (delta < -axis.deadzone) {
    desired = axis.target + axis.deadzone;
  }
  if (axis.damping <= 0.0f) {
    return desired;
  }
  const float t = 1.0f - expf(-axis.damping * axis.dt);
  return axis.current + (desired - axis.current) * t;
}

static MtVec2 apply_follow(FollowRequest req) {
  return (MtVec2){
      .x = follow_axis((FollowAxis){.current = req.current.x,
                                    .target = req.target.x,
                                    .deadzone = req.deadzone.x,
                                    .damping = req.damping,
                                    .dt = req.dt}),
      .y = follow_axis((FollowAxis){.current = req.current.y,
                                    .target = req.target.y,
                                    .deadzone = req.deadzone.y,
                                    .damping = req.damping,
                                    .dt = req.dt}),
  };
}

MtResult mt_parallax_validate(MtParallaxLayer2 layer) {
  if (!vec2_is_finite(layer.scroll_factor) ||
      !vec2_is_finite(layer.auto_velocity) ||
      !vec2_is_finite(layer.tile_size) || !vec2_is_finite(layer.offset)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (layer.tile_size.x <= 0.0f || layer.tile_size.y <= 0.0f) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (!isfinite(layer.opacity) || layer.opacity < 0.0f ||
      layer.opacity > 1.0f) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (!parallax_plane_valid(layer.plane)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  return MT_SUCCESS;
}

MtResult mt_parallax_compute_span(MtParallaxLayer2 layer, MtParallaxView2 view,
                                  MtParallaxTileSpan2 *out) {
  if (mt_parallax_validate(layer) != MT_SUCCESS || out == NULL ||
      !vec2_is_finite(view.camera_pos) || !vec2_is_finite(view.view_size) ||
      view.view_size.x <= 0.0f || view.view_size.y <= 0.0f ||
      !isfinite(view.elapsed_sec)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const double base_x =
      (double)layer.offset.x +
      (double)view.camera_pos.x * (1.0 - (double)layer.scroll_factor.x) +
      (double)layer.auto_velocity.x * (double)view.elapsed_sec;
  const double base_y =
      (double)layer.offset.y +
      (double)view.camera_pos.y * (1.0 - (double)layer.scroll_factor.y) +
      (double)layer.auto_velocity.y * (double)view.elapsed_sec;
  if (!isfinite(base_x) || !isfinite(base_y)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const double view_min_x =
      (double)view.camera_pos.x - 0.5 * (double)view.view_size.x;
  const double view_max_x =
      (double)view.camera_pos.x + 0.5 * (double)view.view_size.x;
  const double view_min_y =
      (double)view.camera_pos.y - 0.5 * (double)view.view_size.y;
  const double view_max_y =
      (double)view.camera_pos.y + 0.5 * (double)view.view_size.y;
  SpanResult sx = {0.0, 0U};
  SpanResult sy = {0.0, 0U};
  MtResult res = span_axis((SpanAxis){.base = base_x,
                                      .tile = (double)layer.tile_size.x,
                                      .view_min = view_min_x,
                                      .view_max = view_max_x,
                                      .repeat = layer.repeat_x},
                           &sx);
  if (res != MT_SUCCESS) {
    return res;
  }
  res = span_axis((SpanAxis){.base = base_y,
                             .tile = (double)layer.tile_size.y,
                             .view_min = view_min_y,
                             .view_max = view_max_y,
                             .repeat = layer.repeat_y},
                  &sy);
  if (res != MT_SUCCESS) {
    return res;
  }
  const float origin_x = (float)sx.origin;
  const float origin_y = (float)sy.origin;
  const float offset_x = (float)(base_x - (double)layer.offset.x);
  const float offset_y = (float)(base_y - (double)layer.offset.y);
  if (!isfinite(origin_x) || !isfinite(origin_y) || !isfinite(offset_x) ||
      !isfinite(offset_y)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  *out = (MtParallaxTileSpan2){
      .origin = {origin_x, origin_y},
      .tile_size = layer.tile_size,
      .count_x = sx.count,
      .count_y = sy.count,
      .scroll_offset = {offset_x, offset_y},
  };
  return MT_SUCCESS;
}

MtResult mt_parallax_sort_order(const MtParallaxLayer2 *layers, size_t count,
                                size_t *out_indices) {
  if (count == 0U) {
    return MT_SUCCESS;
  }
  if (layers == NULL || out_indices == NULL) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  for (size_t i = 0U; i < count; ++i) {
    if (mt_parallax_validate(layers[i]) != MT_SUCCESS) {
      return MT_ERROR_INVALID_ARGUMENT;
    }
  }
  for (size_t i = 0U; i < count; ++i) {
    out_indices[i] = i;
  }
  for (size_t i = 1U; i < count; ++i) {
    const size_t key = out_indices[i];
    size_t j = i;
    while (j > 0U &&
           parallax_before(layers[key], layers[out_indices[j - 1U]])) {
      out_indices[j] = out_indices[j - 1U];
      --j;
    }
    out_indices[j] = key;
  }
  return MT_SUCCESS;
}

MtResult mt_camera_zone_validate(MtCameraZone2 zone) {
  if (zone.id == 0U || !aabb2_is_finite(zone.trigger) ||
      !aabb2_is_finite(zone.bounds)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (!isfinite(zone.transition_sec) || zone.transition_sec < 0.0f) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (!isfinite(zone.target_zoom) || zone.target_zoom < 0.0f) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  return MT_SUCCESS;
}

MtResult mt_camera_zone_pick(const MtCameraZone2 *zones, size_t count,
                             MtVec2 point, size_t *out_index) {
  if (out_index == NULL || (count > 0U && zones == NULL) ||
      !vec2_is_finite(point)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  for (size_t i = 0U; i < count; ++i) {
    if (mt_camera_zone_validate(zones[i]) != MT_SUCCESS) {
      return MT_ERROR_INVALID_ARGUMENT;
    }
  }
  size_t best = SIZE_MAX;
  int32_t best_priority = 0;
  for (size_t i = 0U; i < count; ++i) {
    const MtAabb2 box = zones[i].trigger;
    if (point.x < box.min.x || point.x > box.max.x || point.y < box.min.y ||
        point.y > box.max.y) {
      continue;
    }
    if (best == SIZE_MAX || zones[i].priority > best_priority) {
      best = i;
      best_priority = zones[i].priority;
    }
  }
  *out_index = best;
  return MT_SUCCESS;
}

MtResult mt_camera_zone_rig_init(MtCameraZoneRig2 *rig, MtVec2 initial_pos,
                                 float initial_zoom) {
  if (rig == NULL || !vec2_is_finite(initial_pos) || !isfinite(initial_zoom) ||
      initial_zoom <= 0.0f) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  *rig = (MtCameraZoneRig2){
      .pos = initial_pos,
      .zoom = initial_zoom,
      .active_zone_id = 0U,
      .previous_zone_id = 0U,
      .transitioning = false,
      .transition_elapsed = 0.0f,
      .transition_duration = 0.0f,
      .blend_from_pos = initial_pos,
      .blend_from_zoom = initial_zoom,
      .active_bounds = {{0.0f, 0.0f}, {0.0f, 0.0f}},
      .has_active_bounds = false,
  };
  return MT_SUCCESS;
}

MtResult mt_camera_zone_rig_step(MtCameraZoneRig2 *rig,
                                 const MtCameraZone2 *zones, size_t zone_count,
                                 MtCameraZoneStep2 step) {
  if (rig == NULL || !vec2_is_finite(rig->pos) || !isfinite(rig->zoom) ||
      rig->zoom <= 0.0f || (zone_count > 0U && zones == NULL) ||
      !vec2_is_finite(step.target_pos) || !vec2_is_finite(step.view_world) ||
      step.view_world.x < 0.0f || step.view_world.y < 0.0f ||
      !vec2_is_finite(step.deadzone) || step.deadzone.x < 0.0f ||
      step.deadzone.y < 0.0f || !isfinite(step.damping) ||
      step.damping < 0.0f || !isfinite(step.dt) || step.dt <= 0.0f) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  for (size_t i = 0U; i < zone_count; ++i) {
    if (mt_camera_zone_validate(zones[i]) != MT_SUCCESS) {
      return MT_ERROR_INVALID_ARGUMENT;
    }
  }
  size_t picked = SIZE_MAX;
  const MtResult pres =
      mt_camera_zone_pick(zones, zone_count, step.target_pos, &picked);
  if (pres != MT_SUCCESS) {
    return pres;
  }
  MtCameraZoneRig2 next = *rig;
  if (picked != SIZE_MAX) {
    const MtCameraZone2 *zone = &zones[picked];
    const float goal_zoom =
        (zone->target_zoom > 0.0f) ? zone->target_zoom : next.zoom;
    if (zone->id != next.active_zone_id) {
      next.previous_zone_id = next.active_zone_id;
      next.active_zone_id = zone->id;
      next.active_bounds = zone->bounds;
      next.has_active_bounds = true;
      if (zone->transition_sec > 0.0f) {
        next.transitioning = true;
        next.transition_elapsed = 0.0f;
        next.transition_duration = zone->transition_sec;
        next.blend_from_pos = next.pos;
        next.blend_from_zoom = next.zoom;
      } else {
        next.transitioning = false;
        next.transition_elapsed = 0.0f;
        next.transition_duration = 0.0f;
        next.pos =
            clamp_to_bounds((ClampRequest){.desired = step.target_pos,
                                           .bounds = zone->bounds,
                                           .view_world = step.view_world});
        next.zoom = goal_zoom;
        if (!vec2_is_finite(next.pos) || !isfinite(next.zoom)) {
          return MT_ERROR_INVALID_ARGUMENT;
        }
        *rig = next;
        return MT_SUCCESS;
      }
    }
    if (next.transitioning) {
      next.transition_elapsed += step.dt;
      const MtVec2 goal_pos =
          clamp_to_bounds((ClampRequest){.desired = step.target_pos,
                                         .bounds = next.active_bounds,
                                         .view_world = step.view_world});
      if (next.transition_duration <= 0.0f ||
          next.transition_elapsed >= next.transition_duration) {
        next.pos = goal_pos;
        next.zoom = goal_zoom;
        next.transitioning = false;
        next.transition_elapsed = next.transition_duration;
      } else {
        const float u = next.transition_elapsed / next.transition_duration;
        const float s = u * u * (3.0f - 2.0f * u);
        next.pos = (MtVec2){
            .x = next.blend_from_pos.x +
                 (goal_pos.x - next.blend_from_pos.x) * s,
            .y = next.blend_from_pos.y +
                 (goal_pos.y - next.blend_from_pos.y) * s,
        };
        next.zoom =
            next.blend_from_zoom + (goal_zoom - next.blend_from_zoom) * s;
      }
    } else {
      next.active_bounds = zone->bounds;
      next.has_active_bounds = true;
      next.pos = clamp_to_bounds((ClampRequest){
          .desired = apply_follow((FollowRequest){.current = next.pos,
                                                  .target = step.target_pos,
                                                  .deadzone = step.deadzone,
                                                  .damping = step.damping,
                                                  .dt = step.dt}),
          .bounds = next.active_bounds,
          .view_world = step.view_world});
      if (zone->target_zoom > 0.0f) {
        next.zoom = zone->target_zoom;
      }
    }
  } else {
    if (next.active_zone_id != 0U) {
      next.previous_zone_id = next.active_zone_id;
      next.active_zone_id = 0U;
      next.has_active_bounds = false;
      next.transitioning = false;
      next.transition_elapsed = 0.0f;
      next.transition_duration = 0.0f;
    }
    next.pos = apply_follow((FollowRequest){.current = next.pos,
                                            .target = step.target_pos,
                                            .deadzone = step.deadzone,
                                            .damping = step.damping,
                                            .dt = step.dt});
  }
  if (!vec2_is_finite(next.pos) || !isfinite(next.zoom)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  *rig = next;
  return MT_SUCCESS;
}
