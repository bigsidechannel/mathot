#include <limits.h>
#include <math.h>
#include <mathot/spatial2.h>
#include <stdbool.h>
#include <stdint.h>

static bool valid_aabb(MtAabb2 box) {
  return isfinite(box.min.x) && isfinite(box.min.y) && isfinite(box.max.x) &&
         isfinite(box.max.y) && box.min.x <= box.max.x &&
         box.min.y <= box.max.y;
}

static bool aabb_overlap(MtAabb2 a, MtAabb2 b) {
  return a.min.x <= b.max.x && a.max.x >= b.min.x && a.min.y <= b.max.y &&
         a.max.y >= b.min.y;
}

static bool cell_coord(float value, float cell_size, int32_t *out) {
  const double scaled = floor((double)value / (double)cell_size);
  if (!isfinite(scaled) || scaled < (double)INT32_MIN ||
      scaled > (double)INT32_MAX) {
    return false;
  }
  *out = (int32_t)scaled;
  return true;
}

static uint32_t bucket_hash(int32_t cx, int32_t cy) {
  const uint32_t h =
      ((uint32_t)cx * UINT32_C(73856093)) ^ ((uint32_t)cy * UINT32_C(19349663));
  return h & (MT_SPATIAL2_MAX_BUCKETS - 1U);
}

MtResult mt_spatial2_init(float cell_size, MtSpatialGrid2 *out) {
  if (!out || !isfinite(cell_size) || cell_size <= 0.0F) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  out->cell_size = cell_size;
  mt_spatial2_clear(out);
  return MT_SUCCESS;
}

void mt_spatial2_clear(MtSpatialGrid2 *grid) {
  if (!grid) {
    return;
  }
  grid->item_count = 0U;
  grid->link_count = 0U;
  for (uint32_t i = 0U; i < MT_SPATIAL2_MAX_BUCKETS; ++i) {
    grid->bucket_head[i] = -1;
  }
}

MtResult mt_spatial2_insert(MtSpatialGrid2 *grid, MtSpatialItem2 item) {
  if (!grid || !isfinite(grid->cell_size) || grid->cell_size <= 0.0F ||
      !valid_aabb(item.bounds) || grid->item_count > MT_SPATIAL2_MAX_ITEMS ||
      grid->link_count > MT_SPATIAL2_MAX_LINKS) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (grid->item_count == MT_SPATIAL2_MAX_ITEMS) {
    return MT_ERROR_OUT_OF_MEMORY;
  }
  int32_t min_x = 0;
  int32_t max_x = 0;
  int32_t min_y = 0;
  int32_t max_y = 0;
  if (!cell_coord(item.bounds.min.x, grid->cell_size, &min_x) ||
      !cell_coord(item.bounds.max.x, grid->cell_size, &max_x) ||
      !cell_coord(item.bounds.min.y, grid->cell_size, &min_y) ||
      !cell_coord(item.bounds.max.y, grid->cell_size, &max_y)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }

  const uint64_t span_x = (uint64_t)((int64_t)max_x - (int64_t)min_x) + 1U;
  const uint64_t span_y = (uint64_t)((int64_t)max_y - (int64_t)min_y) + 1U;
  const uint64_t remaining =
      (uint64_t)(MT_SPATIAL2_MAX_LINKS - grid->link_count);
  if (span_x > remaining || span_y > (remaining / span_x)) {
    return MT_ERROR_OUT_OF_MEMORY;
  }

  const uint32_t item_idx = grid->item_count;
  grid->items[item_idx] = item;
  grid->item_count += 1U;

  for (int64_t cy = min_y; cy <= (int64_t)max_y; ++cy) {
    for (int64_t cx = min_x; cx <= (int64_t)max_x; ++cx) {
      const uint32_t b = bucket_hash((int32_t)cx, (int32_t)cy);
      const uint32_t link_idx = grid->link_count;
      grid->link_count += 1U;
      grid->links[link_idx] = (MtSpatialLink2){
          .item_index = item_idx,
          .next_link = grid->bucket_head[b],
      };
      grid->bucket_head[b] = (int32_t)link_idx;
    }
  }
  return MT_SUCCESS;
}

MtResult mt_spatial2_query(const MtSpatialGrid2 *grid, MtSpatialQuery2 query,
                           size_t *out_count) {
  if (!grid || !out_count || !isfinite(grid->cell_size) ||
      grid->cell_size <= 0.0F || !valid_aabb(query.region) ||
      (query.max_ids > 0U && !query.out_ids) ||
      grid->item_count > MT_SPATIAL2_MAX_ITEMS ||
      grid->link_count > MT_SPATIAL2_MAX_LINKS) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (grid->item_count == 0U || query.max_ids == 0U) {
    *out_count = 0U;
    return MT_SUCCESS;
  }

  int32_t min_x = 0;
  int32_t max_x = 0;
  int32_t min_y = 0;
  int32_t max_y = 0;
  const bool coords_ok =
      cell_coord(query.region.min.x, grid->cell_size, &min_x) &&
      cell_coord(query.region.max.x, grid->cell_size, &max_x) &&
      cell_coord(query.region.min.y, grid->cell_size, &min_y) &&
      cell_coord(query.region.max.y, grid->cell_size, &max_y);

  bool use_linear = !coords_ok;
  if (coords_ok) {
    const uint64_t span_x = (uint64_t)((int64_t)max_x - (int64_t)min_x) + 1U;
    const uint64_t span_y = (uint64_t)((int64_t)max_y - (int64_t)min_y) + 1U;
    if (span_x > MT_SPATIAL2_MAX_BUCKETS ||
        span_y > ((uint64_t)MT_SPATIAL2_MAX_BUCKETS / span_x)) {
      use_linear = true;
    }
  }

  size_t found = 0U;
  if (use_linear) {
    for (uint32_t idx = 0U; idx < grid->item_count; ++idx) {
      if (aabb_overlap(grid->items[idx].bounds, query.region)) {
        query.out_ids[found] = grid->items[idx].id;
        found += 1U;
        if (found == query.max_ids) {
          break;
        }
      }
    }
    *out_count = found;
    return MT_SUCCESS;
  }

  bool seen[MT_SPATIAL2_MAX_ITEMS] = {false};
  for (int64_t cy = min_y; cy <= (int64_t)max_y; ++cy) {
    for (int64_t cx = min_x; cx <= (int64_t)max_x; ++cx) {
      const uint32_t b = bucket_hash((int32_t)cx, (int32_t)cy);
      int32_t link = grid->bucket_head[b];
      uint32_t steps = 0U;
      while (link >= 0 && (uint32_t)link < grid->link_count &&
             steps < grid->link_count) {
        ++steps;
        const uint32_t idx = grid->links[link].item_index;
        if (idx < grid->item_count && !seen[idx] &&
            aabb_overlap(grid->items[idx].bounds, query.region)) {
          seen[idx] = true;
          query.out_ids[found] = grid->items[idx].id;
          found += 1U;
          if (found == query.max_ids) {
            *out_count = found;
            return MT_SUCCESS;
          }
        }
        link = grid->links[link].next_link;
      }
    }
  }
  *out_count = found;
  return MT_SUCCESS;
}
