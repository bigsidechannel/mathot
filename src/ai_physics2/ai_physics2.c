#include <mathot/ai_physics2.h>
#include <math.h>
#include <stdlib.h>

static bool vec2_ok(MtVec2 v) { return isfinite(v.x) && isfinite(v.y); }

static bool aabb2_ok(MtAabb2 box) {
  return vec2_ok(box.min) && vec2_ok(box.max) && box.min.x <= box.max.x &&
         box.min.y <= box.max.y;
}

MtResult mt_raycast_aabb2(MtRay2 ray, MtAabb2 box, MtRayHit2 *out) {
  if (out == NULL || !vec2_ok(ray.origin) || !vec2_ok(ray.direction) ||
      !isfinite(ray.max_dist) || ray.max_dist <= 0.0f || !aabb2_ok(box)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  MtVec2 dir = {0};
  const MtResult nres = mt_vec2_normalize(ray.direction, &dir);
  if (nres != MT_SUCCESS)
    return nres;

  double tmin = 0.0;
  double tmax = (double)ray.max_dist;
  MtVec2 hit_normal = {0.0f, 0.0f};

  for (int axis = 0; axis < 2; ++axis) {
    const double o = axis == 0 ? (double)ray.origin.x : (double)ray.origin.y;
    const double d = axis == 0 ? (double)dir.x : (double)dir.y;
    const double bmin = axis == 0 ? (double)box.min.x : (double)box.min.y;
    const double bmax = axis == 0 ? (double)box.max.x : (double)box.max.y;
    if (fabs(d) < 1e-12) {
      if (o < bmin || o > bmax) {
        *out = (MtRayHit2){0};
        return MT_SUCCESS;
      }
      continue;
    }
    double t1 = (bmin - o) / d;
    double t2 = (bmax - o) / d;
    float nsign = -1.0f;
    if (t1 > t2) {
      const double tmp = t1;
      t1 = t2;
      t2 = tmp;
      nsign = 1.0f;
    }
    if (t1 > tmin) {
      tmin = t1;
      hit_normal = axis == 0 ? (MtVec2){nsign, 0.0f} : (MtVec2){0.0f, nsign};
    }
    if (t2 < tmax)
      tmax = t2;
    if (tmin > tmax) {
      *out = (MtRayHit2){0};
      return MT_SUCCESS;
    }
  }

  *out = (MtRayHit2){
      .hit = true,
      .distance = (float)tmin,
      .point = {(float)((double)ray.origin.x + (double)dir.x * tmin),
                (float)((double)ray.origin.y + (double)dir.y * tmin)},
      .normal = hit_normal,
  };
  return MT_SUCCESS;
}

MtResult mt_raycast_aabb2_filtered(MtRay2 ray, MtLayerFilter ray_filter,
                                   const MtRayTarget2 *targets,
                                   size_t target_count, MtRayLayerHit2 *out) {
  if (out == NULL || (target_count > 0 && targets == NULL) ||
      !vec2_ok(ray.origin) || !vec2_ok(ray.direction) ||
      !isfinite(ray.max_dist) || ray.max_dist <= 0.0f) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  MtVec2 dir = {0};
  const MtResult nres = mt_vec2_normalize(ray.direction, &dir);
  if (nres != MT_SUCCESS) {
    return nres;
  }
  for (size_t i = 0; i < target_count; ++i) {
    if (!aabb2_ok(targets[i].bounds)) {
      return MT_ERROR_INVALID_ARGUMENT;
    }
  }

  bool found = false;
  MtRayLayerHit2 best = {0};
  for (size_t i = 0; i < target_count; ++i) {
    if (!mt_layers_match((MtLayerPair){ray_filter, targets[i].filter})) {
      continue;
    }
    MtRayHit2 candidate = {0};
    const MtResult res = mt_raycast_aabb2(ray, targets[i].bounds, &candidate);
    if (res != MT_SUCCESS) {
      return res;
    }
    if (candidate.hit && (!found || candidate.distance < best.hit.distance)) {
      found = true;
      best = (MtRayLayerHit2){
          .hit = candidate,
          .index = i,
          .id = targets[i].id,
      };
    }
  }

  *out = found ? best : (MtRayLayerHit2){0};
  return MT_SUCCESS;
}

static bool obb_valid(MtObb2 o) {
  return vec2_ok(o.center) && vec2_ok(o.half_extents) &&
         o.half_extents.x > 0.0f && o.half_extents.y > 0.0f &&
         isfinite(o.radians);
}

static void obb_axes(MtObb2 o, MtVec2 axes[2]) {
  const float c = cosf(o.radians);
  const float s = sinf(o.radians);
  axes[0] = (MtVec2){c, s};
  axes[1] = (MtVec2){-s, c};
}

static float obb_project_radius(MtObb2 o, const MtVec2 axes[2], MtVec2 axis) {
  const float r0 =
      fabsf(axes[0].x * axis.x + axes[0].y * axis.y) * o.half_extents.x;
  const float r1 =
      fabsf(axes[1].x * axis.x + axes[1].y * axis.y) * o.half_extents.y;
  return r0 + r1;
}

MtResult mt_collide_obb2(MtObb2 a, MtObb2 b, bool *out_hit) {
  if (out_hit == NULL || !obb_valid(a) || !obb_valid(b))
    return MT_ERROR_INVALID_ARGUMENT;
  MtVec2 axes_a[2];
  MtVec2 axes_b[2];
  obb_axes(a, axes_a);
  obb_axes(b, axes_b);
  const MtVec2 delta = mt_vec2_sub(b.center, a.center);
  const MtVec2 test_axes[4] = {axes_a[0], axes_a[1], axes_b[0], axes_b[1]};
  for (size_t i = 0; i < 4; ++i) {
    const float dist =
        fabsf(delta.x * test_axes[i].x + delta.y * test_axes[i].y);
    const float ra = obb_project_radius(a, axes_a, test_axes[i]);
    const float rb = obb_project_radius(b, axes_b, test_axes[i]);
    if (dist > ra + rb) {
      *out_hit = false;
      return MT_SUCCESS;
    }
  }
  *out_hit = true;
  return MT_SUCCESS;
}

static int32_t manhattan(MtTileCoord a, MtTileCoord b) {
  const int32_t dx =
      a.column > b.column ? a.column - b.column : b.column - a.column;
  const int32_t dy = a.row > b.row ? a.row - b.row : b.row - a.row;
  return dx + dy;
}

MtResult mt_astar_tilemap(MtTilemap2 map, MtPathQuery query,
                          MtTileCoord *out_path, size_t max_steps,
                          size_t *out_len) {
  if (mt_tilemap_validate(map) != MT_SUCCESS || out_len == NULL ||
      (max_steps > 0 && out_path == NULL)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (query.start.column < 0 || query.start.row < 0 || query.goal.column < 0 ||
      query.goal.row < 0 || (uint32_t)query.start.column >= map.columns ||
      (uint32_t)query.start.row >= map.rows ||
      (uint32_t)query.goal.column >= map.columns ||
      (uint32_t)query.goal.row >= map.rows) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const size_t total = (size_t)map.columns * (size_t)map.rows;
  const size_t start_idx =
      (size_t)(uint32_t)query.start.row * (size_t)map.columns +
      (size_t)(uint32_t)query.start.column;
  const size_t goal_idx =
      (size_t)(uint32_t)query.goal.row * (size_t)map.columns +
      (size_t)(uint32_t)query.goal.column;
  if (map.tiles[start_idx] != 0 || map.tiles[goal_idx] != 0) {
    *out_len = 0;
    return MT_SUCCESS;
  }

  int32_t *g_score = calloc(total, sizeof(int32_t));
  int32_t *f_score = calloc(total, sizeof(int32_t));
  size_t *came_from = calloc(total, sizeof(size_t));
  uint8_t *state =
      calloc(total, sizeof(uint8_t)); /* 0=none, 1=open, 2=closed */
  if (g_score == NULL || f_score == NULL || came_from == NULL ||
      state == NULL) {
    free(g_score);
    free(f_score);
    free(came_from);
    free(state);
    return MT_ERROR_OUT_OF_MEMORY;
  }

  for (size_t i = 0; i < total; ++i)
    came_from[i] = SIZE_MAX;
  state[start_idx] = 1;
  g_score[start_idx] = 0;
  f_score[start_idx] = manhattan(query.start, query.goal);

  bool found = false;
  for (;;) {
    size_t best = SIZE_MAX;
    int32_t best_f = INT32_MAX;
    for (size_t i = 0; i < total; ++i) {
      if (state[i] == 1 && f_score[i] < best_f) {
        best_f = f_score[i];
        best = i;
      }
    }
    if (best == SIZE_MAX)
      break;
    if (best == goal_idx) {
      found = true;
      break;
    }
    state[best] = 2;
    const int32_t bc = (int32_t)(best % (size_t)map.columns);
    const int32_t br = (int32_t)(best / (size_t)map.columns);
    static const int32_t dc[4] = {1, -1, 0, 0};
    static const int32_t dr[4] = {0, 0, 1, -1};
    for (int d = 0; d < 4; ++d) {
      const int32_t nc = bc + dc[d];
      const int32_t nr = br + dr[d];
      if (nc < 0 || nr < 0 || (uint32_t)nc >= map.columns ||
          (uint32_t)nr >= map.rows)
        continue;
      const size_t nidx =
          (size_t)(uint32_t)nr * (size_t)map.columns + (size_t)(uint32_t)nc;
      if (nidx >= total || map.tiles[nidx] != 0 || state[nidx] == 2)
        continue;
      const int32_t tentative = g_score[best] + 1;
      if (state[nidx] == 0 || tentative < g_score[nidx]) {
        came_from[nidx] = best;
        g_score[nidx] = tentative;
        f_score[nidx] =
            tentative + manhattan((MtTileCoord){nc, nr}, query.goal);
        state[nidx] = 1;
      }
    }
  }

  size_t path_len = 0;
  if (found) {
    size_t cur = goal_idx;
    while (cur != SIZE_MAX) {
      ++path_len;
      cur = came_from[cur];
    }
    if (path_len <= max_steps) {
      cur = goal_idx;
      for (size_t rev = path_len; rev > 0; --rev) {
        out_path[rev - 1] = (MtTileCoord){
            .column = (int32_t)(cur % (size_t)map.columns),
            .row = (int32_t)(cur / (size_t)map.columns),
        };
        cur = came_from[cur];
      }
    }
  }

  free(g_score);
  free(f_score);
  free(came_from);
  free(state);
  *out_len = path_len;
  return MT_SUCCESS;
}

typedef struct {
  MtTilemap2 map;
  MtPathCostOptions options;
} CostGrid;

static bool cost_cell_blocked(CostGrid grid, MtTileCoord cell) {
  const size_t index = (size_t)(uint32_t)cell.row * (size_t)grid.map.columns +
                       (size_t)(uint32_t)cell.column;
  if (grid.map.tiles[index] != 0U) {
    return true;
  }
  if (grid.options.danger_layer == NULL ||
      grid.options.impassable_threshold == 0U) {
    return false;
  }
  uint16_t value = 0U;
  if (mt_data_layer_get(grid.options.danger_layer, cell, &value) !=
      MT_SUCCESS) {
    return true;
  }
  return value >= grid.options.impassable_threshold;
}

static int64_t cost_cell_penalty(CostGrid grid, MtTileCoord cell) {
  if (grid.options.danger_layer == NULL) {
    return 0;
  }
  uint16_t value = 0U;
  if (mt_data_layer_get(grid.options.danger_layer, cell, &value) !=
      MT_SUCCESS) {
    return 0;
  }
  const uint64_t penalty =
      (uint64_t)value * (uint64_t)grid.options.danger_weight;
  const uint64_t cap = (uint64_t)(INT64_MAX / 4);
  return (int64_t)(penalty > cap ? cap : penalty);
}

MtResult mt_astar_tilemap_weighted(MtTilemap2 map, MtPathQuery query,
                                   MtPathCostOptions options,
                                   MtTileCoord *out_path, size_t max_steps,
                                   size_t *out_len) {
  if (mt_tilemap_validate(map) != MT_SUCCESS || out_len == NULL ||
      (max_steps > 0U && out_path == NULL)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (options.danger_layer != NULL) {
    if (mt_data_layer_validate(options.danger_layer) != MT_SUCCESS) {
      return MT_ERROR_INVALID_ARGUMENT;
    }
    if (options.danger_layer->spec.columns != map.columns ||
        options.danger_layer->spec.rows != map.rows) {
      return MT_ERROR_INVALID_ARGUMENT;
    }
  }
  if (query.start.column < 0 || query.start.row < 0 || query.goal.column < 0 ||
      query.goal.row < 0 || (uint32_t)query.start.column >= map.columns ||
      (uint32_t)query.start.row >= map.rows ||
      (uint32_t)query.goal.column >= map.columns ||
      (uint32_t)query.goal.row >= map.rows) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const CostGrid grid = {.map = map, .options = options};
  const size_t total = (size_t)map.columns * (size_t)map.rows;
  const size_t start_idx =
      (size_t)(uint32_t)query.start.row * (size_t)map.columns +
      (size_t)(uint32_t)query.start.column;
  const size_t goal_idx =
      (size_t)(uint32_t)query.goal.row * (size_t)map.columns +
      (size_t)(uint32_t)query.goal.column;
  if (cost_cell_blocked(grid, query.start) ||
      cost_cell_blocked(grid, query.goal)) {
    *out_len = 0U;
    return MT_SUCCESS;
  }

  int64_t *g_score = calloc(total, sizeof(int64_t));
  int64_t *f_score = calloc(total, sizeof(int64_t));
  size_t *came_from = calloc(total, sizeof(size_t));
  uint8_t *state = calloc(total, sizeof(uint8_t));
  if (g_score == NULL || f_score == NULL || came_from == NULL ||
      state == NULL) {
    free(g_score);
    free(f_score);
    free(came_from);
    free(state);
    return MT_ERROR_OUT_OF_MEMORY;
  }

  for (size_t i = 0U; i < total; ++i)
    came_from[i] = SIZE_MAX;
  state[start_idx] = 1U;
  g_score[start_idx] = 0;
  f_score[start_idx] = (int64_t)manhattan(query.start, query.goal);

  bool found = false;
  for (;;) {
    size_t best = SIZE_MAX;
    int64_t best_f = INT64_MAX;
    for (size_t i = 0U; i < total; ++i) {
      if (state[i] == 1U && f_score[i] < best_f) {
        best_f = f_score[i];
        best = i;
      }
    }
    if (best == SIZE_MAX)
      break;
    if (best == goal_idx) {
      found = true;
      break;
    }
    state[best] = 2U;
    const int32_t bc = (int32_t)(best % (size_t)map.columns);
    const int32_t br = (int32_t)(best / (size_t)map.columns);
    static const int32_t dc[4] = {1, -1, 0, 0};
    static const int32_t dr[4] = {0, 0, 1, -1};
    for (int d = 0; d < 4; ++d) {
      const int32_t nc = bc + dc[d];
      const int32_t nr = br + dr[d];
      if (nc < 0 || nr < 0 || (uint32_t)nc >= map.columns ||
          (uint32_t)nr >= map.rows)
        continue;
      const size_t nidx =
          (size_t)(uint32_t)nr * (size_t)map.columns + (size_t)(uint32_t)nc;
      if (nidx >= total || state[nidx] == 2U)
        continue;
      const MtTileCoord neighbor = {.column = nc, .row = nr};
      if (cost_cell_blocked(grid, neighbor))
        continue;
      if (g_score[best] >= INT64_MAX / 2)
        continue;
      const int64_t tentative =
          g_score[best] + 1 + cost_cell_penalty(grid, neighbor);
      if (state[nidx] == 0U || tentative < g_score[nidx]) {
        came_from[nidx] = best;
        g_score[nidx] = tentative;
        f_score[nidx] = tentative + (int64_t)manhattan(neighbor, query.goal);
        state[nidx] = 1U;
      }
    }
  }

  size_t path_len = 0U;
  if (found) {
    size_t cur = goal_idx;
    while (cur != SIZE_MAX) {
      ++path_len;
      cur = came_from[cur];
    }
    if (path_len <= max_steps) {
      cur = goal_idx;
      for (size_t rev = path_len; rev > 0U; --rev) {
        out_path[rev - 1U] = (MtTileCoord){
            .column = (int32_t)(cur % (size_t)map.columns),
            .row = (int32_t)(cur / (size_t)map.columns),
        };
        cur = came_from[cur];
      }
    }
  }

  free(g_score);
  free(f_score);
  free(came_from);
  free(state);
  *out_len = path_len;
  return MT_SUCCESS;
}

MtBtStatus mt_bt_sequence(const MtBtStatus *children, size_t count) {
  if (children == NULL)
    return MT_BT_FAILURE;
  for (size_t i = 0; i < count; ++i) {
    if (children[i] != MT_BT_SUCCESS)
      return children[i];
  }
  return MT_BT_SUCCESS;
}

MtBtStatus mt_bt_selector(const MtBtStatus *children, size_t count) {
  if (children == NULL)
    return MT_BT_FAILURE;
  for (size_t i = 0; i < count; ++i) {
    if (children[i] != MT_BT_FAILURE)
      return children[i];
  }
  return MT_BT_FAILURE;
}

MtResult mt_raycast_circle2(MtRay2 ray, MtCircle2 circle, MtRayHit2 *out) {
  if (!out || !isfinite(ray.origin.x) || !isfinite(ray.origin.y) ||
      !isfinite(ray.direction.x) || !isfinite(ray.direction.y) ||
      !isfinite(ray.max_dist) || ray.max_dist < 0.0F ||
      !isfinite(circle.center.x) || !isfinite(circle.center.y) ||
      !isfinite(circle.radius) || circle.radius < 0.0F) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const double dir_len =
      hypot((double)ray.direction.x, (double)ray.direction.y);
  if (!isfinite(dir_len) || dir_len <= 1e-8) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const double dx = (double)ray.direction.x / dir_len;
  const double dy = (double)ray.direction.y / dir_len;
  const double ocx = (double)ray.origin.x - (double)circle.center.x;
  const double ocy = (double)ray.origin.y - (double)circle.center.y;
  const double b = (ocx * dx) + (ocy * dy);
  const double r = (double)circle.radius;
  const double c = (ocx * ocx) + (ocy * ocy) - (r * r);
  const double disc = (b * b) - c;
  if (!isfinite(disc) || disc < 0.0) {
    *out = (MtRayHit2){0};
    return MT_SUCCESS;
  }
  const double s = sqrt(disc);
  double t = -b - s;
  if (t < 0.0) {
    t = -b + s;
    if (t < 0.0) {
      *out = (MtRayHit2){0};
      return MT_SUCCESS;
    }
    t = 0.0;
  }
  if (t > (double)ray.max_dist) {
    *out = (MtRayHit2){0};
    return MT_SUCCESS;
  }
  const double ptx = (double)ray.origin.x + (dx * t);
  const double pty = (double)ray.origin.y + (dy * t);
  const double nx = ptx - (double)circle.center.x;
  const double ny = pty - (double)circle.center.y;
  const double nlen = hypot(nx, ny);
  const MtVec2 normal = (isfinite(nlen) && nlen > 1e-6)
                            ? (MtVec2){(float)(nx / nlen), (float)(ny / nlen)}
                            : (MtVec2){(float)-dx, (float)-dy};
  *out = (MtRayHit2){
      .hit = true,
      .distance = (float)t,
      .point = {(float)ptx, (float)pty},
      .normal = normal,
  };
  return MT_SUCCESS;
}
