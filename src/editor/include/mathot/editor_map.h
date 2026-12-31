#ifndef MATHOT_EDITOR_MAP_H
#define MATHOT_EDITOR_MAP_H

#include <mathot/physics2.h>
#include <mathot/tilemap.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/** @file editor_map.h
 * Immutable scene attachment shared by headless import, Studio and Player.
 * Rectangle coordinates use world units with +Y up, source rectangles use
 * pixels with +Y down. Strings and spans live as long as their owning map.
 */
enum { MT_MAP_MAX_FILES = 64, MT_MAP_MAX_PATH = 1024 };
enum : uint32_t {
  MT_MAP_FLIP_X = 1U,
  MT_MAP_FLIP_Y = 2U,
  MT_MAP_DIAGONAL = 4U
};

typedef struct {
  const char *data;
  size_t size;
} MtMapSpan;

typedef struct {
  const char *name; /* Relative to the folder containing the root document. */
  MtMapSpan bytes;
} MtMapSource;

typedef struct {
  const char *name;
  const char *type;
  MtMapSpan value; /* Original JSON token, including quotes, null or arrays. */
} MtMapField;

typedef struct {
  const char *name;
  const char *level;
  const char *type;
  MtMapSpan raw;
  uint32_t first_tile, tile_count;
  uint32_t first_entity, entity_count;
  float opacity;
  bool visible;
} MtMapLayer;

typedef struct {
  MtRect rect;
  MtRect source;
  uint32_t id; /* Original GID without flip flags, or the LDtk tile ID. */
  uint32_t flags;
  uint32_t image; /* Source file index, or UINT32_MAX for palette tiles. */
  float opacity;
} MtMapTile;

typedef struct {
  const char *id;
  const char *name;
  const char *type;
  MtMapSpan raw;
  MtRect rect;
  uint32_t first_field, field_count;
  uint32_t gid; /* Tiled tile object ID without flags, or zero. */
  float degrees;
  bool visible;
  bool solid;
} MtMapEntity;

typedef struct {
  MtMapSpan raw;
  MtAabb2 box;
  uint32_t layer;
  uint32_t group; /* IntGrid value, object group ID or tile GID. */
} MtMapCollider;

/** Data layer decoded from an LDtk IntGrid CSV. Rows use +Y up order, so row
 * zero is the bottom row of the source grid. */
typedef struct {
  const char *name;
  const char *level;
  uint32_t layer;
  uint32_t columns;
  uint32_t rows;
  uint32_t first_cell;
  MtVec2 origin;
  MtVec2 tile_size;
} MtMapIntGrid;

typedef struct MtMap2D {
  struct MapStore *store;
  MtMapLayer *layers;
  MtMapTile *tiles;
  MtMapEntity *entities;
  MtMapField *fields;
  MtMapCollider *colliders;
  uint64_t digest;
  uint32_t layer_count, tile_count, entity_count, field_count;
  uint32_t collider_count, file_count;
  MtMapIntGrid *int_grids;
  uint32_t *int_cells;
  uint32_t int_grid_count, int_cell_count;
} MtMap2D;

typedef struct {
  char message[160];
} MtMapError;

/** Accepts .ldtk, .tmj and .tsx, case insensitive. */
bool mt_map_path_supported(const char *path);

/** Load a map and its confined dependencies. Initialize *out to NULL or a
 * previously loaded map. A failed load preserves *out. Error may be NULL. */
MtResult mt_map_load(const char *path, MtMap2D **out, MtMapError *error);

/** Like mt_map_load, but copies a closed set of files without reading disk.
 * The first source is the root. Unreferenced files are rejected. */
MtResult mt_map_decode(const MtMapSource *sources, size_t count, MtMap2D **out,
                       MtMapError *error);

/** Return the first overlapping collider at or after start, or UINT32_MAX.
 * Touching edges count. Results follow layer traversal order.
 * Nonfinite and inverted query bounds yield no results. */
uint32_t mt_map_next_collider(const MtMap2D *map, MtAabb2 area, uint32_t start);

/** Like mt_map_next_collider, but scan a single layer of the tile array.
 * Both start and the result are absolute indices. */
uint32_t mt_map_next_tile(const MtMap2D *map, const MtMapLayer *layer,
                          MtAabb2 area, uint32_t start);

/** Borrow the original bytes of a file. Returns an empty view out of range. */
MtMapSource mt_map_source(const MtMap2D *map, uint32_t index);

/** Check all dependencies of a file-backed map. No heap allocation.
 * In-memory maps and restored snapshots are detached from disk. */
bool mt_map_changed(const MtMap2D *map);

/** Borrow the live input path, or NULL for snapshots. */
const char *mt_map_path(const MtMap2D *map);

/** Write a portable, checksummed snapshot including every source file.
 * NULL writes an explicit empty attachment. The caller owns the stream. */
bool mt_map_write(const MtMap2D *map, FILE *file);

/** Restore only embedded files, never paths from an untrusted snapshot.
 * Failed reads preserve *out. The caller owns the stream. */
MtResult mt_map_read(FILE *file, MtMap2D **out, MtMapError *error);

/** Release a map and all views. NULL is allowed. */
void mt_map_free(MtMap2D *map);

/** Return the IntGrid value at cell (row 0 at bottom, +Y up), or 0 when
 * out of range or invalid. */
uint32_t mt_map_intgrid_get(const MtMap2D *map, uint32_t grid_index,
                            MtTileCoord cell);

/** Sample an IntGrid layer at world position using floor rounding, or 0
 * when out of range, non-finite or invalid. */
uint32_t mt_map_intgrid_sample_world(const MtMap2D *map, uint32_t grid_index,
                                     MtVec2 world);

#endif
