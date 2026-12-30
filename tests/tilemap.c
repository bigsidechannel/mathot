#include <mathot/mathot.h>
#include "check.h"
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static bool near_f(float a, float b) { return fabsf(a - b) < 1e-5f; }

/* Yazılım referans rasterlaştırıcısı: kamera ve görünür karo kümesini
 * piksel ızgarasına çizer; tüm harita taramasıyla birebir eşleşmeli. */
static void rasterize_tiles(MtTilemap2 map, MtCamera2 camera, uint32_t width,
                            uint32_t height, MtTileBounds bounds,
                            uint32_t *pixels) {
  for (uint32_t py = 0; py < height; ++py) {
    for (uint32_t px = 0; px < width; ++px) {
      MtVec2 world = {0};
      const MtVec2 sample = {(float)px + 0.5f, (float)py + 0.5f};
      CHECK(mt_camera2_screen_to_world(camera, width, height, sample, &world) ==
            MT_SUCCESS);
      MtTileCoord cell = {0};
      CHECK(mt_tilemap_world_to_cell(map, world, &cell) == MT_SUCCESS);
      uint32_t tile = 0;
      if (cell.column >= (int32_t)bounds.min_column &&
          cell.column < (int32_t)bounds.max_column &&
          cell.row >= (int32_t)bounds.min_row &&
          cell.row < (int32_t)bounds.max_row) {
        CHECK(mt_tilemap_get(map, cell, &tile) == MT_SUCCESS);
      }
      pixels[(size_t)py * (size_t)width + (size_t)px] = tile;
    }
  }
}

static void check_cell_world_boundaries(void) {
  static const uint32_t tiles[6] = {1, 2, 3, 4, 0, 6};
  const MtTilemap2 map = {
      .tiles = tiles,
      .columns = 3,
      .rows = 2,
      .origin = {-3.0f, -2.0f},
      .tile_size = {2.0f, 2.0f},
  };
  CHECK(mt_tilemap_validate(map) == MT_SUCCESS);

  /* Alt-sol sınır dahil, üst-sağ sınır bir sonraki hücreye aittir. */
  MtTileCoord cell = {0};
  CHECK(mt_tilemap_world_to_cell(map, (MtVec2){-3.0f, -2.0f}, &cell) ==
        MT_SUCCESS);
  CHECK(cell.column == 0 && cell.row == 0);

  CHECK(mt_tilemap_world_to_cell(map, (MtVec2){-1.0f, -2.0f}, &cell) ==
        MT_SUCCESS);
  CHECK(cell.column == 1 && cell.row == 0);

  CHECK(mt_tilemap_world_to_cell(map, (MtVec2){-3.0001f, -2.0001f}, &cell) ==
        MT_SUCCESS);
  CHECK(cell.column == -1 && cell.row == -1);
  uint32_t tile = 99;
  CHECK(mt_tilemap_get(map, cell, &tile) == MT_SUCCESS);
  CHECK(tile == 0);

  CHECK(mt_tilemap_world_to_cell(map, (MtVec2){3.0f, 2.0f}, &cell) ==
        MT_SUCCESS);
  CHECK(cell.column == 3 && cell.row == 2);
  CHECK(mt_tilemap_get(map, cell, &tile) == MT_SUCCESS);
  CHECK(tile == 0);

  /* Merkez ve sınır kutusu gidiş-dönüşü */
  MtVec2 center = {0};
  MtAabb2 bounds = {0};
  CHECK(mt_tilemap_cell_to_world(map, (MtTileCoord){2, 1}, &center) ==
        MT_SUCCESS);
  CHECK(near_f(center.x, 2.0f) && near_f(center.y, 1.0f));
  CHECK(mt_tilemap_cell_bounds(map, (MtTileCoord){2, 1}, &bounds) ==
        MT_SUCCESS);
  CHECK(near_f(bounds.min.x, 1.0f) && near_f(bounds.min.y, 0.0f));
  CHECK(near_f(bounds.max.x, 3.0f) && near_f(bounds.max.y, 2.0f));
  CHECK(mt_tilemap_get(map, (MtTileCoord){2, 1}, &tile) == MT_SUCCESS);
  CHECK(tile == 6);
}

static void check_camera_visible_reference(void) {
  static const uint32_t tiles[16] = {
      1, 2, 0, 3, /* row 0 */
      4, 0, 5, 6, /* row 1 */
      0, 7, 8, 0, /* row 2 */
      9, 1, 2, 3, /* row 3 */
  };
  const MtTilemap2 map = {
      .tiles = tiles,
      .columns = 4,
      .rows = 4,
      .origin = {0.0f, 0.0f},
      .tile_size = {2.0f, 2.0f},
  };
  const MtTileBounds full = {
      .min_column = 0, .min_row = 0, .max_column = 4, .max_row = 4};
  const uint32_t width = 64;
  const uint32_t height = 48;
  uint32_t ref_pixels[64 * 48];
  uint32_t culled_pixels[64 * 48];

  const MtCamera2 cameras[] = {
      {.position = {4.0f, 4.0f}, .radians = 0.0f, .zoom = 8.0f},
      {.position = {1.5f, 2.5f}, .radians = 0.0f, .zoom = 16.0f},
      {.position = {4.0f, 4.0f}, .radians = 0.45f, .zoom = 12.0f},
      {.position = {-20.0f, -20.0f}, .radians = 0.0f, .zoom = 10.0f},
  };

  for (size_t i = 0; i < sizeof(cameras) / sizeof(cameras[0]); ++i) {
    MtTileBounds visible = {0};
    CHECK(mt_tilemap_visible_bounds(map, cameras[i], width, height, &visible) ==
          MT_SUCCESS);
    rasterize_tiles(map, cameras[i], width, height, full, ref_pixels);
    rasterize_tiles(map, cameras[i], width, height, visible, culled_pixels);
    for (size_t p = 0; p < (size_t)width * (size_t)height; ++p) {
      CHECK(culled_pixels[p] == ref_pixels[p]);
    }
    if (i == 3) {
      CHECK(visible.min_column == 0 && visible.max_column == 0);
      CHECK(visible.min_row == 0 && visible.max_row == 0);
    }
  }
}

static void check_invalid_inputs(void) {
  static const uint32_t tile = 1;
  const MtTilemap2 ok = {
      .tiles = &tile, .columns = 1, .rows = 1, .tile_size = {1, 1}};
  CHECK(mt_tilemap_validate((MtTilemap2){
            .tiles = NULL, .columns = 1, .rows = 1, .tile_size = {1, 1}}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_tilemap_validate((MtTilemap2){
            .tiles = &tile, .columns = 0, .rows = 1, .tile_size = {1, 1}}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_tilemap_validate((MtTilemap2){
            .tiles = &tile, .columns = 1, .rows = 1, .tile_size = {0, 1}}) ==
        MT_ERROR_INVALID_ARGUMENT);

  MtTileCoord coord = {.column = 7, .row = 8};
  CHECK(mt_tilemap_world_to_cell(ok, (MtVec2){NAN, 0}, &coord) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_tilemap_world_to_cell(ok, (MtVec2){0, 0}, NULL) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(coord.column == 7 && coord.row == 8);

  MtTileBounds bounds = {.min_column = 1, .max_column = 2};
  CHECK(mt_tilemap_visible_bounds(ok, (MtCamera2){.zoom = 1}, 0, 10, &bounds) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_tilemap_visible_bounds(ok, (MtCamera2){.zoom = 0}, 10, 10,
                                  &bounds) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(bounds.min_column == 1 && bounds.max_column == 2);
}

static void check_camera_boundary_clamp(void) {
  static const uint32_t tiles[32 * 20] = {0};
  const MtTilemap2 map = {
      .tiles = tiles,
      .columns = 32,
      .rows = 20,
      .origin = {-16.0f, -10.0f},
      .tile_size = {1.0f, 1.0f},
  };
  const float map_min_x = -16.0f;
  const float map_max_x = 16.0f;
  const float map_min_y = -10.0f;
  const float map_max_y = 10.0f;

  /* İç bölgedeki konum değişmemeli. */
  MtCamera2 clamped = {0};
  const MtCamera2 inside = {.position = {1.25f, -0.75f}, .zoom = 40.0f};
  CHECK(mt_tilemap_clamp_camera(map, inside, 640, 360, &clamped) == MT_SUCCESS);
  CHECK(near_f(clamped.position.x, 1.25f) &&
        near_f(clamped.position.y, -0.75f));

  /* 4 pencere oranında tüm kenar/köşe taşmalarında 4 köşe harita içinde. */
  const uint32_t sizes[4][2] = {{640, 360}, {640, 480}, {480, 480}, {360, 640}};
  const MtVec2 targets[8] = {
      {-40.0f, 0.0f},   {40.0f, 0.0f},   {0.0f, -40.0f},  {0.0f, 40.0f},
      {-40.0f, -40.0f}, {40.0f, -40.0f}, {-40.0f, 40.0f}, {40.0f, 40.0f},
  };
  for (size_t s = 0; s < 4; ++s) {
    const uint32_t w = sizes[s][0];
    const uint32_t h = sizes[s][1];
    const MtVec2 corners[4] = {
        {0.0f, 0.0f},
        {(float)w, 0.0f},
        {0.0f, (float)h},
        {(float)w, (float)h},
    };
    for (size_t t = 0; t < 8; ++t) {
      const MtCamera2 req = {.position = targets[t], .zoom = 40.0f};
      CHECK(mt_tilemap_clamp_camera(map, req, w, h, &clamped) == MT_SUCCESS);
      for (size_t c = 0; c < 4; ++c) {
        MtVec2 world = {0};
        CHECK(mt_camera2_screen_to_world(clamped, w, h, corners[c], &world) ==
              MT_SUCCESS);
        CHECK(world.x >= map_min_x - 1e-4f && world.x <= map_max_x + 1e-4f);
        CHECK(world.y >= map_min_y - 1e-4f && world.y <= map_max_y + 1e-4f);
      }
      MtTileBounds vis = {0};
      CHECK(mt_tilemap_visible_bounds(map, clamped, w, h, &vis) == MT_SUCCESS);
      CHECK(vis.min_column < vis.max_column && vis.min_row < vis.max_row);
      CHECK(vis.max_column <= map.columns && vis.max_row <= map.rows);
    }
  }

  /* Döndürülmüş kamerada (0.35 rad) da 4 köşe harita sınırını aşmamalı. */
  const MtCamera2 rot_req = {
      .position = {30.0f, 25.0f}, .radians = 0.35f, .zoom = 48.0f};
  CHECK(mt_tilemap_clamp_camera(map, rot_req, 640, 360, &clamped) ==
        MT_SUCCESS);
  const MtVec2 rc[4] = {
      {0.0f, 0.0f}, {640.0f, 0.0f}, {0.0f, 360.0f}, {640.0f, 360.0f}};
  for (size_t c = 0; c < 4; ++c) {
    MtVec2 world = {0};
    CHECK(mt_camera2_screen_to_world(clamped, 640, 360, rc[c], &world) ==
          MT_SUCCESS);
    CHECK(world.x >= map_min_x - 1e-4f && world.x <= map_max_x + 1e-4f);
    CHECK(world.y >= map_min_y - 1e-4f && world.y <= map_max_y + 1e-4f);
  }

  /* Haritadan büyük görünüm (düşük zoom) harita ortasına sabitlenir. */
  const MtCamera2 wide = {.position = {12.0f, -8.0f}, .zoom = 10.0f};
  CHECK(mt_tilemap_clamp_camera(map, wide, 640, 480, &clamped) == MT_SUCCESS);
  CHECK(near_f(clamped.position.x, 0.0f) && near_f(clamped.position.y, 0.0f));

  /* 120 adımlı yumuşak yaklaşma, kilitlenme ve dönüşte overshoot/sekme yok. */
  float prev_x = 0.0f;
  for (int i = 0; i < 120; ++i) {
    const float desired_x =
        i < 60 ? (float)i * 0.45f : (float)(119 - i) * 0.45f;
    const MtCamera2 step_req = {.position = {desired_x, 0.0f}, .zoom = 40.0f};
    CHECK(mt_tilemap_clamp_camera(map, step_req, 640, 360, &clamped) ==
          MT_SUCCESS);
    CHECK(clamped.position.x >= -8.0f - 1e-4f &&
          clamped.position.x <= 8.0f + 1e-4f);
    if (i > 0 && i < 60) {
      CHECK(clamped.position.x >= prev_x - 1e-5f);
    } else if (i >= 60) {
      CHECK(clamped.position.x <= prev_x + 1e-5f);
    }
    prev_x = clamped.position.x;
  }

  /* Geçersiz girdiler sentinel çıktıyı değiştirmemeli. */
  MtCamera2 sentinel = {
      .position = {7.0f, 8.0f}, .radians = 0.2f, .zoom = 5.0f};
  CHECK(mt_tilemap_clamp_camera(map, inside, 640, 360, NULL) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_tilemap_clamp_camera((MtTilemap2){.tiles = NULL}, inside, 640, 360,
                                &sentinel) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_tilemap_clamp_camera(map, inside, 0, 360, &sentinel) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_tilemap_clamp_camera(map, inside, 640, 0, &sentinel) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_tilemap_clamp_camera(map, (MtCamera2){.zoom = 0.0f}, 640, 360,
                                &sentinel) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_tilemap_clamp_camera(
            map, (MtCamera2){.position = {NAN, 0.0f}, .zoom = 10.0f}, 640, 360,
            &sentinel) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_tilemap_clamp_camera(
            map, (MtCamera2){.radians = INFINITY, .zoom = 10.0f}, 640, 360,
            &sentinel) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(near_f(sentinel.position.x, 7.0f) &&
        near_f(sentinel.position.y, 8.0f) && near_f(sentinel.radians, 0.2f) &&
        near_f(sentinel.zoom, 5.0f));
}

static void check_large_map_memory_and_culling(void) {
  enum { SIDE = 256 };
  const size_t total = (size_t)SIDE * (size_t)SIDE;
  uint32_t *tiles = calloc(total, sizeof(uint32_t));
  CHECK(tiles != NULL);
  for (uint32_t r = 0; r < SIDE; ++r) {
    for (uint32_t c = 0; c < SIDE; ++c) {
      tiles[(size_t)r * SIDE + c] = 1u + ((r * 31u + c * 17u) % 8u);
    }
  }
  const MtTilemap2 map = {
      .tiles = tiles,
      .columns = SIDE,
      .rows = SIDE,
      .origin = {0.0f, 0.0f},
      .tile_size = {1.0f, 1.0f},
  };
  CHECK(mt_tilemap_validate(map) == MT_SUCCESS);

  uint32_t val = 0;
  CHECK(mt_tilemap_get(map, (MtTileCoord){0, 0}, &val) == MT_SUCCESS &&
        val == tiles[0]);
  CHECK(mt_tilemap_get(map, (MtTileCoord){SIDE - 1, SIDE - 1}, &val) ==
            MT_SUCCESS &&
        val == tiles[total - 1]);
  CHECK(mt_tilemap_get(map, (MtTileCoord){128, 128}, &val) == MT_SUCCESS &&
        val == tiles[128u * SIDE + 128u]);
  CHECK(mt_tilemap_get(map, (MtTileCoord){SIDE, 0}, &val) == MT_SUCCESS &&
        val == 0u);

  const MtCamera2 cam = {.position = {128.0f, 128.0f}, .zoom = 64.0f};
  MtTileBounds vis = {0};
  CHECK(mt_tilemap_visible_bounds(map, cam, 1024, 576, &vis) == MT_SUCCESS);
  const size_t visible_cells = (size_t)(vis.max_column - vis.min_column) *
                               (size_t)(vis.max_row - vis.min_row);
  CHECK(visible_cells > 0u && visible_cells * 20u < total);
  free(tiles);
}

typedef struct {
  MtAabb2 a;
  MtAabb2 b;
} BoxPair;

static bool coord_eq(MtTilePair pair) {
  return pair.from.column == pair.to.column && pair.from.row == pair.to.row;
}

static bool point_in_box(MtVec2 pt, MtAabb2 box) {
  return pt.x > box.min.x && pt.x < box.max.x && pt.y > box.min.y &&
         pt.y < box.max.y;
}

static bool boxes_overlap_area(BoxPair pair) {
  const float ox =
      fminf(pair.a.max.x, pair.b.max.x) - fmaxf(pair.a.min.x, pair.b.min.x);
  const float oy =
      fminf(pair.a.max.y, pair.b.max.y) - fmaxf(pair.a.min.y, pair.b.min.y);
  return ox > 1e-5f && oy > 1e-5f;
}

static void check_autotile_masks_and_rules(void) {
  /* Exhaustive check over all 256 possible 8-neighbor masks. */
  bool seen[MT_AUTOTILE_47_STATES] = {false};
  size_t unique_count = 0U;
  for (uint32_t m = 0U; m < 256U; ++m) {
    uint8_t idx = 99U;
    CHECK(mt_tilemap_autotile_blob47_index((uint8_t)m, &idx) == MT_SUCCESS);
    CHECK(idx < (uint8_t)MT_AUTOTILE_47_STATES);
    if (!seen[idx]) {
      seen[idx] = true;
      ++unique_count;
    }
    /* Corner gating: diagonal without both adjacent cardinals maps identically
     * to mask without that diagonal. */
    if ((m & (MT_AUTOTILE_BLOB_N | MT_AUTOTILE_BLOB_E)) !=
        (MT_AUTOTILE_BLOB_N | MT_AUTOTILE_BLOB_E)) {
      uint8_t cleared_idx = 99U;
      const uint8_t cleared = (uint8_t)(m & (uint32_t)(~MT_AUTOTILE_BLOB_NE));
      CHECK(mt_tilemap_autotile_blob47_index(cleared, &cleared_idx) ==
            MT_SUCCESS);
      CHECK(cleared_idx == idx);
    }
    if ((m & (MT_AUTOTILE_BLOB_S | MT_AUTOTILE_BLOB_W)) !=
        (MT_AUTOTILE_BLOB_S | MT_AUTOTILE_BLOB_W)) {
      uint8_t cleared_idx = 99U;
      const uint8_t cleared = (uint8_t)(m & (uint32_t)(~MT_AUTOTILE_BLOB_SW));
      CHECK(mt_tilemap_autotile_blob47_index(cleared, &cleared_idx) ==
            MT_SUCCESS);
      CHECK(cleared_idx == idx);
    }
  }
  CHECK(unique_count == (size_t)MT_AUTOTILE_47_STATES);

  uint8_t idx0 = 99U;
  uint8_t idx255 = 0U;
  CHECK(mt_tilemap_autotile_blob47_index(0x00U, &idx0) == MT_SUCCESS &&
        idx0 == 0U);
  CHECK(mt_tilemap_autotile_blob47_index(0xFFU, &idx255) == MT_SUCCESS &&
        idx255 == (uint8_t)(MT_AUTOTILE_47_STATES - 1));
  CHECK(mt_tilemap_autotile_blob47_index(0x00U, NULL) ==
        MT_ERROR_INVALID_ARGUMENT);

  /* 5x5 map: row 0 is bottom (South), row 4 is top (North). */
  static const uint32_t src_data[25] = {
      1, 1, 1, 0, 1, /* row 0 (isolated at col 4) */
      1, 1, 1, 0, 0, /* row 1 */
      1, 1, 1, 1, 0, /* row 2 */
      1, 1, 1, 0, 0, /* row 3 (col 2, row 3 misses NE -> inner corner!) */
      1, 1, 1, 0, 0, /* row 4 */
  };
  const MtTilemap2 map = {
      .tiles = src_data,
      .columns = 5,
      .rows = 5,
      .origin = {0.0f, 0.0f},
      .tile_size = {1.0f, 1.0f},
  };
  const MtAutoTileRule empty_rule = {
      .mode = MT_AUTOTILE_MODE_BLOB47,
      .edge_policy = MT_AUTOTILE_EDGE_EMPTY,
      .match_tile = 1U,
  };
  const MtAutoTileRule solid_rule = {
      .mode = MT_AUTOTILE_MODE_BLOB47,
      .edge_policy = MT_AUTOTILE_EDGE_SOLID,
      .match_tile = 1U,
  };

  /* Isolated tile at (4, 0) has mask 0 with empty edge policy. */
  uint8_t m4 = 99U;
  uint8_t m8 = 99U;
  CHECK(mt_tilemap_autotile_mask4(map, (MtTileCoord){4, 0}, empty_rule, &m4) ==
            MT_SUCCESS &&
        m4 == 0U);
  CHECK(mt_tilemap_autotile_mask8(map, (MtTileCoord){4, 0}, empty_rule, &m8) ==
            MT_SUCCESS &&
        m8 == 0U);
  /* Corner (0, 0) differs between EMPTY and SOLID edge policies. */
  CHECK(mt_tilemap_autotile_mask4(map, (MtTileCoord){0, 0}, empty_rule, &m4) ==
            MT_SUCCESS &&
        m4 == (MT_AUTOTILE_CARDINAL_N | MT_AUTOTILE_CARDINAL_E));
  CHECK(mt_tilemap_autotile_mask4(map, (MtTileCoord){0, 0}, solid_rule, &m4) ==
            MT_SUCCESS &&
        m4 == 0x0FU);
  CHECK(mt_tilemap_autotile_mask8(map, (MtTileCoord){0, 0}, solid_rule, &m8) ==
            MT_SUCCESS &&
        m8 == 0xFFU);
  /* Inner cell (1, 1): all 8 neighbors solid -> 0xFF. */
  CHECK(mt_tilemap_autotile_mask8(map, (MtTileCoord){1, 1}, empty_rule, &m8) ==
            MT_SUCCESS &&
        m8 == 0xFFU);
  /* Cell (2, 1): N,E,S,W = N(1), E(0), S(1), W(1); NE(1) must be gated out. */
  CHECK(mt_tilemap_autotile_mask8(map, (MtTileCoord){2, 1}, empty_rule, &m8) ==
            MT_SUCCESS &&
        (m8 & MT_AUTOTILE_BLOB_NE) == 0U && (m8 & MT_AUTOTILE_BLOB_NW) != 0U &&
        (m8 & MT_AUTOTILE_BLOB_SW) != 0U && (m8 & MT_AUTOTILE_BLOB_SE) == 0U);

  /* Extreme coordinates must not trigger signed overflow UB. */
  CHECK(mt_tilemap_autotile_mask8(map, (MtTileCoord){INT32_MIN, INT32_MAX},
                                  solid_rule, &m8) == MT_SUCCESS &&
        m8 == 0xFFU);
  CHECK(mt_tilemap_autotile_mask4(map, (MtTileCoord){INT32_MAX, INT32_MIN},
                                  empty_rule, &m4) == MT_SUCCESS &&
        m4 == 0U);

  /* Apply 4-bit and blob47 rules, fallback tile, region preservation, and
   * deterministic weighted interior variants. */
  uint32_t table16[MT_AUTOTILE_16_STATES];
  for (size_t i = 0U; i < MT_AUTOTILE_16_STATES; ++i) {
    table16[i] = 100U + (uint32_t)i;
  }
  table16[0] = 0U; /* force fallback_tile */

  static const uint32_t variants[3] = {501U, 502U, 503U};
  static const uint32_t weights[3] = {1U, 3U, 6U};
  const MtAutoTileRule rule4 = {
      .mode = MT_AUTOTILE_MODE_4BIT,
      .edge_policy = MT_AUTOTILE_EDGE_EMPTY,
      .match_tile = 1U,
      .fallback_tile = 999U,
      .state_tiles = table16,
      .state_tile_count = MT_AUTOTILE_16_STATES,
      .variant_tiles = variants,
      .variant_weights = weights,
      .variant_count = 3U,
      .seed = 42U,
  };
  uint32_t out_a[25];
  uint32_t out_b[25];
  uint32_t out_c[25];
  for (size_t i = 0U; i < 25U; ++i) {
    out_a[i] = 0x5A5A5A5AU;
  }
  const MtTileBounds partial = {
      .min_column = 0U, .min_row = 0U, .max_column = 5U, .max_row = 3U};
  CHECK(mt_tilemap_autotile_apply(map, partial, rule4, out_a, 25U) ==
        MT_SUCCESS);
  CHECK(out_a[4] == 999U); /* isolated cell fell back */
  CHECK(out_a[3] == 0U);   /* non-matching cell copied */
  CHECK(out_a[15] == 0x5A5A5A5AU && out_a[24] == 0x5A5A5A5AU); /* untouched */
  CHECK(out_a[6] == 501U || out_a[6] == 502U || out_a[6] == 503U);

  /* Determinism across repeated runs & blob47 mode. */
  uint32_t table47[MT_AUTOTILE_47_STATES];
  for (size_t i = 0U; i < MT_AUTOTILE_47_STATES; ++i) {
    table47[i] = 200U + (uint32_t)i;
  }
  const MtAutoTileRule rule47_a = {
      .mode = MT_AUTOTILE_MODE_BLOB47,
      .edge_policy = MT_AUTOTILE_EDGE_EMPTY,
      .match_tile = 1U,
      .fallback_tile = 777U,
      .state_tiles = table47,
      .state_tile_count = MT_AUTOTILE_47_STATES,
      .variant_tiles = variants,
      .variant_weights = weights,
      .variant_count = 3U,
      .seed = 1234U,
  };
  MtAutoTileRule rule47_b = rule47_a;
  rule47_b.seed = 987654U;
  const MtTileBounds full = {0U, 0U, 5U, 5U};
  CHECK(mt_tilemap_autotile_apply(map, full, rule47_a, out_a, 25U) ==
        MT_SUCCESS);
  CHECK(mt_tilemap_autotile_apply(map, full, rule47_a, out_b, 25U) ==
        MT_SUCCESS);
  CHECK(memcmp(out_a, out_b, sizeof(out_a)) == 0);
  CHECK(mt_tilemap_autotile_apply(map, full, rule47_b, out_c, 25U) ==
        MT_SUCCESS);
  CHECK(out_a[4] == 200U); /* blob index 0 */
  CHECK(out_a[6] == 501U || out_a[6] == 502U || out_a[6] == 503U);

  /* Uniform variant path (variant_weights == NULL) + seed variation check. */
  bool saw_diff = false;
  for (uint32_t s = 1U; s < 32U; ++s) {
    MtAutoTileRule uniform_r = rule47_a;
    uniform_r.variant_weights = NULL;
    uniform_r.seed = s;
    CHECK(mt_tilemap_autotile_apply(map, full, uniform_r, out_b, 25U) ==
          MT_SUCCESS);
    if (out_b[6] != out_a[6]) {
      saw_diff = true;
      break;
    }
  }
  CHECK(saw_diff);

  /* Negative / error paths must leave output untouched. */
  uint32_t sentinel[25];
  for (size_t i = 0U; i < 25U; ++i) {
    sentinel[i] = 0xDEADBEEFU;
  }
  uint32_t mutable_src[25];
  for (size_t i = 0U; i < 25U; ++i) {
    mutable_src[i] = src_data[i];
  }
  const MtTilemap2 alias_map = {
      .tiles = mutable_src,
      .columns = 5,
      .rows = 5,
      .origin = {0.0f, 0.0f},
      .tile_size = {1.0f, 1.0f},
  };
  CHECK(mt_tilemap_autotile_apply(alias_map, full, rule47_a, mutable_src,
                                  25U) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_tilemap_autotile_apply(map, full, rule47_a, NULL, 25U) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_tilemap_autotile_apply(map, full, rule47_a, sentinel, 24U) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_tilemap_autotile_apply(map, (MtTileBounds){0U, 0U, 6U, 5U}, rule47_a,
                                  sentinel, 25U) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_tilemap_autotile_apply(map, (MtTileBounds){3U, 0U, 2U, 5U}, rule47_a,
                                  sentinel, 25U) == MT_ERROR_INVALID_ARGUMENT);
  MtAutoTileRule short_rule = rule47_a;
  short_rule.state_tile_count = 46U;
  CHECK(mt_tilemap_autotile_apply(map, full, short_rule, sentinel, 25U) ==
        MT_ERROR_INVALID_ARGUMENT);
  const uint32_t zero_weights[3] = {0U, 0U, 0U};
  MtAutoTileRule zero_w_rule = rule47_a;
  zero_w_rule.variant_weights = zero_weights;
  CHECK(mt_tilemap_autotile_apply(map, full, zero_w_rule, sentinel, 25U) ==
        MT_ERROR_INVALID_ARGUMENT);
  const uint32_t large_weights[3] = {UINT32_MAX, UINT32_MAX, 1U};
  MtAutoTileRule large_w_rule = rule47_a;
  large_w_rule.variant_weights = large_weights;
  CHECK(mt_tilemap_autotile_apply(map, full, large_w_rule, out_b, 25U) ==
        MT_SUCCESS);
  CHECK(out_b[6] == 501U || out_b[6] == 502U || out_b[6] == 503U);
  MtAutoTileRule null_var_rule = rule47_a;
  null_var_rule.variant_tiles = NULL;
  CHECK(mt_tilemap_autotile_apply(map, full, null_var_rule, sentinel, 25U) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(sentinel[0] == 0xDEADBEEFU && sentinel[24] == 0xDEADBEEFU);

  /* Invalid outputs for mask helpers leave sentinel untouched. */
  uint8_t mask_sentinel = 0xAAU;
  CHECK(mt_tilemap_autotile_mask4(map, (MtTileCoord){0, 0}, empty_rule, NULL) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_tilemap_autotile_mask8((MtTilemap2){.tiles = NULL},
                                  (MtTileCoord){0, 0}, empty_rule,
                                  &mask_sentinel) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mask_sentinel == 0xAAU);
}

static void check_grid2_topologies(void) {
  static const MtGridTopology kTopos[5] = {
      MT_GRID_ORTHOGONAL,          MT_GRID_ISOMETRIC_DIAMOND,
      MT_GRID_ISOMETRIC_STAGGERED, MT_GRID_HEX_POINTY_ODD_R,
      MT_GRID_HEX_FLAT_ODD_Q,
  };
  for (size_t t = 0U; t < 5U; ++t) {
    const MtGrid2 grid = {
        .topology = kTopos[t],
        .origin = {-12.5f, 7.25f},
        .tile_size = {4.0f, 2.5f},
    };
    CHECK(mt_grid2_validate(grid) == MT_SUCCESS);

    const bool is_hex = (kTopos[t] == MT_GRID_HEX_POINTY_ODD_R ||
                         kTopos[t] == MT_GRID_HEX_FLAT_ODD_Q);
    const size_t expected_base_neighbors = is_hex ? 6U : 4U;

    for (int32_t r = -6; r <= 6; ++r) {
      for (int32_t c = -6; c <= 6; ++c) {
        const MtTileCoord cell = {.column = c, .row = r};
        MtVec2 center = {0};
        MtTileCoord back = {0};
        CHECK(mt_grid2_cell_to_world(grid, cell, &center) == MT_SUCCESS);
        CHECK(mt_grid2_world_to_cell(grid, center, &back) == MT_SUCCESS);
        CHECK(coord_eq((MtTilePair){cell, back}));

        /* Slight interior jitter should still map back to the same cell. */
        const MtVec2 jitter = {center.x + 0.1f, center.y - 0.08f};
        CHECK(mt_grid2_world_to_cell(grid, jitter, &back) == MT_SUCCESS);
        CHECK(coord_eq((MtTilePair){cell, back}));

        /* Self distance is 0. */
        uint32_t d_self = 99U;
        CHECK(mt_grid2_cell_distance(grid, (MtTilePair){cell, cell}, &d_self) ==
                  MT_SUCCESS &&
              d_self == 0U);

        /* Direct neighbors: exact count, symmetry, and unit distance. */
        MtTileCoord nbs[8];
        size_t ncount = 0U;
        CHECK(mt_grid2_neighbors(grid, cell, false, nbs, 8U, &ncount) ==
              MT_SUCCESS);
        CHECK(ncount == expected_base_neighbors);
        for (size_t i = 0U; i < ncount; ++i) {
          uint32_t step_dist = 0U;
          CHECK(mt_grid2_cell_distance(grid, (MtTilePair){cell, nbs[i]},
                                       &step_dist) == MT_SUCCESS);
          CHECK(step_dist == 1U);

          MtTileCoord rev[8];
          size_t rev_count = 0U;
          CHECK(mt_grid2_neighbors(grid, nbs[i], false, rev, 8U, &rev_count) ==
                MT_SUCCESS);
          bool found_back = false;
          for (size_t j = 0U; j < rev_count; ++j) {
            if (coord_eq((MtTilePair){rev[j], cell})) {
              found_back = true;
              break;
            }
          }
          CHECK(found_back);
        }

        if (!is_hex) {
          size_t diag_count = 0U;
          CHECK(mt_grid2_neighbors(grid, cell, true, nbs, 8U, &diag_count) ==
                MT_SUCCESS);
          CHECK(diag_count == 8U);
        }
      }
    }

    /* Distance symmetry and triangle inequality across sample points. */
    const MtTileCoord a = {-3, 4};
    const MtTileCoord b = {2, -1};
    const MtTileCoord c_pt = {5, 3};
    uint32_t dab = 0U, dba = 0U, dbc = 0U, dac = 0U;
    CHECK(mt_grid2_cell_distance(grid, (MtTilePair){a, b}, &dab) == MT_SUCCESS);
    CHECK(mt_grid2_cell_distance(grid, (MtTilePair){b, a}, &dba) == MT_SUCCESS);
    CHECK(mt_grid2_cell_distance(grid, (MtTilePair){b, c_pt}, &dbc) ==
          MT_SUCCESS);
    CHECK(mt_grid2_cell_distance(grid, (MtTilePair){a, c_pt}, &dac) ==
          MT_SUCCESS);
    CHECK(dab == dba && dac <= dab + dbc);

    /* Y-sort key: south sorts after north; higher elevation sorts later. */
    float k_north = 0.0f, k_south = 0.0f, k_elev = 0.0f;
    CHECK(mt_grid2_sort_key(grid, (MtTileCoord){0, 2}, 0.0f, &k_north) ==
          MT_SUCCESS);
    CHECK(mt_grid2_sort_key(grid, (MtTileCoord){0, 0}, 0.0f, &k_south) ==
          MT_SUCCESS);
    CHECK(mt_grid2_sort_key(grid, (MtTileCoord){0, 0}, 2.0f, &k_elev) ==
          MT_SUCCESS);
    CHECK(k_south > k_north && k_elev > k_south);
  }

  /* Known multi-step distance sanity checks for hex and staggered iso. */
  const MtGrid2 hex_p = {
      .topology = MT_GRID_HEX_POINTY_ODD_R,
      .origin = {0.0f, 0.0f},
      .tile_size = {2.0f, 2.0f},
  };
  uint32_t hd = 0U;
  CHECK(mt_grid2_cell_distance(hex_p, (MtTilePair){{0, 0}, {2, 2}}, &hd) ==
            MT_SUCCESS &&
        hd == 3U);

  const MtGrid2 iso_s = {
      .topology = MT_GRID_ISOMETRIC_STAGGERED,
      .origin = {0.0f, 0.0f},
      .tile_size = {2.0f, 1.0f},
  };
  uint32_t id = 0U;
  CHECK(mt_grid2_cell_distance(iso_s, (MtTilePair){{0, 0}, {0, 2}}, &id) ==
            MT_SUCCESS &&
        id == 2U);

  /* Error and boundary paths. */
  const MtGrid2 bad_size = {
      .topology = MT_GRID_ORTHOGONAL,
      .origin = {0.0f, 0.0f},
      .tile_size = {0.0f, 1.0f},
  };
  const MtGrid2 bad_nan = {
      .topology = MT_GRID_ORTHOGONAL,
      .origin = {NAN, 0.0f},
      .tile_size = {1.0f, 1.0f},
  };
  const MtGrid2 ok_grid = {
      .topology = MT_GRID_ORTHOGONAL,
      .origin = {0.0f, 0.0f},
      .tile_size = {1.0f, 1.0f},
  };
  CHECK(mt_grid2_validate(bad_size) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_grid2_validate(bad_nan) == MT_ERROR_INVALID_ARGUMENT);
  MtTileCoord cell_sentinel = {.column = 77, .row = 88};
  CHECK(mt_grid2_world_to_cell(ok_grid, (MtVec2){NAN, 0.0f}, &cell_sentinel) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_grid2_world_to_cell(ok_grid, (MtVec2){1e20f, 0.0f},
                               &cell_sentinel) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_grid2_world_to_cell(ok_grid, (MtVec2){0.0f, 0.0f}, NULL) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(cell_sentinel.column == 77 && cell_sentinel.row == 88);

  MtTileCoord nbs[4];
  size_t count_sentinel = 99U;
  CHECK(mt_grid2_neighbors(ok_grid, (MtTileCoord){0, 0}, false, nbs, 3U,
                           &count_sentinel) == MT_ERROR_OUT_OF_MEMORY);
  CHECK(count_sentinel == 99U);
  CHECK(mt_grid2_neighbors(ok_grid, (MtTileCoord){INT32_MAX, 0}, false, nbs, 4U,
                           &count_sentinel) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(count_sentinel == 99U);

  float key_sentinel = -123.0f;
  CHECK(mt_grid2_sort_key(ok_grid, (MtTileCoord){0, 0}, NAN, &key_sentinel) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(key_sentinel == -123.0f);
}

typedef struct {
  uint32_t match_tile;
  size_t expected_max;
} MergeExpect;

static void verify_merge_exact_coverage(MtTilemap2 map, MergeExpect expect) {
  uint8_t scratch[64];
  const size_t needed = mt_tilemap_merge_scratch_bytes(map);
  CHECK(needed > 0U && needed <= sizeof(scratch));
  const MtTileMergeOptions opts = {
      .scratch = scratch,
      .scratch_bytes = sizeof(scratch),
      .match_tile = expect.match_tile,
  };

  size_t queried_count = 0U;
  CHECK(mt_tilemap_merge_colliders(map, opts, NULL, 0U, &queried_count) ==
        MT_SUCCESS);
  CHECK(queried_count <= expect.expected_max);

  MtAabb2 boxes[64];
  size_t out_count = 0U;
  CHECK(mt_tilemap_merge_colliders(map, opts, boxes, 64U, &out_count) ==
        MT_SUCCESS);
  CHECK(out_count == queried_count);

  /* No pair of merged rectangles may overlap in positive area. */
  for (size_t i = 0U; i < out_count; ++i) {
    for (size_t j = i + 1U; j < out_count; ++j) {
      CHECK(!boxes_overlap_area((BoxPair){boxes[i], boxes[j]}));
    }
  }

  /* Every cell center matches iff covered by exactly one rectangle. */
  for (uint32_t r = 0U; r < map.rows; ++r) {
    for (uint32_t c = 0U; c < map.columns; ++c) {
      const uint32_t tid = map.tiles[(size_t)r * (size_t)map.columns + c];
      const bool should_hit =
          (expect.match_tile == 0U) ? (tid != 0U) : (tid == expect.match_tile);
      MtVec2 center = {0};
      CHECK(mt_tilemap_cell_to_world(
                map, (MtTileCoord){.column = (int32_t)c, .row = (int32_t)r},
                &center) == MT_SUCCESS);
      size_t hits = 0U;
      for (size_t i = 0U; i < out_count; ++i) {
        if (point_in_box(center, boxes[i])) {
          ++hits;
        }
      }
      CHECK(hits == (should_hit ? 1U : 0U));
    }
  }
}

static void check_greedy_collider_meshing(void) {
  /* 1. Solid 8x4 block collapses to exactly 1 AABB matching exact bounds. */
  uint32_t solid[32];
  for (size_t i = 0U; i < 32U; ++i) {
    solid[i] = 1U;
  }
  const MtTilemap2 solid_map = {
      .tiles = solid,
      .columns = 8U,
      .rows = 4U,
      .origin = {-4.0f, 2.0f},
      .tile_size = {2.0f, 1.5f},
  };
  uint8_t scratch[16];
  MtAabb2 boxes[32];
  size_t count = 0U;
  const MtTileMergeOptions solid_opts = {
      .scratch = scratch,
      .scratch_bytes = sizeof(scratch),
      .match_tile = 0U,
  };
  CHECK(mt_tilemap_merge_colliders(solid_map, solid_opts, boxes, 32U, &count) ==
        MT_SUCCESS);
  CHECK(count == 1U);
  CHECK(near_f(boxes[0].min.x, -4.0f) && near_f(boxes[0].min.y, 2.0f) &&
        near_f(boxes[0].max.x, 12.0f) && near_f(boxes[0].max.y, 8.0f));

  /* 2. L-shape, U-shape with hole, checkerboard, and match_tile filter. */
  static const uint32_t shapes[25] = {
      1, 1, 1, 2, 2, 1, 0, 1, 2, 2, 1, 0, 1, 0, 1, 1, 1, 1, 0, 0, 0, 1, 0, 1, 0,
  };
  const MtTilemap2 shape_map = {
      .tiles = shapes,
      .columns = 5U,
      .rows = 5U,
      .origin = {0.0f, 0.0f},
      .tile_size = {1.0f, 1.0f},
  };
  verify_merge_exact_coverage(
      shape_map, (MergeExpect){.match_tile = 0U, .expected_max = 8U});
  verify_merge_exact_coverage(
      shape_map, (MergeExpect){.match_tile = 2U, .expected_max = 1U});

  static const uint32_t checker[16] = {
      1, 0, 1, 0, 0, 1, 0, 1, 1, 0, 1, 0, 0, 1, 0, 1,
  };
  const MtTilemap2 checker_map = {
      .tiles = checker,
      .columns = 4U,
      .rows = 4U,
      .origin = {1.0f, 1.0f},
      .tile_size = {1.0f, 1.0f},
  };
  verify_merge_exact_coverage(
      checker_map, (MergeExpect){.match_tile = 0U, .expected_max = 8U});

  /* 3. Empty map returns 0 colliders. */
  static const uint32_t empty[9] = {0};
  const MtTilemap2 empty_map = {
      .tiles = empty,
      .columns = 3U,
      .rows = 3U,
      .origin = {0.0f, 0.0f},
      .tile_size = {1.0f, 1.0f},
  };
  size_t empty_count = 77U;
  CHECK(mt_tilemap_merge_colliders(empty_map, solid_opts, boxes, 4U,
                                   &empty_count) == MT_SUCCESS &&
        empty_count == 0U);

  /* 4. Error paths preserve sentinel output count. */
  CHECK(mt_tilemap_merge_scratch_bytes((MtTilemap2){.tiles = NULL}) == 0U);
  size_t count_sentinel = 55U;
  CHECK(mt_tilemap_merge_colliders(
            shape_map,
            (MtTileMergeOptions){.scratch = NULL, .scratch_bytes = 64U}, boxes,
            16U, &count_sentinel) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_tilemap_merge_colliders(
            shape_map,
            (MtTileMergeOptions){.scratch = scratch, .scratch_bytes = 1U},
            boxes, 16U, &count_sentinel) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_tilemap_merge_colliders(shape_map, solid_opts, NULL, 4U,
                                   &count_sentinel) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_tilemap_merge_colliders(checker_map, solid_opts, boxes, 2U,
                                   &count_sentinel) == MT_ERROR_OUT_OF_MEMORY);
  CHECK(count_sentinel == 55U);
}

int main(void) {
  check_cell_world_boundaries();
  check_camera_visible_reference();
  check_camera_boundary_clamp();
  check_large_map_memory_and_culling();
  check_autotile_masks_and_rules();
  check_grid2_topologies();
  check_greedy_collider_meshing();
  check_invalid_inputs();
  return 0;
}
