#include "studio.h"
#include <math.h>
#include <stdio.h>

static bool push_button(MtVec2 point, Uint8 key, bool down) {
  SDL_Event e = {.button = {.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN
                                         : SDL_EVENT_MOUSE_BUTTON_UP,
                            .button = key,
                            .down = down,
                            .x = point.x,
                            .y = point.y}};
  return SDL_PushEvent(&e);
}

static bool push_click(MtVec2 point) {
  return push_button(point, SDL_BUTTON_LEFT, true) &&
         push_button(point, SDL_BUTTON_LEFT, false);
}

static bool push_key(SDL_Keycode code) {
  SDL_Event e = {.key = {.type = SDL_EVENT_KEY_DOWN, .key = code, .down = 1}};
  return SDL_PushEvent(&e);
}

static bool find_hit(const Studio *s, Action action, MtVec2 *out) {
  const float d = SDL_GetWindowPixelDensity(s->window);
  for (int i = 0; i < s->hit_count; ++i) {
    const Hit h = s->hits[i];
    if (h.action == action) {
      *out = (MtVec2){(h.area.x + h.area.width / 2) / d,
                      (h.area.y + h.area.height / 2) / d};
      return true;
    }
  }
  return false;
}

static bool world_to_win(const Studio *s, MtVec2 wpos, MtVec2 *out) {
  const MtRect v = s->layout.viewport;
  const float d = SDL_GetWindowPixelDensity(s->window);
  MtVec2 px = {0};
  if (mt_camera2_world_to_screen(s->app.camera, (uint32_t)v.width,
                                 (uint32_t)v.height, wpos, &px) != MT_SUCCESS)
    return false;
  *out = (MtVec2){(v.x + px.x) / d, (v.y + px.y) / d};
  return true;
}

bool studio_check_tiles(Studio *s, int step, bool reload) {
  MtEditorApp *a = &s->app;
  MtVec2 p = {0};
  const int idx_bg = 4 * MT_EDITOR_TILE_COLS + 8; /* (0.5, -0.5) */
  const int idx_fg = 4 * MT_EDITOR_TILE_COLS + 9; /* (1.5, -0.5) */
  const int idx_col =
      4 * MT_EDITOR_TILE_COLS + 7; /* (-0.5, -0.5) -> x=[-1,0] */

  if (reload) {
    if (step == 0)
      return push_key(SDLK_L);
    if (step == 1) {
      /* Katmanlar ve çarpışma korundu mu? */
      if (!s->tiles.bg[idx_bg] || s->tiles.fg[idx_fg] ||
          !s->tiles.col[idx_col] || a->tiles[idx_col] != 2)
        return false;
      /* Hücre (7, 4) sınırını #32 mt_tilemap_cell_bounds ile doğrula. */
      static const uint32_t dummy_tiles[MT_EDITOR_TILE_CELLS] = {0};
      const MtTilemap2 map = {
          .tiles = dummy_tiles,
          .columns = MT_EDITOR_TILE_COLS,
          .rows = MT_EDITOR_TILE_ROWS,
          .origin = {-8.0f, -5.0f},
          .tile_size = {1.0f, 1.0f},
      };
      MtAabb2 bounds = {0};
      if (mt_tilemap_cell_bounds(map, (MtTileCoord){7, 4}, &bounds) !=
              MT_SUCCESS ||
          fabsf(bounds.min.x + 1.0f) > 1e-5f ||
          fabsf(bounds.max.x - 0.0f) > 1e-5f ||
          fabsf(bounds.min.y + 1.0f) > 1e-5f ||
          fabsf(bounds.max.y - 0.0f) > 1e-5f)
        return false;
      return push_key(SDLK_SPACE);
    }
    if (step == 2) {
      if (!a->playing)
        return false;
      mt_editor_preview_pause(&a->preview);
      const float start_x = a->preview.runtime.nodes[6].transform.translation.x;
      for (int k = 0; k < 60; ++k)
        if (!studio_sim_step(a, UINT64_C(16666667), 1, 0))
          return false;
      const MtEditorNode *pl = &a->preview.runtime.nodes[6];
      const float half_x = fabsf(pl->transform.scale.x) * 0.45f;
      const float half_y = fabsf(pl->transform.scale.y) * 0.45f;
      const MtAabb2 player_box = {
          .min = {pl->transform.translation.x - half_x,
                  pl->transform.translation.y - half_y},
          .max = {pl->transform.translation.x + half_x,
                  pl->transform.translation.y + half_y}};
      const MtAabb2 wall_box = {.min = {-1.0f, -1.0f}, .max = {0.0f, 0.0f}};
      MtHit2 hit = {0};
      /* Robot sağa ilerledi ama duvara girmedi (mt_collide_aabb2 == false). */
      if (!(pl->transform.translation.x > start_x + 0.1f) ||
          mt_collide_aabb2(player_box, wall_box, &hit) != MT_SUCCESS || hit.hit)
        return false;
      printf("tiles_reload_ok start_x=%.3f stop_x=%.3f wall_min_x=-1.000 "
             "overlap=0\n",
             start_x, pl->transform.translation.x);
      return true;
    }
    return false;
  }

  switch (step) {
  case 0:
    /* Karo boyama aracı (2), Katman 0 (Arka): (8,4) boya. */
    return push_key(SDLK_2);
  case 1:
    return a->tool == MT_ETOOL_TILE_PAINT && s->tile_layer == 0 &&
           world_to_win(s, (MtVec2){0.5f, -0.5f}, &p) && push_click(p);
  case 2:
    /* Katman 1 (Ön) seç. */
    return s->tiles.bg[idx_bg] == 1 && find_hit(s, TILE_LAYER, &p) &&
           push_click(p);
  case 3:
    /* Katman 1'de (9,4) boya. */
    return s->tile_layer == 1 && world_to_win(s, (MtVec2){1.5f, -0.5f}, &p) &&
           push_click(p);
  case 4:
    /* Silgi aç. */
    return s->tiles.fg[idx_fg] == 1 && find_hit(s, TILE_ERASE, &p) &&
           push_click(p);
  case 5:
    /* Katman 1'de (9,4) sil. */
    return s->tile_erase && world_to_win(s, (MtVec2){1.5f, -0.5f}, &p) &&
           push_click(p);
  case 6:
    /* Geri al (Z) -> (9,4) geri gelmeli! */
    return s->tiles.fg[idx_fg] == 0 && push_key(SDLK_Z);
  case 7:
    /* Yinele (Y) -> (9,4) tekrar silinmeli! */
    return s->tiles.fg[idx_fg] == 1 && push_key(SDLK_Y);
  case 8:
    /* Silgiyi kapat, Çarpışma aracı (3) seç. */
    return s->tiles.fg[idx_fg] == 0 && find_hit(s, TILE_ERASE, &p) &&
           push_click(p) && push_key(SDLK_3);
  case 9:
    /* Çarpışma hücresi (7,4) -> world (-0.5, -0.5) boya. */
    return a->tool == MT_ETOOL_COLLIDER_PAINT && !s->tile_erase &&
           world_to_win(s, (MtVec2){-0.5f, -0.5f}, &p) && push_click(p);
  case 10:
    /* Kaydet (S). */
    return s->tiles.col[idx_col] == 1 && a->tiles[idx_col] == 2 &&
           push_key(SDLK_S);
  case 11:
    printf("tiles_save_ok bg=%u fg=%u col=%u\n", (unsigned)s->tiles.bg[idx_bg],
           (unsigned)s->tiles.fg[idx_fg], (unsigned)s->tiles.col[idx_col]);
    return s->opened;
  default:
    return false;
  }
}
