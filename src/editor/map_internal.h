#ifndef MATHOT_MAP_INTERNAL_H
#define MATHOT_MAP_INTERNAL_H
#include <mathot/editor_map.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum {
  MAP_BYTE_LIMIT = 32 * 1024 * 1024,
  MAP_TOKEN_LIMIT = 1024 * 1024,
  MAP_DEPTH = 48,
  MAP_LAYER_LIMIT = 2048,
  MAP_ITEM_LIMIT = 262144,
  MAP_DIMENSION = 65536,
  MAP_PIXEL_LIMIT = 16777216
};

typedef enum {
  MAP_OBJECT,
  MAP_ARRAY,
  MAP_STRING,
  MAP_NUMBER,
  MAP_BOOL,
  MAP_NULL,
  MAP_XML
} MapKind;

typedef struct {
  const char *key;
  const char *text;
  MtMapSpan raw;
  uint32_t span;
  MapKind kind;
} Token;

/* Preorder tokens, with subtree sizes so unknown fields need no recursion. */
#define MAP_EACH(it, parent)                                                   \
  for (const Token *(it) = (parent) ? (parent) + 1 : NULL;                     \
       (it) && (it) < (parent) + (parent)->span; (it) += (it)->span)

static inline bool is_kind(const Token *value, MapKind kind) {
  return value && value->kind == kind;
}

static inline bool same(const char *a, const char *b) {
  return a && b && strcmp(a, b) == 0;
}

typedef struct {
  int64_t sec;
  int64_t sub;
  uint64_t size;
  int64_t changed, changed_sub;
  uint64_t inode;
} MapStamp;

typedef struct {
  char name[MT_MAP_MAX_PATH];
  char *bytes;
  size_t size;
  char *strings;
  Token *root;
  MapStamp stamp;
  uint32_t id;
  uint32_t width, height;
  bool used;
} MapFile;

typedef struct MapStore {
  MapFile files[MT_MAP_MAX_FILES];
  MtAabb2 *tile_bounds, *collision_bounds;
  char path[MT_MAP_MAX_PATH];
  size_t bytes;
  uint32_t tokens;
  uint32_t pixels;
  uint32_t grid_cells;
  uint32_t layer_cap, tile_cap, entity_cap, field_cap, collider_cap;
  uint32_t int_grid_cap, int_cell_cap;
  MtResult result;
  MtMapError *error;
} MapStore;

typedef struct {
  MtMap2D *map;
  MapFile *file;
  const Token *value;
  MtVec2 offset; /* Source pixels relative to world origin, Y down. */
  MtVec2 unit;
  float opacity;
  bool visible;
  bool solid;
  uint32_t group;
} MapContext;

/* IntGrid layer definition gathered before its cells are reserved. */
typedef struct {
  const char *name;
  const char *level;
  uint32_t columns;
  uint32_t rows;
  MtVec2 origin;
  MtVec2 tile_size;
} MapIntGridSpec;

void map_error(MtMap2D *map, MtResult result, const char *message);
static inline bool map_fail(MtMap2D *map, MtResult result,
                            const char *message) {
  map_error(map, result, message);
  return false;
}
MapFile *map_dependency(MtMap2D *map, const MapFile *parent, const char *name);
bool map_extension(const char *path, const char *suffix);
bool map_parse(MtMap2D *map, MapFile *file);
const Token *map_get(const Token *obj, const char *key);
const char *map_text(const char *key, const Token *obj, const char *fallback);
bool map_number(const Token *v, double *out);
bool map_uint(const Token *v, uint32_t *out);
bool map_pair(const Token *v, MtVec2 *out);
float map_float(MapContext ctx, const char *key, float fallback);
uint32_t map_unsigned(MapContext ctx, const char *key, uint32_t fallback);
bool map_bool(MapContext ctx, const char *key, bool fallback);
MtRect map_world(MapContext ctx, MtRect pixels);
MtMapLayer *map_layer(MapContext ctx, const char *level);
uint32_t map_image(MapContext ctx, const char *path);
bool map_build_index(MtMap2D *map);
bool map_tile(MapContext ctx, MtMapTile tile);
bool map_entity(MapContext ctx, MtMapEntity entity);
bool map_box(MapContext ctx, MtRect rect, uint32_t group);
MtMapIntGrid *map_intgrid_begin(MapContext ctx, MapIntGridSpec spec);
bool map_intgrid_cell(MtMap2D *map, uint32_t value);
bool map_solid_name(const char *name);
bool map_ldtk(MapContext ctx);
bool map_tiled(MapContext ctx);
unsigned char *map_decode_grid(MapContext ctx, uint32_t cells,
                               const char *compression);

static inline MapContext map_child(MapContext ctx, const Token *value) {
  ctx.value = value;
  return ctx;
}
static inline bool map_ok(const MtMap2D *map) {
  return map->store->result == MT_SUCCESS;
}
static inline bool invalid(MtMap2D *map, const char *message) {
  return map_fail(map, MT_ERROR_INVALID_ARGUMENT, message);
}
static inline bool unsupported(MtMap2D *map, const char *message) {
  return map_fail(map, MT_ERROR_UNSUPPORTED, message);
}
#endif
