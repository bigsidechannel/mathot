#include "studio.h"
#include <math.h>
#include <stdio.h>

bool studio_check_tiles(Studio *s, int step, bool reload) {
  MtEditorApp *a = &s->app;
  MtVec2 p = {0};
  const int idx_bg = 4 * MT_EDITOR_TILE_COLS + 8; /* (0.5, -0.5) */
  const int idx_fg = 4 * MT_EDITOR_TILE_COLS + 9; /* (1.5, -0.5) */
  const int idx_col =
      4 * MT_EDITOR_TILE_COLS + 7; /* (-0.5, -0.5) -> x=[-1,0] */

  if (reload) {
    if (step == 0)
      return studio_test_key(SDLK_L);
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
      return studio_test_key(SDLK_SPACE);
    }
    if (step == 2) {
      if (!a->playing)
        return false;
      mt_editor_preview_pause(&a->preview);
      const float start_x = a->preview.runtime.nodes[6].transform.translation.x;
      for (int k = 0; k < 60; ++k)
        if (!studio_project_step(s, UINT64_C(16666667), 1, 0))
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
    return studio_test_key(SDLK_2);
  case 1:
    return a->tool == MT_ETOOL_TILE_PAINT && s->tile_layer == 0 &&
           studio_test_world_point(s, (MtVec2){0.5f, -0.5f}, &p) &&
           studio_test_click_at(p);
  case 2:
    /* Katman 1 (Ön) seç. */
    return s->tiles.bg[idx_bg] == 1 && studio_test_click(s, TILE_LAYER, 0);
  case 3:
    /* Katman 1'de (9,4) boya. */
    return s->tile_layer == 1 &&
           studio_test_world_point(s, (MtVec2){1.5f, -0.5f}, &p) &&
           studio_test_click_at(p);
  case 4:
    /* Silgi aç. */
    return s->tiles.fg[idx_fg] == 1 && studio_test_click(s, TILE_ERASE, 0);
  case 5:
    /* Katman 1'de (9,4) sil. */
    return s->tile_erase &&
           studio_test_world_point(s, (MtVec2){1.5f, -0.5f}, &p) &&
           studio_test_click_at(p);
  case 6:
    /* Geri al (Z) -> (9,4) geri gelmeli! */
    return s->tiles.fg[idx_fg] == 0 && studio_test_key(SDLK_Z);
  case 7:
    /* Yinele (Y) -> (9,4) tekrar silinmeli! */
    return s->tiles.fg[idx_fg] == 1 && studio_test_key(SDLK_Y);
  case 8:
    /* Silgiyi kapat, Çarpışma aracı (3) seç. */
    return s->tiles.fg[idx_fg] == 0 && studio_test_click(s, TILE_ERASE, 0) &&
           studio_test_key(SDLK_3);
  case 9:
    /* Çarpışma hücresi (7,4) -> world (-0.5, -0.5) boya. */
    return a->tool == MT_ETOOL_COLLIDER_PAINT && !s->tile_erase &&
           studio_test_world_point(s, (MtVec2){-0.5f, -0.5f}, &p) &&
           studio_test_click_at(p);
  case 10:
    /* Kaydet (S). */
    return s->tiles.col[idx_col] == 1 && a->tiles[idx_col] == 2 &&
           studio_test_key(SDLK_S);
  case 11:
    printf("tiles_save_ok bg=%u fg=%u col=%u\n", (unsigned)s->tiles.bg[idx_bg],
           (unsigned)s->tiles.fg[idx_fg], (unsigned)s->tiles.col[idx_col]);
    return s->opened;
  default:
    return false;
  }
}
