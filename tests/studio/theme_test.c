#include "drawer_layout.h"
#include "inspector_scope.h"
#include "editor_internal.h"
#include <math.h>
#include <stdio.h>

static bool rects_overlap(MtRect a, MtRect b) {
  return a.x < b.x + b.width && a.x + a.width > b.x && a.y < b.y + b.height &&
         a.y + a.height > b.y;
}

static bool hits_in_bounds(const Studio *s) {
  if (s->hit_count <= 0)
    return false;
  const float w = (float)s->app.width;
  const float h = (float)s->app.height;
  for (int i = 0; i < s->hit_count; ++i) {
    const MtRect r = s->edit->hits[i].area;
    const MtRect d = s->edit->hits[i].draw_area;
    if (r.width <= 0.0f || r.height <= 0.0f || r.x < -1.0f || r.y < -1.0f ||
        r.x + r.width > w + 1.0f || r.y + r.height > h + 1.0f)
      return false;
    /* D17.3: Draw and hit-test rects must match pixel-for-pixel and be
     * integer-snapped. */
    if (!studio_metric_rects_equal(r, d) ||
        !studio_metric_rects_equal(r, studio_metric_snap_rect(r)))
      return false;
    /* Boundary check: interior corners hit, half-open outer edges miss. */
    if (!studio_inside(r, (MtVec2){r.x, r.y}) ||
        !studio_inside(r,
                       (MtVec2){r.x + r.width - 0.5f, r.y + r.height - 0.5f}) ||
        studio_inside(r, (MtVec2){r.x - 0.5f, r.y}) ||
        studio_inside(r, (MtVec2){r.x + r.width, r.y}) ||
        studio_inside(r, (MtVec2){r.x, r.y - 0.5f}) ||
        studio_inside(r, (MtVec2){r.x, r.y + r.height}))
      return false;
  }
  return true;
}

static bool check_metrics_and_scales_d173(Studio *s, bool compact) {
  const StudioTheme *th = studio_theme_current();
  const StudioMetrics *m = studio_metrics_current(s);
  if (m->ui_scale != 1.0f || m->compact != compact ||
      m->toolbar_h != th->toolbar_height ||
      m->statusbar_h != th->statusbar_height ||
      m->section_header_h != th->section_header_height ||
      m->control_h !=
          (compact ? th->control_height_compact : th->control_height) ||
      s->layout.toolbar.height != m->toolbar_h ||
      s->layout.statusbar.height != m->statusbar_h)
    return false;

  /* Verify positive scale transitions and negative/invalid scale rejection. */
  const float scales[4] = {1.0f, 1.25f, 1.5f, 2.0f};
  for (size_t i = 0; i < SDL_arraysize(scales); ++i) {
    studio_set_ui_scale(s, scales[i]);
    if (s->metrics.ui_scale != scales[i] ||
        s->layout.toolbar.height != s->metrics.toolbar_h ||
        s->layout.statusbar.height != s->metrics.statusbar_h ||
        s->layout.viewport.width < s->metrics.viewport_min_w - 0.5f ||
        s->layout.viewport.height < s->metrics.viewport_min_h - 0.5f)
      return false;
  }
  studio_set_ui_scale(s, NAN);
  if (s->metrics.ui_scale != 1.0f)
    return false;
  studio_set_ui_scale(s, -2.0f);
  if (s->metrics.ui_scale != 1.0f)
    return false;
  studio_set_ui_scale(s, 9.0f);
  if (s->metrics.ui_scale != 2.0f)
    return false;
  studio_set_ui_scale(s, 1.0f);
  return s->metrics.ui_scale == 1.0f &&
         s->layout.toolbar.height == th->toolbar_height;
}

static bool check_no_overlap_for(const Studio *s, const Action *acts,
                                 int act_count, int expected_min) {
  MtRect rects[32];
  int n = 0;
  for (int i = 0; i < s->hit_count; ++i) {
    bool match = false;
    for (int k = 0; k < act_count; ++k) {
      if (s->edit->hits[i].action == acts[k]) {
        match = true;
        break;
      }
    }
    if (!match)
      continue;
    const MtRect r = s->edit->hits[i].area;
    for (int j = 0; j < n; ++j)
      if (rects_overlap(r, rects[j]))
        return false;
    if (n < 32)
      rects[n++] = r;
  }
  return n >= expected_min;
}

static bool find_hit_rect_ex(const Studio *s, Action action, int index,
                             bool want_disabled, MtRect *out) {
  for (int i = 0; i < s->hit_count; ++i) {
    if (s->edit->hits[i].disabled == want_disabled &&
        s->edit->hits[i].action == action && s->edit->hits[i].index == index) {
      if (out)
        *out = s->edit->hits[i].area;
      return true;
    }
  }
  return false;
}

static bool find_hit_rect(const Studio *s, Action action, int index,
                          MtRect *out) {
  return find_hit_rect_ex(s, action, index, false, out);
}

/**
 * @brief Inspector Animation kartının tekil (`1 frame`) ve çoğul (`N frames`)
 *        klip ile zaman çizelgesi biçimlendirme yollarını taşmasız ve çökmesiz
 *        çizimle doğrular (#149 regresyon koruması).
 *
 * @param s Aktif stüdyo bağlamı.
 * @return Tüm durumlar güvenli ve taşmasız çizildiyse `true`.
 */
static bool check_inspector_anim_counts(Studio *s) {
  if (s->app.selected >= s->app.scene.count)
    return false;
  const uint64_t node_id = s->app.scene.nodes[s->app.selected].id;
  StudioAnimBank saved_bank = {0};
  if (!studio_anim_bank_copy(&saved_bank, &s->anim_bank))
    return false;
  const MtEditorTimeline saved_tl = s->timeline;
  const int saved_anim_sel = s->anim_selected;
  const bool saved_collapsed = s->inspector_collapsed[2];
  const float saved_scroll = s->inspector_scroll;
  const MtColor clear_bg =
      studio_theme_color(studio_theme_current()->background, 1.0f);

  bool ok = true;
  s->inspector_collapsed[2] = false;
  s->inspector_scroll = 0.0f;

  /* 1) Nesneye bağlı klip: 1 kare (Once ve Loop) ile 2 kare (Loop). */
  studio_anim_bank_clear(&s->anim_bank);
  s->timeline = (MtEditorTimeline){0};
  StudioAnimClip *clip = studio_anim_bank_get_or_add(&s->anim_bank, node_id);
  if (!clip || !studio_anim_clip_add_png(clip, "assets/sheet.png",
                                         UINT64_C(100000000))) {
    ok = false;
  }
  if (ok) {
    clip->mode = MT_ANIM_ONCE;
    ok = studio_draw(s) &&
         mt_renderer_present(s->renderer, clear_bg) == MT_SUCCESS &&
         hits_in_bounds(s) && s->ui_clipped_count == 0;
  }
  if (ok) {
    clip->mode = MT_ANIM_LOOP;
    ok = studio_draw(s) &&
         mt_renderer_present(s->renderer, clear_bg) == MT_SUCCESS &&
         hits_in_bounds(s) && s->ui_clipped_count == 0;
  }
  if (ok) {
    ok = studio_anim_clip_add_png(clip, "assets/sheet.png",
                                  UINT64_C(150000000)) &&
         studio_draw(s) &&
         mt_renderer_present(s->renderer, clear_bg) == MT_SUCCESS &&
         hits_in_bounds(s) && s->ui_clipped_count == 0;
  }

  /* 2) Sahne zaman çizelgesi: 1 kare ve 2 kare. */
  if (ok) {
    studio_anim_bank_clear(&s->anim_bank);
    s->timeline = (MtEditorTimeline){0};
    s->timeline.mode = MT_ANIM_ONCE;
    ok = mt_editor_timeline_add(
             &s->timeline, (MtAnimFrame){.frame_index = 0,
                                         .duration_ns = UINT64_C(100000000)}) ==
             MT_SUCCESS &&
         studio_draw(s) &&
         mt_renderer_present(s->renderer, clear_bg) == MT_SUCCESS &&
         hits_in_bounds(s) && s->ui_clipped_count == 0;
  }
  if (ok) {
    s->timeline.mode = MT_ANIM_LOOP;
    ok = mt_editor_timeline_add(
             &s->timeline, (MtAnimFrame){.frame_index = 1,
                                         .duration_ns = UINT64_C(150000000)}) ==
             MT_SUCCESS &&
         studio_draw(s) &&
         mt_renderer_present(s->renderer, clear_bg) == MT_SUCCESS &&
         hits_in_bounds(s) && s->ui_clipped_count == 0;
  }

  studio_anim_bank_move(&s->anim_bank, &saved_bank);
  s->timeline = saved_tl;
  s->anim_selected = saved_anim_sel;
  s->inspector_collapsed[2] = saved_collapsed;
  s->inspector_scroll = saved_scroll;
  if (!studio_draw(s) ||
      mt_renderer_present(s->renderer, clear_bg) != MT_SUCCESS)
    return false;
  return ok;
}

static bool capture_studio_png(Studio *s, const char *path) {
  if (!path || !path[0])
    return true;
  const MtColor clear_bg =
      studio_theme_color(studio_theme_current()->background, 1.0f);
  MtImage img = {0};
  for (int attempt = 0; attempt < 4; ++attempt) {
    if (!studio_draw(s))
      return false;
    if (mt_renderer_capture(s->renderer, clear_bg, &img) != MT_SUCCESS)
      return false;
    if (img.rgba && img.width > 0 && img.height > 0)
      break;
    mt_image_free(&img);
  }
  if (!img.rgba || img.width == 0 || img.height == 0) {
    mt_image_free(&img);
    return false;
  }
  SDL_Surface *surf = SDL_CreateSurfaceFrom((int)img.width, (int)img.height,
                                            SDL_PIXELFORMAT_RGBA32, img.rgba,
                                            (int)img.width * 4);
  const bool saved = surf && SDL_SavePNG(surf, path);
  SDL_DestroySurface(surf);
  mt_image_free(&img);
  return saved;
}

static int find_folder_index(const Studio *s, const char *path) {
  for (int i = 0; i < s->edit->folder_count; ++i)
    if (SDL_strcmp(s->edit->folders[i].path, path) == 0)
      return i;
  return -1;
}

static bool check_toolbar_groups_d174(const Studio *s) {
  MtRect help_r = {0}, save_r = {0}, undo_r = {0}, redo_r = {0}, add_r = {0};
  MtRect sel_r = {0}, tile_r = {0}, col_r = {0}, play_r = {0};
  MtRect grid_r = {0}, snap_r = {0}, sky_r = {0};
  if (!find_hit_rect(s, SHELL_MENU, 5, &help_r) ||
      !find_hit_rect(s, COMMAND, MT_ECMD_SAVE_SCENE, &save_r) ||
      !find_hit_rect(s, COMMAND, MT_ECMD_UNDO, &undo_r) ||
      !find_hit_rect(s, COMMAND, MT_ECMD_REDO, &redo_r) ||
      !find_hit_rect(s, COMMAND, MT_ECMD_ADD_NODE, &add_r) ||
      !find_hit_rect(s, TOOL, 0, &sel_r) ||
      !find_hit_rect(s, TOOL, 1, &tile_r) ||
      !find_hit_rect(s, TOOL, 2, &col_r) ||
      !find_hit_rect(s, COMMAND, MT_ECMD_TOGGLE_PLAY, &play_r) ||
      !find_hit_rect(s, GRID, 0, &grid_r) ||
      !find_hit_rect(s, COMMAND, MT_ECMD_TOGGLE_SNAP, &snap_r) ||
      !find_hit_rect(s, BACKDROP, 0, &sky_r))
    return false;
  /* Strict left-to-right visual group ordering with divider separation. */
  const float tb_h = s->layout.toolbar.height;
  const MtRect all[12] = {help_r, save_r, undo_r, redo_r, add_r,  sel_r,
                          tile_r, col_r,  play_r, grid_r, snap_r, sky_r};
  for (size_t i = 0; i < SDL_arraysize(all); ++i) {
    if (all[i].y < 0.0f || all[i].y + all[i].height > tb_h + 0.5f)
      return false;
    if (i > 0 && all[i - 1].x + all[i - 1].width > all[i].x + 0.5f)
      return false;
  }
  /* Group dividers create wider separation (>= 10 px) between action groups. */
  return (save_r.x - (help_r.x + help_r.width) >= 10.0f) &&
         (undo_r.x - (save_r.x + save_r.width) >= 10.0f) &&
         (sel_r.x - (add_r.x + add_r.width) >= 10.0f) &&
         (play_r.x - (col_r.x + col_r.width) >= 10.0f) &&
         (grid_r.x - (play_r.x + play_r.width) >= 10.0f);
}

/* Use the same event dispatcher and rendered hit list as interactive Studio. */
static bool tab_to(Studio *s, Action action, int index) {
  for (int i = 0; i < s->hit_count; ++i) {
    if (!editor_key(s, SDLK_TAB, i ? 0 : SDL_KMOD_CTRL))
      return false;
    const Hit *h = editor_focused_hit(s);
    if (h && h->action == action && h->index == index)
      return true;
  }
  return false;
}

static bool dpi_frame(Studio *s) {
  const MtColor bg = studio_theme_color(studio_theme_current()->background, 1);
  if (!studio_draw(s) || mt_renderer_present(s->renderer, bg) != MT_SUCCESS ||
      !hits_in_bounds(s) || s->ui_clipped_count || s->layout_overflow) {
    fprintf(stderr, "DPI bounds=%d clipped=%d overflow=%d\n", hits_in_bounds(s),
            s->ui_clipped_count, s->layout_overflow);
    return false;
  }
  for (int i = 0; i < s->hit_count; ++i) {
    const Hit *a = &s->edit->hits[i];
    if (a->area.y >= s->layout.toolbar.height && a->action != BOTTOM_TAB)
      continue;
    for (int j = i + 1; j < s->hit_count; ++j)
      if (rects_overlap(a->area, s->edit->hits[j].area)) {
        fprintf(stderr, "DPI overlap %d and %d\n", a->action,
                s->edit->hits[j].action);
        return false;
      }
  }
  const Hit *h = editor_focused_hit(s);
  return h && s->focus_visible &&
         studio_metric_rects_equal(h->area, s->focus_rect);
}

bool studio_check_dpi(Studio *s, int step) {
  static const int percent[] = {100, 125, 150, 200};
  if (step < 0 || (size_t)step >= SDL_arraysize(percent))
    return false;
  const float scale = (float)percent[step] / 100.0f;
  studio_set_ui_scale(s, scale);
  if (s->metrics.ui_scale != scale || !studio_draw(s) ||
      !studio_test_hit(s, SELECT, (int)s->app.selected, nullptr) ||
      !s->focus_visible || !editor_key(s, SDLK_TAB, SDL_KMOD_CTRL) ||
      !dpi_frame(s))
    return false;
  const int first = s->edit->focus_slot;
  if (s->edit->focus_action != SHELL_MENU || s->edit->focus_index != 1 ||
      !editor_key(s, SDLK_TAB, SDL_KMOD_SHIFT) ||
      s->edit->focus_slot == first || !editor_key(s, SDLK_TAB, 0) ||
      s->edit->focus_slot != first || !tab_to(s, PREVIEW_PAUSE, 0) ||
      !dpi_frame(s) || !editor_focused_hit(s)->disabled ||
      !SDL_strstr(s->edit->last_hover_tooltip, "disabled") ||
      !editor_key(s, SDLK_RETURN, 0) || s->app.playing ||
      !editor_key(s, SDLK_ESCAPE, 0) || s->edit->focus_slot)
    return false;

  const bool grid = s->grid;
  if (!tab_to(s, GRID, 0) || !dpi_frame(s) || !editor_key(s, SDLK_RETURN, 0) ||
      s->grid == grid || !tab_to(s, GRID, 0) ||
      !editor_key(s, SDLK_RETURN, 0) || s->grid != grid)
    return false;
  printf(
      "dpi_ok size=%ux%u scale=%d clipped=0 tab_reverse=1 disabled=1 grid=1\n",
      s->app.width, s->app.height, percent[step]);
  return true;
}

static bool keyboard_activate(Studio *s, Action action, int index) {
  if (!studio_draw(s) || !tab_to(s, action, index) || !dpi_frame(s) ||
      editor_focused_hit(s)->disabled || !editor_key(s, SDLK_RETURN, 0)) {
    fprintf(stderr, "Keyboard action %d/%d failed: %s\n", action, index,
            s->app.status);
    return false;
  }
  return true;
}

bool studio_check_controls(Studio *s, const char *project) {
  if (!studio_new_project(s, project, "Keyboard") || s->app.scene.count ||
      !keyboard_activate(s, ASSET, 0) || s->app.scene.count != 1 ||
      s->app.selected != 0 || s->drag_asset >= 0 ||
      !keyboard_activate(s, BOTTOM_TAB, STUDIO_BOTTOM_TAB_RULES) ||
      !keyboard_activate(s, RULE_ADD_MOVE, 0) || s->studio_rule_count != 1 ||
      !keyboard_activate(s, BOTTOM_TAB, STUDIO_BOTTOM_TAB_SYSTEMS) ||
      !keyboard_activate(s, FX_VIEW_MODE, 3) ||
      !keyboard_activate(s, SYS_PAGE, 1))
    return false;
  const int widgets = s->game_ui.count;
  if (!keyboard_activate(s, SYS_UI_ADD, 0) || s->game_ui.count != widgets + 1 ||
      !editor_key(s, SDLK_SPACE, 0) || !s->app.playing ||
      !keyboard_activate(s, PREVIEW_PAUSE, 0) ||
      s->app.preview.mode != MT_PREVIEW_PAUSED ||
      !editor_key(s, SDLK_SPACE, 0) || s->app.playing ||
      !editor_key(s, SDLK_S, SDL_KMOD_CTRL) || studio_dirty(s) ||
      !editor_key(s, SDLK_N, 0) || s->app.scene.count != 2 ||
      !editor_key(s, SDLK_L, 0) || s->edit->pending != PENDING_LOAD ||
      !keyboard_activate(s, PROMPT_CANCEL, 0) || s->app.scene.count != 2 ||
      !studio_dirty(s) || !editor_key(s, SDLK_L, 0) ||
      !keyboard_activate(s, PROMPT_DISCARD, 0) || s->app.scene.count != 1 ||
      s->edit->pending != PENDING_NONE || studio_dirty(s) ||
      s->studio_rule_count != 1 || s->game_ui.count != widgets + 1)
    return false;
  printf("controls_ok %ux%u asset=1 rule=1 hud=1 play=1 cancel=1 reload=1\n",
         s->app.width, s->app.height);
  return true;
}

static bool check_outliner_long_names_and_search_d174(Studio *s) {
  const MtColor clear_bg =
      studio_theme_color(studio_theme_current()->background, 1.0f);
  const bool saved_custom = s->layout_custom;
  const float saved_lw = s->panel_left_w;
  const float saved_rw = s->panel_right_w;
  const float saved_bh = s->panel_bottom_h;
  const size_t saved_sel = s->app.selected;
  const MtVec2 saved_mouse = s->mouse;
  const size_t orig_count = s->app.scene.count;

  /* Add nested parent/child chain ending in a 58-char long node name. */
  static const char *const kLongName =
      "VeryLongBossControllerNodeWithDetailedSuffix_Stage04_Final";
  const uint64_t p0_id = s->app.next_id++;
  const uint64_t p1_id = s->app.next_id++;
  const uint64_t leaf_id = s->app.next_id++;
  MtEditorNode p0 = {.id = p0_id,
                     .parent_id = 0U,
                     .visible = true,
                     .transform = {.scale = {1.0f, 1.0f}}};
  MtEditorNode p1 = {.id = p1_id,
                     .parent_id = p0_id,
                     .visible = true,
                     .transform = {.scale = {1.0f, 1.0f}}};
  MtEditorNode leaf = {.id = leaf_id,
                       .parent_id = p1_id,
                       .visible = true,
                       .transform = {.scale = {1.0f, 1.0f}}};
  SDL_strlcpy(p0.name, "GroupRootD174", sizeof(p0.name));
  SDL_strlcpy(p1.name, "SubBranchD174", sizeof(p1.name));
  SDL_strlcpy(leaf.name, kLongName, sizeof(leaf.name));
  SDL_strlcpy(p0.asset, "sprites/box.png", sizeof(p0.asset));
  SDL_strlcpy(p1.asset, "sprites/box.png", sizeof(p1.asset));
  SDL_strlcpy(leaf.asset, "sprites/box.png", sizeof(leaf.asset));

  bool ok = mt_editor_scene_add(&s->app.scene, p0) == MT_SUCCESS &&
            mt_editor_scene_add(&s->app.scene, p1) == MT_SUCCESS &&
            mt_editor_scene_add(&s->app.scene, leaf) == MT_SUCCESS;
  const int leaf_idx = (int)(s->app.scene.count - 1U);

  /* Test narrowest min-width Outliner (152 px) + nested long node name. */
  if (ok) {
    s->layout_custom = true;
    s->panel_left_w = (float)STUDIO_LEFT_MIN_W;
    s->panel_right_w = s->layout.inspector.width;
    s->panel_bottom_h = s->metrics.bottom_default_h;
    studio_apply_layout(s);
    s->app.selected = (size_t)leaf_idx;
    s->reveal_tree_selection = true;
    ok = studio_draw(s) &&
         mt_renderer_present(s->renderer, clear_bg) == MT_SUCCESS &&
         hits_in_bounds(s) && s->ui_clipped_count == 0;
  }

  /* Verify non-overlapping row controls & hover full-name tooltip. */
  MtRect sel_r = {0}, lock_r = {0}, vis_r = {0};
  if (ok) {
    ok = find_hit_rect(s, SELECT, leaf_idx, &sel_r) &&
         find_hit_rect(s, LOCK_NODE, leaf_idx, &lock_r) &&
         find_hit_rect(s, VISIBLE, leaf_idx, &vis_r) &&
         !rects_overlap(lock_r, vis_r) && lock_r.x >= sel_r.x &&
         vis_r.x + vis_r.width <= sel_r.x + sel_r.width;
  }
  if (ok) {
    s->mouse = (MtVec2){sel_r.x + 12.0f, sel_r.y + sel_r.height * 0.5f};
    ok = studio_draw(s) &&
         mt_renderer_present(s->renderer, clear_bg) == MT_SUCCESS &&
         hits_in_bounds(s) && s->ui_clipped_count == 0 &&
         SDL_strcmp(s->edit->outliner_hover_tooltip, kLongName) == 0 &&
         s->edit->outliner_hover_rect.width > 0.0f;
  }

  /* Positive search match + negative 0-match query + clear restore. */
  if (ok) {
    SDL_strlcpy(s->tree_filter, "Stage04_Final", sizeof(s->tree_filter));
    s->row = 0;
    ok = studio_draw(s) && hits_in_bounds(s) && s->ui_clipped_count == 0 &&
         find_hit_rect(s, SELECT, leaf_idx, NULL) &&
         find_hit_rect(s, TREE_SEARCH_CLEAR, 0, NULL);
  }
  if (ok) {
    SDL_strlcpy(s->tree_filter, "zzz_no_match_d174", sizeof(s->tree_filter));
    s->row = 0;
    ok = studio_draw(s) && hits_in_bounds(s) && s->ui_clipped_count == 0 &&
         !find_hit_rect(s, SELECT, leaf_idx, NULL) &&
         find_hit_rect(s, TREE_SEARCH_CLEAR, 0, NULL);
  }
  if (ok) {
    s->tree_filter[0] = '\0';
    s->active_layer_filter = -1;
    s->row = 0;
  }

  /* Restore scene and layout to keep subsequent theme_test steps untouched. */
  s->app.scene.count = orig_count;
  s->app.selected = saved_sel;
  s->mouse = saved_mouse;
  s->layout_custom = saved_custom;
  s->panel_left_w = saved_lw;
  s->panel_right_w = saved_rw;
  s->panel_bottom_h = saved_bh;
  studio_apply_layout(s);
  if (!studio_draw(s) ||
      mt_renderer_present(s->renderer, clear_bg) != MT_SUCCESS)
    return false;
  return ok;
}

static bool check_inspector_scope_ui_d175(Studio *s) {
  const MtColor clear_bg =
      studio_theme_color(studio_theme_current()->background, 1.0f);
  const size_t saved_sel = s->app.selected;
  const bool saved_custom = s->layout_custom;
  const float saved_lw = s->panel_left_w;
  const float saved_rw = s->panel_right_w;
  const float saved_bh = s->panel_bottom_h;
  const float saved_scroll = s->inspector_scroll;
  const bool saved_rule_col = s->inspector_collapsed[3];
  const int saved_rule_count = s->studio_rule_count;
  StudioRule saved_rules[STUDIO_RULES_MAX] = {0};
  if (saved_rule_count > 0)
    SDL_memcpy(saved_rules, s->studio_rules,
               (size_t)saved_rule_count * sizeof(saved_rules[0]));
  const size_t saved_node_count = s->app.scene.count;

  bool ok = saved_node_count >= 2U;
  if (ok) {
    s->inspector_collapsed[3] = false;
    s->inspector_scroll = 0.0f;
    studio_sel_clear(s);

    /* 1) No selection on populated scene -> Project / Scene Scope (no object
     *    controls, safe scope actions present, clipped=0). */
    s->app.selected = SIZE_MAX;
    ok =
        studio_draw(s) &&
        mt_renderer_present(s->renderer, clear_bg) == MT_SUCCESS &&
        hits_in_bounds(s) && s->ui_clipped_count == 0 &&
        s->edit->inspector_project_scope_drawn &&
        !s->edit->inspector_object_cards_drawn &&
        s->edit->inspector_scope_mode == STUDIO_INSPECTOR_SCOPE_PROJECT_SCENE &&
        s->edit->inspector_selected_count == 0 &&
        !studio_test_hit(s, RENAME, 0, NULL) &&
        !studio_test_hit(s, PROPERTY, 0, NULL) &&
        !studio_test_hit(s, PHYSICS_SHAPE, STUDIO_COLLIDER_BOX, NULL) &&
        !studio_test_hit(s, COMMAND, MT_ECMD_ADD_RULE, NULL) &&
        studio_test_hit(s, COMMAND, MT_ECMD_ADD_NODE, NULL) &&
        studio_test_hit(s, SYS_OPEN_PANEL, 0, NULL);
  }

  /* 2) Empty scene (0 objects, no selection) -> clean Project / Scene Scope. */
  if (ok) {
    s->app.scene.count = 0U;
    s->app.selected = SIZE_MAX;
    ok =
        studio_draw(s) &&
        mt_renderer_present(s->renderer, clear_bg) == MT_SUCCESS &&
        hits_in_bounds(s) && s->ui_clipped_count == 0 &&
        s->edit->inspector_project_scope_drawn &&
        s->edit->inspector_scope_mode == STUDIO_INSPECTOR_SCOPE_PROJECT_SCENE &&
        s->edit->inspector_selected_count == 0;
    s->app.scene.count = saved_node_count;
  }

  /* 3) Per-object rule filtering: Node 0 gets 2 rules, Node 1 gets 0 rules,
   *    plus 1 scene-wide rule (source_id=0). Selecting Node 1 must show 0! */
  if (ok) {
    const uint64_t id0 = s->app.scene.nodes[0].id;
    s->studio_rule_count = 3;
    s->studio_rules[0] = (StudioRule){.trigger = SR_TRIG_INPUT,
                                      .effect = SR_ACT_MOVE,
                                      .source_id = id0,
                                      .speed = 3.0f};
    s->studio_rules[1] = (StudioRule){.trigger = SR_TRIG_TIMER,
                                      .effect = SR_ACT_ADD_SCORE,
                                      .source_id = id0,
                                      .interval_ms = 250U};
    s->studio_rules[2] = (StudioRule){.trigger = SR_TRIG_TIMER,
                                      .effect = SR_ACT_SWITCH_SCENE,
                                      .source_id = 0U,
                                      .interval_ms = 500U,
                                      .payload = "restart"};
    s->app.selected = 0U;
    ok = studio_draw(s) &&
         mt_renderer_present(s->renderer, clear_bg) == MT_SUCCESS &&
         hits_in_bounds(s) && s->ui_clipped_count == 0 &&
         s->edit->inspector_object_cards_drawn &&
         !s->edit->inspector_project_scope_drawn &&
         s->edit->inspector_scope_mode == STUDIO_INSPECTOR_SCOPE_SINGLE &&
         s->edit->inspector_bound_rule_count == 2 &&
         s->edit->inspector_rendered_rule_rows == 2;
    if (ok) {
      s->app.selected = 1U;
      ok = studio_draw(s) &&
           mt_renderer_present(s->renderer, clear_bg) == MT_SUCCESS &&
           hits_in_bounds(s) && s->ui_clipped_count == 0 &&
           s->edit->inspector_scope_mode == STUDIO_INSPECTOR_SCOPE_SINGLE &&
           s->edit->inspector_bound_rule_count == 0 &&
           s->edit->inspector_rendered_rule_rows == 0;
    }
  }

  /* 4) Multi-selection (Node 0 + Node 1) + narrow min-width Inspector (204px).
   */
  if (ok) {
    s->layout_custom = true;
    s->panel_left_w = s->layout.hierarchy.width;
    s->panel_right_w = (float)STUDIO_RIGHT_MIN_W;
    s->panel_bottom_h = s->metrics.bottom_default_h;
    studio_apply_layout(s);

    s->app.selected = 0U;
    studio_sel_clear(s);
    studio_sel_toggle(s, s->app.scene.nodes[0].id);
    studio_sel_toggle(s, s->app.scene.nodes[1].id);
    ok = studio_draw(s) &&
         mt_renderer_present(s->renderer, clear_bg) == MT_SUCCESS &&
         hits_in_bounds(s) && s->ui_clipped_count == 0 &&
         s->edit->inspector_scope_mode == STUDIO_INSPECTOR_SCOPE_MULTI &&
         s->edit->inspector_selected_count == 2 &&
         studio_test_hit(s, ALIGN_NODES, 0, NULL);

    /* Also test min-width 204px in Project / Scene Scope (no selection). */
    if (ok) {
      studio_sel_clear(s);
      s->app.selected = SIZE_MAX;
      ok = studio_draw(s) &&
           mt_renderer_present(s->renderer, clear_bg) == MT_SUCCESS &&
           hits_in_bounds(s) && s->ui_clipped_count == 0 &&
           s->edit->inspector_project_scope_drawn;
    }
  }

  /* Restore all state cleanly. */
  studio_sel_clear(s);
  s->app.scene.count = saved_node_count;
  s->app.selected = saved_sel;
  s->studio_rule_count = saved_rule_count;
  if (saved_rule_count > 0)
    SDL_memcpy(s->studio_rules, saved_rules,
               (size_t)saved_rule_count * sizeof(saved_rules[0]));
  s->inspector_collapsed[3] = saved_rule_col;
  s->inspector_scroll = saved_scroll;
  s->layout_custom = saved_custom;
  s->panel_left_w = saved_lw;
  s->panel_right_w = saved_rw;
  s->panel_bottom_h = saved_bh;
  studio_apply_layout(s);
  if (!studio_draw(s) ||
      mt_renderer_present(s->renderer, clear_bg) != MT_SUCCESS)
    return false;
  return ok;
}

static bool check_drawer_tabs_and_assets_ui_d176(const Studio *s) {
  if (!s || !s->edit || !s->edit->assets_layout_drawn)
    return false;
  /* Verify all 5 bottom tabs in left-to-right visual order:
   * Assets | Rules | Animation | Systems | Console. */
  static const int kOrder[STUDIO_BOTTOM_TAB_COUNT] = {
      STUDIO_BOTTOM_TAB_ASSETS, STUDIO_BOTTOM_TAB_RULES,
      STUDIO_BOTTOM_TAB_ANIMATION, STUDIO_BOTTOM_TAB_SYSTEMS,
      STUDIO_BOTTOM_TAB_CONSOLE};
  MtRect tab_r[STUDIO_BOTTOM_TAB_COUNT] = {0};
  for (int i = 0; i < STUDIO_BOTTOM_TAB_COUNT; ++i) {
    if (!find_hit_rect(s, BOTTOM_TAB, kOrder[i], &tab_r[i]))
      return false;
    if (i > 0 && tab_r[i - 1].x + tab_r[i - 1].width > tab_r[i].x + 0.5f)
      return false;
  }
  /* Verify Assets tab separates Folder Tree, Type Filters, Search, and File
   * Grid with zero pairwise overlap. */
  const MtRect parts[4] = {
      s->edit->assets_folder_rect, s->edit->assets_type_filter_rect,
      s->edit->assets_search_rect, s->edit->assets_file_area_rect};
  for (int i = 0; i < 4; ++i) {
    if (parts[i].width <= 0.0f || parts[i].height <= 0.0f)
      return false;
    for (int j = i + 1; j < 4; ++j)
      if (rects_overlap(parts[i], parts[j]))
        return false;
  }
  /* Folder tree sits strictly to the left; Type Filters & Search sit strictly
   * above File Grid. */
  return (parts[0].x + parts[0].width <= parts[1].x + 0.5f) &&
         (parts[0].x + parts[0].width <= parts[3].x + 0.5f) &&
         (parts[1].x + parts[1].width <= parts[2].x + 0.5f) &&
         (parts[1].y + parts[1].height <= parts[3].y + 0.5f) &&
         (parts[2].y + parts[2].height <= parts[3].y + 0.5f);
}

static bool check_labels_and_zoom_d1711(Studio *s, bool compact,
                                        const char *shots_dir) {
  const MtColor clear_bg =
      studio_theme_color(studio_theme_current()->background, 1.0f);
  const bool saved_has_proj = s->has_project;
  const size_t saved_sel = s->app.selected;
  const float saved_scroll = s->inspector_scroll;
  const MtVec2 saved_mouse = s->mouse;
  const float saved_scale = s->ui_scale > 0.0f ? s->ui_scale : 1.0f;
  const int saved_ref_count = s->prefab_ref_count;
  StudioPrefabRef saved_ref0 = {0};
  const bool had_refs_buf =
      s->prefab_refs != NULL && s->prefab_refs_capacity > 0;
  if (had_refs_buf)
    saved_ref0 = s->prefab_refs[0];
  char saved_last_pf[MT_SCENE_ASSET_PATH_MAX];
  SDL_strlcpy(saved_last_pf, s->edit->last_prefab_path, sizeof(saved_last_pf));
  bool saved_col[6];
  for (int i = 0; i < 6; ++i)
    saved_col[i] = s->inspector_collapsed[i];

  bool ok = true;
  /* 1) Single zoom readout in toolbar/viewport capsule (no 1x/100% clash). */
  if (studio_test_hit(s, SHELL_SPEED, 0, NULL) ||
      studio_test_hit_disabled(s, SHELL_SPEED, 0, NULL) ||
      !studio_test_hit(s, CENTER, 1, NULL))
    ok = false;

  /* 2) Explicit Draw Order badge instead of cryptic "Z 1/1". */
  if (ok) {
    s->inspector_collapsed[0] = false;
    s->inspector_scroll = 0.0f;
    ok = studio_draw(s) &&
         mt_renderer_present(s->renderer, clear_bg) == MT_SUCCESS &&
         hits_in_bounds(s) && s->ui_clipped_count == 0 &&
         SDL_strncmp(s->edit->inspector_zorder_badge, "Z ", 2) != 0 &&
         SDL_strstr(s->edit->inspector_zorder_badge, "Order") != NULL;
  }

  /* 3) Clear Prefab labels + meaningful disabled states and hover tooltips. */
  if (ok) {
    s->has_project = true;
    s->inspector_collapsed[1] = true;
    s->inspector_collapsed[2] = true;
    s->inspector_collapsed[3] = false;
    s->inspector_scroll = 0.0f;
    s->edit->last_prefab_path[0] = '\0';
    s->prefab_ref_count = 0;
    ok = studio_draw(s) &&
         mt_renderer_present(s->renderer, clear_bg) == MT_SUCCESS &&
         hits_in_bounds(s) && s->ui_clipped_count == 0;

    MtRect save_r = {0}, place_r = {0}, sync_r = {0};
    ok = ok && find_hit_rect_ex(s, PREFAB_SAVE, 0, false, &save_r) &&
         find_hit_rect_ex(s, PREFAB_PLACE, 0, true, &place_r) &&
         find_hit_rect_ex(s, PREFAB_SYNC, 0, true, &sync_r) &&
         !studio_test_hit(s, PREFAB_PLACE, 0, NULL) &&
         !studio_test_hit(s, PREFAB_SYNC, 0, NULL) &&
         !rects_overlap(save_r, place_r) && !rects_overlap(place_r, sync_r) &&
         !rects_overlap(save_r, sync_r);

    /* Hover disabled Place Prefab & Sync Prefabs -> explicit reason tooltip. */
    if (ok) {
      s->mouse = (MtVec2){place_r.x + place_r.width * 0.5f,
                          place_r.y + place_r.height * 0.5f};
      ok = studio_draw(s) && SDL_strstr(s->edit->last_hover_tooltip,
                                        "save a Prefab first") != NULL;
    }
    if (ok) {
      s->mouse = (MtVec2){sync_r.x + sync_r.width * 0.5f,
                          sync_r.y + sync_r.height * 0.5f};
      ok = studio_draw(s) &&
           SDL_strstr(s->edit->last_hover_tooltip, "no linked Prefab") != NULL;
    }

    /* Capture real 100% screenshot with clear Draw Order & Prefab labels. */
    if (ok && shots_dir && shots_dir[0]) {
      s->mouse = (MtVec2){0.0f, 0.0f};
      char p100[1024];
      if (SDL_snprintf(p100, sizeof(p100), "%s/d1711-%s-100.png", shots_dir,
                       compact ? "compact" : "normal") < (int)sizeof(p100))
        ok = capture_studio_png(s, p100);
      else
        ok = false;
    }

    /* Enable Place Prefab and Sync Prefabs -> verify enabled transition. */
    if (ok) {
      SDL_strlcpy(s->edit->last_prefab_path, "prefabs/hero.mtprefab",
                  sizeof(s->edit->last_prefab_path));
      if (!s->prefab_refs) {
        s->prefab_refs = SDL_calloc(4U, sizeof(*s->prefab_refs));
        s->prefab_refs_capacity = s->prefab_refs ? 4 : 0;
      }
      if (s->prefab_refs && s->prefab_refs_capacity > 0) {
        s->prefab_refs[0] = (StudioPrefabRef){
            .node_id = s->app.scene.nodes[0].id, .override_mask = 0U};
        s->prefab_ref_count = 1;
      }
      ok = studio_draw(s) &&
           mt_renderer_present(s->renderer, clear_bg) == MT_SUCCESS &&
           hits_in_bounds(s) && s->ui_clipped_count == 0 &&
           studio_test_hit(s, PREFAB_SAVE, 0, NULL) &&
           studio_test_hit(s, PREFAB_PLACE, 0, NULL) &&
           studio_test_hit(s, PREFAB_SYNC, 0, NULL);
    }

    /* No selection (Project / Scene Scope): Save Prefab is disabled with clear
     * tooltip while Place/Sync remain enabled. */
    if (ok) {
      s->app.selected = SIZE_MAX;
      s->inspector_scroll = s->inspector_max_scroll;
      ok = studio_draw(s) && hits_in_bounds(s) && s->ui_clipped_count == 0;
      s->inspector_scroll = s->inspector_max_scroll;
      ok = ok && studio_draw(s) &&
           mt_renderer_present(s->renderer, clear_bg) == MT_SUCCESS &&
           hits_in_bounds(s) && s->ui_clipped_count == 0;
      MtRect dis_save = {0};
      ok = ok && find_hit_rect_ex(s, PREFAB_SAVE, 0, true, &dis_save) &&
           !studio_test_hit(s, PREFAB_SAVE, 0, NULL);
      if (ok) {
        s->mouse = (MtVec2){dis_save.x + dis_save.width * 0.5f,
                            dis_save.y + dis_save.height * 0.5f};
        ok = studio_draw(s) && SDL_strstr(s->edit->last_hover_tooltip,
                                          "select an object") != NULL;
      }
      s->app.selected = saved_sel;
      s->inspector_scroll = 0.0f;
    }

    /* 4) Real 200% scale (ui_scale = 2.0) draw + zero clipping + screenshot. */
    if (ok) {
      s->mouse = (MtVec2){0.0f, 0.0f};
      studio_set_ui_scale(s, 2.0f);
      ok = s->metrics.ui_scale == 2.0f && studio_draw(s) &&
           mt_renderer_present(s->renderer, clear_bg) == MT_SUCCESS &&
           hits_in_bounds(s) && s->ui_clipped_count == 0 &&
           SDL_strncmp(s->edit->inspector_zorder_badge, "Z ", 2) != 0 &&
           SDL_strstr(s->edit->inspector_zorder_badge, "Order") != NULL;
      ok = ok && studio_test_hit(s, PREFAB_SAVE, 0, nullptr) &&
           studio_test_hit(s, PREFAB_PLACE, 0, nullptr) &&
           studio_test_hit(s, PREFAB_SYNC, 0, nullptr);
      if (ok && shots_dir && shots_dir[0]) {
        char p200[1024];
        if (SDL_snprintf(p200, sizeof(p200), "%s/d1711-%s-200.png", shots_dir,
                         compact ? "compact" : "normal") < (int)sizeof(p200))
          ok = capture_studio_png(s, p200);
        else
          ok = false;
      }
      studio_set_ui_scale(s, saved_scale);
    }
  }

  /* Restore all temporary state cleanly. */
  s->has_project = saved_has_proj;
  s->app.selected = saved_sel;
  s->inspector_scroll = saved_scroll;
  s->mouse = saved_mouse;
  s->prefab_ref_count = saved_ref_count;
  if (had_refs_buf && s->prefab_refs)
    s->prefab_refs[0] = saved_ref0;
  SDL_strlcpy(s->edit->last_prefab_path, saved_last_pf,
              sizeof(s->edit->last_prefab_path));
  for (int i = 0; i < 6; ++i)
    s->inspector_collapsed[i] = saved_col[i];
  studio_set_ui_scale(s, saved_scale);
  if (!studio_draw(s) ||
      mt_renderer_present(s->renderer, clear_bg) != MT_SUCCESS)
    return false;
  return ok;
}

bool studio_check_theme(Studio *s, int step, bool compact,
                        const char *shots_dir) {
  const StudioTheme *th = studio_theme_current();
  if (!studio_theme_validate(th))
    return false;
  if (!hits_in_bounds(s) || s->ui_clipped_count > 0)
    return false;

  switch (step) {
  case 0: {
    /* 5 üst menü, 5 alt sekme (Assets/Rules/Animation/Systems/Console),
     * 3 Assets tür filtresi, ayrılmış klasör ağacı/arama/dosya alanı,
     * 4 Inspector kartı, tek yüzer kapsül ve sade Status Bar. */
    static const Action kMenuActs[1] = {SHELL_MENU};
    static const Action kBottomTabs[1] = {BOTTOM_TAB};
    static const Action kCatActs[1] = {FILTER};
    static const Action kCardActs[1] = {INSPECTOR_CARD};
    MtRect rename_r = {0}, dup_r = {0}, del_r = {0};
    const float tb_bot = s->layout.toolbar.y + s->layout.toolbar.height;
    if (fabsf(s->layout.viewport.y - tb_bot) > 1.0f ||
        !check_no_overlap_for(s, kMenuActs, 1, 5) ||
        !check_no_overlap_for(s, kBottomTabs, 1, STUDIO_BOTTOM_TAB_COUNT) ||
        !check_no_overlap_for(s, kCatActs, 1, 3) ||
        !check_no_overlap_for(s, kCardActs, 1, 4) ||
        !studio_test_hit(s, FOLDER_SELECT, -1, NULL) ||
        !check_drawer_tabs_and_assets_ui_d176(s) ||
        !find_hit_rect(s, RENAME, 0, &rename_r) ||
        !find_hit_rect(s, DUPLICATE_NODE, 0, &dup_r) ||
        !find_hit_rect(s, COMMAND, MT_ECMD_DELETE_NODE, &del_r) ||
        rects_overlap(rename_r, dup_r) || rects_overlap(dup_r, del_r) ||
        rects_overlap(rename_r, del_r) ||
        !studio_test_hit(s, INSPECTOR_ANIM_EDIT, 0, NULL) ||
        !studio_test_hit(s, COMMAND, MT_ECMD_ADD_RULE, NULL) ||
        !s->focus_visible ||
        !studio_test_hit(s, COMMAND, MT_ECMD_TOGGLE_PLAY, NULL) ||
        studio_test_hit(s, PREVIEW_PAUSE, 0, NULL) ||
        studio_test_hit(s, EXPORT_GAME, 0, NULL) ||
        studio_test_hit(s, COMMAND, MT_ECMD_EXPORT_MANIFEST, NULL) ||
        studio_test_hit(s, SHELL_PANEL, 11, NULL) ||
        studio_test_hit(s, SHELL_LOG, 0, NULL) ||
        studio_test_hit(s, SHELL_SPEED, 0, NULL) ||
        !studio_test_hit(s, CENTER, 1, NULL) ||
        !studio_test_hit(s, SHELL_GIZMO, 0, NULL) ||
        !studio_test_hit(s, GRID, 1, NULL) || !check_toolbar_groups_d174(s) ||
        !check_outliner_long_names_and_search_d174(s) ||
        !check_inspector_scope_ui_d175(s) ||
        !check_labels_and_zoom_d1711(s, compact, shots_dir))
      return false;
    return studio_test_click(s, SHELL_MENU, 1);
  }
  case 1:
    return s->shell_menu == 1 &&
           studio_test_hit(s, COMMAND, MT_ECMD_EXPORT_MANIFEST, NULL) &&
           studio_test_click(s, SHELL_MENU, 2);
  case 2:
    return s->shell_menu == 2 && studio_test_click(s, SHELL_MENU, 3);
  case 3:
    return s->shell_menu == 3 && studio_test_hit(s, SHELL_SPEED, 0, NULL) &&
           studio_test_click(s, SHELL_MENU, 4);
  case 4:
    return s->shell_menu == 4 &&
           studio_test_hit(s, COMMAND, MT_ECMD_EXPORT_MANIFEST, NULL) &&
           studio_test_click(s, SHELL_MENU, 5);
  case 5:
    return s->shell_menu == 5 && studio_test_click(s, SHELL_HELP, 2);
  case 6:
    if (s->shell_menu != 0 ||
        SDL_strstr(s->app.status, "Obsidian Dark") == NULL)
      return false;
    return studio_test_click(s, BOTTOM_TAB, 1);
  case 7:
    if (!s->show_log || !studio_test_hit(s, CONSOLE_VIEW, 0, NULL) ||
        !studio_test_hit(s, FILTER, 3, NULL))
      return false;
    return studio_test_click(s, FILTER, 3);
  case 8:
    if (!s->show_log || s->filter != 3)
      return false;
    return studio_test_click(s, BOTTOM_TAB, 0);
  case 9:
    if (s->show_log || s->filter != 0)
      return false;
    return studio_test_click(s, BOTTOM_TAB, STUDIO_BOTTOM_TAB_ANIMATION);
  case 10: {
    static const Action kAnimRow1[3] = {ANIM_ADD_PNG, ANIM_BIND_PNG,
                                        ANIM_NEXT_PNG};
    static const Action kAnimRow2[5] = {ANIM_ADD_ATLAS, ANIM_BIND_ATLAS,
                                        ANIM_NEXT_ATLAS, ANIM_NEXT_ATLAS_FRAME,
                                        ANIM_RELOAD_ATLAS};
    if (s->filter != 4 || s->edit->assets_layout_drawn ||
        studio_test_hit(s, FOLDER_SELECT, -1, NULL) ||
        !check_no_overlap_for(s, kAnimRow1, 3, 3) ||
        !check_no_overlap_for(s, kAnimRow2, 5, 5) ||
        !check_inspector_anim_counts(s))
      return false;
    return studio_test_click(s, BOTTOM_TAB, STUDIO_BOTTOM_TAB_SYSTEMS);
  }
  case 11:
    return s->filter == 5 && !s->edit->assets_layout_drawn &&
           !studio_test_hit(s, FOLDER_SELECT, -1, NULL) &&
           studio_test_click(s, FX_VIEW_MODE, 3);
  case 12: {
    static const Action kSysTabs[1] = {SYS_PAGE};
    if (s->filter != 5 || s->fx_subtab != 3 || s->ui_clipped_count != 0 ||
        !check_no_overlap_for(s, kSysTabs, 1, 8))
      return false;
    return studio_test_click(s, SYS_PAGE, 7);
  }
  case 13: {
    static const Action kVarBtns[9] = {
        VAR_DRAFT_TYPE, VAR_DRAFT_SCOPE, VAR_DRAFT_PERSIST,  VAR_ADD,
        VAR_VAL_DEC,    VAR_VAL_INC,     VAR_TOGGLE_PERSIST, VAR_CHANGE_SCOPE,
        VAR_DELETE};
    if (s->sys_page != 7 || !s->edit->vars_panel_drawn ||
        s->ui_clipped_count != 0 || !check_no_overlap_for(s, kVarBtns, 9, 9))
      return false;
    const size_t before_vars = s->var_store.count;
    if (!studio_test_click(s, VAR_DRAFT_PERSIST, 0) ||
        !studio_test_click(s, VAR_ADD, 0) ||
        !studio_test_click(s, VAR_VAL_INC, 0))
      return false;
    (void)before_vars;
    return studio_test_click(s, SYS_PAGE, 1);
  }
  case 14: {
    static const Action kHudBtns[8] = {
        SYS_UI_PREVIEW, SYS_UI_ADD,   SYS_UI_SELECT,   SYS_UI_ANCHOR,
        HUD_BIND_KIND,  HUD_BIND_VAR, HUD_BIND_FORMAT, HUD_BIND_REMOVE};
    if (s->sys_page != 1 || !s->edit->hud_panel_drawn ||
        s->ui_clipped_count != 0 || s->var_store.count < 2U ||
        !check_no_overlap_for(s, kHudBtns, 8, 8))
      return false;
    return studio_test_click(s, SYS_UI_ADD, 0) &&
           studio_test_click(s, SYS_UI_SELECT, 0) &&
           studio_test_click(s, HUD_BIND_KIND, 0) &&
           studio_test_click(s, HUD_BIND_VAR, 0);
  }
  case 15: {
    if (s->sys_page != 1 || !s->edit->hud_panel_drawn ||
        s->ui_clipped_count != 0 || s->edit->hud_broken_diag_count != 0 ||
        SDL_strstr(s->edit->hud_live_preview_text, "Bar:") == NULL ||
        s->game_ui.bindings.count == 0U)
      return false;
    /* Break the last HUD binding (missing var ID) to test non-color diagnostic
     * banner + Fix Bind flow on both normal (1360x824) and compact (960x660).
     */
    MtHudBinding broken =
        s->game_ui.bindings.items[s->game_ui.bindings.count - 1U];
    broken.var_id = 9999U;
    SDL_strlcpy(broken.var_name, "deleted_hp", sizeof(broken.var_name));
    return mt_hud_bank_set(&s->game_ui.bindings, &broken) == MT_SUCCESS;
  }
  case 16:
    if (s->sys_page != 1 || !s->edit->hud_panel_drawn ||
        s->ui_clipped_count != 0 || !s->non_color_error_drawn ||
        s->edit->hud_broken_diag_count < 1 ||
        SDL_strstr(s->edit->hud_live_preview_text, "[!] Broken HUD bind") ==
            NULL ||
        !studio_test_hit(s, HUD_BIND_REPAIR, 0, NULL))
      return false;
    return studio_test_click(s, HUD_BIND_REPAIR, 0);
  case 17:
    if (s->sys_page != 1 || !s->edit->hud_panel_drawn ||
        s->ui_clipped_count != 0 || s->edit->hud_broken_diag_count != 0)
      return false;
    return studio_test_click(s, BOTTOM_TAB, STUDIO_BOTTOM_TAB_RULES);
  case 18: {
    static const Action kRuleBtns[7] = {RULE_ADD_MOVE,
                                        RULE_ADD_COLLIDE_AUDIO,
                                        RULE_ADD_COLLIDE_SCORE,
                                        RULE_ADD_TIMER_SCENE,
                                        RULE_CLEAR,
                                        RULE_UNDO,
                                        RULE_TRACE_TOGGLE};
    if (s->filter != 6 || s->edit->assets_layout_drawn ||
        studio_test_hit(s, FOLDER_SELECT, -1, NULL) ||
        !check_no_overlap_for(s, kRuleBtns, 7, 7))
      return false;
    return studio_test_key(SDLK_F7);
  }
  case 19:
    if (!s->show_log || s->hide_bottom)
      return false;
    return studio_test_key(SDLK_F7) && studio_test_key(SDLK_F2);
  case 20:
    if (s->show_log || !s->editing || s->edit_field != -1)
      return false;
    return studio_test_key(SDLK_ESCAPE) &&
           studio_test_click(s, COMMAND, MT_ECMD_TOGGLE_PLAY);
  case 21:
    if (!s->app.playing || !studio_test_hit(s, PREVIEW_PAUSE, 0, NULL) ||
        !studio_test_hit(s, PREVIEW_STEP, 0, NULL))
      return false;
    return studio_test_click(s, PREVIEW_PAUSE, 0);
  case 22:
    if (!s->app.playing || s->app.preview.mode != MT_PREVIEW_PAUSED ||
        !check_metrics_and_scales_d173(s, compact))
      return false;
    printf("THEME_TEST_OK compact=%d size=%ux%u menus=5 bottom_tabs=5 cats=3 "
           "clipped=%d tokens_ok=1 metrics_d173=1 draw_hit_parity=1 "
           "toolbar_groups_d174=1 outliner_narrow_d174=1 "
           "inspector_scope_d175=1 drawer_tabs_d176=1 vars_hud_d178=1 "
           "labels_d1711=1\n",
           compact ? 1 : 0, s->app.width, s->app.height, s->ui_clipped_count);
    fflush(stdout);
    return true;
  default:
    return false;
  }
}

bool studio_check_drawer(Studio *s, int step, bool compact, char **args) {
  static int grid_rows_seen = 0;
  static int chars_idx = -1;
  static int assets_idx = -1;
  if (!studio_theme_validate(studio_theme_current()) || !hits_in_bounds(s) ||
      s->ui_clipped_count > 0)
    return false;

  switch (step) {
  case 0: {
    grid_rows_seen = 0;
    chars_idx = -1;
    assets_idx = -1;
    if (!studio_new_project(s, args[0], "DrawerTest"))
      return false;
    char d1[1280], d2[1280], d3[1280], f1[1280], f2[1280], f3[1280];
    if (SDL_snprintf(d1, sizeof(d1), "%s/assets/chars", args[0]) >=
            (int)sizeof(d1) ||
        SDL_snprintf(d2, sizeof(d2), "%s/assets/props", args[0]) >=
            (int)sizeof(d2) ||
        SDL_snprintf(d3, sizeof(d3), "%s/assets/audio", args[0]) >=
            (int)sizeof(d3) ||
        SDL_snprintf(f1, sizeof(f1), "%s/hero.png", d1) >= (int)sizeof(f1) ||
        SDL_snprintf(f2, sizeof(f2), "%s/crate_alt.png", d2) >=
            (int)sizeof(f2) ||
        SDL_snprintf(f3, sizeof(f3), "%s/tone.wav", d3) >= (int)sizeof(f3))
      return false;
    if (!SDL_CreateDirectory(d1) || !SDL_CreateDirectory(d2) ||
        !SDL_CreateDirectory(d3) || !SDL_CopyFile(args[1], f1) ||
        !SDL_CopyFile(args[1], f2) || !SDL_CopyFile(args[2], f3))
      return false;
    studio_reload_assets(s);
    return studio_test_key(SDLK_N);
  }
  case 1: {
    /* Çok satırlı kart gridini ve ayrılmış klasör ağacını doğrula, ekran
     * görüntüsü al. */
    assets_idx = find_folder_index(s, "assets");
    chars_idx = find_folder_index(s, "assets/chars");
    if (s->app.scene.count != 1 || assets_idx < 0 || chars_idx < 0 ||
        !s->edit->folders[assets_idx].has_children ||
        !check_drawer_tabs_and_assets_ui_d176(s))
      return false;
    float row_ys[8] = {0};
    int row_n = 0;
    int card_n = 0;
    for (int i = 0; i < s->hit_count; ++i) {
      if (s->edit->hits[i].action != ASSET)
        continue;
      ++card_n;
      const float ry = s->edit->hits[i].area.y;
      bool seen = false;
      for (int k = 0; k < row_n; ++k)
        if (fabsf(row_ys[k] - ry) < 2.0f)
          seen = true;
      if (!seen && row_n < 8)
        row_ys[row_n++] = ry;
    }
    grid_rows_seen = row_n;
    if (card_n < 6 || row_n < 2)
      return false;
    if (!capture_studio_png(s, args[3]))
      return false;
    /* If the folder tree overflows, scroll down one row; otherwise the
     * dedicated Folder Tree pane already shows assets/chars directly. */
    if (studio_test_hit(s, FOLDER_SCROLL, 1, NULL))
      return studio_test_click(s, FOLDER_SCROLL, 1);
    return studio_test_hit(s, FOLDER_SELECT, chars_idx, NULL);
  }
  case 2:
    return studio_test_click(s, FOLDER_SELECT, chars_idx);
  case 3: {
    if (SDL_strcmp(s->asset_folder, "assets/chars") != 0)
      return false;
    /* Klasör filtresi yalnız assets/chars/hero.png kartını bırakmalı. */
    int cards = 0;
    bool has_hero = false;
    for (int i = 0; i < s->hit_count; ++i) {
      if (s->edit->hits[i].action == ASSET) {
        ++cards;
        if (SDL_strcmp(s->media[s->edit->hits[i].index].path,
                       "assets/chars/hero.png") == 0)
          has_hero = true;
      }
    }
    if (cards != 1 || !has_hero)
      return false;
    /* assets klasörünü daralt -> alt klasör chars gizlenmeli. */
    return studio_test_click(s, FOLDER_TOGGLE, assets_idx);
  }
  case 4:
    if (!s->edit->folders[assets_idx].collapsed ||
        studio_test_hit(s, FOLDER_SELECT, chars_idx, NULL))
      return false;
    return studio_test_click(s, FOLDER_TOGGLE, assets_idx);
  case 5:
    if (s->edit->folders[assets_idx].collapsed)
      return false;
    return studio_test_click(s, FOLDER_SELECT, -1);
  case 6:
    if (s->asset_folder[0] != '\0')
      return false;
    /* Kategori filtresi: Audio -> yalnız tone.wav. */
    return studio_test_click(s, FILTER, 2);
  case 7: {
    if (s->filter != 2)
      return false;
    int cards = 0;
    bool has_wav = false;
    for (int i = 0; i < s->hit_count; ++i) {
      if (s->edit->hits[i].action == ASSET) {
        ++cards;
        if (s->media[s->edit->hits[i].index].audio)
          has_wav = true;
      }
    }
    if (cards != 1 || !has_wav)
      return false;
    /* Kategori filtresi: Sprites. */
    return studio_test_click(s, FILTER, 1);
  }
  case 8: {
    if (s->filter != 1)
      return false;
    for (int i = 0; i < s->hit_count; ++i)
      if (s->edit->hits[i].action == ASSET &&
          s->media[s->edit->hits[i].index].audio)
        return false;
    return studio_test_edit(s, ASSET_SEARCH, 0, "hero");
  }
  case 9: {
    if (SDL_strcmp(s->asset_filter, "hero") != 0)
      return false;
    MtVec2 card_pt = {0};
    int hero_idx = -1;
    int cards = 0;
    for (int i = 0; i < s->hit_count; ++i) {
      if (s->edit->hits[i].action == ASSET) {
        ++cards;
        hero_idx = s->edit->hits[i].index;
      }
    }
    if (cards != 1 || hero_idx < 0 ||
        SDL_strcmp(s->media[hero_idx].path, "assets/chars/hero.png") != 0 ||
        !studio_test_hit(s, ASSET, hero_idx, &card_pt))
      return false;
    const float d = SDL_GetWindowPixelDensity(s->window);
    const MtRect vp = s->layout.viewport;
    const MtVec2 drop_pt = {(vp.x + vp.width * 0.5f) / d,
                            (vp.y + vp.height * 0.5f) / d};
    return studio_test_drag(card_pt, drop_pt, SDL_BUTTON_LEFT);
  }
  case 10:
    if (s->app.scene.count != 2 ||
        SDL_strcmp(s->app.scene.nodes[1].asset, "assets/chars/hero.png") != 0)
      return false;
    return studio_test_click(s, ASSET_SEARCH_CLEAR, 0) &&
           studio_test_click(s, BOTTOM_TAB, STUDIO_BOTTOM_TAB_ANIMATION);
  case 11: {
    static const Action kAllAnim[8] = {
        ANIM_ADD_PNG,          ANIM_BIND_PNG,    ANIM_NEXT_PNG,
        ANIM_ADD_ATLAS,        ANIM_BIND_ATLAS,  ANIM_NEXT_ATLAS,
        ANIM_NEXT_ATLAS_FRAME, ANIM_RELOAD_ATLAS};
    if (s->filter != 4 || !check_no_overlap_for(s, kAllAnim, 8, 8))
      return false;
    return studio_test_click(s, ANIM_ADD_PNG, 0);
  }
  case 12: {
    const StudioAnimClip *clip =
        studio_anim_bank_find_const(&s->anim_bank, s->app.scene.nodes[1].id);
    if (!clip || clip->count != 1)
      return false;
    if (!capture_studio_png(s, args[4]))
      return false;
    return studio_test_click(s, BOTTOM_TAB, 1);
  }
  case 13:
    if (!s->show_log || !studio_test_hit(s, CONSOLE_VIEW, 0, NULL) ||
        !studio_test_hit(s, FILTER, 3, NULL))
      return false;
    if (!capture_studio_png(s, args[5]))
      return false;
    return studio_test_click(s, FILTER, 3);
  case 14:
    if (!s->show_log || s->filter != 3)
      return false;
    printf("DRAWER_TEST_OK compact=%d size=%ux%u folders=%d grid_rows=%d "
           "drag_added=1 anim_btns=8 console_ok=1 clipped=%d\n",
           compact ? 1 : 0, s->app.width, s->app.height, s->edit->folder_count,
           grid_rows_seen, s->ui_clipped_count);
    fflush(stdout);
    return true;
  default:
    return false;
  }
}
