#include "editor_internal.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static bool iu_add_node(Studio *s, uint64_t id, const char *name,
                        const char *asset, MtVec2 pos) {
  MtEditorNode n = {.id = id,
                    .visible = true,
                    .transform = {.translation = pos, .scale = {1.0f, 1.0f}}};
  SDL_strlcpy(n.name, name, sizeof n.name);
  SDL_strlcpy(n.asset, asset, sizeof n.asset);
  return mt_editor_scene_add(&s->app.scene, n) == MT_SUCCESS;
}

static bool iu_write_text(const char *path, const char *body) {
  FILE *fp = fopen(path, "wb");
  if (!fp)
    return false;
  const bool ok = fputs(body, fp) >= 0 && fflush(fp) == 0;
  return fclose(fp) == 0 && ok;
}

static bool iu_capture(Studio *s, MtRect vp, MtImage *out) {
  const MtColor clear = {.009f, .012f, .018f, 1.0f};
  for (int attempt = 0; attempt < 8; ++attempt) {
    if (!studio_draw_scene_only(s, &s->app.preview.runtime, vp))
      return false;
    if (mt_renderer_capture(s->renderer, clear, out) != MT_SUCCESS) {
      mt_image_free(out);
      return false;
    }
    if (out->rgba && out->width > 0 && out->height > 0)
      return true;
    mt_image_free(out);
    SDL_PumpEvents();
    SDL_Delay(16);
  }
  return false;
}

static float iu_pixel_lum(const MtImage *img, int x, int y) {
  if (x < 0 || y < 0 || x >= (int)img->width || y >= (int)img->height)
    return 0.0f;
  const size_t off = ((size_t)y * img->width + (size_t)x) * 4u;
  const MtColor c = {(float)img->rgba[off] / 255.0f,
                     (float)img->rgba[off + 1u] / 255.0f,
                     (float)img->rgba[off + 2u] / 255.0f, 1.0f};
  return mt_color_luminance(c);
}

static float iu_focus_score(const MtImage *img, MtRect r) {
  const int x0 = (int)floorf(r.x);
  const int y0 = (int)floorf(r.y);
  const int x1 = (int)ceilf(r.x + r.width);
  const int y1 = (int)ceilf(r.y + r.height);
  double bar_sum = 0.0;
  int bar_n = 0;
  for (int y = y0 + 4; y < y1 - 4; ++y) {
    for (int x = x0 + 2; x < x0 + 6; ++x) {
      bar_sum += (double)iu_pixel_lum(img, x, y);
      ++bar_n;
    }
  }
  double edge_sum = 0.0;
  int edge_n = 0;
  for (int x = x0 + 8; x < x1 - 8; ++x) {
    edge_sum += (double)iu_pixel_lum(img, x, y0);
    edge_sum += (double)iu_pixel_lum(img, x, y1 - 1);
    edge_n += 2;
  }
  const float bar = bar_n > 0 ? (float)(bar_sum / (double)bar_n) : 0.0f;
  const float edge = edge_n > 0 ? (float)(edge_sum / (double)edge_n) : 0.0f;
  return 0.6f * bar + 0.4f * edge;
}

static bool iu_build(Studio *s, const char *proj_dir) {
  if (!studio_new_project(s, proj_dir, "GirdiUI"))
    return false;
  s->app.scene.count = 0;
  s->studio_rule_count = 0;
  s->tiles = (TileSnap){0};
  studio_fsm_clear(&s->fsm_bank);
  studio_input_map_defaults(&s->input_map);
  studio_game_ui_clear(&s->game_ui);
  studio_camera2d_init(&s->camera2d);

  if (!iu_add_node(s, 10U, "Hero", "sprites/player.png",
                   (MtVec2){0.0f, -1.1f})) {
    return false;
  }
  s->studio_rule_count = 1;
  s->studio_rules[0] = (StudioRule){
      .trigger = SR_TRIG_INPUT,
      .effect = SR_ACT_MOVE,
      .source_id = 10U,
      .speed = 4.0f,
  };
  if (studio_fsm_get_or_add(&s->fsm_bank, 10U, "Idle") < 0 ||
      !studio_fsm_add_transition(&s->fsm_bank, 10U, "Idle", "OpenSettings",
                                 "Settings")) {
    return false;
  }

  if (!studio_game_ui_set_locale(&s->game_ui, "tr") ||
      !studio_game_ui_set_loc(&s->game_ui, "tr", "menu.play",
                              "Oyuna Başla — Gösterge") ||
      !studio_game_ui_set_loc(&s->game_ui, "tr", "menu.settings",
                              "Ayarlar ve Çözünürlük") ||
      !studio_game_ui_set_loc(&s->game_ui, "tr", "menu.quit", "Çıkış Yap")) {
    return false;
  }
  s->game_ui.text_scale = 1.50f;

  StudioUiWidget menu = {
      .kind = STUDIO_UI_CONTAINER_V,
      .anchor = STUDIO_ANCHOR_TOP_CENTER,
      .x = 0.0f,
      .y = 52.0f,
      .w = 260.0f,
      .h = 180.0f,
      .bg_hex = 0x11151BU,
      .fg_hex = 0xE8EEF8U,
      .visible = true,
      .focusable = false,
  };
  SDL_strlcpy(menu.name, "MainMenu", sizeof menu.name);
  const uint32_t menu_id = studio_game_ui_add(&s->game_ui, menu);

  StudioUiWidget b1 = {
      .parent_id = menu_id,
      .kind = STUDIO_UI_BUTTON,
      .w = 220.0f,
      .h = 36.0f,
      .bg_hex = 0x1E2633U,
      .fg_hex = 0xE8EEF8U,
      .visible = true,
      .focusable = true,
  };
  SDL_strlcpy(b1.name, "BtnPlay", sizeof b1.name);
  SDL_strlcpy(b1.action, "fsm:Start", sizeof b1.action);
  SDL_strlcpy(b1.text, "@menu.play", sizeof b1.text);

  StudioUiWidget b2 = b1;
  SDL_strlcpy(b2.name, "BtnSettings", sizeof b2.name);
  SDL_strlcpy(b2.action, "fsm:OpenSettings", sizeof b2.action);
  SDL_strlcpy(b2.text, "@menu.settings", sizeof b2.text);

  StudioUiWidget b3 = b1;
  SDL_strlcpy(b3.name, "BtnQuit", sizeof b3.name);
  SDL_strlcpy(b3.action, "continue", sizeof b3.action);
  SDL_strlcpy(b3.text, "@menu.quit", sizeof b3.text);

  StudioUiWidget lbl = {
      .kind = STUDIO_UI_LABEL,
      .anchor = STUDIO_ANCHOR_BOTTOM_CENTER,
      .x = 0.0f,
      .y = -24.0f,
      .w = 180.0f,
      .h = 80.0f,
      .bg_hex = 0x11151BU,
      .fg_hex = 0xE8EEF8U,
      .visible = true,
      .focusable = false,
  };
  SDL_strlcpy(lbl.name, "NoteLabel", sizeof lbl.name);
  SDL_strlcpy(lbl.text, "Çiftçi Ğürkan: İleri Şehir Özeti 45°",
              sizeof lbl.text);

  if (menu_id == 0U || studio_game_ui_add(&s->game_ui, b1) == 0U ||
      studio_game_ui_add(&s->game_ui, b2) == 0U ||
      studio_game_ui_add(&s->game_ui, b3) == 0U ||
      studio_game_ui_add(&s->game_ui, lbl) == 0U) {
    return false;
  }

  /* MoveRight: ikincil RIGHT temizle, gercek rebind + SDL olayi ile L ata. */
  const int mr_idx = studio_input_map_find(&s->input_map, "MoveRight");
  if (mr_idx < 0 ||
      !studio_input_map_rebind_key(&s->input_map, mr_idx, 0U, true)) {
    return false;
  }
  editor_record(s);

  editor_activate(s, (Hit){.action = SYS_INPUT_REBIND, .index = mr_idx});
  if (s->rebind_action_idx != mr_idx) {
    fprintf(stderr, "input_ui build: rebind mode did not activate\n");
    return false;
  }
  SDL_Event kev;
  SDL_zero(kev);
  kev.type = SDL_EVENT_KEY_DOWN;
  kev.key.scancode = SDL_SCANCODE_L;
  kev.key.key = SDLK_L;
  kev.key.down = true;
  (void)editor_event(s, kev);
  if (s->rebind_action_idx != -1 ||
      s->input_map.items[mr_idx].key_primary != (uint32_t)SDL_SCANCODE_L) {
    fprintf(stderr, "input_ui build: SDL rebind to L failed\n");
    return false;
  }

  /* Tek adim geri al (D) ve yinele (L). */
  editor_command(s, MT_ECMD_UNDO);
  const int mr_undo = studio_input_map_find(&s->input_map, "MoveRight");
  if (mr_undo < 0 ||
      s->input_map.items[mr_undo].key_primary != (uint32_t)SDL_SCANCODE_D) {
    fprintf(stderr, "input_ui build: undo did not restore D\n");
    return false;
  }
  editor_command(s, MT_ECMD_REDO);
  const int mr_redo = studio_input_map_find(&s->input_map, "MoveRight");
  if (mr_redo < 0 ||
      s->input_map.items[mr_redo].key_primary != (uint32_t)SDL_SCANCODE_L) {
    fprintf(stderr, "input_ui build: redo did not restore L\n");
    return false;
  }

  if (!editor_save_current(s) || studio_dirty(s)) {
    fprintf(stderr, "input_ui build: save failed\n");
    return false;
  }
  printf("INPUT_UI_BUILD_OK action=MoveRight key=L widgets=%d locale=%s "
         "scale=%.2f\n",
         s->game_ui.count, s->game_ui.i18n.active_locale,
         (double)s->game_ui.text_scale);
  fflush(stdout);
  return true;
}

static bool iu_check_bad_files(const char *proj_dir) {
  static const char *const kBadInputs[3] = {
      "mathot-input-v2\ncount=0\n",
      "mathot-input-v1\ncount=1\naction=Jump 9999 0 1 -1 0.200\n",
      "mathot-input-v1\ncount=2\naction=Jump 44 0 1 -1 0.200\n",
  };
  static const char *const kBadUis[2] = {
      "mathot-ui-v2\ncount=0\n",
      "mathot-ui-v1\ncount=1\nlocale=tr\ntext_scale=1.00\n"
      "widget=1|0|2|0|0|0|100|30|0|100|1E2633|E8EEF8|1|2|B|a|t\n",
  };
  char base[1080], p_in[1100], p_ui[1100];
  if (SDL_snprintf(base, sizeof base, "%s/_bad_iu.mtscene", proj_dir) >=
          (int)sizeof base ||
      SDL_snprintf(p_in, sizeof p_in, "%s.input", base) >= (int)sizeof p_in ||
      SDL_snprintf(p_ui, sizeof p_ui, "%s.ui", base) >= (int)sizeof p_ui) {
    return false;
  }
  for (size_t i = 0; i < SDL_arraysize(kBadInputs); ++i) {
    if (!iu_write_text(p_in, kBadInputs[i]))
      return false;
    StudioInputMap keep;
    studio_input_map_init(&keep);
    studio_input_map_defaults(&keep);
    const bool rej =
        studio_input_map_load(&keep, base) == -1 && keep.count == 8;
    studio_input_map_free(&keep);
    (void)SDL_RemovePath(p_in);
    if (!rej) {
      fprintf(stderr, "input_ui bad .input not rejected idx=%zu\n", i);
      return false;
    }
  }
  for (size_t i = 0; i < SDL_arraysize(kBadUis); ++i) {
    if (!iu_write_text(p_ui, kBadUis[i]))
      return false;
    StudioGameUiBank keep;
    studio_game_ui_init(&keep);
    keep.text_scale = 1.25f;
    const bool rej = studio_game_ui_load(&keep, base) == -1 &&
                     fabsf(keep.text_scale - 1.25f) < 1e-4f;
    studio_game_ui_free(&keep);
    (void)SDL_RemovePath(p_ui);
    if (!rej) {
      fprintf(stderr, "input_ui bad .ui not rejected idx=%zu\n", i);
      return false;
    }
  }
  return true;
}

static bool iu_reopen(Studio *s, const char *proj_dir, const char *out_prefix) {
  const int mr_idx = studio_input_map_find(&s->input_map, "MoveRight");
  if (mr_idx < 0 ||
      s->input_map.items[mr_idx].key_primary != (uint32_t)SDL_SCANCODE_L ||
      s->input_map.items[mr_idx].key_secondary != 0U) {
    fprintf(stderr, "input_ui reopen: MoveRight binding lost\n");
    return false;
  }
  if (!iu_check_bad_files(proj_dir))
    return false;

  const MtRect saved_vp = s->layout.viewport;
  const MtRect vp640 = {0.0f, 0.0f, 640.0f, 480.0f};
  s->layout.viewport = vp640;
  s->home_zoom = 40.0f;
  s->app.camera = (MtCamera2){.zoom = 40.0f};
  s->live_debugger.show_nav_grid = false;
  s->live_debugger.show_camera_bounds = false;
  s->show_colliders = false;
  s->sky = false;

  /* 09.03: Eski D etkisiz, yeni L saga tasir. */
  if (!studio_runtime_start_play(s))
    return false;
  const float x0 = s->app.preview.runtime.nodes[0].transform.translation.x;
  studio_input_map_begin_frame(&s->input_map);
  studio_input_map_apply_key(&s->input_map, SDL_SCANCODE_D, true);
  for (int f = 0; f < 10; ++f) {
    const MtVec2 ax = studio_input_map_axis2d_kb(
        &s->input_map, NULL, 0,
        (StudioInputAxisSpec){"MoveLeft", "MoveRight", "MoveDown", "MoveUp"});
    const int dx = fabsf(ax.x) > 0.15f ? (ax.x > 0.0f ? 1 : -1) : 0;
    if (!studio_project_advance(s, STUDIO_TICK_NS, dx, 0))
      return false;
  }
  const float x_after_d =
      s->app.preview.runtime.nodes[0].transform.translation.x;
  studio_input_map_apply_key(&s->input_map, SDL_SCANCODE_D, false);
  studio_input_map_apply_key(&s->input_map, SDL_SCANCODE_L, true);
  for (int f = 10; f < 30; ++f) {
    const MtVec2 ax = studio_input_map_axis2d_kb(
        &s->input_map, NULL, 0,
        (StudioInputAxisSpec){"MoveLeft", "MoveRight", "MoveDown", "MoveUp"});
    const int dx = fabsf(ax.x) > 0.15f ? (ax.x > 0.0f ? 1 : -1) : 0;
    if (!studio_project_advance(s, STUDIO_TICK_NS, dx, 0))
      return false;
  }
  studio_input_map_apply_key(&s->input_map, SDL_SCANCODE_L, false);
  const float x_after_l =
      s->app.preview.runtime.nodes[0].transform.translation.x;
  if (fabsf(x_after_d - x0) > 1e-4f || x_after_l - x0 < 0.5f) {
    fprintf(stderr, "input_ui rebind move mismatch x0=%.3f d=%.3f l=%.3f\n",
            (double)x0, (double)x_after_d, (double)x_after_l);
    s->layout.viewport = saved_vp;
    return false;
  }
  char state_path[1152];
  SDL_snprintf(state_path, sizeof state_path, "%s_ed_rebind.state", out_prefix);
  if (!studio_write_runtime_state(s, 30, state_path)) {
    s->layout.viewport = saved_vp;
    return false;
  }
  printf("INPUT_UI_REBIND_OK key=L old_d_dx=%.3f new_l_dx=%.3f bad_rejected=5 "
         "sc_d=%d sc_l=%d sc_tab=%d sc_down=%d sc_ret=%d\n",
         (double)(x_after_d - x0), (double)(x_after_l - x0),
         (int)SDL_SCANCODE_D, (int)SDL_SCANCODE_L, (int)SDL_SCANCODE_TAB,
         (int)SDL_SCANCODE_DOWN, (int)SDL_SCANCODE_RETURN);

  /* 09.04: Fare -> bos alan -> klavye odak gecisi ve FSM etkinlestirme. */
  editor_command(s, MT_ECMD_TOGGLE_PLAY);
  if (!studio_runtime_start_play(s)) {
    s->layout.viewport = saved_vp;
    return false;
  }
  studio_game_ui_solve_layout(&s->game_ui, 640.0f, 480.0f);
  int b_idx[3] = {-1, -1, -1};
  int lbl_idx = -1;
  for (int i = 0; i < s->game_ui.count; ++i) {
    if (SDL_strcmp(s->game_ui.items[i].name, "BtnPlay") == 0)
      b_idx[0] = i;
    else if (SDL_strcmp(s->game_ui.items[i].name, "BtnSettings") == 0)
      b_idx[1] = i;
    else if (SDL_strcmp(s->game_ui.items[i].name, "BtnQuit") == 0)
      b_idx[2] = i;
    else if (SDL_strcmp(s->game_ui.items[i].name, "NoteLabel") == 0)
      lbl_idx = i;
  }
  if (b_idx[0] < 0 || b_idx[1] < 0 || b_idx[2] < 0 || lbl_idx < 0) {
    s->layout.viewport = saved_vp;
    return false;
  }
  const StudioUiWidget *wb1 = &s->game_ui.items[b_idx[0]];
  const StudioUiWidget *wb2 = &s->game_ui.items[b_idx[1]];
  const StudioUiWidget *wb3 = &s->game_ui.items[b_idx[2]];
  const MtRect r1 = wb1->computed;
  const MtRect r2 = wb2->computed;
  const MtRect r3 = wb3->computed;
  const float b2_cx = r2.x + r2.width * 0.5f;
  const float b2_cy = r2.y + r2.height * 0.5f;

  uint32_t f_hover = 0U;
  uint32_t f_empty = 0U;
  uint32_t f_down = 0U;
  uint32_t f_back = 0U;
  for (int f = 0; f < 10; ++f) {
    studio_input_map_begin_frame(&s->input_map);
    if (f == 1) {
      s->mouse = (MtVec2){b2_cx, b2_cy};
      editor_move(s, (MtVec2){0.0f, 0.0f});
      f_hover = s->game_ui.focused_id;
    } else if (f == 2) {
      s->mouse = (MtVec2){4.0f, 4.0f};
      editor_move(s, (MtVec2){0.0f, 0.0f});
    } else if (f == 3) {
      s->hit_count = 0;
      editor_press(s);
      f_empty = s->game_ui.focused_id;
    } else if (f == 4) {
      studio_input_map_apply_key(&s->input_map, SDL_SCANCODE_DOWN, true);
      (void)editor_key(s, SDLK_DOWN, SDL_KMOD_NONE);
      f_down = s->game_ui.focused_id;
    } else if (f == 5) {
      studio_input_map_apply_key(&s->input_map, SDL_SCANCODE_DOWN, false);
    } else if (f == 6) {
      studio_input_map_apply_key(&s->input_map, SDL_SCANCODE_TAB, true);
      (void)editor_key(s, SDLK_TAB, SDL_KMOD_SHIFT);
      f_back = s->game_ui.focused_id;
    } else if (f == 7) {
      studio_input_map_apply_key(&s->input_map, SDL_SCANCODE_TAB, false);
    } else if (f == 8) {
      studio_input_map_apply_key(&s->input_map, SDL_SCANCODE_RETURN, true);
      (void)editor_key(s, SDLK_RETURN, SDL_KMOD_NONE);
    } else if (f == 9) {
      studio_input_map_apply_key(&s->input_map, SDL_SCANCODE_RETURN, false);
    }
    const MtVec2 ax = studio_input_map_axis2d_kb(
        &s->input_map, NULL, 0,
        (StudioInputAxisSpec){"MoveLeft", "MoveRight", "MoveDown", "MoveUp"});
    const int dx = fabsf(ax.x) > 0.15f ? (ax.x > 0.0f ? 1 : -1) : 0;
    const int dy = fabsf(ax.y) > 0.15f ? (ax.y > 0.0f ? 1 : -1) : 0;
    if (!studio_project_advance(s, STUDIO_TICK_NS, dx, dy)) {
      s->layout.viewport = saved_vp;
      return false;
    }
  }
  const char *fsm_st = studio_fsm_state(&s->fsm_bank, 10U);
  if (f_hover != wb2->id || f_empty != wb2->id || f_down != wb3->id ||
      f_back != wb2->id || s->game_ui_activations != 1U ||
      SDL_strcmp(s->game_ui_last_action, "fsm:OpenSettings") != 0 || !fsm_st ||
      SDL_strcmp(fsm_st, "Settings") != 0) {
    fprintf(stderr,
            "input_ui focus handoff fail h=%u e=%u d=%u b=%u acts=%u act=%s "
            "fsm=%s\n",
            f_hover, f_empty, f_down, f_back, s->game_ui_activations,
            s->game_ui_last_action, fsm_st ? fsm_st : "NULL");
    s->layout.viewport = saved_vp;
    return false;
  }
  SDL_snprintf(state_path, sizeof state_path, "%s_ed_focus.state", out_prefix);
  if (!studio_write_runtime_state(s, 10, state_path)) {
    s->layout.viewport = saved_vp;
    return false;
  }
  printf("INPUT_UI_FOCUS_OK hover_b2=%u empty_kept=%u down_b3=%u "
         "shift_tab_b2=%u act=%s fsm=%s b2_xy=%.0f,%.0f\n",
         f_hover, f_empty, f_down, f_back, s->game_ui_last_action, fsm_st,
         (double)b2_cx, (double)b2_cy);

  /* 09.05: Dar 320x480 ve 360x640 gorunumde sifir tasma ve UTF-8 cizim. */
  const float widths[2] = {320.0f, 360.0f};
  const float heights[2] = {480.0f, 640.0f};
  unsigned lit_counts[2] = {0U, 0U};
  unsigned out_lit = 0U;
  for (int vi = 0; vi < 2; ++vi) {
    const MtRect vp = {0.0f, 0.0f, widths[vi], heights[vi]};
    s->layout.viewport = vp;
    s->game_ui.focused_id = 0U;
    MtImage img = {0};
    if (!iu_capture(s, vp, &img) || s->game_ui_overflow_count != 0) {
      fprintf(stderr, "input_ui narrow %dx%d overflow=%d\n", (int)widths[vi],
              (int)heights[vi], s->game_ui_overflow_count);
      mt_image_free(&img);
      s->layout.viewport = saved_vp;
      return false;
    }
    const MtRect lr = s->game_ui.items[lbl_idx].computed;
    const int lx0 = (int)floorf(lr.x);
    const int ly0 = (int)floorf(lr.y);
    const int lx1 = (int)ceilf(lr.x + lr.width);
    const int ly1 = (int)ceilf(lr.y + lr.height);
    for (int y = ly0; y < ly1 && y < (int)img.height; ++y) {
      for (int x = 0; x < (int)widths[vi] && x < (int)img.width; ++x) {
        if (iu_pixel_lum(&img, x, y) > 0.35f) {
          if (x >= lx0 && x < lx1)
            ++lit_counts[vi];
          else
            ++out_lit;
        }
      }
    }
    mt_image_free(&img);
  }
  if (lit_counts[0] < 40U || lit_counts[1] < 40U || out_lit != 0U) {
    fprintf(stderr, "input_ui narrow utf8 lit=%u/%u out=%u\n", lit_counts[0],
            lit_counts[1], out_lit);
    s->layout.viewport = saved_vp;
    return false;
  }
  printf("INPUT_UI_UTF8_NARROW_OK overflow=0 w320_lit=%u w360_lit=%u "
         "out_lit=%u\n",
         lit_counts[0], lit_counts[1], out_lit);

  /* 09.06: Renk bilgisi olmadan (saf gri tonlama) kor odak siniflandirmasi. */
  s->layout.viewport = vp640;
  studio_game_ui_solve_layout(&s->game_ui, 640.0f, 480.0f);
  const MtRect rects[3] = {r1, r2, r3};
  const uint32_t ids[3] = {wb1->id, wb2->id, wb3->id};
  float min_margin = 1.0f;
  for (int ti = 0; ti < 3; ++ti) {
    s->game_ui.focused_id = ids[ti];
    MtImage img = {0};
    if (!iu_capture(s, vp640, &img)) {
      s->layout.viewport = saved_vp;
      return false;
    }
    float scores[3] = {0.0f, 0.0f, 0.0f};
    int best = 0;
    for (int bi = 0; bi < 3; ++bi) {
      scores[bi] = iu_focus_score(&img, rects[bi]);
      if (scores[bi] > scores[best])
        best = bi;
    }
    mt_image_free(&img);
    float max_other = -1.0f;
    for (int bi = 0; bi < 3; ++bi) {
      if (bi != ti && scores[bi] > max_other)
        max_other = scores[bi];
    }
    const float margin = scores[ti] - max_other;
    if (best != ti || margin < 0.25f) {
      fprintf(stderr,
              "input_ui nocolor fail target=%d best=%d scores=(%.3f,%.3f,%.3f) "
              "margin=%.3f\n",
              ti, best, (double)scores[0], (double)scores[1], (double)scores[2],
              (double)margin);
      s->layout.viewport = saved_vp;
      return false;
    }
    if (margin < min_margin)
      min_margin = margin;
  }
  const bool gamepad_ok = studio_check_gamepad(s, out_prefix, ids);
  s->layout.viewport = saved_vp;
  if (!gamepad_ok)
    return false;
  printf("INPUT_UI_NOCOLOR_OK classified=3/3 min_margin=%.3f "
         "b1=%.0f,%.0f,%.0f,%.0f b2=%.0f,%.0f,%.0f,%.0f "
         "b3=%.0f,%.0f,%.0f,%.0f\n",
         (double)min_margin, (double)r1.x, (double)r1.y, (double)r1.width,
         (double)r1.height, (double)r2.x, (double)r2.y, (double)r2.width,
         (double)r2.height, (double)r3.x, (double)r3.y, (double)r3.width,
         (double)r3.height);
  fflush(stdout);
  return true;
}

bool studio_check_input_ui_adv(Studio *s, bool reopen, char **args) {
  if (!s || !args || !args[0])
    return false;
  if (!reopen)
    return iu_build(s, args[0]);
  if (!args[1])
    return false;
  return iu_reopen(s, args[0], args[1]);
}
