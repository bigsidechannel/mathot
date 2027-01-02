#include "drawer_layout.h"
#include <math.h>

StudioBottomTab studio_bottom_active_tab(const Studio *s) {
  if (!s)
    return STUDIO_BOTTOM_TAB_ASSETS;
  if (s->show_log)
    return STUDIO_BOTTOM_TAB_CONSOLE;
  if (s->filter == 6)
    return STUDIO_BOTTOM_TAB_RULES;
  if (s->filter == 4)
    return STUDIO_BOTTOM_TAB_ANIMATION;
  if (s->filter == 5)
    return STUDIO_BOTTOM_TAB_SYSTEMS;
  return STUDIO_BOTTOM_TAB_ASSETS;
}

static void remember_asset_type_filter(Studio *s) {
  if (s && s->edit && !s->show_log && s->filter >= 0 && s->filter <= 2)
    s->edit->asset_type_filter = s->filter;
}

static bool apply_tab_selection(Studio *s, StudioBottomTab tab,
                                bool allow_collapse) {
  if (!s || (int)tab < 0 || (int)tab >= STUDIO_BOTTOM_TAB_COUNT)
    return false;
  if (s->edit)
    s->edit->diag_focus = false;

  const StudioBottomTab cur = studio_bottom_active_tab(s);
  if (allow_collapse && !s->hide_bottom && cur == tab) {
    remember_asset_type_filter(s);
    s->hide_bottom = true;
    s->show_log = false;
    studio_apply_layout(s);
    return true;
  }

  remember_asset_type_filter(s);
  const bool was_hidden = s->hide_bottom;
  s->hide_bottom = false;
  s->offset = 0;

  switch (tab) {
  case STUDIO_BOTTOM_TAB_ASSETS: {
    s->show_log = false;
    const int saved = s->edit ? SDL_clamp(s->edit->asset_type_filter, 0, 2) : 0;
    s->filter = saved;
    break;
  }
  case STUDIO_BOTTOM_TAB_RULES:
    s->show_log = false;
    s->filter = 6;
    break;
  case STUDIO_BOTTOM_TAB_ANIMATION:
    s->show_log = false;
    s->filter = 4;
    s->anim_scroll = 0;
    break;
  case STUDIO_BOTTOM_TAB_SYSTEMS:
    s->show_log = false;
    s->filter = 5;
    break;
  case STUDIO_BOTTOM_TAB_CONSOLE:
    s->show_log = true;
    break;
  default:
    return false;
  }
  if (was_hidden)
    studio_apply_layout(s);
  return true;
}

bool studio_drawer_tab_activate(Studio *s, int tab_index) {
  if (!s || tab_index < 0 || tab_index >= STUDIO_BOTTOM_TAB_COUNT)
    return false;
  return apply_tab_selection(s, (StudioBottomTab)tab_index, true);
}

bool studio_drawer_tab_select(Studio *s, StudioBottomTab tab) {
  return apply_tab_selection(s, tab, false);
}

static bool finite_pos(float v) { return isfinite(v) && v > 0.0f; }

bool studio_drawer_assets_layout(StudioDrawerAssetsSpec spec,
                                 StudioDrawerAssetsGeom *out) {
  if (!out)
    return false;
  const MtRect p = spec.panel_rect;
  if (!isfinite(p.x) || !isfinite(p.y) || !finite_pos(p.width) ||
      !finite_pos(p.height) || !finite_pos(spec.tab_bar_h) ||
      !finite_pos(spec.folder_nav_w) || !finite_pos(spec.toolbar_h))
    return false;
  if (p.width < 320.0f || p.height < spec.tab_bar_h + spec.toolbar_h + 36.0f)
    return false;

  const float body_y = floorf(p.y + spec.tab_bar_h);
  const float body_h = floorf(p.y + p.height - body_y);
  const float max_nav = floorf(p.width * 0.42f);
  const float nav_w = floorf(SDL_clamp(spec.folder_nav_w, 120.0f, max_nav));
  const float rx = floorf(p.x + nav_w + 1.0f);
  const float rw = floorf(p.x + p.width - rx);
  if (rw < 180.0f)
    return false;

  StudioDrawerAssetsGeom g = {0};
  g.folder_pane = studio_metric_snap_rect((MtRect){p.x, body_y, nav_w, body_h});
  g.folder_sep =
      studio_metric_snap_rect((MtRect){p.x + nav_w, body_y, 1.0f, body_h});

  const float tb_h = floorf(spec.toolbar_h);
  g.toolbar_rect = studio_metric_snap_rect((MtRect){rx, body_y, rw, tb_h});
  g.toolbar_sep =
      studio_metric_snap_rect((MtRect){rx, body_y + tb_h, rw, 1.0f});

  const float file_y = body_y + tb_h + 1.0f;
  const float file_h = fmaxf(24.0f, (body_y + body_h) - file_y);
  g.file_area_rect = studio_metric_snap_rect((MtRect){rx, file_y, rw, file_h});

  /* Inside toolbar_rect: [All][Sprites][Audio] | [Search][x] [Drop hint] [<][>]
   */
  const float pad_x = 8.0f;
  const float ctrl_h = fminf(22.0f, fmaxf(18.0f, tb_h - 6.0f));
  const float ctrl_y = floorf(body_y + (tb_h - ctrl_h) * 0.5f);
  const float pill_gap = 4.0f;

  float right_lim = rx + rw - pad_x;
  if (spec.scrollable) {
    right_lim -= 26.0f;
    g.page_next_rect =
        studio_metric_snap_rect((MtRect){right_lim, ctrl_y, 26.0f, ctrl_h});
    right_lim -= 30.0f;
    g.page_prev_rect =
        studio_metric_snap_rect((MtRect){right_lim, ctrl_y, 26.0f, ctrl_h});
    right_lim -= 8.0f;
  }

  float cur_x = rx + pad_x;
  const float fstart_x = cur_x;
  const float def_w[3] = {34.0f, 56.0f, 48.0f};
  for (int i = 0; i < 3; ++i) {
    const float fw =
        (isfinite(spec.filter_widths[i]) && spec.filter_widths[i] >= 28.0f)
            ? floorf(spec.filter_widths[i])
            : def_w[i];
    g.type_btn_rects[i] =
        studio_metric_snap_rect((MtRect){cur_x, ctrl_y, fw, ctrl_h});
    cur_x += fw + (i < 2 ? pill_gap : 0.0f);
  }
  g.type_filter_rect = studio_metric_snap_rect(
      (MtRect){fstart_x, ctrl_y, fmaxf(1.0f, cur_x - fstart_x), ctrl_h});

  const float sep_x = cur_x + 6.0f;
  g.filter_search_sep = studio_metric_snap_rect(
      (MtRect){sep_x, ctrl_y + 2.0f, 1.0f, ctrl_h - 4.0f});

  const float search_x = sep_x + 7.0f;
  const float avail = fmaxf(0.0f, right_lim - search_x);
  const float desired_search = avail >= 320.0f   ? 188.0f
                               : avail >= 240.0f ? 148.0f
                                                 : fminf(132.0f, avail);
  if (desired_search >= 76.0f) {
    const float clear_w = spec.has_search_text ? 22.0f : 0.0f;
    const float clear_gap = spec.has_search_text ? 2.0f : 0.0f;
    const float sw = floorf(desired_search - clear_w - clear_gap);
    g.search_rect =
        studio_metric_snap_rect((MtRect){search_x, ctrl_y, sw, ctrl_h});
    if (spec.has_search_text) {
      g.search_clear_rect = studio_metric_snap_rect(
          (MtRect){search_x + sw + clear_gap, ctrl_y, clear_w, ctrl_h});
    }
    const float hint_x = search_x + desired_search + 8.0f;
    const float hint_avail = right_lim - hint_x;
    if (hint_avail >= 96.0f) {
      g.hint_rect = studio_metric_snap_rect(
          (MtRect){hint_x, ctrl_y + 3.0f, floorf(hint_avail),
                   fmaxf(12.0f, ctrl_h - 6.0f)});
    }
  }

  *out = g;
  return true;
}
