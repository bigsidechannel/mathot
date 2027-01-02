#include "theme.h"
#include <math.h>

const StudioTheme studio_theme_obsidian_dark = {
    .background = 0x111111U,
    .panel = 0x191919U,
    .surface = 0x232323U,
    .hover = 0x2D2D2DU,
    .active = 0x282828U,
    .disabled = 0x1D1D1DU,

    .border = 0x2C2C2CU,
    .border_disabled = 0x222222U,
    .separator = 0x252525U,

    .text_primary = 0xE6E6E6U,
    .text_secondary = 0x9E9E9EU,
    .text_muted = 0x686868U,
    .text_on_accent = 0xFFFFFFU,

    .focus = 0x2D7FF9U,
    .focus_hover = 0x243E66U,
    .focus_tint = 0x1C304DU,
    .focus_active = 0x256CE0U,

    .play = 0x2EA043U,
    .play_hover = 0x39B44FU,
    .play_tint = 0x1B2E20U,

    .pause = 0xD29922U,
    .pause_hover = 0xE1A832U,
    .pause_tint = 0x2E2718U,

    .stop = 0xD94A4AU,
    .stop_hover = 0xE65D5DU,
    .stop_tint = 0x321D1DU,

    .axis_x = 0xE05252U,
    .axis_y = 0x4BB543U,
    .axis_rotation = 0x4C8BF5U,

    .space_xs = 4.0f,
    .space_sm = 8.0f,
    .space_md = 12.0f,
    .space_lg = 16.0f,

    .radius_control = 4.0f,
    .radius_card = 6.0f,

    .icon_md = 16.0f,
    .icon_sm = 14.0f,

    .border_width = 1.0f,
    .accent_bar_width = 2.0f,
    .focus_ring_width = 2.0f,

    .toolbar_height = 44.0f,
    .statusbar_height = 24.0f,
    .section_header_height = 32.0f,
    .tab_bar_height = 30.0f,
    .control_height = 28.0f,
    .control_height_compact = 24.0f,
    .row_height = 30.0f,
    .row_pitch = 32.0f,

    .font_height_body = 14.0f,
    .font_height_label = 16.0f,
    .font_height_title = 20.0f,

    .outliner_default_w = 240.0f,
    .inspector_default_w = 320.0f,
    .bottom_default_h = 240.0f,
    .outliner_min_w = 152.0f,
    .inspector_min_w = 204.0f,
    .bottom_min_h = 154.0f,
    .viewport_min_w = 320.0f,
    .viewport_min_h = 180.0f,
    .bottom_min_w = 608.0f,

    .overlay_alpha = 0.88f,
    .scrim_alpha = 0.62f,
    .grid_alpha = 0.085f,
};

static float srgb_to_linear(uint32_t channel_byte) {
  const float v = (float)(channel_byte & 0xFFU) / 255.0f;
  return v < 0.04045f ? v / 12.92f : powf((v + 0.055f) / 1.055f, 2.4f);
}

typedef struct {
  float base;
  float scale;
  float min_px;
} ScalePxSpec;

static float scale_px(ScalePxSpec spec) {
  const float scaled = roundf(spec.base * spec.scale);
  return scaled < spec.min_px ? spec.min_px : scaled;
}

const StudioTheme *studio_theme_current(void) {
  return &studio_theme_obsidian_dark;
}

/* NOLINTBEGIN(bugprone-easily-swappable-parameters) */
MtColor studio_theme_color(uint32_t rgb, float alpha) {
  const float a = alpha < 0.0f ? 0.0f : (alpha > 1.0f ? 1.0f : alpha);
  return (MtColor){srgb_to_linear(rgb >> 16), srgb_to_linear(rgb >> 8),
                   srgb_to_linear(rgb), a};
}
/* NOLINTEND(bugprone-easily-swappable-parameters) */

bool studio_theme_validate(const StudioTheme *t) {
  if (!t)
    return false;
  return t->background == 0x111111U && t->panel == 0x191919U &&
         t->surface == 0x232323U && t->hover == 0x2D2D2DU &&
         t->border == 0x2C2C2CU && t->separator == 0x252525U &&
         t->text_primary == 0xE6E6E6U && t->text_secondary == 0x9E9E9EU &&
         t->text_muted == 0x686868U && t->focus == 0x2D7FF9U &&
         t->play == 0x2EA043U && t->pause == 0xD29922U &&
         t->stop == 0xD94A4AU && t->axis_x == 0xE05252U &&
         t->axis_y == 0x4BB543U && t->axis_rotation == 0x4C8BF5U &&
         t->space_xs == 4.0f && t->space_sm == 8.0f && t->space_md == 12.0f &&
         t->space_lg == 16.0f && t->radius_control == 4.0f &&
         t->radius_card == 6.0f && t->icon_md == 16.0f && t->icon_sm == 14.0f &&
         t->border_width == 1.0f && t->accent_bar_width == 2.0f &&
         t->focus_ring_width == 2.0f && t->toolbar_height == 44.0f &&
         t->statusbar_height == 24.0f && t->section_header_height == 32.0f &&
         t->tab_bar_height == 30.0f && t->control_height == 28.0f &&
         t->control_height_compact == 24.0f && t->row_height == 30.0f &&
         t->row_pitch == 32.0f && t->font_height_body == 14.0f &&
         t->font_height_label == 16.0f && t->font_height_title == 20.0f &&
         t->outliner_default_w == 240.0f && t->inspector_default_w == 320.0f &&
         t->bottom_default_h == 240.0f && t->outliner_min_w == 152.0f &&
         t->inspector_min_w == 204.0f && t->bottom_min_h == 154.0f &&
         t->viewport_min_w == 320.0f && t->viewport_min_h == 180.0f &&
         t->bottom_min_w == 608.0f && t->overlay_alpha > 0.0f &&
         t->overlay_alpha <= 1.0f && t->scrim_alpha > 0.0f &&
         t->scrim_alpha <= 1.0f && t->grid_alpha > 0.0f &&
         t->grid_alpha <= 1.0f;
}

bool studio_ui_scale_valid(float raw_scale) {
  return isfinite(raw_scale) && raw_scale >= 1.0f && raw_scale <= 2.0f;
}

float studio_ui_scale_sanitize(float raw_scale) {
  if (!isfinite(raw_scale) || raw_scale <= 0.0f)
    return 1.0f;
  if (raw_scale < 1.0f)
    return 1.0f;
  if (raw_scale > 2.0f)
    return 2.0f;
  return raw_scale;
}

bool studio_metrics_resolve(const StudioTheme *theme, StudioMetricsQuery query,
                            StudioMetrics *out) {
  if (!theme || !out || !studio_theme_validate(theme) || query.width < 320U ||
      query.height < 240U)
    return false;

  const float scale = studio_ui_scale_sanitize(query.ui_scale);
  const float w = (float)query.width;
  const float h = (float)query.height;
  const float logical_w = w / scale;
  const float logical_h = h / scale;
  const bool compact = logical_w < 1100.0f || logical_h < 720.0f;

  StudioMetrics m = {0};
  m.ui_scale = scale;
  m.compact = compact;

  m.space_xs = scale_px((ScalePxSpec){theme->space_xs, scale, 2.0f});
  m.space_sm = scale_px((ScalePxSpec){theme->space_sm, scale, 4.0f});
  m.space_md = scale_px((ScalePxSpec){theme->space_md, scale, 6.0f});
  m.space_lg = scale_px((ScalePxSpec){theme->space_lg, scale, 8.0f});

  m.radius_control =
      scale_px((ScalePxSpec){theme->radius_control, scale, 2.0f});
  m.radius_card = scale_px((ScalePxSpec){theme->radius_card, scale, 3.0f});
  m.border_width = scale_px((ScalePxSpec){theme->border_width, scale, 1.0f});
  m.accent_bar_width =
      scale_px((ScalePxSpec){theme->accent_bar_width, scale, 1.0f});
  m.focus_ring_width =
      scale_px((ScalePxSpec){theme->focus_ring_width, scale, 1.0f});

  m.icon_md = scale_px((ScalePxSpec){theme->icon_md, scale, 12.0f});
  m.icon_sm = scale_px((ScalePxSpec){theme->icon_sm, scale, 10.0f});

  m.font_body_h =
      scale_px((ScalePxSpec){theme->font_height_body, scale, 10.0f});
  m.font_label_h =
      scale_px((ScalePxSpec){theme->font_height_label, scale, 12.0f});
  m.font_title_h =
      scale_px((ScalePxSpec){theme->font_height_title, scale, 14.0f});

  m.toolbar_h = scale_px((ScalePxSpec){theme->toolbar_height, scale, 36.0f});
  m.statusbar_h =
      scale_px((ScalePxSpec){theme->statusbar_height, scale, 20.0f});
  m.section_header_h =
      scale_px((ScalePxSpec){theme->section_header_height, scale, 26.0f});
  m.tab_bar_h = scale_px((ScalePxSpec){theme->tab_bar_height, scale, 24.0f});
  m.control_std_h =
      scale_px((ScalePxSpec){theme->control_height, scale, 22.0f});
  m.control_compact_h =
      scale_px((ScalePxSpec){theme->control_height_compact, scale, 20.0f});
  m.control_h = compact ? m.control_compact_h : m.control_std_h;
  m.row_h = scale_px((ScalePxSpec){theme->row_height, scale, 24.0f});
  m.row_pitch =
      scale_px((ScalePxSpec){theme->row_pitch, scale, m.row_h + 2.0f});

  m.control_pad_x = m.space_sm;
  m.control_pad_y = m.space_xs;
  m.control_gap = m.space_xs;

  /* Keep panel minimums bounded so small windows preserve a usable viewport. */
  const float raw_vp_min_w =
      scale_px((ScalePxSpec){theme->viewport_min_w, scale, 240.0f});
  const float raw_vp_min_h =
      scale_px((ScalePxSpec){theme->viewport_min_h, scale, 140.0f});
  m.viewport_min_w = fminf(raw_vp_min_w, floorf(w * 0.40f));
  const float body_h = fmaxf(1.0f, h - m.toolbar_h - m.statusbar_h);
  m.viewport_min_h = fminf(raw_vp_min_h, floorf(body_h * 0.45f));

  const float raw_out_min =
      scale_px((ScalePxSpec){theme->outliner_min_w, scale, 120.0f});
  const float raw_ins_min =
      scale_px((ScalePxSpec){theme->inspector_min_w, scale, 160.0f});
  const float avail_sides = fmaxf(0.0f, w - m.viewport_min_w);
  if (raw_out_min + raw_ins_min <= avail_sides) {
    m.outliner_min_w = raw_out_min;
    m.inspector_min_w = raw_ins_min;
  } else {
    const float ratio = avail_sides / fmaxf(1.0f, raw_out_min + raw_ins_min);
    m.outliner_min_w = floorf(raw_out_min * ratio);
    m.inspector_min_w = floorf(raw_ins_min * ratio);
  }

  const float raw_bot_min =
      scale_px((ScalePxSpec){theme->bottom_min_h, scale, 110.0f});
  const float avail_bot = fmaxf(m.tab_bar_h, body_h - m.viewport_min_h);
  m.bottom_min_h = fminf(raw_bot_min, avail_bot);

  const float raw_bot_min_w =
      scale_px((ScalePxSpec){theme->bottom_min_w, scale, 320.0f});
  m.bottom_min_w = fminf(raw_bot_min_w, fmaxf(0.0f, w - m.inspector_min_w));

  /* Default panel sizes honor Decision 006 targets (240 / 320 / 240 at 100%)
   * and adapt proportionally on narrow screens without clipping the viewport.
   */
  const float target_out =
      scale_px((ScalePxSpec){theme->outliner_default_w, scale, 152.0f});
  const float target_ins =
      scale_px((ScalePxSpec){theme->inspector_default_w, scale, 204.0f});
  const float target_bot =
      scale_px((ScalePxSpec){theme->bottom_default_h, scale, 154.0f});

  const float max_out_def = fmaxf(m.outliner_min_w, floorf(w * 0.21f));
  const float max_ins_def = fmaxf(m.inspector_min_w, floorf(w * 0.275f));
  float out_def = fminf(target_out, max_out_def);
  float ins_def = fminf(target_ins, max_ins_def);
  if (out_def + ins_def > avail_sides) {
    const float excess = (out_def + ins_def) - avail_sides;
    const float out_slack = fmaxf(0.0f, out_def - m.outliner_min_w);
    const float ins_slack = fmaxf(0.0f, ins_def - m.inspector_min_w);
    const float slack = out_slack + ins_slack;
    if (slack > 0.0f) {
      out_def = floorf(out_def - excess * (out_slack / slack));
      ins_def = floorf(ins_def - excess * (ins_slack / slack));
    }
    out_def = fmaxf(m.outliner_min_w, out_def);
    ins_def = fmaxf(m.inspector_min_w, ins_def);
  }
  m.outliner_default_w = out_def;
  m.inspector_default_w = ins_def;

  const float max_bot_def =
      fmaxf(m.bottom_min_h, fminf(avail_bot, floorf(body_h * 0.34f)));
  m.bottom_default_h = fminf(target_bot, max_bot_def);

  *out = m;
  return true;
}

MtRect studio_metric_snap_rect(MtRect r) {
  if (!isfinite(r.x) || !isfinite(r.y) || !isfinite(r.width) ||
      !isfinite(r.height))
    return (MtRect){0.0f, 0.0f, 0.0f, 0.0f};
  return (MtRect){floorf(r.x), floorf(r.y), fmaxf(0.0f, floorf(r.width)),
                  fmaxf(0.0f, floorf(r.height))};
}

MtRect studio_metric_inset_rect(MtRect r, float inset) {
  const MtRect s = studio_metric_snap_rect(r);
  if (!isfinite(inset) || inset <= 0.0f)
    return s;
  const float d = floorf(inset);
  return (MtRect){s.x + d, s.y + d, fmaxf(0.0f, s.width - 2.0f * d),
                  fmaxf(0.0f, s.height - 2.0f * d)};
}

MtRect studio_metric_control_rect(MtVec2 origin, float width,
                                  const StudioMetrics *m, bool force_compact) {
  const float h =
      m ? (force_compact ? m->control_compact_h : m->control_h)
        : (force_compact ? studio_theme_obsidian_dark.control_height_compact
                         : studio_theme_obsidian_dark.control_height);
  return studio_metric_snap_rect((MtRect){origin.x, origin.y, width, h});
}

MtRect studio_metric_row_rect(MtVec2 origin, float width,
                              const StudioMetrics *m) {
  const float h = m ? m->row_h : studio_theme_obsidian_dark.row_height;
  return studio_metric_snap_rect((MtRect){origin.x, origin.y, width, h});
}

bool studio_metric_rect_contains(MtRect r, MtVec2 p) {
  if (!isfinite(r.x) || !isfinite(r.y) || !isfinite(r.width) ||
      !isfinite(r.height) || !isfinite(p.x) || !isfinite(p.y))
    return false;
  if (r.width <= 0.0f || r.height <= 0.0f)
    return false;
  return p.x >= r.x && p.x < r.x + r.width && p.y >= r.y &&
         p.y < r.y + r.height;
}

bool studio_metric_rects_equal(MtRect a, MtRect b) {
  if (!isfinite(a.x) || !isfinite(a.y) || !isfinite(a.width) ||
      !isfinite(a.height) || !isfinite(b.x) || !isfinite(b.y) ||
      !isfinite(b.width) || !isfinite(b.height))
    return false;
  return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height;
}

bool studio_metric_rects_overlap(MtRect a, MtRect b) {
  if (!isfinite(a.x) || !isfinite(a.y) || !isfinite(a.width) ||
      !isfinite(a.height) || !isfinite(b.x) || !isfinite(b.y) ||
      !isfinite(b.width) || !isfinite(b.height))
    return false;
  if (a.width <= 0.0f || a.height <= 0.0f || b.width <= 0.0f ||
      b.height <= 0.0f)
    return false;
  return a.x < b.x + b.width && a.x + a.width > b.x && a.y < b.y + b.height &&
         a.y + a.height > b.y;
}
