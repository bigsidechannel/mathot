#include "draw.h"
#include "library_internal.h"

/* Texture uploads and ownership changes happen before rendering. The
 * per-frame renderer only reads the snapshot and a bounded sprite batch. */
typedef struct {
  MtTexture texture;
  float width, height;
} MapSheet;

struct StudioMap {
  MtMap2D *map;
  MtRenderer *renderer;
  MapSheet sheets[MT_MAP_MAX_FILES];
  bool blocked[MT_EDITOR_TILE_CELLS];
};

bool studio_nav_blocked(const Studio *s, int index) {
  return s->tiles.col[index] || s->app.tiles[index] == 2 ||
         (s->world && s->world->blocked[index]);
}

bool studio_map_solid_at(const MtMap2D *map, MtVec2 point) {
  const MtAabb2 probe = {point, point};
  for (uint32_t i = mt_map_next_collider(map, probe, 0); i != UINT32_MAX;
       i = mt_map_next_collider(map, probe, i + 1)) {
    const MtAabb2 box = map->colliders[i].box;
    if (box.min.x <= point.x && point.x < box.max.x && box.min.y <= point.y &&
        point.y < box.max.y)
      return true;
  }
  return false;
}

void studio_map_free(StudioMap *world) {
  if (!world)
    return;
  for (uint32_t i = 0; i < world->map->file_count; ++i)
    if (world->sheets[i].texture.id)
      (void)mt_texture_release(world->renderer, world->sheets[i].texture);
  mt_map_free(world->map);
  SDL_free(world);
}

void studio_map_swap(Studio *s, StudioMap **other) {
  StudioMap *old = s->world;
  s->world = *other;
  *other = old;
  s->app.world_map = s->world ? s->world->map : NULL;
  if (s->world || old)
    ++s->tile_col_rev;
}

static bool upload(Studio *s, MapSheet *sheet, MtMapSpan png) {
  SDL_IOStream *stream = SDL_IOFromConstMem(png.data, png.size);
  SDL_Surface *image = stream ? SDL_LoadPNG_IO(stream, true) : NULL;
  if (!image)
    return false;
  SDL_Surface *rgba = SDL_ConvertSurface(image, SDL_PIXELFORMAT_RGBA32);
  SDL_DestroySurface(image);
  if (!rgba)
    return false;
  sheet->width = (float)rgba->w;
  sheet->height = (float)rgba->h;
  const bool ok = studio_lib_upload(s, rgba, &sheet->texture);
  SDL_DestroySurface(rgba);
  return ok;
}

bool studio_map_build(Studio *s, MtMap2D *map, StudioMap **out) {
  if (!map)
    return true;
  StudioMap *world = SDL_calloc(1, sizeof *world);
  if (!world) {
    mt_map_free(map);
    return false;
  }
  world->map = map;
  world->renderer = s->renderer;
  for (uint32_t i = 0; i < map->file_count; ++i) {
    const MtMapSource source = mt_map_source(map, i);
    if (studio_lib_extension(source.name, ".png") &&
        !upload(s, &world->sheets[i], source.bytes)) {
      studio_map_free(world);
      return false;
    }
  }
  for (int i = 0; i < MT_EDITOR_TILE_CELLS; ++i) {
    const int col = i % MT_EDITOR_TILE_COLS, row = i / MT_EDITOR_TILE_COLS;
    const MtVec2 center = {(float)col - 0.5f * MT_EDITOR_TILE_COLS + 0.5f,
                           (float)row - 0.5f * MT_EDITOR_TILE_ROWS + 0.5f};
    world->blocked[i] = studio_map_solid_at(map, center);
  }
  *out = world;
  return true;
}

bool studio_map_load(Studio *s, const char *scene, StudioMap **out) {
  char path[1100];
  const int n = SDL_snprintf(path, sizeof path, "%s.mtmap", scene);
  if (n < 0 || (size_t)n >= sizeof path)
    return false;
  FILE *file = fopen(path, "rb");
  if (!file)
    return errno == ENOENT;
  MtMap2D *map = NULL;
  const MtResult result = mt_map_read(file, &map, NULL);
  if (fclose(file) || result != MT_SUCCESS) {
    mt_map_free(map);
    return false;
  }
  return studio_map_build(s, map, out);
}

typedef struct {
  MtVec2 origin;
  MtRect viewport;
  float zoom;
} MapView;

static MtRect screen_rect(MapView view, MtRect r) {
  return (MtRect){view.origin.x + r.x * view.zoom,
                  view.origin.y - (r.y + r.height) * view.zoom,
                  r.width * view.zoom, r.height * view.zoom};
}

static MtAabb2 visible_area(MapView view) {
  const MtRect r = view.viewport;
  return (MtAabb2){{(r.x - view.origin.x) / view.zoom,
                    (view.origin.y - r.y - r.height) / view.zoom},
                   {(r.x + r.width - view.origin.x) / view.zoom,
                    (view.origin.y - r.y) / view.zoom}};
}

static bool on_screen(MtRect r, MtRect area) {
  return r.x < area.x + area.width && r.x + r.width >= area.x &&
         r.y < area.y + area.height && r.y + r.height >= area.y;
}

static MtSpriteRegion sprite(const StudioMap *world, MtRect r,
                             const MtMapTile *tile, float opacity) {
  const float alpha = opacity * tile->opacity;
  MtSpriteRegion region = {
      .center = {r.x + r.width * 0.5f, r.y + r.height * 0.5f},
      .size = {r.width, r.height},
      .uv_max = {1, 1},
      .tint = {1, 1, 1, alpha},
      .screen_space = true,
      .filter = MT_FILTER_NEAREST,
      .blend = MT_BLEND_ALPHA};
  if (tile->image == UINT32_MAX) {
    const uint32_t id = tile->id ? tile->id - 1U : 0;
    region.tint =
        studio_theme_color(studio_tile_palette_color(
                               (uint8_t)(id % STUDIO_TILE_PALETTE_COUNT + 1)),
                           alpha);
    return region;
  }
  const MapSheet sheet = world->sheets[tile->image];
  const MtRect src = tile->source;
  region.texture = sheet.texture;
  bool x = (tile->flags & MT_MAP_FLIP_X) != 0;
  bool y = (tile->flags & MT_MAP_FLIP_Y) != 0;
  if (tile->flags & MT_MAP_DIAGONAL) {
    /* Transpose first, then reflect in screen space. A quarter-turn
     * exchanges the sprite axes and reverses the new vertical axis. */
    const bool old_x = x;
    x = !y;
    y = old_x;
    region.radians = 1.57079632679f;
    region.size = (MtVec2){r.height, r.width};
  }
  region.uv_min = (MtVec2){(src.x + (x ? src.width : 0)) / sheet.width,
                           (src.y + (y ? src.height : 0)) / sheet.height};
  region.uv_max = (MtVec2){(src.x + (x ? 0 : src.width)) / sheet.width,
                           (src.y + (y ? 0 : src.height)) / sheet.height};
  return region;
}

/* Keep the original tokens untouched. Display code points missing from the
 * built-in font explicitly, without slicing a UTF-8 character mid-byte. */
void studio_map_caption(MtMapSpan input, char *out, size_t size) {
  if (!out || !size)
    return;
  size_t written = 0;
  while (input.data && input.size && *input.data) {
    const char *start = input.data;
    const Uint32 ch = SDL_StepUTF8(&input.data, &input.size);
    size_t bytes = (size_t)(input.data - start);
    char code[16];
    if (ch < 32) {
      start = " ";
      bytes = 1;
    } else if (ch != '?' && studio_glyph(ch) == studio_glyph('?')) {
      const int n = SDL_snprintf(code, sizeof code, "U+%04X", (unsigned)ch);
      if (n <= 0 || (size_t)n >= sizeof code)
        break;
      start = code;
      bytes = (size_t)n;
    }
    if (!bytes || bytes >= size - written)
      break;
    for (size_t k = 0; k < bytes; ++k)
      out[written++] = start[k];
  }
  out[written] = 0;
}

typedef struct {
  MtRect boxes[64];
  size_t count;
} Labels;

static bool reserve_label(Labels *labels, MtRect r) {
  if (labels->count >= SDL_arraysize(labels->boxes))
    return false;
  for (size_t i = 0; i < labels->count; ++i)
    if (on_screen(r, labels->boxes[i]))
      return false;
  labels->boxes[labels->count++] = r;
  return true;
}

static void draw_markers(Studio *s, MapView view, const MtMapLayer *layer,
                         Labels *labels) {
  const StudioTheme *th = studio_theme_current();
  for (uint32_t i = 0; i < layer->entity_count; ++i) {
    const MtMapEntity *obj = &s->world->map->entities[layer->first_entity + i];
    const MtRect r = screen_rect(view, obj->rect);
    if (!obj->visible || !on_screen(r, view.viewport))
      continue;
    const float x = r.x + r.width * 0.5f;
    const float y = r.y + r.height * 0.5f;
    const char *name = *obj->name ? obj->name : obj->type;
    char label[64];
    studio_map_caption((MtMapSpan){name, SDL_strlen(name)}, label,
                       sizeof label);
    const uint32_t color = obj->solid ? th->pause : th->focus;
    const MtRect v = view.viewport;
    if (x - 6 < v.x || x + 6 > v.x + v.width || y - 6 < v.y ||
        y + 6 > v.y + v.height)
      continue;
    studio_ui_box_alpha(s, (MtRect){x - 5, y - 5, 10, 10}, th->panel,
                        layer->opacity);
    studio_ui_box_alpha(s, (MtRect){x - 3, y - 3, 6, 6}, color, layer->opacity);
    if (!*label || v.width < 60 ||
        labels->count == SDL_arraysize(labels->boxes))
      continue;
    const float width =
        fminf(fminf(v.width - 8, 148), studio_ui_text_width(s, 0, label) + 16);
    const float left =
        SDL_clamp(x - width * 0.5f, v.x + 4, v.x + v.width - width - 4);
    const float top = y - 32 < v.y ? y + 10 : y - 30;
    const MtRect badge = {left, top, width, 20};
    if (top + 20 <= v.y + v.height && reserve_label(labels, badge)) {
      studio_ui_rounded_box_alpha(s, badge, th->radius_control, th->panel,
                                  0.96f);
      studio_ui_label_draw(s, left + 8, top + 10, 0, th->text_primary, label,
                           width - 16, true, false);
    }
  }
}

void studio_map_draw(Studio *s, MtRect viewport, MtVec2 origin, float zoom) {
  if (!s->world)
    return;
  const MtMap2D *map = s->world->map;
  const MapView view = {origin, viewport, zoom};
  const MtAabb2 visible = visible_area(view);
  MtSpriteRegion batch[128];
  size_t count = 0;
  for (uint32_t i = 0; i < map->layer_count; ++i) {
    const MtMapLayer *layer = &map->layers[i];
    if (!layer->visible || !layer->opacity)
      continue;
    for (uint32_t j = mt_map_next_tile(map, layer, visible, layer->first_tile);
         j != UINT32_MAX; j = mt_map_next_tile(map, layer, visible, j + 1)) {
      const MtMapTile *tile = &map->tiles[j];
      const MtRect r = screen_rect(view, tile->rect);
      if (!tile->opacity || !on_screen(r, viewport))
        continue;
      batch[count++] = sprite(s->world, r, tile, layer->opacity);
      if (count == SDL_arraysize(batch)) {
        if (mt_renderer_sprite_regions(s->renderer, (MtCamera2){.zoom = 1},
                                       batch, count) != MT_SUCCESS)
          s->ok = false;
        count = 0;
      }
    }
  }
  if (count && mt_renderer_sprite_regions(s->renderer, (MtCamera2){.zoom = 1},
                                          batch, count) != MT_SUCCESS)
    s->ok = false;
}

void studio_map_guides(Studio *s, MtRect viewport, MtVec2 origin, float zoom) {
  if (!s->world)
    return;
  const MapView view = {origin, viewport, zoom};
  const MtMap2D *map = s->world->map;
  Labels labels = {0};
  if (s->show_colliders) {
    const MtAabb2 visible = visible_area(view);
    for (uint32_t i = mt_map_next_collider(map, visible, 0); i != UINT32_MAX;
         i = mt_map_next_collider(map, visible, i + 1)) {
      const MtAabb2 box = map->colliders[i].box;
      const MtRect r = screen_rect(view, (MtRect){box.min.x, box.min.y,
                                                  box.max.x - box.min.x,
                                                  box.max.y - box.min.y});
      if (on_screen(r, viewport))
        studio_ui_box_alpha(s, r, studio_theme_current()->stop, 0.35f);
    }
  }
  for (uint32_t i = 0; i < map->layer_count; ++i)
    if (map->layers[i].visible && map->layers[i].opacity > 0)
      draw_markers(s, view, &map->layers[i], &labels);
}
