#include "atlas_pad.h"
#include "draw.h"
#include "library_internal.h"
#include "pixel_snap.h"

static MtPixelAlignProfile
map_pixel_profile_from_meta(const MtAssetImportMeta *meta) {
  if (!meta)
    return MT_PIXEL_PROFILE_LEGACY;
  if (meta->profile == MT_ASSET_PROFILE_SMOOTH_2D)
    return MT_PIXEL_PROFILE_SMOOTH_2D;
  if (meta->profile == MT_ASSET_PROFILE_PIXEL_ART)
    return MT_PIXEL_PROFILE_PIXEL_ART;
  return MT_PIXEL_PROFILE_LEGACY;
}

/* Texture uploads and ownership changes happen before rendering. The
 * per-frame renderer only reads the snapshot and a bounded sprite batch. */
typedef struct {
  MtRect src;
  MtVec2 uv_min;
  MtVec2 uv_max;
} MapPaddedTileUv;

typedef struct {
  MtTexture texture;
  float width, height;
  MtAssetImportMeta import_meta;
  uint64_t content_hash;
  int pad_px;
  MapPaddedTileUv *tile_uvs;
  size_t tile_uv_count;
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

static void free_sheet(MtRenderer *renderer, MapSheet *sheet) {
  if (!sheet)
    return;
  if (sheet->texture.id && renderer)
    (void)mt_texture_release(renderer, sheet->texture);
  SDL_free(sheet->tile_uvs);
  SDL_memset(sheet, 0, sizeof *sheet);
}

void studio_map_free(StudioMap *world) {
  if (!world)
    return;
  for (uint32_t i = 0; i < world->map->file_count; ++i)
    free_sheet(world->renderer, &world->sheets[i]);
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

static MtAssetImportMeta resolve_sheet_meta(const Studio *s, MtMapSource source,
                                            uint64_t content_hash) {
  MtAssetImportMeta meta = mt_asset_import_meta_legacy();
  if (!s || !source.name || !source.name[0])
    return meta;
  if (studio_get_asset_import_meta(s, source.name, &meta) && meta.has_explicit)
    return meta;
  char prefixed[MT_SCENE_ASSET_PATH_MAX];
  if (SDL_snprintf(prefixed, sizeof prefixed, "assets/%s", source.name) <
          (int)sizeof prefixed &&
      studio_get_asset_import_meta(s, prefixed, &meta) && meta.has_explicit)
    return meta;
  if (content_hash != 0ULL) {
    const char *base = source.name;
    for (const char *p = source.name; *p; ++p)
      if (*p == '/' || *p == '\\')
        base = p + 1;
    const size_t blen = SDL_strlen(base);
    for (int i = 0; i < s->asset_registry.count; ++i) {
      const StudioAssetRecord *rec = &s->asset_registry.items[i];
      if (rec->kind != STUDIO_ASSET_IMAGE ||
          rec->content_hash != content_hash || !rec->import_meta.has_explicit)
        continue;
      const size_t rlen = SDL_strlen(rec->rel_path);
      if (rlen > blen && rec->rel_path[rlen - blen - 1U] == '/' &&
          SDL_strcmp(rec->rel_path + rlen - blen, base) == 0)
        return rec->import_meta;
    }
    for (int i = 0; i < s->asset_registry.count; ++i) {
      const StudioAssetRecord *rec = &s->asset_registry.items[i];
      if (rec->kind == STUDIO_ASSET_IMAGE &&
          rec->content_hash == content_hash && rec->import_meta.has_explicit)
        return rec->import_meta;
    }
  }
  return mt_asset_import_meta_legacy();
}

static bool rect_to_cell(MtRect src, int img_w, int img_h,
                         MtAtlasCellRect *out) {
  if (!isfinite(src.x) || !isfinite(src.y) || !isfinite(src.width) ||
      !isfinite(src.height))
    return false;
  const int rx = (int)lroundf(src.x);
  const int ry = (int)lroundf(src.y);
  const int rw = (int)lroundf(src.width);
  const int rh = (int)lroundf(src.height);
  if (fabsf(src.x - (float)rx) > 1e-3f || fabsf(src.y - (float)ry) > 1e-3f ||
      fabsf(src.width - (float)rw) > 1e-3f ||
      fabsf(src.height - (float)rh) > 1e-3f)
    return false;
  if (rx < 0 || ry < 0 || rw <= 0 || rh <= 0 || rx + rw > img_w ||
      ry + rh > img_h)
    return false;
  *out =
      (MtAtlasCellRect){(uint32_t)rx, (uint32_t)ry, (uint32_t)rw, (uint32_t)rh};
  return true;
}

static bool rect_same(MtRect a, MtRect b) {
  return fabsf(a.x - b.x) <= 1e-3f && fabsf(a.y - b.y) <= 1e-3f &&
         fabsf(a.width - b.width) <= 1e-3f &&
         fabsf(a.height - b.height) <= 1e-3f;
}

static bool upload_sheet(Studio *s, const MtMap2D *map, uint32_t file_index,
                         MapSheet *sheet, MtMapSource source,
                         MtAssetImportMeta meta, uint64_t content_hash) {
  SDL_IOStream *stream =
      SDL_IOFromConstMem(source.bytes.data, source.bytes.size);
  SDL_Surface *image = stream ? SDL_LoadPNG_IO(stream, true) : NULL;
  if (!image)
    return false;
  SDL_Surface *rgba = SDL_ConvertSurface(image, SDL_PIXELFORMAT_RGBA32);
  SDL_DestroySurface(image);
  if (!rgba || rgba->w <= 0 || rgba->h <= 0 || rgba->pitch != rgba->w * 4) {
    SDL_DestroySurface(rgba);
    return false;
  }

  MapSheet built = {
      .width = (float)rgba->w,
      .height = (float)rgba->h,
      .import_meta = meta,
      .content_hash = content_hash,
      .pad_px = 0,
  };
  const MtTextureCreateOptions opts = studio_lib_texture_options(&meta);
  const bool want_pad = meta.profile == MT_ASSET_PROFILE_SMOOTH_2D ||
                        meta.mip_mode == MT_ASSET_MIPS_ON;
  bool uploaded = false;

  if (want_pad && map && map->tile_count > 0U) {
    /* Collect unique valid tile source rects referencing this tilesheet. */
    size_t cap = 0U;
    for (uint32_t t = 0U; t < map->tile_count; ++t)
      if (map->tiles[t].image == file_index)
        ++cap;
    if (cap > 0U) {
      MtAtlasCellRect *cells =
          (MtAtlasCellRect *)SDL_calloc(cap, sizeof *cells);
      MtRect *src_rects = (MtRect *)SDL_calloc(cap, sizeof *src_rects);
      size_t uniq = 0U;
      bool all_exact = cells != NULL && src_rects != NULL;
      for (uint32_t t = 0U; all_exact && t < map->tile_count; ++t) {
        if (map->tiles[t].image != file_index)
          continue;
        MtAtlasCellRect cell = {0};
        if (!rect_to_cell(map->tiles[t].source, rgba->w, rgba->h, &cell)) {
          all_exact = false;
          break;
        }
        bool seen = false;
        for (size_t k = 0U; k < uniq; ++k) {
          if (cells[k].x == cell.x && cells[k].y == cell.y &&
              cells[k].w == cell.w && cells[k].h == cell.h) {
            seen = true;
            break;
          }
        }
        if (!seen) {
          cells[uniq] = cell;
          src_rects[uniq] = map->tiles[t].source;
          ++uniq;
        }
      }
      if (all_exact && uniq > 0U) {
        MtAtlasPlacedCell *placed =
            (MtAtlasPlacedCell *)SDL_calloc(uniq, sizeof *placed);
        MtAtlasPadLayout layout = {0};
        static const uint32_t kPadTries[3] = {MT_ATLAS_DEFAULT_PAD_PX, 2U, 1U};
        MtAtlasPadSpec pad_spec = {
            .pad_px = MT_ATLAS_DEFAULT_PAD_PX,
            .align_px = 0U,
            .max_sheet_dim = MT_ATLAS_DEFAULT_MAX_DIM,
            .color_space = opts.color_space,
            .alpha_mode = opts.alpha_mode,
        };
        bool planned = false;
        for (size_t pt = 0U; placed && pt < 3U; ++pt) {
          pad_spec.pad_px = kPadTries[pt];
          if (mt_atlas_pad_plan(
                  cells, uniq,
                  (MtMipExtent){(uint32_t)rgba->w, (uint32_t)rgba->h}, pad_spec,
                  placed, &layout)) {
            planned = true;
            break;
          }
        }
        if (planned) {
          uint8_t *padded = (uint8_t *)SDL_malloc(layout.sheet_bytes);
          MapPaddedTileUv *uvs =
              (MapPaddedTileUv *)SDL_calloc(uniq, sizeof *uvs);
          if (padded && uvs &&
              mt_atlas_pad_build_rgba8(
                  &(MtAtlasPadBuildSpec){
                      .src_rgba = (const uint8_t *)rgba->pixels,
                      .src_extent = {(uint32_t)rgba->w, (uint32_t)rgba->h},
                      .cells = cells,
                      .placed = placed,
                      .cell_count = uniq,
                      .spec = pad_spec,
                      .layout = layout,
                  },
                  padded, layout.sheet_bytes) &&
              mt_texture_create_ex(
                  s->renderer,
                  (MtImage){layout.sheet_w, layout.sheet_h, padded}, opts,
                  &built.texture) == MT_SUCCESS) {
            for (size_t k = 0U; k < uniq; ++k) {
              uvs[k] = (MapPaddedTileUv){
                  .src = src_rects[k],
                  .uv_min = {placed[k].u0, placed[k].v0},
                  .uv_max = {placed[k].u1, placed[k].v1},
              };
            }
            built.pad_px = (int)layout.pad_px;
            built.tile_uvs = uvs;
            built.tile_uv_count = uniq;
            uploaded = true;
          } else {
            SDL_free(uvs);
          }
          SDL_free(padded);
        }
        SDL_free(placed);
      }
      SDL_free(src_rects);
      SDL_free(cells);
    }
  }

  if (!uploaded)
    uploaded = studio_lib_upload_ex(s, rgba, opts, &built.texture);
  SDL_DestroySurface(rgba);
  if (!uploaded) {
    free_sheet(s->renderer, &built);
    return false;
  }
  *sheet = built;
  return true;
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
    if (!studio_lib_extension(source.name, ".png"))
      continue;
    const uint64_t chash =
        studio_pak_hash_bytes(source.bytes.data, source.bytes.size);
    const MtAssetImportMeta meta = resolve_sheet_meta(s, source, chash);
    if (!upload_sheet(s, map, i, &world->sheets[i], source, meta, chash)) {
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

void studio_map_refresh_profiles(Studio *s) {
  if (!s || !s->world || !s->world->map || !s->renderer)
    return;
  StudioMap *world = s->world;
  const MtMap2D *map = world->map;
  for (uint32_t i = 0U; i < map->file_count; ++i) {
    const MtMapSource source = mt_map_source(map, i);
    if (!studio_lib_extension(source.name, ".png"))
      continue;
    const uint64_t chash =
        world->sheets[i].content_hash != 0ULL
            ? world->sheets[i].content_hash
            : studio_pak_hash_bytes(source.bytes.data, source.bytes.size);
    const MtAssetImportMeta want = resolve_sheet_meta(s, source, chash);
    if (mt_asset_import_meta_equal(
            (MtAssetImportMetaPair){&world->sheets[i].import_meta, &want}))
      continue;
    MapSheet rebuilt = {0};
    if (upload_sheet(s, map, i, &rebuilt, source, want, chash)) {
      free_sheet(world->renderer, &world->sheets[i]);
      world->sheets[i] = rebuilt;
    }
  }
}

bool studio_map_get_sheet_info(const Studio *s, uint32_t file_index,
                               MtAssetImportMeta *out_meta, int *out_pad_px,
                               MtTexture *out_texture) {
  if (!s || !s->world || !s->world->map ||
      file_index >= s->world->map->file_count)
    return false;
  const MapSheet *sh = &s->world->sheets[file_index];
  if (!sh->texture.id)
    return false;
  if (out_meta)
    *out_meta = sh->import_meta;
  if (out_pad_px)
    *out_pad_px = sh->pad_px;
  if (out_texture)
    *out_texture = sh->texture;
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
                             const MtMapTile *tile, float opacity,
                             bool pixel_snap) {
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
  const MapSheet *sheet = &world->sheets[tile->image];
  const MtRect src = tile->source;
  region.texture = sheet->texture;
  region.filter = studio_filter_for_import_meta(&sheet->import_meta, pixel_snap,
                                                MT_FILTER_NEAREST);
  region.blend = studio_blend_for_import_meta(&sheet->import_meta);
  region.tint = studio_tint_for_import_meta((MtColor){1, 1, 1, alpha},
                                            &sheet->import_meta);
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
  float u0 = src.x / sheet->width;
  float v0 = src.y / sheet->height;
  float u1 = (src.x + src.width) / sheet->width;
  float v1 = (src.y + src.height) / sheet->height;
  if (sheet->tile_uvs && sheet->tile_uv_count > 0U) {
    for (size_t k = 0U; k < sheet->tile_uv_count; ++k) {
      if (rect_same(sheet->tile_uvs[k].src, src)) {
        u0 = sheet->tile_uvs[k].uv_min.x;
        v0 = sheet->tile_uvs[k].uv_min.y;
        u1 = sheet->tile_uvs[k].uv_max.x;
        v1 = sheet->tile_uvs[k].uv_max.y;
        break;
      }
    }
  }
  region.uv_min = (MtVec2){x ? u1 : u0, y ? v1 : v0};
  region.uv_max = (MtVec2){x ? u0 : u1, y ? v0 : v1};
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
  const bool pixel_snap = s->camera2d.pixel_perfect && s->app.playing;
  const MtMap2D *map = s->world->map;
  const MapView view = {origin, viewport, zoom};
  const MtPixelAlignOrigin map_origin = {
      .smooth_x = origin.x,
      .smooth_y = origin.y,
      .snapped_x = roundf(origin.x),
      .snapped_y = roundf(origin.y),
  };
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
      const MtPixelAlignProfile prof =
          tile->image < map->file_count
              ? map_pixel_profile_from_meta(
                    &s->world->sheets[tile->image].import_meta)
              : MT_PIXEL_PROFILE_LEGACY;
      const MtPixelTileRect aligned = mt_pixel_align_tile_rect(
          map_origin, (MtPixelTileInput){
                          .world_x = tile->rect.x,
                          .world_y = tile->rect.y,
                          .world_w = tile->rect.width,
                          .world_h = tile->rect.height,
                          .zoom = zoom,
                          .profile = prof,
                          .game_pixel_perfect = pixel_snap,
                      });
      const MtRect r = {aligned.x, aligned.y, aligned.width, aligned.height};
      if (!tile->opacity || !on_screen(r, viewport))
        continue;
      batch[count++] = sprite(s->world, r, tile, layer->opacity, pixel_snap);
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
