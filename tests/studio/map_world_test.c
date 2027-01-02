#include "editor_internal.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool mw_add_node(Studio *s, uint64_t id, const char *name,
                        const char *asset, MtVec2 pos, MtVec2 scale) {
  MtEditorNode n = {.id = id,
                    .visible = true,
                    .transform = {.translation = pos, .scale = scale}};
  SDL_strlcpy(n.name, name, sizeof n.name);
  SDL_strlcpy(n.asset, asset, sizeof n.asset);
  return mt_editor_scene_add(&s->app.scene, n) == MT_SUCCESS;
}

static bool mw_write_text(const char *path, const char *body) {
  FILE *fp = fopen(path, "wb");
  if (!fp)
    return false;
  const bool ok = fputs(body, fp) >= 0 && fflush(fp) == 0;
  return fclose(fp) == 0 && ok;
}

bool studio_test_capture_world(Studio *s, MtEditorScene *sc, MtRect area,
                               const char *out_path) {
  const MtColor clear = {.009f, .012f, .018f, 1.0f};
  for (int attempt = 0; attempt < 8; ++attempt) {
    if (!studio_draw_scene_only(s, sc, area))
      return false;
    MtImage img = {0};
    if (mt_renderer_capture(s->renderer, clear, &img) != MT_SUCCESS) {
      mt_image_free(&img);
      return false;
    }
    if (img.rgba && img.width > 0 && img.height > 0) {
      SDL_Surface *surf = SDL_CreateSurfaceFrom((int)img.width, (int)img.height,
                                                SDL_PIXELFORMAT_RGBA32,
                                                img.rgba, (int)img.width * 4);
      const bool ok = surf && SDL_SavePNG(surf, out_path);
      SDL_DestroySurface(surf);
      mt_image_free(&img);
      return ok;
    }
    mt_image_free(&img);
    SDL_PumpEvents();
    SDL_Delay(16);
  }
  return false;
}

static int count_nonzero(const uint8_t *buf) {
  int n = 0;
  for (int i = 0; i < MT_EDITOR_TILE_CELLS; ++i)
    if (buf[i] != 0)
      ++n;
  return n;
}

static bool path_is_valid_4n(const uint8_t *blocked, const StudioGridCell *path,
                             int len, int req_x, int req_y, bool *saw_req) {
  if (len <= 0 || !path)
    return false;
  bool found = false;
  for (int i = 0; i < len; ++i) {
    const StudioGridCell c = path[i];
    if (c.x < 0 || c.x >= MT_EDITOR_TILE_COLS || c.y < 0 ||
        c.y >= MT_EDITOR_TILE_ROWS)
      return false;
    if (blocked[c.y * MT_EDITOR_TILE_COLS + c.x] != 0)
      return false;
    if (c.x == req_x && c.y == req_y)
      found = true;
    if (i > 0) {
      const int dx = abs(c.x - path[i - 1].x);
      const int dy = abs(c.y - path[i - 1].y);
      if (dx + dy != 1)
        return false;
    }
  }
  if (saw_req)
    *saw_req = found;
  return true;
}

/* A sprite does not move on its own. Both projects exercise right input. */
static void mw_bind_hero_input(Studio *s) {
  s->studio_rules[0] = (StudioRule){.trigger = SR_TRIG_INPUT,
                                    .effect = SR_ACT_MOVE,
                                    .source_id = 10,
                                    .speed = 4.5f};
  s->studio_rule_count = 1;
}

static bool mw_build(Studio *s, const char *proj_dir) {
  if (!studio_new_project(s, proj_dir, "HaritaDunya"))
    return false;
  s->app.scene.count = 0;
  s->tiles = (TileSnap){0};
  if (!mw_add_node(s, 10, "Hero", "sprites/player.png", (MtVec2){-1.5f, -0.5f},
                   (MtVec2){1.0f, 1.0f}) ||
      !mw_add_node(s, 20, "OverlaySprite", "sprites/box.png",
                   (MtVec2){2.5f, 1.5f}, (MtVec2){1.0f, 1.0f}) ||
      !mw_add_node(s, 30, "Goal", "sprites/goal.png", (MtVec2){5.5f, -0.5f},
                   (MtVec2){1.0f, 1.0f})) {
    return false;
  }

  mw_bind_hero_input(s);

  /* Katman 0 (bg): Stone(1), Grass(2), Sand(4) ve Water(5) */
  s->tiles.bg[2 * MT_EDITOR_TILE_COLS + 4] = 1;
  s->tiles.bg[2 * MT_EDITOR_TILE_COLS + 5] = 2;
  s->tiles.bg[6 * MT_EDITOR_TILE_COLS + 10] = 4; /* OverlaySprite arkası */
  s->tiles.bg[6 * MT_EDITOR_TILE_COLS + 6] = 5;  /* bg+fg üst üste hücre */

  /* Katman 1 (fg): Brick(6), Wood(7) ve Metal(8) */
  s->tiles.fg[6 * MT_EDITOR_TILE_COLS + 4] = 6;
  s->tiles.fg[6 * MT_EDITOR_TILE_COLS + 10] = 7; /* OverlaySprite önü */
  s->tiles.fg[6 * MT_EDITOR_TILE_COLS + 6] = 8;  /* bg+fg üst üste hücre */

  /* Çarpışma duvarı: col=9 (x in [1.0, 2.0]), row=3..5 */
  for (int r = 3; r <= 5; ++r)
    s->tiles.col[r * MT_EDITOR_TILE_COLS + 9] = 1;

  studio_tiles_sync(s);
  if (!studio_dirty(s) || !editor_save_current(s) || studio_dirty(s)) {
    fprintf(stderr, "map_world build save failed\n");
    return false;
  }
  printf("MAP_WORLD_BUILD_OK bg=%d fg=%d col=%d\n", count_nonzero(s->tiles.bg),
         count_nonzero(s->tiles.fg), count_nonzero(s->tiles.col));
  fflush(stdout);
  return true;
}

static bool mw_verify_reopen(Studio *s, const char *proj_dir,
                             const char *ed_state_out, const char *ed_shot_out,
                             const char *cam_proj_dir) {
  if (studio_dirty(s)) {
    fprintf(stderr, "map_world reopen started dirty\n");
    return false;
  }
  /* 1. Katman ve çarpışma kalıcılığı doğrulaması (05.04) */
  const int bg_n = count_nonzero(s->tiles.bg);
  const int fg_n = count_nonzero(s->tiles.fg);
  const int col_n = count_nonzero(s->tiles.col);
  if (s->tiles.bg[2 * MT_EDITOR_TILE_COLS + 4] != 1 ||
      s->tiles.bg[2 * MT_EDITOR_TILE_COLS + 5] != 2 ||
      s->tiles.bg[6 * MT_EDITOR_TILE_COLS + 10] != 4 ||
      s->tiles.bg[6 * MT_EDITOR_TILE_COLS + 6] != 5 ||
      s->tiles.fg[6 * MT_EDITOR_TILE_COLS + 4] != 6 ||
      s->tiles.fg[6 * MT_EDITOR_TILE_COLS + 10] != 7 ||
      s->tiles.fg[6 * MT_EDITOR_TILE_COLS + 6] != 8 ||
      s->tiles.col[3 * MT_EDITOR_TILE_COLS + 9] != 1 ||
      s->tiles.col[4 * MT_EDITOR_TILE_COLS + 9] != 1 ||
      s->tiles.col[5 * MT_EDITOR_TILE_COLS + 9] != 1 ||
      s->app.tiles[4 * MT_EDITOR_TILE_COLS + 9] != 2 || bg_n != 4 ||
      fg_n != 3 || col_n != 3) {
    fprintf(stderr, "map_world reopen tile mismatch bg=%d fg=%d col=%d\n", bg_n,
            fg_n, col_n);
    return false;
  }

  /* Bozuk ve gelecek sürüm .tiles dosyaları mevcut TileSnap'ı bozmamalı */
  char bad_base[1100], bad_file[1120];
  SDL_snprintf(bad_base, sizeof bad_base, "%s/bad_tiles_check.mtscene",
               proj_dir);
  SDL_snprintf(bad_file, sizeof bad_file, "%s.tiles", bad_base);
  TileSnap saved_copy = s->tiles;
  if (!mw_write_text(bad_file, "mathot-tiles-v1\ncell 0 99 0 0\n") ||
      studio_tiles_load(&saved_copy, bad_base) != -1 ||
      memcmp(&saved_copy, &s->tiles, sizeof saved_copy) != 0) {
    (void)SDL_RemovePath(bad_file);
    fprintf(stderr, "map_world invalid tile id not rejected\n");
    return false;
  }
  if (!mw_write_text(bad_file, "mathot-tiles-v2\ncell 0 1 0 0\n") ||
      studio_tiles_load(&saved_copy, bad_base) != -1 ||
      memcmp(&saved_copy, &s->tiles, sizeof saved_copy) != 0) {
    (void)SDL_RemovePath(bad_file);
    fprintf(stderr, "map_world tiles v2 not rejected\n");
    return false;
  }
  (void)SDL_RemovePath(bad_file);

  /* İki süreç ve player eşliği: 60 sabit kare sağa yürüme + duvar teması */
  s->sky = true;
  s->home_zoom = 40.0f;
  s->app.camera = (MtCamera2){.zoom = 40.0f};
  s->live_debugger.show_nav_grid = false;
  s->live_debugger.show_camera_bounds = false;
  s->show_colliders = false;
  if (!studio_runtime_start_play(s)) {
    fprintf(stderr, "map_world start play failed\n");
    return false;
  }
  for (int f = 0; f < 60; ++f) {
    studio_input_map_begin_frame(&s->input_map);
    studio_input_map_apply_key(&s->input_map, SDL_SCANCODE_RIGHT, true);
    if (!studio_project_advance(s, STUDIO_TICK_NS, 1, 0)) {
      fprintf(stderr, "map_world play step %d failed\n", f);
      return false;
    }
  }
  const float hero_x = s->app.preview.runtime.nodes[0].transform.translation.x;
  if (!(hero_x > 0.4f && hero_x < 0.6f)) {
    fprintf(stderr, "map_world hero_x unexpected: %.4f\n", (double)hero_x);
    return false;
  }
  if (!studio_write_runtime_state(s, 60, ed_state_out) ||
      !studio_test_capture_world(s, &s->app.preview.runtime,
                                 (MtRect){0, 0, 640, 360}, ed_shot_out)) {
    fprintf(stderr, "map_world state/shot export failed\n");
    return false;
  }
  (void)mt_editor_preview_stop(&s->app.preview);
  s->app.playing = false;
  printf("MAP_WORLD_REOPEN_OK bg=%d fg=%d col=%d hero_x=%.4f bad_rejected=1\n",
         bg_n, fg_n, col_n, (double)hero_x);

  /* 2. Engel silince anında A* yenileme + Undo/Redo + canlı Play (05.05) */
  s->tiles = (TileSnap){0};
  s->app.scene.nodes[0].transform.translation = (MtVec2){-3.5f, 0.5f};
  s->app.scene.nodes[2].transform.translation = (MtVec2){3.5f, 0.5f};
  for (int r = 0; r < MT_EDITOR_TILE_ROWS; ++r)
    s->tiles.col[r * MT_EDITOR_TILE_COLS + 7] = 1;
  studio_tiles_sync(s);

  s->nav_active = true;
  s->nav_agent_id = 10;
  s->nav_target_id = 30;
  studio_ai_bank_clear(&s->ai_bank);
  const StudioAiAgent ag = {
      .node_id = 10,
      .target_id = 30,
      .mode = STUDIO_AI_CHASE,
      .speed = 4.0f,
      .aggro_radius = 0.0f,
  };
  if (studio_ai_bank_set(&s->ai_bank, ag) < 0)
    return false;
  studio_nav_recompute(s);
  if (s->nav_path_len != 0 || s->ai_bank.items[0].path_len != 0) {
    fprintf(stderr, "map_world wall should block A*: nav=%d ai=%d\n",
            s->nav_path_len, s->ai_bank.items[0].path_len);
    return false;
  }

  /* Düzenleme kipinde (7,5) engel hücresini sil -> anında yeniden hesapla */
  s->app.tool = MT_ETOOL_COLLIDER_PAINT;
  s->tile_erase = true;
  s->edit->tile_hist_count = 0;
  s->edit->tile_hist_cursor = 0;
  editor_tile_record(s);
  if (!editor_tile_paint_cell(s, (MtVec2){-0.5f, 0.5f})) {
    fprintf(stderr, "map_world erase cell failed\n");
    return false;
  }
  uint8_t blocked[MT_EDITOR_TILE_CELLS];
  for (int i = 0; i < MT_EDITOR_TILE_CELLS; ++i)
    blocked[i] = (s->tiles.col[i] != 0 || s->app.tiles[i] == 2) ? 1U : 0U;
  bool saw_gap = false;
  bool saw_ai_gap = false;
  if (s->nav_path_len != 8 || s->ai_bank.items[0].path_len != 8 ||
      !path_is_valid_4n(blocked, s->nav_path, s->nav_path_len, 7, 5,
                        &saw_gap) ||
      !path_is_valid_4n(blocked, s->ai_bank.items[0].path,
                        s->ai_bank.items[0].path_len, 7, 5, &saw_ai_gap) ||
      !saw_gap || !saw_ai_gap) {
    fprintf(stderr, "map_world erase did not replan A*: nav=%d ai=%d\n",
            s->nav_path_len, s->ai_bank.items[0].path_len);
    return false;
  }
  const int opened_len = s->nav_path_len;
  editor_tile_record(s);
  editor_command(s, MT_ECMD_UNDO);
  const int undo_len = s->nav_path_len;
  if (undo_len != 0 || s->ai_bank.items[0].path_len != 0) {
    fprintf(stderr, "map_world undo did not block A*: nav=%d ai=%d\n", undo_len,
            s->ai_bank.items[0].path_len);
    return false;
  }
  editor_command(s, MT_ECMD_REDO);
  const int redo_len = s->nav_path_len;
  if (redo_len != 8 || s->ai_bank.items[0].path_len != 8) {
    fprintf(stderr, "map_world redo did not reopen A*: nav=%d ai=%d\n",
            redo_len, s->ai_bank.items[0].path_len);
    return false;
  }

  /* Dolambaç -> kestirme geçişi: (7,5) kapat, (7,9) aç, sonra (7,5) aç */
  s->tile_erase = false;
  if (!editor_tile_paint_cell(s, (MtVec2){-0.5f, 0.5f}))
    return false;
  s->tile_erase = true;
  if (!editor_tile_paint_cell(s, (MtVec2){-0.5f, 4.5f}))
    return false;
  const int detour_len = s->nav_path_len;
  if (detour_len != 16 || s->ai_bank.items[0].path_len != 16) {
    fprintf(stderr, "map_world detour len mismatch: nav=%d ai=%d\n", detour_len,
            s->ai_bank.items[0].path_len);
    return false;
  }
  if (!editor_tile_paint_cell(s, (MtVec2){-0.5f, 0.5f}))
    return false;
  const int shortcut_len = s->nav_path_len;
  if (shortcut_len != 8 || shortcut_len >= detour_len ||
      s->ai_bank.items[0].path_len != 8) {
    fprintf(stderr, "map_world shortcut mismatch: nav=%d ai=%d\n", shortcut_len,
            s->ai_bank.items[0].path_len);
    return false;
  }

  /* Canlı Play ortasında engel silme -> 1 adımda A* yenilenip ajan geçer */
  s->tiles.col[5 * MT_EDITOR_TILE_COLS + 7] = 1;
  s->tiles.col[9 * MT_EDITOR_TILE_COLS + 7] = 1;
  studio_tiles_sync(s);
  s->app.tool = MT_ETOOL_SELECT;
  if (!studio_runtime_start_play(s))
    return false;
  for (int i = 0; i < 5; ++i) {
    if (!studio_project_advance(s, STUDIO_TICK_NS, 0, 0))
      return false;
  }
  if (s->nav_path_len != 0 || s->ai_bank.items[0].path_len != 0) {
    fprintf(stderr, "map_world live play should start blocked: nav=%d ai=%d\n",
            s->nav_path_len, s->ai_bank.items[0].path_len);
    return false;
  }
  s->tiles.col[5 * MT_EDITOR_TILE_COLS + 7] = 0;
  studio_tiles_sync(s);
  if (!studio_project_advance(s, STUDIO_TICK_NS, 0, 0))
    return false;
  if (s->nav_path_len != 8 || s->ai_bank.items[0].path_len != 8) {
    fprintf(stderr,
            "map_world live play did not replan in 1 tick: nav=%d ai=%d\n",
            s->nav_path_len, s->ai_bank.items[0].path_len);
    return false;
  }
  for (int i = 0; i < 120; ++i) {
    if (!studio_project_advance(s, STUDIO_TICK_NS, 0, 0))
      return false;
  }
  const float crossed_x =
      s->app.preview.runtime.nodes[0].transform.translation.x;
  (void)mt_editor_preview_stop(&s->app.preview);
  s->app.playing = false;
  s->nav_active = false;
  studio_ai_bank_clear(&s->ai_bank);
  if (!(crossed_x > 1.5f)) {
    fprintf(stderr, "map_world agent did not cross gap: x=%.3f\n",
            (double)crossed_x);
    return false;
  }
  printf("MAP_WORLD_NAV_OK blocked=0 opened=%d undo=%d redo=%d detour=%d "
         "shortcut=%d live_replan_ticks=1 crossed_x=%.3f\n",
         opened_len, undo_len, redo_len, detour_len, shortcut_len,
         (double)crossed_x);

  /* 3. Harita sınırında kamera geçişi (4 oran + sarsıntı + oda geçişi, 05.06)
   */
  const MtAabb2 map_bounds = {.min = {-16.0f, -10.0f}, .max = {16.0f, 10.0f}};
  const float aspects[4][2] = {
      {16.0f, 9.0f},
      {16.0f, 12.0f},
      {12.0f, 12.0f},
      {9.0f, 16.0f},
  };
  int total_clamped = 0;
  float global_max_step = 0.0f;
  for (int a = 0; a < 4; ++a) {
    const MtVec2 view_w = {aspects[a][0], aspects[a][1]};
    StudioCamera2D cam;
    studio_camera2d_init(&cam);
    cam.use_bounds = true;
    cam.min_x = map_bounds.min.x;
    cam.max_x = map_bounds.max.x;
    cam.min_y = map_bounds.min.y;
    cam.max_y = map_bounds.max.y;
    cam.deadzone = (MtVec2){0.5f, 0.5f};
    cam.damping = 8.0f;

    /* 3a: Kenara yaklaşma + kilitlenme (90 kare) */
    MtVec2 pos_arr[90], tgt_arr[90];
    for (int f = 0; f < 90; ++f) {
      const float tx = f < 45 ? ((float)f / 44.0f) * 15.5f : 15.5f;
      const float ty = f < 45 ? ((float)f / 44.0f) * 9.5f : 9.5f;
      tgt_arr[f] = (MtVec2){tx, ty};
      studio_camera2d_step_clamped(&cam, tgt_arr[f], true, 1.0f / 60.0f,
                                   view_w);
      pos_arr[f] = (MtVec2){cam.pos.x + cam.shake_offset.x,
                            cam.pos.y + cam.shake_offset.y};
    }
    StudioCamBoundReport rep;
    studio_camera2d_measure_boundary(pos_arr, tgt_arr, 90, map_bounds, view_w,
                                     &rep);
    if (rep.max_overshoot_x > 1e-4f || rep.max_overshoot_y > 1e-4f ||
        rep.reversals != 0 || rep.clamped_frames <= 0 ||
        !rep.target_always_visible) {
      fprintf(stderr,
              "map_world cam aspect %d edge fail: ov=(%.4f,%.4f) rev=%d "
              "clamp=%d vis=%d\n",
              a, (double)rep.max_overshoot_x, (double)rep.max_overshoot_y,
              rep.reversals, rep.clamped_frames, rep.target_always_visible);
      return false;
    }
    total_clamped += rep.clamped_frames;
    if (rep.max_step_delta > global_max_step)
      global_max_step = rep.max_step_delta;

    /* 3b: Sınırda güçlü trauma sarsıntısı dışarı taşmamalı (20 kare) */
    studio_camera2d_add_trauma(&cam, 0.9f);
    MtVec2 sp[20];
    for (int f = 0; f < 20; ++f) {
      studio_camera2d_step_clamped(&cam, (MtVec2){15.5f, 9.5f}, true,
                                   1.0f / 60.0f, view_w);
      sp[f] = (MtVec2){cam.pos.x + cam.shake_offset.x,
                       cam.pos.y + cam.shake_offset.y};
    }
    StudioCamBoundReport srep;
    studio_camera2d_measure_boundary(sp, NULL, 20, map_bounds, view_w, &srep);
    if (srep.max_overshoot_x > 1e-4f || srep.max_overshoot_y > 1e-4f) {
      fprintf(stderr, "map_world cam shake overshoot aspect=%d\n", a);
      return false;
    }

    /* 3c: Merkeze yumuşak geri dönüş (90 kare) */
    cam.shake_trauma = 0.0f;
    cam.shake_offset = (MtVec2){0.0f, 0.0f};
    for (int f = 0; f < 90; ++f) {
      const float tx = 15.5f * (1.0f - (float)f / 89.0f);
      const float ty = 9.5f * (1.0f - (float)f / 89.0f);
      tgt_arr[f] = (MtVec2){tx, ty};
      studio_camera2d_step_clamped(&cam, tgt_arr[f], true, 1.0f / 60.0f,
                                   view_w);
      pos_arr[f] = cam.pos;
    }
    StudioCamBoundReport rrep;
    studio_camera2d_measure_boundary(pos_arr, tgt_arr, 90, map_bounds, view_w,
                                     &rrep);
    if (rrep.max_overshoot_x > 1e-4f || rrep.max_overshoot_y > 1e-4f ||
        rrep.reversals != 0 || !rrep.target_always_visible) {
      fprintf(stderr, "map_world cam return fail aspect=%d rev=%d\n", a,
              rrep.reversals);
      return false;
    }
  }

  /* Oda A [-16, 0] -> Oda B [0, 16] bölge geçişi */
  StudioCamera2D zcam;
  studio_camera2d_init(&zcam);
  zcam.use_bounds = true;
  zcam.min_x = 0.0f;
  zcam.max_x = 16.0f;
  zcam.min_y = -10.0f;
  zcam.max_y = 10.0f;
  zcam.pos = (MtVec2){-4.0f, 0.0f};
  zcam.damping = 8.0f;
  zcam.deadzone = (MtVec2){0.0f, 0.0f};
  for (int f = 0; f < 90; ++f) {
    studio_camera2d_step_clamped(&zcam, (MtVec2){10.0f, 0.0f}, true,
                                 1.0f / 60.0f, (MtVec2){16.0f, 9.0f});
  }
  const float zone_settle = fabsf(zcam.pos.x - 8.0f);
  if (zone_settle > 0.05f) {
    fprintf(stderr, "map_world zone settle failed: %.4f\n",
            (double)zone_settle);
    return false;
  }

  /* Oyuncu için .camera sınırlı proje oluştur ve editörde 60 adım doğrula */
  if (!studio_new_project(s, cam_proj_dir, "CamBounds"))
    return false;
  s->app.scene.count = 0;
  s->tiles = (TileSnap){0};
  if (!mw_add_node(s, 10, "Hero", "sprites/player.png", (MtVec2){0.0f, 0.0f},
                   (MtVec2){1.0f, 1.0f}))
    return false;
  mw_bind_hero_input(s);
  studio_camera2d_init(&s->camera2d);
  s->camera2d.follow_node_id = 10;
  s->camera2d.damping = 8.0f;
  s->camera2d.deadzone = (MtVec2){0.5f, 0.5f};
  s->camera2d.use_bounds = true;
  s->camera2d.min_x = -2.0f;
  s->camera2d.max_x = 2.0f;
  s->camera2d.min_y = -1.5f;
  s->camera2d.max_y = 1.5f;
  if (!editor_save_current(s) || !studio_runtime_start_play(s))
    return false;
  MtVec2 p_cam[60];
  for (int f = 0; f < 60; ++f) {
    studio_input_map_begin_frame(&s->input_map);
    studio_input_map_apply_key(&s->input_map, SDL_SCANCODE_RIGHT, true);
    if (!studio_project_advance(s, STUDIO_TICK_NS, 1, 0))
      return false;
    p_cam[f] = s->camera2d.pos;
  }
  StudioCamBoundReport prep;
  studio_camera2d_measure_boundary(
      p_cam, NULL, 60, (MtAabb2){.min = {-2.0f, -1.5f}, .max = {2.0f, 1.5f}},
      (MtVec2){0.0f, 0.0f}, &prep);
  (void)mt_editor_preview_stop(&s->app.preview);
  s->app.playing = false;
  if (prep.max_overshoot_x > 1e-4f || prep.reversals != 0 ||
      !(p_cam[59].x > 0.0f && p_cam[59].x <= 2.0001f)) {
    fprintf(stderr, "map_world cam project play fail: end_x=%.4f rev=%d\n",
            (double)p_cam[59].x, prep.reversals);
    return false;
  }
  printf("MAP_WORLD_CAM_OK aspects=4 overshoot=0.0000 reversals=0 "
         "clamped_frames=%d max_step=%.4f shake_clamped=1 zone_settle=%.4f\n",
         total_clamped, (double)global_max_step, (double)zone_settle);

  /* 4. Büyük harita bellek ve disk yükleme süresi (05.07) */
  if (!studio_measure_large_map(proj_dir))
    return false;
  fflush(stdout);
  return true;
}

bool studio_check_map_world(Studio *s, bool reopen, char **args) {
  if (!s || !s->renderer || !args || !args[0])
    return false;
  if (!reopen)
    return mw_build(s, args[0]);
  if (!args[1] || !args[2] || !args[3])
    return false;
  return mw_verify_reopen(s, args[0], args[1], args[2], args[3]);
}
