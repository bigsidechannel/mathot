#include "panels.h"
#include "widgets.h"
#include <math.h>

static const char *rule_node_name(const Studio *s, uint64_t id) {
  for (size_t i = 0; i < s->app.scene.count; ++i)
    if (s->app.scene.nodes[i].id == id)
      return s->app.scene.nodes[i].name;
  return id ? "Missing object" : "Scene";
}

/** Duyarlı düğme satırı akış konumlayıcısı. */
typedef struct {
  float left;
  float right;
  float x;
  float y;
  float row_h;
  float gap_x;
  float gap_y;
} FlowRow;

static MtRect flow_next(FlowRow *f, float bw) {
  if (f->x > f->left + 0.5f && f->x + bw > f->right + 0.5f) {
    f->x = f->left;
    f->y += f->row_h + f->gap_y;
  }
  const MtRect r = studio_ui_area(f->x, f->y, bw, f->row_h);
  f->x += bw + f->gap_x;
  return r;
}

static void rule_browser(Studio *s, float rx, float ry, float rw, float rh,
                         bool header_has_utils) {
  const StudioTheme *th = studio_theme_current();
  FlowRow flow = {.left = rx + 6.0f,
                  .right = rx + rw - 6.0f,
                  .x = rx + 6.0f,
                  .y = ry + 6.0f,
                  .row_h = 22.0f,
                  .gap_x = 3.0f,
                  .gap_y = 4.0f};
  studio_ui_button(s, flow_next(&flow, 56.0f), RULE_ADD_MOVE, 0, -1, "+ Move",
                   false);
  studio_ui_button(s, flow_next(&flow, 60.0f), RULE_ADD_COLLIDE_AUDIO, 0, -1,
                   "+ Audio", false);
  studio_ui_button(s, flow_next(&flow, 58.0f), RULE_ADD_COLLIDE_SCORE, 0, -1,
                   "+ Score", false);
  studio_ui_button(s, flow_next(&flow, 67.0f), RULE_ADD_COLLIDE_COLLECT, 0, -1,
                   "+ Collect", false);
  studio_ui_button(s, flow_next(&flow, 68.0f), RULE_ADD_TIMER_SCENE, 0, -1,
                   "+ Restart", false);
  studio_ui_button(s, flow_next(&flow, 42.0f), RULE_ADD_VAR, 0, -1, "+ Var",
                   false);
  studio_ui_button(s, flow_next(&flow, 30.0f), RULE_ADD_IF_SCENE, 0, -1, "+ If",
                   false);
  studio_ui_button(s, flow_next(&flow, 49.0f), RULE_ADD_FSM, 0, -1, "+ FSM",
                   false);
  if (!header_has_utils) {
    studio_ui_button(s, flow_next(&flow, 44.0f), RULE_CLEAR, 0, -1, "Clear",
                     false);
    if (!s->app.playing)
      studio_ui_button(s, flow_next(&flow, 44.0f), RULE_UNDO, 0, -1, "Undo",
                       false);
    studio_ui_button(s, flow_next(&flow, 46.0f), RULE_TRACE_TOGGLE, 0, -1,
                     "Trace", s->rule_trace_enabled);
  }

  const float list_top = flow.y + flow.row_h + 6.0f;
  const float list_h = fmaxf(22.0f, ry + rh - list_top - 4.0f);
  const int visible = SDL_max(1, (int)(list_h / 22.0f));
  const int count = s->studio_rule_count;
  s->offset = SDL_clamp(s->offset, 0, SDL_max(count - visible, 0));
  if (!count) {
    studio_ui_label(s, rx + 12.0f, list_top + 16.0f, 0, th->text_muted,
                    "Select an object and add a rule.",
                    fmaxf(80.0f, rw - 24.0f));
    return;
  }
  if (count > visible) {
    const float head_y = ry - 26.0f;
    studio_ui_button(s, studio_ui_area(rx + rw - 66.0f, head_y, 26.0f, 22.0f),
                     BROWSER_PREV, 0, ARROW_LEFT, NULL, false);
    studio_ui_button(s, studio_ui_area(rx + rw - 36.0f, head_y, 26.0f, 22.0f),
                     BROWSER_NEXT, 0, ARROW_RIGHT, NULL, false);
  }
  static const char *const kTrigs[3] = {"Input", "Collide", "Timer"};
  static const char *const kActs[8] = {"Move",      "Audio",   "Scene",
                                       "+10 Score", "Collect", "Set Var",
                                       "If Scene",  "FSM"};
  for (int j = 0; j < visible && j + s->offset < count; ++j) {
    const int i = j + s->offset;
    const StudioRule *r = &s->studio_rules[i];
    const char *trigger = r->trigger >= 0 && r->trigger <= SR_TRIG_TIMER
                              ? kTrigs[r->trigger]
                              : "Invalid";
    const char *action = r->effect >= 0 && r->effect <= SR_ACT_FSM_TRIGGER
                             ? kActs[r->effect]
                             : "Invalid";
    char num[12], detail[320], value[40] = "";
    SDL_snprintf(num, sizeof(num), "%d", i + 1);
    const MtEditorScene *sc =
        s->app.playing ? &s->app.preview.runtime : &s->app.scene;
    const bool bad_src =
        (r->trigger == SR_TRIG_INPUT || r->trigger == SR_TRIG_COLLIDE) &&
        panel_find_node_index(sc, r->source_id) < 0;
    const bool bad_dst = r->trigger == SR_TRIG_COLLIDE &&
                         panel_find_node_index(sc, r->target_id) < 0;
    Media *wav =
        r->effect == SR_ACT_PLAY_AUDIO ? studio_find(s, r->payload) : NULL;
    const bool bad_wav =
        r->effect == SR_ACT_PLAY_AUDIO && (!wav || !wav->audio || wav->broken);
    const bool row_err = bad_src || bad_dst || bad_wav || r->trigger < 0 ||
                         r->trigger > SR_TRIG_TIMER || r->effect < 0 ||
                         r->effect > SR_ACT_FSM_TRIGGER;
    if (row_err)
      s->non_color_error_drawn = true;
    const char *name = rule_node_name(s, r->source_id);
    const char *prefix = bad_dst   ? "[!] Missing target: "
                         : bad_src ? "[!] Missing source: "
                         : bad_wav ? "[!] Missing audio: "
                         : row_err ? "[!] "
                                   : "";
    if (r->trigger == SR_TRIG_COLLIDE)
      SDL_snprintf(detail, sizeof(detail), "%s%s + %s   %s", prefix, name,
                   rule_node_name(s, r->target_id), r->payload);
    else if (r->trigger == SR_TRIG_TIMER) {
      SDL_snprintf(detail, sizeof(detail), "%s%s", prefix,
                   SDL_strcmp(r->payload, "restart") == 0 ? "Restart"
                                                          : r->payload);
      SDL_snprintf(value, sizeof(value), "%u ms", r->interval_ms);
    } else {
      SDL_snprintf(detail, sizeof(detail), "%s%s", prefix, name);
      if (r->trigger == SR_TRIG_INPUT && r->effect == SR_ACT_MOVE)
        SDL_snprintf(value, sizeof(value), "%.1f u/s", (double)r->speed);
    }
    const float row_y = list_top + (float)j * 22.0f;
    const float mid = row_y + 10.0f;
    const bool editable = !s->app.playing;
    const bool has_step =
        (r->trigger == SR_TRIG_INPUT && r->effect == SR_ACT_MOVE) ||
        (r->trigger == SR_TRIG_TIMER && r->effect == SR_ACT_SWITCH_SCENE);
    const bool has_scene =
        r->trigger == SR_TRIG_TIMER && r->effect == SR_ACT_SWITCH_SCENE;
    const bool has_source =
        r->trigger == SR_TRIG_INPUT || r->trigger == SR_TRIG_COLLIDE;
    const bool has_target = r->trigger == SR_TRIG_COLLIDE;
    const bool has_audio =
        r->trigger == SR_TRIG_COLLIDE && r->effect == SR_ACT_PLAY_AUDIO;
    const MtRect row_r = studio_ui_area(rx + 8.0f, row_y, rw - 16.0f, 20.0f);
    studio_ui_rounded_framed(s, row_r, th->radius_control,
                             row_err ? th->stop_tint : th->surface,
                             row_err ? th->stop : th->border);
    studio_ui_left_accent_bar(s, row_r, row_err ? th->stop : th->focus);

    float right_edge = row_r.x + row_r.width - 4.0f;
    if (s->rule_trace_enabled) {
      right_edge -= 26.0f;
      studio_ui_ui_button(s, studio_ui_area(right_edge, row_y, 26.0f, 20.0f),
                          RULE_BREAKPOINT, i, -1, "BP", r->breakpoint, false,
                          r->breakpoint ? BTN_STOP : BTN_DEFAULT);
      right_edge -= 3.0f;
    }
    if (editable) {
      right_edge -= 20.0f;
      studio_ui_button(s, studio_ui_area(right_edge, row_y, 20.0f, 20.0f),
                       RULE_DELETE, i, -1, "×", false);
      right_edge -= 3.0f;
      if (i + 1 < s->studio_rule_count) {
        right_edge -= 20.0f;
        studio_ui_button(s, studio_ui_area(right_edge, row_y, 20.0f, 20.0f),
                         RULE_MOVE_DOWN, i, ARROW_DOWN, NULL, false);
        right_edge -= 3.0f;
      }
      if (i > 0) {
        right_edge -= 20.0f;
        studio_ui_button(s, studio_ui_area(right_edge, row_y, 20.0f, 20.0f),
                         RULE_MOVE_UP, i, ARROW_UP, NULL, false);
        right_edge -= 3.0f;
      }
    }
    if (value[0]) {
      if (editable && has_step) {
        right_edge -= 24.0f;
        studio_ui_button(s, studio_ui_area(right_edge, row_y, 24.0f, 20.0f),
                         RULE_INCREASE, i, -1, "+", false);
        right_edge -= 4.0f;
      }
      const float val_w = 56.0f;
      studio_ui_label_numeric(s, right_edge, mid, 0, th->text_primary, value,
                              val_w);
      right_edge -= val_w + 4.0f;
      if (editable && has_step) {
        right_edge -= 24.0f;
        studio_ui_button(s, studio_ui_area(right_edge, row_y, 24.0f, 20.0f),
                         RULE_DECREASE, i, -1, "-", false);
        right_edge -= 4.0f;
      }
      if (editable && has_scene) {
        right_edge -= 54.0f;
        studio_ui_button(s, studio_ui_area(right_edge, row_y, 54.0f, 20.0f),
                         RULE_NEXT_SCENE, i, -1, "Scene", false);
        right_edge -= 4.0f;
      } else if (editable && has_source) {
        right_edge -= 56.0f;
        studio_ui_button(s, studio_ui_area(right_edge, row_y, 56.0f, 20.0f),
                         RULE_NEXT_SOURCE, i, -1, "Source", false);
        right_edge -= 4.0f;
      }
    } else if (editable && has_target) {
      if (has_audio) {
        right_edge -= 52.0f;
        studio_ui_button(s, studio_ui_area(right_edge, row_y, 52.0f, 20.0f),
                         RULE_NEXT_AUDIO, i, -1, "Audio", false);
        right_edge -= 3.0f;
      }
      right_edge -= 54.0f;
      studio_ui_button(s, studio_ui_area(right_edge, row_y, 54.0f, 20.0f),
                       RULE_NEXT_TARGET, i, -1, "Target", false);
      right_edge -= 3.0f;
      right_edge -= 56.0f;
      studio_ui_button(s, studio_ui_area(right_edge, row_y, 56.0f, 20.0f),
                       RULE_NEXT_SOURCE, i, -1, "Source", false);
      right_edge -= 4.0f;
    }

    const float col_gap = th->space_xs;
    const float num_right = row_r.x + 22.0f;
    const float trig_x = num_right + col_gap;
    const float trig_w = 50.0f;
    const float act_x = trig_x + trig_w + col_gap;
    const float act_w = 68.0f;
    const float detail_x = act_x + act_w + col_gap;
    const float detail_w = fmaxf(24.0f, right_edge - detail_x - col_gap);
    studio_ui_label_numeric(s, num_right, mid, 0, th->text_secondary, num,
                            18.0f);
    studio_ui_label_ui(s, trig_x, mid, 1, th->text_primary, trigger, trig_w);
    studio_ui_label_ui(s, act_x, mid, 0, th->text_secondary, action, act_w);
    studio_ui_label(s, detail_x, mid, 0, row_err ? th->stop : th->text_primary,
                    detail, detail_w);
  }
}

/** Alt panel üstündeki gerçek iki sekme (Content Drawer | Console) şeridi. */
static float bottom_panel_header_ex(Studio *s, float y, float w,
                                    bool *out_rules_utils) {
  if (out_rules_utils)
    *out_rules_utils = false;
  const StudioTheme *th = studio_theme_current();
  const float hh = STUDIO_TAB_HEIGHT;
  studio_ui_box(s, studio_ui_area(0.0f, y, w, hh), th->surface);
  studio_ui_box(s, studio_ui_area(0.0f, y, w, 1.0f), th->separator);
  studio_ui_box(s, studio_ui_area(0.0f, y + hh - 1.0f, w, 1.0f), th->separator);

  const bool console_active = s->show_log;
  studio_ui_ui_button(s, studio_ui_area(8.0f, y + 4.0f, 136.0f, 22.0f),
                      BOTTOM_TAB, 0, 6, "Content Drawer",
                      !s->hide_bottom && !console_active, false, BTN_TAB);
  studio_ui_ui_button(s, studio_ui_area(148.0f, y + 4.0f, 90.0f, 22.0f),
                      BOTTOM_TAB, 1, 15, "Console",
                      !s->hide_bottom && console_active, false, BTN_TAB);
  float next_x = 242.0f;
  if (!console_active && s->edit->diag_count > 0 && w >= 420.0f) {
    char dtxt[32];
    SDL_snprintf(dtxt, sizeof(dtxt), "Diagnostics %d", s->edit->diag_count);
    const float dw = fmaxf(98.0f, studio_ui_text_width(s, 1, dtxt) + 14.0f);
    const MtRect dr = studio_ui_area(next_x, y + 4.0f, dw, 22.0f);
    const bool hov = studio_ui_hot(s, dr, FILTER, 3);
    if (hov)
      studio_ui_rounded_box_alpha(s, dr, th->radius_control, th->hover, 1);
    studio_ui_box(s, studio_ui_area(dr.x, dr.y + 8, 4, 6), th->stop);
    studio_ui_label_ui(s, dr.x + 8.0f, dr.y + 11.0f, 1, th->text_primary, dtxt,
                       dr.width - 12.0f);
    next_x += dw + 6.0f;
  }
  studio_ui_box(s, studio_ui_area(next_x, y + 6.0f, 1.0f, 18.0f),
                th->separator);
  next_x += 6.0f;
  if (!console_active && s->filter == 4 && w >= 420.0f) {
    studio_ui_ui_button(s, studio_ui_area(next_x, y + 4.0f, 60.0f, 22.0f),
                        ANIM_VIEW_MODE, 0, -1, "Frames", s->anim_view_mode == 0,
                        false, BTN_TAB);
    studio_ui_ui_button(s,
                        studio_ui_area(next_x + 64.0f, y + 4.0f, 68.0f, 22.0f),
                        ANIM_VIEW_MODE, 1, -1, "Timeline",
                        s->anim_view_mode == 1, false, BTN_TAB);
    next_x += 138.0f;
  } else if (!console_active && s->filter == 5 && w >= 420.0f) {
    studio_ui_ui_button(s, studio_ui_area(next_x, y + 4.0f, 62.0f, 22.0f),
                        FX_VIEW_MODE, 0, -1, "Effects", s->fx_subtab == 0,
                        false, BTN_TAB);
    studio_ui_ui_button(
        s, studio_ui_area(next_x + 66.0f, y + 4.0f, 68.0f, 22.0f), FX_VIEW_MODE,
        1, -1, "Lighting", s->fx_subtab == 1, false, BTN_TAB);
    studio_ui_ui_button(
        s, studio_ui_area(next_x + 138.0f, y + 4.0f, 70.0f, 22.0f),
        FX_VIEW_MODE, 2, -1, "Particles", s->fx_subtab == 2, false, BTN_TAB);
    studio_ui_ui_button(
        s, studio_ui_area(next_x + 212.0f, y + 4.0f, 68.0f, 22.0f),
        FX_VIEW_MODE, 3, -1, "Systems", s->fx_subtab == 3, false, BTN_TAB);
    next_x += 286.0f;
  } else if (!console_active && !s->hide_bottom && s->filter == 6 &&
             w >= 560.0f && next_x + 144.0f <= w - 70.0f) {
    studio_ui_button(s, studio_ui_area(next_x, y + 4.0f, 44.0f, 22.0f),
                     RULE_CLEAR, 0, -1, "Clear", false);
    next_x += 48.0f;
    if (!s->app.playing) {
      studio_ui_button(s, studio_ui_area(next_x, y + 4.0f, 44.0f, 22.0f),
                       RULE_UNDO, 0, -1, "Undo", false);
      next_x += 48.0f;
    }
    studio_ui_button(s, studio_ui_area(next_x, y + 4.0f, 46.0f, 22.0f),
                     RULE_TRACE_TOGGLE, 0, -1, "Trace", s->rule_trace_enabled);
    next_x += 50.0f;
    if (out_rules_utils)
      *out_rules_utils = true;
  }
  return next_x;
}

float bottom_panel_header(Studio *s, float y, float w) {
  return bottom_panel_header_ex(s, y, w, NULL);
}

static bool folder_is_visible_in_tree(const Studio *s, int idx) {
  int p = s->edit->folders[idx].parent;
  while (p >= 0 && p < s->edit->folder_count) {
    if (s->edit->folders[p].collapsed)
      return false;
    p = s->edit->folders[p].parent;
  }
  return true;
}

/** Content Drawer sol sütunu: 6 kategori + gerçek klasör ağacı. */
static void drawer_sidebar(Studio *s, float y, float sh, float nav_w) {
  const StudioTheme *th = studio_theme_current();
  const float top = y + 30.0f;
  const float body_h = fmaxf(40.0f, sh - 30.0f);
  studio_ui_box(s, studio_ui_area(0.0f, top, nav_w, body_h), th->panel);
  studio_ui_box(s, studio_ui_area(nav_w, top, 1.0f, body_h), th->separator);

  static const char *const kCatNames[6] = {"All",        "Sprites", "Audio",
                                           "Animations", "Effects", "Rules"};
  static const int kCatIds[6] = {0, 1, 2, 4, 5, 6};
  const float pad = 6.0f;
  const float gap = 4.0f;
  const float cell_w = floorf((nav_w - pad * 2.0f - gap) * 0.5f);
  const float cell_h = 18.0f;
  const float cell_gap_y = 3.0f;
  const int cat_font = cell_w >= 86.0f ? 1 : 0;

  for (int c = 0; c < 6; ++c) {
    const int row = c / 2;
    const int col = c % 2;
    const float cx = pad + (float)col * (cell_w + gap);
    const float cy = top + 4.0f + (float)row * (cell_h + cell_gap_y);
    const MtRect r = studio_ui_area(cx, cy, cell_w, cell_h);
    const bool active = !s->show_log && s->filter == kCatIds[c];
    const bool hov = studio_ui_hot(s, r, FILTER, kCatIds[c]);
    const uint32_t bg = active ? (hov ? th->focus_hover : th->focus_tint)
                        : hov  ? th->hover
                               : th->surface;
    const uint32_t edge = active ? th->focus : th->border;
    studio_ui_rounded_framed(s, r, th->radius_control, bg, edge);
    if (active)
      studio_ui_left_accent_bar(s, r, th->focus);
    const float tw = studio_ui_text_width(s, cat_font, kCatNames[c]);
    const float lx = fmaxf(r.x + (active ? 6.0f : 3.0f),
                           floorf(r.x + (r.width - tw) * 0.5f));
    studio_ui_label_ui(s, lx, r.y + r.height * 0.5f, cat_font,
                       active || hov ? th->text_primary : th->text_secondary,
                       kCatNames[c], fmaxf(0.0f, r.x + r.width - lx - 2.0f));
  }

  const float sep_y = top + 67.0f;
  studio_ui_box(s, studio_ui_area(6.0f, sep_y, nav_w - 12.0f, 1.0f),
                th->separator);

  const float hdr_y = sep_y + 3.0f;
  studio_ui_label_ui(s, 8.0f, hdr_y + 7.5f, 0, th->text_muted, "Folders",
                     56.0f);

  int vis_ids[STUDIO_FOLDERS_MAX + 1];
  int vis_n = 0;
  vis_ids[vis_n++] = -1; /* All Folders */
  for (int i = 0; i < s->edit->folder_count; ++i)
    if (folder_is_visible_in_tree(s, i))
      vis_ids[vis_n++] = i;

  const float tree_top = hdr_y + 16.0f;
  const float row_h = body_h >= 170.0f ? 20.0f : 18.0f;
  const float tree_h = fmaxf(row_h, (top + body_h) - tree_top - 2.0f);
  const int max_rows = SDL_max(1, (int)(tree_h / row_h));
  const int max_scroll = SDL_max(0, vis_n - max_rows);
  s->edit->folder_scroll = SDL_clamp(s->edit->folder_scroll, 0, max_scroll);

  if (max_scroll > 0) {
    studio_ui_ui_button(s, studio_ui_area(nav_w - 40.0f, hdr_y, 16.0f, 15.0f),
                        FOLDER_SCROLL, -1, ARROW_UP, NULL, false,
                        s->edit->folder_scroll <= 0, BTN_DEFAULT);
    studio_ui_ui_button(s, studio_ui_area(nav_w - 22.0f, hdr_y, 16.0f, 15.0f),
                        FOLDER_SCROLL, 1, ARROW_DOWN, NULL, false,
                        s->edit->folder_scroll >= max_scroll, BTN_DEFAULT);
  }

  const bool asset_mode = !s->show_log && s->filter < 3;
  for (int r = 0; r < max_rows && r + s->edit->folder_scroll < vis_n; ++r) {
    const int fid = vis_ids[r + s->edit->folder_scroll];
    const float ry = tree_top + (float)r * row_h;
    const MtRect item = studio_ui_area(6.0f, ry, nav_w - 12.0f, row_h - 1.0f);
    const bool selected =
        asset_mode && (fid < 0 ? s->asset_folder[0] == '\0'
                               : SDL_strcmp(s->asset_folder,
                                            s->edit->folders[fid].path) == 0);
    if (fid < 0) {
      const bool hov = studio_ui_hot(s, item, FOLDER_SELECT, fid);
      if (selected) {
        studio_ui_rounded_framed(s, item, th->radius_control,
                                 hov ? th->focus_hover : th->focus_tint,
                                 th->focus);
        studio_ui_left_accent_bar(s, item, th->focus);
      } else if (hov) {
        studio_ui_rounded_box_alpha(s, item, th->radius_control, th->hover,
                                    1.0f);
      }
      studio_ui_label_ui(s, item.x + 8.0f, item.y + item.height * 0.5f,
                         selected ? 1 : 0,
                         selected ? th->text_primary : th->text_secondary,
                         "All Folders", item.width - 12.0f);
    } else {
      const StudioFolder *f = &s->edit->folders[fid];
      const float indent = (float)SDL_min(f->depth, 3) * 12.0f;
      float tx = item.x + 6.0f + indent;
      MtRect tog = studio_ui_area(0.0f, 0.0f, 0.0f, 0.0f);
      MtRect sel_r = item;
      if (f->has_children) {
        tog = studio_ui_area(tx - 1.0f, item.y, 13.0f, item.height);
        sel_r = studio_ui_area(
            tog.x + tog.width, item.y,
            fmaxf(12.0f, item.x + item.width - (tog.x + tog.width)),
            item.height);
      }
      const bool hov = studio_ui_hot(s, sel_r, FOLDER_SELECT, fid);
      const bool thov =
          f->has_children ? studio_ui_hot(s, tog, FOLDER_TOGGLE, fid) : false;
      if (selected) {
        studio_ui_rounded_framed(s, item, th->radius_control,
                                 hov ? th->focus_hover : th->focus_tint,
                                 th->focus);
        studio_ui_left_accent_bar(s, item, th->focus);
      } else if (hov || thov) {
        studio_ui_rounded_box_alpha(s, item, th->radius_control, th->hover,
                                    1.0f);
      }
      if (f->depth > 0) {
        const float gx = item.x + 8.0f + (float)(f->depth - 1) * 12.0f;
        studio_ui_box(s, studio_ui_area(gx, item.y, 1.0f, item.height),
                      th->separator);
        studio_ui_box(
            s, studio_ui_area(gx, item.y + item.height * 0.5f, 8.0f, 1.0f),
            selected ? th->focus : th->separator);
      }
      if (f->has_children) {
        studio_ui_chevron_icon(s, tog.x + 2.0f, tog.y + 3.0f, !f->collapsed,
                               thov || selected ? th->text_primary
                                                : th->text_secondary);
        tx += 13.0f;
      } else {
        tx += 6.0f;
      }
      studio_ui_label(s, tx, item.y + item.height * 0.5f, selected ? 1 : 0,
                      selected ? th->text_primary : th->text_secondary, f->name,
                      fmaxf(20.0f, item.x + item.width - tx - 4.0f));
    }
  }
}

static void timeline_browser(Studio *s, float rx, float ry, float rw,
                             float rh) {
  const StudioTheme *th = studio_theme_current();
  const MtEditorScene *sc =
      s->app.playing ? &s->app.preview.runtime : &s->app.scene;
  const MtEditorNode *sel_node =
      s->app.selected < sc->count ? &sc->nodes[s->app.selected] : NULL;
  const StudioNodeTimeline *nt =
      sel_node
          ? studio_timeline_bank_find_const(&s->timeline_bank, sel_node->id)
          : NULL;
  const uint32_t dur_ms = nt ? SDL_max(100U, nt->duration_ms) : 2000U;
  const bool loop = nt ? nt->loop : true;
  if (s->tl_playhead_ms > dur_ms)
    s->tl_playhead_ms = dur_ms;
  s->tl_selected_prop =
      SDL_clamp(s->tl_selected_prop, 0, (int)STUDIO_PROP_COUNT - 1);
  const StudioKeyTrack *sel_tr = nt ? &nt->tracks[s->tl_selected_prop] : NULL;
  if (!sel_tr || s->tl_selected_key < 0 || s->tl_selected_key >= sel_tr->count)
    s->tl_selected_key = -1;
  const StudioKeyframe *sel_kf = (sel_tr && s->tl_selected_key >= 0)
                                     ? &sel_tr->keys[s->tl_selected_key]
                                     : NULL;

  static const char *const kEaseNames[STUDIO_EASE_COUNT] = {"Lin", "In", "Out",
                                                            "I-O", "Step"};
  static const char *const kPropNames[STUDIO_PROP_COUNT] = {
      "Pos X", "Pos Y", "Rot", "Scale X", "Scale Y", "Visible"};

  FlowRow flow = {.left = rx + 8.0f,
                  .right = rx + rw - 8.0f,
                  .x = rx + 8.0f,
                  .y = ry + 3.0f,
                  .row_h = 20.0f,
                  .gap_x = 4.0f,
                  .gap_y = 2.0f};
  const bool editable = !s->app.playing && sel_node != NULL;
  studio_ui_ui_button(s, flow_next(&flow, 44.0f), TL_PLAY, 0, -1,
                      s->tl_playing ? "Stop" : "Play", s->tl_playing,
                      s->app.playing, s->tl_playing ? BTN_STOP : BTN_PLAY);
  studio_ui_ui_button(s, flow_next(&flow, 24.0f), TL_REWIND, 0, -1, "|<", false,
                      s->app.playing, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 48.0f), TL_ADD_KEY, 0, -1, "+ Key",
                      false, !editable, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 44.0f), TL_KEY_ALL, 0, -1, "+ All",
                      false, !editable, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 34.0f), TL_DEL_KEY, 0, -1, "Del",
                      false, !editable || !sel_kf, BTN_DEFAULT);
  char ease_lbl[16];
  SDL_snprintf(ease_lbl, sizeof(ease_lbl), "%s",
               sel_kf ? kEaseNames[sel_kf->ease] : "Ease");
  studio_ui_ui_button(s, flow_next(&flow, 42.0f), TL_EASE, 0, -1, ease_lbl,
                      sel_kf != NULL, !editable || !sel_kf, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 42.0f), TL_LOOP, 0, -1,
                      loop ? "Loop" : "Once", loop, !editable, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 38.0f), TL_DUR_DEC, 0, -1, "-0.5",
                      false, !editable || dur_ms <= 500U, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 38.0f), TL_DUR_INC, 0, -1, "+0.5",
                      false, !editable || dur_ms >= 30000U, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 40.0f), TL_SNAP, 0, -1, "Snap",
                      !s->tl_snap_off, false, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 44.0f), TL_ADD_EVENT, 0, -1, "+ Evt",
                      false, !editable, BTN_DEFAULT);

  char tc[64];
  if (sel_node)
    SDL_snprintf(tc, sizeof(tc), "%.2fs / %.2fs · %s",
                 (double)s->tl_playhead_ms / 1000.0, (double)dur_ms / 1000.0,
                 sel_node->name);
  else
    SDL_snprintf(tc, sizeof(tc), "%.2fs / %.2fs",
                 (double)s->tl_playhead_ms / 1000.0, (double)dur_ms / 1000.0);
  if (flow.right - flow.x >= 72.0f)
    studio_ui_label(s, flow.x + 4.0f, flow.y + flow.row_h * 0.5f, 0,
                    th->text_secondary, tc, flow.right - flow.x - 4.0f);

  const float grid_y = flow.y + flow.row_h + 3.0f;
  const float grid_h = fmaxf(44.0f, (ry + rh) - grid_y - 3.0f);
  const float label_w = rw >= 500.0f ? 78.0f : 64.0f;
  const float track_x = rx + 8.0f + label_w;
  const float track_w = fmaxf(120.0f, rw - label_w - 16.0f);
  const float ruler_h = 15.0f;
  const MtRect ruler = studio_ui_area(track_x, grid_y, track_w, ruler_h);
  s->tl_ruler_rect = ruler;

  /* Zaman cetveli (scrubbing). */
  const bool ruler_hov = studio_ui_hot(s, ruler, TL_RULER, 0);
  studio_ui_box(s, studio_ui_area(rx + 8.0f, grid_y, label_w - 2.0f, ruler_h),
                th->surface);
  studio_ui_label_ui(s, rx + 12.0f, grid_y + ruler_h * 0.5f, 0, th->text_muted,
                     "Track", label_w - 10.0f);
  studio_ui_box(s, ruler, ruler_hov ? th->hover : th->surface);
  studio_ui_box(s,
                studio_ui_area(track_x, grid_y + ruler_h - 1.0f, track_w, 1.0f),
                th->separator);

  const uint32_t tick_step = dur_ms <= 2000U   ? 500U
                             : dur_ms <= 6000U ? 1000U
                                               : 2000U;
  const float lanes_y = grid_y + ruler_h;
  const float lanes_h = fmaxf(36.0f, grid_h - ruler_h);
  const float lane_h = fmaxf(12.0f, floorf(lanes_h / (float)STUDIO_PROP_COUNT));
  const float total_lanes_h = lane_h * (float)STUDIO_PROP_COUNT;
  s->tl_track_area = studio_ui_area(track_x, lanes_y, track_w, total_lanes_h);

  for (uint32_t t = 0; t <= dur_ms; t += tick_step) {
    const float tx =
        track_x + 4.0f + ((float)t / (float)dur_ms) * (track_w - 8.0f);
    studio_ui_box(s, studio_ui_area(tx, grid_y + ruler_h - 5.0f, 1.0f, 5.0f),
                  th->text_muted);
    if (tx + 24.0f <= track_x + track_w) {
      char lbl[16];
      SDL_snprintf(lbl, sizeof(lbl), "%.1fs", (double)t / 1000.0);
      studio_ui_label_ui(s, tx + 2.0f, grid_y + 6.5f, 0, th->text_muted, lbl,
                         32.0f);
    }
  }

  for (int p = 0; p < STUDIO_PROP_COUNT; ++p) {
    const float ly = lanes_y + (float)p * lane_h;
    const MtRect hdr =
        studio_ui_area(rx + 8.0f, ly, label_w - 2.0f, lane_h - 1.0f);
    const bool p_sel = (p == s->tl_selected_prop);
    const bool p_hov = studio_ui_hot(s, hdr, TL_SELECT_TRACK, p);
    const bool has_k = nt && nt->tracks[p].count > 0;
    studio_ui_box(s, hdr,
                  p_sel   ? th->focus_tint
                  : p_hov ? th->hover
                          : (p % 2 == 0 ? th->panel : th->surface));
    if (p_sel)
      studio_ui_left_accent_bar(s, hdr, th->focus);
    if (has_k)
      studio_ui_box(s,
                    studio_ui_area(hdr.x + hdr.width - 7.0f,
                                   ly + lane_h * 0.5f - 2.0f, 4.0f, 4.0f),
                    th->focus);
    studio_ui_label_ui(s, hdr.x + 6.0f, ly + lane_h * 0.5f, 0,
                       p_sel ? th->text_primary : th->text_secondary,
                       kPropNames[p], label_w - 16.0f);

    const MtRect lane = studio_ui_area(track_x, ly, track_w, lane_h - 1.0f);
    studio_ui_box(s, lane,
                  p_sel ? th->surface
                        : (p % 2 == 0 ? th->background : th->panel));
    for (uint32_t t = 0; t <= dur_ms; t += tick_step) {
      const float tx =
          track_x + 4.0f + ((float)t / (float)dur_ms) * (track_w - 8.0f);
      studio_ui_box(s, studio_ui_area(tx, ly, 1.0f, lane_h - 1.0f),
                    th->separator);
    }
    if (nt) {
      const StudioKeyTrack *tr = &nt->tracks[p];
      const float ksz = fminf(9.0f, fmaxf(6.0f, lane_h - 4.0f));
      for (int k = 0; k < tr->count; ++k) {
        const StudioKeyframe *kf = &tr->keys[k];
        const uint32_t clamped_t = kf->time_ms > dur_ms ? dur_ms : kf->time_ms;
        const float kx = track_x + 4.0f +
                         ((float)clamped_t / (float)dur_ms) * (track_w - 8.0f);
        const MtRect kr = studio_ui_area(kx - ksz * 0.5f,
                                         ly + (lane_h - ksz) * 0.5f, ksz, ksz);
        const int hit_id = (p << 12) | (k & 0xFFF);
        const bool k_hov = studio_ui_hot(s, kr, TL_KEY_HIT, hit_id);
        const bool k_sel =
            (p == s->tl_selected_prop && k == s->tl_selected_key);
        const uint32_t fill = k_sel                          ? th->focus
                              : k_hov                        ? th->focus_hover
                              : kf->ease == STUDIO_EASE_STEP ? th->play
                              : kf->ease != STUDIO_EASE_LINEAR
                                  ? th->pause
                                  : th->text_secondary;
        studio_ui_rounded_framed(s, kr, 2.0f, fill,
                                 k_sel ? th->text_primary : th->border);
      }
    }
  }

  if (!sel_node) {
    studio_ui_label(s, track_x + 10.0f, lanes_y + total_lanes_h * 0.5f, 0,
                    th->text_muted,
                    "Select an object to edit its keyframe timeline.",
                    fmaxf(80.0f, track_w - 20.0f));
  }

  /* Zaman çizelgesi olay işaretçileri. */
  for (int e = 0; e < s->anim_events.count; ++e) {
    const StudioAnimEvent *ev = &s->anim_events.items[e];
    if (ev->time_ms > dur_ms)
      continue;
    const float ex = track_x + 4.0f +
                     ((float)ev->time_ms / (float)dur_ms) * (track_w - 8.0f);
    studio_ui_rounded_box_alpha(
        s, studio_ui_area(ex - 2.5f, grid_y + 2.0f, 5.0f, 9.0f), 1.0f, th->play,
        0.95f);
  }

  /* Oynatma başlığı (playhead) çizgisi ve üst şapkası. */
  const float ph_x =
      track_x + 4.0f +
      ((float)s->tl_playhead_ms / (float)dur_ms) * (track_w - 8.0f);
  const uint32_t ph_col = s->tl_playing ? th->play : th->focus;
  studio_ui_box(s, studio_ui_area(ph_x - 4.0f, grid_y, 9.0f, 5.0f), ph_col);
  studio_ui_box(
      s,
      studio_ui_area(ph_x, grid_y + 5.0f, 2.0f, ruler_h - 5.0f + total_lanes_h),
      ph_col);
}

static void anim_browser(Studio *s, float rx, float ry, float rw, float rh) {
  if (s->anim_view_mode == 1) {
    timeline_browser(s, rx, ry, rw, rh);
    return;
  }
  const StudioTheme *th = studio_theme_current();
  const MtEditorScene *sc =
      s->app.playing ? &s->app.preview.runtime : &s->app.scene;
  const MtEditorNode *sel_node =
      s->app.selected < sc->count ? &sc->nodes[s->app.selected] : NULL;
  const StudioAnimClip *clip =
      sel_node ? studio_anim_bank_find_const(&s->anim_bank, sel_node->id)
               : NULL;
  const size_t frame_count = clip ? clip->count : s->timeline.count;
  const MtAnimMode mode = clip ? clip->mode : s->timeline.mode;
  if (frame_count == 0)
    s->anim_selected = 0;
  else if (s->anim_selected < 0)
    s->anim_selected = 0;
  else if ((size_t)s->anim_selected >= frame_count)
    s->anim_selected = (int)frame_count - 1;

  const bool wide = rw >= 620.0f;
  const float btn_h = wide ? 22.0f : 20.0f;
  FlowRow flow = {.left = rx + 8.0f,
                  .right = rx + rw - 8.0f,
                  .x = rx + 8.0f,
                  .y = ry + 4.0f,
                  .row_h = btn_h,
                  .gap_x = 4.0f,
                  .gap_y = 3.0f};
  studio_ui_button(s, flow_next(&flow, 66.0f), ANIM_ADD, 0, -1, "+ Frame",
                   false);
  studio_ui_button(s, flow_next(&flow, 24.0f), ANIM_MOVE_LEFT, 0, ARROW_LEFT,
                   NULL, false);
  studio_ui_button(s, flow_next(&flow, 24.0f), ANIM_MOVE_RIGHT, 0, ARROW_RIGHT,
                   NULL, false);
  studio_ui_button(s, flow_next(&flow, 42.0f), ANIM_DEC_MS, 0, -1, "- ms",
                   false);
  studio_ui_button(s, flow_next(&flow, 44.0f), ANIM_INC_MS, 0, -1, "+ ms",
                   false);
  studio_ui_button(s, flow_next(&flow, 48.0f), ANIM_MODE, 0, -1,
                   mode == MT_ANIM_LOOP ? "Loop" : "Once",
                   mode == MT_ANIM_LOOP);
  studio_ui_ui_button(s, flow_next(&flow, 46.0f), ANIM_PLAY, 0, -1,
                      s->anim_playing ? "Stop" : "Play", s->anim_playing, false,
                      s->anim_playing ? BTN_STOP : BTN_PLAY);
  if (!s->app.playing && frame_count > 0)
    studio_ui_button(s, flow_next(&flow, 54.0f), ANIM_DELETE, 0, -1, "Delete",
                     false);

  if (!s->app.playing) {
    if (!wide) {
      flow.x = flow.left;
      flow.y += flow.row_h + flow.gap_y;
    }
    studio_ui_button(s, flow_next(&flow, 54.0f), ANIM_ADD_PNG, 0, -1, "+ PNG",
                     false);
    studio_ui_button(s, flow_next(&flow, 76.0f), ANIM_BIND_PNG, 0, -1,
                     "Bind PNG", false);
    studio_ui_button(s, flow_next(&flow, 76.0f), ANIM_NEXT_PNG, 0, -1,
                     "Next PNG", false);
    if (wide) {
      flow.x = flow.left;
      flow.y += flow.row_h + flow.gap_y;
    }
    studio_ui_button(s, flow_next(&flow, 58.0f), ANIM_ADD_ATLAS, 0, -1,
                     "+ Atlas", false);
    studio_ui_button(s, flow_next(&flow, 82.0f), ANIM_BIND_ATLAS, 0, -1,
                     "Bind Atlas", false);
    studio_ui_button(s, flow_next(&flow, 82.0f), ANIM_NEXT_ATLAS, 0, -1,
                     "Next Atlas", false);
    studio_ui_button(s, flow_next(&flow, 88.0f), ANIM_NEXT_ATLAS_FRAME, 0, -1,
                     "Next Frame", false);
    studio_ui_button(s, flow_next(&flow, 60.0f), ANIM_RELOAD_ATLAS, 0, -1,
                     "Reload", false);
    studio_ui_ui_button(s, flow_next(&flow, 48.0f), ANIM_SLICE_TOGGLE, 0, -1,
                        "Slice", s->anim_slicer_open, false, BTN_DEFAULT);
  }

  const int ai = studio_active_atlas_index(s);
  const int afi = ai >= 0 ? studio_active_atlas_frame_index(s, ai) : -1;
  int broken_atlas = -1;
  for (int k = 0; k < s->atlas_count; ++k) {
    if (s->atlases[k].broken) {
      broken_atlas = k;
      break;
    }
  }
  const float info_x =
      (flow.right - flow.x >= 110.0f) ? (flow.x + 4.0f) : flow.left;
  const float info_y = (flow.right - flow.x >= 110.0f)
                           ? (flow.y + flow.row_h * 0.5f)
                           : (flow.y + flow.row_h + 10.0f);
  const float info_w = fmaxf(60.0f, flow.right - info_x);
  if (!s->app.playing && ai >= 0 && afi >= 0) {
    const StudioAtlas *at = &s->atlases[ai];
    const StudioAtlasFrame *af = &at->frames[afi];
    studio_ui_rounded_framed(
        s, studio_ui_area(info_x, info_y - 8.0f, 18.0f, 16.0f), 3.0f,
        th->background, th->border);
    panel_thumbnail_region(
        s, af->texture, af->uv_min, af->uv_max, af->aspect,
        studio_ui_area(info_x + 1.0f, info_y - 7.0f, 16.0f, 14.0f));
    char atlas_info[192];
    SDL_snprintf(atlas_info, sizeof(atlas_info), "Atlas: %s#%s (%dx%d · %d,%d)",
                 at->name, af->id, af->w, af->h, af->x, af->y);
    studio_ui_label(s, info_x + 22.0f, info_y, 0, th->text_primary, atlas_info,
                    fmaxf(36.0f, info_w - 22.0f));
  } else if (!s->app.playing && broken_atlas >= 0) {
    s->non_color_error_drawn = true;
    char err_info[192];
    SDL_snprintf(err_info, sizeof(err_info), "[!] Broken atlas: %s",
                 s->atlases[broken_atlas].name);
    studio_ui_label(s, info_x, info_y, 0, th->stop, err_info, info_w);
  } else {
    char obj_info[192];
    const int pi = studio_active_png_index(s);
    if (sel_node && clip) {
      SDL_snprintf(obj_info, sizeof(obj_info), "Object: %s · %zu %s (%s)",
                   sel_node->name, clip->count,
                   clip->count == 1 ? "frame" : "frames",
                   clip->mode == MT_ANIM_LOOP ? "Loop" : "Once");
    } else if (sel_node && pi >= 0) {
      SDL_snprintf(obj_info, sizeof(obj_info), "Object: %s · PNG: %s",
                   sel_node->name, s->media[pi].name);
    } else if (sel_node) {
      SDL_snprintf(obj_info, sizeof(obj_info), "Object: %s · No clip",
                   sel_node->name);
    } else {
      SDL_strlcpy(obj_info, "No object selected (scene timeline)",
                  sizeof(obj_info));
    }
    studio_ui_label(s, info_x, info_y, 0,
                    sel_node ? th->text_primary : th->text_secondary, obj_info,
                    info_w);
  }

  if (!s->app.playing && s->anim_slicer_open) {
    const float sy = fmaxf(flow.y + flow.row_h, info_y + 9.0f) + 4.0f;
    FlowRow sf = {.left = rx + 8.0f,
                  .right = rx + rw - 8.0f,
                  .x = rx + 8.0f,
                  .y = sy,
                  .row_h = 22.0f,
                  .gap_x = 4.0f,
                  .gap_y = 4.0f};
    studio_ui_ui_button(s, flow_next(&sf, 72.0f), ANIM_SLICE_PNG, 0, -1,
                        "Slice PNG", false, false, BTN_PLAY);
    studio_ui_ui_button(s, flow_next(&sf, 36.0f), ANIM_SLICE_CW, -1, -1, "CW -",
                        false, false, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&sf, 36.0f), ANIM_SLICE_CW, 1, -1, "CW +",
                        false, false, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&sf, 36.0f), ANIM_SLICE_CH, -1, -1, "CH -",
                        false, false, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&sf, 36.0f), ANIM_SLICE_CH, 1, -1, "CH +",
                        false, false, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&sf, 40.0f), ANIM_SLICE_MARGIN, -1, -1,
                        "Mrg-", false, false, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&sf, 40.0f), ANIM_SLICE_MARGIN, 1, -1,
                        "Mrg+", false, false, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&sf, 40.0f), ANIM_SLICE_SPACING, -1, -1,
                        "Spc-", false, false, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&sf, 40.0f), ANIM_SLICE_SPACING, 1, -1,
                        "Spc+", false, false, BTN_DEFAULT);
    char sl_info[128];
    const int pi = studio_active_png_index(s);
    SDL_snprintf(sl_info, sizeof(sl_info),
                 "Grid %dx%d · margin %d · spacing %d · PNG: %s",
                 s->atlas_slice_w, s->atlas_slice_h, s->atlas_slice_margin,
                 s->atlas_slice_spacing,
                 pi >= 0 ? s->media[pi].name : "(none)");
    studio_ui_label(s, rx + 10.0f, sf.y + sf.row_h + 14.0f, 0,
                    th->text_secondary, sl_info, fmaxf(80.0f, rw - 20.0f));
    return;
  }
  const float cards_top = fmaxf(flow.y + flow.row_h, info_y + 9.0f) + 4.0f;
  const float cards_avail_h = (ry + rh) - cards_top - 4.0f;
  if (!frame_count) {
    const char *empty_msg =
        clip       ? "Clip is empty. Click + PNG or + Atlas to add frames."
        : sel_node ? "Click + PNG, + Atlas, or + Frame to add frames."
                   : "Click + Frame to add a timeline frame.";
    studio_ui_label(s, rx + 10.0f,
                    cards_top + fminf(24.0f, cards_avail_h * 0.5f), 0,
                    th->text_muted, empty_msg, fmaxf(80.0f, rw - 20.0f));
    return;
  }

  bool rt_active = false;
  size_t rt_current = 0;
  if (s->app.playing && clip) {
    for (int k = 0; k < s->anim_runtime_count; ++k) {
      if (s->anim_runtime[k].node_id == clip->node_id &&
          s->anim_runtime[k].active) {
        rt_active = true;
        rt_current = s->anim_runtime[k].state.current;
        break;
      }
    }
  }

  const float card_w = 78.0f;
  const float card_gap = 6.0f;
  const float card_h = SDL_clamp(cards_avail_h, 44.0f, 68.0f);
  const int cols =
      SDL_max(1, (int)((rw - 16.0f + card_gap) / (card_w + card_gap)));
  const int max_anim_scroll = SDL_max(0, (int)frame_count - cols);
  s->anim_scroll = SDL_clamp(s->anim_scroll, 0, max_anim_scroll);
  if (max_anim_scroll > 0) {
    const float head_y = ry - 26.0f;
    studio_ui_ui_button(
        s, studio_ui_area(rx + rw - 62.0f, head_y, 26.0f, 22.0f), ANIM_SCROLL,
        -1, ARROW_LEFT, NULL, false, s->anim_scroll <= 0, BTN_DEFAULT);
    studio_ui_ui_button(s,
                        studio_ui_area(rx + rw - 32.0f, head_y, 26.0f, 22.0f),
                        ANIM_SCROLL, 1, ARROW_RIGHT, NULL, false,
                        s->anim_scroll >= max_anim_scroll, BTN_DEFAULT);
  }
  const float thumb_h = card_h >= 64.0f ? 30.0f : 24.0f;
  const float title_dy = card_h >= 64.0f ? 42.0f : 36.0f;
  const float dur_dy = card_h >= 64.0f ? 56.0f : 49.0f;

  for (int slot = 0;
       slot < cols && (size_t)(s->anim_scroll + slot) < frame_count; ++slot) {
    const size_t j = (size_t)(s->anim_scroll + slot);
    const MtAnimFrame f = clip ? clip->frames[j] : s->timeline.frames[j];
    const MtRect card =
        studio_ui_area(rx + 8.0f + (float)slot * (card_w + card_gap), cards_top,
                       card_w, card_h);
    const bool hover = studio_ui_hot(s, card, ANIM_SELECT, (int)j);
    const bool active =
        s->app.playing ? (rt_active && rt_current == j)
                       : (s->anim_playing &&
                          ((clip && s->anim_preview_node_id == clip->node_id) ||
                           (!clip && s->anim_preview_node_id == 0)) &&
                          s->anim_state.current == j);
    const bool sel = (int)j == s->anim_selected;
    char t2[24];
    SDL_snprintf(t2, sizeof(t2), "%llu ms",
                 (unsigned long long)(f.duration_ns / UINT64_C(1000000)));
    if (clip) {
      const StudioAnimFrameSource *src = &clip->sources[j];
      if (src->kind == STUDIO_ANIM_SRC_ATLAS_ID) {
        const StudioAtlasFrame *af = studio_atlas_find_frame(
            s, src->data.atlas.atlas_path, src->data.atlas.frame_id);
        const bool miss = !af || !af->texture.id;
        if (miss)
          s->non_color_error_drawn = true;
        studio_ui_rounded_framed(s, card, th->radius_card,
                                 active  ? th->play_tint
                                 : sel   ? th->focus_tint
                                 : hover ? th->hover
                                         : th->surface,
                                 miss     ? th->stop
                                 : active ? th->play
                                 : sel    ? th->focus
                                          : th->border);
        if (sel || active)
          studio_ui_left_accent_bar(s, card, active ? th->play : th->focus);
        studio_ui_rounded_framed(s,
                                 studio_ui_area(card.x + 5.0f, card.y + 4.0f,
                                                card_w - 10.0f, thumb_h),
                                 th->radius_control, th->background,
                                 miss ? th->stop : th->border);
        if (af)
          panel_thumbnail_region(
              s, af->texture, af->uv_min, af->uv_max, af->aspect,
              studio_ui_area(card.x + 7.0f, card.y + 6.0f, card_w - 14.0f,
                             thumb_h - 4.0f));
        else
          studio_ui_icon_sm(s, 13, card.x + (card_w - th->icon_sm) * 0.5f,
                            card.y + 4.0f + (thumb_h - th->icon_sm) * 0.5f,
                            th->stop);
        studio_ui_label(s, card.x + 6.0f, card.y + title_dy, 1,
                        miss ? th->stop : th->text_primary,
                        miss ? "[!] Missing" : af->id, card_w - 12.0f);
        studio_ui_label_numeric(
            s, card.x + card.width - 6.0f, card.y + dur_dy, 0,
            active ? th->text_primary : th->text_secondary, t2, card_w - 12.0f);
      } else {
        Media *fm = src->kind == STUDIO_ANIM_SRC_PNG_PATH
                        ? studio_find(s, src->data.png.path)
                        : NULL;
        const bool miss = src->kind == STUDIO_ANIM_SRC_PNG_PATH &&
                          (!fm || fm->broken || fm->audio || !fm->texture.id);
        if (miss)
          s->non_color_error_drawn = true;
        studio_ui_rounded_framed(s, card, th->radius_card,
                                 active  ? th->play_tint
                                 : sel   ? th->focus_tint
                                 : hover ? th->hover
                                         : th->surface,
                                 miss     ? th->stop
                                 : active ? th->play
                                 : sel    ? th->focus
                                          : th->border);
        if (sel || active)
          studio_ui_left_accent_bar(s, card, active ? th->play : th->focus);
        studio_ui_rounded_framed(s,
                                 studio_ui_area(card.x + 5.0f, card.y + 4.0f,
                                                card_w - 10.0f, thumb_h),
                                 th->radius_control, th->background,
                                 miss ? th->stop : th->border);
        panel_thumbnail(s, fm,
                        studio_ui_area(card.x + 7.0f, card.y + 6.0f,
                                       card_w - 14.0f, thumb_h - 4.0f));
        studio_ui_label(s, card.x + 6.0f, card.y + title_dy, 1,
                        miss ? th->stop : th->text_primary,
                        miss ? "[!] Missing" : (fm ? fm->name : "Frame"),
                        card_w - 12.0f);
        studio_ui_label_numeric(
            s, card.x + card.width - 6.0f, card.y + dur_dy, 0,
            active ? th->text_primary : th->text_secondary, t2, card_w - 12.0f);
      }
    } else {
      studio_ui_rounded_framed(s, card, th->radius_card,
                               active  ? th->play_tint
                               : sel   ? th->focus_tint
                               : hover ? th->hover
                                       : th->surface,
                               active ? th->play
                               : sel  ? th->focus
                                      : th->border);
      if (sel || active)
        studio_ui_left_accent_bar(s, card, active ? th->play : th->focus);
      char t1[24];
      SDL_snprintf(t1, sizeof(t1), "Frame %u", f.frame_index);
      studio_ui_label(s, card.x + 8.0f, card.y + card_h * 0.36f, 1,
                      th->text_primary, t1, card_w - 14.0f);
      studio_ui_label_numeric(
          s, card.x + card.width - 8.0f, card.y + card_h * 0.72f, 0,
          active ? th->text_primary : th->text_secondary, t2, card_w - 14.0f);
    }
  }
}

static void lighting_browser(Studio *s, float rx, float ry, float rw,
                             float rh) {
  const StudioTheme *th = studio_theme_current();
  const StudioLightingState *st = &s->lighting;
  static const char *const kShaderNames[STUDIO_SHADER_COUNT] = {
      "None", "Vignette", "Sunset", "Night", "Sepia", "Noir", "Bloom", "CRT"};
  if (st->count <= 0)
    s->selected_light = -1;
  else if (s->selected_light < 0 || s->selected_light >= st->count)
    s->selected_light = 0;
  const StudioLight *sel =
      (s->selected_light >= 0 && s->selected_light < st->count)
          ? &st->lights[s->selected_light]
          : NULL;
  const bool editable = !s->app.playing;

  FlowRow flow = {.left = rx + 8.0f,
                  .right = rx + rw - 8.0f,
                  .x = rx + 8.0f,
                  .y = ry + 4.0f,
                  .row_h = 21.0f,
                  .gap_x = 4.0f,
                  .gap_y = 3.0f};
  studio_ui_ui_button(s, flow_next(&flow, 66.0f), LIGHT_TOGGLE, 0, -1,
                      st->enabled ? "Light On" : "Light Off", st->enabled,
                      !editable, st->enabled ? BTN_PLAY : BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 62.0f), LIGHT_SHADOWS, 0, -1,
                      "Shadows", st->shadows_enabled, !editable, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 44.0f), LIGHT_AMBIENT_DEC, 0, -1,
                      "Amb -", false, !editable, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 44.0f), LIGHT_AMBIENT_INC, 0, -1,
                      "Amb +", false, !editable, BTN_DEFAULT);
  char sh_lbl[28];
  SDL_snprintf(sh_lbl, sizeof(sh_lbl), "Shd:%s",
               kShaderNames[SDL_clamp((int)st->shader_preset, 0,
                                      (int)STUDIO_SHADER_COUNT - 1)]);
  studio_ui_ui_button(s, flow_next(&flow, 94.0f), SHADER_PRESET, 0, -1, sh_lbl,
                      st->shader_preset != STUDIO_SHADER_NONE, !editable,
                      BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 56.0f), SHADER_GPU_FX, 0, -1,
                      "GPU FX", st->gpu_post_fx, !editable, BTN_DEFAULT);

  char amb_info[40];
  SDL_snprintf(amb_info, sizeof(amb_info), "Amb %d%% · %d %s",
               (int)lroundf(st->ambient * 100.0f), st->count,
               st->count == 1 ? "light" : "lights");
  if (flow.right - flow.x >= 96.0f)
    studio_ui_label(s, flow.x + 4.0f, flow.y + flow.row_h * 0.5f, 0,
                    th->text_secondary, amb_info, flow.right - flow.x - 4.0f);

  flow.x = flow.left;
  flow.y += flow.row_h + flow.gap_y;
  studio_ui_ui_button(s, flow_next(&flow, 56.0f), LIGHT_ADD_POINT, 0, -1,
                      "+ Point", false, !editable, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 48.0f), LIGHT_ADD_DIR, 0, -1, "+ Sun",
                      false, !editable, BTN_DEFAULT);
  studio_ui_ui_button(
      s, flow_next(&flow, 58.0f), LIGHT_BIND_NODE, 0, -1, "Bind Sel",
      sel && sel->node_id != 0,
      !editable || !sel || s->app.selected >= s->app.scene.count, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 46.0f), LIGHT_COLOR, 0, -1, "Color",
                      false, !editable || !sel, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 42.0f), LIGHT_RAD_DEC, 0, -1, "R -",
                      false, !editable || !sel, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 42.0f), LIGHT_RAD_INC, 0, -1, "R +",
                      false, !editable || !sel, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 40.0f), LIGHT_INT_DEC, 0, -1, "I -",
                      false, !editable || !sel, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 40.0f), LIGHT_INT_INC, 0, -1, "I +",
                      false, !editable || !sel, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 44.0f), LIGHT_CAST, 0, -1, "Cast",
                      sel && sel->cast_shadows, !editable || !sel, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 36.0f), LIGHT_DEL, 0, -1, "Del",
                      false, !editable || !sel, BTN_DEFAULT);

  const float cards_y = flow.y + flow.row_h + 6.0f;
  const float cards_h = fmaxf(32.0f, (ry + rh) - cards_y - 4.0f);
  if (st->count <= 0) {
    studio_ui_label(
        s, rx + 10.0f, cards_y + fminf(20.0f, cards_h * 0.5f), 0,
        th->text_muted,
        "Click + Point or + Sun to add a 2D light, then enable Light On.",
        fmaxf(80.0f, rw - 20.0f));
    return;
  }
  const float cw = 116.0f;
  const float cgap = 6.0f;
  const float ch = SDL_clamp(cards_h, 36.0f, 52.0f);
  const int max_cols = SDL_max(1, (int)((rw - 16.0f + cgap) / (cw + cgap)));
  for (int i = 0; i < st->count && i < max_cols; ++i) {
    const StudioLight *l = &st->lights[i];
    const MtRect card =
        studio_ui_area(rx + 8.0f + (float)i * (cw + cgap), cards_y, cw, ch);
    const bool hov = studio_ui_hot(s, card, LIGHT_SELECT, i);
    const bool is_sel = (i == s->selected_light);
    studio_ui_rounded_framed(s, card, th->radius_card,
                             is_sel ? th->focus_tint
                             : hov  ? th->hover
                                    : th->surface,
                             is_sel ? th->focus : th->border);
    if (is_sel)
      studio_ui_left_accent_bar(s, card, th->focus);
    studio_ui_rounded_framed(
        s, studio_ui_area(card.x + 7.0f, card.y + 7.0f, 12.0f, 12.0f), 3.0f,
        l->color_hex, th->border);
    char l1[28], l2[32];
    SDL_snprintf(l1, sizeof(l1), "%s #%d%s",
                 l->kind == STUDIO_LIGHT_DIRECTIONAL ? "Sun" : "Point", i + 1,
                 l->node_id ? "*" : "");
    SDL_snprintf(l2, sizeof(l2), "R%.1f · I%.1f%s", (double)l->radius,
                 (double)l->intensity, l->cast_shadows ? " · Sh" : "");
    studio_ui_label_ui(s, card.x + 24.0f, card.y + 13.0f, 1, th->text_primary,
                       l1, cw - 30.0f);
    studio_ui_label_ui(s, card.x + 8.0f, card.y + ch - 11.0f, 0,
                       th->text_secondary, l2, cw - 16.0f);
  }
}

static void particles_browser(Studio *s, float rx, float ry, float rw,
                              float rh) {
  const StudioTheme *th = studio_theme_current();
  const bool editable = !s->app.playing;
  const bool has_em = s->particle_bank.emitter_count > 0;
  if (has_em && (s->selected_emitter < 0 ||
                 s->selected_emitter >= s->particle_bank.emitter_count))
    s->selected_emitter = 0;
  FlowRow flow = {.left = rx + 8.0f,
                  .right = rx + rw - 8.0f,
                  .x = rx + 8.0f,
                  .y = ry + 6.0f,
                  .row_h = 22.0f,
                  .gap_x = 4.0f,
                  .gap_y = 4.0f};
  static const char *const kPresetBtns[STUDIO_PARTICLE_PRESET_COUNT] = {
      "+ Fire", "+ Smoke", "+ Sparks", "+ Rain", "+ Explode"};
  for (int p = 0; p < STUDIO_PARTICLE_PRESET_COUNT; ++p)
    studio_ui_ui_button(s, flow_next(&flow, p == 4 ? 72.0f : 62.0f),
                        PARTICLE_ADD_PRESET, p, -1, kPresetBtns[p], false,
                        !editable, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 48.0f), PARTICLE_BURST_ALL, 0, -1,
                      "Burst", false, !has_em, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 52.0f), PARTICLE_ATTACH, 0, -1,
                      "Attach", false, !editable || !has_em, BTN_DEFAULT);
  const bool sel_loop =
      has_em && s->particle_bank.emitters[s->selected_emitter].looping;
  studio_ui_ui_button(s, flow_next(&flow, 46.0f), PARTICLE_TOGGLE_LOOP, 0, -1,
                      "Loop", sel_loop, !editable || !has_em, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 38.0f), PARTICLE_REMOVE, 0, -1, "Del",
                      false, !editable || !has_em, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 48.0f), PARTICLE_CLEAR, 0, -1,
                      "Clear", false, !editable || !has_em, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 56.0f), PARTICLE_PREVIEW_TOGGLE, 0,
                      -1, "Preview", s->particle_edit_preview, !has_em,
                      BTN_DEFAULT);
  if (has_em) {
    flow.x = flow.left;
    flow.y += flow.row_h + flow.gap_y;
    static const char *const kParamLbls[10] = {
        "Rate-", "Rate+", "Life-", "Life+", "Spd-",
        "Spd+",  "Grav-", "Grav+", "Size-", "Size+"};
    for (int k = 0; k < 10; ++k)
      studio_ui_ui_button(s, flow_next(&flow, 42.0f), PARTICLE_PARAM, k, -1,
                          kParamLbls[k], false, !editable, BTN_DEFAULT);
  }

  const float cards_y = flow.y + flow.row_h + 6.0f;
  const float cards_h = fmaxf(32.0f, (ry + rh) - cards_y - 4.0f);
  if (!has_em) {
    studio_ui_label(
        s, rx + 10.0f, cards_y + fminf(20.0f, cards_h * 0.5f), 0,
        th->text_muted,
        "Add a 2D particle emitter preset; click Burst to preview live.",
        fmaxf(80.0f, rw - 20.0f));
    return;
  }
  static const char *const kPresetNames[STUDIO_PARTICLE_PRESET_COUNT] = {
      "Fire", "Smoke", "Sparks", "Rain", "Explosion"};
  const float cw = 120.0f;
  const float cgap = 6.0f;
  const float ch = SDL_clamp(cards_h, 36.0f, 52.0f);
  const int max_cols = SDL_max(1, (int)((rw - 16.0f + cgap) / (cw + cgap)));
  for (int i = 0; i < s->particle_bank.emitter_count && i < max_cols; ++i) {
    const StudioParticleEmitter *em = &s->particle_bank.emitters[i];
    const MtRect card =
        studio_ui_area(rx + 8.0f + (float)i * (cw + cgap), cards_y, cw, ch);
    const bool sel = (i == s->selected_emitter);
    const bool hov = studio_ui_hot(s, card, PARTICLE_SELECT, i);
    studio_ui_rounded_framed(s, card, th->radius_card,
                             sel ? th->focus_tint
                                 : (hov ? th->hover : th->surface),
                             sel ? th->focus : th->border);
    studio_ui_left_accent_bar(s, card, sel ? th->focus : th->border);
    const char *pname =
        (em->preset >= 0 && em->preset < STUDIO_PARTICLE_PRESET_COUNT)
            ? kPresetNames[em->preset]
            : "Emitter";
    char l1[32], l2[36];
    SDL_snprintf(l1, sizeof(l1), "%s #%d%s", pname, i + 1,
                 em->node_id ? "*" : "");
    SDL_snprintf(l2, sizeof(l2), "%.0f/s · %s", (double)em->rate,
                 em->looping ? "Loop" : "One");
    studio_ui_label_ui(s, card.x + 10.0f, card.y + 13.0f, 1, th->text_primary,
                       l1, cw - 16.0f);
    studio_ui_label_ui(s, card.x + 10.0f, card.y + ch - 11.0f, 0,
                       th->text_secondary, l2, cw - 16.0f);
  }
}

static void systems_browser(Studio *s, float rx, float ry, float rw, float rh) {
  const StudioTheme *th = studio_theme_current();
  const bool editable = !s->app.playing;
  const int page = SDL_clamp(s->sys_page, 0, 6);
  s->sys_page = page;

  /* Satır 1: 7 kompakt 2D Workbench alt-sekmesi. */
  static const char *const kTabLabels[7] = {"Input",   "HUD", "Audio", "Cam",
                                            "AI/Feel", "C23", "Debug"};
  static const float kTabWidths[7] = {48.0f, 44.0f, 50.0f, 44.0f,
                                      58.0f, 40.0f, 52.0f};
  FlowRow tabs = {.left = rx + 8.0f,
                  .right = rx + rw - 8.0f,
                  .x = rx + 8.0f,
                  .y = ry + 4.0f,
                  .row_h = 20.0f,
                  .gap_x = 4.0f,
                  .gap_y = 2.0f};
  for (int t = 0; t < 7; ++t) {
    studio_ui_ui_button(s, flow_next(&tabs, kTabWidths[t]), SYS_PAGE, t, -1,
                        kTabLabels[t], page == t, false, BTN_TAB);
  }

  /* Satır 2: Seçili sayfa kontrolleri. */
  FlowRow flow = {.left = rx + 8.0f,
                  .right = rx + rw - 8.0f,
                  .x = rx + 8.0f,
                  .y = tabs.y + tabs.row_h + 6.0f,
                  .row_h = 22.0f,
                  .gap_x = 4.0f,
                  .gap_y = 4.0f};
  char summary[192] = "";
  if (page == 0) {
    const int n_act = s->input_map.count < 9 ? s->input_map.count : 9;
    for (int a_i = 0; a_i < n_act; ++a_i) {
      const StudioInputAction *act = &s->input_map.items[a_i];
      const char *kname =
          act->key_primary ? SDL_GetScancodeName((SDL_Scancode)act->key_primary)
                           : "-";
      if (!kname || !kname[0])
        kname = "-";
      char lbl[24];
      SDL_snprintf(lbl, sizeof lbl, "%.5s:%.5s", act->name, kname);
      studio_ui_ui_button(s, flow_next(&flow, 72.0f), SYS_INPUT_REBIND, a_i, -1,
                          lbl, s->rebind_action_idx == a_i, !editable,
                          BTN_DEFAULT);
    }
    studio_ui_ui_button(s, flow_next(&flow, 48.0f), SYS_INPUT_ADD, 0, -1,
                        "+ Act", false, !editable, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 66.0f), SYS_INPUT_DEADZONE, 0, -1,
                        "Deadzone", false, !editable, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 52.0f), SYS_INPUT_RESET, 0, -1,
                        "Reset", false, !editable, BTN_DEFAULT);
    const float dz =
        s->input_map.count > 0 ? s->input_map.items[0].deadzone : 0.2f;
    SDL_snprintf(
        summary, sizeof summary,
        s->rebind_action_idx >= 0
            ? "Press a key to bind action (ESC cancels)..."
            : "Actions:%d%s  Deadzone:%.2f  Click action to rebind key.",
        s->input_map.count, s->input_map.gamepad_connected ? " [Gamepad]" : "",
        (double)dz);
  } else if (page == 1) {
    studio_ui_ui_button(s, flow_next(&flow, 60.0f), SYS_UI_PREVIEW, 0, -1,
                        "Preview", s->hud_edit_preview, false, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 52.0f), SYS_UI_ADD, 0, -1, "+ Bar",
                        false, !editable, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 52.0f), SYS_UI_ADD, 1, -1, "+ Btn",
                        false, !editable, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 52.0f), SYS_UI_ADD, 3, -1, "+ Lbl",
                        false, !editable, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 48.0f), SYS_UI_SELECT, 0, -1,
                        "Next", false, s->game_ui.count <= 0, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 58.0f), SYS_UI_ANCHOR, 0, -1,
                        "Anchor", false, !editable || s->game_ui.count <= 0,
                        BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 72.0f), SYS_UI_BIND_SCORE, 0, -1,
                        "Bind Score", false, !editable || s->game_ui.count <= 0,
                        BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 48.0f), SYS_UI_ADD, 2, -1, "Clear",
                        false, !editable || s->game_ui.count <= 0, BTN_DEFAULT);
    const bool is_tr = SDL_strcmp(s->game_ui.i18n.active_locale, "tr") == 0;
    studio_ui_ui_button(s, flow_next(&flow, 36.0f), SYS_UI_LOCALE, 0, -1,
                        is_tr ? "TR" : "EN", is_tr, !editable, BTN_DEFAULT);
    char ts_lbl[12];
    SDL_snprintf(
        ts_lbl, sizeof ts_lbl, "%.2gx",
        (double)(s->game_ui.text_scale > 0.1f ? s->game_ui.text_scale : 1.0f));
    studio_ui_ui_button(s, flow_next(&flow, 44.0f), SYS_UI_TEXT_SCALE, 0, -1,
                        ts_lbl, s->game_ui.text_scale > 1.05f, !editable,
                        BTN_DEFAULT);
    static const char *const kAspects[4] = {"Auto", "16:9", "4:3", "9:16"};
    const int asp = SDL_clamp(s->hud_preview_aspect, 0, 3);
    studio_ui_ui_button(s, flow_next(&flow, 46.0f), SYS_UI_ASPECT, 0, -1,
                        kAspects[asp], asp != 0, false, BTN_DEFAULT);
    if (s->game_ui.count > 0) {
      const int wi = SDL_clamp(s->selected_ui_widget, 0, s->game_ui.count - 1);
      const StudioUiWidget *uw = &s->game_ui.items[wi];
      SDL_snprintf(
          summary, sizeof summary, "HUD:%d  Lang:%s  Scale:%.2gx  Sel:%s (%s)",
          s->game_ui.count, is_tr ? "TR" : "EN",
          (double)(s->game_ui.text_scale > 0.1f ? s->game_ui.text_scale : 1.0f),
          uw->name, studio_ui_anchor_name(uw->anchor));
    } else {
      SDL_snprintf(summary, sizeof summary,
                   "Lang:%s  Scale:%.2gx  Add + Bar, + Btn, or + Lbl.",
                   is_tr ? "TR" : "EN",
                   (double)(s->game_ui.text_scale > 0.1f ? s->game_ui.text_scale
                                                         : 1.0f));
    }
  } else if (page == 2) {
    static const char *const kCueNames[5] = {"Jump", "Hit", "Music", "Click",
                                             "Step"};
    const int sel_bus =
        SDL_clamp(s->selected_audio_bus, 0, STUDIO_BUS_COUNT - 1);
    const int cp = SDL_clamp(s->selected_audio_cue_preset, 0, 4);
    const int ci = studio_audio_mixer_find_cue(&s->audio_mixer, kCueNames[cp]);
    const bool cue_loop = ci >= 0 && s->audio_mixer.cues[ci].loop;
    char cue_lbl[20];
    SDL_snprintf(cue_lbl, sizeof cue_lbl, "Cue:%s", kCueNames[cp]);
    studio_ui_ui_button(s, flow_next(&flow, 42.0f), SYS_AUDIO_VOL_STEP, -1, -1,
                        "Vol-", false, !editable, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 42.0f), SYS_AUDIO_VOL_STEP, 1, -1,
                        "Vol+", false, !editable, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 46.0f), SYS_AUDIO_MUTE, sel_bus, -1,
                        "Mute", s->audio_mixer.buses[sel_bus].muted, false,
                        BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 44.0f), SYS_AUDIO_SOLO, sel_bus, -1,
                        "Solo", s->audio_mixer.buses[sel_bus].solo, !editable,
                        BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 44.0f), SYS_AUDIO_FADE, sel_bus, -1,
                        "Fade", false, false, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 44.0f), SYS_AUDIO_DUCK, 0, -1,
                        "Duck", s->audio_mixer.duck_music, !editable,
                        BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 72.0f), SYS_AUDIO_CUE_PRESET, 0, -1,
                        cue_lbl, false, false, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 44.0f), SYS_AUDIO_BIND_CUE, 0, -1,
                        "Bind", false, !editable, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 44.0f), SYS_AUDIO_CUE_LOOP, 0, -1,
                        "Loop", cue_loop, !editable || ci < 0, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 56.0f), SYS_AUDIO_TEST, 0, -1,
                        "Test 2D", false, false, BTN_DEFAULT);
    SDL_snprintf(
        summary, sizeof summary,
        "Mst:%d%%  Mus:%d%%  SFX:%d%%  UI:%d%%  Cues:%d  Trig:%u%s",
        (int)roundf(s->audio_mixer.buses[STUDIO_BUS_MASTER].volume * 100.0f),
        (int)roundf(s->audio_mixer.buses[STUDIO_BUS_MUSIC].volume * 100.0f),
        (int)roundf(s->audio_mixer.buses[STUDIO_BUS_SFX].volume * 100.0f),
        (int)roundf(s->audio_mixer.buses[STUDIO_BUS_UI].volume * 100.0f),
        s->audio_mixer.cue_count, (unsigned)s->audio_mixer.cues_triggered,
        s->audio_mixer.duck_music ? "  Duck" : "");
  } else if (page == 3) {
    studio_ui_ui_button(s, flow_next(&flow, 56.0f), SYS_CAM_TOGGLE, 0, -1,
                        "Follow", s->camera2d.follow_node_id != 0, !editable,
                        BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 72.0f), SYS_CAM_TOGGLE, 1, -1,
                        "Pixel-Perf", s->camera2d.pixel_perfect, !editable,
                        BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 58.0f), SYS_CAM_TOGGLE, 2, -1,
                        "Bounds", s->camera2d.use_bounds, !editable,
                        BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 64.0f), SYS_CAM_DAMPING, 0, -1,
                        "Damping", false, !editable, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 52.0f), SYS_CAM_TOGGLE, 3, -1,
                        "Shake", false, false, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 72.0f), SYS_CAM_TOGGLE, 4, -1,
                        "+ Parallax", s->camera2d.parallax_count > 0, !editable,
                        BTN_DEFAULT);
    studio_ui_ui_button(
        s, flow_next(&flow, 58.0f), SYS_CAM_CLEAR_PARALLAX, 0, -1, "Clr Par",
        false, !editable || s->camera2d.parallax_count <= 0, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 40.0f), SYS_CAM_DEADZONE, -1, -1,
                        "DZ -", false, !editable, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 40.0f), SYS_CAM_DEADZONE, 1, -1,
                        "DZ +", false, !editable, BTN_DEFAULT);
    SDL_snprintf(summary, sizeof summary,
                 "Cam:%s  Pixel:%s  Bounds:%s  Damp:%.1f  DZ:%.2f  Parallax:%d",
                 s->camera2d.follow_node_id ? "Follow" : "Free",
                 s->camera2d.pixel_perfect ? "ON" : "OFF",
                 s->camera2d.use_bounds ? "ON" : "OFF",
                 (double)s->camera2d.damping, (double)s->camera2d.deadzone.x,
                 s->camera2d.parallax_count);
  } else if (page == 4) {
    static const char *const kMatNames[4] = {"Default", "Ice", "Bouncy",
                                             "Sticky"};
    studio_ui_ui_button(s, flow_next(&flow, 52.0f), SYS_FSM_ACTION, 0, -1,
                        "+ FSM", s->fsm_bank.count > 0, !editable, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 64.0f), SYS_PHYS_MAT, 0, -1,
                        "Material", s->phys_material != STUDIO_PMAT_DEFAULT,
                        !editable, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 58.0f), SYS_NAV_TOGGLE, 0, -1,
                        "A* Nav", s->nav_active, false, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 60.0f), SYS_SKEL_ADD, 0, -1,
                        "+ Bones", s->skeleton.count > 0, !editable,
                        BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 60.0f), SYS_SAVE_SLOT, 0, -1,
                        "Save F5", false, false, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 60.0f), SYS_LOAD_SLOT, 0, -1,
                        "Load F6", false, false, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 48.0f), SYS_AI_ADD, 0, -1, "+ AI",
                        s->ai_bank.count > 0, !editable, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 64.0f), SYS_AI_MODE, 0, -1,
                        "AI Mode", s->ai_bank.count > 0,
                        !editable || s->ai_bank.count == 0, BTN_DEFAULT);
    const int mi = SDL_clamp((int)s->phys_material, 0, 3);
    SDL_snprintf(
        summary, sizeof summary,
        "FSM:%d  AI:%d  Mat:%s  A*:%s (len=%d)  Bones:%d  QuickSave:%s",
        s->fsm_bank.count, s->ai_bank.count, kMatNames[mi],
        s->nav_active ? "ON" : "OFF", s->nav_path_len, s->skeleton.count,
        s->quick_save_valid ? "ready" : "empty");
  } else if (page == 5) {
    studio_ui_ui_button(s, flow_next(&flow, 64.0f), SYS_C23_INIT, 0, -1,
                        "Init C23", false, !s->has_project || !editable,
                        BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 98.0f), SYS_C23_BUILD, 0, -1,
                        "Build & Reload", s->hot_module.loaded, !s->has_project,
                        BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 56.0f), SYS_C23_UNLOAD, 0, -1,
                        "Unload", false, !s->hot_module.loaded, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 58.0f), SYS_VM_INIT, 0, -1,
                        "Init VM", false, !s->has_project || !editable,
                        BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 56.0f), SYS_VM_RUN, 0, -1, "Run VM",
                        s->script_vm.loaded,
                        !s->script_vm.loaded && !s->has_project, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 54.0f), SYS_HOT_WATCH, 0, -1,
                        "Watch", s->hot_watch_enabled, false, BTN_DEFAULT);
    if (s->script_vm.last_error[0]) {
      SDL_snprintf(summary, sizeof summary, "C23 gen=%u  Watch:%s  VM err: %s",
                   (unsigned)s->hot_module.reload_generation,
                   s->hot_watch_enabled ? "ON" : "OFF",
                   s->script_vm.last_error);
    } else if (s->script_vm.loaded) {
      SDL_snprintf(summary, sizeof summary,
                   "C23 gen=%u  VM:%zu op (rel=%u top=%lld v7=%lld)  Watch:%s",
                   (unsigned)s->hot_module.reload_generation,
                   s->script_vm.length, (unsigned)s->script_vm.reload_count,
                   (long long)s->script_vm.last_result.top,
                   (long long)s->script_vm.last_result.vars[7],
                   s->hot_watch_enabled ? "ON" : "OFF");
    } else if (s->hot_module.loaded) {
      SDL_snprintf(summary, sizeof summary,
                   "C23 gen=%u  Watch:%s · Click Init VM for .mtvm.",
                   (unsigned)s->hot_module.reload_generation,
                   s->hot_watch_enabled ? "ON" : "OFF");
    } else {
      SDL_snprintf(summary, sizeof summary,
                   "SDK: mathot_sdk2d.h  Watch:%s · Init C23 or Init VM.",
                   s->hot_watch_enabled ? "ON" : "OFF");
    }
  } else {
    studio_ui_ui_button(s, flow_next(&flow, 52.0f), SYS_DBG_PAUSE, 0, -1,
                        "Pause", s->live_debugger.paused, false, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 56.0f), SYS_DBG_STEP, 1, -1,
                        "Step +1", false, false, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 62.0f), SYS_DBG_STEP, 10, -1,
                        "Step +10", false, false, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 64.0f), SYS_DBG_LAYER, 0, -1,
                        "Colliders", s->live_debugger.show_colliders, false,
                        BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 52.0f), SYS_DBG_LAYER, 1, -1,
                        "Lights", s->live_debugger.show_lights, false,
                        BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 42.0f), SYS_DEBUG_TOGGLE, 0, -1,
                        "Nav", s->live_debugger.show_nav_grid, false,
                        BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 56.0f), SYS_DEBUG_TOGGLE, 1, -1,
                        "Bounds", s->live_debugger.show_camera_bounds, false,
                        BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 52.0f), SYS_DBG_LAYER, 2, -1,
                        "Bones", s->live_debugger.show_skeleton, false,
                        BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 64.0f), SHELL_PANEL, 1, -1,
                        "Perf HUD", s->show_perf_hud, false, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 44.0f), SYS_REPLAY_REC, 0, -1,
                        "Rec", s->replay.recording, false, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 56.0f), SYS_REPLAY_PLAY, 0, -1,
                        "Replay", s->replay.playing_back,
                        s->replay.log.count == 0, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 68.0f), SYS_REPLAY_EXPORT, 0, -1,
                        "Exp Test", false, s->replay.log.count == 0,
                        BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 60.0f), LAYER_ADD, 0, -1, "+ Layer",
                        false, !editable, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 54.0f), NODE_LAYER_CYCLE, 0, -1,
                        "Layer>", false, !editable || s->layer_count == 0,
                        BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 40.0f), NODE_TAG_CYCLE, 0, -1,
                        "Tag", false, !editable, BTN_DEFAULT);
    if (s->has_project)
      studio_ui_ui_button(s, flow_next(&flow, 88.0f), EXPORT_GAME, 0, -1,
                          "Package .pak", false, !editable, BTN_DEFAULT);
    const StudioProfStats st = studio_debug_compute_stats(&s->live_debugger);
    SDL_snprintf(summary, sizeof summary,
                 "p50:%.1f p95:%.1f ms  Draws:%u  Mem:%uKB  Replay:%zu ev",
                 (double)st.p50_ms, (double)st.p95_ms, (unsigned)st.avg_draws,
                 (unsigned)st.last_mem_kb, s->replay.log.count);
  }

  float bottom_y = flow.y + flow.row_h;
  if (page == 2 && bottom_y + 30.0f <= ry + rh) {
    static const char *const kBusShort[STUDIO_BUS_COUNT] = {"Mst", "Mus", "SFX",
                                                            "UI"};
    const int sel_bus =
        SDL_clamp(s->selected_audio_bus, 0, STUDIO_BUS_COUNT - 1);
    const float strip_y = bottom_y + 5.0f;
    const float strip_h = 24.0f;
    const float gap = 4.0f;
    const float sw = fmaxf(52.0f, floorf((rw - 16.0f - gap * 3.0f) * 0.25f));
    for (int b = 0; b < STUDIO_BUS_COUNT; ++b) {
      const float bx = rx + 8.0f + (float)b * (sw + gap);
      const MtRect br = studio_ui_area(bx, strip_y, sw, strip_h);
      const bool bsel = b == sel_bus;
      const bool bhov = studio_ui_hot(s, br, SYS_AUDIO_SELECT_BUS, b);
      studio_ui_rounded_framed(s, br, th->radius_control,
                               bhov ? th->hover : th->surface,
                               bsel ? th->focus : th->border);
      const StudioAudioBus *bus = &s->audio_mixer.buses[b];
      const float fill_w =
          fmaxf(0.0f, (sw - 4.0f) * SDL_clamp(bus->volume, 0.0f, 1.0f));
      const uint32_t bar_col =
          bus->muted ? th->stop
          : bus->solo
              ? th->pause
              : (s->audio_mixer.bus_activity[b] > 0.05f ? th->play
                                                        : th->focus_tint);
      if (fill_w > 1.0f)
        studio_ui_rounded_box_alpha(
            s,
            studio_ui_area(bx + 2.0f, strip_y + 2.0f, fill_w, strip_h - 4.0f),
            2.0f, bar_col, bus->muted ? 0.45f : 0.78f);
      const float act_w =
          fmaxf(0.0f, (sw - 4.0f) * SDL_clamp(s->audio_mixer.bus_activity[b],
                                              0.0f, 1.0f));
      if (act_w > 1.0f)
        studio_ui_box_alpha(
            s, studio_ui_area(bx + 2.0f, strip_y + strip_h - 4.0f, act_w, 2.0f),
            th->play, 0.95f);
      char blbl[28];
      SDL_snprintf(blbl, sizeof blbl, "%s %d%%%s%s", kBusShort[b],
                   (int)roundf(bus->volume * 100.0f), bus->muted ? " M" : "",
                   bus->solo ? " S" : "");
      studio_ui_label_ui(s, bx + 6.0f, strip_y + strip_h * 0.5f, 0,
                         bsel ? th->text_primary : th->text_secondary, blbl,
                         fmaxf(20.0f, sw - 12.0f));
    }
    bottom_y = strip_y + strip_h;
  }
  const float info_y = bottom_y + 14.0f;
  const bool show_graph = page == 6 && rw >= 360.0f &&
                          (ry + rh) - (flow.y + flow.row_h) >= 34.0f &&
                          s->live_debugger.count > 0;
  const float label_w =
      show_graph ? fmaxf(80.0f, rw - 160.0f) : fmaxf(80.0f, rw - 20.0f);
  if (info_y + 10.0f <= ry + rh)
    studio_ui_label(s, rx + 10.0f, info_y, 0, th->text_secondary, summary,
                    label_w);
  if (show_graph) {
    const float gx = rx + rw - 140.0f;
    const float gy = fminf(ry + rh - 28.0f, flow.y + flow.row_h + 6.0f);
    const float gw = 128.0f;
    const float gh = 22.0f;
    studio_ui_rounded_framed(s, studio_ui_area(gx, gy, gw, gh),
                             th->radius_control, th->background, th->border);
    const int n = s->live_debugger.count < 32 ? s->live_debugger.count : 32;
    const int start =
        (s->live_debugger.head - n + STUDIO_PROF_HISTORY) % STUDIO_PROF_HISTORY;
    for (int bi = 0; bi < n; ++bi) {
      const int idx = (start + bi) % STUDIO_PROF_HISTORY;
      const float ms = s->live_debugger.samples[idx].frame_ms;
      const float frac = SDL_clamp(ms / 33.3f, 0.08f, 1.0f);
      const float bh = (gh - 4.0f) * frac;
      studio_ui_box(s,
                    studio_ui_area(gx + 2.0f + (float)bi * 3.8f,
                                   gy + gh - 2.0f - bh, 2.8f, bh),
                    ms > 16.7f ? th->pause : th->focus);
    }
  }
}

void panel_browser(Studio *s) {
  const StudioTheme *th = studio_theme_current();
  s->browser_hint_visible = false;
  s->browser_hint_rect = studio_ui_area(0, 0, 0, 0);
  float sh = s->layout.statusbar.y -
             (s->layout.viewport.y + s->layout.viewport.height);
  if (sh < (float)STUDIO_BOTTOM_MIN_H - 1.0f)
    sh = 172.0f;
  const float w = s->swap_sides ? s->layout.hierarchy.x : s->layout.inspector.x;
  const float y = s->layout.statusbar.y - sh;
  studio_ui_box(s, studio_ui_area(0.0f, y, w, sh), th->panel);

  bool rules_utils_in_header = false;
  const float hdr_right_x =
      bottom_panel_header_ex(s, y, w, &rules_utils_in_header);
  const float nav_w = studio_drawer_nav_width(w);
  drawer_sidebar(s, y, sh, nav_w);

  const float rx = nav_w + 1.0f;
  const float ry = y + 30.0f;
  const float rw = fmaxf(120.0f, w - rx);
  const float rh = fmaxf(40.0f, sh - 30.0f);

  if (s->filter == 6) {
    rule_browser(s, rx, ry, rw, rh, rules_utils_in_header);
    return;
  }
  if (s->filter == 5) {
    if (s->fx_subtab == 1) {
      lighting_browser(s, rx, ry, rw, rh);
      return;
    }
    if (s->fx_subtab == 2) {
      particles_browser(s, rx, ry, rw, rh);
      return;
    }
    if (s->fx_subtab == 3) {
      systems_browser(s, rx, ry, rw, rh);
      return;
    }
    static const char *const kAlignH[3] = {"Left", "Center", "Right"};
    static const char *const kAlignV[3] = {"Top", "Middle", "Bottom"};
    char t1[48], t2[48], t3[48], t4[48];
    SDL_snprintf(t1, sizeof(t1), "Life: %u ms", s->fx.particle_life_ms);
    SDL_snprintf(t2, sizeof(t2), "Audio: %d%%",
                 (int)roundf(s->fx.audio_volume * 100.0f));
    SDL_snprintf(t3, sizeof(t3), "HUD H: %s", kAlignH[s->fx.hud_h]);
    SDL_snprintf(t4, sizeof(t4), "HUD V: %s", kAlignV[s->fx.hud_v]);
    const float fx = rx + 12.0f;
    studio_ui_label(s, fx, ry + 24.0f, 0, th->text_primary, t1, 130.0f);
    studio_ui_button(s, studio_ui_area(fx + 136.0f, ry + 12.0f, 34.0f, 24.0f),
                     FX_LIFE_DEC, 0, -1, "-", false);
    studio_ui_button(s, studio_ui_area(fx + 174.0f, ry + 12.0f, 34.0f, 24.0f),
                     FX_LIFE_INC, 0, -1, "+", false);
    studio_ui_button(s, studio_ui_area(fx + 216.0f, ry + 12.0f, 68.0f, 24.0f),
                     FX_BURST, 0, -1, "Burst", false);
    studio_ui_label(s, fx, ry + 58.0f, 0, th->text_primary, t2, 130.0f);
    studio_ui_button(s, studio_ui_area(fx + 136.0f, ry + 46.0f, 34.0f, 24.0f),
                     FX_VOL_DEC, 0, -1, "-", false);
    studio_ui_button(s, studio_ui_area(fx + 174.0f, ry + 46.0f, 34.0f, 24.0f),
                     FX_VOL_INC, 0, -1, "+", false);
    const float hud_w = rw >= 390.0f ? 136.0f : 118.0f;
    const float hud_gap = rw >= 390.0f ? 8.0f : 6.0f;
    const float rst_w = rw >= 390.0f ? 72.0f : 64.0f;
    studio_ui_button(s, studio_ui_area(fx, ry + 84.0f, hud_w, 26.0f), FX_HUD_H,
                     0, -1, t3, false);
    studio_ui_button(
        s, studio_ui_area(fx + hud_w + hud_gap, ry + 84.0f, hud_w, 26.0f),
        FX_HUD_V, 0, -1, t4, false);
    if (!s->app.playing)
      studio_ui_button(s,
                       studio_ui_area(fx + (hud_w + hud_gap) * 2.0f, ry + 84.0f,
                                      rst_w, 26.0f),
                       FX_RESET, 0, -1, "Reset", false);
    return;
  }
  if (s->filter == 4) {
    anim_browser(s, rx, ry, rw, rh);
    return;
  }

  /* All / Sprites / Audio + Klasör + Arama -> Düzenli Çok Satırlı Kart Grid.
   * Proje açıkken gerçek proje varlıkları demo sprite'lardan önce listelenir.
   */
  const bool has_af = s->asset_filter[0] != '\0';
  int indices[LIB_MAX], count = 0;
  for (int pass = 0; pass < 2; ++pass) {
    const int begin = s->has_project ? (pass == 0 ? s->builtin_count : 0)
                                     : (pass == 0 ? 0 : s->count);
    const int end =
        s->has_project ? (pass == 0 ? s->count : s->builtin_count) : s->count;
    for (int i = begin; i < end; ++i) {
      if (s->filter && s->filter != (s->media[i].audio ? 2 : 1))
        continue;
      if (!studio_asset_in_folder(s->media[i].path, s->asset_folder))
        continue;
      if (has_af && !SDL_strcasestr(s->media[i].name, s->asset_filter) &&
          !SDL_strcasestr(s->media[i].path, s->asset_filter))
        continue;
      indices[count++] = i;
    }
  }

  const float pad = 8.0f;
  const float gap = 6.0f;
  const float card_h = rh >= 116.0f ? 48.0f : 42.0f;
  const float row_step = card_h + gap;
  const int vis_rows = SDL_max(1, (int)((rh - 14.0f + gap) / row_step));
  int cols = SDL_max(1, (int)((rw - pad * 2.0f + gap) / 128.0f));
  const int total_rows = count > 0 ? (count + cols - 1) / cols : 0;
  const bool scrollable = total_rows > vis_rows;
  if (scrollable)
    cols = SDL_max(1, (int)((rw - pad * 2.0f - 8.0f + gap) / 128.0f));
  s->drawer_grid_cols = cols;
  const int eff_rows = count > 0 ? (count + cols - 1) / cols : 0;
  const int max_row = SDL_max(0, eff_rows - vis_rows);
  const int start_row = SDL_clamp(s->offset / cols, 0, max_row);
  s->offset = start_row * cols;

  /* Üst başlık çubuğunun sağında: Arama kutusu + Bırakma ipucu + Kaydırma */
  float right_lim = w - 8.0f;
  if (eff_rows > vis_rows) {
    right_lim -= 26.0f;
    studio_ui_ui_button(s, studio_ui_area(right_lim, y + 4.0f, 26.0f, 22.0f),
                        BROWSER_NEXT, 0, ARROW_RIGHT, NULL, false,
                        start_row >= max_row, BTN_DEFAULT);
    right_lim -= 30.0f;
    studio_ui_ui_button(s, studio_ui_area(right_lim, y + 4.0f, 26.0f, 22.0f),
                        BROWSER_PREV, 0, ARROW_LEFT, NULL, false,
                        start_row <= 0, BTN_DEFAULT);
    right_lim -= 8.0f;
  }

  const float search_x = fmaxf(hdr_right_x + 4.0f, rx + 8.0f);
  const float avail_hdr = fmaxf(0.0f, right_lim - search_x);
  const float search_w = avail_hdr >= 340.0f   ? 196.0f
                         : avail_hdr >= 250.0f ? 156.0f
                                               : fminf(140.0f, avail_hdr);
  if (search_w >= 88.0f) {
    const float sw = has_af ? search_w - 24.0f : search_w;
    const MtRect sb = studio_ui_area(search_x, y + 4.0f, sw, 22.0f);
    const bool shover = studio_ui_hot(s, sb, ASSET_SEARCH, 0);
    if (s->searching_assets)
      studio_ui_focus_framed(s, sb, th->radius_control, th->background);
    else
      studio_ui_rounded_framed(s, sb, th->radius_control,
                               shover ? th->hover : th->background, th->border);
    studio_ui_search_icon(s, sb.x + 6.0f, sb.y + 4.0f,
                          (s->searching_assets || has_af) ? th->text_secondary
                                                          : th->text_muted);
    studio_ui_label(s, sb.x + 24.0f, sb.y + 11.0f, 0,
                    has_af ? th->text_primary : th->text_muted,
                    has_af ? s->asset_filter : "Search assets...",
                    fmaxf(20.0f, sb.width - 28.0f));
    if (has_af)
      studio_ui_button(
          s, studio_ui_area(search_x + sw + 2.0f, y + 4.0f, 22.0f, 22.0f),
          ASSET_SEARCH_CLEAR, 0, -1, "×", false);
  }

  const float hint_x = search_x + search_w + 10.0f;
  const float hint_avail = right_lim - hint_x;
  if (hint_avail >= 112.0f) {
    const char *hint =
        hint_avail >= 196.0f ? "Drop PNG or WAV files here" : "Drop PNG / WAV";
    studio_ui_label_ui(s, hint_x, y + 15.0f, 0, th->text_muted, hint,
                       hint_avail);
    s->browser_hint_rect = studio_ui_area(hint_x, y + 7.0f, hint_avail, 16.0f);
    s->browser_hint_visible = true;
  }

  const float grid_w = rw - pad * 2.0f - (eff_rows > vis_rows ? 8.0f : 0.0f);
  const float card_w = floorf((grid_w - (float)(cols - 1) * gap) / (float)cols);
  const float grid_top = ry + 8.0f;

  if (!count) {
    studio_ui_label(s, rx + 14.0f, grid_top + 28.0f, 0, th->text_muted,
                    "No assets match the active folder or filter.",
                    fmaxf(120.0f, rw - 28.0f));
    return;
  }

  const float thumb_sz = card_h - 10.0f;
  for (int row = 0; row < vis_rows; ++row) {
    for (int col = 0; col < cols; ++col) {
      const int idx_pos = (start_row + row) * cols + col;
      if (idx_pos >= count)
        break;
      const int i = indices[idx_pos];
      Media *m = &s->media[i];
      bool dup_name = false;
      for (int k = 0; k < s->count; ++k) {
        if (k != i && SDL_strcmp(s->media[k].name, m->name) == 0) {
          dup_name = true;
          break;
        }
      }
      const char *caption = m->name;
      if (dup_name)
        caption =
            SDL_strncmp(m->path, "assets/", 7) == 0 ? m->path + 7 : m->path;
      const float cx = rx + pad + (float)col * (card_w + gap);
      const float cy = grid_top + (float)row * row_step;
      const MtRect b = studio_ui_area(cx, cy, card_w, card_h);
      const bool hover = studio_ui_hot(s, b, ASSET, i);
      const bool selected =
          s->app.selected < s->app.scene.count &&
          SDL_strcmp(s->app.scene.nodes[s->app.selected].asset, m->path) == 0;
      const bool png_picked = !m->audio && !m->broken && s->selected_asset == i;
      studio_ui_rounded_framed(s, b, th->radius_card,
                               selected
                                   ? (hover ? th->focus_hover : th->focus_tint)
                               : hover ? th->hover
                                       : th->surface,
                               selected     ? th->focus
                               : png_picked ? th->pause
                               : m->broken  ? th->stop
                                            : th->border);
      if (selected || png_picked)
        studio_ui_left_accent_bar(s, b, selected ? th->focus : th->pause);
      const MtRect tb =
          studio_ui_area(cx + 5.0f, cy + 5.0f, thumb_sz, thumb_sz);
      studio_ui_rounded_framed(s, tb, th->radius_control, th->background,
                               selected     ? th->focus
                               : png_picked ? th->pause
                                            : th->border);
      panel_thumbnail(s, m,
                      studio_ui_area(tb.x + 3.0f, tb.y + 3.0f, thumb_sz - 6.0f,
                                     thumb_sz - 6.0f));
      const float tx = tb.x + tb.width + 7.0f;
      const float tw_lim = fmaxf(24.0f, b.x + b.width - tx - 6.0f);
      studio_ui_label(s, tx, cy + card_h * 0.36f, selected ? 1 : 0,
                      (m->broken || m->stale_preview) ? th->stop
                                                      : th->text_primary,
                      caption, tw_lim);
      char meta[64];
      const char *slash = SDL_strrchr(m->path, '/');
      if (m->broken) {
        SDL_strlcpy(meta, "Broken", sizeof(meta));
      } else if (m->stale_preview) {
        SDL_strlcpy(meta, "Stale · Reimport err", sizeof(meta));
      } else if (m->audio) {
        SDL_strlcpy(meta, "Audio · WAV", sizeof(meta));
      } else if (slash && slash > m->path) {
        const size_t dlen =
            SDL_min((size_t)(slash - m->path), sizeof(meta) - 1U);
        SDL_memcpy(meta, m->path, dlen);
        meta[dlen] = '\0';
      } else {
        SDL_strlcpy(meta, "Sprite", sizeof(meta));
      }
      studio_ui_label(s, tx, cy + card_h * 0.72f, 0,
                      (m->broken || m->stale_preview) ? th->stop
                                                      : th->text_muted,
                      meta, tw_lim);
    }
  }

  if (eff_rows > vis_rows) {
    const float track_h = fmaxf(20.0f, rh - 16.0f);
    const float thumb_h =
        fmaxf(18.0f, track_h * ((float)vis_rows / (float)eff_rows));
    const float ratio =
        max_row > 0 ? ((float)start_row / (float)max_row) : 0.0f;
    const float thumb_y = grid_top + (track_h - thumb_h) * ratio;
    studio_ui_box(s, studio_ui_area(rx + rw - 6.0f, grid_top, 3.0f, track_h),
                  th->background);
    studio_ui_box(s, studio_ui_area(rx + rw - 6.0f, thumb_y, 3.0f, thumb_h),
                  th->border);
  }
}

/** Alt panelde Console (Output + Diagnostics) görünümünü çizer. */
void panel_output_log(Studio *s) {
  const StudioTheme *th = studio_theme_current();
  s->browser_hint_visible = false;
  s->browser_hint_rect = studio_ui_area(0, 0, 0, 0);
  float sh = s->layout.statusbar.y -
             (s->layout.viewport.y + s->layout.viewport.height);
  if (sh < (float)STUDIO_BOTTOM_MIN_H - 1.0f)
    sh = 172.0f;
  const float w = s->swap_sides ? s->layout.hierarchy.x : s->layout.inspector.x;
  const float y = s->layout.statusbar.y - sh;
  studio_ui_box(s, studio_ui_area(0.0f, y, w, sh), th->panel);

  const float hdr_x = bottom_panel_header(s, y, w);
  const bool show_diag = s->filter == 3;
  studio_ui_ui_button(s, studio_ui_area(hdr_x, y + 4.0f, 64.0f, 22.0f),
                      CONSOLE_VIEW, 0, -1, "Output", !show_diag, false,
                      BTN_DEFAULT);
  char diag_lbl[32];
  SDL_snprintf(diag_lbl, sizeof(diag_lbl), "Diagnostics %d",
               s->edit->diag_count);
  const float dw = fmaxf(108.0f, studio_ui_text_width(s, 1, diag_lbl) + 14.0f);
  const MtRect dr = studio_ui_area(hdr_x + 68.0f, y + 4.0f, dw, 22.0f);
  const bool dhov = studio_ui_hot(s, dr, FILTER, 3);
  const uint32_t dbg =
      show_diag ? (s->edit->diag_count > 0 ? th->stop_tint : th->focus_tint)
                : (dhov ? th->hover : th->surface);
  const uint32_t dedge = (show_diag || s->edit->diag_count > 0)
                             ? (s->edit->diag_count > 0 ? th->stop : th->focus)
                             : th->border;
  if (show_diag && s->edit->diag_focus && !s->edit->diag_count) {
    studio_ui_focus_framed(s, dr, th->radius_control, dbg);
    s->focus_visible = true;
    s->focus_rect = dr;
  } else {
    studio_ui_rounded_framed(s, dr, th->radius_control, dbg, dedge);
  }
  if (show_diag)
    studio_ui_left_accent_bar(s, dr,
                              s->edit->diag_count > 0 ? th->stop : th->focus);
  studio_ui_label_ui(s, dr.x + 7.0f, dr.y + 11.0f, 1,
                     show_diag || dhov ? th->text_primary : th->text_secondary,
                     diag_lbl, dr.width - 10.0f);

  float info_x = dr.x + dr.width + 8.0f;
  if (show_diag && s->edit->diag_count > 0 && !s->app.playing &&
      dr.x + dr.width + 92.0f <= w - 70.0f) {
    studio_ui_ui_button(
        s, studio_ui_area(dr.x + dr.width + 6.0f, y + 4.0f, 82.0f, 22.0f),
        DIAG_REPAIR_ALL, 0, -1, "Repair All", false, false, BTN_DEFAULT);
    info_x = dr.x + dr.width + 94.0f;
  }
  if (show_diag && info_x + 110.0f <= w - 70.0f) {
    const StudioAssetDepSummary deps = studio_asset_collect_deps(s);
    char dep_lbl[64];
    SDL_snprintf(dep_lbl, sizeof dep_lbl, "Refs:%d  Broken:%d", deps.total_refs,
                 deps.broken_refs);
    studio_ui_label(s, info_x, y + 15.0f, 0,
                    deps.broken_refs > 0 ? th->stop : th->text_muted, dep_lbl,
                    fmaxf(40.0f, w - 72.0f - info_x));
  }
  const float body_y = y + 36.0f;
  const float body_h = fmaxf(32.0f, sh - 40.0f);
  if (show_diag) {
    if (!s->edit->diag_count) {
      studio_ui_label(s, 14.0f, body_y + 20.0f, 0, th->text_muted,
                      "No preview diagnostics.", fmaxf(80.0f, w - 28.0f));
      return;
    }
    const int visible = SDL_max(1, (int)(body_h / 28.0f));
    if (s->edit->diag_selected < 0 ||
        s->edit->diag_selected >= s->edit->diag_count)
      s->edit->diag_selected = 0;
    if (s->edit->diag_focus) {
      /* Boyut değişiminde görünür satır sayısını yeniden kullan. */
      const int selected = s->edit->diag_selected;
      s->offset = SDL_clamp(s->offset, selected - visible + 1, selected);
    }
    s->offset =
        SDL_clamp(s->offset, 0, SDL_max(s->edit->diag_count - visible, 0));
    if (s->edit->diag_count > visible) {
      studio_ui_button(s, studio_ui_area(w - 66.0f, y + 4.0f, 26.0f, 22.0f),
                       BROWSER_PREV, 0, ARROW_LEFT, NULL, false);
      studio_ui_button(s, studio_ui_area(w - 36.0f, y + 4.0f, 26.0f, 22.0f),
                       BROWSER_NEXT, 0, ARROW_RIGHT, NULL, false);
    }
    for (int j = 0; j < visible && j + s->offset < s->edit->diag_count; ++j) {
      const int idx = j + s->offset;
      const MtRect row_r =
          studio_ui_area(12.0f, body_y + (float)j * 28.0f, w - 24.0f, 25.0f);
      const bool hover = studio_ui_hot(s, row_r, DIAG_JUMP, idx);
      const bool kb_focused =
          s->edit->diag_focus && idx == s->edit->diag_selected;
      if (kb_focused) {
        studio_ui_focus_framed(s, row_r, th->radius_control, th->focus_tint);
        studio_ui_left_accent_bar(s, row_r, th->focus);
        s->focus_rect = row_r;
        s->focus_visible = true;
        char row_txt[160];
        SDL_snprintf(row_txt, sizeof row_txt, "> %s",
                     s->edit->diags[idx].message);
        studio_ui_label(s, row_r.x + 12.0f, row_r.y + 12.0f, 1,
                        th->text_primary, row_txt, row_r.width - 20.0f);
      } else {
        studio_ui_rounded_framed(s, row_r, th->radius_control,
                                 hover ? th->hover : th->stop_tint, th->stop);
        studio_ui_left_accent_bar(s, row_r, th->stop);
        studio_ui_label(s, row_r.x + 12.0f, row_r.y + 12.0f, 0,
                        th->text_primary, s->edit->diags[idx].message,
                        row_r.width - 20.0f);
      }
    }
    return;
  }

  const int count = SDL_clamp(s->log_count, 0, 6);
  const int max_rows = SDL_clamp((int)(body_h / 20.0f), 1, 6);
  const int rows = SDL_min(count, max_rows);
  if (rows <= 0) {
    studio_ui_label(s, 14.0f, body_y + 18.0f, 0, th->text_muted,
                    "No console entries yet.", fmaxf(40.0f, w - 28.0f));
    return;
  }
  for (int i = 0; i < rows; ++i) {
    const float ry = body_y + (float)i * 20.0f;
    const MtRect rr = studio_ui_area(12.0f, ry, fmaxf(40.0f, w - 24.0f), 18.0f);
    const bool linked = s->log_node_ids[i] != 0U;
    const bool lhov = linked && studio_ui_hot(s, rr, LOG_JUMP, i);
    if (lhov)
      studio_ui_rounded_box_alpha(s, rr, th->radius_control, th->hover, 0.90f);
    else if (i == 0)
      studio_ui_rounded_box_alpha(s, rr, th->radius_control, th->focus_tint,
                                  0.75f);
    else if (i % 2 == 0)
      studio_ui_rounded_box_alpha(s, rr, th->radius_control, th->surface,
                                  0.55f);
    studio_ui_left_accent_bar(s, rr, i == 0 ? th->focus : th->separator);
    studio_ui_label(s, rr.x + 10.0f, ry + 9.0f, i == 0 ? 1 : 0,
                    i == 0 ? th->text_primary : th->text_secondary,
                    s->log_lines[i], fmaxf(24.0f, rr.width - 16.0f));
  }
}

/** Açık üst menüye (File/Edit/View/Tools/Help) ait komut listesini çizer. */
