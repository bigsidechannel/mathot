#include "widgets.h"
#include <math.h>

static MtRect inset_rect(MtRect r, float d) {
  return studio_metric_inset_rect(r, d);
}

bool studio_inside(MtRect r, MtVec2 p) {
  return studio_metric_rect_contains(r, p);
}

static void border(Studio *s, MtRect r, uint32_t rgb) {
  const float bw = studio_metrics_current(s)->border_width;
  const MtRect sn = studio_metric_snap_rect(r);
  if (sn.width <= 0.0f || sn.height <= 0.0f || bw <= 0.0f)
    return;
  const MtColor c = studio_theme_color(rgb, 1.0f);
  const MtLine2 edges[4] = {
      studio_ui_rect_line(studio_ui_area(sn.x, sn.y, sn.width, bw), c),
      studio_ui_rect_line(
          studio_ui_area(sn.x, sn.y + sn.height - bw, sn.width, bw), c),
      studio_ui_rect_line(studio_ui_area(sn.x, sn.y, bw, sn.height), c),
      studio_ui_rect_line(
          studio_ui_area(sn.x + sn.width - bw, sn.y, bw, sn.height), c)};
  studio_ui_submit_lines(s, edges, 4);
}

void studio_ui_rounded_framed_alpha(Studio *s, MtRect r, float radius,
                                    uint32_t bg, uint32_t edge,
                                    float bg_alpha) {
  const MtRect sn = studio_metric_snap_rect(r);
  const float bw = studio_metrics_current(s)->border_width;
  if (sn.width <= 2.0f * bw || sn.height <= 2.0f * bw) {
    studio_ui_box_alpha(s, sn, bg, bg_alpha);
    return;
  }
  studio_ui_rounded_box_alpha(s, sn, radius, edge, bg_alpha);
  studio_ui_rounded_box_alpha(s, inset_rect(sn, bw), fmaxf(0.0f, radius - bw),
                              bg, bg_alpha);
}

void studio_ui_rounded_framed(Studio *s, MtRect r, float radius, uint32_t bg,
                              uint32_t edge) {
  studio_ui_rounded_framed_alpha(s, r, radius, bg, edge, 1.0f);
}

void studio_ui_focus_ring(Studio *s, MtRect r) {
  const StudioTheme *th = studio_theme_current();
  border(s, r, th->text_primary);
  border(s, inset_rect(r, studio_metrics_current(s)->border_width),
         th->background);
  s->focus_rect = r;
  s->focus_visible = true;
}

void studio_ui_focus_framed(Studio *s, MtRect r, float radius, uint32_t bg) {
  const StudioTheme *th = studio_theme_current();
  const StudioMetrics *m = studio_metrics_current(s);
  const MtRect sn = studio_metric_snap_rect(r);
  const float ring = fmaxf(1.0f, m->focus_ring_width - m->border_width);
  const MtRect outer =
      studio_ui_area(sn.x - ring, sn.y - ring, sn.width + 2.0f * ring,
                     sn.height + 2.0f * ring);
  studio_ui_rounded_box_alpha(s, outer, radius + ring, th->focus, 1.0f);
  studio_ui_rounded_framed(s, sn, radius, bg, th->focus);
}

void studio_ui_left_accent_bar(Studio *s, MtRect r, uint32_t rgb) {
  const StudioMetrics *m = studio_metrics_current(s);
  const MtRect sn = studio_metric_snap_rect(r);
  const float pad = sn.height >= m->icon_md ? m->accent_bar_width : 1.0f;
  studio_ui_box(s,
                studio_ui_area(sn.x + m->border_width, sn.y + pad,
                               m->accent_bar_width,
                               fmaxf(0.0f, sn.height - 2.0f * pad)),
                rgb);
}

static void icon_sized(Studio *s, int i, float x, float y, float size,
                       uint32_t tint) {
  studio_ui_image(s, s->icons[i],
                  studio_ui_area(roundf(x), roundf(y), size, size), tint);
}

void studio_ui_icon_md(Studio *s, int i, float x, float y, uint32_t tint) {
  const float sz = studio_metrics_current(s)->icon_md;
  icon_sized(s, i, x, y, sz, tint);
}

void studio_ui_icon_sm(Studio *s, int i, float x, float y, uint32_t tint) {
  const float sz = studio_metrics_current(s)->icon_sm;
  icon_sized(s, i, x, y, sz, tint);
}

/** 14 px tutarlı çizgi kilit ikonu çizer. */
void studio_ui_lock_icon(Studio *s, float x, float y, bool locked,
                         uint32_t tint) {
  const float px = roundf(x);
  const float py = roundf(y);
  /* Üst kilit halkası */
  studio_ui_box(s, studio_ui_area(px + 4.0f, py + 1.0f, 6.0f, 1.0f), tint);
  studio_ui_box(s, studio_ui_area(px + 3.0f, py + 2.0f, 1.0f, 4.0f), tint);
  studio_ui_box(
      s, studio_ui_area(px + 10.0f, py + 2.0f, 1.0f, locked ? 4.0f : 2.0f),
      tint);
  /* Alt kilit gövdesi */
  border(s, studio_ui_area(px + 2.0f, py + 6.0f, 10.0f, 7.0f), tint);
  if (locked)
    studio_ui_box(s, studio_ui_area(px + 6.0f, py + 8.0f, 2.0f, 3.0f), tint);
}

/**
 * @brief 14 px tutarlı çizgi kopyalama ikonu çizer.
 * @param s Aktif stüdyo durumu.
 * @param x İkon sol üst X konumu (piksel).
 * @param y İkon sol üst Y konumu (piksel).
 * @param tint Çizim rengi (0xRRGGBB).
 */
void studio_ui_copy_icon(Studio *s, float x, float y, uint32_t tint) {
  const float px = roundf(x);
  const float py = roundf(y);
  /* Arka sayfa kenarları */
  studio_ui_box(s, studio_ui_area(px + 1.0f, py + 1.0f, 8.0f, 1.0f), tint);
  studio_ui_box(s, studio_ui_area(px + 1.0f, py + 1.0f, 1.0f, 9.0f), tint);
  studio_ui_box(s, studio_ui_area(px + 8.0f, py + 2.0f, 1.0f, 2.0f), tint);
  studio_ui_box(s, studio_ui_area(px + 2.0f, py + 9.0f, 2.0f, 1.0f), tint);
  /* Ön sayfa gövdesi */
  border(s, studio_ui_area(px + 4.0f, py + 4.0f, 9.0f, 9.0f), tint);
}

/** Outliner ve Inspector kartları için 8 px açma/kapama oku çizer. */
void studio_ui_chevron_icon(Studio *s, float x, float y, bool expanded,
                            uint32_t tint) {
  const float px = roundf(x);
  const float py = roundf(y);
  if (expanded) {
    studio_ui_box(s, studio_ui_area(px + 1.0f, py + 2.0f, 7.0f, 1.0f), tint);
    studio_ui_box(s, studio_ui_area(px + 2.0f, py + 3.0f, 5.0f, 1.0f), tint);
    studio_ui_box(s, studio_ui_area(px + 3.0f, py + 4.0f, 3.0f, 1.0f), tint);
    studio_ui_box(s, studio_ui_area(px + 4.0f, py + 5.0f, 1.0f, 1.0f), tint);
  } else {
    studio_ui_box(s, studio_ui_area(px + 2.0f, py + 1.0f, 1.0f, 7.0f), tint);
    studio_ui_box(s, studio_ui_area(px + 3.0f, py + 2.0f, 1.0f, 5.0f), tint);
    studio_ui_box(s, studio_ui_area(px + 4.0f, py + 3.0f, 1.0f, 3.0f), tint);
    studio_ui_box(s, studio_ui_area(px + 5.0f, py + 4.0f, 1.0f, 1.0f), tint);
  }
}

/**
 * @brief 14 px tutarlı çizgi arama (büyüteç) ikonu çizer.
 * @param s Aktif stüdyo durumu.
 * @param x İkon sol üst X konumu (piksel).
 * @param y İkon sol üst Y konumu (piksel).
 * @param tint Çizim rengi (0xRRGGBB).
 */
void studio_ui_search_icon(Studio *s, float x, float y, uint32_t tint) {
  const float px = roundf(x);
  const float py = roundf(y);
  /* Mercek halkası (yuvarlatılmış 8x8 sekizgen) */
  studio_ui_box(s, studio_ui_area(px + 4.0f, py + 2.0f, 4.0f, 1.0f), tint);
  studio_ui_box(s, studio_ui_area(px + 4.0f, py + 9.0f, 4.0f, 1.0f), tint);
  studio_ui_box(s, studio_ui_area(px + 2.0f, py + 4.0f, 1.0f, 4.0f), tint);
  studio_ui_box(s, studio_ui_area(px + 9.0f, py + 4.0f, 1.0f, 4.0f), tint);
  studio_ui_box(s, studio_ui_area(px + 3.0f, py + 3.0f, 1.0f, 1.0f), tint);
  studio_ui_box(s, studio_ui_area(px + 8.0f, py + 3.0f, 1.0f, 1.0f), tint);
  studio_ui_box(s, studio_ui_area(px + 3.0f, py + 8.0f, 1.0f, 1.0f), tint);
  studio_ui_box(s, studio_ui_area(px + 8.0f, py + 8.0f, 1.0f, 1.0f), tint);
  /* Büyüteç sapı */
  studio_ui_stroke(s, (MtVec2){px + 9.0f, py + 9.0f},
                   (MtVec2){px + 12.5f, py + 12.5f}, 1.5f, tint);
}

static float digit_cell_width(const Studio *s, int font) {
  int max_adv = 7;
  for (int c = '0'; c <= '9'; ++c) {
    const int adv = s->advances[font][c - 32];
    if (adv > max_adv)
      max_adv = adv;
  }
  return (float)max_adv;
}

static float numeric_width(const Studio *s, int font, const char *text) {
  const float dw = digit_cell_width(s, font);
  float w = 0.0f;
  const char *p = text;
  while (*p) {
    const Uint32 ch = SDL_StepUTF8(&p, NULL);
    if (ch >= '0' && ch <= '9')
      w += dw;
    else
      w += (float)s->advances[font][studio_glyph(ch)];
  }
  return w;
}

void studio_ui_label_ui(Studio *s, float x, float y, int font, uint32_t tint,
                        const char *text, float limit) {
  studio_ui_label_draw(s, x, y, font, tint, text, limit, false, true);
}

void studio_ui_label_right(Studio *s, float right_x, float y, int font,
                           uint32_t tint, const char *text, float limit) {
  const float w = fminf(studio_ui_text_width(s, font, text), limit);
  studio_ui_label_draw(s, right_x - w, y, font, tint, text, limit, true, false);
}

/**
 * @brief Sağa hizalı ve kesilme denetimli arayüz metni çizer.
 * @param s Aktif stüdyo durumu.
 * @param right_x Metnin yaslanacağı sağ X sınırı.
 * @param y Dikey orta hizalama konumu.
 * @param font Yazı tipi dizini.
 * @param tint Çizim rengi (0xRRGGBB).
 * @param text Çizilecek metin.
 * @param limit İzin verilen azami genişlik.
 */
void studio_ui_label_right_ui(Studio *s, float right_x, float y, int font,
                              uint32_t tint, const char *text, float limit) {
  const float w = fminf(studio_ui_text_width(s, font, text), limit);
  studio_ui_label_draw(s, right_x - w, y, font, tint, text, limit, false, true);
}

/** Sayısal alanlar için sabit rakam genişlikli, sağa hizalı metin çizer. */
void studio_ui_label_numeric(Studio *s, float right_x, float y, int font,
                             uint32_t tint, const char *text, float limit) {
  if (!text || !text[0] || limit <= 0.0f)
    return;
  const float dw = digit_cell_width(s, font);
  const float full_w = numeric_width(s, font, text);
  float x = roundf(full_w <= limit ? (right_x - full_w) : (right_x - limit));
  const float end = roundf(right_x) + 1.0f;
  const MtColor color = studio_theme_color(tint, 1.0f);
  MtSprite batch[64];
  size_t count = 0;
  y = roundf(y);
  const char *p = text;
  while (*p) {
    const Uint32 ch = SDL_StepUTF8(&p, NULL);
    const int g = studio_glyph(ch);
    const float adv = (float)s->advances[font][g];
    const float step = (ch >= '0' && ch <= '9') ? dw : adv;
    if (x + step > end)
      break;
    const float gx = x + (step - adv) * 0.5f;
    if (s->glyph[font][g].id) {
      if (count == 64) {
        studio_ui_submit_sprites(s, batch, count);
        count = 0;
      }
      batch[count++] = (MtSprite){.texture = s->glyph[font][g],
                                  .center = {gx - 1.0f + 12.0f, y},
                                  .size = {24.0f, 26.0f},
                                  .tint = color,
                                  .screen_space = true};
    }
    x += step;
  }
  studio_ui_submit_sprites(s, batch, count);
}

void studio_ui_stroke(Studio *s, MtVec2 from, MtVec2 to, float thickness,
                      uint32_t rgb) {
  const MtLine2 l = {.start = from,
                     .end = to,
                     .color = studio_theme_color(rgb, 1.0f),
                     .thickness = thickness,
                     .screen_space = true};
  if (mt_renderer_lines(s->renderer, (MtCamera2){.zoom = 1}, &l, 1) !=
      MT_SUCCESS)
    s->ok = false;
}

bool studio_ui_hot(Studio *s, MtRect r, Action a, int i) {
  const MtRect snapped = studio_metric_snap_rect(r);
  if (snapped.width <= 0.0f || snapped.height <= 0.0f)
    return false;
  if (s->hit_count < HIT_MAX)
    s->edit->hits[s->hit_count++] = (Hit){.area = snapped,
                                          .draw_area = snapped,
                                          .action = a,
                                          .index = i,
                                          .disabled = false};
  return studio_inside(snapped, s->mouse);
}

bool studio_ui_hot_disabled(Studio *s, MtRect r, Action a, int i) {
  const MtRect snapped = studio_metric_snap_rect(r);
  if (snapped.width <= 0.0f || snapped.height <= 0.0f)
    return false;
  if (s->hit_count < HIT_MAX)
    s->edit->hits[s->hit_count++] = (Hit){.area = snapped,
                                          .draw_area = snapped,
                                          .action = a,
                                          .index = i,
                                          .disabled = true};
  return studio_inside(snapped, s->mouse);
}

static void transform_icon(Studio *s, int mode, float x, float y, uint32_t fg) {
  if (mode == STUDIO_GIZMO_MOVE) {
    studio_ui_stroke(s, (MtVec2){x - 5, y + 5}, (MtVec2){x - 5, y - 6}, 1.5f,
                     fg);
    studio_ui_stroke(s, (MtVec2){x - 5, y + 5}, (MtVec2){x + 6, y + 5}, 1.5f,
                     fg);
    for (int d = -1; d <= 1; d += 2) {
      studio_ui_stroke(s, (MtVec2){x - 5 + 3 * (float)d, y - 3},
                       (MtVec2){x - 5, y - 6}, 1.5f, fg);
      studio_ui_stroke(s, (MtVec2){x + 3, y + 5 + 3 * (float)d},
                       (MtVec2){x + 6, y + 5}, 1.5f, fg);
    }
  } else if (mode == STUDIO_GIZMO_ROTATE) {
    const MtVec2 arc[] = {{5, 1},   {4, 4},  {0, 6},  {-4, 4}, {-6, 0},
                          {-4, -4}, {0, -6}, {3, -5}, {5, -3}};
    for (int k = 1; k < 9; ++k)
      studio_ui_stroke(s, (MtVec2){x + arc[k - 1].x, y + arc[k - 1].y},
                       (MtVec2){x + arc[k].x, y + arc[k].y}, 1.5f, fg);
    studio_ui_box(s, studio_ui_area(x + 4, y - 7, 2, 5), fg);
    studio_ui_box(s, studio_ui_area(x + 1, y - 4, 5, 2), fg);
  } else {
    border(s, studio_ui_area(x - 6, y + 1, 6, 6), fg);
    studio_ui_stroke(s, (MtVec2){x, y}, (MtVec2){x + 6, y - 6}, 1.5f, fg);
    studio_ui_box(s, studio_ui_area(x + 1, y - 6, 6, 2), fg);
    studio_ui_box(s, studio_ui_area(x + 5, y - 6, 2, 6), fg);
  }
}

void studio_ui_ui_button(Studio *s, MtRect r, Action a, int i, int glyph,
                         const char *name, bool active, bool disabled,
                         ButtonVariant variant) {
  const StudioTheme *th = studio_theme_current();
  const StudioMetrics *m = studio_metrics_current(s);
  r = studio_metric_snap_rect(r);
  if (r.width <= 0.0f || r.height <= 0.0f)
    return;
  const float raw_isz =
      r.height >= (m->control_compact_h + 2.0f) ? m->icon_md : m->icon_sm;
  const float isz =
      fminf(fmaxf(8.0f, fminf(r.width, r.height) - 4.0f), raw_isz);
  const float mid = r.y + r.height * 0.5f;
  uint32_t bg = th->surface;
  uint32_t edge = th->border;
  uint32_t fg = th->text_primary;
  bool draw_bg = true;
  bool draw_edge = false;
  bool accent_bar = false;
  bool bottom_bar = false;
  int hit_idx = -1;

  if (disabled) {
    const int before = s->hit_count;
    (void)studio_ui_hot_disabled(s, r, a, i);
    if (s->hit_count > before)
      hit_idx = before;
    bg = th->disabled;
    edge = th->border_disabled;
    fg = th->text_muted;
    draw_bg = (variant != BTN_GHOST && variant != BTN_TAB);
    draw_edge = draw_bg;
  } else {
    const int before = s->hit_count;
    const bool hover = studio_ui_hot(s, r, a, i);
    if (s->hit_count > before)
      hit_idx = before;
    const bool pressed = hover && s->mouse_down;
    switch (variant) {
    case BTN_PLAY:
      if (active) {
        bg = hover ? th->play_hover : th->play_tint;
        edge = th->play;
        fg = hover ? th->text_on_accent : th->play;
      } else {
        bg = pressed ? th->play : hover ? th->play_hover : th->play;
        fg = th->text_on_accent;
      }
      break;
    case BTN_PAUSE:
      if (active) {
        bg = pressed ? th->pause : hover ? th->pause_hover : th->pause;
        fg = th->text_on_accent;
      } else {
        bg = pressed ? th->active : hover ? th->hover : th->surface;
        fg = th->pause;
      }
      break;
    case BTN_STOP:
      bg = pressed ? th->stop : hover ? th->stop_hover : th->stop;
      fg = th->text_on_accent;
      break;
    case BTN_PRIMARY:
      bg = pressed ? th->focus_active : th->focus;
      fg = th->text_on_accent;
      break;
    case BTN_TAB:
      if (active) {
        bg = hover ? th->hover : th->surface;
        fg = th->text_primary;
        bottom_bar = true;
      } else {
        draw_bg = hover || pressed;
        bg = pressed ? th->active : th->hover;
        fg = hover ? th->text_primary : th->text_secondary;
      }
      break;
    case BTN_GHOST:
      if (active) {
        bottom_bar = true;
        bg = pressed ? th->focus_active
             : hover ? th->focus_hover
                     : th->focus_tint;
        fg = th->text_primary;
      } else {
        draw_bg = hover || pressed;
        bg = pressed ? th->active : th->hover;
        fg = hover ? th->text_primary : th->text_secondary;
      }
      break;
    case BTN_DEFAULT:
    default:
      if (active) {
        bg = pressed ? th->focus_active
             : hover ? th->focus_hover
                     : th->focus_tint;
        fg = th->text_primary;
        accent_bar = true;
      } else {
        bg = pressed ? th->active : hover ? th->hover : th->surface;
        fg = th->text_primary;
      }
      break;
    }
  }

  if (hit_idx >= 0)
    s->edit->hits[hit_idx].draw_area = r;
  if (draw_bg) {
    if (draw_edge)
      studio_ui_rounded_framed(s, r, m->radius_control, bg, edge);
    else
      studio_ui_rounded_box_alpha(s, r, m->radius_control, bg, 1.0f);
  }
  if (disabled) {
    /* A diagonal notch remains recognisable without color. */
    studio_ui_stroke(s, (MtVec2){r.x + 2, r.y + 7}, (MtVec2){r.x + 7, r.y + 2},
                     2, th->text_secondary);
  }
  if (accent_bar && !disabled)
    studio_ui_left_accent_bar(s, r, th->focus);
  if (bottom_bar && !disabled)
    studio_ui_box(
        s,
        studio_ui_area(r.x + m->accent_bar_width,
                       r.y + r.height - m->accent_bar_width,
                       fmaxf(0.0f, r.width - 2.0f * m->accent_bar_width),
                       m->accent_bar_width),
        th->focus);

  const float cx = floorf(r.x + r.width * 0.5f);
  if (a == GIZMO_MODE) {
    transform_icon(s, i, cx, mid, fg);
  } else if (a == ALIGN_NODES) {
    const bool vertical = i == 1 || i == 3 || i == 5;
    const float edge_pos = i >= 4 ? 0 : i >= 2 ? 6 : -6;
    for (int n = 0; n < 2; ++n) {
      const float len = n == 0 ? 11 : 7;
      const float pos = edge_pos == 0 ? -len / 2 : edge_pos > 0 ? 5 - len : -5;
      const float off = n == 0 ? -5 : 2;
      studio_ui_box(s,
                    vertical ? studio_ui_area(cx + off, mid + pos, 3, len)
                             : studio_ui_area(cx + pos, mid + off, len, 3),
                    fg);
    }
    studio_ui_box(s,
                  vertical ? studio_ui_area(cx - 7, mid + edge_pos, 14, 1)
                           : studio_ui_area(cx + edge_pos, mid - 7, 1, 14),
                  fg);
  } else if (glyph == ARROW_UP || glyph == ARROW_DOWN) {
    const float dy = glyph == ARROW_DOWN ? 2 : -2;
    studio_ui_stroke(s, (MtVec2){cx - 4, mid - dy}, (MtVec2){cx, mid + dy},
                     1.5f, fg);
    studio_ui_stroke(s, (MtVec2){cx, mid + dy}, (MtVec2){cx + 4, mid - dy},
                     1.5f, fg);
  } else if (glyph == ARROW_LEFT || glyph == ARROW_RIGHT) {
    const float dx = glyph == ARROW_RIGHT ? 2 : -2;
    studio_ui_stroke(s, (MtVec2){cx - dx, mid - 4}, (MtVec2){cx + dx, mid},
                     1.5f, fg);
    studio_ui_stroke(s, (MtVec2){cx + dx, mid}, (MtVec2){cx - dx, mid + 4},
                     1.5f, fg);
  } else if (glyph >= 0 && name && name[0]) {
    const float tw = studio_ui_text_width(s, 1, name);
    const float gap = 6.0f;
    const float content_w = isz + gap + tw;
    const float left =
        fmaxf(r.x + 6.0f, floorf(r.x + (r.width - content_w) * 0.5f));
    icon_sized(s, glyph, left, mid - isz * 0.5f, isz, fg);
    studio_ui_label_ui(s, left + isz + gap, mid, 1, fg, name,
                       fmaxf(0.0f, r.x + r.width - (left + isz + gap) - 4.0f));
  } else if (glyph >= 0) {
    icon_sized(s, glyph, r.x + (r.width - isz) * 0.5f, mid - isz * 0.5f, isz,
               fg);
  } else if (name && name[0]) {
    const float tw = studio_ui_text_width(s, 1, name);
    const float pad = accent_bar ? 6.0f : 3.0f;
    const float left = fmaxf(r.x + pad, floorf(r.x + (r.width - tw) * 0.5f));
    studio_ui_label_ui(s, left, mid, 1, fg, name,
                       fmaxf(0.0f, r.x + r.width - left - 2.0f));
  }
}

void studio_ui_button(Studio *s, MtRect r, Action a, int i, int glyph,
                      const char *name, bool active) {
  const bool is_play = a == COMMAND && i == MT_ECMD_TOGGLE_PLAY;
  const ButtonVariant v =
      is_play ? (s->app.playing ? BTN_STOP : BTN_PLAY) : BTN_DEFAULT;
  studio_ui_ui_button(s, r, a, i, glyph, name, active, false, v);
}

void studio_ui_ghost_button(Studio *s, MtRect r, Action a, int i, int glyph,
                            const char *name, bool active) {
  studio_ui_ui_button(s, r, a, i, glyph, name, active, false, BTN_GHOST);
}
