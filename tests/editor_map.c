#include <mathot/editor_map.h>
#include "check.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static const char tiles[] =
    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<!-- test -->"
    "<tileset name='Grass &amp; rock' tilewidth='16' tileheight='16' "
    "columns='2' tilecount='2'>"
    "<tile id='0'><objectgroup><object id='3' x='0' y='4' width='8' "
    "height='12'/></objectgroup></tile>"
    "<tile id='1'><properties><property name='solid' type='bool' value='true'/>"
    "<property name='label'>Rock &#38; "
    "fern</property></properties></tile></tileset>";
static const char tiled[] =
    "{\"unknown\":[null,{},false,1.25e2],\"layers\":["
    "{\"type\":\"group\",\"name\":\"Landscape\",\"offsetx\":8,\"opacity\":0.5,"
    "\"layers\":["
    "{\"type\":\"tilelayer\",\"id\":2,\"name\":\"Base\",\"data\":[0,1,"
    "2147483649,1610612737,268435458,0]}]},"
    "{\"type\":\"objectgroup\",\"name\":\"Actors\",\"objects\":["
    "{\"id\":5,\"class\":\"Chest\",\"name\":\"Anahtar "
    "\\uD83D\\uDD11\",\"x\":0,\"y\":16,\"width\":8,\"height\":16,"
    "\"properties\":[{\"name\":\"coins\",\"type\":\"int\",\"value\":"
    "9007199254740993},"
    "{\"name\":\"text\",\"value\":\"x\\ny\"}]}]},"
    "{\"id\":8,\"type\":\"objectgroup\",\"name\":\"Collision\",\"visible\":"
    "false,\"objects\":["
    "{\"id\":7,\"x\":24,\"y\":4,\"width\":10,\"height\":8}]}],"
    "\"tilesets\":[{\"firstgid\":1,\"source\":\"defs/terrain.tsx\"}],"
    "\"width\":3,\"height\":2,\"tilewidth\":16,\"tileheight\":16}";
static const char ldtk[] =
    "{\"defaultGridSize\":16,\"levels\":[{\"identifier\":\"Hills\","
    "\"worldX\":-64,\"worldY\":48,\"pxWid\":32,\"pxHei\":32,\"layerInstances\":"
    "["
    "{\"__identifier\":\"Actors\",\"__type\":\"Entities\",\"__gridSize\":16,"
    "\"__pxTotalOffsetX\":8,\"pxOffsetX\":2,\"entityInstances\":["
    "{\"__identifier\":\"Door\",\"iid\":\"door-1\",\"px\":[8,16],\"__pivot\":["
    "0.5,1],"
    "\"width\":16,\"height\":16,\"fieldInstances\":["
    "{\"__identifier\":\"Names\",\"__type\":\"Array<String>\",\"__value\":["
    "\"Köy\",\"A\"]},"
    "{\"__identifier\":\"Target\",\"__type\":\"EntityRef\",\"__value\":null},"
    "{\"__identifier\":\"Solid\",\"__type\":\"Bool\",\"__value\":true}]}]},"
    "{\"__identifier\":\"Walls\",\"__type\":\"IntGrid\",\"__gridSize\":16,"
    "\"__cWid\":2,\"__cHei\":2,\"intGridCsv\":[0,2,3,0],\"autoLayerTiles\":["
    "{\"px\":[16,0],\"f\":3,\"t\":0},{\"px\":[16,0],\"f\":0,\"t\":42,\"a\":0.5}"
    "]}]},"
    "{\"identifier\":\"Cave\",\"worldX\":-32,\"worldY\":48,\"pxWid\":32,"
    "\"pxHei\":32,"
    "\"layerInstances\":null,\"externalRelPath\":\"cave.ldtkl\"}]}";
static const char external[] =
    "{\"layerInstances\":[{\"__identifier\":\"Terrain\",\"__type\":\"Tiles\","
    "\"__gridSize\":16,\"gridTiles\":[{\"px\":[0,0],\"t\":5}]}]}";
static const char ldtk_surface[] =
    "{\"defaultGridSize\":16,\"levels\":[{\"identifier\":\"Shore\","
    "\"worldX\":0,\"worldY\":0,\"pxWid\":64,\"pxHei\":32,\"layerInstances\":["
    "{\"__identifier\":\"Surface\",\"__type\":\"IntGrid\",\"__gridSize\":16,"
    "\"__cWid\":4,\"__cHei\":2,\"intGridCsv\":[1,2,3,4,4,3,2,1],"
    "\"autoLayerTiles\":[{\"px\":[0,0],\"t\":0},{\"px\":[16,0],\"t\":1}]}]}]}";

static bool equal(MtMapSpan span, const char *s) {
  return strlen(s) == span.size && memcmp(span.data, s, span.size) == 0;
}

static void snapshot(const MtMap2D *input) {
  static const char path[] = "mathot_editor_map_snap.tmp";
  FILE *file = fopen(path, "w+b");
  CHECK(file && mt_map_write(input, file));
  CHECK(fseek(file, 0, SEEK_SET) == 0);
  MtMap2D *map = NULL;
  CHECK(mt_map_read(file, &map, NULL) == MT_SUCCESS && map &&
        map->digest == input->digest);
  CHECK(!mt_map_changed(map) && !mt_map_path(map));
  CHECK(map->field_count == input->field_count &&
        map->collider_count == input->collider_count);
  CHECK(map->int_grid_count == input->int_grid_count &&
        map->int_cell_count == input->int_cell_count);
  for (uint32_t i = 0; i < input->int_cell_count; ++i)
    CHECK(map->int_cells[i] == input->int_cells[i]);
  for (uint32_t i = 0; i < input->file_count; ++i) {
    const MtMapSource a = mt_map_source(input, i);
    const MtMapSource b = mt_map_source(map, i);
    CHECK(!strcmp(a.name, b.name) && a.bytes.size == b.bytes.size &&
          !memcmp(a.bytes.data, b.bytes.data, a.bytes.size));
  }
  CHECK(!mt_map_source(map, map->file_count).bytes.data);
  MtMap2D *prev = map;
  CHECK(fseek(file, -1, SEEK_END) == 0 && fputc('!', file) != EOF);
  CHECK(fseek(file, 0, SEEK_SET) == 0);
  CHECK(mt_map_read(file, &map, NULL) != MT_SUCCESS && map == prev);
  CHECK(fclose(file) == 0);
  file = fopen(path, "w+b");
  CHECK(file && mt_map_write(NULL, file));
  CHECK(fseek(file, 0, SEEK_SET) == 0);
  CHECK(mt_map_read(file, &map, NULL) == MT_SUCCESS && !map);
  CHECK(fclose(file) == 0);
  CHECK(remove(path) == 0);
}

static void check_tiled(void) {
  MtMapSource files[] = {{"level.tmj", {tiled, sizeof tiled - 1}},
                         {"defs/terrain.tsx", {tiles, sizeof tiles - 1}}};
  MtMap2D *map = NULL;
  CHECK(mt_map_decode(files, 2, &map, NULL) == MT_SUCCESS);
  CHECK(map->layer_count == 4 && map->tile_count == 4 &&
        map->collider_count == 5);
  CHECK(map->layers[1].opacity == 0.5f && map->layers[1].tile_count == 4);
  CHECK(map->tiles[0].rect.x == 0 && map->tiles[0].rect.y == 0);
  CHECK(map->tiles[1].flags == MT_MAP_FLIP_X && map->tiles[3].id == 2);
  CHECK(map->tiles[2].flags == (MT_MAP_DIAGONAL | MT_MAP_FLIP_Y));
  CHECK(map->colliders[0].box.max.x == 0.5f &&
        map->colliders[0].box.max.y == 0.75f);
  CHECK(map->colliders[1].box.min.x == 1.5f &&
        map->colliders[1].box.max.x == 2);
  CHECK(map->colliders[2].box.min.x == -0.75f &&
        map->colliders[2].box.max.y == -0.5f);
  CHECK(map->colliders[4].group == 8 && !map->layers[3].visible);
  CHECK(map->entity_count == 2 && map->field_count == 2);
  CHECK(!strcmp(map->entities[0].name, "Anahtar 🔑") &&
        !strcmp(map->entities[0].id, "5"));
  CHECK(equal(map->fields[0].value, "9007199254740993") &&
        equal(map->fields[1].value, "\"x\\ny\""));
  snapshot(map);
  MtMap2D *prev = map;
  CHECK(mt_map_decode(files, 1, &map, NULL) != MT_SUCCESS && map == prev);
  files[1].name = "terrain.tsx";
  CHECK(mt_map_decode(files + 1, 1, &map, NULL) == MT_SUCCESS);
  CHECK(map->tile_count == 2 && map->collider_count == 2 &&
        !strcmp(map->layers[0].name, "Grass & rock"));
  snapshot(map);
  mt_map_free(map);
}

static void check_ldtk(void) {
  const MtMapSource files[] = {{"level.ldtk", {ldtk, sizeof ldtk - 1}},
                               {"cave.ldtkl", {external, sizeof external - 1}}};
  MtMap2D *map = NULL;
  CHECK(mt_map_decode(files, 2, &map, NULL) == MT_SUCCESS);
  CHECK(map->layer_count == 3 && map->tile_count == 3 &&
        map->collider_count == 3);
  CHECK(!strcmp(map->layers[0].name, "Walls") &&
        !strcmp(map->layers[2].level, "Cave"));
  CHECK(map->tiles[0].id == 0 && map->tiles[1].id == 42 &&
        map->tiles[1].opacity == 0.5f);
  CHECK(map->tiles[0].rect.x == 0 && map->tiles[0].rect.y == 0);
  CHECK(map->tiles[2].rect.x == 1 && map->tiles[2].rect.y == 0);
  CHECK(map->entities[0].rect.x == -0.5f && map->entities[0].rect.y == 0);
  CHECK(map->entities[0].solid && !strcmp(map->entities[0].id, "door-1"));
  CHECK(map->colliders[0].group == 2 && map->colliders[1].group == 3);
  CHECK(map->field_count == 3 &&
        equal(map->fields[0].value, "[\"Köy\",\"A\"]") &&
        equal(map->fields[1].value, "null") &&
        !strcmp(map->fields[1].type, "EntityRef"));
  /* The Walls IntGrid keeps its CSV values with +Y up row order. */
  CHECK(map->int_grid_count == 1 && map->int_cell_count == 4);
  CHECK(!strcmp(map->int_grids[0].name, "Walls") &&
        !strcmp(map->int_grids[0].level, "Hills") &&
        map->int_grids[0].layer == 0 && map->int_grids[0].columns == 2 &&
        map->int_grids[0].rows == 2 && map->int_grids[0].first_cell == 0);
  CHECK(map->int_grids[0].origin.x == -1 && map->int_grids[0].origin.y == -1 &&
        map->int_grids[0].tile_size.x == 1 &&
        map->int_grids[0].tile_size.y == 1);
  CHECK(mt_map_intgrid_get(map, 0, (MtTileCoord){0, 1}) == 0 &&
        mt_map_intgrid_get(map, 0, (MtTileCoord){1, 1}) == 2);
  CHECK(mt_map_intgrid_get(map, 0, (MtTileCoord){0, 0}) == 3 &&
        mt_map_intgrid_get(map, 0, (MtTileCoord){1, 0}) == 0);
  CHECK(mt_map_intgrid_get(map, 0, (MtTileCoord){-1, 0}) == 0 &&
        mt_map_intgrid_get(map, 0, (MtTileCoord){0, 2}) == 0 &&
        mt_map_intgrid_get(map, 1, (MtTileCoord){0, 0}) == 0 &&
        mt_map_intgrid_get(NULL, 0, (MtTileCoord){0, 0}) == 0);
  CHECK(mt_map_intgrid_sample_world(map, 0, (MtVec2){-0.5f, -0.5f}) == 3 &&
        mt_map_intgrid_sample_world(map, 0, (MtVec2){0.5f, 0.5f}) == 2 &&
        mt_map_intgrid_sample_world(map, 0, (MtVec2){0.5f, -0.5f}) == 0 &&
        mt_map_intgrid_sample_world(map, 0, (MtVec2){-0.5f, 0.5f}) == 0);
  CHECK(mt_map_intgrid_sample_world(map, 0, (MtVec2){-1.5f, -0.5f}) == 0 &&
        mt_map_intgrid_sample_world(map, 0, (MtVec2){1.5f, 0.5f}) == 0 &&
        mt_map_intgrid_sample_world(map, 0, (MtVec2){NAN, 0.0f}) == 0 &&
        mt_map_intgrid_sample_world(map, 0, (MtVec2){0.0f, INFINITY}) == 0);
  snapshot(map);
  mt_map_free(map);
}

/* A non-solid IntGrid layer with visual autoLayerTiles still keeps its data
 * values, and the snapshot restores them byte for byte. */
static void check_ldtk_intgrid_data(void) {
  const MtMapSource file = {"shore.ldtk",
                            {ldtk_surface, sizeof ldtk_surface - 1}};
  MtMap2D *map = NULL;
  CHECK(mt_map_decode(&file, 1, &map, NULL) == MT_SUCCESS);
  CHECK(map->layer_count == 1 && map->collider_count == 0);
  CHECK(map->tile_count == 2 && map->tiles[0].id == 0 && map->tiles[1].id == 1);
  CHECK(map->int_grid_count == 1 && map->int_cell_count == 8);
  CHECK(!strcmp(map->int_grids[0].name, "Surface") &&
        !strcmp(map->int_grids[0].level, "Shore") &&
        map->int_grids[0].layer == 0 && map->int_grids[0].columns == 4 &&
        map->int_grids[0].rows == 2 && map->int_grids[0].first_cell == 0);
  CHECK(map->int_grids[0].origin.x == -2 && map->int_grids[0].origin.y == -1 &&
        map->int_grids[0].tile_size.x == 1 &&
        map->int_grids[0].tile_size.y == 1);
  /* Top row is stone/grass/water/ice, bottom row is the mirrored order. */
  CHECK(mt_map_intgrid_get(map, 0, (MtTileCoord){0, 1}) == 1 &&
        mt_map_intgrid_get(map, 0, (MtTileCoord){1, 1}) == 2 &&
        mt_map_intgrid_get(map, 0, (MtTileCoord){2, 1}) == 3 &&
        mt_map_intgrid_get(map, 0, (MtTileCoord){3, 1}) == 4);
  CHECK(mt_map_intgrid_get(map, 0, (MtTileCoord){0, 0}) == 4 &&
        mt_map_intgrid_get(map, 0, (MtTileCoord){1, 0}) == 3 &&
        mt_map_intgrid_get(map, 0, (MtTileCoord){2, 0}) == 2 &&
        mt_map_intgrid_get(map, 0, (MtTileCoord){3, 0}) == 1);
  CHECK(mt_map_intgrid_get(map, 0, (MtTileCoord){4, 0}) == 0 &&
        mt_map_intgrid_get(map, 0, (MtTileCoord){0, -1}) == 0);
  CHECK(mt_map_intgrid_sample_world(map, 0, (MtVec2){-1.5f, -0.5f}) == 4 &&
        mt_map_intgrid_sample_world(map, 0, (MtVec2){1.5f, 0.5f}) == 4 &&
        mt_map_intgrid_sample_world(map, 0, (MtVec2){0.5f, -0.5f}) == 2);
  CHECK(mt_map_intgrid_sample_world(map, 0, (MtVec2){-2.0f, -1.0f}) == 4 &&
        mt_map_intgrid_sample_world(map, 0, (MtVec2){-1.0f, -1.0f}) == 3);
  CHECK(mt_map_intgrid_sample_world(map, 0, (MtVec2){-2.5f, -0.5f}) == 0 &&
        mt_map_intgrid_sample_world(map, 0, (MtVec2){2.0f, 0.5f}) == 0 &&
        mt_map_intgrid_sample_world(map, 0, (MtVec2){0.5f, 1.0f}) == 0 &&
        mt_map_intgrid_sample_world(map, 0, (MtVec2){0.5f, -1.5f}) == 0 &&
        mt_map_intgrid_sample_world(map, 0, (MtVec2){NAN, NAN}) == 0);
  snapshot(map);
  mt_map_free(map);
}

static void check_chunks(void) {
  const char text[] =
      "{\"width\":0,\"height\":0,\"infinite\":true,\"tilewidth\":8,"
      "\"tileheight\":16,"
      "\"tilesets\":[{\"firstgid\":1,\"tilewidth\":8,\"tileheight\":16,"
      "\"columns\":1,\"tilecount\":1},"
      "{\"firstgid\":33,\"tilewidth\":8,\"tileheight\":16,\"columns\":2,"
      "\"tilecount\":2,"
      "\"tiles\":[{\"id\":1,\"objectgroup\":{\"objects\":[{\"x\":4,\"y\":0,"
      "\"width\":4,\"height\":16}]}}]}],"
      "\"layers\":[{\"type\":\"tilelayer\",\"chunks\":[{\"x\":-2,\"y\":-1,"
      "\"width\":2,\"height\":1,\"data\":[34,1]}]}]}";
  MtMap2D *map = NULL;
  const MtMapSource file = {"chunk.tmj", {text, sizeof text - 1}};
  CHECK(mt_map_decode(&file, 1, &map, NULL) == MT_SUCCESS);
  CHECK(map->tile_count == 2 && map->tiles[0].rect.x == -2 &&
        map->tiles[0].rect.y == 0);
  CHECK(map->tiles[0].source.x == 8 && map->collider_count == 1);
  CHECK(map->colliders[0].box.min.x == -1.5f);
  mt_map_free(map);
}

static void check_tile_objects(void) {
  static const char text[] =
      "{\"infinite\":true,\"tilewidth\":16,\"tileheight\":16,"
      "\"tilesets\":[{\"firstgid\":1,\"source\":\"parts.tsj\"}],"
      "\"layers\":[{\"type\":\"objectgroup\",\"id\":7,\"name\":\"Walls\","
      "\"objects\":[{\"gid\":2147483649,\"x\":16,\"y\":16,\"width\":32,"
      "\"height\":32},"
      "{\"gid\":2,\"x\":32,\"y\":32,\"visible\":false},"
      "{\"gid\":1,\"x\":16,\"y\":64,\"properties\":["
      "{\"type\":\"bool\",\"name\":\"solid\",\"value\":false}]}]}]}";
  static const char set[] =
      "{\"objectalignment\":\"center\",\"tilewidth\":16,\"tileheight\":16,"
      "\"columns\":2,\"tilecount\":2,\"tiles\":[{\"id\":0,"
      "\"objectgroup\":{\"offsetx\":2,\"objects\":[{\"x\":2,"
      "\"y\":0,\"width\":4,\"height\":16}]}},"
      "{\"id\":1,\"class\":\"Solid\"}]}";
  MtMapSource files[] = {{"walls.tmj", {text, sizeof text - 1}},
                         {"parts.tsj", {set, sizeof set - 1}}};
  MtMap2D *map = NULL;
  CHECK(mt_map_decode(files, 2, &map, NULL) == MT_SUCCESS);
  CHECK(map->tile_count == 3 && map->entity_count == 3);
  /* A mirrored tile with a partial collider must retain its opening even
   * inside a solid object group. Hidden objects can still be solid. */
  CHECK(map->collider_count == 2 && map->entities[0].gid == 1);
  CHECK(map->entities[0].rect.x == 0 && map->entities[0].rect.y == -2);
  CHECK(map->colliders[0].box.min.x == 1 &&
        map->colliders[0].box.max.x == 1.5f);
  CHECK(map->colliders[1].group == 7 && map->tiles[1].opacity == 0);
  CHECK(map->entities[1].solid && !map->entities[1].visible &&
        map->entities[1].rect.width == 1 && !map->entities[2].solid);
  MtMap2D *prev = map;
  const char bad[] = "{\"objectalignment\":\"somewhere\"}";
  files[1].bytes = (MtMapSpan){bad, sizeof bad - 1};
  CHECK(mt_map_decode(files, 2, &map, NULL) != MT_SUCCESS && map == prev);
  mt_map_free(map);
}

static void check_order(void) {
#define ORDER(key)                                                             \
  "{\"renderorder\":\"" key "\",\"width\":2,\"height\":2,\"tilewidth\":1,"     \
  "\"tileheight\":1,\"layers\":[{\"type\":\"tilelayer\",\"data\":[1,2,3,4]}]}"
  static const char *const orders[] = {ORDER("right-down"), ORDER("left-down"),
                                       ORDER("right-up"), ORDER("left-up"),
                                       ORDER("unknown")};
#undef ORDER
  static const unsigned expected[4][4] = {
      {1, 2, 3, 4}, {2, 1, 4, 3}, {3, 4, 1, 2}, {4, 3, 2, 1}};
  MtMap2D *map = NULL;
  for (size_t k = 0; k < 5; ++k) {
    const MtMapSource file = {"ordered.tmj", {orders[k], strlen(orders[k])}};
    MtMap2D *prev = map;
    const MtResult status = mt_map_decode(&file, 1, &map, NULL);
    if (k == 4) {
      CHECK(status != MT_SUCCESS && map == prev);
      break;
    }
    CHECK(status == MT_SUCCESS && map && map->tile_count == 4);
    for (size_t i = 0; i < 4; ++i) {
      const MtMapTile tile = map->tiles[i];
      CHECK(tile.id == expected[k][i]);
      CHECK(tile.rect.x == (float)((tile.id - 1) % 2) - 1);
      CHECK(tile.rect.y == (tile.id > 2 ? -1.0f : 0.0f));
    }
  }
  mt_map_free(map);
}

static void check_binary(void) {
#define BINARY_LAYER(compression, payload)                                     \
  "{\"infinite\":true,\"tilewidth\":16,\"tileheight\":16,\"layers\":[{"        \
  "\"type\":\"tilelayer\",\"encoding\":\"base64\",\"compression\":"            \
  "\"" compression                                                             \
  "\",\"chunks\":[{\"width\":2,\"height\":2,\"data\":\"" payload "\"}]}]}"
  static const char *const valid[] = {
      BINARY_LAYER("", "AQAAAAAA\\nAAACAAAAAwAA4A=="),
#ifdef MATHOT_HAS_FILES
      BINARY_LAYER("zlib", "eJxjZIAAJiBmZmB4AAABHADn"),
      BINARY_LAYER("gzip", "H4sIAAAAAAAC/2NkgAAmIGZmYHgAAC+QSbIQAAAA"),
#endif
  };
  static const char *const broken[] = {
      BINARY_LAYER("", "AQAAAAAAAAACAAAAAwAA4B=="),
      BINARY_LAYER("", "AQAAAA=="),
      BINARY_LAYER("", "AQAAAA==AA"),
      BINARY_LAYER("", "AQAA#AAAAAACAAAAAwAA4A=="),
      BINARY_LAYER("zlib", "eJxjZIAAJiBmZmB4AAABHAB4"),
      BINARY_LAYER("gzip", "H4sIAAAAAAAC/2NkgAAmIGZmYHgAADAxMjMQAAAA"),
      BINARY_LAYER("gzip", "H4sIAAAAAAAC/2NkgAAmIGZmYHgAAC+QSbIQAA=="),
      BINARY_LAYER("zstd", "AQAAAAAAAAACAAAAAwAA4A=="),
  };
#undef BINARY_LAYER
  MtMap2D *map = NULL;
  for (size_t i = 0; i < sizeof valid / sizeof valid[0]; ++i) {
    const MtMapSource src = {"compressed.tmj", {valid[i], strlen(valid[i])}};
    CHECK(mt_map_decode(&src, 1, &map, NULL) == MT_SUCCESS);
    CHECK(map && map->tile_count == 3 && map->tiles[0].id == 1 &&
          map->tiles[1].id == 2 && map->tiles[2].id == 3 &&
          map->tiles[2].flags == 7 && map->tiles[2].rect.x == 1 &&
          map->tiles[2].rect.y == -2);
  }
  MtMap2D *prev = map;
  for (size_t i = 0; i < sizeof broken / sizeof broken[0]; ++i) {
    const MtMapSource src = {"bad.tmj", {broken[i], strlen(broken[i])}};
    CHECK(mt_map_decode(&src, 1, &map, NULL) != MT_SUCCESS && map == prev);
  }
  mt_map_free(map);
}

static void check_index(void) {
  /* Cross full and partial index blocks, then compare with a linear scan. */
  static const char header[] =
      "{\"width\":127,\"height\":33,\"tilewidth\":16,\"tileheight\":16,"
      "\"layers\":[{\"name\":\"Walls\",\"type\":\"tilelayer\",\"data\":[";
  static const char tail[] = "]}]}";
  enum { CELLS = 127 * 33 };
  char text[sizeof header + 2 * (size_t)CELLS + sizeof tail];
  size_t n = 0;
  for (size_t i = 0; i < sizeof header - 1; ++i)
    text[n++] = header[i];
  for (int i = 0; i < CELLS; ++i) {
    if (i)
      text[n++] = ',';
    text[n++] = '1';
  }
  for (size_t i = 0; i < sizeof tail - 1; ++i)
    text[n++] = tail[i];
  const MtMapSource file = {"wide.tmj", {text, n}};
  MtMap2D *map = NULL;
  CHECK(mt_map_decode(&file, 1, &map, NULL) == MT_SUCCESS);
  CHECK(map->tile_count == CELLS && map->collider_count == CELLS);
  for (int x = -70; x < 70; x += 13) {
    for (int y = -18; y <= 18; y += 6) {
      const MtAabb2 area = {{(float)x - 1.5f, (float)y - 0.5f},
                            {(float)x + 2, (float)y + 1}};
      uint32_t first = 0;
      for (uint32_t i = 0; i < CELLS; ++i) {
        const MtAabb2 b = map->colliders[i].box;
        if (b.min.x > area.max.x || b.min.y > area.max.y ||
            b.max.x < area.min.x || b.max.y < area.min.y)
          continue;
        CHECK(mt_map_next_collider(map, area, first) == i);
        CHECK(mt_map_next_tile(map, map->layers, area, first) == i);
        first = i + 1;
      }
      CHECK(mt_map_next_collider(map, area, first) == UINT32_MAX);
      CHECK(mt_map_next_tile(map, map->layers, area, first) == UINT32_MAX);
    }
  }
  const MtAabb2 invalid[] = {
      {{0.25f, 0}, {-0.25f, 0}}, {{-INFINITY, 0}, {0, 0}}, {{0, NAN}, {1, 1}}};
  for (size_t i = 0; i < sizeof invalid / sizeof invalid[0]; ++i) {
    CHECK(mt_map_next_collider(map, invalid[i], 0) == UINT32_MAX);
    CHECK(mt_map_next_tile(map, map->layers, invalid[i], 0) == UINT32_MAX);
  }
  CHECK(mt_map_next_collider(NULL, (MtAabb2){0}, 0) == UINT32_MAX);
  CHECK(mt_map_next_tile(map, NULL, (MtAabb2){0}, 0) == UINT32_MAX);
  CHECK(mt_map_next_tile(map, map->layers, (MtAabb2){0}, UINT32_MAX) ==
        UINT32_MAX);
  mt_map_free(map);
}

static void failures(void) {
  static const char *const bad[] = {
      "",
      "[]",
      "{\"width\":1,\"width\":2}",
      "{\"\\ud800\":0}",
      "{\"x\":01}",
      "{\"z\":\"\xc0\xaf\"}",
      "{\"x\":1e999,\"width\":1}",
      "{} trailing",
      "{\"width\":1,\"height\":1,\"tilewidth\":1,\"tileheight\":1,\"layers\":[{"
      "\"type\":\"tilelayer\",\"data\":[4294967296]}]}",
      "{\"width\":1,\"height\":1,\"tilewidth\":1,\"tileheight\":1,\"layers\":[{"
      "\"type\":\"tilelayer\",\"data\":[-1]}]}",
      "{\"width\":1,\"height\":1,\"tilewidth\":1,\"tileheight\":1,\"layers\":[{"
      "\"type\":\"tilelayer\",\"data\":[]}]}",
      "{\"width\":1,\"height\":1,\"tilewidth\":1,\"tileheight\":1,\"layers\":[{"
      "\"type\":\"tilelayer\",\"data\":\"AQAAAA==\"}]}",
      "{\"width\":1,\"height\":1,\"tilewidth\":1,\"tileheight\":1,\"layers\":[]"
      ",\"tilesets\":[{\"source\":\"../secret.tsx\",\"firstgid\":1}]}",
      "{\"width\":1,\"height\":1,\"tilewidth\":1,\"tileheight\":1,\"layers\":[]"
      ",\"tilesets\":[{\"source\":\"C:\\\\x.tsx\",\"firstgid\":1}]}",
      "{\"width\":1,\"height\":1,\"tilewidth\":1,\"tileheight\":1,\"layers\":[{"
      "\"type\":\"group\",\"layers\":false}]}",
      "{\"width\":1,\"height\":1,\"tilewidth\":1,\"tileheight\":1,\"layers\":[{"
      "\"type\":\"objectgroup\",\"objects\":[{\"width\":1e999}]}]}",
      "{\"width\":1,\"height\":1,\"tilewidth\":1,\"tileheight\":1,\"layers\":[{"
      "\"type\":\"objectgroup\",\"objects\":[{\"properties\":[{\"name\":\"x\"}]"
      "}]}]}",
      "{\"width\":1,\"height\":1,\"tilewidth\":1,\"tileheight\":1,\"layers\":[{"
      "\"type\":\"objectgroup\",\"name\":\"Collider\",\"objects\":[{"
      "\"polygon\":[]}]}]}",
      "{\"width\":1,\"height\":1,\"tilewidth\":1,\"tileheight\":1,\"layers\":[]"
      ",\"orientation\":\"hexagonal\"}"};
  MtMap2D *map = NULL;
  MtMapError err = {0};
  for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
    const MtMapSource file = {"bad.tmj", {bad[i], strlen(bad[i])}};
    CHECK(mt_map_decode(&file, 1, &map, &err) != MT_SUCCESS && !map &&
          err.message[0]);
  }
  static const char *const xml[] = {
      "<!DOCTYPE evil><tileset/>",
      "<tileset><tile></tileset>",
      "<tileset name='&external;'/>",
      "<tileset a='1' a='2'/>",
      "<tileset columns='1' tilewidth='4' tileheight='4' tilecount='1'><tile "
      "id='2'/></tileset>",
      "<tileset columns='1' tilewidth='4' tileheight='4' tilecount='1'><image "
      "source='/x.png'/></tileset>"};
  for (size_t i = 0; i < sizeof xml / sizeof xml[0]; ++i) {
    const MtMapSource file = {"bad.tsx", {xml[i], strlen(xml[i])}};
    CHECK(mt_map_decode(&file, 1, &map, &err) != MT_SUCCESS && !map &&
          err.message[0]);
  }
  CHECK(!mt_map_path_supported(NULL) && !mt_map_path_supported("world.tmx"));
  CHECK(mt_map_path_supported("level.LDtk") &&
        mt_map_path_supported("art.TSX"));
  err.message[0] = 0;
  CHECK(mt_map_load(NULL, &map, &err) == MT_ERROR_INVALID_ARGUMENT &&
        err.message[0]);
  err.message[0] = 0;
  CHECK(mt_map_read(NULL, &map, &err) == MT_ERROR_INVALID_ARGUMENT &&
        err.message[0]);
  CHECK(mt_map_decode(NULL, 0, &map, NULL) == MT_ERROR_INVALID_ARGUMENT);
  MtMapSource many[MT_MAP_MAX_FILES + 1] = {{"level.tmj", {"", SIZE_MAX}}};
  CHECK(mt_map_decode(many, MT_MAP_MAX_FILES + 1, &map, NULL) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_map_decode(many, 1, &map, NULL) == MT_ERROR_UNSUPPORTED && !map);
  many[0] = (MtMapSource){"terrain.tsx", {tiles, sizeof tiles - 1}};
  many[1] = (MtMapSource){"unused.png", {"x", 1}};
  CHECK(mt_map_decode(many, 2, &map, NULL) == MT_ERROR_INVALID_ARGUMENT &&
        !map);
  CHECK(!mt_map_write(NULL, NULL) && !mt_map_changed(NULL));
  mt_map_free(NULL);
}

/* Every prefix of a valid document plus mutations of structural bytes. */
static void corpus(MtMapSource *files) {
  MtMap2D *map = NULL;
  CHECK(mt_map_decode(files, 2, &map, NULL) == MT_SUCCESS);
  MtMap2D *original = map;
  for (unsigned i = 0; i < 2; ++i) {
    const MtMapSpan saved = files[i].bytes;
    for (size_t len = 0; len < saved.size; ++len) {
      files[i].bytes.size = len;
      CHECK(mt_map_decode(files, 2, &map, NULL) != MT_SUCCESS &&
            map == original);
    }
    CHECK(saved.size > 0);
    char *data = malloc(saved.size);
    CHECK(data);
    for (size_t j = 0; j < saved.size; ++j)
      data[j] = saved.data[j];
    files[i].bytes = (MtMapSpan){data, saved.size};
    for (size_t j = 0; j < saved.size; j += 3) {
      data[j] = (char)0xff;
      CHECK(mt_map_decode(files, 2, &map, NULL) != MT_SUCCESS &&
            map == original);
      data[j] = saved.data[j];
    }
    for (size_t j = 0; j < saved.size; ++j) {
      data[j] = "0]}<{&\""[j % 7];
      MtMap2D *variant = NULL;
      if (mt_map_decode(files, 2, &variant, NULL) == MT_SUCCESS) {
        CHECK(variant && variant->file_count == 2);
        for (uint32_t k = 0; k < variant->entity_count; ++k) {
          const MtMapEntity *obj = &variant->entities[k];
          CHECK(obj->first_field + obj->field_count <= variant->field_count);
        }
      } else
        CHECK(!variant);
      mt_map_free(variant);
      data[j] = saved.data[j];
    }
    files[i].bytes = saved;
    free(data);
  }
  mt_map_free(map);
}

int main(void) {
  check_tiled();
  check_ldtk();
  check_ldtk_intgrid_data();
  check_chunks();
  check_tile_objects();
  check_order();
  check_binary();
  check_index();
  failures();
  corpus((MtMapSource[]){{"level.tmj", {tiled, sizeof tiled - 1}},
                         {"defs/terrain.tsx", {tiles, sizeof tiles - 1}}});
  corpus((MtMapSource[]){{"level.ldtk", {ldtk, sizeof ldtk - 1}},
                         {"cave.ldtkl", {external, sizeof external - 1}}});
  puts("EDITOR_MAP_OK formats=3 snapshots=3 prefixes=all");
  return 0;
}
