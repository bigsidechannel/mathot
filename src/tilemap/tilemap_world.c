#include <mathot/tilemap.h>
#include <limits.h>
#include <math.h>

typedef struct {
  int64_t col;
  int64_t row;
} CellI64;

typedef struct {
  int64_t q;
  int64_t r;
} AxialI64;

typedef struct {
  double q;
  double r;
  double s;
} CubeF64;

typedef struct {
  int64_t a;
  int64_t b;
} DiffPairI64;

typedef struct {
  uint32_t col;
  uint32_t row;
} BitPos;

typedef struct {
  uint32_t col;
  uint32_t row;
  uint32_t width;
  uint32_t height;
} RectU32;

typedef struct {
  int32_t dc;
  int32_t dr;
} CellDelta;

typedef struct {
  uint32_t seed;
  uint32_t col;
  uint32_t row;
} MixInput;

static const uint8_t kBlob47Masks[MT_AUTOTILE_47_STATES] = {
    0x00U, 0x01U, 0x04U, 0x05U, 0x07U, 0x10U, 0x11U, 0x14U, 0x15U, 0x17U,
    0x1CU, 0x1DU, 0x1FU, 0x40U, 0x41U, 0x44U, 0x45U, 0x47U, 0x50U, 0x51U,
    0x54U, 0x55U, 0x57U, 0x5CU, 0x5DU, 0x5FU, 0x70U, 0x71U, 0x74U, 0x75U,
    0x77U, 0x7CU, 0x7DU, 0x7FU, 0xC1U, 0xC5U, 0xC7U, 0xD1U, 0xD5U, 0xD7U,
    0xDDU, 0xDFU, 0xF1U, 0xF5U, 0xF7U, 0xFDU, 0xFFU,
};

static bool vec2_is_finite(MtVec2 v) { return isfinite(v.x) && isfinite(v.y); }

static bool valid_double_for_i32(double value) {
  return isfinite(value) && value >= (double)INT32_MIN - 2.0 &&
         value <= (double)INT32_MAX + 2.0;
}

static bool fits_i32(int64_t value) {
  return value >= (int64_t)INT32_MIN && value <= (int64_t)INT32_MAX;
}

static int64_t floor_div2_i64(int64_t n) {
  return (n >= 0) ? (n / 2) : ((n - 1) / 2);
}

static int64_t is_odd_i64(int64_t n) { return (n % 2 != 0) ? 1 : 0; }

static uint64_t abs_diff_i64(DiffPairI64 pair) {
  if (pair.a >= pair.b) {
    return (uint64_t)pair.a - (uint64_t)pair.b;
  }
  return (uint64_t)pair.b - (uint64_t)pair.a;
}

static bool valid_autotile_mode(MtAutoTileMode mode) {
  return mode == MT_AUTOTILE_MODE_4BIT || mode == MT_AUTOTILE_MODE_BLOB47;
}

static bool valid_edge_policy(MtAutoTileEdgePolicy policy) {
  return policy == MT_AUTOTILE_EDGE_EMPTY || policy == MT_AUTOTILE_EDGE_SOLID;
}

static uint8_t gate_mask8(uint8_t raw) {
  uint8_t gated = raw;
  if ((raw & (MT_AUTOTILE_BLOB_N | MT_AUTOTILE_BLOB_E)) !=
      (MT_AUTOTILE_BLOB_N | MT_AUTOTILE_BLOB_E)) {
    gated = (uint8_t)(gated & (uint8_t)(~MT_AUTOTILE_BLOB_NE));
  }
  if ((raw & (MT_AUTOTILE_BLOB_E | MT_AUTOTILE_BLOB_S)) !=
      (MT_AUTOTILE_BLOB_E | MT_AUTOTILE_BLOB_S)) {
    gated = (uint8_t)(gated & (uint8_t)(~MT_AUTOTILE_BLOB_SE));
  }
  if ((raw & (MT_AUTOTILE_BLOB_S | MT_AUTOTILE_BLOB_W)) !=
      (MT_AUTOTILE_BLOB_S | MT_AUTOTILE_BLOB_W)) {
    gated = (uint8_t)(gated & (uint8_t)(~MT_AUTOTILE_BLOB_SW));
  }
  if ((raw & (MT_AUTOTILE_BLOB_W | MT_AUTOTILE_BLOB_N)) !=
      (MT_AUTOTILE_BLOB_W | MT_AUTOTILE_BLOB_N)) {
    gated = (uint8_t)(gated & (uint8_t)(~MT_AUTOTILE_BLOB_NW));
  }
  return gated;
}

static bool autotile_neighbor_matches(MtTilemap2 map, CellI64 pos,
                                      MtAutoTileRule rule) {
  if (pos.col < 0 || pos.row < 0 || pos.col >= (int64_t)map.columns ||
      pos.row >= (int64_t)map.rows) {
    return rule.edge_policy == MT_AUTOTILE_EDGE_SOLID;
  }
  const size_t idx = (size_t)pos.row * (size_t)map.columns + (size_t)pos.col;
  return map.tiles[idx] == rule.match_tile;
}

static uint8_t compute_mask4(MtTilemap2 map, MtTileCoord cell,
                             MtAutoTileRule rule) {
  static const CellDelta kCardinals[4] = {
      {.dc = 0, .dr = 1},
      {.dc = 1, .dr = 0},
      {.dc = 0, .dr = -1},
      {.dc = -1, .dr = 0},
  };
  static const uint8_t kBits[4] = {
      MT_AUTOTILE_CARDINAL_N,
      MT_AUTOTILE_CARDINAL_E,
      MT_AUTOTILE_CARDINAL_S,
      MT_AUTOTILE_CARDINAL_W,
  };
  uint8_t mask = 0U;
  for (size_t i = 0U; i < 4U; ++i) {
    const CellI64 neighbor = {
        .col = (int64_t)cell.column + (int64_t)kCardinals[i].dc,
        .row = (int64_t)cell.row + (int64_t)kCardinals[i].dr,
    };
    if (autotile_neighbor_matches(map, neighbor, rule)) {
      mask = (uint8_t)(mask | kBits[i]);
    }
  }
  return mask;
}

static uint8_t compute_mask8(MtTilemap2 map, MtTileCoord cell,
                             MtAutoTileRule rule) {
  static const CellDelta kDirs[8] = {
      {.dc = 0, .dr = 1},  {.dc = 1, .dr = 1},  {.dc = 1, .dr = 0},
      {.dc = 1, .dr = -1}, {.dc = 0, .dr = -1}, {.dc = -1, .dr = -1},
      {.dc = -1, .dr = 0}, {.dc = -1, .dr = 1},
  };
  uint8_t raw = 0U;
  for (size_t i = 0U; i < 8U; ++i) {
    const CellI64 neighbor = {
        .col = (int64_t)cell.column + (int64_t)kDirs[i].dc,
        .row = (int64_t)cell.row + (int64_t)kDirs[i].dr,
    };
    if (autotile_neighbor_matches(map, neighbor, rule)) {
      raw = (uint8_t)(raw | (uint8_t)(1U << i));
    }
  }
  return gate_mask8(raw);
}

static uint64_t splitmix64_hash(MixInput input) {
  uint64_t z = ((uint64_t)input.seed << 32U) ^
               ((uint64_t)input.col * 0x9E3779B97F4A7C15ULL) ^
               ((uint64_t)input.row * 0xBF58476D1CE4E5B9ULL);
  z += 0x9E3779B97F4A7C15ULL;
  z = (z ^ (z >> 30U)) * 0xBF58476D1CE4E5B9ULL;
  z = (z ^ (z >> 27U)) * 0x94D049BB133111EBULL;
  return z ^ (z >> 31U);
}

static uint32_t pick_interior_variant(MtAutoTileRule rule,
                                      uint64_t total_weight, MixInput input) {
  const uint64_t h = splitmix64_hash(input);
  if (rule.variant_weights == NULL) {
    return rule.variant_tiles[(size_t)(h % (uint64_t)rule.variant_count)];
  }
  uint64_t target = h % total_weight;
  for (size_t i = 0U; i < rule.variant_count; ++i) {
    const uint64_t w = (uint64_t)rule.variant_weights[i];
    if (target < w) {
      return rule.variant_tiles[i];
    }
    target -= w;
  }
  return rule.variant_tiles[rule.variant_count - 1U];
}

MtResult mt_tilemap_autotile_mask4(MtTilemap2 map, MtTileCoord cell,
                                   MtAutoTileRule rule, uint8_t *out_mask) {
  if (out_mask == NULL || mt_tilemap_validate(map) != MT_SUCCESS ||
      !valid_edge_policy(rule.edge_policy)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  *out_mask = compute_mask4(map, cell, rule);
  return MT_SUCCESS;
}

MtResult mt_tilemap_autotile_mask8(MtTilemap2 map, MtTileCoord cell,
                                   MtAutoTileRule rule, uint8_t *out_mask) {
  if (out_mask == NULL || mt_tilemap_validate(map) != MT_SUCCESS ||
      !valid_edge_policy(rule.edge_policy)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  *out_mask = compute_mask8(map, cell, rule);
  return MT_SUCCESS;
}

MtResult mt_tilemap_autotile_blob47_index(uint8_t mask8, uint8_t *out_index) {
  if (out_index == NULL) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const uint8_t key = gate_mask8(mask8);
  size_t lo = 0U;
  size_t hi = (size_t)MT_AUTOTILE_47_STATES;
  while (lo < hi) {
    const size_t mid = lo + (hi - lo) / 2U;
    if (kBlob47Masks[mid] < key) {
      lo = mid + 1U;
    } else {
      hi = mid;
    }
  }
  if (lo >= (size_t)MT_AUTOTILE_47_STATES || kBlob47Masks[lo] != key) {
    return MT_ERROR_INTERNAL;
  }
  *out_index = (uint8_t)lo;
  return MT_SUCCESS;
}

MtResult mt_tilemap_autotile_apply(MtTilemap2 source, MtTileBounds region,
                                   MtAutoTileRule rule, uint32_t *out_tiles,
                                   size_t out_count) {
  if (mt_tilemap_validate(source) != MT_SUCCESS || out_tiles == NULL ||
      out_tiles == source.tiles || !valid_autotile_mode(rule.mode) ||
      !valid_edge_policy(rule.edge_policy) || rule.state_tiles == NULL) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const size_t total_cells = (size_t)source.columns * (size_t)source.rows;
  if (out_count < total_cells) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (region.min_column > region.max_column ||
      region.max_column > source.columns || region.min_row > region.max_row ||
      region.max_row > source.rows) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const size_t required_states = rule.mode == MT_AUTOTILE_MODE_4BIT
                                     ? (size_t)MT_AUTOTILE_16_STATES
                                     : (size_t)MT_AUTOTILE_47_STATES;
  if (rule.state_tile_count < required_states) {
    return MT_ERROR_INVALID_ARGUMENT;
  }

  uint64_t total_weight = 0U;
  if (rule.variant_count > 0U) {
    if (rule.variant_tiles == NULL) {
      return MT_ERROR_INVALID_ARGUMENT;
    }
    if (rule.variant_weights != NULL) {
      for (size_t i = 0U; i < rule.variant_count; ++i) {
        const uint64_t w = (uint64_t)rule.variant_weights[i];
        if (w > UINT64_MAX - total_weight) {
          return MT_ERROR_INVALID_ARGUMENT;
        }
        total_weight += w;
      }
      if (total_weight == 0U) {
        return MT_ERROR_INVALID_ARGUMENT;
      }
    }
  }

  for (uint32_t row = region.min_row; row < region.max_row; ++row) {
    for (uint32_t col = region.min_column; col < region.max_column; ++col) {
      const size_t idx = (size_t)row * (size_t)source.columns + (size_t)col;
      const uint32_t src_tile = source.tiles[idx];
      if (src_tile != rule.match_tile) {
        out_tiles[idx] = src_tile;
        continue;
      }
      const MtTileCoord coord = {.column = (int32_t)col, .row = (int32_t)row};
      uint8_t state_idx = 0U;
      bool is_interior = false;
      if (rule.mode == MT_AUTOTILE_MODE_4BIT) {
        state_idx = compute_mask4(source, coord, rule);
        is_interior = (state_idx == 0x0FU);
      } else {
        const uint8_t mask8 = compute_mask8(source, coord, rule);
        const MtResult bres =
            mt_tilemap_autotile_blob47_index(mask8, &state_idx);
        if (bres != MT_SUCCESS) {
          return bres;
        }
        is_interior = (state_idx == (uint8_t)(MT_AUTOTILE_47_STATES - 1));
      }
      uint32_t chosen = rule.state_tiles[state_idx];
      if (chosen == 0U) {
        chosen = rule.fallback_tile;
      }
      if (is_interior && rule.variant_count > 0U) {
        const uint32_t var = pick_interior_variant(
            rule, total_weight,
            (MixInput){.seed = rule.seed, .col = col, .row = row});
        if (var != 0U) {
          chosen = var;
        }
      }
      out_tiles[idx] = chosen;
    }
  }
  return MT_SUCCESS;
}

static bool valid_grid_topology(MtGridTopology topology) {
  return topology == MT_GRID_ORTHOGONAL ||
         topology == MT_GRID_ISOMETRIC_DIAMOND ||
         topology == MT_GRID_ISOMETRIC_STAGGERED ||
         topology == MT_GRID_HEX_POINTY_ODD_R ||
         topology == MT_GRID_HEX_FLAT_ODD_Q;
}

MtResult mt_grid2_validate(MtGrid2 grid) {
  if (!valid_grid_topology(grid.topology) || !vec2_is_finite(grid.origin) ||
      !vec2_is_finite(grid.tile_size) || grid.tile_size.x <= 0.0F ||
      grid.tile_size.y <= 0.0F) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  return MT_SUCCESS;
}

static bool cube_round(CubeF64 cube, AxialI64 *out_axial) {
  if (!valid_double_for_i32(cube.q) || !valid_double_for_i32(cube.r) ||
      !valid_double_for_i32(cube.s)) {
    return false;
  }
  const double rq = round(cube.q);
  const double rr = round(cube.r);
  const double rs = round(cube.s);
  const double dq = fabs(rq - cube.q);
  const double dr = fabs(rr - cube.r);
  const double ds = fabs(rs - cube.s);
  int64_t qi = (int64_t)rq;
  int64_t ri = (int64_t)rr;
  const int64_t si = (int64_t)rs;
  if (dq > dr && dq > ds) {
    qi = -ri - si;
  } else if (dr > ds) {
    ri = -qi - si;
  }
  if (!fits_i32(qi) || !fits_i32(ri)) {
    return false;
  }
  *out_axial = (AxialI64){.q = qi, .r = ri};
  return true;
}

MtResult mt_grid2_cell_to_world(MtGrid2 grid, MtTileCoord cell,
                                MtVec2 *out_center) {
  if (out_center == NULL || mt_grid2_validate(grid) != MT_SUCCESS) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const double ox = (double)grid.origin.x;
  const double oy = (double)grid.origin.y;
  const double w = (double)grid.tile_size.x;
  const double h = (double)grid.tile_size.y;
  const double c = (double)cell.column;
  const double r = (double)cell.row;
  double cx = 0.0;
  double cy = 0.0;
  switch (grid.topology) {
  case MT_GRID_ORTHOGONAL:
    cx = ox + (c + 0.5) * w;
    cy = oy + (r + 0.5) * h;
    break;
  case MT_GRID_ISOMETRIC_DIAMOND:
    cx = ox + (c - r) * 0.5 * w;
    cy = oy + (c + r) * 0.5 * h;
    break;
  case MT_GRID_ISOMETRIC_STAGGERED:
    cx = ox + (c + 0.5 * (double)is_odd_i64((int64_t)cell.row)) * w;
    cy = oy + r * 0.5 * h;
    break;
  case MT_GRID_HEX_POINTY_ODD_R:
    cx = ox + (c + 0.5 * (double)is_odd_i64((int64_t)cell.row)) * w;
    cy = oy + r * 0.75 * h;
    break;
  case MT_GRID_HEX_FLAT_ODD_Q:
    cx = ox + c * 0.75 * w;
    cy = oy + (r + 0.5 * (double)is_odd_i64((int64_t)cell.column)) * h;
    break;
  default:
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const MtVec2 center = {(float)cx, (float)cy};
  if (!vec2_is_finite(center)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  *out_center = center;
  return MT_SUCCESS;
}

MtResult mt_grid2_world_to_cell(MtGrid2 grid, MtVec2 world,
                                MtTileCoord *out_cell) {
  if (out_cell == NULL || mt_grid2_validate(grid) != MT_SUCCESS ||
      !vec2_is_finite(world)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const double dx = (double)world.x - (double)grid.origin.x;
  const double dy = (double)world.y - (double)grid.origin.y;
  const double w = (double)grid.tile_size.x;
  const double h = (double)grid.tile_size.y;
  int64_t col = 0;
  int64_t row = 0;
  switch (grid.topology) {
  case MT_GRID_ORTHOGONAL: {
    const double gx = floor(dx / w);
    const double gy = floor(dy / h);
    if (!valid_double_for_i32(gx) || !valid_double_for_i32(gy)) {
      return MT_ERROR_INVALID_ARGUMENT;
    }
    col = (int64_t)gx;
    row = (int64_t)gy;
    break;
  }
  case MT_GRID_ISOMETRIC_DIAMOND: {
    const double u = dx / (0.5 * w);
    const double v = dy / (0.5 * h);
    const double cf = 0.5 * (v + u);
    const double rf = 0.5 * (v - u);
    const double cx = floor(cf + 0.5);
    const double ry = floor(rf + 0.5);
    if (!valid_double_for_i32(cx) || !valid_double_for_i32(ry)) {
      return MT_ERROR_INVALID_ARGUMENT;
    }
    col = (int64_t)cx;
    row = (int64_t)ry;
    break;
  }
  case MT_GRID_ISOMETRIC_STAGGERED: {
    const double nx = dx / w;
    const double ny = dy / (0.5 * h);
    if (!valid_double_for_i32(nx) || !valid_double_for_i32(ny)) {
      return MT_ERROR_INVALID_ARGUMENT;
    }
    const int64_t r0 = (int64_t)floor(ny);
    const int64_t r1 = r0 + 1;
    const double odd0 = (double)is_odd_i64(r0);
    const double odd1 = (double)is_odd_i64(r1);
    const double c0f = floor(nx - 0.5 * odd0 + 0.5);
    const double c1f = floor(nx - 0.5 * odd1 + 0.5);
    if (!valid_double_for_i32(c0f) || !valid_double_for_i32(c1f)) {
      return MT_ERROR_INVALID_ARGUMENT;
    }
    const int64_t c0 = (int64_t)c0f;
    const int64_t c1 = (int64_t)c1f;
    const double d0 =
        2.0 * fabs(nx - ((double)c0 + 0.5 * odd0)) + fabs(ny - (double)r0);
    const double d1 =
        2.0 * fabs(nx - ((double)c1 + 0.5 * odd1)) + fabs(ny - (double)r1);
    if (d0 <= d1) {
      col = c0;
      row = r0;
    } else {
      col = c1;
      row = r1;
    }
    break;
  }
  case MT_GRID_HEX_POINTY_ODD_R: {
    const double px = dx / w;
    const double py = dy / h;
    const double rf = (4.0 / 3.0) * py;
    const double qf = px - 0.5 * rf;
    AxialI64 ax = {0};
    if (!cube_round((CubeF64){.q = qf, .r = rf, .s = -qf - rf}, &ax)) {
      return MT_ERROR_INVALID_ARGUMENT;
    }
    col = ax.q + floor_div2_i64(ax.r);
    row = ax.r;
    break;
  }
  case MT_GRID_HEX_FLAT_ODD_Q: {
    const double px = dx / w;
    const double py = dy / h;
    const double qf = (4.0 / 3.0) * px;
    const double rf = py - 0.5 * qf;
    AxialI64 ax = {0};
    if (!cube_round((CubeF64){.q = qf, .r = rf, .s = -qf - rf}, &ax)) {
      return MT_ERROR_INVALID_ARGUMENT;
    }
    col = ax.q;
    row = ax.r + floor_div2_i64(ax.q);
    break;
  }
  default:
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (!fits_i32(col) || !fits_i32(row)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  *out_cell = (MtTileCoord){.column = (int32_t)col, .row = (int32_t)row};
  return MT_SUCCESS;
}

MtResult mt_grid2_neighbors(MtGrid2 grid, MtTileCoord cell,
                            bool include_diagonals, MtTileCoord *out_neighbors,
                            size_t capacity, size_t *out_count) {
  if (out_neighbors == NULL || out_count == NULL ||
      mt_grid2_validate(grid) != MT_SUCCESS) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  MtTileCoord tmp[8];
  size_t needed = 0U;
  const int64_t base_c = (int64_t)cell.column;
  const int64_t base_r = (int64_t)cell.row;

  if (grid.topology == MT_GRID_ORTHOGONAL ||
      grid.topology == MT_GRID_ISOMETRIC_DIAMOND) {
    static const CellDelta kOrthoDirs[8] = {
        {.dc = 0, .dr = 1},   {.dc = 1, .dr = 0},  {.dc = 0, .dr = -1},
        {.dc = -1, .dr = 0},  {.dc = 1, .dr = 1},  {.dc = 1, .dr = -1},
        {.dc = -1, .dr = -1}, {.dc = -1, .dr = 1},
    };
    needed = include_diagonals ? 8U : 4U;
    for (size_t i = 0U; i < needed; ++i) {
      const int64_t nc = base_c + (int64_t)kOrthoDirs[i].dc;
      const int64_t nr = base_r + (int64_t)kOrthoDirs[i].dr;
      if (!fits_i32(nc) || !fits_i32(nr)) {
        return MT_ERROR_INVALID_ARGUMENT;
      }
      tmp[i] = (MtTileCoord){.column = (int32_t)nc, .row = (int32_t)nr};
    }
  } else if (grid.topology == MT_GRID_ISOMETRIC_STAGGERED) {
    const int64_t odd = is_odd_i64(base_r);
    const CellI64 stagger_dirs[8] = {
        {.col = odd, .row = 1},      {.col = odd, .row = -1},
        {.col = odd - 1, .row = -1}, {.col = odd - 1, .row = 1},
        {.col = 0, .row = 2},        {.col = 1, .row = 0},
        {.col = 0, .row = -2},       {.col = -1, .row = 0},
    };
    needed = include_diagonals ? 8U : 4U;
    for (size_t i = 0U; i < needed; ++i) {
      const int64_t nc = base_c + stagger_dirs[i].col;
      const int64_t nr = base_r + stagger_dirs[i].row;
      if (!fits_i32(nc) || !fits_i32(nr)) {
        return MT_ERROR_INVALID_ARGUMENT;
      }
      tmp[i] = (MtTileCoord){.column = (int32_t)nc, .row = (int32_t)nr};
    }
  } else {
    static const AxialI64 kHexDirs[6] = {
        {.q = 1, .r = 0},  {.q = 1, .r = -1}, {.q = 0, .r = -1},
        {.q = -1, .r = 0}, {.q = -1, .r = 1}, {.q = 0, .r = 1},
    };
    needed = 6U;
    const bool pointy = (grid.topology == MT_GRID_HEX_POINTY_ODD_R);
    const int64_t base_q = pointy ? (base_c - floor_div2_i64(base_r)) : base_c;
    const int64_t base_aq_r =
        pointy ? base_r : (base_r - floor_div2_i64(base_c));
    for (size_t i = 0U; i < needed; ++i) {
      const int64_t nq = base_q + kHexDirs[i].q;
      const int64_t nr = base_aq_r + kHexDirs[i].r;
      const int64_t nc = pointy ? (nq + floor_div2_i64(nr)) : nq;
      const int64_t nrow = pointy ? nr : (nr + floor_div2_i64(nq));
      if (!fits_i32(nc) || !fits_i32(nrow)) {
        return MT_ERROR_INVALID_ARGUMENT;
      }
      tmp[i] = (MtTileCoord){.column = (int32_t)nc, .row = (int32_t)nrow};
    }
  }

  if (capacity < needed) {
    return MT_ERROR_OUT_OF_MEMORY;
  }
  for (size_t i = 0U; i < needed; ++i) {
    out_neighbors[i] = tmp[i];
  }
  *out_count = needed;
  return MT_SUCCESS;
}

MtResult mt_grid2_cell_distance(MtGrid2 grid, MtTilePair pair,
                                uint32_t *out_distance) {
  if (out_distance == NULL || mt_grid2_validate(grid) != MT_SUCCESS) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const int64_t c1 = (int64_t)pair.from.column;
  const int64_t r1 = (int64_t)pair.from.row;
  const int64_t c2 = (int64_t)pair.to.column;
  const int64_t r2 = (int64_t)pair.to.row;
  uint64_t dist = 0U;

  if (grid.topology == MT_GRID_ORTHOGONAL ||
      grid.topology == MT_GRID_ISOMETRIC_DIAMOND) {
    const uint64_t dc = abs_diff_i64((DiffPairI64){.a = c1, .b = c2});
    const uint64_t dr = abs_diff_i64((DiffPairI64){.a = r1, .b = r2});
    if (dc > UINT64_MAX - dr) {
      return MT_ERROR_INVALID_ARGUMENT;
    }
    dist = dc + dr;
  } else if (grid.topology == MT_GRID_ISOMETRIC_STAGGERED) {
    const int64_t u1 = c1 + floor_div2_i64(r1 + 1);
    const int64_t v1 = floor_div2_i64(r1) - c1;
    const int64_t u2 = c2 + floor_div2_i64(r2 + 1);
    const int64_t v2 = floor_div2_i64(r2) - c2;
    const uint64_t du = abs_diff_i64((DiffPairI64){.a = u1, .b = u2});
    const uint64_t dv = abs_diff_i64((DiffPairI64){.a = v1, .b = v2});
    if (du > UINT64_MAX - dv) {
      return MT_ERROR_INVALID_ARGUMENT;
    }
    dist = du + dv;
  } else {
    const bool pointy = (grid.topology == MT_GRID_HEX_POINTY_ODD_R);
    const int64_t q1 = pointy ? (c1 - floor_div2_i64(r1)) : c1;
    const int64_t ar1 = pointy ? r1 : (r1 - floor_div2_i64(c1));
    const int64_t q2 = pointy ? (c2 - floor_div2_i64(r2)) : c2;
    const int64_t ar2 = pointy ? r2 : (r2 - floor_div2_i64(c2));
    const int64_t s1 = -q1 - ar1;
    const int64_t s2 = -q2 - ar2;
    const uint64_t dq = abs_diff_i64((DiffPairI64){.a = q1, .b = q2});
    const uint64_t dr = abs_diff_i64((DiffPairI64){.a = ar1, .b = ar2});
    const uint64_t ds = abs_diff_i64((DiffPairI64){.a = s1, .b = s2});
    if (dq > UINT64_MAX - dr || dq + dr > UINT64_MAX - ds) {
      return MT_ERROR_INVALID_ARGUMENT;
    }
    dist = (dq + dr + ds) / 2U;
  }

  if (dist > (uint64_t)UINT32_MAX) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  *out_distance = (uint32_t)dist;
  return MT_SUCCESS;
}

MtResult mt_grid2_sort_key(MtGrid2 grid, MtTileCoord cell, float elevation,
                           float *out_key) {
  if (out_key == NULL || !isfinite(elevation)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  MtVec2 center = {0};
  const MtResult res = mt_grid2_cell_to_world(grid, cell, &center);
  if (res != MT_SUCCESS) {
    return res;
  }
  const double raw_key =
      -(double)center.y + (double)elevation * (double)grid.tile_size.y;
  const float key = (float)raw_key;
  if (!isfinite(key)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  *out_key = key;
  return MT_SUCCESS;
}

static bool merge_tile_matches(MtTilemap2 map, BitPos pos,
                               uint32_t match_tile) {
  const uint32_t tile =
      map.tiles[(size_t)pos.row * (size_t)map.columns + (size_t)pos.col];
  return match_tile == 0U ? (tile != 0U) : (tile == match_tile);
}

static bool bit_is_set(const uint8_t *bits, size_t idx) {
  return (bits[idx >> 3U] & (uint8_t)(1U << (idx & 7U))) != 0U;
}

static void bit_set(uint8_t *bits, size_t idx) {
  bits[idx >> 3U] = (uint8_t)(bits[idx >> 3U] | (uint8_t)(1U << (idx & 7U)));
}

static MtResult rect_to_aabb(MtTilemap2 map, RectU32 rect, MtAabb2 *out_box) {
  const double x0 =
      (double)map.origin.x + (double)rect.col * (double)map.tile_size.x;
  const double y0 =
      (double)map.origin.y + (double)rect.row * (double)map.tile_size.y;
  const double x1 = x0 + (double)rect.width * (double)map.tile_size.x;
  const double y1 = y0 + (double)rect.height * (double)map.tile_size.y;
  const MtAabb2 box = {
      .min = {(float)x0, (float)y0},
      .max = {(float)x1, (float)y1},
  };
  if (!vec2_is_finite(box.min) || !vec2_is_finite(box.max) ||
      box.min.x > box.max.x || box.min.y > box.max.y) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  *out_box = box;
  return MT_SUCCESS;
}

size_t mt_tilemap_merge_scratch_bytes(MtTilemap2 map) {
  if (mt_tilemap_validate(map) != MT_SUCCESS) {
    return 0U;
  }
  const size_t total = (size_t)map.columns * (size_t)map.rows;
  return (total / 8U) + ((total % 8U) != 0U ? 1U : 0U);
}

MtResult mt_tilemap_merge_colliders(MtTilemap2 map, MtTileMergeOptions options,
                                    MtAabb2 *out_colliders, size_t capacity,
                                    size_t *out_count) {
  if (out_count == NULL || mt_tilemap_validate(map) != MT_SUCCESS ||
      options.scratch == NULL) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (out_colliders == NULL && capacity > 0U) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const size_t needed = mt_tilemap_merge_scratch_bytes(map);
  if (needed == 0U || options.scratch_bytes < needed) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  for (size_t i = 0U; i < needed; ++i) {
    options.scratch[i] = 0U;
  }

  size_t count = 0U;
  for (uint32_t row = 0U; row < map.rows; ++row) {
    for (uint32_t col = 0U; col < map.columns; ++col) {
      const size_t start_idx = (size_t)row * (size_t)map.columns + (size_t)col;
      if (bit_is_set(options.scratch, start_idx) ||
          !merge_tile_matches(map, (BitPos){.col = col, .row = row},
                              options.match_tile)) {
        continue;
      }

      uint32_t width = 1U;
      while (width < map.columns - col) {
        const uint32_t nc = col + width;
        const size_t nidx = (size_t)row * (size_t)map.columns + (size_t)nc;
        if (bit_is_set(options.scratch, nidx) ||
            !merge_tile_matches(map, (BitPos){.col = nc, .row = row},
                                options.match_tile)) {
          break;
        }
        ++width;
      }

      uint32_t height = 1U;
      while (height < map.rows - row) {
        const uint32_t nr = row + height;
        bool row_ok = true;
        for (uint32_t dx = 0U; dx < width; ++dx) {
          const uint32_t nc = col + dx;
          const size_t nidx = (size_t)nr * (size_t)map.columns + (size_t)nc;
          if (bit_is_set(options.scratch, nidx) ||
              !merge_tile_matches(map, (BitPos){.col = nc, .row = nr},
                                  options.match_tile)) {
            row_ok = false;
            break;
          }
        }
        if (!row_ok) {
          break;
        }
        ++height;
      }

      for (uint32_t dy = 0U; dy < height; ++dy) {
        const size_t base =
            (size_t)(row + dy) * (size_t)map.columns + (size_t)col;
        for (uint32_t dx = 0U; dx < width; ++dx) {
          bit_set(options.scratch, base + (size_t)dx);
        }
      }

      if (out_colliders != NULL) {
        if (count >= capacity) {
          return MT_ERROR_OUT_OF_MEMORY;
        }
        MtAabb2 box = {0};
        const MtResult bres = rect_to_aabb(
            map,
            (RectU32){.col = col, .row = row, .width = width, .height = height},
            &box);
        if (bres != MT_SUCCESS) {
          return bres;
        }
        out_colliders[count] = box;
      }
      ++count;
    }
  }

  *out_count = count;
  return MT_SUCCESS;
}
