#include "studio.h"
#include <math.h>

static MtRect area(float x, float y, float w, float h) {
  return (MtRect){x, y, w, h};
}

static MtRect inset_rect(MtRect r, float d) {
  return (MtRect){r.x + d, r.y + d, fmaxf(0.0f, r.width - 2.0f * d),
                  fmaxf(0.0f, r.height - 2.0f * d)};
}

bool studio_inside(MtRect r, MtVec2 p) {
  return p.x >= r.x && p.x < r.x + r.width && p.y >= r.y &&
         p.y < r.y + r.height;
}

static void box_alpha(Studio *s, MtRect r, uint32_t rgb, float alpha) {
  if (r.width <= 0.0f || r.height <= 0.0f)
    return;
  if (mt_ui_rect(s->renderer, r, studio_theme_color(rgb, alpha)) != MT_SUCCESS)
    s->ok = false;
}

static void box(Studio *s, MtRect r, uint32_t rgb) {
  box_alpha(s, r, rgb, 1.0f);
}

static MtLine2 rect_line(MtRect r, MtColor color) {
  return (MtLine2){.start = {r.x, r.y + r.height * 0.5f},
                   .end = {r.x + r.width, r.y + r.height * 0.5f},
                   .color = color,
                   .thickness = r.height,
                   .screen_space = true};
}

static void submit_lines(Studio *s, const MtLine2 *lines, size_t count) {
  if (count == 0)
    return;
  if (mt_renderer_lines(s->renderer, (MtCamera2){.zoom = 1}, lines, count) !=
      MT_SUCCESS)
    s->ok = false;
}

static void submit_sprites(Studio *s, const MtSprite *sprites, size_t count) {
  if (count == 0)
    return;
  if (mt_renderer_sprites(s->renderer, (MtCamera2){.zoom = 1}, sprites,
                          count) != MT_SUCCESS)
    s->ok = false;
}

static void border(Studio *s, MtRect r, uint32_t rgb) {
  const float bw = studio_theme_current()->border_width;
  if (r.width <= 0.0f || r.height <= 0.0f || bw <= 0.0f)
    return;
  const MtColor c = studio_theme_color(rgb, 1.0f);
  const MtLine2 edges[4] = {
      rect_line(area(r.x, r.y, r.width, bw), c),
      rect_line(area(r.x, r.y + r.height - bw, r.width, bw), c),
      rect_line(area(r.x, r.y, bw, r.height), c),
      rect_line(area(r.x + r.width - bw, r.y, bw, r.height), c)};
  submit_lines(s, edges, 4);
}

static void rounded_box_alpha(Studio *s, MtRect r, float radius, uint32_t rgb,
                              float alpha) {
  if (r.width <= 0.0f || r.height <= 0.0f)
    return;
  const float x = floorf(r.x);
  const float y = floorf(r.y);
  const float w = floorf(r.width);
  const float h = floorf(r.height);
  if (w <= 0.0f || h <= 0.0f)
    return;
  const int rad = (int)roundf(fminf(radius, fminf(w, h) * 0.5f));
  if (rad <= 1 || w < 6.0f || h < 6.0f) {
    box_alpha(s, area(x, y, w, h), rgb, alpha);
    return;
  }
  static const float kR2[1] = {1.0f};
  static const float kR3[1] = {1.0f};
  static const float kR4[2] = {2.0f, 1.0f};
  static const float kR5[3] = {3.0f, 1.0f, 1.0f};
  static const float kR6[4] = {4.0f, 2.0f, 1.0f, 1.0f};
  static const float kR7[4] = {4.0f, 2.0f, 1.0f, 1.0f};
  const float *insets = kR4;
  int rows = 2;
  if (rad <= 2) {
    insets = kR2;
    rows = 1;
  } else if (rad == 3) {
    insets = kR3;
    rows = 1;
  } else if (rad == 4) {
    insets = kR4;
    rows = 2;
  } else if (rad == 5) {
    insets = kR5;
    rows = 3;
  } else if (rad == 6) {
    insets = kR6;
    rows = 4;
  } else {
    insets = kR7;
    rows = 4;
  }
  if ((float)(rows * 2) >= h) {
    box_alpha(s, area(x, y, w, h), rgb, alpha);
    return;
  }
  const MtColor c = studio_theme_color(rgb, alpha);
  MtLine2 strips[16];
  size_t count = 0;
  for (int i = 0; i < rows; ++i) {
    const float ins = insets[i];
    const float sw = w - 2.0f * ins;
    if (sw > 0.0f) {
      strips[count++] = rect_line(area(x + ins, y + (float)i, sw, 1.0f), c);
      strips[count++] =
          rect_line(area(x + ins, y + h - 1.0f - (float)i, sw, 1.0f), c);
    }
  }
  strips[count++] =
      rect_line(area(x, y + (float)rows, w, h - (float)(rows * 2)), c);
  submit_lines(s, strips, count);
}

static void rounded_framed_alpha(Studio *s, MtRect r, float radius, uint32_t bg,
                                 uint32_t edge, float bg_alpha) {
  if (r.width <= 2.0f || r.height <= 2.0f) {
    box_alpha(s, r, bg, bg_alpha);
    return;
  }
  rounded_box_alpha(s, r, radius, edge, bg_alpha);
  rounded_box_alpha(s, inset_rect(r, 1.0f), fmaxf(0.0f, radius - 1.0f), bg,
                    bg_alpha);
}

static void rounded_framed(Studio *s, MtRect r, float radius, uint32_t bg,
                           uint32_t edge) {
  rounded_framed_alpha(s, r, radius, bg, edge, 1.0f);
}

static void focus_framed(Studio *s, MtRect r, float radius, uint32_t bg) {
  const StudioTheme *th = studio_theme_current();
  const MtRect outer =
      area(r.x - 1.0f, r.y - 1.0f, r.width + 2.0f, r.height + 2.0f);
  rounded_box_alpha(s, outer, radius + 1.0f, th->focus, 1.0f);
  rounded_framed(s, r, radius, bg, th->focus);
}

static void left_accent_bar(Studio *s, MtRect r, uint32_t rgb) {
  const StudioTheme *th = studio_theme_current();
  const float pad = r.height >= 16.0f ? 2.0f : 1.0f;
  box(s, area(r.x + 1.0f, r.y + pad, th->accent_bar_width, r.height - 2 * pad),
      rgb);
}

static void image(Studio *s, MtTexture tex, MtRect r, uint32_t tint) {
  if (mt_ui_panel(s->renderer, tex, r, studio_theme_color(tint, 1.0f)) !=
      MT_SUCCESS)
    s->ok = false;
}

static void icon_sized(Studio *s, int i, float x, float y, float size,
                       uint32_t tint) {
  image(s, s->icons[i], area(roundf(x), roundf(y), size, size), tint);
}

static void icon_md(Studio *s, int i, float x, float y, uint32_t tint) {
  const float sz = studio_theme_current()->icon_md;
  icon_sized(s, i, x, y, sz, tint);
}

static void icon_sm(Studio *s, int i, float x, float y, uint32_t tint) {
  const float sz = studio_theme_current()->icon_sm;
  icon_sized(s, i, x, y, sz, tint);
}

/** 14 px tutarlı çizgi kilit ikonu çizer. */
static void lock_icon(Studio *s, float x, float y, bool locked, uint32_t tint) {
  const float px = roundf(x);
  const float py = roundf(y);
  /* Üst kilit halkası */
  box(s, area(px + 4.0f, py + 1.0f, 6.0f, 1.0f), tint);
  box(s, area(px + 3.0f, py + 2.0f, 1.0f, 4.0f), tint);
  box(s, area(px + 10.0f, py + 2.0f, 1.0f, locked ? 4.0f : 2.0f), tint);
  /* Alt kilit gövdesi */
  border(s, area(px + 2.0f, py + 6.0f, 10.0f, 7.0f), tint);
  if (locked)
    box(s, area(px + 6.0f, py + 8.0f, 2.0f, 3.0f), tint);
}

/**
 * @brief 14 px tutarlı çizgi kopyalama ikonu çizer.
 * @param s Aktif stüdyo durumu.
 * @param x İkon sol üst X konumu (piksel).
 * @param y İkon sol üst Y konumu (piksel).
 * @param tint Çizim rengi (0xRRGGBB).
 */
static void copy_icon(Studio *s, float x, float y, uint32_t tint) {
  const float px = roundf(x);
  const float py = roundf(y);
  /* Arka sayfa kenarları */
  box(s, area(px + 1.0f, py + 1.0f, 8.0f, 1.0f), tint);
  box(s, area(px + 1.0f, py + 1.0f, 1.0f, 9.0f), tint);
  box(s, area(px + 8.0f, py + 2.0f, 1.0f, 2.0f), tint);
  box(s, area(px + 2.0f, py + 9.0f, 2.0f, 1.0f), tint);
  /* Ön sayfa gövdesi */
  border(s, area(px + 4.0f, py + 4.0f, 9.0f, 9.0f), tint);
}

/** Outliner ve Inspector kartları için 8 px açma/kapama oku çizer. */
static void chevron_icon(Studio *s, float x, float y, bool expanded,
                         uint32_t tint) {
  const float px = roundf(x);
  const float py = roundf(y);
  if (expanded) {
    box(s, area(px + 1.0f, py + 2.0f, 7.0f, 1.0f), tint);
    box(s, area(px + 2.0f, py + 3.0f, 5.0f, 1.0f), tint);
    box(s, area(px + 3.0f, py + 4.0f, 3.0f, 1.0f), tint);
    box(s, area(px + 4.0f, py + 5.0f, 1.0f, 1.0f), tint);
  } else {
    box(s, area(px + 2.0f, py + 1.0f, 1.0f, 7.0f), tint);
    box(s, area(px + 3.0f, py + 2.0f, 1.0f, 5.0f), tint);
    box(s, area(px + 4.0f, py + 3.0f, 1.0f, 3.0f), tint);
    box(s, area(px + 5.0f, py + 4.0f, 1.0f, 1.0f), tint);
  }
}

static float text_width(const Studio *s, int font, const char *text) {
  float w = 0.0f;
  const char *p = text;
  while (*p) {
    const int g = studio_glyph(SDL_StepUTF8(&p, NULL));
    w += (float)s->advances[font][g];
  }
  return w;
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

static void label_draw(Studio *s, float x, float y, int font, uint32_t tint,
                       const char *text, float limit, bool ellipsize,
                       bool strict_ui) {
  if (!text || !text[0] || limit <= 0.0f)
    return;
  const float full_w = text_width(s, font, text);
  if (strict_ui && full_w > limit)
    s->ui_clipped_count++;
  const int ell_g = studio_glyph(0x2026U);
  const float ell_w = (float)s->advances[font][ell_g];
  const bool need_ell = ellipsize && full_w > limit && limit >= ell_w + 4.0f;
  const float end = roundf(x) + (need_ell ? (limit - ell_w) : limit);
  const MtColor color = studio_theme_color(tint, 1.0f);
  MtSprite batch[64];
  size_t count = 0;
  x = roundf(x);
  y = roundf(y);
  const char *p = text;
  while (*p) {
    const int i = studio_glyph(SDL_StepUTF8(&p, NULL));
    const int advance = s->advances[font][i];
    if (x + (float)advance > end) {
      if (need_ell && s->glyph[font][ell_g].id) {
        if (count == 64) {
          submit_sprites(s, batch, count);
          count = 0;
        }
        batch[count++] = (MtSprite){.texture = s->glyph[font][ell_g],
                                    .center = {x - 1.0f + 12.0f, y},
                                    .size = {24.0f, 26.0f},
                                    .tint = color,
                                    .screen_space = true};
      }
      break;
    }
    if (s->glyph[font][i].id) {
      if (count == 64) {
        submit_sprites(s, batch, count);
        count = 0;
      }
      batch[count++] = (MtSprite){.texture = s->glyph[font][i],
                                  .center = {x - 1.0f + 12.0f, y},
                                  .size = {24.0f, 26.0f},
                                  .tint = color,
                                  .screen_space = true};
    }
    x += (float)advance;
  }
  submit_sprites(s, batch, count);
}

static void label(Studio *s, float x, float y, int font, uint32_t tint,
                  const char *text, float limit) {
  label_draw(s, x, y, font, tint, text, limit, true, false);
}

static void label_ui(Studio *s, float x, float y, int font, uint32_t tint,
                     const char *text, float limit) {
  label_draw(s, x, y, font, tint, text, limit, false, true);
}

static void label_right(Studio *s, float right_x, float y, int font,
                        uint32_t tint, const char *text, float limit) {
  const float w = fminf(text_width(s, font, text), limit);
  label_draw(s, right_x - w, y, font, tint, text, limit, true, false);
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
static void label_right_ui(Studio *s, float right_x, float y, int font,
                           uint32_t tint, const char *text, float limit) {
  const float w = fminf(text_width(s, font, text), limit);
  label_draw(s, right_x - w, y, font, tint, text, limit, false, true);
}

/** Sayısal alanlar için sabit rakam genişlikli, sağa hizalı metin çizer. */
static void label_numeric(Studio *s, float right_x, float y, int font,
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
        submit_sprites(s, batch, count);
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
  submit_sprites(s, batch, count);
}

static void stroke(Studio *s, MtVec2 from, MtVec2 to, float thickness,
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

static bool hot(Studio *s, MtRect r, Action a, int i) {
  if (s->hit_count < HIT_MAX)
    s->hits[s->hit_count++] = (Hit){r, a, i};
  return studio_inside(r, s->mouse);
}

typedef enum {
  BTN_DEFAULT = 0,
  BTN_PRIMARY,
  BTN_PLAY,
  BTN_PAUSE,
  BTN_STOP,
  BTN_TAB
} ButtonVariant;

static void ui_button(Studio *s, MtRect r, Action a, int i, int glyph,
                      const char *name, bool active, bool disabled,
                      ButtonVariant variant) {
  const StudioTheme *th = studio_theme_current();
  const float isz = r.height >= 26.0f ? th->icon_md : th->icon_sm;
  const float mid = r.y + r.height * 0.5f;
  uint32_t bg = th->surface;
  uint32_t edge = th->border;
  uint32_t fg = th->text_primary;
  bool accent_bar = false;

  if (disabled) {
    bg = th->disabled;
    edge = th->border_disabled;
    fg = th->text_muted;
  } else {
    const bool hover = hot(s, r, a, i);
    const bool pressed = hover && s->mouse_down;
    switch (variant) {
    case BTN_PLAY:
      if (active) {
        bg = hover ? th->play_hover : th->play_tint;
        edge = th->play;
        fg = hover ? th->text_on_accent : th->play;
      } else {
        bg = pressed ? th->play : hover ? th->play_hover : th->play;
        edge = bg;
        fg = th->text_on_accent;
      }
      break;
    case BTN_PAUSE:
      if (active) {
        bg = pressed ? th->pause : hover ? th->pause_hover : th->pause;
        edge = bg;
        fg = th->text_on_accent;
      } else {
        bg = pressed ? th->active : hover ? th->hover : th->surface;
        edge = hover ? th->pause : th->border;
        fg = th->pause;
      }
      break;
    case BTN_STOP:
      bg = pressed ? th->stop : hover ? th->stop_hover : th->stop;
      edge = bg;
      fg = th->text_on_accent;
      break;
    case BTN_PRIMARY:
      bg = pressed ? th->focus_active : hover ? th->focus : th->focus;
      edge = bg;
      fg = th->text_on_accent;
      break;
    case BTN_TAB:
      if (active) {
        bg = hover ? th->focus_hover : th->focus_tint;
        edge = th->focus;
        fg = th->text_primary;
        accent_bar = true;
      } else {
        bg = pressed ? th->active : hover ? th->hover : th->panel;
        edge = hover ? th->border : th->separator;
        fg = hover ? th->text_primary : th->text_secondary;
      }
      break;
    case BTN_DEFAULT:
    default:
      if (active) {
        bg = pressed ? th->focus_active
             : hover ? th->focus_hover
                     : th->focus_tint;
        edge = th->focus;
        fg = th->text_primary;
        accent_bar = true;
      } else {
        bg = pressed ? th->active : hover ? th->hover : th->surface;
        edge = pressed ? th->focus : th->border;
        fg = th->text_primary;
      }
      break;
    }
  }

  rounded_framed(s, r, th->radius_control, bg, edge);
  if (accent_bar && !disabled)
    left_accent_bar(s, r, th->focus);

  if (glyph >= 0 && name && name[0]) {
    const float tw = text_width(s, 1, name);
    const float gap = 6.0f;
    const float content_w = isz + gap + tw;
    const float left =
        fmaxf(r.x + 6.0f, floorf(r.x + (r.width - content_w) * 0.5f));
    icon_sized(s, glyph, left, mid - isz * 0.5f, isz, fg);
    label_ui(s, left + isz + gap, mid, 1, fg, name,
             fmaxf(0.0f, r.x + r.width - (left + isz + gap) - 4.0f));
  } else if (glyph >= 0) {
    icon_sized(s, glyph, r.x + (r.width - isz) * 0.5f, mid - isz * 0.5f, isz,
               fg);
  } else if (name && name[0]) {
    const float tw = text_width(s, 1, name);
    const float pad = accent_bar ? 6.0f : 3.0f;
    const float left = fmaxf(r.x + pad, floorf(r.x + (r.width - tw) * 0.5f));
    label_ui(s, left, mid, 1, fg, name,
             fmaxf(0.0f, r.x + r.width - left - 2.0f));
  }
}

static void button(Studio *s, MtRect r, Action a, int i, int glyph,
                   const char *name, bool active) {
  const bool is_play = a == COMMAND && i == MT_ECMD_TOGGLE_PLAY;
  const ButtonVariant v =
      is_play ? (s->app.playing ? BTN_STOP : BTN_PLAY) : BTN_DEFAULT;
  ui_button(s, r, a, i, glyph, name, active, false, v);
}

static void thumbnail_tex(Studio *s, MtTexture tex, float aspect, MtRect r) {
  const StudioTheme *th = studio_theme_current();
  if (!tex.id || aspect <= 0.0f) {
    icon_md(s, 13, r.x + (r.width - th->icon_md) * 0.5f,
            r.y + (r.height - th->icon_md) * 0.5f, th->stop);
    return;
  }
  const float w = fminf(r.width, r.height * aspect), h = w / aspect;
  image(s, tex, area(r.x + (r.width - w) / 2, r.y + (r.height - h) / 2, w, h),
        0xFFFFFFU);
}

static void thumbnail(Studio *s, Media *m, MtRect r) {
  const StudioTheme *th = studio_theme_current();
  if (!m || m->broken || m->audio) {
    const bool is_audio = m && !m->broken && m->audio;
    icon_md(s, is_audio ? 14 : 13, r.x + (r.width - th->icon_md) * 0.5f,
            r.y + (r.height - th->icon_md) * 0.5f,
            is_audio ? th->focus : th->stop);
    return;
  }
  thumbnail_tex(s, m->texture, m->aspect, r);
}

/** Oyun önizleme HUD kutusunu oyun sahnesi renkleriyle çizer (korunur). */
static void game_hud(Studio *s, MtRect r, const char *text) {
  enum { GAME_HUD_BG = 0x11151B, GAME_HUD_TEXT = 0xFFC56F };
  rounded_box_alpha(s, r, 6.0f, GAME_HUD_BG, 1.0f);
  label(s, r.x + 12, r.y + 14, 1, GAME_HUD_TEXT, text, 96);
}

static void viewport_scene(Studio *s, MtEditorScene *scene, MtRect v,
                           bool draw_grid_and_sel) {
  /* Oyun sahnesi çizim renkleri editör temasından ayrı tutulur. */
  enum {
    SCENE_TILE_ACCENT = 0x62E8CC,
    SCENE_TILE_RED = 0xFF8484,
    SCENE_MISS_BG = 0x973B65,
    SCENE_MISS_LIGHT = 0xEAF0FC
  };
  const StudioTheme *th = studio_theme_current();
  MtEditorApp *a = &s->app;
  if (draw_grid_and_sel && !a->playing && !s->sky)
    box(s, v, th->background);
  float cx = v.x + v.width / 2, cy = v.y + v.height / 2, z = a->camera.zoom;
  if (s->sky) {
    float w = fmaxf(v.width, v.height * 4 / 3);
    image(s, s->valley, area(cx - w / 2, cy - w * .375f, w, w * .75f),
          0xFFFFFFU);
  }
  const float ox = cx - a->camera.position.x * z,
              oy = cy + a->camera.position.y * z;
  if (draw_grid_and_sel && s->grid && !a->playing) {
    const MtColor faint = studio_theme_color(th->text_primary, th->grid_alpha);
    float d = z * a->grid_size;
    while (d < 24)
      d *= 2;
    MtLine2 gbatch[128];
    size_t gcount = 0;
    for (float x = v.x + fmodf(ox - v.x, d); x < v.x + v.width; x += d) {
      if (gcount == 128) {
        submit_lines(s, gbatch, gcount);
        gcount = 0;
      }
      gbatch[gcount++] = rect_line(area(floorf(x), v.y, 1, v.height), faint);
    }
    for (float y = v.y + fmodf(oy - v.y, d); y < v.y + v.height; y += d) {
      if (gcount == 128) {
        submit_lines(s, gbatch, gcount);
        gcount = 0;
      }
      gbatch[gcount++] = rect_line(area(v.x, floorf(y), v.width, 1), faint);
    }
    submit_lines(s, gbatch, gcount);
  }
  {
    const MtColor accent = studio_theme_color(SCENE_TILE_ACCENT, 0.47f);
    const MtColor red = studio_theme_color(SCENE_TILE_RED, 0.47f);
    MtLine2 tbatch[128];
    size_t tcount = 0;
    for (int i = 0; i < MT_EDITOR_TILE_CELLS; ++i) {
      if (!a->tiles[i])
        continue;
      const float x =
          ox + (float)(i % MT_EDITOR_TILE_COLS - MT_EDITOR_TILE_COLS / 2) * z;
      const float y =
          oy -
          (float)(i / MT_EDITOR_TILE_COLS - MT_EDITOR_TILE_ROWS / 2 + 1) * z;
      if (tcount == 128) {
        submit_lines(s, tbatch, tcount);
        tcount = 0;
      }
      tbatch[tcount++] =
          rect_line(area(x, y, z, z), a->tiles[i] == 2 ? red : accent);
    }
    submit_lines(s, tbatch, tcount);
  }
  MtSprite sbatch[64];
  size_t scount = 0;
  for (size_t i = 0; i < scene->count; ++i) {
    const MtEditorNode *n = &scene->nodes[i];
    if (!n->visible)
      continue;
    const MtTransform2 t = n->transform;
    const MtVec2 center = {ox + t.translation.x * z, oy - t.translation.y * z};
    const MtVec2 size = {fabsf(t.scale.x) * z, fabsf(t.scale.y) * z};
    if (size.x <= 0 || size.y <= 0)
      continue;
    StudioAnimResolved resolved = {0};
    if (studio_anim_resolve_node(s, n, &resolved) && resolved.valid &&
        resolved.texture.id) {
      if (scount == 64) {
        submit_sprites(s, sbatch, scount);
        scount = 0;
      }
      sbatch[scount++] = (MtSprite){.texture = resolved.texture,
                                    .center = center,
                                    .size = size,
                                    .radians = t.radians,
                                    .screen_space = true,
                                    .tint = {1, 1, 1, 1}};
    } else {
      submit_sprites(s, sbatch, scount);
      scount = 0;
      const MtRect miss =
          area(center.x - size.x / 2, center.y - size.y / 2, size.x, size.y);
      box(s, miss, SCENE_MISS_BG);
      box(s, area(miss.x, miss.y, miss.width, 2), SCENE_MISS_LIGHT);
      box(s, area(miss.x, miss.y + miss.height - 2, miss.width, 2),
          SCENE_MISS_LIGHT);
      label(s, center.x - 28, center.y, 1, SCENE_MISS_LIGHT, "! Missing", 64);
      s->non_color_error_drawn = true;
    }
  }
  submit_sprites(s, sbatch, scount);
  if (a->playing) {
    char hud[64];
    SDL_snprintf(hud, sizeof(hud), "Score %lld", (long long)a->preview_score);
    MtRect hr = area(v.x + 12, v.y + 12, 112, 28);
    (void)mt_ui_anchor_rect(v, (MtVec2){112, 28}, s->fx.hud_h, s->fx.hud_v,
                            (MtVec2){12, 12}, &hr);
    s->last_hud_rect = hr;
    game_hud(s, hr, hud);
  }
  if (draw_grid_and_sel && !a->playing)
    studio_camera_bounds_draw(s);
  if (draw_grid_and_sel && !a->playing && s->box_selecting) {
    const float x0 = fmaxf(v.x, fminf(s->box_start.x, s->mouse.x));
    const float y0 = fmaxf(v.y, fminf(s->box_start.y, s->mouse.y));
    const float x1 = fminf(v.x + v.width, fmaxf(s->box_start.x, s->mouse.x));
    const float y1 = fminf(v.y + v.height, fmaxf(s->box_start.y, s->mouse.y));
    if (x1 > x0 && y1 > y0) {
      box_alpha(s, area(x0, y0, x1 - x0, y1 - y0), th->focus, 0.14f);
      const MtVec2 bp[4] = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
      for (int i = 0; i < 4; ++i)
        stroke(s, bp[i], bp[(i + 1) % 4], 2.0f, th->focus);
    }
  }
  if (draw_grid_and_sel && !a->playing && !s->hide_gizmo)
    studio_gizmo_draw(s, scene);
  if (draw_grid_and_sel && s->show_perf_hud && v.width >= 260.0f &&
      v.height >= 104.0f) {
    const float ms = fmaxf(0.1f, s->perf_frame_ms);
    const float fps = fminf(999.0f, 1000.0f / ms);
    char line1[64], line2[64];
    SDL_snprintf(line1, sizeof(line1), "%.1f ms · %.0f FPS", (double)ms,
                 (double)fps);
    SDL_snprintf(line2, sizeof(line2), "Objects: %zu  Assets: %d  Rules: %d",
                 scene->count, s->count, s->studio_rule_count);
    const MtRect pr = area(v.x + v.width - 252.0f, v.y + 44.0f, 240.0f, 44.0f);
    rounded_framed_alpha(s, pr, th->radius_card, th->panel, th->border,
                         th->overlay_alpha);
    left_accent_bar(s, pr, th->focus);
    label_numeric(s, pr.x + pr.width - 10.0f, pr.y + 14.0f, 1, th->text_primary,
                  line1, 216.0f);
    label(s, pr.x + 12.0f, pr.y + 32.0f, 0, th->text_secondary, line2, 218.0f);
    s->perf_hud_drawn = true;
  }
  const bool gcap_row2 = !a->playing && a->tool == MT_ETOOL_SELECT &&
                         v.width >= 202.0f && v.width < 380.0f &&
                         v.height >= 76.0f;
  if (draw_grid_and_sel && s->rule_trace_enabled && v.width >= 260.0f &&
      v.height >= 90.0f) {
    const int show = s->rule_trace_count > 4 ? 4 : s->rule_trace_count;
    const int lines = show > 0 ? show : 1;
    float top_y = v.y + 12.0f;
    if (!a->playing)
      top_y = gcap_row2 ? (v.y + 74.0f) : (v.y + 44.0f);
    if (s->perf_hud_drawn && v.width < 540.0f)
      top_y = fmaxf(top_y, v.y + 94.0f);
    const MtRect tr =
        area(v.x + 12.0f, top_y, 268.0f, 28.0f + (float)lines * 16.0f);
    rounded_framed_alpha(s, tr, th->radius_card, th->panel, th->border,
                         th->overlay_alpha);
    left_accent_bar(s, tr, th->focus);
    char hdr[48];
    SDL_snprintf(hdr, sizeof(hdr), "Rule Trace · %d", s->rule_trace_total);
    label(s, tr.x + 12.0f, tr.y + 14.0f, 1, th->text_primary, hdr, 244.0f);
    if (show == 0) {
      label(s, tr.x + 12.0f, tr.y + 32.0f, 0, th->text_secondary,
            "Press Play or Step to trace rules", 244.0f);
    } else {
      const int start = s->rule_trace_count - show;
      for (int k = 0; k < show; ++k) {
        char row[80];
        SDL_snprintf(row, sizeof(row), "s%llu %s",
                     (unsigned long long)s->rule_trace[start + k].step,
                     s->rule_trace[start + k].text);
        label(s, tr.x + 12.0f, tr.y + 32.0f + (float)k * 16.0f, 0,
              th->text_primary, row, 244.0f);
      }
    }
    s->rule_trace_drawn = true;
  }
  if (draw_grid_and_sel && !a->playing && v.width >= 188.0f &&
      v.height >= 40.0f) {
    const bool show_gcap = a->tool == MT_ETOOL_SELECT;
    const bool full_cap = show_gcap ? (v.width >= 504.0f) : (v.width >= 312.0f);
    const float ov_w = full_cap ? 296.0f : 172.0f;
    const MtRect ov =
        area(v.x + v.width - ov_w - 8.0f, v.y + 8.0f, ov_w, 28.0f);
    if (show_gcap && (v.x + 8.0f + 186.0f + 6.0f <= ov.x ||
                      (v.width >= 202.0f && v.height >= 76.0f))) {
      const bool same_row = v.x + 8.0f + 186.0f + 6.0f <= ov.x;
      const MtRect gcap = area(
          v.x + 8.0f, same_row ? (v.y + 8.0f) : (v.y + 40.0f), 186.0f, 28.0f);
      rounded_framed_alpha(s, gcap, th->radius_card, th->panel, th->border,
                           th->overlay_alpha);
      button(s, area(gcap.x + 4.0f, gcap.y + 3.0f, 54.0f, 22.0f), GIZMO_MODE, 0,
             -1, "Move", s->gizmo_mode == STUDIO_GIZMO_MOVE);
      button(s, area(gcap.x + 62.0f, gcap.y + 3.0f, 62.0f, 22.0f), GIZMO_MODE,
             1, -1, "Rotate", s->gizmo_mode == STUDIO_GIZMO_ROTATE);
      button(s, area(gcap.x + 128.0f, gcap.y + 3.0f, 54.0f, 22.0f), GIZMO_MODE,
             2, -1, "Scale", s->gizmo_mode == STUDIO_GIZMO_SCALE);
    }
    rounded_framed_alpha(s, ov, th->radius_card, th->panel, th->border,
                         th->overlay_alpha);
    char zoom[32];
    SDL_snprintf(zoom, sizeof(zoom), "%d%%",
                 (int)roundf(s->app.camera.zoom / s->home_zoom * 100.0f));
    if (full_cap) {
      const char *spd = s->pan_speed == 1   ? "Speed 2x"
                        : s->pan_speed == 2 ? "Speed 0.5x"
                                            : "Speed 1x";
      button(s, area(ov.x + 4.0f, ov.y + 3.0f, 86.0f, 22.0f), SHELL_SPEED, 0,
             -1, spd, s->pan_speed != 0);
      const MtRect zr = area(ov.x + 94.0f, ov.y + 3.0f, 50.0f, 22.0f);
      const bool zhov = hot(s, zr, CENTER, 1);
      rounded_framed(s, zr, th->radius_control, zhov ? th->hover : th->surface,
                     zhov ? th->focus : th->border);
      label_numeric(s, zr.x + zr.width - 7.0f, zr.y + 11.0f, 1,
                    zhov ? th->text_primary : th->text_secondary, zoom, 36.0f);
      button(s, area(ov.x + 148.0f, ov.y + 3.0f, 74.0f, 22.0f), SHELL_GIZMO, 0,
             12, "Gizmo", !s->hide_gizmo);
      button(s, area(ov.x + 226.0f, ov.y + 3.0f, 66.0f, 22.0f), GRID, 1, 3,
             "Grid", s->grid);
    } else {
      const char *spd = s->pan_speed == 1   ? "2x"
                        : s->pan_speed == 2 ? "0.5x"
                                            : "1x";
      button(s, area(ov.x + 4.0f, ov.y + 3.0f, 48.0f, 22.0f), SHELL_SPEED, 0,
             -1, spd, s->pan_speed != 0);
      const MtRect zr = area(ov.x + 56.0f, ov.y + 3.0f, 48.0f, 22.0f);
      const bool zhov = hot(s, zr, CENTER, 1);
      rounded_framed(s, zr, th->radius_control, zhov ? th->hover : th->surface,
                     zhov ? th->focus : th->border);
      label_numeric(s, zr.x + zr.width - 6.0f, zr.y + 11.0f, 1,
                    zhov ? th->text_primary : th->text_secondary, zoom, 36.0f);
      button(s, area(ov.x + 108.0f, ov.y + 3.0f, 28.0f, 22.0f), SHELL_GIZMO, 0,
             12, NULL, !s->hide_gizmo);
      button(s, area(ov.x + 140.0f, ov.y + 3.0f, 28.0f, 22.0f), GRID, 1, 3,
             NULL, s->grid);
    }
  }
}

bool studio_draw_scene_only(Studio *s, MtEditorScene *scene, MtRect v) {
  s->hit_count = 0;
  s->focus_visible = false;
  s->non_color_error_drawn = false;
  s->perf_hud_drawn = false;
  s->rule_trace_drawn = false;
  s->ui_clipped_count = 0;
  s->ok = true;
  viewport_scene(s, scene, v, false);
  return s->ok;
}

static void viewport(Studio *s, MtEditorScene *scene) {
  viewport_scene(s, scene, s->layout.viewport, true);
}

/** İnce üst menü (File/Edit/View/Tools/Help) ve tek 33px araç şeridini çizer.
 */
static void top(Studio *s) {
  const StudioTheme *th = studio_theme_current();
  const MtEditorLayout l = s->layout;
  const float tw = l.toolbar.width;
  box(s, area(0, 0, tw, 23), th->background);
  box(s, area(0, 22, tw, 1), th->separator);
  box(s, area(0, 23, tw, 33), th->surface);
  box(s, area(0, 55, tw, 1), th->separator);

  const MtVec2 mark[] = {{12, 18}, {16, 5}, {21, 14}, {26, 5}, {30, 18}};
  for (int i = 0; i < 4; ++i)
    stroke(s, mark[i], mark[i + 1], 2.5f, th->focus);
  label_ui(s, 36, 11, 1, th->text_primary, "mathot", 58);
  box(s, area(98, 4, 1, 15), th->separator);

  static const char *const kMenus[5] = {"File", "Edit", "View", "Tools",
                                        "Help"};
  static const float kMenuX[5] = {104.0f, 154.0f, 206.0f, 262.0f, 324.0f};
  static const float kMenuW[5] = {46.0f, 48.0f, 52.0f, 58.0f, 52.0f};
  for (int i = 0; i < 5; ++i) {
    const MtRect mr = area(kMenuX[i], 2.0f, kMenuW[i], 19.0f);
    const bool open = s->shell_menu == i + 1;
    const bool hov = hot(s, mr, SHELL_MENU, i + 1);
    if (open)
      rounded_framed(s, mr, th->radius_control, th->focus_tint, th->focus);
    else if (hov)
      rounded_box_alpha(s, mr, th->radius_control, th->hover, 1.0f);
    const float mw = text_width(s, open ? 1 : 0, kMenus[i]);
    label_ui(s, floorf(mr.x + (mr.width - mw) * 0.5f), 11.0f, open ? 1 : 0,
             open || hov ? th->text_primary : th->text_secondary, kMenus[i],
             mr.width - 8.0f);
  }

  /* İnce menü çubuğunun sağında aktif proje/sahne bağlamı (çift şerit yok). */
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
  const char *base_title = s->app.playing   ? "Preview"
                           : s->has_project ? s->project.name
                                            : "Sample Scene";
  const bool dirty = !s->app.playing && studio_dirty(s);
  if (s->has_project && !s->app.playing && scene_short[0]) {
    SDL_snprintf(title_buf, sizeof(title_buf), "%s / %s%s", base_title,
                 scene_short, dirty ? " *" : "");
  } else if (dirty) {
    SDL_snprintf(title_buf, sizeof(title_buf), "%s *", base_title);
  } else {
    SDL_strlcpy(title_buf, base_title, sizeof(title_buf));
  }
  const float ctx_limit = fmaxf(0.0f, tw - 396.0f);
  if (ctx_limit >= 60.0f)
    label_right(s, tw - 12.0f, 11.0f, s->app.playing ? 1 : 0,
                s->app.playing ? th->play
                : dirty        ? th->pause
                               : th->text_secondary,
                title_buf, ctx_limit);

  /* Tek araç çubuğu: sol dosya/geri-ileri/araçlar, orta taşıma, sağ Snap/Grid
   * ve görünüm. */
  const float ty = 26.0f, th_h = 26.0f;
  button(s, area(8.0f, ty, 66.0f, th_h), COMMAND, MT_ECMD_SAVE_SCENE, 5, "Save",
         false);
  button(s, area(78.0f, ty, 40.0f, th_h), PROJECT_NEW, 0, -1, "New", false);
  button(s, area(122.0f, ty, 46.0f, th_h), PROJECT_OPEN, 0, -1, "Open",
         s->has_project);
  box(s, area(172.0f, 28.0f, 1.0f, 22.0f), th->separator);
  button(s, area(176.0f, ty, 26.0f, th_h), COMMAND, MT_ECMD_UNDO, 1, NULL,
         false);
  button(s, area(206.0f, ty, 26.0f, th_h), COMMAND, MT_ECMD_REDO, 2, NULL,
         false);
  box(s, area(236.0f, 28.0f, 1.0f, 22.0f), th->separator);
  for (int i = 0; i < 3; ++i)
    button(s, area(240.0f + (float)i * 30.0f, ty, 26.0f, th_h), TOOL, i, i + 9,
           NULL, s->app.tool == (MtEditorTool)i);
  button(s, area(330.0f, ty, 80.0f, th_h), COMMAND, MT_ECMD_ADD_NODE, 0,
         "Object", false);

  const bool playing = s->app.playing;
  const bool paused = playing && s->app.preview.mode == MT_PREVIEW_PAUSED;
  const float core_w = 108.0f;
  const float transport_w = playing ? 164.0f : core_w;
  const float tx = floorf((tw - core_w) * 0.5f);
  box(s, area(tx - 7.0f, 28.0f, 1.0f, 22.0f), th->separator);
  if (!playing) {
    ui_button(s, area(tx, ty, 34.0f, th_h), COMMAND, MT_ECMD_TOGGLE_PLAY, 4,
              NULL, false, false, BTN_PLAY);
    ui_button(s, area(tx + 38.0f, ty, 32.0f, th_h), PREVIEW_PAUSE, 0, 20, NULL,
              false, true, BTN_PAUSE);
    ui_button(s, area(tx + 74.0f, ty, 34.0f, th_h), COMMAND,
              MT_ECMD_TOGGLE_PLAY, 18, NULL, false, true, BTN_STOP);
  } else {
    if (paused) {
      ui_button(s, area(tx, ty, 34.0f, th_h), PREVIEW_PAUSE, 0, 4, NULL, false,
                false, BTN_PLAY);
    } else {
      rounded_framed(s, area(tx, ty, 34.0f, th_h), th->radius_control,
                     th->play_tint, th->play);
      icon_md(s, 4, tx + (34.0f - th->icon_md) * 0.5f,
              ty + (th_h - th->icon_md) * 0.5f, th->play);
    }
    ui_button(s, area(tx + 38.0f, ty, 32.0f, th_h), PREVIEW_PAUSE, 0, 20, NULL,
              paused, false, BTN_PAUSE);
    ui_button(s, area(tx + 74.0f, ty, 34.0f, th_h), COMMAND,
              MT_ECMD_TOGGLE_PLAY, 18, NULL, true, false, BTN_STOP);
    ui_button(s, area(tx + 112.0f, ty, 52.0f, th_h), PREVIEW_STEP, 0, -1,
              "Step", false, false, BTN_DEFAULT);
  }
  box(s, area(tx + transport_w + 6.0f, 28.0f, 1.0f, 22.0f), th->separator);

  const float right_min = tx + transport_w + 12.0f;
  float rx = tw - 8.0f;
  rx -= 28.0f;
  button(s, area(rx, ty, 28.0f, th_h), CENTER, 0, 17, NULL, false);
  rx -= 32.0f;
  button(s, area(rx, ty, 28.0f, th_h), BACKDROP, 0, 13, NULL, s->sky);
  rx -= 5.0f;
  box(s, area(rx, 28.0f, 1.0f, 22.0f), th->separator);
  rx -= 68.0f;
  button(s, area(rx, ty, 64.0f, th_h), GRID, 0, 3, "Grid", s->grid);
  rx -= 56.0f;
  button(s, area(rx, ty, 52.0f, th_h), COMMAND, MT_ECMD_TOGGLE_SNAP, -1, "Snap",
         s->app.grid_snap);
  if (s->has_project && !playing && rx - 76.0f >= right_min) {
    rx -= 5.0f;
    box(s, area(rx, 28.0f, 1.0f, 22.0f), th->separator);
    rx -= 72.0f;
    button(s, area(rx, ty, 68.0f, th_h), SCENE_NEW, 0, -1, "+ Scene", false);
    if (s->project_scene_count > 1 && rx - 92.0f >= right_min) {
      rx -= 92.0f;
      button(s, area(rx, ty, 88.0f, th_h), SCENE_NEXT, 0, -1, "Next Scene",
             false);
    }
  }
}

static int find_node_index(const MtEditorScene *scene, uint64_t id) {
  if (!id)
    return -1;
  for (size_t i = 0; i < scene->count; ++i)
    if (scene->nodes[i].id == id)
      return (int)i;
  return -1;
}

typedef struct {
  int index;
  int depth;
  bool has_children;
  bool is_last;
  uint8_t ancestor_mask;
} TreeRow;

static bool tree_node_has_children(const MtEditorScene *scene, uint64_t id) {
  if (!id)
    return false;
  for (size_t i = 0; i < scene->count; ++i)
    if (scene->nodes[i].parent_id == id)
      return true;
  return false;
}

static void tree_collect(const Studio *s, const MtEditorScene *scene,
                         uint64_t parent_id, int depth, uint8_t ancestor_mask,
                         bool respect_collapse, bool *visited, TreeRow *rows,
                         int *count, int cap) {
  if (depth > 8)
    return;
  int matches[256];
  int mcount = 0;
  for (size_t i = 0; i < scene->count && mcount < 256; ++i) {
    if (visited[i])
      continue;
    const uint64_t pid = scene->nodes[i].parent_id;
    const bool match = parent_id == 0
                           ? (pid == 0 || find_node_index(scene, pid) < 0)
                           : (pid == parent_id);
    if (match)
      matches[mcount++] = (int)i;
  }
  for (int m = 0; m < mcount && *count < cap; ++m) {
    const int idx = matches[m];
    if (visited[idx])
      continue;
    const bool last = (m + 1 == mcount);
    const bool has_kids = tree_node_has_children(scene, scene->nodes[idx].id);
    visited[idx] = true;
    rows[(*count)++] = (TreeRow){idx, depth, has_kids, last, ancestor_mask};
    if (has_kids && (!respect_collapse ||
                     !studio_tree_is_collapsed(s, scene->nodes[idx].id))) {
      uint8_t next_mask = ancestor_mask;
      if (depth < 8 && !last)
        next_mask |= (uint8_t)(1U << depth);
      tree_collect(s, scene, scene->nodes[idx].id, depth + 1, next_mask,
                   respect_collapse, visited, rows, count, cap);
    }
  }
}

static bool tree_name_matches(const char *name, const char *query) {
  if (!query || !query[0])
    return true;
  if (!name || !name[0])
    return false;
  const size_t qlen = SDL_strlen(query);
  for (const char *p = name; *p; ++p) {
    size_t k = 0;
    while (k < qlen && p[k]) {
      unsigned char a = (unsigned char)p[k];
      unsigned char b = (unsigned char)query[k];
      if (a >= 'A' && a <= 'Z')
        a = (unsigned char)(a + 32);
      if (b >= 'A' && b <= 'Z')
        b = (unsigned char)(b + 32);
      if (a != b)
        break;
      ++k;
    }
    if (k == qlen)
      return true;
  }
  return false;
}

static void tree(Studio *s, MtEditorScene *scene) {
  const StudioTheme *th = studio_theme_current();
  const MtRect r = s->layout.hierarchy;
  const float x = r.x;
  const bool narrow = r.width < 168.0f;
  box(s, r, th->panel);
  box(s, area(x, r.y, r.width, 34), th->surface);
  box(s, area(x, r.y, r.width, 1),
      s->picking_parent ? th->focus : th->separator);
  box(s, area(x, r.y + 34, r.width, 1), th->separator);
  const float hdr_ix = narrow ? x + 8.0f : x + 12.0f;
  const float hdr_tx = narrow ? x + 26.0f : x + 34.0f;
  icon_md(s, 7, hdr_ix, r.y + 9,
          s->picking_parent ? th->focus : th->text_secondary);
  label_ui(s, hdr_tx, r.y + 17, 1, th->text_primary,
           s->picking_parent ? "Pick Parent" : "Outliner",
           fmaxf(44.0f, r.width - (hdr_tx - x) - 44.0f));

  const bool has_filter = s->tree_filter[0] != '\0';
  const float search_w = has_filter ? r.width - 42.0f : r.width - 16.0f;
  const MtRect search_box = area(x + 8, r.y + 40, search_w, 24);
  const bool search_hover = hot(s, search_box, TREE_SEARCH, 0);
  if (s->searching_tree)
    focus_framed(s, search_box, th->radius_control, th->background);
  else
    rounded_framed(s, search_box, th->radius_control,
                   search_hover ? th->hover : th->background, th->border);
  label(s, search_box.x + 8, search_box.y + 12, 0,
        has_filter ? th->text_primary : th->text_muted,
        has_filter ? s->tree_filter : "Search...", search_box.width - 14);
  if (has_filter)
    button(s, area(x + r.width - 30, r.y + 40, 22, 24), TREE_SEARCH_CLEAR, 0,
           -1, "×", false);

  enum { TREE_CAP = 256 };
  TreeRow order[TREE_CAP];
  bool visited[TREE_CAP] = {0};
  int raw_total = 0;
  const int cap = (int)SDL_min(scene->count, (size_t)TREE_CAP);
  tree_collect(s, scene, 0, 0, 0U, !has_filter, visited, order, &raw_total,
               cap);
  if (has_filter) {
    for (int i = 0; i < cap && raw_total < cap; ++i)
      if (!visited[i])
        order[raw_total++] = (TreeRow){i, 0, false, true, 0U};
  }
  int total = 0;
  for (int i = 0; i < raw_total; ++i) {
    if (tree_name_matches(scene->nodes[order[i].index].name, s->tree_filter))
      order[total++] = order[i];
  }
  char number[32];
  if (s->multi_sel_count > 1)
    SDL_snprintf(number, sizeof(number), "%d/%zu", s->multi_sel_count,
                 scene->count);
  else if (has_filter)
    SDL_snprintf(number, sizeof(number), "%d/%zu", total, scene->count);
  else
    SDL_snprintf(number, sizeof(number), "%zu", scene->count);
  label_numeric(s, x + r.width - 10.0f, r.y + 17, 1,
                (has_filter || s->multi_sel_count > 1) ? th->text_primary
                                                       : th->text_secondary,
                number, 42.0f);

  const bool show_tile_bar = s->app.tool != MT_ETOOL_SELECT;
  const bool show_zorder_bar =
      !show_tile_bar && !s->app.playing && s->app.selected < scene->count;
  const bool stacked_tile = show_tile_bar && r.width < 168.0f;
  const bool stacked_zorder = show_zorder_bar && r.width < 168.0f;
  const float footer_h =
      show_tile_bar
          ? (stacked_tile ? 68.0f : 42.0f)
          : (show_zorder_bar ? (stacked_zorder ? 62.0f : 36.0f) : 8.0f);
  const float list_top = r.y + 70.0f;
  const float list_h = fmaxf(32.0f, r.height - 70.0f - footer_h);
  const int rows = SDL_max(1, (int)(list_h / 32.0f));
  s->row = SDL_clamp(s->row, 0, SDL_max(0, total - rows));
  const bool scrollable = total > rows;
  const float right_pad = scrollable ? 12.0f : 8.0f;

  for (int j = 0; j < rows && s->row + j < total; ++j) {
    const TreeRow tr = order[s->row + j];
    const int i = tr.index;
    const int depth = has_filter ? 0 : SDL_min(tr.depth, 4);
    const float indent = (float)depth * 14.0f;
    const MtEditorNode *n = &scene->nodes[i];
    const float y = list_top + (float)j * 32.0f;
    const MtRect item = area(x + 8.0f, y, r.width - 8.0f - right_pad, 30.0f);
    bool hover = hot(s, item, SELECT, i);
    const bool primary = (size_t)i == s->app.selected;
    const bool multi = studio_is_selected(s, n->id);
    const bool selected = primary || multi;
    if (selected) {
      rounded_framed(s, item, th->radius_control,
                     hover ? th->focus_hover : th->focus_tint,
                     primary ? th->focus : th->pause);
      left_accent_bar(s, item, primary ? th->focus : th->pause);
    } else if (hover) {
      rounded_framed(s, item, th->radius_control, th->hover, th->border);
    } else if (j % 2 == 1) {
      rounded_box_alpha(s, item, th->radius_control, th->surface, 0.55f);
    }
    if (primary) {
      s->focus_rect = item;
      s->focus_visible = true;
    }
    if (!has_filter && depth > 0) {
      const uint32_t branch = selected ? th->focus : th->separator;
      for (int d = 1; d < depth; ++d) {
        if (tr.ancestor_mask & (uint8_t)(1U << d)) {
          const float gx = item.x + 7.0f + (float)(d - 1) * 14.0f;
          box(s, area(gx, y, 1.0f, 30.0f), th->separator);
        }
      }
      const float gx = item.x + 7.0f + (float)(depth - 1) * 14.0f;
      box(s, area(gx, y, 1.0f, tr.is_last ? 16.0f : 30.0f), branch);
      box(s, area(gx, y + 15.0f, 9.0f, 1.0f), branch);
    }
    float cx = item.x + 6.0f + indent;
    if (tr.has_children && !has_filter) {
      const MtRect tog = area(cx - 2.0f, y + 6.0f, 14.0f, 18.0f);
      const bool thov = hot(s, tog, TREE_TOGGLE, i);
      const bool expanded = !studio_tree_is_collapsed(s, n->id);
      chevron_icon(s, tog.x + 2.0f, tog.y + 5.0f, expanded,
                   thov || selected ? th->text_primary : th->text_secondary);
      cx += 13.0f;
    } else {
      cx += 6.0f;
    }
    Media *m = studio_find(s, n->asset);
    rounded_framed(s, area(cx, y + 4.0f, 22.0f, 22.0f), th->radius_control,
                   th->background, selected ? th->focus : th->border);
    thumbnail(s, m, area(cx + 2.0f, y + 6.0f, 18.0f, 18.0f));
    const float lock_x = item.x + item.width - 48.0f;
    const float vis_x = item.x + item.width - 25.0f;
    const float name_x = cx + 27.0f;
    label(s, name_x, y + 15.0f, selected ? 1 : 0,
          selected     ? th->text_primary
          : n->visible ? th->text_primary
                       : th->text_muted,
          n->name, fmaxf(16.0f, lock_x - name_x - 4.0f));
    const bool locked = studio_is_locked(s, n->id);
    const MtRect lock_r = area(lock_x, y + 1.0f, 22.0f, 28.0f);
    const bool lhover = hot(s, lock_r, LOCK_NODE, i);
    lock_icon(s, lock_r.x + 4.0f, lock_r.y + 7.0f, locked,
              locked     ? th->pause
              : lhover   ? th->text_primary
              : selected ? th->text_secondary
                         : th->text_muted);
    const MtRect vis_r = area(vis_x, y + 1.0f, 24.0f, 28.0f);
    hover = hot(s, vis_r, VISIBLE, i);
    icon_sm(s, n->visible ? 8 : 23, vis_r.x + 5.0f, vis_r.y + 7.0f,
            hover        ? th->text_primary
            : n->visible ? th->text_secondary
                         : th->text_muted);
  }

  if (scrollable) {
    const float track_h = list_h - 4.0f;
    const float thumb_h = fmaxf(20.0f, track_h * ((float)rows / (float)total));
    const float ratio = (float)s->row / (float)SDL_max(1, total - rows);
    const float thumb_y = list_top + 2.0f + (track_h - thumb_h) * ratio;
    box(s, area(x + r.width - 6.0f, list_top + 2.0f, 3.0f, track_h),
        th->background);
    box(s, area(x + r.width - 6.0f, thumb_y, 3.0f, thumb_h), th->border);
  }

  if (show_tile_bar) {
    const float bar_top = r.y + r.height - footer_h;
    box(s, area(x, bar_top, r.width, footer_h), th->surface);
    box(s, area(x, bar_top, r.width, 1.0f), th->separator);
    if (stacked_tile) {
      const float bw = r.width - 16.0f;
      button(s, area(x + 8.0f, bar_top + 6.0f, bw, 26.0f), TILE_LAYER, 0, -1,
             s->tile_layer ? "Layer: Front" : "Layer: Back",
             s->tile_layer != 0);
      button(s, area(x + 8.0f, bar_top + 36.0f, bw, 26.0f), TILE_ERASE, 0, -1,
             s->tile_erase ? "Eraser" : "Brush", s->tile_erase);
    } else {
      const float sub_y = r.y + r.height - 34.0f;
      const float avail_w = r.width - 20.0f;
      const float lw = floorf(avail_w * (r.width < 176.0f ? 0.65f : 0.60f));
      const float rw = avail_w - lw - 4.0f;
      button(s, area(x + 8.0f, sub_y, lw, 26.0f), TILE_LAYER, 0, -1,
             s->tile_layer ? "Layer: Front" : "Layer: Back",
             s->tile_layer != 0);
      button(s, area(x + 12.0f + lw, sub_y, rw, 26.0f), TILE_ERASE, 0, -1,
             s->tile_erase ? "Eraser" : "Brush", s->tile_erase);
    }
  } else if (show_zorder_bar) {
    const float bar_top = r.y + r.height - footer_h;
    const float bw = r.width - 16.0f;
    const bool can_back = studio_can_reorder_selected(s, STUDIO_ZORDER_BACK);
    const bool can_bwd = studio_can_reorder_selected(s, STUDIO_ZORDER_BACKWARD);
    const bool can_fwd = studio_can_reorder_selected(s, STUDIO_ZORDER_FORWARD);
    const bool can_front = studio_can_reorder_selected(s, STUDIO_ZORDER_FRONT);
    box(s, area(x, bar_top, r.width, footer_h), th->surface);
    box(s, area(x, bar_top, r.width, 1.0f), th->separator);
    if (stacked_zorder) {
      const float half_w = floorf((bw - 4.0f) * 0.5f);
      const float right_w = bw - 4.0f - half_w;
      const float row1_y = bar_top + 5.0f;
      const float row2_y = bar_top + 33.0f;
      ui_button(s, area(x + 8.0f, row1_y, half_w, 24.0f), ZORDER_OUTLINER,
                STUDIO_ZORDER_BACK, -1, "Back", false, !can_back, BTN_DEFAULT);
      ui_button(s, area(x + 12.0f + half_w, row1_y, right_w, 24.0f),
                ZORDER_OUTLINER, STUDIO_ZORDER_FRONT, -1, "Front", false,
                !can_front, BTN_DEFAULT);
      ui_button(s, area(x + 8.0f, row2_y, half_w, 24.0f), ZORDER_OUTLINER,
                STUDIO_ZORDER_BACKWARD, -1, "^", false, !can_bwd, BTN_DEFAULT);
      ui_button(s, area(x + 12.0f + half_w, row2_y, right_w, 24.0f),
                ZORDER_OUTLINER, STUDIO_ZORDER_FORWARD, -1, "v", false,
                !can_fwd, BTN_DEFAULT);
    } else {
      const float sub_y = bar_top + 6.0f;
      const float avail = bw - 12.0f;
      const float w0 = floorf(avail * 0.29f);
      const float w1 = floorf(avail * 0.20f);
      const float w2 = floorf(avail * 0.20f);
      const float w3 = avail - w0 - w1 - w2;
      float bx = x + 8.0f;
      ui_button(s, area(bx, sub_y, w0, 24.0f), ZORDER_OUTLINER,
                STUDIO_ZORDER_BACK, -1, "Back", false, !can_back, BTN_DEFAULT);
      bx += w0 + 4.0f;
      ui_button(s, area(bx, sub_y, w1, 24.0f), ZORDER_OUTLINER,
                STUDIO_ZORDER_BACKWARD, -1, "^", false, !can_bwd, BTN_DEFAULT);
      bx += w1 + 4.0f;
      ui_button(s, area(bx, sub_y, w2, 24.0f), ZORDER_OUTLINER,
                STUDIO_ZORDER_FORWARD, -1, "v", false, !can_fwd, BTN_DEFAULT);
      bx += w2 + 4.0f;
      ui_button(s, area(bx, sub_y, w3, 24.0f), ZORDER_OUTLINER,
                STUDIO_ZORDER_FRONT, -1, "Front", false, !can_front,
                BTN_DEFAULT);
    }
  }

  box(s, area(s->swap_sides ? x : x + r.width - 1, r.y, 1, r.height),
      th->separator);
}

static bool insp_fits(float y, float h, float top, float bottom) {
  return y >= top - 0.5f && y + h <= bottom + 0.5f;
}

static float inspector_card_height(const Studio *s, int card,
                                   bool is_prefab_inst) {
  const float hdr = 24.0f;
  if (s->inspector_collapsed[card])
    return hdr;
  switch (card) {
  case 0: /* Transform */
    return hdr + 6.0f + 24.0f + 5.0f + 24.0f + 5.0f + 24.0f + 6.0f;
  case 1: /* Sprite */
    return hdr + 6.0f + 46.0f + 6.0f;
  case 2: /* Animation */
    return hdr + 6.0f + 18.0f + 5.0f + 24.0f + 6.0f;
  case 3: { /* Rules (+ Prefab) */
    float h = hdr + 6.0f + 18.0f + 6.0f;
    if (!s->app.playing) {
      h += 20.0f + 4.0f + 24.0f;
      if (s->has_project) {
        h += 5.0f + 24.0f;
        if (is_prefab_inst)
          h += 5.0f + 24.0f;
      }
    }
    return h;
  }
  default:
    return hdr;
  }
}

static float inspector_total_height(const Studio *s, bool is_prefab_inst,
                                    bool show_align) {
  float h = 6.0f + 26.0f + 5.0f + 24.0f + 5.0f + 24.0f + 6.0f;
  if (show_align)
    h += 88.0f + 6.0f;
  for (int c = 0; c < 4; ++c)
    h += inspector_card_height(s, c, is_prefab_inst) + 6.0f;
  return h + 4.0f;
}

static void inspector_card_header(Studio *s, MtRect cr, int card, int glyph,
                                  const char *title, const char *badge,
                                  uint32_t badge_color, bool expanded) {
  const StudioTheme *th = studio_theme_current();
  const MtRect hdr = area(cr.x, cr.y, cr.width, 24.0f);
  const bool hov = hot(s, hdr, INSPECTOR_CARD, card);
  rounded_framed(s, hdr, th->radius_control, hov ? th->hover : th->surface,
                 hov ? th->focus : th->border);
  chevron_icon(s, hdr.x + 5.0f, hdr.y + 8.0f, expanded,
               hov ? th->text_primary : th->text_secondary);
  icon_sm(s, glyph, hdr.x + 16.0f, hdr.y + 5.0f, th->focus);
  const float title_x = hdr.x + 34.0f;
  const float right_pad = 6.0f;
  const float avail = fmaxf(0.0f, hdr.width - 34.0f - right_pad);
  const bool has_badge = badge && badge[0];
  const float title_need = text_width(s, 1, title);
  const float title_limit = has_badge ? fminf(title_need, avail) : avail;
  label_ui(s, title_x, hdr.y + 12.0f, 1, th->text_primary, title, title_limit);
  if (has_badge) {
    const float badge_limit = fmaxf(0.0f, avail - title_limit - 4.0f);
    label_right_ui(s, hdr.x + hdr.width - right_pad, hdr.y + 12.0f, 0,
                   badge_color, badge, badge_limit);
  }
}

static void inspector(Studio *s, MtEditorScene *scene) {
  const StudioTheme *th = studio_theme_current();
  const MtRect r = s->layout.inspector;
  const float bx = s->swap_sides ? r.x : r.x + 1.0f;
  const float bw_bar = r.width - 1.0f;
  const float hdr_h = 34.0f;
  const float content_top = r.y + hdr_h;
  const float content_bottom = r.y + r.height;
  const float body_h = fmaxf(1.0f, content_bottom - content_top);

  box(s, r, th->panel);
  box(s, area(bx, r.y, bw_bar, hdr_h), th->surface);
  box(s, area(r.x, r.y, r.width, 1.0f), th->separator);
  box(s, area(r.x, content_top, r.width, 1.0f), th->separator);
  box(s, area(s->swap_sides ? r.x + r.width - 1.0f : r.x, r.y, 1.0f, r.height),
      th->separator);

  const float pad_x = 10.0f;
  const float x = r.x + pad_x;

  if (s->app.selected >= scene->count) {
    s->inspector_scroll = 0.0f;
    s->inspector_max_scroll = 0.0f;
    icon_md(s, 15, x, r.y + 9.0f, th->text_secondary);
    label_ui(s, x + 22.0f, r.y + 17.0f, 1, th->text_primary, "Inspector",
             fmaxf(44.0f, r.width - 42.0f));
    const float w = r.width - pad_x * 2.0f;
    label(s, x, content_top + 28.0f, 0, th->text_muted, "Select an object", w);
    if (!s->app.playing && s->has_project) {
      float py = content_top + 56.0f;
      if (s->last_prefab_path[0] &&
          insp_fits(py, 26.0f, content_top, content_bottom)) {
        button(s, area(x, py, w, 26.0f), PREFAB_PLACE, 0, -1, "+ Prefab",
               false);
        py += 32.0f;
      }
      if (s->prefab_ref_count > 0 &&
          insp_fits(py, 26.0f, content_top, content_bottom))
        button(s, area(x, py, w, 26.0f), PREFAB_SYNC, 0, -1, "Sync", false);
    }
    return;
  }

  const MtEditorNode *n = &scene->nodes[s->app.selected];
  const MtTransform2 t = n->transform;
  Media *m = studio_find(s, n->asset);
  bool is_prefab_inst = false;
  for (int k = 0; k < s->prefab_ref_count; ++k) {
    if (s->prefab_refs[k].node_id == n->id) {
      is_prefab_inst = true;
      break;
    }
  }

  const int align_count = studio_selected_movable_count(s);
  const bool show_align = !s->app.playing && align_count >= 2;
  const float total_h = inspector_total_height(s, is_prefab_inst, show_align);
  s->inspector_max_scroll = fmaxf(0.0f, total_h - body_h);
  s->inspector_scroll =
      SDL_clamp(s->inspector_scroll, 0.0f, s->inspector_max_scroll);
  const bool scrollable = s->inspector_max_scroll > 0.5f;

  icon_md(s, 15, x, r.y + 9.0f, th->text_secondary);
  label_ui(s, x + 22.0f, r.y + 17.0f, 1, th->text_primary, "Inspector",
           fmaxf(44.0f, r.width - (scrollable ? 88.0f : 42.0f)));
  if (scrollable) {
    ui_button(s, area(r.x + r.width - 50.0f, r.y + 7.0f, 20.0f, 20.0f),
              INSPECTOR_SCROLL, -1, -1, "^", false, s->inspector_scroll <= 0.5f,
              BTN_DEFAULT);
    ui_button(s, area(r.x + r.width - 26.0f, r.y + 7.0f, 20.0f, 20.0f),
              INSPECTOR_SCROLL, 1, -1, "v", false,
              s->inspector_scroll >= s->inspector_max_scroll - 0.5f,
              BTN_DEFAULT);
  }

  const float w = r.width - pad_x * 2.0f - (scrollable ? 6.0f : 0.0f);
  const float lbl_w = w >= 220.0f ? 60.0f : 54.0f;
  float cur_y = content_top + 6.0f - s->inspector_scroll;

  /* Nesne adı + Copy (ikon) + Delete satırı */
  if (insp_fits(cur_y, 26.0f, content_top, content_bottom)) {
    const MtRect field = area(x, cur_y, fmaxf(48.0f, w - 60.0f), 26.0f);
    const bool hover = hot(s, field, RENAME, 0);
    const bool renaming = s->editing && s->edit_field < 0;
    if (renaming)
      focus_framed(s, field, th->radius_control, th->background);
    else
      rounded_framed(s, field, th->radius_control,
                     hover ? th->hover : th->background, th->border);
    icon_sm(s, 22, x + 6.0f, cur_y + 6.0f, th->focus);
    label(s, x + 24.0f, cur_y + 13.0f, 1, th->text_primary,
          renaming ? s->input : n->name, fmaxf(16.0f, field.width - 28.0f));
    const MtRect copy_r = area(x + w - 56.0f, cur_y, 26.0f, 26.0f);
    button(s, copy_r, DUPLICATE_NODE, 0, -1, NULL, false);
    copy_icon(s, copy_r.x + 6.0f, copy_r.y + 6.0f, th->text_primary);
    button(s, area(x + w - 26.0f, cur_y, 26.0f, 26.0f), COMMAND,
           MT_ECMD_DELETE_NODE, 16, NULL, false);
  }
  cur_y += 31.0f;

  /* Parent satırı */
  if (insp_fits(cur_y, 24.0f, content_top, content_bottom)) {
    const int pindex = find_node_index(scene, n->parent_id);
    const char *pname = s->picking_parent ? "Pick in Outliner..."
                        : pindex >= 0     ? scene->nodes[pindex].name
                                          : "Root";
    label_ui(s, x, cur_y + 12.0f, 0, th->text_secondary, "Parent", lbl_w);
    const bool has_parent = n->parent_id != 0;
    const float pw = fmaxf(40.0f, w - lbl_w - (has_parent ? 32.0f : 4.0f));
    const MtRect pbox = area(x + lbl_w + 4.0f, cur_y, pw, 24.0f);
    const bool hover = hot(s, pbox, PARENT_PICK, 0);
    if (s->picking_parent)
      focus_framed(s, pbox, th->radius_control, th->focus_tint);
    else
      rounded_framed(s, pbox, th->radius_control,
                     hover ? th->hover : th->background, th->border);
    label(s, pbox.x + 8.0f, cur_y + 12.0f, s->picking_parent ? 1 : 0,
          s->picking_parent ? th->text_primary
          : has_parent      ? th->text_primary
                            : th->text_muted,
          pname, fmaxf(16.0f, pw - 12.0f));
    if (has_parent)
      button(s, area(x + w - 24.0f, cur_y, 24.0f, 24.0f), PARENT_CLEAR, 0, -1,
             "×", false);
  }
  cur_y += 29.0f;

  /* Z-Order (çizim sırası) satırı */
  if (insp_fits(cur_y, 24.0f, content_top, content_bottom)) {
    const bool compact_z = w < 210.0f;
    const float z_lbl_w = compact_z ? 39.0f : lbl_w;
    const float z_gap = compact_z ? 2.0f : 4.0f;
    const float z_x = x + z_lbl_w + (compact_z ? 2.0f : 4.0f);
    const float z_bw = fmaxf(120.0f, x + w - z_x);
    const float z_avail = z_bw - z_gap * 3.0f;
    const float w0 = floorf(z_avail * 0.31f);
    const float w1 = floorf(z_avail * 0.18f);
    const float w2 = floorf(z_avail * 0.18f);
    const float w3 = z_avail - w0 - w1 - w2;
    const bool can_back = studio_can_reorder_selected(s, STUDIO_ZORDER_BACK);
    const bool can_bwd = studio_can_reorder_selected(s, STUDIO_ZORDER_BACKWARD);
    const bool can_fwd = studio_can_reorder_selected(s, STUDIO_ZORDER_FORWARD);
    const bool can_front = studio_can_reorder_selected(s, STUDIO_ZORDER_FRONT);
    label_ui(s, x, cur_y + 12.0f, 0, th->text_secondary, "Order", z_lbl_w);
    float bx = z_x;
    ui_button(s, area(bx, cur_y, w0, 24.0f), ZORDER_NODE, STUDIO_ZORDER_BACK,
              -1, "Back", false, !can_back, BTN_DEFAULT);
    bx += w0 + z_gap;
    ui_button(s, area(bx, cur_y, w1, 24.0f), ZORDER_NODE,
              STUDIO_ZORDER_BACKWARD, -1, "^", false, !can_bwd, BTN_DEFAULT);
    bx += w1 + z_gap;
    ui_button(s, area(bx, cur_y, w2, 24.0f), ZORDER_NODE, STUDIO_ZORDER_FORWARD,
              -1, "v", false, !can_fwd, BTN_DEFAULT);
    bx += w2 + z_gap;
    ui_button(s, area(bx, cur_y, w3, 24.0f), ZORDER_NODE, STUDIO_ZORDER_FRONT,
              -1, "Front", false, !can_front, BTN_DEFAULT);
  }
  cur_y += 30.0f;

  /* Çoklu seçimde görünür 6 hizalama eylemi (Left/Center/Right,
   * Top/Middle/Bottom) */
  if (show_align) {
    const float ah = 88.0f;
    const MtRect acr = area(x, cur_y, w, ah);
    if (insp_fits(acr.y, acr.height, content_top, content_bottom))
      rounded_framed(s, acr, th->radius_card, th->panel, th->border);
    if (insp_fits(cur_y, 24.0f, content_top, content_bottom)) {
      const MtRect hdr = area(acr.x, acr.y, acr.width, 24.0f);
      rounded_framed(s, hdr, th->radius_control, th->surface, th->border);
      left_accent_bar(s, hdr, th->focus);
      label_ui(s, hdr.x + 10.0f, hdr.y + 12.0f, 1, th->text_primary, "Align",
               48.0f);
      char sel_badge[32];
      SDL_snprintf(sel_badge, sizeof(sel_badge), "%d selected", align_count);
      label_right_ui(s, hdr.x + hdr.width - 6.0f, hdr.y + 12.0f, 0, th->focus,
                     sel_badge, fmaxf(44.0f, hdr.width - 68.0f));
    }
    const float ix = x + 8.0f;
    const float iw = w - 16.0f;
    const float gap = 4.0f;
    const float avail = iw - gap * 2.0f;
    const float r1_y = cur_y + 30.0f;
    if (insp_fits(r1_y, 24.0f, content_top, content_bottom)) {
      const float cw0 = floorf(avail * 0.28f);
      const float cw1 = floorf(avail * 0.39f);
      const float cw2 = avail - cw0 - cw1;
      button(s, area(ix, r1_y, cw0, 24.0f), ALIGN_NODES, 0, -1, "Left", false);
      button(s, area(ix + cw0 + gap, r1_y, cw1, 24.0f), ALIGN_NODES, 4, -1,
             "Center", false);
      button(s, area(ix + cw0 + cw1 + gap * 2.0f, r1_y, cw2, 24.0f),
             ALIGN_NODES, 2, -1, "Right", false);
    }
    const float r2_y = cur_y + 58.0f;
    if (insp_fits(r2_y, 24.0f, content_top, content_bottom)) {
      const float cw0 = floorf(avail * 0.25f);
      const float cw1 = floorf(avail * 0.36f);
      const float cw2 = avail - cw0 - cw1;
      button(s, area(ix, r2_y, cw0, 24.0f), ALIGN_NODES, 1, -1, "Top", false);
      button(s, area(ix + cw0 + gap, r2_y, cw1, 24.0f), ALIGN_NODES, 5, -1,
             "Middle", false);
      button(s, area(ix + cw0 + cw1 + gap * 2.0f, r2_y, cw2, 24.0f),
             ALIGN_NODES, 3, -1, "Bottom", false);
    }
    cur_y += ah + 6.0f;
  }

  /* Kart 0: Transform */
  {
    const bool open = !s->inspector_collapsed[0];
    const float ch = inspector_card_height(s, 0, is_prefab_inst);
    const MtRect cr = area(x, cur_y, w, ch);
    char z_badge[24];
    SDL_snprintf(z_badge, sizeof(z_badge), "Z %zu/%zu", s->app.selected + 1,
                 scene->count);
    if (open && insp_fits(cr.y, cr.height, content_top, content_bottom))
      rounded_framed(s, cr, th->radius_card, th->panel, th->border);
    if (insp_fits(cur_y, 24.0f, content_top, content_bottom))
      inspector_card_header(s, cr, 0, 12, "Transform", z_badge,
                            th->text_secondary, open);
    if (open) {
      static const char *const kNames[3] = {"Position", "Scale", "Rotation"};
      const float vals[5] = {t.translation.x, t.translation.y, t.scale.x,
                             t.scale.y, t.radians * 57.29578f};
      const float ix = x + 8.0f;
      const float iw = w - 16.0f;
      const float val_x = ix + lbl_w + 2.0f;
      const float val_w = fmaxf(80.0f, iw - lbl_w - 2.0f);
      const float half_w = floorf((val_w - 4.0f) * 0.5f);
      for (int row = 0; row < 3; ++row) {
        const float fy = cur_y + 30.0f + (float)row * 29.0f;
        if (!insp_fits(fy, 24.0f, content_top, content_bottom))
          continue;
        label_ui(s, ix, fy + 12.0f, 0, th->text_secondary, kNames[row], lbl_w);
        const int cols = row == 2 ? 1 : 2;
        for (int c = 0; c < cols; ++c) {
          const int fi = row * 2 + c;
          const float fx = c == 0 ? val_x : val_x + half_w + 4.0f;
          const float fw = row == 2 ? val_w
                           : c == 0 ? half_w
                                    : (val_w - half_w - 4.0f);
          const MtRect b = area(fx, fy, fw, 24.0f);
          const bool hover = hot(s, b, PROPERTY, fi);
          const bool active_edit = s->editing && s->edit_field == fi;
          const bool focused = active_edit || s->field == fi;
          const uint32_t axis = fi == 4  ? th->axis_rotation
                                : fi % 2 ? th->axis_y
                                         : th->axis_x;
          if (focused)
            focus_framed(s, b, th->radius_control, th->background);
          else
            rounded_framed(s, b, th->radius_control,
                           hover ? th->hover : th->background, th->border);
          left_accent_bar(s, b, axis);
          label_ui(s, fx + 7.0f, fy + 12.0f, 1, axis,
                   fi == 4 ? "°" : (fi % 2 ? "Y" : "X"), 14.0f);
          char value[40];
          if (active_edit)
            SDL_strlcpy(value, s->input, sizeof(value));
          else
            SDL_snprintf(value, sizeof(value), "%.2f", (double)vals[fi]);
          label_numeric(s, b.x + b.width - 6.0f, fy + 12.0f, 0,
                        th->text_primary, value, fmaxf(20.0f, b.width - 22.0f));
        }
      }
    }
    cur_y += ch + 6.0f;
  }

  /* Kart 1: Sprite */
  {
    const bool open = !s->inspector_collapsed[1];
    const bool missing_asset = !m || m->broken;
    if (missing_asset)
      s->non_color_error_drawn = true;
    const float ch = inspector_card_height(s, 1, is_prefab_inst);
    const MtRect cr = area(x, cur_y, w, ch);
    if (open && insp_fits(cr.y, cr.height, content_top, content_bottom))
      rounded_framed(s, cr, th->radius_card, th->panel,
                     missing_asset ? th->stop : th->border);
    if (insp_fits(cur_y, 24.0f, content_top, content_bottom))
      inspector_card_header(
          s, cr, 1, 13, "Sprite", missing_asset ? "[!]" : NULL,
          missing_asset ? th->stop : th->text_secondary, open);
    if (open) {
      const float by = cur_y + 30.0f;
      if (insp_fits(by, 46.0f, content_top, content_bottom)) {
        const float ix = x + 8.0f;
        const float iw = w - 16.0f;
        rounded_framed(s, area(ix, by, 46.0f, 46.0f), th->radius_control,
                       th->background, missing_asset ? th->stop : th->border);
        thumbnail(s, m, area(ix + 4.0f, by + 4.0f, 38.0f, 38.0f));
        const float info_x = ix + 54.0f;
        const float info_w = fmaxf(40.0f, iw - 54.0f);
        char asset_lbl[MT_SCENE_ASSET_PATH_MAX + 8];
        SDL_snprintf(asset_lbl, sizeof(asset_lbl), "%s%s",
                     missing_asset ? "[!] " : "", n->asset);
        label(s, info_x, by + 10.0f, 0,
              missing_asset ? th->stop : th->text_primary, asset_lbl, info_w);
        if (missing_asset && !s->app.playing) {
          button(s, area(info_x, by + 22.0f, fminf(68.0f, info_w), 24.0f),
                 REBIND_ASSET, 0, -1, "Rebind", false);
        } else {
          const char *hint = info_w >= text_width(s, 0, "Drop PNG to assign")
                                 ? "Drop PNG to assign"
                                 : "Drop PNG here";
          label(s, info_x, by + 32.0f, 0, th->text_muted, hint, info_w);
        }
      }
    }
    cur_y += ch + 6.0f;
  }

  /* Kart 2: Animation */
  {
    const bool open = !s->inspector_collapsed[2];
    const StudioAnimClip *clip =
        studio_anim_bank_find_const(&s->anim_bank, n->id);
    const size_t fcount = clip ? clip->count : s->timeline.count;
    const MtAnimMode amode = clip ? clip->mode : s->timeline.mode;
    char badge[24];
    if (fcount > 0)
      SDL_snprintf(badge, sizeof(badge), "%zu %s", fcount,
                   fcount == 1 ? "frame" : "frames");
    else
      SDL_strlcpy(badge, "None", sizeof(badge));
    const float ch = inspector_card_height(s, 2, is_prefab_inst);
    const MtRect cr = area(x, cur_y, w, ch);
    if (open && insp_fits(cr.y, cr.height, content_top, content_bottom))
      rounded_framed(s, cr, th->radius_card, th->panel, th->border);
    if (insp_fits(cur_y, 24.0f, content_top, content_bottom))
      inspector_card_header(s, cr, 2, 4, "Animation", badge,
                            fcount > 0 ? th->focus : th->text_muted, open);
    if (open) {
      const float ix = x + 8.0f;
      const float iw = w - 16.0f;
      const float r1 = cur_y + 30.0f;
      if (insp_fits(r1, 18.0f, content_top, content_bottom)) {
        const float clip_lbl_w = 28.0f;
        label_ui(s, ix, r1 + 9.0f, 0, th->text_secondary, "Clip", clip_lbl_w);
        char desc[64];
        if (clip && clip->count > 0)
          SDL_snprintf(desc, sizeof(desc), "%zu %s · %s", clip->count,
                       clip->count == 1 ? "frame" : "frames",
                       amode == MT_ANIM_LOOP ? "Loop" : "Once");
        else if (s->timeline.count > 0)
          SDL_snprintf(desc, sizeof(desc), "Timeline · %zu %s",
                       s->timeline.count,
                       s->timeline.count == 1 ? "frame" : "frames");
        else
          SDL_strlcpy(desc, "No clip bound", sizeof(desc));
        label_right_ui(s, ix + iw, r1 + 9.0f, 0,
                       fcount > 0 ? th->text_primary : th->text_muted, desc,
                       fmaxf(40.0f, iw - clip_lbl_w - 2.0f));
      }
      const float r2 = r1 + 23.0f;
      if (insp_fits(r2, 24.0f, content_top, content_bottom)) {
        const float b1 = floorf((iw - 8.0f) * 0.33f);
        const float b2 = floorf((iw - 8.0f) * 0.38f);
        const float b3 = iw - 8.0f - b1 - b2;
        const bool can_prev = !s->app.playing && fcount > 0;
        ui_button(s, area(ix, r2, b1, 24.0f), ANIM_PLAY, 1, -1,
                  s->anim_playing ? "Stop" : "Play", s->anim_playing, !can_prev,
                  s->anim_playing ? BTN_STOP : BTN_PLAY);
        ui_button(s, area(ix + b1 + 4.0f, r2, b2, 24.0f), ANIM_MODE, 1, -1,
                  amode == MT_ANIM_LOOP ? "Loop" : "Once",
                  amode == MT_ANIM_LOOP, s->app.playing, BTN_DEFAULT);
        button(s, area(ix + b1 + b2 + 8.0f, r2, b3, 24.0f), INSPECTOR_ANIM_EDIT,
               0, -1, "Edit",
               s->filter == 4 && !s->hide_bottom && !s->show_log);
      }
    }
    cur_y += ch + 6.0f;
  }

  /* Kart 3: Rules (+ Prefab araçları) */
  {
    const bool open = !s->inspector_collapsed[3];
    const size_t total = (size_t)s->studio_rule_count + s->app.rule_count;
    char badge[24];
    SDL_snprintf(badge, sizeof(badge), "%zu", total);
    const float ch = inspector_card_height(s, 3, is_prefab_inst);
    const MtRect cr = area(x, cur_y, w, ch);
    if (open && insp_fits(cr.y, cr.height, content_top, content_bottom))
      rounded_framed(s, cr, th->radius_card, th->panel, th->border);
    if (insp_fits(cur_y, 24.0f, content_top, content_bottom))
      inspector_card_header(s, cr, 3, 19, "Rules", badge,
                            total > 0 ? th->focus : th->text_muted, open);
    if (open) {
      const float ix = x + 8.0f;
      const float iw = w - 16.0f;
      float ry = cur_y + 30.0f;
      if (s->app.playing) {
        if (insp_fits(ry, 18.0f, content_top, content_bottom)) {
          label_ui(s, ix, ry + 9.0f, 0, th->text_secondary, "Score", lbl_w);
          char score_s[32];
          SDL_snprintf(score_s, sizeof(score_s), "%lld",
                       (long long)s->app.preview_score);
          label_numeric(s, ix + iw, ry + 9.0f, 1, th->pause, score_s,
                        fmaxf(40.0f, iw - lbl_w - 4.0f));
        }
      } else {
        if (insp_fits(ry, 18.0f, content_top, content_bottom)) {
          char proj_s[24];
          SDL_snprintf(proj_s, sizeof(proj_s), "%d", s->studio_rule_count);
          label_ui(s, ix, ry + 9.0f, 0, th->text_secondary, "Project", lbl_w);
          label_numeric(s, ix + iw, ry + 9.0f, 0, th->text_primary, proj_s,
                        fmaxf(40.0f, iw - lbl_w - 4.0f));
        }
        ry += 20.0f;
        if (insp_fits(ry, 18.0f, content_top, content_bottom)) {
          char built_s[24];
          SDL_snprintf(built_s, sizeof(built_s), "%zu", s->app.rule_count);
          label_ui(s, ix, ry + 9.0f, 0, th->text_secondary, "Built-in", lbl_w);
          label_numeric(s, ix + iw, ry + 9.0f, 0, th->text_primary, built_s,
                        fmaxf(40.0f, iw - lbl_w - 4.0f));
        }
        ry += 22.0f;
        if (insp_fits(ry, 24.0f, content_top, content_bottom))
          button(s, area(ix, ry, iw, 24.0f), COMMAND, MT_ECMD_ADD_RULE, 0,
                 "Add Score Rule", false);
        ry += 29.0f;
        if (s->has_project) {
          if (insp_fits(ry, 24.0f, content_top, content_bottom)) {
            const float p1 = floorf((iw - 8.0f) * 0.33f);
            const float p2 = floorf((iw - 8.0f) * 0.41f);
            const float p3 = iw - 8.0f - p1 - p2;
            button(s, area(ix, ry, p1, 24.0f), PREFAB_SAVE, 0, -1, "Prefab",
                   false);
            button(s, area(ix + p1 + 4.0f, ry, p2, 24.0f), PREFAB_PLACE, 0, -1,
                   "+ Prefab", false);
            button(s, area(ix + p1 + p2 + 8.0f, ry, p3, 24.0f), PREFAB_SYNC, 0,
                   -1, "Sync", false);
          }
          ry += 29.0f;
          if (is_prefab_inst &&
              insp_fits(ry, 24.0f, content_top, content_bottom)) {
            const float lw = floorf((iw - 4.0f) * 0.63f);
            button(s, area(ix, ry, lw, 24.0f), PREFAB_RESET, 0, -1,
                   "Reset Prefab", false);
            button(s, area(ix + lw + 4.0f, ry, iw - lw - 4.0f, 24.0f),
                   PREFAB_DETACH, 0, -1, "Detach", false);
          }
        }
      }
    }
  }

  if (scrollable) {
    const float track_h = fmaxf(20.0f, body_h - 8.0f);
    const float thumb_h = fmaxf(22.0f, track_h * (body_h / total_h));
    const float ratio = s->inspector_max_scroll > 0.0f
                            ? (s->inspector_scroll / s->inspector_max_scroll)
                            : 0.0f;
    const float thumb_y = content_top + 4.0f + (track_h - thumb_h) * ratio;
    box(s, area(r.x + r.width - 5.0f, content_top + 4.0f, 3.0f, track_h),
        th->background);
    box(s, area(r.x + r.width - 5.0f, thumb_y, 3.0f, thumb_h), th->border);
  }
}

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
  const MtRect r = area(f->x, f->y, bw, f->row_h);
  f->x += bw + f->gap_x;
  return r;
}

static void rule_browser(Studio *s, float rx, float ry, float rw, float rh) {
  const StudioTheme *th = studio_theme_current();
  FlowRow flow = {.left = rx + 8.0f,
                  .right = rx + rw - 8.0f,
                  .x = rx + 8.0f,
                  .y = ry + 6.0f,
                  .row_h = 22.0f,
                  .gap_x = 4.0f,
                  .gap_y = 4.0f};
  button(s, flow_next(&flow, 62.0f), RULE_ADD_MOVE, 0, -1, "+ Move", false);
  button(s, flow_next(&flow, 88.0f), RULE_ADD_COLLIDE_AUDIO, 0, -1,
         "+ Hit Audio", false);
  button(s, flow_next(&flow, 86.0f), RULE_ADD_COLLIDE_SCORE, 0, -1,
         "+ Hit Score", false);
  button(s, flow_next(&flow, 74.0f), RULE_ADD_TIMER_SCENE, 0, -1, "+ Restart",
         false);
  button(s, flow_next(&flow, 48.0f), RULE_CLEAR, 0, -1, "Clear", false);
  if (!s->app.playing)
    button(s, flow_next(&flow, 50.0f), RULE_UNDO, 0, -1, "Undo", false);
  button(s, flow_next(&flow, 52.0f), RULE_TRACE_TOGGLE, 0, -1, "Trace",
         s->rule_trace_enabled);

  const float list_top = flow.y + flow.row_h + 6.0f;
  const float list_h = fmaxf(22.0f, ry + rh - list_top - 4.0f);
  const int visible = SDL_max(1, (int)(list_h / 22.0f));
  const int count = s->studio_rule_count;
  s->offset = SDL_clamp(s->offset, 0, SDL_max(count - visible, 0));
  if (!count) {
    label(s, rx + 12.0f, list_top + 16.0f, 0, th->text_muted,
          "Select an object and add a rule.", fmaxf(80.0f, rw - 24.0f));
    return;
  }
  if (count > visible) {
    const float head_y = ry - 26.0f;
    button(s, area(rx + rw - 66.0f, head_y, 26.0f, 22.0f), BROWSER_PREV, 0, -1,
           "<", false);
    button(s, area(rx + rw - 36.0f, head_y, 26.0f, 22.0f), BROWSER_NEXT, 0, -1,
           ">", false);
  }
  static const char *const kTrigs[3] = {"Input", "Collide", "Timer"};
  static const char *const kActs[4] = {"Move", "Audio", "Scene", "+10 Score"};
  for (int j = 0; j < visible && j + s->offset < count; ++j) {
    const int i = j + s->offset;
    const StudioRule *r = &s->studio_rules[i];
    const char *trigger = r->trigger >= 0 && r->trigger <= SR_TRIG_TIMER
                              ? kTrigs[r->trigger]
                              : "Invalid";
    const char *action = r->effect >= 0 && r->effect <= SR_ACT_ADD_SCORE
                             ? kActs[r->effect]
                             : "Invalid";
    char num[12], detail[320], value[40] = "";
    SDL_snprintf(num, sizeof(num), "%d", i + 1);
    const MtEditorScene *sc =
        s->app.playing ? &s->app.preview.runtime : &s->app.scene;
    const bool bad_src =
        (r->trigger == SR_TRIG_INPUT || r->trigger == SR_TRIG_COLLIDE) &&
        find_node_index(sc, r->source_id) < 0;
    const bool bad_dst =
        r->trigger == SR_TRIG_COLLIDE && find_node_index(sc, r->target_id) < 0;
    Media *wav =
        r->effect == SR_ACT_PLAY_AUDIO ? studio_find(s, r->payload) : NULL;
    const bool bad_wav =
        r->effect == SR_ACT_PLAY_AUDIO && (!wav || !wav->audio || wav->broken);
    const bool row_err = bad_src || bad_dst || bad_wav || r->trigger < 0 ||
                         r->trigger > SR_TRIG_TIMER || r->effect < 0 ||
                         r->effect > SR_ACT_ADD_SCORE;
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
    const MtRect row_r = area(rx + 8.0f, row_y, rw - 16.0f, 20.0f);
    rounded_framed(s, row_r, th->radius_control,
                   row_err ? th->stop_tint : th->surface,
                   row_err ? th->stop : th->border);
    left_accent_bar(s, row_r, row_err ? th->stop : th->focus);

    float right_edge = row_r.x + row_r.width - 4.0f;
    if (editable) {
      right_edge -= 20.0f;
      button(s, area(right_edge, row_y, 20.0f, 20.0f), RULE_DELETE, i, -1, "×",
             false);
      right_edge -= 3.0f;
      if (i + 1 < s->studio_rule_count) {
        right_edge -= 20.0f;
        button(s, area(right_edge, row_y, 20.0f, 20.0f), RULE_MOVE_DOWN, i, -1,
               "v", false);
        right_edge -= 3.0f;
      }
      if (i > 0) {
        right_edge -= 20.0f;
        button(s, area(right_edge, row_y, 20.0f, 20.0f), RULE_MOVE_UP, i, -1,
               "^", false);
        right_edge -= 3.0f;
      }
    }
    if (value[0]) {
      if (editable && has_step) {
        right_edge -= 24.0f;
        button(s, area(right_edge, row_y, 24.0f, 20.0f), RULE_INCREASE, i, -1,
               "+", false);
        right_edge -= 4.0f;
      }
      const float val_w = 56.0f;
      label_numeric(s, right_edge, mid, 0, th->text_primary, value, val_w);
      right_edge -= val_w + 4.0f;
      if (editable && has_step) {
        right_edge -= 24.0f;
        button(s, area(right_edge, row_y, 24.0f, 20.0f), RULE_DECREASE, i, -1,
               "-", false);
        right_edge -= 4.0f;
      }
      if (editable && has_scene) {
        right_edge -= 54.0f;
        button(s, area(right_edge, row_y, 54.0f, 20.0f), RULE_NEXT_SCENE, i, -1,
               "Scene", false);
        right_edge -= 4.0f;
      } else if (editable && has_source) {
        right_edge -= 56.0f;
        button(s, area(right_edge, row_y, 56.0f, 20.0f), RULE_NEXT_SOURCE, i,
               -1, "Source", false);
        right_edge -= 4.0f;
      }
    } else if (editable && has_target) {
      if (has_audio) {
        right_edge -= 52.0f;
        button(s, area(right_edge, row_y, 52.0f, 20.0f), RULE_NEXT_AUDIO, i, -1,
               "Audio", false);
        right_edge -= 3.0f;
      }
      right_edge -= 54.0f;
      button(s, area(right_edge, row_y, 54.0f, 20.0f), RULE_NEXT_TARGET, i, -1,
             "Target", false);
      right_edge -= 3.0f;
      right_edge -= 56.0f;
      button(s, area(right_edge, row_y, 56.0f, 20.0f), RULE_NEXT_SOURCE, i, -1,
             "Source", false);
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
    label_numeric(s, num_right, mid, 0, th->text_secondary, num, 18.0f);
    label_ui(s, trig_x, mid, 1, th->text_primary, trigger, trig_w);
    label_ui(s, act_x, mid, 0, th->text_secondary, action, act_w);
    label(s, detail_x, mid, 0, row_err ? th->stop : th->text_primary, detail,
          detail_w);
  }
}

/** Alt panel üstündeki gerçek iki sekme (Content Drawer | Console) şeridi. */
static float bottom_panel_header(Studio *s, float y, float w) {
  const StudioTheme *th = studio_theme_current();
  const float hh = 30.0f;
  box(s, area(0.0f, y, w, hh), th->surface);
  box(s, area(0.0f, y, w, 1.0f), th->separator);
  box(s, area(0.0f, y + hh - 1.0f, w, 1.0f), th->separator);

  const bool console_active = s->show_log;
  ui_button(s, area(8.0f, y + 4.0f, 136.0f, 22.0f), BOTTOM_TAB, 0, 6,
            "Content Drawer", !console_active, false, BTN_TAB);
  ui_button(s, area(148.0f, y + 4.0f, 90.0f, 22.0f), BOTTOM_TAB, 1, 15,
            "Console", console_active, false, BTN_TAB);
  float next_x = 242.0f;
  if (!console_active && s->diag_count > 0 && w >= 420.0f) {
    char dtxt[32];
    SDL_snprintf(dtxt, sizeof(dtxt), "Diagnostics %d", s->diag_count);
    const float dw = fmaxf(98.0f, text_width(s, 1, dtxt) + 14.0f);
    const MtRect dr = area(next_x, y + 4.0f, dw, 22.0f);
    const bool hov = hot(s, dr, FILTER, 3);
    rounded_framed(s, dr, th->radius_control, hov ? th->hover : th->stop_tint,
                   th->stop);
    left_accent_bar(s, dr, th->stop);
    label_ui(s, dr.x + 8.0f, dr.y + 11.0f, 1, th->text_primary, dtxt,
             dr.width - 12.0f);
    next_x += dw + 6.0f;
  }
  box(s, area(next_x, y + 6.0f, 1.0f, 18.0f), th->separator);
  return next_x + 6.0f;
}

static bool folder_is_visible_in_tree(const Studio *s, int idx) {
  int p = s->folders[idx].parent;
  while (p >= 0 && p < s->folder_count) {
    if (s->folders[p].collapsed)
      return false;
    p = s->folders[p].parent;
  }
  return true;
}

/** Content Drawer sol sütunu: 6 kategori + gerçek klasör ağacı. */
static void drawer_sidebar(Studio *s, float y, float sh, float nav_w) {
  const StudioTheme *th = studio_theme_current();
  const float top = y + 30.0f;
  const float body_h = fmaxf(40.0f, sh - 30.0f);
  box(s, area(0.0f, top, nav_w, body_h), th->panel);
  box(s, area(nav_w, top, 1.0f, body_h), th->separator);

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
    const MtRect r = area(cx, cy, cell_w, cell_h);
    const bool active = !s->show_log && s->filter == kCatIds[c];
    const bool hov = hot(s, r, FILTER, kCatIds[c]);
    const uint32_t bg = active ? (hov ? th->focus_hover : th->focus_tint)
                        : hov  ? th->hover
                               : th->surface;
    const uint32_t edge = active ? th->focus : th->border;
    rounded_framed(s, r, th->radius_control, bg, edge);
    if (active)
      left_accent_bar(s, r, th->focus);
    const float tw = text_width(s, cat_font, kCatNames[c]);
    const float lx = fmaxf(r.x + (active ? 6.0f : 3.0f),
                           floorf(r.x + (r.width - tw) * 0.5f));
    label_ui(s, lx, r.y + r.height * 0.5f, cat_font,
             active || hov ? th->text_primary : th->text_secondary,
             kCatNames[c], fmaxf(0.0f, r.x + r.width - lx - 2.0f));
  }

  const float sep_y = top + 67.0f;
  box(s, area(6.0f, sep_y, nav_w - 12.0f, 1.0f), th->separator);

  const float hdr_y = sep_y + 3.0f;
  label_ui(s, 8.0f, hdr_y + 7.5f, 0, th->text_muted, "Folders", 56.0f);

  int vis_ids[STUDIO_FOLDERS_MAX + 1];
  int vis_n = 0;
  vis_ids[vis_n++] = -1; /* All Folders */
  for (int i = 0; i < s->folder_count; ++i)
    if (folder_is_visible_in_tree(s, i))
      vis_ids[vis_n++] = i;

  const float tree_top = hdr_y + 16.0f;
  const float row_h = body_h >= 170.0f ? 20.0f : 18.0f;
  const float tree_h = fmaxf(row_h, (top + body_h) - tree_top - 2.0f);
  const int max_rows = SDL_max(1, (int)(tree_h / row_h));
  const int max_scroll = SDL_max(0, vis_n - max_rows);
  s->folder_scroll = SDL_clamp(s->folder_scroll, 0, max_scroll);

  if (max_scroll > 0) {
    ui_button(s, area(nav_w - 40.0f, hdr_y, 16.0f, 15.0f), FOLDER_SCROLL, -1,
              -1, "^", false, s->folder_scroll <= 0, BTN_DEFAULT);
    ui_button(s, area(nav_w - 22.0f, hdr_y, 16.0f, 15.0f), FOLDER_SCROLL, 1, -1,
              "v", false, s->folder_scroll >= max_scroll, BTN_DEFAULT);
  }

  const bool asset_mode = !s->show_log && s->filter < 3;
  for (int r = 0; r < max_rows && r + s->folder_scroll < vis_n; ++r) {
    const int fid = vis_ids[r + s->folder_scroll];
    const float ry = tree_top + (float)r * row_h;
    const MtRect item = area(6.0f, ry, nav_w - 12.0f, row_h - 1.0f);
    const bool selected =
        asset_mode &&
        (fid < 0 ? s->asset_folder[0] == '\0'
                 : SDL_strcmp(s->asset_folder, s->folders[fid].path) == 0);
    if (fid < 0) {
      const bool hov = hot(s, item, FOLDER_SELECT, fid);
      if (selected) {
        rounded_framed(s, item, th->radius_control,
                       hov ? th->focus_hover : th->focus_tint, th->focus);
        left_accent_bar(s, item, th->focus);
      } else if (hov) {
        rounded_box_alpha(s, item, th->radius_control, th->hover, 1.0f);
      }
      label_ui(s, item.x + 8.0f, item.y + item.height * 0.5f, selected ? 1 : 0,
               selected ? th->text_primary : th->text_secondary, "All Folders",
               item.width - 12.0f);
    } else {
      const StudioFolder *f = &s->folders[fid];
      const float indent = (float)SDL_min(f->depth, 3) * 12.0f;
      float tx = item.x + 6.0f + indent;
      MtRect tog = area(0.0f, 0.0f, 0.0f, 0.0f);
      MtRect sel_r = item;
      if (f->has_children) {
        tog = area(tx - 1.0f, item.y, 13.0f, item.height);
        sel_r = area(tog.x + tog.width, item.y,
                     fmaxf(12.0f, item.x + item.width - (tog.x + tog.width)),
                     item.height);
      }
      const bool hov = hot(s, sel_r, FOLDER_SELECT, fid);
      const bool thov =
          f->has_children ? hot(s, tog, FOLDER_TOGGLE, fid) : false;
      if (selected) {
        rounded_framed(s, item, th->radius_control,
                       hov ? th->focus_hover : th->focus_tint, th->focus);
        left_accent_bar(s, item, th->focus);
      } else if (hov || thov) {
        rounded_box_alpha(s, item, th->radius_control, th->hover, 1.0f);
      }
      if (f->depth > 0) {
        const float gx = item.x + 8.0f + (float)(f->depth - 1) * 12.0f;
        box(s, area(gx, item.y, 1.0f, item.height), th->separator);
        box(s, area(gx, item.y + item.height * 0.5f, 8.0f, 1.0f),
            selected ? th->focus : th->separator);
      }
      if (f->has_children) {
        chevron_icon(s, tog.x + 2.0f, tog.y + 3.0f, !f->collapsed,
                     thov || selected ? th->text_primary : th->text_secondary);
        tx += 13.0f;
      } else {
        tx += 6.0f;
      }
      label(s, tx, item.y + item.height * 0.5f, selected ? 1 : 0,
            selected ? th->text_primary : th->text_secondary, f->name,
            fmaxf(20.0f, item.x + item.width - tx - 4.0f));
    }
  }
}

static void anim_browser(Studio *s, float rx, float ry, float rw, float rh) {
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
  button(s, flow_next(&flow, 66.0f), ANIM_ADD, 0, -1, "+ Frame", false);
  button(s, flow_next(&flow, 24.0f), ANIM_MOVE_LEFT, 0, -1, "<", false);
  button(s, flow_next(&flow, 24.0f), ANIM_MOVE_RIGHT, 0, -1, ">", false);
  button(s, flow_next(&flow, 42.0f), ANIM_DEC_MS, 0, -1, "- ms", false);
  button(s, flow_next(&flow, 44.0f), ANIM_INC_MS, 0, -1, "+ ms", false);
  button(s, flow_next(&flow, 48.0f), ANIM_MODE, 0, -1,
         mode == MT_ANIM_LOOP ? "Loop" : "Once", mode == MT_ANIM_LOOP);
  ui_button(s, flow_next(&flow, 46.0f), ANIM_PLAY, 0, -1,
            s->anim_playing ? "Stop" : "Play", s->anim_playing, false,
            s->anim_playing ? BTN_STOP : BTN_PLAY);
  if (!s->app.playing && frame_count > 0)
    button(s, flow_next(&flow, 54.0f), ANIM_DELETE, 0, -1, "Delete", false);

  if (!s->app.playing) {
    if (!wide) {
      flow.x = flow.left;
      flow.y += flow.row_h + flow.gap_y;
    }
    button(s, flow_next(&flow, 54.0f), ANIM_ADD_PNG, 0, -1, "+ PNG", false);
    button(s, flow_next(&flow, 76.0f), ANIM_BIND_PNG, 0, -1, "Bind PNG", false);
    button(s, flow_next(&flow, 76.0f), ANIM_NEXT_PNG, 0, -1, "Next PNG", false);
    if (wide) {
      flow.x = flow.left;
      flow.y += flow.row_h + flow.gap_y;
    }
    button(s, flow_next(&flow, 58.0f), ANIM_ADD_ATLAS, 0, -1, "+ Atlas", false);
    button(s, flow_next(&flow, 82.0f), ANIM_BIND_ATLAS, 0, -1, "Bind Atlas",
           false);
    button(s, flow_next(&flow, 82.0f), ANIM_NEXT_ATLAS, 0, -1, "Next Atlas",
           false);
    button(s, flow_next(&flow, 88.0f), ANIM_NEXT_ATLAS_FRAME, 0, -1,
           "Next Frame", false);
    button(s, flow_next(&flow, 60.0f), ANIM_RELOAD_ATLAS, 0, -1, "Reload",
           false);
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
    rounded_framed(s, area(info_x, info_y - 8.0f, 18.0f, 16.0f), 3.0f,
                   th->background, th->border);
    thumbnail_tex(s, af->texture, af->aspect,
                  area(info_x + 1.0f, info_y - 7.0f, 16.0f, 14.0f));
    char atlas_info[192];
    SDL_snprintf(atlas_info, sizeof(atlas_info), "Atlas: %s#%s (%dx%d · %d,%d)",
                 at->name, af->id, af->w, af->h, af->x, af->y);
    label(s, info_x + 22.0f, info_y, 0, th->text_primary, atlas_info,
          fmaxf(36.0f, info_w - 22.0f));
  } else if (!s->app.playing && broken_atlas >= 0) {
    s->non_color_error_drawn = true;
    char err_info[192];
    SDL_snprintf(err_info, sizeof(err_info), "[!] Broken atlas: %s",
                 s->atlases[broken_atlas].name);
    label(s, info_x, info_y, 0, th->stop, err_info, info_w);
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
    label(s, info_x, info_y, 0,
          sel_node ? th->text_primary : th->text_secondary, obj_info, info_w);
  }

  const float cards_top = fmaxf(flow.y + flow.row_h, info_y + 9.0f) + 4.0f;
  const float cards_avail_h = (ry + rh) - cards_top - 4.0f;
  if (!frame_count) {
    const char *empty_msg =
        clip       ? "Clip is empty. Click + PNG or + Atlas to add frames."
        : sel_node ? "Click + PNG, + Atlas, or + Frame to add frames."
                   : "Click + Frame to add a timeline frame.";
    label(s, rx + 10.0f, cards_top + fminf(24.0f, cards_avail_h * 0.5f), 0,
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
    ui_button(s, area(rx + rw - 62.0f, head_y, 26.0f, 22.0f), ANIM_SCROLL, -1,
              -1, "<", false, s->anim_scroll <= 0, BTN_DEFAULT);
    ui_button(s, area(rx + rw - 32.0f, head_y, 26.0f, 22.0f), ANIM_SCROLL, 1,
              -1, ">", false, s->anim_scroll >= max_anim_scroll, BTN_DEFAULT);
  }
  const float thumb_h = card_h >= 64.0f ? 30.0f : 24.0f;
  const float title_dy = card_h >= 64.0f ? 42.0f : 36.0f;
  const float dur_dy = card_h >= 64.0f ? 56.0f : 49.0f;

  for (int slot = 0;
       slot < cols && (size_t)(s->anim_scroll + slot) < frame_count; ++slot) {
    const size_t j = (size_t)(s->anim_scroll + slot);
    const MtAnimFrame f = clip ? clip->frames[j] : s->timeline.frames[j];
    const MtRect card = area(rx + 8.0f + (float)slot * (card_w + card_gap),
                             cards_top, card_w, card_h);
    const bool hover = hot(s, card, ANIM_SELECT, (int)j);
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
        rounded_framed(s, card, th->radius_card,
                       active  ? th->play_tint
                       : sel   ? th->focus_tint
                       : hover ? th->hover
                               : th->surface,
                       miss     ? th->stop
                       : active ? th->play
                       : sel    ? th->focus
                                : th->border);
        if (sel || active)
          left_accent_bar(s, card, active ? th->play : th->focus);
        rounded_framed(
            s, area(card.x + 5.0f, card.y + 4.0f, card_w - 10.0f, thumb_h),
            th->radius_control, th->background, miss ? th->stop : th->border);
        if (af)
          thumbnail_tex(s, af->texture, af->aspect,
                        area(card.x + 7.0f, card.y + 6.0f, card_w - 14.0f,
                             thumb_h - 4.0f));
        else
          icon_sm(s, 13, card.x + (card_w - th->icon_sm) * 0.5f,
                  card.y + 4.0f + (thumb_h - th->icon_sm) * 0.5f, th->stop);
        label(s, card.x + 6.0f, card.y + title_dy, 1,
              miss ? th->stop : th->text_primary, miss ? "[!] Missing" : af->id,
              card_w - 12.0f);
        label_numeric(s, card.x + card.width - 6.0f, card.y + dur_dy, 0,
                      active ? th->text_primary : th->text_secondary, t2,
                      card_w - 12.0f);
      } else {
        Media *fm = src->kind == STUDIO_ANIM_SRC_PNG_PATH
                        ? studio_find(s, src->data.png.path)
                        : NULL;
        const bool miss = src->kind == STUDIO_ANIM_SRC_PNG_PATH &&
                          (!fm || fm->broken || fm->audio || !fm->texture.id);
        if (miss)
          s->non_color_error_drawn = true;
        rounded_framed(s, card, th->radius_card,
                       active  ? th->play_tint
                       : sel   ? th->focus_tint
                       : hover ? th->hover
                               : th->surface,
                       miss     ? th->stop
                       : active ? th->play
                       : sel    ? th->focus
                                : th->border);
        if (sel || active)
          left_accent_bar(s, card, active ? th->play : th->focus);
        rounded_framed(
            s, area(card.x + 5.0f, card.y + 4.0f, card_w - 10.0f, thumb_h),
            th->radius_control, th->background, miss ? th->stop : th->border);
        thumbnail(
            s, fm,
            area(card.x + 7.0f, card.y + 6.0f, card_w - 14.0f, thumb_h - 4.0f));
        label(s, card.x + 6.0f, card.y + title_dy, 1,
              miss ? th->stop : th->text_primary,
              miss ? "[!] Missing" : (fm ? fm->name : "Frame"), card_w - 12.0f);
        label_numeric(s, card.x + card.width - 6.0f, card.y + dur_dy, 0,
                      active ? th->text_primary : th->text_secondary, t2,
                      card_w - 12.0f);
      }
    } else {
      rounded_framed(s, card, th->radius_card,
                     active  ? th->play_tint
                     : sel   ? th->focus_tint
                     : hover ? th->hover
                             : th->surface,
                     active ? th->play
                     : sel  ? th->focus
                            : th->border);
      if (sel || active)
        left_accent_bar(s, card, active ? th->play : th->focus);
      char t1[24];
      SDL_snprintf(t1, sizeof(t1), "Frame %u", f.frame_index);
      label(s, card.x + 8.0f, card.y + card_h * 0.36f, 1, th->text_primary, t1,
            card_w - 14.0f);
      label_numeric(s, card.x + card.width - 8.0f, card.y + card_h * 0.72f, 0,
                    active ? th->text_primary : th->text_secondary, t2,
                    card_w - 14.0f);
    }
  }
}

static void browser(Studio *s) {
  const StudioTheme *th = studio_theme_current();
  s->browser_hint_visible = false;
  s->browser_hint_rect = area(0, 0, 0, 0);
  float sh = s->layout.statusbar.y -
             (s->layout.viewport.y + s->layout.viewport.height);
  if (sh < (float)STUDIO_BOTTOM_MIN_H - 1.0f)
    sh = 172.0f;
  const float w = s->swap_sides ? s->layout.hierarchy.x : s->layout.inspector.x;
  const float y = s->layout.statusbar.y - sh;
  box(s, area(0.0f, y, w, sh), th->panel);

  const float hdr_right_x = bottom_panel_header(s, y, w);
  const float nav_w = studio_drawer_nav_width(w);
  drawer_sidebar(s, y, sh, nav_w);

  const float rx = nav_w + 1.0f;
  const float ry = y + 30.0f;
  const float rw = fmaxf(120.0f, w - rx);
  const float rh = fmaxf(40.0f, sh - 30.0f);

  if (s->filter == 6) {
    rule_browser(s, rx, ry, rw, rh);
    return;
  }
  if (s->filter == 5) {
    static const char *const kAlignH[3] = {"Left", "Center", "Right"};
    static const char *const kAlignV[3] = {"Top", "Middle", "Bottom"};
    char t1[48], t2[48], t3[48], t4[48];
    SDL_snprintf(t1, sizeof(t1), "Life: %u ms", s->fx.particle_life_ms);
    SDL_snprintf(t2, sizeof(t2), "Audio: %d%%",
                 (int)roundf(s->fx.audio_volume * 100.0f));
    SDL_snprintf(t3, sizeof(t3), "HUD H: %s", kAlignH[s->fx.hud_h]);
    SDL_snprintf(t4, sizeof(t4), "HUD V: %s", kAlignV[s->fx.hud_v]);
    const float fx = rx + 12.0f;
    label(s, fx, ry + 24.0f, 0, th->text_primary, t1, 130.0f);
    button(s, area(fx + 136.0f, ry + 12.0f, 34.0f, 24.0f), FX_LIFE_DEC, 0, -1,
           "-", false);
    button(s, area(fx + 174.0f, ry + 12.0f, 34.0f, 24.0f), FX_LIFE_INC, 0, -1,
           "+", false);
    button(s, area(fx + 216.0f, ry + 12.0f, 68.0f, 24.0f), FX_BURST, 0, -1,
           "Burst", false);
    label(s, fx, ry + 58.0f, 0, th->text_primary, t2, 130.0f);
    button(s, area(fx + 136.0f, ry + 46.0f, 34.0f, 24.0f), FX_VOL_DEC, 0, -1,
           "-", false);
    button(s, area(fx + 174.0f, ry + 46.0f, 34.0f, 24.0f), FX_VOL_INC, 0, -1,
           "+", false);
    const float hud_w = rw >= 390.0f ? 136.0f : 118.0f;
    const float hud_gap = rw >= 390.0f ? 8.0f : 6.0f;
    const float rst_w = rw >= 390.0f ? 72.0f : 64.0f;
    button(s, area(fx, ry + 84.0f, hud_w, 26.0f), FX_HUD_H, 0, -1, t3, false);
    button(s, area(fx + hud_w + hud_gap, ry + 84.0f, hud_w, 26.0f), FX_HUD_V, 0,
           -1, t4, false);
    if (!s->app.playing)
      button(s, area(fx + (hud_w + hud_gap) * 2.0f, ry + 84.0f, rst_w, 26.0f),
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
    ui_button(s, area(right_lim, y + 4.0f, 26.0f, 22.0f), BROWSER_NEXT, 0, -1,
              ">", false, start_row >= max_row, BTN_DEFAULT);
    right_lim -= 30.0f;
    ui_button(s, area(right_lim, y + 4.0f, 26.0f, 22.0f), BROWSER_PREV, 0, -1,
              "<", false, start_row <= 0, BTN_DEFAULT);
    right_lim -= 8.0f;
  }

  const float search_x = fmaxf(hdr_right_x + 4.0f, rx + 8.0f);
  const float avail_hdr = fmaxf(0.0f, right_lim - search_x);
  const float search_w = avail_hdr >= 340.0f   ? 196.0f
                         : avail_hdr >= 250.0f ? 156.0f
                                               : fminf(140.0f, avail_hdr);
  if (search_w >= 88.0f) {
    const float sw = has_af ? search_w - 24.0f : search_w;
    const MtRect sb = area(search_x, y + 4.0f, sw, 22.0f);
    const bool shover = hot(s, sb, ASSET_SEARCH, 0);
    if (s->searching_assets)
      focus_framed(s, sb, th->radius_control, th->background);
    else
      rounded_framed(s, sb, th->radius_control,
                     shover ? th->hover : th->background, th->border);
    label(s, sb.x + 8.0f, sb.y + 11.0f, 0,
          has_af ? th->text_primary : th->text_muted,
          has_af ? s->asset_filter : "Search assets...", sb.width - 12.0f);
    if (has_af)
      button(s, area(search_x + sw + 2.0f, y + 4.0f, 22.0f, 22.0f),
             ASSET_SEARCH_CLEAR, 0, -1, "×", false);
  }

  const float hint_x = search_x + search_w + 10.0f;
  const float hint_avail = right_lim - hint_x;
  if (hint_avail >= 112.0f) {
    const char *hint =
        hint_avail >= 196.0f ? "Drop PNG or WAV files here" : "Drop PNG / WAV";
    label_ui(s, hint_x, y + 15.0f, 0, th->text_muted, hint, hint_avail);
    s->browser_hint_rect = area(hint_x, y + 7.0f, hint_avail, 16.0f);
    s->browser_hint_visible = true;
  }

  const float grid_w = rw - pad * 2.0f - (eff_rows > vis_rows ? 8.0f : 0.0f);
  const float card_w = floorf((grid_w - (float)(cols - 1) * gap) / (float)cols);
  const float grid_top = ry + 8.0f;

  if (!count) {
    label(s, rx + 14.0f, grid_top + 28.0f, 0, th->text_muted,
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
      const MtRect b = area(cx, cy, card_w, card_h);
      const bool hover = hot(s, b, ASSET, i);
      const bool selected =
          s->app.selected < s->app.scene.count &&
          SDL_strcmp(s->app.scene.nodes[s->app.selected].asset, m->path) == 0;
      const bool png_picked = !m->audio && !m->broken && s->selected_asset == i;
      rounded_framed(s, b, th->radius_card,
                     selected ? (hover ? th->focus_hover : th->focus_tint)
                     : hover  ? th->hover
                              : th->surface,
                     selected     ? th->focus
                     : png_picked ? th->pause
                     : m->broken  ? th->stop
                                  : th->border);
      if (selected || png_picked)
        left_accent_bar(s, b, selected ? th->focus : th->pause);
      const MtRect tb = area(cx + 5.0f, cy + 5.0f, thumb_sz, thumb_sz);
      rounded_framed(s, tb, th->radius_control, th->background,
                     selected     ? th->focus
                     : png_picked ? th->pause
                                  : th->border);
      thumbnail(
          s, m,
          area(tb.x + 3.0f, tb.y + 3.0f, thumb_sz - 6.0f, thumb_sz - 6.0f));
      const float tx = tb.x + tb.width + 7.0f;
      const float tw_lim = fmaxf(24.0f, b.x + b.width - tx - 6.0f);
      label(s, tx, cy + card_h * 0.36f, selected ? 1 : 0,
            m->broken ? th->stop : th->text_primary, caption, tw_lim);
      char meta[64];
      const char *slash = SDL_strrchr(m->path, '/');
      if (m->broken) {
        SDL_strlcpy(meta, "Broken", sizeof(meta));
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
      label(s, tx, cy + card_h * 0.72f, 0,
            m->broken ? th->stop : th->text_muted, meta, tw_lim);
    }
  }

  if (eff_rows > vis_rows) {
    const float track_h = fmaxf(20.0f, rh - 16.0f);
    const float thumb_h =
        fmaxf(18.0f, track_h * ((float)vis_rows / (float)eff_rows));
    const float ratio =
        max_row > 0 ? ((float)start_row / (float)max_row) : 0.0f;
    const float thumb_y = grid_top + (track_h - thumb_h) * ratio;
    box(s, area(rx + rw - 6.0f, grid_top, 3.0f, track_h), th->background);
    box(s, area(rx + rw - 6.0f, thumb_y, 3.0f, thumb_h), th->border);
  }
}

/** Alt panelde Console (Output + Diagnostics) görünümünü çizer. */
static void output_log(Studio *s) {
  const StudioTheme *th = studio_theme_current();
  s->browser_hint_visible = false;
  s->browser_hint_rect = area(0, 0, 0, 0);
  float sh = s->layout.statusbar.y -
             (s->layout.viewport.y + s->layout.viewport.height);
  if (sh < (float)STUDIO_BOTTOM_MIN_H - 1.0f)
    sh = 172.0f;
  const float w = s->swap_sides ? s->layout.hierarchy.x : s->layout.inspector.x;
  const float y = s->layout.statusbar.y - sh;
  box(s, area(0.0f, y, w, sh), th->panel);

  const float hdr_x = bottom_panel_header(s, y, w);
  const bool show_diag = s->filter == 3;
  ui_button(s, area(hdr_x, y + 4.0f, 64.0f, 22.0f), CONSOLE_VIEW, 0, -1,
            "Output", !show_diag, false, BTN_DEFAULT);
  char diag_lbl[32];
  SDL_snprintf(diag_lbl, sizeof(diag_lbl), "Diagnostics %d", s->diag_count);
  const float dw = fmaxf(108.0f, text_width(s, 1, diag_lbl) + 14.0f);
  const MtRect dr = area(hdr_x + 68.0f, y + 4.0f, dw, 22.0f);
  const bool dhov = hot(s, dr, FILTER, 3);
  const uint32_t dbg =
      show_diag ? (s->diag_count > 0 ? th->stop_tint : th->focus_tint)
                : (dhov ? th->hover : th->surface);
  const uint32_t dedge = (show_diag || s->diag_count > 0)
                             ? (s->diag_count > 0 ? th->stop : th->focus)
                             : th->border;
  rounded_framed(s, dr, th->radius_control, dbg, dedge);
  if (show_diag)
    left_accent_bar(s, dr, s->diag_count > 0 ? th->stop : th->focus);
  label_ui(s, dr.x + 7.0f, dr.y + 11.0f, 1,
           show_diag || dhov ? th->text_primary : th->text_secondary, diag_lbl,
           dr.width - 10.0f);

  const float body_y = y + 36.0f;
  const float body_h = fmaxf(32.0f, sh - 40.0f);
  if (show_diag) {
    if (!s->diag_count) {
      label(s, 14.0f, body_y + 20.0f, 0, th->text_muted,
            "No preview diagnostics.", fmaxf(80.0f, w - 28.0f));
      return;
    }
    const int visible = SDL_max(1, (int)(body_h / 28.0f));
    s->offset = SDL_clamp(s->offset, 0, SDL_max(s->diag_count - visible, 0));
    if (s->diag_count > visible) {
      button(s, area(w - 66.0f, y + 4.0f, 26.0f, 22.0f), BROWSER_PREV, 0, -1,
             "<", false);
      button(s, area(w - 36.0f, y + 4.0f, 26.0f, 22.0f), BROWSER_NEXT, 0, -1,
             ">", false);
    }
    for (int j = 0; j < visible && j + s->offset < s->diag_count; ++j) {
      const int idx = j + s->offset;
      const MtRect row_r =
          area(12.0f, body_y + (float)j * 28.0f, w - 24.0f, 25.0f);
      const bool hover = hot(s, row_r, DIAG_JUMP, idx);
      rounded_framed(s, row_r, th->radius_control,
                     hover ? th->hover : th->stop_tint, th->stop);
      left_accent_bar(s, row_r, th->stop);
      label(s, row_r.x + 12.0f, row_r.y + 12.0f, 0, th->text_primary,
            s->diags[idx].message, row_r.width - 20.0f);
    }
    return;
  }

  const int count = SDL_clamp(s->log_count, 0, 6);
  const int max_rows = SDL_clamp((int)(body_h / 20.0f), 1, 6);
  const int rows = SDL_min(count, max_rows);
  if (rows <= 0) {
    label(s, 14.0f, body_y + 18.0f, 0, th->text_muted,
          "No console entries yet.", fmaxf(40.0f, w - 28.0f));
    return;
  }
  for (int i = 0; i < rows; ++i) {
    const float ry = body_y + (float)i * 20.0f;
    const MtRect rr = area(12.0f, ry, fmaxf(40.0f, w - 24.0f), 18.0f);
    if (i == 0)
      rounded_box_alpha(s, rr, th->radius_control, th->focus_tint, 0.75f);
    else if (i % 2 == 0)
      rounded_box_alpha(s, rr, th->radius_control, th->surface, 0.55f);
    left_accent_bar(s, rr, i == 0 ? th->focus : th->separator);
    label(s, rr.x + 10.0f, ry + 9.0f, i == 0 ? 1 : 0,
          i == 0 ? th->text_primary : th->text_secondary, s->log_lines[i],
          fmaxf(24.0f, rr.width - 16.0f));
  }
}

/** Açık üst menüye (File/Edit/View/Tools/Help) ait komut listesini çizer. */
static void shell_dropdown(Studio *s) {
  if (s->shell_menu < 1 || s->shell_menu > 5)
    return;
  const StudioTheme *th = studio_theme_current();
  int kept = 0;
  for (int i = 0; i < s->hit_count; ++i) {
    if (s->hits[i].action == SHELL_MENU)
      s->hits[kept++] = s->hits[i];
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
  static const float kMenuX[5] = {104.0f, 154.0f, 206.0f, 262.0f, 324.0f};
  const float mx = kMenuX[s->shell_menu - 1];

  if (s->shell_menu == 1) {
    items[count++] =
        (MenuItem){"New Project...", "", PROJECT_NEW, 0, false, false};
    items[count++] =
        (MenuItem){"Open Project...", "", PROJECT_OPEN, 0, false, true};
    items[count++] = (MenuItem){"Save Scene",       "S",   COMMAND,
                                MT_ECMD_SAVE_SCENE, false, false};
    items[count++] =
        (MenuItem){"Load Scene", "L", COMMAND, MT_ECMD_LOAD_SCENE, false, true};
    if (s->has_project) {
      items[count++] = (MenuItem){"New Scene", "", SCENE_NEW, 0, false, false};
      if (s->project_scene_count > 1)
        items[count++] =
            (MenuItem){"Next Scene", "", SCENE_NEXT, 0, false, false};
      items[count++] =
          (MenuItem){"Package Game", "", EXPORT_GAME, 0, false, false};
    }
    items[count++] = (MenuItem){"Export Manifest",       "Ctrl+E", COMMAND,
                                MT_ECMD_EXPORT_MANIFEST, false,    false};
  } else if (s->shell_menu == 2) {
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
    items[count++] =
        (MenuItem){"Diagnostics", "", FILTER, 3, s->filter == 3, true};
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

  const float mw = 252.0f;
  float mh = 8.0f;
  for (int i = 0; i < count; ++i)
    mh += 26.0f + (items[i].separator ? 5.0f : 0.0f);
  const MtRect card = area(mx, 23.0f, mw, mh);
  rounded_framed(s, card, th->radius_card, th->panel, th->border);

  float ry = card.y + 4.0f;
  for (int i = 0; i < count; ++i) {
    const MtRect rr = area(card.x + 4.0f, ry, mw - 8.0f, 24.0f);
    const bool hov = hot(s, rr, items[i].action, items[i].index);
    const bool has_sc = items[i].shortcut[0] != '\0';
    if (hov) {
      rounded_framed(s, rr, th->radius_control, th->focus_tint, th->focus);
      left_accent_bar(s, rr, th->focus);
    }
    if (items[i].checked)
      box(s, area(rr.x + 6.0f, rr.y + 8.0f, 6.0f, 8.0f),
          hov ? th->text_primary : th->focus);
    label_ui(s, rr.x + 18.0f, rr.y + 12.0f, hov ? 1 : 0, th->text_primary,
             items[i].text, has_sc ? mw - 92.0f : mw - 30.0f);
    if (has_sc)
      label_right(s, rr.x + rr.width - 10.0f, rr.y + 12.0f, 0,
                  hov ? th->text_secondary : th->text_muted, items[i].shortcut,
                  64.0f);
    ry += 26.0f;
    if (items[i].separator) {
      box(s, area(card.x + 8.0f, ry + 2.0f, mw - 16.0f, 1.0f), th->separator);
      ry += 5.0f;
    }
  }
}

static void recovery_banner(Studio *s) {
  if (!s->has_recovery || s->app.playing || s->pending != PENDING_NONE)
    return;
  const StudioTheme *th = studio_theme_current();
  const MtRect vp = s->layout.viewport;
  if (vp.width < 240.0f || vp.height < 80.0f)
    return;
  const float bw = fminf(vp.width - 16.0f, 444.0f);
  const float bh = 36.0f;
  const float bx = floorf(vp.x + (vp.width - bw) * 0.5f);
  const float by = floorf(vp.y + vp.height - bh - 10.0f);
  const MtRect card = area(bx, by, bw, bh);
  rounded_framed(s, card, th->radius_card, th->pause_tint, th->pause);
  left_accent_bar(s, card, th->pause);
  const float btn_w = 78.0f, btn_h = 26.0f, btn_y = by + 5.0f;
  const float discard_x = bx + bw - btn_w - 8.0f;
  const float apply_x = discard_x - btn_w - 6.0f;
  const char *msg =
      bw >= 340.0f ? "[!] Autosave recovery available" : "[!] Autosave found";
  label(s, bx + 12.0f, by + 18.0f, 0, th->text_primary, msg,
        apply_x - (bx + 16.0f));
  ui_button(s, area(apply_x, btn_y, btn_w, btn_h), RECOVERY_APPLY, 0, -1,
            "Recover", true, false, BTN_PRIMARY);
  button(s, area(discard_x, btn_y, btn_w, btn_h), RECOVERY_DISCARD, 0, -1,
         "Discard", false);
  s->recovery_banner_drawn = true;
  s->non_color_error_drawn = true;
}

static void prompt_dialog(Studio *s) {
  if (s->pending == PENDING_NONE)
    return;
  const StudioTheme *th = studio_theme_current();
  const float sw = (float)s->app.width, sh = (float)s->app.height;
  box_alpha(s, area(0, 0, sw, sh), th->background, th->scrim_alpha);
  const float cw = 436.0f, ch = 152.0f;
  const float cx = floorf((sw - cw) * 0.5f);
  const float cy = floorf((sh - ch) * 0.5f);
  const MtRect card = area(cx, cy, cw, ch);
  s->hit_count = 0;
  rounded_framed(s, card, th->radius_card, th->panel, th->pause);
  left_accent_bar(s, card, th->pause);
  label_ui(s, cx + 20, cy + 28, 1, th->text_primary, "Unsaved changes",
           cw - 40);
  const char *detail =
      s->pending == PENDING_QUIT   ? "Save changes before closing the editor?"
      : s->pending == PENDING_LOAD ? "Save changes before reloading the scene?"
                                   : "Save changes before switching projects?";
  label(s, cx + 20, cy + 60, 0, th->text_secondary, detail, cw - 40);
  ui_button(s, area(cx + 20, cy + 100, 124, 32), PROMPT_SAVE, 0, 5, "Save",
            true, false, BTN_PRIMARY);
  button(s, area(cx + 154, cy + 100, 126, 32), PROMPT_DISCARD, 0, -1, "Discard",
         false);
  button(s, area(cx + 290, cy + 100, 126, 32), PROMPT_CANCEL, 0, -1, "Cancel",
         false);
}

static const char *tooltip_for_hit(const Studio *s, Hit h) {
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
      return "Send to back (drawn first)";
    case STUDIO_ZORDER_BACKWARD:
      return "Move backward one step  ·  Alt+Up";
    case STUDIO_ZORDER_FORWARD:
      return "Move forward one step  ·  Alt+Down";
    case STUDIO_ZORDER_FRONT:
      return "Bring to front (drawn last)";
    default:
      return "Change draw order";
    }
  case SHELL_HELP:
    return "View editor help";
  case TREE_SEARCH:
    return "Search Outliner  ·  Ctrl+F";
  case TREE_SEARCH_CLEAR:
    return "Clear Outliner filter  ·  Esc";
  case TREE_TOGGLE:
    return "Expand or collapse hierarchy branch";
  case INSPECTOR_CARD:
    return "Expand or collapse Inspector card";
  case INSPECTOR_SCROLL:
    return "Scroll Inspector";
  case INSPECTOR_ANIM_EDIT:
    return "Open Animations in Content Drawer";
  case BOTTOM_TAB:
    return h.index == 0 ? "Switch to Content Drawer  ·  F11"
                        : "Switch to Console  ·  F7";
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
  case SCENE_NEW:
    return "Create a new scene in this project";
  case SCENE_NEXT:
    return "Switch to next project scene";
  case RECOVERY_APPLY:
    return "Restore scene from autosave";
  case RECOVERY_DISCARD:
    return "Discard autosave and keep current scene";
  case PREFAB_SAVE:
    return "Save selected object as Prefab  ·  Ctrl+P";
  case PREFAB_PLACE:
    return "Place Prefab instance  ·  Ctrl+Shift+P";
  case PREFAB_SYNC:
    return "Sync Prefab changes to scene  ·  Ctrl+Shift+U";
  case PREFAB_RESET:
    return "Reset object to source Prefab  ·  Ctrl+Shift+R";
  case PREFAB_DETACH:
    return "Detach object from Prefab";
  case PREVIEW_PAUSE:
    return "Pause or resume preview  ·  P";
  case PREVIEW_STEP:
    return "Advance one fixed step  ·  .";
  case DIAG_JUMP:
    return "Jump to and select object";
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
  case PROPERTY:
    return "Click to type  ·  Drag horizontally to scrub";
  case ASSET:
    return s->media[h.index].broken  ? "Broken asset file"
           : s->media[h.index].audio ? "Click to preview audio"
                                     : "Drag to viewport or Inspector";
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
    return h.index == 1 ? "Zoom readout · Click to frame scene  ·  F"
                        : "Frame scene  ·  F  ·  Shift+F selection";
  case BACKDROP:
    return "Show or hide backdrop";
  case EXPORT_GAME:
    return "Package standalone game";
  case REBIND_ASSET:
    return "Rebind missing sprite to valid asset";
  case COMMAND:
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

bool studio_draw(Studio *s) {
  const StudioTheme *th = studio_theme_current();
  s->hit_count = 0;
  s->focus_visible = false;
  s->non_color_error_drawn = false;
  s->recovery_banner_drawn = false;
  s->perf_hud_drawn = false;
  s->rule_trace_drawn = false;
  s->ui_clipped_count = 0;
  s->ok = true;
  MtEditorScene *scene =
      s->app.playing ? &s->app.preview.runtime : &s->app.scene;
  viewport(s, scene);
  recovery_banner(s);
  if (!s->hide_left)
    tree(s, scene);
  if (!s->hide_right)
    inspector(s, scene);
  if (!s->hide_bottom) {
    if (s->show_log)
      output_log(s);
    else
      browser(s);
  }
  top(s);

  const MtRect bar = s->layout.statusbar;
  box(s, bar, th->background);
  box(s, area(bar.x, bar.y, bar.width, 1), th->separator);

  const bool can_hover_split = !s->drag_split && s->shell_menu == 0 &&
                               s->pending == PENDING_NONE && !s->gizmo.active &&
                               !s->pan && s->drag_asset < 0 && s->field < 0 &&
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
      const Hit h = s->hits[i];
      if (studio_inside(h.area, s->mouse)) {
        hover_hint = tooltip_for_hit(s, h);
        break;
      }
    }
  }

  char right_summary[128];
  const int zoom_pct =
      s->home_zoom > 0.0f
          ? (int)roundf(s->app.camera.zoom / s->home_zoom * 100.0f)
          : 100;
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
                 "Mouse %.2f, %.2f  ·  Zoom %d%%  ·  Grid %.2f", (double)wpt.x,
                 (double)wpt.y, zoom_pct, (double)s->app.grid_size);
  } else {
    SDL_snprintf(right_summary, sizeof(right_summary),
                 "Camera %.2f, %.2f  ·  Zoom %d%%  ·  Grid %.2f",
                 (double)s->app.camera.position.x,
                 (double)s->app.camera.position.y, zoom_pct,
                 (double)s->app.grid_size);
  }
  const float right_w =
      fminf(bar.width * 0.48f, text_width(s, 0, right_summary) + 4.0f);
  label_right_ui(s, bar.x + bar.width - 12.0f, bar.y + 14.0f, 0,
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
  const float left_limit = fmaxf(40.0f, bar.width - right_w - 36.0f);
  label(s, bar.x + 12.0f, bar.y + 14.0f, 0,
        (hover_hint || has_gizmo_hint) ? th->text_primary : th->text_secondary,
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
        box(s, area(strip_x, sr.y, 3.0f, sr.height), th->focus);
      } else if (hovered) {
        box(s, area(strip_x, sr.y, 3.0f, sr.height), th->focus_hover);
        box(s, area(line_x, sr.y, 1.0f, sr.height), th->focus);
      } else {
        box(s, area(line_x, sr.y, 1.0f, sr.height), th->separator);
      }
      if (sr.height >= 48.0f) {
        const float gh = dragging ? 40.0f : (hovered ? 36.0f : 28.0f);
        const float gy = floorf(sr.y + (sr.height - gh) * 0.5f);
        const uint32_t grip_bg =
            dragging ? th->focus : (hovered ? th->focus : th->border);
        const uint32_t grip_dot = dragging  ? th->text_on_accent
                                  : hovered ? th->text_primary
                                            : th->text_muted;
        box(s, area(strip_x, gy, 3.0f, gh), grip_bg);
        const float mid_y = floorf(sr.y + sr.height * 0.5f);
        box(s, area(dot_x, mid_y - 6.0f, 1.0f, 2.0f), grip_dot);
        box(s, area(dot_x, mid_y - 1.0f, 1.0f, 2.0f), grip_dot);
        box(s, area(dot_x, mid_y + 4.0f, 1.0f, 2.0f), grip_dot);
      }
    } else {
      /* Alt panel üst kenarı [sr.y, sr.y + 3): viewport son satırına ve
       * sr.y + 4 sekme düğmelerine taşmaz. */
      if (dragging) {
        box(s, area(sr.x, sr.y, sr.width, 3.0f), th->focus);
      } else if (hovered) {
        box(s, area(sr.x, sr.y, sr.width, 3.0f), th->focus_hover);
        box(s, area(sr.x, sr.y, sr.width, 1.0f), th->focus);
      } else {
        box(s, area(sr.x, sr.y, sr.width, 1.0f), th->separator);
      }
      if (sr.width >= 64.0f) {
        const float gw = dragging ? 44.0f : (hovered ? 40.0f : 32.0f);
        const float gx = floorf(sr.x + (sr.width - gw) * 0.5f);
        const uint32_t grip_bg =
            dragging ? th->focus : (hovered ? th->focus : th->border);
        const uint32_t grip_dot = dragging  ? th->text_on_accent
                                  : hovered ? th->text_primary
                                            : th->text_muted;
        box(s, area(gx, sr.y, gw, 3.0f), grip_bg);
        const float mid_x = floorf(sr.x + sr.width * 0.5f);
        box(s, area(mid_x - 6.0f, sr.y + 1.0f, 2.0f, 1.0f), grip_dot);
        box(s, area(mid_x - 1.0f, sr.y + 1.0f, 2.0f, 1.0f), grip_dot);
        box(s, area(mid_x + 4.0f, sr.y + 1.0f, 2.0f, 1.0f), grip_dot);
      }
    }
  }
  if (s->drag_asset >= 0)
    thumbnail(s, &s->media[s->drag_asset],
              area(s->mouse.x - 30, s->mouse.y - 30, 60, 60));
  shell_dropdown(s);
  prompt_dialog(s);
  return s->ok;
}
