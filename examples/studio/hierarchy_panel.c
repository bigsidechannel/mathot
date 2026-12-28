#include "panels.h"
#include "widgets.h"
#include "outliner.h"
#include <math.h>

void panel_tree(Studio *s, MtEditorScene *scene) {
  const StudioTheme *th = studio_theme_current();
  const MtRect r = s->layout.hierarchy;
  const float x = r.x;
  const bool narrow = r.width < 168.0f;
  studio_ui_box(s, r, th->panel);
  studio_ui_box(s, studio_ui_area(x, r.y, r.width, 34), th->panel);
  studio_ui_box(s, studio_ui_area(x, r.y, r.width, 1),
                s->picking_parent ? th->focus : th->separator);
  studio_ui_box(s, studio_ui_area(x, r.y + 34, r.width, 1), th->separator);
  const float hdr_ix = narrow ? x + 8.0f : x + 12.0f;
  const float hdr_tx = narrow ? x + 26.0f : x + 34.0f;
  studio_ui_icon_md(s, 7, hdr_ix, r.y + 9,
                    s->picking_parent ? th->focus : th->text_secondary);
  studio_ui_label_ui(s, hdr_tx, r.y + 17, 1, th->text_primary,
                     s->picking_parent ? "Pick Parent" : "Outliner",
                     fmaxf(44.0f, r.width - (hdr_tx - x) - 44.0f));

  if (s->active_layer_filter >= s->layer_count)
    s->active_layer_filter = -1;
  const bool has_filter =
      s->tree_filter[0] != '\0' || s->active_layer_filter >= 0;
  const float search_w = has_filter ? r.width - 42.0f : r.width - 16.0f;
  const MtRect search_box = studio_ui_area(x + 8, r.y + 40, search_w, 24);
  const bool search_hover = studio_ui_hot(s, search_box, TREE_SEARCH, 0);
  if (s->searching_tree)
    studio_ui_focus_framed(s, search_box, th->radius_control, th->background);
  else
    studio_ui_rounded_framed(s, search_box, th->radius_control,
                             search_hover ? th->hover : th->background,
                             th->border);
  studio_ui_search_icon(s, search_box.x + 6.0f, search_box.y + 5.0f,
                        (s->searching_tree || has_filter) ? th->text_secondary
                                                          : th->text_muted);
  studio_ui_label(s, search_box.x + 24.0f, search_box.y + 12.0f, 0,
                  has_filter ? th->text_primary : th->text_muted,
                  has_filter ? s->tree_filter : "Search...",
                  fmaxf(20.0f, search_box.width - 28.0f));
  if (has_filter)
    studio_ui_button(s, studio_ui_area(x + r.width - 30, r.y + 40, 22, 24),
                     TREE_SEARCH_CLEAR, 0, -1, "×", false);

  int raw_total = studio_tree_order(s, scene, !has_filter);
  if (raw_total < 0) {
    studio_status(s, "Unable to build the scene tree.");
    s->ok = false;
    return;
  }
  TreeWorkspace *order = s->tree_workspace;
  int total = 0;
  for (int i = 0; i < raw_total; ++i) {
    if (studio_node_matches_query(s, &scene->nodes[order[i].row.index],
                                  s->tree_filter, s->active_layer_filter))
      order[total++].row = order[i].row;
  }
  char number[32];
  if (s->multi_sel_count > 1)
    SDL_snprintf(number, sizeof(number), "%d/%zu", s->multi_sel_count,
                 scene->count);
  else if (has_filter)
    SDL_snprintf(number, sizeof(number), "%d/%zu", total, scene->count);
  else
    SDL_snprintf(number, sizeof(number), "%zu", scene->count);
  studio_ui_label_numeric(s, x + r.width - 10.0f, r.y + 17, 1,
                          (has_filter || s->multi_sel_count > 1)
                              ? th->text_primary
                              : th->text_secondary,
                          number, 42.0f);

  const bool show_tile_bar = s->app.tool != MT_ETOOL_SELECT;
  const bool show_tile_extra =
      show_tile_bar && s->app.tool == MT_ETOOL_TILE_PAINT && r.height >= 260.0f;
  const bool show_zorder_bar = s->hide_right && !show_tile_bar &&
                               !s->app.playing &&
                               s->app.selected < scene->count;
  const bool stacked_tile = show_tile_bar && r.width < 168.0f;
  const bool stacked_zorder = show_zorder_bar && r.width < 168.0f;
  const float base_tile_h = stacked_tile ? 68.0f : 42.0f;
  const float footer_h =
      show_tile_bar
          ? (base_tile_h + (show_tile_extra ? 78.0f : 0.0f))
          : (show_zorder_bar ? (stacked_zorder ? 62.0f : 36.0f) : 8.0f);
  const bool show_layer_strip = s->layer_count > 0;
  if (show_layer_strip) {
    const int li = s->active_layer_filter >= 0 ? s->active_layer_filter : 0;
    const StudioLayer *aly = &s->layers[li];
    char lbuf[40];
    if (s->active_layer_filter >= 0)
      SDL_snprintf(lbuf, sizeof lbuf, "L:%.10s", aly->name);
    else
      SDL_strlcpy(lbuf, "L:All", sizeof lbuf);
    const float sy = r.y + 68.0f;
    const float avail = fmaxf(96.0f, r.width - 16.0f);
    const float btn_w = 24.0f;
    const float gap = 3.0f;
    const float chip_w = fmaxf(28.0f, avail - 3.0f * (btn_w + gap));
    studio_ui_ui_button(s, studio_ui_area(x + 8.0f, sy, chip_w, 22.0f),
                        LAYER_FILTER, 0, -1, lbuf, s->active_layer_filter >= 0,
                        false, BTN_DEFAULT);
    float bx = x + 8.0f + chip_w + gap;
    studio_ui_ui_button(s, studio_ui_area(bx, sy, btn_w, 22.0f), LAYER_LOCK, 0,
                        -1, "Lk", aly->locked, s->app.playing, BTN_DEFAULT);
    bx += btn_w + gap;
    studio_ui_ui_button(s, studio_ui_area(bx, sy, btn_w, 22.0f), LAYER_VIS, 0,
                        -1, "V", aly->visible, false, BTN_DEFAULT);
    bx += btn_w + gap;
    studio_ui_ui_button(s, studio_ui_area(bx, sy, btn_w, 22.0f), LAYER_SOLO, 0,
                        -1, "S", s->solo_active, false, BTN_DEFAULT);
  }
  const float top_off = show_layer_strip ? 96.0f : 70.0f;
  const float list_top = r.y + top_off;
  const float list_h = fmaxf(32.0f, r.height - top_off - footer_h);
  const int rows = SDL_max(1, (int)(list_h / 32.0f));
  s->row = SDL_clamp(s->row, 0, SDL_max(0, total - rows));
  const bool scrollable = total > rows;
  const float right_pad = scrollable ? 12.0f : 8.0f;

  for (int j = 0; j < rows && s->row + j < total; ++j) {
    const TreeRow tr = order[s->row + j].row;
    const int i = tr.index;
    const int depth = has_filter ? 0 : SDL_min(tr.depth, 4);
    const float indent = (float)depth * 14.0f;
    const MtEditorNode *n = &scene->nodes[i];
    const float y = list_top + (float)j * 32.0f;
    const MtRect item =
        studio_ui_area(x + 8.0f, y, r.width - 8.0f - right_pad, 30.0f);
    bool hover = studio_ui_hot(s, item, SELECT, i);
    const bool primary = (size_t)i == s->app.selected;
    const bool multi = studio_is_selected(s, n->id);
    const bool selected = primary || multi;
    if (selected) {
      studio_ui_rounded_box_alpha(s, item, th->radius_control,
                                  hover ? th->focus_hover : th->focus_tint,
                                  1.0f);
      studio_ui_left_accent_bar(s, item, th->focus);
    } else if (hover) {
      studio_ui_rounded_box_alpha(s, item, th->radius_control, th->hover, 1.0f);
    }
    if (primary) {
      s->focus_rect = item;
      s->focus_visible = true;
    }
    if (!has_filter && depth > 0) {
      const uint32_t branch = selected ? th->focus : th->separator;
      for (int d = 1; d < depth; ++d) {
        if (tr.ancestor_mask & (uint8_t)(1U << d)) {
          const float gx = item.x + 10.0f + (float)(d - 1) * 14.0f;
          studio_ui_box(s, studio_ui_area(gx, y, 1.0f, 30.0f), th->separator);
        }
      }
      const float gx = item.x + 10.0f + (float)(depth - 1) * 14.0f;
      studio_ui_box(s, studio_ui_area(gx, y, 1.0f, tr.is_last ? 16.0f : 30.0f),
                    branch);
      studio_ui_box(s, studio_ui_area(gx, y + 15.0f, 9.0f, 1.0f), branch);
    }
    float cx = item.x + 9.0f + indent;
    if (tr.has_children && !has_filter) {
      const MtRect tog = studio_ui_area(cx - 2.0f, y + 6.0f, 14.0f, 18.0f);
      const bool thov = studio_ui_hot(s, tog, TREE_TOGGLE, i);
      const bool expanded = !studio_tree_is_collapsed(s, n->id);
      studio_ui_chevron_icon(s, tog.x + 2.0f, tog.y + 5.0f, expanded,
                             thov || selected ? th->text_primary
                                              : th->text_secondary);
      cx += 13.0f;
    } else {
      cx += 6.0f;
    }
    const bool is_prefab = studio_prefab_ref_find_const(s, n->id) != NULL;
    Media *m = studio_find(s, n->asset);
    studio_ui_rounded_framed(s, studio_ui_area(cx, y + 4.0f, 22.0f, 22.0f),
                             3.0f, th->background,
                             is_prefab ? th->focus : th->border);
    panel_thumbnail(s, m, studio_ui_area(cx + 2.0f, y + 6.0f, 18.0f, 18.0f));
    const float lock_x = item.x + item.width - 48.0f;
    const float vis_x = item.x + item.width - 25.0f;
    const float name_x = cx + 27.0f;
    studio_ui_label(s, name_x, y + 15.0f, selected ? 1 : 0,
                    selected     ? th->text_primary
                    : n->visible ? th->text_primary
                                 : th->text_muted,
                    n->name, fmaxf(16.0f, lock_x - name_x - 4.0f));
    const bool locked =
        studio_is_locked(s, n->id) || studio_node_layer_locked(s, n->id);
    const MtRect lock_r = studio_ui_area(lock_x, y + 3.0f, 22.0f, 24.0f);
    const bool lhover = studio_ui_hot(s, lock_r, LOCK_NODE, i);
    if (lhover)
      studio_ui_rounded_box_alpha(s, lock_r, th->radius_control,
                                  selected ? th->focus_hover : th->hover, 1.0f);
    studio_ui_lock_icon(s, lock_r.x + 4.0f, lock_r.y + 5.0f, locked,
                        locked     ? th->pause
                        : lhover   ? th->text_primary
                        : selected ? th->text_secondary
                                   : th->text_muted);
    const MtRect vis_r = studio_ui_area(vis_x, y + 3.0f, 24.0f, 24.0f);
    hover = studio_ui_hot(s, vis_r, VISIBLE, i);
    if (hover)
      studio_ui_rounded_box_alpha(s, vis_r, th->radius_control,
                                  selected ? th->focus_hover : th->hover, 1.0f);
    studio_ui_icon_sm(s, n->visible ? 8 : 23, vis_r.x + 5.0f, vis_r.y + 5.0f,
                      hover        ? th->text_primary
                      : n->visible ? th->text_secondary
                                   : th->text_muted);
  }

  if (scrollable) {
    const float track_h = list_h - 4.0f;
    const float thumb_h = fmaxf(20.0f, track_h * ((float)rows / (float)total));
    const float ratio = (float)s->row / (float)SDL_max(1, total - rows);
    const float thumb_y = list_top + 2.0f + (track_h - thumb_h) * ratio;
    studio_ui_box(
        s, studio_ui_area(x + r.width - 6.0f, list_top + 2.0f, 3.0f, track_h),
        th->background);
    studio_ui_box(s, studio_ui_area(x + r.width - 6.0f, thumb_y, 3.0f, thumb_h),
                  th->border);
  }

  if (show_tile_bar) {
    const float bar_top = r.y + r.height - footer_h;
    studio_ui_box(s, studio_ui_area(x, bar_top, r.width, footer_h), th->panel);
    studio_ui_box(s, studio_ui_area(x, bar_top, r.width, 1.0f), th->separator);
    if (stacked_tile) {
      const float bw = r.width - 16.0f;
      studio_ui_button(s, studio_ui_area(x + 8.0f, bar_top + 6.0f, bw, 26.0f),
                       TILE_LAYER, 0, -1,
                       s->tile_layer ? "Layer: Front" : "Layer: Back",
                       s->tile_layer != 0);
      studio_ui_button(s, studio_ui_area(x + 8.0f, bar_top + 36.0f, bw, 26.0f),
                       TILE_ERASE, 0, -1, s->tile_erase ? "Eraser" : "Brush",
                       s->tile_erase);
    } else {
      const float sub_y = bar_top + 8.0f;
      const float avail_w = r.width - 20.0f;
      const float lw = floorf(avail_w * (r.width < 176.0f ? 0.65f : 0.60f));
      const float rw = avail_w - lw - 4.0f;
      studio_ui_button(
          s, studio_ui_area(x + 8.0f, sub_y, lw, 26.0f), TILE_LAYER, 0, -1,
          s->tile_layer ? "Layer: Front" : "Layer: Back", s->tile_layer != 0);
      studio_ui_button(s, studio_ui_area(x + 12.0f + lw, sub_y, rw, 26.0f),
                       TILE_ERASE, 0, -1, s->tile_erase ? "Eraser" : "Brush",
                       s->tile_erase);
    }
    if (show_tile_extra) {
      const float mode_y = bar_top + base_tile_h;
      const float bw = r.width - 16.0f;
      const float gap = 2.0f;
      const float mw = floorf((bw - gap * 4.0f) / 5.0f);
      const char *const mlabels_wide[5] = {"Br", "Fill", "Rect", "Pick", "Clr"};
      const char *const mlabels_narrow[5] = {"B", "F", "R", "P", "X"};
      const char *const *ml = r.width < 208.0f ? mlabels_narrow : mlabels_wide;
      for (int m = 0; m < 4; ++m) {
        const float mx = x + 8.0f + (float)m * (mw + gap);
        studio_ui_button(s, studio_ui_area(mx, mode_y, mw, 22.0f), TILE_MODE, m,
                         -1, ml[m], !s->tile_erase && s->tile_mode == m);
      }
      const float cx = x + 8.0f + 4.0f * (mw + gap);
      studio_ui_button(s,
                       studio_ui_area(cx, mode_y,
                                      fmaxf(20.0f, x + r.width - 8.0f - cx),
                                      22.0f),
                       TILE_CLEAR, 0, -1, ml[4], false);

      const float pal_y = mode_y + 26.0f;
      const float pgap = 2.0f;
      const float pw = floorf((bw - pgap * 7.0f) / 8.0f);
      const uint8_t active_id =
          (s->tile_brush >= 1 && s->tile_brush <= STUDIO_TILE_PALETTE_COUNT)
              ? s->tile_brush
              : 1;
      for (int p_i = 0; p_i < STUDIO_TILE_PALETTE_COUNT; ++p_i) {
        const uint8_t tid = (uint8_t)(p_i + 1);
        const float px = x + 8.0f + (float)p_i * (pw + pgap);
        const MtRect sw = studio_ui_area(px, pal_y, pw, 18.0f);
        const bool hov = studio_ui_hot(s, sw, TILE_PALETTE, tid);
        const bool sel = !s->tile_erase && active_id == tid;
        studio_ui_rounded_framed(s, sw, 3.0f, studio_tile_palette_color(tid),
                                 sel ? th->focus
                                     : (hov ? th->text_primary : th->border));
      }
      const float util_y = pal_y + 22.0f;
      const float hw_btn = floorf((bw - 4.0f) * 0.5f);
      studio_ui_ui_button(s, studio_ui_area(x + 8.0f, util_y, hw_btn, 22.0f),
                          TILE_AUTO_COLLISION, 0, -1,
                          r.width < 180.0f ? "Auto" : "Auto Col", false,
                          s->app.playing, BTN_DEFAULT);
      studio_ui_ui_button(
          s,
          studio_ui_area(x + 12.0f + hw_btn, util_y, bw - 4.0f - hw_btn, 22.0f),
          TILE_ATLAS_TOGGLE, 0, -1, "Atlas", s->tile_use_atlas, s->app.playing,
          BTN_DEFAULT);
    }
  } else if (show_zorder_bar) {
    const float bar_top = r.y + r.height - footer_h;
    const float bw = r.width - 16.0f;
    const bool can_back = studio_can_reorder_selected(s, STUDIO_ZORDER_BACK);
    const bool can_bwd = studio_can_reorder_selected(s, STUDIO_ZORDER_BACKWARD);
    const bool can_fwd = studio_can_reorder_selected(s, STUDIO_ZORDER_FORWARD);
    const bool can_front = studio_can_reorder_selected(s, STUDIO_ZORDER_FRONT);
    studio_ui_box(s, studio_ui_area(x, bar_top, r.width, footer_h), th->panel);
    studio_ui_box(s, studio_ui_area(x, bar_top, r.width, 1.0f), th->separator);
    if (stacked_zorder) {
      const float half_w = floorf((bw - 4.0f) * 0.5f);
      const float right_w = bw - 4.0f - half_w;
      const float row1_y = bar_top + 5.0f;
      const float row2_y = bar_top + 33.0f;
      studio_ui_ui_button(s, studio_ui_area(x + 8.0f, row1_y, half_w, 24.0f),
                          ZORDER_OUTLINER, STUDIO_ZORDER_BACK, -1, "Back",
                          false, !can_back, BTN_DEFAULT);
      studio_ui_ui_button(
          s, studio_ui_area(x + 12.0f + half_w, row1_y, right_w, 24.0f),
          ZORDER_OUTLINER, STUDIO_ZORDER_FRONT, -1, "Front", false, !can_front,
          BTN_DEFAULT);
      studio_ui_ui_button(s, studio_ui_area(x + 8.0f, row2_y, half_w, 24.0f),
                          ZORDER_OUTLINER, STUDIO_ZORDER_BACKWARD, ARROW_UP,
                          NULL, false, !can_bwd, BTN_DEFAULT);
      studio_ui_ui_button(
          s, studio_ui_area(x + 12.0f + half_w, row2_y, right_w, 24.0f),
          ZORDER_OUTLINER, STUDIO_ZORDER_FORWARD, ARROW_DOWN, NULL, false,
          !can_fwd, BTN_DEFAULT);
    } else {
      const float sub_y = bar_top + 6.0f;
      const float avail = bw - 12.0f;
      const float w0 = floorf(avail * 0.29f);
      const float w1 = floorf(avail * 0.20f);
      const float w2 = floorf(avail * 0.20f);
      const float w3 = avail - w0 - w1 - w2;
      float bx = x + 8.0f;
      studio_ui_ui_button(s, studio_ui_area(bx, sub_y, w0, 24.0f),
                          ZORDER_OUTLINER, STUDIO_ZORDER_BACK, -1, "Back",
                          false, !can_back, BTN_DEFAULT);
      bx += w0 + 4.0f;
      studio_ui_ui_button(s, studio_ui_area(bx, sub_y, w1, 24.0f),
                          ZORDER_OUTLINER, STUDIO_ZORDER_BACKWARD, ARROW_UP,
                          NULL, false, !can_bwd, BTN_DEFAULT);
      bx += w1 + 4.0f;
      studio_ui_ui_button(s, studio_ui_area(bx, sub_y, w2, 24.0f),
                          ZORDER_OUTLINER, STUDIO_ZORDER_FORWARD, ARROW_DOWN,
                          NULL, false, !can_fwd, BTN_DEFAULT);
      bx += w2 + 4.0f;
      studio_ui_ui_button(s, studio_ui_area(bx, sub_y, w3, 24.0f),
                          ZORDER_OUTLINER, STUDIO_ZORDER_FRONT, -1, "Front",
                          false, !can_front, BTN_DEFAULT);
    }
  }

  studio_ui_box(
      s, studio_ui_area(s->swap_sides ? x : x + r.width - 1, r.y, 1, r.height),
      th->separator);
}
