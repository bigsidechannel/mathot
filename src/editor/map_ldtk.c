#include "map_internal.h"

static bool read_tiles(MapContext ctx, const Token *tiles, uint32_t image,
                       float size) {
  if (tiles && !is_kind(tiles, MAP_ARRAY))
    return invalid(ctx.map, "Expected an LDtk tile array.");
  MAP_EACH(t, tiles) {
    const MapContext item = map_child(ctx, t);
    const uint32_t id = map_unsigned(item, "t", UINT32_MAX);
    const uint32_t flags = map_unsigned(item, "f", 0);
    MtVec2 pos, src = {0};
    const Token *source = map_get(t, "src");
    if (t->kind != MAP_OBJECT || id == UINT32_MAX || flags > 3 ||
        !map_pair(map_get(t, "px"), &pos) ||
        ((source || image != UINT32_MAX) && !map_pair(source, &src)))
      return invalid(ctx.map, "Invalid LDtk tile coordinates or flags.");
    const MtRect r = map_world(ctx, (MtRect){pos.x, pos.y, size, size});
    const MtMapTile tile = {.rect = r,
                            .source = {src.x, src.y, size, size},
                            .id = id,
                            .flags = flags,
                            .image = image,
                            .opacity = map_float(item, "a", 1)};
    if (!map_tile(item, tile) || (ctx.solid && !map_box(item, r, 1)))
      return false;
  }
  return true;
}

/* LDtk's entity display rectangle references a project-level tileset. Keep
 * the original entity even when an editor-only atlas has no external PNG. */
static bool entity_image(MapContext item, MtRect rect) {
  const Token *tile = map_get(item.value, "__tile");
  if (!tile || tile->kind == MAP_NULL)
    return true;
  if (tile->kind != MAP_OBJECT)
    return invalid(item.map, "Invalid LDtk entity display tile.");
  MapContext src = map_child(item, tile);
  const uint32_t uid = map_unsigned(src, "tilesetUid", UINT32_MAX);
  const Token *root = item.map->store->files[0].root;
  const Token *sets = map_get(map_get(root, "defs"), "tilesets");
  if (uid == UINT32_MAX || !is_kind(sets, MAP_ARRAY))
    return invalid(item.map, "Missing LDtk entity tileset definition.");
  MAP_EACH(set, sets) {
    if (map_unsigned(map_child(item, set), "uid", UINT32_MAX) != uid)
      continue;
    const Token *path = map_get(set, "relPath");
    if (!path || path->kind == MAP_NULL)
      return true;
    if (path->kind != MAP_STRING)
      return invalid(item.map, "Invalid LDtk entity tileset path.");
    const uint32_t image = map_image(item, path->text);
    const MtRect pixels = {.x = map_float(src, "x", -1),
                           .y = map_float(src, "y", -1),
                           .width = map_float(src, "w", 0),
                           .height = map_float(src, "h", 0)};
    return image != UINT32_MAX && map_tile(src, (MtMapTile){.rect = rect,
                                                            .source = pixels,
                                                            .image = image,
                                                            .opacity = 1});
  }
  return invalid(item.map, "Unknown LDtk entity tileset.");
}

static bool read_entities(MapContext ctx) {
  const Token *entities = map_get(ctx.value, "entityInstances");
  if (entities && !is_kind(entities, MAP_ARRAY))
    return invalid(ctx.map, "Expected an LDtk entity array.");
  MAP_EACH(e, entities) {
    const MapContext item = map_child(ctx, e);
    const char *type = map_text("__identifier", e, NULL);
    const Token *anchor = map_get(e, "__pivot");
    MtVec2 pos, pivot = {0};
    const float w = map_float(item, "width", -1),
                h = map_float(item, "height", -1);
    if (e->kind != MAP_OBJECT || !type || !*type || w < 0 || h < 0 ||
        !map_pair(map_get(e, "px"), &pos) ||
        (anchor && !map_pair(anchor, &pivot)) || pivot.x < 0 || pivot.x > 1 ||
        pivot.y < 0 || pivot.y > 1)
      return invalid(ctx.map, "Invalid LDtk entity size, position or pivot.");
    const MtRect r = {pos.x - w * pivot.x, pos.y - h * pivot.y, w, h};
    const MtMapEntity entity = {.id = map_text("iid", e, ""),
                                .name = type,
                                .type = type,
                                .rect = map_world(ctx, r),
                                .visible = ctx.visible,
                                .solid = ctx.solid || map_solid_name(type)};
    if (!entity_image(item, entity.rect) || !map_entity(item, entity))
      return false;
  }
  return true;
}

static bool int_grid(MapContext ctx, MapIntGridSpec spec, float size,
                     bool paint) {
  MtMap2D *map = ctx.map;
  const Token *values = map_get(ctx.value, "intGridCsv");
  const uint32_t cols = map_unsigned(ctx, "__cWid", 0);
  const uint32_t rows = map_unsigned(ctx, "__cHei", 0);
  if (!cols || !rows || cols > MAP_DIMENSION || rows > MAP_DIMENSION ||
      !is_kind(values, MAP_ARRAY) || (uint64_t)cols * rows != values->span - 1U)
    return invalid(map, "Invalid LDtk IntGrid dimensions.");
  spec.columns = cols;
  spec.rows = rows;
  spec.origin = (MtVec2){ctx.offset.x / ctx.unit.x,
                         -(ctx.offset.y + (float)rows * size) / ctx.unit.y};
  spec.tile_size = (MtVec2){size / ctx.unit.x, size / ctx.unit.y};
  if (!map_intgrid_begin(ctx, spec))
    return false;
  /* map_intgrid_begin may realloc int_grids, so index it on every write. */
  const uint32_t grid_index = map->int_grid_count - 1U;
  const uint32_t first_cell = map->int_grids[grid_index].first_cell;
  if (first_cell > map->int_cell_count ||
      (uint64_t)cols * rows > (uint64_t)(map->int_cell_count - first_cell))
    return invalid(map, "IntGrid cells exceed the layer capacity.");
  uint32_t i = 0;
  MAP_EACH(t, values) {
    uint32_t group;
    if (!is_kind(t, MAP_NUMBER) || !map_uint(t, &group))
      return invalid(map, "Expected an unsigned IntGrid cell.");
    const uint32_t row = i / cols;
    const uint32_t col = i % cols;
    const MtRect px = {(float)col * size, (float)row * size, size, size};
    ++i;
    /* LDtk stores rows top-down; the data layer keeps +Y up. */
    map->int_cells[map->int_grids[grid_index].first_cell +
                   (rows - 1U - row) * cols + col] = group;
    if (!group)
      continue;
    const MtRect r = map_world(ctx, px);
    if (ctx.solid && !map_box(map_child(ctx, t), r, group))
      return false;
    if (paint && !map_tile(ctx, (MtMapTile){.rect = r,
                                            .image = UINT32_MAX,
                                            .id = group,
                                            .opacity = 1}))
      return false;
  }
  return true;
}

static bool layer(MapContext ctx, const char *level) {
  const Token *v = ctx.value;
  const char *name = map_text("__identifier", v, NULL);
  const char *type = map_text("__type", v, NULL);
  const float size = map_float(ctx, "__gridSize", 0);
  if (!name || !type || size < 1 || size > MAP_DIMENSION)
    return invalid(ctx.map, "Missing LDtk layer name, type or grid size.");
  if (!same(type, "Tiles") && !same(type, "AutoLayer") &&
      !same(type, "IntGrid") && !same(type, "Entities"))
    return unsupported(ctx.map, "Unsupported LDtk layer type.");
  ctx.offset.x +=
      map_float(ctx, "__pxTotalOffsetX", map_float(ctx, "pxOffsetX", 0));
  ctx.offset.y +=
      map_float(ctx, "__pxTotalOffsetY", map_float(ctx, "pxOffsetY", 0));
  ctx.opacity = map_float(ctx, "__opacity", 1);
  ctx.visible = map_bool(ctx, "visible", true);
  ctx.solid = map_solid_name(name);
  if (!map_layer(ctx, level))
    return false;
  const Token *automatic = map_get(v, "autoLayerTiles");
  const Token *manual = map_get(v, "gridTiles");
  if ((same(type, "Tiles") && !manual) ||
      (same(type, "AutoLayer") && !automatic) ||
      (same(type, "Entities") && !map_get(v, "entityInstances")))
    return invalid(ctx.map, "Missing LDtk layer contents.");
  if (same(type, "IntGrid")) {
    const MapIntGridSpec spec = {.name = name, .level = level};
    if (!int_grid(ctx, spec, size,
                  (!automatic || automatic->span == 1) &&
                      (!manual || manual->span == 1)))
      return false;
    ctx.solid =
        false; /* The CSV is authoritative, even with several visual tiles. */
  }
  const uint32_t image = map_image(ctx, map_text("__tilesetRelPath", v, NULL));
  return map_ok(ctx.map) && read_tiles(ctx, automatic, image, size) &&
         read_tiles(ctx, manual, image, size) && read_entities(ctx);
}

static bool levels(MapContext ctx, const Token *list, MtVec2 *anchor,
                   bool *first) {
  if (!is_kind(list, MAP_ARRAY))
    return invalid(ctx.map, "Missing LDtk levels.");
  MAP_EACH(entry, list) {
    MapContext item = map_child(ctx, entry);
    const float w = map_float(item, "pxWid", 0);
    const float h = map_float(item, "pxHei", 0);
    const char *name = map_text("identifier", entry, NULL);
    const Token *layers = map_get(entry, "layerInstances");
    if (entry->kind != MAP_OBJECT || !name || w <= 0 || h <= 0)
      return invalid(ctx.map, "Invalid LDtk level.");
    if (!layers || layers->kind == MAP_NULL) {
      const char *path = map_text("externalRelPath", entry, NULL);
      if (!map_extension(path, ".ldtkl"))
        return invalid(ctx.map, "Missing external LDtk level.");
      MapFile *file = map_dependency(ctx.map, ctx.file, path);
      if (!file || !map_parse(ctx.map, file))
        return false;
      layers = map_get(file->root, "layerInstances");
    }
    if (!is_kind(layers, MAP_ARRAY))
      return invalid(ctx.map, "Invalid LDtk layer list.");
    item.offset.x = map_float(item, "worldX", 0);
    item.offset.y = map_float(item, "worldY", 0);
    if (*first) {
      *first = false;
      *anchor = (MtVec2){item.offset.x + w * 0.5f, item.offset.y + h * 0.5f};
    }
    item.offset.x -= anchor->x;
    item.offset.y -= anchor->y;
    /* LDtk lists the uppermost layer first. Keep stacked tile order intact. */
    const Token *order[MAP_LAYER_LIMIT];
    size_t n = 0;
    MAP_EACH(t, layers) {
      if (n == MAP_LAYER_LIMIT || t->kind != MAP_OBJECT)
        return invalid(ctx.map, "Invalid LDtk layer count or entry.");
      order[n++] = t;
    }
    while (n)
      if (!layer(map_child(item, order[--n]), name))
        return false;
  }
  return map_ok(ctx.map);
}

bool map_ldtk(MapContext ctx) {
  const float size = map_float(ctx, "defaultGridSize", 16);
  if (size < 1 || size > MAP_DIMENSION)
    return invalid(ctx.map, "Invalid LDtk default grid size.");
  ctx.unit = (MtVec2){size, size};
  MtVec2 anchor = {0};
  bool first = true;
  const Token *root = map_get(ctx.value, "levels");
  const Token *worlds = map_get(ctx.value, "worlds");
  if (root && !levels(ctx, root, &anchor, &first))
    return false;
  if (worlds && !is_kind(worlds, MAP_ARRAY))
    return invalid(ctx.map, "Invalid LDtk world list.");
  MAP_EACH(world, worlds)
  if (!levels(ctx, map_get(world, "levels"), &anchor, &first))
    return false;
  return !first || invalid(ctx.map, "LDtk project has no levels.");
}
