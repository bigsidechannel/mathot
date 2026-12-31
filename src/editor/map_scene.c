#include "map_internal.h"

typedef struct {
  void *data;
  uint32_t *capacity;
  size_t stride;
  uint32_t count, limit;
} Storage;

static void *reserve(MtMap2D *map, Storage s) {
  if (s.count >= s.limit) {
    unsupported(map, "Map exceeds the scene item limit.");
    return NULL;
  }
  if (s.count < *s.capacity)
    return s.data;
  const uint32_t capacity = *s.capacity ? *s.capacity * 2 : 32;
  void *next = realloc(s.data, capacity * s.stride);
  if (!next) {
    map_fail(map, MT_ERROR_OUT_OF_MEMORY, "Cannot allocate map items.");
    return NULL;
  }
  *s.capacity = capacity;
  return next;
}

/* Consecutive chunks preserve authoring order, including stacked tiles.
 * Rejection tests use one bounding box per 64 entries. No frame allocation. */
enum { MAP_BLOCK = 64 };

static MtAabb2 rect_box(MtRect r) {
  return (MtAabb2){{r.x, r.y}, {r.x + r.width, r.y + r.height}};
}

static bool representable(MtRect r) {
  const MtAabb2 box = rect_box(r);
  return isfinite(box.min.x) && isfinite(box.min.y) && isfinite(box.max.x) &&
         isfinite(box.max.y) && (r.width == 0 || box.min.x < box.max.x) &&
         (r.height == 0 || box.min.y < box.max.y);
}

static MtAabb2 item_box(const MtMap2D *map, uint32_t index, bool tiles) {
  return tiles ? rect_box(map->tiles[index].rect) : map->colliders[index].box;
}

static bool make_bounds(MtMap2D *map, bool tiles) {
  const uint32_t n = tiles ? map->tile_count : map->collider_count;
  if (!n)
    return true;
  MtAabb2 *bounds = malloc(((n + MAP_BLOCK - 1) / MAP_BLOCK) * sizeof *bounds);
  if (!bounds)
    return map_fail(map, MT_ERROR_OUT_OF_MEMORY, "Cannot allocate map index.");
  for (uint32_t i = 0; i < n; ++i) {
    const MtAabb2 box = item_box(map, i, tiles);
    MtAabb2 *group = &bounds[i / MAP_BLOCK];
    if (i % MAP_BLOCK == 0)
      *group = box;
    else {
      group->min.x = fminf(group->min.x, box.min.x);
      group->min.y = fminf(group->min.y, box.min.y);
      group->max.x = fmaxf(group->max.x, box.max.x);
      group->max.y = fmaxf(group->max.y, box.max.y);
    }
  }
  if (tiles)
    map->store->tile_bounds = bounds;
  else
    map->store->collision_bounds = bounds;
  return true;
}

bool map_build_index(MtMap2D *map) {
  return make_bounds(map, true) && make_bounds(map, false);
}

static bool overlaps(MtAabb2 a, MtAabb2 b) {
  return a.min.x <= b.max.x && a.min.y <= b.max.y && a.max.x >= b.min.x &&
         a.max.y >= b.min.y;
}

typedef struct {
  MtAabb2 area;
  uint32_t start, end;
  bool tiles;
} Scan;

static uint32_t next_overlap(const MtMap2D *map, Scan scan) {
  const MtAabb2 a = scan.area;
  if (!isfinite(a.min.x) || !isfinite(a.min.y) || !isfinite(a.max.x) ||
      !isfinite(a.max.y) || a.min.x > a.max.x || a.min.y > a.max.y)
    return UINT32_MAX;
  const MtAabb2 *bounds =
      scan.tiles ? map->store->tile_bounds : map->store->collision_bounds;
  for (uint32_t i = scan.start; i < scan.end;) {
    if (i % MAP_BLOCK == 0 && !overlaps(bounds[i / MAP_BLOCK], scan.area)) {
      i += MAP_BLOCK;
      continue;
    }
    if (overlaps(item_box(map, i, scan.tiles), scan.area))
      return i;
    ++i;
  }
  return UINT32_MAX;
}

uint32_t mt_map_next_collider(const MtMap2D *map, MtAabb2 area,
                              uint32_t start) {
  if (!map || start >= map->collider_count)
    return UINT32_MAX;
  return next_overlap(map, (Scan){area, start, map->collider_count, false});
}

uint32_t mt_map_next_tile(const MtMap2D *map, const MtMapLayer *layer,
                          MtAabb2 area, uint32_t start) {
  if (!map || !layer || layer->first_tile >= map->tile_count ||
      layer->tile_count > map->tile_count - layer->first_tile)
    return UINT32_MAX;
  if (start < layer->first_tile)
    start = layer->first_tile;
  return next_overlap(
      map, (Scan){area, start, layer->first_tile + layer->tile_count, true});
}

MtRect map_world(MapContext ctx, MtRect pixels) {
  return (MtRect){(ctx.offset.x + pixels.x) / ctx.unit.x,
                  -(ctx.offset.y + pixels.y + pixels.height) / ctx.unit.y,
                  pixels.width / ctx.unit.x, pixels.height / ctx.unit.y};
}

MtMapLayer *map_layer(MapContext ctx, const char *level) {
  MtMap2D *map = ctx.map;
  MtMapLayer *layers = reserve(
      map, (Storage){map->layers, &map->store->layer_cap, sizeof *layers,
                     map->layer_count, MAP_LAYER_LIMIT});
  if (!layers)
    return NULL;
  map->layers = layers;
  const char *name =
      map_text("__identifier", ctx.value, map_text("name", ctx.value, ""));
  const char *type =
      map_text("__type", ctx.value, map_text("type", ctx.value, "tileset"));
  if (!isfinite(ctx.opacity) || ctx.opacity < 0 || ctx.opacity > 1) {
    invalid(map, "Invalid layer opacity.");
    return NULL;
  }
  MtMapLayer *layer = &layers[map->layer_count++];
  *layer = (MtMapLayer){.name = name,
                        .level = level,
                        .type = type,
                        .raw = ctx.value->raw,
                        .first_tile = map->tile_count,
                        .first_entity = map->entity_count,
                        .visible = ctx.visible,
                        .opacity = ctx.opacity};
  return layer;
}

static uint32_t big_endian(const unsigned char *p) {
  return ((uint32_t)p[0] << 24U) | ((uint32_t)p[1] << 16U) |
         ((uint32_t)p[2] << 8U) | p[3];
}

uint32_t map_image(MapContext ctx, const char *path) {
  if (!path)
    return UINT32_MAX;
  if (!map_extension(path, ".png")) {
    unsupported(ctx.map, "Only PNG tilesheets are supported.");
    return UINT32_MAX;
  }
  MapFile *image = map_dependency(ctx.map, ctx.file, path);
  if (!image)
    return UINT32_MAX;
  if (image->width)
    return image->id;
  const unsigned char *p = (const unsigned char *)image->bytes;
  if (image->size < 33 || memcmp(p, "\x89PNG\r\n\x1a\n", 8) != 0 ||
      big_endian(p + 8) != 13 || memcmp(p + 12, "IHDR", 4) != 0) {
    invalid(ctx.map, "Invalid PNG tilesheet header.");
    return UINT32_MAX;
  }
  const uint32_t w = big_endian(p + 16), h = big_endian(p + 20);
  if (!w || !h || w > 8192 || h > 8192 ||
      w * h > 2U * MAP_PIXEL_LIMIT - ctx.map->store->pixels) {
    unsupported(ctx.map, "Tilesheet pixel budget exceeded.");
    return UINT32_MAX;
  }
  image->width = w;
  image->height = h;
  ctx.map->store->pixels += w * h;
  return image->id;
}

bool map_tile(MapContext ctx, MtMapTile tile) {
  MtMap2D *map = ctx.map;
  if (!map_ok(map))
    return false;
  if (tile.image != UINT32_MAX) {
    if (tile.image >= map->file_count)
      return invalid(map, "Invalid tilesheet reference.");
    const MapFile *image = &map->store->files[tile.image];
    const MtRect r = tile.source;
    if (r.x < 0 || r.y < 0 || r.width <= 0 || r.height <= 0 ||
        r.x + r.width > (float)image->width ||
        r.y + r.height > (float)image->height)
      return invalid(map, "Tile lies outside its source image.");
  }
  if (!representable(tile.rect) || tile.rect.width <= 0 ||
      tile.rect.height <= 0 || tile.opacity < 0 || tile.opacity > 1)
    return invalid(map, "Invalid tile size or opacity.");
  MtMapTile *tiles =
      reserve(map, (Storage){map->tiles, &map->store->tile_cap, sizeof *tiles,
                             map->tile_count, MAP_ITEM_LIMIT});
  if (!tiles)
    return false;
  map->tiles = tiles;
  tiles[map->tile_count++] = tile;
  ++map->layers[map->layer_count - 1].tile_count;
  return true;
}

static bool add_fields(MapContext ctx, MtMapEntity *entity) {
  MtMap2D *map = ctx.map;
  const Token *list = map_get(ctx.value, "fieldInstances");
  const bool ldtk = list != NULL;
  if (!list)
    list = map_get(ctx.value, "properties");
  if (list && list->kind != MAP_ARRAY)
    return invalid(map, "Expected an array of object fields.");
  entity->first_field = map->field_count;
  MAP_EACH(t, list) {
    const char *name = map_text(ldtk ? "__identifier" : "name", t, NULL);
    const char *type =
        map_text(ldtk ? "__type" : "type", t, ldtk ? NULL : "string");
    const Token *value = map_get(t, ldtk ? "__value" : "value");
    if (!name || !*name || !type || !value || !is_kind(t, MAP_OBJECT))
      return invalid(map, "Incomplete custom entity field.");
    MtMapField *fields = reserve(
        map, (Storage){map->fields, &map->store->field_cap, sizeof *fields,
                       map->field_count, MAP_ITEM_LIMIT});
    if (!fields)
      return false;
    map->fields = fields;
    fields[map->field_count++] = (MtMapField){name, type, value->raw};
    ++entity->field_count;
    if (is_kind(value, MAP_BOOL) &&
        (same(name, "solid") || same(name, "Solid")))
      entity->solid = same(value->text, "true");
  }
  return true;
}

bool map_entity(MapContext ctx, MtMapEntity entity) {
  MtMap2D *map = ctx.map;
  if (!map_ok(map) || !representable(entity.rect) || entity.rect.width < 0 ||
      entity.rect.height < 0 || !add_fields(ctx, &entity))
    return invalid(map, "Invalid map entity.");
  MtMapEntity *entities = reserve(
      map, (Storage){map->entities, &map->store->entity_cap, sizeof *entities,
                     map->entity_count, MAP_ITEM_LIMIT});
  if (!entities)
    return false;
  map->entities = entities;
  entity.raw = ctx.value->raw;
  entities[map->entity_count++] = entity;
  ++map->layers[map->layer_count - 1].entity_count;
  /* A tile object already contributed its transformed collision geometry.
   * Adding its enclosing rectangle here would also fill any open areas. */
  if (!entity.solid || entity.gid)
    return true;
  if (entity.degrees != 0 || map_get(ctx.value, "ellipse") ||
      map_get(ctx.value, "polygon") || map_get(ctx.value, "polyline") ||
      map_get(ctx.value, "point"))
    return unsupported(map, "Solid objects must be axis-aligned rectangles.");
  return map_box(ctx, entity.rect, ctx.group ? ctx.group : 1);
}

bool map_box(MapContext ctx, MtRect rect, uint32_t group) {
  MtMap2D *map = ctx.map;
  if (!representable(rect) || !(rect.width > 0 && rect.height > 0))
    return invalid(map, "Collision rectangles must have positive dimensions.");
  MtMapCollider *boxes = reserve(
      map, (Storage){map->colliders, &map->store->collider_cap, sizeof *boxes,
                     map->collider_count, MAP_ITEM_LIMIT});
  if (!boxes)
    return false;
  map->colliders = boxes;
  const MtAabb2 box = {{rect.x, rect.y},
                       {rect.x + rect.width, rect.y + rect.height}};
  boxes[map->collider_count++] =
      (MtMapCollider){ctx.value->raw, box, map->layer_count - 1, group};
  return true;
}

static bool reserve_cells(MtMap2D *map, uint32_t extra) {
  if ((uint64_t)extra > (uint64_t)(MAP_ITEM_LIMIT - map->int_cell_count)) {
    unsupported(map, "Map exceeds the scene item limit.");
    return false;
  }
  const uint32_t need = map->int_cell_count + extra;
  if (need <= map->store->int_cell_cap)
    return true;
  uint32_t capacity = map->store->int_cell_cap ? map->store->int_cell_cap : 32;
  while (capacity < need)
    capacity *= 2;
  if (capacity > MAP_ITEM_LIMIT)
    capacity = MAP_ITEM_LIMIT;
  uint32_t *cells = realloc(map->int_cells, (size_t)capacity * sizeof *cells);
  if (!cells) {
    map_fail(map, MT_ERROR_OUT_OF_MEMORY, "Cannot allocate map items.");
    return false;
  }
  map->int_cells = cells;
  map->store->int_cell_cap = capacity;
  return true;
}

MtMapIntGrid *map_intgrid_begin(MapContext ctx, MapIntGridSpec spec) {
  MtMap2D *map = ctx.map;
  if (!map_ok(map))
    return NULL;
  if (!spec.name || !spec.level || !spec.columns || !spec.rows ||
      spec.columns > MAP_DIMENSION || spec.rows > MAP_DIMENSION) {
    invalid(map, "Invalid IntGrid layer dimensions.");
    return NULL;
  }
  if (!map->layer_count) {
    invalid(map, "IntGrid layer without a parent layer.");
    return NULL;
  }
  MtMapIntGrid *grids = reserve(
      map, (Storage){map->int_grids, &map->store->int_grid_cap, sizeof *grids,
                     map->int_grid_count, MAP_LAYER_LIMIT});
  if (!grids)
    return NULL;
  map->int_grids = grids;
  const uint32_t cells = spec.columns * spec.rows;
  if (!reserve_cells(map, cells))
    return NULL;
  MtMapIntGrid *grid = &map->int_grids[map->int_grid_count];
  *grid = (MtMapIntGrid){.name = spec.name,
                         .level = spec.level,
                         .layer = map->layer_count - 1,
                         .columns = spec.columns,
                         .rows = spec.rows,
                         .first_cell = map->int_cell_count,
                         .origin = spec.origin,
                         .tile_size = spec.tile_size};
  for (uint32_t i = 0; i < cells; ++i)
    map->int_cells[map->int_cell_count + i] = 0;
  map->int_cell_count += cells;
  ++map->int_grid_count;
  return grid;
}

bool map_intgrid_cell(MtMap2D *map, uint32_t value) {
  if (!map_ok(map) || !map->int_grid_count)
    return invalid(map, "IntGrid cell without a layer.");
  if (!reserve_cells(map, 1))
    return false;
  map->int_cells[map->int_cell_count++] = value;
  return true;
}

uint32_t mt_map_intgrid_get(const MtMap2D *map, uint32_t grid_index,
                            MtTileCoord cell) {
  if (!map || grid_index >= map->int_grid_count)
    return 0;
  const MtMapIntGrid *grid = &map->int_grids[grid_index];
  if (grid->first_cell > map->int_cell_count)
    return 0;
  const uint64_t cells = (uint64_t)grid->columns * (uint64_t)grid->rows;
  if (cells > (uint64_t)(map->int_cell_count - grid->first_cell) ||
      !map->int_cells)
    return 0;
  if (cell.column < 0 || cell.row < 0 ||
      (uint32_t)cell.column >= grid->columns ||
      (uint32_t)cell.row >= grid->rows)
    return 0;
  return map->int_cells[grid->first_cell + (uint32_t)cell.row * grid->columns +
                        (uint32_t)cell.column];
}

uint32_t mt_map_intgrid_sample_world(const MtMap2D *map, uint32_t grid_index,
                                     MtVec2 world) {
  if (!map || grid_index >= map->int_grid_count)
    return 0;
  const MtMapIntGrid *grid = &map->int_grids[grid_index];
  if (!isfinite(world.x) || !isfinite(world.y) ||
      !isfinite(grid->tile_size.x) || !isfinite(grid->tile_size.y) ||
      grid->tile_size.x <= 0.0f || grid->tile_size.y <= 0.0f)
    return 0;
  const double column = floor(((double)world.x - (double)grid->origin.x) /
                              (double)grid->tile_size.x);
  const double row = floor(((double)world.y - (double)grid->origin.y) /
                           (double)grid->tile_size.y);
  if (!(column >= (double)INT32_MIN && column <= (double)INT32_MAX) ||
      !(row >= (double)INT32_MIN && row <= (double)INT32_MAX))
    return 0;
  return mt_map_intgrid_get(map, grid_index,
                            (MtTileCoord){(int32_t)column, (int32_t)row});
}

bool map_solid_name(const char *name) {
  static const char *const names[] = {"collision", "collisions", "collider",
                                      "colliders", "solid",      "solids",
                                      "walls"};
  if (!name)
    return false;
  for (size_t i = 0; i < sizeof names / sizeof names[0]; ++i) {
    const char *a = name, *b = names[i];
    while (*a && *b &&
           (*a == *b || (*a >= 'A' && *a <= 'Z' && *a - 'A' + 'a' == *b))) {
      ++a;
      ++b;
    }
    if (!*a && !*b)
      return true;
  }
  return false;
}
