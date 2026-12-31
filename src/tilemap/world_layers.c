#include <mathot/world2d.h>
#include <math.h>

typedef struct {
  uint64_t index;
  uint8_t bits;
  uint16_t value;
} BitCellWrite;

typedef struct {
  uint64_t index;
  uint8_t bits;
} BitCellRead;

typedef union {
  float f;
  uint32_t u;
} FloatBits;

typedef struct {
  uint64_t hash;
  uint32_t value;
} HashWord;

static bool vec2_is_finite(MtVec2 v) { return isfinite(v.x) && isfinite(v.y); }

static bool data_layer_spec_valid(MtDataLayerSpec spec) {
  if ((unsigned)spec.kind > (unsigned)MT_DATA_LAYER_FLOW) {
    return false;
  }
  if (spec.columns == 0U || spec.columns > (uint32_t)MT_DATA_LAYER_MAX_SIDE) {
    return false;
  }
  if (spec.rows == 0U || spec.rows > (uint32_t)MT_DATA_LAYER_MAX_SIDE) {
    return false;
  }
  if (!vec2_is_finite(spec.origin)) {
    return false;
  }
  if (!vec2_is_finite(spec.tile_size) || spec.tile_size.x <= 0.0f ||
      spec.tile_size.y <= 0.0f) {
    return false;
  }
  switch (spec.bits_per_cell) {
  case 1U:
  case 2U:
  case 4U:
  case 8U:
  case 16U:
    return true;
  default:
    return false;
  }
}

static uint32_t data_layer_max_value(uint8_t bits) {
  if (bits >= 16U) {
    return 0xFFFFU;
  }
  return (1U << bits) - 1U;
}

static uint64_t data_layer_cell_index(MtDataLayerSpec spec, MtTileCoord cell) {
  return (uint64_t)(uint32_t)cell.row * (uint64_t)spec.columns +
         (uint64_t)(uint32_t)cell.column;
}

static bool data_layer_cell_in_bounds(MtDataLayerSpec spec, MtTileCoord cell) {
  if (cell.column < 0 || cell.row < 0) {
    return false;
  }
  return (uint32_t)cell.column < spec.columns && (uint32_t)cell.row < spec.rows;
}

static void data_layer_write_cell(uint8_t *bytes, BitCellWrite cell) {
  if (cell.bits == 16U) {
    const size_t byte_idx = (size_t)(cell.index * 2U);
    bytes[byte_idx] = (uint8_t)(cell.value & 0xFFU);
    bytes[byte_idx + 1U] = (uint8_t)(((uint32_t)cell.value >> 8U) & 0xFFU);
    return;
  }
  if (cell.bits == 8U) {
    bytes[cell.index] = (uint8_t)(cell.value & 0xFFU);
    return;
  }
  const uint64_t bit_pos = cell.index * (uint64_t)cell.bits;
  const size_t byte_idx = (size_t)(bit_pos / 8U);
  const uint8_t shift = (uint8_t)(bit_pos % 8U);
  const uint8_t mask = (uint8_t)(((1U << cell.bits) - 1U) << shift);
  const uint8_t packed = (uint8_t)(((uint32_t)cell.value << shift) & mask);
  bytes[byte_idx] = (uint8_t)(((uint32_t)bytes[byte_idx] &
                               (uint32_t)(0xFFU ^ (uint32_t)mask)) |
                              (uint32_t)packed);
}

static uint16_t data_layer_read_cell(const uint8_t *bytes, BitCellRead cell) {
  if (cell.bits == 16U) {
    const size_t byte_idx = (size_t)(cell.index * 2U);
    return (uint16_t)((uint32_t)bytes[byte_idx] |
                      ((uint32_t)bytes[byte_idx + 1U] << 8U));
  }
  if (cell.bits == 8U) {
    return (uint16_t)bytes[cell.index];
  }
  const uint64_t bit_pos = cell.index * (uint64_t)cell.bits;
  const size_t byte_idx = (size_t)(bit_pos / 8U);
  const uint8_t shift = (uint8_t)(bit_pos % 8U);
  const uint8_t mask = (uint8_t)((1U << cell.bits) - 1U);
  return (uint16_t)(((uint32_t)bytes[byte_idx] >> shift) & (uint32_t)mask);
}

static uint64_t isqrt_u64(uint64_t value) {
  uint64_t result = 0U;
  uint64_t bit = (uint64_t)1U << 62U;
  uint64_t rest = value;
  while (bit > rest) {
    bit >>= 2U;
  }
  while (bit != 0U) {
    if (rest >= result + bit) {
      rest -= result + bit;
      result = (result >> 1U) + bit;
    } else {
      result >>= 1U;
    }
    bit >>= 2U;
  }
  return result;
}

static uint64_t hash_bytes(uint64_t hash, const uint8_t *data, size_t count) {
  uint64_t h = hash;
  for (size_t i = 0U; i < count; ++i) {
    h ^= (uint64_t)data[i];
    h *= 1099511628211ULL;
  }
  return h;
}

static uint64_t hash_u32(HashWord word) {
  uint64_t h = word.hash;
  for (uint32_t i = 0U; i < 4U; ++i) {
    h ^= (uint64_t)((word.value >> (8U * i)) & 0xFFU);
    h *= 1099511628211ULL;
  }
  return h;
}

static uint32_t float_bits(float value) {
  FloatBits bits;
  bits.f = value;
  return bits.u;
}

size_t mt_data_layer_required_bytes(MtDataLayerSpec spec) {
  if (!data_layer_spec_valid(spec)) {
    return 0U;
  }
  const uint64_t cells = (uint64_t)spec.columns * (uint64_t)spec.rows;
  const uint64_t bits = (uint64_t)spec.bits_per_cell;
  if (cells > (UINT64_MAX - 7U) / bits) {
    return 0U;
  }
  const uint64_t total_bits = cells * bits;
  const uint64_t bytes = (total_bits + 7U) / 8U;
  if (bytes > (uint64_t)SIZE_MAX) {
    return 0U;
  }
  return (size_t)bytes;
}

MtResult mt_data_layer_validate(const MtDataLayer2 *layer) {
  if (layer == NULL || !data_layer_spec_valid(layer->spec) ||
      layer->bytes == NULL) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const size_t required = mt_data_layer_required_bytes(layer->spec);
  if (required == 0U || layer->byte_capacity < required) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  return MT_SUCCESS;
}

MtResult mt_data_layer_init(MtDataLayer2 *layer, MtDataLayerSpec spec,
                            uint8_t *storage, size_t storage_bytes) {
  if (layer == NULL || storage == NULL || !data_layer_spec_valid(spec)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const size_t required = mt_data_layer_required_bytes(spec);
  if (required == 0U) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (storage_bytes < required) {
    return MT_ERROR_OUT_OF_MEMORY;
  }
  for (size_t i = 0U; i < required; ++i) {
    storage[i] = 0U;
  }
  *layer = (MtDataLayer2){
      .spec = spec,
      .bytes = storage,
      .byte_capacity = storage_bytes,
  };
  return MT_SUCCESS;
}

MtResult mt_data_layer_set(MtDataLayer2 *layer, MtDataCellWrite write) {
  const MtResult res = mt_data_layer_validate(layer);
  if (res != MT_SUCCESS) {
    return res;
  }
  if (!data_layer_cell_in_bounds(layer->spec, write.cell)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if ((uint32_t)write.value > data_layer_max_value(layer->spec.bits_per_cell)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  data_layer_write_cell(
      layer->bytes, (BitCellWrite){
                        .index = data_layer_cell_index(layer->spec, write.cell),
                        .bits = layer->spec.bits_per_cell,
                        .value = write.value,
                    });
  return MT_SUCCESS;
}

MtResult mt_data_layer_get(const MtDataLayer2 *layer, MtTileCoord cell,
                           uint16_t *out_value) {
  const MtResult res = mt_data_layer_validate(layer);
  if (res != MT_SUCCESS || out_value == NULL) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (!data_layer_cell_in_bounds(layer->spec, cell)) {
    *out_value = 0U;
    return MT_SUCCESS;
  }
  *out_value = data_layer_read_cell(
      layer->bytes, (BitCellRead){
                        .index = data_layer_cell_index(layer->spec, cell),
                        .bits = layer->spec.bits_per_cell,
                    });
  return MT_SUCCESS;
}

MtResult mt_data_layer_sample_world(const MtDataLayer2 *layer, MtVec2 world,
                                    uint16_t *out_value) {
  const MtResult res = mt_data_layer_validate(layer);
  if (res != MT_SUCCESS || out_value == NULL || !vec2_is_finite(world)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const double fx = floor(((double)world.x - (double)layer->spec.origin.x) /
                          (double)layer->spec.tile_size.x);
  const double fy = floor(((double)world.y - (double)layer->spec.origin.y) /
                          (double)layer->spec.tile_size.y);
  if (!isfinite(fx) || !isfinite(fy) || fx < (double)INT32_MIN ||
      fx > (double)INT32_MAX || fy < (double)INT32_MIN ||
      fy > (double)INT32_MAX) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  return mt_data_layer_get(
      layer, (MtTileCoord){.column = (int32_t)fx, .row = (int32_t)fy},
      out_value);
}

MtResult mt_data_layer_fill(MtDataLayer2 *layer, MtTileBounds region,
                            uint16_t value) {
  const MtResult res = mt_data_layer_validate(layer);
  if (res != MT_SUCCESS) {
    return res;
  }
  if ((uint32_t)value > data_layer_max_value(layer->spec.bits_per_cell)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (region.min_column > region.max_column ||
      region.min_row > region.max_row) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  uint32_t min_c = region.min_column;
  uint32_t max_c = region.max_column;
  uint32_t min_r = region.min_row;
  uint32_t max_r = region.max_row;
  if (min_c > layer->spec.columns) {
    min_c = layer->spec.columns;
  }
  if (max_c > layer->spec.columns) {
    max_c = layer->spec.columns;
  }
  if (min_r > layer->spec.rows) {
    min_r = layer->spec.rows;
  }
  if (max_r > layer->spec.rows) {
    max_r = layer->spec.rows;
  }
  if (min_c >= max_c || min_r >= max_r) {
    return MT_SUCCESS;
  }
  for (uint32_t row = min_r; row < max_r; ++row) {
    for (uint32_t column = min_c; column < max_c; ++column) {
      data_layer_write_cell(
          layer->bytes,
          (BitCellWrite){
              .index = data_layer_cell_index(
                  layer->spec, (MtTileCoord){.column = (int32_t)column,
                                             .row = (int32_t)row}),
              .bits = layer->spec.bits_per_cell,
              .value = value,
          });
    }
  }
  return MT_SUCCESS;
}

MtResult mt_data_layer_stamp_heat(MtDataLayer2 *layer, MtHeatStamp stamp) {
  const MtResult res = mt_data_layer_validate(layer);
  if (res != MT_SUCCESS) {
    return res;
  }
  if (stamp.radius > (uint32_t)MT_DATA_LAYER_MAX_HEAT_RADIUS) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const uint32_t max_val = data_layer_max_value(layer->spec.bits_per_cell);
  if ((uint32_t)stamp.peak > max_val) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const int64_t cx = (int64_t)stamp.center.column;
  const int64_t cy = (int64_t)stamp.center.row;
  const int64_t radius = (int64_t)stamp.radius;
  const int64_t cols = (int64_t)layer->spec.columns;
  const int64_t rows = (int64_t)layer->spec.rows;
  int64_t min_c = cx - radius;
  int64_t max_c = cx + radius;
  int64_t min_r = cy - radius;
  int64_t max_r = cy + radius;
  if (min_c < 0) {
    min_c = 0;
  }
  if (min_r < 0) {
    min_r = 0;
  }
  if (max_c > cols - 1) {
    max_c = cols - 1;
  }
  if (max_r > rows - 1) {
    max_r = rows - 1;
  }
  if (min_c > max_c || min_r > max_r) {
    return MT_SUCCESS;
  }
  const uint64_t r2 = (uint64_t)stamp.radius * (uint64_t)stamp.radius;
  const uint64_t denom = (uint64_t)stamp.radius + 1U;
  for (int64_t row = min_r; row <= max_r; ++row) {
    for (int64_t column = min_c; column <= max_c; ++column) {
      const uint64_t dc = (uint64_t)(column >= cx ? column - cx : cx - column);
      const uint64_t dr = (uint64_t)(row >= cy ? row - cy : cy - row);
      const uint64_t d2 = dc * dc + dr * dr;
      if (d2 > r2) {
        continue;
      }
      const uint64_t dist = isqrt_u64(d2);
      const uint64_t delta = ((uint64_t)stamp.peak * (denom - dist)) / denom;
      const MtTileCoord cell = {.column = (int32_t)column, .row = (int32_t)row};
      const uint64_t index = data_layer_cell_index(layer->spec, cell);
      const uint32_t current = (uint32_t)data_layer_read_cell(
          layer->bytes,
          (BitCellRead){.index = index, .bits = layer->spec.bits_per_cell});
      uint32_t next = current + (uint32_t)delta;
      if (next > max_val) {
        next = max_val;
      }
      data_layer_write_cell(layer->bytes,
                            (BitCellWrite){.index = index,
                                           .bits = layer->spec.bits_per_cell,
                                           .value = (uint16_t)next});
    }
  }
  return MT_SUCCESS;
}

MtResult mt_data_layer_flow_vector(uint16_t flow_code, MtVec2 *out_dir) {
  if (out_dir == NULL || flow_code > (uint16_t)MT_FLOW_NW) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const float diag = (float)0.7071067811865476;
  MtVec2 dir = {0.0f, 0.0f};
  switch ((MtFlowDir)flow_code) {
  case MT_FLOW_NONE:
    break;
  case MT_FLOW_N:
    dir = (MtVec2){0.0f, 1.0f};
    break;
  case MT_FLOW_NE:
    dir = (MtVec2){diag, diag};
    break;
  case MT_FLOW_E:
    dir = (MtVec2){1.0f, 0.0f};
    break;
  case MT_FLOW_SE:
    dir = (MtVec2){diag, -diag};
    break;
  case MT_FLOW_S:
    dir = (MtVec2){0.0f, -1.0f};
    break;
  case MT_FLOW_SW:
    dir = (MtVec2){-diag, -diag};
    break;
  case MT_FLOW_W:
    dir = (MtVec2){-1.0f, 0.0f};
    break;
  case MT_FLOW_NW:
    dir = (MtVec2){-diag, diag};
    break;
  default:
    return MT_ERROR_INVALID_ARGUMENT;
  }
  *out_dir = dir;
  return MT_SUCCESS;
}

MtResult mt_data_layer_hash(const MtDataLayer2 *layer, uint64_t *out_hash) {
  const MtResult res = mt_data_layer_validate(layer);
  if (res != MT_SUCCESS || out_hash == NULL) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  uint64_t h = 14695981039346656037ULL;
  h = hash_u32((HashWord){.hash = h, .value = (uint32_t)layer->spec.kind});
  h = hash_u32((HashWord){.hash = h, .value = layer->spec.columns});
  h = hash_u32((HashWord){.hash = h, .value = layer->spec.rows});
  h = hash_u32(
      (HashWord){.hash = h, .value = (uint32_t)layer->spec.bits_per_cell});
  h = hash_u32(
      (HashWord){.hash = h, .value = float_bits(layer->spec.origin.x)});
  h = hash_u32(
      (HashWord){.hash = h, .value = float_bits(layer->spec.origin.y)});
  h = hash_u32(
      (HashWord){.hash = h, .value = float_bits(layer->spec.tile_size.x)});
  h = hash_u32(
      (HashWord){.hash = h, .value = float_bits(layer->spec.tile_size.y)});
  const uint64_t cells =
      (uint64_t)layer->spec.columns * (uint64_t)layer->spec.rows;
  const uint64_t total_bits = cells * (uint64_t)layer->spec.bits_per_cell;
  const size_t required = mt_data_layer_required_bytes(layer->spec);
  const size_t full_bytes = (size_t)(total_bits / 8U);
  const uint8_t tail_bits = (uint8_t)(total_bits % 8U);
  h = hash_bytes(h, layer->bytes, full_bytes);
  if (tail_bits != 0U && full_bytes < required) {
    const uint8_t mask = (uint8_t)((1U << tail_bits) - 1U);
    const uint8_t tail = (uint8_t)(layer->bytes[full_bytes] & mask);
    h = hash_bytes(h, &tail, 1U);
  }
  *out_hash = h;
  return MT_SUCCESS;
}
