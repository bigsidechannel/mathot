#include "drawer_layout.h"
#include "editor_internal.h"
#include "panels.h"
#include "pixel_snap.h"
#include "widgets.h"
#include <math.h>

static bool zoom_capsule_visible(const Studio *s) {
  return !s->app.playing && !s->script_open &&
         s->layout.viewport.width >= STUDIO_VIEWPORT_MIN_W &&
         s->layout.viewport.height >= 40.0f;
}

static void viewport(Studio *s, MtEditorScene *scene) {
  const StudioTheme *th = studio_theme_current();
  MtEditorApp *a = &s->app;
  MtRect v = s->layout.viewport;
  studio_render_world(s, scene, v, true);
  if (!a->playing)
    studio_camera_bounds_draw(s);
  if (!a->playing && s->box_selecting) {
    const float x0 = fmaxf(v.x, fminf(s->box_start.x, s->mouse.x));
    const float y0 = fmaxf(v.y, fminf(s->box_start.y, s->mouse.y));
    const float x1 = fminf(v.x + v.width, fmaxf(s->box_start.x, s->mouse.x));
    const float y1 = fminf(v.y + v.height, fmaxf(s->box_start.y, s->mouse.y));
    if (x1 > x0 && y1 > y0) {
      studio_ui_box_alpha(s, studio_ui_area(x0, y0, x1 - x0, y1 - y0),
                          th->focus, 0.14f);
      const MtVec2 bp[4] = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
      for (int i = 0; i < 4; ++i)
        studio_ui_stroke(s, bp[i], bp[(i + 1) % 4], 2.0f, th->focus);
    }
  }
  studio_colliders_draw(s, scene);
  if (!a->playing && !s->hide_gizmo)
    studio_gizmo_draw(s, scene);
  if (s->show_perf_hud && v.width >= 260.0f && v.height >= 104.0f) {
    const float ms = fmaxf(0.1f, s->perf_frame_ms);
    const float fps = fminf(999.0f, 1000.0f / ms);
    const StudioProfStats pst = studio_debug_compute_stats(&s->live_debugger);
    char line1[64], line2[64];
    if (pst.sample_count > 0)
      SDL_snprintf(line1, sizeof(line1), "%.1fms · p50 %.1f · p95 %.1f",
                   (double)ms, (double)pst.p50_ms, (double)pst.p95_ms);
    else
      SDL_snprintf(line1, sizeof(line1), "%.1f ms · %.0f FPS", (double)ms,
                   (double)fps);
    if (pst.sample_count > 0 && pst.draw_budget > 0U)
      SDL_snprintf(line2, sizeof(line2), "Draws:%u/%u%s Mem:%uKB Obj:%zu",
                   (unsigned)pst.avg_draws, (unsigned)pst.draw_budget,
                   pst.over_budget ? "!" : "", (unsigned)pst.last_mem_kb,
                   scene->count);
    else if (pst.sample_count > 0)
      SDL_snprintf(line2, sizeof(line2), "Draws:%u  Mem:%uKB  Obj:%zu",
                   (unsigned)pst.avg_draws, (unsigned)pst.last_mem_kb,
                   scene->count);
    else
      SDL_snprintf(line2, sizeof(line2), "Obj:%zu  Pt:%d  UI:%d  Rules:%d",
                   scene->count, s->particle_bank.active_count,
                   s->game_ui.count, s->studio_rule_count);
    const MtRect pr =
        studio_ui_area(v.x + v.width - 252.0f, v.y + 44.0f, 240.0f, 44.0f);
    studio_ui_rounded_framed_alpha(s, pr, th->radius_card, th->panel,
                                   th->border, th->overlay_alpha);
    studio_ui_left_accent_bar(s, pr, pst.over_budget ? th->stop : th->focus);
    studio_ui_label_numeric(s, pr.x + pr.width - 10.0f, pr.y + 14.0f, 1,
                            th->text_primary, line1, 216.0f);
    studio_ui_label(s, pr.x + 12.0f, pr.y + 32.0f, 0, th->text_secondary, line2,
                    218.0f);
    s->perf_hud_drawn = true;
  }
  if (s->rule_trace_enabled && v.width >= 260.0f && v.height >= 90.0f) {
    const int show = s->rule_trace_count > 4 ? 4 : s->rule_trace_count;
    const int lines = show > 0 ? show : 1;
    float top_y = v.y + 12.0f;
    if (!a->playing)
      top_y = v.y + 44.0f;
    if (s->perf_hud_drawn && v.width < 540.0f)
      top_y = fmaxf(top_y, v.y + 94.0f);
    const MtRect tr = studio_ui_area(v.x + 12.0f, top_y, 268.0f,
                                     28.0f + (float)lines * 16.0f);
    studio_ui_rounded_framed_alpha(s, tr, th->radius_card, th->panel,
                                   th->border, th->overlay_alpha);
    studio_ui_left_accent_bar(s, tr, th->focus);
    char hdr[48];
    SDL_snprintf(hdr, sizeof(hdr), "Rule Trace · %d", s->rule_trace_total);
    studio_ui_label(s, tr.x + 12.0f, tr.y + 14.0f, 1, th->text_primary, hdr,
                    244.0f);
    if (show == 0) {
      studio_ui_label(s, tr.x + 12.0f, tr.y + 32.0f, 0, th->text_secondary,
                      "Press Play or Step to trace rules", 244.0f);
    } else {
      const int start = s->rule_trace_count - show;
      for (int k = 0; k < show; ++k) {
        char row[80];
        SDL_snprintf(row, sizeof(row), "s%llu %s",
                     (unsigned long long)s->rule_trace[start + k].step,
                     s->rule_trace[start + k].text);
        studio_ui_label(s, tr.x + 12.0f, tr.y + 32.0f + (float)k * 16.0f, 0,
                        th->text_primary, row, 244.0f);
      }
    }
    s->rule_trace_drawn = true;
  }
  if (zoom_capsule_visible(s)) {
    /* Single-row viewport capsule with a single zoom readout (no 1x/100%
     * ambiguity; camera pan speed lives under the View menu). */
    const bool select = a->tool == MT_ETOOL_SELECT;
    const float width = select ? 232.0f : 132.0f;
    const float x = floorf(v.x + (v.width - width) / 2.0f);
    const float y = v.y + 8.0f;
    studio_ui_rounded_framed_alpha(s, studio_ui_area(x, y, width, 32.0f),
                                   th->radius_card, th->panel, th->border,
                                   th->overlay_alpha);
    if (select) {
      for (int mode = 0; mode < 3; ++mode)
        studio_ui_ghost_button(s,
                               studio_ui_area(x + 4.0f + 30.0f * (float)mode,
                                              y + 3.0f, 28.0f, 26.0f),
                               GIZMO_MODE, mode, -1, NULL,
                               (int)s->gizmo_mode == mode);
      studio_ui_box(s, studio_ui_area(x + 97.0f, y + 7.0f, 1.0f, 18.0f),
                    th->border);
    }
    const float ox = x + (select ? 104.0f : 4.0f);
    char zoom[32];
    SDL_snprintf(zoom, sizeof(zoom), "%d%%",
                 (int)roundf(s->app.camera.zoom / s->home_zoom * 100.0f));
    studio_ui_ghost_button(s, studio_ui_area(ox, y + 3.0f, 58.0f, 26.0f),
                           CENTER, 1, -1, zoom, false);
    studio_ui_box(s, studio_ui_area(ox + 61.0f, y + 7.0f, 1.0f, 18.0f),
                  th->border);
    studio_ui_ghost_button(s,
                           studio_ui_area(ox + 66.0f, y + 3.0f, 28.0f, 26.0f),
                           SHELL_GIZMO, 0, 12, NULL, !s->hide_gizmo);
    studio_ui_ghost_button(s,
                           studio_ui_area(ox + 98.0f, y + 3.0f, 28.0f, 26.0f),
                           GRID, 1, 3, NULL, s->grid);
  }
}

/** Draw the metrics-driven top toolbar split into clear visual action groups.
 */
static void toolbar_divider(Studio *s, float x) {
  const StudioTheme *th = studio_theme_current();
  const float tb_h = s->layout.toolbar.height;
  const float div_h = fmaxf(14.0f, tb_h - 20.0f);
  const float div_y = floorf((tb_h - div_h) * 0.5f);
  studio_ui_box(s, studio_ui_area(floorf(x), div_y, 1.0f, div_h),
                th->separator);
}

static void top(Studio *s) {
  const StudioTheme *th = studio_theme_current();
  const StudioMetrics *m = studio_metrics_current(s);
  const MtEditorLayout l = s->layout;
  const float tw = l.toolbar.width;
  const float tb_h = l.toolbar.height;
  const float mid_y = floorf(tb_h * 0.5f);
  const float btn_h = fminf(tb_h - 12.0f, m->control_h);
  const float btn_y = floorf((tb_h - btn_h) * 0.5f);
  const bool tight_scaled = tw < 1060.0f && m->ui_scale > 1.25f;
  const float max_icon_btn =
      tight_scaled ? 28.0f : (tw < 1420.0f ? 34.0f : 44.0f);
  const float icon_btn_w = fminf(max_icon_btn, fmaxf(28.0f, btn_h));
  const float gap = 2.0f;
  const float grp_pad = tight_scaled ? 3.0f : 6.0f;
  const float item_gap = tight_scaled ? 3.0f : fminf(m->space_xs, 8.0f);
  const float right_margin = tight_scaled ? 6.0f : fminf(m->space_sm, 12.0f);

  studio_ui_box(s, l.toolbar, th->panel);
  studio_ui_box(s, studio_ui_area(0.0f, tb_h - 1.0f, tw, 1.0f), th->separator);

  /* Group 0: Brand mark + Shell Menus (File / Edit / View / Tools / Help). */
  const float mark_y0 = mid_y + 7.0f;
  const float mark_y1 = mid_y - 7.0f;
  const MtVec2 mark[] = {{10.0f, mark_y0},
                         {14.0f, mark_y1},
                         {19.0f, mid_y + 2.0f},
                         {24.0f, mark_y1},
                         {28.0f, mark_y0}};
  for (int i = 0; i < 4; ++i)
    studio_ui_stroke(s, mark[i], mark[i + 1], 2.5f, th->focus);

  static const char *const kMenus[5] = {"File", "Edit", "View", "Tools",
                                        "Help"};
  float cur_x = 34.0f;
  for (int i = 0; i < 5; ++i) {
    const float label_w = studio_ui_text_width(s, 1, kMenus[i]);
    const float mw = fmaxf(38.0f, floorf(label_w + 14.0f));
    s->edit->menu_x[i] = cur_x;
    s->edit->menu_w[i] = mw;
    const MtRect mr =
        studio_metric_snap_rect((MtRect){cur_x, btn_y, mw, btn_h});
    const bool open = s->shell_menu == i + 1;
    const bool hov = studio_ui_hot(s, mr, SHELL_MENU, i + 1);
    if (open)
      studio_ui_rounded_box_alpha(s, mr, m->radius_control, th->surface, 1.0f);
    else if (hov)
      studio_ui_rounded_box_alpha(s, mr, m->radius_control, th->hover, 1.0f);
    const float tw_m = studio_ui_text_width(s, open ? 1 : 0, kMenus[i]);
    studio_ui_label_ui(s, floorf(mr.x + (mr.width - tw_m) * 0.5f), mid_y,
                       open ? 1 : 0,
                       open || hov ? th->text_primary : th->text_secondary,
                       kMenus[i], mr.width - 8.0f);
    cur_x += mw + gap;
  }

  /* Group 1: File / Project action (Save). */
  cur_x += grp_pad - gap;
  toolbar_divider(s, cur_x);
  cur_x += grp_pad + 1.0f;
  studio_ui_ghost_button(s, studio_ui_area(cur_x, btn_y, icon_btn_w, btn_h),
                         COMMAND, MT_ECMD_SAVE_SCENE, 5, NULL, false);
  cur_x += icon_btn_w + grp_pad;

  /* Group 2: Edit actions (Undo, Redo, Add Object). */
  toolbar_divider(s, cur_x);
  cur_x += grp_pad + 1.0f;
  studio_ui_ghost_button(s, studio_ui_area(cur_x, btn_y, icon_btn_w, btn_h),
                         COMMAND, MT_ECMD_UNDO, 1, NULL, false);
  cur_x += icon_btn_w + gap;
  studio_ui_ghost_button(s, studio_ui_area(cur_x, btn_y, icon_btn_w, btn_h),
                         COMMAND, MT_ECMD_REDO, 2, NULL, false);
  cur_x += icon_btn_w + item_gap;
  const float obj_icon_w = fminf(fmaxf(8.0f, btn_h - 4.0f), m->icon_md);
  const float obj_w = fmaxf(72.0f, floorf(obj_icon_w + 6.0f +
                                          studio_ui_text_width(s, 1, "Object") +
                                          (tight_scaled ? 10.0f : 14.0f)));
  studio_ui_ghost_button(s, studio_ui_area(cur_x, btn_y, obj_w, btn_h), COMMAND,
                         MT_ECMD_ADD_NODE, 0, "Object", false);
  cur_x += obj_w + grp_pad;

  /* Group 3: Viewport Tools (Select, Tile Brush, Collision Brush). */
  toolbar_divider(s, cur_x);
  cur_x += grp_pad + 1.0f;
  const float tools_w = icon_btn_w * 3.0f + gap * 2.0f + 6.0f;
  const MtRect tools_pill = studio_metric_snap_rect(
      (MtRect){cur_x, btn_y - 2.0f, tools_w, btn_h + 4.0f});
  studio_ui_rounded_framed(s, tools_pill, m->radius_control, th->background,
                           th->border);
  for (int i = 0; i < 3; ++i) {
    studio_ui_ghost_button(
        s,
        studio_ui_area(tools_pill.x + 3.0f + (float)i * (icon_btn_w + gap),
                       btn_y, icon_btn_w, btn_h),
        TOOL, i, i + 9, NULL, s->app.tool == (MtEditorTool)i);
  }
  cur_x = tools_pill.x + tools_pill.width + grp_pad;

  /* Group 4: Transport (Play, Pause, Stop, [Step]). */
  const bool playing = s->app.playing;
  const bool paused = playing && s->app.preview.mode == MT_PREVIEW_PAUSED;
  const float play_w = tight_scaled ? 30.0f : 34.0f;
  const float pause_w = tight_scaled ? 28.0f : 32.0f;
  const float stop_w = tight_scaled ? 30.0f : 34.0f;
  const float step_w = 50.0f;
  const float t_gap = tight_scaled ? 3.0f : 4.0f;
  const float core_w = play_w + t_gap + pause_w + t_gap + stop_w;
  const float transport_inner_w = playing ? (core_w + t_gap + step_w) : core_w;
  const float pill_pad = 3.0f;
  const float transport_w = transport_inner_w + pill_pad * 2.0f;

  /* Group 5 (right-aligned): View / Grid toggles (Grid, Snap, Backdrop). */
  const float snap_w =
      fmaxf(48.0f, floorf(studio_ui_text_width(s, 1, "Snap") + 14.0f));
  const float right_edge = tw - right_margin;
  const float backdrop_x = right_edge - icon_btn_w;
  const float snap_x = backdrop_x - item_gap - snap_w;
  const float grid_x = snap_x - item_gap - icon_btn_w;
  const float view_div_x = grid_x - grp_pad - 1.0f;

  const float tx_min = cur_x + grp_pad + 1.0f;
  const float tx_max = fmaxf(tx_min, view_div_x - grp_pad - transport_w);
  const float tx =
      fminf(tx_max, fmaxf(tx_min, floorf((tw - transport_w) * 0.5f)));
  toolbar_divider(s, tx - grp_pad - 1.0f);

  const MtRect trans_pill = studio_metric_snap_rect(
      (MtRect){tx, btn_y - 2.0f, transport_w, btn_h + 4.0f});
  studio_ui_rounded_framed(s, trans_pill, m->radius_control, th->background,
                           playing ? th->play : th->border);
  const float tb_x = trans_pill.x + pill_pad;
  if (!playing) {
    studio_ui_ui_button(s, studio_ui_area(tb_x, btn_y, play_w, btn_h), COMMAND,
                        MT_ECMD_TOGGLE_PLAY, 4, NULL, false, false, BTN_PLAY);
    studio_ui_ui_button(
        s, studio_ui_area(tb_x + play_w + t_gap, btn_y, pause_w, btn_h),
        PREVIEW_PAUSE, 0, 20, NULL, false, true, BTN_PAUSE);
    studio_ui_ui_button(s,
                        studio_ui_area(tb_x + play_w + pause_w + t_gap * 2.0f,
                                       btn_y, stop_w, btn_h),
                        COMMAND, MT_ECMD_TOGGLE_PLAY, 18, NULL, false, true,
                        BTN_STOP);
  } else {
    if (paused) {
      studio_ui_ui_button(s, studio_ui_area(tb_x, btn_y, play_w, btn_h),
                          PREVIEW_PAUSE, 0, 4, NULL, false, false, BTN_PLAY);
    } else {
      studio_ui_rounded_framed(s, studio_ui_area(tb_x, btn_y, play_w, btn_h),
                               m->radius_control, th->play_tint, th->play);
      studio_ui_icon_md(s, 4, tb_x + (play_w - m->icon_md) * 0.5f,
                        btn_y + (btn_h - m->icon_md) * 0.5f, th->play);
    }
    studio_ui_ui_button(
        s, studio_ui_area(tb_x + play_w + t_gap, btn_y, pause_w, btn_h),
        PREVIEW_PAUSE, 0, 20, NULL, paused, false, BTN_PAUSE);
    studio_ui_ui_button(s,
                        studio_ui_area(tb_x + play_w + pause_w + t_gap * 2.0f,
                                       btn_y, stop_w, btn_h),
                        COMMAND, MT_ECMD_TOGGLE_PLAY, 18, NULL, true, false,
                        BTN_STOP);
    studio_ui_ui_button(
        s, studio_ui_area(tb_x + core_w + t_gap, btn_y, step_w, btn_h),
        PREVIEW_STEP, 0, -1, "Step", false, false, BTN_DEFAULT);
  }
  const float trans_div_x = trans_pill.x + trans_pill.width + grp_pad;
  toolbar_divider(s, trans_div_x);

  /* Render View / Grid Group on the right. */
  toolbar_divider(s, view_div_x);
  studio_ui_ghost_button(s, studio_ui_area(grid_x, btn_y, icon_btn_w, btn_h),
                         GRID, 0, 3, NULL, s->grid);
  studio_ui_ghost_button(s, studio_ui_area(snap_x, btn_y, snap_w, btn_h),
                         COMMAND, MT_ECMD_TOGGLE_SNAP, -1, "Snap",
                         s->app.grid_snap);
  studio_ui_ghost_button(s,
                         studio_ui_area(backdrop_x, btn_y, icon_btn_w, btn_h),
                         BACKDROP, 0, 13, NULL, s->sky);

  /* Scene context between Transport and View/Grid groups. */
  char title_buf[160];
  const char *scene_base = SDL_strrchr(s->scene_path, '/');
  scene_base = scene_base ? scene_base + 1 : s->scene_path;
  char scene_short[64] = "";
  if (s->has_project && scene_base[0]) {
    SDL_strlcpy(scene_short, scene_base, sizeof(scene_short));
    char *dot = SDL_strstr(scene_short, ".mtscene");
    if (dot)
      *dot = '\0';
  }
  const char *base_title = s->app.playing           ? "Preview"
                           : s->has_project         ? s->project.name
                           : s->sample_scene_loaded ? "Sample Scene"
                                                    : "Empty Scene";
  const bool dirty = !s->app.playing && studio_dirty(s);
  if (s->has_project && !s->app.playing && scene_short[0]) {
    SDL_snprintf(title_buf, sizeof(title_buf), "%s / %s%s", base_title,
                 scene_short, dirty ? " *" : "");
  } else if (dirty) {
    SDL_snprintf(title_buf, sizeof(title_buf), "%s *", base_title);
  } else {
    SDL_strlcpy(title_buf, base_title, sizeof(title_buf));
  }

  const float right_min = trans_div_x + grp_pad + 1.0f;
  const bool scene_tools = s->has_project && !playing;
  float right = view_div_x - grp_pad;
  if (scene_tools && right - right_min >= icon_btn_w + 36.0f) {
    right -= icon_btn_w;
    studio_ui_ghost_button(s, studio_ui_area(right, btn_y, icon_btn_w, btn_h),
                           SCENE_NEW, 0, 0, NULL, false);
    right -= m->space_xs;
  }
  const float room = fmaxf(0.0f, right - right_min);
  if (room >= 24.0f) {
    if (scene_tools && scene_short[0] &&
        studio_ui_text_width(s, 0, title_buf) + 30.0f > room)
      SDL_snprintf(title_buf, sizeof(title_buf), "%s%s", dirty ? "* " : "",
                   scene_short);
    const bool next = scene_tools && s->edit->project_scene_count > 1;
    const float title_w = fminf(room, studio_ui_text_width(s, 0, title_buf) +
                                          (next ? 28.0f : 12.0f));
    if (next) {
      const MtRect tab = studio_metric_snap_rect(
          (MtRect){right - title_w, btn_y, title_w, btn_h});
      if (studio_ui_hot(s, tab, SCENE_NEXT, 0))
        studio_ui_rounded_box_alpha(s, tab, m->radius_control, th->hover, 1.0f);
      studio_ui_chevron_icon(s, right - 14.0f, mid_y - 4.0f, false,
                             th->text_secondary);
    }
    studio_ui_label_right(s, right - (next ? 20.0f : 6.0f), mid_y, 0,
                          playing ? th->play
                          : dirty ? th->pause
                                  : th->text_secondary,
                          title_buf,
                          fmaxf(12.0f, title_w - (next ? 26.0f : 10.0f)));
  }
}

static void shell_dropdown(Studio *s) {
  if (s->shell_menu < 1 || s->shell_menu > 5)
    return;
  const StudioTheme *th = studio_theme_current();
  const StudioMetrics *m = studio_metrics_current(s);
  int kept = 0;
  for (int i = 0; i < s->hit_count; ++i) {
    if (s->edit->hits[i].action == SHELL_MENU)
      s->edit->hits[kept++] = s->edit->hits[i];
  }
  s->hit_count = kept;

  typedef struct {
    const char *text;
    const char *shortcut;
    Action action;
    int index;
    bool checked;
    bool separator;
  } MenuItem;
  MenuItem items[16];
  int count = 0;
  const float mw = 252.0f;
  const float raw_mx = s->edit->menu_x[s->shell_menu - 1];
  const float mx =
      fminf(fmaxf(m->space_xs, raw_mx > 0.0f ? raw_mx : 34.0f),
            fmaxf(m->space_xs, (float)s->app.width - mw - m->space_sm));

  if (s->shell_menu == 1) {
    items[count++] =
        (MenuItem){"Project Hub...", "Ctrl+Shift+H", HUB_OPEN, 0, false, false};
    items[count++] =
        (MenuItem){"New Project...", "", PROJECT_NEW, 0, false, false};
    items[count++] = (MenuItem){"Open Project...",
                                "",
                                PROJECT_OPEN,
                                0,
                                false,
                                !(s->has_project || s->sample_scene_loaded)};
    if (s->has_project || s->sample_scene_loaded)
      items[count++] =
          (MenuItem){"Close Project", "", PROJECT_CLOSE, 0, false, true};
    items[count++] = (MenuItem){"Save Scene",       "S",   COMMAND,
                                MT_ECMD_SAVE_SCENE, false, false};
    items[count++] =
        (MenuItem){"Load Scene", "L", COMMAND, MT_ECMD_LOAD_SCENE, false, true};
    if (s->has_project) {
      const char *cur_sc = SDL_strrchr(s->scene_path, '/');
      cur_sc = cur_sc ? cur_sc + 1 : s->scene_path;
      char cur_rel[MT_PROJECT_SCENE_MAX];
      SDL_snprintf(cur_rel, sizeof cur_rel, "scenes/%s", cur_sc);
      const bool is_start = SDL_strcmp(s->project.main_scene, cur_rel) == 0;
      items[count++] = (MenuItem){"New Scene", "", SCENE_NEW, 0, false, false};
      items[count++] =
          (MenuItem){"Duplicate Scene", "", SCENE_DUPLICATE, 0, false, false};
      items[count++] = (MenuItem){"Set Start Scene", "",   SCENE_SET_START, 0,
                                  is_start,          false};
      if (s->edit->project_scene_count > 1) {
        items[count++] =
            (MenuItem){"Next Scene", "", SCENE_NEXT, 0, false, false};
        items[count++] =
            (MenuItem){"Delete Scene", "", SCENE_DELETE, 0, false, true};
      }
      items[count++] =
          (MenuItem){"Package Game", "", EXPORT_GAME, 0, false, false};
    }
    items[count++] = (MenuItem){"Export Manifest",       "Ctrl+E", COMMAND,
                                MT_ECMD_EXPORT_MANIFEST, false,    false};
  } else if (s->shell_menu == 2) {
    items[count++] = (MenuItem){
        "Command Palette...", "Ctrl+K", PALETTE_OPEN, 0, false, true};
    items[count++] =
        (MenuItem){"Undo", "Z", COMMAND, MT_ECMD_UNDO, false, false};
    items[count++] =
        (MenuItem){"Redo", "Y", COMMAND, MT_ECMD_REDO, false, true};
    items[count++] =
        (MenuItem){"Add Object", "N", COMMAND, MT_ECMD_ADD_NODE, false, false};
    items[count++] =
        (MenuItem){"Duplicate", "Ctrl+D", DUPLICATE_NODE, 0, false, false};
    items[count++] = (MenuItem){"Delete Object",     "Del", COMMAND,
                                MT_ECMD_DELETE_NODE, false, true};
    items[count++] =
        (MenuItem){"Rotate +15°", "Ctrl+R", ROTATE_STEP, 0, false, false};
    items[count++] =
        (MenuItem){"Rotate -15°", "Shift+R", ROTATE_STEP, 1, false, true};
    items[count++] = (MenuItem){"Send Backward",        "Alt+Up", ZORDER_NODE,
                                STUDIO_ZORDER_BACKWARD, false,    false};
    items[count++] = (MenuItem){"Bring Forward",       "Alt+Down", ZORDER_NODE,
                                STUDIO_ZORDER_FORWARD, false,      true};
    items[count++] =
        (MenuItem){"Snap to Grid",   "G",  COMMAND, MT_ECMD_TOGGLE_SNAP,
                   s->app.grid_snap, false};
  } else if (s->shell_menu == 3) {
    items[count++] =
        (MenuItem){"Outliner", "F9", SHELL_PANEL, 9, !s->hide_left, false};
    items[count++] =
        (MenuItem){"Inspector", "F10", SHELL_PANEL, 10, !s->hide_right, false};
    items[count++] = (MenuItem){"Content Drawer",
                                "F11",
                                SHELL_PANEL,
                                11,
                                !s->hide_bottom && !s->show_log,
                                false};
    items[count++] =
        (MenuItem){"Console", "F7", SHELL_LOG, 0, s->show_log, true};
    items[count++] = (MenuItem){"Swap Side Panels", "F12", SHELL_PANEL, 12,
                                s->swap_sides,      false};
    items[count++] =
        (MenuItem){"Reset Layout", "F8", SHELL_PANEL, 8, false, true};
    items[count++] = (MenuItem){"Grid", "", GRID, 0, s->grid, false};
    items[count++] = (MenuItem){"Selection Gizmo", "",   SHELL_GIZMO, 0,
                                !s->hide_gizmo,    false};
    items[count++] = (MenuItem){"Camera Bounds",       "",   CAMERA_BOUNDS, 0,
                                s->show_camera_bounds, false};
    items[count++] = (MenuItem){"Backdrop", "", BACKDROP, 0, s->sky, false};
    const char *pan_label = s->pan_speed == 1   ? "Pan Speed: 2x"
                            : s->pan_speed == 2 ? "Pan Speed: 0.5x"
                                                : "Pan Speed: 1x";
    items[count++] =
        (MenuItem){pan_label, "", SHELL_SPEED, 0, s->pan_speed != 0, false};
    items[count++] = (MenuItem){"Frame Scene", "F", CENTER, 0, false, false};
  } else if (s->shell_menu == 4) {
    items[count++] = (MenuItem){
        "Select Tool", "1", TOOL, 0, s->app.tool == MT_ETOOL_SELECT, false};
    items[count++] = (MenuItem){
        "Tile Brush", "2", TOOL, 1, s->app.tool == MT_ETOOL_TILE_PAINT, false};
    items[count++] = (MenuItem){"Collision Brush",
                                "3",
                                TOOL,
                                2,
                                s->app.tool == MT_ETOOL_COLLIDER_PAINT,
                                true};
    items[count++] = (MenuItem){"Move Gizmo",
                                "W",
                                GIZMO_MODE,
                                0,
                                s->app.tool == MT_ETOOL_SELECT &&
                                    s->gizmo_mode == STUDIO_GIZMO_MOVE,
                                false};
    items[count++] = (MenuItem){"Rotate Gizmo",
                                "E",
                                GIZMO_MODE,
                                1,
                                s->app.tool == MT_ETOOL_SELECT &&
                                    s->gizmo_mode == STUDIO_GIZMO_ROTATE,
                                false};
    items[count++] = (MenuItem){"Scale Gizmo",
                                "R",
                                GIZMO_MODE,
                                2,
                                s->app.tool == MT_ETOOL_SELECT &&
                                    s->gizmo_mode == STUDIO_GIZMO_SCALE,
                                true};
    items[count++] = (MenuItem){"Performance HUD", "F1", SHELL_PANEL, 1,
                                s->show_perf_hud,  false};
    items[count++] = (MenuItem){
        "Rule Trace", "F4", RULE_TRACE_TOGGLE, 0, s->rule_trace_enabled, false};
    items[count++] = (MenuItem){"Engine Systems",
                                "",
                                SYS_OPEN_PANEL,
                                0,
                                s->filter == 5 && s->fx_subtab == 3,
                                false};
    items[count++] = (MenuItem){"Script Editor", "Ctrl+Shift+S", SCRIPT_OPEN, 0,
                                s->script_open,  false};
    items[count++] =
        (MenuItem){"Diagnostics", "Shift+F7", FILTER, 3, s->filter == 3, true};
    if (s->has_project)
      items[count++] =
          (MenuItem){"Package Game", "", EXPORT_GAME, 0, false, false};
    items[count++] = (MenuItem){"Export Manifest",       "Ctrl+E", COMMAND,
                                MT_ECMD_EXPORT_MANIFEST, false,    false};
  } else {
    items[count++] =
        (MenuItem){"Console", "F7", SHELL_LOG, 0, s->show_log, false};
    items[count++] =
        (MenuItem){"Reset Layout", "F8", SHELL_PANEL, 8, false, true};
    items[count++] =
        (MenuItem){"Keyboard Shortcuts", "", SHELL_HELP, 1, false, false};
    items[count++] =
        (MenuItem){"About mathot", "", SHELL_HELP, 2, false, false};
  }

  float mh = 8.0f;
  for (int i = 0; i < count; ++i)
    mh += 26.0f + (items[i].separator ? 5.0f : 0.0f);
  const MtRect card = studio_ui_area(mx, s->layout.toolbar.height, mw, mh);
  studio_ui_rounded_framed(s, card, th->radius_card, th->panel, th->border);

  float ry = card.y + 4.0f;
  for (int i = 0; i < count; ++i) {
    const MtRect rr = studio_ui_area(card.x + 4.0f, ry, mw - 8.0f, 24.0f);
    const bool hov = studio_ui_hot(s, rr, items[i].action, items[i].index);
    const bool has_sc = items[i].shortcut[0] != '\0';
    if (hov) {
      studio_ui_rounded_framed(s, rr, th->radius_control, th->focus_tint,
                               th->focus);
      studio_ui_left_accent_bar(s, rr, th->focus);
    }
    if (items[i].checked)
      studio_ui_box(s, studio_ui_area(rr.x + 6.0f, rr.y + 8.0f, 6.0f, 8.0f),
                    hov ? th->text_primary : th->focus);
    studio_ui_label_ui(s, rr.x + 18.0f, rr.y + 12.0f, hov ? 1 : 0,
                       th->text_primary, items[i].text,
                       has_sc ? mw - 92.0f : mw - 30.0f);
    if (has_sc)
      studio_ui_label_right(s, rr.x + rr.width - 10.0f, rr.y + 12.0f, 0,
                            hov ? th->text_secondary : th->text_muted,
                            items[i].shortcut, 64.0f);
    ry += 26.0f;
    if (items[i].separator) {
      studio_ui_box(s,
                    studio_ui_area(card.x + 8.0f, ry + 2.0f, mw - 16.0f, 1.0f),
                    th->separator);
      ry += 5.0f;
    }
  }
}

static void recovery_banner(Studio *s) {
  if (!s->edit->has_recovery || s->app.playing ||
      s->edit->pending != PENDING_NONE)
    return;
  const StudioTheme *th = studio_theme_current();
  const MtRect vp = s->layout.viewport;
  if (vp.width < 240.0f || vp.height < 80.0f)
    return;
  const float bw = fminf(vp.width - 16.0f, 444.0f);
  const float bh = 36.0f;
  const float bx = floorf(vp.x + (vp.width - bw) * 0.5f);
  const float by = floorf(vp.y + vp.height - bh - 10.0f);
  const MtRect card = studio_ui_area(bx, by, bw, bh);
  studio_ui_rounded_framed(s, card, th->radius_card, th->pause_tint, th->pause);
  studio_ui_left_accent_bar(s, card, th->pause);
  const float btn_w = 78.0f, btn_h = 26.0f, btn_y = by + 5.0f;
  const float discard_x = bx + bw - btn_w - 8.0f;
  const float apply_x = discard_x - btn_w - 6.0f;
  const char *msg =
      bw >= 340.0f ? "[!] Autosave recovery available" : "[!] Autosave found";
  studio_ui_label(s, bx + 12.0f, by + 18.0f, 0, th->text_primary, msg,
                  apply_x - (bx + 16.0f));
  studio_ui_ui_button(s, studio_ui_area(apply_x, btn_y, btn_w, btn_h),
                      RECOVERY_APPLY, 0, -1, "Recover", true, false,
                      BTN_PRIMARY);
  studio_ui_button(s, studio_ui_area(discard_x, btn_y, btn_w, btn_h),
                   RECOVERY_DISCARD, 0, -1, "Discard", false);
  s->edit->recovery_banner_drawn = true;
  s->non_color_error_drawn = true;
}

static void prompt_dialog(Studio *s) {
  if (s->edit->pending == PENDING_NONE)
    return;
  const StudioTheme *th = studio_theme_current();
  const float sw = (float)s->app.width, sh = (float)s->app.height;
  studio_ui_box_alpha(s, studio_ui_area(0, 0, sw, sh), th->background,
                      th->scrim_alpha);
  const float cw = 436.0f, ch = 152.0f;
  const float cx = floorf((sw - cw) * 0.5f);
  const float cy = floorf((sh - ch) * 0.5f);
  const MtRect card = studio_ui_area(cx, cy, cw, ch);
  s->hit_count = 0;
  studio_ui_rounded_framed(s, card, th->radius_card, th->panel, th->pause);
  studio_ui_left_accent_bar(s, card, th->pause);
  studio_ui_label_ui(s, cx + 20, cy + 28, 1, th->text_primary,
                     "Unsaved changes", cw - 40);
  const char *detail = s->edit->pending == PENDING_QUIT
                           ? "Save changes before closing the editor?"
                       : s->edit->pending == PENDING_CLOSE_PROJECT
                           ? "Save changes before closing the project?"
                       : s->edit->pending == PENDING_LOAD
                           ? "Save changes before reloading the scene?"
                           : "Save changes before switching projects?";
  studio_ui_label(s, cx + 20, cy + 60, 0, th->text_secondary, detail, cw - 40);
  studio_ui_ui_button(s, studio_ui_area(cx + 20, cy + 100, 124, 32),
                      PROMPT_SAVE, 0, 5, "Save", true, false, BTN_PRIMARY);
  studio_ui_button(s, studio_ui_area(cx + 154, cy + 100, 126, 32),
                   PROMPT_DISCARD, 0, -1, "Discard", false);
  studio_ui_button(s, studio_ui_area(cx + 290, cy + 100, 126, 32),
                   PROMPT_CANCEL, 0, -1, "Cancel", false);
}

const char *studio_tooltip_for_hit(const Studio *s, Hit h) {
  switch (h.action) {
  case SHELL_MENU:
    return "Open or close menu";
  case SHELL_PANEL:
    if (h.index == 9)
      return "Toggle Outliner  ·  F9";
    if (h.index == 10)
      return "Toggle Inspector  ·  F10";
    if (h.index == 11)
      return "Toggle Content Drawer  ·  F11";
    if (h.index == 12)
      return "Swap side panels  ·  F12";
    if (h.index == 8)
      return "Reset layout  ·  F8";
    return "Toggle Performance HUD  ·  F1";
  case SHELL_LOG:
    return "Toggle Console  ·  F7";
  case SHELL_SPEED:
    return "Cycle camera pan speed (1x / 2x / 0.5x)";
  case SHELL_GIZMO:
    return "Show or hide selection gizmo  ·  W Move · E Rotate · R Scale";
  case GIZMO_MODE:
    return h.index == 0   ? "Move gizmo  ·  W"
           : h.index == 1 ? "Rotate gizmo  ·  E"
                          : "Scale gizmo  ·  R";
  case CAMERA_BOUNDS:
    return "Show or hide game camera bounds (960x600)";
  case ROTATE_STEP:
    return h.index == 0 ? "Rotate +15°  ·  Ctrl+R" : "Rotate -15°  ·  Shift+R";
  case ALIGN_NODES:
    switch (h.index) {
    case 0:
      return "Align selected objects left  ·  Alt+L";
    case 1:
      return "Align selected objects top  ·  Alt+T";
    case 2:
      return "Align selected objects right  ·  Alt+R";
    case 3:
      return "Align selected objects bottom  ·  Alt+B";
    case 4:
      return "Align selected objects center horizontally  ·  Alt+H";
    case 5:
      return "Align selected objects middle vertically  ·  Alt+V";
    default:
      return "Align selected objects";
    }
  case ZORDER_NODE:
  case ZORDER_OUTLINER:
    switch (h.index) {
    case STUDIO_ZORDER_BACK:
      return h.disabled ? "Draw Order: already at back (drawn first)"
                        : "Draw Order: send to back (drawn first)";
    case STUDIO_ZORDER_BACKWARD:
      return h.disabled ? "Draw Order: cannot move further back"
                        : "Draw Order: move backward one step  ·  Alt+Up";
    case STUDIO_ZORDER_FORWARD:
      return h.disabled ? "Draw Order: cannot move further forward"
                        : "Draw Order: move forward one step  ·  Alt+Down";
    case STUDIO_ZORDER_FRONT:
      return h.disabled ? "Draw Order: already at front (drawn last)"
                        : "Draw Order: bring to front (drawn last)";
    default:
      return "Change scene draw order";
    }
  case SHELL_HELP:
    return "View editor help";
  case TREE_SEARCH:
    return "Search Outliner  ·  Ctrl+F";
  case TREE_SEARCH_CLEAR:
    return "Clear Outliner filter  ·  Esc";
  case TREE_TOGGLE:
    return "Expand or collapse hierarchy branch  ·  Left / Right";
  case SELECT:
    if (s->edit->outliner_hover_tooltip[0] != '\0')
      return s->edit->outliner_hover_tooltip;
    return "Select object  ·  Ctrl/Shift+Click multi-select";
  case INSPECTOR_CARD:
    return "Expand or collapse Inspector card";
  case INSPECTOR_SCROLL:
    return "Scroll Inspector";
  case INSPECTOR_ANIM_EDIT:
    return "Open Animation tab  ·  Alt+3";
  case INSPECTOR_OPEN_RULES:
    return "Open Rules tab  ·  Alt+2";
  case BOTTOM_TAB:
    if (!s->hide_bottom &&
        (StudioBottomTab)h.index == studio_bottom_active_tab(s))
      return "Collapse bottom panel";
    switch ((StudioBottomTab)h.index) {
    case STUDIO_BOTTOM_TAB_ASSETS:
      return "Switch to Assets  ·  Alt+1";
    case STUDIO_BOTTOM_TAB_RULES:
      return "Switch to Rules  ·  Alt+2";
    case STUDIO_BOTTOM_TAB_ANIMATION:
      return "Switch to Animation  ·  Alt+3";
    case STUDIO_BOTTOM_TAB_SYSTEMS:
      return "Switch to Systems  ·  Alt+4";
    case STUDIO_BOTTOM_TAB_CONSOLE:
      return "Switch to Console  ·  Alt+5 / F7";
    default:
      return "Switch bottom drawer tab";
    }
  case CONSOLE_VIEW:
    return "Show console status log";
  case FOLDER_SELECT:
    return h.index < 0 ? "Show assets from all folders"
                       : "Filter assets by folder";
  case FOLDER_TOGGLE:
    return "Expand or collapse folder";
  case FOLDER_SCROLL:
    return "Scroll folder tree";
  case ANIM_SCROLL:
    return "Scroll animation frames";
  case ASSET_SEARCH:
    return "Search assets in Content Drawer";
  case ASSET_SEARCH_CLEAR:
    return "Clear asset filter  ·  Esc";
  case RENAME:
    return "Rename object  ·  F2";
  case DUPLICATE_NODE:
    return "Duplicate selected object  ·  Ctrl+D";
  case PARENT_PICK:
    return "Pick parent object in Outliner";
  case PARENT_CLEAR:
    return "Set parent to Root";
  case PROJECT_NEW:
    return "Create a new project in an empty folder";
  case PROJECT_OPEN:
    return "Open a project (.mtproj)";
  case PROJECT_CLOSE:
    return "Close current project and return to Project Hub";
  case HUB_OPEN:
    return "Open Project Hub  ·  Ctrl+Shift+H";
  case HUB_CLOSE:
    return "Return to active workspace  ·  Esc";
  case HUB_LOAD_SAMPLE:
    return "Load the built-in 7-object sample scene";
  case HUB_CREATE_TEMPLATE:
    return "Create a new project from the selected template";
  case HUB_COPY_SHOWCASE:
    return "Clone showcase source into a new Studio project";
  case SCRIPT_OPEN:
    return "Open Script 2.0 Editor  ·  Ctrl+Shift+S";
  case SCRIPT_CLOSE:
    return "Close Script 2.0 Editor  ·  Esc";
  case SCRIPT_SAVE:
    return "Save script atomically  ·  Ctrl+S";
  case SCRIPT_RUN:
    return "Compile and run script  ·  F5";
  case SCRIPT_DEBUG:
    return "Start or continue script debugger";
  case SCRIPT_DEBUG_STOP:
    return "Stop script debugger";
  case SCRIPT_STEP_OVER:
    return "Step over statement  ·  F10";
  case SCRIPT_STEP_INTO:
    return "Step into function  ·  F11";
  case SCRIPT_STEP_OUT:
    return "Step out of function  ·  Shift+F11";
  case SCRIPT_BP_TOGGLE:
    return "Toggle breakpoint on this line  ·  F9";
  case SCRIPT_UNDO:
    return "Undo script edit  ·  Ctrl+Z";
  case SCRIPT_REDO:
    return "Redo script edit  ·  Ctrl+Y";
  case SCRIPT_FIND_TOGGLE:
    return "Find and replace in script  ·  Ctrl+F";
  case SCRIPT_FIND_NEXT:
    return "Jump to next match";
  case SCRIPT_REPLACE_ONE:
    return "Replace current match";
  case SCRIPT_REPLACE_ALL:
    return "Replace all matches (single undo step)";
  case PALETTE_OPEN:
    return "Open universal Command Palette  ·  Ctrl+K";
  case PALETTE_CLOSE:
    return "Close Command Palette  ·  Esc";
  case PALETTE_SELECT:
    return "Run selected Command Palette entry  ·  Enter";
  case SCENE_NEW:
    return "Create a new scene in this project";
  case SCENE_NEXT:
    return "Switch to next project scene";
  case SCENE_DUPLICATE:
    return "Duplicate current scene with all sidecar data";
  case SCENE_SET_START:
    return "Set current scene as project start scene";
  case SCENE_DELETE:
    return "Delete current scene from project";
  case RECOVERY_APPLY:
    return "Restore scene from autosave";
  case RECOVERY_DISCARD:
    return "Discard autosave and keep current scene";
  case TILE_MODE:
    return "Switch tile painting mode (Brush / Fill / Rect / Pick)";
  case TILE_PALETTE:
    return "Select tile type from palette";
  case TILE_CLEAR:
    return "Clear all tiles on the active layer";
  case TILE_AUTO_COLLISION:
    return "Generate solid colliders from foreground tiles (excludes Water)";
  case TILE_ATLAS_TOGGLE:
    return "Toggle atlas frame textures for tile layers";
  case PREFAB_SAVE:
    return h.disabled ? "Save Prefab (disabled: select an object in a saved "
                        "project)  ·  Ctrl+P"
                      : "Save selected object as a reusable Prefab  ·  Ctrl+P";
  case PREFAB_PLACE:
    return h.disabled
               ? "Place Prefab (disabled: save a Prefab first)  ·  Ctrl+Shift+P"
               : "Place an instance of the last saved Prefab  ·  Ctrl+Shift+P";
  case PREFAB_SYNC:
    return h.disabled ? "Sync Prefabs (disabled: no linked Prefab instances in "
                        "scene)  ·  Ctrl+Shift+U"
                      : "Sync source Prefab changes to linked instances  ·  "
                        "Ctrl+Shift+U";
  case PREFAB_APPLY:
    return "Apply instance changes back to source Prefab";
  case PREFAB_RESET:
    return "Reset instance to source Prefab values  ·  Ctrl+Shift+R";
  case PREFAB_DETACH:
    return "Detach instance from source Prefab";
  case PREVIEW_PAUSE:
    return h.disabled ? "Pause preview (disabled: start Play mode first)  ·  P"
                      : "Pause or resume preview  ·  P";
  case PREVIEW_STEP:
    return "Advance one fixed step  ·  .";
  case DIAG_JUMP:
    return "Jump to object and edit  ·  Enter (Esc: return)";
  case DIAG_REPAIR_ALL:
    return "Auto-repair missing sprite, animation, audio, and UI references";
  case LOG_JUMP:
    return "Jump to object referenced by this console entry";
  case SYS_REPLAY_REC:
    return "Start or stop deterministic MtReplayLog input recording";
  case SYS_REPLAY_PLAY:
    return "Replay recorded MtReplayLog inputs deterministically";
  case SYS_REPLAY_EXPORT:
    return "Export recorded session as mathot-replay-test-v1 regression file";
  case LAYER_ADD:
    return "Add a new layer to the scene";
  case LAYER_FILTER:
    return "Cycle Outliner layer filter (All / layers)";
  case LAYER_LOCK:
    return "Lock or unlock active layer";
  case LAYER_VIS:
    return "Show or hide active layer";
  case LAYER_SOLO:
    return "Solo active layer (hide others)";
  case NODE_LAYER_CYCLE:
    return "Move selected object to the next layer";
  case NODE_TAG_CYCLE:
    return "Cycle selected object tag (player/enemy/pickup/bg)";
  case ANIM_ADD_PNG:
    return "Add selected PNG to object clip";
  case ANIM_BIND_PNG:
    return "Bind selected PNG to current frame";
  case ANIM_NEXT_PNG:
    return "Select next valid PNG asset";
  case ANIM_ADD_ATLAS:
    return "Add selected atlas frame to object clip";
  case ANIM_BIND_ATLAS:
    return "Bind selected atlas frame to current frame";
  case ANIM_NEXT_ATLAS:
    return "Select next loaded atlas";
  case ANIM_NEXT_ATLAS_FRAME:
    return "Select next stable frame ID in atlas";
  case ANIM_RELOAD_ATLAS:
    return "Reload project atlas files";
  case RULE_TRACE_TOGGLE:
    return "Toggle live rule trace  ·  F4";
  case RULE_ADD_VAR:
    return "Add collide rule to update a runtime variable (keys+=1)";
  case RULE_ADD_IF_SCENE:
    return "Add conditional scene branch rule (keys>=1:restart)";
  case RULE_ADD_FSM:
    return "Add collide rule to trigger an FSM event";
  case RULE_BREAKPOINT:
    return "Pause Play mode when this rule fires (Trace must be ON)";
  case PROPERTY:
    return "Edit value  ·  F3 then Tab  ·  Drag to scrub";
  case HOT_FIELD:
    return "Edit reflected C23 game state field";
  case PHYSICS_SHAPE:
    return "Set collider shape (None, Box, or Circle)";
  case PHYSICS_BODY:
    return "Set physics body type (Static, Dynamic, or Kinematic)";
  case PHYSICS_TRIGGER:
    return "Toggle Trigger mode (overlap events without solid push)";
  case PHYSICS_LAYER:
    return "Cycle collision layer (1 to 4)";
  case PHYSICS_MASK:
    return "Cycle collision mask (All or single layer)";
  case PHYSICS_PROP:
    return "Drag horizontally to adjust collider or physics value";
  case PHYSICS_OVERLAY:
    return "Toggle visual collider overlay in viewport";
  case PHYSICS_CHAR_MODE:
    return "Apply 1-click character controller (Off, Platformer, Top-Down)";
  case PHYSICS_CCD:
    return "Toggle swept sub-step CCD tunneling protection";
  case PHYSICS_FRIC_DEC:
    return "Decrease collider friction by 0.10";
  case PHYSICS_FRIC_INC:
    return "Increase collider friction by 0.10";
  case TL_ADD_EVENT:
    return "Add or remove timeline event marker at playhead";
  case SYS_AUDIO_SELECT_BUS:
    return "Select audio mixer bus (Master, Music, SFX, or UI)";
  case SYS_AUDIO_VOL_STEP:
    return "Adjust selected audio bus volume by 10%";
  case SYS_AUDIO_DUCK:
    return "Auto-duck Music bus while SFX or UI plays";
  case SYS_AUDIO_CUE_PRESET:
    return "Cycle target audio event preset (Jump, Hit, Music, Click, Step)";
  case SYS_AUDIO_CUE_LOOP:
    return "Toggle loop flag on the selected audio cue";
  case SYS_UI_LOCALE:
    return "Switch game HUD localization between EN and TR";
  case SYS_UI_TEXT_SCALE:
    return "Cycle game HUD text scale (1.0x, 1.25x, 1.5x)";
  case SYS_UI_ASPECT:
    return "Preview game HUD inside Auto, 16:9, 4:3, or 9:16 frame";
  case SYS_INPUT_ADD:
    return "Add a new custom input action (Dash / ActN)";
  case ASSET:
    return s->media[h.index].broken ? "Broken asset file"
           : s->media[h.index].audio
               ? "Preview audio  ·  Enter"
               : "Enter: place at center  ·  Drag to viewport or Inspector";
  case TOOL:
    return h.index == 0   ? "Select and move  ·  1"
           : h.index == 1 ? "Paint tiles  ·  2"
                          : "Paint collision  ·  3";
  case LOCK_NODE:
    return "Lock or unlock object  ·  Ctrl+L";
  case VISIBLE:
    return "Show or hide object  ·  H";
  case GRID:
    return "Toggle Grid  ·  [ / ] step size";
  case CENTER:
    return h.index == 1 ? "Viewport zoom · Click to frame scene  ·  F"
                        : "Frame scene  ·  F  ·  Shift+F selection";
  case BACKDROP:
    return "Show or hide backdrop";
  case EXPORT_GAME:
    return "Package standalone game (.pak)";
  case SYS_AI_ADD:
    return "Attach or reset AI agent (Chase/Patrol/Flee) on selected object";
  case SYS_AI_MODE:
    return "Cycle AI agent mode (Chase / Patrol / Flee)";
  case SYS_VM_INIT:
    return "Create and load starter scripts/scene.mtvm bytecode";
  case SYS_VM_RUN:
    return "Run loaded MtScriptVm program once and report top/v7";
  case SYS_HOT_WATCH:
    return "Toggle live hot-reload polling for .mtvm and C23 scripts";
  case SYS_OPEN_PANEL:
    return "Open 2D Engine Systems panel (Input, HUD, Audio, Camera, FSM)";
  case REBIND_ASSET:
    return "Rebind missing sprite  ·  Shift+F3";
  case COMMAND:
    if (h.disabled && h.index == MT_ECMD_TOGGLE_PLAY)
      return "Stop preview (disabled: start Play mode first)";
    if (h.index == MT_ECMD_SAVE_SCENE)
      return "Save scene  ·  S";
    if (h.index == MT_ECMD_LOAD_SCENE)
      return "Load scene  ·  L";
    if (h.index == MT_ECMD_ADD_NODE)
      return "Add object  ·  N";
    if (h.index == MT_ECMD_DELETE_NODE)
      return "Delete object  ·  Del";
    if (h.index == MT_ECMD_UNDO)
      return "Undo  ·  Z";
    if (h.index == MT_ECMD_REDO)
      return "Redo  ·  Y";
    if (h.index == MT_ECMD_TOGGLE_PLAY)
      return s->app.playing ? "Stop preview  ·  Space"
                            : "Play preview  ·  Space";
    if (h.index == MT_ECMD_TOGGLE_SNAP)
      return "Toggle Snap to Grid  ·  G";
    if (h.index == MT_ECMD_EXPORT_MANIFEST)
      return "Export asset manifest  ·  Ctrl+E";
    break;
  default:
    break;
  }
  return "Right-drag: Pan  ·  Wheel: Zoom";
}

static void draw_control_focus(Studio *s) {
  const Hit *focused = editor_focused_hit(s);
  if (focused)
    studio_ui_focus_ring(s, focused->area);
  else
    s->edit->focus_slot = 0;
}

bool studio_draw(Studio *s) {
  const StudioTheme *th = studio_theme_current();
  s->hit_count = 0;
  s->focus_visible = false;
  s->non_color_error_drawn = false;
  s->edit->recovery_banner_drawn = false;
  s->perf_hud_drawn = false;
  s->rule_trace_drawn = false;
  s->edit->hub_drawn = false;
  s->edit->hub_warning_badge_drawn = false;
  s->edit->workspace_drawn = false;
  s->edit->script_drawn = false;
  s->edit->palette_drawn = false;
  s->edit->outliner_hover_tooltip[0] = '\0';
  s->edit->outliner_hover_rect = (MtRect){0};
  s->edit->last_hover_tooltip[0] = '\0';
  s->edit->assets_layout_drawn = false;
  s->ui_clipped_count = 0;
  s->ok = true;
  if (s->hub_open) {
    studio_hub_draw(s);
    prompt_dialog(s);
    draw_control_focus(s);
    return s->ok;
  }
  s->edit->workspace_drawn = true;
  MtEditorScene *scene =
      s->app.playing ? &s->app.preview.runtime : &s->app.scene;
  if (s->script_open) {
    studio_script_draw(s);
  } else {
    viewport(s, scene);
    recovery_banner(s);
  }
  if (!s->hide_left)
    panel_tree(s, scene);
  if (!s->hide_right)
    panel_inspector(s, scene);
  s->browser_hint_visible = false;
  if (!s->hide_bottom) {
    if (s->show_log)
      panel_output_log(s);
    else
      panel_browser(s);
  } else {
    const MtRect v = s->layout.viewport;
    bottom_panel_header(s, v.y + v.height, v.x + v.width);
  }
  top(s);

  const MtRect bar = s->layout.statusbar;
  studio_ui_box(s, bar, th->background);
  studio_ui_box(s, studio_ui_area(bar.x, bar.y, bar.width, 1), th->separator);

  const bool can_hover_split = !s->drag_split && s->shell_menu == 0 &&
                               s->edit->pending == PENDING_NONE &&
                               !s->gizmo.active && !s->pan &&
                               s->drag_asset < 0 && s->field < 0 &&
                               !s->box_selecting && !s->app.dragging;
  const int hover_split =
      can_hover_split ? studio_splitter_hit(s, s->mouse) : 0;
  const int active_split = s->drag_split ? s->drag_split : hover_split;

  const char *hover_hint = NULL;
  if (active_split == 1)
    hover_hint = "Drag to resize Outliner";
  else if (active_split == 2)
    hover_hint = "Drag to resize Inspector";
  else if (active_split == 3)
    hover_hint = s->show_log ? "Drag to resize Console"
                             : "Drag to resize Content Drawer";
  else {
    for (int i = s->hit_count - 1; i >= 0; --i) {
      const Hit h = s->edit->hits[i];
      if (studio_inside(h.area, s->mouse)) {
        hover_hint = studio_tooltip_for_hit(s, h);
        break;
      }
    }
  }
  const Hit *focused = editor_focused_hit(s);
  if (focused && !s->shell_menu && s->edit->pending == PENDING_NONE)
    hover_hint = studio_tooltip_for_hit(s, *focused);
  if (hover_hint)
    SDL_strlcpy(s->edit->last_hover_tooltip, hover_hint,
                sizeof(s->edit->last_hover_tooltip));

  char right_summary[128];
  const MtViewScaleResult vs = mt_view_resolve_scale((MtViewScaleQuery){
      .mode = s->app.playing ? MT_VIEW_SCALE_GAME : MT_VIEW_SCALE_EDIT,
      .view_w = s->layout.viewport.width,
      .view_h = s->layout.viewport.height,
      .edit_zoom = s->app.camera.zoom,
      .edit_home_zoom = s->home_zoom,
      .game_zoom = s->camera2d.zoom,
      .game_pixel_perfect = s->camera2d.pixel_perfect,
      .base_width = s->camera2d.base_width,
      .base_height = s->camera2d.base_height,
  });
  char scale_label[32];
  if (s->app.playing) {
    if (vs.uses_integer_scale)
      SDL_snprintf(scale_label, sizeof(scale_label), "  ·  Game %dx",
                   vs.integer_scale);
    else
      SDL_snprintf(scale_label, sizeof(scale_label), "  ·  Game %d%%",
                   (int)roundf(vs.game_zoom_ratio * 100.0f));
  } else {
    SDL_snprintf(scale_label, sizeof(scale_label), "  ·  Zoom %d%%",
                 (int)roundf(vs.edit_zoom_ratio * 100.0f));
  }
  if (zoom_capsule_visible(s))
    scale_label[0] = 0;
  if (studio_inside(s->layout.viewport, s->mouse) &&
      s->layout.viewport.width > 0.0f && s->layout.viewport.height > 0.0f) {
    MtVec2 wpt = {0};
    mt_camera2_screen_to_world(s->app.camera,
                               (uint32_t)s->layout.viewport.width,
                               (uint32_t)s->layout.viewport.height,
                               (MtVec2){s->mouse.x - s->layout.viewport.x,
                                        s->mouse.y - s->layout.viewport.y},
                               &wpt);
    SDL_snprintf(right_summary, sizeof(right_summary),
                 "Mouse %.2f, %.2f%s  ·  Grid %.2f", (double)wpt.x,
                 (double)wpt.y, scale_label, (double)s->app.grid_size);
  } else {
    SDL_snprintf(right_summary, sizeof(right_summary),
                 "Camera %.2f, %.2f%s  ·  Grid %.2f",
                 (double)s->app.camera.position.x,
                 (double)s->app.camera.position.y, scale_label,
                 (double)s->app.grid_size);
  }
  const float right_w = fminf(bar.width * 0.48f,
                              studio_ui_text_width(s, 0, right_summary) + 4.0f);
  const float bar_mid_y = floorf(bar.y + bar.height * 0.5f);
  const StudioMetrics *m = studio_metrics_current(s);
  studio_ui_label_right_ui(s, bar.x + bar.width - m->space_md, bar_mid_y, 0,
                           th->text_secondary, right_summary, right_w);

  char left_text[320];
  char gizmo_text[160];
  const bool has_gizmo_hint =
      !hover_hint && studio_gizmo_hint(s, gizmo_text, sizeof(gizmo_text));
  if (hover_hint) {
    SDL_strlcpy(left_text, hover_hint, sizeof(left_text));
  } else if (has_gizmo_hint) {
    SDL_strlcpy(left_text, gizmo_text, sizeof(left_text));
  } else if (s->multi_sel_count > 1) {
    if (s->app.status[0])
      SDL_snprintf(left_text, sizeof(left_text), "%d selected  ·  %s",
                   s->multi_sel_count, s->app.status);
    else
      SDL_snprintf(left_text, sizeof(left_text), "%d selected",
                   s->multi_sel_count);
  } else if (s->app.selected < scene->count) {
    const char *sname = scene->nodes[s->app.selected].name;
    if (s->app.status[0])
      SDL_snprintf(left_text, sizeof(left_text), "Selected: %s  ·  %s", sname,
                   s->app.status);
    else
      SDL_snprintf(left_text, sizeof(left_text), "Selected: %s", sname);
  } else if (s->app.status[0]) {
    SDL_strlcpy(left_text, s->app.status, sizeof(left_text));
  } else {
    SDL_strlcpy(left_text, "Right-drag: Pan  ·  Wheel: Zoom",
                sizeof(left_text));
  }
  const float left_limit =
      fmaxf(40.0f, bar.width - right_w - 3.0f * m->space_md);
  studio_ui_label(s, bar.x + m->space_md, bar_mid_y, 0,
                  (hover_hint || has_gizmo_hint) ? th->text_primary
                                                 : th->text_secondary,
                  left_text, left_limit);

  for (int sp = 1; sp <= 3; ++sp) {
    MtRect sr = {0};
    if (!studio_splitter_rect(s, sp, &sr))
      continue;
    const bool dragging = s->drag_split == sp;
    const bool hovered = !dragging && hover_split == sp;
    if (sp == 1 || sp == 2) {
      /* Çizim her zaman yan panelin kendi kenarı içinde kalır; viewport
       * piksellerine taşmaz (mathot-player piksel eşliği korunur). */
      const bool on_right_panel =
          (sp == 1 && s->swap_sides) || (sp == 2 && !s->swap_sides);
      const float strip_x = on_right_panel ? sr.x : (sr.x - 3.0f);
      const float line_x = on_right_panel ? sr.x : (sr.x - 1.0f);
      const float dot_x = on_right_panel ? (sr.x + 1.0f) : (sr.x - 2.0f);
      if (dragging) {
        studio_ui_box(s, studio_ui_area(strip_x, sr.y, 3.0f, sr.height),
                      th->focus);
      } else if (hovered) {
        studio_ui_box(s, studio_ui_area(strip_x, sr.y, 3.0f, sr.height),
                      th->focus_hover);
        studio_ui_box(s, studio_ui_area(line_x, sr.y, 1.0f, sr.height),
                      th->focus);
      } else {
        studio_ui_box(s, studio_ui_area(line_x, sr.y, 1.0f, sr.height),
                      th->separator);
      }
      if (sr.height >= 48.0f) {
        const float gh = dragging ? 40.0f : (hovered ? 36.0f : 28.0f);
        const float gy = floorf(sr.y + (sr.height - gh) * 0.5f);
        const uint32_t grip_bg =
            dragging ? th->focus : (hovered ? th->focus : th->border);
        const uint32_t grip_dot = dragging  ? th->text_on_accent
                                  : hovered ? th->text_primary
                                            : th->text_muted;
        studio_ui_box(s, studio_ui_area(strip_x, gy, 3.0f, gh), grip_bg);
        const float mid_y = floorf(sr.y + sr.height * 0.5f);
        studio_ui_box(s, studio_ui_area(dot_x, mid_y - 6.0f, 1.0f, 2.0f),
                      grip_dot);
        studio_ui_box(s, studio_ui_area(dot_x, mid_y - 1.0f, 1.0f, 2.0f),
                      grip_dot);
        studio_ui_box(s, studio_ui_area(dot_x, mid_y + 4.0f, 1.0f, 2.0f),
                      grip_dot);
      }
    } else {
      /* Alt panel üst kenarı [sr.y, sr.y + 3): viewport son satırına ve
       * sr.y + 4 sekme düğmelerine taşmaz. */
      if (dragging) {
        studio_ui_box(s, studio_ui_area(sr.x, sr.y, sr.width, 3.0f), th->focus);
      } else if (hovered) {
        studio_ui_box(s, studio_ui_area(sr.x, sr.y, sr.width, 3.0f),
                      th->focus_hover);
        studio_ui_box(s, studio_ui_area(sr.x, sr.y, sr.width, 1.0f), th->focus);
      } else {
        studio_ui_box(s, studio_ui_area(sr.x, sr.y, sr.width, 1.0f),
                      th->separator);
      }
      if (sr.width >= 64.0f) {
        const float gw = dragging ? 44.0f : (hovered ? 40.0f : 32.0f);
        const float gx = floorf(sr.x + (sr.width - gw) * 0.5f);
        const uint32_t grip_bg =
            dragging ? th->focus : (hovered ? th->focus : th->border);
        const uint32_t grip_dot = dragging  ? th->text_on_accent
                                  : hovered ? th->text_primary
                                            : th->text_muted;
        studio_ui_box(s, studio_ui_area(gx, sr.y, gw, 3.0f), grip_bg);
        const float mid_x = floorf(sr.x + sr.width * 0.5f);
        studio_ui_box(s, studio_ui_area(mid_x - 6.0f, sr.y + 1.0f, 2.0f, 1.0f),
                      grip_dot);
        studio_ui_box(s, studio_ui_area(mid_x - 1.0f, sr.y + 1.0f, 2.0f, 1.0f),
                      grip_dot);
        studio_ui_box(s, studio_ui_area(mid_x + 4.0f, sr.y + 1.0f, 2.0f, 1.0f),
                      grip_dot);
      }
    }
  }
  if (s->drag_asset >= 0)
    panel_thumbnail(s, &s->media[s->drag_asset],
                    studio_ui_area(s->mouse.x - 30, s->mouse.y - 30, 60, 60));
  if (s->edit->outliner_hover_rect.width > 0.0f &&
      s->edit->outliner_hover_tooltip[0] != '\0' && s->shell_menu == 0 &&
      s->edit->pending == PENDING_NONE && !s->palette_open &&
      s->drag_asset < 0) {
    const MtRect hr = s->edit->outliner_hover_rect;
    const float max_tw = fmaxf(80.0f, (float)s->app.width - 24.0f);
    const float tip_w = fminf(
        max_tw,
        studio_ui_text_width(s, 0, s->edit->outliner_hover_tooltip) + 20.0f);
    const float tip_h = m->control_compact_h;
    float tip_x = s->swap_sides ? (hr.x - tip_w - m->space_xs)
                                : (hr.x + hr.width + m->space_xs);
    tip_x =
        fminf(fmaxf(m->space_xs, tip_x),
              fmaxf(m->space_xs, (float)s->app.width - tip_w - m->space_xs));
    float tip_y = floorf(hr.y + (hr.height - tip_h) * 0.5f);
    tip_y = fminf(fmaxf(s->layout.toolbar.height + m->space_xs, tip_y),
                  fmaxf(s->layout.toolbar.height + m->space_xs,
                        s->layout.statusbar.y - tip_h - m->space_xs));
    const MtRect tip_r =
        studio_metric_snap_rect((MtRect){tip_x, tip_y, tip_w, tip_h});
    studio_ui_rounded_framed_alpha(s, tip_r, m->radius_control, th->panel,
                                   th->focus, th->overlay_alpha);
    studio_ui_label(s, tip_r.x + 10.0f, tip_r.y + floorf(tip_r.height * 0.5f),
                    0, th->text_primary, s->edit->outliner_hover_tooltip,
                    fmaxf(20.0f, tip_r.width - 20.0f));
  }
  if (s->palette_open)
    studio_palette_draw(s);
  shell_dropdown(s);
  prompt_dialog(s);
  draw_control_focus(s);
  return s->ok;
}
