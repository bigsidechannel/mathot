#include <mathot/mathot.h>
#include "check.h"
#include <math.h>
#include <stdint.h>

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

int main(void) {
  check_cell_world_boundaries();
  check_camera_visible_reference();
  check_invalid_inputs();
  return 0;
}
