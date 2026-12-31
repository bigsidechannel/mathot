#include "map_internal.h"

typedef struct {
  const Token *group;
  bool defined, solid, inherit;
} TileDef;

typedef struct {
  TileDef *definitions;
  MtVec2 offset, alignment;
  uint32_t first, count, columns, width, height, spacing, margin, image;
} Tileset;

typedef struct {
  Tileset sets[MT_MAP_MAX_FILES];
  uint32_t count, definitions;
  uint32_t width, height;
  bool left, up;
} Tiled;

static bool element_is(const Token *t, const char *name) {
  return t->kind == MAP_XML && same(t->key, name);
}

static bool solid_type(const Token *t) {
  return map_solid_name(map_text("class", t, NULL)) ||
         map_solid_name(map_text("type", t, NULL)) ||
         map_solid_name(map_text("name", t, NULL));
}

static bool solid_flag(const Token *t, bool fallback) {
  const Token *props = map_get(t, "properties");
  MAP_EACH(prop, props) {
    const char *name = map_text("name", prop, NULL);
    if (same(name, "solid") || same(name, "Solid")) {
      const Token *value = map_get(prop, "value");
      if (value && (value->kind == MAP_BOOL || prop->kind == MAP_XML))
        return same(value->text, "true") || same(value->text, "1");
    }
  }
  return fallback;
}

static bool alignment(MapContext ctx, MtVec2 *out) {
  static const char *const names[] = {"topleft",    "top",    "topright",
                                      "left",       "center", "right",
                                      "bottomleft", "bottom", "bottomright"};
  const Token *alignment_key = map_get(ctx.value, "objectalignment");
  if (alignment_key && !is_kind(alignment_key, MAP_STRING))
    return invalid(ctx.map, "Expected a Tiled object alignment string.");
  const char *value = map_text("objectalignment", ctx.value, "unspecified");
  if (same(value, "unspecified"))
    value = "bottomleft";
  for (uint32_t i = 0; i < sizeof names / sizeof names[0]; ++i) {
    if (same(value, names[i])) {
      static const float position[] = {0, 0.5f, 1};
      *out = (MtVec2){position[i % 3], position[i / 3]};
      return true;
    }
  }
  return invalid(ctx.map, "Invalid Tiled object alignment.");
}

static bool sheet(MapContext ctx, Tiled *doc, uint32_t first) {
  if (doc->count >= MT_MAP_MAX_FILES || !first || first > 0x0fffffffU)
    return invalid(ctx.map, "Invalid Tiled tileset count or first GID.");
  if (doc->count) {
    const Tileset *prev = &doc->sets[doc->count - 1];
    if (first < prev->first + prev->count)
      return invalid(ctx.map, "Overlapping or unsorted Tiled tilesets.");
  }
  const char *external = map_text("source", ctx.value, NULL);
  if (external) {
    if (!map_extension(external, ".tsx") && !map_extension(external, ".tsj"))
      return unsupported(ctx.map, "Expected an external TSX or TSJ tileset.");
    ctx.file = map_dependency(ctx.map, ctx.file, external);
    if (!ctx.file || !map_parse(ctx.map, ctx.file))
      return false;
    ctx.value = ctx.file->root;
  }
  const bool xml = ctx.value->kind == MAP_XML;
  const Token *image = map_get(ctx.value, "image");
  const char *path = xml ? map_text("source", image, NULL)
                         : map_text("image", ctx.value, NULL);
  if (image && !path)
    return invalid(ctx.map, "Invalid tileset image reference.");
  Tileset *set = &doc->sets[doc->count++];
  if (!alignment(ctx, &set->alignment))
    return false;
  set->first = first;
  set->width = map_unsigned(ctx, "tilewidth", 0);
  set->height = map_unsigned(ctx, "tileheight", 0);
  set->spacing = map_unsigned(ctx, "spacing", 0);
  set->margin = map_unsigned(ctx, "margin", 0);
  set->count = map_unsigned(ctx, "tilecount", 0);
  set->columns = map_unsigned(ctx, "columns", 0);
  set->image = map_image(ctx, path);
  const Token *offset = map_get(ctx.value, "tileoffset");
  if (offset) {
    set->offset.x = map_float(map_child(ctx, offset), "x", 0);
    set->offset.y = map_float(map_child(ctx, offset), "y", 0);
  }
  if (!map_ok(ctx.map) || !set->width || !set->height ||
      set->width > MAP_DIMENSION || set->height > MAP_DIMENSION ||
      set->margin > MAP_DIMENSION || set->spacing > MAP_DIMENSION)
    return invalid(ctx.map, "Invalid tileset grid.");
  if (set->image != UINT32_MAX) {
    const MapFile *pic = &ctx.map->store->files[set->image];
    if (pic->width < 2 * set->margin + set->width ||
        pic->height < 2 * set->margin + set->height)
      return invalid(ctx.map, "Tileset image is smaller than its grid.");
    const uint32_t cols = (pic->width - 2 * set->margin + set->spacing) /
                          (set->width + set->spacing);
    const uint32_t rows = (pic->height - 2 * set->margin + set->spacing) /
                          (set->height + set->spacing);
    if (!set->columns)
      set->columns = cols;
    if (!set->count)
      set->count = rows * set->columns;
    if (set->columns > cols || set->count > (uint64_t)rows * set->columns)
      return invalid(ctx.map, "Tileset dimensions exceed its image.");
  }
  if (!set->columns || !set->count ||
      set->count > MAP_ITEM_LIMIT - doc->definitions ||
      set->columns > MAP_DIMENSION || set->count > UINT32_C(0x10000000) - first)
    return unsupported(ctx.map,
                       "Expected a bounded tilesheet with a regular grid.");
  doc->definitions += set->count;
  set->definitions = calloc(set->count, sizeof *set->definitions);
  if (!set->definitions)
    return map_fail(ctx.map, MT_ERROR_OUT_OF_MEMORY,
                    "Cannot allocate tile definitions.");
  const Token *defs = xml ? ctx.value : map_get(ctx.value, "tiles");
  if (defs && !xml && defs->kind != MAP_ARRAY)
    return invalid(ctx.map, "Invalid tileset definitions.");
  MAP_EACH(tile, defs) {
    if (xml && !element_is(tile, "tile"))
      continue;
    const uint32_t id = map_unsigned(map_child(ctx, tile), "id", UINT32_MAX);
    if (id >= set->count || set->definitions[id].defined ||
        map_get(tile, "image"))
      return invalid(ctx.map,
                     "Invalid, duplicate or non-grid tile definition.");
    /* Decode properties once, even for a GID repeated across a large map. */
    set->definitions[id] =
        (TileDef){.group = map_get(tile, "objectgroup"),
                  .defined = true,
                  .solid = solid_flag(tile, solid_type(tile)),
                  .inherit = solid_flag(tile, true)};
  }
  return map_ok(ctx.map);
}

static MtRect object_box(MapContext ctx) {
  return (MtRect){.x = map_float(ctx, "x", 0),
                  .y = map_float(ctx, "y", 0),
                  .width = map_float(ctx, "width", 0),
                  .height = map_float(ctx, "height", 0)};
}

static bool tile_collisions(MapContext ctx, const Token *group,
                            MtMapTile tile) {
  const bool xml = group->kind == MAP_XML;
  const Token *objects = xml ? group : map_get(group, "objects");
  const MapContext local = map_child(ctx, group);
  const MtVec2 offset = {map_float(local, "offsetx", 0),
                         map_float(local, "offsety", 0)};
  if (!xml && !is_kind(objects, MAP_ARRAY))
    return invalid(ctx.map, "Expected a tile collision group.");
  MAP_EACH(obj, objects) {
    if (xml && !element_is(obj, "object"))
      continue;
    const MapContext item = map_child(ctx, obj);
    if ((!xml && !is_kind(obj, MAP_OBJECT)) ||
        map_float(item, "rotation", 0) != 0 || map_get(obj, "ellipse") ||
        map_get(obj, "polygon") || map_get(obj, "polyline") ||
        map_get(obj, "point"))
      return unsupported(ctx.map,
                         "Tile collisions require axis-aligned rectangles.");
    MtRect box = object_box(item);
    box.x = (box.x + offset.x) / tile.source.width;
    box.y = (box.y + offset.y) / tile.source.height;
    box.width /= tile.source.width;
    box.height /= tile.source.height;
    if (tile.flags & MT_MAP_DIAGONAL)
      box = (MtRect){box.y, box.x, box.height, box.width};
    if (tile.flags & MT_MAP_FLIP_X)
      box.x = 1 - box.x - box.width;
    if (tile.flags & MT_MAP_FLIP_Y)
      box.y = 1 - box.y - box.height;
    const MtRect rect = {
        tile.rect.x + box.x * tile.rect.width,
        tile.rect.y + (1 - box.y - box.height) * tile.rect.height,
        box.width * tile.rect.width, box.height * tile.rect.height};
    if (!map_box(item, rect, tile.id))
      return false;
  }
  return map_ok(ctx.map);
}

static bool place(MapContext ctx, const Tiled *doc, MtRect px, uint32_t raw,
                  MtMapEntity *object) {
  const uint32_t gid = raw & UINT32_C(0x0fffffff);
  if (!gid)
    return raw == 0 || invalid(ctx.map, "Invalid empty tile flags.");
  const uint32_t flags =
      ((raw >> 31U) & 1U) | ((raw >> 29U) & 2U) | ((raw >> 27U) & 4U);
  MtMapTile tile = {
      .id = gid, .flags = flags, .image = UINT32_MAX, .opacity = 1};
  const TileDef *def = NULL;
  MtVec2 anchor = {0, 1};
  tile.source = (MtRect){0, 0, ctx.unit.x, ctx.unit.y};
  if (doc->count) {
    const Tileset *set = NULL;
    for (uint32_t i = 0; i < doc->count && doc->sets[i].first <= gid; ++i)
      set = &doc->sets[i];
    if (!set || gid - set->first >= set->count)
      return invalid(ctx.map, "Unmapped Tiled GID.");
    const uint32_t id = gid - set->first;
    if (!set->definitions || !set->columns)
      return invalid(ctx.map, "Invalid tileset reference.");
    def = &set->definitions[id];
    anchor = set->alignment;
    const uint32_t row = id / set->columns;
    tile.image = set->image;
    tile.source = (MtRect){
        (float)set->margin +
            (float)(id % set->columns) * (float)(set->width + set->spacing),
        (float)set->margin + (float)row * (float)(set->height + set->spacing),
        (float)set->width, (float)set->height};
    px.x += set->offset.x;
    px.y += set->offset.y;
  }
  if (!px.width)
    px.width = tile.source.width;
  if (!px.height)
    px.height = tile.source.height;
  const Token *group = def ? def->group : NULL;
  bool solid = ctx.solid;
  if (def && def->defined)
    solid = def->solid || (solid && def->inherit);
  if (object) {
    px.x -= anchor.x * px.width;
    px.y -= anchor.y * px.height;
    if (!solid_flag(ctx.value, true))
      group = NULL;
    solid = solid_flag(ctx.value, object->solid || solid);
    object->gid = gid;
    object->solid = solid || group;
    object->rect = map_world(ctx, px);
    if (!object->visible)
      tile.opacity = 0;
  } else {
    px.y += ctx.unit.y - tile.source.height;
  }
  tile.rect = map_world(ctx, px);
  if (!map_tile(ctx, tile))
    return false;
  if (group)
    return tile_collisions(ctx, group, tile);
  if (solid)
    return map_box(ctx, tile.rect, ctx.group ? ctx.group : gid);
  return true;
}

static bool tile_grid(MapContext ctx, const Tiled *doc, const Token *layer) {
  const uint32_t cols = map_unsigned(ctx, "width", doc->width);
  const uint32_t rows = map_unsigned(ctx, "height", doc->height);
  const Token *data = map_get(ctx.value, "data");
  const char *encoding = map_text("encoding", layer, "csv");
  const char *compression = map_text("compression", layer, "");
  if (!cols || !rows || cols > MAP_DIMENSION || rows > MAP_DIMENSION || !data ||
      (map_get(layer, "encoding") && !map_text("encoding", layer, NULL)) ||
      (map_get(layer, "compression") && !map_text("compression", layer, NULL)))
    return invalid(ctx.map, "Invalid Tiled grid dimensions or encoding.");
  if ((uint64_t)cols * rows > MAP_BYTE_LIMIT / 4 - ctx.map->store->grid_cells)
    return unsupported(ctx.map, "Tiled map exceeds the decoded cell budget.");
  const uint32_t cells = cols * rows;
  ctx.map->store->grid_cells += cells;
  unsigned char *binary = NULL;
  if (same(encoding, "base64") && data->kind == MAP_STRING) {
    binary = map_decode_grid(map_child(ctx, data), cells, compression);
    if (!binary)
      return false;
  } else if (!same(encoding, "csv") || *compression ||
             data->kind != MAP_ARRAY || cells != data->span - 1U) {
    return invalid(ctx.map, "Invalid Tiled encoding or cell count.");
  }
  for (uint32_t k = 0; k < cells; ++k) {
    const uint32_t row = doc->up ? rows - 1 - k / cols : k / cols;
    const uint32_t col = doc->left ? cols - 1 - k % cols : k % cols;
    const uint32_t i = row * cols + col;
    const Token *cell = binary ? data : data + 1 + i;
    uint32_t raw;
    if (binary) {
      const unsigned char *p = binary + (size_t)i * 4;
      raw = p[0] | ((uint32_t)p[1] << 8U) | ((uint32_t)p[2] << 16U) |
            ((uint32_t)p[3] << 24U);
    } else if (cell->kind != MAP_NUMBER || !map_uint(cell, &raw)) {
      return invalid(ctx.map, "Invalid Tiled tile GID.");
    }
    if (!raw)
      continue;
    const MtRect px = {.x = (float)col * ctx.unit.x,
                       .y = (float)row * ctx.unit.y};
    if (!place(map_child(ctx, cell), doc, px, raw, NULL)) {
      free(binary);
      return false;
    }
  }
  free(binary);
  return map_ok(ctx.map);
}

static bool object_group(MapContext ctx, const Tiled *doc) {
  const Token *objects = map_get(ctx.value, "objects");
  if (!is_kind(objects, MAP_ARRAY))
    return invalid(ctx.map, "Expected a Tiled object list.");
  MAP_EACH(obj, objects) {
    if (obj->kind != MAP_OBJECT || map_get(obj, "template"))
      return unsupported(ctx.map, "Expected an inline Tiled object.");
    MapContext item = map_child(ctx, obj);
    const Token *id = map_get(obj, "id");
    uint32_t object_id;
    if (id &&
        (id->kind != MAP_NUMBER || !map_uint(id, &object_id) || !object_id))
      return invalid(ctx.map, "Invalid Tiled object identifier.");
    const uint32_t gid = map_unsigned(item, "gid", 0);
    if (!gid && map_get(obj, "gid"))
      return invalid(ctx.map, "Expected a nonzero tile object GID.");
    const char *type = map_text("class", obj, map_text("type", obj, ""));
    const bool visible = map_bool(item, "visible", true);
    const float degrees = map_float(item, "rotation", 0);
    const MtRect px = object_box(item);
    if (gid && degrees != 0)
      return unsupported(ctx.map, "Rotated tile objects are unsupported.");
    MtMapEntity entity = {.id = id ? id->text : "",
                          .name = map_text("name", obj, ""),
                          .type = type,
                          .rect = map_world(ctx, px),
                          .degrees = degrees,
                          .visible = visible && ctx.visible,
                          .solid = (!gid && ctx.solid) || solid_type(obj)};
    if ((gid && !place(item, doc, px, gid, &entity)) ||
        !map_entity(item, entity))
      return false;
  }
  return true;
}

static bool read_layers(MapContext parent, const Tiled *doc) {
  const Token *layers = map_get(parent.value, "layers");
  if (!is_kind(layers, MAP_ARRAY))
    return invalid(parent.map, "Missing Tiled layer array.");
  MAP_EACH(v, layers) {
    MapContext ctx = map_child(parent, v);
    const char *type = map_text("type", v, NULL);
    if (v->kind != MAP_OBJECT || !type)
      return invalid(ctx.map, "Invalid Tiled layer.");
    ctx.offset.x +=
        map_float(ctx, "offsetx", 0) + map_float(ctx, "x", 0) * ctx.unit.x;
    ctx.offset.y +=
        map_float(ctx, "offsety", 0) + map_float(ctx, "y", 0) * ctx.unit.y;
    ctx.visible = map_bool(ctx, "visible", true) && parent.visible;
    const float alpha = map_float(ctx, "opacity", 1);
    ctx.opacity *= alpha;
    ctx.solid = solid_flag(v, parent.solid || solid_type(v));
    ctx.group = map_unsigned(ctx, "id", 0);
    if (alpha < 0 || alpha > 1 || !map_layer(ctx, ""))
      return invalid(ctx.map, "Invalid Tiled layer opacity.");
    if (same(type, "group")) {
      if (!read_layers(ctx, doc))
        return false;
    } else if (same(type, "tilelayer")) {
      const Token *chunks = map_get(v, "chunks");
      if (!chunks) {
        if (!tile_grid(ctx, doc, v))
          return false;
      } else {
        if (!is_kind(chunks, MAP_ARRAY) || map_get(v, "data"))
          return invalid(ctx.map, "Invalid infinite Tiled layer.");
        MAP_EACH(chunk, chunks) {
          MapContext c = map_child(ctx, chunk);
          c.offset.x += map_float(c, "x", 0) * c.unit.x;
          c.offset.y += map_float(c, "y", 0) * c.unit.y;
          if (!tile_grid(c, doc, v))
            return false;
        }
      }
    } else if (same(type, "objectgroup")) {
      if (!object_group(ctx, doc))
        return false;
    } else if (same(type, "imagelayer")) {
      const uint32_t image = map_image(ctx, map_text("image", v, NULL));
      if (image == UINT32_MAX)
        return invalid(ctx.map, "Invalid Tiled image layer.");
      const MapFile *file = &ctx.map->store->files[image];
      const MtRect rect = {0, 0, (float)file->width, (float)file->height};
      const MtMapTile tile = {.image = image,
                              .source = rect,
                              .rect = map_world(ctx, rect),
                              .opacity = 1};
      if (!map_tile(ctx, tile))
        return false;
    } else
      return unsupported(ctx.map, "Unsupported Tiled layer type.");
  }
  return map_ok(parent.map);
}

static bool tiled_document(MapContext ctx, Tiled *doc) {
  if (ctx.value->kind == MAP_XML) {
    if (!sheet(ctx, doc, 1) || !doc->sets[0].columns)
      return false;
    const Tileset *set = &doc->sets[0];
    doc->width = set->columns;
    doc->height = (set->count + set->columns - 1) / set->columns;
    ctx.unit = (MtVec2){(float)set->width, (float)set->height};
    ctx.offset = (MtVec2){-0.5f * (float)doc->width * ctx.unit.x,
                          -0.5f * (float)doc->height * ctx.unit.y};
    if (!map_layer(ctx, ""))
      return false;
    for (uint32_t i = 0; i < set->count; ++i) {
      const uint32_t row = i / doc->width;
      const MtRect px = {.x = (float)(i % doc->width) * ctx.unit.x,
                         .y = (float)row * ctx.unit.y};
      if (!place(ctx, doc, px, i + 1, NULL))
        return false;
    }
    return true;
  }
  if (!same(map_text("orientation", ctx.value, "orthogonal"), "orthogonal"))
    return unsupported(ctx.map, "Expected an orthogonal Tiled map.");
  const Token *order_key = map_get(ctx.value, "renderorder");
  if (order_key && !is_kind(order_key, MAP_STRING))
    return invalid(ctx.map, "Expected a Tiled render order string.");
  const char *order = map_text("renderorder", ctx.value, "right-down");
  doc->left = same(order, "left-down") || same(order, "left-up");
  doc->up = same(order, "left-up") || same(order, "right-up");
  if (!doc->left && !doc->up && !same(order, "right-down"))
    return invalid(ctx.map, "Invalid Tiled render order.");
  doc->width = map_unsigned(ctx, "width", 0);
  doc->height = map_unsigned(ctx, "height", 0);
  const uint32_t tw = map_unsigned(ctx, "tilewidth", 0);
  const uint32_t th = map_unsigned(ctx, "tileheight", 0);
  const bool infinite = map_bool(ctx, "infinite", false);
  if ((!infinite && (!doc->width || !doc->height)) || !tw || !th ||
      doc->width > MAP_DIMENSION || doc->height > MAP_DIMENSION ||
      tw > MAP_DIMENSION || th > MAP_DIMENSION)
    return invalid(ctx.map, "Invalid Tiled map dimensions.");
  ctx.unit = (MtVec2){(float)tw, (float)th};
  if (!infinite)
    ctx.offset = (MtVec2){-0.5f * (float)doc->width * ctx.unit.x,
                          -0.5f * (float)doc->height * ctx.unit.y};
  const Token *sets = map_get(ctx.value, "tilesets");
  if (sets && !is_kind(sets, MAP_ARRAY))
    return invalid(ctx.map, "Invalid Tiled tileset list.");
  MAP_EACH(set, sets) {
    const MapContext item = map_child(ctx, set);
    if (!sheet(item, doc, map_unsigned(item, "firstgid", 0)))
      return false;
  }
  return read_layers(ctx, doc);
}

bool map_tiled(MapContext ctx) {
  Tiled doc = {0};
  const bool ok = tiled_document(ctx, &doc);
  for (uint32_t i = 0; i < doc.count; ++i)
    free(doc.sets[i].definitions);
  return ok;
}
