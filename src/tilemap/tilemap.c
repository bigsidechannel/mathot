#include <mathot/tilemap.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>

static bool vec2_finite(MtVec2 v) { return isfinite(v.x) && isfinite(v.y); }

MtResult mt_tilemap_validate(MtTilemap2 map) {
  if (map.tiles == NULL || map.columns == 0 || map.rows == 0 ||
      !vec2_finite(map.origin) || !vec2_finite(map.tile_size) ||
      map.tile_size.x <= 0.0f || map.tile_size.y <= 0.0f) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if ((size_t)map.columns > SIZE_MAX / (size_t)map.rows) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  return MT_SUCCESS;
}

MtResult mt_tilemap_world_to_cell(MtTilemap2 map, MtVec2 world,
                                  MtTileCoord *out) {
  if (out == NULL || mt_tilemap_validate(map) != MT_SUCCESS ||
      !vec2_finite(world)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const double gx =
      floor(((double)world.x - (double)map.origin.x) / (double)map.tile_size.x);
  const double gy =
      floor(((double)world.y - (double)map.origin.y) / (double)map.tile_size.y);
  if (!isfinite(gx) || !isfinite(gy) || gx < (double)INT32_MIN ||
      gx > (double)INT32_MAX || gy < (double)INT32_MIN ||
      gy > (double)INT32_MAX) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  *out = (MtTileCoord){
      .column = (int32_t)gx,
      .row = (int32_t)gy,
  };
  return MT_SUCCESS;
}

MtResult mt_tilemap_cell_to_world(MtTilemap2 map, MtTileCoord cell,
                                  MtVec2 *out_center) {
  if (out_center == NULL || mt_tilemap_validate(map) != MT_SUCCESS) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const double cx = (double)map.origin.x +
                    ((double)cell.column + 0.5) * (double)map.tile_size.x;
  const double cy =
      (double)map.origin.y + ((double)cell.row + 0.5) * (double)map.tile_size.y;
  const MtVec2 center = {(float)cx, (float)cy};
  if (!vec2_finite(center)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  *out_center = center;
  return MT_SUCCESS;
}

MtResult mt_tilemap_cell_bounds(MtTilemap2 map, MtTileCoord cell,
                                MtAabb2 *out_bounds) {
  if (out_bounds == NULL || mt_tilemap_validate(map) != MT_SUCCESS) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const double x0 =
      (double)map.origin.x + (double)cell.column * (double)map.tile_size.x;
  const double y0 =
      (double)map.origin.y + (double)cell.row * (double)map.tile_size.y;
  const double x1 = x0 + (double)map.tile_size.x;
  const double y1 = y0 + (double)map.tile_size.y;
  const MtAabb2 bounds = {
      .min = {(float)x0, (float)y0},
      .max = {(float)x1, (float)y1},
  };
  if (!vec2_finite(bounds.min) || !vec2_finite(bounds.max) ||
      bounds.min.x > bounds.max.x || bounds.min.y > bounds.max.y) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  *out_bounds = bounds;
  return MT_SUCCESS;
}

MtResult mt_tilemap_get(MtTilemap2 map, MtTileCoord cell, uint32_t *out_tile) {
  if (out_tile == NULL || mt_tilemap_validate(map) != MT_SUCCESS) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (cell.column < 0 || cell.row < 0 || (uint32_t)cell.column >= map.columns ||
      (uint32_t)cell.row >= map.rows) {
    *out_tile = 0;
    return MT_SUCCESS;
  }
  const size_t idx = (size_t)(uint32_t)cell.row * (size_t)map.columns +
                     (size_t)(uint32_t)cell.column;
  *out_tile = map.tiles[idx];
  return MT_SUCCESS;
}

static uint32_t clamp_min_u32(double value, uint32_t upper) {
  if (value <= 0.0) {
    return 0;
  }
  if (value >= (double)upper) {
    return upper;
  }
  return (uint32_t)value;
}

static uint32_t clamp_max_u32(double value, uint32_t upper) {
  if (value <= 0.0) {
    return 0;
  }
  if (value >= (double)upper) {
    return upper;
  }
  return (uint32_t)value;
}

MtResult mt_tilemap_visible_bounds(MtTilemap2 map, MtCamera2 camera,
                                   uint32_t width, uint32_t height,
                                   MtTileBounds *out) {
  if (out == NULL || mt_tilemap_validate(map) != MT_SUCCESS || width == 0 ||
      height == 0) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const MtVec2 corners[4] = {
      {0.0f, 0.0f},
      {(float)width, 0.0f},
      {0.0f, (float)height},
      {(float)width, (float)height},
  };
  double min_x = 0.0;
  double max_x = 0.0;
  double min_y = 0.0;
  double max_y = 0.0;
  for (size_t i = 0; i < 4; ++i) {
    MtVec2 w = {0};
    const MtResult res =
        mt_camera2_screen_to_world(camera, width, height, corners[i], &w);
    if (res != MT_SUCCESS) {
      return res;
    }
    if (i == 0) {
      min_x = max_x = (double)w.x;
      min_y = max_y = (double)w.y;
    } else {
      if ((double)w.x < min_x) {
        min_x = (double)w.x;
      }
      if ((double)w.x > max_x) {
        max_x = (double)w.x;
      }
      if ((double)w.y < min_y) {
        min_y = (double)w.y;
      }
      if ((double)w.y > max_y) {
        max_y = (double)w.y;
      }
    }
  }

  const double c0 =
      floor((min_x - (double)map.origin.x) / (double)map.tile_size.x);
  const double r0 =
      floor((min_y - (double)map.origin.y) / (double)map.tile_size.y);
  const double c1 =
      ceil((max_x - (double)map.origin.x) / (double)map.tile_size.x);
  const double r1 =
      ceil((max_y - (double)map.origin.y) / (double)map.tile_size.y);
  if (!isfinite(c0) || !isfinite(r0) || !isfinite(c1) || !isfinite(r1)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }

  const uint32_t min_col = clamp_min_u32(c0, map.columns);
  const uint32_t min_row = clamp_min_u32(r0, map.rows);
  const uint32_t max_col = clamp_max_u32(c1, map.columns);
  const uint32_t max_row = clamp_max_u32(r1, map.rows);
  if (min_col >= max_col || min_row >= max_row) {
    *out = (MtTileBounds){0};
    return MT_SUCCESS;
  }
  *out = (MtTileBounds){
      .min_column = min_col,
      .min_row = min_row,
      .max_column = max_col,
      .max_row = max_row,
  };
  return MT_SUCCESS;
}

typedef struct AxisClamp {
  double pos;
  double lo_map;
  double hi_map;
  double half_view;
} AxisClamp;

static double clamp_axis(AxisClamp axis) {
  const double lo = axis.lo_map + axis.half_view;
  const double hi = axis.hi_map - axis.half_view;
  if (lo <= hi) {
    if (axis.pos < lo) {
      return lo;
    }
    if (axis.pos > hi) {
      return hi;
    }
    return axis.pos;
  }
  return 0.5 * (axis.lo_map + axis.hi_map);
}

MtResult mt_tilemap_clamp_camera(MtTilemap2 map, MtCamera2 camera,
                                 uint32_t width, uint32_t height,
                                 MtCamera2 *out) {
  if (out == NULL || mt_tilemap_validate(map) != MT_SUCCESS || width == 0 ||
      height == 0 || !vec2_finite(camera.position) ||
      !isfinite(camera.radians) || !isfinite(camera.zoom) ||
      camera.zoom <= 0.0f) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const MtCamera2 origin_cam = {
      .position = {0.0f, 0.0f},
      .radians = camera.radians,
      .zoom = camera.zoom,
  };
  const MtVec2 corners[4] = {
      {0.0f, 0.0f},
      {(float)width, 0.0f},
      {0.0f, (float)height},
      {(float)width, (float)height},
  };
  double half_w = 0.0;
  double half_h = 0.0;
  for (size_t i = 0; i < 4; ++i) {
    MtVec2 w = {0};
    const MtResult res =
        mt_camera2_screen_to_world(origin_cam, width, height, corners[i], &w);
    if (res != MT_SUCCESS) {
      return res;
    }
    const double ax = fabs((double)w.x);
    const double ay = fabs((double)w.y);
    if (ax > half_w) {
      half_w = ax;
    }
    if (ay > half_h) {
      half_h = ay;
    }
  }
  const double map_min_x = (double)map.origin.x;
  const double map_max_x =
      map_min_x + (double)map.columns * (double)map.tile_size.x;
  const double map_min_y = (double)map.origin.y;
  const double map_max_y =
      map_min_y + (double)map.rows * (double)map.tile_size.y;
  if (!isfinite(map_max_x) || !isfinite(map_max_y) || !isfinite(half_w) ||
      !isfinite(half_h)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const double cx = clamp_axis((AxisClamp){
      .pos = (double)camera.position.x,
      .lo_map = map_min_x,
      .hi_map = map_max_x,
      .half_view = half_w,
  });
  const double cy = clamp_axis((AxisClamp){
      .pos = (double)camera.position.y,
      .lo_map = map_min_y,
      .hi_map = map_max_y,
      .half_view = half_h,
  });
  const MtVec2 pos = {(float)cx, (float)cy};
  if (!vec2_finite(pos)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  *out = (MtCamera2){
      .position = pos,
      .radians = camera.radians,
      .zoom = camera.zoom,
  };
  return MT_SUCCESS;
}

#ifdef MATHOT_HAS_GRAPHICS
MtResult mt_renderer_tilemap(MtRenderer *renderer, MtCamera2 camera,
                             uint32_t width, uint32_t height, MtTilemap2 map,
                             const MtTexture *palette, size_t palette_count,
                             MtColor tint) {
  if (renderer == NULL) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  MtTileBounds bounds = {0};
  const MtResult bres =
      mt_tilemap_visible_bounds(map, camera, width, height, &bounds);
  if (bres != MT_SUCCESS) {
    return bres;
  }
  if (bounds.min_column == bounds.max_column ||
      bounds.min_row == bounds.max_row) {
    return MT_SUCCESS;
  }

  size_t count = 0;
  for (uint32_t row = bounds.min_row; row < bounds.max_row; ++row) {
    for (uint32_t col = bounds.min_column; col < bounds.max_column; ++col) {
      const uint32_t tile =
          map.tiles[(size_t)row * (size_t)map.columns + (size_t)col];
      if (tile == 0) {
        continue;
      }
      if (palette == NULL || (size_t)(tile - 1U) >= palette_count) {
        return MT_ERROR_INVALID_ARGUMENT;
      }
      ++count;
    }
  }
  if (count == 0) {
    return MT_SUCCESS;
  }

  MtSprite *sprites = malloc(count * sizeof(MtSprite));
  if (sprites == NULL) {
    return MT_ERROR_OUT_OF_MEMORY;
  }
  size_t out_idx = 0;
  for (uint32_t row = bounds.min_row; row < bounds.max_row; ++row) {
    for (uint32_t col = bounds.min_column; col < bounds.max_column; ++col) {
      const uint32_t tile =
          map.tiles[(size_t)row * (size_t)map.columns + (size_t)col];
      if (tile == 0) {
        continue;
      }
      MtVec2 center = {0};
      const MtTileCoord coord = {.column = (int32_t)col, .row = (int32_t)row};
      const MtResult cres = mt_tilemap_cell_to_world(map, coord, &center);
      if (cres != MT_SUCCESS) {
        free(sprites);
        return cres;
      }
      sprites[out_idx++] = (MtSprite){
          .texture = palette[tile - 1U],
          .center = center,
          .size = map.tile_size,
          .tint = tint,
          .radians = 0.0f,
          .screen_space = false,
      };
    }
  }
  const MtResult res = mt_renderer_sprites(renderer, camera, sprites, count);
  free(sprites);
  return res;
}
#endif
