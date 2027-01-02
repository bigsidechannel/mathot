#include "drawer_layout.h"
#include "panels.h"
#include "rule_authoring.h"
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
                         bool header_has_utils, bool script_in_header) {
  const StudioTheme *th = studio_theme_current();
  if (s->edit) {
    s->edit->rule_editor_drawn = false;
    s->edit->rule_invalid_count = 0;
  }
  FlowRow flow = {.left = rx + 6.0f,
                  .right = rx + rw - 6.0f,
                  .x = rx + 6.0f,
                  .y = ry + 6.0f,
                  .row_h = 22.0f,
                  .gap_x = 3.0f,
                  .gap_y = 4.0f};
  const float add_rule_w =
      fmaxf(78.0f, ceilf(studio_ui_text_width(s, 1, "+ Add Rule")) + 16.0f);
  studio_ui_ui_button(s, flow_next(&flow, add_rule_w), RULE_ADD_UNIFIED, 0, -1,
                      "+ Add Rule", false, s->app.playing, BTN_PLAY);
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
  if (!script_in_header)
    studio_ui_button(s, flow_next(&flow, 62.0f), RULE_ADD_SCRIPT, 0, -1,
                     "+ Script", false);
  if (!header_has_utils) {
    studio_ui_button(s, flow_next(&flow, 44.0f), RULE_CLEAR, 0, -1, "Clear",
                     false);
    if (!s->app.playing)
      studio_ui_button(s, flow_next(&flow, 44.0f), RULE_UNDO, 0, -1, "Undo",
                       false);
    studio_ui_button(s, flow_next(&flow, 46.0f), RULE_TRACE_TOGGLE, 0, -1,
                     "Trace", s->rule_trace_enabled);
    studio_ui_button(s, flow_next(&flow, 66.0f), RULE_TO_SCRIPT, 0, -1,
                     "-> Script", false);
  }

  float list_top = flow.y + flow.row_h + 6.0f;
  if (s->edit && s->edit->rule_editor_open && !s->app.playing &&
      s->studio_rule_count > 0) {
    studio_rule_draw_editor_bar(s, rx, list_top, rw, &list_top);
  }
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
  static const char *const kTrigs[4] = {"Input", "Collide", "Timer", "Var"};
  static const char *const kActs[9] = {"Move",      "Audio",   "Scene",
                                       "+10 Score", "Collect", "Set Var",
                                       "If Scene",  "FSM",     "Script"};
  for (int j = 0; j < visible && j + s->offset < count; ++j) {
    const int i = j + s->offset;
    const StudioRule *r = &s->studio_rules[i];
    const char *trigger = r->trigger >= 0 && r->trigger <= SR_TRIG_VAR_CHANGED
                              ? kTrigs[r->trigger]
                              : "Invalid";
    const char *action = r->effect >= 0 && r->effect <= SR_ACT_CALL_SCRIPT
                             ? kActs[r->effect]
                             : "Invalid";
    char num[12], detail[320], value[40] = "";
    SDL_snprintf(num, sizeof(num), "%d", i + 1);
    const MtEditorScene *sc =
        s->app.playing ? &s->app.preview.runtime : &s->app.scene;
    StudioRuleDiag rdiag = {0};
    const bool row_err = !studio_rule_validate(s, sc, r, &rdiag);
    if (row_err) {
      s->non_color_error_drawn = true;
      if (s->edit)
        ++s->edit->rule_invalid_count;
    }
    const char *name = rule_node_name(s, r->source_id);
    char prefix_buf[144] = "";
    if (row_err)
      SDL_snprintf(prefix_buf, sizeof(prefix_buf), "%s · ", rdiag.summary);
    const char *prefix = prefix_buf;
    char cond_s[MT_RULES_COND_TEXT_MAX] = "";
    if (r->condition.kind == MT_RULE_COND_VAR)
      (void)mt_rules_format_condition(&r->condition,
                                      (MtRuleTextOut){.buf = cond_s,
                                                      .cap = sizeof cond_s,
                                                      .out_len = NULL});
    if (r->trigger == SR_TRIG_COLLIDE) {
      if (cond_s[0] != '\0')
        SDL_snprintf(detail, sizeof(detail), "%s%s + %s [%s] %s", prefix, name,
                     rule_node_name(s, r->target_id), cond_s, r->payload);
      else
        SDL_snprintf(detail, sizeof(detail), "%s%s + %s   %s", prefix, name,
                     rule_node_name(s, r->target_id), r->payload);
    } else if (r->trigger == SR_TRIG_TIMER) {
      const char *tlabel = r->payload[0] == '\0' ? name
                           : SDL_strcmp(r->payload, "restart") == 0
                               ? "Restart"
                               : r->payload;
      if (cond_s[0] != '\0')
        SDL_snprintf(detail, sizeof(detail), "%s%s [%s]", prefix, tlabel,
                     cond_s);
      else
        SDL_snprintf(detail, sizeof(detail), "%s%s", prefix, tlabel);
      SDL_snprintf(value, sizeof(value), "%u ms", r->interval_ms);
    } else if (r->trigger == SR_TRIG_VAR_CHANGED) {
      SDL_snprintf(detail, sizeof(detail), "%s%s %s", prefix, cond_s,
                   r->payload);
    } else {
      if (cond_s[0] != '\0')
        SDL_snprintf(detail, sizeof(detail), "%s%s [%s]", prefix, name, cond_s);
      else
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
    const bool row_sel =
        s->edit && s->edit->rule_editor_open && s->edit->selected_rule == i;
    studio_ui_rounded_framed(s, row_r, th->radius_control,
                             row_err   ? th->stop_tint
                             : row_sel ? th->focus_tint
                                       : th->surface,
                             row_err   ? th->stop
                             : row_sel ? th->focus
                                       : th->border);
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

    if (editable && right_edge - row_r.x >= 32.0f) {
      const MtRect sel_r = studio_ui_area(
          row_r.x, row_r.y, right_edge - row_r.x - 2.0f, row_r.height);
      (void)studio_ui_hot(s, sel_r, RULE_SELECT, i);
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

/** @brief Flags for controls placed into the top bottom-panel header strip. */
typedef struct {
  bool utils;          /**< Clear/Undo/Trace/-> Script rendered in header. */
  bool script;         /**< + Script rendered in header. */
  bool systems_in_bar; /**< Systems sub-tabs rendered in header strip. */
  bool anim_in_bar;    /**< Animation sub-tabs rendered in header strip. */
} RuleHeaderFlags;

static float bottom_tab_width(Studio *s, const char *label) {
  const float tw = studio_ui_text_width(s, 1, label);
  return ceilf(fmaxf(64.0f, tw + 34.0f));
}

/** @brief Renders the 5 independent bottom drawer tabs and contextual bar. */
static float bottom_panel_header_ex(Studio *s, float y, float w,
                                    RuleHeaderFlags *out_flags) {
  if (out_flags)
    *out_flags = (RuleHeaderFlags){false, false, false, false};
  const StudioTheme *th = studio_theme_current();
  const StudioMetrics *m = studio_metrics_current(s);
  const float hh = m->tab_bar_h;
  studio_ui_box(s, studio_ui_area(0.0f, y, w, hh), th->surface);
  studio_ui_box(s, studio_ui_area(0.0f, y, w, 1.0f), th->separator);
  studio_ui_box(s, studio_ui_area(0.0f, y + hh - 1.0f, w, 1.0f), th->separator);

  static const struct {
    StudioBottomTab tab;
    int glyph;
    const char *label;
  } kTabs[STUDIO_BOTTOM_TAB_COUNT] = {
      {STUDIO_BOTTOM_TAB_ASSETS, 6, "Assets"},
      {STUDIO_BOTTOM_TAB_RULES, 19, "Rules"},
      {STUDIO_BOTTOM_TAB_ANIMATION, 4, "Animation"},
      {STUDIO_BOTTOM_TAB_SYSTEMS, 11, "Systems"},
      {STUDIO_BOTTOM_TAB_CONSOLE, 15, "Console"},
  };

  const StudioBottomTab active_tab = studio_bottom_active_tab(s);
  float next_x = 8.0f;
  for (int t = 0; t < STUDIO_BOTTOM_TAB_COUNT; ++t) {
    const float tw = bottom_tab_width(s, kTabs[t].label);
    const bool is_active = !s->hide_bottom && active_tab == kTabs[t].tab;
    studio_ui_ui_button(s, studio_ui_area(next_x, y + 4.0f, tw, 22.0f),
                        BOTTOM_TAB, (int)kTabs[t].tab, kTabs[t].glyph,
                        kTabs[t].label, is_active, false, BTN_TAB);
    next_x += tw + 4.0f;
  }

  if (active_tab != STUDIO_BOTTOM_TAB_CONSOLE && s->edit->diag_count > 0 &&
      w - next_x >= 120.0f) {
    char dtxt[32];
    SDL_snprintf(dtxt, sizeof(dtxt), "Diag %d", s->edit->diag_count);
    const float dw = fmaxf(62.0f, studio_ui_text_width(s, 1, dtxt) + 14.0f);
    if (next_x + dw + 12.0f <= w - 8.0f) {
      const MtRect dr = studio_ui_area(next_x, y + 4.0f, dw, 22.0f);
      const bool hov = studio_ui_hot(s, dr, FILTER, 3);
      if (hov)
        studio_ui_rounded_box_alpha(s, dr, th->radius_control, th->hover, 1);
      studio_ui_box(s, studio_ui_area(dr.x, dr.y + 8, 4, 6), th->stop);
      studio_ui_label_ui(s, dr.x + 8.0f, dr.y + 11.0f, 1, th->text_primary,
                         dtxt, dr.width - 12.0f);
      next_x += dw + 6.0f;
    }
  }

  if (next_x + 8.0f < w) {
    studio_ui_box(s, studio_ui_area(next_x, y + 6.0f, 1.0f, 18.0f),
                  th->separator);
    next_x += 6.0f;
  }

  if (s->hide_bottom)
    return next_x;

  if (active_tab == STUDIO_BOTTOM_TAB_ANIMATION &&
      next_x + 132.0f <= w - 8.0f) {
    studio_ui_ui_button(s, studio_ui_area(next_x, y + 4.0f, 60.0f, 22.0f),
                        ANIM_VIEW_MODE, 0, -1, "Frames", s->anim_view_mode == 0,
                        false, BTN_TAB);
    studio_ui_ui_button(s,
                        studio_ui_area(next_x + 64.0f, y + 4.0f, 68.0f, 22.0f),
                        ANIM_VIEW_MODE, 1, -1, "Timeline",
                        s->anim_view_mode == 1, false, BTN_TAB);
    next_x += 138.0f;
    if (out_flags)
      out_flags->anim_in_bar = true;
  } else if (active_tab == STUDIO_BOTTOM_TAB_SYSTEMS &&
             next_x + 280.0f <= w - 8.0f) {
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
    next_x += 284.0f;
    if (out_flags)
      out_flags->systems_in_bar = true;
  } else if (active_tab == STUDIO_BOTTOM_TAB_RULES &&
             next_x + 214.0f <= w - 70.0f) {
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
    studio_ui_button(s, studio_ui_area(next_x, y + 4.0f, 66.0f, 22.0f),
                     RULE_TO_SCRIPT, 0, -1, "-> Script", false);
    next_x += 70.0f;
    if (next_x + 65.0f <= w - 70.0f) {
      studio_ui_button(s, studio_ui_area(next_x, y + 4.0f, 62.0f, 22.0f),
                       RULE_ADD_SCRIPT, 0, -1, "+ Script", false);
      next_x += 65.0f;
      if (out_flags)
        out_flags->script = true;
    }
    if (out_flags)
      out_flags->utils = true;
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

/** @brief Renders the dedicated Assets Folder Tree pane (separated from search,
 *         type filters, and file cards). */
static void drawer_folder_tree(Studio *s, MtRect pane, MtRect sep) {
  const StudioTheme *th = studio_theme_current();
  studio_ui_box(s, pane, th->panel);
  studio_ui_box(s, sep, th->separator);

  const float hdr_y = pane.y + 6.0f;
  studio_ui_label_ui(s, pane.x + 8.0f, hdr_y + 8.0f, 1, th->text_secondary,
                     "Folders", fmaxf(44.0f, pane.width - 56.0f));

  int vis_ids[STUDIO_FOLDERS_MAX + 1];
  int vis_n = 0;
  vis_ids[vis_n++] = -1; /* All Folders */
  for (int i = 0; i < s->edit->folder_count; ++i)
    if (folder_is_visible_in_tree(s, i))
      vis_ids[vis_n++] = i;

  const float sep_y = pane.y + 28.0f;
  studio_ui_box(s,
                studio_ui_area(pane.x + 6.0f, sep_y, pane.width - 12.0f, 1.0f),
                th->separator);

  const float tree_top = sep_y + 4.0f;
  const float row_h = pane.height >= 170.0f ? 22.0f : 20.0f;
  const float tree_h = fmaxf(row_h, (pane.y + pane.height) - tree_top - 4.0f);
  const int max_rows = SDL_max(1, (int)(tree_h / row_h));
  const int max_scroll = SDL_max(0, vis_n - max_rows);
  s->edit->folder_scroll = SDL_clamp(s->edit->folder_scroll, 0, max_scroll);

  if (max_scroll > 0) {
    studio_ui_ui_button(
        s, studio_ui_area(pane.x + pane.width - 42.0f, hdr_y, 17.0f, 16.0f),
        FOLDER_SCROLL, -1, ARROW_UP, NULL, false, s->edit->folder_scroll <= 0,
        BTN_DEFAULT);
    studio_ui_ui_button(
        s, studio_ui_area(pane.x + pane.width - 23.0f, hdr_y, 17.0f, 16.0f),
        FOLDER_SCROLL, 1, ARROW_DOWN, NULL, false,
        s->edit->folder_scroll >= max_scroll, BTN_DEFAULT);
  }

  for (int r = 0; r < max_rows && r + s->edit->folder_scroll < vis_n; ++r) {
    const int fid = vis_ids[r + s->edit->folder_scroll];
    const float ry = tree_top + (float)r * row_h;
    const MtRect item =
        studio_ui_area(pane.x + 6.0f, ry, pane.width - 12.0f, row_h - 2.0f);
    const bool selected =
        (fid < 0
             ? s->asset_folder[0] == '\0'
             : SDL_strcmp(s->asset_folder, s->edit->folders[fid].path) == 0);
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
        studio_ui_chevron_icon(s, tog.x + 2.0f, tog.y + 4.0f, !f->collapsed,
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

void panel_browser(Studio *s) {
  const StudioTheme *th = studio_theme_current();
  const StudioMetrics *m = studio_metrics_current(s);
  s->browser_hint_visible = false;
  s->browser_hint_rect = studio_ui_area(0, 0, 0, 0);
  s->edit->assets_layout_drawn = false;

  float sh = s->layout.statusbar.y -
             (s->layout.viewport.y + s->layout.viewport.height);
  if (sh < m->bottom_min_h - 1.0f)
    sh = m->bottom_default_h;
  const float w = s->swap_sides ? s->layout.hierarchy.x : s->layout.inspector.x;
  const float y = s->layout.statusbar.y - sh;
  studio_ui_box(s, studio_ui_area(0.0f, y, w, sh), th->panel);

  RuleHeaderFlags hdr_flags = {false, false, false, false};
  (void)bottom_panel_header_ex(s, y, w, &hdr_flags);

  const StudioBottomTab active_tab = studio_bottom_active_tab(s);
  const float full_x = 0.0f;
  const float full_y = y + m->tab_bar_h;
  const float full_w = fmaxf(120.0f, w);
  const float full_h = fmaxf(40.0f, sh - m->tab_bar_h);

  /* Independent full-width tabs: Rules, Animation, Systems (no asset folder
   * tree clutter). */
  if (active_tab == STUDIO_BOTTOM_TAB_RULES) {
    rule_browser(s, full_x, full_y, full_w, full_h, hdr_flags.utils,
                 hdr_flags.script);
    return;
  }
  if (active_tab == STUDIO_BOTTOM_TAB_ANIMATION) {
    float ay = full_y;
    float ah = full_h;
    if (!hdr_flags.anim_in_bar) {
      studio_ui_box(s, studio_ui_area(full_x, ay, full_w, 26.0f), th->surface);
      studio_ui_box(s, studio_ui_area(full_x, ay + 25.0f, full_w, 1.0f),
                    th->separator);
      studio_ui_ui_button(
          s, studio_ui_area(full_x + 8.0f, ay + 2.0f, 60.0f, 22.0f),
          ANIM_VIEW_MODE, 0, -1, "Frames", s->anim_view_mode == 0, false,
          BTN_TAB);
      studio_ui_ui_button(
          s, studio_ui_area(full_x + 72.0f, ay + 2.0f, 68.0f, 22.0f),
          ANIM_VIEW_MODE, 1, -1, "Timeline", s->anim_view_mode == 1, false,
          BTN_TAB);
      ay += 26.0f;
      ah = fmaxf(40.0f, ah - 26.0f);
    }
    drawer_anim_browser(s, full_x, ay, full_w, ah);
    return;
  }
  if (active_tab == STUDIO_BOTTOM_TAB_SYSTEMS) {
    float sy = full_y;
    float smh = full_h;
    if (!hdr_flags.systems_in_bar) {
      studio_ui_box(s, studio_ui_area(full_x, sy, full_w, 26.0f), th->surface);
      studio_ui_box(s, studio_ui_area(full_x, sy + 25.0f, full_w, 1.0f),
                    th->separator);
      studio_ui_ui_button(
          s, studio_ui_area(full_x + 8.0f, sy + 2.0f, 62.0f, 22.0f),
          FX_VIEW_MODE, 0, -1, "Effects", s->fx_subtab == 0, false, BTN_TAB);
      studio_ui_ui_button(
          s, studio_ui_area(full_x + 74.0f, sy + 2.0f, 68.0f, 22.0f),
          FX_VIEW_MODE, 1, -1, "Lighting", s->fx_subtab == 1, false, BTN_TAB);
      studio_ui_ui_button(
          s, studio_ui_area(full_x + 146.0f, sy + 2.0f, 70.0f, 22.0f),
          FX_VIEW_MODE, 2, -1, "Particles", s->fx_subtab == 2, false, BTN_TAB);
      studio_ui_ui_button(
          s, studio_ui_area(full_x + 220.0f, sy + 2.0f, 68.0f, 22.0f),
          FX_VIEW_MODE, 3, -1, "Systems", s->fx_subtab == 3, false, BTN_TAB);
      sy += 26.0f;
      smh = fmaxf(40.0f, smh - 26.0f);
    }
    if (s->fx_subtab == 1) {
      drawer_lighting_browser(s, full_x, sy, full_w, smh);
      return;
    }
    if (s->fx_subtab == 2) {
      drawer_particles_browser(s, full_x, sy, full_w, smh);
      return;
    }
    if (s->fx_subtab == 3) {
      drawer_systems_browser(s, full_x, sy, full_w, smh);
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
    const float fx = full_x + 12.0f;
    studio_ui_label(s, fx, sy + 24.0f, 0, th->text_primary, t1, 130.0f);
    studio_ui_button(s, studio_ui_area(fx + 136.0f, sy + 12.0f, 34.0f, 24.0f),
                     FX_LIFE_DEC, 0, -1, "-", false);
    studio_ui_button(s, studio_ui_area(fx + 174.0f, sy + 12.0f, 34.0f, 24.0f),
                     FX_LIFE_INC, 0, -1, "+", false);
    studio_ui_button(s, studio_ui_area(fx + 216.0f, sy + 12.0f, 68.0f, 24.0f),
                     FX_BURST, 0, -1, "Burst", false);
    studio_ui_label(s, fx, sy + 58.0f, 0, th->text_primary, t2, 130.0f);
    studio_ui_button(s, studio_ui_area(fx + 136.0f, sy + 46.0f, 34.0f, 24.0f),
                     FX_VOL_DEC, 0, -1, "-", false);
    studio_ui_button(s, studio_ui_area(fx + 174.0f, sy + 46.0f, 34.0f, 24.0f),
                     FX_VOL_INC, 0, -1, "+", false);
    const float hud_w = full_w >= 390.0f ? 136.0f : 118.0f;
    const float hud_gap = full_w >= 390.0f ? 8.0f : 6.0f;
    const float rst_w = full_w >= 390.0f ? 72.0f : 64.0f;
    studio_ui_button(s, studio_ui_area(fx, sy + 84.0f, hud_w, 26.0f), FX_HUD_H,
                     0, -1, t3, false);
    studio_ui_button(
        s, studio_ui_area(fx + hud_w + hud_gap, sy + 84.0f, hud_w, 26.0f),
        FX_HUD_V, 0, -1, t4, false);
    if (!s->app.playing)
      studio_ui_button(s,
                       studio_ui_area(fx + (hud_w + hud_gap) * 2.0f, sy + 84.0f,
                                      rst_w, 26.0f),
                       FX_RESET, 0, -1, "Reset", false);
    return;
  }

  /* Assets tab: structurally separated Folder Tree (left), Type Filters +
   * Search toolbar (top-right), and File Grid area (bottom-right). */
  const bool has_af = s->asset_filter[0] != '\0';
  const int asset_filter = (s->filter >= 0 && s->filter <= 2) ? s->filter : 0;
  int indices[LIB_MAX], count = 0;
  for (int pass = 0; pass < 2; ++pass) {
    const int begin = s->has_project ? (pass == 0 ? s->builtin_count : 0)
                                     : (pass == 0 ? 0 : s->count);
    const int end =
        s->has_project ? (pass == 0 ? s->count : s->builtin_count) : s->count;
    for (int i = begin; i < end; ++i) {
      if (asset_filter && asset_filter != (s->media[i].audio ? 2 : 1))
        continue;
      if (!studio_asset_in_folder(s->media[i].path, s->asset_folder))
        continue;
      if (has_af && !SDL_strcasestr(s->media[i].name, s->asset_filter) &&
          !SDL_strcasestr(s->media[i].path, s->asset_filter))
        continue;
      indices[count++] = i;
    }
  }

  static const char *const kTypeNames[3] = {"All", "Sprites", "Audio"};
  const float nav_w = studio_drawer_nav_width(w);
  const float toolbar_h = 30.0f;
  StudioDrawerAssetsSpec spec = {
      .panel_rect = studio_ui_area(0.0f, y, w, sh),
      .tab_bar_h = m->tab_bar_h,
      .folder_nav_w = nav_w,
      .toolbar_h = toolbar_h,
      .has_search_text = has_af,
      .scrollable = false,
      .filter_widths = {
          fmaxf(38.0f,
                ceilf(studio_ui_text_width(s, 1, kTypeNames[0])) + 16.0f),
          fmaxf(62.0f,
                ceilf(studio_ui_text_width(s, 1, kTypeNames[1])) + 16.0f),
          fmaxf(54.0f,
                ceilf(studio_ui_text_width(s, 1, kTypeNames[2])) + 16.0f),
      }};
  StudioDrawerAssetsGeom g = {0};
  if (!studio_drawer_assets_layout(spec, &g))
    return;

  const float pad = 8.0f;
  const float gap = 6.0f;
  const float fh = g.file_area_rect.height;
  const float fw = g.file_area_rect.width;
  const float card_h = fh >= 104.0f ? 46.0f : 40.0f;
  const float row_step = card_h + gap;
  const int vis_rows = SDL_max(1, (int)((fh - 12.0f + gap) / row_step));
  int cols = SDL_max(1, (int)((fw - pad * 2.0f + gap) / 128.0f));
  const int total_rows = count > 0 ? (count + cols - 1) / cols : 0;
  const bool scrollable = total_rows > vis_rows;
  if (scrollable) {
    spec.scrollable = true;
    (void)studio_drawer_assets_layout(spec, &g);
    cols = SDL_max(1, (int)((fw - pad * 2.0f - 8.0f + gap) / 128.0f));
  }
  s->drawer_grid_cols = cols;
  const int eff_rows = count > 0 ? (count + cols - 1) / cols : 0;
  const int max_row = SDL_max(0, eff_rows - vis_rows);
  const int start_row = SDL_clamp(s->offset / cols, 0, max_row);
  s->offset = start_row * cols;

  /* Record exact separated region geometry for layout/verification tests. */
  s->edit->assets_folder_rect = g.folder_pane;
  s->edit->assets_type_filter_rect = g.type_filter_rect;
  s->edit->assets_search_rect = g.search_rect;
  s->edit->assets_file_area_rect = g.file_area_rect;
  s->edit->assets_layout_drawn = true;

  /* 1) Dedicated Folder Tree pane on the left. */
  drawer_folder_tree(s, g.folder_pane, g.folder_sep);

  /* 2) Dedicated Assets Toolbar strip (Type Filters | Search | Hint | Paging).
   */
  studio_ui_box(s, g.toolbar_rect, th->surface);
  studio_ui_box(s, g.toolbar_sep, th->separator);
  for (int f = 0; f < 3; ++f) {
    const MtRect fr = g.type_btn_rects[f];
    const bool active = asset_filter == f;
    studio_ui_ui_button(s, fr, FILTER, f, -1, kTypeNames[f], active, false,
                        BTN_DEFAULT);
  }
  studio_ui_box(s, g.filter_search_sep, th->separator);

  if (g.search_rect.width >= 60.0f) {
    const MtRect sb = g.search_rect;
    const bool shover = studio_ui_hot(s, sb, ASSET_SEARCH, 0);
    if (s->searching_assets) {
      studio_ui_focus_framed(s, sb, th->radius_control, th->background);
      s->focus_rect = sb;
      s->focus_visible = true;
    } else {
      studio_ui_rounded_framed(s, sb, th->radius_control,
                               shover ? th->hover : th->background, th->border);
    }
    studio_ui_search_icon(s, sb.x + 6.0f, sb.y + 4.0f,
                          (s->searching_assets || has_af) ? th->text_secondary
                                                          : th->text_muted);
    studio_ui_label(s, sb.x + 24.0f, sb.y + sb.height * 0.5f, 0,
                    has_af ? th->text_primary : th->text_muted,
                    has_af ? s->asset_filter : "Search assets...",
                    fmaxf(20.0f, sb.width - 28.0f));
    if (has_af && g.search_clear_rect.width > 0.0f)
      studio_ui_button(s, g.search_clear_rect, ASSET_SEARCH_CLEAR, 0, -1, "×",
                       false);
  }

  if (g.hint_rect.width >= 96.0f) {
    const char *hint = "Drop files";
    if (g.hint_rect.width >=
        studio_ui_text_width(s, 0, "Drop PNG, WAV, LDtk, TMJ or TSX"))
      hint = "Drop PNG, WAV, LDtk, TMJ or TSX";
    else if (g.hint_rect.width >=
             studio_ui_text_width(s, 0, "Drop images, audio or maps"))
      hint = "Drop images, audio or maps";
    studio_ui_label_ui(s, g.hint_rect.x,
                       g.hint_rect.y + g.hint_rect.height * 0.5f, 0,
                       th->text_muted, hint, g.hint_rect.width);
    s->browser_hint_rect = g.hint_rect;
    s->browser_hint_visible = true;
  }

  if (eff_rows > vis_rows && g.page_prev_rect.width > 0.0f &&
      g.page_next_rect.width > 0.0f) {
    studio_ui_ui_button(s, g.page_prev_rect, BROWSER_PREV, 0, ARROW_LEFT, NULL,
                        false, start_row <= 0, BTN_DEFAULT);
    studio_ui_ui_button(s, g.page_next_rect, BROWSER_NEXT, 0, ARROW_RIGHT, NULL,
                        false, start_row >= max_row, BTN_DEFAULT);
  }

  /* 3) Dedicated File Grid area below the toolbar. */
  const float rx = g.file_area_rect.x;
  const float grid_top = g.file_area_rect.y + 6.0f;
  const float grid_w = fw - pad * 2.0f - (eff_rows > vis_rows ? 8.0f : 0.0f);
  const float card_w = floorf((grid_w - (float)(cols - 1) * gap) / (float)cols);

  if (!count) {
    studio_ui_label(s, rx + 14.0f, grid_top + 20.0f, 0, th->text_muted,
                    "No assets match the active folder or filter.",
                    fmaxf(120.0f, fw - 28.0f));
    return;
  }

  const float thumb_sz = card_h - 10.0f;
  for (int row = 0; row < vis_rows; ++row) {
    for (int col = 0; col < cols; ++col) {
      const int idx_pos = (start_row + row) * cols + col;
      if (idx_pos >= count)
        break;
      const int i = indices[idx_pos];
      Media *m_item = &s->media[i];
      bool dup_name = false;
      for (int k = 0; k < s->count; ++k) {
        if (k != i && SDL_strcmp(s->media[k].name, m_item->name) == 0) {
          dup_name = true;
          break;
        }
      }
      const char *caption = m_item->name;
      if (dup_name)
        caption = SDL_strncmp(m_item->path, "assets/", 7) == 0
                      ? m_item->path + 7
                      : m_item->path;
      const float cx = rx + pad + (float)col * (card_w + gap);
      const float cy = grid_top + (float)row * row_step;
      const MtRect b = studio_ui_area(cx, cy, card_w, card_h);
      const bool hover = studio_ui_hot(s, b, ASSET, i);
      const bool selected =
          s->app.selected < s->app.scene.count &&
          SDL_strcmp(s->app.scene.nodes[s->app.selected].asset, m_item->path) ==
              0;
      const bool png_picked =
          !m_item->audio && !m_item->broken && s->selected_asset == i;
      studio_ui_rounded_framed(s, b, th->radius_card,
                               selected
                                   ? (hover ? th->focus_hover : th->focus_tint)
                               : hover ? th->hover
                                       : th->surface,
                               selected         ? th->focus
                               : png_picked     ? th->pause
                               : m_item->broken ? th->stop
                                                : th->border);
      if (selected || png_picked)
        studio_ui_left_accent_bar(s, b, selected ? th->focus : th->pause);
      const MtRect tb =
          studio_ui_area(cx + 5.0f, cy + 5.0f, thumb_sz, thumb_sz);
      studio_ui_rounded_framed(s, tb, th->radius_control, th->background,
                               selected     ? th->focus
                               : png_picked ? th->pause
                                            : th->border);
      panel_thumbnail(s, m_item,
                      studio_ui_area(tb.x + 3.0f, tb.y + 3.0f, thumb_sz - 6.0f,
                                     thumb_sz - 6.0f));
      const float tx = tb.x + tb.width + 7.0f;
      const float tw_lim = fmaxf(24.0f, b.x + b.width - tx - 6.0f);
      studio_ui_label(s, tx, cy + card_h * 0.36f, selected ? 1 : 0,
                      (m_item->broken || m_item->stale_preview)
                          ? th->stop
                          : th->text_primary,
                      caption, tw_lim);
      char meta[64];
      const char *slash = SDL_strrchr(m_item->path, '/');
      if (m_item->broken) {
        SDL_strlcpy(meta, "Broken", sizeof(meta));
      } else if (m_item->stale_preview) {
        SDL_strlcpy(meta, "Stale · Reimport err", sizeof(meta));
      } else if (m_item->audio) {
        SDL_strlcpy(meta, "Audio · WAV", sizeof(meta));
      } else if (slash && slash > m_item->path) {
        const size_t dlen =
            SDL_min((size_t)(slash - m_item->path), sizeof(meta) - 1U);
        SDL_memcpy(meta, m_item->path, dlen);
        meta[dlen] = '\0';
      } else {
        SDL_strlcpy(meta, "Sprite", sizeof(meta));
      }
      studio_ui_label(
          s, tx, cy + card_h * 0.72f, 0,
          (m_item->broken || m_item->stale_preview) ? th->stop : th->text_muted,
          meta, tw_lim);
    }
  }

  if (eff_rows > vis_rows) {
    const float track_h = fmaxf(20.0f, fh - 12.0f);
    const float thumb_h =
        fmaxf(18.0f, track_h * ((float)vis_rows / (float)eff_rows));
    const float ratio =
        max_row > 0 ? ((float)start_row / (float)max_row) : 0.0f;
    const float thumb_y = grid_top + (track_h - thumb_h) * ratio;
    studio_ui_box(s, studio_ui_area(rx + fw - 6.0f, grid_top, 3.0f, track_h),
                  th->background);
    studio_ui_box(s, studio_ui_area(rx + fw - 6.0f, thumb_y, 3.0f, thumb_h),
                  th->border);
  }
}

/** Alt panelde Console (Output + Diagnostics) görünümünü çizer. */
void panel_output_log(Studio *s) {
  const StudioTheme *th = studio_theme_current();
  const StudioMetrics *m = studio_metrics_current(s);
  s->browser_hint_visible = false;
  s->browser_hint_rect = studio_ui_area(0, 0, 0, 0);
  float sh = s->layout.statusbar.y -
             (s->layout.viewport.y + s->layout.viewport.height);
  if (sh < m->bottom_min_h - 1.0f)
    sh = m->bottom_default_h;
  const float w = s->swap_sides ? s->layout.hierarchy.x : s->layout.inspector.x;
  const float y = s->layout.statusbar.y - sh;
  studio_ui_box(s, studio_ui_area(0.0f, y, w, sh), th->panel);

  const float hdr_x = bottom_panel_header(s, y, w);
  const bool show_diag = s->filter == 3;
  char diag_lbl[32];
  SDL_snprintf(diag_lbl, sizeof(diag_lbl), "Diagnostics %d",
               s->edit->diag_count);
  const float out_w = 64.0f;
  const float dw = fmaxf(108.0f, studio_ui_text_width(s, 1, diag_lbl) + 14.0f);
  const bool controls_in_header = (hdr_x + out_w + 4.0f + dw <= w - 8.0f);
  const float ctrl_y =
      controls_in_header ? (y + 4.0f) : (y + m->tab_bar_h + 4.0f);
  const float ctrl_x = controls_in_header ? hdr_x : 12.0f;
  if (!controls_in_header) {
    studio_ui_box(s, studio_ui_area(0.0f, y + m->tab_bar_h, w, 30.0f),
                  th->surface);
    studio_ui_box(s, studio_ui_area(0.0f, y + m->tab_bar_h + 29.0f, w, 1.0f),
                  th->separator);
  }

  studio_ui_ui_button(s, studio_ui_area(ctrl_x, ctrl_y, out_w, 22.0f),
                      CONSOLE_VIEW, 0, -1, "Output", !show_diag, false,
                      BTN_DEFAULT);
  const MtRect dr = studio_ui_area(ctrl_x + out_w + 4.0f, ctrl_y, dw, 22.0f);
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
  const float right_pad = 70.0f;
  if (show_diag && s->edit->diag_count > 0 && !s->app.playing &&
      dr.x + dr.width + 92.0f <= w - right_pad) {
    studio_ui_ui_button(
        s, studio_ui_area(dr.x + dr.width + 6.0f, ctrl_y, 82.0f, 22.0f),
        DIAG_REPAIR_ALL, 0, -1, "Repair All", false, false, BTN_DEFAULT);
    info_x = dr.x + dr.width + 94.0f;
  }
  if (show_diag && info_x + 110.0f <= w - right_pad) {
    const StudioAssetDepSummary deps = studio_asset_collect_deps(s);
    char dep_lbl[64];
    SDL_snprintf(dep_lbl, sizeof dep_lbl, "Refs:%d  Broken:%d", deps.total_refs,
                 deps.broken_refs);
    studio_ui_label(s, info_x, ctrl_y + 11.0f, 0,
                    deps.broken_refs > 0 ? th->stop : th->text_muted, dep_lbl,
                    fmaxf(40.0f, w - 72.0f - info_x));
  }
  const float body_y =
      controls_in_header ? (y + 36.0f) : (y + m->tab_bar_h + 36.0f);
  const float body_h = fmaxf(32.0f, (y + sh) - body_y - 4.0f);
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
    const bool linked =
        s->log_node_ids[i] != 0U || s->log_script_lines[i] != 0U;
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
