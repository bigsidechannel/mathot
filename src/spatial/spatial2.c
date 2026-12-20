#include <math.h>
#include <mathot/spatial2.h>
#include <stdbool.h>

static bool valid_aabb(MtAabb2 box) {
  return isfinite(box.min.x) && isfinite(box.min.y) && isfinite(box.max.x) &&
         isfinite(box.max.y) && box.min.x <= box.max.x &&
         box.min.y <= box.max.y;
}

static bool aabb_overlap(MtAabb2 a, MtAabb2 b) {
  return a.min.x <= b.max.x && a.max.x >= b.min.x && a.min.y <= b.max.y &&
         a.max.y >= b.min.y;
}

static int32_t cell_coord(float value, float cell_size) {
  return (int32_t)floorf(value / cell_size);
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
      !valid_aabb(item.bounds)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (grid->item_count >= MT_SPATIAL2_MAX_ITEMS) {
    return MT_ERROR_OUT_OF_MEMORY;
  }
  const int32_t min_x = cell_coord(item.bounds.min.x, grid->cell_size);
  const int32_t max_x = cell_coord(item.bounds.max.x, grid->cell_size);
  const int32_t min_y = cell_coord(item.bounds.min.y, grid->cell_size);
  const int32_t max_y = cell_coord(item.bounds.max.y, grid->cell_size);

  const uint32_t item_idx = grid->item_count;
  uint32_t needed = 0U;
  for (int32_t cy = min_y; cy <= max_y; ++cy) {
    for (int32_t cx = min_x; cx <= max_x; ++cx) {
      ++needed;
      if ((grid->link_count + needed) > MT_SPATIAL2_MAX_LINKS) {
        return MT_ERROR_OUT_OF_MEMORY;
      }
    }
  }

  grid->items[item_idx] = item;
  grid->item_count += 1U;

  for (int32_t cy = min_y; cy <= max_y; ++cy) {
    for (int32_t cx = min_x; cx <= max_x; ++cx) {
      const uint32_t b = bucket_hash(cx, cy);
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
      (query.max_ids > 0U && !query.out_ids)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  bool seen[MT_SPATIAL2_MAX_ITEMS] = {false};
  const int32_t min_x = cell_coord(query.region.min.x, grid->cell_size);
  const int32_t max_x = cell_coord(query.region.max.x, grid->cell_size);
  const int32_t min_y = cell_coord(query.region.min.y, grid->cell_size);
  const int32_t max_y = cell_coord(query.region.max.y, grid->cell_size);

  size_t found = 0U;
  for (int32_t cy = min_y; cy <= max_y; ++cy) {
    for (int32_t cx = min_x; cx <= max_x; ++cx) {
      const uint32_t b = bucket_hash(cx, cy);
      int32_t link = grid->bucket_head[b];
      while (link >= 0 && (uint32_t)link < grid->link_count) {
        const uint32_t idx = grid->links[link].item_index;
        if (idx < grid->item_count && !seen[idx] &&
            aabb_overlap(grid->items[idx].bounds, query.region)) {
          seen[idx] = true;
          if (found < query.max_ids) {
            query.out_ids[found] = grid->items[idx].id;
            found += 1U;
          }
        }
        link = grid->links[link].next_link;
      }
    }
  }
  *out_count = found;
  return MT_SUCCESS;
}
