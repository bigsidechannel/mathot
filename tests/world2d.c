#include <mathot/mathot.h>
#include "check.h"
#include <limits.h>
#include <math.h>
#include <stdio.h>

enum {
  LAYER_COLS = 7,
  LAYER_ROWS = 5,
  STORAGE_BYTES = 256,
  MAP_COLS = 8,
  MAP_ROWS = 8,
  MAP_N = MAP_COLS * MAP_ROWS
};

typedef struct {
  uint32_t columns;
  uint32_t rows;
} Dims;

static uint8_t storage[STORAGE_BYTES];
static uint8_t storage2[STORAGE_BYTES];
static uint32_t map_tiles[MAP_N];
static uint8_t danger_storage[MAP_N];
static uint8_t small_storage[MAP_N];
static volatile uint32_t raw_enum_value = 9U;

static MtDataLayerSpec make_spec(Dims dims, uint8_t bits) {
  return (MtDataLayerSpec){
      .kind = MT_DATA_LAYER_INTGRID,
      .columns = dims.columns,
      .rows = dims.rows,
      .origin = {-3.5f, 2.25f},
      .tile_size = {2.0f, 4.0f},
      .bits_per_cell = bits,
  };
}

static uint32_t max_value_for(uint8_t bits) {
  return (bits >= 16U) ? 0xFFFFU : ((1U << bits) - 1U);
}

static MtDataLayerKind kind_from_raw(uint32_t raw) {
  return (MtDataLayerKind)raw;
}

static MtParallaxPlane plane_from_raw(uint32_t raw) {
  return (MtParallaxPlane)raw;
}

static void check_bit_widths(void) {
  static const uint8_t widths[5] = {1U, 2U, 4U, 8U, 16U};
  static const Dims dims_list[2] = {{7U, 5U}, {5U, 3U}};
  for (size_t w = 0U; w < 5U; ++w) {
    for (size_t d = 0U; d < 2U; ++d) {
      const Dims dims = dims_list[d];
      const uint8_t bits = widths[w];
      const uint32_t max_val = max_value_for(bits);
      MtDataLayer2 layer = {0};
      CHECK(mt_data_layer_init(&layer, make_spec(dims, bits), storage,
                               STORAGE_BYTES) == MT_SUCCESS);
      for (uint32_t row = 0U; row < dims.rows; ++row) {
        for (uint32_t column = 0U; column < dims.columns; ++column) {
          CHECK(mt_data_layer_set(&layer, (MtDataCellWrite){
                                              {(int32_t)column, (int32_t)row},
                                              (uint16_t)max_val,
                                          }) == MT_SUCCESS);
        }
      }
      for (uint32_t row = 0U; row < dims.rows; ++row) {
        for (uint32_t column = 0U; column < dims.columns; ++column) {
          uint16_t value = 0U;
          CHECK(mt_data_layer_get(&layer,
                                  (MtTileCoord){(int32_t)column, (int32_t)row},
                                  &value) == MT_SUCCESS);
          CHECK(value == (uint16_t)max_val);
        }
      }
      CHECK(mt_data_layer_set(&layer, (MtDataCellWrite){{3, 2}, 0U}) ==
            MT_SUCCESS);
      for (uint32_t row = 0U; row < dims.rows; ++row) {
        for (uint32_t column = 0U; column < dims.columns; ++column) {
          uint16_t value = 0U;
          CHECK(mt_data_layer_get(&layer,
                                  (MtTileCoord){(int32_t)column, (int32_t)row},
                                  &value) == MT_SUCCESS);
          const uint16_t expected =
              (column == 3U && row == 2U) ? 0U : (uint16_t)max_val;
          CHECK(value == expected);
        }
      }
      for (uint32_t row = 0U; row < dims.rows; ++row) {
        for (uint32_t column = 0U; column < dims.columns; ++column) {
          const uint16_t pattern = (uint16_t)((column + row) % (max_val + 1U));
          CHECK(mt_data_layer_set(&layer, (MtDataCellWrite){
                                              {(int32_t)column, (int32_t)row},
                                              pattern,
                                          }) == MT_SUCCESS);
        }
      }
      for (uint32_t row = 0U; row < dims.rows; ++row) {
        for (uint32_t column = 0U; column < dims.columns; ++column) {
          uint16_t value = 0U;
          CHECK(mt_data_layer_get(&layer,
                                  (MtTileCoord){(int32_t)column, (int32_t)row},
                                  &value) == MT_SUCCESS);
          CHECK(value == (uint16_t)((column + row) % (max_val + 1U)));
        }
      }
    }
  }
}

static void check_bounds(void) {
  MtDataLayer2 layer = {0};
  CHECK(mt_data_layer_init(&layer,
                           make_spec((Dims){LAYER_COLS, LAYER_ROWS}, 4U),
                           storage, STORAGE_BYTES) == MT_SUCCESS);
  static const MtTileCoord oob[4] = {
      {INT32_MIN, 0}, {INT32_MAX, 0}, {-1, 0}, {LAYER_COLS, 0}};
  for (size_t i = 0U; i < 4U; ++i) {
    uint16_t value = 0xFFFFU;
    CHECK(mt_data_layer_get(&layer, oob[i], &value) == MT_SUCCESS);
    CHECK(value == 0U);
  }
  uint16_t value = 0U;
  CHECK(mt_data_layer_get(&layer, (MtTileCoord){0, INT32_MAX}, &value) ==
        MT_SUCCESS);
  CHECK(value == 0U);
  CHECK(mt_data_layer_get(&layer, (MtTileCoord){0, INT32_MIN}, &value) ==
        MT_SUCCESS);
  CHECK(value == 0U);
  CHECK(mt_data_layer_set(&layer, (MtDataCellWrite){{-1, 0}, 1U}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_data_layer_set(&layer, (MtDataCellWrite){{LAYER_COLS, 0}, 1U}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_data_layer_set(&layer, (MtDataCellWrite){{0, LAYER_ROWS}, 1U}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_data_layer_set(&layer, (MtDataCellWrite){{0, -1}, 1U}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_data_layer_set(&layer, (MtDataCellWrite){{0, 0}, 16U}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_data_layer_set(&layer, (MtDataCellWrite){{0, 0}, 15U}) ==
        MT_SUCCESS);
  CHECK(mt_data_layer_get(&layer, (MtTileCoord){0, 0}, &value) == MT_SUCCESS);
  CHECK(value == 15U);
  CHECK(mt_data_layer_get(NULL, (MtTileCoord){0, 0}, &value) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_data_layer_get(&layer, (MtTileCoord){0, 0}, NULL) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_data_layer_set(NULL, (MtDataCellWrite){{0, 0}, 1U}) ==
        MT_ERROR_INVALID_ARGUMENT);
}

static void check_init(void) {
  MtDataLayer2 layer = {0};
  const MtDataLayerSpec spec = make_spec((Dims){LAYER_COLS, LAYER_ROWS}, 8U);
  const size_t required = mt_data_layer_required_bytes(spec);
  CHECK(required == (size_t)(LAYER_COLS * LAYER_ROWS));
  CHECK(mt_data_layer_init(NULL, spec, storage, STORAGE_BYTES) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_data_layer_init(&layer, spec, NULL, STORAGE_BYTES) ==
        MT_ERROR_INVALID_ARGUMENT);
  MtDataLayerSpec bad = spec;
  bad.columns = 0U;
  CHECK(mt_data_layer_required_bytes(bad) == 0U);
  CHECK(mt_data_layer_init(&layer, bad, storage, STORAGE_BYTES) ==
        MT_ERROR_INVALID_ARGUMENT);
  bad = spec;
  bad.columns = (uint32_t)MT_DATA_LAYER_MAX_SIDE + 1U;
  CHECK(mt_data_layer_required_bytes(bad) == 0U);
  bad = spec;
  bad.rows = 0U;
  CHECK(mt_data_layer_init(&layer, bad, storage, STORAGE_BYTES) ==
        MT_ERROR_INVALID_ARGUMENT);
  bad = spec;
  bad.bits_per_cell = 3U;
  CHECK(mt_data_layer_required_bytes(bad) == 0U);
  CHECK(mt_data_layer_init(&layer, bad, storage, STORAGE_BYTES) ==
        MT_ERROR_INVALID_ARGUMENT);
  bad = spec;
  bad.tile_size.x = 0.0f;
  CHECK(mt_data_layer_init(&layer, bad, storage, STORAGE_BYTES) ==
        MT_ERROR_INVALID_ARGUMENT);
  bad = spec;
  bad.origin.y = NAN;
  CHECK(mt_data_layer_init(&layer, bad, storage, STORAGE_BYTES) ==
        MT_ERROR_INVALID_ARGUMENT);
  bad = spec;
  bad.kind = kind_from_raw(raw_enum_value);
  CHECK(mt_data_layer_init(&layer, bad, storage, STORAGE_BYTES) ==
        MT_ERROR_INVALID_ARGUMENT);
  storage[0] = 0xABU;
  storage[1] = 0xCDU;
  CHECK(mt_data_layer_init(&layer, spec, storage, required - 1U) ==
        MT_ERROR_OUT_OF_MEMORY);
  CHECK(layer.bytes == NULL);
  CHECK(layer.byte_capacity == 0U);
  CHECK(storage[0] == 0xABU);
  CHECK(storage[1] == 0xCDU);
  CHECK(mt_data_layer_init(&layer, spec, storage, STORAGE_BYTES) == MT_SUCCESS);
  CHECK(layer.bytes == storage);
  CHECK(layer.byte_capacity == STORAGE_BYTES);
  CHECK(storage[0] == 0U);
  CHECK(storage[1] == 0U);
  CHECK(mt_data_layer_validate(&layer) == MT_SUCCESS);
  CHECK(mt_data_layer_validate(NULL) == MT_ERROR_INVALID_ARGUMENT);
  MtDataLayer2 broken = layer;
  broken.byte_capacity = required - 1U;
  CHECK(mt_data_layer_validate(&broken) == MT_ERROR_INVALID_ARGUMENT);
  broken = layer;
  broken.bytes = NULL;
  CHECK(mt_data_layer_validate(&broken) == MT_ERROR_INVALID_ARGUMENT);
  const MtDataLayerSpec huge = {
      .kind = MT_DATA_LAYER_INTGRID,
      .columns = (uint32_t)MT_DATA_LAYER_MAX_SIDE,
      .rows = (uint32_t)MT_DATA_LAYER_MAX_SIDE,
      .origin = {0.0f, 0.0f},
      .tile_size = {1.0f, 1.0f},
      .bits_per_cell = 16U,
  };
  CHECK(mt_data_layer_required_bytes(huge) ==
        (size_t)MT_DATA_LAYER_MAX_SIDE * (size_t)MT_DATA_LAYER_MAX_SIDE * 2U);
}

static void check_sample_world(void) {
  MtDataLayer2 layer = {0};
  CHECK(mt_data_layer_init(&layer,
                           make_spec((Dims){LAYER_COLS, LAYER_ROWS}, 8U),
                           storage, STORAGE_BYTES) == MT_SUCCESS);
  CHECK(mt_data_layer_set(&layer, (MtDataCellWrite){{0, 0}, 5U}) == MT_SUCCESS);
  CHECK(mt_data_layer_set(&layer, (MtDataCellWrite){{1, 1}, 9U}) == MT_SUCCESS);
  uint16_t value = 0U;
  CHECK(mt_data_layer_sample_world(&layer, (MtVec2){-3.5f, 2.25f}, &value) ==
        MT_SUCCESS);
  CHECK(value == 5U);
  CHECK(mt_data_layer_sample_world(&layer, (MtVec2){-1.5f, 6.25f}, &value) ==
        MT_SUCCESS);
  CHECK(value == 9U);
  CHECK(mt_data_layer_sample_world(&layer, (MtVec2){-1.5001f, 2.25f}, &value) ==
        MT_SUCCESS);
  CHECK(value == 5U);
  CHECK(mt_data_layer_sample_world(&layer, (MtVec2){-3.6f, 2.25f}, &value) ==
        MT_SUCCESS);
  CHECK(value == 0U);
  CHECK(mt_data_layer_sample_world(&layer, (MtVec2){-3.5f, 2.2f}, &value) ==
        MT_SUCCESS);
  CHECK(value == 0U);
  value = 0x1234U;
  CHECK(mt_data_layer_sample_world(&layer, (MtVec2){NAN, 0.0f}, &value) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(value == 0x1234U);
  CHECK(mt_data_layer_sample_world(&layer, (MtVec2){INFINITY, 0.0f}, &value) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(value == 0x1234U);
  CHECK(mt_data_layer_sample_world(&layer, (MtVec2){0.0f, -INFINITY}, &value) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(value == 0x1234U);
  CHECK(mt_data_layer_sample_world(&layer, (MtVec2){1e30f, 0.0f}, &value) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(value == 0x1234U);
  CHECK(mt_data_layer_sample_world(&layer, (MtVec2){0.0f, -1e30f}, &value) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(value == 0x1234U);
  CHECK(mt_data_layer_sample_world(&layer, (MtVec2){0.0f, 0.0f}, NULL) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_data_layer_sample_world(NULL, (MtVec2){0.0f, 0.0f}, &value) ==
        MT_ERROR_INVALID_ARGUMENT);
}

static void check_fill(void) {
  MtDataLayer2 layer = {0};
  CHECK(mt_data_layer_init(&layer,
                           make_spec((Dims){LAYER_COLS, LAYER_ROWS}, 4U),
                           storage, STORAGE_BYTES) == MT_SUCCESS);
  CHECK(mt_data_layer_fill(&layer, (MtTileBounds){1U, 1U, 4U, 3U}, 7U) ==
        MT_SUCCESS);
  for (uint32_t row = 0U; row < LAYER_ROWS; ++row) {
    for (uint32_t column = 0U; column < LAYER_COLS; ++column) {
      uint16_t value = 0U;
      CHECK(mt_data_layer_get(&layer,
                              (MtTileCoord){(int32_t)column, (int32_t)row},
                              &value) == MT_SUCCESS);
      const bool inside = column >= 1U && column < 4U && row >= 1U && row < 3U;
      CHECK(value == (inside ? 7U : 0U));
    }
  }
  CHECK(mt_data_layer_fill(&layer, (MtTileBounds){4U, 1U, 1U, 3U}, 1U) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_data_layer_fill(&layer, (MtTileBounds){1U, 3U, 4U, 1U}, 1U) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_data_layer_fill(&layer, (MtTileBounds){0U, 0U, 1U, 1U}, 16U) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_data_layer_fill(&layer, (MtTileBounds){5U, 3U, 100U, 100U}, 3U) ==
        MT_SUCCESS);
  for (uint32_t row = 0U; row < LAYER_ROWS; ++row) {
    for (uint32_t column = 0U; column < LAYER_COLS; ++column) {
      uint16_t value = 0U;
      CHECK(mt_data_layer_get(&layer,
                              (MtTileCoord){(int32_t)column, (int32_t)row},
                              &value) == MT_SUCCESS);
      const bool clamped = column >= 5U && row >= 3U;
      const bool first = column >= 1U && column < 4U && row >= 1U && row < 3U;
      CHECK(value == (clamped ? 3U : (first ? 7U : 0U)));
    }
  }
  CHECK(mt_data_layer_fill(&layer, (MtTileBounds){100U, 100U, 200U, 200U},
                           1U) == MT_SUCCESS);
  CHECK(mt_data_layer_fill(&layer, (MtTileBounds){0U, 0U, 0U, 0U}, 1U) ==
        MT_SUCCESS);
  CHECK(mt_data_layer_fill(NULL, (MtTileBounds){0U, 0U, 1U, 1U}, 1U) ==
        MT_ERROR_INVALID_ARGUMENT);
}

static uint16_t heat_at(const MtDataLayer2 *layer, int32_t column,
                        int32_t row) {
  uint16_t value = 0xFFFFU;
  CHECK(mt_data_layer_get(layer, (MtTileCoord){column, row}, &value) ==
        MT_SUCCESS);
  return value;
}

static void check_stamp_heat(void) {
  MtDataLayer2 layer = {0};
  CHECK(mt_data_layer_init(&layer, make_spec((Dims){16U, 16U}, 8U), storage,
                           STORAGE_BYTES) == MT_SUCCESS);
  CHECK(mt_data_layer_stamp_heat(&layer, (MtHeatStamp){{8, 8}, 4U, 100U}) ==
        MT_SUCCESS);
  CHECK(heat_at(&layer, 8, 8) == 100U);
  CHECK(heat_at(&layer, 9, 8) == 80U);
  CHECK(heat_at(&layer, 10, 8) == 60U);
  CHECK(heat_at(&layer, 11, 8) == 40U);
  CHECK(heat_at(&layer, 12, 8) == 20U);
  CHECK(heat_at(&layer, 13, 8) == 0U);
  CHECK(heat_at(&layer, 0, 0) == 0U);
  CHECK(heat_at(&layer, 15, 15) == 0U);
  uint16_t previous = heat_at(&layer, 8, 8);
  for (int32_t step = 1; step <= 4; ++step) {
    const uint16_t current = heat_at(&layer, 8 + step, 8);
    CHECK(current <= previous);
    previous = current;
  }
  CHECK(mt_data_layer_stamp_heat(&layer, (MtHeatStamp){{8, 8}, 4U, 100U}) ==
        MT_SUCCESS);
  CHECK(heat_at(&layer, 8, 8) == 200U);
  CHECK(mt_data_layer_stamp_heat(&layer, (MtHeatStamp){{8, 8}, 4U, 100U}) ==
        MT_SUCCESS);
  CHECK(heat_at(&layer, 8, 8) == 255U);
  CHECK(mt_data_layer_stamp_heat(
            &layer, (MtHeatStamp){{-100, -100}, 2U, 50U}) == MT_SUCCESS);
  CHECK(mt_data_layer_stamp_heat(
            &layer, (MtHeatStamp){{INT32_MIN, INT32_MIN}, 3U, 50U}) ==
        MT_SUCCESS);
  CHECK(mt_data_layer_stamp_heat(
            &layer, (MtHeatStamp){{INT32_MAX, INT32_MAX}, 3U, 50U}) ==
        MT_SUCCESS);
  CHECK(mt_data_layer_stamp_heat(
            &layer, (MtHeatStamp){{8, 8},
                                  (uint32_t)MT_DATA_LAYER_MAX_HEAT_RADIUS + 1U,
                                  1U}) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_data_layer_stamp_heat(&layer, (MtHeatStamp){{8, 8}, 1U, 256U}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_data_layer_stamp_heat(NULL, (MtHeatStamp){{0, 0}, 1U, 1U}) ==
        MT_ERROR_INVALID_ARGUMENT);
  MtDataLayer2 bits1 = {0};
  CHECK(mt_data_layer_init(&bits1, make_spec((Dims){8U, 8U}, 1U), storage2,
                           STORAGE_BYTES) == MT_SUCCESS);
  CHECK(mt_data_layer_stamp_heat(&bits1, (MtHeatStamp){{4, 4}, 2U, 1U}) ==
        MT_SUCCESS);
  CHECK(heat_at(&bits1, 4, 4) == 1U);
  CHECK(mt_data_layer_stamp_heat(&bits1, (MtHeatStamp){{4, 4}, 2U, 1U}) ==
        MT_SUCCESS);
  CHECK(heat_at(&bits1, 4, 4) == 1U);
}

static void check_flow(void) {
  CHECK((uint32_t)MT_SURFACE_NONE == 0U);
  CHECK((uint32_t)MT_SURFACE_STONE == 1U);
  CHECK((uint32_t)MT_SURFACE_GRASS == 2U);
  CHECK((uint32_t)MT_SURFACE_METAL == 3U);
  CHECK((uint32_t)MT_SURFACE_WATER == 4U);
  CHECK((uint32_t)MT_SURFACE_WOOD == 5U);
  CHECK((uint32_t)MT_SURFACE_SAND == 6U);
  CHECK((uint32_t)MT_SURFACE_ICE == 7U);
  CHECK((uint32_t)MT_SURFACE_MUD == 8U);
  static const MtVec2 expected[9] = {
      {0.0f, 0.0f},
      {0.0f, 1.0f},
      {0.7071068f, 0.7071068f},
      {1.0f, 0.0f},
      {0.7071068f, -0.7071068f},
      {0.0f, -1.0f},
      {-0.7071068f, -0.7071068f},
      {-1.0f, 0.0f},
      {-0.7071068f, 0.7071068f},
  };
  for (uint16_t code = 0U; code <= 8U; ++code) {
    MtVec2 dir = {9.0f, 9.0f};
    CHECK(mt_data_layer_flow_vector(code, &dir) == MT_SUCCESS);
    CHECK(fabsf(dir.x - expected[code].x) < 1e-5f);
    CHECK(fabsf(dir.y - expected[code].y) < 1e-5f);
    const float length = sqrtf(dir.x * dir.x + dir.y * dir.y);
    if (code == 0U) {
      CHECK(length == 0.0f);
    } else {
      CHECK(fabsf(length - 1.0f) < 1e-5f);
    }
  }
  MtVec2 dir = {9.0f, 9.0f};
  CHECK(mt_data_layer_flow_vector(9U, &dir) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(dir.x == 9.0f);
  CHECK(mt_data_layer_flow_vector(0U, NULL) == MT_ERROR_INVALID_ARGUMENT);
}

static void check_hash(void) {
  static const uint8_t widths[3] = {1U, 2U, 4U};
  for (size_t w = 0U; w < 3U; ++w) {
    const uint8_t bits = widths[w];
    MtDataLayer2 layer = {0};
    const MtDataLayerSpec spec =
        make_spec((Dims){LAYER_COLS, LAYER_ROWS}, bits);
    CHECK(mt_data_layer_init(&layer, spec, storage, STORAGE_BYTES) ==
          MT_SUCCESS);
    uint64_t first = 0U;
    uint64_t second = 0U;
    CHECK(mt_data_layer_hash(&layer, &first) == MT_SUCCESS);
    CHECK(mt_data_layer_hash(&layer, &second) == MT_SUCCESS);
    CHECK(first == second);
    const size_t required = mt_data_layer_required_bytes(spec);
    const uint64_t total_bits =
        (uint64_t)LAYER_COLS * (uint64_t)LAYER_ROWS * (uint64_t)bits;
    const size_t full_bytes = (size_t)(total_bits / 8U);
    const uint8_t tail_bits = (uint8_t)(total_bits % 8U);
    CHECK(tail_bits != 0U);
    CHECK(full_bytes < required);
    storage[full_bytes] =
        (uint8_t)(storage[full_bytes] | (uint8_t)(0xFFU << tail_bits));
    uint64_t dirty = 0U;
    CHECK(mt_data_layer_hash(&layer, &dirty) == MT_SUCCESS);
    CHECK(dirty == first);
    storage[full_bytes] = 0U;
    CHECK(mt_data_layer_set(&layer, (MtDataCellWrite){{2, 3}, 1U}) ==
          MT_SUCCESS);
    uint64_t edited = 0U;
    CHECK(mt_data_layer_hash(&layer, &edited) == MT_SUCCESS);
    CHECK(edited != first);
    CHECK(mt_data_layer_hash(NULL, &edited) == MT_ERROR_INVALID_ARGUMENT);
    CHECK(mt_data_layer_hash(&layer, NULL) == MT_ERROR_INVALID_ARGUMENT);
  }
  MtDataLayer2 left = {0};
  MtDataLayer2 right = {0};
  MtDataLayerSpec spec = make_spec((Dims){LAYER_COLS, LAYER_ROWS}, 8U);
  CHECK(mt_data_layer_init(&left, spec, storage, STORAGE_BYTES) == MT_SUCCESS);
  spec.origin.x = 0.0f;
  CHECK(mt_data_layer_init(&right, spec, storage2, STORAGE_BYTES) ==
        MT_SUCCESS);
  uint64_t left_hash = 0U;
  uint64_t right_hash = 0U;
  CHECK(mt_data_layer_hash(&left, &left_hash) == MT_SUCCESS);
  CHECK(mt_data_layer_hash(&right, &right_hash) == MT_SUCCESS);
  CHECK(left_hash != right_hash);
}

static void check_weighted_astar(void) {
  for (size_t i = 0U; i < MAP_N; ++i) {
    map_tiles[i] = 0U;
  }
  const MtTilemap2 map = {
      .tiles = map_tiles,
      .columns = MAP_COLS,
      .rows = MAP_ROWS,
      .origin = {0.0f, 0.0f},
      .tile_size = {1.0f, 1.0f},
  };
  MtDataLayer2 danger = {0};
  const MtDataLayerSpec dspec = {
      .kind = MT_DATA_LAYER_HEATMAP,
      .columns = MAP_COLS,
      .rows = MAP_ROWS,
      .origin = {0.0f, 0.0f},
      .tile_size = {1.0f, 1.0f},
      .bits_per_cell = 8U,
  };
  CHECK(mt_data_layer_init(&danger, dspec, danger_storage,
                           sizeof danger_storage) == MT_SUCCESS);
  for (int32_t row = 0; row <= 6; ++row) {
    CHECK(mt_data_layer_set(&danger, (MtDataCellWrite){{4, row}, 200U}) ==
          MT_SUCCESS);
  }
  const MtPathQuery query = {{0, 0}, {7, 0}};
  MtTileCoord path[MAP_N];
  MtTileCoord plain[MAP_N];
  size_t len = 0U;
  size_t plain_len = 0U;
  CHECK(mt_astar_tilemap(map, query, plain, MAP_N, &plain_len) == MT_SUCCESS);
  CHECK(plain_len == 8U);
  CHECK(mt_astar_tilemap_weighted(map, query, (MtPathCostOptions){NULL, 0U, 0U},
                                  path, MAP_N, &len) == MT_SUCCESS);
  CHECK(len == plain_len);
  for (size_t i = 0U; i < len; ++i) {
    CHECK(path[i].column == plain[i].column);
    CHECK(path[i].row == plain[i].row);
  }
  len = 0U;
  CHECK(mt_astar_tilemap_weighted(map, query,
                                  (MtPathCostOptions){&danger, 100U, 0U}, path,
                                  MAP_N, &len) == MT_SUCCESS);
  CHECK(len == 22U);
  CHECK(path[0].column == 0 && path[0].row == 0);
  CHECK(path[len - 1U].column == 7 && path[len - 1U].row == 0);
  for (size_t i = 0U; i < len; ++i) {
    CHECK(!(path[i].column == 4 && path[i].row <= 6));
  }
  len = 0U;
  CHECK(mt_astar_tilemap_weighted(map, query,
                                  (MtPathCostOptions){&danger, 0U, 200U}, path,
                                  MAP_N, &len) == MT_SUCCESS);
  CHECK(len == 22U);
  for (size_t i = 0U; i < len; ++i) {
    CHECK(!(path[i].column == 4 && path[i].row <= 6));
  }
  CHECK(mt_data_layer_set(&danger, (MtDataCellWrite){{0, 0}, 200U}) ==
        MT_SUCCESS);
  len = 99U;
  CHECK(mt_astar_tilemap_weighted(map, query,
                                  (MtPathCostOptions){&danger, 0U, 200U}, path,
                                  MAP_N, &len) == MT_SUCCESS);
  CHECK(len == 0U);
  CHECK(mt_data_layer_set(&danger, (MtDataCellWrite){{0, 0}, 0U}) ==
        MT_SUCCESS);
  MtDataLayer2 small = {0};
  MtDataLayerSpec sspec = dspec;
  sspec.rows = MAP_ROWS - 1U;
  CHECK(mt_data_layer_init(&small, sspec, small_storage,
                           sizeof small_storage) == MT_SUCCESS);
  len = 77U;
  CHECK(mt_astar_tilemap_weighted(map, query,
                                  (MtPathCostOptions){&small, 1U, 0U}, path,
                                  MAP_N, &len) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(len == 77U);
  MtDataLayer2 broken = danger;
  broken.bytes = NULL;
  len = 77U;
  CHECK(mt_astar_tilemap_weighted(map, query,
                                  (MtPathCostOptions){&broken, 1U, 0U}, path,
                                  MAP_N, &len) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(len == 77U);
  len = 77U;
  CHECK(mt_astar_tilemap_weighted(map, query, (MtPathCostOptions){NULL, 0U, 0U},
                                  NULL, MAP_N,
                                  &len) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(len == 77U);
  len = 77U;
  CHECK(mt_astar_tilemap_weighted(map, query, (MtPathCostOptions){NULL, 0U, 0U},
                                  path, MAP_N,
                                  NULL) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(len == 77U);
  map_tiles[7] = 1U;
  len = 0U;
  CHECK(mt_astar_tilemap_weighted(map, query, (MtPathCostOptions){NULL, 0U, 0U},
                                  path, MAP_N, &len) == MT_SUCCESS);
  CHECK(len == 0U);
  map_tiles[7] = 0U;
}

static MtParallaxLayer2 make_layer(float scroll_x, float scroll_y) {
  return (MtParallaxLayer2){
      .scroll_factor = {scroll_x, scroll_y},
      .auto_velocity = {0.0f, 0.0f},
      .tile_size = {64.0f, 64.0f},
      .offset = {0.0f, 0.0f},
      .opacity = 1.0f,
      .z_order = 0,
      .plane = MT_PARALLAX_BACKGROUND,
      .repeat_x = true,
      .repeat_y = true,
  };
}

static void check_span_coverage(MtParallaxTileSpan2 span,
                                MtParallaxView2 view) {
  const float eps = 0.1f;
  const float view_min_x = view.camera_pos.x - 0.5f * view.view_size.x;
  const float view_max_x = view.camera_pos.x + 0.5f * view.view_size.x;
  const float view_min_y = view.camera_pos.y - 0.5f * view.view_size.y;
  const float view_max_y = view.camera_pos.y + 0.5f * view.view_size.y;
  CHECK(span.count_x >= 1U);
  CHECK(span.count_y >= 1U);
  CHECK(span.origin.x <= view_min_x + eps);
  CHECK(span.origin.x + (float)span.count_x * span.tile_size.x >=
        view_max_x - eps);
  CHECK(span.origin.y <= view_min_y + eps);
  CHECK(span.origin.y + (float)span.count_y * span.tile_size.y >=
        view_max_y - eps);
}

static void check_parallax_span(void) {
  static const float scrolls[4] = {0.0f, 0.5f, 1.0f, 1.5f};
  static const MtVec2 cameras[4] = {{0.0f, 0.0f},
                                    {-100000.0f, -100000.0f},
                                    {100000.0f, 100000.0f},
                                    {123.5f, -456.25f}};
  for (size_t s = 0U; s < 4U; ++s) {
    for (size_t c = 0U; c < 4U; ++c) {
      const MtParallaxLayer2 layer = make_layer(scrolls[s], scrolls[s]);
      CHECK(mt_parallax_validate(layer) == MT_SUCCESS);
      const MtParallaxView2 view = {
          .camera_pos = cameras[c],
          .view_size = {800.0f, 600.0f},
          .elapsed_sec = 0.0f,
      };
      MtParallaxTileSpan2 span = {0};
      CHECK(mt_parallax_compute_span(layer, view, &span) == MT_SUCCESS);
      check_span_coverage(span, view);
      CHECK(span.tile_size.x == 64.0f);
      CHECK(span.tile_size.y == 64.0f);
    }
  }
  MtParallaxLayer2 moving = make_layer(0.5f, 0.5f);
  moving.auto_velocity = (MtVec2){12.0f, -8.0f};
  const MtParallaxView2 view = {
      .camera_pos = {200.0f, 100.0f},
      .view_size = {320.0f, 240.0f},
      .elapsed_sec = 2.5f,
  };
  MtParallaxTileSpan2 span = {0};
  CHECK(mt_parallax_compute_span(moving, view, &span) == MT_SUCCESS);
  check_span_coverage(span, view);
  CHECK(fabsf(span.scroll_offset.x - (100.0f + 30.0f)) < 1e-3f);
  CHECK(fabsf(span.scroll_offset.y - (50.0f - 20.0f)) < 1e-3f);
  MtParallaxLayer2 single = make_layer(0.5f, 0.5f);
  single.repeat_x = false;
  single.repeat_y = false;
  single.offset = (MtVec2){10.0f, 20.0f};
  MtParallaxTileSpan2 single_span = {0};
  CHECK(mt_parallax_compute_span(single, view, &single_span) == MT_SUCCESS);
  CHECK(single_span.count_x == 1U);
  CHECK(single_span.count_y == 1U);
  CHECK(fabsf(single_span.origin.x - (10.0f + 200.0f * 0.5f)) < 1e-3f);
  CHECK(fabsf(single_span.origin.y - (20.0f + 100.0f * 0.5f)) < 1e-3f);
  MtParallaxTileSpan2 untouched = {
      .origin = {7.0f, 7.0f},
      .tile_size = {1.0f, 1.0f},
      .count_x = 3U,
      .count_y = 3U,
      .scroll_offset = {7.0f, 7.0f},
  };
  MtParallaxView2 bad_view = view;
  bad_view.view_size.x = 0.0f;
  CHECK(mt_parallax_compute_span(moving, bad_view, &untouched) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(untouched.count_x == 3U);
  bad_view = view;
  bad_view.camera_pos.x = NAN;
  CHECK(mt_parallax_compute_span(moving, bad_view, &untouched) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(untouched.count_x == 3U);
  bad_view = view;
  bad_view.elapsed_sec = INFINITY;
  CHECK(mt_parallax_compute_span(moving, bad_view, &untouched) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(untouched.count_x == 3U);
  MtParallaxLayer2 bad_layer = make_layer(0.5f, 0.5f);
  bad_layer.opacity = 2.0f;
  CHECK(mt_parallax_validate(bad_layer) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_parallax_compute_span(bad_layer, view, &untouched) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(untouched.count_x == 3U);
  CHECK(mt_parallax_compute_span(moving, view, NULL) ==
        MT_ERROR_INVALID_ARGUMENT);
  MtParallaxLayer2 tiny = make_layer(0.0f, 0.0f);
  tiny.tile_size = (MtVec2){1e-20f, 1e-20f};
  const MtParallaxView2 wide = {
      .camera_pos = {0.0f, 0.0f},
      .view_size = {1e20f, 1e20f},
      .elapsed_sec = 0.0f,
  };
  CHECK(mt_parallax_compute_span(tiny, wide, &untouched) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(untouched.count_x == 3U);
  MtParallaxLayer2 bad_plane = make_layer(0.5f, 0.5f);
  bad_plane.plane = plane_from_raw(raw_enum_value - 2U);
  CHECK(mt_parallax_validate(bad_plane) == MT_ERROR_INVALID_ARGUMENT);
  MtParallaxLayer2 bad_tile = make_layer(0.5f, 0.5f);
  bad_tile.tile_size.y = 0.0f;
  CHECK(mt_parallax_validate(bad_tile) == MT_ERROR_INVALID_ARGUMENT);
  MtParallaxLayer2 bad_scroll = make_layer(0.5f, 0.5f);
  bad_scroll.scroll_factor.x = INFINITY;
  CHECK(mt_parallax_validate(bad_scroll) == MT_ERROR_INVALID_ARGUMENT);
}

static void check_parallax_sort(void) {
  MtParallaxLayer2 layers[6];
  for (size_t i = 0U; i < 6U; ++i) {
    layers[i] = make_layer(0.5f, 0.5f);
  }
  layers[0].plane = MT_PARALLAX_FOREGROUND;
  layers[0].z_order = 0;
  layers[1].plane = MT_PARALLAX_BACKGROUND;
  layers[1].z_order = 5;
  layers[2].plane = MT_PARALLAX_BACKGROUND;
  layers[2].z_order = -3;
  layers[3].plane = MT_PARALLAX_BACKGROUND;
  layers[3].z_order = 5;
  layers[4].plane = MT_PARALLAX_FOREGROUND;
  layers[4].z_order = -10;
  layers[5].plane = MT_PARALLAX_BACKGROUND;
  layers[5].z_order = 5;
  size_t order[6] = {0U, 0U, 0U, 0U, 0U, 0U};
  CHECK(mt_parallax_sort_order(layers, 6U, order) == MT_SUCCESS);
  static const size_t expected[6] = {2U, 1U, 3U, 5U, 4U, 0U};
  for (size_t i = 0U; i < 6U; ++i) {
    CHECK(order[i] == expected[i]);
  }
  CHECK(mt_parallax_sort_order(NULL, 0U, NULL) == MT_SUCCESS);
  size_t untouched[6] = {9U, 9U, 9U, 9U, 9U, 9U};
  MtParallaxLayer2 broken[6];
  for (size_t i = 0U; i < 6U; ++i) {
    broken[i] = layers[i];
  }
  broken[4].opacity = -0.5f;
  CHECK(mt_parallax_sort_order(broken, 6U, untouched) ==
        MT_ERROR_INVALID_ARGUMENT);
  for (size_t i = 0U; i < 6U; ++i) {
    CHECK(untouched[i] == 9U);
  }
  CHECK(mt_parallax_sort_order(NULL, 6U, untouched) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_parallax_sort_order(layers, 6U, NULL) == MT_ERROR_INVALID_ARGUMENT);
}

static bool rig_equal(MtCameraZoneRig2 a, MtCameraZoneRig2 b) {
  return a.pos.x == b.pos.x && a.pos.y == b.pos.y && a.zoom == b.zoom &&
         a.active_zone_id == b.active_zone_id &&
         a.previous_zone_id == b.previous_zone_id &&
         a.transitioning == b.transitioning &&
         a.transition_elapsed == b.transition_elapsed &&
         a.transition_duration == b.transition_duration &&
         a.blend_from_pos.x == b.blend_from_pos.x &&
         a.blend_from_pos.y == b.blend_from_pos.y &&
         a.blend_from_zoom == b.blend_from_zoom &&
         a.has_active_bounds == b.has_active_bounds;
}

static void check_camera_pick(void) {
  MtCameraZone2 zones[3] = {
      {.id = 1,
       .trigger = {{0.0f, 0.0f}, {100.0f, 100.0f}},
       .bounds = {{0.0f, 0.0f}, {200.0f, 200.0f}},
       .transition_sec = 0.5f,
       .target_zoom = 1.0f,
       .priority = 0},
      {.id = 2,
       .trigger = {{0.0f, 0.0f}, {100.0f, 100.0f}},
       .bounds = {{0.0f, 0.0f}, {200.0f, 200.0f}},
       .transition_sec = 0.5f,
       .target_zoom = 1.0f,
       .priority = 3},
      {.id = 3,
       .trigger = {{0.0f, 0.0f}, {100.0f, 100.0f}},
       .bounds = {{0.0f, 0.0f}, {200.0f, 200.0f}},
       .transition_sec = 0.5f,
       .target_zoom = 1.0f,
       .priority = 3},
  };
  size_t index = SIZE_MAX;
  CHECK(mt_camera_zone_pick(zones, 3U, (MtVec2){50.0f, 50.0f}, &index) ==
        MT_SUCCESS);
  CHECK(index == 1U);
  CHECK(mt_camera_zone_pick(zones, 3U, (MtVec2){0.0f, 0.0f}, &index) ==
        MT_SUCCESS);
  CHECK(index == 1U);
  CHECK(mt_camera_zone_pick(zones, 3U, (MtVec2){100.0f, 100.0f}, &index) ==
        MT_SUCCESS);
  CHECK(index == 1U);
  CHECK(mt_camera_zone_pick(zones, 3U, (MtVec2){150.0f, 50.0f}, &index) ==
        MT_SUCCESS);
  CHECK(index == SIZE_MAX);
  CHECK(mt_camera_zone_pick(NULL, 0U, (MtVec2){0.0f, 0.0f}, &index) ==
        MT_SUCCESS);
  CHECK(index == SIZE_MAX);
  CHECK(mt_camera_zone_pick(zones, 3U, (MtVec2){0.0f, 0.0f}, NULL) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_camera_zone_pick(NULL, 3U, (MtVec2){0.0f, 0.0f}, &index) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_camera_zone_pick(zones, 3U, (MtVec2){NAN, 0.0f}, &index) ==
        MT_ERROR_INVALID_ARGUMENT);
  MtCameraZone2 broken[3];
  for (size_t i = 0U; i < 3U; ++i) {
    broken[i] = zones[i];
  }
  broken[2].id = 0U;
  index = 42U;
  CHECK(mt_camera_zone_pick(broken, 3U, (MtVec2){50.0f, 50.0f}, &index) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(index == 42U);
  CHECK(mt_camera_zone_validate(zones[0]) == MT_SUCCESS);
  MtCameraZone2 bad = zones[0];
  bad.transition_sec = -1.0f;
  CHECK(mt_camera_zone_validate(bad) == MT_ERROR_INVALID_ARGUMENT);
  bad = zones[0];
  bad.target_zoom = -1.0f;
  CHECK(mt_camera_zone_validate(bad) == MT_ERROR_INVALID_ARGUMENT);
  bad = zones[0];
  bad.trigger.max.x = -5.0f;
  CHECK(mt_camera_zone_validate(bad) == MT_ERROR_INVALID_ARGUMENT);
  bad = zones[0];
  bad.bounds.min.y = NAN;
  CHECK(mt_camera_zone_validate(bad) == MT_ERROR_INVALID_ARGUMENT);
}

static void settle_rig(MtCameraZoneRig2 *rig, const MtCameraZone2 *zones,
                       size_t count, MtCameraZoneStep2 step) {
  for (int i = 0; i < 200 && rig->transitioning; ++i) {
    CHECK(mt_camera_zone_rig_step(rig, zones, count, step) == MT_SUCCESS);
  }
  CHECK(!rig->transitioning);
}

static void check_camera_rig(void) {
  MtCameraZoneRig2 rig = {0};
  CHECK(mt_camera_zone_rig_init(&rig, (MtVec2){50.0f, 50.0f}, 1.0f) ==
        MT_SUCCESS);
  CHECK(rig.active_zone_id == 0U);
  CHECK(rig.previous_zone_id == 0U);
  CHECK(!rig.transitioning);
  CHECK(!rig.has_active_bounds);
  CHECK(mt_camera_zone_rig_init(NULL, (MtVec2){0.0f, 0.0f}, 1.0f) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_camera_zone_rig_init(&rig, (MtVec2){0.0f, 0.0f}, 0.0f) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_camera_zone_rig_init(&rig, (MtVec2){NAN, 0.0f}, 1.0f) ==
        MT_ERROR_INVALID_ARGUMENT);
  MtCameraZone2 rooms[3] = {
      {.id = 1,
       .trigger = {{0.0f, 0.0f}, {100.0f, 100.0f}},
       .bounds = {{0.0f, 0.0f}, {200.0f, 200.0f}},
       .transition_sec = 0.5f,
       .target_zoom = 1.0f,
       .priority = 0},
      {.id = 2,
       .trigger = {{100.0f, 0.0f}, {200.0f, 100.0f}},
       .bounds = {{100.0f, 0.0f}, {300.0f, 200.0f}},
       .transition_sec = 0.5f,
       .target_zoom = 1.0f,
       .priority = 0},
      {.id = 3,
       .trigger = {{0.0f, 100.0f}, {100.0f, 200.0f}},
       .bounds = {{0.0f, 100.0f}, {200.0f, 300.0f}},
       .transition_sec = 0.5f,
       .target_zoom = 1.0f,
       .priority = 0},
  };
  MtCameraZoneStep2 step = {
      .target_pos = {50.0f, 50.0f},
      .view_world = {40.0f, 40.0f},
      .deadzone = {0.0f, 0.0f},
      .damping = 0.0f,
      .dt = 0.1f,
  };
  CHECK(mt_camera_zone_rig_init(&rig, (MtVec2){50.0f, 50.0f}, 1.0f) ==
        MT_SUCCESS);
  CHECK(mt_camera_zone_rig_step(&rig, rooms, 3U, step) == MT_SUCCESS);
  CHECK(rig.active_zone_id == 1U);
  CHECK(rig.previous_zone_id == 0U);
  CHECK(rig.transitioning);
  CHECK(rig.has_active_bounds);
  settle_rig(&rig, rooms, 3U, step);
  CHECK(rig.pos.x == 50.0f);
  CHECK(rig.pos.y == 50.0f);
  CHECK(rig.zoom == 1.0f);
  step.target_pos = (MtVec2){150.0f, 50.0f};
  CHECK(mt_camera_zone_rig_step(&rig, rooms, 3U, step) == MT_SUCCESS);
  CHECK(rig.active_zone_id == 2U);
  CHECK(rig.previous_zone_id == 1U);
  CHECK(rig.transitioning);
  CHECK(rig.pos.x > 50.0f);
  CHECK(rig.pos.x < 150.0f);
  float previous_x = rig.pos.x;
  for (int i = 0; i < 4; ++i) {
    CHECK(mt_camera_zone_rig_step(&rig, rooms, 3U, step) == MT_SUCCESS);
    CHECK(rig.pos.x >= previous_x);
    CHECK(rig.pos.x <= 150.0f);
    previous_x = rig.pos.x;
  }
  settle_rig(&rig, rooms, 3U, step);
  CHECK(rig.pos.x == 150.0f);
  CHECK(rig.pos.y == 50.0f);
  CHECK(rig.transition_elapsed == rig.transition_duration);
  MtCameraZoneRig2 snapshot = rig;
  MtCameraZoneStep2 bad_step = step;
  bad_step.dt = 0.0f;
  CHECK(mt_camera_zone_rig_step(&rig, rooms, 3U, bad_step) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(rig_equal(rig, snapshot));
  bad_step = step;
  bad_step.view_world.x = -1.0f;
  CHECK(mt_camera_zone_rig_step(&rig, rooms, 3U, bad_step) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(rig_equal(rig, snapshot));
  bad_step = step;
  bad_step.target_pos.y = INFINITY;
  CHECK(mt_camera_zone_rig_step(&rig, rooms, 3U, bad_step) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(rig_equal(rig, snapshot));
  CHECK(mt_camera_zone_rig_step(&rig, NULL, 3U, step) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(rig_equal(rig, snapshot));
  CHECK(mt_camera_zone_rig_step(NULL, rooms, 3U, step) ==
        MT_ERROR_INVALID_ARGUMENT);
  MtCameraZone2 broken[3];
  for (size_t i = 0U; i < 3U; ++i) {
    broken[i] = rooms[i];
  }
  broken[1].bounds.max.y = -1.0f;
  CHECK(mt_camera_zone_rig_step(&rig, broken, 3U, step) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(rig_equal(rig, snapshot));
  CHECK(mt_camera_zone_rig_step(&rig, rooms, 3U, step) == MT_SUCCESS);
  CHECK(rig.pos.x == 150.0f);
  CHECK(rig.pos.y == 50.0f);
  step.target_pos = (MtVec2){50.0f, 150.0f};
  CHECK(mt_camera_zone_rig_step(&rig, rooms, 3U, step) == MT_SUCCESS);
  CHECK(rig.active_zone_id == 3U);
  CHECK(rig.previous_zone_id == 2U);
  CHECK(rig.transitioning);
  const MtVec2 before = rig.pos;
  CHECK(mt_camera_zone_rig_step(&rig, rooms, 3U, step) == MT_SUCCESS);
  CHECK(rig.pos.x <= before.x);
  CHECK(rig.pos.y >= before.y);
  CHECK(rig.pos.x > 50.0f);
  CHECK(rig.pos.y < 150.0f);
  settle_rig(&rig, rooms, 3U, step);
  CHECK(rig.pos.x == 50.0f);
  CHECK(rig.pos.y == 150.0f);
  step.target_pos = (MtVec2){500.0f, 500.0f};
  CHECK(mt_camera_zone_rig_step(&rig, rooms, 3U, step) == MT_SUCCESS);
  CHECK(rig.active_zone_id == 0U);
  CHECK(rig.previous_zone_id == 3U);
  CHECK(!rig.has_active_bounds);
  CHECK(!rig.transitioning);
  CHECK(rig.pos.x == 500.0f);
  CHECK(rig.pos.y == 500.0f);
  MtCameraZone2 snap_room = {
      .id = 9,
      .trigger = {{0.0f, 0.0f}, {100.0f, 100.0f}},
      .bounds = {{0.0f, 0.0f}, {200.0f, 200.0f}},
      .transition_sec = 0.0f,
      .target_zoom = 2.0f,
      .priority = 0,
  };
  CHECK(mt_camera_zone_rig_init(&rig, (MtVec2){0.0f, 0.0f}, 1.0f) ==
        MT_SUCCESS);
  step.target_pos = (MtVec2){60.0f, 70.0f};
  CHECK(mt_camera_zone_rig_step(&rig, &snap_room, 1U, step) == MT_SUCCESS);
  CHECK(!rig.transitioning);
  CHECK(rig.active_zone_id == 9U);
  CHECK(rig.pos.x == 60.0f);
  CHECK(rig.pos.y == 70.0f);
  CHECK(rig.zoom == 2.0f);
  MtCameraZone2 narrow = {
      .id = 11,
      .trigger = {{0.0f, 0.0f}, {100.0f, 100.0f}},
      .bounds = {{0.0f, 0.0f}, {10.0f, 10.0f}},
      .transition_sec = 0.0f,
      .target_zoom = 1.0f,
      .priority = 0,
  };
  CHECK(mt_camera_zone_rig_init(&rig, (MtVec2){0.0f, 0.0f}, 1.0f) ==
        MT_SUCCESS);
  CHECK(mt_camera_zone_rig_step(&rig, &narrow, 1U, step) == MT_SUCCESS);
  CHECK(rig.pos.x == 5.0f);
  CHECK(rig.pos.y == 5.0f);
  MtCameraZone2 damped = {
      .id = 12,
      .trigger = {{0.0f, 0.0f}, {1000.0f, 1000.0f}},
      .bounds = {{0.0f, 0.0f}, {1000.0f, 1000.0f}},
      .transition_sec = 0.0f,
      .target_zoom = 0.0f,
      .priority = 0,
  };
  CHECK(mt_camera_zone_rig_init(&rig, (MtVec2){100.0f, 100.0f}, 1.0f) ==
        MT_SUCCESS);
  MtCameraZoneStep2 damped_step = {
      .target_pos = {100.0f, 100.0f},
      .view_world = {0.0f, 0.0f},
      .deadzone = {10.0f, 10.0f},
      .damping = 5.0f,
      .dt = 0.05f,
  };
  CHECK(mt_camera_zone_rig_step(&rig, &damped, 1U, damped_step) == MT_SUCCESS);
  CHECK(rig.active_zone_id == 12U);
  CHECK(rig.pos.x == 100.0f);
  damped_step.target_pos = (MtVec2){400.0f, 400.0f};
  CHECK(mt_camera_zone_rig_step(&rig, &damped, 1U, damped_step) == MT_SUCCESS);
  CHECK(rig.pos.x > 100.0f);
  CHECK(rig.pos.x < 390.0f);
  CHECK(rig.zoom == 1.0f);
  damped_step.damping = 0.0f;
  CHECK(mt_camera_zone_rig_step(&rig, &damped, 1U, damped_step) == MT_SUCCESS);
  CHECK(rig.pos.x == 390.0f);
  CHECK(rig.pos.y == 390.0f);
}

int main(void) {
  check_bit_widths();
  check_bounds();
  check_init();
  check_sample_world();
  check_fill();
  check_stamp_heat();
  check_flow();
  check_hash();
  check_weighted_astar();
  check_parallax_span();
  check_parallax_sort();
  check_camera_pick();
  check_camera_rig();
  puts("WORLD2D_TEST_OK");
  return 0;
}
